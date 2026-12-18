// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// WGSL AST-to-IR lowering: builtin function dispatch, type constructors, scalar conversions,
// texture/atomic/subgroup builtin resolution, and address-space/access-mode lowering.
// Ported from `src/front/wgsl/lower/{mod,construction,conversion}.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import {
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    ImageDimension,
    StorageFormat,
    BuiltIn,
    Interpolation,
    Sampling,
} from "./ir_types.cp";
import {
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SwizzleComponent,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import { ShaderStage, Barrier } from "./ir_stmt.cp";

// ---------------------------------------------------------------------------
// WGSL Builtin Function Name -> IR Op Dispatch (`src/front/wgsl/lower/mod.rs`)
// ---------------------------------------------------------------------------

pub enum WgslBuiltinKind: u8 {
    Unknown,
    Math,
    Relational,
    Derivative,
    TextureSample,
    TextureSampleBias,
    TextureSampleCompare,
    TextureSampleCompareLevel,
    TextureSampleGrad,
    TextureSampleLevel,
    TextureSampleBaseClampToEdge,
    TextureGather,
    TextureGatherCompare,
    TextureLoad,
    TextureStore,
    TextureDimensions,
    TextureNumLayers,
    TextureNumLevels,
    TextureNumSamples,
    AtomicLoad,
    AtomicStore,
    AtomicAdd,
    AtomicSub,
    AtomicMax,
    AtomicMin,
    AtomicAnd,
    AtomicOr,
    AtomicXor,
    AtomicExchange,
    AtomicCompareExchangeWeak,
    WorkgroupBarrier,
    StorageBarrier,
    TextureBarrier,
    WorkgroupUniformLoad,
    ArrayLength,
    Select,
    SubgroupBallot,
    SubgroupElect,
    SubgroupBroadcast,
    SubgroupBroadcastFirst,
    SubgroupShuffle,
    SubgroupShuffleXor,
    SubgroupShuffleUp,
    SubgroupShuffleDown,
    SubgroupAdd,
    SubgroupInclusiveAdd,
    SubgroupExclusiveAdd,
    SubgroupMul,
    SubgroupInclusiveMul,
    SubgroupExclusiveMul,
    SubgroupAnd,
    SubgroupOr,
    SubgroupXor,
    SubgroupMin,
    SubgroupMax,
    SubgroupAll,
    SubgroupAny,
    RayQueryInitialize,
    RayQueryProceed,
    RayQueryGenerateIntersection,
    RayQueryConfirmIntersection,
    RayQueryTerminate,
    RayQueryGetCommittedIntersection,
    RayQueryGetCandidateIntersection,
}

pub struct WgslBuiltinResolution {
    pub kind: WgslBuiltinKind,
    pub math_fn: MathFunction?,
    pub rel_fn: RelationalFunction?,
    pub deriv_axis: DerivativeAxis?,
    pub deriv_ctrl: DerivativeControl?,
    pub atomic_fn: AtomicFunction?,
    pub subgroup_op: SubgroupOperation?,
    pub collective_op: CollectiveOperation?,

    pub static fn unknown() -> WgslBuiltinResolution {
        return WgslBuiltinResolution{
            kind: WgslBuiltinKind.Unknown,
            math_fn: null,
            rel_fn: null,
            deriv_axis: null,
            deriv_ctrl: null,
            atomic_fn: null,
            subgroup_op: null,
            collective_op: null,
        };
    }

    pub static fn ofKind(k: WgslBuiltinKind) -> WgslBuiltinResolution {
        let r = WgslBuiltinResolution.unknown();
        r.kind = k;
        return r;
    }

    pub static fn ofMath(m: MathFunction) -> WgslBuiltinResolution {
        let r = WgslBuiltinResolution.unknown();
        r.kind = WgslBuiltinKind.Math;
        r.math_fn = m;
        return r;
    }

    pub static fn ofRelational(rel: RelationalFunction) -> WgslBuiltinResolution {
        let r = WgslBuiltinResolution.unknown();
        r.kind = WgslBuiltinKind.Relational;
        r.rel_fn = rel;
        return r;
    }

    pub static fn ofDerivative(axis: DerivativeAxis, ctrl: DerivativeControl) -> WgslBuiltinResolution {
        let r = WgslBuiltinResolution.unknown();
        r.kind = WgslBuiltinKind.Derivative;
        r.deriv_axis = axis;
        r.deriv_ctrl = ctrl;
        return r;
    }

    pub static fn ofAtomic(k: WgslBuiltinKind, af: AtomicFunction) -> WgslBuiltinResolution {
        let r = WgslBuiltinResolution.unknown();
        r.kind = k;
        r.atomic_fn = af;
        return r;
    }

    pub static fn ofSubgroup(k: WgslBuiltinKind, op: SubgroupOperation, col: CollectiveOperation) -> WgslBuiltinResolution {
        let r = WgslBuiltinResolution.unknown();
        r.kind = k;
        r.subgroup_op = op;
        r.collective_op = col;
        return r;
    }
}

fn eqStr(a: []const u8, b: []const u8) -> bool {
    return std.mem.eql(u8, a, b);
}

/// Resolve a WGSL built-in function identifier to its structured IR lowering descriptor.
pub fn resolveWgslBuiltinCall(name: []const u8) -> WgslBuiltinResolution {
    // Math builtins (alphabetical)
    if (eqStr(name, "abs")) return WgslBuiltinResolution.ofMath(MathFunction.Abs);
    if (eqStr(name, "acos")) return WgslBuiltinResolution.ofMath(MathFunction.Acos);
    if (eqStr(name, "acosh")) return WgslBuiltinResolution.ofMath(MathFunction.Acosh);
    if (eqStr(name, "asin")) return WgslBuiltinResolution.ofMath(MathFunction.Asin);
    if (eqStr(name, "asinh")) return WgslBuiltinResolution.ofMath(MathFunction.Asinh);
    if (eqStr(name, "atan")) return WgslBuiltinResolution.ofMath(MathFunction.Atan);
    if (eqStr(name, "atan2")) return WgslBuiltinResolution.ofMath(MathFunction.Atan2);
    if (eqStr(name, "atanh")) return WgslBuiltinResolution.ofMath(MathFunction.Atanh);
    if (eqStr(name, "ceil")) return WgslBuiltinResolution.ofMath(MathFunction.Ceil);
    if (eqStr(name, "clamp")) return WgslBuiltinResolution.ofMath(MathFunction.Clamp);
    if (eqStr(name, "cos")) return WgslBuiltinResolution.ofMath(MathFunction.Cos);
    if (eqStr(name, "cosh")) return WgslBuiltinResolution.ofMath(MathFunction.Cosh);
    if (eqStr(name, "countLeadingZeros")) return WgslBuiltinResolution.ofMath(MathFunction.CountLeadingZeros);
    if (eqStr(name, "countOneBits")) return WgslBuiltinResolution.ofMath(MathFunction.CountOneBits);
    if (eqStr(name, "countTrailingZeros")) return WgslBuiltinResolution.ofMath(MathFunction.CountTrailingZeros);
    if (eqStr(name, "cross")) return WgslBuiltinResolution.ofMath(MathFunction.Cross);
    if (eqStr(name, "degrees")) return WgslBuiltinResolution.ofMath(MathFunction.Degrees);
    if (eqStr(name, "determinant")) return WgslBuiltinResolution.ofMath(MathFunction.Determinant);
    if (eqStr(name, "distance")) return WgslBuiltinResolution.ofMath(MathFunction.Distance);
    if (eqStr(name, "dot")) return WgslBuiltinResolution.ofMath(MathFunction.Dot);
    if (eqStr(name, "dot4I8Packed")) return WgslBuiltinResolution.ofMath(MathFunction.Dot4I8Packed);
    if (eqStr(name, "dot4U8Packed")) return WgslBuiltinResolution.ofMath(MathFunction.Dot4U8Packed);
    if (eqStr(name, "exp")) return WgslBuiltinResolution.ofMath(MathFunction.Exp);
    if (eqStr(name, "exp2")) return WgslBuiltinResolution.ofMath(MathFunction.Exp2);
    if (eqStr(name, "extractBits")) return WgslBuiltinResolution.ofMath(MathFunction.ExtractBits);
    if (eqStr(name, "faceForward")) return WgslBuiltinResolution.ofMath(MathFunction.FaceForward);
    if (eqStr(name, "firstLeadingBit")) return WgslBuiltinResolution.ofMath(MathFunction.FirstLeadingBit);
    if (eqStr(name, "firstTrailingBit")) return WgslBuiltinResolution.ofMath(MathFunction.FirstTrailingBit);
    if (eqStr(name, "floor")) return WgslBuiltinResolution.ofMath(MathFunction.Floor);
    if (eqStr(name, "fma")) return WgslBuiltinResolution.ofMath(MathFunction.Fma);
    if (eqStr(name, "fract")) return WgslBuiltinResolution.ofMath(MathFunction.Fract);
    if (eqStr(name, "frexp")) return WgslBuiltinResolution.ofMath(MathFunction.Frexp);
    if (eqStr(name, "insertBits")) return WgslBuiltinResolution.ofMath(MathFunction.InsertBits);
    if (eqStr(name, "inverseSqrt")) return WgslBuiltinResolution.ofMath(MathFunction.InverseSqrt);
    if (eqStr(name, "ldexp")) return WgslBuiltinResolution.ofMath(MathFunction.Ldexp);
    if (eqStr(name, "length")) return WgslBuiltinResolution.ofMath(MathFunction.Length);
    if (eqStr(name, "log")) return WgslBuiltinResolution.ofMath(MathFunction.Log);
    if (eqStr(name, "log2")) return WgslBuiltinResolution.ofMath(MathFunction.Log2);
    if (eqStr(name, "max")) return WgslBuiltinResolution.ofMath(MathFunction.Max);
    if (eqStr(name, "min")) return WgslBuiltinResolution.ofMath(MathFunction.Min);
    if (eqStr(name, "mix")) return WgslBuiltinResolution.ofMath(MathFunction.Mix);
    if (eqStr(name, "modf")) return WgslBuiltinResolution.ofMath(MathFunction.Modf);
    if (eqStr(name, "normalize")) return WgslBuiltinResolution.ofMath(MathFunction.Normalize);
    if (eqStr(name, "pack2x16float")) return WgslBuiltinResolution.ofMath(MathFunction.Pack2x16float);
    if (eqStr(name, "pack2x16snorm")) return WgslBuiltinResolution.ofMath(MathFunction.Pack2x16snorm);
    if (eqStr(name, "pack2x16unorm")) return WgslBuiltinResolution.ofMath(MathFunction.Pack2x16unorm);
    if (eqStr(name, "pack4x8snorm")) return WgslBuiltinResolution.ofMath(MathFunction.Pack4x8snorm);
    if (eqStr(name, "pack4x8unorm")) return WgslBuiltinResolution.ofMath(MathFunction.Pack4x8unorm);
    if (eqStr(name, "pow")) return WgslBuiltinResolution.ofMath(MathFunction.Pow);
    if (eqStr(name, "quantizeToF16")) return WgslBuiltinResolution.ofMath(MathFunction.QuantizeToF16);
    if (eqStr(name, "radians")) return WgslBuiltinResolution.ofMath(MathFunction.Radians);
    if (eqStr(name, "reflect")) return WgslBuiltinResolution.ofMath(MathFunction.Reflect);
    if (eqStr(name, "refract")) return WgslBuiltinResolution.ofMath(MathFunction.Refract);
    if (eqStr(name, "reverseBits")) return WgslBuiltinResolution.ofMath(MathFunction.ReverseBits);
    if (eqStr(name, "round")) return WgslBuiltinResolution.ofMath(MathFunction.Round);
    if (eqStr(name, "saturate")) return WgslBuiltinResolution.ofMath(MathFunction.Saturate);
    if (eqStr(name, "sign")) return WgslBuiltinResolution.ofMath(MathFunction.Sign);
    if (eqStr(name, "sin")) return WgslBuiltinResolution.ofMath(MathFunction.Sin);
    if (eqStr(name, "sinh")) return WgslBuiltinResolution.ofMath(MathFunction.Sinh);
    if (eqStr(name, "smoothstep")) return WgslBuiltinResolution.ofMath(MathFunction.SmoothStep);
    if (eqStr(name, "sqrt")) return WgslBuiltinResolution.ofMath(MathFunction.Sqrt);
    if (eqStr(name, "step")) return WgslBuiltinResolution.ofMath(MathFunction.Step);
    if (eqStr(name, "tan")) return WgslBuiltinResolution.ofMath(MathFunction.Tan);
    if (eqStr(name, "tanh")) return WgslBuiltinResolution.ofMath(MathFunction.Tanh);
    if (eqStr(name, "transpose")) return WgslBuiltinResolution.ofMath(MathFunction.Transpose);
    if (eqStr(name, "trunc")) return WgslBuiltinResolution.ofMath(MathFunction.Trunc);
    if (eqStr(name, "unpack2x16float")) return WgslBuiltinResolution.ofMath(MathFunction.Unpack2x16float);
    if (eqStr(name, "unpack2x16snorm")) return WgslBuiltinResolution.ofMath(MathFunction.Unpack2x16snorm);
    if (eqStr(name, "unpack2x16unorm")) return WgslBuiltinResolution.ofMath(MathFunction.Unpack2x16unorm);
    if (eqStr(name, "unpack4x8snorm")) return WgslBuiltinResolution.ofMath(MathFunction.Unpack4x8snorm);
    if (eqStr(name, "unpack4x8unorm")) return WgslBuiltinResolution.ofMath(MathFunction.Unpack4x8unorm);

    // Relational builtins
    if (eqStr(name, "all")) return WgslBuiltinResolution.ofRelational(RelationalFunction.All);
    if (eqStr(name, "any")) return WgslBuiltinResolution.ofRelational(RelationalFunction.Any);
    if (eqStr(name, "select")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.Select);

    // Derivative builtins
    if (eqStr(name, "dpdx")) return WgslBuiltinResolution.ofDerivative(DerivativeAxis.X, DerivativeControl.None);
    if (eqStr(name, "dpdxCoarse")) return WgslBuiltinResolution.ofDerivative(DerivativeAxis.X, DerivativeControl.Coarse);
    if (eqStr(name, "dpdxFine")) return WgslBuiltinResolution.ofDerivative(DerivativeAxis.X, DerivativeControl.Fine);
    if (eqStr(name, "dpdy")) return WgslBuiltinResolution.ofDerivative(DerivativeAxis.Y, DerivativeControl.None);
    if (eqStr(name, "dpdyCoarse")) return WgslBuiltinResolution.ofDerivative(DerivativeAxis.Y, DerivativeControl.Coarse);
    if (eqStr(name, "dpdyFine")) return WgslBuiltinResolution.ofDerivative(DerivativeAxis.Y, DerivativeControl.Fine);
    if (eqStr(name, "fwidth")) return WgslBuiltinResolution.ofDerivative(DerivativeAxis.Width, DerivativeControl.None);
    if (eqStr(name, "fwidthCoarse")) return WgslBuiltinResolution.ofDerivative(DerivativeAxis.Width, DerivativeControl.Coarse);
    if (eqStr(name, "fwidthFine")) return WgslBuiltinResolution.ofDerivative(DerivativeAxis.Width, DerivativeControl.Fine);

    // Texture builtins
    if (eqStr(name, "textureSample")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureSample);
    if (eqStr(name, "textureSampleBias")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureSampleBias);
    if (eqStr(name, "textureSampleCompare")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureSampleCompare);
    if (eqStr(name, "textureSampleCompareLevel")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureSampleCompareLevel);
    if (eqStr(name, "textureSampleGrad")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureSampleGrad);
    if (eqStr(name, "textureSampleLevel")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureSampleLevel);
    if (eqStr(name, "textureSampleBaseClampToEdge")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureSampleBaseClampToEdge);
    if (eqStr(name, "textureGather")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureGather);
    if (eqStr(name, "textureGatherCompare")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureGatherCompare);
    if (eqStr(name, "textureLoad")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureLoad);
    if (eqStr(name, "textureStore")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureStore);
    if (eqStr(name, "textureDimensions")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureDimensions);
    if (eqStr(name, "textureNumLayers")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureNumLayers);
    if (eqStr(name, "textureNumLevels")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureNumLevels);
    if (eqStr(name, "textureNumSamples")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureNumSamples);

    // Atomic builtins
    if (eqStr(name, "atomicLoad")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.AtomicLoad);
    if (eqStr(name, "atomicStore")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.AtomicStore);
    if (eqStr(name, "atomicAdd")) return WgslBuiltinResolution.ofAtomic(WgslBuiltinKind.AtomicAdd, AtomicFunction.Add);
    if (eqStr(name, "atomicSub")) return WgslBuiltinResolution.ofAtomic(WgslBuiltinKind.AtomicSub, AtomicFunction.Subtract);
    if (eqStr(name, "atomicMax")) return WgslBuiltinResolution.ofAtomic(WgslBuiltinKind.AtomicMax, AtomicFunction.Max);
    if (eqStr(name, "atomicMin")) return WgslBuiltinResolution.ofAtomic(WgslBuiltinKind.AtomicMin, AtomicFunction.Min);
    if (eqStr(name, "atomicAnd")) return WgslBuiltinResolution.ofAtomic(WgslBuiltinKind.AtomicAnd, AtomicFunction.And);
    if (eqStr(name, "atomicOr")) return WgslBuiltinResolution.ofAtomic(WgslBuiltinKind.AtomicOr, AtomicFunction.InclusiveOr);
    if (eqStr(name, "atomicXor")) return WgslBuiltinResolution.ofAtomic(WgslBuiltinKind.AtomicXor, AtomicFunction.ExclusiveOr);
    if (eqStr(name, "atomicExchange")) return WgslBuiltinResolution.ofAtomic(WgslBuiltinKind.AtomicExchange, AtomicFunction{ .Exchange = .{ .compare = null } });
    if (eqStr(name, "atomicCompareExchangeWeak")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.AtomicCompareExchangeWeak);

    // Synchronization & arrayLength
    if (eqStr(name, "workgroupBarrier")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.WorkgroupBarrier);
    if (eqStr(name, "storageBarrier")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.StorageBarrier);
    if (eqStr(name, "textureBarrier")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.TextureBarrier);
    if (eqStr(name, "workgroupUniformLoad")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.WorkgroupUniformLoad);
    if (eqStr(name, "arrayLength")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.ArrayLength);

    // Subgroup builtins
    if (eqStr(name, "subgroupBallot")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.SubgroupBallot);
    if (eqStr(name, "subgroupElect")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.SubgroupElect);
    if (eqStr(name, "subgroupBroadcast")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.SubgroupBroadcast);
    if (eqStr(name, "subgroupBroadcastFirst")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.SubgroupBroadcastFirst);
    if (eqStr(name, "subgroupShuffle")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.SubgroupShuffle);
    if (eqStr(name, "subgroupShuffleXor")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.SubgroupShuffleXor);
    if (eqStr(name, "subgroupShuffleUp")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.SubgroupShuffleUp);
    if (eqStr(name, "subgroupShuffleDown")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.SubgroupShuffleDown);
    if (eqStr(name, "subgroupAdd")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupAdd, SubgroupOperation.Add, CollectiveOperation.Reduce);
    if (eqStr(name, "subgroupInclusiveAdd")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupInclusiveAdd, SubgroupOperation.Add, CollectiveOperation.InclusiveScan);
    if (eqStr(name, "subgroupExclusiveAdd")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupExclusiveAdd, SubgroupOperation.Add, CollectiveOperation.ExclusiveScan);
    if (eqStr(name, "subgroupMul")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupMul, SubgroupOperation.Mul, CollectiveOperation.Reduce);
    if (eqStr(name, "subgroupInclusiveMul")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupInclusiveMul, SubgroupOperation.Mul, CollectiveOperation.InclusiveScan);
    if (eqStr(name, "subgroupExclusiveMul")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupExclusiveMul, SubgroupOperation.Mul, CollectiveOperation.ExclusiveScan);
    if (eqStr(name, "subgroupAnd")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupAnd, SubgroupOperation.And, CollectiveOperation.Reduce);
    if (eqStr(name, "subgroupOr")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupOr, SubgroupOperation.Or, CollectiveOperation.Reduce);
    if (eqStr(name, "subgroupXor")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupXor, SubgroupOperation.Xor, CollectiveOperation.Reduce);
    if (eqStr(name, "subgroupMin")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupMin, SubgroupOperation.Min, CollectiveOperation.Reduce);
    if (eqStr(name, "subgroupMax")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupMax, SubgroupOperation.Max, CollectiveOperation.Reduce);
    if (eqStr(name, "subgroupAll")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupAll, SubgroupOperation.All, CollectiveOperation.Reduce);
    if (eqStr(name, "subgroupAny")) return WgslBuiltinResolution.ofSubgroup(WgslBuiltinKind.SubgroupAny, SubgroupOperation.Any, CollectiveOperation.Reduce);

    // Ray query builtins
    if (eqStr(name, "rayQueryInitialize")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.RayQueryInitialize);
    if (eqStr(name, "rayQueryProceed")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.RayQueryProceed);
    if (eqStr(name, "rayQueryGenerateIntersection")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.RayQueryGenerateIntersection);
    if (eqStr(name, "rayQueryConfirmIntersection")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.RayQueryConfirmIntersection);
    if (eqStr(name, "rayQueryTerminate")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.RayQueryTerminate);
    if (eqStr(name, "rayQueryGetCommittedIntersection")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.RayQueryGetCommittedIntersection);
    if (eqStr(name, "rayQueryGetCandidateIntersection")) return WgslBuiltinResolution.ofKind(WgslBuiltinKind.RayQueryGetCandidateIntersection);

    return WgslBuiltinResolution.unknown();
}

// ---------------------------------------------------------------------------
// WGSL Automatic Scalar Conversion (`src/front/wgsl/lower/conversion.rs`)
// ---------------------------------------------------------------------------

pub enum ConversionFeasibility: u8 {
    Identical,
    Feasible,
    Infeasible,
}

/// Determine whether `from` can be automatically converted (concretized) to `to`
/// per WGSL Section 14.6 Feasible Automatic Conversions.
pub fn wgslScalarConversionRank(src_scalar: Scalar, dst_scalar: Scalar) -> ConversionFeasibility {
    if (src_scalar.kind == dst_scalar.kind and src_scalar.width == dst_scalar.width) {
        return ConversionFeasibility.Identical;
    }
    if (src_scalar.kind == ScalarKind.AbstractInt) {
        return switch (dst_scalar.kind) {
            .AbstractInt, .AbstractFloat, .Sint, .Uint, .Float => ConversionFeasibility.Feasible,
            .Bool => ConversionFeasibility.Infeasible,
        };
    }
    if (src_scalar.kind == ScalarKind.AbstractFloat) {
        return switch (dst_scalar.kind) {
            .AbstractFloat, .Float => ConversionFeasibility.Feasible,
            .Sint, .Uint, .AbstractInt, .Bool => ConversionFeasibility.Infeasible,
        };
    }
    return ConversionFeasibility.Infeasible;
}

/// Compute the consensus (least upper bound) scalar type of two WGSL operands,
/// or `null` if no automatic conversion reconciles them.
pub fn wgslConsensusScalar(a: Scalar, b: Scalar) -> Scalar? {
    if (a.kind == b.kind and a.width == b.width) return a;
    if (wgslScalarConversionRank(a, b) != ConversionFeasibility.Infeasible) return b;
    if (wgslScalarConversionRank(b, a) != ConversionFeasibility.Infeasible) return a;
    return null;
}

/// Concretize an abstract scalar to its default concrete WGSL scalar (`i32` / `f32`).
pub fn wgslConcretizeScalar(s: Scalar) -> Scalar {
    return switch (s.kind) {
        .AbstractInt => Scalar{ kind: ScalarKind.Sint, width: 4 },
        .AbstractFloat => Scalar{ kind: ScalarKind.Float, width: 4 },
        else => s,
    };
}

// ---------------------------------------------------------------------------
// WGSL Predeclared Type Alias & Constructor Resolver (`construction.rs`)
// ---------------------------------------------------------------------------

pub enum WgslConstructorKind: u8 {
    NotConstructor,
    Scalar,
    Vector,
    Matrix,
    Array,
}

pub struct WgslConstructorDesc {
    pub kind: WgslConstructorKind,
    pub scalar: Scalar?,
    pub vec_size: u8,
    pub mat_cols: u8,
    pub mat_rows: u8,

    pub static fn none() -> WgslConstructorDesc {
        return WgslConstructorDesc{
            kind: WgslConstructorKind.NotConstructor,
            scalar: null,
            vec_size: 0,
            mat_cols: 0,
            mat_rows: 0,
        };
    }
}

/// Resolve a WGSL predeclared scalar, vector, or matrix constructor / alias name
/// (e.g., `f32`, `vec3f`, `vec4u`, `mat4x4f`, `mat3x2h`, `vec2`, `mat3x3`).
pub fn resolveWgslPredeclaredConstructor(name: []const u8) -> WgslConstructorDesc {
    // Scalar constructors
    if (eqStr(name, "bool")) return WgslConstructorDesc{ kind: WgslConstructorKind.Scalar, scalar: Scalar{ kind: ScalarKind.Bool, width: 1 }, vec_size: 1, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "i32")) return WgslConstructorDesc{ kind: WgslConstructorKind.Scalar, scalar: Scalar{ kind: ScalarKind.Sint, width: 4 }, vec_size: 1, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "u32")) return WgslConstructorDesc{ kind: WgslConstructorKind.Scalar, scalar: Scalar{ kind: ScalarKind.Uint, width: 4 }, vec_size: 1, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "f32")) return WgslConstructorDesc{ kind: WgslConstructorKind.Scalar, scalar: Scalar{ kind: ScalarKind.Float, width: 4 }, vec_size: 1, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "f16")) return WgslConstructorDesc{ kind: WgslConstructorKind.Scalar, scalar: Scalar{ kind: ScalarKind.Float, width: 2 }, vec_size: 1, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "f64")) return WgslConstructorDesc{ kind: WgslConstructorKind.Scalar, scalar: Scalar{ kind: ScalarKind.Float, width: 8 }, vec_size: 1, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "i64")) return WgslConstructorDesc{ kind: WgslConstructorKind.Scalar, scalar: Scalar{ kind: ScalarKind.Sint, width: 8 }, vec_size: 1, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "u64")) return WgslConstructorDesc{ kind: WgslConstructorKind.Scalar, scalar: Scalar{ kind: ScalarKind.Uint, width: 8 }, vec_size: 1, mat_cols: 0, mat_rows: 0 };

    // Generic & alias vector constructors
    if (eqStr(name, "vec2")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: null, vec_size: 2, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec3")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: null, vec_size: 3, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec4")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: null, vec_size: 4, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec2f")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Float, width: 4 }, vec_size: 2, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec3f")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Float, width: 4 }, vec_size: 3, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec4f")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Float, width: 4 }, vec_size: 4, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec2h")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Float, width: 2 }, vec_size: 2, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec3h")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Float, width: 2 }, vec_size: 3, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec4h")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Float, width: 2 }, vec_size: 4, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec2i")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Sint, width: 4 }, vec_size: 2, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec3i")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Sint, width: 4 }, vec_size: 3, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec4i")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Sint, width: 4 }, vec_size: 4, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec2u")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Uint, width: 4 }, vec_size: 2, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec3u")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Uint, width: 4 }, vec_size: 3, mat_cols: 0, mat_rows: 0 };
    if (eqStr(name, "vec4u")) return WgslConstructorDesc{ kind: WgslConstructorKind.Vector, scalar: Scalar{ kind: ScalarKind.Uint, width: 4 }, vec_size: 4, mat_cols: 0, mat_rows: 0 };

    // Matrix constructors (matCxR, matCxRf, matCxRh)
    if (name.len >= 6 and std.mem.startsWith(u8, name, "mat") and name[4] == 'x') {
        const c_ch = name[3];
        const r_ch = name[5];
        if (c_ch >= '2' and c_ch <= '4' and r_ch >= '2' and r_ch <= '4') {
            const cols: u8 = c_ch - '0';
            const rows: u8 = r_ch - '0';
            if (name.len == 6) {
                return WgslConstructorDesc{ kind: WgslConstructorKind.Matrix, scalar: null, vec_size: 0, mat_cols: cols, mat_rows: rows };
            }
            if (name.len == 7 and name[6] == 'f') {
                return WgslConstructorDesc{ kind: WgslConstructorKind.Matrix, scalar: Scalar{ kind: ScalarKind.Float, width: 4 }, vec_size: 0, mat_cols: cols, mat_rows: rows };
            }
            if (name.len == 7 and name[6] == 'h') {
                return WgslConstructorDesc{ kind: WgslConstructorKind.Matrix, scalar: Scalar{ kind: ScalarKind.Float, width: 2 }, vec_size: 0, mat_cols: cols, mat_rows: rows };
            }
        }
    }

    if (eqStr(name, "array")) {
        return WgslConstructorDesc{ kind: WgslConstructorKind.Array, scalar: null, vec_size: 0, mat_cols: 0, mat_rows: 0 };
    }

    return WgslConstructorDesc.none();
}

// ---------------------------------------------------------------------------
// WGSL Swizzle Parser & Address-Space / Access-Mode Resolver
// ---------------------------------------------------------------------------

pub struct ParsedWgslSwizzle {
    pub size: VectorSize,
    pub pattern: [4]SwizzleComponent,
    pub count: u8,
}

/// Parse a WGSL vector swizzle suffix (`xy`, `rgba`, `zzxw`, etc.).
/// Returns `null` if invalid or mixes `xyzw` with `rgba`.
pub fn parseWgslSwizzle(field: []const u8) -> ParsedWgslSwizzle? {
    if (field.len < 2 or field.len > 4) return null;
    let use_xyzw = false;
    let use_rgba = false;
    let pat: [4]SwizzleComponent = [ SwizzleComponent.X, SwizzleComponent.X, SwizzleComponent.X, SwizzleComponent.X ];

    let i: usize = 0;
    while (i < field.len) {
        const c = field[i];
        if (c == 'x') { use_xyzw = true; pat[i] = SwizzleComponent.X; }
        else if (c == 'y') { use_xyzw = true; pat[i] = SwizzleComponent.Y; }
        else if (c == 'z') { use_xyzw = true; pat[i] = SwizzleComponent.Z; }
        else if (c == 'w') { use_xyzw = true; pat[i] = SwizzleComponent.W; }
        else if (c == 'r') { use_rgba = true; pat[i] = SwizzleComponent.X; }
        else if (c == 'g') { use_rgba = true; pat[i] = SwizzleComponent.Y; }
        else if (c == 'b') { use_rgba = true; pat[i] = SwizzleComponent.Z; }
        else if (c == 'a') { use_rgba = true; pat[i] = SwizzleComponent.W; }
        else return null;
        i += 1;
    }
    if (use_xyzw and use_rgba) return null;

    const sz: VectorSize = if (field.len == 2) VectorSize.Bi else if (field.len == 3) VectorSize.Tri else VectorSize.Quad;
    return ParsedWgslSwizzle{
        size: sz,
        pattern: pat,
        count: @intCast(field.len),
    };
}

/// Resolve a WGSL address space + optional access mode into a Naga `AddressSpace`.
pub fn resolveWgslAddressSpace(space_name: []const u8, access_name: ([]const u8)?) -> AddressSpace? {
    if (eqStr(space_name, "function")) return AddressSpace.Function;
    if (eqStr(space_name, "private")) return AddressSpace.Private;
    if (eqStr(space_name, "workgroup")) return AddressSpace.WorkGroup;
    if (eqStr(space_name, "uniform")) return AddressSpace.Uniform;
    if (eqStr(space_name, "immediate") or eqStr(space_name, "push_constant")) return AddressSpace.Immediate;
    if (eqStr(space_name, "storage")) {
        if (acc := access_name) {
            if (eqStr(acc, "read")) return AddressSpace{ .Storage = .{ .access = StorageAccess.LOAD } };
            if (eqStr(acc, "read_write")) return AddressSpace{ .Storage = .{ .access = StorageAccess.LOAD.unionWith(StorageAccess.STORE) } };
            if (eqStr(acc, "write")) return AddressSpace{ .Storage = .{ .access = StorageAccess.STORE } };
            return null;
        }
        return AddressSpace{ .Storage = .{ .access = StorageAccess.LOAD } };
    }
    return null;
}

/// Resolve a WGSL `@builtin(...)` identifier into a Naga `BuiltIn`.
pub fn resolveWgslBuiltInName(name: []const u8) -> BuiltIn? {
    if (eqStr(name, "position")) return BuiltIn{ .Position = .{ .invariant = false } };
    if (eqStr(name, "vertex_index")) return BuiltIn.VertexIndex;
    if (eqStr(name, "instance_index")) return BuiltIn.InstanceIndex;
    if (eqStr(name, "front_facing")) return BuiltIn.FrontFacing;
    if (eqStr(name, "frag_depth")) return BuiltIn.FragDepth;
    if (eqStr(name, "sample_index")) return BuiltIn.SampleIndex;
    if (eqStr(name, "sample_mask")) return BuiltIn.SampleMask;
    if (eqStr(name, "local_invocation_id")) return BuiltIn.LocalInvocationId;
    if (eqStr(name, "local_invocation_index")) return BuiltIn.LocalInvocationIndex;
    if (eqStr(name, "global_invocation_id")) return BuiltIn.GlobalInvocationId;
    if (eqStr(name, "workgroup_id")) return BuiltIn.WorkGroupId;
    if (eqStr(name, "num_workgroups")) return BuiltIn.NumWorkGroups;
    if (eqStr(name, "primitive_index")) return BuiltIn.PrimitiveIndex;
    if (eqStr(name, "view_index")) return BuiltIn.ViewIndex;
    if (eqStr(name, "subgroup_invocation_id")) return BuiltIn.SubgroupInvocationId;
    if (eqStr(name, "subgroup_size")) return BuiltIn.SubgroupSize;
    if (eqStr(name, "subgroup_id")) return BuiltIn.SubgroupId;
    if (eqStr(name, "num_subgroups")) return BuiltIn.NumSubgroups;
    if (eqStr(name, "clip_distances")) return BuiltIn.ClipDistances;
    return null;
}

/// Resolve a WGSL `@interpolate(type, sampling)` pair.
pub fn resolveWgslInterpolation(interp_name: []const u8) -> Interpolation? {
    if (eqStr(interp_name, "perspective")) return Interpolation.Perspective;
    if (eqStr(interp_name, "linear")) return Interpolation.Linear;
    if (eqStr(interp_name, "flat")) return Interpolation.Flat;
    return null;
}

pub fn resolveWgslSampling(sampling_name: []const u8) -> Sampling? {
    if (eqStr(sampling_name, "center")) return Sampling.Center;
    if (eqStr(sampling_name, "centroid")) return Sampling.Centroid;
    if (eqStr(sampling_name, "sample")) return Sampling.Sample;
    if (eqStr(sampling_name, "first")) return Sampling.First;
    if (eqStr(sampling_name, "either")) return Sampling.Either;
    return null;
}
