// SPIR-V Frontend function body context, CFG / structured control-flow reconstruction,
// phi-node lowering, entry-point wrapping, and complete SPIR-V image instruction lowering.
// Ported from `naga-31.0.1/src/front/spv/{function,image}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Span } from "./span.cp";
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    BuiltIn,
    Binding,
    ImageDimension,
    ImageClass,
    StructMember,
} from "./ir_types.cp";
import {
    Literal,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    Expression,
} from "./ir_expr.cp";
import {
    ShaderStage,
    SwitchValue,
    SwitchCase,
    Block,
    Statement,
    FunctionArgument,
    FunctionResult,
    Function,
    EntryPoint,
    Module,
} from "./ir_stmt.cp";
import { Emitter } from "./proc_emitter.cp";
import { Alignment } from "./proc_layouter.cp";
import { applyDefaultInterpolation } from "./front_common.cp";
const spv = @import("./back_spv_defs.cp");
import {
    Word,
    BlockId,
    BodyIndex,
    SpvParseError,
    Error,
    Instruction,
    SamplingFlags,
    LookupSampledImage,
    SamplingOptions,
    ExtraCoordinate,
    ExtractedCoordinates,
    LookupExpression,
    LookupFunction,
    LookupEntryPoint,
    DeferredEntryPoint,
    SpvVariable,
    SwitchCaseBody,
    SwitchTargetGroup,
    MergeInstruction,
    MergeBlockInformation,
    BodyFragment,
    Body,
    PhiIncoming,
    PhiExpression,
    BlockContext,
    SpvFrontendState,
    evalConstU32,
} from "./front_spv_types.cp";

// ============================================================================
// Scope & Expression Spilling Helpers
// ============================================================================

/// Returns true if `child` body is equal to or nested inside `parent` body.
/// Mirrors `naga::front::spv::is_parent`.
pub fn isParent(child_start: BodyIndex, parent: BodyIndex, ctx: *const BlockContext): bool {
    let child = child_start;
    let steps: usize = 0;
    const max_steps = ctx.bodies.items.len + 1;
    while (steps < max_steps) {
        if (child == parent) {
            return true;
        }
        if (child == 0) {
            return false;
        }
        if (child >= ctx.bodies.items.len) {
            return false;
        }
        child = ctx.bodies.items[child].parent;
        steps += 1;
    }
    return false;
}

/// Validates that no cycle exists in the `BlockContext.bodies` parent chain.
pub fn validateStructuredCfg(ctx: *const BlockContext): SpvParseError!void {
    let idx: usize = 0;
    while (idx < ctx.bodies.items.len) {
        let cur = idx;
        let steps: usize = 0;
        while (cur != 0) {
            if (steps > ctx.bodies.items.len) {
                return error.ControlFlowGraphCycle;
            }
            if (cur >= ctx.bodies.items.len) {
                return error.InvalidEdgeClassification;
            }
            cur = ctx.bodies.items[cur].parent;
            steps += 1;
        }
        idx += 1;
    }
}

/// Returns a Naga `Handle(Expression)` usable in `body_idx` for SPIR-V SSA `id`.
/// If `id` was defined in a non-ancestor body, transparently spills it to a fresh
/// `LocalVariable` via the `ctx.phis` spill queue and emits a `Load` in `block`.
/// Mirrors `Frontend::get_expr_handle`.
pub fn getExprHandle(
    state: *SpvFrontendState,
    id: Word,
    lookup: LookupExpression,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    body_idx: BodyIndex,
): SpvParseError!Handle(Expression) {
    const expr_body_idx: BodyIndex = ctx.body_for_label.get(lookup.block_id) ?? 0;

    if (isParent(body_idx, expr_body_idx, ctx)) {
        return lookup.handle;
    }

    const ty_entry = state.lookup_type.get(lookup.type_id);
    if (ty_entry == null) {
        return state.fail(.InvalidId(lookup.type_id));
    }
    const ty = ty_entry.?.handle;
    const local = try ctx.local_arena.append(
        state.allocator,
        LocalVariable{
            name: null,
            ty: ty,
            init: null,
        },
        Span.UNDEFINED,
    );

    try emitter.finishInto(state.allocator, ctx.expressions, block, Span.UNDEFINED);
    const pointer = try ctx.expressions.append(
        state.allocator,
        .LocalVariable(local),
        Span.UNDEFINED,
    );
    emitter.start(ctx.expressions);
    const load_expr = try ctx.expressions.append(
        state.allocator,
        .Load { pointer: pointer },
        Span.UNDEFINED,
    );

    let phi = PhiExpression.init(local);
    try phi.expressions.append(state.allocator, PhiIncoming{
        expr_id: id,
        block_id: lookup.block_id,
    });
    try ctx.phis.append(state.allocator, phi);

    return load_expr;
}

/// Registers a deferred function call edge `(caller_id -> callee_id)` and returns
/// a placeholder `Handle(Function)` patched after topological sorting.
/// Mirrors `Frontend::add_call`.
pub fn addCall(
    state: *SpvFrontendState,
    caller_id: Word,
    callee_id: Word,
): SpvParseError!Handle(Function) {
    const dummy_handle = try state.dummy_functions.append(
        state.allocator,
        Function.init(),
        Span.UNDEFINED,
    );
    try state.deferred_function_calls.append(state.allocator, callee_id);
    try state.recordCallEdge(caller_id, callee_id);
    return dummy_handle;
}

/// Initializes a function's `Arena(Expression)` pre-populated with handles for
/// all module globals, constants, and overrides, updating `state.lookup_expression`.
/// Mirrors `Frontend::make_expression_storage`.
pub fn makeExpressionStorage(
    state: *SpvFrontendState,
    module: *const Module,
): SpvParseError!Arena(Expression) {
    let expressions = Arena(Expression).init();

    // Populate global variables
    let var_it = state.lookup_variable.map.iterator();
    while (entry := var_it.next()) {
        const var_id = entry.key_ptr.*;
        const lvar = entry.value_ptr.*;
        const span = module.global_variables.getSpan(lvar.handle);
        const handle = try expressions.append(
            state.allocator,
            .GlobalVariable(lvar.handle),
            span,
        );
        try state.lookup_expression.put(state.allocator, var_id, LookupExpression{
            handle: handle,
            type_id: lvar.type_id,
            block_id: 0,
        });
    }

    // Populate constants and overrides
    let const_it = state.lookup_constant.map.iterator();
    while (entry := const_it.next()) {
        const const_id = entry.key_ptr.*;
        const lconst = entry.value_ptr.*;
        const span: Span = switch (lconst.inner) {
            .Constant(ch) => module.constants.getSpan(ch),
            .Override(oh) => module.overrides.getSpan(oh),
        };
        const handle = try expressions.append(
            state.allocator,
            lconst.inner.toExpr(),
            span,
        );
        try state.lookup_expression.put(state.allocator, const_id, LookupExpression{
            handle: handle,
            type_id: lconst.type_id,
            block_id: 0,
        });
    }

    return expressions;
}

// ============================================================================
// Structured Control Flow & CFG Reconstruction
// ============================================================================

/// Allocates a new child `Body` with parent `parent_idx` and returns its `BodyIndex`.
pub fn allocateChildBody(
    allocator: std.mem.Allocator,
    ctx: *BlockContext,
    parent_idx: BodyIndex,
): SpvParseError!BodyIndex {
    const idx = ctx.bodies.items.len;
    try ctx.bodies.append(allocator, Body.withParent(parent_idx));
    return idx;
}

/// Looks up the `BodyIndex` assigned to `label_id`, defaulting to root body 0
/// for the function's entry block.
pub fn resolveBodyForLabel(
    allocator: std.mem.Allocator,
    ctx: *BlockContext,
    label_id: BlockId,
): SpvParseError!BodyIndex {
    if (existing := ctx.body_for_label.get(label_id)) {
        return existing;
    }
    try ctx.body_for_label.put(allocator, label_id, 0);
    return 0;
}

/// Records `OpSelectionMerge` metadata and returns a `MergeInstruction`.
pub fn handleSelectionMerge(
    state: *SpvFrontendState,
    ctx: *BlockContext,
    merge_block_id: BlockId,
    control: Word,
    current_body_idx: BodyIndex,
): SpvParseError!MergeInstruction {
    try ctx.body_for_label.put(state.allocator, merge_block_id, current_body_idx);
    try ctx.mergers.put(state.allocator, merge_block_id, .SelectionMerge);
    return .SelectionMerge {
        merge_block_id: merge_block_id,
        control: control,
    };
}

/// Records `OpLoopMerge` metadata and returns a `MergeInstruction`.
pub fn handleLoopMerge(
    state: *SpvFrontendState,
    ctx: *BlockContext,
    merge_block_id: BlockId,
    continuing_block_id: BlockId,
    control: Word,
    current_body_idx: BodyIndex,
): SpvParseError!MergeInstruction {
    try ctx.body_for_label.put(state.allocator, merge_block_id, current_body_idx);
    try ctx.mergers.put(state.allocator, merge_block_id, .LoopMerge);
    try ctx.mergers.put(state.allocator, continuing_block_id, .LoopContinue);
    return .LoopMerge {
        merge_block_id: merge_block_id,
        continuing_block_id: continuing_block_id,
        control: control,
    };
}

/// Handles an unconditional `OpBranch target_id` terminator, updating the structured
/// `Body` tree for loop headers, continues, breaks, selection merges, or linear chains.
pub fn consumeBranch(
    state: *SpvFrontendState,
    ctx: *BlockContext,
    block_id: BlockId,
    target_id: BlockId,
    body_idx: BodyIndex,
    merge_inst: MergeInstruction?,
): SpvParseError!void {
    try ctx.bodies.items[body_idx].data.append(state.allocator, .BlockId(block_id));

    if (merge := merge_inst) {
        switch (merge) {
            .LoopMerge { merge_block_id, continuing_block_id } => {
                const loop_body_idx = try allocateChildBody(state.allocator, ctx, body_idx);
                const cont_body_idx = try allocateChildBody(state.allocator, ctx, loop_body_idx);

                try ctx.bodies.items[body_idx].data.append(state.allocator, .Loop {
                    body: loop_body_idx,
                    continuing: cont_body_idx,
                    break_if: null,
                });

                try ctx.body_for_label.put(state.allocator, merge_block_id, body_idx);
                if (continuing_block_id == target_id) {
                    try ctx.body_for_label.put(state.allocator, target_id, cont_body_idx);
                } else {
                    try ctx.body_for_label.put(state.allocator, target_id, loop_body_idx);
                    try ctx.body_for_label.put(state.allocator, continuing_block_id, cont_body_idx);
                }
            },
            .SelectionMerge { merge_block_id } => {
                try ctx.body_for_label.put(state.allocator, merge_block_id, body_idx);
                if (target_id != merge_block_id) {
                    try ctx.body_for_label.put(state.allocator, target_id, body_idx);
                }
            },
        }
        return;
    }

    // No merge instruction on this block: classify edge via `ctx.mergers`
    if (merger_kind := ctx.mergers.get(target_id)) {
        switch (merger_kind) {
            .LoopMerge => {
                try ctx.bodies.items[body_idx].data.append(state.allocator, .Break);
            },
            .LoopContinue => {
                if (ctx.body_for_label.get(target_id) != body_idx) {
                    try ctx.bodies.items[body_idx].data.append(state.allocator, .Continue);
                }
            },
            .SelectionMerge | .SwitchMerge => {
                // Falling through to merge block requires no extra statement
            },
        }
        return;
    }

    // Linear continuation into `target_id` in the same body
    if (!ctx.body_for_label.contains(target_id)) {
        try ctx.body_for_label.put(state.allocator, target_id, body_idx);
    }
}

/// Handles a conditional `OpBranchConditional cond true_id false_id` terminator,
/// reconstructing structured `If`, loop `break_if`, or loop header conditional branches.
pub fn consumeBranchConditional(
    state: *SpvFrontendState,
    ctx: *BlockContext,
    block_id: BlockId,
    cond_handle: Handle(Expression),
    true_id: BlockId,
    false_id: BlockId,
    body_idx: BodyIndex,
    merge_inst: MergeInstruction?,
): SpvParseError!void {
    try ctx.bodies.items[body_idx].data.append(state.allocator, .BlockId(block_id));

    if (merge := merge_inst) {
        switch (merge) {
            .SelectionMerge { merge_block_id } => {
                const accept_idx = try allocateChildBody(state.allocator, ctx, body_idx);
                const reject_idx = try allocateChildBody(state.allocator, ctx, body_idx);

                try ctx.bodies.items[body_idx].data.append(state.allocator, .If {
                    condition: cond_handle,
                    accept: accept_idx,
                    reject: reject_idx,
                });

                try ctx.body_for_label.put(state.allocator, merge_block_id, body_idx);

                if (true_id != merge_block_id) {
                    try assignBranchTarget(state, ctx, true_id, accept_idx);
                }
                if (false_id != merge_block_id) {
                    try assignBranchTarget(state, ctx, false_id, reject_idx);
                }
            },
            .LoopMerge { merge_block_id, continuing_block_id } => {
                const loop_body_idx = try allocateChildBody(state.allocator, ctx, body_idx);
                const cont_body_idx = try allocateChildBody(state.allocator, ctx, loop_body_idx);

                try ctx.bodies.items[body_idx].data.append(state.allocator, .Loop {
                    body: loop_body_idx,
                    continuing: cont_body_idx,
                    break_if: null,
                });

                try ctx.body_for_label.put(state.allocator, merge_block_id, body_idx);
                try ctx.body_for_label.put(state.allocator, continuing_block_id, cont_body_idx);

                // Emit initial conditional break inside loop body
                const accept_idx = try allocateChildBody(state.allocator, ctx, loop_body_idx);
                const reject_idx = try allocateChildBody(state.allocator, ctx, loop_body_idx);
                try ctx.bodies.items[loop_body_idx].data.append(state.allocator, .If {
                    condition: cond_handle,
                    accept: accept_idx,
                    reject: reject_idx,
                });

                if (true_id == merge_block_id) {
                    try ctx.bodies.items[accept_idx].data.append(state.allocator, .Break);
                } else if (true_id == continuing_block_id) {
                    try ctx.bodies.items[accept_idx].data.append(state.allocator, .Continue);
                } else {
                    try ctx.body_for_label.put(state.allocator, true_id, accept_idx);
                }

                if (false_id == merge_block_id) {
                    try ctx.bodies.items[reject_idx].data.append(state.allocator, .Break);
                } else if (false_id == continuing_block_id) {
                    try ctx.bodies.items[reject_idx].data.append(state.allocator, .Continue);
                } else {
                    try ctx.body_for_label.put(state.allocator, false_id, reject_idx);
                }
            },
        }
        return;
    }

    // No merge instruction: check if this is a loop back-edge `break_if` in a continuing block
    const true_merger = ctx.mergers.get(true_id);
    const false_merger = ctx.mergers.get(false_id);
    const is_break_true = true_merger != null && true_merger.? == .LoopMerge;
    const is_break_false = false_merger != null && false_merger.? == .LoopMerge;

    if (is_break_true || is_break_false) {
        const parent_idx = ctx.bodies.items[body_idx].parent;
        const grand_idx = ctx.bodies.items[parent_idx].parent;
        let patched_break_if = false;
        if (grand_idx < ctx.bodies.items.len) {
            const grand_data = ctx.bodies.items[grand_idx].data.items;
            if (grand_data.len > 0) {
                switch (ctx.bodies.items[grand_idx].data.items[grand_data.len - 1]) {
                    .Loop => |*lp| {
                        if (lp.continuing == body_idx && lp.break_if == null) {
                            if (is_break_true) {
                                lp.break_if = cond_handle;
                            } else {
                                const neg = try ctx.expressions.append(
                                    state.allocator,
                                    .Unary { op: .LogicalNot, expr: cond_handle },
                                    Span.UNDEFINED,
                                );
                                lp.break_if = neg;
                            }
                            patched_break_if = true;
                        }
                    },
                    else => {},
                }
            }
        }
        if (patched_break_if) {
            return;
        }
    }

    // Fallback: emit an `If` fragment inside the current body
    const accept_idx = try allocateChildBody(state.allocator, ctx, body_idx);
    const reject_idx = try allocateChildBody(state.allocator, ctx, body_idx);
    try ctx.bodies.items[body_idx].data.append(state.allocator, .If {
        condition: cond_handle,
        accept: accept_idx,
        reject: reject_idx,
    });
    try assignBranchTarget(state, ctx, true_id, accept_idx);
    try assignBranchTarget(state, ctx, false_id, reject_idx);
}

/// Assigns a branch target block ID into `target_body_idx`, emitting `Break`/`Continue`
/// if `target_id` is a registered loop merge or continue block.
fn assignBranchTarget(
    state: *SpvFrontendState,
    ctx: *BlockContext,
    target_id: BlockId,
    target_body_idx: BodyIndex,
): SpvParseError!void {
    if (merger_kind := ctx.mergers.get(target_id)) {
        switch (merger_kind) {
            .LoopMerge => {
                try ctx.bodies.items[target_body_idx].data.append(state.allocator, .Break);
            },
            .LoopContinue => {
                try ctx.bodies.items[target_body_idx].data.append(state.allocator, .Continue);
            },
            .SelectionMerge | .SwitchMerge => {},
        }
        return;
    }
    if (!ctx.body_for_label.contains(target_id)) {
        try ctx.body_for_label.put(state.allocator, target_id, target_body_idx);
    }
}

/// Handles `OpSwitch` terminator using grouped case targets in `state.switch_cases`.
pub fn consumeSwitch(
    state: *SpvFrontendState,
    ctx: *BlockContext,
    block_id: BlockId,
    selector_handle: Handle(Expression),
    default_id: BlockId,
    body_idx: BodyIndex,
    merge_inst: MergeInstruction?,
): SpvParseError!void {
    try ctx.bodies.items[body_idx].data.append(state.allocator, .BlockId(block_id));

    let merge_block_id: BlockId? = null;
    if (merge := merge_inst) {
        switch (merge) {
            .SelectionMerge { merge_block_id: mid } => {
                merge_block_id = mid;
                try ctx.mergers.put(state.allocator, mid, .SwitchMerge);
                try ctx.body_for_label.put(state.allocator, mid, body_idx);
            },
            .LoopMerge { merge_block_id: mid } => {
                merge_block_id = mid;
            },
        }
    }

    const default_body_idx = try allocateChildBody(state.allocator, ctx, body_idx);
    if (merge_block_id == null || default_id != merge_block_id.?) {
        if (!ctx.body_for_label.contains(default_id)) {
            try ctx.body_for_label.put(state.allocator, default_id, default_body_idx);
        }
    }

    let cases_list = ManagedVec<SwitchCaseBody>.init(state.allocator);
    for (group of state.switch_cases.items) {
        if (group.target_id == default_id) {
            continue;
        }
        const case_body_idx = if (merge_block_id != null && group.target_id == merge_block_id.?)
            try allocateChildBody(state.allocator, ctx, body_idx)
        else blk: {
            const cidx = try allocateChildBody(state.allocator, ctx, body_idx);
            if (!ctx.body_for_label.contains(group.target_id)) {
                try ctx.body_for_label.put(state.allocator, group.target_id, cidx);
            }
            break :blk cidx;
        };

        for (lit_val of group.literals.items) {
            try cases_list.push(SwitchCaseBody{
                value: lit_val,
                body_idx: case_body_idx,
            });
        }
    }

    try ctx.bodies.items[body_idx].data.append(state.allocator, .Switch {
        selector: selector_handle,
        cases: cases_list,
        default: default_body_idx,
    });
}

// ============================================================================
// Phi-Node Lowering & Body Tree -> Naga Block Assembly
// ============================================================================

/// Emits `Statement.Store` into every phi node's synthetic `LocalVariable` at the end
/// of each predecessor block, spilling out-of-scope phi sources as needed.
/// Mirrors the phi resolution loop in `Frontend::parse_function`.
pub fn finalizePhiNodes(
    state: *SpvFrontendState,
    ctx: *BlockContext,
): SpvParseError!void {
    for (phi of ctx.phis.items) {
        const phi_pointer = try ctx.expressions.append(
            state.allocator,
            .LocalVariable(phi.local),
            Span.UNDEFINED,
        );

        for (inc of phi.expressions.items) {
            const source_lexp = state.lookup_expression.get(inc.expr_id);
            if (source_lexp == null) {
                return state.fail(.InvalidId(inc.expr_id));
            }
            const src = source_lexp.?;
            const pred_body_idx = ctx.body_for_label.get(inc.block_id) ?? 0;
            const src_body_idx = ctx.body_for_label.get(src.block_id) ?? 0;

            let value_handle = src.handle;
            if (!isParent(pred_body_idx, src_body_idx, ctx)) {
                const ty_entry = state.lookup_type.get(src.type_id);
                if (ty_entry == null) {
                    return state.fail(.InvalidId(src.type_id));
                }
                const spill_local = try ctx.local_arena.append(
                    state.allocator,
                    LocalVariable{
                        name: null,
                        ty: ty_entry.?.handle,
                        init: null,
                    },
                    Span.UNDEFINED,
                );
                const spill_ptr = try ctx.expressions.append(
                    state.allocator,
                    .LocalVariable(spill_local),
                    Span.UNDEFINED,
                );
                const start_len = ctx.expressions.len();
                const loaded = try ctx.expressions.append(
                    state.allocator,
                    .Load { pointer: spill_ptr },
                    Span.UNDEFINED,
                );
                const range = ctx.expressions.rangeFrom(start_len);

                if (pred_blk := ctx.blocks.getPtr(inc.block_id)) {
                    try pred_blk.push(state.allocator, .Emit(range), Span.UNDEFINED);
                }
                if (src_blk := ctx.blocks.getPtr(src.block_id)) {
                    try src_blk.push(
                        state.allocator,
                        .Store { pointer: spill_ptr, value: src.handle },
                        Span.UNDEFINED,
                    );
                }
                value_handle = loaded;
            }

            if (pred_blk := ctx.blocks.getPtr(inc.block_id)) {
                try pred_blk.push(
                    state.allocator,
                    .Store { pointer: phi_pointer, value: value_handle },
                    Span.UNDEFINED,
                );
            }
        }
    }
}

/// Appends all statements and spans from `src` into `dst` and clears `src`.
pub fn appendBlock(
    allocator: std.mem.Allocator,
    dst: *Block,
    src: *Block,
): SpvParseError!void {
    let i: usize = 0;
    while (i < src.body.items.len) {
        const sp = src.getSpan(i);
        try dst.push(allocator, src.body.items[i], sp);
        i += 1;
    }
    src.body.clearRetainingCapacity();
    src.span_info.clearRetainingCapacity();
}

/// Recursively lowers `bodies[body_idx]` into a Naga `Block`.
fn lowerBodyImpl(
    allocator: std.mem.Allocator,
    blocks: *std.AutoHashMapUnmanaged(BlockId, Block),
    bodies: []const Body,
    body_idx: BodyIndex,
): SpvParseError!Block {
    let out = Block.init();
    if (body_idx >= bodies.len) {
        return out;
    }
    for (frag of bodies[body_idx].data.items) {
        switch (frag) {
            .BlockId(id) => {
                if (blk_ptr := blocks.getPtr(id)) {
                    try appendBlock(allocator, &out, blk_ptr);
                }
            },
            .If { condition, accept, reject } => {
                const accept_blk = try lowerBodyImpl(allocator, blocks, bodies, accept);
                const reject_blk = try lowerBodyImpl(allocator, blocks, bodies, reject);
                try out.push(
                    allocator,
                    .If {
                        condition: condition,
                        accept: accept_blk,
                        reject: reject_blk,
                    },
                    Span.UNDEFINED,
                );
            },
            .Loop { body, continuing, break_if } => {
                const loop_blk = try lowerBodyImpl(allocator, blocks, bodies, body);
                const cont_blk = try lowerBodyImpl(allocator, blocks, bodies, continuing);
                try out.push(
                    allocator,
                    .Loop {
                        body: loop_blk,
                        continuing: cont_blk,
                        break_if: break_if,
                    },
                    Span.UNDEFINED,
                );
            },
            .Switch { selector, cases, default } => {
                let ir_cases = ManagedVec<SwitchCase>.init(allocator);
                for (c of cases.items) {
                    const c_body = try lowerBodyImpl(allocator, blocks, bodies, c.body_idx);
                    let fall_through = true;
                    if (c_body.body.items.len > 0) {
                        const last = c_body.body.items[c_body.body.items.len - 1];
                        if (last.isTerminator()) {
                            fall_through = false;
                        }
                    }
                    try ir_cases.push(SwitchCase{
                        value: .I32(c.value),
                        body: c_body,
                        fall_through: fall_through,
                    });
                }
                const def_body = try lowerBodyImpl(allocator, blocks, bodies, default);
                try ir_cases.push(SwitchCase{
                    value: .Default,
                    body: def_body,
                    fall_through: false,
                });
                try out.push(
                    allocator,
                    .Switch {
                        selector: selector,
                        cases: ir_cases,
                    },
                    Span.UNDEFINED,
                );
            },
            .Break => {
                try out.push(allocator, .Break, Span.UNDEFINED);
            },
            .Continue => {
                try out.push(allocator, .Continue, Span.UNDEFINED);
            },
        }
    }
    return out;
}

/// Lowers the entire `BlockContext` into the root Naga `Block`.
/// Mirrors `BlockContext::lower`.
pub fn lowerBlockContext(
    allocator: std.mem.Allocator,
    ctx: *BlockContext,
): SpvParseError!Block {
    try validateStructuredCfg(ctx);
    return try lowerBodyImpl(allocator, &ctx.blocks, ctx.bodies.items, 0);
}

// ============================================================================
// Function Header Parsing & Entry Point Finalization
// ============================================================================

/// Result of parsing `OpFunction` + its `OpFunctionParameter` instructions.
pub struct ParsedFunctionHeader {
    fun_id: Word,
    start_offset: usize,
    function: Function,
    parameters_sampling: std.ArrayListUnmanaged(SamplingFlags),
}

/// Parses `OpFunction` operands and all `OpFunctionParameter` declarations.
/// Mirrors the header section of `Frontend::parse_function`.
pub fn parseFunctionHeader(
    state: *SpvFrontendState,
    module: *const Module,
): SpvParseError!ParsedFunctionHeader {
    const start_offset = state.data_offset;
    state.lookup_expression.clear();
    state.lookup_load_override.clear();
    state.lookup_sampled_image.clear();

    const result_type_id = try state.next();
    const fun_id = try state.next();
    * = try state.next(); // FunctionControl
    const fun_type_id = try state.next();

    const ft = state.lookup_function_type.get(fun_type_id);
    if (ft == null) {
        return state.fail(.InvalidId(fun_type_id));
    }
    if (ft.?.return_type_id != result_type_id) {
        return state.fail(.WrongFunctionResultType(result_type_id));
    }

    const fun_decor = state.takeDecor(fun_id);
    let fun_result: FunctionResult? = null;
    if (state.lookup_void_type == null || state.lookup_void_type.? != result_type_id) {
        const res_ty = state.lookup_type.get(result_type_id);
        if (res_ty == null) {
            return state.fail(.InvalidId(result_type_id));
        }
        fun_result = FunctionResult{
            ty: res_ty.?.handle,
            binding: null,
        };
    }

    let fun = Function.init();
    fun.name = fun_decor.name;
    fun.result = fun_result;
    fun.expressions = try makeExpressionStorage(state, module);

    const param_count = ft.?.parameter_type_ids.items.len;
    let i: usize = 0;
    while (i < param_count) {
        const p_start = state.data_offset;
        const p_inst = try state.nextInst();
        if (p_inst.op != .FunctionParameter || p_inst.wc != 3) {
            return state.fail(.InvalidParameter(p_inst.op));
        }
        const type_id = try state.next();
        const param_id = try state.next();
        const handle = try fun.expressions.append(
            state.allocator,
            .FunctionArgument(u32(i)),
            state.spanFrom(p_start),
        );
        try state.lookup_expression.put(state.allocator, param_id, LookupExpression{
            handle: handle,
            type_id: type_id,
            block_id: 0,
        });

        const ft_again = state.lookup_function_type.get(fun_type_id).?;
        if (type_id != ft_again.parameter_type_ids.items[i]) {
            return state.fail(.WrongFunctionArgumentType(type_id));
        }
        const ty_entry = state.lookup_type.get(type_id);
        if (ty_entry == null) {
            return state.fail(.InvalidId(type_id));
        }
        const p_decor = state.takeDecor(param_id);
        try fun.arguments.append(state.allocator, FunctionArgument{
            name: p_decor.name,
            ty: ty_entry.?.handle,
            binding: null,
        });
        i += 1;
    }

    let parameters_sampling = ManagedVec<SamplingFlags>.init(state.allocator);
    let s_idx: usize = 0;
    while (s_idx < fun.arguments.items.len) {
        try parameters_sampling.push(SamplingFlags.EMPTY);
        s_idx += 1;
    }

    return ParsedFunctionHeader{
        fun_id: fun_id,
        start_offset: start_offset,
        function: fun,
        parameters_sampling: parameters_sampling,
    };
}

/// Finalizes a parsed function after all blocks have been decoded: resolves phis,
/// lowers the CFG into `fun.body`, registers it in `module.functions`, and defers
/// any matching entry point.
pub fn finalizeFunction(
    state: *SpvFrontendState,
    module: *Module,
    header: *ParsedFunctionHeader,
    ctx: *BlockContext,
): SpvParseError!void {
    try finalizePhiNodes(state, ctx);
    header.function.body = try lowerBlockContext(state.allocator, ctx);

    const fun_handle = try module.functions.append(
        state.allocator,
        header.function,
        state.spanFromWithOp(header.start_offset),
    );
    try state.lookup_function.put(state.allocator, header.fun_id, LookupFunction{
        handle: fun_handle,
        parameters_sampling: header.parameters_sampling,
    });
    try state.function_order.append(state.allocator, header.fun_id);

    if (ep := state.lookup_entry_point.remove(header.fun_id)) {
        try state.deferred_entry_points.append(state.allocator, DeferredEntryPoint{
            entry_point: ep,
            function_id: header.fun_id,
        });
    }
}

/// Wraps a SPIR-V entry point function with input argument unpacking, call dispatch,
/// `gl_PerVertex` builtin culling, coordinate-space Y-flip, and output struct packing.
/// Mirrors `Frontend::process_entry_point`.
pub fn processEntryPoint(
    state: *SpvFrontendState,
    module: *Module,
    ep: LookupEntryPoint,
    fun_id: Word,
): SpvParseError!void {
    let function = Function.init();
    function.name = try std.fmt.allocPrint(state.allocator, "{s}_wrap", .{ep.name});

    // 1. Copy inputs from entry point arguments to private global variables
    for (v_id of ep.variable_ids.items) {
        const lvar = state.lookup_variable.get(v_id);
        if (lvar == null) {
            return state.fail(.InvalidId(v_id));
        }
        switch (lvar.?.inner) {
            .Input(arg_val) => {
                const span = module.global_variables.getSpan(lvar.?.handle);
                const arg_expr = try function.expressions.append(
                    state.allocator,
                    .FunctionArgument(u32(function.arguments.items.len)),
                    span,
                );
                const gv_ty = module.global_variables.get(lvar.?.handle).ty;
                let load_expr = arg_expr;
                if (!arg_val.ty.eql(gv_ty)) {
                    let emitter = Emitter.init();
                    emitter.start(&function.expressions);
                    load_expr = try function.expressions.append(
                        state.allocator,
                        .As { expr: arg_expr, target: Scalar.I32 },
                        span,
                    );
                    try emitter.finishInto(state.allocator, &function.expressions, &function.body, span);
                }
                const ptr_expr = try function.expressions.append(
                    state.allocator,
                    .GlobalVariable(lvar.?.handle),
                    span,
                );
                try function.body.push(
                    state.allocator,
                    .Store { pointer: ptr_expr, value: load_expr },
                    span,
                );

                let arg_copy = arg_val;
                if (ep.stage == .Fragment) {
                    if (arg_copy.binding != null) {
                        let b = arg_copy.binding.?;
                        applyDefaultInterpolation(&b, module.types.get(arg_copy.ty).inner);
                        arg_copy.binding = b;
                    }
                }
                try function.arguments.append(state.allocator, arg_copy);
            },
            else => {},
        }
    }

    // 2. Call the wrapped SPIR-V function
    const fake_id: u32 = ~u32(module.entry_points.items.len);
    const dummy_handle = try addCall(state, fake_id, fun_id);
    try function.body.push(
        state.allocator,
        .Call {
            function: dummy_handle,
            arguments: std.ArrayListUnmanaged(Handle(Expression)).empty,
            result: null,
        },
        Span.UNDEFINED,
    );

    // 3. Copy outputs from private globals to entry point return value
    let members = std.ArrayListUnmanaged(StructMember).empty;
    let components = std.ArrayListUnmanaged(Handle(Expression)).empty;
    let next_member_offset: u32 = 0;
    let struct_alignment = Alignment.ONE;

    for (v_id of ep.variable_ids.items) {
        const lvar = state.lookup_variable.get(v_id);
        if (lvar == null) {
            return state.fail(.InvalidId(v_id));
        }
        switch (lvar.?.inner) {
            .Output(out_res) => {
                const span = module.global_variables.getSpan(lvar.?.handle);
                const expr_handle = try function.expressions.append(
                    state.allocator,
                    .GlobalVariable(lvar.?.handle),
                    span,
                );

                const res_ty = module.types.get(out_res.ty);
                switch (res_ty.inner) {
                    .Struct { members: sub_members, span: struct_span } => {
                        // Cull unused gl_PerVertex builtins
                        let culled_any = false;
                        for (sm of sub_members) {
                            if (b := sm.binding) {
                                switch (b) {
                                    .BuiltIn(bi) => {
                                        if (!state.hasGlPerVertexAccess(bi)) {
                                            culled_any = true;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        }

                        let active_members = sub_members;
                        if (culled_any) {
                            let new_mems = try unsafe { state.allocator.alloc(StructMember, sub_members.len) };
                            let mi: usize = 0;
                            while (mi < sub_members.len) {
                                let m = sub_members[mi];
                                if (b := m.binding) {
                                    switch (b) {
                                        .BuiltIn(bi) => {
                                            if (!state.hasGlPerVertexAccess(bi)) {
                                                m.binding = null;
                                            }
                                        },
                                        else => {},
                                    }
                                }
                                new_mems[mi] = m;
                                mi += 1;
                            }
                            module.types.getPtr(out_res.ty).* = Type{
                                name: res_ty.name,
                                inner: .Struct { members: new_mems, span: struct_span },
                            };
                            active_members = new_mems;
                        }

                        let idx: usize = 0;
                        while (idx < active_members.len) {
                            let sm = active_members[idx];
                            if (sm.binding != null) {
                                if (ep.stage == .Vertex) {
                                    let b = sm.binding.?;
                                    applyDefaultInterpolation(&b, module.types.get(sm.ty).inner);
                                    sm.binding = b;
                                }
                                const m_align = Alignment.new(module.types.get(sm.ty).inner.naturalAlignment()) ?? Alignment.FOUR;
                                const m_size = module.types.get(sm.ty).inner.byteSize(&module.types);
                                next_member_offset = m_align.roundUp(next_member_offset);
                                sm.offset = next_member_offset;
                                struct_alignment = struct_alignment.max(m_align);
                                next_member_offset += m_size;
                                try members.append(state.allocator, sm);

                                const acc = try function.expressions.append(
                                    state.allocator,
                                    .AccessIndex { base: expr_handle, index: u32(idx) },
                                    span,
                                );
                                try components.append(state.allocator, acc);
                            }
                            idx += 1;
                        }
                    },
                    else => {
                        let binding = out_res.binding;
                        if (ep.stage == .Vertex && binding != null) {
                            let b = binding.?;
                            applyDefaultInterpolation(&b, res_ty.inner);
                            binding = b;
                        }
                        const m_align = Alignment.new(res_ty.inner.naturalAlignment()) ?? Alignment.FOUR;
                        const m_size = res_ty.inner.byteSize(&module.types);
                        next_member_offset = m_align.roundUp(next_member_offset);
                        try members.append(state.allocator, StructMember{
                            name: null,
                            ty: out_res.ty,
                            binding: binding,
                            offset: next_member_offset,
                        });
                        struct_alignment = struct_alignment.max(m_align);
                        next_member_offset += m_size;
                        try components.append(state.allocator, expr_handle);
                    },
                }
            },
            else => {},
        }
    }

    // 4. Adjust coordinate space (flip Position.y) if enabled
    if (state.options.adjust_coordinate_space) {
        let mi: usize = 0;
        while (mi < members.items.len) {
            const member = members.items[mi];
            let is_pos = false;
            if (b := member.binding) {
                switch (b) {
                    .BuiltIn(bi) => switch (bi) {
                        .Position => {
                            is_pos = true;
                        },
                        else => {},
                    },
                    else => {},
                }
            }
            if (is_pos) {
                let emitter = Emitter.init();
                emitter.start(&function.expressions);
                const global_expr = components.items[mi];
                const span = function.expressions.getSpan(global_expr);
                const access_expr = try function.expressions.append(
                    state.allocator,
                    .AccessIndex { base: global_expr, index: 1 },
                    span,
                );
                const load_expr = try function.expressions.append(
                    state.allocator,
                    .Load { pointer: access_expr },
                    span,
                );
                const neg_expr = try function.expressions.append(
                    state.allocator,
                    .Unary { op: .Negate, expr: load_expr },
                    span,
                );
                try emitter.finishInto(state.allocator, &function.expressions, &function.body, span);
                try function.body.push(
                    state.allocator,
                    .Store { pointer: access_expr, value: neg_expr },
                    span,
                );
            }
            mi += 1;
        }
    }

    // 5. Load all output components and construct return statement
    let emitter = Emitter.init();
    emitter.start(&function.expressions);
    for (*comp of components.items) {
        const span = function.expressions.getSpan(comp.*);
        comp.* = try function.expressions.append(
            state.allocator,
            .Load { pointer: comp.* },
            span,
        );
    }

    if (members.items.len == 1) {
        const member = members.items[0];
        const span = function.expressions.getSpan(components.items[0]);
        try emitter.finishInto(state.allocator, &function.expressions, &function.body, span);
        try function.body.push(
            state.allocator,
            .Return { value: components.items[0] },
            span,
        );
        function.result = FunctionResult{
            ty: member.ty,
            binding: member.binding,
        };
        members.deinit(state.allocator);
        components.deinit(state.allocator);
    } else if (members.items.len > 1) {
        let spans = try unsafe { state.allocator.alloc(Span, components.items.len) };
        defer { unsafe { state.allocator.free(spans); } }
        let si: usize = 0;
        while (si < components.items.len) {
            spans[si] = function.expressions.getSpan(components.items[si]);
            si += 1;
        }
        const total_span = Span.totalSpan(spans);
        const owned_members = try members.toOwnedSlice(state.allocator);
        const owned_comps = try components.toOwnedSlice(state.allocator);
        const ty = try module.types.insert(
            state.allocator,
            Type.unnamed(.Struct {
                members: owned_members,
                span: struct_alignment.roundUp(next_member_offset),
            }),
            total_span,
        );
        const result_expr = try function.expressions.append(
            state.allocator,
            .Compose { ty: ty, components: owned_comps },
            total_span,
        );
        try emitter.finishInto(state.allocator, &function.expressions, &function.body, total_span);
        try function.body.push(
            state.allocator,
            .Return { value: result_expr },
            total_span,
        );
        function.result = FunctionResult{
            ty: ty,
            binding: null,
        };
    } else {
        members.deinit(state.allocator);
        components.deinit(state.allocator);
    }

    try module.entry_points.append(state.allocator, EntryPoint{
        name: ep.name,
        stage: ep.stage,
        early_depth_test: ep.early_depth_test,
        workgroup_size: ep.workgroup_size,
        workgroup_size_overrides: null,
        function: function,
        mesh_info: null,
        task_payload: null,
        incoming_ray_payload: null,
    });
}

// ============================================================================
// SPIR-V Image Instruction Lowering (`image.rs`)
// ============================================================================

/// Resolves the Naga `Handle(Type)` of an image or sampler expression.
/// Mirrors `BlockContext::get_image_expr_ty`.
pub fn getImageExprTy(
    state: *SpvFrontendState,
    ctx: *const BlockContext,
    handle: Handle(Expression),
): SpvParseError!Handle(Type) {
    const expr = ctx.expressions.get(handle);
    let res: Handle(Type)? = null;
    switch (expr) {
        .GlobalVariable(gv_handle) => {
            res = ctx.module.global_variables.get(gv_handle).ty;
        },
        .FunctionArgument(idx) => {
            if (usize(idx) < ctx.arguments.len) {
                res = ctx.arguments[usize(idx)].ty;
            }
        },
        .Access { base } => {
            const base_ty = try getImageExprTy(state, ctx, base);
            switch (ctx.module.types.get(base_ty).inner) {
                .BindingArray { base: elem_ty } => {
                    res = elem_ty;
                },
                else => {
                    res = base_ty;
                },
            }
        },
        else => {},
    }
    if (res == null) {
        return state.fail(.InvalidImageExpression(expr));
    }
    return res.?;
}

/// Extracts image coordinates, optional array index, and optional projection division.
/// Mirrors `naga::front::spv::image::extract_image_coordinates`.
pub fn extractImageCoordinates(
    allocator: std.mem.Allocator,
    image_dim: ImageDimension,
    extra_coord: ExtraCoordinate,
    base: Handle(Expression),
    coordinate_ty: Handle(Type),
    ctx: *BlockContext,
): SpvParseError!ExtractedCoordinates {
    let given_size: VectorSize? = null;
    let kind: ScalarKind = .Float;
    switch (ctx.module.types.get(coordinate_ty).inner) {
        .Scalar(s) => {
            given_size = null;
            kind = s.kind;
        },
        .Vector { size, scalar } => {
            given_size = size;
            kind = scalar.kind;
        },
        else => {
            return error.InvalidVectorType;
        },
    }

    const required_size = image_dim.requiredCoordinateSize();
    let required_ty: Handle(Type)? = null;
    if (req_vs := required_size) {
        required_ty = try ctx.module.types.insert(
            allocator,
            Type.unnamed(.Vector {
                size: req_vs,
                scalar: Scalar{ kind: kind, width: 4 },
            }),
            Span.UNDEFINED,
        );
    }

    const extra_idx: u32 = if (req_vs := required_size) req_vs.asU32() else 1;
    const extra_expr: Expression = .AccessIndex { base: base, index: extra_idx };
    const base_span = ctx.expressions.getSpan(base);

    let out = ExtractedCoordinates{ coordinate: base };
    switch (extra_coord) {
        .ArrayLayer => {
            let extracted: Handle(Expression) = base;
            if (req_vs := required_size) {
                const n = req_vs.asUsize();
                let comps = try unsafe { allocator.alloc(Handle(Expression), n) };
                let idx: u32 = 0;
                while (idx < req_vs.asU32()) {
                    comps[usize(idx)] = try ctx.expressions.append(
                        allocator,
                        .AccessIndex { base: base, index: idx },
                        base_span,
                    );
                    idx += 1;
                }
                extracted = try ctx.expressions.append(
                    allocator,
                    .Compose { ty: required_ty.?, components: comps },
                    base_span,
                );
            } else {
                extracted = try ctx.expressions.append(
                    allocator,
                    .AccessIndex { base: base, index: 0 },
                    base_span,
                );
            }
            const array_index_raw = try ctx.expressions.append(allocator, extra_expr, base_span);
            const array_index = try ctx.expressions.append(
                allocator,
                .As { expr: array_index_raw, target: Scalar.I32 },
                base_span,
            );
            out = ExtractedCoordinates{
                coordinate: extracted,
                array_index: array_index,
                projection: null,
            };
        },
        .Projection => {
            const projection = try ctx.expressions.append(allocator, extra_expr, base_span);
            let divided: Handle(Expression) = base;
            if (req_vs := required_size) {
                const n = req_vs.asUsize();
                let comps = try unsafe { allocator.alloc(Handle(Expression), n) };
                let idx: u32 = 0;
                while (idx < req_vs.asU32()) {
                    const temp = try ctx.expressions.append(
                        allocator,
                        .AccessIndex { base: base, index: idx },
                        base_span,
                    );
                    comps[usize(idx)] = try ctx.expressions.append(
                        allocator,
                        .Binary { op: .Divide, left: temp, right: projection },
                        base_span,
                    );
                    idx += 1;
                }
                divided = try ctx.expressions.append(
                    allocator,
                    .Compose { ty: required_ty.?, components: comps },
                    base_span,
                );
            } else {
                const temp = try ctx.expressions.append(
                    allocator,
                    .AccessIndex { base: base, index: 0 },
                    base_span,
                );
                divided = try ctx.expressions.append(
                    allocator,
                    .Binary { op: .Divide, left: temp, right: projection },
                    base_span,
                );
            }
            out = ExtractedCoordinates{
                coordinate: divided,
                array_index: null,
                projection: projection,
            };
        },
        .Garbage => {
            let sizes_match = false;
            if (gs := given_size) {
                if (rs := required_size) {
                    sizes_match = gs == rs;
                }
            } else {
                sizes_match = required_size == null;
            }
            if (sizes_match) {
                out = ExtractedCoordinates{
                    coordinate: base,
                    array_index: null,
                    projection: null,
                };
            } else {
                const cut_expr: Expression = if (req_vs := required_size)
                    .Swizzle {
                        size: req_vs,
                        vector: base,
                        pattern: SwizzleComponent.XYZW,
                    }
                else
                    .AccessIndex { base: base, index: 0 };
                const cut_handle = try ctx.expressions.append(allocator, cut_expr, base_span);
                out = ExtractedCoordinates{
                    coordinate: cut_handle,
                    array_index: null,
                    projection: null,
                };
            }
        },
    }
    return out;
}

/// Patches a global image or sampler variable to depth / comparison variant when
/// used exclusively for comparison sampling. Returns false on inconsistent usage.
/// Mirrors `naga::front::spv::image::patch_comparison_type`.
pub fn patchComparisonType(
    allocator: std.mem.Allocator,
    flags: SamplingFlags,
    global_var: *GlobalVariable,
    arena: *UniqueArena(Type),
): SpvParseError!bool {
    if (!flags.contains(SamplingFlags.COMPARISON)) {
        return true;
    }
    if (flags.isBoth()) {
        return false;
    }

    const original_ty = arena.get(global_var.ty);
    const original_span = arena.getSpan(global_var.ty);
    let patched_inner: TypeInner? = null;
    switch (original_ty.inner) {
        .Image { dim, arrayed, class: img_class } => {
            switch (img_class) {
                .Sampled { multi } => {
                    patched_inner = .Image {
                        dim: dim,
                        arrayed: arrayed,
                        class: .Depth { multi: multi },
                    };
                },
                else => {},
            }
        },
        .Sampler => {
            patched_inner = .Sampler { comparison: true };
        },
        else => {},
    }

    if (inner := patched_inner) {
        global_var.ty = try arena.insert(
            allocator,
            Type{ name: original_ty.name, inner: inner },
            original_span,
        );
    }
    return true;
}

/// Decodes `OpSampledImage` (couples an image expression and a sampler expression).
/// Mirrors `Frontend::parse_image_couple`.
pub fn parseImageCouple(state: *SpvFrontendState): SpvParseError!void {
    * = try state.next(); // result_type_id
    const result_id = try state.next();
    const image_id = try state.next();
    const sampler_id = try state.next();
    const image_lexp = state.lookup_expression.get(image_id);
    if (image_lexp == null) {
        return state.fail(.InvalidId(image_id));
    }
    const sampler_lexp = state.lookup_expression.get(sampler_id);
    if (sampler_lexp == null) {
        return state.fail(.InvalidId(sampler_id));
    }
    try state.lookup_sampled_image.put(state.allocator, result_id, LookupSampledImage{
        image: image_lexp.?.handle,
        sampler: sampler_lexp.?.handle,
    });
}

/// Decodes `OpImage` (extracts the underlying image handle from an `OpSampledImage`).
/// Mirrors `Frontend::parse_image_uncouple`.
pub fn parseImageUncouple(
    state: *SpvFrontendState,
    block_id: BlockId,
): SpvParseError!void {
    const result_type_id = try state.next();
    const result_id = try state.next();
    const sampled_image_id = try state.next();
    const si = state.lookup_sampled_image.get(sampled_image_id);
    if (si == null) {
        return state.fail(.InvalidId(sampled_image_id));
    }
    try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
        handle: si.?.image,
        type_id: result_type_id,
        block_id: block_id,
    });
}

/// Decodes `OpImageWrite` and returns `Statement.ImageStore`.
/// Mirrors `Frontend::parse_image_write`.
pub fn parseImageWrite(
    state: *SpvFrontendState,
    words_left: u16,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    body_idx: BodyIndex,
): SpvParseError!Statement {
    const image_id = try state.next();
    const coordinate_id = try state.next();
    const value_id = try state.next();

    const image_ops: Word = if (words_left != 0) try state.next() else 0;
    if (image_ops != 0 && words_left > 1) {
        try state.skipWords(words_left - 1);
    }

    const image_lexp = state.lookup_expression.get(image_id);
    if (image_lexp == null) {
        return state.fail(.InvalidId(image_id));
    }
    const image_ty = try getImageExprTy(state, ctx, image_lexp.?.handle);

    const coord_lexp = state.lookup_expression.get(coordinate_id);
    if (coord_lexp == null) {
        return state.fail(.InvalidId(coordinate_id));
    }
    const coord_handle = try getExprHandle(state, coordinate_id, coord_lexp.?, ctx, emitter, block, body_idx);
    const coord_type_entry = state.lookup_type.get(coord_lexp.?.type_id);
    if (coord_type_entry == null) {
        return state.fail(.InvalidId(coord_lexp.?.type_id));
    }

    let extracted = ExtractedCoordinates{ coordinate: coord_handle };
    switch (ctx.module.types.get(image_ty).inner) {
        .Image { dim, arrayed } => {
            const extra: ExtraCoordinate = if (arrayed) .ArrayLayer else .Garbage;
            extracted = try extractImageCoordinates(
                state.allocator,
                dim,
                extra,
                coord_handle,
                coord_type_entry.?.handle,
                ctx,
            );
        },
        else => {
            return state.fail(.InvalidImage(image_ty));
        },
    }

    const value_lexp = state.lookup_expression.get(value_id);
    if (value_lexp == null) {
        return state.fail(.InvalidId(value_id));
    }
    const value_handle = try getExprHandle(state, value_id, value_lexp.?, ctx, emitter, block, body_idx);
    const value_type_entry = state.lookup_type.get(value_lexp.?.type_id);
    if (value_type_entry == null) {
        return state.fail(.InvalidId(value_lexp.?.type_id));
    }
    const value_type = value_type_entry.?.handle;

    // Expand scalar or vec2/vec3 write values to vec4
    let value_patched = value_handle;
    switch (ctx.module.types.get(value_type).inner) {
        .Scalar => {
            value_patched = try ctx.expressions.append(
                state.allocator,
                .Splat { value: value_handle, size: .Quad },
                Span.UNDEFINED,
            );
        },
        .Vector { size } => {
            switch (size) {
                .Bi => {
                    value_patched = try ctx.expressions.append(
                        state.allocator,
                        .Swizzle {
                            size: .Quad,
                            vector: value_handle,
                            pattern: [SwizzleComponent.X, SwizzleComponent.Y, SwizzleComponent.Y, SwizzleComponent.Y],
                        },
                        Span.UNDEFINED,
                    );
                },
                .Tri => {
                    value_patched = try ctx.expressions.append(
                        state.allocator,
                        .Swizzle {
                            size: .Quad,
                            vector: value_handle,
                            pattern: [SwizzleComponent.X, SwizzleComponent.Y, SwizzleComponent.Z, SwizzleComponent.Z],
                        },
                        Span.UNDEFINED,
                    );
                },
                .Quad => {},
            }
        },
        else => {
            return state.fail(.InvalidVectorType(value_type));
        },
    }

    return .ImageStore {
        image: image_lexp.?.handle,
        coordinate: extracted.coordinate,
        array_index: extracted.array_index,
        value: value_patched,
    };
}

/// Decodes `OpImageFetch` and `OpImageRead` into `Expression.ImageLoad`.
/// Mirrors `Frontend::parse_image_load`.
pub fn parseImageLoad(
    state: *SpvFrontendState,
    words_left_in: u16,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const start_offset = state.data_offset;
    const result_type_id = try state.next();
    const result_id = try state.next();
    const image_id = try state.next();
    const coordinate_id = try state.next();

    let words_left = words_left_in;
    let image_ops: u32 = 0;
    if (words_left != 0) {
        words_left -= 1;
        image_ops = try state.next();
    }

    let sample: Handle(Expression)? = null;
    let level: Handle(Expression)? = null;
    while (image_ops != 0) {
        const tz = @ctz(image_ops);
        const bit: u32 = u32(1) << @intCast(tz);
        if (bit == spv.ImageOperands.LOD.bits) {
            const lod_expr = try state.next();
            const lod_lexp = state.lookup_expression.get(lod_expr);
            if (lod_lexp == null) {
                return state.fail(.InvalidId(lod_expr));
            }
            level = try getExprHandle(state, lod_expr, lod_lexp.?, ctx, emitter, block, body_idx);
            if (words_left > 0) {
                words_left -= 1;
            }
        } else if (bit == spv.ImageOperands.SAMPLE.bits) {
            const sample_expr = try state.next();
            const sample_lexp = state.lookup_expression.get(sample_expr);
            if (sample_lexp == null) {
                return state.fail(.InvalidId(sample_expr));
            }
            sample = try getExprHandle(state, sample_expr, sample_lexp.?, ctx, emitter, block, body_idx);
            if (words_left > 0) {
                words_left -= 1;
            }
        } else {
            try state.skipWords(words_left);
            break;
        }
        image_ops ^= bit;
    }

    const image_lexp = state.lookup_expression.get(image_id);
    if (image_lexp == null) {
        return state.fail(.InvalidId(image_id));
    }
    const image_ty = try getImageExprTy(state, ctx, image_lexp.?.handle);

    const coord_lexp = state.lookup_expression.get(coordinate_id);
    if (coord_lexp == null) {
        return state.fail(.InvalidId(coordinate_id));
    }
    const coord_handle = try getExprHandle(state, coordinate_id, coord_lexp.?, ctx, emitter, block, body_idx);
    const coord_type_entry = state.lookup_type.get(coord_lexp.?.type_id);
    if (coord_type_entry == null) {
        return state.fail(.InvalidId(coord_lexp.?.type_id));
    }

    let extracted = ExtractedCoordinates{ coordinate: coord_handle };
    let is_depth = false;
    switch (ctx.module.types.get(image_ty).inner) {
        .Image { dim, arrayed, class: img_class } => {
            const extra: ExtraCoordinate = if (arrayed) .ArrayLayer else .Garbage;
            extracted = try extractImageCoordinates(
                state.allocator,
                dim,
                extra,
                coord_handle,
                coord_type_entry.?.handle,
                ctx,
            );
            is_depth = img_class.isDepth();
        },
        else => {
            return state.fail(.InvalidImage(image_ty));
        },
    }

    const span = state.spanFromWithOp(start_offset);
    const load_handle = try ctx.expressions.append(
        state.allocator,
        .ImageLoad {
            image: image_lexp.?.handle,
            coordinate: extracted.coordinate,
            array_index: extracted.array_index,
            sample: sample,
            level: level,
        },
        span,
    );

    let final_handle = load_handle;
    if (is_depth) {
        const res_ty = state.lookup_type.get(result_type_id);
        if (res_ty == null) {
            return state.fail(.InvalidId(result_type_id));
        }
        switch (ctx.module.types.get(res_ty.?.handle).inner) {
            .Vector { size } => {
                final_handle = try ctx.expressions.append(
                    state.allocator,
                    .Splat { size: size, value: load_handle },
                    span,
                );
            },
            else => {},
        }
    }

    try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
        handle: final_handle,
        type_id: result_type_id,
        block_id: block_id,
    });
}

/// Records `sampling_bit` on an image or sampler expression (global, function parameter,
/// or binding array access) and returns its resolved Naga `Handle(Type)`.
fn recordSamplingUsage(
    state: *SpvFrontendState,
    ctx: *BlockContext,
    expr_handle: Handle(Expression),
    sampling_bit: SamplingFlags,
): SpvParseError!Handle(Type) {
    const expr = ctx.expressions.get(expr_handle);
    let res: Handle(Type)? = null;
    switch (expr) {
        .GlobalVariable(gv_handle) => {
            if (flags_ptr := state.handle_sampling.getPtr(gv_handle.raw())) {
                flags_ptr.insert(sampling_bit);
            }
            res = ctx.module.global_variables.get(gv_handle).ty;
        },
        .FunctionArgument(idx) => {
            if (usize(idx) < ctx.arguments.len) {
                ctx.parameter_sampling[usize(idx)].insert(sampling_bit);
                res = ctx.arguments[usize(idx)].ty;
            }
        },
        .Access { base } => {
            const base_expr = ctx.expressions.get(base);
            switch (base_expr) {
                .GlobalVariable(gv_handle) => {
                    if (flags_ptr := state.handle_sampling.getPtr(gv_handle.raw())) {
                        flags_ptr.insert(sampling_bit);
                    }
                    const gv_ty = ctx.module.global_variables.get(gv_handle).ty;
                    switch (ctx.module.types.get(gv_ty).inner) {
                        .BindingArray { base: elem_ty } => {
                            res = elem_ty;
                        },
                        else => {},
                    }
                },
                else => {},
            }
        },
        else => {},
    }
    if (res == null) {
        return state.fail(.InvalidGlobalVar(expr));
    }
    return res.?;
}

/// Decodes `OpImageSample*`, `OpImageGather`, and `OpImageDrefGather` into `Expression.ImageSample`.
/// Mirrors `Frontend::parse_image_sample`.
pub fn parseImageSample(
    state: *SpvFrontendState,
    words_left_in: u16,
    options: SamplingOptions,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const start_offset = state.data_offset;
    const result_type_id = try state.next();
    const result_id = try state.next();
    const sampled_image_id = try state.next();
    const coordinate_id = try state.next();

    let component_id: Word? = null;
    let dref_id: Word? = null;
    if (options.compare) {
        dref_id = try state.next();
    } else if (options.gather) {
        component_id = try state.next();
    }
    const span = state.spanFromWithOp(start_offset);

    let words_left = words_left_in;
    let image_ops: u32 = 0;
    if (words_left != 0) {
        words_left -= 1;
        image_ops = try state.next();
    }

    let level: SampleLevel = .Auto;
    let offset: Handle(Expression)? = null;

    while (image_ops != 0) {
        const tz = @ctz(image_ops);
        const bit: u32 = u32(1) << @intCast(tz);
        if (bit == spv.ImageOperands.BIAS.bits) {
            const bias_expr = try state.next();
            const bias_lexp = state.lookup_expression.get(bias_expr);
            if (bias_lexp == null) {
                return state.fail(.InvalidId(bias_expr));
            }
            const bias_handle = try getExprHandle(state, bias_expr, bias_lexp.?, ctx, emitter, block, body_idx);
            level = .Bias(bias_handle);
            if (words_left > 0) {
                words_left -= 1;
            }
        } else if (bit == spv.ImageOperands.LOD.bits) {
            const lod_expr = try state.next();
            const lod_lexp = state.lookup_expression.get(lod_expr);
            if (lod_lexp == null) {
                return state.fail(.InvalidId(lod_expr));
            }
            const lod_handle = try getExprHandle(state, lod_expr, lod_lexp.?, ctx, emitter, block, body_idx);

            let is_depth_image = false;
            if (si_tmp := state.lookup_sampled_image.get(sampled_image_id)) {
                const img_ty = try getImageExprTy(state, ctx, si_tmp.image);
                switch (ctx.module.types.get(img_ty).inner) {
                    .Image { class: img_class } => {
                        is_depth_image = img_class.isDepth();
                    },
                    else => {},
                }
            }

            if (options.compare) {
                level = .Zero;
            } else if (is_depth_image) {
                const s32_lod = try ctx.expressions.append(
                    state.allocator,
                    .As { expr: lod_handle, target: Scalar.I32 },
                    span,
                );
                level = .Exact(s32_lod);
            } else {
                level = .Exact(lod_handle);
            }
            if (words_left > 0) {
                words_left -= 1;
            }
        } else if (bit == spv.ImageOperands.GRAD.bits) {
            const gx_expr = try state.next();
            const gx_lexp = state.lookup_expression.get(gx_expr);
            if (gx_lexp == null) {
                return state.fail(.InvalidId(gx_expr));
            }
            const gx_handle = try getExprHandle(state, gx_expr, gx_lexp.?, ctx, emitter, block, body_idx);

            const gy_expr = try state.next();
            const gy_lexp = state.lookup_expression.get(gy_expr);
            if (gy_lexp == null) {
                return state.fail(.InvalidId(gy_expr));
            }
            const gy_handle = try getExprHandle(state, gy_expr, gy_lexp.?, ctx, emitter, block, body_idx);

            if (options.compare) {
                level = .Zero;
            } else {
                level = .Gradient { x: gx_handle, y: gy_handle };
            }
            if (words_left >= 2) {
                words_left -= 2;
            } else {
                words_left = 0;
            }
        } else if (bit == spv.ImageOperands.CONST_OFFSET.bits) {
            const off_expr = try state.next();
            const off_lexp = state.lookup_expression.get(off_expr);
            if (off_lexp == null) {
                return state.fail(.InvalidId(off_expr));
            }
            offset = try getExprHandle(state, off_expr, off_lexp.?, ctx, emitter, block, body_idx);
            if (words_left > 0) {
                words_left -= 1;
            }
        } else {
            try state.skipWords(words_left);
            break;
        }
        image_ops ^= bit;
    }

    const si_opt = state.lookup_sampled_image.get(sampled_image_id);
    if (si_opt == null) {
        return state.fail(.InvalidId(sampled_image_id));
    }
    const si = si_opt.?;

    const coord_lexp = state.lookup_expression.get(coordinate_id);
    if (coord_lexp == null) {
        return state.fail(.InvalidId(coordinate_id));
    }
    const coord_handle = try getExprHandle(state, coordinate_id, coord_lexp.?, ctx, emitter, block, body_idx);
    const coord_type_entry = state.lookup_type.get(coord_lexp.?.type_id);
    if (coord_type_entry == null) {
        return state.fail(.InvalidId(coord_lexp.?.type_id));
    }

    // Resolve optional gather swizzle component
    let gather: SwizzleComponent? = null;
    if (options.gather) {
        level = .Zero;
        if (cid := component_id) {
            const comp_lexp = state.lookup_expression.get(cid);
            if (comp_lexp == null) {
                return state.fail(.InvalidId(cid));
            }
            const comp_val = evalConstU32(comp_lexp.?.handle, ctx.expressions, ctx.module);
            if (comp_val == null) {
                return state.fail(.InvalidOperand);
            }
            const sw = SwizzleComponent.fromIndex(usize(comp_val.?));
            if (sw == null) {
                return state.fail(.InvalidOperand);
            }
            gather = sw;
        } else {
            gather = .X;
        }
    }

    const sampling_bit = if (options.compare) SamplingFlags.COMPARISON else SamplingFlags.REGULAR;
    const image_ty = try recordSamplingUsage(state, ctx, si.image, sampling_bit);
    * = try recordSamplingUsage(state, ctx, si.sampler, sampling_bit);

    let extracted = ExtractedCoordinates{ coordinate: coord_handle };
    let depth_ref: Handle(Expression)? = null;
    let is_depth = false;

    switch (ctx.module.types.get(image_ty).inner) {
        .Image { dim, arrayed, class: img_class } => {
            const extra: ExtraCoordinate = if (options.project)
                .Projection
            else if (arrayed)
                .ArrayLayer
            else
                .Garbage;
            extracted = try extractImageCoordinates(
                state.allocator,
                dim,
                extra,
                coord_handle,
                coord_type_entry.?.handle,
                ctx,
            );
            is_depth = img_class.isDepth();

            if (did := dref_id) {
                const dref_lexp = state.lookup_expression.get(did);
                if (dref_lexp == null) {
                    return state.fail(.InvalidId(did));
                }
                let dref_expr = try getExprHandle(state, did, dref_lexp.?, ctx, emitter, block, body_idx);
                if (options.project) {
                    const req_size = dim.requiredCoordinateSize();
                    const proj_idx: u32 = if (rs := req_size) rs.asU32() else 1;
                    const right = try ctx.expressions.append(
                        state.allocator,
                        .AccessIndex { base: coord_handle, index: proj_idx },
                        Span.UNDEFINED,
                    );
                    dref_expr = try ctx.expressions.append(
                        state.allocator,
                        .Binary { op: .Divide, left: dref_expr, right: right },
                        Span.UNDEFINED,
                    );
                }
                depth_ref = dref_expr;
            }
        },
        else => {
            return state.fail(.InvalidImage(image_ty));
        },
    }

    const sample_handle = try ctx.expressions.append(
        state.allocator,
        .ImageSample {
            image: si.image,
            sampler: si.sampler,
            gather: gather,
            coordinate: extracted.coordinate,
            array_index: extracted.array_index,
            offset: offset,
            level: level,
            depth_ref: depth_ref,
            clamp_to_edge: false,
        },
        span,
    );

    let final_handle = sample_handle;
    if (is_depth && depth_ref == null) {
        final_handle = try ctx.expressions.append(
            state.allocator,
            .Splat { size: .Quad, value: sample_handle },
            span,
        );
    }

    try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
        handle: final_handle,
        type_id: result_type_id,
        block_id: block_id,
    });
}

/// Decodes `OpImageQuerySize` and `OpImageQuerySizeLod` into `Expression.ImageQuery`.
/// Mirrors `Frontend::parse_image_query_size`.
pub fn parseImageQuerySize(
    state: *SpvFrontendState,
    at_level: bool,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const start_offset = state.data_offset;
    const result_type_id = try state.next();
    const result_id = try state.next();
    const image_id = try state.next();

    let level: Handle(Expression)? = null;
    if (at_level) {
        const level_id = try state.next();
        const level_lexp = state.lookup_expression.get(level_id);
        if (level_lexp == null) {
            return state.fail(.InvalidId(level_id));
        }
        level = try getExprHandle(state, level_id, level_lexp.?, ctx, emitter, block, body_idx);
    }

    const image_lexp = state.lookup_expression.get(image_id);
    if (image_lexp == null) {
        return state.fail(.InvalidId(image_id));
    }
    const span = state.spanFromWithOp(start_offset);

    let expr: Expression = .ImageQuery {
        image: image_lexp.?.handle,
        query: .Size { level: level },
    };

    const res_ty_entry = state.lookup_type.get(result_type_id);
    if (res_ty_entry == null) {
        return state.fail(.InvalidId(result_type_id));
    }
    const maybe_kind = ctx.module.types.get(res_ty_entry.?.handle).inner.scalarKind();
    if (maybe_kind != null && maybe_kind.? == .Sint) {
        const inner_handle = try ctx.expressions.append(state.allocator, expr, span);
        expr = .As { expr: inner_handle, target: Scalar.I32 };
    }

    const handle = try ctx.expressions.append(state.allocator, expr, span);
    try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
        handle: handle,
        type_id: result_type_id,
        block_id: block_id,
    });
}

/// Decodes `OpImageQueryLevels` and `OpImageQuerySamples` into `Expression.ImageQuery`.
/// Mirrors `Frontend::parse_image_query_other`.
pub fn parseImageQueryOther(
    state: *SpvFrontendState,
    query: ImageQuery,
    ctx: *BlockContext,
    block_id: BlockId,
): SpvParseError!void {
    const start_offset = state.data_offset;
    const result_type_id = try state.next();
    const result_id = try state.next();
    const image_id = try state.next();

    const image_lexp = state.lookup_expression.get(image_id);
    if (image_lexp == null) {
        return state.fail(.InvalidId(image_id));
    }
    const span = state.spanFromWithOp(start_offset);

    let expr: Expression = .ImageQuery {
        image: image_lexp.?.handle,
        query: query,
    };

    const res_ty_entry = state.lookup_type.get(result_type_id);
    if (res_ty_entry == null) {
        return state.fail(.InvalidId(result_type_id));
    }
    const maybe_kind = ctx.module.types.get(res_ty_entry.?.handle).inner.scalarKind();
    if (maybe_kind != null && maybe_kind.? == .Sint) {
        const inner_handle = try ctx.expressions.append(state.allocator, expr, span);
        expr = .As { expr: inner_handle, target: Scalar.I32 };
    }

    const handle = try ctx.expressions.append(state.allocator, expr, span);
    try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
        handle: handle,
        type_id: result_type_id,
        block_id: block_id,
    });
}
