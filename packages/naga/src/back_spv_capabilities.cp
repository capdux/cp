// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// SPIR-V backend capability dependency table, version requirements, extension catalog,
// storage-format capability resolver, and GLSL.std.450 extended opcode table.
// Ported from `src/back/spv/{mod,layout,helpers}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Scalar,
    ScalarKind,
    BuiltIn,
    StorageFormat,
    ImageDimension,
} from "./ir_types.cp";
import { MathFunction } from "./ir_expr.cp";
import { ShaderStage } from "./ir_stmt.cp";

// ---------------------------------------------------------------------------
// SPIR-V Version & Capability Requirement Matrix
// ---------------------------------------------------------------------------

pub struct SpvTargetVersion {
    pub major: u8,
    pub minor: u8,

    pub static fn v1_0() -> SpvTargetVersion { return SpvTargetVersion{ major: 1, minor: 0 }; }
    pub static fn v1_1() -> SpvTargetVersion { return SpvTargetVersion{ major: 1, minor: 1 }; }
    pub static fn v1_2() -> SpvTargetVersion { return SpvTargetVersion{ major: 1, minor: 2 }; }
    pub static fn v1_3() -> SpvTargetVersion { return SpvTargetVersion{ major: 1, minor: 3 }; }
    pub static fn v1_4() -> SpvTargetVersion { return SpvTargetVersion{ major: 1, minor: 4 }; }
    pub static fn v1_5() -> SpvTargetVersion { return SpvTargetVersion{ major: 1, minor: 5 }; }
    pub static fn v1_6() -> SpvTargetVersion { return SpvTargetVersion{ major: 1, minor: 6 }; }

    pub fn toWord() -> u32 {
        return (@as(u32, _.major) << 16) | (@as(u32, _.minor) << 8);
    }

    pub fn atLeast(maj: u8, min: u8) -> bool {
        if (_.major > maj) return true;
        if (_.major < maj) return false;
        return _.minor >= min;
    }

    pub fn supportsGroupNonUniform() -> bool {
        return _.atLeast(1, 3);
    }

    pub fn supportsRuntimeDescriptorArray() -> bool {
        return _.atLeast(1, 5);
    }

    pub fn supportsMeshShading() -> bool {
        return _.atLeast(1, 4);
    }

    pub fn supportsVulkanMemoryModel() -> bool {
        return _.atLeast(1, 5);
    }
}

pub enum SpvCapabilityCode: u32 {
    Matrix = 0,
    Shader = 1,
    Geometry = 2,
    Tessellation = 3,
    Addresses = 4,
    Linkage = 5,
    Float16 = 9,
    Float64 = 10,
    Int64 = 11,
    Int64Atomics = 12,
    ImageBasic = 13,
    Sampled1D = 43,
    Image1D = 44,
    SampledCubeArray = 45,
    SampledBuffer = 46,
    ImageBuffer = 47,
    ImageMSArray = 48,
    StorageImageExtendedFormats = 49,
    ImageQuery = 50,
    DerivativeControl = 51,
    InterpolationFunction = 52,
    TransformFeedback = 53,
    GeometryStreams = 54,
    StorageImageReadWithoutFormat = 55,
    StorageImageWriteWithoutFormat = 56,
    MultiViewport = 57,
    GroupNonUniform = 61,
    GroupNonUniformVote = 62,
    GroupNonUniformArithmetic = 63,
    GroupNonUniformBallot = 64,
    GroupNonUniformShuffle = 65,
    GroupNonUniformShuffleRelative = 66,
    GroupNonUniformClustered = 67,
    GroupNonUniformQuad = 68,
    DrawParameters = 4427,
    MultiView = 4439,
    StorageBuffer16BitAccess = 4433,
    UniformAndStorageBuffer16BitAccess = 4434,
    StoragePushConstant16 = 4435,
    StorageInputOutput16 = 4436,
    DeviceGroup = 4437,
    VariablePointersStorageBuffer = 4441,
    VariablePointers = 4442,
    RayQueryKHR = 4472,
    RayTracingKHR = 4479,
    RuntimeDescriptorArray = 5302,
    VulkanMemoryModel = 5345,
    FragmentBarycentricKHR = 5284,
    MeshShadingEXT = 5283,
    Int8 = 39,
    Int16 = 22,
    ClipDistance = 32,
    CullDistance = 33,
    SampleRateShading = 35,
    ImageCubeArray = 34,
}

/// Return the SPIR-V capability required by a `StorageFormat`, or `null` if core `Shader` suffices.
pub fn spvCapabilityForStorageFormat(fmt: StorageFormat) -> SpvCapabilityCode? {
    return switch (fmt) {
        .Rgba32Float, .Rgba16Float, .R32Float, .Rgba8Unorm, .Rgba8Snorm, .Rgba32Sint, .Rgba16Sint, .Rgba8Sint, .R32Sint, .Rgba32Uint, .Rgba16Uint, .Rgba8Uint, .R32Uint => null,
        else => SpvCapabilityCode.StorageImageExtendedFormats,
    };
}

/// Return the SPIR-V capability required by a `BuiltIn`, or `null` if core `Shader` suffices.
pub fn spvCapabilityForBuiltIn(bi: BuiltIn) -> SpvCapabilityCode? {
    return switch (bi) {
        .ClipDistance => SpvCapabilityCode.ClipDistance,
        .CullDistance => SpvCapabilityCode.CullDistance,
        .SampleIndex => SpvCapabilityCode.SampleRateShading,
        .PrimitiveIndex => SpvCapabilityCode.Geometry,
        .ViewIndex => SpvCapabilityCode.MultiView,
        .BaseVertex, .BaseInstance, .DrawID => SpvCapabilityCode.DrawParameters,
        .SubgroupSize, .SubgroupInvocationId, .SubgroupId, .NumSubgroups => SpvCapabilityCode.GroupNonUniform,
        .Barycentric => SpvCapabilityCode.FragmentBarycentricKHR,
        else => null,
    };
}

/// Return the SPIR-V capability required by a `Scalar` type, or `null` if core `Shader` suffices.
pub fn spvCapabilityForScalar(s: Scalar) -> SpvCapabilityCode? {
    return switch (s.kind) {
        .Float => if (s.width == 2) SpvCapabilityCode.Float16 else if (s.width == 8) SpvCapabilityCode.Float64 else null,
        .Sint, .Uint => if (s.width == 8) SpvCapabilityCode.Int64 else if (s.width == 2) SpvCapabilityCode.Int16 else if (s.width == 1) SpvCapabilityCode.Int8 else null,
        else => null,
    };
}

/// Return the required SPIR-V extension name for a given capability and target SPIR-V version,
/// or `null` if the capability is core in `ver`.
pub fn spvExtensionForCapability(cap: SpvCapabilityCode, ver: SpvTargetVersion) -> string? {
    return switch (cap) {
        .DrawParameters => if (ver.atLeast(1, 3)) null else "SPV_KHR_shader_draw_parameters",
        .MultiView => if (ver.atLeast(1, 3)) null else "SPV_KHR_multiview",
        .StorageBuffer16BitAccess, .UniformAndStorageBuffer16BitAccess, .StoragePushConstant16, .StorageInputOutput16 =>
            if (ver.atLeast(1, 3)) null else "SPV_KHR_16bit_storage",
        .VariablePointers, .VariablePointersStorageBuffer =>
            if (ver.atLeast(1, 3)) null else "SPV_KHR_variable_pointers",
        .VulkanMemoryModel => if (ver.atLeast(1, 5)) null else "SPV_KHR_vulkan_memory_model",
        .RuntimeDescriptorArray => if (ver.atLeast(1, 5)) null else "SPV_EXT_descriptor_indexing",
        .RayQueryKHR => "SPV_KHR_ray_query",
        .RayTracingKHR => "SPV_KHR_ray_tracing",
        .FragmentBarycentricKHR => "SPV_KHR_fragment_barycentric",
        .MeshShadingEXT => "SPV_EXT_mesh_shader",
        else => null,
    };
}

/// Map a Naga `MathFunction` + signedness to its `GLSL.std.450` extended instruction opcode.
pub fn spvGlslStd450Opcode(fun: MathFunction, is_signed_int: bool, is_unsigned_int: bool) -> u32? {
    return switch (fun) {
        .Round => 2, // RoundEven
        .Trunc => 3,
        .Abs => if (is_signed_int) 5 else 4,
        .Sign => if (is_signed_int) 7 else 6,
        .Floor => 8,
        .Ceil => 9,
        .Fract => 10,
        .Radians => 11,
        .Degrees => 12,
        .Sin => 13,
        .Cos => 14,
        .Tan => 15,
        .Asin => 16,
        .Acos => 17,
        .Atan => 18,
        .Sinh => 19,
        .Cosh => 20,
        .Tanh => 21,
        .Asinh => 22,
        .Acosh => 23,
        .Atanh => 24,
        .Atan2 => 25,
        .Pow => 26,
        .Exp => 27,
        .Log => 28,
        .Exp2 => 29,
        .Log2 => 30,
        .Sqrt => 31,
        .InverseSqrt => 32,
        .Determinant => 33,
        .Inverse => 34,
        .Modf => 35,
        .Min => if (is_signed_int) 39 else if (is_unsigned_int) 38 else 37,
        .Max => if (is_signed_int) 42 else if (is_unsigned_int) 41 else 40,
        .Clamp => if (is_signed_int) 45 else if (is_unsigned_int) 44 else 43,
        .Mix => 46,
        .Step => 48,
        .SmoothStep => 49,
        .Fma => 50,
        .Frexp => 51,
        .Ldexp => 53,
        .Pack4x8snorm => 54,
        .Pack4x8unorm => 55,
        .Pack2x16snorm => 56,
        .Pack2x16unorm => 57,
        .Pack2x16float => 58,
        .Unpack4x8snorm => 62,
        .Unpack4x8unorm => 63,
        .Unpack2x16snorm => 64,
        .Unpack2x16unorm => 65,
        .Unpack2x16float => 66,
        .Length => 67,
        .Distance => 68,
        .Cross => 69,
        .Normalize => 70,
        .FaceForward => 71,
        .Reflect => 72,
        .Refract => 73,
        .FirstTrailingBit => 74,
        .FirstLeadingBit => if (is_signed_int) 75 else 76,
        else => null,
    };
}

/// Map a Naga `ShaderStage` to its SPIR-V `ExecutionModel` word.
pub fn spvExecutionModelForStage(stage: ShaderStage) -> u32 {
    return switch (stage) {
        .Vertex => 0,
        .Fragment => 4,
        .Compute => 5,
        .Task => 5267,
        .Mesh => 5268,
        else => 5,
    };
}

/// Map a Naga `ImageDimension` to its SPIR-V `Dim` operand word.
pub fn spvDimForImageDimension(dim: ImageDimension) -> u32 {
    return switch (dim) {
        .D1 => 0,
        .D2 => 1,
        .D3 => 2,
        .Cube => 3,
    };
}

/// Lightweight deduplicating set of SPIR-V capabilities & extensions.
pub struct SpvRequirementTracker {
    pub capabilities: ManagedVec<u32>,
    pub extensions: ManagedVec<string>,
    pub target_version: SpvTargetVersion,

    pub static fn init(ver: SpvTargetVersion) -> SpvRequirementTracker {
        return SpvRequirementTracker{
            capabilities: ManagedVec<u32>.init(std.heap.page_allocator),
            extensions: ManagedVec<string>.init(std.heap.page_allocator),
            target_version: ver,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.capabilities.deinit();
        _.extensions.deinit();
    }

    pub fn requireCapability(*_, allocator: std.mem.Allocator, cap: SpvCapabilityCode) -> void! {
        const code: u32 = @intFromEnum(cap);
        for (existing of _.capabilities.items) {
            if (existing == code) return;
        }
        try _.capabilities.push(code);
        if (ext := spvExtensionForCapability(cap, _.target_version)) {
            try _.requireExtension(allocator, ext);
        }
    }

    pub fn requireExtension(*_, allocator: std.mem.Allocator, ext: string) -> void! {
        * = allocator;
        for (existing of _.extensions.items) {
            if (std.mem.eql(u8, existing, ext)) return;
        }
        try _.extensions.push(ext);
    }

    pub fn hasCapability(cap: SpvCapabilityCode) -> bool {
        const code: u32 = @intFromEnum(cap);
        for (existing of _.capabilities.items) {
            if (existing == code) return true;
        }
        return false;
    }

    pub fn hasExtension(ext: string) -> bool {
        for (existing of _.extensions.items) {
            if (std.mem.eql(u8, existing, ext)) return true;
        }
        return false;
    }
}
