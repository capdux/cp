// SPIR-V Frontend basic-block instruction decoder & IR lowerer (`nextBlock`).
// Ported from `naga-31.0.1/src/front/spv/next_block.rs`.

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
    StructMember,
} from "./ir_types.cp";
import {
    Literal,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    ImageQuery,
    SwizzleComponent,
    Direction,
    GatherMode,
    SubgroupOperation,
    CollectiveOperation,
    BallotFindBitOrder,
    Expression,
} from "./ir_expr.cp";
import {
    Barrier,
    Block,
    Statement,
    Function,
    Module,
} from "./ir_stmt.cp";
import { Emitter } from "./proc_emitter.cp";
const spv = @import("./back_spv_defs.cp");
import {
    Word,
    BlockId,
    BodyIndex,
    SpvParseError,
    Error,
    Instruction,
    SamplingOptions,
    LookupExpression,
    LookupLoadOverride,
    TypeMemberKey,
    SwitchTargetGroup,
    MergeInstruction,
    PhiIncoming,
    PhiExpression,
    BlockContext,
    SpvFrontendState,
    glslStd450FromWord,
    mapBinaryOperator,
    mapUnaryOperator,
    mapRelationalFun,
    mapBarrierSemantics,
    mapGroupOperation,
    mapGlslStd450Math,
    mapDerivativeOp,
    mapAtomicOp,
    evalConstU32,
    extractScalar,
    makeIndexLiteral,
} from "./front_spv_types.cp";
import {
    getExprHandle,
    addCall,
    resolveBodyForLabel,
    handleSelectionMerge,
    handleLoopMerge,
    consumeBranch,
    consumeBranchConditional,
    consumeSwitch,
    parseImageCouple,
    parseImageUncouple,
    parseImageWrite,
    parseImageLoad,
    parseImageSample,
    parseImageQuerySize,
    parseImageQueryOther,
} from "./front_spv_function.cp";

// ============================================================================
// Block Helper Functions
// ============================================================================

/// Looks up a SPIR-V expression ID and spills it if defined outside `body_idx`.
fn resolveExpr(
    state: *SpvFrontendState,
    id: u32,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    body_idx: BodyIndex,
): SpvParseError!Handle(Expression) {
    const lexp = state.lookup_expression.get(id);
    if (lexp == null) {
        return state.fail(.InvalidId(id));
    }
    return try getExprHandle(state, id, lexp.?, ctx, emitter, block, body_idx);
}

/// Inserts a newly constructed expression into `ctx.expressions` and `state.lookup_expression`.
fn registerExpr(
    state: *SpvFrontendState,
    ctx: *BlockContext,
    result_id: u32,
    result_type_id: u32,
    block_id: BlockId,
    expr: Expression,
    span: Span,
): SpvParseError!Handle(Expression) {
    const handle = try ctx.expressions.append(state.allocator, expr, span);
    try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
        handle: handle,
        type_id: result_type_id,
        block_id: block_id,
    });
    return handle;
}

/// Returns the `Handle(Type)` for a SPIR-V type ID or fails with `InvalidId`.
fn resolveType(state: *SpvFrontendState, type_id: u32): SpvParseError!Handle(Type) {
    const lt = state.lookup_type.get(type_id);
    if (lt == null) {
        return state.fail(.InvalidId(type_id));
    }
    return lt.?.handle;
}

/// Records an atomic access on the root global variable of a pointer expression.
fn recordAtomicPointer(
    state: *SpvFrontendState,
    ctx: *const BlockContext,
    ptr_handle: Handle(Expression),
): SpvParseError!void {
    let cur = ptr_handle;
    let depth: u32 = 0;
    let done = false;
    while (depth < 32 and !done) {
        const expr = ctx.expressions.get(cur);
        switch (expr) {
            .GlobalVariable(gv_handle) => {
                try state.upgrade_atomics.insert(state.allocator, gv_handle);
                done = true;
            },
            .Access { base } => {
                cur = base;
            },
            .AccessIndex { base } => {
                cur = base;
            },
            else => {
                done = true;
            },
        }
        depth += 1;
    }
}

/// Strips any trailing memory access operands from `OpLoad` / `OpStore` / `OpCopyMemory`.
fn skipMemoryOperands(state: *SpvFrontendState, words_left: u16): SpvParseError!void {
    if (words_left > 0) {
        try state.skipWords(words_left);
    }
}

// ============================================================================
// Memory, Variable, Load, Store, and AccessChain Instructions
// ============================================================================

/// Decodes `OpVariable` (function-scope local variable).
fn parseOpVariable(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const extra = try state.nextInstExpectAtLeast(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    * = try state.next(); // storage_class (must be Function)

    let init_handle: Handle(Expression)? = null;
    if (extra > 0) {
        const init_id = try state.next();
        init_handle = try resolveExpr(state, init_id, ctx, emitter, block, body_idx);
        if (extra > 1) {
            try state.skipWords(extra - 1);
        }
    }

    const ptr_lt = state.lookup_type.get(result_type_id);
    if (ptr_lt == null) {
        return state.fail(.InvalidId(result_type_id));
    }
    const base_ty: Handle(Type) = switch (ctx.module.types.get(ptr_lt.?.handle).inner) {
        .Pointer { base } => base,
        else => ptr_lt.?.handle,
    };

    const decor = state.takeDecor(result_id);
    const span = state.spanFromWithOp(start_offset);
    const local_handle = try ctx.local_arena.append(
        state.allocator,
        LocalVariable{
            name: decor.name,
            ty: base_ty,
            init: init_handle,
        },
        span,
    );

    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    * = try registerExpr(state, ctx, result_id, result_type_id, block_id, .LocalVariable(local_handle), span);
    emitter.start(ctx.expressions);
}

/// Decodes `OpLoad`, handling row-major matrix load overrides.
fn parseOpLoad(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const extra = try state.nextInstExpectAtLeast(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const pointer_id = try state.next();
    try skipMemoryOperands(state, extra);

    const span = state.spanFromWithOp(start_offset);

    // Check for pre-transposed row-major matrix load override
    if (override := state.lookup_load_override.get(pointer_id)) {
        switch (override) {
            .Loaded(loaded_handle) => {
                try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
                    handle: loaded_handle,
                    type_id: result_type_id,
                    block_id: block_id,
                });
                return;
            },
            .Pending => {},
        }
    }

    const ptr_handle = try resolveExpr(state, pointer_id, ctx, emitter, block, body_idx);
    const res_ty = try resolveType(state, result_type_id);

    // Opaque handles (Image, Sampler, BindingArray) are not loaded in Naga IR
    const is_handle_ty = switch (ctx.module.types.get(res_ty).inner) {
        .Image | .Sampler | .BindingArray => true,
        else => false,
    };
    if (is_handle_ty) {
        try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
            handle: ptr_handle,
            type_id: result_type_id,
            block_id: block_id,
        });
        return;
    }

    * = try registerExpr(state, ctx, result_id, result_type_id, block_id, .Load { pointer: ptr_handle }, span);
}

/// Decodes `OpStore`.
fn parseOpStore(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    body_idx: BodyIndex,
): SpvParseError!void {
    const extra = try state.nextInstExpectAtLeast(inst, 3);
    const pointer_id = try state.next();
    const value_id = try state.next();
    try skipMemoryOperands(state, extra);

    const ptr_handle = try resolveExpr(state, pointer_id, ctx, emitter, block, body_idx);
    const val_handle = try resolveExpr(state, value_id, ctx, emitter, block, body_idx);
    const span = state.spanFromWithOp(start_offset);

    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    try block.push(state.allocator, .Store { pointer: ptr_handle, value: val_handle }, span);
    emitter.start(ctx.expressions);
}

/// Decodes `OpCopyMemory` by loading from source and storing to target.
fn parseOpCopyMemory(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    body_idx: BodyIndex,
): SpvParseError!void {
    const extra = try state.nextInstExpectAtLeast(inst, 3);
    const target_id = try state.next();
    const source_id = try state.next();
    try skipMemoryOperands(state, extra);

    const target_handle = try resolveExpr(state, target_id, ctx, emitter, block, body_idx);
    const source_handle = try resolveExpr(state, source_id, ctx, emitter, block, body_idx);
    const span = state.spanFromWithOp(start_offset);

    const load_val = try ctx.expressions.append(state.allocator, .Load { pointer: source_handle }, span);
    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    try block.push(state.allocator, .Store { pointer: target_handle, value: load_val }, span);
    emitter.start(ctx.expressions);
}

/// Decodes `OpAccessChain` / `OpInBoundsAccessChain`, walking composite pointer paths,
/// tracking `gl_PerVertex` builtin accesses and row-major matrix transpositions.
fn parseOpAccessChain(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const index_count = try state.nextInstExpectAtLeast(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const base_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const base_lexp = state.lookup_expression.get(base_id);
    if (base_lexp == null) {
        return state.fail(.InvalidId(base_id));
    }
    let cur_handle = try getExprHandle(state, base_id, base_lexp.?, ctx, emitter, block, body_idx);
    let cur_type_id = base_lexp.?.type_id;

    // Dereference pointer type to get the composite type
    if (lt := state.lookup_type.get(cur_type_id)) {
        if (bid := lt.base_id) {
            cur_type_id = bid;
        }
    }

    let row_major_override: LookupLoadOverride? = state.lookup_load_override.get(base_id);
    let i: u16 = 0;
    while (i < index_count) {
        const idx_id = try state.next();
        const idx_lexp = state.lookup_expression.get(idx_id);
        if (idx_lexp == null) {
            return state.fail(.InvalidId(idx_id));
        }
        const idx_handle = try getExprHandle(state, idx_id, idx_lexp.?, ctx, emitter, block, body_idx);
        const const_idx = evalConstU32(idx_handle, ctx.expressions, ctx.module);

        const cur_ty_entry = state.lookup_type.get(cur_type_id);
        if (cur_ty_entry == null) {
            return state.fail(.InvalidAccessType(cur_type_id));
        }
        const cur_ty_handle = cur_ty_entry.?.handle;
        const cur_inner = ctx.module.types.get(cur_ty_handle).inner;

        switch (cur_inner) {
            .Struct { members } => {
                if (const_idx == null || usize(const_idx.?) >= members.len) {
                    return state.fail(.InvalidAccessIndex(idx_id));
                }
                const m_idx = const_idx.?;
                const member = members[usize(m_idx)];

                // Record gl_PerVertex builtin access if applicable
                if (b := member.binding) {
                    switch (b) {
                        .BuiltIn(bi) => {
                            try state.recordGlPerVertexAccess(bi);
                        },
                        else => {},
                    }
                }

                cur_handle = try ctx.expressions.append(
                    state.allocator,
                    .AccessIndex { base: cur_handle, index: m_idx },
                    span,
                );

                // Check member metadata for type ID & row-major flag
                const mkey = TypeMemberKey.from(cur_ty_handle, m_idx);
                if (lm := state.lookup_member.get(mkey)) {
                    cur_type_id = lm.type_id;
                    if (lm.row_major) {
                        const mat_ty = try resolveType(state, lm.type_id);
                        switch (ctx.module.types.get(mat_ty).inner) {
                            .Matrix => {
                                const loaded = try ctx.expressions.append(
                                    state.allocator,
                                    .Load { pointer: cur_handle },
                                    span,
                                );
                                const transposed = try ctx.expressions.append(
                                    state.allocator,
                                    .Math {
                                        fun: .Transpose,
                                        arg: loaded,
                                        arg1: null,
                                        arg2: null,
                                        arg3: null,
                                    },
                                    span,
                                );
                                row_major_override = .Loaded(transposed);
                            },
                            else => {
                                row_major_override = .Pending;
                            },
                        }
                    }
                }
            },
            .Array | .BindingArray | .Vector | .Matrix => {
                if (cidx := const_idx) {
                    cur_handle = try ctx.expressions.append(
                        state.allocator,
                        .AccessIndex { base: cur_handle, index: cidx },
                        span,
                    );
                } else {
                    cur_handle = try ctx.expressions.append(
                        state.allocator,
                        .Access { base: cur_handle, index: idx_handle },
                        span,
                    );
                }

                if (ov := row_major_override) {
                    switch (ov) {
                        .Loaded(mat_expr) => {
                            const sub_expr: Expression = if (cidx := const_idx)
                                .AccessIndex { base: mat_expr, index: cidx }
                            else
                                .Access { base: mat_expr, index: idx_handle };
                            const sub_h = try ctx.expressions.append(state.allocator, sub_expr, span);
                            row_major_override = .Loaded(sub_h);
                        },
                        .Pending => {
                            if (bid := cur_ty_entry.?.base_id) {
                                const elem_ty = try resolveType(state, bid);
                                switch (ctx.module.types.get(elem_ty).inner) {
                                    .Matrix => {
                                        const loaded = try ctx.expressions.append(
                                            state.allocator,
                                            .Load { pointer: cur_handle },
                                            span,
                                        );
                                        const transposed = try ctx.expressions.append(
                                            state.allocator,
                                            .Math {
                                                fun: .Transpose,
                                                arg: loaded,
                                                arg1: null,
                                                arg2: null,
                                                arg3: null,
                                            },
                                            span,
                                        );
                                        row_major_override = .Loaded(transposed);
                                    },
                                    else => {},
                                }
                            }
                        },
                    }
                }

                if (bid := cur_ty_entry.?.base_id) {
                    cur_type_id = bid;
                }
            },
            else => {
                return state.fail(.InvalidAccessType(cur_type_id));
            },
        }
        i += 1;
    }

    if (ov := row_major_override) {
        try state.lookup_load_override.put(state.allocator, result_id, ov);
    }

    try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
        handle: cur_handle,
        type_id: result_type_id,
        block_id: block_id,
    });
}

/// Decodes `OpArrayLength` (runtime array length on a struct member pointer).
fn parseOpArrayLength(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 5);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const struct_ptr_id = try state.next();
    const member_idx = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const struct_ptr = try resolveExpr(state, struct_ptr_id, ctx, emitter, block, body_idx);
    const member_ptr = try ctx.expressions.append(
        state.allocator,
        .AccessIndex { base: struct_ptr, index: member_idx },
        span,
    );
    * = try registerExpr(state, ctx, result_id, result_type_id, block_id, .ArrayLength(member_ptr), span);
}

// ============================================================================
// Composite, Vector, Matrix & Conversion Instructions
// ============================================================================

/// Decodes `OpVectorShuffle`.
fn parseOpVectorShuffle(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const comp_count = try state.nextInstExpectAtLeast(inst, 5);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const v1_id = try state.next();
    const v2_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const v1_lexp = state.lookup_expression.get(v1_id);
    if (v1_lexp == null) {
        return state.fail(.InvalidId(v1_id));
    }
    const v1_handle = try getExprHandle(state, v1_id, v1_lexp.?, ctx, emitter, block, body_idx);
    const v2_handle = try resolveExpr(state, v2_id, ctx, emitter, block, body_idx);

    const v1_ty = try resolveType(state, v1_lexp.?.type_id);
    const v1_len: u32 = switch (ctx.module.types.get(v1_ty).inner) {
        .Vector { size } => size.asU32(),
        else => 1,
    };

    const res_ty = try resolveType(state, result_type_id);

    // Check if all components come from v1 (pure Swizzle optimization)
    let raw_indices: [4]u32 = [0, 0, 0, 0];
    let all_from_v1 = comp_count >= 2 && comp_count <= 4;
    let ci: u16 = 0;
    while (ci < comp_count) {
        const idx = try state.next();
        if (ci < 4) {
            raw_indices[usize(ci)] = idx;
        }
        if (idx >= v1_len) {
            all_from_v1 = false;
        }
        ci += 1;
    }

    if (all_from_v1) {
        const vs = VectorSize.fromU32(u32(comp_count));
        if (vs != null) {
            let pattern = SwizzleComponent.XYZW;
            let pi: usize = 0;
            while (pi < usize(comp_count)) {
                pattern[pi] = SwizzleComponent.fromIndex(usize(raw_indices[pi])) ?? .X;
                pi += 1;
            }
            * = try registerExpr(
                state,
                ctx,
                result_id,
                result_type_id,
                block_id,
                .Swizzle { size: vs.?, vector: v1_handle, pattern: pattern },
                span,
            );
            return;
        }
    }

    // General case: build Compose from v1 and v2 elements
    let comps = try unsafe { state.allocator.alloc(Handle(Expression), usize(comp_count)) };
    let k: usize = 0;
    while (k < usize(comp_count)) {
        const idx = if (k < 4) raw_indices[k] else 0;
        if (idx < v1_len) {
            comps[k] = try ctx.expressions.append(
                state.allocator,
                .AccessIndex { base: v1_handle, index: idx },
                span,
            );
        } else {
            comps[k] = try ctx.expressions.append(
                state.allocator,
                .AccessIndex { base: v2_handle, index: idx - v1_len },
                span,
            );
        }
        k += 1;
    }

    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Compose { ty: res_ty, components: comps },
        span,
    );
}

/// Decodes `OpVectorExtractDynamic`.
fn parseOpVectorExtractDynamic(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 5);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const vec_id = try state.next();
    const idx_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const vec_h = try resolveExpr(state, vec_id, ctx, emitter, block, body_idx);
    const idx_h = try resolveExpr(state, idx_id, ctx, emitter, block, body_idx);
    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Access { base: vec_h, index: idx_h },
        span,
    );
}

/// Decodes `OpVectorInsertDynamic` by spilling vector to a local variable and updating element.
fn parseOpVectorInsertDynamic(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 6);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const vec_id = try state.next();
    const comp_id = try state.next();
    const idx_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const vec_h = try resolveExpr(state, vec_id, ctx, emitter, block, body_idx);
    const comp_h = try resolveExpr(state, comp_id, ctx, emitter, block, body_idx);
    const idx_h = try resolveExpr(state, idx_id, ctx, emitter, block, body_idx);
    const res_ty = try resolveType(state, result_type_id);

    const local = try ctx.local_arena.append(
        state.allocator,
        LocalVariable{ name: null, ty: res_ty, init: null },
        span,
    );
    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    const ptr = try ctx.expressions.append(state.allocator, .LocalVariable(local), span);
    try block.push(state.allocator, .Store { pointer: ptr, value: vec_h }, span);
    emitter.start(ctx.expressions);
    const elem_ptr = try ctx.expressions.append(state.allocator, .Access { base: ptr, index: idx_h }, span);
    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    try block.push(state.allocator, .Store { pointer: elem_ptr, value: comp_h }, span);
    emitter.start(ctx.expressions);
    * = try registerExpr(state, ctx, result_id, result_type_id, block_id, .Load { pointer: ptr }, span);
}

/// Decodes `OpCompositeConstruct`.
fn parseOpCompositeConstruct(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const comp_count = try state.nextInstExpectAtLeast(inst, 3);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const res_ty = try resolveType(state, result_type_id);
    let comps = try unsafe { state.allocator.alloc(Handle(Expression), usize(comp_count)) };
    let i: usize = 0;
    while (i < usize(comp_count)) {
        const cid = try state.next();
        comps[i] = try resolveExpr(state, cid, ctx, emitter, block, body_idx);
        i += 1;
    }

    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Compose { ty: res_ty, components: comps },
        span,
    );
}

/// Decodes `OpCompositeExtract`.
fn parseOpCompositeExtract(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const index_count = try state.nextInstExpectAtLeast(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const base_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    let cur = try resolveExpr(state, base_id, ctx, emitter, block, body_idx);
    let i: u16 = 0;
    while (i < index_count) {
        const idx = try state.next();
        cur = try ctx.expressions.append(
            state.allocator,
            .AccessIndex { base: cur, index: idx },
            span,
        );
        i += 1;
    }

    try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
        handle: cur,
        type_id: result_type_id,
        block_id: block_id,
    });
}

/// Decodes `OpCompositeInsert` by copying to a temporary local, storing the element, and reloading.
fn parseOpCompositeInsert(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const index_count = try state.nextInstExpectAtLeast(inst, 5);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const obj_id = try state.next();
    const comp_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const obj_h = try resolveExpr(state, obj_id, ctx, emitter, block, body_idx);
    const comp_h = try resolveExpr(state, comp_id, ctx, emitter, block, body_idx);
    const res_ty = try resolveType(state, result_type_id);

    const local = try ctx.local_arena.append(
        state.allocator,
        LocalVariable{ name: null, ty: res_ty, init: null },
        span,
    );
    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    const ptr = try ctx.expressions.append(state.allocator, .LocalVariable(local), span);
    try block.push(state.allocator, .Store { pointer: ptr, value: comp_h }, span);

    emitter.start(ctx.expressions);
    let sub_ptr = ptr;
    let i: u16 = 0;
    while (i < index_count) {
        const idx = try state.next();
        sub_ptr = try ctx.expressions.append(
            state.allocator,
            .AccessIndex { base: sub_ptr, index: idx },
            span,
        );
        i += 1;
    }
    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    try block.push(state.allocator, .Store { pointer: sub_ptr, value: obj_h }, span);
    emitter.start(ctx.expressions);
    * = try registerExpr(state, ctx, result_id, result_type_id, block_id, .Load { pointer: ptr }, span);
}

/// Decodes `OpCopyObject` (aliases expression handle).
fn parseOpCopyObject(
    state: *SpvFrontendState,
    inst: Instruction,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const operand_id = try state.next();

    const operand_h = try resolveExpr(state, operand_id, ctx, emitter, block, body_idx);
    try state.lookup_expression.put(state.allocator, result_id, LookupExpression{
        handle: operand_h,
        type_id: result_type_id,
        block_id: block_id,
    });
}

/// Decodes `OpTranspose`.
fn parseOpTranspose(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const mat_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const mat_h = try resolveExpr(state, mat_id, ctx, emitter, block, body_idx);
    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Math { fun: .Transpose, arg: mat_h, arg1: null, arg2: null, arg3: null },
        span,
    );
}

/// Decodes scalar/vector conversion ops (`OpConvert*`, `OpSConvert`, `OpUConvert`, `OpFConvert`,
/// `OpQuantizeToF16`, `OpBitcast`).
fn parseOpConversion(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const operand_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const operand_h = try resolveExpr(state, operand_id, ctx, emitter, block, body_idx);
    const res_ty = try resolveType(state, result_type_id);

    if (inst.op == .Bitcast) {
        * = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .Bitcast { expr: operand_h, ty: res_ty },
            span,
        );
        return;
    }

    if (inst.op == .QuantizeToF16) {
        * = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .Math { fun: .QuantizeToF16, arg: operand_h, arg1: null, arg2: null, arg3: null },
            span,
        );
        return;
    }

    const target_scalar = extractScalar(ctx.module.types.get(res_ty).inner);
    if (target_scalar == null) {
        return state.fail(.InvalidAsType(res_ty));
    }

    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .As { expr: operand_h, target: target_scalar.? },
        span,
    );
}

// ============================================================================
// Arithmetic, Bitwise, Logical, Relational, Matrix & Math Instructions
// ============================================================================

/// Decodes unary operations (`OpSNegate`, `OpFNegate`, `OpLogicalNot`, `OpNot`).
fn parseOpUnary(
    state: *SpvFrontendState,
    inst: Instruction,
    op: UnaryOperator,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const operand_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const operand_h = try resolveExpr(state, operand_id, ctx, emitter, block, body_idx);
    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Unary { op: op, expr: operand_h },
        span,
    );
}

/// Decodes binary operations (`OpIAdd`, `OpFAdd`, comparisons, bitwise, logical, shifts,
/// and `OpVectorTimes*`/`OpMatrixTimes*`).
fn parseOpBinary(
    state: *SpvFrontendState,
    inst: Instruction,
    op: BinaryOperator,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 5);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const left_id = try state.next();
    const right_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const left_h = try resolveExpr(state, left_id, ctx, emitter, block, body_idx);
    const right_h = try resolveExpr(state, right_id, ctx, emitter, block, body_idx);
    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Binary { op: op, left: left_h, right: right_h },
        span,
    );
}

/// Decodes `OpDot`, `OpSDot`, `OpUDot`, `OpOuterProduct`.
fn parseOpBinaryMath(
    state: *SpvFrontendState,
    inst: Instruction,
    fun: MathFunction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const extra = try state.nextInstExpectAtLeast(inst, 5);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const left_id = try state.next();
    const right_id = try state.next();
    if (extra > 0) {
        try state.skipWords(extra);
    }
    const span = state.spanFromWithOp(start_offset);

    const left_h = try resolveExpr(state, left_id, ctx, emitter, block, body_idx);
    const right_h = try resolveExpr(state, right_id, ctx, emitter, block, body_idx);
    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Math { fun: fun, arg: left_h, arg1: right_h, arg2: null, arg3: null },
        span,
    );
}

/// Decodes `OpSelect`.
fn parseOpSelect(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 6);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const cond_id = try state.next();
    const accept_id = try state.next();
    const reject_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const cond_h = try resolveExpr(state, cond_id, ctx, emitter, block, body_idx);
    const accept_h = try resolveExpr(state, accept_id, ctx, emitter, block, body_idx);
    const reject_h = try resolveExpr(state, reject_id, ctx, emitter, block, body_idx);
    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Select { condition: cond_h, accept: accept_h, reject: reject_h },
        span,
    );
}

/// Decodes relational functions (`OpAny`, `OpAll`, `OpIsNan`, `OpIsInf`).
fn parseOpRelational(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const arg_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const fun = try mapRelationalFun(inst.op);
    const arg_h = try resolveExpr(state, arg_id, ctx, emitter, block, body_idx);
    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Relational { fun: fun, argument: arg_h },
        span,
    );
}

/// Decodes bitfield operations (`OpBitFieldInsert`, `OpBitFieldSExtract`, `OpBitFieldUExtract`,
/// `OpBitReverse`, `OpBitCount`).
fn parseOpBitfield(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const span = state.spanFromWithOp(start_offset);
    if (inst.op == .BitReverse || inst.op == .BitCount) {
        try state.nextInstExpect(inst, 4);
        const result_type_id = try state.next();
        const result_id = try state.next();
        const base_id = try state.next();
        const base_h = try resolveExpr(state, base_id, ctx, emitter, block, body_idx);
        const fun: MathFunction = if (inst.op == .BitReverse) .ReverseBits else .CountOneBits;
        * = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .Math { fun: fun, arg: base_h, arg1: null, arg2: null, arg3: null },
            span,
        );
        return;
    }

    if (inst.op == .BitFieldSExtract || inst.op == .BitFieldUExtract) {
        try state.nextInstExpect(inst, 6);
        const result_type_id = try state.next();
        const result_id = try state.next();
        const base_id = try state.next();
        const offset_id = try state.next();
        const count_id = try state.next();
        const base_h = try resolveExpr(state, base_id, ctx, emitter, block, body_idx);
        const offset_h = try resolveExpr(state, offset_id, ctx, emitter, block, body_idx);
        const count_h = try resolveExpr(state, count_id, ctx, emitter, block, body_idx);
        * = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .Math { fun: .ExtractBits, arg: base_h, arg1: offset_h, arg2: count_h, arg3: null },
            span,
        );
        return;
    }

    // OpBitFieldInsert
    try state.nextInstExpect(inst, 7);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const base_id = try state.next();
    const insert_id = try state.next();
    const offset_id = try state.next();
    const count_id = try state.next();
    const base_h = try resolveExpr(state, base_id, ctx, emitter, block, body_idx);
    const insert_h = try resolveExpr(state, insert_id, ctx, emitter, block, body_idx);
    const offset_h = try resolveExpr(state, offset_id, ctx, emitter, block, body_idx);
    const count_h = try resolveExpr(state, count_id, ctx, emitter, block, body_idx);
    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Math { fun: .InsertBits, arg: base_h, arg1: insert_h, arg2: offset_h, arg3: count_h },
        span,
    );
}

/// Decodes screen-space derivative ops (`OpDPdx*`, `OpDPdy*`, `OpFwidth*`).
fn parseOpDerivative(
    state: *SpvFrontendState,
    inst: Instruction,
    axis: DerivativeAxis,
    ctrl: DerivativeControl,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    try state.nextInstExpect(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const arg_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const arg_h = try resolveExpr(state, arg_id, ctx, emitter, block, body_idx);
    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Derivative { axis: axis, ctrl: ctrl, expr: arg_h },
        span,
    );
}

// ============================================================================
// Barriers, Atomics, Subgroups & Extended Instructions (GLSL.std.450)
// ============================================================================

/// Decodes `OpControlBarrier` and `OpMemoryBarrier`.
fn parseOpBarrier(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
): SpvParseError!void {
    const span = state.spanFromWithOp(start_offset);
    if (inst.op == .ControlBarrier) {
        try state.nextInstExpect(inst, 4);
        * = try state.next(); // execution scope
        * = try state.next(); // memory scope
        const sem_id = try state.next();
        const sem_lexp = state.lookup_expression.get(sem_id);
        const sem_word: u32 = if (sem_lexp != null)
            evalConstU32(sem_lexp.?.handle, ctx.expressions, ctx.module) ?? spv.MemorySemantics.WORKGROUP_MEMORY.bits
        else
            spv.MemorySemantics.WORKGROUP_MEMORY.bits;
        const barrier = mapBarrierSemantics(sem_word);
        try emitter.finishInto(state.allocator, ctx.expressions, block, span);
        try block.push(state.allocator, .ControlBarrier(barrier), span);
        emitter.start(ctx.expressions);
        return;
    }

    // OpMemoryBarrier
    try state.nextInstExpect(inst, 3);
    * = try state.next(); // memory scope
    const sem_id = try state.next();
    const sem_lexp = state.lookup_expression.get(sem_id);
    const sem_word: u32 = if (sem_lexp != null)
        evalConstU32(sem_lexp.?.handle, ctx.expressions, ctx.module) ?? spv.MemorySemantics.UNIFORM_MEMORY.bits
    else
        spv.MemorySemantics.UNIFORM_MEMORY.bits;
    const barrier = mapBarrierSemantics(sem_word);
    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    try block.push(state.allocator, .MemoryBarrier(barrier), span);
    emitter.start(ctx.expressions);
}

/// Decodes all `OpAtomic*` instructions into Naga `Statement.Atomic` / `Load` / `Store`.
fn parseOpAtomic(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const span = state.spanFromWithOp(start_offset);

    if (inst.op == .AtomicLoad) {
        try state.nextInstExpect(inst, 6);
        const result_type_id = try state.next();
        const result_id = try state.next();
        const ptr_id = try state.next();
        * = try state.next(); // scope
        * = try state.next(); // semantics
        const ptr_h = try resolveExpr(state, ptr_id, ctx, emitter, block, body_idx);
        try recordAtomicPointer(state, ctx, ptr_h);
        * = try registerExpr(state, ctx, result_id, result_type_id, block_id, .Load { pointer: ptr_h }, span);
        return;
    }

    if (inst.op == .AtomicStore) {
        try state.nextInstExpect(inst, 5);
        const ptr_id = try state.next();
        * = try state.next(); // scope
        * = try state.next(); // semantics
        const val_id = try state.next();
        const ptr_h = try resolveExpr(state, ptr_id, ctx, emitter, block, body_idx);
        const val_h = try resolveExpr(state, val_id, ctx, emitter, block, body_idx);
        try recordAtomicPointer(state, ctx, ptr_h);
        try emitter.finishInto(state.allocator, ctx.expressions, block, span);
        try block.push(state.allocator, .Store { pointer: ptr_h, value: val_h }, span);
        emitter.start(ctx.expressions);
        return;
    }

    if (inst.op == .AtomicCompareExchange) {
        try state.nextInstExpect(inst, 9);
        const result_type_id = try state.next();
        const result_id = try state.next();
        const ptr_id = try state.next();
        * = try state.next(); // scope
        * = try state.next(); // equal semantics
        * = try state.next(); // unequal semantics
        const value_id = try state.next();
        const comparator_id = try state.next();

        const ptr_h = try resolveExpr(state, ptr_id, ctx, emitter, block, body_idx);
        const val_h = try resolveExpr(state, value_id, ctx, emitter, block, body_idx);
        const cmp_h = try resolveExpr(state, comparator_id, ctx, emitter, block, body_idx);
        try recordAtomicPointer(state, ctx, ptr_h);

        const res_ty = try resolveType(state, result_type_id);
        const scalar = extractScalar(ctx.module.types.get(res_ty).inner) ?? Scalar.U32;
        const predeclared_ty = try ctx.module.generatePredeclaredType(
            state.allocator,
            .AtomicCompareExchangeWeakResult(scalar),
        );

        try emitter.finishInto(state.allocator, ctx.expressions, block, span);
        const atomic_res = try ctx.expressions.append(
            state.allocator,
            .AtomicResult { ty: predeclared_ty, comparison: true },
            span,
        );
        try block.push(
            state.allocator,
            .Atomic {
                pointer: ptr_h,
                fun: .Exchange { compare: cmp_h },
                value: val_h,
                result: atomic_res,
            },
            span,
        );
        emitter.start(ctx.expressions);
        * = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .AccessIndex { base: atomic_res, index: 0 },
            span,
        );
        return;
    }

    // Standard read-modify-write atomics (including Inc/Dec with implicit literal 1)
    const is_inc_dec = inst.op == .AtomicIIncrement || inst.op == .AtomicIDecrement;
    const expected_wc: u16 = if (is_inc_dec) 6 else 7;
    try state.nextInstExpect(inst, expected_wc);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const ptr_id = try state.next();
    * = try state.next(); // scope
    * = try state.next(); // semantics

    const ptr_h = try resolveExpr(state, ptr_id, ctx, emitter, block, body_idx);
    try recordAtomicPointer(state, ctx, ptr_h);
    const res_ty = try resolveType(state, result_type_id);

    let val_h: Handle(Expression) = ptr_h;
    if (is_inc_dec) {
        const sc = extractScalar(ctx.module.types.get(res_ty).inner) ?? Scalar.U32;
        val_h = try makeIndexLiteral(state.allocator, ctx.expressions, 1, sc, span);
    } else {
        const val_id = try state.next();
        val_h = try resolveExpr(state, val_id, ctx, emitter, block, body_idx);
    }

    const atomic_fun = mapAtomicOp(inst.op) ?? AtomicFunction.Add;
    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    const atomic_res = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .AtomicResult { ty: res_ty, comparison: false },
        span,
    );
    try block.push(
        state.allocator,
        .Atomic {
            pointer: ptr_h,
            fun: atomic_fun,
            value: val_h,
            result: atomic_res,
        },
        span,
    );
    emitter.start(ctx.expressions);
}

/// Decodes `OpGroupNonUniform*` subgroup instructions.
fn parseOpGroupNonUniform(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const span = state.spanFromWithOp(start_offset);

    if (inst.op == .GroupNonUniformBallot) {
        try state.nextInstExpect(inst, 5);
        const result_type_id = try state.next();
        const result_id = try state.next();
        * = try state.next(); // scope
        const pred_id = try state.next();
        const pred_h = try resolveExpr(state, pred_id, ctx, emitter, block, body_idx);
        try emitter.finishInto(state.allocator, ctx.expressions, block, span);
        const res_h = try registerExpr(state, ctx, result_id, result_type_id, block_id, .SubgroupBallotResult, span);
        try block.push(state.allocator, .SubgroupBallot { result: res_h, predicate: pred_h }, span);
        emitter.start(ctx.expressions);
        return;
    }

    if (inst.op == .GroupNonUniformBallotFindLSB || inst.op == .GroupNonUniformBallotFindMSB) {
        try state.nextInstExpect(inst, 5);
        const result_type_id = try state.next();
        const result_id = try state.next();
        * = try state.next(); // scope
        const val_id = try state.next();
        const val_h = try resolveExpr(state, val_id, ctx, emitter, block, body_idx);
        const res_ty = try resolveType(state, result_type_id);
        const order: BallotFindBitOrder = if (inst.op == .GroupNonUniformBallotFindLSB) .Lsb else .Msb;
        try emitter.finishInto(state.allocator, ctx.expressions, block, span);
        const res_h = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .SubgroupOperationResult { ty: res_ty },
            span,
        );
        try block.push(
            state.allocator,
            .SubgroupBallotFindBit { order: order, argument: val_h, result: res_h },
            span,
        );
        emitter.start(ctx.expressions);
        return;
    }

    if (inst.op == .GroupNonUniformBroadcastFirst) {
        try state.nextInstExpect(inst, 5);
        const result_type_id = try state.next();
        const result_id = try state.next();
        * = try state.next(); // scope
        const val_id = try state.next();
        const val_h = try resolveExpr(state, val_id, ctx, emitter, block, body_idx);
        const res_ty = try resolveType(state, result_type_id);
        try emitter.finishInto(state.allocator, ctx.expressions, block, span);
        const res_h = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .SubgroupOperationResult { ty: res_ty },
            span,
        );
        try block.push(
            state.allocator,
            .SubgroupGather { mode: .BroadcastFirst, argument: val_h, result: res_h },
            span,
        );
        emitter.start(ctx.expressions);
        return;
    }

    // Gather / Shuffle / Quad ops taking (result_type, result_id, scope, value, idx_or_dir)
    if (inst.op == .GroupNonUniformBroadcast ||
        inst.op == .GroupNonUniformShuffle ||
        inst.op == .GroupNonUniformShuffleXor ||
        inst.op == .GroupNonUniformShuffleUp ||
        inst.op == .GroupNonUniformShuffleDown ||
        inst.op == .GroupNonUniformQuadBroadcast ||
        inst.op == .GroupNonUniformQuadSwap)
    {
        try state.nextInstExpect(inst, 6);
        const result_type_id = try state.next();
        const result_id = try state.next();
        * = try state.next(); // scope
        const val_id = try state.next();
        const idx_id = try state.next();
        const val_h = try resolveExpr(state, val_id, ctx, emitter, block, body_idx);
        const idx_h = try resolveExpr(state, idx_id, ctx, emitter, block, body_idx);
        const res_ty = try resolveType(state, result_type_id);

        let mode: GatherMode = .BroadcastFirst;
        if (inst.op == .GroupNonUniformBroadcast) {
            mode = .Broadcast(idx_h);
        } else if (inst.op == .GroupNonUniformShuffle) {
            mode = .Shuffle(idx_h);
        } else if (inst.op == .GroupNonUniformShuffleXor) {
            mode = .ShuffleXor(idx_h);
        } else if (inst.op == .GroupNonUniformShuffleUp) {
            mode = .ShuffleUp(idx_h);
        } else if (inst.op == .GroupNonUniformShuffleDown) {
            mode = .ShuffleDown(idx_h);
        } else if (inst.op == .GroupNonUniformQuadBroadcast) {
            mode = .QuadBroadcast(idx_h);
        } else {
            const dir_val = evalConstU32(idx_h, ctx.expressions, ctx.module) ?? 0;
            const dir: Direction = switch (dir_val) {
                0 => .X,
                1 => .Y,
                else => .Diagonal,
            };
            mode = .QuadSwap(dir);
        }

        try emitter.finishInto(state.allocator, ctx.expressions, block, span);
        const res_h = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .SubgroupOperationResult { ty: res_ty },
            span,
        );
        try block.push(
            state.allocator,
            .SubgroupGather { mode: mode, argument: val_h, result: res_h },
            span,
        );
        emitter.start(ctx.expressions);
        return;
    }

    // Vote ops: All / Any
    if (inst.op == .GroupNonUniformAll || inst.op == .GroupNonUniformAny) {
        try state.nextInstExpect(inst, 5);
        const result_type_id = try state.next();
        const result_id = try state.next();
        * = try state.next(); // scope
        const pred_id = try state.next();
        const pred_h = try resolveExpr(state, pred_id, ctx, emitter, block, body_idx);
        const res_ty = try resolveType(state, result_type_id);
        const sg_op: SubgroupOperation = if (inst.op == .GroupNonUniformAll) .All else .Any;
        try emitter.finishInto(state.allocator, ctx.expressions, block, span);
        const res_h = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .SubgroupOperationResult { ty: res_ty },
            span,
        );
        try block.push(
            state.allocator,
            .SubgroupCollectiveOperation {
                op: sg_op,
                collective_op: .Reduce,
                argument: pred_h,
                result: res_h,
            },
            span,
        );
        emitter.start(ctx.expressions);
        return;
    }

    // Collective arithmetic/bitwise/logical ops
    const extra = try state.nextInstExpectAtLeast(inst, 6);
    const result_type_id = try state.next();
    const result_id = try state.next();
    * = try state.next(); // scope
    const group_op_word = try state.next();
    const val_id = try state.next();
    if (extra > 0) {
        try state.skipWords(extra);
    }

    const collective_op = try mapGroupOperation(group_op_word);
    const val_h = try resolveExpr(state, val_id, ctx, emitter, block, body_idx);
    const res_ty = try resolveType(state, result_type_id);

    const sg_op: SubgroupOperation = switch (inst.op) {
        .GroupNonUniformIAdd | .GroupNonUniformFAdd => .Add,
        .GroupNonUniformIMul | .GroupNonUniformFMul => .Mul,
        .GroupNonUniformSMin | .GroupNonUniformUMin | .GroupNonUniformFMin => .Min,
        .GroupNonUniformSMax | .GroupNonUniformUMax | .GroupNonUniformFMax => .Max,
        .GroupNonUniformBitwiseAnd | .GroupNonUniformLogicalAnd => .And,
        .GroupNonUniformBitwiseOr | .GroupNonUniformLogicalOr => .Or,
        .GroupNonUniformBitwiseXor | .GroupNonUniformLogicalXor => .Xor,
        else => .Add,
    };

    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    const res_h = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .SubgroupOperationResult { ty: res_ty },
        span,
    );
    try block.push(
        state.allocator,
        .SubgroupCollectiveOperation {
            op: sg_op,
            collective_op: collective_op,
            argument: val_h,
            result: res_h,
        },
        span,
    );
    emitter.start(ctx.expressions);
}

/// Decodes `OpExtInst` (GLSL.std.450 extended math/pack/unpack/modf/frexp,
/// NonSemantic skip, and DebugPrintf).
fn parseOpExtInst(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const arg_count = try state.nextInstExpectAtLeast(inst, 5);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const set_id = try state.next();
    const ext_op_word = try state.next();
    const span = state.spanFromWithOp(start_offset);

    if (state.ext_non_semantic_id != null && state.ext_non_semantic_id.? == set_id) {
        try state.skipWords(arg_count);
        return;
    }

    if (state.ext_debug_printf_id != null && state.ext_debug_printf_id.? == set_id) {
        if (arg_count > 0) {
            const fmt_id = try state.next();
            const fmt_str = state.lookup_string.get(fmt_id) ?? "";
            let args = ManagedVec<Handle(Expression)>.init(state.allocator);
            let ai: u16 = 1;
            while (ai < arg_count) {
                const aid = try state.next();
                const ah = try resolveExpr(state, aid, ctx, emitter, block, body_idx);
                try args.push(ah);
                ai += 1;
            }
            try emitter.finishInto(state.allocator, ctx.expressions, block, span);
            try block.push(state.allocator, .DebugPrintf { format: fmt_str, arguments: args }, span);
            emitter.start(ctx.expressions);
        }
        return;
    }

    if (state.ext_glsl_id == null || state.ext_glsl_id.? != set_id) {
        return state.fail(.UnsupportedExtInstSet(set_id));
    }

    const glsl_op = glslStd450FromWord(ext_op_word);
    if (glsl_op == null) {
        return state.fail(.UnsupportedExtInst(ext_op_word));
    }

    // Handle pointer-writing Modf / Frexp variants
    if (glsl_op.? == .Modf || glsl_op.? == .Frexp) {
        if (arg_count != 2) {
            return state.fail(.InvalidOperandCount { op: inst.op, wc: inst.wc });
        }
        const x_id = try state.next();
        const ptr_id = try state.next();
        const x_h = try resolveExpr(state, x_id, ctx, emitter, block, body_idx);
        const ptr_h = try resolveExpr(state, ptr_id, ctx, emitter, block, body_idx);
        const fun: MathFunction = if (glsl_op.? == .Modf) .Modf else .Frexp;
        const call_res = try ctx.expressions.append(
            state.allocator,
            .Math { fun: fun, arg: x_h, arg1: null, arg2: null, arg3: null },
            span,
        );
        const second_part = try ctx.expressions.append(
            state.allocator,
            .AccessIndex { base: call_res, index: 1 },
            span,
        );
        try emitter.finishInto(state.allocator, ctx.expressions, block, span);
        try block.push(state.allocator, .Store { pointer: ptr_h, value: second_part }, span);
        emitter.start(ctx.expressions);
        * = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .AccessIndex { base: call_res, index: 0 },
            span,
        );
        return;
    }

    const math_fun = mapGlslStd450Math(glsl_op.?);
    if (math_fun == null) {
        return state.fail(.UnsupportedExtInst(ext_op_word));
    }

    let arg0: Handle(Expression)? = null;
    let arg1: Handle(Expression)? = null;
    let arg2: Handle(Expression)? = null;
    let arg3: Handle(Expression)? = null;

    let i: u16 = 0;
    while (i < arg_count) {
        const aid = try state.next();
        const ah = try resolveExpr(state, aid, ctx, emitter, block, body_idx);
        if (i == 0) {
            arg0 = ah;
        } else if (i == 1) {
            arg1 = ah;
        } else if (i == 2) {
            arg2 = ah;
        } else if (i == 3) {
            arg3 = ah;
        }
        i += 1;
    }

    if (arg0 == null) {
        return state.fail(.InvalidOperandCount { op: inst.op, wc: inst.wc });
    }

    * = try registerExpr(
        state,
        ctx,
        result_id,
        result_type_id,
        block_id,
        .Math {
            fun: math_fun.?,
            arg: arg0.?,
            arg1: arg1,
            arg2: arg2,
            arg3: arg3,
        },
        span,
    );
}

// ============================================================================
// Function Call, Phi, Switch & Main Basic-Block Loop (`nextBlock`)
// ============================================================================

/// Decodes `OpFunctionCall`.
fn parseOpFunctionCall(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
): SpvParseError!void {
    const arg_count = try state.nextInstExpectAtLeast(inst, 4);
    const result_type_id = try state.next();
    const result_id = try state.next();
    const callee_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    let arguments = ManagedVec<Handle(Expression)>.init(state.allocator);
    let i: u16 = 0;
    while (i < arg_count) {
        const aid = try state.next();
        const ah = try resolveExpr(state, aid, ctx, emitter, block, body_idx);
        try arguments.push(ah);
        i += 1;
    }

    const dummy_fun = try addCall(state, ctx.function_id, callee_id);
    try emitter.finishInto(state.allocator, ctx.expressions, block, span);

    let call_result: Handle(Expression)? = null;
    if (state.lookup_void_type == null || state.lookup_void_type.? != result_type_id) {
        const fref = Function.toRef(dummy_fun);
        call_result = try registerExpr(
            state,
            ctx,
            result_id,
            result_type_id,
            block_id,
            .CallResult(fref),
            span,
        );
    }

    try block.push(
        state.allocator,
        .Call {
            function: dummy_fun,
            arguments: arguments,
            result: call_result,
        },
        span,
    );
    emitter.start(ctx.expressions);
}

/// Decodes `OpPhi`, allocating a synthetic `LocalVariable` and queueing predecessor stores.
fn parseOpPhi(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
): SpvParseError!void {
    const rem = try state.nextInstExpectAtLeast(inst, 3);
    if ((rem & 1) != 0) {
        return state.fail(.InvalidOperandCount { op: inst.op, wc: inst.wc });
    }
    const result_type_id = try state.next();
    const result_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const res_ty = try resolveType(state, result_type_id);
    const decor = state.takeDecor(result_id);
    const local = try ctx.local_arena.append(
        state.allocator,
        LocalVariable{ name: decor.name, ty: res_ty, init: null },
        span,
    );

    let phi = PhiExpression.init(local);
    let pair_idx: u16 = 0;
    const pair_count = rem / 2;
    while (pair_idx < pair_count) {
        const expr_id = try state.next();
        const pred_block_id = try state.next();
        try phi.expressions.append(state.allocator, PhiIncoming{
            expr_id: expr_id,
            block_id: pred_block_id,
        });
        pair_idx += 1;
    }
    try ctx.phis.append(state.allocator, phi);

    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    const ptr = try ctx.expressions.append(state.allocator, .LocalVariable(local), span);
    emitter.start(ctx.expressions);
    * = try registerExpr(state, ctx, result_id, result_type_id, block_id, .Load { pointer: ptr }, span);
}

/// Decodes `OpSwitch` operands into `state.switch_cases` and invokes `consumeSwitch`.
fn parseOpSwitch(
    state: *SpvFrontendState,
    inst: Instruction,
    start_offset: usize,
    ctx: *BlockContext,
    emitter: *Emitter,
    block: *Block,
    block_id: BlockId,
    body_idx: BodyIndex,
    merge_inst: MergeInstruction?,
): SpvParseError!void {
    const rem = try state.nextInstExpectAtLeast(inst, 3);
    const selector_id = try state.next();
    const default_id = try state.next();
    const span = state.spanFromWithOp(start_offset);

    const sel_h = try resolveExpr(state, selector_id, ctx, emitter, block, body_idx);
    state.clearSwitchCases();

    let pair_idx: u16 = 0;
    const pair_count = rem / 2;
    while (pair_idx < pair_count) {
        const lit_word = try state.next();
        const target_id = try state.next();
        const lit_i32: i32 = @bitCast(lit_word);

        let found_idx: usize? = null;
        let gi: usize = 0;
        while (gi < state.switch_cases.items.len) {
            if (state.switch_cases.items[gi].target_id == target_id) {
                found_idx = gi;
                break;
            }
            gi += 1;
        }
        if (fi := found_idx) {
            try state.switch_cases.items[fi].literals.append(state.allocator, lit_i32);
        } else {
            let group = SwitchTargetGroup{
                target_id: target_id,
                body_idx: 0,
            };
            try group.literals.append(state.allocator, lit_i32);
            try state.switch_cases.append(state.allocator, group);
        }
        pair_idx += 1;
    }

    try emitter.finishInto(state.allocator, ctx.expressions, block, span);
    try consumeSwitch(state, ctx, block_id, sel_h, default_id, body_idx, merge_inst);
}

/// Decodes a single SPIR-V basic block starting right after `OpLabel block_id`
/// until its terminating instruction (`OpBranch`, `OpBranchConditional`, `OpSwitch`,
/// `OpReturn`, `OpReturnValue`, `OpKill`, `OpTerminateInvocation`, `OpUnreachable`).
/// Mirrors `Frontend::next_block`.
pub fn nextBlock(
    state: *SpvFrontendState,
    block_id: BlockId,
    ctx: *BlockContext,
): SpvParseError!void {
    const body_idx = try resolveBodyForLabel(state.allocator, ctx, block_id);
    let emitter = Emitter.init();
    emitter.start(ctx.expressions);
    let block = Block.init();
    let merge_inst: MergeInstruction? = null;
    let terminated = false;

    while (!terminated) {
        const start_offset = state.data_offset;
        const inst = try state.nextInst();
        const span = state.spanFromWithOp(start_offset);

        // 1. Debug / No-op instructions
        if (inst.op == .Nop || inst.op == .NoLine) {
            try state.nextInstExpect(inst, 1);
            continue;
        }
        if (inst.op == .Line) {
            try state.nextInstExpect(inst, 4);
            try state.skipWords(3);
            continue;
        }

        // 2. Memory & AccessChain instructions
        if (inst.op == .Variable) {
            try parseOpVariable(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .Load) {
            try parseOpLoad(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .Store) {
            try parseOpStore(state, inst, start_offset, ctx, &emitter, &block, body_idx);
            continue;
        }
        if (inst.op == .CopyMemory) {
            try parseOpCopyMemory(state, inst, start_offset, ctx, &emitter, &block, body_idx);
            continue;
        }
        if (inst.op == .AccessChain || inst.op == .InBoundsAccessChain) {
            try parseOpAccessChain(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ArrayLength) {
            try parseOpArrayLength(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }

        // 3. Composite & Vector instructions
        if (inst.op == .VectorShuffle) {
            try parseOpVectorShuffle(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .VectorExtractDynamic) {
            try parseOpVectorExtractDynamic(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .VectorInsertDynamic) {
            try parseOpVectorInsertDynamic(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .CompositeConstruct) {
            try parseOpCompositeConstruct(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .CompositeExtract) {
            try parseOpCompositeExtract(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .CompositeInsert) {
            try parseOpCompositeInsert(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .CopyObject) {
            try parseOpCopyObject(state, inst, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .Transpose) {
            try parseOpTranspose(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }

        // 4. Conversions & Bitcast
        if (inst.op == .ConvertFToU || inst.op == .ConvertFToS || inst.op == .ConvertSToF ||
            inst.op == .ConvertUToF || inst.op == .UConvert || inst.op == .SConvert ||
            inst.op == .FConvert || inst.op == .QuantizeToF16 || inst.op == .Bitcast)
        {
            try parseOpConversion(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }

        // 5. Unary ops
        if (uop := mapUnaryOperator(inst.op)) {
            try parseOpUnary(state, inst, uop, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }

        // 6. Matrix/Vector multiply & Dot/OuterProduct
        if (inst.op == .VectorTimesScalar || inst.op == .MatrixTimesScalar ||
            inst.op == .VectorTimesMatrix || inst.op == .MatrixTimesVector ||
            inst.op == .MatrixTimesMatrix)
        {
            try parseOpBinary(state, inst, .Multiply, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .Dot || inst.op == .SDot || inst.op == .UDot) {
            try parseOpBinaryMath(state, inst, .Dot, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .OuterProduct) {
            try parseOpBinaryMath(state, inst, .Outer, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }

        // 7. Select, Relational, Bitfield, Derivatives
        if (inst.op == .Select) {
            try parseOpSelect(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .Any || inst.op == .All || inst.op == .IsNan || inst.op == .IsInf) {
            try parseOpRelational(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .BitFieldInsert || inst.op == .BitFieldSExtract || inst.op == .BitFieldUExtract ||
            inst.op == .BitReverse || inst.op == .BitCount)
        {
            try parseOpBitfield(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (deriv := mapDerivativeOp(inst.op)) {
            try parseOpDerivative(state, inst, deriv.axis, deriv.ctrl, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }

        // 8. Image instructions
        if (inst.op == .SampledImage) {
            try state.nextInstExpect(inst, 5);
            try parseImageCouple(state);
            continue;
        }
        if (inst.op == .Image) {
            try state.nextInstExpect(inst, 4);
            try parseImageUncouple(state, block_id);
            continue;
        }
        if (inst.op == .ImageWrite) {
            const rem = try state.nextInstExpectAtLeast(inst, 4);
            const stmt = try parseImageWrite(state, rem, ctx, &emitter, &block, body_idx);
            try emitter.finishInto(state.allocator, ctx.expressions, &block, span);
            try block.push(state.allocator, stmt, span);
            emitter.start(ctx.expressions);
            continue;
        }
        if (inst.op == .ImageFetch || inst.op == .ImageRead) {
            const rem = try state.nextInstExpectAtLeast(inst, 5);
            try parseImageLoad(state, rem, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ImageSampleImplicitLod || inst.op == .ImageSampleExplicitLod) {
            const rem = try state.nextInstExpectAtLeast(inst, 5);
            try parseImageSample(state, rem, SamplingOptions{}, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ImageSampleDrefImplicitLod || inst.op == .ImageSampleDrefExplicitLod) {
            const rem = try state.nextInstExpectAtLeast(inst, 6);
            try parseImageSample(state, rem, SamplingOptions{ compare: true }, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ImageSampleProjImplicitLod || inst.op == .ImageSampleProjExplicitLod) {
            const rem = try state.nextInstExpectAtLeast(inst, 5);
            try parseImageSample(state, rem, SamplingOptions{ project: true }, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ImageSampleProjDrefImplicitLod || inst.op == .ImageSampleProjDrefExplicitLod) {
            const rem = try state.nextInstExpectAtLeast(inst, 6);
            try parseImageSample(state, rem, SamplingOptions{ project: true, compare: true }, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ImageGather) {
            const rem = try state.nextInstExpectAtLeast(inst, 6);
            try parseImageSample(state, rem, SamplingOptions{ gather: true }, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ImageDrefGather) {
            const rem = try state.nextInstExpectAtLeast(inst, 6);
            try parseImageSample(state, rem, SamplingOptions{ compare: true, gather: true }, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ImageQuerySizeLod) {
            try state.nextInstExpect(inst, 5);
            try parseImageQuerySize(state, true, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ImageQuerySize) {
            try state.nextInstExpect(inst, 4);
            try parseImageQuerySize(state, false, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ImageQueryLevels) {
            try state.nextInstExpect(inst, 4);
            try parseImageQueryOther(state, .NumLevels, ctx, block_id);
            continue;
        }
        if (inst.op == .ImageQuerySamples) {
            try state.nextInstExpect(inst, 4);
            try parseImageQueryOther(state, .NumSamples, ctx, block_id);
            continue;
        }

        // 9. Barriers, Atomics, Subgroups, ExtInst, FunctionCall, Phi
        if (inst.op == .ControlBarrier || inst.op == .MemoryBarrier) {
            try parseOpBarrier(state, inst, start_offset, ctx, &emitter, &block);
            continue;
        }
        if (inst.op == .AtomicLoad || inst.op == .AtomicStore || inst.op == .AtomicExchange ||
            inst.op == .AtomicCompareExchange || inst.op == .AtomicIIncrement || inst.op == .AtomicIDecrement ||
            inst.op == .AtomicIAdd || inst.op == .AtomicISub || inst.op == .AtomicSMin ||
            inst.op == .AtomicUMin || inst.op == .AtomicSMax || inst.op == .AtomicUMax ||
            inst.op == .AtomicAnd || inst.op == .AtomicOr || inst.op == .AtomicXor ||
            inst.op == .AtomicFAddEXT)
        {
            try parseOpAtomic(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .GroupNonUniformElect || inst.op == .GroupNonUniformAll || inst.op == .GroupNonUniformAny ||
            inst.op == .GroupNonUniformBroadcast || inst.op == .GroupNonUniformBroadcastFirst ||
            inst.op == .GroupNonUniformBallot || inst.op == .GroupNonUniformBallotFindLSB ||
            inst.op == .GroupNonUniformBallotFindMSB || inst.op == .GroupNonUniformShuffle ||
            inst.op == .GroupNonUniformShuffleXor || inst.op == .GroupNonUniformShuffleUp ||
            inst.op == .GroupNonUniformShuffleDown || inst.op == .GroupNonUniformIAdd ||
            inst.op == .GroupNonUniformFAdd || inst.op == .GroupNonUniformIMul ||
            inst.op == .GroupNonUniformFMul || inst.op == .GroupNonUniformSMin ||
            inst.op == .GroupNonUniformUMin || inst.op == .GroupNonUniformFMin ||
            inst.op == .GroupNonUniformSMax || inst.op == .GroupNonUniformUMax ||
            inst.op == .GroupNonUniformFMax || inst.op == .GroupNonUniformBitwiseAnd ||
            inst.op == .GroupNonUniformBitwiseOr || inst.op == .GroupNonUniformBitwiseXor ||
            inst.op == .GroupNonUniformLogicalAnd || inst.op == .GroupNonUniformLogicalOr ||
            inst.op == .GroupNonUniformLogicalXor || inst.op == .GroupNonUniformQuadBroadcast ||
            inst.op == .GroupNonUniformQuadSwap)
        {
            try parseOpGroupNonUniform(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .ExtInst) {
            try parseOpExtInst(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .FunctionCall) {
            try parseOpFunctionCall(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }
        if (inst.op == .Phi) {
            try parseOpPhi(state, inst, start_offset, ctx, &emitter, &block, block_id);
            continue;
        }

        // 10. Structured control-flow merge declarations
        if (inst.op == .SelectionMerge) {
            try state.nextInstExpect(inst, 3);
            const merge_id = try state.next();
            const ctrl = try state.next();
            merge_inst = try handleSelectionMerge(state, ctx, merge_id, ctrl, body_idx);
            continue;
        }
        if (inst.op == .LoopMerge) {
            const extra = try state.nextInstExpectAtLeast(inst, 4);
            const merge_id = try state.next();
            const cont_id = try state.next();
            const ctrl = try state.next();
            if (extra > 0) {
                try state.skipWords(extra);
            }
            merge_inst = try handleLoopMerge(state, ctx, merge_id, cont_id, ctrl, body_idx);
            continue;
        }

        // 11. Block terminators
        if (inst.op == .Branch) {
            try state.nextInstExpect(inst, 2);
            const target_id = try state.next();
            try emitter.finishInto(state.allocator, ctx.expressions, &block, span);
            try consumeBranch(state, ctx, block_id, target_id, body_idx, merge_inst);
            terminated = true;
            continue;
        }
        if (inst.op == .BranchConditional) {
            const extra = try state.nextInstExpectAtLeast(inst, 4);
            const cond_id = try state.next();
            const true_id = try state.next();
            const false_id = try state.next();
            if (extra > 0) {
                try state.skipWords(extra);
            }
            const cond_h = try resolveExpr(state, cond_id, ctx, &emitter, &block, body_idx);
            try emitter.finishInto(state.allocator, ctx.expressions, &block, span);
            try consumeBranchConditional(state, ctx, block_id, cond_h, true_id, false_id, body_idx, merge_inst);
            terminated = true;
            continue;
        }
        if (inst.op == .Switch) {
            try parseOpSwitch(state, inst, start_offset, ctx, &emitter, &block, block_id, body_idx, merge_inst);
            terminated = true;
            continue;
        }
        if (inst.op == .Return) {
            try state.nextInstExpect(inst, 1);
            try emitter.finishInto(state.allocator, ctx.expressions, &block, span);
            try block.push(state.allocator, .Return { value: null }, span);
            try ctx.bodies.items[body_idx].data.append(state.allocator, .BlockId(block_id));
            terminated = true;
            continue;
        }
        if (inst.op == .ReturnValue) {
            try state.nextInstExpect(inst, 2);
            const val_id = try state.next();
            const val_h = try resolveExpr(state, val_id, ctx, &emitter, &block, body_idx);
            try emitter.finishInto(state.allocator, ctx.expressions, &block, span);
            try block.push(state.allocator, .Return { value: val_h }, span);
            try ctx.bodies.items[body_idx].data.append(state.allocator, .BlockId(block_id));
            terminated = true;
            continue;
        }
        if (inst.op == .Kill || inst.op == .TerminateInvocation || inst.op == .DemoteToHelperInvocation) {
            try state.nextInstExpect(inst, 1);
            try emitter.finishInto(state.allocator, ctx.expressions, &block, span);
            try block.push(state.allocator, .Kill, span);
            try ctx.bodies.items[body_idx].data.append(state.allocator, .BlockId(block_id));
            terminated = true;
            continue;
        }
        if (inst.op == .Unreachable) {
            try state.nextInstExpect(inst, 1);
            try emitter.finishInto(state.allocator, ctx.expressions, &block, span);
            try ctx.bodies.items[body_idx].data.append(state.allocator, .BlockId(block_id));
            terminated = true;
            continue;
        }

        // 12. Remaining binary arithmetic / bitwise / comparison / shift ops
        const bin_op = mapBinaryOperator(inst.op) catch null;
        if (bop := bin_op) {
            try parseOpBinary(state, inst, bop, start_offset, ctx, &emitter, &block, block_id, body_idx);
            continue;
        }

        return state.fail(.UnsupportedInstruction { state: state.state, op: inst.op });
    }

    try ctx.blocks.put(state.allocator, block_id, block);
}
