// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// HLSL backend built-in intrinsic mappings, semantic formatter, shader-model capability
// queries, and polyfill emitter helpers.
// Ported from `src/back/hlsl/{conv,writer,help}.rs`.

const std = @import("std");
import {
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    BuiltIn,
    Interpolation,
    Sampling,
    ImageDimension,
    StorageFormat,
} from "./ir_types.cp";
import {
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import { ShaderStage, Barrier } from "./ir_stmt.cp";

// ---------------------------------------------------------------------------
// HLSL Shader Model & Feature Support (`src/back/hlsl/mod.rs`)
// ---------------------------------------------------------------------------

pub enum HlslShaderModel: u8 {
    V5_0,
    V5_1,
    V6_0,
    V6_1,
    V6_2,
    V6_3,
    V6_4,
    V6_5,
    V6_6,
    V6_7,

    pub fn major() -> u8 {
        return switch (_) {
            .V5_0, .V5_1 => 5,
            else => 6,
        };
    }

    pub fn minor() -> u8 {
        return switch (_) {
            .V5_0 => 0,
            .V5_1 => 1,
            .V6_0 => 0,
            .V6_1 => 1,
            .V6_2 => 2,
            .V6_3 => 3,
            .V6_4 => 4,
            .V6_5 => 5,
            .V6_6 => 6,
            .V6_7 => 7,
        };
    }

    pub fn supportsWaveOps() -> bool {
        return _.major() >= 6;
    }

    pub fn supportsF16() -> bool {
        return _.major() > 6 or (_.major() == 6 and _.minor() >= 2);
    }

    pub fn supportsRayTracing() -> bool {
        return _.major() > 6 or (_.major() == 6 and _.minor() >= 3);
    }

    pub fn supportsRayQuery() -> bool {
        return _.major() > 6 or (_.major() == 6 and _.minor() >= 5);
    }

    pub fn supportsMeshShaders() -> bool {
        return _.major() > 6 or (_.major() == 6 and _.minor() >= 5);
    }

    pub fn supportsInt64Atomics() -> bool {
        return _.major() > 6 or (_.major() == 6 and _.minor() >= 6);
    }

    pub fn profileName(stage: ShaderStage) -> string {
        const prefix: string = switch (stage) {
            .Vertex => "vs_",
            .Fragment => "ps_",
            .Compute => "cs_",
            .Task => "as_",
            .Mesh => "ms_",
            else => "cs_",
        };
        * = prefix;
        return switch (_) {
            .V5_0 => switch (stage) { .Vertex => "vs_5_0", .Fragment => "ps_5_0", else => "cs_5_0" },
            .V5_1 => switch (stage) { .Vertex => "vs_5_1", .Fragment => "ps_5_1", else => "cs_5_1" },
            .V6_0 => switch (stage) { .Vertex => "vs_6_0", .Fragment => "ps_6_0", else => "cs_6_0" },
            .V6_1 => switch (stage) { .Vertex => "vs_6_1", .Fragment => "ps_6_1", else => "cs_6_1" },
            .V6_2 => switch (stage) { .Vertex => "vs_6_2", .Fragment => "ps_6_2", else => "cs_6_2" },
            .V6_3 => switch (stage) { .Vertex => "vs_6_3", .Fragment => "ps_6_3", else => "cs_6_3" },
            .V6_4 => switch (stage) { .Vertex => "vs_6_4", .Fragment => "ps_6_4", else => "cs_6_4" },
            .V6_5 => switch (stage) { .Vertex => "vs_6_5", .Fragment => "ps_6_5", .Task => "as_6_5", .Mesh => "ms_6_5", else => "cs_6_5" },
            .V6_6 => switch (stage) { .Vertex => "vs_6_6", .Fragment => "ps_6_6", .Task => "as_6_6", .Mesh => "ms_6_6", else => "cs_6_6" },
            .V6_7 => switch (stage) { .Vertex => "vs_6_7", .Fragment => "ps_6_7", .Task => "as_6_7", .Mesh => "ms_6_7", else => "cs_6_7" },
        };
    }
}

// ---------------------------------------------------------------------------
// HLSL Intrinsic, BuiltIn Semantic, Interpolation, and Barrier Mappings
// ---------------------------------------------------------------------------

pub fn hlslScalarTypeName(s: Scalar) -> string {
    return switch (s.kind) {
        .Sint => if (s.width == 8) "int64_t" else "int",
        .Uint => if (s.width == 8) "uint64_t" else "uint",
        .Float => if (s.width == 2) "float16_t" else if (s.width == 8) "double" else "float",
        .Bool => "bool",
        .AbstractInt => "int",
        .AbstractFloat => "float",
    };
}

pub fn hlslBuiltInSemantic(bi: BuiltIn) -> string? {
    return switch (bi) {
        .Position => "SV_Position",
        .ViewIndex => "SV_ViewID",
        .ClipDistances => "SV_ClipDistance",
        .CullDistance => "SV_CullDistance",
        .InstanceIndex => "SV_InstanceID",
        .VertexIndex => "SV_VertexID",
        .FragDepth => "SV_Depth",
        .FrontFacing => "SV_IsFrontFace",
        .PrimitiveIndex => "SV_PrimitiveID",
        .SampleIndex => "SV_SampleIndex",
        .SampleMask => "SV_Coverage",
        .GlobalInvocationId => "SV_DispatchThreadID",
        .LocalInvocationId => "SV_GroupThreadID",
        .LocalInvocationIndex => "SV_GroupIndex",
        .WorkGroupId => "SV_GroupID",
        .Barycentric => "SV_Barycentrics",
        else => null,
    };
}

pub fn hlslInterpolationModifier(interp: Interpolation, sampling: Sampling?) -> string {
    return switch (interp) {
        .Flat => "nointerpolation",
        .Linear => if (s := sampling) switch (s) {
            .Centroid => "noperspective centroid",
            .Sample => "noperspective sample",
            else => "noperspective",
        } else "noperspective",
        .Perspective => if (s := sampling) switch (s) {
            .Centroid => "linear centroid",
            .Sample => "linear sample",
            else => "linear",
        } else "linear",
        else => "linear",
    };
}

pub fn hlslMathIntrinsic(fun: MathFunction) -> string {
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
        .Asinh => "_naga_asinh",
        .Acosh => "_naga_acosh",
        .Atanh => "_naga_atanh",
        .Radians => "radians",
        .Degrees => "degrees",
        .Ceil => "ceil",
        .Floor => "floor",
        .Round => "round",
        .Fract => "frac",
        .Trunc => "trunc",
        .Modf => "_naga_modf",
        .Frexp => "_naga_frexp",
        .Ldexp => "ldexp",
        .Exp => "exp",
        .Exp2 => "exp2",
        .Log => "log",
        .Log2 => "log2",
        .Pow => "pow",
        .Dot => "dot",
        .Outer => "_naga_outer",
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
        .Inverse => "_naga_inverse",
        .Transpose => "transpose",
        .Determinant => "determinant",
        .QuantizeToF16 => "_naga_quantize_f16",
        .CountTrailingZeros => "firstbitlow",
        .CountLeadingZeros => "_naga_clz",
        .CountOneBits => "countbits",
        .ReverseBits => "reversebits",
        .ExtractBits => "_naga_extract_bits",
        .InsertBits => "_naga_insert_bits",
        .FirstTrailingBit => "firstbitlow",
        .FirstLeadingBit => "firstbithigh",
        .Pack4x8snorm => "_naga_pack4x8snorm",
        .Pack4x8unorm => "_naga_pack4x8unorm",
        .Pack2x16snorm => "_naga_pack2x16snorm",
        .Pack2x16unorm => "_naga_pack2x16unorm",
        .Pack2x16float => "_naga_pack2x16float",
        .Unpack4x8snorm => "_naga_unpack4x8snorm",
        .Unpack4x8unorm => "_naga_unpack4x8unorm",
        .Unpack2x16snorm => "_naga_unpack2x16snorm",
        .Unpack2x16unorm => "_naga_unpack2x16unorm",
        .Unpack2x16float => "_naga_unpack2x16float",
        .Dot4I8Packed => "dot4add_i8packed",
        .Dot4U8Packed => "dot4add_u8packed",
        else => "_naga_hlsl_ext",
    };
}

pub fn hlslDerivativeIntrinsic(axis: DerivativeAxis, ctrl: DerivativeControl) -> string {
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

pub fn hlslRelationalIntrinsic(fun: RelationalFunction) -> string {
    return switch (fun) {
        .All => "all",
        .Any => "any",
        .IsNan => "isnan",
        .IsInf => "isinf",
    };
}

pub fn hlslSubgroupIntrinsic(op: SubgroupOperation, collective: CollectiveOperation) -> string {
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
        .InclusiveScan => switch (op) {
            .Add => "WavePrefixSum",
            .Mul => "WavePrefixProduct",
            else => "WavePrefixSum",
        },
        .ExclusiveScan => switch (op) {
            .Add => "WavePrefixSum",
            .Mul => "WavePrefixProduct",
            else => "WavePrefixSum",
        },
    };
}

pub fn hlslAtomicIntrinsic(fun: AtomicFunction, is_byte_address_buffer: bool) -> string {
    if (is_byte_address_buffer) {
        return switch (fun) {
            .Add, .Subtract => "InterlockedAdd",
            .And => "InterlockedAnd",
            .ExclusiveOr => "InterlockedXor",
            .InclusiveOr => "InterlockedOr",
            .Min => "InterlockedMin",
            .Max => "InterlockedMax",
            .Exchange => "InterlockedExchange",
        };
    }
    return switch (fun) {
        .Add, .Subtract => "InterlockedAdd",
        .And => "InterlockedAnd",
        .ExclusiveOr => "InterlockedXor",
        .InclusiveOr => "InterlockedOr",
        .Min => "InterlockedMin",
        .Max => "InterlockedMax",
        .Exchange => "InterlockedExchange",
    };
}

pub fn hlslBarrierCall(barrier: Barrier) -> string {
    const has_wg = (barrier.bits & Barrier.WORK_GROUP.bits) != 0;
    const has_dev = (barrier.bits & (Barrier.STORAGE.bits | Barrier.TEXTURE.bits)) != 0;
    if (has_wg and has_dev) return "AllMemoryBarrierWithGroupSync();";
    if (has_wg) return "GroupMemoryBarrierWithGroupSync();";
    if (has_dev) return "DeviceMemoryBarrierWithGroupSync();";
    return "GroupMemoryBarrierWithGroupSync();";
}

pub fn hlslTextureTypeName(dim: ImageDimension, arrayed: bool, multisampled: bool, is_rw: bool) -> string {
    if (is_rw) {
        return switch (dim) {
            .D1 => if (arrayed) "RWTexture1DArray" else "RWTexture1D",
            .D2 => if (arrayed) "RWTexture2DArray" else "RWTexture2D",
            .D3 => "RWTexture3D",
            .Cube => "RWTexture2DArray",
        };
    }
    if (multisampled) {
        return if (arrayed) "Texture2DMSArray" else "Texture2DMS";
    }
    return switch (dim) {
        .D1 => if (arrayed) "Texture1DArray" else "Texture1D",
        .D2 => if (arrayed) "Texture2DArray" else "Texture2D",
        .D3 => "Texture3D",
        .Cube => if (arrayed) "TextureCubeArray" else "TextureCube",
    };
}

pub fn hlslStorageFormatElementType(fmt: StorageFormat) -> string {
    return switch (fmt) {
        .R8Unorm, .R8Snorm, .R16Float, .R32Float, .R16Unorm, .R16Snorm => "float",
        .R8Uint, .R16Uint, .R32Uint => "uint",
        .R8Sint, .R16Sint, .R32Sint => "int",
        .Rg8Unorm, .Rg8Snorm, .Rg16Float, .Rg32Float, .Rg16Unorm, .Rg16Snorm => "float2",
        .Rg8Uint, .Rg16Uint, .Rg32Uint => "uint2",
        .Rg8Sint, .Rg16Sint, .Rg32Sint => "int2",
        .Rg11b10Ufloat => "float3",
        .Rgba8Unorm, .Rgba8Snorm, .Bgra8Unorm, .Rgb10a2Unorm, .Rgba16Float, .Rgba32Float, .Rgba16Unorm, .Rgba16Snorm => "float4",
        .Rgba8Uint, .Rgb10a2Uint, .Rgba16Uint, .Rgba32Uint => "uint4",
        .Rgba8Sint, .Rgba16Sint, .Rgba32Sint => "int4",
        else => "float4",
    };
}

/// Format an HLSL register binding annotation (`register(b0, space1)` / `t0` / `u0` / `s0`).
pub fn formatHlslRegisterBinding(
    allocator: std.mem.Allocator,
    reg_kind: u8,
    reg_index: u32,
    space_index: u32,
) -> []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "register(");
    try out.append(allocator, reg_kind);
    let num_buf: [16]u8 = undefined;
    const reg_s = std.fmt.bufPrint(&num_buf, "{d}", .{reg_index}) catch "";
    try out.appendSlice(allocator, reg_s);
    if (space_index > 0) {
        try out.appendSlice(allocator, ", space");
        const sp_s = std.fmt.bufPrint(&num_buf, "{d}", .{space_index}) catch "";
        try out.appendSlice(allocator, sp_s);
    }
    try out.append(allocator, ')');
    return out.toOwnedSlice(allocator);
}
