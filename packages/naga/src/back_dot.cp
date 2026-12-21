// Graphviz DOT backend for visualizing Naga IR control-flow and expression graphs.
// Ported from `naga-31.0.1/src/back/dot/mod.rs`.

const std = @import("std");
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    BuiltIn,
    Binding,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    RelationalFunction,
    AtomicFunction,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    GatherMode,
    SubgroupOperation,
    CollectiveOperation,
    BallotFindBitOrder,
    DerivativeAxis,
    DerivativeControl,
} from "./ir_expr.cp";
import {
    Block,
    Statement,
    SwitchCase,
    SwitchValue,
    Function,
    EntryPoint,
    Module,
    ShaderStage,
    RayQueryFunction,
    RayPipelineFunction,
    HitObjectFunction,
} from "./ir_stmt.cp";
import {
    addressSpaceToWgsl,
    mathFunctionToWgsl,
    relationalFunctionToWgsl,
    unaryOpToWgsl,
    binaryOpToWgsl,
    shaderStageName,
    builtInToWgsl,
    writeTypeInnerWgsl,
} from "./common.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";

/// Configuration options for the Graphviz DOT backend.
/// Mirrors `naga::back::dot::Options`.
pub struct DotOptions {
    /// Only emit function control-flow graphs, omitting global variables and expressions.
    cfg_only: bool = false,
}

/// Error set returned by the Graphviz DOT backend.
pub err DotBackError {
    OutOfMemory,
    FormatError,
}

/// Identifier used to address a statement CFG node in DOT output.
pub type DotNodeId = usize;

/// Color palette (Graphviz `set28` scheme) for DOT nodes and edges.
const COLOR_SCHEME: string = "set28";

/// Control-flow jump targets for `break` and `continue` inside nested loops and switches.
struct Targets {
    continue_target: DotNodeId? = null,
    break_target: DotNodeId? = null,
}

/// Control-flow edge `(src, dst, label)`.
struct FlowEdge {
    src: DotNodeId,
    dst: DotNodeId,
    label: string,
}

/// Control-flow jump edge `(src, dst, label, color_id)`.
struct JumpEdge {
    src: DotNodeId,
    dst: DotNodeId,
    label: string,
    color_id: usize,
}

/// Statement-to-expression dependency edge.
struct DependencyEdge {
    node: DotNodeId,
    expr: Handle(Expression),
    label: string,
}

/// Statement-to-expression emit edge.
struct EmitEdge {
    node: DotNodeId,
    expr: Handle(Expression),
}

/// Statement-to-function call edge.
struct CallEdge {
    node: DotNodeId,
    func: Handle(Function),
}

/// First and last node IDs produced when lowering a `Block` into `StatementGraph`.
struct BlockSpanNodes {
    first: DotNodeId,
    last: DotNodeId,
}

/// Stores the lowered statement CFG for a single function or entry point.
/// Mirrors `naga::back::dot::StatementGraph`.
struct StatementGraph {
    nodes: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    flow: std.ArrayListUnmanaged(FlowEdge) = std.ArrayListUnmanaged(FlowEdge).empty,
    jumps: std.ArrayListUnmanaged(JumpEdge) = std.ArrayListUnmanaged(JumpEdge).empty,
    dependencies: std.ArrayListUnmanaged(DependencyEdge) = std.ArrayListUnmanaged(DependencyEdge).empty,
    emits: std.ArrayListUnmanaged(EmitEdge) = std.ArrayListUnmanaged(EmitEdge).empty,
    calls: std.ArrayListUnmanaged(CallEdge) = std.ArrayListUnmanaged(CallEdge).empty,

    static fn init(): StatementGraph {
        return StatementGraph{
            nodes: std.ArrayListUnmanaged(string).empty,
            flow: std.ArrayListUnmanaged(FlowEdge).empty,
            jumps: std.ArrayListUnmanaged(JumpEdge).empty,
            dependencies: std.ArrayListUnmanaged(DependencyEdge).empty,
            emits: std.ArrayListUnmanaged(EmitEdge).empty,
            calls: std.ArrayListUnmanaged(CallEdge).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.nodes.deinit(allocator);
        _.flow.deinit(allocator);
        _.jumps.deinit(allocator);
        _.dependencies.deinit(allocator);
        _.emits.deinit(allocator);
        _.calls.deinit(allocator);
    }

    fn addBlock(
        *_,
        allocator: std.mem.Allocator,
        block: *const Block,
        targets: Targets,
    ): BlockSpanNodes! {
        const root = _.nodes.items.len;
        try _.nodes.append(allocator, if (root == 0) "Root" else "Node");
        let last_node = root;

        let stmt_i: usize = 0;
        while (stmt_i < block.body.items.len) {
            const stmt = &block.body.items[stmt_i];
            const id = _.nodes.items.len;
            try _.flow.append(allocator, FlowEdge{ src: last_node, dst: id, label: "" });
            try _.nodes.append(allocator, "");

            let merge_id = id;
            const label: string = switch (stmt.*) {
                .Emit(range) => blk: {
                    let it = range.iter();
                    while (h := it.next()) {
                        try _.emits.append(allocator, EmitEdge{ node: id, expr: h });
                    }
                    break :blk "Emit";
                },
                .Kill => "Kill",
                .Break => blk: {
                    if (target := targets.break_target) {
                        try _.jumps.append(allocator, JumpEdge{
                            src: id,
                            dst: target,
                            label: "Break",
                            color_id: 5,
                        });
                    } else {
                        try _.jumps.append(allocator, JumpEdge{
                            src: id,
                            dst: root,
                            label: "Broken",
                            color_id: 7,
                        });
                    }
                    break :blk "Break";
                },
                .Continue => blk: {
                    if (target := targets.continue_target) {
                        try _.jumps.append(allocator, JumpEdge{
                            src: id,
                            dst: target,
                            label: "Continue",
                            color_id: 5,
                        });
                    } else {
                        try _.jumps.append(allocator, JumpEdge{
                            src: id,
                            dst: root,
                            label: "Broken",
                            color_id: 7,
                        });
                    }
                    break :blk "Continue";
                },
                .ControlBarrier => "ControlBarrier",
                .MemoryBarrier => "MemoryBarrier",
                .Block => |*b| blk: {
                    const span_nodes = try _.addBlock(allocator, b, targets);
                    try _.flow.append(allocator, FlowEdge{ src: id, dst: span_nodes.first, label: "" });
                    merge_id = span_nodes.last;
                    break :blk "Block";
                },
                .If => |*if_stmt| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: if_stmt.condition,
                        label: "condition",
                    });
                    const acc = try _.addBlock(allocator, &if_stmt.accept, targets);
                    try _.flow.append(allocator, FlowEdge{ src: id, dst: acc.first, label: "accept" });
                    const rej = try _.addBlock(allocator, &if_stmt.reject, targets);
                    try _.flow.append(allocator, FlowEdge{ src: id, dst: rej.first, label: "reject" });

                    merge_id = _.nodes.items.len;
                    try _.nodes.append(allocator, "Merge");
                    try _.flow.append(allocator, FlowEdge{ src: acc.last, dst: merge_id, label: "" });
                    try _.flow.append(allocator, FlowEdge{ src: rej.last, dst: merge_id, label: "" });
                    break :blk "If";
                },
                .Switch => |*sw| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: sw.selector,
                        label: "selector",
                    });
                    merge_id = _.nodes.items.len;
                    try _.nodes.append(allocator, "Merge");

                    const switch_targets = Targets{
                        continue_target: targets.continue_target,
                        break_target: merge_id,
                    };

                    let prev_fallthrough_last: DotNodeId? = null;
                    let c_i: usize = 0;
                    while (c_i < sw.cases.items.len) {
                        const c = &sw.cases.items[c_i];
                        const case_nodes = try _.addBlock(allocator, &c.body, switch_targets);
                        const case_label: string = switch (c.value) {
                            .I32 => "case(i32)",
                            .U32 => "case(u32)",
                            .Default => "default",
                        };
                        try _.flow.append(allocator, FlowEdge{ src: id, dst: case_nodes.first, label: case_label });
                        if (prev_last := prev_fallthrough_last) {
                            try _.flow.append(allocator, FlowEdge{ src: prev_last, dst: case_nodes.first, label: "fallthrough" });
                        }
                        if (c.fall_through) {
                            prev_fallthrough_last = case_nodes.last;
                        } else {
                            try _.flow.append(allocator, FlowEdge{ src: case_nodes.last, dst: merge_id, label: "" });
                            prev_fallthrough_last = null;
                        }
                        c_i += 1;
                    }
                    if (prev_last := prev_fallthrough_last) {
                        try _.flow.append(allocator, FlowEdge{ src: prev_last, dst: merge_id, label: "" });
                    }
                    break :blk "Switch";
                },
                .Loop => |*lp| blk: {
                    merge_id = _.nodes.items.len;
                    try _.nodes.append(allocator, "Merge");

                    const cont_entry = _.nodes.items.len;
                    try _.nodes.append(allocator, "Continuing");

                    const loop_targets = Targets{
                        continue_target: cont_entry,
                        break_target: merge_id,
                    };
                    const body_nodes = try _.addBlock(allocator, &lp.body, loop_targets);
                    try _.flow.append(allocator, FlowEdge{ src: id, dst: body_nodes.first, label: "body" });
                    try _.flow.append(allocator, FlowEdge{ src: body_nodes.last, dst: cont_entry, label: "" });

                    const cont_nodes = try _.addBlock(allocator, &lp.continuing, Targets{
                        continue_target: null,
                        break_target: merge_id,
                    });
                    try _.flow.append(allocator, FlowEdge{ src: cont_entry, dst: cont_nodes.first, label: "" });
                    if (bif := lp.break_if) {
                        try _.dependencies.append(allocator, DependencyEdge{
                            node: cont_nodes.last,
                            expr: bif,
                            label: "break_if",
                        });
                        try _.jumps.append(allocator, JumpEdge{
                            src: cont_nodes.last,
                            dst: merge_id,
                            label: "break_if",
                            color_id: 5,
                        });
                    }
                    try _.jumps.append(allocator, JumpEdge{
                        src: cont_nodes.last,
                        dst: id,
                        label: "loop",
                        color_id: 4,
                    });
                    break :blk "Loop";
                },
                .Return => |*ret| blk: {
                    if (v := ret.value) {
                        try _.dependencies.append(allocator, DependencyEdge{
                            node: id,
                            expr: v,
                            label: "value",
                        });
                    }
                    break :blk "Return";
                },
                .Store => |*st| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: st.pointer,
                        label: "pointer",
                    });
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: st.value,
                        label: "value",
                    });
                    break :blk "Store";
                },
                .ImageStore => |*ist| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: ist.image,
                        label: "image",
                    });
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: ist.coordinate,
                        label: "coordinate",
                    });
                    if (ai := ist.array_index) {
                        try _.dependencies.append(allocator, DependencyEdge{
                            node: id,
                            expr: ai,
                            label: "array_index",
                        });
                    }
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: ist.value,
                        label: "value",
                    });
                    break :blk "ImageStore";
                },
                .Atomic => |*at| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: at.pointer,
                        label: "pointer",
                    });
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: at.value,
                        label: "value",
                    });
                    switch (at.fun) {
                        .Exchange { compare } => {
                            if (cmp := compare) {
                                try _.dependencies.append(allocator, DependencyEdge{
                                    node: id,
                                    expr: cmp,
                                    label: "compare",
                                });
                            }
                        },
                        else => {},
                    }
                    if (res := at.result) {
                        try _.emits.append(allocator, EmitEdge{ node: id, expr: res });
                    }
                    break :blk "Atomic";
                },
                .ImageAtomic => |*ia| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: ia.image,
                        label: "image",
                    });
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: ia.coordinate,
                        label: "coordinate",
                    });
                    if (ai := ia.array_index) {
                        try _.dependencies.append(allocator, DependencyEdge{
                            node: id,
                            expr: ai,
                            label: "array_index",
                        });
                    }
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: ia.value,
                        label: "value",
                    });
                    break :blk "ImageAtomic";
                },
                .WorkGroupUniformLoad => |*wg| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: wg.pointer,
                        label: "pointer",
                    });
                    try _.emits.append(allocator, EmitEdge{ node: id, expr: wg.result });
                    break :blk "WorkGroupUniformLoad";
                },
                .Call => |*c| blk: {
                    try _.calls.append(allocator, CallEdge{ node: id, func: c.function });
                    for (arg of c.arguments.items) {
                        try _.dependencies.append(allocator, DependencyEdge{
                            node: id,
                            expr: arg,
                            label: "arg",
                        });
                    }
                    if (res := c.result) {
                        try _.emits.append(allocator, EmitEdge{ node: id, expr: res });
                    }
                    break :blk "Call";
                },
                .RayQuery => |*rq| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: rq.query,
                        label: "query",
                    });
                    switch (rq.fun) {
                        .Initialize { acceleration_structure, descriptor } => {
                            try _.dependencies.append(allocator, DependencyEdge{
                                node: id,
                                expr: acceleration_structure,
                                label: "accel_struct",
                            });
                            try _.dependencies.append(allocator, DependencyEdge{
                                node: id,
                                expr: descriptor,
                                label: "descriptor",
                            });
                        },
                        .Proceed { result } => {
                            try _.emits.append(allocator, EmitEdge{ node: id, expr: result });
                        },
                        .GenerateIntersection { hit_t } => {
                            try _.dependencies.append(allocator, DependencyEdge{
                                node: id,
                                expr: hit_t,
                                label: "hit_t",
                            });
                        },
                        .ConfirmIntersection | .Terminate => {},
                    }
                    break :blk "RayQuery";
                },
                .RayPipelineFunction => "RayPipelineFunction",
                .HitObject => |*ho| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: ho.hit_object,
                        label: "hit_object",
                    });
                    break :blk "HitObject";
                },
                .SubgroupBallot => |*sb| blk: {
                    if (pred := sb.predicate) {
                        try _.dependencies.append(allocator, DependencyEdge{
                            node: id,
                            expr: pred,
                            label: "predicate",
                        });
                    }
                    try _.emits.append(allocator, EmitEdge{ node: id, expr: sb.result });
                    break :blk "SubgroupBallot";
                },
                .SubgroupGather => |*sg| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: sg.argument,
                        label: "argument",
                    });
                    switch (sg.mode) {
                        .Broadcast(idx) | .Shuffle(idx) | .ShuffleDown(idx) | .ShuffleUp(idx) | .ShuffleXor(idx) | .QuadBroadcast(idx) => {
                            try _.dependencies.append(allocator, DependencyEdge{
                                node: id,
                                expr: idx,
                                label: "index",
                            });
                        },
                        .BroadcastFirst | .QuadSwap => {},
                    }
                    try _.emits.append(allocator, EmitEdge{ node: id, expr: sg.result });
                    break :blk "SubgroupGather";
                },
                .SubgroupCollectiveOperation => |*sc| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: sc.argument,
                        label: "argument",
                    });
                    try _.emits.append(allocator, EmitEdge{ node: id, expr: sc.result });
                    break :blk "SubgroupCollectiveOperation";
                },
                .SubgroupBallotFindBit => |*sbf| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: sbf.argument,
                        label: "argument",
                    });
                    try _.emits.append(allocator, EmitEdge{ node: id, expr: sbf.result });
                    break :blk "SubgroupBallotFindBit";
                },
                .CooperativeStore => |*cs| blk: {
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: cs.target,
                        label: "target",
                    });
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: cs.data.pointer,
                        label: "pointer",
                    });
                    try _.dependencies.append(allocator, DependencyEdge{
                        node: id,
                        expr: cs.data.stride,
                        label: "stride",
                    });
                    break :blk "CooperativeStore";
                },
                .DebugPrintf => |*dp| blk: {
                    for (arg of dp.arguments.items) {
                        try _.dependencies.append(allocator, DependencyEdge{
                            node: id,
                            expr: arg,
                            label: "arg",
                        });
                    }
                    break :blk "DebugPrintf";
                },
            };

            _.nodes.items[id] = label;
            last_node = merge_id;
            stmt_i += 1;
        }

        return BlockSpanNodes{ first: root, last: last_node };
    }
}

/// Escapes special characters (`"`, `\`, `\n`) for DOT quoted string labels.
fn writeDotEscaped(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    text: string,
): void! {
    for (ch of text) {
        switch (ch) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => {},
            else => try out.append(allocator, ch),
        }
    }
}

/// Writes a human-readable label for a `Literal` into `out`.
fn writeDotLiteral(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    lit: Literal,
): void! {
    let buf: [64]u8 = [0; 64];
    const s: string = switch (lit) {
        .F64(v) => std.fmt.bufPrint(&buf, "{d}f64", [v]) catch "f64",
        .F32(v) => std.fmt.bufPrint(&buf, "{d}f", [v]) catch "f32",
        .F16(v) => std.fmt.bufPrint(&buf, "{d}h", [f32(v)]) catch "f16",
        .U32(v) => std.fmt.bufPrint(&buf, "{d}u", [v]) catch "u32",
        .I32(v) => std.fmt.bufPrint(&buf, "{d}i", [v]) catch "i32",
        .U16(v) => std.fmt.bufPrint(&buf, "{d}u", [v]) catch "u16",
        .I16(v) => std.fmt.bufPrint(&buf, "{d}i", [v]) catch "i16",
        .U64(v) => std.fmt.bufPrint(&buf, "{d}lu", [v]) catch "u64",
        .I64(v) => std.fmt.bufPrint(&buf, "{d}li", [v]) catch "i64",
        .Bool(v) => if (v) "true" else "false",
        .AbstractInt(v) => std.fmt.bufPrint(&buf, "{d}", [v]) catch "int",
        .AbstractFloat(v) => std.fmt.bufPrint(&buf, "{d}", [v]) catch "float",
    };
    try out.appendSlice(allocator, s);
}

/// Appends formatted text via `std.fmt.allocPrint`.
fn appendFmt(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    comptime fmt: string,
    args: anytype,
): void! {
    const tmp = try std.fmt.allocPrint(allocator, fmt, args);
    defer { unsafe { allocator.free(tmp); } }
    try out.appendSlice(allocator, tmp);
}

/// Writes a Graphviz DOT cluster for all global variables, constants, and overrides.
fn writeGlobalsAndConstants(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    module: *const Module,
): void! {
    if (module.global_variables.len() > 0) {
        try out.appendSlice(allocator, "\tsubgraph cluster_globals {\n\t\tlabel=\"Globals\"\n");
        let i: usize = 0;
        while (i < module.global_variables.len()) {
            const h = Handle(GlobalVariable).fromUsize(i);
            const gv = module.global_variables.get(h);
            try appendFmt(allocator, out, "\t\tg{d} [ shape=hexagon label=\"[{d}] ", [i, i]);
            if (name := gv.name) {
                try writeDotEscaped(allocator, out, name);
            } else {
                try out.appendSlice(allocator, "global");
            }
            try appendFmt(allocator, out, "\\n{s}", [addressSpaceToWgsl(gv.space)]);
            if (binding := gv.binding) {
                try appendFmt(allocator, out, " @({d},{d})", [binding.group, binding.binding]);
            }
            try out.appendSlice(allocator, "\" ]\n");
            i += 1;
        }
        try out.appendSlice(allocator, "\t}\n");
    }

    if (module.constants.len() > 0 || module.overrides.len() > 0) {
        try out.appendSlice(allocator, "\tsubgraph cluster_constants {\n\t\tlabel=\"Constants & Overrides\"\n");
        let ci: usize = 0;
        while (ci < module.constants.len()) {
            const ch = Handle(Constant).fromUsize(ci);
            const c = module.constants.get(ch);
            try appendFmt(allocator, out, "\t\tc{d} [ shape=box label=\"const [{d}] ", [ci, ci]);
            if (name := c.name) {
                try writeDotEscaped(allocator, out, name);
            }
            try out.appendSlice(allocator, "\" ]\n");
            ci += 1;
        }
        let oi: usize = 0;
        while (oi < module.overrides.len()) {
            const oh = Handle(Override).fromUsize(oi);
            const ov = module.overrides.get(oh);
            try appendFmt(allocator, out, "\t\to{d} [ shape=box style=dashed label=\"override [{d}] ", [oi, oi]);
            if (name := ov.name) {
                try writeDotEscaped(allocator, out, name);
            }
            if (id := ov.id) {
                try appendFmt(allocator, out, " @id({d})", [id]);
            }
            try out.appendSlice(allocator, "\" ]\n");
            oi += 1;
        }
        try out.appendSlice(allocator, "\t}\n");
    }
}

/// Writes an expression node and its data-flow edges for a function in DOT format.
fn writeExpressionNode(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    prefix: string,
    handle: Handle(Expression),
    expr: Expression,
    module: *const Module,
    func: *const Function,
    info: *const FunctionInfo?,
): void! {
    const idx = handle.index();
    const color_id: usize = switch (expr) {
        .Literal | .Constant | .Override | .ZeroValue => 1,
        .FunctionArgument | .GlobalVariable | .LocalVariable => 2,
        .Compose | .Splat | .Swizzle | .Access | .AccessIndex => 3,
        .Load | .ImageSample | .ImageLoad | .ImageQuery | .ArrayLength => 4,
        .Unary | .Binary | .Select | .Relational | .Math | .As | .Bitcast | .Derivative => 5,
        .CallResult | .AtomicResult | .WorkGroupUniformLoadResult | .RayQueryProceedResult | .SubgroupBallotResult | .SubgroupOperationResult => 6,
        else => 8,
    };

    try appendFmt(
        allocator,
        out,
        "\t\t{s}_e{d} [ colorscheme={s} color={d} label=\"[{d}] ",
        [prefix, idx, COLOR_SCHEME, color_id, idx],
    );

    if (named := func.named_expressions.get(handle)) {
        try out.append(allocator, '\'');
        try writeDotEscaped(allocator, out, named);
        try out.appendSlice(allocator, "' ");
    }

    switch (expr) {
        .Literal(lit) => {
            try out.appendSlice(allocator, "Lit(");
            try writeDotLiteral(allocator, out, lit);
            try out.append(allocator, ')');
        },
        .Constant(ch) => try appendFmt(allocator, out, "Constant({d})", [ch.index()]),
        .Override(oh) => try appendFmt(allocator, out, "Override({d})", [oh.index()]),
        .ZeroValue(ty) => try appendFmt(allocator, out, "ZeroValue(t{d})", [ty.index()]),
        .Compose { ty } => try appendFmt(allocator, out, "Compose(t{d})", [ty.index()]),
        .Access => try out.appendSlice(allocator, "Access"),
        .AccessIndex { index } => try appendFmt(allocator, out, "AccessIndex({d})", [index]),
        .Splat { size } => try appendFmt(allocator, out, "Splat({d})", [size.asU32()]),
        .Swizzle { size, pattern } => {
            try out.appendSlice(allocator, "Swizzle(");
            let si: usize = 0;
            while (si < size.asUsize()) {
                try out.append(allocator, pattern[si].letter());
                si += 1;
            }
            try out.append(allocator, ')');
        },
        .FunctionArgument(arg_idx) => try appendFmt(allocator, out, "Arg({d})", [arg_idx]),
        .GlobalVariable(gv) => try appendFmt(allocator, out, "Global({d})", [gv.index()]),
        .LocalVariable(lv) => try appendFmt(allocator, out, "Local({d})", [lv.index()]),
        .Load => try out.appendSlice(allocator, "Load"),
        .ImageSample { gather, clamp_to_edge } => {
            try out.appendSlice(allocator, "ImageSample");
            if (g := gather) {
                try out.appendSlice(allocator, " gather=");
                try out.append(allocator, g.letter());
            }
            if (clamp_to_edge) {
                try out.appendSlice(allocator, " clamp");
            }
        },
        .ImageLoad => try out.appendSlice(allocator, "ImageLoad"),
        .ImageQuery { query } => {
            const qname: string = switch (query) {
                .Size => "Size",
                .NumLevels => "NumLevels",
                .NumLayers => "NumLayers",
                .NumSamples => "NumSamples",
            };
            try appendFmt(allocator, out, "ImageQuery({s})", [qname]);
        },
        .Unary { op } => try appendFmt(allocator, out, "Unary({s})", [unaryOpToWgsl(op)]),
        .Binary { op } => try appendFmt(allocator, out, "Binary({s})", [binaryOpToWgsl(op)]),
        .Select => try out.appendSlice(allocator, "Select"),
        .Derivative { axis, ctrl } => {
            const ax: string = switch (axis) {
                .X => "X",
                .Y => "Y",
                .Width => "Width",
            };
            const ct: string = switch (ctrl) {
                .Coarse => "Coarse",
                .Fine => "Fine",
                .None => "None",
            };
            try appendFmt(allocator, out, "Deriv({s},{s})", [ax, ct]);
        },
        .Relational { fun } => try appendFmt(allocator, out, "Rel({s})", [relationalFunctionToWgsl(fun)]),
        .Math { fun } => try appendFmt(allocator, out, "Math({s})", [mathFunctionToWgsl(fun)]),
        .As { target } => {
            try out.appendSlice(allocator, "As(");
            try writeTypeInnerWgsl(allocator, out, .Scalar(target), &module.types);
            try out.append(allocator, ')');
        },
        .Bitcast { ty } => try appendFmt(allocator, out, "Bitcast(t{d})", [ty.index()]),
        .CallResult(fref) => try appendFmt(allocator, out, "CallResult(f{d})", [fref.raw()]),
        .AtomicResult { comparison } => {
            try out.appendSlice(allocator, if (comparison) "AtomicResult(cmp)" else "AtomicResult");
        },
        .WorkGroupUniformLoadResult => try out.appendSlice(allocator, "WorkGroupUniformLoadResult"),
        .ArrayLength => try out.appendSlice(allocator, "ArrayLength"),
        .RayQueryVertexPositions { committed } => {
            try out.appendSlice(allocator, if (committed) "RayQueryVertexPos(committed)" else "RayQueryVertexPos(candidate)");
        },
        .RayQueryProceedResult => try out.appendSlice(allocator, "RayQueryProceedResult"),
        .RayQueryGetIntersection { committed } => {
            try out.appendSlice(allocator, if (committed) "RayQueryIntersection(committed)" else "RayQueryIntersection(candidate)");
        },
        .HitObjectQuery => try out.appendSlice(allocator, "HitObjectQuery"),
        .SubgroupBallotResult => try out.appendSlice(allocator, "SubgroupBallotResult"),
        .SubgroupOperationResult => try out.appendSlice(allocator, "SubgroupOperationResult"),
        .CooperativeLoad => try out.appendSlice(allocator, "CooperativeLoad"),
        .CooperativeMultiplyAdd => try out.appendSlice(allocator, "CooperativeMultiplyAdd"),
    }

    if (fi := info.*) {
        if (idx < fi.expressions.items.len) {
            const einfo = fi.expressions.items[idx];
            try out.appendSlice(allocator, "\\n");
            try writeTypeInnerWgsl(allocator, out, einfo.ty.innerWith(&module.types), &module.types);
            try appendFmt(allocator, out, " (refs={d})", [einfo.ref_count]);
        }
    }
    try out.appendSlice(allocator, "\" ]\n");

    // Emit expression data-flow edges
    try writeExpressionEdges(allocator, out, prefix, idx, expr);
}

/// Emits DOT edges from expression `idx` to its operand expressions/globals/locals.
fn writeExpressionEdges(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    prefix: string,
    idx: usize,
    expr: Expression,
): void! {
    switch (expr) {
        .Literal | .ZeroValue | .FunctionArgument | .CallResult | .AtomicResult | .WorkGroupUniformLoadResult | .RayQueryProceedResult | .SubgroupBallotResult | .SubgroupOperationResult => {},
        .Constant(ch) => try appendFmt(allocator, out, "\t\t{s}_e{d} -> c{d} [ style=dotted ]\n", [prefix, idx, ch.index()]),
        .Override(oh) => try appendFmt(allocator, out, "\t\t{s}_e{d} -> o{d} [ style=dotted ]\n", [prefix, idx, oh.index()]),
        .GlobalVariable(gv) => try appendFmt(allocator, out, "\t\t{s}_e{d} -> g{d} [ style=dotted ]\n", [prefix, idx, gv.index()]),
        .LocalVariable(lv) => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_l{d} [ style=dotted ]\n", [prefix, idx, prefix, lv.index()]),
        .Compose { components } => {
            let ci: usize = 0;
            while (ci < components.len) {
                try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"{d}\" ]\n", [prefix, idx, prefix, components[ci].index(), ci]);
                ci += 1;
            }
        },
        .Access { base, index } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"base\" ]\n", [prefix, idx, prefix, base.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"index\" ]\n", [prefix, idx, prefix, index.index()]);
        },
        .AccessIndex { base } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"base\" ]\n", [prefix, idx, prefix, base.index()]);
        },
        .Splat { value } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"value\" ]\n", [prefix, idx, prefix, value.index()]);
        },
        .Swizzle { vector } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"vector\" ]\n", [prefix, idx, prefix, vector.index()]);
        },
        .Load { pointer } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"ptr\" ]\n", [prefix, idx, prefix, pointer.index()]);
        },
        .ImageSample { image, sampler, coordinate, array_index, offset, level, depth_ref } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"image\" ]\n", [prefix, idx, prefix, image.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"sampler\" ]\n", [prefix, idx, prefix, sampler.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"coord\" ]\n", [prefix, idx, prefix, coordinate.index()]);
            if (ai := array_index) {
                try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"array_idx\" ]\n", [prefix, idx, prefix, ai.index()]);
            }
            if (off := offset) {
                try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"offset\" ]\n", [prefix, idx, prefix, off.index()]);
            }
            switch (level) {
                .Exact(e) => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"lod\" ]\n", [prefix, idx, prefix, e.index()]),
                .Bias(b) => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"bias\" ]\n", [prefix, idx, prefix, b.index()]),
                .Gradient { x, y } => {
                    try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"grad_x\" ]\n", [prefix, idx, prefix, x.index()]);
                    try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"grad_y\" ]\n", [prefix, idx, prefix, y.index()]);
                },
                else => {},
            }
            if (dr := depth_ref) {
                try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"depth_ref\" ]\n", [prefix, idx, prefix, dr.index()]);
            }
        },
        .ImageLoad { image, coordinate, array_index, sample, level } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"image\" ]\n", [prefix, idx, prefix, image.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"coord\" ]\n", [prefix, idx, prefix, coordinate.index()]);
            if (ai := array_index) {
                try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"array_idx\" ]\n", [prefix, idx, prefix, ai.index()]);
            }
            if (s := sample) {
                try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"sample\" ]\n", [prefix, idx, prefix, s.index()]);
            }
            if (l := level) {
                try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"level\" ]\n", [prefix, idx, prefix, l.index()]);
            }
        },
        .ImageQuery { image, query } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"image\" ]\n", [prefix, idx, prefix, image.index()]);
            switch (query) {
                .Size { level } => {
                    if (l := level) {
                        try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"level\" ]\n", [prefix, idx, prefix, l.index()]);
                    }
                },
                else => {},
            }
        },
        .Unary { expr: sub } => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d}\n", [prefix, idx, prefix, sub.index()]),
        .Binary { left, right } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"left\" ]\n", [prefix, idx, prefix, left.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"right\" ]\n", [prefix, idx, prefix, right.index()]);
        },
        .Select { condition, accept, reject } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"cond\" ]\n", [prefix, idx, prefix, condition.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"accept\" ]\n", [prefix, idx, prefix, accept.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"reject\" ]\n", [prefix, idx, prefix, reject.index()]);
        },
        .Derivative { expr: sub } => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d}\n", [prefix, idx, prefix, sub.index()]),
        .Relational { argument } => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d}\n", [prefix, idx, prefix, argument.index()]),
        .Math { arg, arg1, arg2, arg3 } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"arg0\" ]\n", [prefix, idx, prefix, arg.index()]);
            if (a1 := arg1) { try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"arg1\" ]\n", [prefix, idx, prefix, a1.index()]); }
            if (a2 := arg2) { try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"arg2\" ]\n", [prefix, idx, prefix, a2.index()]); }
            if (a3 := arg3) { try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"arg3\" ]\n", [prefix, idx, prefix, a3.index()]); }
        },
        .As { expr: sub } => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d}\n", [prefix, idx, prefix, sub.index()]),
        .Bitcast { expr: sub } => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d}\n", [prefix, idx, prefix, sub.index()]),
        .ArrayLength(sub) => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d}\n", [prefix, idx, prefix, sub.index()]),
        .RayQueryVertexPositions { query } => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d}\n", [prefix, idx, prefix, query.index()]),
        .RayQueryGetIntersection { query } => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d}\n", [prefix, idx, prefix, query.index()]),
        .HitObjectQuery { hit_object } => try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d}\n", [prefix, idx, prefix, hit_object.index()]),
        .CooperativeLoad { data } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"ptr\" ]\n", [prefix, idx, prefix, data.pointer.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"stride\" ]\n", [prefix, idx, prefix, data.stride.index()]);
        },
        .CooperativeMultiplyAdd { a, b, c } => {
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"a\" ]\n", [prefix, idx, prefix, a.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"b\" ]\n", [prefix, idx, prefix, b.index()]);
            try appendFmt(allocator, out, "\t\t{s}_e{d} -> {s}_e{d} [ label=\"c\" ]\n", [prefix, idx, prefix, c.index()]);
        },
    }
}

/// Writes a single function or entry point subgraph into `out`.
fn writeFunctionGraph(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    prefix: string,
    title: string,
    module: *const Module,
    func: *const Function,
    info: *const FunctionInfo?,
    options: DotOptions,
): void! {
    try appendFmt(allocator, out, "\tsubgraph cluster_{s} {{\n\t\tlabel=\"", [prefix]);
    try writeDotEscaped(allocator, out, title);
    try out.appendSlice(allocator, "\"\n");

    // 1. Local variables (unless cfg_only)
    if (!options.cfg_only) {
        let li: usize = 0;
        while (li < func.local_variables.len()) {
            const lh = Handle(LocalVariable).fromUsize(li);
            const lv = func.local_variables.get(lh);
            try appendFmt(allocator, out, "\t\t{s}_l{d} [ shape=hexagon label=\"[{d}] ", [prefix, li, li]);
            if (name := lv.name) {
                try writeDotEscaped(allocator, out, name);
            } else {
                try out.appendSlice(allocator, "local");
            }
            try out.appendSlice(allocator, "\" ]\n");
            if (init_expr := lv.init) {
                try appendFmt(allocator, out, "\t\t{s}_l{d} -> {s}_e{d} [ label=\"init\" ]\n", [prefix, li, prefix, init_expr.index()]);
            }
            li += 1;
        }

        // 2. Expression nodes and data-flow edges
        let ei: usize = 0;
        while (ei < func.expressions.len()) {
            const eh = Handle(Expression).fromUsize(ei);
            const expr = func.expressions.get(eh);
            try writeExpressionNode(allocator, out, prefix, eh, expr, module, func, info);
            ei += 1;
        }
    }

    // 3. Statement control-flow graph
    let graph = StatementGraph.init();
    defer graph.deinit(allocator);
    * = try graph.addBlock(allocator, &func.body, Targets{});

    let ni: usize = 0;
    while (ni < graph.nodes.items.len) {
        try appendFmt(
            allocator,
            out,
            "\t\t{s}_s{d} [ shape=square label=\"{s}\" ]\n",
            [prefix, ni, graph.nodes.items[ni]],
        );
        ni += 1;
    }

    for (edge of graph.flow.items) {
        try appendFmt(
            allocator,
            out,
            "\t\t{s}_s{d} -> {s}_s{d} [ arrowhead=tee label=\"{s}\" ]\n",
            [prefix, edge.src, prefix, edge.dst, edge.label],
        );
    }

    for (jump of graph.jumps.items) {
        try appendFmt(
            allocator,
            out,
            "\t\t{s}_s{d} -> {s}_s{d} [ arrowhead=tee style=dashed colorscheme={s} color={d} label=\"{s}\" ]\n",
            [prefix, jump.src, prefix, jump.dst, COLOR_SCHEME, jump.color_id, jump.label],
        );
    }

    if (!options.cfg_only) {
        for (dep of graph.dependencies.items) {
            try appendFmt(
                allocator,
                out,
                "\t\t{s}_e{d} -> {s}_s{d} [ label=\"{s}\" ]\n",
                [prefix, dep.expr.index(), prefix, dep.node, dep.label],
            );
        }

        for (em of graph.emits.items) {
            try appendFmt(
                allocator,
                out,
                "\t\t{s}_s{d} -> {s}_e{d} [ style=dotted ]\n",
                [prefix, em.node, prefix, em.expr.index()],
            );
        }
    }

    for (call of graph.calls.items) {
        try appendFmt(
            allocator,
            out,
            "\t\t{s}_s{d} -> f{d}_s0 [ style=bold label=\"call\" ]\n",
            [prefix, call.node, call.func.index()],
        );
    }

    try out.appendSlice(allocator, "\t}\n");
}

/// Renders a Naga `Module` (and optional `ModuleInfo`) into a Graphviz DOT string.
/// Mirrors `naga::back::dot::write`.
pub fn writeDot(
    allocator: std.mem.Allocator,
    module: *const Module,
    info: (*const ModuleInfo)?,
    options: DotOptions,
): ([]u8)! {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "digraph Module {\n");

    if (!options.cfg_only) {
        try writeGlobalsAndConstants(allocator, &out, module);
    }

    // Emit regular functions
    let fi: usize = 0;
    while (fi < module.functions.len()) {
        const fh = Handle(Function).fromUsize(fi);
        const func = module.functions.getConstPtr(fh);
        let prefix_buf: [32]u8 = [0; 32];
        const prefix = std.fmt.bufPrint(&prefix_buf, "f{d}", [fi]) catch "f0";
        const title = func.name ?? prefix;
        let func_info: (*const FunctionInfo)? = null;
        if (mi := info) {
            if (fi < mi.functions.len()) {
                func_info = mi.functions.getConstPtr(fh);
            }
        }
        try writeFunctionGraph(allocator, &out, prefix, title, module, func, &func_info, options);
        fi += 1;
    }

    // Emit entry points
    let epi: usize = 0;
    while (epi < module.entry_points.items.len) {
        const ep = &module.entry_points.items[epi];
        let prefix_buf: [32]u8 = [0; 32];
        const prefix = std.fmt.bufPrint(&prefix_buf, "ep{d}", [epi]) catch "ep0";
        const title = try std.fmt.allocPrint(allocator, "{s} ({s})", [ep.name, shaderStageName(ep.stage)]);
        defer { unsafe { allocator.free(title); } }
        let ep_info: (*const FunctionInfo)? = null;
        if (mi := info) {
            if (epi < mi.entry_points.items.len) {
                ep_info = &mi.entry_points.items[epi];
            }
        }
        try writeFunctionGraph(allocator, &out, prefix, title, module, &ep.function, &ep_info, options);
        epi += 1;
    }

    try out.appendSlice(allocator, "}\n");
    return out.toOwnedSlice(allocator);
}
