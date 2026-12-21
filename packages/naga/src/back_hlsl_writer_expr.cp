// HLSL backend expression, math, image, storage, atomic, subgroup, and ray-query emitter.
// Ported from `naga-31.0.1/src/back/hlsl/writer.rs` (Part 2: expressions, math, images,
// atomics, subgroups, barriers, and statement helpers).

const std = @import("std");
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    AddressSpace,
    BuiltIn,
    Binding,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    StructMember,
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
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    GatherMode,
    Direction,
    SubgroupOperation,
    CollectiveOperation,
    BallotFindBitOrder,
} from "./ir_expr.cp";
import {
    Block,
    Statement,
    Function,
    EntryPoint,
    Module,
    ShaderStage,
    Barrier,
    RayQueryFunction,
    RayPipelineFunction,
} from "./ir_stmt.cp";
import { NameKey, NameMap, EntryPointIndex } from "./proc_namer.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { BoundsCheckPolicy, BoundsCheckPolicies, IndexableLength } from "./proc_emitter.cp";
import {
    Level,
    INDENT,
    COMPONENTS,
    NeedBakeExpressions,
    FunctionType,
    FunctionCtx,
    BinaryOperation,
    ContinueCtx,
} from "./back_common.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";
import {
    ShaderModel,
    Options,
    Wrapped,
    WrappedZeroValue,
    WrappedArrayLength,
    WrappedImageSample,
    WrappedImageQuery,
    WrappedImageQueryKind,
    WrappedImageLoad,
    WrappedConstructor,
    WrappedMathFunction,
    WrappedUnaryOp,
    WrappedBinaryOp,
    WrappedCast,
    WrappedBitcast,
    SubAccess,
    SAMPLER_HEAP_VAR,
    COMPARISON_SAMPLER_HEAP_VAR,
} from "./back_hlsl_types.cp";
import {
    scalarToHlslStr,
    scalarKindToHlslCast,
    vectorSizeToHlslStr,
    vectorSizeU32,
    imageDimensionCoordCount,
    atomicFunctionToHlslSuffix,
    unaryOpToHlslStr,
    binaryOpToHlslStr,
    relationalFunctionToHlslStr,
    derivativeToHlslStr,
    mathFunctionDirectHlslName,
    subgroupCollectiveToHlslIntrinsic,
    gatherModeToHlslIntrinsic,
    barrierToHlslIntrinsic,
    typeInnerIsMatrix,
    typeInnerIsMatCx2,
    writeHlslLiteral,
    writeHlslScalarOrVector,
    writeHlslMatrixType,
} from "./back_hlsl_conv.cp";
import {
    writeHlslTypePrefix,
    writeHlslTypeArraySuffix,
    writeWrappedArrayLengthFunctionName,
    writeWrappedZeroValueFunctionName,
    writeWrappedConstructorFunctionName,
    writeWrappedImageLoadFunctionName,
    writeWrappedImageSampleFunctionName,
    writeWrappedImageQueryFunctionName,
    writeWrappedMathFunctionName,
    writeWrappedUnaryOpName,
    writeWrappedBinaryOpName,
    writeWrappedCastName,
    writeWrappedBitcastName,
} from "./back_hlsl_help.cp";
import {
    ResolvedSubAccess,
    ResolvedStoreValue,
    findStorageRootGlobal,
    fillAccessChain,
    writeStorageLoad,
    writeStorageStore,
    writeStorageAtomic,
} from "./back_hlsl_storage.cp";
import {
    RayQueryHelperFlags,
    writeRayQueryInitializeChecked,
    writeRayQueryProceedChecked,
    writeRayQueryGenerateIntersectionChecked,
    writeRayQueryConfirmIntersectionChecked,
    writeRayQueryTerminateChecked,
    writeRayQueryGetIntersectionExpr,
    writeRayQueryVertexPositionsExpr,
    writeRayPipelineStatement,
} from "./back_hlsl_ray_mesh.cp";

// ============================================================================
// Constants & Formatting Helpers
// ============================================================================

/// Prefix for baked HLSL temporary expression variables.
pub const HLSL_BAKE_PREFIX: string = "_e";

/// Maps an expression handle to its baked HLSL temporary variable name.
pub struct HlslBakedName {
    handle: Handle(Expression),
    name: []u8,
}

/// Format-append helper for HLSL output buffers.
pub fn hlslAppendFmt(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), comptime fmt: string, args: anytype,
): void! {
    const tmp = try std.fmt.allocPrint(allocator, fmt, args);
    defer { unsafe { allocator.free(tmp); } }
    try out.appendSlice(allocator, tmp);
}

/// Writes indentation spaces for `level` into `out`.
pub fn writeHlslIndent(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), level: Level,
): void! {
    let i: usize = 0;
    while (i < level.depth) {
        try out.appendSlice(allocator, INDENT);
        i += 1;
    }
}

/// Returns the single-character swizzle component (`x`, `y`, `z`, `w`).
pub fn hlslSwizzleChar(comp: SwizzleComponent): u8 {
    return switch (comp) {
        .X => 'x',
        .Y => 'y',
        .Z => 'z',
        .W => 'w',
    };
}

/// Writes an HLSL zero/default initializer for type `ty` (`(T)0` or `ZeroValue*()`).
/// Mirrors `Writer::write_default_init`.
pub fn writeHlslDefaultInit(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap, ty: Handle(Type),
): void! {
    const inner = module.types.get(ty).inner;
    switch (inner) {
        .Scalar => |s| {
            try out.append(allocator, '(');
            try out.appendSlice(allocator, try scalarToHlslStr(s));
            try out.appendSlice(allocator, ")0");
        },
        .Vector { size, scalar } => {
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, size, scalar);
            try out.appendSlice(allocator, ")0");
        },
        .Matrix { columns, rows, scalar } => {
            try out.append(allocator, '(');
            try writeHlslMatrixType(allocator, out, columns, rows, scalar);
            try out.appendSlice(allocator, ")0");
        },
        .Struct => {
            try out.append(allocator, '(');
            try writeHlslTypePrefix(allocator, out, module, names, ty);
            try out.appendSlice(allocator, ")0");
        },
        .Array => {
            try out.append(allocator, '(');
            try writeHlslTypePrefix(allocator, out, module, names, ty);
            try writeHlslTypeArraySuffix(allocator, out, module, ty);
            try out.appendSlice(allocator, ")0");
        },
        else => try out.appendSlice(allocator, "0"),
    }
}

/// Writes an HLSL value type name from `TypeInner` (for inline casts, constructors, and temporaries).
pub fn writeHlslValueType(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap, inner: TypeInner,
): void! {
    switch (inner) {
        .Scalar => |s| try out.appendSlice(allocator, try scalarToHlslStr(s)),
        .Vector { size, scalar } => try writeHlslScalarOrVector(allocator, out, size, scalar),
        .Matrix { columns, rows, scalar } => try writeHlslMatrixType(allocator, out, columns, rows, scalar),
        .Atomic => |s| try out.appendSlice(allocator, try scalarToHlslStr(s)),
        .Pointer { base } => try writeHlslTypePrefix(allocator, out, module, names, base),
        .ValuePointer { size, scalar } => try writeHlslScalarOrVector(allocator, out, size, scalar),
        .Array { base } => try writeHlslTypePrefix(allocator, out, module, names, base),
        .RayQuery => try out.appendSlice(allocator, "RayQuery<RAY_FLAG_NONE>"),
        .AccelerationStructure => try out.appendSlice(allocator, "RaytracingAccelerationStructure"),
        else => return error.UnsupportedType,
    }
}

/// Writes an HLSL global constant expression (`module.global_expressions`).
/// Mirrors `Writer::write_const_expression`.
pub fn writeHlslConstExpr(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap, expr_handle: Handle(Expression),
): void! {
    const expr = module.global_expressions.get(expr_handle);
    switch (expr) {
        .Literal => |lit| try writeHlslLiteral(allocator, out, lit),
        .Constant => |ch| {
            if (nm := names.get(.Constant(ch))) {
                try out.appendSlice(allocator, nm);
            } else {
                try writeHlslConstExpr(allocator, out, module, names, module.constants.get(ch).init);
            }
        },
        .Override => |oh| {
            if (nm := names.get(.Override(oh))) {
                try out.appendSlice(allocator, nm);
            } else {
                const ov = module.overrides.get(oh);
                if (init_h := ov.init) {
                    try writeHlslConstExpr(allocator, out, module, names, init_h);
                } else {
                    try writeHlslDefaultInit(allocator, out, module, names, ov.ty);
                }
            }
        },
        .ZeroValue => |ty| try writeHlslDefaultInit(allocator, out, module, names, ty),
        .Compose { ty, components } => {
            const inner = module.types.get(ty).inner;
            switch (inner) {
                .Array | .Struct => {
                    try out.appendSlice(allocator, "{ ");
                    let i: usize = 0;
                    while (i < components.len) {
                        if (i != 0) try out.appendSlice(allocator, ", ");
                        try writeHlslConstExpr(allocator, out, module, names, components[i]);
                        i += 1;
                    }
                    try out.appendSlice(allocator, " }");
                },
                else => {
                    try writeHlslTypePrefix(allocator, out, module, names, ty);
                    try out.append(allocator, '(');
                    let i: usize = 0;
                    while (i < components.len) {
                        if (i != 0) try out.appendSlice(allocator, ", ");
                        try writeHlslConstExpr(allocator, out, module, names, components[i]);
                        i += 1;
                    }
                    try out.append(allocator, ')');
                },
            }
        },
        .Splat { size, value } => {
            const sc = inferHlslGlobalScalar(module, value);
            try writeHlslScalarOrVector(allocator, out, size, sc);
            try out.append(allocator, '(');
            const count = vectorSizeU32(size);
            let i: u32 = 0;
            while (i < count) {
                if (i != 0) try out.appendSlice(allocator, ", ");
                try writeHlslConstExpr(allocator, out, module, names, value);
                i += 1;
            }
            try out.append(allocator, ')');
        },
        .Swizzle { size, vector, pattern } => {
            try writeHlslConstExpr(allocator, out, module, names, vector);
            try out.append(allocator, '.');
            const count = vectorSizeU32(size);
            let i: u32 = 0;
            while (i < count) {
                try out.append(allocator, hlslSwizzleChar(pattern[i]));
                i += 1;
            }
        },
        .Unary { op, expr: inner_e } => {
            try out.appendSlice(allocator, unaryOpToHlslStr(op));
            try out.append(allocator, '(');
            try writeHlslConstExpr(allocator, out, module, names, inner_e);
            try out.append(allocator, ')');
        },
        .Binary { op, left, right } => {
            try out.append(allocator, '(');
            try writeHlslConstExpr(allocator, out, module, names, left);
            try hlslAppendFmt(allocator, out, " {s} ", .{binaryOpToHlslStr(op)});
            try writeHlslConstExpr(allocator, out, module, names, right);
            try out.append(allocator, ')');
        },
        .As { expr: inner_e, target } => {
            try out.append(allocator, '(');
            try out.appendSlice(allocator, try scalarToHlslStr(target));
            try out.appendSlice(allocator, ")(");
            try writeHlslConstExpr(allocator, out, module, names, inner_e);
            try out.append(allocator, ')');
        },
        else => return error.UnsupportedConstExpression,
    }
}

fn inferHlslGlobalScalar(module: *const Module, handle: Handle(Expression)): Scalar {
    return switch (module.global_expressions.get(handle)) {
        .Literal => |lit| lit.scalar(),
        .Constant => |ch| switch (module.types.get(module.constants.get(ch).ty).inner) {
            .Scalar => |s| s,
            .Vector { scalar } => scalar,
            else => Scalar.F32,
        },
        .ZeroValue => |ty| switch (module.types.get(ty).inner) {
            .Scalar => |s| s,
            .Vector { scalar } => scalar,
            else => Scalar.F32,
        },
        .As { target } => target,
        else => Scalar.F32,
    };
}

// ============================================================================
// HlslExprEmitter — Expression & Statement Helper Emission Engine
// ============================================================================

/// Stateful HLSL expression and statement helper emitter.
/// Invoked by `HlslWriter` to emit expressions, math functions, texture ops,
/// storage buffer accesses, atomics, subgroups, ray queries, and barriers.
pub struct HlslExprEmitter {
    module: *const Module,
    info: *const ModuleInfo,
    options: *const Options,
    policies: BoundsCheckPolicies,
    names: *const NameMap,
    wrapped: *Wrapped,
    ray_helpers: *RayQueryHelperFlags,
    need_bake: *const NeedBakeExpressions,
    baked_names: *const std.ArrayListUnmanaged(HlslBakedName),
    continue_ctx: *ContinueCtx,

    /// Looks up a baked temporary name for `handle`, if registered.
    fn lookupBakedName(handle: Handle(Expression)): string? {
        for (entry of _.baked_names.items) {
            if (entry.handle.eql(handle)) {
                return entry.name;
            }
        }
        return null;
    }

    /// Writes a resolved `NameKey` identifier into `out`.
    fn writeNameKey(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), key: NameKey): void! {
        if (nm := _.names.get(key)) {
            try out.appendSlice(allocator, nm);
        } else {
            switch (key) {
                .GlobalVariable => |h| try hlslAppendFmt(allocator, out, "_global_{d}", .{h.index}),
                .Constant => |h| try hlslAppendFmt(allocator, out, "_const_{d}", .{h.index}),
                .Override => |h| try hlslAppendFmt(allocator, out, "_override_{d}", .{h.index}),
                .Type => |h| try hlslAppendFmt(allocator, out, "_type_{d}", .{h.index}),
                .Function => |h| try hlslAppendFmt(allocator, out, "_fn_{d}", .{h.index}),
                .FunctionArgument { arg } => try hlslAppendFmt(allocator, out, "_arg_{d}", .{arg}),
                .EntryPointArgument { arg } => try hlslAppendFmt(allocator, out, "_ep_arg_{d}", .{arg}),
                .FunctionLocal { local } => try hlslAppendFmt(allocator, out, "_local_{d}", .{local.index}),
                .EntryPointLocal { local } => try hlslAppendFmt(allocator, out, "_local_{d}", .{local.index}),
                .StructMember { member } => try hlslAppendFmt(allocator, out, "_member_{d}", .{member}),
                else => try out.appendSlice(allocator, "_unnamed"),
            }
        }
    }

    /// Evaluates an expression into an owned string buffer (used by storage/ray helpers).
    pub fn renderExprToString(
        *_, allocator: std.mem.Allocator, expr_handle: Handle(Expression), ctx: *const FunctionCtx,
    ): ([]u8)! {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        try _.writeExpr(allocator, &buf, expr_handle, ctx);
        return buf.toOwnedSlice(allocator);
    }

    /// Resolves a `SubAccess` chain into `ResolvedSubAccess` with rendered index expressions.
    fn resolveSubAccessChain(
        *_, allocator: std.mem.Allocator, chain: []const SubAccess, ctx: *const FunctionCtx,
        out_resolved: *std.ArrayListUnmanaged(ResolvedSubAccess),
        owned_strings: *std.ArrayListUnmanaged([]u8),
    ): void! {
        for (sa of chain) {
            switch (sa) {
                .BufferOffset { group, offset_index } => {
                    try out_resolved.append(allocator, .BufferOffset { group: group, offset_index: offset_index });
                },
                .Offset => |off| {
                    try out_resolved.append(allocator, .Offset(off));
                },
                .Index { value, stride } => {
                    const idx_str = try _.renderExprToString(allocator, value, ctx);
                    try owned_strings.append(allocator, idx_str);
                    try out_resolved.append(allocator, .Index { expr_str: idx_str, stride: stride });
                },
            }
        }
    }

    // ------------------------------------------------------------------------
    // Expression Emission (`writeExpr`, `writeExprUncached`)
    // ------------------------------------------------------------------------

    /// Emits an HLSL expression for `expr_handle`, using its baked name if previously emitted.
    /// Mirrors `Writer::write_expr`.
    pub fn writeExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        expr_handle: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        if (baked := _.lookupBakedName(expr_handle)) {
            try out.appendSlice(allocator, baked);
            return;
        }
        try _.writeExprUncached(allocator, out, expr_handle, ctx);
    }

    /// Emits an HLSL expression directly without checking the baked-name table.
    pub fn writeExprUncached(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        expr_handle: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const expr = ctx.expressions.get(expr_handle);
        switch (expr) {
            .Literal => |lit| try writeHlslLiteral(allocator, out, lit),
            .Constant => |ch| {
                if (nm := _.names.get(.Constant(ch))) {
                    try out.appendSlice(allocator, nm);
                } else {
                    try writeHlslConstExpr(allocator, out, _.module, _.names, _.module.constants.get(ch).init);
                }
            },
            .Override => |oh| {
                if (nm := _.names.get(.Override(oh))) {
                    try out.appendSlice(allocator, nm);
                } else {
                    const ov = _.module.overrides.get(oh);
                    if (init_h := ov.init) {
                        try writeHlslConstExpr(allocator, out, _.module, _.names, init_h);
                    } else {
                        try writeHlslDefaultInit(allocator, out, _.module, _.names, ov.ty);
                    }
                }
            },
            .ZeroValue => |ty| {
                const wzv = WrappedZeroValue{ ty: ty };
                * = try _.wrapped.addZeroValue(allocator, wzv);
                try writeWrappedZeroValueFunctionName(allocator, out, _.module, _.names, ty);
                try out.appendSlice(allocator, "()");
            },
            .Compose { ty, components } => try _.writeComposeExpr(allocator, out, ty, components, ctx),
            .Access { base, index } => try _.writeAccessExpr(allocator, out, base, index, ctx),
            .AccessIndex { base, index } => try _.writeAccessIndexExpr(allocator, out, base, index, ctx),
            .Splat { size, value } => {
                const val_inner = ctx.resolveType(value, &_.module.types);
                const scalar = switch (val_inner) {
                    .Scalar => |s| s,
                    else => Scalar.F32,
                };
                try writeHlslScalarOrVector(allocator, out, size, scalar);
                try out.append(allocator, '(');
                const count = vectorSizeU32(size);
                let i: u32 = 0;
                while (i < count) {
                    if (i != 0) try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, value, ctx);
                    i += 1;
                }
                try out.append(allocator, ')');
            },
            .Swizzle { size, vector, pattern } => {
                try _.writeExpr(allocator, out, vector, ctx);
                try out.append(allocator, '.');
                const count = vectorSizeU32(size);
                let i: u32 = 0;
                while (i < count) {
                    try out.append(allocator, hlslSwizzleChar(pattern[i]));
                    i += 1;
                }
            },
            .FunctionArgument => |arg_idx| {
                const key: NameKey = switch (ctx.ty) {
                    .Function => |fh| .FunctionArgument { func: fh, arg: arg_idx },
                    .EntryPoint => |ep| .EntryPointArgument { ep: ep, arg: arg_idx },
                };
                try _.writeNameKey(allocator, out, key);
            },
            .GlobalVariable => |gh| try _.writeNameKey(allocator, out, .GlobalVariable(gh)),
            .LocalVariable => |lh| {
                const key: NameKey = switch (ctx.ty) {
                    .Function => |fh| .FunctionLocal { func: fh, local: lh },
                    .EntryPoint => |ep| .EntryPointLocal { ep: ep, local: lh },
                };
                try _.writeNameKey(allocator, out, key);
            },
            .Load { pointer } => try _.writeLoadExpr(allocator, out, pointer, expr_handle, ctx),
            .ImageSample { image, sampler, gather, coordinate, array_index, offset, level, depth_ref, clamp_to_edge } => {
                try _.writeImageSample(
                    allocator, out, image, sampler, gather, coordinate,
                    array_index, offset, level, depth_ref, clamp_to_edge, ctx,
                );
            },
            .ImageLoad { image, coordinate, array_index, sample, level } => {
                try _.writeImageLoad(allocator, out, image, coordinate, array_index, sample, level, ctx);
            },
            .ImageQuery { image, query } => try _.writeImageQuery(allocator, out, image, query, ctx),
            .Unary { op, expr: inner_e } => try _.writeUnaryExpr(allocator, out, op, inner_e, ctx),
            .Binary { op, left, right } => try _.writeBinaryExpr(allocator, out, op, left, right, ctx),
            .Select { condition, accept, reject } => {
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, condition, ctx);
                try out.appendSlice(allocator, " ? ");
                try _.writeExpr(allocator, out, accept, ctx);
                try out.appendSlice(allocator, " : ");
                try _.writeExpr(allocator, out, reject, ctx);
                try out.append(allocator, ')');
            },
            .Derivative { axis, ctrl, expr: inner_e } => {
                try out.appendSlice(allocator, derivativeToHlslStr(axis, ctrl));
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, inner_e, ctx);
                try out.append(allocator, ')');
            },
            .Relational { fun, argument } => {
                try out.appendSlice(allocator, relationalFunctionToHlslStr(fun));
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, argument, ctx);
                try out.append(allocator, ')');
            },
            .Math { fun, arg, arg1, arg2, arg3 } => {
                try _.writeMathExpr(allocator, out, fun, arg, arg1, arg2, arg3, ctx);
            },
            .As { expr: inner_e, target } => try _.writeAsExpr(allocator, out, inner_e, target, ctx),
            .Bitcast { expr: inner_e, ty } => try _.writeBitcastExpr(allocator, out, inner_e, ty, ctx),
            .CallResult | .AtomicResult | .WorkGroupUniformLoadResult | .RayQueryProceedResult | .SubgroupBallotResult | .SubgroupOperationResult => {
                try hlslAppendFmt(allocator, out, "{s}{d}", .{ HLSL_BAKE_PREFIX, expr_handle.index });
            },
            .ArrayLength => |arr_expr| try _.writeArrayLengthExpr(allocator, out, arr_expr, ctx),
            .RayQueryGetIntersection { query, committed } => {
                if (committed) {
                    _.ray_helpers.committed_intersection = true;
                } else {
                    _.ray_helpers.candidate_intersection = true;
                }
                const q_str = try _.renderExprToString(allocator, query, ctx);
                defer { unsafe { allocator.free(q_str); } }
                const t_str = try std.fmt.allocPrint(allocator, "{s}_tracker", .{q_str});
                defer { unsafe { allocator.free(t_str); } }
                try writeRayQueryGetIntersectionExpr(allocator, out, q_str, t_str, committed);
            },
            .RayQueryVertexPositions { query, committed } => {
                if (committed) {
                    _.ray_helpers.committed_vertex_positions = true;
                } else {
                    _.ray_helpers.candidate_vertex_positions = true;
                }
                const q_str = try _.renderExprToString(allocator, query, ctx);
                defer { unsafe { allocator.free(q_str); } }
                const t_str = try std.fmt.allocPrint(allocator, "{s}_tracker", .{q_str});
                defer { unsafe { allocator.free(t_str); } }
                try writeRayQueryVertexPositionsExpr(allocator, out, q_str, t_str, committed);
            },
            .HitObjectQuery | .CooperativeLoad | .CooperativeMultiplyAdd => {
                return error.UnsupportedExpressionInHlsl;
            },
        }
    }

    /// Emits a `Compose` expression using HLSL constructors or `Construct*` wrapped helpers for arrays/structs.
    fn writeComposeExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        ty: Handle(Type), components: []const Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const inner = _.module.types.get(ty).inner;
        switch (inner) {
            .Array | .Struct => {
                * = try _.wrapped.addConstructor(allocator, WrappedConstructor{ ty: ty });
                try writeWrappedConstructorFunctionName(allocator, out, _.module, _.names, ty);
                try out.append(allocator, '(');
                let i: usize = 0;
                while (i < components.len) {
                    if (i != 0) try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, components[i], ctx);
                    i += 1;
                }
                try out.append(allocator, ')');
            },
            else => {
                try writeHlslTypePrefix(allocator, out, _.module, _.names, ty);
                try out.append(allocator, '(');
                let i: usize = 0;
                while (i < components.len) {
                    if (i != 0) try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, components[i], ctx);
                    i += 1;
                }
                try out.append(allocator, ')');
            },
        }
    }

    /// Emits a `Load` expression — dispatching to `ByteAddressBuffer::Load*` for `AddressSpace.Storage`
    /// pointers, or emitting the lvalue directly for uniform/workgroup/private/function pointers.
    fn writeLoadExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        pointer: Handle(Expression), load_handle: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        if (findStorageRootGlobal(_.module, pointer, ctx) != null) {
            let chain = std.ArrayListUnmanaged(SubAccess).empty;
            defer chain.deinit(allocator);
            const root_gh = try fillAccessChain(allocator, _.module, _.options, pointer, ctx, &chain);

            let resolved = std.ArrayListUnmanaged(ResolvedSubAccess).empty;
            defer resolved.deinit(allocator);
            let owned_strs = std.ArrayListUnmanaged([]u8).empty;
            defer {
                for (s of owned_strs.items) unsafe { allocator.free(s); }
                owned_strs.deinit(allocator);
            }
            try _.resolveSubAccessChain(allocator, chain.items, ctx, &resolved, &owned_strs);

            const result_res = ctx.resolveTypeResolution(load_handle);
            try writeStorageLoad(allocator, out, _.module, _.names, root_gh, result_res, &resolved);
            return;
        }
        try _.writeExpr(allocator, out, pointer, ctx);
    }

    /// Emits a dynamic `Access` expression `base[index]` with optional `Restrict` bounds-check clamping.
    fn writeAccessExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        base: Handle(Expression), index: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const base_inner = ctx.resolveType(base, &_.module.types);
        const pointee = switch (base_inner) {
            .Pointer { base: p_base } => _.module.types.get(p_base).inner,
            .ValuePointer { size, scalar } => if (sz := size) TypeInner.Vector { size: sz, scalar: scalar } else TypeInner.Scalar(scalar),
            else => base_inner,
        };

        try _.writeExpr(allocator, out, base, ctx);
        try out.append(allocator, '[');
        if (_.policies.index == .Restrict) {
            const known_len: u32? = switch (pointee) {
                .Vector { size } => vectorSizeU32(size),
                .Matrix { columns } => vectorSizeU32(columns),
                .Array { size } => switch (size) {
                    .Constant => |n| n,
                    else => null,
                },
                else => null,
            };
            if (n := known_len) {
                if (n > 0) {
                    try out.appendSlice(allocator, "min(uint(");
                    try _.writeExpr(allocator, out, index, ctx);
                    try hlslAppendFmt(allocator, out, "), {d}u)", .{n - 1});
                } else {
                    try out.appendSlice(allocator, "0u");
                }
            } else {
                try _.writeExpr(allocator, out, index, ctx);
            }
        } else {
            try _.writeExpr(allocator, out, index, ctx);
        }
        try out.append(allocator, ']');
    }

    /// Emits a static `AccessIndex` expression (`base.x`, `base[i]`, or `base.member`).
    fn writeAccessIndexExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        base: Handle(Expression), index: u32, ctx: *const FunctionCtx,
    ): void! {
        const base_res = ctx.resolveTypeResolution(base);
        const base_inner = base_res.innerWith(&_.module.types);
        const target_handle: Handle(Type)? = switch (base_inner) {
            .Pointer { base: p_base } => p_base,
            else => switch (base_res) {
                .Handle => |th| th,
                .Value => null,
            },
        };
        const pointee = switch (base_inner) {
            .Pointer { base: p_base } => _.module.types.get(p_base).inner,
            .ValuePointer { size, scalar } => if (sz := size) TypeInner.Vector { size: sz, scalar: scalar } else TypeInner.Scalar(scalar),
            else => base_inner,
        };

        try _.writeExpr(allocator, out, base, ctx);
        switch (pointee) {
            .Vector => {
                if (index < 4) {
                    try out.append(allocator, '.');
                    try out.append(allocator, COMPONENTS[index]);
                } else {
                    try hlslAppendFmt(allocator, out, "[{d}]", .{index});
                }
            },
            .Matrix | .Array | .BindingArray => try hlslAppendFmt(allocator, out, "[{d}]", .{index}),
            .Struct => {
                try out.append(allocator, '.');
                if (th := target_handle) {
                    try _.writeNameKey(allocator, out, .StructMember { ty: th, member: index });
                } else {
                    try hlslAppendFmt(allocator, out, "_member_{d}", .{index});
                }
            },
            else => try hlslAppendFmt(allocator, out, "[{d}]", .{index}),
        }
    }

    /// Emits an HLSL unary expression (`-`, `!`, `~`).
    fn writeUnaryExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        op: UnaryOperator, inner_e: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        try out.appendSlice(allocator, unaryOpToHlslStr(op));
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, inner_e, ctx);
        try out.append(allocator, ')');
    }

    /// Emits an HLSL binary expression — using `mul(right, left)` for Naga column-major matrix
    /// multiplications (since HLSL `floatCxR` stores Naga's C columns as HLSL rows!).
    fn writeBinaryExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        op: BinaryOperator, left: Handle(Expression), right: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const left_ty = ctx.resolveType(left, &_.module.types);
        const right_ty = ctx.resolveType(right, &_.module.types);

        // Matrix multiplication in HLSL: Naga matrices are transposed into row-major HLSL layout,
        // so `mat * vec` becomes `mul(vec, mat)`, `vec * mat` becomes `mul(mat, vec)`,
        // and `matA * matB` becomes `mul(matB, matA)`.
        if (op == .Multiply) {
            const left_is_mat = typeInnerIsMatrix(left_ty);
            const right_is_mat = typeInnerIsMatrix(right_ty);
            const left_is_vec = switch (left_ty) { .Vector => true, else => false };
            const right_is_vec = switch (right_ty) { .Vector => true, else => false };
            if ((left_is_mat && (right_is_mat || right_is_vec)) || (left_is_vec && right_is_mat)) {
                try out.appendSlice(allocator, "mul(");
                try _.writeExpr(allocator, out, right, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, left, ctx);
                try out.append(allocator, ')');
                return;
            }
        }

        // Standard infix binary expression
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, left, ctx);
        try hlslAppendFmt(allocator, out, " {s} ", .{binaryOpToHlslStr(op)});
        try _.writeExpr(allocator, out, right, ctx);
        try out.append(allocator, ')');
    }

    /// Emits an HLSL scalar/vector type cast (`Expression.As`).
    fn writeAsExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        inner_e: Handle(Expression), target: Scalar, ctx: *const FunctionCtx,
    ): void! {
        const inner_ty = ctx.resolveType(inner_e, &_.module.types);
        try out.append(allocator, '(');
        switch (inner_ty) {
            .Vector { size } => try writeHlslScalarOrVector(allocator, out, size, target),
            .Matrix { columns, rows } => try writeHlslMatrixType(allocator, out, columns, rows, target),
            else => try out.appendSlice(allocator, try scalarToHlslStr(target)),
        }
        try out.appendSlice(allocator, ")(");
        try _.writeExpr(allocator, out, inner_e, ctx);
        try out.append(allocator, ')');
    }

    /// Emits an HLSL bitcast (`asfloat`, `asint`, `asuint`, `asdouble`, or `naga_bitcast*`).
    fn writeBitcastExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        inner_e: Handle(Expression), ty: Handle(Type), ctx: *const FunctionCtx,
    ): void! {
        const dst_inner = _.module.types.get(ty).inner;
        const dst_scalar = switch (dst_inner) {
            .Scalar => |s| s,
            .Vector { scalar } => scalar,
            else => Scalar.F32,
        };
        const fn_name: string = switch (dst_scalar.kind) {
            .Float => if (dst_scalar.width == 8) "asdouble" else "asfloat",
            .Sint => "asint",
            .Uint => "asuint",
            else => "asuint",
        };
        try out.appendSlice(allocator, fn_name);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, inner_e, ctx);
        try out.append(allocator, ')');
    }

    /// Emits a runtime-sized storage array length query (`NagaBufferLengthRW(...)`).
    fn writeArrayLengthExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        arr_expr: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        if (root_gh := findStorageRootGlobal(_.module, arr_expr, ctx)) {
            const gv = _.module.global_variables.get(root_gh);
            const writable = switch (gv.space) {
                .Storage { access } => access.contains(StorageAccess.STORE),
                else => false,
            };
            const wal = WrappedArrayLength{ writable: writable };
            * = try _.wrapped.addArrayLength(allocator, wal);

            // Compute element stride & base offset of the trailing dynamic array
            let stride: u32 = 4;
            let base_offset: u32 = 0;
            switch (_.module.types.get(gv.ty).inner) {
                .Array { stride: s } => { stride = s; },
                .Struct { members } => {
                    if (members.len > 0) {
                        const last = members[members.len - 1];
                        base_offset = last.offset;
                        switch (_.module.types.get(last.ty).inner) {
                            .Array { stride: s } => { stride = s; },
                            else => {},
                        }
                    }
                },
                else => {},
            }

            const var_name = _.names.get(.GlobalVariable(root_gh)) ?? "_storage";
            try out.appendSlice(allocator, "((");
            try writeWrappedArrayLengthFunctionName(allocator, out, writable);
            try hlslAppendFmt(allocator, out, "({s}) - {d}u) / {d}u)", .{ var_name, base_offset, stride });
            return;
        }
        try out.appendSlice(allocator, "0u");
    }

    // ------------------------------------------------------------------------
    // Math Expressions (`writeMathExpr`)
    // ------------------------------------------------------------------------

    /// Emits an HLSL `Expression.Math` invocation covering all Naga `MathFunction` variants.
    /// Mirrors `Writer::write_math_expression`.
    fn writeMathExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        fun: MathFunction, arg: Handle(Expression),
        arg1: Handle(Expression)?, arg2: Handle(Expression)?, arg3: Handle(Expression)?,
        ctx: *const FunctionCtx,
    ): void! {
        // Fast path for direct 1-to-1 HLSL intrinsics
        if (direct := mathFunctionDirectHlslName(fun)) {
            try out.appendSlice(allocator, direct);
            try out.append(allocator, '(');
            try _.writeExpr(allocator, out, arg, ctx);
            if (a1 := arg1) {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, a1, ctx);
            }
            if (a2 := arg2) {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, a2, ctx);
            }
            if (a3 := arg3) {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, a3, ctx);
            }
            try out.append(allocator, ')');
            return;
        }

        // Special-case HLSL math functions & wrapped helpers
        const arg_inner = ctx.resolveType(arg, &_.module.types);
        const arg_scalar: Scalar = switch (arg_inner) {
            .Scalar => |s| s,
            .Vector { scalar } => scalar,
            .Matrix { scalar } => scalar,
            else => Scalar.F32,
        };
        const arg_size: VectorSize? = switch (arg_inner) {
            .Vector { size } => size,
            else => null,
        };

        switch (fun) {
            .Asinh | .Acosh | .Atanh | .Round | .Modf | .Frexp | .ExtractBits | .InsertBits |
            .CountTrailingZeros | .CountLeadingZeros | .FirstTrailingBit | .FirstLeadingBit |
            .QuantizeToF16 | .Pack4x8snorm | .Pack4x8unorm | .Pack2x16snorm | .Pack2x16unorm |
            .Pack2x16float | .Pack4xI8 | .Pack4xU8 | .Pack4xI8Clamp | .Pack4xU8Clamp |
            .Unpack4x8snorm | .Unpack4x8unorm | .Unpack2x16snorm | .Unpack2x16unorm |
            .Unpack2x16float | .Unpack4xI8 | .Unpack4xU8 | .Dot4I8Packed | .Dot4U8Packed | .Inverse => {
                const wmf = WrappedMathFunction{ fun: fun, scalar: arg_scalar, size: arg_size };
                * = try _.wrapped.addMathFunction(allocator, wmf);
                try writeWrappedMathFunctionName(allocator, out, wmf);
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, arg, ctx);
                if (a1 := arg1) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, a1, ctx);
                }
                if (a2 := arg2) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, a2, ctx);
                }
                if (a3 := arg3) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, a3, ctx);
                }
                try out.append(allocator, ')');
            },
            .Outer => {
                const a1 = arg1 ?? return error.MissingMathArgument;
                try out.appendSlice(allocator, "mul(");
                try _.writeExpr(allocator, out, arg, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, a1, ctx);
                try out.append(allocator, ')');
            },
            .Sign => {
                // HLSL `sign()` returns `int`/`intN`; cast back to float when operand is float
                if (arg_scalar.kind == .Float) {
                    try out.append(allocator, '(');
                    try writeHlslScalarOrVector(allocator, out, arg_size, arg_scalar);
                    try out.appendSlice(allocator, ")(sign(");
                    try _.writeExpr(allocator, out, arg, ctx);
                    try out.appendSlice(allocator, "))");
                } else {
                    try out.appendSlice(allocator, "sign(");
                    try _.writeExpr(allocator, out, arg, ctx);
                    try out.append(allocator, ')');
                }
            },
            .Ldexp => {
                const a1 = arg1 ?? return error.MissingMathArgument;
                try out.appendSlice(allocator, "ldexp(");
                try _.writeExpr(allocator, out, arg, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, a1, ctx);
                try out.append(allocator, ')');
            },
            else => {
                try out.appendSlice(allocator, "/* unsupported math */(");
                try _.writeExpr(allocator, out, arg, ctx);
                try out.append(allocator, ')');
            },
        }
    }

    // ------------------------------------------------------------------------
    // Texture / Image Operations (`writeImageSample`, `writeImageLoad`, `writeImageQuery`)
    // ------------------------------------------------------------------------

    /// Emits an HLSL texture sampling call (`Sample`, `SampleLevel`, `SampleBias`, `SampleGrad`,
    /// `SampleCmp`, `SampleCmpLevelZero`, `Gather*`, `GatherCmp`).
    fn writeImageSample(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        image: Handle(Expression), sampler: Handle(Expression), gather: SwizzleComponent?,
        coordinate: Handle(Expression), array_index: Handle(Expression)?, offset: Handle(Expression)?,
        level: SampleLevel, depth_ref: Handle(Expression)?, clamp_to_edge: bool, ctx: *const FunctionCtx,
    ): void! {
        * = clamp_to_edge;
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };

        try _.writeExpr(allocator, out, image, ctx);
        try out.append(allocator, '.');

        if (g_comp := gather) {
            if (depth_ref != null) {
                try out.appendSlice(allocator, "GatherCmp(");
            } else {
                const gather_fn: string = switch (g_comp) {
                    .X => "GatherRed",
                    .Y => "GatherGreen",
                    .Z => "GatherBlue",
                    .W => "GatherAlpha",
                };
                try hlslAppendFmt(allocator, out, "{s}(", .{gather_fn});
            }
        } else if (depth_ref != null) {
            switch (level) {
                .Zero => try out.appendSlice(allocator, "SampleCmpLevelZero("),
                else => try out.appendSlice(allocator, "SampleCmp("),
            }
        } else {
            switch (level) {
                .Auto => try out.appendSlice(allocator, "Sample("),
                .Zero | .Exact => try out.appendSlice(allocator, "SampleLevel("),
                .Bias => try out.appendSlice(allocator, "SampleBias("),
                .Gradient => try out.appendSlice(allocator, "SampleGrad("),
            }
        }

        // Sampler argument
        try _.writeExpr(allocator, out, sampler, ctx);
        try out.appendSlice(allocator, ", ");

        // Coordinate (+ optional array index packed into floatN)
        try _.writeHlslTexCoord(allocator, out, dim, coordinate, array_index, false, ctx);

        // Optional depth reference
        if (dref := depth_ref) {
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, dref, ctx);
        }

        // Level / bias / gradient arguments (for non-gather, non-cmp)
        if (gather == null && depth_ref == null) {
            switch (level) {
                .Auto => {},
                .Zero => try out.appendSlice(allocator, ", 0.0"),
                .Exact => |lod| {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, lod, ctx);
                },
                .Bias => |bias| {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, bias, ctx);
                },
                .Gradient { x, y } => {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, x, ctx);
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, y, ctx);
                },
            }
        }

        // Optional constant texel offset
        if (off := offset) {
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, off, ctx);
        }

        try out.append(allocator, ')');
    }

    /// Writes an HLSL texture coordinate (optionally packing `array_index` into `floatN` or `intN`).
    fn writeHlslTexCoord(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        dim: ImageDimension, coordinate: Handle(Expression), array_index: Handle(Expression)?,
        is_int: bool, ctx: *const FunctionCtx,
    ): void! {
        if (arr := array_index) {
            const total = imageDimensionCoordCount(dim) + 1;
            const prefix: string = if (is_int) "int" else "float";
            try hlslAppendFmt(allocator, out, "{s}{d}(", .{ prefix, total });
            try _.writeExpr(allocator, out, coordinate, ctx);
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, arr, ctx);
            try out.append(allocator, ')');
        } else {
            try _.writeExpr(allocator, out, coordinate, ctx);
        }
    }

    /// Emits an HLSL `ImageLoad` expression (`tex.Load(intN(coord, level))` or `rwtex[coord]`).
    /// Mirrors `Writer::write_image_load`.
    fn writeImageLoad(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        image: Handle(Expression), coordinate: Handle(Expression),
        array_index: Handle(Expression)?, sample: Handle(Expression)?, level: Handle(Expression)?,
        ctx: *const FunctionCtx,
    ): void! {
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };
        const is_storage: bool = switch (img_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Storage => true,
                else => false,
            },
            else => false,
        };
        const is_depth: bool = switch (img_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Depth => true,
                else => false,
            },
            else => false,
        };

        if (is_storage) {
            try _.writeExpr(allocator, out, image, ctx);
            try out.append(allocator, '[');
            try _.writeHlslTexCoord(allocator, out, dim, coordinate, array_index, true, ctx);
            try out.append(allocator, ']');
            return;
        }

        try _.writeExpr(allocator, out, image, ctx);
        try out.appendSlice(allocator, ".Load(");

        if (smp := sample) {
            // Multisampled textures take `(coord, sample_index)`
            try _.writeHlslTexCoord(allocator, out, dim, coordinate, array_index, true, ctx);
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, smp, ctx);
        } else {
            // Non-multisampled textures pack `(coord, [array_index], mip_level)` into `int(N+1)`
            const base_n = imageDimensionCoordCount(dim);
            const arr_n: u32 = if (array_index != null) 1 else 0;
            const total = base_n + arr_n + 1;
            try hlslAppendFmt(allocator, out, "int{d}(", .{total});
            try _.writeExpr(allocator, out, coordinate, ctx);
            if (arr := array_index) {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, arr, ctx);
            }
            try out.appendSlice(allocator, ", ");
            if (lvl := level) {
                try _.writeExpr(allocator, out, lvl, ctx);
            } else {
                try out.append(allocator, '0');
            }
            try out.append(allocator, ')');
        }

        try out.append(allocator, ')');
        if (is_depth) {
            try out.appendSlice(allocator, ".x");
        }
    }

    /// Emits an HLSL wrapped `ImageQuery` call (`NagaDimensions*`, `NagaNumLevels*`, etc.).
    fn writeImageQuery(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        image: Handle(Expression), query: ImageQuery, ctx: *const FunctionCtx,
    ): void! {
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };
        const arrayed: bool = switch (img_inner) {
            .Image { arrayed: a } => a,
            else => false,
        };
        const img_class: ImageClass = switch (img_inner) {
            .Image { class: c } => c,
            else => ImageClass.Sampled { kind: .Float, multi: false },
        };

        const q_kind: WrappedImageQueryKind = switch (query) {
            .Size => .Size,
            .NumLevels => .NumLevels,
            .NumLayers => .NumLayers,
            .NumSamples => .NumSamples,
        };
        const wiq = WrappedImageQuery{
            dim: dim,
            arrayed: arrayed,
            class: img_class,
            query: q_kind,
        };
        * = try _.wrapped.addImageQuery(allocator, wiq);
        try writeWrappedImageQueryFunctionName(allocator, out, wiq);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, image, ctx);
        switch (query) {
            .Size { level } => {
                if (lvl := level) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, lvl, ctx);
                }
            },
            else => {},
        }
        try out.append(allocator, ')');
    }

    // ------------------------------------------------------------------------
    // Statement Helpers (called by `HlslWriter.writeStmt`)
    // ------------------------------------------------------------------------

    /// Writes a baked/named expression declaration (`T _eN = expr;`).
    /// Mirrors `Writer::write_named_expr`.
    pub fn writeNamedExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        handle: Handle(Expression), level: Level, ctx: *const FunctionCtx,
    ): void! {
        const res = ctx.resolveTypeResolution(handle);
        const inner = res.innerWith(&_.module.types);

        try writeHlslIndent(allocator, out, level);
        switch (res) {
            .Handle => |th| try writeHlslTypePrefix(allocator, out, _.module, _.names, th),
            .Value => try writeHlslValueType(allocator, out, _.module, _.names, inner),
        }
        try out.append(allocator, ' ');
        if (baked := _.lookupBakedName(handle)) {
            try out.appendSlice(allocator, baked);
        } else {
            try hlslAppendFmt(allocator, out, "{s}{d}", .{ HLSL_BAKE_PREFIX, handle.index });
        }
        switch (res) {
            .Handle => |th| try writeHlslTypeArraySuffix(allocator, out, _.module, th),
            else => {},
        }
        try out.appendSlice(allocator, " = ");
        try _.writeExprUncached(allocator, out, handle, ctx);
        try out.appendSlice(allocator, ";\n");
    }

    /// Writes a `Store` statement, dispatching to `ByteAddressBuffer::Store*` for storage buffers.
    pub fn writeStoreStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        pointer: Handle(Expression), value: Handle(Expression), level: Level, ctx: *const FunctionCtx,
    ): void! {
        if (findStorageRootGlobal(_.module, pointer, ctx) != null) {
            let chain = std.ArrayListUnmanaged(SubAccess).empty;
            defer chain.deinit(allocator);
            const root_gh = try fillAccessChain(allocator, _.module, _.options, pointer, ctx, &chain);

            let resolved = std.ArrayListUnmanaged(ResolvedSubAccess).empty;
            defer resolved.deinit(allocator);
            let owned_strs = std.ArrayListUnmanaged([]u8).empty;
            defer {
                for (s of owned_strs.items) unsafe { allocator.free(s); }
                owned_strs.deinit(allocator);
            }
            try _.resolveSubAccessChain(allocator, chain.items, ctx, &resolved, &owned_strs);

            const val_str = try _.renderExprToString(allocator, value, ctx);
            defer { unsafe { allocator.free(val_str); } }
            const val_res = ctx.resolveTypeResolution(value);
            try writeStorageStore(
                allocator, out, _.module, _.names, root_gh,
                ResolvedStoreValue{ .ExprText = val_str }, val_res, &resolved, level, 0,
            );
            return;
        }

        try writeHlslIndent(allocator, out, level);
        try _.writeExpr(allocator, out, pointer, ctx);
        try out.appendSlice(allocator, " = ");
        try _.writeExpr(allocator, out, value, ctx);
        try out.appendSlice(allocator, ";\n");
    }

    /// Writes an HLSL `RWTexture` store statement (`tex[coord] = value;`).
    pub fn writeImageStoreStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        image: Handle(Expression), coordinate: Handle(Expression),
        array_index: Handle(Expression)?, value: Handle(Expression), level: Level, ctx: *const FunctionCtx,
    ): void! {
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };
        try writeHlslIndent(allocator, out, level);
        try _.writeExpr(allocator, out, image, ctx);
        try out.append(allocator, '[');
        try _.writeHlslTexCoord(allocator, out, dim, coordinate, array_index, true, ctx);
        try out.appendSlice(allocator, "] = ");
        try _.writeExpr(allocator, out, value, ctx);
        try out.appendSlice(allocator, ";\n");
    }

    /// Writes an HLSL `Interlocked*` atomic statement (supporting both `RWByteAddressBuffer`
    /// storage atomics and `groupshared` workgroup atomics).
    pub fn writeAtomicStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        pointer: Handle(Expression), fun: AtomicFunction, value: Handle(Expression),
        result: Handle(Expression)?, level: Level, ctx: *const FunctionCtx,
    ): void! {
        if (findStorageRootGlobal(_.module, pointer, ctx) != null) {
            let chain = std.ArrayListUnmanaged(SubAccess).empty;
            defer chain.deinit(allocator);
            const root_gh = try fillAccessChain(allocator, _.module, _.options, pointer, ctx, &chain);

            let resolved = std.ArrayListUnmanaged(ResolvedSubAccess).empty;
            defer resolved.deinit(allocator);
            let owned_strs = std.ArrayListUnmanaged([]u8).empty;
            defer {
                for (s of owned_strs.items) unsafe { allocator.free(s); }
                owned_strs.deinit(allocator);
            }
            try _.resolveSubAccessChain(allocator, chain.items, ctx, &resolved, &owned_strs);

            const var_name = _.names.get(.GlobalVariable(root_gh)) ?? "_storage";
            const val_str = try _.renderExprToString(allocator, value, ctx);
            defer { unsafe { allocator.free(val_str); } }
            const cmp_str: ([]u8)? = switch (fun) {
                .Exchange { compare } => if (c := compare) try _.renderExprToString(allocator, c, ctx) else null,
                else => null,
            };
            defer if (cs := cmp_str) unsafe { allocator.free(cs); }

            const res_name: ([]u8)? = if (r := result)
                try std.fmt.allocPrint(allocator, "{s}{d}", .{ HLSL_BAKE_PREFIX, r.index })
            else
                null;
            defer if (rn := res_name) unsafe { allocator.free(rn); }

            const val_scalar: Scalar = switch (ctx.resolveType(value, &_.module.types)) {
                .Scalar => |s| s,
                else => Scalar.U32,
            };
            try writeStorageAtomic(
                allocator, out, var_name, resolved.items, fun, val_str,
                cmp_str, res_name, val_scalar, level,
            );
            return;
        }

        // Workgroup (`groupshared`) atomic via HLSL `Interlocked*`
        const val_scalar: Scalar = switch (ctx.resolveType(value, &_.module.types)) {
            .Scalar => |s| s,
            else => Scalar.U32,
        };
        if (res := result) {
            try writeHlslIndent(allocator, out, level);
            try out.appendSlice(allocator, try scalarToHlslStr(val_scalar));
            try hlslAppendFmt(allocator, out, " {s}{d} = 0;\n", .{ HLSL_BAKE_PREFIX, res.index });
        }

        try writeHlslIndent(allocator, out, level);
        const suffix = atomicFunctionToHlslSuffix(fun);
        try hlslAppendFmt(allocator, out, "Interlocked{s}(", .{suffix});
        try _.writeExpr(allocator, out, pointer, ctx);
        try out.appendSlice(allocator, ", ");
        switch (fun) {
            .Exchange { compare } => {
                if (cmp := compare) {
                    try _.writeExpr(allocator, out, cmp, ctx);
                    try out.appendSlice(allocator, ", ");
                }
                try _.writeExpr(allocator, out, value, ctx);
            },
            .Subtract => {
                try out.appendSlice(allocator, "-(");
                try _.writeExpr(allocator, out, value, ctx);
                try out.append(allocator, ')');
            },
            else => try _.writeExpr(allocator, out, value, ctx),
        }
        if (res := result) {
            try hlslAppendFmt(allocator, out, ", {s}{d}", .{ HLSL_BAKE_PREFIX, res.index });
        }
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes an HLSL `RWTexture` image atomic statement (`Interlocked*(tex[coord], val)`).
    pub fn writeImageAtomicStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        image: Handle(Expression), coordinate: Handle(Expression),
        array_index: Handle(Expression)?, fun: AtomicFunction, value: Handle(Expression),
        level: Level, ctx: *const FunctionCtx,
    ): void! {
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };
        try writeHlslIndent(allocator, out, level);
        const suffix = atomicFunctionToHlslSuffix(fun);
        try hlslAppendFmt(allocator, out, "Interlocked{s}(", .{suffix});
        try _.writeExpr(allocator, out, image, ctx);
        try out.append(allocator, '[');
        try _.writeHlslTexCoord(allocator, out, dim, coordinate, array_index, true, ctx);
        try out.appendSlice(allocator, "], ");
        if (fun == .Subtract) {
            try out.appendSlice(allocator, "-(");
            try _.writeExpr(allocator, out, value, ctx);
            try out.append(allocator, ')');
        } else {
            try _.writeExpr(allocator, out, value, ctx);
        }
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes an HLSL function call statement (`Statement.Call`).
    pub fn writeCallStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        function: Handle(Function), arguments: []const Handle(Expression),
        result: Handle(Expression)?, level: Level, ctx: *const FunctionCtx,
    ): void! {
        try writeHlslIndent(allocator, out, level);
        if (res := result) {
            const res_res = ctx.resolveTypeResolution(res);
            switch (res_res) {
                .Handle => |th| try writeHlslTypePrefix(allocator, out, _.module, _.names, th),
                .Value => try writeHlslValueType(allocator, out, _.module, _.names, res_res.innerWith(&_.module.types)),
            }
            try hlslAppendFmt(allocator, out, " {s}{d}", .{ HLSL_BAKE_PREFIX, res.index });
            switch (res_res) {
                .Handle => |th| try writeHlslTypeArraySuffix(allocator, out, _.module, th),
                else => {},
            }
            try out.appendSlice(allocator, " = ");
        }
        try _.writeNameKey(allocator, out, .Function(function));
        try out.append(allocator, '(');
        let i: usize = 0;
        while (i < arguments.len) {
            if (i != 0) try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, arguments[i], ctx);
            i += 1;
        }
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes an HLSL `WaveActiveBallot` statement (`Statement.SubgroupBallot`).
    pub fn writeSubgroupBallotStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        result: Handle(Expression), predicate: Handle(Expression)?, level: Level, ctx: *const FunctionCtx,
    ): void! {
        try writeHlslIndent(allocator, out, level);
        try hlslAppendFmt(allocator, out, "uint4 {s}{d} = WaveActiveBallot(", .{ HLSL_BAKE_PREFIX, result.index });
        if (pred := predicate) {
            try _.writeExpr(allocator, out, pred, ctx);
        } else {
            try out.appendSlice(allocator, "true");
        }
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes an HLSL `WaveReadLaneFirst` / `WaveReadLaneAt` / `QuadReadAcross*` statement.
    pub fn writeSubgroupGatherStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        mode: GatherMode, argument: Handle(Expression), result: Handle(Expression),
        level: Level, ctx: *const FunctionCtx,
    ): void! {
        try writeHlslIndent(allocator, out, level);
        const res_inner = ctx.resolveType(result, &_.module.types);
        try writeHlslValueType(allocator, out, _.module, _.names, res_inner);
        try hlslAppendFmt(allocator, out, " {s}{d} = ", .{ HLSL_BAKE_PREFIX, result.index });

        const fn_name = gatherModeToHlslIntrinsic(mode);
        try out.appendSlice(allocator, fn_name);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, argument, ctx);
        switch (mode) {
            .Broadcast => |idx| {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, idx, ctx);
            },
            .Shuffle => |idx| {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, idx, ctx);
            },
            .ShuffleDown => |delta| {
                try out.appendSlice(allocator, ", WaveGetLaneIndex() + ");
                try _.writeExpr(allocator, out, delta, ctx);
            },
            .ShuffleUp => |delta| {
                try out.appendSlice(allocator, ", WaveGetLaneIndex() - ");
                try _.writeExpr(allocator, out, delta, ctx);
            },
            .ShuffleXor => |mask| {
                try out.appendSlice(allocator, ", WaveGetLaneIndex() ^ ");
                try _.writeExpr(allocator, out, mask, ctx);
            },
            .QuadBroadcast => |idx| {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, idx, ctx);
            },
            .BroadcastFirst | .QuadSwap => {},
        }
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes an HLSL `WaveActive*` / `WavePrefix*` collective operation statement.
    pub fn writeSubgroupCollectiveStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        op: SubgroupOperation, collective_op: CollectiveOperation,
        argument: Handle(Expression), result: Handle(Expression), level: Level, ctx: *const FunctionCtx,
    ): void! {
        try writeHlslIndent(allocator, out, level);
        const res_inner = ctx.resolveType(result, &_.module.types);
        try writeHlslValueType(allocator, out, _.module, _.names, res_inner);
        try hlslAppendFmt(allocator, out, " {s}{d} = ", .{ HLSL_BAKE_PREFIX, result.index });

        const fn_name = subgroupCollectiveToHlslIntrinsic(op, collective_op);
        if (collective_op == .InclusiveScan) {
            // HLSL has `WavePrefix*` (exclusive); inclusive scan is `WavePrefix*(x) op x`
            const combine_op: string = switch (op) {
                .Add => " + ",
                .Mul => " * ",
                else => " + ",
            };
            try out.append(allocator, '(');
            try out.appendSlice(allocator, fn_name);
            try out.append(allocator, '(');
            try _.writeExpr(allocator, out, argument, ctx);
            try out.append(allocator, ')');
            try out.appendSlice(allocator, combine_op);
            try _.writeExpr(allocator, out, argument, ctx);
            try out.appendSlice(allocator, ");\n");
        } else {
            try out.appendSlice(allocator, fn_name);
            try out.append(allocator, '(');
            try _.writeExpr(allocator, out, argument, ctx);
            try out.appendSlice(allocator, ");\n");
        }
    }

    /// Writes an HLSL subgroup ballot bit-find statement (`firstbitlow` / `firstbithigh` over `uint4`).
    /// Mirrors `Writer::write_ballot_find_bit`.
    pub fn writeSubgroupBallotFindBitStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        order: BallotFindBitOrder, argument: Handle(Expression), result: Handle(Expression),
        level: Level, ctx: *const FunctionCtx,
    ): void! {
        const arg_str = try _.renderExprToString(allocator, argument, ctx);
        defer { unsafe { allocator.free(arg_str); } }
        try writeHlslIndent(allocator, out, level);
        const bit_fn: string = switch (order) {
            .Lsb => "firstbitlow",
            .Msb => "firstbithigh",
        };
        try hlslAppendFmt(
            allocator, out,
            "uint {s}{d} = ({s}.x != 0u) ? {s}({s}.x) : (({s}.y != 0u) ? (32u + {s}({s}.y)) : (({s}.z != 0u) ? (64u + {s}({s}.z)) : (96u + {s}({s}.w))));\n",
            .{ HLSL_BAKE_PREFIX, result.index, arg_str, bit_fn, arg_str, arg_str, bit_fn, arg_str, arg_str, bit_fn, arg_str, bit_fn, arg_str },
        );
    }

    /// Writes an HLSL DXR 1.1 `RayQuery` statement, delegating to `back_hlsl_ray_mesh.cp`.
    pub fn writeRayQueryStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        query: Handle(Expression), fun: RayQueryFunction, level: Level, ctx: *const FunctionCtx,
    ): void! {
        const q_str = try _.renderExprToString(allocator, query, ctx);
        defer { unsafe { allocator.free(q_str); } }
        const t_str = try std.fmt.allocPrint(allocator, "{s}_tracker", .{q_str});
        defer { unsafe { allocator.free(t_str); } }
        const track = _.options.ray_query_initialization_tracking;

        switch (fun) {
            .Initialize { acceleration_structure, descriptor } => {
                _.ray_helpers.ray_desc_ctor = true;
                const accel_str = try _.renderExprToString(allocator, acceleration_structure, ctx);
                defer { unsafe { allocator.free(accel_str); } }
                const desc_str = try _.renderExprToString(allocator, descriptor, ctx);
                defer { unsafe { allocator.free(desc_str); } }
                const desc_ty_name: string = if (rty := _.module.special_types.ray_desc)
                    (_.names.get(.Type(rty)) ?? "NagaRayDesc")
                else
                    "NagaRayDesc";
                try writeRayQueryInitializeChecked(
                    allocator, out, q_str, t_str, accel_str, desc_str, desc_ty_name, track, level,
                );
            },
            .Proceed { result } => {
                const res_name = try std.fmt.allocPrint(allocator, "{s}{d}", .{ HLSL_BAKE_PREFIX, result.index });
                defer { unsafe { allocator.free(res_name); } }
                try writeRayQueryProceedChecked(allocator, out, q_str, t_str, res_name, track, level);
            },
            .GenerateIntersection { hit_t } => {
                const hit_str = try _.renderExprToString(allocator, hit_t, ctx);
                defer { unsafe { allocator.free(hit_str); } }
                try writeRayQueryGenerateIntersectionChecked(allocator, out, q_str, t_str, hit_str, track, level);
            },
            .ConfirmIntersection => {
                try writeRayQueryConfirmIntersectionChecked(allocator, out, q_str, t_str, track, level);
            },
            .Terminate => {
                try writeRayQueryTerminateChecked(allocator, out, q_str, t_str, track, level);
            },
            .Begin => {},
        }
    }

    /// Writes an HLSL ray-tracing pipeline statement (`TraceRay`, `IgnoreHit`, `AcceptHitAndEndSearch`).
    pub fn writeRayPipelineStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        fun: RayPipelineFunction, level: Level,
    ): void! {
        * = _;
        try writeRayPipelineStatement(allocator, out, fun, level);
    }

    /// Writes an HLSL control barrier (`GroupMemoryBarrierWithGroupSync` / `AllMemoryBarrierWithGroupSync`).
    /// Mirrors `Writer::write_control_barrier`.
    pub fn writeControlBarrier(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        flags: Barrier, level: Level,
    ): void! {
        * = _;
        try writeHlslIndent(allocator, out, level);
        try out.appendSlice(allocator, barrierToHlslIntrinsic(flags, true));
        try out.appendSlice(allocator, ";\n");
    }

    /// Writes an HLSL memory barrier (`GroupMemoryBarrier` / `DeviceMemoryBarrier` / `AllMemoryBarrier`).
    /// Mirrors `Writer::write_memory_barrier`.
    pub fn writeMemoryBarrier(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        flags: Barrier, level: Level,
    ): void! {
        * = _;
        try writeHlslIndent(allocator, out, level);
        try out.appendSlice(allocator, barrierToHlslIntrinsic(flags, false));
        try out.appendSlice(allocator, ";\n");
    }
}
