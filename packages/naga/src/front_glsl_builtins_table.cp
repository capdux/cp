// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// GLSL 450/460 built-in variable resolver, built-in function catalog, layout qualifier
// decoder, and GLSL scalar/vector/matrix type-name resolver.
// Ported from `src/front/glsl/{builtins,variables,types,parser/declarations}.rs`.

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
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import { ShaderStage, Barrier } from "./ir_stmt.cp";

fn glslEq(a: []const u8, b: []const u8) -> bool {
    return std.mem.eql(u8, a, b);
}

// ---------------------------------------------------------------------------
// GLSL Built-in Variable Resolver (`src/front/glsl/variables.rs`)
// ---------------------------------------------------------------------------

pub struct GlslBuiltInVarInfo {
    pub built_in: BuiltIn,
    pub scalar: Scalar,
    pub vec_size: u8,
    pub is_input: bool,
    pub is_output: bool,
    pub stage_mask: u8,
}

/// Resolve a GLSL `gl_*` built-in variable name to its Naga `BuiltIn` and type metadata.
pub fn resolveGlslBuiltInVar(name: []const u8, stage: ShaderStage) -> GlslBuiltInVarInfo? {
    const f32_s = Scalar{ kind: ScalarKind.Float, width: 4 };
    const i32_s = Scalar{ kind: ScalarKind.Sint, width: 4 };
    const u32_s = Scalar{ kind: ScalarKind.Uint, width: 4 };
    const bool_s = Scalar{ kind: ScalarKind.Bool, width: 1 };

    if (glslEq(name, "gl_Position")) {
        return GlslBuiltInVarInfo{
            built_in: BuiltIn{ .Position = .{ .invariant = false } },
            scalar: f32_s,
            vec_size: 4,
            is_input: false,
            is_output: true,
            stage_mask: 1 << 0,
        };
    }
    if (glslEq(name, "gl_PointSize")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.PointSize, scalar: f32_s, vec_size: 1, is_input: false, is_output: true, stage_mask: 1 << 0 };
    }
    if (glslEq(name, "gl_VertexIndex") or glslEq(name, "gl_VertexID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.VertexIndex, scalar: i32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 0 };
    }
    if (glslEq(name, "gl_InstanceIndex") or glslEq(name, "gl_InstanceID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.InstanceIndex, scalar: i32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 0 };
    }
    if (glslEq(name, "gl_BaseVertex")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.BaseVertex, scalar: i32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 0 };
    }
    if (glslEq(name, "gl_BaseInstance")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.BaseInstance, scalar: i32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 0 };
    }
    if (glslEq(name, "gl_DrawID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.DrawIndex, scalar: i32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 0 };
    }
    if (glslEq(name, "gl_ViewIndex")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.ViewIndex, scalar: i32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: (1 << 0) | (1 << 1) };
    }
    if (glslEq(name, "gl_FragCoord")) {
        return GlslBuiltInVarInfo{
            built_in: BuiltIn{ .Position = .{ .invariant = false } },
            scalar: f32_s,
            vec_size: 4,
            is_input: true,
            is_output: false,
            stage_mask: 1 << 1,
        };
    }
    if (glslEq(name, "gl_FrontFacing")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.FrontFacing, scalar: bool_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 1 };
    }
    if (glslEq(name, "gl_PointCoord")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.PointCoord, scalar: f32_s, vec_size: 2, is_input: true, is_output: false, stage_mask: 1 << 1 };
    }
    if (glslEq(name, "gl_FragDepth")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.FragDepth, scalar: f32_s, vec_size: 1, is_input: false, is_output: true, stage_mask: 1 << 1 };
    }
    if (glslEq(name, "gl_PrimitiveID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.PrimitiveIndex, scalar: i32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 1 };
    }
    if (glslEq(name, "gl_SampleID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.SampleIndex, scalar: i32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 1 };
    }
    if (glslEq(name, "gl_SampleMaskIn")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.SampleMask, scalar: i32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 1 };
    }
    if (glslEq(name, "gl_SampleMask")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.SampleMask, scalar: i32_s, vec_size: 1, is_input: false, is_output: true, stage_mask: 1 << 1 };
    }
    if (glslEq(name, "gl_NumWorkGroups")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.NumWorkGroups, scalar: u32_s, vec_size: 3, is_input: true, is_output: false, stage_mask: 1 << 2 };
    }
    if (glslEq(name, "gl_WorkGroupSize")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.WorkGroupSize, scalar: u32_s, vec_size: 3, is_input: true, is_output: false, stage_mask: 1 << 2 };
    }
    if (glslEq(name, "gl_WorkGroupID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.WorkGroupId, scalar: u32_s, vec_size: 3, is_input: true, is_output: false, stage_mask: 1 << 2 };
    }
    if (glslEq(name, "gl_LocalInvocationID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.LocalInvocationId, scalar: u32_s, vec_size: 3, is_input: true, is_output: false, stage_mask: 1 << 2 };
    }
    if (glslEq(name, "gl_GlobalInvocationID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.GlobalInvocationId, scalar: u32_s, vec_size: 3, is_input: true, is_output: false, stage_mask: 1 << 2 };
    }
    if (glslEq(name, "gl_LocalInvocationIndex")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.LocalInvocationIndex, scalar: u32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 2 };
    }
    if (glslEq(name, "gl_SubgroupSize")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.SubgroupSize, scalar: u32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 0x07 };
    }
    if (glslEq(name, "gl_SubgroupInvocationID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.SubgroupInvocationId, scalar: u32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 0x07 };
    }
    if (glslEq(name, "gl_SubgroupID")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.SubgroupId, scalar: u32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 2 };
    }
    if (glslEq(name, "gl_NumSubgroups")) {
        return GlslBuiltInVarInfo{ built_in: BuiltIn.NumSubgroups, scalar: u32_s, vec_size: 1, is_input: true, is_output: false, stage_mask: 1 << 2 };
    }
    * = stage;
    return null;
}

// ---------------------------------------------------------------------------
// GLSL Built-in Function Resolver (`src/front/glsl/builtins.rs`)
// ---------------------------------------------------------------------------

pub enum GlslBuiltinFnKind: u8 {
    Unknown,
    Math,
    Relational,
    Derivative,
    TextureSample,
    TextureLod,
    TextureGrad,
    TextureOffset,
    TextureGather,
    TexelFetch,
    TextureSize,
    TextureQueryLevels,
    TextureSamples,
    ImageLoad,
    ImageStore,
    ImageSize,
    AtomicOp,
    AtomicCompSwap,
    Barrier,
    MemoryBarrier,
    BitcastFloatToInt,
    BitcastFloatToUint,
    BitcastIntToFloat,
    BitcastUintToFloat,
    SubgroupOp,
    SubgroupBallot,
}

pub struct GlslBuiltinFnDesc {
    pub kind: GlslBuiltinFnKind,
    pub math_fn: MathFunction?,
    pub rel_fn: RelationalFunction?,
    pub deriv_axis: DerivativeAxis?,
    pub deriv_ctrl: DerivativeControl?,
    pub atomic_fn: AtomicFunction?,
    pub subgroup_op: SubgroupOperation?,
    pub collective_op: CollectiveOperation?,

    pub static fn unknown() -> GlslBuiltinFnDesc {
        return GlslBuiltinFnDesc{
            kind: GlslBuiltinFnKind.Unknown,
            math_fn: null,
            rel_fn: null,
            deriv_axis: null,
            deriv_ctrl: null,
            atomic_fn: null,
            subgroup_op: null,
            collective_op: null,
        };
    }

    pub static fn ofKind(k: GlslBuiltinFnKind) -> GlslBuiltinFnDesc {
        let d = GlslBuiltinFnDesc.unknown();
        d.kind = k;
        return d;
    }

    pub static fn ofMath(m: MathFunction) -> GlslBuiltinFnDesc {
        let d = GlslBuiltinFnDesc.unknown();
        d.kind = GlslBuiltinFnKind.Math;
        d.math_fn = m;
        return d;
    }

    pub static fn ofRelational(r: RelationalFunction) -> GlslBuiltinFnDesc {
        let d = GlslBuiltinFnDesc.unknown();
        d.kind = GlslBuiltinFnKind.Relational;
        d.rel_fn = r;
        return d;
    }

    pub static fn ofDeriv(ax: DerivativeAxis, ct: DerivativeControl) -> GlslBuiltinFnDesc {
        let d = GlslBuiltinFnDesc.unknown();
        d.kind = GlslBuiltinFnKind.Derivative;
        d.deriv_axis = ax;
        d.deriv_ctrl = ct;
        return d;
    }

    pub static fn ofAtomic(af: AtomicFunction) -> GlslBuiltinFnDesc {
        let d = GlslBuiltinFnDesc.unknown();
        d.kind = GlslBuiltinFnKind.AtomicOp;
        d.atomic_fn = af;
        return d;
    }

    pub static fn ofSubgroup(op: SubgroupOperation, col: CollectiveOperation) -> GlslBuiltinFnDesc {
        let d = GlslBuiltinFnDesc.unknown();
        d.kind = GlslBuiltinFnKind.SubgroupOp;
        d.subgroup_op = op;
        d.collective_op = col;
        return d;
    }
}

pub fn resolveGlslBuiltinFunction(name: []const u8) -> GlslBuiltinFnDesc {
    // Trigonometry & exponential
    if (glslEq(name, "radians")) return GlslBuiltinFnDesc.ofMath(MathFunction.Radians);
    if (glslEq(name, "degrees")) return GlslBuiltinFnDesc.ofMath(MathFunction.Degrees);
    if (glslEq(name, "sin")) return GlslBuiltinFnDesc.ofMath(MathFunction.Sin);
    if (glslEq(name, "cos")) return GlslBuiltinFnDesc.ofMath(MathFunction.Cos);
    if (glslEq(name, "tan")) return GlslBuiltinFnDesc.ofMath(MathFunction.Tan);
    if (glslEq(name, "asin")) return GlslBuiltinFnDesc.ofMath(MathFunction.Asin);
    if (glslEq(name, "acos")) return GlslBuiltinFnDesc.ofMath(MathFunction.Acos);
    if (glslEq(name, "atan")) return GlslBuiltinFnDesc.ofMath(MathFunction.Atan);
    if (glslEq(name, "sinh")) return GlslBuiltinFnDesc.ofMath(MathFunction.Sinh);
    if (glslEq(name, "cosh")) return GlslBuiltinFnDesc.ofMath(MathFunction.Cosh);
    if (glslEq(name, "tanh")) return GlslBuiltinFnDesc.ofMath(MathFunction.Tanh);
    if (glslEq(name, "asinh")) return GlslBuiltinFnDesc.ofMath(MathFunction.Asinh);
    if (glslEq(name, "acosh")) return GlslBuiltinFnDesc.ofMath(MathFunction.Acosh);
    if (glslEq(name, "atanh")) return GlslBuiltinFnDesc.ofMath(MathFunction.Atanh);
    if (glslEq(name, "pow")) return GlslBuiltinFnDesc.ofMath(MathFunction.Pow);
    if (glslEq(name, "exp")) return GlslBuiltinFnDesc.ofMath(MathFunction.Exp);
    if (glslEq(name, "log")) return GlslBuiltinFnDesc.ofMath(MathFunction.Log);
    if (glslEq(name, "exp2")) return GlslBuiltinFnDesc.ofMath(MathFunction.Exp2);
    if (glslEq(name, "log2")) return GlslBuiltinFnDesc.ofMath(MathFunction.Log2);
    if (glslEq(name, "sqrt")) return GlslBuiltinFnDesc.ofMath(MathFunction.Sqrt);
    if (glslEq(name, "inversesqrt")) return GlslBuiltinFnDesc.ofMath(MathFunction.InverseSqrt);

    // Common & geometric
    if (glslEq(name, "abs")) return GlslBuiltinFnDesc.ofMath(MathFunction.Abs);
    if (glslEq(name, "sign")) return GlslBuiltinFnDesc.ofMath(MathFunction.Sign);
    if (glslEq(name, "floor")) return GlslBuiltinFnDesc.ofMath(MathFunction.Floor);
    if (glslEq(name, "trunc")) return GlslBuiltinFnDesc.ofMath(MathFunction.Trunc);
    if (glslEq(name, "round") or glslEq(name, "roundEven")) return GlslBuiltinFnDesc.ofMath(MathFunction.Round);
    if (glslEq(name, "ceil")) return GlslBuiltinFnDesc.ofMath(MathFunction.Ceil);
    if (glslEq(name, "fract")) return GlslBuiltinFnDesc.ofMath(MathFunction.Fract);
    if (glslEq(name, "min")) return GlslBuiltinFnDesc.ofMath(MathFunction.Min);
    if (glslEq(name, "max")) return GlslBuiltinFnDesc.ofMath(MathFunction.Max);
    if (glslEq(name, "clamp")) return GlslBuiltinFnDesc.ofMath(MathFunction.Clamp);
    if (glslEq(name, "mix")) return GlslBuiltinFnDesc.ofMath(MathFunction.Mix);
    if (glslEq(name, "step")) return GlslBuiltinFnDesc.ofMath(MathFunction.Step);
    if (glslEq(name, "smoothstep")) return GlslBuiltinFnDesc.ofMath(MathFunction.SmoothStep);
    if (glslEq(name, "fma")) return GlslBuiltinFnDesc.ofMath(MathFunction.Fma);
    if (glslEq(name, "frexp")) return GlslBuiltinFnDesc.ofMath(MathFunction.Frexp);
    if (glslEq(name, "ldexp")) return GlslBuiltinFnDesc.ofMath(MathFunction.Ldexp);
    if (glslEq(name, "length")) return GlslBuiltinFnDesc.ofMath(MathFunction.Length);
    if (glslEq(name, "distance")) return GlslBuiltinFnDesc.ofMath(MathFunction.Distance);
    if (glslEq(name, "dot")) return GlslBuiltinFnDesc.ofMath(MathFunction.Dot);
    if (glslEq(name, "cross")) return GlslBuiltinFnDesc.ofMath(MathFunction.Cross);
    if (glslEq(name, "normalize")) return GlslBuiltinFnDesc.ofMath(MathFunction.Normalize);
    if (glslEq(name, "faceforward")) return GlslBuiltinFnDesc.ofMath(MathFunction.FaceForward);
    if (glslEq(name, "reflect")) return GlslBuiltinFnDesc.ofMath(MathFunction.Reflect);
    if (glslEq(name, "refract")) return GlslBuiltinFnDesc.ofMath(MathFunction.Refract);

    // Matrix, packing, and integer bit ops
    if (glslEq(name, "outerProduct")) return GlslBuiltinFnDesc.ofMath(MathFunction.Outer);
    if (glslEq(name, "transpose")) return GlslBuiltinFnDesc.ofMath(MathFunction.Transpose);
    if (glslEq(name, "determinant")) return GlslBuiltinFnDesc.ofMath(MathFunction.Determinant);
    if (glslEq(name, "inverse")) return GlslBuiltinFnDesc.ofMath(MathFunction.Inverse);
    if (glslEq(name, "packUnorm2x16")) return GlslBuiltinFnDesc.ofMath(MathFunction.Pack2x16unorm);
    if (glslEq(name, "packSnorm2x16")) return GlslBuiltinFnDesc.ofMath(MathFunction.Pack2x16snorm);
    if (glslEq(name, "packUnorm4x8")) return GlslBuiltinFnDesc.ofMath(MathFunction.Pack4x8unorm);
    if (glslEq(name, "packSnorm4x8")) return GlslBuiltinFnDesc.ofMath(MathFunction.Pack4x8snorm);
    if (glslEq(name, "packHalf2x16")) return GlslBuiltinFnDesc.ofMath(MathFunction.Pack2x16float);
    if (glslEq(name, "unpackUnorm2x16")) return GlslBuiltinFnDesc.ofMath(MathFunction.Unpack2x16unorm);
    if (glslEq(name, "unpackSnorm2x16")) return GlslBuiltinFnDesc.ofMath(MathFunction.Unpack2x16snorm);
    if (glslEq(name, "unpackUnorm4x8")) return GlslBuiltinFnDesc.ofMath(MathFunction.Unpack4x8unorm);
    if (glslEq(name, "unpackSnorm4x8")) return GlslBuiltinFnDesc.ofMath(MathFunction.Unpack4x8snorm);
    if (glslEq(name, "unpackHalf2x16")) return GlslBuiltinFnDesc.ofMath(MathFunction.Unpack2x16float);
    if (glslEq(name, "bitCount")) return GlslBuiltinFnDesc.ofMath(MathFunction.CountOneBits);
    if (glslEq(name, "bitfieldReverse")) return GlslBuiltinFnDesc.ofMath(MathFunction.ReverseBits);
    if (glslEq(name, "bitfieldExtract")) return GlslBuiltinFnDesc.ofMath(MathFunction.ExtractBits);
    if (glslEq(name, "bitfieldInsert")) return GlslBuiltinFnDesc.ofMath(MathFunction.InsertBits);
    if (glslEq(name, "findLSB")) return GlslBuiltinFnDesc.ofMath(MathFunction.FirstTrailingBit);
    if (glslEq(name, "findMSB")) return GlslBuiltinFnDesc.ofMath(MathFunction.FirstLeadingBit);

    // Relational & bitcasts
    if (glslEq(name, "all")) return GlslBuiltinFnDesc.ofRelational(RelationalFunction.All);
    if (glslEq(name, "any")) return GlslBuiltinFnDesc.ofRelational(RelationalFunction.Any);
    if (glslEq(name, "isnan")) return GlslBuiltinFnDesc.ofRelational(RelationalFunction.IsNan);
    if (glslEq(name, "isinf")) return GlslBuiltinFnDesc.ofRelational(RelationalFunction.IsInf);
    if (glslEq(name, "floatBitsToInt")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.BitcastFloatToInt);
    if (glslEq(name, "floatBitsToUint")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.BitcastFloatToUint);
    if (glslEq(name, "intBitsToFloat")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.BitcastIntToFloat);
    if (glslEq(name, "uintBitsToFloat")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.BitcastUintToFloat);

    // Derivatives
    if (glslEq(name, "dFdx")) return GlslBuiltinFnDesc.ofDeriv(DerivativeAxis.X, DerivativeControl.None);
    if (glslEq(name, "dFdxCoarse")) return GlslBuiltinFnDesc.ofDeriv(DerivativeAxis.X, DerivativeControl.Coarse);
    if (glslEq(name, "dFdxFine")) return GlslBuiltinFnDesc.ofDeriv(DerivativeAxis.X, DerivativeControl.Fine);
    if (glslEq(name, "dFdy")) return GlslBuiltinFnDesc.ofDeriv(DerivativeAxis.Y, DerivativeControl.None);
    if (glslEq(name, "dFdyCoarse")) return GlslBuiltinFnDesc.ofDeriv(DerivativeAxis.Y, DerivativeControl.Coarse);
    if (glslEq(name, "dFdyFine")) return GlslBuiltinFnDesc.ofDeriv(DerivativeAxis.Y, DerivativeControl.Fine);
    if (glslEq(name, "fwidth")) return GlslBuiltinFnDesc.ofDeriv(DerivativeAxis.Width, DerivativeControl.None);
    if (glslEq(name, "fwidthCoarse")) return GlslBuiltinFnDesc.ofDeriv(DerivativeAxis.Width, DerivativeControl.Coarse);
    if (glslEq(name, "fwidthFine")) return GlslBuiltinFnDesc.ofDeriv(DerivativeAxis.Width, DerivativeControl.Fine);

    // Texture & image operations
    if (glslEq(name, "texture")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.TextureSample);
    if (glslEq(name, "textureLod")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.TextureLod);
    if (glslEq(name, "textureGrad")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.TextureGrad);
    if (glslEq(name, "textureOffset")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.TextureOffset);
    if (glslEq(name, "textureGather")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.TextureGather);
    if (glslEq(name, "texelFetch")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.TexelFetch);
    if (glslEq(name, "textureSize")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.TextureSize);
    if (glslEq(name, "textureQueryLevels")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.TextureQueryLevels);
    if (glslEq(name, "textureSamples")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.TextureSamples);
    if (glslEq(name, "imageLoad")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.ImageLoad);
    if (glslEq(name, "imageStore")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.ImageStore);
    if (glslEq(name, "imageSize")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.ImageSize);

    // Atomics & barriers
    if (glslEq(name, "atomicAdd")) return GlslBuiltinFnDesc.ofAtomic(AtomicFunction.Add);
    if (glslEq(name, "atomicMin")) return GlslBuiltinFnDesc.ofAtomic(AtomicFunction.Min);
    if (glslEq(name, "atomicMax")) return GlslBuiltinFnDesc.ofAtomic(AtomicFunction.Max);
    if (glslEq(name, "atomicAnd")) return GlslBuiltinFnDesc.ofAtomic(AtomicFunction.And);
    if (glslEq(name, "atomicOr")) return GlslBuiltinFnDesc.ofAtomic(AtomicFunction.InclusiveOr);
    if (glslEq(name, "atomicXor")) return GlslBuiltinFnDesc.ofAtomic(AtomicFunction.ExclusiveOr);
    if (glslEq(name, "atomicExchange")) return GlslBuiltinFnDesc.ofAtomic(AtomicFunction.Exchange);
    if (glslEq(name, "atomicCompSwap")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.AtomicCompSwap);
    if (glslEq(name, "barrier")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.Barrier);
    if (glslEq(name, "memoryBarrier") or glslEq(name, "memoryBarrierBuffer") or glslEq(name, "memoryBarrierShared") or glslEq(name, "memoryBarrierImage") or glslEq(name, "groupMemoryBarrier")) {
        return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.MemoryBarrier);
    }

    // Subgroups
    if (glslEq(name, "subgroupBallot")) return GlslBuiltinFnDesc.ofKind(GlslBuiltinFnKind.SubgroupBallot);
    if (glslEq(name, "subgroupAll")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.All, CollectiveOperation.Reduce);
    if (glslEq(name, "subgroupAny")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.Any, CollectiveOperation.Reduce);
    if (glslEq(name, "subgroupAdd")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.Add, CollectiveOperation.Reduce);
    if (glslEq(name, "subgroupInclusiveAdd")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.Add, CollectiveOperation.InclusiveScan);
    if (glslEq(name, "subgroupExclusiveAdd")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.Add, CollectiveOperation.ExclusiveScan);
    if (glslEq(name, "subgroupMul")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.Mul, CollectiveOperation.Reduce);
    if (glslEq(name, "subgroupMin")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.Min, CollectiveOperation.Reduce);
    if (glslEq(name, "subgroupMax")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.Max, CollectiveOperation.Reduce);
    if (glslEq(name, "subgroupAnd")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.And, CollectiveOperation.Reduce);
    if (glslEq(name, "subgroupOr")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.Or, CollectiveOperation.Reduce);
    if (glslEq(name, "subgroupXor")) return GlslBuiltinFnDesc.ofSubgroup(SubgroupOperation.Xor, CollectiveOperation.Reduce);

    return GlslBuiltinFnDesc.unknown();
}

// ---------------------------------------------------------------------------
// GLSL Layout Qualifier & Storage Format Resolver
// ---------------------------------------------------------------------------

pub fn resolveGlslStorageFormat(qualifier: []const u8) -> StorageFormat? {
    if (glslEq(qualifier, "rgba32f")) return StorageFormat.Rgba32Float;
    if (glslEq(qualifier, "rgba16f")) return StorageFormat.Rgba16Float;
    if (glslEq(qualifier, "rg32f")) return StorageFormat.Rg32Float;
    if (glslEq(qualifier, "rg16f")) return StorageFormat.Rg16Float;
    if (glslEq(qualifier, "r11f_g11f_b10f")) return StorageFormat.Rg11b10Ufloat;
    if (glslEq(qualifier, "r32f")) return StorageFormat.R32Float;
    if (glslEq(qualifier, "r16f")) return StorageFormat.R16Float;
    if (glslEq(qualifier, "rgba16")) return StorageFormat.Rgba16Unorm;
    if (glslEq(qualifier, "rgb10_a2")) return StorageFormat.Rgb10a2Unorm;
    if (glslEq(qualifier, "rgba8")) return StorageFormat.Rgba8Unorm;
    if (glslEq(qualifier, "rg16")) return StorageFormat.Rg16Unorm;
    if (glslEq(qualifier, "rg8")) return StorageFormat.Rg8Unorm;
    if (glslEq(qualifier, "r16")) return StorageFormat.R16Unorm;
    if (glslEq(qualifier, "r8")) return StorageFormat.R8Unorm;
    if (glslEq(qualifier, "rgba16_snorm")) return StorageFormat.Rgba16Snorm;
    if (glslEq(qualifier, "rgba8_snorm")) return StorageFormat.Rgba8Snorm;
    if (glslEq(qualifier, "rg16_snorm")) return StorageFormat.Rg16Snorm;
    if (glslEq(qualifier, "rg8_snorm")) return StorageFormat.Rg8Snorm;
    if (glslEq(qualifier, "r16_snorm")) return StorageFormat.R16Snorm;
    if (glslEq(qualifier, "r8_snorm")) return StorageFormat.R8Snorm;
    if (glslEq(qualifier, "rgba32i")) return StorageFormat.Rgba32Sint;
    if (glslEq(qualifier, "rgba16i")) return StorageFormat.Rgba16Sint;
    if (glslEq(qualifier, "rgba8i")) return StorageFormat.Rgba8Sint;
    if (glslEq(qualifier, "rg32i")) return StorageFormat.Rg32Sint;
    if (glslEq(qualifier, "rg16i")) return StorageFormat.Rg16Sint;
    if (glslEq(qualifier, "rg8i")) return StorageFormat.Rg8Sint;
    if (glslEq(qualifier, "r32i")) return StorageFormat.R32Sint;
    if (glslEq(qualifier, "r16i")) return StorageFormat.R16Sint;
    if (glslEq(qualifier, "r8i")) return StorageFormat.R8Sint;
    if (glslEq(qualifier, "rgba32ui")) return StorageFormat.Rgba32Uint;
    if (glslEq(qualifier, "rgba16ui")) return StorageFormat.Rgba16Uint;
    if (glslEq(qualifier, "rgb10_a2ui")) return StorageFormat.Rgb10a2Uint;
    if (glslEq(qualifier, "rgba8ui")) return StorageFormat.Rgba8Uint;
    if (glslEq(qualifier, "rg32ui")) return StorageFormat.Rg32Uint;
    if (glslEq(qualifier, "rg16ui")) return StorageFormat.Rg16Uint;
    if (glslEq(qualifier, "rg8ui")) return StorageFormat.Rg8Uint;
    if (glslEq(qualifier, "r32ui")) return StorageFormat.R32Uint;
    if (glslEq(qualifier, "r16ui")) return StorageFormat.R16Uint;
    if (glslEq(qualifier, "r8ui")) return StorageFormat.R8Uint;
    return null;
}
