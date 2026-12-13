// packages/compiler-builtins/src/libm_spec_f128.cp — libm f128 IEEE-754 Specification, ULP Bounds & Special-Value Matrix

const std = @import("std");

pub const LIBM_F128_PREC_BITS: u32 = 113;
pub const LIBM_F128_EXP_BITS: u32 = 15;

pub struct LibmSpecF128 {
    pub symbol: []const u8;
    pub domain: []const u8;
    pub range: []const u8;
    pub max_ulp: u32;
    pub arity: u8;
    pub ieee_exact: bool;
    pub handles_subnormal: bool;
    pub handles_nan: bool;
}

// IEEE-754 f128 intrinsic `acosf128`: domain [-1, 1], range [0, pi], max ULP <= 1
pub fn specF128Acosf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "acosf128", domain: "[-1, 1]", range: "[0, pi]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Acosf128(): u32 {
    return 1;
}

pub fn isExactF128Acosf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `acoshf128`: domain [1, +inf), range [0, +inf), max ULP <= 2
pub fn specF128Acoshf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "acoshf128", domain: "[1, +inf)", range: "[0, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Acoshf128(): u32 {
    return 2;
}

pub fn isExactF128Acoshf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `asinf128`: domain [-1, 1], range [-pi/2, pi/2], max ULP <= 1
pub fn specF128Asinf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "asinf128", domain: "[-1, 1]", range: "[-pi/2, pi/2]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Asinf128(): u32 {
    return 1;
}

pub fn isExactF128Asinf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `asinhf128`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 2
pub fn specF128Asinhf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "asinhf128", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Asinhf128(): u32 {
    return 2;
}

pub fn isExactF128Asinhf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `atanf128`: domain (-inf, +inf), range (-pi/2, pi/2), max ULP <= 1
pub fn specF128Atanf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "atanf128", domain: "(-inf, +inf)", range: "(-pi/2, pi/2)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Atanf128(): u32 {
    return 1;
}

pub fn isExactF128Atanf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `atan2f128`: domain R x R, range [-pi, pi], max ULP <= 2
pub fn specF128Atan2f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "atan2f128", domain: "R x R", range: "[-pi, pi]", max_ulp: 2, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Atan2f128(): u32 {
    return 2;
}

pub fn isExactF128Atan2f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `atanhf128`: domain (-1, 1), range (-inf, +inf), max ULP <= 2
pub fn specF128Atanhf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "atanhf128", domain: "(-1, 1)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Atanhf128(): u32 {
    return 2;
}

pub fn isExactF128Atanhf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `cbrtf128`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF128Cbrtf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "cbrtf128", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Cbrtf128(): u32 {
    return 1;
}

pub fn isExactF128Cbrtf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `ceilf128`: domain (-inf, +inf), range Z, max ULP <= 0
pub fn specF128Ceilf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "ceilf128", domain: "(-inf, +inf)", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Ceilf128(): u32 {
    return 0;
}

pub fn isExactF128Ceilf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `copysignf128`: domain R x R, range R, max ULP <= 0
pub fn specF128Copysignf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "copysignf128", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Copysignf128(): u32 {
    return 0;
}

pub fn isExactF128Copysignf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `cosf128`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF128Cosf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "cosf128", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Cosf128(): u32 {
    return 1;
}

pub fn isExactF128Cosf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `coshf128`: domain (-inf, +inf), range [1, +inf), max ULP <= 2
pub fn specF128Coshf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "coshf128", domain: "(-inf, +inf)", range: "[1, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Coshf128(): u32 {
    return 2;
}

pub fn isExactF128Coshf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `erff128`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF128Erff128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "erff128", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Erff128(): u32 {
    return 1;
}

pub fn isExactF128Erff128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `erfcf128`: domain (-inf, +inf), range [0, 2], max ULP <= 4
pub fn specF128Erfcf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "erfcf128", domain: "(-inf, +inf)", range: "[0, 2]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Erfcf128(): u32 {
    return 4;
}

pub fn isExactF128Erfcf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `expf128`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF128Expf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "expf128", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Expf128(): u32 {
    return 1;
}

pub fn isExactF128Expf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `exp2f128`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF128Exp2f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "exp2f128", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Exp2f128(): u32 {
    return 1;
}

pub fn isExactF128Exp2f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `exp10f128`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF128Exp10f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "exp10f128", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Exp10f128(): u32 {
    return 1;
}

pub fn isExactF128Exp10f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `expm1f128`: domain (-inf, +inf), range [-1, +inf), max ULP <= 1
pub fn specF128Expm1f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "expm1f128", domain: "(-inf, +inf)", range: "[-1, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Expm1f128(): u32 {
    return 1;
}

pub fn isExactF128Expm1f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `fabsf128`: domain (-inf, +inf), range [0, +inf), max ULP <= 0
pub fn specF128Fabsf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "fabsf128", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Fabsf128(): u32 {
    return 0;
}

pub fn isExactF128Fabsf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `fdimf128`: domain R x R, range [0, +inf), max ULP <= 1
pub fn specF128Fdimf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "fdimf128", domain: "R x R", range: "[0, +inf)", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Fdimf128(): u32 {
    return 1;
}

pub fn isExactF128Fdimf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `floorf128`: domain (-inf, +inf), range Z, max ULP <= 0
pub fn specF128Floorf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "floorf128", domain: "(-inf, +inf)", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Floorf128(): u32 {
    return 0;
}

pub fn isExactF128Floorf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `fmaf128`: domain R^3, range R, max ULP <= 0
pub fn specF128Fmaf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "fmaf128", domain: "R^3", range: "R", max_ulp: 0, arity: 3, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Fmaf128(): u32 {
    return 0;
}

pub fn isExactF128Fmaf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `fmaxf128`: domain R x R, range R, max ULP <= 0
pub fn specF128Fmaxf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "fmaxf128", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Fmaxf128(): u32 {
    return 0;
}

pub fn isExactF128Fmaxf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `fminf128`: domain R x R, range R, max ULP <= 0
pub fn specF128Fminf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "fminf128", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Fminf128(): u32 {
    return 0;
}

pub fn isExactF128Fminf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `fmaximumf128`: domain R x R, range R, max ULP <= 0
pub fn specF128Fmaximumf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "fmaximumf128", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Fmaximumf128(): u32 {
    return 0;
}

pub fn isExactF128Fmaximumf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `fminimumf128`: domain R x R, range R, max ULP <= 0
pub fn specF128Fminimumf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "fminimumf128", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Fminimumf128(): u32 {
    return 0;
}

pub fn isExactF128Fminimumf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `fmodf128`: domain R x R*, range R, max ULP <= 0
pub fn specF128Fmodf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "fmodf128", domain: "R x R*", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Fmodf128(): u32 {
    return 0;
}

pub fn isExactF128Fmodf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `frexpf128`: domain R, range [-1, 1) x Z, max ULP <= 0
pub fn specF128Frexpf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "frexpf128", domain: "R", range: "[-1, 1) x Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Frexpf128(): u32 {
    return 0;
}

pub fn isExactF128Frexpf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `hypotf128`: domain R x R, range [0, +inf), max ULP <= 1
pub fn specF128Hypotf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "hypotf128", domain: "R x R", range: "[0, +inf)", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Hypotf128(): u32 {
    return 1;
}

pub fn isExactF128Hypotf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `ilogbf128`: domain R*, range Z, max ULP <= 0
pub fn specF128Ilogbf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "ilogbf128", domain: "R*", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Ilogbf128(): u32 {
    return 0;
}

pub fn isExactF128Ilogbf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `j0f128`: domain (-inf, +inf), range [-1, 1], max ULP <= 4
pub fn specF128J0f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "j0f128", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128J0f128(): u32 {
    return 4;
}

pub fn isExactF128J0f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `j1f128`: domain (-inf, +inf), range [-1, 1], max ULP <= 4
pub fn specF128J1f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "j1f128", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128J1f128(): u32 {
    return 4;
}

pub fn isExactF128J1f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `jnf128`: domain Z x R, range [-1, 1], max ULP <= 4
pub fn specF128Jnf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "jnf128", domain: "Z x R", range: "[-1, 1]", max_ulp: 4, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Jnf128(): u32 {
    return 4;
}

pub fn isExactF128Jnf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `ldexpf128`: domain R x Z, range R, max ULP <= 0
pub fn specF128Ldexpf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "ldexpf128", domain: "R x Z", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Ldexpf128(): u32 {
    return 0;
}

pub fn isExactF128Ldexpf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `lgammaf128`: domain R \ Z<=0, range R, max ULP <= 4
pub fn specF128Lgammaf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "lgammaf128", domain: "R \ Z<=0", range: "R", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Lgammaf128(): u32 {
    return 4;
}

pub fn isExactF128Lgammaf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `lgamma_rf128`: domain R \ Z<=0, range R x {-1, 1}, max ULP <= 4
pub fn specF128LgammaRf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "lgamma_rf128", domain: "R \ Z<=0", range: "R x {-1, 1}", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128LgammaRf128(): u32 {
    return 4;
}

pub fn isExactF128LgammaRf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `logf128`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF128Logf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "logf128", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Logf128(): u32 {
    return 1;
}

pub fn isExactF128Logf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `log1pf128`: domain (-1, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF128Log1pf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "log1pf128", domain: "(-1, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Log1pf128(): u32 {
    return 1;
}

pub fn isExactF128Log1pf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `log2f128`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF128Log2f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "log2f128", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Log2f128(): u32 {
    return 1;
}

pub fn isExactF128Log2f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `log10f128`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF128Log10f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "log10f128", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Log10f128(): u32 {
    return 1;
}

pub fn isExactF128Log10f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `modff128`: domain R, range (-1, 1) x Z, max ULP <= 0
pub fn specF128Modff128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "modff128", domain: "R", range: "(-1, 1) x Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Modff128(): u32 {
    return 0;
}

pub fn isExactF128Modff128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `nextafterf128`: domain R x R, range R, max ULP <= 0
pub fn specF128Nextafterf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "nextafterf128", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Nextafterf128(): u32 {
    return 0;
}

pub fn isExactF128Nextafterf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `powf128`: domain R x R, range R, max ULP <= 1
pub fn specF128Powf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "powf128", domain: "R x R", range: "R", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Powf128(): u32 {
    return 1;
}

pub fn isExactF128Powf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `remainderf128`: domain R x R*, range R, max ULP <= 0
pub fn specF128Remainderf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "remainderf128", domain: "R x R*", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Remainderf128(): u32 {
    return 0;
}

pub fn isExactF128Remainderf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `remquof128`: domain R x R*, range R x Z, max ULP <= 0
pub fn specF128Remquof128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "remquof128", domain: "R x R*", range: "R x Z", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Remquof128(): u32 {
    return 0;
}

pub fn isExactF128Remquof128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `rintf128`: domain R, range Z, max ULP <= 0
pub fn specF128Rintf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "rintf128", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Rintf128(): u32 {
    return 0;
}

pub fn isExactF128Rintf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `roundf128`: domain R, range Z, max ULP <= 0
pub fn specF128Roundf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "roundf128", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Roundf128(): u32 {
    return 0;
}

pub fn isExactF128Roundf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `roundevenf128`: domain R, range Z, max ULP <= 0
pub fn specF128Roundevenf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "roundevenf128", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Roundevenf128(): u32 {
    return 0;
}

pub fn isExactF128Roundevenf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `scalbnf128`: domain R x Z, range R, max ULP <= 0
pub fn specF128Scalbnf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "scalbnf128", domain: "R x Z", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Scalbnf128(): u32 {
    return 0;
}

pub fn isExactF128Scalbnf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `sinf128`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF128Sinf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "sinf128", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Sinf128(): u32 {
    return 1;
}

pub fn isExactF128Sinf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `sincosf128`: domain (-inf, +inf), range [-1, 1]^2, max ULP <= 1
pub fn specF128Sincosf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "sincosf128", domain: "(-inf, +inf)", range: "[-1, 1]^2", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Sincosf128(): u32 {
    return 1;
}

pub fn isExactF128Sincosf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `sinhf128`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 2
pub fn specF128Sinhf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "sinhf128", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Sinhf128(): u32 {
    return 2;
}

pub fn isExactF128Sinhf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `sqrtf128`: domain [0, +inf), range [0, +inf), max ULP <= 0
pub fn specF128Sqrtf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "sqrtf128", domain: "[0, +inf)", range: "[0, +inf)", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Sqrtf128(): u32 {
    return 0;
}

pub fn isExactF128Sqrtf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `tanf128`: domain R, range (-inf, +inf), max ULP <= 1
pub fn specF128Tanf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "tanf128", domain: "R", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Tanf128(): u32 {
    return 1;
}

pub fn isExactF128Tanf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `tanhf128`: domain (-inf, +inf), range [-1, 1], max ULP <= 2
pub fn specF128Tanhf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "tanhf128", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Tanhf128(): u32 {
    return 2;
}

pub fn isExactF128Tanhf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `tgammaf128`: domain R \ Z<=0, range R, max ULP <= 4
pub fn specF128Tgammaf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "tgammaf128", domain: "R \ Z<=0", range: "R", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Tgammaf128(): u32 {
    return 4;
}

pub fn isExactF128Tgammaf128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `truncf128`: domain R, range Z, max ULP <= 0
pub fn specF128Truncf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "truncf128", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Truncf128(): u32 {
    return 0;
}

pub fn isExactF128Truncf128(): bool {
    return true;
}

// IEEE-754 f128 intrinsic `y0f128`: domain (0, +inf), range (-inf, +inf), max ULP <= 4
pub fn specF128Y0f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "y0f128", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Y0f128(): u32 {
    return 4;
}

pub fn isExactF128Y0f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `y1f128`: domain (0, +inf), range (-inf, +inf), max ULP <= 4
pub fn specF128Y1f128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "y1f128", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Y1f128(): u32 {
    return 4;
}

pub fn isExactF128Y1f128(): bool {
    return false;
}

// IEEE-754 f128 intrinsic `ynf128`: domain Z x (0, +inf), range (-inf, +inf), max ULP <= 4
pub fn specF128Ynf128(): LibmSpecF128 {
    return LibmSpecF128 { symbol: "ynf128", domain: "Z x (0, +inf)", range: "(-inf, +inf)", max_ulp: 4, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF128Ynf128(): u32 {
    return 4;
}

pub fn isExactF128Ynf128(): bool {
    return false;
}

pub fn lookupLibmSpecF128(name: []const u8): (LibmSpecF128)? {
    if (std.mem.eql(u8, name, "acosf128")) { return specF128Acosf128(); }
    if (std.mem.eql(u8, name, "acoshf128")) { return specF128Acoshf128(); }
    if (std.mem.eql(u8, name, "asinf128")) { return specF128Asinf128(); }
    if (std.mem.eql(u8, name, "asinhf128")) { return specF128Asinhf128(); }
    if (std.mem.eql(u8, name, "atanf128")) { return specF128Atanf128(); }
    if (std.mem.eql(u8, name, "atan2f128")) { return specF128Atan2f128(); }
    if (std.mem.eql(u8, name, "atanhf128")) { return specF128Atanhf128(); }
    if (std.mem.eql(u8, name, "cbrtf128")) { return specF128Cbrtf128(); }
    if (std.mem.eql(u8, name, "ceilf128")) { return specF128Ceilf128(); }
    if (std.mem.eql(u8, name, "copysignf128")) { return specF128Copysignf128(); }
    if (std.mem.eql(u8, name, "cosf128")) { return specF128Cosf128(); }
    if (std.mem.eql(u8, name, "coshf128")) { return specF128Coshf128(); }
    if (std.mem.eql(u8, name, "erff128")) { return specF128Erff128(); }
    if (std.mem.eql(u8, name, "erfcf128")) { return specF128Erfcf128(); }
    if (std.mem.eql(u8, name, "expf128")) { return specF128Expf128(); }
    if (std.mem.eql(u8, name, "exp2f128")) { return specF128Exp2f128(); }
    if (std.mem.eql(u8, name, "exp10f128")) { return specF128Exp10f128(); }
    if (std.mem.eql(u8, name, "expm1f128")) { return specF128Expm1f128(); }
    if (std.mem.eql(u8, name, "fabsf128")) { return specF128Fabsf128(); }
    if (std.mem.eql(u8, name, "fdimf128")) { return specF128Fdimf128(); }
    if (std.mem.eql(u8, name, "floorf128")) { return specF128Floorf128(); }
    if (std.mem.eql(u8, name, "fmaf128")) { return specF128Fmaf128(); }
    if (std.mem.eql(u8, name, "fmaxf128")) { return specF128Fmaxf128(); }
    if (std.mem.eql(u8, name, "fminf128")) { return specF128Fminf128(); }
    if (std.mem.eql(u8, name, "fmaximumf128")) { return specF128Fmaximumf128(); }
    if (std.mem.eql(u8, name, "fminimumf128")) { return specF128Fminimumf128(); }
    if (std.mem.eql(u8, name, "fmodf128")) { return specF128Fmodf128(); }
    if (std.mem.eql(u8, name, "frexpf128")) { return specF128Frexpf128(); }
    if (std.mem.eql(u8, name, "hypotf128")) { return specF128Hypotf128(); }
    if (std.mem.eql(u8, name, "ilogbf128")) { return specF128Ilogbf128(); }
    if (std.mem.eql(u8, name, "j0f128")) { return specF128J0f128(); }
    if (std.mem.eql(u8, name, "j1f128")) { return specF128J1f128(); }
    if (std.mem.eql(u8, name, "jnf128")) { return specF128Jnf128(); }
    if (std.mem.eql(u8, name, "ldexpf128")) { return specF128Ldexpf128(); }
    if (std.mem.eql(u8, name, "lgammaf128")) { return specF128Lgammaf128(); }
    if (std.mem.eql(u8, name, "lgamma_rf128")) { return specF128LgammaRf128(); }
    if (std.mem.eql(u8, name, "logf128")) { return specF128Logf128(); }
    if (std.mem.eql(u8, name, "log1pf128")) { return specF128Log1pf128(); }
    if (std.mem.eql(u8, name, "log2f128")) { return specF128Log2f128(); }
    if (std.mem.eql(u8, name, "log10f128")) { return specF128Log10f128(); }
    if (std.mem.eql(u8, name, "modff128")) { return specF128Modff128(); }
    if (std.mem.eql(u8, name, "nextafterf128")) { return specF128Nextafterf128(); }
    if (std.mem.eql(u8, name, "powf128")) { return specF128Powf128(); }
    if (std.mem.eql(u8, name, "remainderf128")) { return specF128Remainderf128(); }
    if (std.mem.eql(u8, name, "remquof128")) { return specF128Remquof128(); }
    if (std.mem.eql(u8, name, "rintf128")) { return specF128Rintf128(); }
    if (std.mem.eql(u8, name, "roundf128")) { return specF128Roundf128(); }
    if (std.mem.eql(u8, name, "roundevenf128")) { return specF128Roundevenf128(); }
    if (std.mem.eql(u8, name, "scalbnf128")) { return specF128Scalbnf128(); }
    if (std.mem.eql(u8, name, "sinf128")) { return specF128Sinf128(); }
    if (std.mem.eql(u8, name, "sincosf128")) { return specF128Sincosf128(); }
    if (std.mem.eql(u8, name, "sinhf128")) { return specF128Sinhf128(); }
    if (std.mem.eql(u8, name, "sqrtf128")) { return specF128Sqrtf128(); }
    if (std.mem.eql(u8, name, "tanf128")) { return specF128Tanf128(); }
    if (std.mem.eql(u8, name, "tanhf128")) { return specF128Tanhf128(); }
    if (std.mem.eql(u8, name, "tgammaf128")) { return specF128Tgammaf128(); }
    if (std.mem.eql(u8, name, "truncf128")) { return specF128Truncf128(); }
    if (std.mem.eql(u8, name, "y0f128")) { return specF128Y0f128(); }
    if (std.mem.eql(u8, name, "y1f128")) { return specF128Y1f128(); }
    if (std.mem.eql(u8, name, "ynf128")) { return specF128Ynf128(); }
    return null;
}
