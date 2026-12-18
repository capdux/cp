// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// GLSL backend version/profile capability matrix, built-in function mapping, storage
// format qualifiers, and extension directive emitters.
// Ported from `src/back/glsl/{mod,features,writer}.rs`.

const std = @import("std");
import {
    Scalar,
    ScalarKind,
    VectorSize,
    BuiltIn,
    Interpolation,
    Sampling,
    ImageDimension,
    StorageFormat,
} from "./ir_types.cp";
import {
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
// GLSL Version & Profile Capability Queries
// ---------------------------------------------------------------------------

pub enum GlslProfileKind: u8 {
    Desktop,
    Embedded,
}

pub struct GlslTargetVersion {
    pub profile: GlslProfileKind,
    pub number: u16,

    pub static fn desktop(num: u16) -> GlslTargetVersion {
        return GlslTargetVersion{ profile: GlslProfileKind.Desktop, number: num };
    }

    pub static fn embedded(num: u16) -> GlslTargetVersion {
        return GlslTargetVersion{ profile: GlslProfileKind.Embedded, number: num };
    }

    pub fn isEs() -> bool {
        return _.profile == GlslProfileKind.Embedded;
    }

    pub fn supportsExplicitLocations() -> bool {
        return switch (_.profile) {
            .Desktop => _.number >= 330,
            .Embedded => _.number >= 300,
        };
    }

    pub fn supportsComputeShaders() -> bool {
        return switch (_.profile) {
            .Desktop => _.number >= 430,
            .Embedded => _.number >= 310,
        };
    }

    pub fn supportsStorageBuffers() -> bool {
        return switch (_.profile) {
            .Desktop => _.number >= 430,
            .Embedded => _.number >= 310,
        };
    }

    pub fn supportsIoLocations() -> bool {
        return switch (_.profile) {
            .Desktop => _.number >= 410,
            .Embedded => _.number >= 310,
        };
    }

    pub fn supportsPackUnpack4x8() -> bool {
        return switch (_.profile) {
            .Desktop => _.number >= 400,
            .Embedded => _.number >= 310,
        };
    }

    pub fn supportsDerivativeControl() -> bool {
        return _.profile == GlslProfileKind.Desktop and _.number >= 450;
    }

    pub fn supportsEarlyDepthTest() -> bool {
        return switch (_.profile) {
            .Desktop => _.number >= 420,
            .Embedded => _.number >= 310,
        };
    }

    pub fn supportsFma() -> bool {
        return switch (_.profile) {
            .Desktop => _.number >= 400,
            .Embedded => _.number >= 320,
        };
    }

    pub fn formatVersionDirective(allocator: std.mem.Allocator) -> []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "#version ");
        let buf: [16]u8 = undefined;
        const num_s = std.fmt.bufPrint(&buf, "{d}", .{_.number}) catch "330";
        try out.appendSlice(allocator, num_s);
        if (_.profile == GlslProfileKind.Embedded) {
            try out.appendSlice(allocator, " es\n");
        } else {
            try out.appendSlice(allocator, " core\n");
        }
        return out.toOwnedSlice(allocator);
    }
}

// ---------------------------------------------------------------------------
// GLSL Backend Built-in & Qualifier Mappers
// ---------------------------------------------------------------------------

pub fn glslScalarTypeName(s: Scalar) -> string {
    return switch (s.kind) {
        .Sint => "int",
        .Uint => "uint",
        .Float => if (s.width == 8) "double" else "float",
        .Bool => "bool",
        .AbstractInt => "int",
        .AbstractFloat => "float",
    };
}

pub fn glslVectorTypeName(s: Scalar, sz: VectorSize) -> string {
    return switch (s.kind) {
        .Float => if (s.width == 8) switch (sz) {
            .Bi => "dvec2",
            .Tri => "dvec3",
            .Quad => "dvec4",
        } else switch (sz) {
            .Bi => "vec2",
            .Tri => "vec3",
            .Quad => "vec4",
        },
        .Sint, .AbstractInt => switch (sz) {
            .Bi => "ivec2",
            .Tri => "ivec3",
            .Quad => "ivec4",
        },
        .Uint => switch (sz) {
            .Bi => "uvec2",
            .Tri => "uvec3",
            .Quad => "uvec4",
        },
        .Bool => switch (sz) {
            .Bi => "bvec2",
            .Tri => "bvec3",
            .Quad => "bvec4",
        },
        .AbstractFloat => switch (sz) {
            .Bi => "vec2",
            .Tri => "vec3",
            .Quad => "vec4",
        },
    };
}

pub fn glslBuiltInVarName(bi: BuiltIn, stage: ShaderStage) -> string? {
    return switch (bi) {
        .Position => if (stage == ShaderStage.Fragment) "gl_FragCoord" else "gl_Position",
        .ViewIndex => "gl_ViewID_OVR",
        .BaseInstance => "gl_BaseInstance",
        .BaseVertex => "gl_BaseVertex",
        .ClipDistances => "gl_ClipDistance",
        .CullDistance => "gl_CullDistance",
        .InstanceIndex => "gl_InstanceID",
        .PointSize => "gl_PointSize",
        .VertexIndex => "gl_VertexID",
        .DrawID => "gl_DrawID",
        .FragDepth => "gl_FragDepth",
        .PointCoord => "gl_PointCoord",
        .FrontFacing => "gl_FrontFacing",
        .PrimitiveIndex => "gl_PrimitiveID",
        .SampleIndex => "gl_SampleID",
        .SampleMask => "gl_SampleMask",
        .GlobalInvocationId => "gl_GlobalInvocationID",
        .LocalInvocationId => "gl_LocalInvocationID",
        .LocalInvocationIndex => "gl_LocalInvocationIndex",
        .WorkGroupId => "gl_WorkGroupID",
        .WorkGroupSize => "gl_WorkGroupSize",
        .NumWorkGroups => "gl_NumWorkGroups",
        else => null,
    };
}

pub fn glslMathFunctionName(fun: MathFunction) -> string {
    return switch (fun) {
        .Abs => "abs",
        .Min => "min",
        .Max => "max",
        .Clamp => "clamp",
        .Saturate => "_naga_saturate",
        .Cos => "cos",
        .Cosh => "cosh",
        .Sin => "sin",
        .Sinh => "sinh",
        .Tan => "tan",
        .Tanh => "tanh",
        .Acos => "acos",
        .Asin => "asin",
        .Atan => "atan",
        .Atan2 => "atan",
        .Asinh => "asinh",
        .Acosh => "acosh",
        .Atanh => "atanh",
        .Radians => "radians",
        .Degrees => "degrees",
        .Ceil => "ceil",
        .Floor => "floor",
        .Round => "roundEven",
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
        .Outer => "outerProduct",
        .Cross => "cross",
        .Distance => "distance",
        .Length => "length",
        .Normalize => "normalize",
        .FaceForward => "faceforward",
        .Reflect => "reflect",
        .Refract => "refract",
        .Sign => "sign",
        .Fma => "fma",
        .Mix => "mix",
        .Step => "step",
        .SmoothStep => "smoothstep",
        .Sqrt => "sqrt",
        .InverseSqrt => "inversesqrt",
        .Inverse => "inverse",
        .Transpose => "transpose",
        .Determinant => "determinant",
        .CountTrailingZeros => "findLSB",
        .CountLeadingZeros => "_naga_clz",
        .CountOneBits => "bitCount",
        .ReverseBits => "bitfieldReverse",
        .ExtractBits => "bitfieldExtract",
        .InsertBits => "bitfieldInsert",
        .FirstTrailingBit => "findLSB",
        .FirstLeadingBit => "findMSB",
        .Pack4x8snorm => "packSnorm4x8",
        .Pack4x8unorm => "packUnorm4x8",
        .Pack2x16snorm => "packSnorm2x16",
        .Pack2x16unorm => "packUnorm2x16",
        .Pack2x16float => "packHalf2x16",
        .Unpack4x8snorm => "unpackSnorm4x8",
        .Unpack4x8unorm => "unpackUnorm4x8",
        .Unpack2x16snorm => "unpackSnorm2x16",
        .Unpack2x16unorm => "unpackUnorm2x16",
        .Unpack2x16float => "unpackHalf2x16",
        else => "_naga_glsl_ext",
    };
}

pub fn glslStorageFormatQualifier(fmt: StorageFormat) -> string {
    return switch (fmt) {
        .R8Unorm => "r8",
        .R8Snorm => "r8_snorm",
        .R8Uint => "r8ui",
        .R8Sint => "r8i",
        .R16Uint => "r16ui",
        .R16Sint => "r16i",
        .R16Float => "r16f",
        .Rg8Unorm => "rg8",
        .Rg8Snorm => "rg8_snorm",
        .Rg8Uint => "rg8ui",
        .Rg8Sint => "rg8i",
        .R32Uint => "r32ui",
        .R32Sint => "r32i",
        .R32Float => "r32f",
        .Rg16Uint => "rg16ui",
        .Rg16Sint => "rg16i",
        .Rg16Float => "rg16f",
        .Rgba8Unorm => "rgba8",
        .Rgba8Snorm => "rgba8_snorm",
        .Rgba8Uint => "rgba8ui",
        .Rgba8Sint => "rgba8i",
        .Rgb10a2Uint => "rgb10_a2ui",
        .Rgb10a2Unorm => "rgb10_a2",
        .Rg11b10Ufloat => "r11f_g11f_b10f",
        .Rg32Uint => "rg32ui",
        .Rg32Sint => "rg32i",
        .Rg32Float => "rg32f",
        .Rgba16Uint => "rgba16ui",
        .Rgba16Sint => "rgba16i",
        .Rgba16Float => "rgba16f",
        .Rgba32Uint => "rgba32ui",
        .Rgba32Sint => "rgba32i",
        .Rgba32Float => "rgba32f",
        .R16Unorm => "r16",
        .R16Snorm => "r16_snorm",
        .Rg16Unorm => "rg16",
        .Rg16Snorm => "rg16_snorm",
        .Rgba16Unorm => "rgba16",
        .Rgba16Snorm => "rgba16_snorm",
        else => "rgba8",
    };
}

pub fn glslInterpolationQualifier(interp: Interpolation, sampling: Sampling?) -> string {
    return switch (interp) {
        .Flat => "flat",
        .Linear => if (s := sampling) switch (s) {
            .Centroid => "noperspective centroid",
            .Sample => "noperspective sample",
            else => "noperspective",
        } else "noperspective",
        .Perspective => if (s := sampling) switch (s) {
            .Centroid => "smooth centroid",
            .Sample => "smooth sample",
            else => "smooth",
        } else "smooth",
        else => "smooth",
    };
}

pub fn glslAtomicFunctionName(fun: AtomicFunction) -> string {
    return switch (fun) {
        .Add, .Subtract => "atomicAdd",
        .And => "atomicAnd",
        .ExclusiveOr => "atomicXor",
        .InclusiveOr => "atomicOr",
        .Min => "atomicMin",
        .Max => "atomicMax",
        .Exchange => "atomicExchange",
    };
}

pub fn glslBarrierCall(barrier: Barrier) -> string {
    if ((barrier.bits & Barrier.WORK_GROUP.bits) != 0) {
        return "barrier();";
    }
    if ((barrier.bits & Barrier.STORAGE.bits) != 0) {
        return "memoryBarrierBuffer();";
    }
    if ((barrier.bits & Barrier.TEXTURE.bits) != 0) {
        return "memoryBarrierImage();";
    }
    return "memoryBarrier();";
}
