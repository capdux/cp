// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// Overload resolution engine: ScalarSet bitmask, TypeRule matching, Conclusion synthesis,
// conversion-rank scoring, and MathFunction overload rule tables.
// Ported from `src/proc/overloads/{mod,rule,list,regular,scalar_set,mathfunction,one_bits_iter}.rs`.

const std = @import("std");
import {
    Scalar,
    ScalarKind,
    VectorSize,
} from "./ir_types.cp";
import { MathFunction } from "./ir_expr.cp";

// ---------------------------------------------------------------------------
// ScalarSet Bitmask (`src/proc/overloads/scalar_set.rs`)
// ---------------------------------------------------------------------------

pub struct ScalarSetMask {
    pub bits: u16,

    pub const F64_BIT: u16 = 1 << 0;
    pub const F32_BIT: u16 = 1 << 1;
    pub const F16_BIT: u16 = 1 << 2;
    pub const U32_BIT: u16 = 1 << 3;
    pub const I32_BIT: u16 = 1 << 4;
    pub const U64_BIT: u16 = 1 << 5;
    pub const I64_BIT: u16 = 1 << 6;
    pub const BOOL_BIT: u16 = 1 << 7;
    pub const ABSTRACT_INT_BIT: u16 = 1 << 8;
    pub const ABSTRACT_FLOAT_BIT: u16 = 1 << 9;

    pub static fn empty() -> ScalarSetMask {
        return ScalarSetMask{ bits: 0 };
    }

    pub static fn allFloats() -> ScalarSetMask {
        return ScalarSetMask{ bits: ScalarSetMask.F64_BIT | ScalarSetMask.F32_BIT | ScalarSetMask.F16_BIT | ScalarSetMask.ABSTRACT_FLOAT_BIT };
    }

    pub static fn concreteFloats() -> ScalarSetMask {
        return ScalarSetMask{ bits: ScalarSetMask.F64_BIT | ScalarSetMask.F32_BIT | ScalarSetMask.F16_BIT };
    }

    pub static fn signedInts() -> ScalarSetMask {
        return ScalarSetMask{ bits: ScalarSetMask.I32_BIT | ScalarSetMask.I64_BIT | ScalarSetMask.ABSTRACT_INT_BIT };
    }

    pub static fn unsignedInts() -> ScalarSetMask {
        return ScalarSetMask{ bits: ScalarSetMask.U32_BIT | ScalarSetMask.U64_BIT };
    }

    pub static fn allInts() -> ScalarSetMask {
        return ScalarSetMask{ bits: ScalarSetMask.I32_BIT | ScalarSetMask.U32_BIT | ScalarSetMask.I64_BIT | ScalarSetMask.U64_BIT | ScalarSetMask.ABSTRACT_INT_BIT };
    }

    pub static fn concreteInts32() -> ScalarSetMask {
        return ScalarSetMask{ bits: ScalarSetMask.I32_BIT | ScalarSetMask.U32_BIT };
    }

    pub static fn allNumeric() -> ScalarSetMask {
        return ScalarSetMask{ bits: ScalarSetMask.allFloats().bits | ScalarSetMask.allInts().bits };
    }

    pub static fn allSigned() -> ScalarSetMask {
        return ScalarSetMask{ bits: ScalarSetMask.allFloats().bits | ScalarSetMask.signedInts().bits };
    }

    pub static fn fromScalar(s: Scalar) -> ScalarSetMask {
        return switch (s.kind) {
            .Float => if (s.width == 8) ScalarSetMask{ bits: ScalarSetMask.F64_BIT }
                else if (s.width == 4) ScalarSetMask{ bits: ScalarSetMask.F32_BIT }
                else if (s.width == 2) ScalarSetMask{ bits: ScalarSetMask.F16_BIT }
                else ScalarSetMask.empty(),
            .Sint => if (s.width == 4) ScalarSetMask{ bits: ScalarSetMask.I32_BIT }
                else if (s.width == 8) ScalarSetMask{ bits: ScalarSetMask.I64_BIT }
                else ScalarSetMask.empty(),
            .Uint => if (s.width == 4) ScalarSetMask{ bits: ScalarSetMask.U32_BIT }
                else if (s.width == 8) ScalarSetMask{ bits: ScalarSetMask.U64_BIT }
                else ScalarSetMask.empty(),
            .Bool => ScalarSetMask{ bits: ScalarSetMask.BOOL_BIT },
            .AbstractInt => ScalarSetMask{ bits: ScalarSetMask.ABSTRACT_INT_BIT },
            .AbstractFloat => ScalarSetMask{ bits: ScalarSetMask.ABSTRACT_FLOAT_BIT },
        };
    }

    pub fn contains(other: ScalarSetMask) -> bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn containsScalar(s: Scalar) -> bool {
        const m = ScalarSetMask.fromScalar(s);
        return m.bits != 0 and (_.bits & m.bits) != 0;
    }

    pub fn intersect(other: ScalarSetMask) -> ScalarSetMask {
        return ScalarSetMask{ bits: _.bits & other.bits };
    }

    pub fn unionWith(other: ScalarSetMask) -> ScalarSetMask {
        return ScalarSetMask{ bits: _.bits | other.bits };
    }

    pub fn isEmpty() -> bool {
        return _.bits == 0;
    }

    pub fn isSingleton() -> bool {
        return _.bits != 0 and (_.bits & (_.bits - 1)) == 0;
    }

    pub fn count() -> u32 {
        return @popCount(_.bits);
    }

    /// Return the highest-priority (most specific / concrete) scalar in this set.
    pub fn mostGeneralScalar() -> Scalar? {
        if ((_.bits & ScalarSetMask.ABSTRACT_INT_BIT) != 0) return Scalar{ kind: ScalarKind.AbstractInt, width: 8 };
        if ((_.bits & ScalarSetMask.ABSTRACT_FLOAT_BIT) != 0) return Scalar{ kind: ScalarKind.AbstractFloat, width: 8 };
        if ((_.bits & ScalarSetMask.F32_BIT) != 0) return Scalar{ kind: ScalarKind.Float, width: 4 };
        if ((_.bits & ScalarSetMask.F16_BIT) != 0) return Scalar{ kind: ScalarKind.Float, width: 2 };
        if ((_.bits & ScalarSetMask.F64_BIT) != 0) return Scalar{ kind: ScalarKind.Float, width: 8 };
        if ((_.bits & ScalarSetMask.I32_BIT) != 0) return Scalar{ kind: ScalarKind.Sint, width: 4 };
        if ((_.bits & ScalarSetMask.U32_BIT) != 0) return Scalar{ kind: ScalarKind.Uint, width: 4 };
        if ((_.bits & ScalarSetMask.I64_BIT) != 0) return Scalar{ kind: ScalarKind.Sint, width: 8 };
        if ((_.bits & ScalarSetMask.U64_BIT) != 0) return Scalar{ kind: ScalarKind.Uint, width: 8 };
        if ((_.bits & ScalarSetMask.BOOL_BIT) != 0) return Scalar{ kind: ScalarKind.Bool, width: 1 };
        return null;
    }

    /// Return all scalars that `from` can automatically convert to (WGSL feasible conversions).
    pub static fn conversionTargets(s: Scalar) -> ScalarSetMask {
        return switch (s.kind) {
            .AbstractInt => ScalarSetMask.allNumeric(),
            .AbstractFloat => ScalarSetMask.allFloats(),
            else => ScalarSetMask.fromScalar(s),
        };
    }
}

// ---------------------------------------------------------------------------
// DimensionSet Bitmask (`src/proc/overloads/regular.rs`)
// ---------------------------------------------------------------------------

pub struct DimensionSetMask {
    pub bits: u8,

    pub const SCALAR_BIT: u8 = 1 << 0;
    pub const VEC2_BIT: u8 = 1 << 1;
    pub const VEC3_BIT: u8 = 1 << 2;
    pub const VEC4_BIT: u8 = 1 << 3;
    pub const MAT2X2_BIT: u8 = 1 << 4;
    pub const MAT3X3_BIT: u8 = 1 << 5;
    pub const MAT4X4_BIT: u8 = 1 << 6;
    pub const MAT_ANY_BIT: u8 = 1 << 7;

    pub static fn scalarOnly() -> DimensionSetMask {
        return DimensionSetMask{ bits: DimensionSetMask.SCALAR_BIT };
    }

    pub static fn vectorsOnly() -> DimensionSetMask {
        return DimensionSetMask{ bits: DimensionSetMask.VEC2_BIT | DimensionSetMask.VEC3_BIT | DimensionSetMask.VEC4_BIT };
    }

    pub static fn scalarOrVector() -> DimensionSetMask {
        return DimensionSetMask{ bits: DimensionSetMask.SCALAR_BIT | DimensionSetMask.VEC2_BIT | DimensionSetMask.VEC3_BIT | DimensionSetMask.VEC4_BIT };
    }

    pub static fn vec3Only() -> DimensionSetMask {
        return DimensionSetMask{ bits: DimensionSetMask.VEC3_BIT };
    }

    pub static fn vec2Only() -> DimensionSetMask {
        return DimensionSetMask{ bits: DimensionSetMask.VEC2_BIT };
    }

    pub static fn vec4Only() -> DimensionSetMask {
        return DimensionSetMask{ bits: DimensionSetMask.VEC4_BIT };
    }

    pub static fn squareMatrices() -> DimensionSetMask {
        return DimensionSetMask{ bits: DimensionSetMask.MAT2X2_BIT | DimensionSetMask.MAT3X3_BIT | DimensionSetMask.MAT4X4_BIT };
    }

    pub static fn anyMatrix() -> DimensionSetMask {
        return DimensionSetMask{ bits: DimensionSetMask.MAT2X2_BIT | DimensionSetMask.MAT3X3_BIT | DimensionSetMask.MAT4X4_BIT | DimensionSetMask.MAT_ANY_BIT };
    }

    pub fn allowsDim(vec_size: u8, mat_cols: u8, mat_rows: u8) -> bool {
        if (mat_cols >= 2 and mat_rows >= 2) {
            if ((_.bits & DimensionSetMask.MAT_ANY_BIT) != 0) return true;
            if (mat_cols == 2 and mat_rows == 2) return (_.bits & DimensionSetMask.MAT2X2_BIT) != 0;
            if (mat_cols == 3 and mat_rows == 3) return (_.bits & DimensionSetMask.MAT3X3_BIT) != 0;
            if (mat_cols == 4 and mat_rows == 4) return (_.bits & DimensionSetMask.MAT4X4_BIT) != 0;
            return false;
        }
        return switch (vec_size) {
            1 => (_.bits & DimensionSetMask.SCALAR_BIT) != 0,
            2 => (_.bits & DimensionSetMask.VEC2_BIT) != 0,
            3 => (_.bits & DimensionSetMask.VEC3_BIT) != 0,
            4 => (_.bits & DimensionSetMask.VEC4_BIT) != 0,
            else => false,
        };
    }
}

// ---------------------------------------------------------------------------
// Overload Shape & Return Rule (`src/proc/overloads/rule.rs`)
// ---------------------------------------------------------------------------

pub enum OverloadReturnShape: u8 {
    SameAsArg0,
    ScalarOfArg0,
    U32Scalar,
    Vec2F32,
    Vec4F32,
    I32Scalar,
    TransposedMatrix,
    OuterMatrix,
    PredeclaredModf,
    PredeclaredFrexp,
}

pub struct OverloadArgType {
    pub scalar: Scalar,
    pub vec_size: u8,
    pub mat_cols: u8,
    pub mat_rows: u8,

    pub static fn scalarArg(s: Scalar) -> OverloadArgType {
        return OverloadArgType{ scalar: s, vec_size: 1, mat_cols: 0, mat_rows: 0 };
    }

    pub static fn vecArg(s: Scalar, sz: u8) -> OverloadArgType {
        return OverloadArgType{ scalar: s, vec_size: sz, mat_cols: 0, mat_rows: 0 };
    }

    pub static fn matArg(s: Scalar, cols: u8, rows: u8) -> OverloadArgType {
        return OverloadArgType{ scalar: s, vec_size: 0, mat_cols: cols, mat_rows: rows };
    }

    pub fn isScalar() -> bool {
        return _.mat_cols == 0 and _.vec_size == 1;
    }

    pub fn isVector() -> bool {
        return _.mat_cols == 0 and _.vec_size >= 2 and _.vec_size <= 4;
    }

    pub fn isMatrix() -> bool {
        return _.mat_cols >= 2 and _.mat_rows >= 2;
    }
}

pub struct OverloadRuleSpec {
    pub arg_count: u8,
    pub scalars: ScalarSetMask,
    pub dims: DimensionSetMask,
    pub return_shape: OverloadReturnShape,
    pub uniform_args: bool,
    pub last_arg_scalar_allowed: bool,
}

/// Return the canonical overload rule specification for a `MathFunction`.
pub fn getMathOverloadRule(fun: MathFunction) -> OverloadRuleSpec {
    return switch (fun) {
        .Abs => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allNumeric(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Min, .Max => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask.allNumeric(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Clamp => OverloadRuleSpec{
            arg_count: 3,
            scalars: ScalarSetMask.allNumeric(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Saturate, .Cos, .Cosh, .Sin, .Sinh, .Tan, .Tanh, .Acos, .Asin, .Atan, .Asinh, .Acosh, .Atanh, .Radians, .Degrees, .Ceil, .Floor, .Round, .Fract, .Trunc, .Exp, .Exp2, .Log, .Log2, .Sqrt, .InverseSqrt, .QuantizeToF16 => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Sign => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allSigned(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Atan2, .Pow, .Step => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Fma, .SmoothStep => OverloadRuleSpec{
            arg_count: 3,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Mix => OverloadRuleSpec{
            arg_count: 3,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: true,
        },
        .Length => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.ScalarOfArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Distance => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.ScalarOfArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Dot => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask.allNumeric(),
            dims: DimensionSetMask.vectorsOnly(),
            return_shape: OverloadReturnShape.ScalarOfArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Cross => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.vec3Only(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Normalize => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.vectorsOnly(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Reflect => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.vectorsOnly(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .FaceForward => OverloadRuleSpec{
            arg_count: 3,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.vectorsOnly(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Refract => OverloadRuleSpec{
            arg_count: 3,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.vectorsOnly(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: false,
            last_arg_scalar_allowed: true,
        },
        .Transpose => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.anyMatrix(),
            return_shape: OverloadReturnShape.TransposedMatrix,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Determinant => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.squareMatrices(),
            return_shape: OverloadReturnShape.ScalarOfArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Inverse => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.squareMatrices(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Outer => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.vectorsOnly(),
            return_shape: OverloadReturnShape.OuterMatrix,
            uniform_args: false,
            last_arg_scalar_allowed: false,
        },
        .Modf => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.PredeclaredModf,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Frexp => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.PredeclaredFrexp,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Ldexp => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask.allFloats(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: false,
            last_arg_scalar_allowed: false,
        },
        .CountTrailingZeros, .CountLeadingZeros, .CountOneBits, .ReverseBits, .FirstTrailingBit, .FirstLeadingBit => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.concreteInts32(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .ExtractBits => OverloadRuleSpec{
            arg_count: 3,
            scalars: ScalarSetMask.concreteInts32(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: false,
            last_arg_scalar_allowed: false,
        },
        .InsertBits => OverloadRuleSpec{
            arg_count: 4,
            scalars: ScalarSetMask.concreteInts32(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: false,
            last_arg_scalar_allowed: false,
        },
        .Pack4x8snorm, .Pack4x8unorm => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask{ bits: ScalarSetMask.F32_BIT | ScalarSetMask.ABSTRACT_FLOAT_BIT },
            dims: DimensionSetMask.vec4Only(),
            return_shape: OverloadReturnShape.U32Scalar,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Pack2x16snorm, .Pack2x16unorm, .Pack2x16float => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask{ bits: ScalarSetMask.F32_BIT | ScalarSetMask.ABSTRACT_FLOAT_BIT },
            dims: DimensionSetMask.vec2Only(),
            return_shape: OverloadReturnShape.U32Scalar,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Unpack4x8snorm, .Unpack4x8unorm => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask{ bits: ScalarSetMask.U32_BIT | ScalarSetMask.ABSTRACT_INT_BIT },
            dims: DimensionSetMask.scalarOnly(),
            return_shape: OverloadReturnShape.Vec4F32,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Unpack2x16snorm, .Unpack2x16unorm, .Unpack2x16float => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask{ bits: ScalarSetMask.U32_BIT | ScalarSetMask.ABSTRACT_INT_BIT },
            dims: DimensionSetMask.scalarOnly(),
            return_shape: OverloadReturnShape.Vec2F32,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Dot4I8Packed => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask{ bits: ScalarSetMask.U32_BIT | ScalarSetMask.ABSTRACT_INT_BIT },
            dims: DimensionSetMask.scalarOnly(),
            return_shape: OverloadReturnShape.I32Scalar,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        .Dot4U8Packed => OverloadRuleSpec{
            arg_count: 2,
            scalars: ScalarSetMask{ bits: ScalarSetMask.U32_BIT | ScalarSetMask.ABSTRACT_INT_BIT },
            dims: DimensionSetMask.scalarOnly(),
            return_shape: OverloadReturnShape.U32Scalar,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
        else => OverloadRuleSpec{
            arg_count: 1,
            scalars: ScalarSetMask.allNumeric(),
            dims: DimensionSetMask.scalarOrVector(),
            return_shape: OverloadReturnShape.SameAsArg0,
            uniform_args: true,
            last_arg_scalar_allowed: false,
        },
    };
}

// ---------------------------------------------------------------------------
// Overload Resolution & Conversion Rank Scoring
// ---------------------------------------------------------------------------

pub struct OverloadResolutionResult {
    pub matched: bool,
    pub resolved_scalar: Scalar,
    pub return_type: OverloadArgType,
    pub conversion_rank: u32,
    pub error_msg: string,

    pub static fn fail(msg: string) -> OverloadResolutionResult {
        return OverloadResolutionResult{
            matched: false,
            resolved_scalar: Scalar{ kind: ScalarKind.Float, width: 4 },
            return_type: OverloadArgType.scalarArg(Scalar{ kind: ScalarKind.Float, width: 4 }),
            conversion_rank: 0xFFFF_FFFF,
            error_msg: msg,
        };
    }
}

/// Compute WGSL conversion rank penalty from `actual` to `target` scalar.
/// Returns `null` if conversion is infeasible.
pub fn scalarConversionPenalty(actual: Scalar, target: Scalar) -> u32? {
    if (actual.kind == target.kind and actual.width == target.width) return 0;
    if (actual.kind == ScalarKind.AbstractInt) {
        return switch (target.kind) {
            .AbstractInt => 0,
            .Sint => if (target.width == 4) 1 else 2,
            .Uint => if (target.width == 4) 2 else 3,
            .AbstractFloat => 4,
            .Float => if (target.width == 4) 5 else 6,
            .Bool => null,
        };
    }
    if (actual.kind == ScalarKind.AbstractFloat) {
        return switch (target.kind) {
            .AbstractFloat => 0,
            .Float => if (target.width == 4) 1 else 2,
            else => null,
        };
    }
    return null;
}

/// Resolve a `MathFunction` call against concrete/abstract argument types,
/// returning the best-ranked scalar unification and synthesized return type.
pub fn resolveMathOverload(fun: MathFunction, args: []const OverloadArgType) -> OverloadResolutionResult {
    const rule = getMathOverloadRule(fun);
    if (args.len != @as(usize, rule.arg_count)) {
        return OverloadResolutionResult.fail("argument count mismatch");
    }
    const arg0 = args[0];
    if (!rule.dims.allowsDim(arg0.vec_size, arg0.mat_cols, arg0.mat_rows)) {
        return OverloadResolutionResult.fail("unsupported argument dimension");
    }

    // Intersect feasible target scalars across uniform arguments
    let candidate_mask = rule.scalars.intersect(ScalarSetMask.conversionTargets(arg0.scalar));
    if (rule.uniform_args) {
        let i: usize = 1;
        while (i < args.len) {
            const a = args[i];
            const is_last = (i + 1 == args.len);
            if (!(is_last and rule.last_arg_scalar_allowed and a.isScalar())) {
                if (a.vec_size != arg0.vec_size or a.mat_cols != arg0.mat_cols or a.mat_rows != arg0.mat_rows) {
                    return OverloadResolutionResult.fail("argument shape mismatch");
                }
            }
            candidate_mask = candidate_mask.intersect(ScalarSetMask.conversionTargets(a.scalar));
            i += 1;
        }
    }

    if (candidate_mask.isEmpty()) {
        return OverloadResolutionResult.fail("no feasible scalar overload");
    }
    const chosen_scalar = candidate_mask.mostGeneralScalar() orelse {
        return OverloadResolutionResult.fail("no scalar in candidate mask");
    };

    let total_rank: u32 = 0;
    if (rule.uniform_args) {
        for (a of args) {
            const pen = scalarConversionPenalty(a.scalar, chosen_scalar) orelse {
                return OverloadResolutionResult.fail("infeasible scalar conversion");
            };
            total_rank += pen;
        }
    } else {
        const pen0 = scalarConversionPenalty(arg0.scalar, chosen_scalar) orelse {
            return OverloadResolutionResult.fail("infeasible arg0 conversion");
        };
        total_rank += pen0;
    }

    const ret_ty: OverloadArgType = switch (rule.return_shape) {
        .SameAsArg0, .PredeclaredModf, .PredeclaredFrexp => OverloadArgType{
            scalar: chosen_scalar,
            vec_size: arg0.vec_size,
            mat_cols: arg0.mat_cols,
            mat_rows: arg0.mat_rows,
        },
        .ScalarOfArg0 => OverloadArgType.scalarArg(chosen_scalar),
        .U32Scalar => OverloadArgType.scalarArg(Scalar{ kind: ScalarKind.Uint, width: 4 }),
        .I32Scalar => OverloadArgType.scalarArg(Scalar{ kind: ScalarKind.Sint, width: 4 }),
        .Vec2F32 => OverloadArgType.vecArg(Scalar{ kind: ScalarKind.Float, width: 4 }, 2),
        .Vec4F32 => OverloadArgType.vecArg(Scalar{ kind: ScalarKind.Float, width: 4 }, 4),
        .TransposedMatrix => OverloadArgType.matArg(chosen_scalar, arg0.mat_rows, arg0.mat_cols),
        .OuterMatrix => if (args.len >= 2)
            OverloadArgType.matArg(chosen_scalar, args[1].vec_size, arg0.vec_size)
        else
            OverloadArgType.matArg(chosen_scalar, arg0.vec_size, arg0.vec_size),
    };

    return OverloadResolutionResult{
        matched: true,
        resolved_scalar: chosen_scalar,
        return_type: ret_ty,
        conversion_rank: total_rank,
        error_msg: "",
    };
}
