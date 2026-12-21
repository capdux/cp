// MSL backend: expression hoisting, mesh & task shaders, image/texture operations,
// atomic operations, and subgroup/simdgroup operations.
// Ported from `naga-31.0.1/src/back/msl/{hoist.rs,mesh_shader.rs,writer.rs}`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Handle, Range, Arena, HandleSet } from "./arena.cp";
import {
    Type, TypeInner, Scalar, ScalarKind, VectorSize, AddressSpace, StorageAccess,
    ImageDimension, ImageClass, StructMember, BuiltIn, Binding, ArraySize,
} from "./ir_types.cp";
import {
    Expression, GlobalVariable, LocalVariable, AtomicFunction, SampleLevel,
    ImageQuery, SwizzleComponent, Direction, GatherMode, SubgroupOperation,
    CollectiveOperation, BallotFindBitOrder,
} from "./ir_expr.cp";
import {
    Block, Statement, SwitchCase, RayQueryFunction, RayPipelineFunction,
    HitObjectFunction, Function, EntryPoint, Module, Barrier, GlobalUse,
    ShaderStage, MeshOutputTopology, MeshStageInfo,
} from "./ir_stmt.cp";
import { NameKey } from "./proc_namer.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";
import { INDENT, Level, COMPONENTS } from "./back_common.cp";
import {
    MSL_NAMESPACE, WRAPPED_ARRAY_FIELD, ATOMIC_REFERENCE, ATOMIC_COMP_EXCH_FUNCTION,
    IMAGE_LOAD_EXTERNAL_FUNCTION, IMAGE_SIZE_EXTERNAL_FUNCTION,
    IMAGE_SAMPLE_BASE_CLAMP_TO_EDGE_FUNCTION, CLAMPED_LOD_LOAD_PREFIX,
    BoundsCheckPolicy, TaskDispatchLimits, Options, LocationMode,
    ResolvedBinding, EntryPointArgument, MslError,
} from "./back_msl_types.cp";
import {
    MslWriterCore, ExpressionContext, PutExprFn, scalarToMslName, putNumericType,
    writeTypeHandle, writeTypedGlobalVariable, putConstExpression, writeBarrier,
    atomicFunctionToMsl32, atomicFunctionToMsl64,
} from "./back_msl_writer_types.cp";
import { WriteResultAssignFn } from "./back_msl_ray.cp";

// ============================================================================
// Callback Function Pointer Types & Internal Formatting Helpers
// ============================================================================

/// Callback signature for emitting a pointer access chain under a bounds check policy.
pub type PutAccessChainFn = *const fn(
    writer: *MslWriterCore, allocator: std.mem.Allocator, pointer: Handle(Expression),
    policy: BoundsCheckPolicy, context: *const ExpressionContext,
) void!anyerror;

/// Callback signature for emitting `ReadZeroSkipWrite` bounds checks for an access chain.
/// Returns `true` if at least one bounds check expression was emitted.
pub type PutBoundsChecksFn = *const fn(
    writer: *MslWriterCore, allocator: std.mem.Allocator, pointer: Handle(Expression),
    context: *const ExpressionContext, level: Level, prefix: string,
) bool!anyerror;

/// Callback signature for emitting the MSL type of a baked temporary expression.
pub type PutBakedTypeFn = *const fn(
    writer: *MslWriterCore, allocator: std.mem.Allocator,
    handle: Handle(Expression), context: *const ExpressionContext,
) void!anyerror;

/// Re-exported callback aliases from `back_msl_writer_types` and `back_msl_ray`.
pub const ExprCallbackType = PutExprFn;
pub const ResultAssignCallbackType = WriteResultAssignFn;

/// Formats and appends a string to `writer.out` without trailing newline.
fn writeFmt(writer: *MslWriterCore, allocator: std.mem.Allocator, comptime fmt: string, args: anytype): void! {
    const s = try std.fmt.allocPrint(allocator, fmt, args);
    defer { unsafe { allocator.free(s); } }
    try writer.writeStr(allocator, s);
}

/// Formats and appends a line (with trailing `\n`) to `writer.out`.
fn writeFmtLine(writer: *MslWriterCore, allocator: std.mem.Allocator, comptime fmt: string, args: anytype): void! {
    const s = try std.fmt.allocPrint(allocator, fmt, args);
    defer { unsafe { allocator.free(s); } }
    try writer.writeLine(allocator, s);
}

// ============================================================================
// Section 1: Expression Hoisting (`hoist.rs`)
// ============================================================================

/// Set of expression handles that must be declared outside a loop so that the
/// loop's `continuing` block (emitted at the top of the `while` loop in MSL)
/// can reference temporaries computed in the loop `body`.
/// Mirrors the candidate/used tracking in `naga::back::msl::hoist`.
pub struct HoistSet {
    set: HandleSet(Expression) = HandleSet(Expression).init(),
    ordered: std.ArrayListUnmanaged(Handle(Expression)) = std.ArrayListUnmanaged(Handle(Expression)).empty,

    pub static fn init(): HoistSet {
        return HoistSet{
            set: HandleSet(Expression).init(),
            ordered: std.ArrayListUnmanaged(Handle(Expression)).empty,
        };
    }

    pub static fn forArena(allocator: std.mem.Allocator, arena: *const Arena(Expression)): HoistSet! {
        return HoistSet{
            set: try HandleSet(Expression).forArena(allocator, arena),
            ordered: std.ArrayListUnmanaged(Handle(Expression)).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.set.deinit(allocator);
        _.ordered.deinit(allocator);
    }

    pub fn clear(*_) {
        _.set.clear();
        _.ordered.clearRetainingCapacity();
    }

    pub fn insert(*_, allocator: std.mem.Allocator, handle: Handle(Expression)): bool! {
        const added = try _.set.insertGrow(allocator, handle);
        if (added) try _.ordered.append(allocator, handle);
        return added;
    }

    pub fn contains(handle: Handle(Expression)): bool { return _.set.contains(handle); }
    pub fn isEmpty(): bool { return _.ordered.items.len == 0; }
    pub fn count(): usize { return _.ordered.items.len; }
    pub fn items(): []const Handle(Expression) { return _.ordered.items; }
}

/// Returns `true` if `expr` is the result of a statement (and therefore has no
/// inline form — it is always stored into a local temporary).
/// Mirrors `naga::back::msl::hoist::is_statement_result`.
pub fn isStatementResult(expr: Expression): bool {
    return switch (expr) {
        .CallResult | .AtomicResult | .WorkGroupUniformLoadResult
        | .SubgroupBallotResult | .SubgroupOperationResult | .RayQueryProceedResult => true,
        else => false,
    };
}

/// Returns `true` if a value of `handle`'s resolved type can be held in a
/// default-initialized local temporary in MSL (`T name = {};`).
/// Mirrors `naga::back::msl::hoist::fits_in_temporary`.
pub fn fitsInTemporary(module: *const Module, info: *const FunctionInfo, handle: Handle(Expression)): bool {
    const res = info.getExpressionType(handle);
    let result = false;
    switch (res) {
        .Handle(ty_handle) => {
            const inner = module.types.get(ty_handle).inner;
            result = switch (inner) {
                .Scalar | .Vector | .Matrix | .Struct | .CooperativeMatrix => true,
                .Array { size } => switch (size) {
                    .Constant => true,
                    .Pending | .Dynamic => false,
                },
                else => false,
            };
        },
        .Value(inner) => {
            result = switch (inner) {
                .Scalar | .Vector | .Matrix | .CooperativeMatrix => true,
                else => false,
            };
        },
    }
    return result;
}

/// Returns `true` if `expr` at `handle` can be hoisted into a default-initialized
/// temporary declared ahead of a loop.
pub fn isHoistableExpression(
    module: *const Module, info: *const FunctionInfo, expr: Expression, handle: Handle(Expression),
): bool {
    if (!fitsInTemporary(module, info, handle)) return false;
    if (isStatementResult(expr)) return true;
    return switch (expr) {
        .Literal | .Constant | .Override | .ZeroValue
        | .FunctionArgument | .GlobalVariable | .LocalVariable => false,
        else => true,
    };
}

/// Returns `true` if `writer` will bake `handle` into a named local temporary
/// when emitting the function body (meaning it must be hoisted if referenced by
/// a loop's `continuing` block).
/// Mirrors `Writer::bakes_expression` used by `hoist_continuing_dependencies`.
pub fn shouldHoistExpression(
    writer: *const MslWriterCore, handle: Handle(Expression), context: *const ExpressionContext,
): bool {
    const expr = context.function.expressions.get(handle);
    if (isStatementResult(expr)) return fitsInTemporary(context.module, context.info, handle);
    const is_baked = writer.need_bake_expressions.contains(handle)
        || context.function.named_expressions.get(handle) != null;
    if (!is_baked) return false;
    return fitsInTemporary(context.module, context.info, handle);
}

/// Collects all expression handles directly defined by `block` (from `Statement.Emit`
/// ranges and statement-result producing statements), in handle order.
/// Mirrors `naga::back::msl::hoist::definitions`.
pub fn collectBlockDefinitions(
    allocator: std.mem.Allocator, expressions: *const Arena(Expression), block: *const Block,
): HandleSet(Expression)! {
    let defined = try HandleSet(Expression).forArena(allocator, expressions);
    errdefer defined.deinit(allocator);

    for (stmt of block.slice()) {
        switch (stmt) {
            .Emit(range) => {
                let idx = range.first;
                while (idx < range.end) {
                    try markExprUsed(allocator, &defined, Handle(Expression).fromU32(idx));
                    idx += 1;
                }
            },
            .Atomic { result } => try markOptionalExprUsed(allocator, &defined, result),
            .Call { result } => try markOptionalExprUsed(allocator, &defined, result),
            .RayQuery { fun } => switch (fun) {
                .Proceed { result } => try markExprUsed(allocator, &defined, result),
                else => {},
            },
            .WorkGroupUniformLoad { result } => try markExprUsed(allocator, &defined, result),
            .SubgroupBallot { result } => try markExprUsed(allocator, &defined, result),
            .SubgroupBallotFindBit { result } => try markExprUsed(allocator, &defined, result),
            .SubgroupGather { result } => try markExprUsed(allocator, &defined, result),
            .SubgroupCollectiveOperation { result } => try markExprUsed(allocator, &defined, result),
            .Block | .If | .Switch | .Loop | .Break | .Continue | .Return | .Kill
            | .ControlBarrier | .MemoryBarrier | .Store | .ImageStore | .ImageAtomic
            | .RayPipelineFunction | .HitObject | .CooperativeStore | .DebugPrintf => {},
        }
    }
    return defined;
}

/// Inserts an expression handle into `used`.
fn markExprUsed(allocator: std.mem.Allocator, used: *HandleSet(Expression), handle: Handle(Expression)): void! {
    * = try used.insertGrow(allocator, handle);
}

/// Inserts an optional expression handle into `used`.
fn markOptionalExprUsed(allocator: std.mem.Allocator, used: *HandleSet(Expression), expr_opt: Handle(Expression)?): void! {
    if (h := expr_opt) * = try used.insertGrow(allocator, h);
}

/// Records all expression handles directly referenced by a block (and nested
/// blocks), including all expressions inside `Statement.Emit` ranges.
/// Mirrors `FunctionTracer::trace_block_including_emits`.
fn traceBlockIncludingEmits(allocator: std.mem.Allocator, block: *const Block, used: *HandleSet(Expression)): void! {
    for (stmt of block.slice()) {
        switch (stmt) {
            .Emit(range) => {
                let idx = range.first;
                while (idx < range.end) {
                    try markExprUsed(allocator, used, Handle(Expression).fromU32(idx));
                    idx += 1;
                }
            },
            .Block(inner_block) => try traceBlockIncludingEmits(allocator, &inner_block, used),
            .If { condition, accept, reject } => {
                try markExprUsed(allocator, used, condition);
                try traceBlockIncludingEmits(allocator, &accept, used);
                try traceBlockIncludingEmits(allocator, &reject, used);
            },
            .Switch { selector, cases } => {
                try markExprUsed(allocator, used, selector);
                for (sc of cases.items) {
                    try traceBlockIncludingEmits(allocator, &sc.body, used);
                }
            },
            .Loop { body, continuing, break_if } => {
                try traceBlockIncludingEmits(allocator, &body, used);
                try traceBlockIncludingEmits(allocator, &continuing, used);
                try markOptionalExprUsed(allocator, used, break_if);
            },
            .Return { value } => try markOptionalExprUsed(allocator, used, value),
            .Store { pointer, value } => {
                try markExprUsed(allocator, used, pointer);
                try markExprUsed(allocator, used, value);
            },
            .ImageStore { image, coordinate, array_index, value } => {
                try markExprUsed(allocator, used, image);
                try markExprUsed(allocator, used, coordinate);
                try markOptionalExprUsed(allocator, used, array_index);
                try markExprUsed(allocator, used, value);
            },
            .Atomic { pointer, fun, value, result } => {
                try markExprUsed(allocator, used, pointer);
                try markExprUsed(allocator, used, value);
                try markOptionalExprUsed(allocator, used, result);
                switch (fun) {
                    .Exchange { compare } => try markOptionalExprUsed(allocator, used, compare),
                    else => {},
                }
            },
            .ImageAtomic { image, coordinate, array_index, value } => {
                try markExprUsed(allocator, used, image);
                try markExprUsed(allocator, used, coordinate);
                try markOptionalExprUsed(allocator, used, array_index);
                try markExprUsed(allocator, used, value);
            },
            .WorkGroupUniformLoad { pointer, result } => {
                try markExprUsed(allocator, used, pointer);
                try markExprUsed(allocator, used, result);
            },
            .Call { arguments, result } => {
                for (arg of arguments.items) {
                    try markExprUsed(allocator, used, arg);
                }
                try markOptionalExprUsed(allocator, used, result);
            },
            .RayQuery { query, fun } => {
                try markExprUsed(allocator, used, query);
                switch (fun) {
                    .Initialize { acceleration_structure, descriptor } => {
                        try markExprUsed(allocator, used, acceleration_structure);
                        try markExprUsed(allocator, used, descriptor);
                    },
                    .Proceed { result } => try markExprUsed(allocator, used, result),
                    .GenerateIntersection { hit_t } => try markExprUsed(allocator, used, hit_t),
                    .ConfirmIntersection | .Terminate | .Begin => {},
                }
            },
            .RayPipelineFunction(rpf) => switch (rpf) {
                .TraceRay { acceleration_structure, descriptor, payload } => {
                    try markExprUsed(allocator, used, acceleration_structure);
                    try markExprUsed(allocator, used, descriptor);
                    try markExprUsed(allocator, used, payload);
                },
            },
            .HitObject { hit_object, fun } => {
                try markExprUsed(allocator, used, hit_object);
                switch (fun) {
                    .RecordEmpty => {},
                    .TraceRay { acceleration_structure, descriptor, payload } => {
                        try markExprUsed(allocator, used, acceleration_structure);
                        try markExprUsed(allocator, used, descriptor);
                        try markExprUsed(allocator, used, payload);
                    },
                    .ExecuteShader { payload } => try markExprUsed(allocator, used, payload),
                    .ReorderThread { hint } => {
                        if (h := hint) {
                            try markExprUsed(allocator, used, h.hint);
                            try markExprUsed(allocator, used, h.bits);
                        }
                    },
                }
            },
            .SubgroupBallot { result, predicate } => {
                try markExprUsed(allocator, used, result);
                try markOptionalExprUsed(allocator, used, predicate);
            },
            .SubgroupGather { mode, argument, result } => {
                try markExprUsed(allocator, used, argument);
                try markExprUsed(allocator, used, result);
                switch (mode) {
                    .Broadcast(idx) | .Shuffle(idx) | .ShuffleDown(idx)
                    | .ShuffleUp(idx) | .ShuffleXor(idx) | .QuadBroadcast(idx) => try markExprUsed(allocator, used, idx),
                    .BroadcastFirst | .QuadSwap => {},
                }
            },
            .SubgroupCollectiveOperation { argument, result } => {
                try markExprUsed(allocator, used, argument);
                try markExprUsed(allocator, used, result);
            },
            .SubgroupBallotFindBit { argument, result } => {
                try markExprUsed(allocator, used, argument);
                try markExprUsed(allocator, used, result);
            },
            .CooperativeStore { target, data } => {
                try markExprUsed(allocator, used, target);
                try markExprUsed(allocator, used, data.pointer);
                try markExprUsed(allocator, used, data.stride);
            },
            .DebugPrintf { arguments } => {
                for (arg of arguments.items) {
                    try markExprUsed(allocator, used, arg);
                }
            },
            .Break | .Continue | .Kill | .ControlBarrier | .MemoryBarrier => {},
        }
    }
}

/// Records all immediate expression operands referenced by `expr` into `used`.
/// Mirrors `ExpressionTracer::trace_expression`.
fn traceExpressionOperands(allocator: std.mem.Allocator, expr: Expression, used: *HandleSet(Expression)): void! {
    switch (expr) {
        .Compose { components } => {
            for (c of components) try markExprUsed(allocator, used, c);
        },
        .Access { base, index } => {
            try markExprUsed(allocator, used, base);
            try markExprUsed(allocator, used, index);
        },
        .AccessIndex { base } => try markExprUsed(allocator, used, base),
        .Splat { value } => try markExprUsed(allocator, used, value),
        .Swizzle { vector } => try markExprUsed(allocator, used, vector),
        .Load { pointer } => try markExprUsed(allocator, used, pointer),
        .ImageSample { image, sampler, coordinate, array_index, offset, level, depth_ref } => {
            try markExprUsed(allocator, used, image);
            try markExprUsed(allocator, used, sampler);
            try markExprUsed(allocator, used, coordinate);
            try markOptionalExprUsed(allocator, used, array_index);
            try markOptionalExprUsed(allocator, used, offset);
            try markOptionalExprUsed(allocator, used, depth_ref);
            switch (level) {
                .Exact(h) | .Bias(h) => try markExprUsed(allocator, used, h),
                .Gradient { x, y } => {
                    try markExprUsed(allocator, used, x);
                    try markExprUsed(allocator, used, y);
                },
                .Auto | .Zero => {},
            }
        },
        .ImageLoad { image, coordinate, array_index, sample, level } => {
            try markExprUsed(allocator, used, image);
            try markExprUsed(allocator, used, coordinate);
            try markOptionalExprUsed(allocator, used, array_index);
            try markOptionalExprUsed(allocator, used, sample);
            try markOptionalExprUsed(allocator, used, level);
        },
        .ImageQuery { image, query } => {
            try markExprUsed(allocator, used, image);
            switch (query) {
                .Size { level } => try markOptionalExprUsed(allocator, used, level),
                .NumLevels | .NumLayers | .NumSamples => {},
            }
        },
        .Unary { expr: inner } => try markExprUsed(allocator, used, inner),
        .Binary { left, right } => {
            try markExprUsed(allocator, used, left);
            try markExprUsed(allocator, used, right);
        },
        .Select { condition, accept, reject } => {
            try markExprUsed(allocator, used, condition);
            try markExprUsed(allocator, used, accept);
            try markExprUsed(allocator, used, reject);
        },
        .Derivative { expr: inner } => try markExprUsed(allocator, used, inner),
        .Relational { argument } => try markExprUsed(allocator, used, argument),
        .Math { arg, arg1, arg2, arg3 } => {
            try markExprUsed(allocator, used, arg);
            try markOptionalExprUsed(allocator, used, arg1);
            try markOptionalExprUsed(allocator, used, arg2);
            try markOptionalExprUsed(allocator, used, arg3);
        },
        .As { expr: inner } => try markExprUsed(allocator, used, inner),
        .Bitcast { expr: inner } => try markExprUsed(allocator, used, inner),
        .ArrayLength(inner) => try markExprUsed(allocator, used, inner),
        .RayQueryVertexPositions { query } => try markExprUsed(allocator, used, query),
        .RayQueryGetIntersection { query } => try markExprUsed(allocator, used, query),
        .HitObjectQuery { hit_object } => try markExprUsed(allocator, used, hit_object),
        .CooperativeLoad { data } => {
            try markExprUsed(allocator, used, data.pointer);
            try markExprUsed(allocator, used, data.stride);
        },
        .CooperativeMultiplyAdd { a, b, c } => {
            try markExprUsed(allocator, used, a);
            try markExprUsed(allocator, used, b);
            try markExprUsed(allocator, used, c);
        },
        .Literal | .Constant | .Override | .ZeroValue | .FunctionArgument
        | .GlobalVariable | .LocalVariable | .CallResult | .AtomicResult
        | .WorkGroupUniformLoadResult | .RayQueryProceedResult
        | .SubgroupBallotResult | .SubgroupOperationResult => {},
    }
}

/// Computes the set of expressions in `function` that `continuing` and `break_if`
/// refer to directly or transitively, stopping traversal at handles in `stop_at`.
/// Mirrors `naga::back::msl::hoist::expressions_used`.
fn collectUsedExpressions(
    allocator: std.mem.Allocator, function: *const Function, continuing: *const Block,
    break_if: Handle(Expression)?, stop_at: *const HandleSet(Expression),
): HandleSet(Expression)! {
    let used = try HandleSet(Expression).forArena(allocator, &function.expressions);
    errdefer used.deinit(allocator);

    try traceBlockIncludingEmits(allocator, continuing, &used);
    try markOptionalExprUsed(allocator, &used, break_if);

    // Traverse expressions in reverse arena order so transitive dependencies
    // are propagated in a single pass.
    let rev_idx = function.expressions.len();
    while (rev_idx > 0) {
        rev_idx -= 1;
        const handle = Handle(Expression).fromUsize(rev_idx);
        if (used.contains(handle) && !stop_at.contains(handle)) {
            try traceExpressionOperands(allocator, function.expressions.get(handle), &used);
        }
    }
    return used;
}

/// Collects the ordered `HoistSet` of expressions defined in `body` that must be
/// hoisted ahead of a loop because `continuing` or `break_if` references them.
/// Mirrors the analysis half of `Writer::hoist_continuing_dependencies`.
pub fn collectHoistedExpressions(
    allocator: std.mem.Allocator, writer: *const MslWriterCore, body: *const Block,
    continuing: *const Block, break_if: Handle(Expression)?, context: *const ExpressionContext,
): HoistSet! {
    let result = try HoistSet.forArena(allocator, &context.function.expressions);
    errdefer result.deinit(allocator);

    let defined = try collectBlockDefinitions(allocator, &context.function.expressions, body);
    defer defined.deinit(allocator);

    let candidates = try HandleSet(Expression).forArena(allocator, &context.function.expressions);
    defer candidates.deinit(allocator);

    const total = context.function.expressions.len();
    let i: usize = 0;
    while (i < total) {
        const handle = Handle(Expression).fromUsize(i);
        if (defined.contains(handle) && shouldHoistExpression(writer, handle, context)) {
            try markExprUsed(allocator, &candidates, handle);
        }
        i += 1;
    }
    if (candidates.isEmpty()) {
        return result;
    }

    let used = try collectUsedExpressions(allocator, context.function, continuing, break_if, &candidates);
    defer used.deinit(allocator);

    let j: usize = 0;
    while (j < total) {
        const handle = Handle(Expression).fromUsize(j);
        if (candidates.contains(handle) && used.contains(handle)) {
            * = try result.insert(allocator, handle);
        }
        j += 1;
    }
    return result;
}

/// Allocates a unique baked temporary variable name for `handle` using `writer.namer`.
fn allocBakedExpressionName(
    writer: *MslWriterCore, allocator: std.mem.Allocator,
    handle: Handle(Expression), context: *const ExpressionContext,
): ([]u8)! {
    if (explicit_name := context.function.named_expressions.get(handle)) {
        return try writer.namer.call(allocator, explicit_name);
    }
    return try std.fmt.allocPrint(allocator, "_e{d}", [handle.index()]);
}

/// Declares temporaries that a loop's `continuing` block needs ahead of the
/// `while (true)` loop and records them in `writer.hoisted_loop_expressions`.
/// Mirrors `Writer::hoist_continuing_dependencies`.
pub fn hoistContinuingDependencies(
    writer: *MslWriterCore, allocator: std.mem.Allocator, level: Level,
    body: *const Block, continuing: *const Block, break_if: Handle(Expression)?,
    context: *const ExpressionContext, comptime put_baked_type: anytype,
): void! {
    let hoisted = try collectHoistedExpressions(allocator, writer, body, continuing, break_if, context);
    defer hoisted.deinit(allocator);

    for (handle of hoisted.items()) {
        const baked_name = try allocBakedExpressionName(writer, allocator, handle, context);
        errdefer { unsafe { allocator.free(baked_name); } }

        try writer.writeLevel(allocator, level);
        try put_baked_type(writer, allocator, handle, context);
        try writeFmtLine(writer, allocator, " {s} = {{}};", [baked_name]);
        try writer.hoisted_loop_expressions.put(allocator, handle, baked_name);
    }
}

// ============================================================================
// Section 2: Mesh Shader & Task Shader Emission (`mesh_shader.rs`)
// ============================================================================

/// Metadata produced when emitting the MSL vertex and primitive output structs
/// for a mesh shader entry point.
/// Mirrors `naga::back::msl::mesh_shader::MeshOutputInfo`.
pub struct MeshOutputInfo {
    out_vertex_ty_name: []u8,
    out_primitive_ty_name: []u8,
    out_vertex_member_names: std.ArrayListUnmanaged(([]u8)?) = std.ArrayListUnmanaged(([]u8)?).empty,
    out_primitive_member_names: std.ArrayListUnmanaged(([]u8)?) = std.ArrayListUnmanaged(([]u8)?).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.out_vertex_ty_name); }
        unsafe { allocator.free(_.out_primitive_ty_name); }
        for (opt of _.out_vertex_member_names.items) {
            if (s := opt) unsafe { allocator.free(s); }
        }
        _.out_vertex_member_names.deinit(allocator);
        for (opt of _.out_primitive_member_names.items) {
            if (s := opt) unsafe { allocator.free(s); }
        }
        _.out_primitive_member_names.deinit(allocator);
    }
}

/// Context passed when emitting Metal mesh (`[[mesh]]`) and object/task (`[[object]]`)
/// shader wrappers and helpers.
/// Mirrors `naga::back::msl::mesh_shader::NestedFunctionInfo`.
pub struct MeshShaderContext {
    options: *const Options,
    ep: *const EntryPoint,
    module: *const Module,
    mod_info: *const ModuleInfo,
    fun_info: *const FunctionInfo,
    args: []const EntryPointArgument,
    local_invocation_index: NameKey? = null,
    nested_name: string,
    outer_name: string,
    out_mesh_info: *const MeshOutputInfo? = null,
    allow_and_force_point_size: bool = false,
}

/// Maps a Naga `MeshOutputTopology` to its Metal `metal::topology::*` identifier.
pub fn meshTopologyToMsl(topology: MeshOutputTopology): string {
    return switch (topology) {
        .Points => "point",
        .Lines => "line",
        .Triangles => "triangle",
    };
}

/// Returns the number of vertex indices per primitive for `topology`.
pub fn meshTopologyIndexCount(topology: MeshOutputTopology): u32 {
    return switch (topology) {
        .Points => 1,
        .Lines => 2,
        .Triangles => 3,
    };
}

/// Returns `true` if `existing` already contains a string equal to `candidate`.
fn stringListContains(existing: []const []u8, candidate: string): bool {
    for (item of existing) {
        if (std.mem.eql(u8, item, candidate)) return true;
    }
    return false;
}

/// Emits the vertex and primitive output structs for a mesh shader entry point
/// and returns the resulting `MeshOutputInfo`.
/// Mirrors `Writer::write_mesh_output_types`.
pub fn writeMeshOutputStruct(
    writer: *MslWriterCore, allocator: std.mem.Allocator, mesh_info: *const MeshStageInfo,
    fun_name: string, module: *const Module, allow_and_force_point_size: bool, options: *const Options,
): MeshOutputInfo! {
    const vert_raw = try std.fmt.allocPrint(allocator, "{s}VertexOutput", [fun_name]);
    defer { unsafe { allocator.free(vert_raw); } }
    const prim_raw = try std.fmt.allocPrint(allocator, "{s}PrimitiveOutput", [fun_name]);
    defer { unsafe { allocator.free(prim_raw); } }

    const vertex_out_name = try writer.namer.call(allocator, vert_raw);
    errdefer { unsafe { allocator.free(vertex_out_name); } }
    const primitive_out_name = try writer.namer.call(allocator, prim_raw);
    errdefer { unsafe { allocator.free(primitive_out_name); } }

    let vertex_member_names = std.ArrayListUnmanaged(([]u8)?).empty;
    errdefer {
        for (opt of vertex_member_names.items) { if (s := opt) unsafe { allocator.free(s); } }
        vertex_member_names.deinit(allocator);
    }

    let primitive_member_names = std.ArrayListUnmanaged(([]u8)?).empty;
    errdefer {
        for (opt of primitive_member_names.items) { if (s := opt) unsafe { allocator.free(s); } }
        primitive_member_names.deinit(allocator);
    }

    let existing_names = ManagedVec<[]u8>.init(allocator);
    defer {
        for (s of existing_names.items) unsafe { allocator.free(s); }
        existing_names.deinit();
    }

    // Pass 0 emits vertex output struct; pass 1 emits primitive output struct.
    let pass: u32 = 0;
    while (pass < 2) {
        const is_primitive = pass == 1;
        const out_name: string = if (is_primitive) primitive_out_name else vertex_out_name;
        const struct_ty = if (is_primitive) mesh_info.primitive_output_type else mesh_info.vertex_output_type;
        const member_names = if (is_primitive) &primitive_member_names else &vertex_member_names;

        try writeFmtLine(writer, allocator, "struct {s} {{", [out_name]);
        const members: []const StructMember = switch (module.types.get(struct_ty).inner) {
            .Struct { members: m } => m,
            else => return error.GenericValidation,
        };

        let has_point_size = false;
        let idx: usize = 0;
        while (idx < members.len) {
            const member = members[idx];
            try member_names.append(allocator, null);
            const binding = member.binding ?? return error.GenericValidation;

            let skip_member = false;
            switch (binding) {
                .BuiltIn(bi) => switch (bi) {
                    .PointSize => {
                        has_point_size = true;
                        if (!allow_and_force_point_size) skip_member = true;
                    },
                    .PointIndex | .LineIndices | .TriangleIndices => skip_member = true,
                    else => {},
                },
                else => {},
            }

            if (!skip_member) {
                const orig_name = writer.getName(.StructMember { ty: struct_ty, member: u32(idx) });
                let member_name: []u8 = undefined;
                if (stringListContains(existing_names.items, orig_name)) {
                    member_name = try writer.namer.call(allocator, orig_name);
                } else {
                    const reserved = try writer.namer.call(allocator, orig_name);
                    unsafe { allocator.free(reserved); }
                    member_name = try unsafe { allocator.dupe(u8, orig_name) };
                }
                errdefer { unsafe { allocator.free(member_name); } }

                let array_len: u32? = null;
                switch (module.types.get(member.ty).inner) {
                    .Array { size } => switch (size) {
                        .Constant(c) => array_len = c,
                        else => {},
                    },
                    else => {},
                }

                const resolved = try options.resolveLocalBinding(binding, .MeshOutput);
                try writer.writeStr(allocator, INDENT);
                try writeTypeHandle(writer, allocator, module, member.ty, StorageAccess.EMPTY, true);
                try writeFmt(writer, allocator, " {s}", [member_name]);
                if (alen := array_len) try writeFmt(writer, allocator, " [{d}]", [alen]);
                try resolved.writeFmt(allocator, &writer.out);
                try writer.writeLine(allocator, ";");

                try existing_names.push(try unsafe { allocator.dupe(u8, member_name) });
                member_names.items[member_names.items.len - 1] = member_name;
            }
            idx += 1;
        }

        if (allow_and_force_point_size && !has_point_size && !is_primitive) {
            try writeFmtLine(writer, allocator, "{s}float _point_size [[point_size]];", [INDENT]);
        }
        try writer.writeLine(allocator, "};");
        pass += 1;
    }

    return MeshOutputInfo{
        out_vertex_ty_name: vertex_out_name,
        out_primitive_ty_name: primitive_out_name,
        out_vertex_member_names: vertex_member_names,
        out_primitive_member_names: primitive_member_names,
    };
}

/// Emits helper declarations required before mesh/task shader wrappers.
/// Validates MSL version support (Metal 3.0+ for mesh/object shaders).
pub fn writeMeshShaderHelpers(writer: *MslWriterCore, allocator: std.mem.Allocator, ctx: *const MeshShaderContext): void! {
    if (ctx.options.lang_version.lt(3, 0)) {
        return error.UnsupportedMeshShader;
    }
    if (ctx.ep.stage == .Task) {
        try writeTaskPayloadWrapper(writer, allocator, ctx.ep, ctx.module, ctx.options);
    }
    if (ctx.ep.stage == .Mesh && ctx.out_mesh_info == null) {
        if (mi := ctx.ep.mesh_info) {
            let info = try writeMeshOutputStruct(
                writer, allocator, &mi, ctx.outer_name, ctx.module, ctx.allow_and_force_point_size, ctx.options,
            );
            info.deinit(allocator);
        }
    }
}

/// Emits an `object_data` payload wrapper declaration for a task/object shader
/// entry point when `ep.task_payload` is present.
pub fn writeTaskPayloadWrapper(
    writer: *MslWriterCore, allocator: std.mem.Allocator, ep: *const EntryPoint,
    module: *const Module, options: *const Options,
): void! {
    if (options.lang_version.lt(3, 0)) return error.UnsupportedMeshShader;
    const payload_gv = ep.task_payload ?? return;
    const gv = module.global_variables.get(payload_gv);
    const payload_name = writer.getName(.GlobalVariable(payload_gv));

    try writer.writeStr(allocator, "// Task payload: object_data ");
    try writeTypeHandle(writer, allocator, module, gv.ty, StorageAccess.EMPTY, false);
    try writeFmtLine(writer, allocator, "& {s} [[payload]]", [payload_name]);
}

/// Finds the struct member in `out_ty` matching `target_builtin` and formats
/// `<mesh_variable_name>.<member_name>`.
fn formatMeshOutputMember(
    writer: *const MslWriterCore, allocator: std.mem.Allocator, module: *const Module,
    out_ty: Handle(Type), mesh_variable_name: string, target_builtin: BuiltIn,
): ([]u8)! {
    const members: []const StructMember = switch (module.types.get(out_ty).inner) {
        .Struct { members: m } => m,
        else => return error.GenericValidation,
    };

    let idx: usize = 0;
    while (idx < members.len) {
        if (binding := members[idx].binding) {
            switch (binding) {
                .BuiltIn(bi) => {
                    if (std.meta.eql(bi, target_builtin)) {
                        const member_name = writer.getName(.StructMember { ty: out_ty, member: u32(idx) });
                        return try std.fmt.allocPrint(allocator, "{s}.{s}", [mesh_variable_name, member_name]);
                    }
                },
                else => {},
            }
        }
        idx += 1;
    }
    return error.GenericValidation;
}

/// Parameter names allocated during `writeMeshEntryPointSetup`.
pub struct MeshEntrySetupResult {
    mesh_out_name: ([]u8)? = null,
    mesh_variable_name: ([]u8)? = null,
    task_grid_name: ([]u8)? = null,
    task_result_name: ([]u8)? = null,
    local_invocation_index: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.mesh_out_name) unsafe { allocator.free(s); }
        if (s := _.mesh_variable_name) unsafe { allocator.free(s); }
        if (s := _.task_grid_name) unsafe { allocator.free(s); }
        if (s := _.task_result_name) unsafe { allocator.free(s); }
        unsafe { allocator.free(_.local_invocation_index); }
    }
}

/// Emits the `[[mesh]]` or `[[object]]` wrapper signature, workgroup variable
/// declarations, nested entry-point invocation, and synchronizing workgroup barrier.
pub fn writeMeshEntryPointSetup(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    ctx: *const MeshShaderContext,
): MeshEntrySetupResult! {
    const em_str: string = switch (ctx.ep.stage) {
        .Mesh => "[[mesh]]",
        .Task => "[[object]]",
        else => return error.UnsupportedMeshShader,
    };
    try writeFmtLine(writer, allocator, "{s} void {s}(", [em_str, ctx.outer_name]);

    let mesh_out_name: ([]u8)? = null;
    errdefer if (s := mesh_out_name) unsafe { allocator.free(s); }
    let mesh_variable_name: ([]u8)? = null;
    errdefer if (s := mesh_variable_name) unsafe { allocator.free(s); }
    let task_grid_name: ([]u8)? = null;
    errdefer if (s := task_grid_name) unsafe { allocator.free(s); }
    let task_result_name: ([]u8)? = null;
    errdefer if (s := task_result_name) unsafe { allocator.free(s); }

    if (mesh_info := ctx.ep.mesh_info) {
        const mesh_out = ctx.out_mesh_info ?? return error.GenericValidation;
        const m_name = try writer.namer.call(allocator, "meshOutput");
        mesh_out_name = m_name;

        const topology_name = meshTopologyToMsl(mesh_info.topology);
        try writeFmtLine(
            writer, allocator,
            "  {s}::mesh<{s}, {s}, {d}, {d}, metal::topology::{s}> {s}",
            [MSL_NAMESPACE, mesh_out.out_vertex_ty_name, mesh_out.out_primitive_ty_name,
             mesh_info.max_vertices, mesh_info.max_primitives, topology_name, m_name],
        );
        mesh_variable_name = try unsafe { allocator.dupe(u8, writer.getName(.GlobalVariable(mesh_info.output_variable))) };
    } else if (ctx.ep.stage == .Task) {
        const g_name = try writer.namer.call(allocator, "nagaMeshGrid");
        task_grid_name = g_name;
        try writeFmtLine(writer, allocator, "  {s}::mesh_grid_properties {s}", [MSL_NAMESPACE, g_name]);
    }

    const local_inv_idx: []u8 = if (key := ctx.local_invocation_index)
        try unsafe { allocator.dupe(u8, writer.getName(key)) }
    else
        try unsafe { allocator.dupe(u8, "__local_invocation_index") };
    errdefer { unsafe { allocator.free(local_inv_idx); } }

    for (arg of ctx.args) {
        try writeFmt(writer, allocator, ", {s} {s}{s}", [arg.ty_name, arg.name, arg.binding]);
        if (init_expr := arg.init) {
            try writer.writeStr(allocator, " = ");
            try putConstExpression(writer, allocator, init_expr, ctx.module, ctx.mod_info, &ctx.module.global_expressions);
        }
        try writer.writeNewline(allocator);
    }
    try writer.writeLine(allocator, ") {");

    // Declare threadgroup-shared workgroup globals inside the mesh wrapper.
    if (ctx.ep.stage == .Mesh) {
        let gv_idx: usize = 0;
        const gv_len = ctx.module.global_variables.len();
        while (gv_idx < gv_len) {
            const gv_handle = Handle(GlobalVariable).fromUsize(gv_idx);
            const gv = ctx.module.global_variables.get(gv_handle);
            if (gv.space == .WorkGroup && !ctx.fun_info.getGlobalUse(gv_handle).isEmpty()) {
                try writer.writeStr(allocator, INDENT);
                try writeTypedGlobalVariable(writer, allocator, ctx.module, gv_handle, GlobalUse.READ.unionWith(GlobalUse.WRITE), false);
                try writer.writeLine(allocator, ";");
            }
            gv_idx += 1;
        }
    }

    try writer.writeStr(allocator, INDENT);
    if (ctx.ep.stage == .Task) {
        const res_name = try writer.namer.call(allocator, "nagaGridSize");
        task_result_name = res_name;
        try writeFmt(writer, allocator, "uint3 {s} = ", [res_name]);
    }

    try writeFmt(writer, allocator, "{s}(", [ctx.nested_name]);
    let is_first = true;
    for (arg of ctx.args) {
        if (!is_first) try writer.writeStr(allocator, ", ");
        is_first = false;
        try writer.writeStr(allocator, arg.name);
    }
    if (ctx.ep.stage == .Mesh) {
        let gv_idx: usize = 0;
        const gv_len = ctx.module.global_variables.len();
        while (gv_idx < gv_len) {
            const gv_handle = Handle(GlobalVariable).fromUsize(gv_idx);
            const gv = ctx.module.global_variables.get(gv_handle);
            if (gv.space == .WorkGroup && !ctx.fun_info.getGlobalUse(gv_handle).isEmpty()) {
                if (!is_first) try writer.writeStr(allocator, ", ");
                is_first = false;
                try writer.writeStr(allocator, writer.getName(.GlobalVariable(gv_handle)));
            }
            gv_idx += 1;
        }
    }
    try writer.writeLine(allocator, ");");
    try writeBarrier(writer, allocator, Barrier.WORK_GROUP, Level.init(1));

    return MeshEntrySetupResult{
        mesh_out_name: mesh_out_name,
        mesh_variable_name: mesh_variable_name,
        task_grid_name: task_grid_name,
        task_result_name: task_result_name,
        local_invocation_index: local_inv_idx,
    };
}

/// Emits the vertex/primitive copy loops (`set_vertex`, `set_index`,
/// `set_primitive`, `set_primitive_count`) for a Metal mesh shader wrapper.
/// Mirrors the mesh shader epilogue in `Writer::write_wrapper_function`.
pub fn writeSetMeshOutputs(
    writer: *MslWriterCore, allocator: std.mem.Allocator, ctx: *const MeshShaderContext,
    mesh_out_name: string, mesh_variable_name: string, local_invocation_index: string,
): void! {
    const mesh_info = ctx.ep.mesh_info ?? return error.GenericValidation;
    const mesh_out = ctx.out_mesh_info ?? return error.GenericValidation;
    const out_ty = ctx.module.global_variables.get(mesh_info.output_variable).ty;

    const vert_count_field = try formatMeshOutputMember(writer, allocator, ctx.module, out_ty, mesh_variable_name, .VertexCount);
    defer { unsafe { allocator.free(vert_count_field); } }
    const prim_count_field = try formatMeshOutputMember(writer, allocator, ctx.module, out_ty, mesh_variable_name, .PrimitiveCount);
    defer { unsafe { allocator.free(prim_count_field); } }

    const vert_count = try std.fmt.allocPrint(allocator, "{s}::min({s}, {d}u)", [MSL_NAMESPACE, vert_count_field, mesh_info.max_vertices]);
    defer { unsafe { allocator.free(vert_count); } }
    const prim_count = try std.fmt.allocPrint(allocator, "{s}::min({s}, {d}u)", [MSL_NAMESPACE, prim_count_field, mesh_info.max_primitives]);
    defer { unsafe { allocator.free(prim_count); } }

    const workgroup_size: u32 = ctx.ep.workgroup_size[0] * ctx.ep.workgroup_size[1] * ctx.ep.workgroup_size[2];

    // Vertex output copy loop
    {
        const vert_index = try writer.namer.call(allocator, "vertexIndex");
        defer { unsafe { allocator.free(vert_index); } }
        const in_array = try formatMeshOutputMember(writer, allocator, ctx.module, out_ty, mesh_variable_name, .Vertices);
        defer { unsafe { allocator.free(in_array); } }

        try writeFmtLine(
            writer, allocator,
            "{s}for(uint {s} = {s}; {s} < {s}; {s} += {d}) {{",
            [INDENT, vert_index, local_invocation_index, vert_index, vert_count, vert_index, workgroup_size],
        );

        const out_vert = try writer.namer.call(allocator, "vertex");
        defer { unsafe { allocator.free(out_vert); } }
        try writeFmtLine(writer, allocator, "{s}{s}{s} {s};", [INDENT, INDENT, mesh_out.out_vertex_ty_name, out_vert]);

        let m_idx: usize = 0;
        while (m_idx < mesh_out.out_vertex_member_names.items.len) {
            if (new_name := mesh_out.out_vertex_member_names.items[m_idx]) {
                const orig_member = writer.getName(.StructMember { ty: mesh_info.vertex_output_type, member: u32(m_idx) });
                try writeFmtLine(
                    writer, allocator,
                    "{s}{s}{s}.{s} = {s}.{s}[{s}].{s};",
                    [INDENT, INDENT, out_vert, new_name, in_array, WRAPPED_ARRAY_FIELD, vert_index, orig_member],
                );
            }
            m_idx += 1;
        }
        try writeFmtLine(writer, allocator, "{s}{s}{s}.set_vertex({s}, {s});", [INDENT, INDENT, mesh_out_name, vert_index, out_vert]);
        try writeFmtLine(writer, allocator, "{s}}}", [INDENT]);
    }

    // Primitive output copy loop
    {
        const prim_index = try writer.namer.call(allocator, "primitiveIndex");
        defer { unsafe { allocator.free(prim_index); } }
        const in_array = try formatMeshOutputMember(writer, allocator, ctx.module, out_ty, mesh_variable_name, .Primitives);
        defer { unsafe { allocator.free(in_array); } }

        try writeFmtLine(
            writer, allocator,
            "{s}for(uint {s} = {s}; {s} < {s}; {s} += {d}) {{",
            [INDENT, prim_index, local_invocation_index, prim_index, prim_count, prim_index, workgroup_size],
        );

        const out_prim = try writer.namer.call(allocator, "primitive");
        defer { unsafe { allocator.free(out_prim); } }
        try writeFmtLine(writer, allocator, "{s}{s}{s} {s};", [INDENT, INDENT, mesh_out.out_primitive_ty_name, out_prim]);

        const num_indices = meshTopologyIndexCount(mesh_info.topology);
        let m_idx: usize = 0;
        while (m_idx < mesh_out.out_primitive_member_names.items.len) {
            const orig_member = writer.getName(.StructMember { ty: mesh_info.primitive_output_type, member: u32(m_idx) });
            if (new_name := mesh_out.out_primitive_member_names.items[m_idx]) {
                try writeFmtLine(
                    writer, allocator,
                    "{s}{s}{s}.{s} = {s}.{s}[{s}].{s};",
                    [INDENT, INDENT, out_prim, new_name, in_array, WRAPPED_ARRAY_FIELD, prim_index, orig_member],
                );
            } else {
                let comp_i: u32 = 0;
                while (comp_i < num_indices) {
                    const comp_suffix: string = if (num_indices == 1) "" else switch (comp_i) {
                        0 => ".x",
                        1 => ".y",
                        2 => ".z",
                        else => ".w",
                    };
                    try writeFmtLine(
                        writer, allocator,
                        "{s}{s}{s}.set_index({s} * {d} + {d}, {s}.{s}[{s}].{s}{s});",
                        [INDENT, INDENT, mesh_out_name, prim_index, num_indices, comp_i,
                         in_array, WRAPPED_ARRAY_FIELD, prim_index, orig_member, comp_suffix],
                    );
                    comp_i += 1;
                }
            }
            m_idx += 1;
        }
        try writeFmtLine(writer, allocator, "{s}{s}{s}.set_primitive({s}, {s});", [INDENT, INDENT, mesh_out_name, prim_index, out_prim]);
        try writeFmtLine(writer, allocator, "{s}}}", [INDENT]);
    }

    // Set primitive count from thread 0
    try writeFmtLine(writer, allocator, "{s}if ({s} == 0u) {{", [INDENT, local_invocation_index]);
    try writeFmtLine(writer, allocator, "{s}{s}{s}.set_primitive_count({s});", [INDENT, INDENT, mesh_out_name, prim_count]);
    try writeFmtLine(writer, allocator, "{s}}}", [INDENT]);
}

/// Emits the `mesh_grid_properties::set_threadgroups_per_grid` call and optional
/// overflow / dispatch-limit clamping for a Metal object (task) shader.
/// Mirrors the task shader epilogue in `Writer::write_wrapper_function`.
pub fn writeMeshGridProperties(
    writer: *MslWriterCore, allocator: std.mem.Allocator, grid_name: string,
    result_name: string, local_invocation_index: string, limits: TaskDispatchLimits?,
): void! {
    const level2 = Level.init(2);
    const level3 = Level.init(3);

    try writeFmtLine(writer, allocator, "{s}if ({s} == 0u) {{", [INDENT, local_invocation_index]);

    if (lim := limits) {
        try writer.writeLevel(allocator, level2);
        try writer.writeLine(allocator, "if (");

        try writer.writeLevel(allocator, level3);
        try writeFmtLine(writer, allocator, "{s}.x > {d}u ||", [result_name, lim.max_mesh_workgroups_per_dim]);
        try writer.writeLevel(allocator, level3);
        try writeFmtLine(writer, allocator, "{s}.y > {d}u ||", [result_name, lim.max_mesh_workgroups_per_dim]);
        try writer.writeLevel(allocator, level3);
        try writeFmtLine(writer, allocator, "{s}.z > {d}u ||", [result_name, lim.max_mesh_workgroups_per_dim]);
        try writer.writeLevel(allocator, level3);
        try writeFmtLine(writer, allocator, "{s}::mulhi({s}.x, {s}.y) != 0u ||", [MSL_NAMESPACE, result_name, result_name]);
        try writer.writeLevel(allocator, level3);
        try writeFmtLine(writer, allocator, "{s}::mulhi({s}.x * {s}.y, {s}.z) != 0u ||", [MSL_NAMESPACE, result_name, result_name, result_name]);
        try writer.writeLevel(allocator, level3);
        try writeFmtLine(writer, allocator, "({s}.x * {s}.y * {s}.z) > {d}u", [result_name, result_name, result_name, lim.max_mesh_workgroups_total]);

        try writer.writeLevel(allocator, level2);
        try writer.writeLine(allocator, ") {");
        try writer.writeLevel(allocator, level3);
        try writeFmtLine(writer, allocator, "{s} = {s}::uint3(0u);", [result_name, MSL_NAMESPACE]);
        try writer.writeLevel(allocator, level2);
        try writer.writeLine(allocator, "}");
    }

    try writer.writeLevel(allocator, level2);
    try writeFmtLine(writer, allocator, "{s}.set_threadgroups_per_grid({s});", [grid_name, result_name]);
    try writeFmtLine(writer, allocator, "{s}}}", [INDENT]);
    try writeFmtLine(writer, allocator, "{s}return;", [INDENT]);
}

/// Emits the complete `[[object]]` (task) or `[[mesh]]` wrapper function.
/// Mirrors `Writer::write_wrapper_function`.
pub fn writeTaskDispatch(writer: *MslWriterCore, allocator: std.mem.Allocator, ctx: *const MeshShaderContext): void! {
    let setup = try writeMeshEntryPointSetup(writer, allocator, ctx);
    defer setup.deinit(allocator);

    if (grid_name := setup.task_grid_name) {
        const res_name = setup.task_result_name ?? return error.GenericValidation;
        try writeMeshGridProperties(writer, allocator, grid_name, res_name, setup.local_invocation_index, ctx.options.task_dispatch_limits);
    } else if (m_out := setup.mesh_out_name) {
        const m_var = setup.mesh_variable_name ?? return error.GenericValidation;
        try writeSetMeshOutputs(writer, allocator, ctx, m_out, m_var, setup.local_invocation_index);
    } else {
        return error.UnsupportedMeshShader;
    }
    try writer.writeLine(allocator, "}");
}

// ============================================================================
// Section 3: Image / Texture Operations (`writer.rs`)
// ============================================================================

/// Represents how a mipmap level-of-detail is passed to an MSL image operation.
/// Under `BoundsCheckPolicy::Restrict`, `ImageLoad` caches the clamped LOD in a
/// temporary `clamped_lod_e{N}` so it is evaluated once.
/// Mirrors `naga::back::msl::writer::LevelOfDetail`.
pub enum LevelOfDetail {
    Direct: Handle(Expression),
    Restricted: Handle(Expression),
}

/// Values needed to select a particular texel for `ImageLoad`, `ImageStore`,
/// and `ImageAtomic`.
/// Mirrors `naga::back::msl::writer::TexelAddress`.
pub struct TexelAddress {
    coordinate: Handle(Expression),
    array_index: Handle(Expression)? = null,
    sample: Handle(Expression)? = null,
    level: LevelOfDetail? = null,
}

/// Returns `true` if `ty` is an `Image` with `.External` class.
pub fn isExternalImage(ty: TypeInner): bool {
    return switch (ty) {
        .Image { class: img_class } => img_class == .External,
        else => false,
    };
}

/// Emits the cached clamped LOD variable name (`clamped_lod_e<index>`).
/// Mirrors `ClampedLod::fmt`.
pub fn writeClampedLodName(writer: *MslWriterCore, allocator: std.mem.Allocator, load: Handle(Expression)): void! {
    try writeFmt(writer, allocator, "{s}{d}", [CLAMPED_LOD_LOAD_PREFIX, load.index()]);
}

/// Emits a `LevelOfDetail` expression (`Direct` expression or `Restricted` cached name).
/// Mirrors `Writer::put_level_of_detail`.
pub fn putLevelOfDetail(
    writer: *MslWriterCore, allocator: std.mem.Allocator, lod: LevelOfDetail,
    context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    switch (lod) {
        .Direct(expr) => try put_expr(writer, allocator, expr, context, true),
        .Restricted(load) => try writeClampedLodName(writer, allocator, load),
    }
}

/// Emits an image coordinate cast to Metal's unsigned integer scalar or vector
/// (`uint(coord)`, `metal::uint2(coord)`, `metal::uint3(coord)`).
/// Coordinates in Naga IR may be signed ints, whereas Metal texture `.read()` /
/// `.write()` / `.atomic_*()` expect `uint` / `uintN`.
/// Mirrors `Writer::put_cast_to_uint_scalar_or_vector`.
pub fn putImageCoordinate(
    writer: *MslWriterCore, allocator: std.mem.Allocator, expr: Handle(Expression),
    context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    switch (context.resolveType(expr)) {
        .Scalar => try putNumericType(writer, allocator, Scalar.U32, null, null),
        .Vector { size } => try putNumericType(writer, allocator, Scalar.U32, size, null),
        else => return error.GenericValidation,
    }
    try writer.writeByte(allocator, '(');
    try put_expr(writer, allocator, expr, context, true);
    try writer.writeByte(allocator, ')');
}

/// Emits the optional Metal sampling LOD argument (`, metal::level(...)`,
/// `, metal::bias(...)`, or `, metal::gradient{2d,3d,cube}(...)`).
/// Mirrors `Writer::put_image_sample_level`.
pub fn writeSampleLevel(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    level: SampleLevel, context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    const has_levels = context.imageNeedsLod(image);
    switch (level) {
        .Auto | .Zero => {},
        .Exact(h) => {
            if (has_levels) {
                try writeFmt(writer, allocator, ", {s}::level(", [MSL_NAMESPACE]);
                try put_expr(writer, allocator, h, context, true);
                try writer.writeByte(allocator, ')');
            }
        },
        .Bias(h) => {
            if (has_levels) {
                try writeFmt(writer, allocator, ", {s}::bias(", [MSL_NAMESPACE]);
                try put_expr(writer, allocator, h, context, true);
                try writer.writeByte(allocator, ')');
            }
        },
        .Gradient { x, y } => {
            if (has_levels) {
                const dim: ImageDimension = switch (context.resolveType(image)) {
                    .Image { dim: d } => d,
                    else => return error.GenericValidation,
                };
                const gradient_fn: string = switch (dim) {
                    .D2 => "gradient2d",
                    .D3 => "gradient3d",
                    .Cube => "gradientcube",
                    .D1 => return error.GenericValidation,
                };
                try writeFmt(writer, allocator, ", {s}::{s}(", [MSL_NAMESPACE, gradient_fn]);
                try put_expr(writer, allocator, x, context, true);
                try writer.writeStr(allocator, ", ");
                try put_expr(writer, allocator, y, context, true);
                try writer.writeByte(allocator, ')');
            }
        },
    }
}

/// Emits the Metal `metal::component::{x,y,z,w}` argument for `texture.gather(...)`,
/// inserting a default `metal::int2(0)` offset when required by MSL overload rules.
/// Mirrors the gather component tail of `Expression::ImageSample` in `writer.rs`.
pub fn writeGatherComponent(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    gather: SwizzleComponent?, has_offset: bool, context: *const ExpressionContext,
): void! {
    const comp = gather ?? return;
    if (comp == .X) return;

    const is_cube_map = switch (context.resolveType(image)) {
        .Image { dim } => dim == .Cube,
        else => false,
    };

    // Offset always comes before the gather component, except on cube maps where offset is not applicable.
    if (!has_offset && !is_cube_map) {
        try writeFmt(writer, allocator, ", {s}::int2(0)", [MSL_NAMESPACE]);
    }

    const letter = COMPONENTS[comp.index()];
    try writeFmt(writer, allocator, ", {s}::component::", [MSL_NAMESPACE]);
    try writer.writeByte(allocator, letter);
}

/// Emits an `Expression.ImageSample` (including `clamp_to_edge` external/base
/// sampling, `sample`, `gather`, `sample_compare`, `gather_compare`, array index,
/// depth reference, sample level, offset, and gather component).
/// Mirrors `Expression::ImageSample` in `Writer::put_expression`.
pub fn putImageSample(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    sampler: Handle(Expression), gather: SwizzleComponent?, coordinate: Handle(Expression),
    array_index: Handle(Expression)?, offset: Handle(Expression)?, level: SampleLevel,
    depth_ref: Handle(Expression)?, clamp_to_edge: bool, context: *const ExpressionContext,
    comptime put_expr: anytype,
): void! {
    if (clamp_to_edge) {
        const is_base_clamp = gather == null && array_index == null && offset == null
            && depth_ref == null && level == .Zero;
        if (!is_base_clamp) return error.GenericValidation;

        try writeFmt(writer, allocator, "{s}(", [IMAGE_SAMPLE_BASE_CLAMP_TO_EDGE_FUNCTION]);
        try put_expr(writer, allocator, image, context, true);
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, sampler, context, true);
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, coordinate, context, true);
        try writer.writeByte(allocator, ')');
        return;
    }

    const main_op: string = if (gather != null) "gather" else "sample";
    const comparison_op: string = if (depth_ref != null) "_compare" else "";

    try put_expr(writer, allocator, image, context, false);
    try writeFmt(writer, allocator, ".{s}{s}(", [main_op, comparison_op]);
    try put_expr(writer, allocator, sampler, context, true);
    try writer.writeStr(allocator, ", ");
    try put_expr(writer, allocator, coordinate, context, true);

    if (arr := array_index) {
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, arr, context, true);
    }
    if (dref := depth_ref) {
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, dref, context, true);
    }

    try writeSampleLevel(writer, allocator, image, level, context, put_expr);

    if (off := offset) {
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, off, context, true);
    }

    try writeGatherComponent(writer, allocator, image, gather, offset != null, context);
    try writer.writeByte(allocator, ')');
}

/// Emits a single Metal texture query method call (`image.get_<query>([level])`).
/// Mirrors `Writer::put_image_query`.
fn putImageQueryMethod(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    query_name: string, level: LevelOfDetail?, context: *const ExpressionContext,
    comptime put_expr: anytype,
): void! {
    try put_expr(writer, allocator, image, context, false);
    try writeFmt(writer, allocator, ".get_{s}(", [query_name]);
    if (lod := level) try putLevelOfDetail(writer, allocator, lod, context, put_expr);
    try writer.writeByte(allocator, ')');
}

/// Emits a Metal texture size query (`width` / `uint2(width, height)` /
/// `uint3(width, height, depth)` / `uint2(width)` for cube / external helper).
/// Mirrors `Writer::put_image_size_query`.
pub fn putImageSizeQuery(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    level: LevelOfDetail?, kind: ScalarKind, context: *const ExpressionContext,
    comptime put_expr: anytype,
): void! {
    const img_ty = context.resolveType(image);
    if (isExternalImage(img_ty)) {
        try writeFmt(writer, allocator, "{s}(", [IMAGE_SIZE_EXTERNAL_FUNCTION]);
        try put_expr(writer, allocator, image, context, true);
        try writer.writeByte(allocator, ')');
        return;
    }

    const dim: ImageDimension = switch (img_ty) {
        .Image { dim: d } => d,
        else => return error.GenericValidation,
    };

    const coord_type = scalarToMslName(Scalar{ kind: kind, width: 4 });
    switch (dim) {
        .D1 => {
            // 1D textures in MSL have no mipmaps; omit the level argument.
            if (kind == .Uint) {
                try putImageQueryMethod(writer, allocator, image, "width", null, context, put_expr);
            } else {
                try writer.writeStr(allocator, "int(");
                try putImageQueryMethod(writer, allocator, image, "width", null, context, put_expr);
                try writer.writeByte(allocator, ')');
            }
        },
        .D2 => {
            try writeFmt(writer, allocator, "{s}::{s}2(", [MSL_NAMESPACE, coord_type]);
            try putImageQueryMethod(writer, allocator, image, "width", level, context, put_expr);
            try writer.writeStr(allocator, ", ");
            try putImageQueryMethod(writer, allocator, image, "height", level, context, put_expr);
            try writer.writeByte(allocator, ')');
        },
        .D3 => {
            try writeFmt(writer, allocator, "{s}::{s}3(", [MSL_NAMESPACE, coord_type]);
            try putImageQueryMethod(writer, allocator, image, "width", level, context, put_expr);
            try writer.writeStr(allocator, ", ");
            try putImageQueryMethod(writer, allocator, image, "height", level, context, put_expr);
            try writer.writeStr(allocator, ", ");
            try putImageQueryMethod(writer, allocator, image, "depth", level, context, put_expr);
            try writer.writeByte(allocator, ')');
        },
        .Cube => {
            try writeFmt(writer, allocator, "{s}::{s}2(", [MSL_NAMESPACE, coord_type]);
            try putImageQueryMethod(writer, allocator, image, "width", level, context, put_expr);
            try writer.writeByte(allocator, ')');
        },
    }
}

/// Emits an `Expression.ImageQuery` (`Size`, `NumLevels`, `NumLayers`, `NumSamples`).
/// Mirrors `Expression::ImageQuery` in `Writer::put_expression`.
pub fn putImageQuery(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    query: ImageQuery, context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    switch (query) {
        .Size { level } => {
            const lod: LevelOfDetail? = if (l := level) .Direct(l) else null;
            try putImageSizeQuery(writer, allocator, image, lod, .Uint, context, put_expr);
        },
        .NumLevels => {
            try put_expr(writer, allocator, image, context, false);
            try writer.writeStr(allocator, ".get_num_mip_levels()");
        },
        .NumLayers => {
            try put_expr(writer, allocator, image, context, false);
            try writer.writeStr(allocator, ".get_array_size()");
        },
        .NumSamples => {
            try put_expr(writer, allocator, image, context, false);
            try writer.writeStr(allocator, ".get_num_samples()");
        },
    }
}

/// Emits `<image_size> - 1` for clamping texel coordinates under `BoundsCheckPolicy::Restrict`.
/// Mirrors `Writer::put_image_coordinate_limits`.
pub fn putImageCoordinateLimits(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    level: LevelOfDetail?, context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    try putImageSizeQuery(writer, allocator, image, level, .Uint, context, put_expr);
    try writer.writeStr(allocator, " - 1");
}

/// Emits `metal::min(uint(<index>), <image>.<limit_method>() - 1)` for
/// restricted mip levels, array indices, and sample indices.
/// Mirrors `Writer::put_restricted_scalar_image_index`.
pub fn putRestrictedScalarImageIndex(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    index: Handle(Expression), limit_method: string, context: *const ExpressionContext,
    comptime put_expr: anytype,
): void! {
    try writeFmt(writer, allocator, "{s}::min(uint(", [MSL_NAMESPACE]);
    try put_expr(writer, allocator, index, context, true);
    try writer.writeStr(allocator, "), ");
    try put_expr(writer, allocator, image, context, false);
    try writeFmt(writer, allocator, ".{s}() - 1)", [limit_method]);
}

/// Emits a clamped `uint clamped_lod_e<N> = metal::min(uint(lod), image.get_num_mip_levels() - 1);`
/// statement ahead of an `ImageLoad` when `BoundsCheckPolicy::Restrict` is active.
/// Mirrors `Writer::put_cache_restricted_level`.
pub fn putCacheRestrictedLevel(
    writer: *MslWriterCore, allocator: std.mem.Allocator, load: Handle(Expression),
    image: Handle(Expression), mip_level: Handle(Expression)?, indent: Level,
    context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    const lod_expr = mip_level ?? return;
    if (context.policies.image_load != .Restrict || !context.imageNeedsLod(image)) return;

    try writer.writeLevel(allocator, indent);
    try writer.writeStr(allocator, "uint ");
    try writeClampedLodName(writer, allocator, load);
    try writer.writeStr(allocator, " = ");
    try putRestrictedScalarImageIndex(writer, allocator, image, lod_expr, "get_num_mip_levels", context, put_expr);
    try writer.writeLine(allocator, ";");
}

/// Emits restricted texel address arguments for `.read(...)` under
/// `BoundsCheckPolicy::Restrict`.
/// Mirrors `Writer::put_restricted_texel_address`.
fn putRestrictedTexelAddress(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    address: *const TexelAddress, context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    try writeFmt(writer, allocator, "{s}::min(", [MSL_NAMESPACE]);
    try putImageCoordinate(writer, allocator, address.coordinate, context, put_expr);
    try writer.writeStr(allocator, ", ");
    try putImageCoordinateLimits(writer, allocator, image, address.level, context, put_expr);
    try writer.writeByte(allocator, ')');

    if (arr := address.array_index) {
        try writer.writeStr(allocator, ", ");
        try putRestrictedScalarImageIndex(writer, allocator, image, arr, "get_array_size", context, put_expr);
    }
    if (samp := address.sample) {
        try writer.writeStr(allocator, ", ");
        try putRestrictedScalarImageIndex(writer, allocator, image, samp, "get_num_samples", context, put_expr);
    }
    if (lod := address.level) {
        try writer.writeStr(allocator, ", ");
        try putLevelOfDetail(writer, allocator, lod, context, put_expr);
    }
}

/// Emits a boolean MSL expression that evaluates to `true` iff `address` is in
/// bounds for `image` (checking mip level, sample index, array index, and coordinates).
/// Mirrors `Writer::put_image_access_bounds_check`.
pub fn putImageBoundsCheck(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    address: *const TexelAddress, context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    let conjunction: string = "";

    // Check mip level first so it can safely be passed to size queries below.
    let checked_level: LevelOfDetail? = null;
    if (lod := address.level) {
        try writer.writeStr(allocator, "uint(");
        try putLevelOfDetail(writer, allocator, lod, context, put_expr);
        try writer.writeStr(allocator, ") < ");
        try put_expr(writer, allocator, image, context, true);
        try writer.writeStr(allocator, ".get_num_mip_levels()");
        conjunction = " && ";
        checked_level = lod;
    }

    if (samp := address.sample) {
        try writeFmt(writer, allocator, "{s}uint(", [conjunction]);
        try put_expr(writer, allocator, samp, context, true);
        try writer.writeStr(allocator, ") < ");
        try put_expr(writer, allocator, image, context, true);
        try writer.writeStr(allocator, ".get_num_samples()");
        conjunction = " && ";
    }

    if (arr := address.array_index) {
        try writeFmt(writer, allocator, "{s}uint(", [conjunction]);
        try put_expr(writer, allocator, arr, context, true);
        try writer.writeStr(allocator, ") < ");
        try put_expr(writer, allocator, image, context, true);
        try writer.writeStr(allocator, ".get_array_size()");
        conjunction = " && ";
    }

    const coord_is_vector = switch (context.resolveType(address.coordinate)) {
        .Vector => true,
        else => false,
    };
    try writer.writeStr(allocator, conjunction);
    if (coord_is_vector) try writeFmt(writer, allocator, "{s}::all(", [MSL_NAMESPACE]);
    try putImageCoordinate(writer, allocator, address.coordinate, context, put_expr);
    try writer.writeStr(allocator, " < ");
    try putImageSizeQuery(writer, allocator, image, checked_level, .Uint, context, put_expr);
    if (coord_is_vector) try writer.writeByte(allocator, ')');
}

/// Emits an unchecked `image.read(coord[, array_index][, sample][, level])` call.
/// Mirrors `Writer::put_unchecked_image_load`.
fn putUncheckedImageLoad(
    writer: *MslWriterCore, allocator: std.mem.Allocator, image: Handle(Expression),
    address: *const TexelAddress, context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    try put_expr(writer, allocator, image, context, false);
    try writer.writeStr(allocator, ".read(");
    try putImageCoordinate(writer, allocator, address.coordinate, context, put_expr);
    if (arr := address.array_index) {
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, arr, context, true);
    }
    if (samp := address.sample) {
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, samp, context, true);
    }
    if (lod := address.level) {
        if (context.imageNeedsLod(image)) {
            try writer.writeStr(allocator, ", ");
            try putLevelOfDetail(writer, allocator, lod, context, put_expr);
        }
    }
    try writer.writeByte(allocator, ')');
}

/// Emits an `Expression.ImageLoad`, respecting external textures and the active
/// `BoundsCheckPolicy` (`Restrict`, `ReadZeroSkipWrite`, `Unchecked`).
/// Mirrors `Writer::put_image_load`.
pub fn putImageLoad(
    writer: *MslWriterCore, allocator: std.mem.Allocator, load: Handle(Expression),
    image: Handle(Expression), address: TexelAddress, context: *const ExpressionContext,
    comptime put_expr: anytype,
): void! {
    if (isExternalImage(context.resolveType(image))) {
        try writeFmt(writer, allocator, "{s}(", [IMAGE_LOAD_EXTERNAL_FUNCTION]);
        try put_expr(writer, allocator, image, context, true);
        try writer.writeStr(allocator, ", ");
        try putImageCoordinate(writer, allocator, address.coordinate, context, put_expr);
        try writer.writeByte(allocator, ')');
        return;
    }

    let addr = TexelAddress{
        coordinate: address.coordinate,
        array_index: address.array_index,
        sample: address.sample,
        level: address.level,
    };
    switch (context.policies.image_load) {
        .Restrict => {
            if (addr.level != null) {
                addr.level = if (context.imageNeedsLod(image)) .Restricted(load) else null;
            }
            try put_expr(writer, allocator, image, context, false);
            try writer.writeStr(allocator, ".read(");
            try putRestrictedTexelAddress(writer, allocator, image, &addr, context, put_expr);
            try writer.writeByte(allocator, ')');
        },
        .ReadZeroSkipWrite => {
            writer.put_default_constructible = true;
            try writer.writeByte(allocator, '(');
            try putImageBoundsCheck(writer, allocator, image, &addr, context, put_expr);
            try writer.writeStr(allocator, " ? ");
            try putUncheckedImageLoad(writer, allocator, image, &addr, context, put_expr);
            try writer.writeStr(allocator, ": DefaultConstructible())");
        },
        .Unchecked => try putUncheckedImageLoad(writer, allocator, image, &addr, context, put_expr),
    }
}

/// Emits a `Statement.ImageStore` (`image.write(value, uintN(coord)[, array_index]);`).
/// Mirrors `Writer::put_image_store`.
pub fn putImageStore(
    writer: *MslWriterCore, allocator: std.mem.Allocator, level: Level,
    image: Handle(Expression), address: *const TexelAddress, value: Handle(Expression),
    context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    try writer.writeLevel(allocator, level);
    try put_expr(writer, allocator, image, context, false);
    try writer.writeStr(allocator, ".write(");
    try put_expr(writer, allocator, value, context, true);
    try writer.writeStr(allocator, ", ");
    try putImageCoordinate(writer, allocator, address.coordinate, context, put_expr);
    if (arr := address.array_index) {
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, arr, context, true);
    }
    try writer.writeLine(allocator, ");");
}

/// Maps an `AtomicFunction` to its 32-bit texture atomic method suffix (without `atomic_` prefix).
fn atomicFunctionToTextureMsl32(fun: AtomicFunction): string {
    return switch (fun) {
        .Add => "fetch_add",
        .Subtract => "fetch_sub",
        .And => "fetch_and",
        .InclusiveOr => "fetch_or",
        .ExclusiveOr => "fetch_xor",
        .Min => "fetch_min",
        .Max => "fetch_max",
        .Exchange => "exchange",
    };
}

/// Maps an `AtomicFunction` to its 64-bit texture atomic method suffix (without `atomic_` prefix).
fn atomicFunctionToTextureMsl64(fun: AtomicFunction): string! {
    return switch (fun) {
        .Min => "min",
        .Max => "max",
        else => return error.CapabilityNotSupported,
    };
}

/// Emits a `Statement.ImageAtomic`, including the Apple Metal TBDR driver bug
/// workaround (dead-code `.write(...)` behind an unprovable condition).
/// Mirrors `Writer::put_image_atomic`.
pub fn putImageAtomic(
    writer: *MslWriterCore, allocator: std.mem.Allocator, level: Level,
    image: Handle(Expression), address: *const TexelAddress, fun: AtomicFunction,
    value: Handle(Expression), context: *const ExpressionContext, comptime put_expr: anytype,
): void! {
    const value_ty = context.resolveType(value);
    let is_64 = false;
    if (w := value_ty.scalarWidth()) is_64 = w == 8;
    const op_suffix: string = if (is_64) try atomicFunctionToTextureMsl64(fun) else atomicFunctionToTextureMsl32(fun);

    try writer.writeLevel(allocator, level);
    try put_expr(writer, allocator, image, context, false);
    try writeFmt(writer, allocator, ".atomic_{s}(", [op_suffix]);
    try putImageCoordinate(writer, allocator, address.coordinate, context, put_expr);
    try writer.writeStr(allocator, ", ");
    try put_expr(writer, allocator, value, context, true);
    try writer.writeLine(allocator, ");");

    // Workaround for Apple Metal TBDR driver bug: fragment shader atomic
    // texture writes can drop unless followed by a standard texture write
    // behind an unprovable condition so the driver emits memory barriers.
    let zero_value: string = if (is_64) "ulong4(0uL)" else "uint4(0u)";
    if (sk := value_ty.scalarKind()) {
        if (sk == .Sint) zero_value = "int4(0)";
    }

    const coord_suffix: string = switch (context.resolveType(address.coordinate)) {
        .Scalar => "",
        else => ".x",
    };

    try writer.writeLevel(allocator, level);
    try writer.writeStr(allocator, "if (");
    try put_expr(writer, allocator, address.coordinate, context, true);
    try writeFmt(writer, allocator, "{s} == -99999) {{ ", [coord_suffix]);
    try put_expr(writer, allocator, image, context, false);
    try writeFmt(writer, allocator, ".write({s}, ", [zero_value]);
    try putImageCoordinate(writer, allocator, address.coordinate, context, put_expr);
    if (arr := address.array_index) {
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, arr, context, true);
    }
    try writer.writeLine(allocator, "); }");
}

// ============================================================================
// Section 4: Atomic Operations (`writer.rs`)
// ============================================================================

/// Metal atomic memory ordering specifier.
/// MSL only supports `memory_order_relaxed` for shader atomics.
pub enum AtomicMemoryOrder: u8 {
    Relaxed = 0,
}

/// Emits the Metal memory order constant (`metal::memory_order_relaxed`).
pub fn writeAtomicMemoryOrder(writer: *MslWriterCore, allocator: std.mem.Allocator, order: AtomicMemoryOrder): void! {
    const order_str: string = switch (order) {
        .Relaxed => "memory_order_relaxed",
    };
    try writeFmt(writer, allocator, "{s}::{s}", [MSL_NAMESPACE, order_str]);
}

/// Emits the `device` and `threadgroup` template overloads of
/// `naga_atomic_compare_exchange_weak_explicit` for a predeclared
/// `AtomicCompareExchangeWeakResult(scalar)` struct type.
/// Mirrors `PredeclaredType::AtomicCompareExchangeWeakResult` in `writer.rs`.
pub fn writeAtomicCompareExchangeHelper(
    writer: *MslWriterCore, allocator: std.mem.Allocator, struct_ty: Handle(Type), scalar: Scalar,
): void! {
    const arg_type_name = scalarToMslName(scalar);
    const struct_name = writer.getName(.Type(struct_ty));
    const spaces: [2]string = ["device", "threadgroup"];

    try writer.writeNewline(allocator);
    for (space_name of spaces) {
        try writer.writeLine(allocator, "template <typename A>");
        try writeFmtLine(writer, allocator, "{s} {s}(", [struct_name, ATOMIC_COMP_EXCH_FUNCTION]);
        try writeFmtLine(writer, allocator, "{s}{s} A *atomic_ptr,", [INDENT, space_name]);
        try writeFmtLine(writer, allocator, "{s}{s} cmp,", [INDENT, arg_type_name]);
        try writeFmtLine(writer, allocator, "{s}{s} v", [INDENT, arg_type_name]);
        try writer.writeLine(allocator, ") {");
        try writeFmtLine(writer, allocator, "{s}bool swapped = {s}::atomic_compare_exchange_weak_explicit(", [INDENT, MSL_NAMESPACE]);
        try writeFmtLine(writer, allocator, "{s}{s}atomic_ptr, &cmp, v,", [INDENT, INDENT]);
        try writeFmt(writer, allocator, "{s}{s}", [INDENT, INDENT]);
        try writeAtomicMemoryOrder(writer, allocator, .Relaxed);
        try writer.writeStr(allocator, ", ");
        try writeAtomicMemoryOrder(writer, allocator, .Relaxed);
        try writer.writeNewline(allocator);
        try writeFmtLine(writer, allocator, "{s});", [INDENT]);
        try writeFmtLine(writer, allocator, "{s}return {s}{{cmp, swapped}};", [INDENT, struct_name]);
        try writer.writeLine(allocator, "}");
    }
}

/// Emits an atomic compare-exchange invocation:
/// `naga_atomic_compare_exchange_weak_explicit(&ptr, cmp, val)`.
/// Mirrors the `AtomicFunction::Exchange { compare: Some(cmp) }` arm in `writer.rs`.
pub fn putAtomicCompareExchange(
    writer: *MslWriterCore, allocator: std.mem.Allocator, pointer: Handle(Expression),
    compare: Handle(Expression), value: Handle(Expression), policy: BoundsCheckPolicy,
    context: *const ExpressionContext, comptime put_expr: anytype, comptime put_access_chain: anytype,
): void! {
    try writeFmt(writer, allocator, "{s}({s}", [ATOMIC_COMP_EXCH_FUNCTION, ATOMIC_REFERENCE]);
    try put_access_chain(writer, allocator, pointer, policy, context);
    try writer.writeStr(allocator, ", ");
    try put_expr(writer, allocator, compare, context, true);
    try writer.writeStr(allocator, ", ");
    try put_expr(writer, allocator, value, context, true);
    try writer.writeByte(allocator, ')');
}

/// Emits an atomic load expression:
/// `metal::atomic_load_explicit(&ptr, metal::memory_order_relaxed)`.
/// Mirrors the atomic branch of `Writer::put_unchecked_load`.
pub fn putAtomicLoad(
    writer: *MslWriterCore, allocator: std.mem.Allocator, pointer: Handle(Expression),
    policy: BoundsCheckPolicy, context: *const ExpressionContext, comptime put_access_chain: anytype,
): void! {
    try writeFmt(writer, allocator, "{s}::atomic_load_explicit({s}", [MSL_NAMESPACE, ATOMIC_REFERENCE]);
    try put_access_chain(writer, allocator, pointer, policy, context);
    try writer.writeStr(allocator, ", ");
    try writeAtomicMemoryOrder(writer, allocator, .Relaxed);
    try writer.writeByte(allocator, ')');
}

/// Emits an atomic store statement:
/// `metal::atomic_store_explicit(&ptr, val, metal::memory_order_relaxed);`.
/// Mirrors the atomic branch of `Writer::put_unchecked_store`.
pub fn putAtomicStore(
    writer: *MslWriterCore, allocator: std.mem.Allocator, level: Level,
    pointer: Handle(Expression), value: Handle(Expression), policy: BoundsCheckPolicy,
    context: *const ExpressionContext, comptime put_expr: anytype, comptime put_access_chain: anytype,
): void! {
    try writer.writeLevel(allocator, level);
    try writeFmt(writer, allocator, "{s}::atomic_store_explicit({s}", [MSL_NAMESPACE, ATOMIC_REFERENCE]);
    try put_access_chain(writer, allocator, pointer, policy, context);
    try writer.writeStr(allocator, ", ");
    try put_expr(writer, allocator, value, context, true);
    try writer.writeStr(allocator, ", ");
    try writeAtomicMemoryOrder(writer, allocator, .Relaxed);
    try writer.writeLine(allocator, ");");
}

/// Emits a `Statement.Atomic` (handling 32-bit fetch/exchange, 64-bit min/max,
/// compare-exchange, optional result assignment, and `ReadZeroSkipWrite` bounds checks).
/// Mirrors `Statement::Atomic` in `Writer::put_block`.
pub fn putAtomicStatement(
    writer: *MslWriterCore, allocator: std.mem.Allocator, level: Level,
    pointer: Handle(Expression), fun: AtomicFunction, value: Handle(Expression),
    result: Handle(Expression)?, context: *const ExpressionContext,
    comptime put_expr: anytype, comptime put_access_chain: anytype,
    comptime put_bounds_checks: anytype, comptime write_result_assign: anytype,
): void! {
    try writer.writeLevel(allocator, level);

    let is_64 = false;
    if (w := context.resolveType(value).scalarWidth()) is_64 = w == 8;

    let msl_fn: string = "";
    if (res := result) {
        * = try write_result_assign(writer, allocator, res, context);
        msl_fn = atomicFunctionToMsl32(fun);
    } else if (is_64) {
        msl_fn = try atomicFunctionToMsl64(fun);
    } else {
        msl_fn = atomicFunctionToMsl32(fun);
    }

    const policy = context.chooseBoundsCheckPolicy(pointer);
    let checked = false;
    if (policy == .ReadZeroSkipWrite) {
        checked = try put_bounds_checks(writer, allocator, pointer, context, Level.ZERO, "");
    }
    if (checked) try writer.writeStr(allocator, " ? ");

    let is_cmpxchg = false;
    let cmp_handle: Handle(Expression) = value;
    switch (fun) {
        .Exchange { compare } => {
            if (cmp := compare) {
                is_cmpxchg = true;
                cmp_handle = cmp;
            }
        },
        else => {},
    }

    if (is_cmpxchg) {
        try putAtomicCompareExchange(writer, allocator, pointer, cmp_handle, value, policy, context, put_expr, put_access_chain);
    } else {
        try writeFmt(writer, allocator, "{s}::{s}({s}", [MSL_NAMESPACE, msl_fn, ATOMIC_REFERENCE]);
        try put_access_chain(writer, allocator, pointer, policy, context);
        try writer.writeStr(allocator, ", ");
        try put_expr(writer, allocator, value, context, true);
        try writer.writeStr(allocator, ", ");
        try writeAtomicMemoryOrder(writer, allocator, .Relaxed);
        try writer.writeByte(allocator, ')');
    }

    if (checked) {
        writer.put_default_constructible = true;
        try writer.writeStr(allocator, " : DefaultConstructible()");
    }
    try writer.writeLine(allocator, ";");
}

// ============================================================================
// Section 5: Subgroup / Simdgroup Operations (`writer.rs`)
// ============================================================================

/// Maps a `(CollectiveOperation, SubgroupOperation)` pair to its Metal
/// `simd_*` function name (without `metal::` prefix).
/// Mirrors `Statement::SubgroupCollectiveOperation` in `writer.rs`.
pub fn subgroupOpToMsl(collective_op: CollectiveOperation, op: SubgroupOperation): string! {
    let result: string? = null;
    switch (collective_op) {
        .Reduce => {
            result = switch (op) {
                .All => "simd_all",
                .Any => "simd_any",
                .Add => "simd_sum",
                .Mul => "simd_product",
                .Max => "simd_max",
                .Min => "simd_min",
                .And => "simd_and",
                .Or => "simd_or",
                .Xor => "simd_xor",
            };
        },
        .ExclusiveScan => {
            result = switch (op) {
                .Add => "simd_prefix_exclusive_sum",
                .Mul => "simd_prefix_exclusive_product",
                else => null,
            };
        },
        .InclusiveScan => {
            result = switch (op) {
                .Add => "simd_prefix_inclusive_sum",
                .Mul => "simd_prefix_inclusive_product",
                else => null,
            };
        },
    }
    return result ?? error.UnsupportedFunction;
}

/// Maps a `GatherMode` to its Metal `simd_*` / `quad_*` function name
/// (without `metal::` prefix).
pub fn subgroupGatherModeToMsl(mode: GatherMode): string {
    return switch (mode) {
        .BroadcastFirst => "simd_broadcast_first",
        .Broadcast => "simd_broadcast",
        .Shuffle => "simd_shuffle",
        .ShuffleDown => "simd_shuffle_down",
        .ShuffleUp => "simd_shuffle_up",
        .ShuffleXor => "simd_shuffle_xor",
        .QuadBroadcast => "quad_broadcast",
        .QuadSwap => "quad_shuffle_xor",
    };
}

/// Maps a `Direction` for `GatherMode.QuadSwap` to its MSL lane-XOR mask literal.
pub fn quadSwapDirectionToMsl(dir: Direction): string {
    return switch (dir) {
        .X => "1u",
        .Y => "2u",
        .Diagonal => "3u",
    };
}

/// Emits a `Statement.SubgroupBallot`.
/// `metal::simd_ballot` holds up to 64 lanes (AMD GPUs); lanes 0..31 go into
/// `.x`, lanes 32..63 into `.y`, and `.z`/`.w` are 0 as WGSL specifies.
/// Mirrors `Statement::SubgroupBallot` in `Writer::put_block`.
pub fn putSubgroupBallot(
    writer: *MslWriterCore, allocator: std.mem.Allocator, level: Level,
    result: Handle(Expression), predicate: Handle(Expression)?, context: *const ExpressionContext,
    comptime put_expr: anytype, comptime write_result_assign: anytype,
): void! {
    try writer.writeLevel(allocator, level);
    * = try write_result_assign(writer, allocator, result, context);
    try writeFmt(
        writer, allocator,
        "{s}::uint4(as_type<{s}::uint2>((uint64_t){s}::simd_ballot(",
        [MSL_NAMESPACE, MSL_NAMESPACE, MSL_NAMESPACE],
    );
    if (pred := predicate) {
        try put_expr(writer, allocator, pred, context, true);
    } else {
        try writer.writeStr(allocator, "true");
    }
    try writer.writeLine(allocator, ")), 0, 0);");
}

/// Emits a `Statement.SubgroupCollectiveOperation` (`simd_all`, `simd_sum`,
/// `simd_prefix_inclusive_sum`, etc.).
/// Mirrors `Statement::SubgroupCollectiveOperation` in `Writer::put_block`.
pub fn putSubgroupCollectiveOperation(
    writer: *MslWriterCore, allocator: std.mem.Allocator, level: Level,
    op: SubgroupOperation, collective_op: CollectiveOperation,
    argument: Handle(Expression), result: Handle(Expression), context: *const ExpressionContext,
    comptime put_expr: anytype, comptime write_result_assign: anytype,
): void! {
    const fn_name = try subgroupOpToMsl(collective_op, op);

    try writer.writeLevel(allocator, level);
    * = try write_result_assign(writer, allocator, result, context);
    try writeFmt(writer, allocator, "{s}::{s}(", [MSL_NAMESPACE, fn_name]);
    try put_expr(writer, allocator, argument, context, true);
    try writer.writeLine(allocator, ");");
}

/// Emits a `Statement.SubgroupGather` (`simd_broadcast*`, `simd_shuffle*`,
/// `quad_broadcast`, `quad_shuffle_xor`).
/// Mirrors `Statement::SubgroupGather` in `Writer::put_block`.
pub fn putSubgroupGather(
    writer: *MslWriterCore, allocator: std.mem.Allocator, level: Level,
    mode: GatherMode, argument: Handle(Expression), result: Handle(Expression),
    context: *const ExpressionContext, comptime put_expr: anytype, comptime write_result_assign: anytype,
): void! {
    const fn_name = subgroupGatherModeToMsl(mode);

    try writer.writeLevel(allocator, level);
    * = try write_result_assign(writer, allocator, result, context);
    try writeFmt(writer, allocator, "{s}::{s}(", [MSL_NAMESPACE, fn_name]);
    try put_expr(writer, allocator, argument, context, true);

    switch (mode) {
        .BroadcastFirst => {},
        .Broadcast(index) | .Shuffle(index) | .ShuffleDown(index)
        | .ShuffleUp(index) | .ShuffleXor(index) | .QuadBroadcast(index) => {
            try writer.writeStr(allocator, ", ");
            try put_expr(writer, allocator, index, context, true);
        },
        .QuadSwap(direction) => try writeFmt(writer, allocator, ", {s}", [quadSwapDirectionToMsl(direction)]),
    }
    try writer.writeLine(allocator, ");");
}

/// Emits the least/most significant set bit expression for a single `u32`
/// ballot word, offset by that word's base invocation index (`0`, `32`, `64`, `96`).
/// Mirrors `Writer::put_ballot_find_bit_value`.
fn putBallotFindBitValue(
    writer: *MslWriterCore, allocator: std.mem.Allocator,
    order: BallotFindBitOrder, word: string, base: u32,
): void! {
    switch (order) {
        .Lsb => try writeFmt(writer, allocator, "((({s}::ctz({s}) + 1) % 33) - 1)", [MSL_NAMESPACE, word]),
        .Msb => try writeFmt(
            writer, allocator,
            "{s}::select(31 - {s}::clz({s}), uint(-1), {s} == 0)",
            [MSL_NAMESPACE, MSL_NAMESPACE, word, word],
        ),
    }
    if (base != 0) try writeFmt(writer, allocator, " + {d}u", [base]);
}

/// Word index and invocation base offset for a priority level in `putBallotFindBit`.
struct BallotWordSlot {
    word_index: usize,
    base: u32,
}

/// Maps `(order, priority)` to `(word_index, base)` for the 4-word ballot ternary chain.
fn ballotWordSlot(order: BallotFindBitOrder, priority: u32): BallotWordSlot {
    return switch (order) {
        .Lsb => switch (priority) {
            0 => BallotWordSlot{ word_index: 3, base: 96 },
            1 => BallotWordSlot{ word_index: 2, base: 64 },
            2 => BallotWordSlot{ word_index: 1, base: 32 },
            else => BallotWordSlot{ word_index: 0, base: 0 },
        },
        .Msb => switch (priority) {
            0 => BallotWordSlot{ word_index: 0, base: 0 },
            1 => BallotWordSlot{ word_index: 1, base: 32 },
            2 => BallotWordSlot{ word_index: 2, base: 64 },
            else => BallotWordSlot{ word_index: 3, base: 96 },
        },
    };
}

/// Emits the ternary chain polyfill for `Statement.SubgroupBallotFindBit`.
/// Mirrors `Writer::put_ballot_find_bit`.
fn putBallotFindBit(
    writer: *MslWriterCore, allocator: std.mem.Allocator,
    words: [4][]u8, order: BallotFindBitOrder, priority: u32,
): void! {
    const slot = ballotWordSlot(order, priority);
    const word = words[slot.word_index];

    if (priority == 0) {
        try putBallotFindBitValue(writer, allocator, order, word, slot.base);
    } else {
        try writeFmt(writer, allocator, "({s} != 0u ? ", [word]);
        try putBallotFindBitValue(writer, allocator, order, word, slot.base);
        try writer.writeStr(allocator, " : ");
        try putBallotFindBit(writer, allocator, words, order, priority - 1);
        try writer.writeByte(allocator, ')');
    }
}

/// Emits a `Statement.SubgroupBallotFindBit` polyfill by evaluating each of the
/// four `u32` ballot words once into locals and then emitting the ternary chain.
/// Mirrors `Statement::SubgroupBallotFindBit` in `Writer::put_block`.
pub fn putSubgroupBallotFindBit(
    writer: *MslWriterCore, allocator: std.mem.Allocator, level: Level,
    order: BallotFindBitOrder, argument: Handle(Expression), result: Handle(Expression),
    context: *const ExpressionContext, comptime put_expr: anytype, comptime write_result_assign: anytype,
): void! {
    let words: [4][]u8 = [[], [], [], []];
    let allocated_count: usize = 0;
    defer {
        let k: usize = 0;
        while (k < allocated_count) {
            unsafe { allocator.free(words[k]); }
            k += 1;
        }
    }

    let i: usize = 0;
    while (i < 4) {
        const word_name = try writer.namer.call(allocator, "");
        words[i] = word_name;
        allocated_count = i + 1;

        try writer.writeLevel(allocator, level);
        try writeFmt(writer, allocator, "uint {s} = ", [word_name]);
        try put_expr(writer, allocator, argument, context, true);
        try writer.writeByte(allocator, '.');
        try writer.writeByte(allocator, COMPONENTS[i]);
        try writer.writeLine(allocator, ";");
        i += 1;
    }

    try writer.writeLevel(allocator, level);
    * = try write_result_assign(writer, allocator, result, context);
    try putBallotFindBit(writer, allocator, words, order, 3);
    try writer.writeLine(allocator, ";");
}
