// packages/compiler-builtins/src/libm_spec_f64.cp — libm f64 IEEE-754 Specification, ULP Bounds & Special-Value Matrix

const std = @import("std");

pub const LIBM_F64_PREC_BITS: u32 = 53;
pub const LIBM_F64_EXP_BITS: u32 = 11;

pub struct LibmSpecF64 {
    pub symbol: []const u8;
    pub domain: []const u8;
    pub range: []const u8;
    pub max_ulp: u32;
    pub arity: u8;
    pub ieee_exact: bool;
    pub handles_subnormal: bool;
    pub handles_nan: bool;
}

// IEEE-754 f64 intrinsic `acos`: domain [-1, 1], range [0, pi], max ULP <= 1
pub fn specF64Acos(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "acos", domain: "[-1, 1]", range: "[0, pi]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Acos(): u32 {
    return 1;
}

pub fn isExactF64Acos(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `acosh`: domain [1, +inf), range [0, +inf), max ULP <= 2
pub fn specF64Acosh(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "acosh", domain: "[1, +inf)", range: "[0, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Acosh(): u32 {
    return 2;
}

pub fn isExactF64Acosh(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `asin`: domain [-1, 1], range [-pi/2, pi/2], max ULP <= 1
pub fn specF64Asin(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "asin", domain: "[-1, 1]", range: "[-pi/2, pi/2]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Asin(): u32 {
    return 1;
}

pub fn isExactF64Asin(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `asinh`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 2
pub fn specF64Asinh(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "asinh", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Asinh(): u32 {
    return 2;
}

pub fn isExactF64Asinh(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `atan`: domain (-inf, +inf), range (-pi/2, pi/2), max ULP <= 1
pub fn specF64Atan(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "atan", domain: "(-inf, +inf)", range: "(-pi/2, pi/2)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Atan(): u32 {
    return 1;
}

pub fn isExactF64Atan(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `atan2`: domain R x R, range [-pi, pi], max ULP <= 2
pub fn specF64Atan2(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "atan2", domain: "R x R", range: "[-pi, pi]", max_ulp: 2, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Atan2(): u32 {
    return 2;
}

pub fn isExactF64Atan2(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `atanh`: domain (-1, 1), range (-inf, +inf), max ULP <= 2
pub fn specF64Atanh(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "atanh", domain: "(-1, 1)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Atanh(): u32 {
    return 2;
}

pub fn isExactF64Atanh(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `cbrt`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF64Cbrt(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "cbrt", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Cbrt(): u32 {
    return 1;
}

pub fn isExactF64Cbrt(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `ceil`: domain (-inf, +inf), range Z, max ULP <= 0
pub fn specF64Ceil(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "ceil", domain: "(-inf, +inf)", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Ceil(): u32 {
    return 0;
}

pub fn isExactF64Ceil(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `copysign`: domain R x R, range R, max ULP <= 0
pub fn specF64Copysign(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "copysign", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Copysign(): u32 {
    return 0;
}

pub fn isExactF64Copysign(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `cos`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF64Cos(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "cos", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Cos(): u32 {
    return 1;
}

pub fn isExactF64Cos(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `cosh`: domain (-inf, +inf), range [1, +inf), max ULP <= 2
pub fn specF64Cosh(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "cosh", domain: "(-inf, +inf)", range: "[1, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Cosh(): u32 {
    return 2;
}

pub fn isExactF64Cosh(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `erf`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF64Erf(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "erf", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Erf(): u32 {
    return 1;
}

pub fn isExactF64Erf(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `erfc`: domain (-inf, +inf), range [0, 2], max ULP <= 4
pub fn specF64Erfc(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "erfc", domain: "(-inf, +inf)", range: "[0, 2]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Erfc(): u32 {
    return 4;
}

pub fn isExactF64Erfc(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `exp`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF64Exp(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "exp", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Exp(): u32 {
    return 1;
}

pub fn isExactF64Exp(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `exp2`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF64Exp2(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "exp2", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Exp2(): u32 {
    return 1;
}

pub fn isExactF64Exp2(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `exp10`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF64Exp10(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "exp10", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Exp10(): u32 {
    return 1;
}

pub fn isExactF64Exp10(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `expm1`: domain (-inf, +inf), range [-1, +inf), max ULP <= 1
pub fn specF64Expm1(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "expm1", domain: "(-inf, +inf)", range: "[-1, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Expm1(): u32 {
    return 1;
}

pub fn isExactF64Expm1(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `fabs`: domain (-inf, +inf), range [0, +inf), max ULP <= 0
pub fn specF64Fabs(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "fabs", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Fabs(): u32 {
    return 0;
}

pub fn isExactF64Fabs(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `fdim`: domain R x R, range [0, +inf), max ULP <= 1
pub fn specF64Fdim(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "fdim", domain: "R x R", range: "[0, +inf)", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Fdim(): u32 {
    return 1;
}

pub fn isExactF64Fdim(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `floor`: domain (-inf, +inf), range Z, max ULP <= 0
pub fn specF64Floor(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "floor", domain: "(-inf, +inf)", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Floor(): u32 {
    return 0;
}

pub fn isExactF64Floor(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `fma`: domain R^3, range R, max ULP <= 0
pub fn specF64Fma(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "fma", domain: "R^3", range: "R", max_ulp: 0, arity: 3, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Fma(): u32 {
    return 0;
}

pub fn isExactF64Fma(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `fmax`: domain R x R, range R, max ULP <= 0
pub fn specF64Fmax(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "fmax", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Fmax(): u32 {
    return 0;
}

pub fn isExactF64Fmax(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `fmin`: domain R x R, range R, max ULP <= 0
pub fn specF64Fmin(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "fmin", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Fmin(): u32 {
    return 0;
}

pub fn isExactF64Fmin(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `fmaximum`: domain R x R, range R, max ULP <= 0
pub fn specF64Fmaximum(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "fmaximum", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Fmaximum(): u32 {
    return 0;
}

pub fn isExactF64Fmaximum(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `fminimum`: domain R x R, range R, max ULP <= 0
pub fn specF64Fminimum(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "fminimum", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Fminimum(): u32 {
    return 0;
}

pub fn isExactF64Fminimum(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `fmod`: domain R x R*, range R, max ULP <= 0
pub fn specF64Fmod(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "fmod", domain: "R x R*", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Fmod(): u32 {
    return 0;
}

pub fn isExactF64Fmod(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `frexp`: domain R, range [-1, 1) x Z, max ULP <= 0
pub fn specF64Frexp(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "frexp", domain: "R", range: "[-1, 1) x Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Frexp(): u32 {
    return 0;
}

pub fn isExactF64Frexp(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `hypot`: domain R x R, range [0, +inf), max ULP <= 1
pub fn specF64Hypot(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "hypot", domain: "R x R", range: "[0, +inf)", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Hypot(): u32 {
    return 1;
}

pub fn isExactF64Hypot(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `ilogb`: domain R*, range Z, max ULP <= 0
pub fn specF64Ilogb(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "ilogb", domain: "R*", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Ilogb(): u32 {
    return 0;
}

pub fn isExactF64Ilogb(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `j0`: domain (-inf, +inf), range [-1, 1], max ULP <= 4
pub fn specF64J0(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "j0", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64J0(): u32 {
    return 4;
}

pub fn isExactF64J0(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `j1`: domain (-inf, +inf), range [-1, 1], max ULP <= 4
pub fn specF64J1(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "j1", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64J1(): u32 {
    return 4;
}

pub fn isExactF64J1(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `jn`: domain Z x R, range [-1, 1], max ULP <= 4
pub fn specF64Jn(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "jn", domain: "Z x R", range: "[-1, 1]", max_ulp: 4, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Jn(): u32 {
    return 4;
}

pub fn isExactF64Jn(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `ldexp`: domain R x Z, range R, max ULP <= 0
pub fn specF64Ldexp(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "ldexp", domain: "R x Z", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Ldexp(): u32 {
    return 0;
}

pub fn isExactF64Ldexp(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `lgamma`: domain R \ Z<=0, range R, max ULP <= 4
pub fn specF64Lgamma(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "lgamma", domain: "R \ Z<=0", range: "R", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Lgamma(): u32 {
    return 4;
}

pub fn isExactF64Lgamma(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `lgamma_r`: domain R \ Z<=0, range R x {-1, 1}, max ULP <= 4
pub fn specF64LgammaR(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "lgamma_r", domain: "R \ Z<=0", range: "R x {-1, 1}", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64LgammaR(): u32 {
    return 4;
}

pub fn isExactF64LgammaR(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `log`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF64Log(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "log", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Log(): u32 {
    return 1;
}

pub fn isExactF64Log(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `log1p`: domain (-1, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF64Log1p(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "log1p", domain: "(-1, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Log1p(): u32 {
    return 1;
}

pub fn isExactF64Log1p(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `log2`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF64Log2(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "log2", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Log2(): u32 {
    return 1;
}

pub fn isExactF64Log2(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `log10`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF64Log10(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "log10", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Log10(): u32 {
    return 1;
}

pub fn isExactF64Log10(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `modf`: domain R, range (-1, 1) x Z, max ULP <= 0
pub fn specF64Modf(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "modf", domain: "R", range: "(-1, 1) x Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Modf(): u32 {
    return 0;
}

pub fn isExactF64Modf(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `nextafter`: domain R x R, range R, max ULP <= 0
pub fn specF64Nextafter(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "nextafter", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Nextafter(): u32 {
    return 0;
}

pub fn isExactF64Nextafter(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `pow`: domain R x R, range R, max ULP <= 1
pub fn specF64Pow(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "pow", domain: "R x R", range: "R", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Pow(): u32 {
    return 1;
}

pub fn isExactF64Pow(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `remainder`: domain R x R*, range R, max ULP <= 0
pub fn specF64Remainder(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "remainder", domain: "R x R*", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Remainder(): u32 {
    return 0;
}

pub fn isExactF64Remainder(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `remquo`: domain R x R*, range R x Z, max ULP <= 0
pub fn specF64Remquo(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "remquo", domain: "R x R*", range: "R x Z", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Remquo(): u32 {
    return 0;
}

pub fn isExactF64Remquo(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `rint`: domain R, range Z, max ULP <= 0
pub fn specF64Rint(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "rint", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Rint(): u32 {
    return 0;
}

pub fn isExactF64Rint(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `round`: domain R, range Z, max ULP <= 0
pub fn specF64Round(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "round", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Round(): u32 {
    return 0;
}

pub fn isExactF64Round(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `roundeven`: domain R, range Z, max ULP <= 0
pub fn specF64Roundeven(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "roundeven", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Roundeven(): u32 {
    return 0;
}

pub fn isExactF64Roundeven(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `scalbn`: domain R x Z, range R, max ULP <= 0
pub fn specF64Scalbn(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "scalbn", domain: "R x Z", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Scalbn(): u32 {
    return 0;
}

pub fn isExactF64Scalbn(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `sin`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF64Sin(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "sin", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Sin(): u32 {
    return 1;
}

pub fn isExactF64Sin(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `sincos`: domain (-inf, +inf), range [-1, 1]^2, max ULP <= 1
pub fn specF64Sincos(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "sincos", domain: "(-inf, +inf)", range: "[-1, 1]^2", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Sincos(): u32 {
    return 1;
}

pub fn isExactF64Sincos(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `sinh`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 2
pub fn specF64Sinh(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "sinh", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Sinh(): u32 {
    return 2;
}

pub fn isExactF64Sinh(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `sqrt`: domain [0, +inf), range [0, +inf), max ULP <= 0
pub fn specF64Sqrt(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "sqrt", domain: "[0, +inf)", range: "[0, +inf)", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Sqrt(): u32 {
    return 0;
}

pub fn isExactF64Sqrt(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `tan`: domain R, range (-inf, +inf), max ULP <= 1
pub fn specF64Tan(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "tan", domain: "R", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Tan(): u32 {
    return 1;
}

pub fn isExactF64Tan(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `tanh`: domain (-inf, +inf), range [-1, 1], max ULP <= 2
pub fn specF64Tanh(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "tanh", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Tanh(): u32 {
    return 2;
}

pub fn isExactF64Tanh(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `tgamma`: domain R \ Z<=0, range R, max ULP <= 4
pub fn specF64Tgamma(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "tgamma", domain: "R \ Z<=0", range: "R", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Tgamma(): u32 {
    return 4;
}

pub fn isExactF64Tgamma(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `trunc`: domain R, range Z, max ULP <= 0
pub fn specF64Trunc(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "trunc", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Trunc(): u32 {
    return 0;
}

pub fn isExactF64Trunc(): bool {
    return true;
}

// IEEE-754 f64 intrinsic `y0`: domain (0, +inf), range (-inf, +inf), max ULP <= 4
pub fn specF64Y0(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "y0", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Y0(): u32 {
    return 4;
}

pub fn isExactF64Y0(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `y1`: domain (0, +inf), range (-inf, +inf), max ULP <= 4
pub fn specF64Y1(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "y1", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Y1(): u32 {
    return 4;
}

pub fn isExactF64Y1(): bool {
    return false;
}

// IEEE-754 f64 intrinsic `yn`: domain Z x (0, +inf), range (-inf, +inf), max ULP <= 4
pub fn specF64Yn(): LibmSpecF64 {
    return LibmSpecF64 { symbol: "yn", domain: "Z x (0, +inf)", range: "(-inf, +inf)", max_ulp: 4, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF64Yn(): u32 {
    return 4;
}

pub fn isExactF64Yn(): bool {
    return false;
}

pub fn lookupLibmSpecF64(name: []const u8): (LibmSpecF64)? {
    if (std.mem.eql(u8, name, "acos")) { return specF64Acos(); }
    if (std.mem.eql(u8, name, "acosh")) { return specF64Acosh(); }
    if (std.mem.eql(u8, name, "asin")) { return specF64Asin(); }
    if (std.mem.eql(u8, name, "asinh")) { return specF64Asinh(); }
    if (std.mem.eql(u8, name, "atan")) { return specF64Atan(); }
    if (std.mem.eql(u8, name, "atan2")) { return specF64Atan2(); }
    if (std.mem.eql(u8, name, "atanh")) { return specF64Atanh(); }
    if (std.mem.eql(u8, name, "cbrt")) { return specF64Cbrt(); }
    if (std.mem.eql(u8, name, "ceil")) { return specF64Ceil(); }
    if (std.mem.eql(u8, name, "copysign")) { return specF64Copysign(); }
    if (std.mem.eql(u8, name, "cos")) { return specF64Cos(); }
    if (std.mem.eql(u8, name, "cosh")) { return specF64Cosh(); }
    if (std.mem.eql(u8, name, "erf")) { return specF64Erf(); }
    if (std.mem.eql(u8, name, "erfc")) { return specF64Erfc(); }
    if (std.mem.eql(u8, name, "exp")) { return specF64Exp(); }
    if (std.mem.eql(u8, name, "exp2")) { return specF64Exp2(); }
    if (std.mem.eql(u8, name, "exp10")) { return specF64Exp10(); }
    if (std.mem.eql(u8, name, "expm1")) { return specF64Expm1(); }
    if (std.mem.eql(u8, name, "fabs")) { return specF64Fabs(); }
    if (std.mem.eql(u8, name, "fdim")) { return specF64Fdim(); }
    if (std.mem.eql(u8, name, "floor")) { return specF64Floor(); }
    if (std.mem.eql(u8, name, "fma")) { return specF64Fma(); }
    if (std.mem.eql(u8, name, "fmax")) { return specF64Fmax(); }
    if (std.mem.eql(u8, name, "fmin")) { return specF64Fmin(); }
    if (std.mem.eql(u8, name, "fmaximum")) { return specF64Fmaximum(); }
    if (std.mem.eql(u8, name, "fminimum")) { return specF64Fminimum(); }
    if (std.mem.eql(u8, name, "fmod")) { return specF64Fmod(); }
    if (std.mem.eql(u8, name, "frexp")) { return specF64Frexp(); }
    if (std.mem.eql(u8, name, "hypot")) { return specF64Hypot(); }
    if (std.mem.eql(u8, name, "ilogb")) { return specF64Ilogb(); }
    if (std.mem.eql(u8, name, "j0")) { return specF64J0(); }
    if (std.mem.eql(u8, name, "j1")) { return specF64J1(); }
    if (std.mem.eql(u8, name, "jn")) { return specF64Jn(); }
    if (std.mem.eql(u8, name, "ldexp")) { return specF64Ldexp(); }
    if (std.mem.eql(u8, name, "lgamma")) { return specF64Lgamma(); }
    if (std.mem.eql(u8, name, "lgamma_r")) { return specF64LgammaR(); }
    if (std.mem.eql(u8, name, "log")) { return specF64Log(); }
    if (std.mem.eql(u8, name, "log1p")) { return specF64Log1p(); }
    if (std.mem.eql(u8, name, "log2")) { return specF64Log2(); }
    if (std.mem.eql(u8, name, "log10")) { return specF64Log10(); }
    if (std.mem.eql(u8, name, "modf")) { return specF64Modf(); }
    if (std.mem.eql(u8, name, "nextafter")) { return specF64Nextafter(); }
    if (std.mem.eql(u8, name, "pow")) { return specF64Pow(); }
    if (std.mem.eql(u8, name, "remainder")) { return specF64Remainder(); }
    if (std.mem.eql(u8, name, "remquo")) { return specF64Remquo(); }
    if (std.mem.eql(u8, name, "rint")) { return specF64Rint(); }
    if (std.mem.eql(u8, name, "round")) { return specF64Round(); }
    if (std.mem.eql(u8, name, "roundeven")) { return specF64Roundeven(); }
    if (std.mem.eql(u8, name, "scalbn")) { return specF64Scalbn(); }
    if (std.mem.eql(u8, name, "sin")) { return specF64Sin(); }
    if (std.mem.eql(u8, name, "sincos")) { return specF64Sincos(); }
    if (std.mem.eql(u8, name, "sinh")) { return specF64Sinh(); }
    if (std.mem.eql(u8, name, "sqrt")) { return specF64Sqrt(); }
    if (std.mem.eql(u8, name, "tan")) { return specF64Tan(); }
    if (std.mem.eql(u8, name, "tanh")) { return specF64Tanh(); }
    if (std.mem.eql(u8, name, "tgamma")) { return specF64Tgamma(); }
    if (std.mem.eql(u8, name, "trunc")) { return specF64Trunc(); }
    if (std.mem.eql(u8, name, "y0")) { return specF64Y0(); }
    if (std.mem.eql(u8, name, "y1")) { return specF64Y1(); }
    if (std.mem.eql(u8, name, "yn")) { return specF64Yn(); }
    return null;
}
