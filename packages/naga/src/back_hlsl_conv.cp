// HLSL Backend type, scalar, builtin, interpolation, storage-format, image-dimension,
// math, relational, subgroup, atomic, barrier, and literal conversion/formatting utilities.
// Ported from `naga-31.0.1/src/back/hlsl/conv.rs` and type/intrinsic helpers in `writer.rs`.

const std = @import("std");
import { Handle } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    AddressSpace,
    StorageAccess,
    StorageFormat,
    ImageDimension,
    ImageClass,
    BuiltIn,
    Interpolation,
    Sampling,
    Binding,
    MemoryDecorations,
} from "./ir_types.cp";
import {
    Literal,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SwizzleComponent,
    Direction,
    GatherMode,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import {
    Barrier,
    ShaderStage,
    ConservativeDepth,
    MeshOutputTopology,
    Module,
} from "./ir_stmt.cp";
import { Alignment, roundUp } from "./proc_layouter.cp";
import { NameMap, NameKey } from "./proc_namer.cp";
import {
    ShaderModel,
    BindTarget,
    HlslErr,
    LOCATION_SEMANTIC,
    EXTERNAL_TEXTURE_PARAMS_TYPE,
} from "./back_hlsl_types.cp";

// ============================================================================
// Scalar & Cast Conversions
// ============================================================================

/// Returns the 32-bit HLSL bitcast intrinsic for `kind` (`asfloat`, `asint`, `asuint`).
/// Mirrors `ScalarKind::to_hlsl_cast`.
pub fn scalarKindToHlslCast(kind: ScalarKind): string! {
    return switch (kind) {
        .Float => "asfloat",
        .Sint => "asint",
        .Uint => "asuint",
        .Bool | .AbstractInt | .AbstractFloat => return error.UnsupportedScalar,
    };
}

/// Returns the 16-bit HLSL bitcast intrinsic for `kind` (`asfloat16`, `asint16`, `asuint16`).
/// Mirrors `ScalarKind::to_hlsl_cast_16bit`.
pub fn scalarKindToHlslCast16Bit(kind: ScalarKind): string! {
    return switch (kind) {
        .Float => "asfloat16",
        .Sint => "asint16",
        .Uint => "asuint16",
        .Bool | .AbstractInt | .AbstractFloat => return error.UnsupportedScalar,
    };
}

/// Returns the HLSL scalar type name for `scalar`.
/// Mirrors `Scalar::to_hlsl_str`.
pub fn scalarToHlslStr(scalar: Scalar): string! {
    return switch (scalar.kind) {
        .Sint => switch (scalar.width) {
            2 => "int16_t",
            4 => "int",
            8 => "int64_t",
            else => return error.UnsupportedScalar,
        },
        .Uint => switch (scalar.width) {
            2 => "uint16_t",
            4 => "uint",
            8 => "uint64_t",
            else => return error.UnsupportedScalar,
        },
        .Float => switch (scalar.width) {
            2 => "half",
            4 => "float",
            8 => "double",
            else => return error.UnsupportedScalar,
        },
        .Bool => "bool",
        .AbstractInt | .AbstractFloat => return error.UnsupportedScalar,
    };
}

/// Returns the HLSL type-id-safe scalar name (used inside synthesized helper names).
pub fn scalarToHlslIdStr(scalar: Scalar): string! {
    return scalarToHlslStr(scalar);
}

/// Returns the HLSL zero literal string for `scalar`.
pub fn scalarToHlslZeroLiteral(scalar: Scalar): string! {
    return switch (scalar.kind) {
        .Bool => "false",
        .Sint => switch (scalar.width) {
            2 => "int16_t(0)",
            4 => "0",
            8 => "0L",
            else => return error.UnsupportedScalar,
        },
        .Uint => switch (scalar.width) {
            2 => "uint16_t(0)",
            4 => "0u",
            8 => "0uL",
            else => return error.UnsupportedScalar,
        },
        .Float => switch (scalar.width) {
            2 => "half(0.0)",
            4 => "0.0",
            8 => "0.0L",
            else => return error.UnsupportedScalar,
        },
        .AbstractInt | .AbstractFloat => return error.UnsupportedScalar,
    };
}

/// Returns the HLSL unit (1) literal string for `scalar`.
pub fn scalarToHlslOneLiteral(scalar: Scalar): string! {
    return switch (scalar.kind) {
        .Bool => "true",
        .Sint => switch (scalar.width) {
            2 => "int16_t(1)",
            4 => "1",
            8 => "1L",
            else => return error.UnsupportedScalar,
        },
        .Uint => switch (scalar.width) {
            2 => "uint16_t(1)",
            4 => "1u",
            8 => "1uL",
            else => return error.UnsupportedScalar,
        },
        .Float => switch (scalar.width) {
            2 => "half(1.0)",
            4 => "1.0",
            8 => "1.0L",
            else => return error.UnsupportedScalar,
        },
        .AbstractInt | .AbstractFloat => return error.UnsupportedScalar,
    };
}

/// Returns the HLSL decimal digit string for `VectorSize` (`"2"`, `"3"`, `"4"`).
pub fn vectorSizeToHlslStr(size: VectorSize): string {
    return switch (size) {
        .Bi => "2",
        .Tri => "3",
        .Quad => "4",
    };
}

/// Returns the number of components of a `VectorSize` as `u32`.
pub fn vectorSizeU32(size: VectorSize): u32 {
    return switch (size) {
        .Bi => 2,
        .Tri => 3,
        .Quad => 4,
    };
}

// ============================================================================
// Image & Storage Format Conversions
// ============================================================================

/// Returns the HLSL texture dimension suffix (`"1D"`, `"2D"`, `"3D"`, `"Cube"`).
/// Mirrors `ImageDimension::to_hlsl_str`.
pub fn imageDimensionToHlslStr(dim: ImageDimension): string {
    return switch (dim) {
        .D1 => "1D",
        .D2 => "2D",
        .D3 => "3D",
        .Cube => "Cube",
    };
}

/// Returns the number of coordinate components for `dim`.
pub fn imageDimensionCoordCount(dim: ImageDimension): u32 {
    return switch (dim) {
        .D1 => 1,
        .D2 => 2,
        .D3 => 3,
        .Cube => 3,
    };
}

/// Returns the HLSL element type string for a `StorageFormat`.
/// Mirrors `StorageFormat::to_hlsl_str`.
pub fn storageFormatToHlslStr(fmt: StorageFormat): string {
    return switch (fmt) {
        .R16Float | .R32Float => "float",
        .R8Unorm | .R16Unorm => "unorm float",
        .R8Snorm | .R16Snorm => "snorm float",
        .R8Uint | .R16Uint | .R32Uint => "uint",
        .R8Sint | .R16Sint | .R32Sint => "int",
        .R64Uint => "uint64_t",

        .Rg16Float | .Rg32Float => "float4",
        .Rg8Unorm | .Rg16Unorm => "unorm float4",
        .Rg8Snorm | .Rg16Snorm => "snorm float4",
        .Rg8Sint | .Rg16Sint | .Rg32Uint => "int4",
        .Rg8Uint | .Rg16Uint | .Rg32Sint => "uint4",
        .Rg11b10Ufloat => "float4",

        .Rgba16Float | .Rgba32Float => "float4",
        .Rgba8Unorm | .Bgra8Unorm | .Rgba16Unorm | .Rgb10a2Unorm => "unorm float4",
        .Rgba8Snorm | .Rgba16Snorm => "snorm float4",
        .Rgba8Uint | .Rgba16Uint | .Rgba32Uint | .Rgb10a2Uint => "uint4",
        .Rgba8Sint | .Rgba16Sint | .Rgba32Sint => "int4",
    };
}

/// Returns the HLSL scalar element type for a sampled image's `ScalarKind`.
pub fn imageSampledKindToHlslStr(kind: ScalarKind): string {
    return switch (kind) {
        .Float => "float4",
        .Sint => "int4",
        .Uint => "uint4",
        else => "float4",
    };
}

/// Writes the full HLSL texture type declaration (e.g., `Texture2D<float4>`, `RWTexture2DArray<uint4>`).
pub fn writeHlslImageType(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    dim: ImageDimension,
    arrayed: bool,
    img_class: ImageClass,
): void! {
    switch (img_class) {
        .Sampled { kind, multi } => {
            try out.appendSlice(allocator, "Texture");
            try out.appendSlice(allocator, imageDimensionToHlslStr(dim));
            if (multi) {
                try out.appendSlice(allocator, "MS");
            }
            if (arrayed) {
                try out.appendSlice(allocator, "Array");
            }
            try out.append(allocator, '<');
            try out.appendSlice(allocator, imageSampledKindToHlslStr(kind));
            try out.append(allocator, '>');
        },
        .Depth { multi } => {
            try out.appendSlice(allocator, "Texture");
            try out.appendSlice(allocator, imageDimensionToHlslStr(dim));
            if (multi) {
                try out.appendSlice(allocator, "MS");
            }
            if (arrayed) {
                try out.appendSlice(allocator, "Array");
            }
            try out.appendSlice(allocator, "<float>");
        },
        .Storage { format, access } => {
            if (access.contains(StorageAccess.STORE) || access.contains(StorageAccess.ATOMIC)) {
                try out.appendSlice(allocator, "RWTexture");
            } else {
                try out.appendSlice(allocator, "Texture");
            }
            try out.appendSlice(allocator, imageDimensionToHlslStr(dim));
            if (arrayed) {
                try out.appendSlice(allocator, "Array");
            }
            try out.append(allocator, '<');
            try out.appendSlice(allocator, storageFormatToHlslStr(format));
            try out.append(allocator, '>');
        },
        .External => {
            try out.appendSlice(allocator, "Texture2D<float4>");
        },
    }
}

// ============================================================================
// BuiltIn, Interpolation, Sampling, Topology Conversions
// ============================================================================

/// Returns the HLSL semantic name for `builtin`, or `null` for virtual mesh-shader builtins.
/// Mirrors `BuiltIn::to_hlsl_str`.
pub fn builtInToHlslStr(builtin: BuiltIn): (string?)! {
    return switch (builtin) {
        .Position => "SV_Position",
        .ClipDistances => "SV_ClipDistance",
        .CullDistance => "SV_CullDistance",
        .InstanceIndex => "SV_InstanceID",
        .VertexIndex => "SV_VertexID",
        .FragDepth => "SV_Depth",
        .FrontFacing => "SV_IsFrontFace",
        .PrimitiveIndex => "SV_PrimitiveID",
        .Barycentric => "SV_Barycentrics",
        .SampleIndex => "SV_SampleIndex",
        .SampleMask => "SV_Coverage",
        .GlobalInvocationId => "SV_DispatchThreadID",
        .LocalInvocationId => "SV_GroupThreadID",
        .LocalInvocationIndex => "SV_GroupIndex",
        .WorkGroupId => "SV_GroupID",
        .NumWorkGroups => "SV_GroupID",
        .ViewIndex => "SV_ViewID",
        .CullPrimitive => "SV_CullPrimitive",
        .MeshTaskSize | .VertexCount | .PrimitiveCount | .Vertices | .Primitives | .PointIndex | .LineIndices | .TriangleIndices => null,
        .SubgroupSize | .SubgroupInvocationId | .NumSubgroups | .SubgroupId => null,
        .BaseInstance | .BaseVertex | .WorkGroupSize => return error.Unimplemented,
        .PointSize | .PointCoord | .DrawIndex => return error.Custom,
        .RayInvocationId | .NumRayInvocations | .InstanceCustomData | .GeometryIndex | .WorldRayOrigin | .WorldRayDirection | .ObjectRayOrigin | .ObjectRayDirection | .RayTmin | .RayTCurrentMax | .ObjectToWorld | .WorldToObject | .HitKind | .HitBarycentrics => return error.Unimplemented,
    };
}

/// Returns the HLSL semantic for `FragDepth` with optional `ConservativeDepth`.
pub fn fragDepthSemantic(depth: ConservativeDepth?): string {
    if (d := depth) {
        return switch (d) {
            .GreaterEqual => "SV_DepthGreaterEqual",
            .LessEqual => "SV_DepthLessEqual",
            .Unchanged => "SV_Depth",
        };
    }
    return "SV_Depth";
}

/// Returns the HLSL interpolation modifier for `interp` (`null` for default `Perspective`).
/// Mirrors `Interpolation::to_hlsl_str`.
pub fn interpolationToHlslStr(interp: Interpolation): string? {
    return switch (interp) {
        .Perspective => null,
        .Linear => "noperspective",
        .Flat => "nointerpolation",
        .PerVertex => "nointerpolation",
    };
}

/// Returns the HLSL auxiliary sampling qualifier for `samp`.
/// Mirrors `Sampling::to_hlsl_str`.
pub fn samplingToHlslStr(samp: Sampling): string? {
    return switch (samp) {
        .Center | .First | .Either => null,
        .Centroid => "centroid",
        .Sample => "sample",
    };
}

/// Returns the HLSL mesh shader output topology string (`"line"` or `"triangle"`).
pub fn meshTopologyToHlslStr(topo: MeshOutputTopology): string! {
    return switch (topo) {
        .Lines => "line",
        .Triangles => "triangle",
        .Points => return error.Custom,
    };
}

/// Returns the minimum `ShaderModel` required for a given `BuiltIn`, if above SM 5.0.
pub fn builtInMinShaderModel(builtin: BuiltIn): ShaderModel {
    return switch (builtin) {
        .ViewIndex | .Barycentric => .V6_1,
        .SubgroupSize | .SubgroupInvocationId | .NumSubgroups | .SubgroupId => .V6_0,
        .MeshTaskSize | .CullPrimitive | .VertexCount | .PrimitiveCount | .Vertices | .Primitives | .PointIndex | .LineIndices | .TriangleIndices => .V6_5,
        else => .V5_0,
    };
}

// ============================================================================
// Operator, Atomic, Derivative, Relational, Math, Subgroup & Barrier Conversions
// ============================================================================

/// Returns the HLSL `Interlocked*` method suffix for `AtomicFunction`.
/// Mirrors `AtomicFunction::to_hlsl_suffix`.
pub fn atomicFunctionToHlslSuffix(fun: AtomicFunction): string {
    return switch (fun) {
        .Add | .Subtract => "Add",
        .And => "And",
        .InclusiveOr => "Or",
        .ExclusiveOr => "Xor",
        .Min => "Min",
        .Max => "Max",
        .Exchange { compare } => if (compare == null) "Exchange" else "CompareExchange",
    };
}

/// Returns the HLSL unary operator prefix string.
pub fn unaryOpToHlslStr(op: UnaryOperator): string {
    return switch (op) {
        .Negate => "-",
        .LogicalNot => "!",
        .BitwiseNot => "~",
    };
}

/// Returns the HLSL infix binary operator string.
pub fn binaryOpToHlslStr(op: BinaryOperator): string {
    return switch (op) {
        .Add => "+",
        .Subtract => "-",
        .Multiply => "*",
        .Divide => "/",
        .Modulo => "%",
        .Equal => "==",
        .NotEqual => "!=",
        .Less => "<",
        .LessEqual => "<=",
        .Greater => ">",
        .GreaterEqual => ">=",
        .And => "&",
        .ExclusiveOr => "^",
        .InclusiveOr => "|",
        .LogicalAnd => "&&",
        .LogicalOr => "||",
        .ShiftLeft => "<<",
        .ShiftRight => ">>",
    };
}

/// Returns the HLSL intrinsic name for `RelationalFunction`.
pub fn relationalFunctionToHlslStr(fun: RelationalFunction): string {
    return switch (fun) {
        .All => "all",
        .Any => "any",
        .IsNan => "isnan",
        .IsInf => "isinf",
    };
}

/// Returns the HLSL derivative intrinsic name (`ddx`, `ddx_coarse`, `ddx_fine`, `ddy`, `fwidth`, etc.).
pub fn derivativeToHlslStr(axis: DerivativeAxis, ctrl: DerivativeControl): string {
    return switch (axis) {
        .X => switch (ctrl) {
            .Coarse => "ddx_coarse",
            .Fine => "ddx_fine",
            .None => "ddx",
        },
        .Y => switch (ctrl) {
            .Coarse => "ddy_coarse",
            .Fine => "ddy_fine",
            .None => "ddy",
        },
        .Width => "fwidth",
    };
}

/// Returns the direct HLSL intrinsic name for a `MathFunction`, or `null` if it requires
/// special emission or a wrapped helper function.
pub fn mathFunctionDirectHlslName(fun: MathFunction): string? {
    return switch (fun) {
        .Abs => "abs",
        .Min => "min",
        .Max => "max",
        .Clamp => "clamp",
        .Saturate => "saturate",
        .Cos => "cos",
        .Cosh => "cosh",
        .Sin => "sin",
        .Sinh => "sinh",
        .Tan => "tan",
        .Tanh => "tanh",
        .Acos => "acos",
        .Asin => "asin",
        .Atan => "atan",
        .Atan2 => "atan2",
        .Radians => "radians",
        .Degrees => "degrees",
        .Ceil => "ceil",
        .Floor => "floor",
        .Round => "round",
        .Fract => "frac",
        .Trunc => "trunc",
        .Ldexp => "ldexp",
        .Exp => "exp",
        .Exp2 => "exp2",
        .Log => "log",
        .Log2 => "log2",
        .Pow => "pow",
        .Dot => "dot",
        .Cross => "cross",
        .Distance => "distance",
        .Length => "length",
        .Normalize => "normalize",
        .FaceForward => "faceforward",
        .Reflect => "reflect",
        .Refract => "refract",
        .Sign => "sign",
        .Fma => "mad",
        .Mix => "lerp",
        .Step => "step",
        .SmoothStep => "smoothstep",
        .Sqrt => "sqrt",
        .InverseSqrt => "rsqrt",
        .Transpose => "transpose",
        .Determinant => "determinant",
        .CountOneBits => "countbits",
        .ReverseBits => "reversebits",
        .FirstTrailingBit => "firstbitlow",
        .FirstLeadingBit => "firstbithigh",
        .Dot4I8Packed => "dot4add_i8packed",
        .Dot4U8Packed => "dot4add_u8packed",
        else => null,
    };
}

/// Returns the HLSL Wave intrinsic name for a subgroup collective operation, or `null`
/// if it needs custom polyfill emission (such as InclusiveScan = Prefix + val).
pub fn subgroupCollectiveToHlslIntrinsic(
    op: SubgroupOperation,
    collective: CollectiveOperation,
): string? {
    return switch (collective) {
        .Reduce => switch (op) {
            .All => "WaveActiveAllTrue",
            .Any => "WaveActiveAnyTrue",
            .Add => "WaveActiveSum",
            .Mul => "WaveActiveProduct",
            .Min => "WaveActiveMin",
            .Max => "WaveActiveMax",
            .And => "WaveActiveBitAnd",
            .Or => "WaveActiveBitOr",
            .Xor => "WaveActiveBitXor",
        },
        .ExclusiveScan => switch (op) {
            .Add => "WavePrefixSum",
            .Mul => "WavePrefixProduct",
            else => null,
        },
        .InclusiveScan => null,
    };
}

/// Returns the HLSL Wave/Quad intrinsic name for `GatherMode`.
pub fn gatherModeToHlslIntrinsic(mode: GatherMode): string {
    return switch (mode) {
        .BroadcastFirst => "WaveReadLaneFirst",
        .Broadcast => "WaveReadLaneAt",
        .Shuffle => "WaveReadLaneAt",
        .ShuffleDown => "WaveReadLaneAt",
        .ShuffleUp => "WaveReadLaneAt",
        .ShuffleXor => "WaveReadLaneAt",
        .QuadBroadcast => "QuadReadLaneAt",
        .QuadSwap => |dir| switch (dir) {
            .X => "QuadReadAcrossX",
            .Y => "QuadReadAcrossY",
            .Diagonal => "QuadReadAcrossDiagonal",
        },
    };
}

/// Returns the HLSL barrier intrinsic call string for `Barrier`.
pub fn barrierToHlslIntrinsic(barrier: Barrier, is_control: bool): string {
    const has_storage = barrier.contains(Barrier.STORAGE) || barrier.contains(Barrier.TEXTURE);
    const has_workgroup = barrier.contains(Barrier.WORK_GROUP);
    if (is_control) {
        if (has_storage && has_workgroup) {
            return "AllMemoryBarrierWithGroupSync()";
        }
        if (has_storage) {
            return "DeviceMemoryBarrierWithGroupSync()";
        }
        return "GroupMemoryBarrierWithGroupSync()";
    } else {
        if (has_storage && has_workgroup) {
            return "AllMemoryBarrier()";
        }
        if (has_storage) {
            return "DeviceMemoryBarrier()";
        }
        return "GroupMemoryBarrier()";
    }
}

// ============================================================================
// Type Sizing, MatCx2 Detection, Type IDs & Formatting Helpers
// ============================================================================

/// Returns true if `inner` is a `Matrix`.
pub fn typeInnerIsMatrix(inner: TypeInner): bool {
    return switch (inner) {
        .Matrix => true,
        else => false,
    };
}

/// Returns true if `inner` is a 2-row matrix (`matCx2`), which needs column-vector
/// decomposition in HLSL uniform/struct layouts to avoid 16-byte row padding mismatch.
pub fn typeInnerIsMatCx2(inner: TypeInner): bool {
    return switch (inner) {
        .Matrix { rows } => rows == .Bi,
        else => false,
    };
}

/// Computes the HLSL byte size of `inner`, accounting for HLSL matrix row alignment and array stride.
/// Mirrors `TypeInner::size_hlsl`.
pub fn typeInnerSizeHlsl(inner: TypeInner, module: *const Module): u32! {
    return switch (inner) {
        .Scalar => |sc| u32(sc.width),
        .Vector { size, scalar } => vectorSizeU32(size) * u32(scalar.width),
        .Matrix { columns, rows, scalar } => {
            const stride = Alignment.fromVectorSize(rows).value * u32(scalar.width);
            const last_row_size = vectorSizeU32(rows) * u32(scalar.width);
            return ((vectorSizeU32(columns) - 1) * stride) + last_row_size;
        },
        .Atomic => |sc| u32(sc.width),
        .Array { base, size, stride } => {
            const count: u32 = switch (size) {
                .Constant => |n| n,
                .Pending => return error.ResolveArraySizeError,
                .Dynamic => 1,
            };
            const last_el_size = try typeInnerSizeHlsl(module.types.get(base).inner, module);
            return ((count - 1) * stride) + last_el_size;
        },
        .Struct { span } => span,
        else => 0,
    };
}

/// Writes the HLSL-identifier-safe type ID used to name `Construct*` / `ZeroValue*` helpers.
/// Mirrors `TypeInner::hlsl_type_id`.
pub fn writeHlslTypeId(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    base: Handle(Type),
    module: *const Module,
    names: *const NameMap,
): void! {
    const inner = module.types.get(base).inner;
    switch (inner) {
        .Scalar => |sc| {
            try out.appendSlice(allocator, try scalarToHlslStr(sc));
        },
        .Vector { size, scalar } => {
            try out.appendSlice(allocator, try scalarToHlslStr(scalar));
            try out.appendSlice(allocator, vectorSizeToHlslStr(size));
        },
        .Matrix { columns, rows, scalar } => {
            try out.appendSlice(allocator, try scalarToHlslStr(scalar));
            try out.appendSlice(allocator, vectorSizeToHlslStr(columns));
            try out.append(allocator, 'x');
            try out.appendSlice(allocator, vectorSizeToHlslStr(rows));
        },
        .Array { base: elem, size } => {
            const n: u32 = switch (size) {
                .Constant => |c| c,
                else => 0,
            };
            let buf: [32]u8 = [0; 32];
            const prefix = std.fmt.bufPrint(&buf, "array{d}_", [n]) catch "array0_";
            try out.appendSlice(allocator, prefix);
            try writeHlslTypeId(allocator, out, elem, module, names);
            try out.append(allocator, '_');
        },
        .Struct => {
            const sname = names.get(.Type(base)) ?? "Struct";
            try out.appendSlice(allocator, sname);
        },
        .Atomic => |sc| {
            try out.appendSlice(allocator, try scalarToHlslStr(sc));
        },
        else => {
            try out.appendSlice(allocator, "unknown");
        },
    }
}

/// Allocates and returns the HLSL type ID string for `base`.
pub fn allocHlslTypeId(
    allocator: std.mem.Allocator,
    base: Handle(Type),
    module: *const Module,
    names: *const NameMap,
): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    try writeHlslTypeId(allocator, &buf, base, module, names);
    return buf.toOwnedSlice(allocator);
}

/// Writes an HLSL register binding clause: `: register(<reg_type><reg>)` or `: register(<reg_type><reg>, space<s>)`.
pub fn writeHlslRegisterBinding(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    reg_type: u8,
    target: BindTarget,
    sm: ShaderModel,
): void! {
    let buf: [64]u8 = [0; 64];
    if (target.space != 0 && sm.supportsRegisterSpace()) {
        const s = std.fmt.bufPrint(&buf, " : register({c}{d}, space{d})", [reg_type, target.register, target.space]) catch "";
        try out.appendSlice(allocator, s);
    } else if (sm.supportsRegisterSpace() && target.space == 0) {
        const s = std.fmt.bufPrint(&buf, " : register({c}{d})", [reg_type, target.register]) catch "";
        try out.appendSlice(allocator, s);
    } else {
        const s = std.fmt.bufPrint(&buf, " : register({c}{d})", [reg_type, target.register]) catch "";
        try out.appendSlice(allocator, s);
    }
}

/// Writes an HLSL semantic for a Naga `Binding` (e.g. `: SV_Position`, `: LOC0`, `: SV_Target0`).
pub fn writeHlslSemantic(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    binding: Binding,
    stage: ShaderStage,
    is_output: bool,
    conservative_depth: ConservativeDepth?,
): void! {
    switch (binding) {
        .BuiltIn => |b| {
            switch (b) {
                .FragDepth => {
                    try out.appendSlice(allocator, " : ");
                    try out.appendSlice(allocator, fragDepthSemantic(conservative_depth));
                },
                else => {
                    if (sem := try builtInToHlslStr(b)) {
                        try out.appendSlice(allocator, " : ");
                        try out.appendSlice(allocator, sem);
                    }
                },
            }
        },
        .Location { location, blend_src } => {
            let buf: [48]u8 = [0; 48];
            if (stage == .Fragment && is_output) {
                const target_idx = location + (blend_src ?? 0);
                const s = std.fmt.bufPrint(&buf, " : SV_Target{d}", [target_idx]) catch "";
                try out.appendSlice(allocator, s);
            } else {
                const s = std.fmt.bufPrint(&buf, " : {s}{d}", [LOCATION_SEMANTIC, location]) catch "";
                try out.appendSlice(allocator, s);
            }
        },
    }
}

/// Writes HLSL interpolation and sampling modifiers preceding a struct member declaration.
pub fn writeHlslBindingModifiers(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    binding: Binding,
) : void! {
    switch (binding) {
        .Location { interpolation, sampling } => {
            if (interp := interpolation) {
                if (s := interpolationToHlslStr(interp)) {
                    try out.appendSlice(allocator, s);
                    try out.append(allocator, ' ');
                }
            }
            if (samp := sampling) {
                if (s := samplingToHlslStr(samp)) {
                    try out.appendSlice(allocator, s);
                    try out.append(allocator, ' ');
                }
            }
        },
        .BuiltIn => |b| {
            switch (b) {
                .Position { invariant } => {
                    if (invariant) {
                        try out.appendSlice(allocator, "precise ");
                    }
                },
                .Barycentric { perspective } => {
                    if (!perspective) {
                        try out.appendSlice(allocator, "noperspective ");
                    }
                },
                else => {},
            }
        },
    }
}

/// Writes an HLSL literal value (bool, i32, u32, i64, u64, f16, f32, f64).
pub fn writeHlslLiteral(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    lit: Literal,
): void! {
    let buf: [96]u8 = [0; 96];
    switch (lit) {
        .Bool => |b| {
            try out.appendSlice(allocator, if (b) "true" else "false");
        },
        .I32 => |v| {
            if (v == std.math.minInt(i32)) {
                try out.appendSlice(allocator, "(-2147483647 - 1)");
            } else {
                const s = std.fmt.bufPrint(&buf, "{d}", [v]) catch "0";
                try out.appendSlice(allocator, s);
            }
        },
        .U32 => |v| {
            const s = std.fmt.bufPrint(&buf, "{d}u", [v]) catch "0u";
            try out.appendSlice(allocator, s);
        },
        .U16 => |v| {
            const s = std.fmt.bufPrint(&buf, "{d}u", [v]) catch "0u";
            try out.appendSlice(allocator, s);
        },
        .I16 => |v| {
            const s = std.fmt.bufPrint(&buf, "{d}", [v]) catch "0";
            try out.appendSlice(allocator, s);
        },
        .I64 => |v| {
            if (v == std.math.minInt(i64)) {
                try out.appendSlice(allocator, "(-9223372036854775807L - 1L)");
            } else {
                const s = std.fmt.bufPrint(&buf, "{d}L", [v]) catch "0L";
                try out.appendSlice(allocator, s);
            }
        },
        .U64 => |v| {
            const s = std.fmt.bufPrint(&buf, "{d}uL", [v]) catch "0uL";
            try out.appendSlice(allocator, s);
        },
        .F16 => |v| {
            const fv: f64 = f64(v);
            if (std.math.isNan(fv)) {
                try out.appendSlice(allocator, "half(0.0 / 0.0)");
            } else if (std.math.isInf(fv)) {
                try out.appendSlice(allocator, if (fv < 0.0) "half(-1.0 / 0.0)" else "half(1.0 / 0.0)");
            } else {
                const s = std.fmt.bufPrint(&buf, "half({d})", [fv]) catch "half(0.0)";
                try out.appendSlice(allocator, s);
            }
        },
        .F32 => |v| {
            if (std.math.isNan(v)) {
                try out.appendSlice(allocator, "asfloat(0x7fc00000u)");
            } else if (std.math.isInf(v)) {
                try out.appendSlice(allocator, if (v < 0.0) "asfloat(0xff800000u)" else "asfloat(0x7f800000u)");
            } else {
                const s = std.fmt.bufPrint(&buf, "{d}", [v]) catch "0.0";
                try out.appendSlice(allocator, s);
                if (std.mem.indexOfScalar(u8, s, '.') == null && std.mem.indexOfScalar(u8, s, 'e') == null && std.mem.indexOfScalar(u8, s, 'E') == null) {
                    try out.appendSlice(allocator, ".0");
                }
            }
        },
        .F64 => |v| {
            if (std.math.isNan(v)) {
                try out.appendSlice(allocator, "double(0.0 / 0.0)");
            } else if (std.math.isInf(v)) {
                try out.appendSlice(allocator, if (v < 0.0) "double(-1.0 / 0.0)" else "double(1.0 / 0.0)");
            } else {
                const s = std.fmt.bufPrint(&buf, "{d}", [v]) catch "0.0";
                try out.appendSlice(allocator, s);
                if (std.mem.indexOfScalar(u8, s, '.') == null && std.mem.indexOfScalar(u8, s, 'e') == null && std.mem.indexOfScalar(u8, s, 'E') == null) {
                    try out.appendSlice(allocator, ".0");
                }
                try out.append(allocator, 'L');
            }
        },
        .AbstractInt => |v| {
            const s = std.fmt.bufPrint(&buf, "{d}", [v]) catch "0";
            try out.appendSlice(allocator, s);
        },
        .AbstractFloat => |v| {
            const s = std.fmt.bufPrint(&buf, "{d}", [v]) catch "0.0";
            try out.appendSlice(allocator, s);
            if (std.mem.indexOfScalar(u8, s, '.') == null && std.mem.indexOfScalar(u8, s, 'e') == null) {
                try out.appendSlice(allocator, ".0");
            }
        },
    }
}

/// Writes an HLSL vector or scalar type name (e.g. `float`, `float4`, `int2`).
pub fn writeHlslScalarOrVector(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    scalar: Scalar,
    size: VectorSize?,
): void! {
    try out.appendSlice(allocator, try scalarToHlslStr(scalar));
    if (sz := size) {
        try out.appendSlice(allocator, vectorSizeToHlslStr(sz));
    }
}

/// Writes an HLSL matrix type name (note: Naga `columns x rows` is written as `floatCxR`
/// because Naga HLSL stores matrices transposed with `row_major`).
pub fn writeHlslMatrixType(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    columns: VectorSize,
    rows: VectorSize,
    scalar: Scalar,
    row_major_prefix: bool,
): void! {
    if (row_major_prefix) {
        try out.appendSlice(allocator, "row_major ");
    }
    try out.appendSlice(allocator, try scalarToHlslStr(scalar));
    try out.appendSlice(allocator, vectorSizeToHlslStr(columns));
    try out.append(allocator, 'x');
    try out.appendSlice(allocator, vectorSizeToHlslStr(rows));
}

/// Writes the HLSL memory qualifier prefix (`globallycoherent `) when `COHERENT` is set.
pub fn writeHlslMemoryDecorations(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    decorations: MemoryDecorations,
): void! {
    if (decorations.contains(MemoryDecorations.COHERENT)) {
        try out.appendSlice(allocator, "globallycoherent ");
    }
}

/// Writes an HLSL `ByteAddressBuffer` or `RWByteAddressBuffer` type depending on `StorageAccess`.
pub fn writeHlslStorageBufferType(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    access: StorageAccess,
): void! {
    if (access.contains(StorageAccess.STORE) || access.contains(StorageAccess.ATOMIC)) {
        try out.appendSlice(allocator, "RWByteAddressBuffer");
    } else {
        try out.appendSlice(allocator, "ByteAddressBuffer");
    }
}

/// Returns the HLSL register letter (`t`, `u`, `b`, `s`) for a global variable's address space and type.
pub fn globalRegisterType(
    space: AddressSpace,
    ty_inner: TypeInner,
): u8 {
    return switch (space) {
        .Uniform => 'b',
        .Immediate => 'b',
        .Storage { access } => if (access.contains(StorageAccess.STORE) || access.contains(StorageAccess.ATOMIC)) 'u' else 't',
        .Handle => switch (ty_inner) {
            .Sampler => 's',
            .Image { class: img_class } => switch (img_class) {
                .Storage { access } => if (access.contains(StorageAccess.STORE) || access.contains(StorageAccess.ATOMIC)) 'u' else 't',
                else => 't',
            },
            .BindingArray { base } => 't',
            .AccelerationStructure => 't',
            else => 't',
        },
        else => 'b',
    };
}
