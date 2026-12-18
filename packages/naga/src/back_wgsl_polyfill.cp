// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// WGSL backend polyfill emitters, canonical WGSL type/qualifier/builtin formatters,
// and enable-directive tracker.
// Ported from `src/back/wgsl/{polyfill/mod.rs,writer.rs}`.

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
// WGSL Enable-Directive Tracker
// ---------------------------------------------------------------------------

pub struct WgslEnableFlags {
    pub f16: bool,
    pub dual_source_blending: bool,
    pub clip_distances: bool,
    pub subgroups: bool,
    pub primitive_index: bool,

    pub static fn empty() -> WgslEnableFlags {
        return WgslEnableFlags{
            f16: false,
            dual_source_blending: false,
            clip_distances: false,
            subgroups: false,
            primitive_index: false,
        };
    }

    pub fn writeDirectives(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)) -> void! {
        if (_.f16) try out.appendSlice(allocator, "enable f16;\n");
        if (_.dual_source_blending) try out.appendSlice(allocator, "enable dual_source_blending;\n");
        if (_.clip_distances) try out.appendSlice(allocator, "enable clip_distances;\n");
        if (_.subgroups) try out.appendSlice(allocator, "enable subgroups;\n");
        if (_.primitive_index) try out.appendSlice(allocator, "enable primitive_index;\n");
    }
}

// ---------------------------------------------------------------------------
// WGSL Canonical Type, Qualifier, and Builtin Formatters
// ---------------------------------------------------------------------------

pub fn wgslScalarName(s: Scalar) -> string {
    return switch (s.kind) {
        .Sint => if (s.width == 8) "i64" else "i32",
        .Uint => if (s.width == 8) "u64" else "u32",
        .Float => if (s.width == 2) "f16" else if (s.width == 8) "f64" else "f32",
        .Bool => "bool",
        .AbstractInt => "i32",
        .AbstractFloat => "f32",
    };
}

pub fn wgslVectorPrefix(sz: VectorSize) -> string {
    return switch (sz) {
        .Bi => "vec2",
        .Tri => "vec3",
        .Quad => "vec4",
    };
}

pub fn wgslAddressSpaceName(space: AddressSpace) -> string {
    return switch (space) {
        .Function => "function",
        .Private => "private",
        .WorkGroup => "workgroup",
        .Uniform => "uniform",
        .Storage => |acc| if (acc.contains(StorageAccess.STORE)) "storage, read_write" else "storage, read",
        .Handle => "handle",
        .Immediate => "immediate",
        else => "private",
    };
}

pub fn wgslBuiltInAttributeName(bi: BuiltIn) -> string? {
    return switch (bi) {
        .Position => "position",
        .ViewIndex => "view_index",
        .ClipDistances => "clip_distances",
        .InstanceIndex => "instance_index",
        .VertexIndex => "vertex_index",
        .FragDepth => "frag_depth",
        .FrontFacing => "front_facing",
        .PrimitiveIndex => "primitive_index",
        .SampleIndex => "sample_index",
        .SampleMask => "sample_mask",
        .GlobalInvocationId => "global_invocation_id",
        .LocalInvocationId => "local_invocation_id",
        .LocalInvocationIndex => "local_invocation_index",
        .WorkGroupId => "workgroup_id",
        .NumWorkGroups => "num_workgroups",
        .SubgroupSize => "subgroup_size",
        .SubgroupInvocationId => "subgroup_invocation_id",
        .SubgroupId => "subgroup_id",
        .NumSubgroups => "num_subgroups",
        else => null,
    };
}

pub fn wgslStageAttribute(stage: ShaderStage) -> string {
    return switch (stage) {
        .Vertex => "@vertex",
        .Fragment => "@fragment",
        .Compute => "@compute",
        .Task => "@task",
        .Mesh => "@mesh",
        else => "@compute",
    };
}

pub fn wgslInterpolationAttribute(interp: Interpolation, sampling: Sampling?) -> string {
    return switch (interp) {
        .Flat => "@interpolate(flat)",
        .Linear => if (s := sampling) switch (s) {
            .Centroid => "@interpolate(linear, centroid)",
            .Sample => "@interpolate(linear, sample)",
            else => "@interpolate(linear)",
        } else "@interpolate(linear)",
        .Perspective => if (s := sampling) switch (s) {
            .Centroid => "@interpolate(perspective, centroid)",
            .Sample => "@interpolate(perspective, sample)",
            else => "@interpolate(perspective)",
        } else "@interpolate(perspective)",
        else => "@interpolate(perspective)",
    };
}

pub fn wgslStorageFormatName(fmt: StorageFormat) -> string {
    return switch (fmt) {
        .R8Unorm => "r8unorm",
        .R8Snorm => "r8snorm",
        .R8Uint => "r8uint",
        .R8Sint => "r8sint",
        .R16Uint => "r16uint",
        .R16Sint => "r16sint",
        .R16Float => "r16float",
        .Rg8Unorm => "rg8unorm",
        .Rg8Snorm => "rg8snorm",
        .Rg8Uint => "rg8uint",
        .Rg8Sint => "rg8sint",
        .R32Uint => "r32uint",
        .R32Sint => "r32sint",
        .R32Float => "r32float",
        .Rg16Uint => "rg16uint",
        .Rg16Sint => "rg16sint",
        .Rg16Float => "rg16float",
        .Rgba8Unorm => "rgba8unorm",
        .Rgba8Snorm => "rgba8snorm",
        .Rgba8Uint => "rgba8uint",
        .Rgba8Sint => "rgba8sint",
        .Bgra8Unorm => "bgra8unorm",
        .Rgb10a2Uint => "rgb10a2uint",
        .Rgb10a2Unorm => "rgb10a2unorm",
        .Rg11b10Ufloat => "rg11b10ufloat",
        .Rg32Uint => "rg32uint",
        .Rg32Sint => "rg32sint",
        .Rg32Float => "rg32float",
        .Rgba16Uint => "rgba16uint",
        .Rgba16Sint => "rgba16sint",
        .Rgba16Float => "rgba16float",
        .Rgba32Uint => "rgba32uint",
        .Rgba32Sint => "rgba32sint",
        .Rgba32Float => "rgba32float",
        .R16Unorm => "r16unorm",
        .R16Snorm => "r16snorm",
        .Rg16Unorm => "rg16unorm",
        .Rg16Snorm => "rg16snorm",
        .Rgba16Unorm => "rgba16unorm",
        .Rgba16Snorm => "rgba16snorm",
        else => "rgba8unorm",
    };
}

pub fn wgslMathFunctionName(fun: MathFunction) -> string {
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
        .Asinh => "asinh",
        .Acosh => "acosh",
        .Atanh => "atanh",
        .Radians => "radians",
        .Degrees => "degrees",
        .Ceil => "ceil",
        .Floor => "floor",
        .Round => "round",
        .Fract => "fract",
        .Trunc => "trunc",
        .Modf => "modf",
        .Frexp => "frexp",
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
        .FaceForward => "faceForward",
        .Reflect => "reflect",
        .Refract => "refract",
        .Sign => "sign",
        .Fma => "fma",
        .Mix => "mix",
        .Step => "step",
        .SmoothStep => "smoothstep",
        .Sqrt => "sqrt",
        .InverseSqrt => "inverseSqrt",
        .Transpose => "transpose",
        .Determinant => "determinant",
        .QuantizeToF16 => "quantizeToF16",
        .CountTrailingZeros => "countTrailingZeros",
        .CountLeadingZeros => "countLeadingZeros",
        .CountOneBits => "countOneBits",
        .ReverseBits => "reverseBits",
        .ExtractBits => "extractBits",
        .InsertBits => "insertBits",
        .FirstTrailingBit => "firstTrailingBit",
        .FirstLeadingBit => "firstLeadingBit",
        .Pack4x8snorm => "pack4x8snorm",
        .Pack4x8unorm => "pack4x8unorm",
        .Pack2x16snorm => "pack2x16snorm",
        .Pack2x16unorm => "pack2x16unorm",
        .Pack2x16float => "pack2x16float",
        .Unpack4x8snorm => "unpack4x8snorm",
        .Unpack4x8unorm => "unpack4x8unorm",
        .Unpack2x16snorm => "unpack2x16snorm",
        .Unpack2x16unorm => "unpack2x16unorm",
        .Unpack2x16float => "unpack2x16float",
        .Dot4I8Packed => "dot4I8Packed",
        .Dot4U8Packed => "dot4U8Packed",
        else => "_naga_wgsl_ext",
    };
}

pub fn wgslAtomicFunctionName(fun: AtomicFunction) -> string {
    return switch (fun) {
        .Add => "atomicAdd",
        .Subtract => "atomicSub",
        .And => "atomicAnd",
        .ExclusiveOr => "atomicXor",
        .InclusiveOr => "atomicOr",
        .Min => "atomicMin",
        .Max => "atomicMax",
        .Exchange => "atomicExchange",
    };
}

pub fn wgslBarrierCall(barrier: Barrier) -> string {
    if ((barrier.bits & Barrier.WORK_GROUP.bits) != 0) return "workgroupBarrier();";
    if ((barrier.bits & Barrier.STORAGE.bits) != 0) return "storageBarrier();";
    if ((barrier.bits & Barrier.TEXTURE.bits) != 0) return "textureBarrier();";
    return "workgroupBarrier();";
}

pub fn wgslSubgroupFunctionName(op: SubgroupOperation, collective: CollectiveOperation) -> string {
    return switch (collective) {
        .Reduce => switch (op) {
            .All => "subgroupAll",
            .Any => "subgroupAny",
            .Add => "subgroupAdd",
            .Mul => "subgroupMul",
            .Min => "subgroupMin",
            .Max => "subgroupMax",
            .And => "subgroupAnd",
            .Or => "subgroupOr",
            .Xor => "subgroupXor",
        },
        .InclusiveScan => switch (op) {
            .Add => "subgroupInclusiveAdd",
            .Mul => "subgroupInclusiveMul",
            else => "subgroupInclusiveAdd",
        },
        .ExclusiveScan => switch (op) {
            .Add => "subgroupExclusiveAdd",
            .Mul => "subgroupExclusiveMul",
            else => "subgroupExclusiveAdd",
        },
    };
}

// ---------------------------------------------------------------------------
// WGSL Inverse Matrix Polyfill Emitter (`src/back/wgsl/polyfill/inverse/`)
// ---------------------------------------------------------------------------

pub fn emitWgslInverse2x2Polyfill(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)) -> void! {
    try out.appendSlice(allocator, "fn _naga_inverse_2x2(m: mat2x2<f32>) -> mat2x2<f32> {\n");
    try out.appendSlice(allocator, "    let det = m[0][0] * m[1][1] - m[1][0] * m[0][1];\n");
    try out.appendSlice(allocator, "    let inv_det = 1.0 / det;\n");
    try out.appendSlice(allocator, "    return mat2x2<f32>(\n");
    try out.appendSlice(allocator, "        vec2<f32>(m[1][1] * inv_det, -m[0][1] * inv_det),\n");
    try out.appendSlice(allocator, "        vec2<f32>(-m[1][0] * inv_det, m[0][0] * inv_det),\n");
    try out.appendSlice(allocator, "    );\n");
    try out.appendSlice(allocator, "}\n");
}

pub fn emitWgslInverse3x3Polyfill(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)) -> void! {
    try out.appendSlice(allocator, "fn _naga_inverse_3x3(m: mat3x3<f32>) -> mat3x3<f32> {\n");
    try out.appendSlice(allocator, "    let c0 = cross(m[1], m[2]);\n");
    try out.appendSlice(allocator, "    let c1 = cross(m[2], m[0]);\n");
    try out.appendSlice(allocator, "    let c2 = cross(m[0], m[1]);\n");
    try out.appendSlice(allocator, "    let inv_det = 1.0 / dot(m[0], c0);\n");
    try out.appendSlice(allocator, "    return transpose(mat3x3<f32>(c0 * inv_det, c1 * inv_det, c2 * inv_det));\n");
    try out.appendSlice(allocator, "}\n");
}
