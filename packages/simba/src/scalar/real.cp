// packages/simba/src/scalar/real.cp — RealField constants, scalar operations, and RealF32/RealF64 wrappers.
// Ported from Rust `simba` 0.10.2 (`src/scalar/real.rs`, `src/scalar/complex.rs` real impls).

const std = @import("std");

// ============================================================================
// Mathematical Constants (f32)
// ============================================================================

pub const PI_F32: f32 = 3.14159265358979323846;
pub const TWO_PI_F32: f32 = 6.28318530717958647692;
pub const TAU_F32: f32 = 6.28318530717958647692;
pub const FRAC_PI_2_F32: f32 = 1.57079632679489661923;
pub const FRAC_PI_3_F32: f32 = 1.04719755119659774615;
pub const FRAC_PI_4_F32: f32 = 0.78539816339744830962;
pub const FRAC_PI_6_F32: f32 = 0.52359877559829887308;
pub const FRAC_PI_8_F32: f32 = 0.39269908169872415481;
pub const FRAC_1_PI_F32: f32 = 0.31830988618379067154;
pub const FRAC_2_PI_F32: f32 = 0.63661977236758134308;
pub const FRAC_2_SQRT_PI_F32: f32 = 1.12837916709551257390;
pub const E_F32: f32 = 2.71828182845904523536;
pub const LOG2_E_F32: f32 = 1.44269504088896340736;
pub const LOG10_E_F32: f32 = 0.43429448190325182765;
pub const LN_2_F32: f32 = 0.69314718055994530942;
pub const LN_10_F32: f32 = 2.30258509299404568402;
pub const SQRT_2_F32: f32 = 1.41421356237309504880;
pub const FRAC_1_SQRT_2_F32: f32 = 0.70710678118654752440;
pub const DEFAULT_EPSILON_F32: f32 = 1.1920929e-7;

// ============================================================================
// Mathematical Constants (f64)
// ============================================================================

pub const PI_F64: f64 = 3.14159265358979323846264338327950288;
pub const TWO_PI_F64: f64 = 6.28318530717958647692528676655900577;
pub const TAU_F64: f64 = 6.28318530717958647692528676655900577;
pub const FRAC_PI_2_F64: f64 = 1.57079632679489661923132169163975144;
pub const FRAC_PI_3_F64: f64 = 1.04719755119659774615421446109316763;
pub const FRAC_PI_4_F64: f64 = 0.78539816339744830961566084581987572;
pub const FRAC_PI_6_F64: f64 = 0.52359877559829887307710723054658381;
pub const FRAC_PI_8_F64: f64 = 0.39269908169872415480783042290993786;
pub const FRAC_1_PI_F64: f64 = 0.31830988618379067153776752674502872;
pub const FRAC_2_PI_F64: f64 = 0.63661977236758134307553505349005745;
pub const FRAC_2_SQRT_PI_F64: f64 = 1.12837916709551257389615890312154517;
pub const E_F64: f64 = 2.71828182845904523536028747135266250;
pub const LOG2_E_F64: f64 = 1.44269504088896340735992468100189214;
pub const LOG10_E_F64: f64 = 0.43429448190325182765112891891660508;
pub const LN_2_F64: f64 = 0.69314718055994530941723212145817657;
pub const LN_10_F64: f64 = 2.30258509299404568401799145468436421;
pub const SQRT_2_F64: f64 = 1.41421356237309504880168872420969808;
pub const FRAC_1_SQRT_2_F64: f64 = 0.70710678118654752440084436210484904;
pub const DEFAULT_EPSILON_F64: f64 = 2.220446049250313e-16;

// ============================================================================
// SinCos / SinhCosh Pair Types
// ============================================================================

pub struct SinCosF32 {
    pub sin: f32,
    pub cos: f32,
}

pub struct SinCosF64 {
    pub sin: f64,
    pub cos: f64,
}

pub struct SinhCoshF32 {
    pub sinh: f32,
    pub cosh: f32,
}

pub struct SinhCoshF64 {
    pub sinh: f64,
    pub cosh: f64,
}

// ============================================================================
// Scalar f32 RealField Operations
// ============================================================================

pub fn realFloorF32(x: f32): f32 {
    return @floor(x);
}

pub fn realCeilF32(x: f32): f32 {
    return @ceil(x);
}

pub fn realRoundF32(x: f32): f32 {
    return @round(x);
}

pub fn realTruncF32(x: f32): f32 {
    return @trunc(x);
}

pub fn realFractF32(x: f32): f32 {
    return x - @trunc(x);
}

pub fn realAbsF32(x: f32): f32 {
    return @abs(x);
}

pub fn realSignumF32(x: f32): f32 {
    if (std.math.isNan(x)) {
        return x;
    }
    if (std.math.signbit(x)) {
        return -1.0;
    }
    return 1.0;
}

pub fn realIsSignPositiveF32(x: f32): bool {
    return !std.math.signbit(x);
}

pub fn realIsSignNegativeF32(x: f32): bool {
    return std.math.signbit(x);
}

pub fn realCopysignF32(x: f32, sign: f32): f32 {
    return std.math.copysign(x, sign);
}

pub fn realMulAddF32(x: f32, a: f32, b: f32): f32 {
    return @mulAdd(f32, x, a, b);
}

pub fn realRecipF32(x: f32): f32 {
    return 1.0 / x;
}

pub fn realPowiF32(x: f32, n: i32): f32 {
    if (n == 0) {
        return 1.0;
    }
    let exp: i64 = n as i64;
    let base: f32 = x;
    if (exp < 0) {
        base = 1.0 / base;
        exp = -exp;
    }
    let acc: f32 = 1.0;
    let cur: f32 = base;
    let e: u64 = exp as u64;
    while (e > 0) {
        if ((e & 1) != 0) {
            acc = acc * cur;
        }
        cur = cur * cur;
        e = e >> 1;
    }
    return acc;
}

pub fn realPowfF32(x: f32, n: f32): f32 {
    return std.math.pow(f32, x, n);
}

pub fn realSqrtF32(x: f32): f32 {
    return @sqrt(x);
}

pub fn realTrySqrtF32(x: f32): f32? {
    if (x >= 0.0) {
        return @sqrt(x);
    }
    return null;
}

pub fn realCbrtF32(x: f32): f32 {
    return std.math.cbrt(x);
}

pub fn realExpF32(x: f32): f32 {
    return @exp(x);
}

pub fn realExp2F32(x: f32): f32 {
    return @exp2(x);
}

pub fn realExpM1F32(x: f32): f32 {
    return std.math.expm1(x);
}

pub fn realLnF32(x: f32): f32 {
    return @log(x);
}

pub fn realLn1pF32(x: f32): f32 {
    return std.math.log1p(x);
}

pub fn realLogF32(x: f32, base: f32): f32 {
    return std.math.log(f32, base, x);
}

pub fn realLog2F32(x: f32): f32 {
    return @log2(x);
}

pub fn realLog10F32(x: f32): f32 {
    return @log10(x);
}

pub fn realSinF32(x: f32): f32 {
    return std.math.sin(x);
}

pub fn realCosF32(x: f32): f32 {
    return std.math.cos(x);
}

pub fn realTanF32(x: f32): f32 {
    return std.math.tan(x);
}

pub fn realAsinF32(x: f32): f32 {
    return std.math.asin(x);
}

pub fn realAcosF32(x: f32): f32 {
    return std.math.acos(x);
}

pub fn realAtanF32(x: f32): f32 {
    return std.math.atan(x);
}

pub fn realAtan2F32(y: f32, x: f32): f32 {
    return std.math.atan2(y, x);
}

pub fn realSinCosF32(x: f32): SinCosF32 {
    return SinCosF32 {
        sin: std.math.sin(x),
        cos: std.math.cos(x),
    };
}

pub fn realSinhF32(x: f32): f32 {
    return std.math.sinh(x);
}

pub fn realCoshF32(x: f32): f32 {
    return std.math.cosh(x);
}

pub fn realSinhCoshF32(x: f32): SinhCoshF32 {
    return SinhCoshF32 {
        sinh: std.math.sinh(x),
        cosh: std.math.cosh(x),
    };
}

pub fn realTanhF32(x: f32): f32 {
    return std.math.tanh(x);
}

pub fn realAsinhF32(x: f32): f32 {
    return std.math.asinh(x);
}

pub fn realAcoshF32(x: f32): f32 {
    return std.math.acosh(x);
}

pub fn realAtanhF32(x: f32): f32 {
    return std.math.atanh(x);
}

pub fn realSincF32(x: f32): f32 {
    if (x == 0.0) {
        return 1.0;
    }
    return std.math.sin(x) / x;
}

pub fn realSinhcF32(x: f32): f32 {
    if (x == 0.0) {
        return 1.0;
    }
    return std.math.sinh(x) / x;
}

pub fn realCoscF32(x: f32): f32 {
    if (x == 0.0) {
        return 1.0;
    }
    return std.math.cos(x) / x;
}

pub fn realCoshcF32(x: f32): f32 {
    if (x == 0.0) {
        return 1.0;
    }
    return std.math.cosh(x) / x;
}

pub fn realHypotF32(x: f32, y: f32): f32 {
    return std.math.hypot(x, y);
}

pub fn realMinF32(a: f32, b: f32): f32 {
    if (std.math.isNan(a)) {
        return b;
    }
    if (std.math.isNan(b)) {
        return a;
    }
    if (a < b) {
        return a;
    }
    return b;
}

pub fn realMaxF32(a: f32, b: f32): f32 {
    if (std.math.isNan(a)) {
        return b;
    }
    if (std.math.isNan(b)) {
        return a;
    }
    if (a > b) {
        return a;
    }
    return b;
}

pub fn realClampF32(x: f32, minVal: f32, maxVal: f32): f32 {
    if (x < minVal) {
        return minVal;
    }
    if (x > maxVal) {
        return maxVal;
    }
    return x;
}

pub fn realMinValueF32(): f32 {
    return -std.math.floatMax(f32);
}

pub fn realMaxValueF32(): f32 {
    return std.math.floatMax(f32);
}

pub fn realIsFiniteF32(x: f32): bool {
    return std.math.isFinite(x);
}

pub fn realApproxEqF32(a: f32, b: f32, eps: f32): bool {
    return @abs(a - b) <= eps;
}

pub fn realRelativeEqF32(a: f32, b: f32, eps: f32, maxRel: f32): bool {
    const diff: f32 = @abs(a - b);
    if (diff <= eps) {
        return true;
    }
    const largest: f32 = realMaxF32(@abs(a), @abs(b));
    return diff <= largest * maxRel;
}

pub fn realUlpsEqF32(a: f32, b: f32, eps: f32, maxUlps: u32): bool {
    if (@abs(a - b) <= eps) {
        return true;
    }
    if (std.math.signbit(a) != std.math.signbit(b)) {
        return false;
    }
    const ia: u32 = @bitCast(a);
    const ib: u32 = @bitCast(b);
    const diff: u32 = if (ia >= ib) (ia - ib) else (ib - ia);
    return diff <= maxUlps;
}

// ============================================================================
// Scalar f64 RealField Operations
// ============================================================================

pub fn realFloorF64(x: f64): f64 {
    return @floor(x);
}

pub fn realCeilF64(x: f64): f64 {
    return @ceil(x);
}

pub fn realRoundF64(x: f64): f64 {
    return @round(x);
}

pub fn realTruncF64(x: f64): f64 {
    return @trunc(x);
}

pub fn realFractF64(x: f64): f64 {
    return x - @trunc(x);
}

pub fn realAbsF64(x: f64): f64 {
    return @abs(x);
}

pub fn realSignumF64(x: f64): f64 {
    if (std.math.isNan(x)) {
        return x;
    }
    if (std.math.signbit(x)) {
        return -1.0;
    }
    return 1.0;
}

pub fn realIsSignPositiveF64(x: f64): bool {
    return !std.math.signbit(x);
}

pub fn realIsSignNegativeF64(x: f64): bool {
    return std.math.signbit(x);
}

pub fn realCopysignF64(x: f64, sign: f64): f64 {
    return std.math.copysign(x, sign);
}

pub fn realMulAddF64(x: f64, a: f64, b: f64): f64 {
    return @mulAdd(f64, x, a, b);
}

pub fn realRecipF64(x: f64): f64 {
    return 1.0 / x;
}

pub fn realPowiF64(x: f64, n: i32): f64 {
    if (n == 0) {
        return 1.0;
    }
    let exp: i64 = n as i64;
    let base: f64 = x;
    if (exp < 0) {
        base = 1.0 / base;
        exp = -exp;
    }
    let acc: f64 = 1.0;
    let cur: f64 = base;
    let e: u64 = exp as u64;
    while (e > 0) {
        if ((e & 1) != 0) {
            acc = acc * cur;
        }
        cur = cur * cur;
        e = e >> 1;
    }
    return acc;
}

pub fn realPowfF64(x: f64, n: f64): f64 {
    return std.math.pow(f64, x, n);
}

pub fn realSqrtF64(x: f64): f64 {
    return @sqrt(x);
}

pub fn realTrySqrtF64(x: f64): f64? {
    if (x >= 0.0) {
        return @sqrt(x);
    }
    return null;
}

pub fn realCbrtF64(x: f64): f64 {
    return std.math.cbrt(x);
}

pub fn realExpF64(x: f64): f64 {
    return @exp(x);
}

pub fn realExp2F64(x: f64): f64 {
    return @exp2(x);
}

pub fn realExpM1F64(x: f64): f64 {
    return std.math.expm1(x);
}

pub fn realLnF64(x: f64): f64 {
    return @log(x);
}

pub fn realLn1pF64(x: f64): f64 {
    return std.math.log1p(x);
}

pub fn realLogF64(x: f64, base: f64): f64 {
    return std.math.log(f64, base, x);
}

pub fn realLog2F64(x: f64): f64 {
    return @log2(x);
}

pub fn realLog10F64(x: f64): f64 {
    return @log10(x);
}

pub fn realSinF64(x: f64): f64 {
    return std.math.sin(x);
}

pub fn realCosF64(x: f64): f64 {
    return std.math.cos(x);
}

pub fn realTanF64(x: f64): f64 {
    return std.math.tan(x);
}

pub fn realAsinF64(x: f64): f64 {
    return std.math.asin(x);
}

pub fn realAcosF64(x: f64): f64 {
    return std.math.acos(x);
}

pub fn realAtanF64(x: f64): f64 {
    return std.math.atan(x);
}

pub fn realAtan2F64(y: f64, x: f64): f64 {
    return std.math.atan2(y, x);
}

pub fn realSinCosF64(x: f64): SinCosF64 {
    return SinCosF64 {
        sin: std.math.sin(x),
        cos: std.math.cos(x),
    };
}

pub fn realSinhF64(x: f64): f64 {
    return std.math.sinh(x);
}

pub fn realCoshF64(x: f64): f64 {
    return std.math.cosh(x);
}

pub fn realSinhCoshF64(x: f64): SinhCoshF64 {
    return SinhCoshF64 {
        sinh: std.math.sinh(x),
        cosh: std.math.cosh(x),
    };
}

pub fn realTanhF64(x: f64): f64 {
    return std.math.tanh(x);
}

pub fn realAsinhF64(x: f64): f64 {
    return std.math.asinh(x);
}

pub fn realAcoshF64(x: f64): f64 {
    return std.math.acosh(x);
}

pub fn realAtanhF64(x: f64): f64 {
    return std.math.atanh(x);
}

pub fn realSincF64(x: f64): f64 {
    if (x == 0.0) {
        return 1.0;
    }
    return std.math.sin(x) / x;
}

pub fn realSinhcF64(x: f64): f64 {
    if (x == 0.0) {
        return 1.0;
    }
    return std.math.sinh(x) / x;
}

pub fn realCoscF64(x: f64): f64 {
    if (x == 0.0) {
        return 1.0;
    }
    return std.math.cos(x) / x;
}

pub fn realCoshcF64(x: f64): f64 {
    if (x == 0.0) {
        return 1.0;
    }
    return std.math.cosh(x) / x;
}

pub fn realHypotF64(x: f64, y: f64): f64 {
    return std.math.hypot(x, y);
}

pub fn realMinF64(a: f64, b: f64): f64 {
    if (std.math.isNan(a)) {
        return b;
    }
    if (std.math.isNan(b)) {
        return a;
    }
    if (a < b) {
        return a;
    }
    return b;
}

pub fn realMaxF64(a: f64, b: f64): f64 {
    if (std.math.isNan(a)) {
        return b;
    }
    if (std.math.isNan(b)) {
        return a;
    }
    if (a > b) {
        return a;
    }
    return b;
}

pub fn realClampF64(x: f64, minVal: f64, maxVal: f64): f64 {
    if (x < minVal) {
        return minVal;
    }
    if (x > maxVal) {
        return maxVal;
    }
    return x;
}

pub fn realMinValueF64(): f64 {
    return -std.math.floatMax(f64);
}

pub fn realMaxValueF64(): f64 {
    return std.math.floatMax(f64);
}

pub fn realIsFiniteF64(x: f64): bool {
    return std.math.isFinite(x);
}

pub fn realApproxEqF64(a: f64, b: f64, eps: f64): bool {
    return @abs(a - b) <= eps;
}

pub fn realRelativeEqF64(a: f64, b: f64, eps: f64, maxRel: f64): bool {
    const diff: f64 = @abs(a - b);
    if (diff <= eps) {
        return true;
    }
    const largest: f64 = realMaxF64(@abs(a), @abs(b));
    return diff <= largest * maxRel;
}

pub fn realUlpsEqF64(a: f64, b: f64, eps: f64, maxUlps: u64): bool {
    if (@abs(a - b) <= eps) {
        return true;
    }
    if (std.math.signbit(a) != std.math.signbit(b)) {
        return false;
    }
    const ia: u64 = @bitCast(a);
    const ib: u64 = @bitCast(b);
    const diff: u64 = if (ia >= ib) (ia - ib) else (ib - ia);
    return diff <= maxUlps;
}

// ============================================================================
// RealF32 & RealF64 Struct Wrappers Implementing RealField
// ============================================================================

pub struct RealF32 {
    pub value: f32,

    pub static fn new(v: f32): RealF32 { return RealF32 { value: v }; }
    pub static fn zero(): RealF32 { return RealF32 { value: 0.0 }; }
    pub static fn one(): RealF32 { return RealF32 { value: 1.0 }; }
    pub static fn pi(): RealF32 { return RealF32 { value: PI_F32 }; }
    pub static fn twoPi(): RealF32 { return RealF32 { value: TWO_PI_F32 }; }
    pub static fn tau(): RealF32 { return RealF32 { value: TAU_F32 }; }
    pub static fn fracPi2(): RealF32 { return RealF32 { value: FRAC_PI_2_F32 }; }
    pub static fn fracPi3(): RealF32 { return RealF32 { value: FRAC_PI_3_F32 }; }
    pub static fn fracPi4(): RealF32 { return RealF32 { value: FRAC_PI_4_F32 }; }
    pub static fn fracPi6(): RealF32 { return RealF32 { value: FRAC_PI_6_F32 }; }
    pub static fn fracPi8(): RealF32 { return RealF32 { value: FRAC_PI_8_F32 }; }
    pub static fn frac1Pi(): RealF32 { return RealF32 { value: FRAC_1_PI_F32 }; }
    pub static fn frac2Pi(): RealF32 { return RealF32 { value: FRAC_2_PI_F32 }; }
    pub static fn frac2SqrtPi(): RealF32 { return RealF32 { value: FRAC_2_SQRT_PI_F32 }; }
    pub static fn e(): RealF32 { return RealF32 { value: E_F32 }; }
    pub static fn log2E(): RealF32 { return RealF32 { value: LOG2_E_F32 }; }
    pub static fn log10E(): RealF32 { return RealF32 { value: LOG10_E_F32 }; }
    pub static fn ln2(): RealF32 { return RealF32 { value: LN_2_F32 }; }
    pub static fn ln10(): RealF32 { return RealF32 { value: LN_10_F32 }; }
    pub static fn minValue(): RealF32? { return RealF32 { value: realMinValueF32() }; }
    pub static fn maxValue(): RealF32? { return RealF32 { value: realMaxValueF32() }; }

    pub fn add(other: RealF32): RealF32 { return RealF32 { value: _.value + other.value }; }
    pub fn sub(other: RealF32): RealF32 { return RealF32 { value: _.value - other.value }; }
    pub fn mul(other: RealF32): RealF32 { return RealF32 { value: _.value * other.value }; }
    pub fn div(other: RealF32): RealF32 { return RealF32 { value: _.value / other.value }; }
    pub fn neg(): RealF32 { return RealF32 { value: -_.value }; }
    pub fn floor(): RealF32 { return RealF32 { value: realFloorF32(_.value) }; }
    pub fn ceil(): RealF32 { return RealF32 { value: realCeilF32(_.value) }; }
    pub fn round(): RealF32 { return RealF32 { value: realRoundF32(_.value) }; }
    pub fn trunc(): RealF32 { return RealF32 { value: realTruncF32(_.value) }; }
    pub fn fract(): RealF32 { return RealF32 { value: realFractF32(_.value) }; }
    pub fn abs(): RealF32 { return RealF32 { value: realAbsF32(_.value) }; }
    pub fn signum(): RealF32 { return RealF32 { value: realSignumF32(_.value) }; }
    pub fn isSignPositive(): bool { return realIsSignPositiveF32(_.value); }
    pub fn isSignNegative(): bool { return realIsSignNegativeF32(_.value); }
    pub fn copysign(sign: RealF32): RealF32 { return RealF32 { value: realCopysignF32(_.value, sign.value) }; }
    pub fn mulAdd(a: RealF32, b: RealF32): RealF32 { return RealF32 { value: realMulAddF32(_.value, a.value, b.value) }; }
    pub fn recip(): RealF32 { return RealF32 { value: realRecipF32(_.value) }; }
    pub fn powi(n: i32): RealF32 { return RealF32 { value: realPowiF32(_.value, n) }; }
    pub fn powf(n: RealF32): RealF32 { return RealF32 { value: realPowfF32(_.value, n.value) }; }
    pub fn sqrt(): RealF32 { return RealF32 { value: realSqrtF32(_.value) }; }
    pub fn trySqrt(): RealF32? {
        if (v := realTrySqrtF32(_.value)) {
            return RealF32 { value: v };
        }
        return null;
    }
    pub fn cbrt(): RealF32 { return RealF32 { value: realCbrtF32(_.value) }; }
    pub fn exp(): RealF32 { return RealF32 { value: realExpF32(_.value) }; }
    pub fn exp2(): RealF32 { return RealF32 { value: realExp2F32(_.value) }; }
    pub fn expM1(): RealF32 { return RealF32 { value: realExpM1F32(_.value) }; }
    pub fn ln(): RealF32 { return RealF32 { value: realLnF32(_.value) }; }
    pub fn ln1p(): RealF32 { return RealF32 { value: realLn1pF32(_.value) }; }
    pub fn log(base: RealF32): RealF32 { return RealF32 { value: realLogF32(_.value, base.value) }; }
    pub fn log2(): RealF32 { return RealF32 { value: realLog2F32(_.value) }; }
    pub fn log10(): RealF32 { return RealF32 { value: realLog10F32(_.value) }; }
    pub fn sin(): RealF32 { return RealF32 { value: realSinF32(_.value) }; }
    pub fn cos(): RealF32 { return RealF32 { value: realCosF32(_.value) }; }
    pub fn tan(): RealF32 { return RealF32 { value: realTanF32(_.value) }; }
    pub fn asin(): RealF32 { return RealF32 { value: realAsinF32(_.value) }; }
    pub fn acos(): RealF32 { return RealF32 { value: realAcosF32(_.value) }; }
    pub fn atan(): RealF32 { return RealF32 { value: realAtanF32(_.value) }; }
    pub fn atan2(other: RealF32): RealF32 { return RealF32 { value: realAtan2F32(_.value, other.value) }; }
    pub fn sinh(): RealF32 { return RealF32 { value: realSinhF32(_.value) }; }
    pub fn cosh(): RealF32 { return RealF32 { value: realCoshF32(_.value) }; }
    pub fn tanh(): RealF32 { return RealF32 { value: realTanhF32(_.value) }; }
    pub fn asinh(): RealF32 { return RealF32 { value: realAsinhF32(_.value) }; }
    pub fn acosh(): RealF32 { return RealF32 { value: realAcoshF32(_.value) }; }
    pub fn atanh(): RealF32 { return RealF32 { value: realAtanhF32(_.value) }; }
    pub fn sinc(): RealF32 { return RealF32 { value: realSincF32(_.value) }; }
    pub fn hypot(other: RealF32): RealF32 { return RealF32 { value: realHypotF32(_.value, other.value) }; }
    pub fn min(other: RealF32): RealF32 { return RealF32 { value: realMinF32(_.value, other.value) }; }
    pub fn max(other: RealF32): RealF32 { return RealF32 { value: realMaxF32(_.value, other.value) }; }
    pub fn clamp(minVal: RealF32, maxVal: RealF32): RealF32 {
        return RealF32 { value: realClampF32(_.value, minVal.value, maxVal.value) };
    }
    pub fn isFinite(): bool { return realIsFiniteF32(_.value); }
    pub fn approxEq(other: RealF32, eps: f32): bool { return realApproxEqF32(_.value, other.value, eps); }
}

pub struct RealF64 {
    pub value: f64,

    pub static fn new(v: f64): RealF64 { return RealF64 { value: v }; }
    pub static fn zero(): RealF64 { return RealF64 { value: 0.0 }; }
    pub static fn one(): RealF64 { return RealF64 { value: 1.0 }; }
    pub static fn pi(): RealF64 { return RealF64 { value: PI_F64 }; }
    pub static fn twoPi(): RealF64 { return RealF64 { value: TWO_PI_F64 }; }
    pub static fn tau(): RealF64 { return RealF64 { value: TAU_F64 }; }
    pub static fn fracPi2(): RealF64 { return RealF64 { value: FRAC_PI_2_F64 }; }
    pub static fn fracPi3(): RealF64 { return RealF64 { value: FRAC_PI_3_F64 }; }
    pub static fn fracPi4(): RealF64 { return RealF64 { value: FRAC_PI_4_F64 }; }
    pub static fn fracPi6(): RealF64 { return RealF64 { value: FRAC_PI_6_F64 }; }
    pub static fn fracPi8(): RealF64 { return RealF64 { value: FRAC_PI_8_F64 }; }
    pub static fn frac1Pi(): RealF64 { return RealF64 { value: FRAC_1_PI_F64 }; }
    pub static fn frac2Pi(): RealF64 { return RealF64 { value: FRAC_2_PI_F64 }; }
    pub static fn frac2SqrtPi(): RealF64 { return RealF64 { value: FRAC_2_SQRT_PI_F64 }; }
    pub static fn e(): RealF64 { return RealF64 { value: E_F64 }; }
    pub static fn log2E(): RealF64 { return RealF64 { value: LOG2_E_F64 }; }
    pub static fn log10E(): RealF64 { return RealF64 { value: LOG10_E_F64 }; }
    pub static fn ln2(): RealF64 { return RealF64 { value: LN_2_F64 }; }
    pub static fn ln10(): RealF64 { return RealF64 { value: LN_10_F64 }; }
    pub static fn minValue(): RealF64? { return RealF64 { value: realMinValueF64() }; }
    pub static fn maxValue(): RealF64? { return RealF64 { value: realMaxValueF64() }; }

    pub fn add(other: RealF64): RealF64 { return RealF64 { value: _.value + other.value }; }
    pub fn sub(other: RealF64): RealF64 { return RealF64 { value: _.value - other.value }; }
    pub fn mul(other: RealF64): RealF64 { return RealF64 { value: _.value * other.value }; }
    pub fn div(other: RealF64): RealF64 { return RealF64 { value: _.value / other.value }; }
    pub fn neg(): RealF64 { return RealF64 { value: -_.value }; }
    pub fn floor(): RealF64 { return RealF64 { value: realFloorF64(_.value) }; }
    pub fn ceil(): RealF64 { return RealF64 { value: realCeilF64(_.value) }; }
    pub fn round(): RealF64 { return RealF64 { value: realRoundF64(_.value) }; }
    pub fn trunc(): RealF64 { return RealF64 { value: realTruncF64(_.value) }; }
    pub fn fract(): RealF64 { return RealF64 { value: realFractF64(_.value) }; }
    pub fn abs(): RealF64 { return RealF64 { value: realAbsF64(_.value) }; }
    pub fn signum(): RealF64 { return RealF64 { value: realSignumF64(_.value) }; }
    pub fn isSignPositive(): bool { return realIsSignPositiveF64(_.value); }
    pub fn isSignNegative(): bool { return realIsSignNegativeF64(_.value); }
    pub fn copysign(sign: RealF64): RealF64 { return RealF64 { value: realCopysignF64(_.value, sign.value) }; }
    pub fn mulAdd(a: RealF64, b: RealF64): RealF64 { return RealF64 { value: realMulAddF64(_.value, a.value, b.value) }; }
    pub fn recip(): RealF64 { return RealF64 { value: realRecipF64(_.value) }; }
    pub fn powi(n: i32): RealF64 { return RealF64 { value: realPowiF64(_.value, n) }; }
    pub fn powf(n: RealF64): RealF64 { return RealF64 { value: realPowfF64(_.value, n.value) }; }
    pub fn sqrt(): RealF64 { return RealF64 { value: realSqrtF64(_.value) }; }
    pub fn trySqrt(): RealF64? {
        if (v := realTrySqrtF64(_.value)) {
            return RealF64 { value: v };
        }
        return null;
    }
    pub fn cbrt(): RealF64 { return RealF64 { value: realCbrtF64(_.value) }; }
    pub fn exp(): RealF64 { return RealF64 { value: realExpF64(_.value) }; }
    pub fn exp2(): RealF64 { return RealF64 { value: realExp2F64(_.value) }; }
    pub fn expM1(): RealF64 { return RealF64 { value: realExpM1F64(_.value) }; }
    pub fn ln(): RealF64 { return RealF64 { value: realLnF64(_.value) }; }
    pub fn ln1p(): RealF64 { return RealF64 { value: realLn1pF64(_.value) }; }
    pub fn log(base: RealF64): RealF64 { return RealF64 { value: realLogF64(_.value, base.value) }; }
    pub fn log2(): RealF64 { return RealF64 { value: realLog2F64(_.value) }; }
    pub fn log10(): RealF64 { return RealF64 { value: realLog10F64(_.value) }; }
    pub fn sin(): RealF64 { return RealF64 { value: realSinF64(_.value) }; }
    pub fn cos(): RealF64 { return RealF64 { value: realCosF64(_.value) }; }
    pub fn tan(): RealF64 { return RealF64 { value: realTanF64(_.value) }; }
    pub fn asin(): RealF64 { return RealF64 { value: realAsinF64(_.value) }; }
    pub fn acos(): RealF64 { return RealF64 { value: realAcosF64(_.value) }; }
    pub fn atan(): RealF64 { return RealF64 { value: realAtanF64(_.value) }; }
    pub fn atan2(other: RealF64): RealF64 { return RealF64 { value: realAtan2F64(_.value, other.value) }; }
    pub fn sinh(): RealF64 { return RealF64 { value: realSinhF64(_.value) }; }
    pub fn cosh(): RealF64 { return RealF64 { value: realCoshF64(_.value) }; }
    pub fn tanh(): RealF64 { return RealF64 { value: realTanhF64(_.value) }; }
    pub fn asinh(): RealF64 { return RealF64 { value: realAsinhF64(_.value) }; }
    pub fn acosh(): RealF64 { return RealF64 { value: realAcoshF64(_.value) }; }
    pub fn atanh(): RealF64 { return RealF64 { value: realAtanhF64(_.value) }; }
    pub fn sinc(): RealF64 { return RealF64 { value: realSincF64(_.value) }; }
    pub fn hypot(other: RealF64): RealF64 { return RealF64 { value: realHypotF64(_.value, other.value) }; }
    pub fn min(other: RealF64): RealF64 { return RealF64 { value: realMinF64(_.value, other.value) }; }
    pub fn max(other: RealF64): RealF64 { return RealF64 { value: realMaxF64(_.value, other.value) }; }
    pub fn clamp(minVal: RealF64, maxVal: RealF64): RealF64 {
        return RealF64 { value: realClampF64(_.value, minVal.value, maxVal.value) };
    }
    pub fn isFinite(): bool { return realIsFiniteF64(_.value); }
    pub fn approxEq(other: RealF64, eps: f64): bool { return realApproxEqF64(_.value, other.value, eps); }
}
