// packages/compiler-builtins/src/libm_spec_f32.cp — libm f32 IEEE-754 Specification, ULP Bounds & Special-Value Matrix

const std = @import("std");

pub const LIBM_F32_PREC_BITS: u32 = 24;
pub const LIBM_F32_EXP_BITS: u32 = 8;

pub struct LibmSpecF32 {
    pub symbol: []const u8;
    pub domain: []const u8;
    pub range: []const u8;
    pub max_ulp: u32;
    pub arity: u8;
    pub ieee_exact: bool;
    pub handles_subnormal: bool;
    pub handles_nan: bool;
}

// IEEE-754 f32 intrinsic `acosf`: domain [-1, 1], range [0, pi], max ULP <= 1
pub fn specF32Acosf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "acosf", domain: "[-1, 1]", range: "[0, pi]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Acosf(): u32 {
    return 1;
}

pub fn isExactF32Acosf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `acoshf`: domain [1, +inf), range [0, +inf), max ULP <= 2
pub fn specF32Acoshf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "acoshf", domain: "[1, +inf)", range: "[0, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Acoshf(): u32 {
    return 2;
}

pub fn isExactF32Acoshf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `asinf`: domain [-1, 1], range [-pi/2, pi/2], max ULP <= 1
pub fn specF32Asinf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "asinf", domain: "[-1, 1]", range: "[-pi/2, pi/2]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Asinf(): u32 {
    return 1;
}

pub fn isExactF32Asinf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `asinhf`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 2
pub fn specF32Asinhf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "asinhf", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Asinhf(): u32 {
    return 2;
}

pub fn isExactF32Asinhf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `atanf`: domain (-inf, +inf), range (-pi/2, pi/2), max ULP <= 1
pub fn specF32Atanf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "atanf", domain: "(-inf, +inf)", range: "(-pi/2, pi/2)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Atanf(): u32 {
    return 1;
}

pub fn isExactF32Atanf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `atan2f`: domain R x R, range [-pi, pi], max ULP <= 2
pub fn specF32Atan2f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "atan2f", domain: "R x R", range: "[-pi, pi]", max_ulp: 2, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Atan2f(): u32 {
    return 2;
}

pub fn isExactF32Atan2f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `atanhf`: domain (-1, 1), range (-inf, +inf), max ULP <= 2
pub fn specF32Atanhf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "atanhf", domain: "(-1, 1)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Atanhf(): u32 {
    return 2;
}

pub fn isExactF32Atanhf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `cbrtf`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF32Cbrtf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "cbrtf", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Cbrtf(): u32 {
    return 1;
}

pub fn isExactF32Cbrtf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `ceilf`: domain (-inf, +inf), range Z, max ULP <= 0
pub fn specF32Ceilf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "ceilf", domain: "(-inf, +inf)", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Ceilf(): u32 {
    return 0;
}

pub fn isExactF32Ceilf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `copysignf`: domain R x R, range R, max ULP <= 0
pub fn specF32Copysignf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "copysignf", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Copysignf(): u32 {
    return 0;
}

pub fn isExactF32Copysignf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `cosf`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF32Cosf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "cosf", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Cosf(): u32 {
    return 1;
}

pub fn isExactF32Cosf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `coshf`: domain (-inf, +inf), range [1, +inf), max ULP <= 2
pub fn specF32Coshf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "coshf", domain: "(-inf, +inf)", range: "[1, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Coshf(): u32 {
    return 2;
}

pub fn isExactF32Coshf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `erff`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF32Erff(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "erff", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Erff(): u32 {
    return 1;
}

pub fn isExactF32Erff(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `erfcf`: domain (-inf, +inf), range [0, 2], max ULP <= 4
pub fn specF32Erfcf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "erfcf", domain: "(-inf, +inf)", range: "[0, 2]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Erfcf(): u32 {
    return 4;
}

pub fn isExactF32Erfcf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `expf`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF32Expf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "expf", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Expf(): u32 {
    return 1;
}

pub fn isExactF32Expf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `exp2f`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF32Exp2f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "exp2f", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Exp2f(): u32 {
    return 1;
}

pub fn isExactF32Exp2f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `exp10f`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF32Exp10f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "exp10f", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Exp10f(): u32 {
    return 1;
}

pub fn isExactF32Exp10f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `expm1f`: domain (-inf, +inf), range [-1, +inf), max ULP <= 1
pub fn specF32Expm1f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "expm1f", domain: "(-inf, +inf)", range: "[-1, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Expm1f(): u32 {
    return 1;
}

pub fn isExactF32Expm1f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `fabsf`: domain (-inf, +inf), range [0, +inf), max ULP <= 0
pub fn specF32Fabsf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "fabsf", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Fabsf(): u32 {
    return 0;
}

pub fn isExactF32Fabsf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `fdimf`: domain R x R, range [0, +inf), max ULP <= 1
pub fn specF32Fdimf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "fdimf", domain: "R x R", range: "[0, +inf)", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Fdimf(): u32 {
    return 1;
}

pub fn isExactF32Fdimf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `floorf`: domain (-inf, +inf), range Z, max ULP <= 0
pub fn specF32Floorf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "floorf", domain: "(-inf, +inf)", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Floorf(): u32 {
    return 0;
}

pub fn isExactF32Floorf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `fmaf`: domain R^3, range R, max ULP <= 0
pub fn specF32Fmaf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "fmaf", domain: "R^3", range: "R", max_ulp: 0, arity: 3, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Fmaf(): u32 {
    return 0;
}

pub fn isExactF32Fmaf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `fmaxf`: domain R x R, range R, max ULP <= 0
pub fn specF32Fmaxf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "fmaxf", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Fmaxf(): u32 {
    return 0;
}

pub fn isExactF32Fmaxf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `fminf`: domain R x R, range R, max ULP <= 0
pub fn specF32Fminf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "fminf", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Fminf(): u32 {
    return 0;
}

pub fn isExactF32Fminf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `fmaximumf`: domain R x R, range R, max ULP <= 0
pub fn specF32Fmaximumf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "fmaximumf", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Fmaximumf(): u32 {
    return 0;
}

pub fn isExactF32Fmaximumf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `fminimumf`: domain R x R, range R, max ULP <= 0
pub fn specF32Fminimumf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "fminimumf", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Fminimumf(): u32 {
    return 0;
}

pub fn isExactF32Fminimumf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `fmodf`: domain R x R*, range R, max ULP <= 0
pub fn specF32Fmodf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "fmodf", domain: "R x R*", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Fmodf(): u32 {
    return 0;
}

pub fn isExactF32Fmodf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `frexpf`: domain R, range [-1, 1) x Z, max ULP <= 0
pub fn specF32Frexpf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "frexpf", domain: "R", range: "[-1, 1) x Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Frexpf(): u32 {
    return 0;
}

pub fn isExactF32Frexpf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `hypotf`: domain R x R, range [0, +inf), max ULP <= 1
pub fn specF32Hypotf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "hypotf", domain: "R x R", range: "[0, +inf)", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Hypotf(): u32 {
    return 1;
}

pub fn isExactF32Hypotf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `ilogbf`: domain R*, range Z, max ULP <= 0
pub fn specF32Ilogbf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "ilogbf", domain: "R*", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Ilogbf(): u32 {
    return 0;
}

pub fn isExactF32Ilogbf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `j0f`: domain (-inf, +inf), range [-1, 1], max ULP <= 4
pub fn specF32J0f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "j0f", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32J0f(): u32 {
    return 4;
}

pub fn isExactF32J0f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `j1f`: domain (-inf, +inf), range [-1, 1], max ULP <= 4
pub fn specF32J1f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "j1f", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32J1f(): u32 {
    return 4;
}

pub fn isExactF32J1f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `jnf`: domain Z x R, range [-1, 1], max ULP <= 4
pub fn specF32Jnf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "jnf", domain: "Z x R", range: "[-1, 1]", max_ulp: 4, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Jnf(): u32 {
    return 4;
}

pub fn isExactF32Jnf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `ldexpf`: domain R x Z, range R, max ULP <= 0
pub fn specF32Ldexpf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "ldexpf", domain: "R x Z", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Ldexpf(): u32 {
    return 0;
}

pub fn isExactF32Ldexpf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `lgammaf`: domain R \ Z<=0, range R, max ULP <= 4
pub fn specF32Lgammaf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "lgammaf", domain: "R \ Z<=0", range: "R", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Lgammaf(): u32 {
    return 4;
}

pub fn isExactF32Lgammaf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `lgamma_rf`: domain R \ Z<=0, range R x {-1, 1}, max ULP <= 4
pub fn specF32LgammaRf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "lgamma_rf", domain: "R \ Z<=0", range: "R x {-1, 1}", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32LgammaRf(): u32 {
    return 4;
}

pub fn isExactF32LgammaRf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `logf`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF32Logf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "logf", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Logf(): u32 {
    return 1;
}

pub fn isExactF32Logf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `log1pf`: domain (-1, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF32Log1pf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "log1pf", domain: "(-1, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Log1pf(): u32 {
    return 1;
}

pub fn isExactF32Log1pf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `log2f`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF32Log2f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "log2f", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Log2f(): u32 {
    return 1;
}

pub fn isExactF32Log2f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `log10f`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF32Log10f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "log10f", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Log10f(): u32 {
    return 1;
}

pub fn isExactF32Log10f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `modff`: domain R, range (-1, 1) x Z, max ULP <= 0
pub fn specF32Modff(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "modff", domain: "R", range: "(-1, 1) x Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Modff(): u32 {
    return 0;
}

pub fn isExactF32Modff(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `nextafterf`: domain R x R, range R, max ULP <= 0
pub fn specF32Nextafterf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "nextafterf", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Nextafterf(): u32 {
    return 0;
}

pub fn isExactF32Nextafterf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `powf`: domain R x R, range R, max ULP <= 1
pub fn specF32Powf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "powf", domain: "R x R", range: "R", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Powf(): u32 {
    return 1;
}

pub fn isExactF32Powf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `remainderf`: domain R x R*, range R, max ULP <= 0
pub fn specF32Remainderf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "remainderf", domain: "R x R*", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Remainderf(): u32 {
    return 0;
}

pub fn isExactF32Remainderf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `remquof`: domain R x R*, range R x Z, max ULP <= 0
pub fn specF32Remquof(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "remquof", domain: "R x R*", range: "R x Z", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Remquof(): u32 {
    return 0;
}

pub fn isExactF32Remquof(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `rintf`: domain R, range Z, max ULP <= 0
pub fn specF32Rintf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "rintf", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Rintf(): u32 {
    return 0;
}

pub fn isExactF32Rintf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `roundf`: domain R, range Z, max ULP <= 0
pub fn specF32Roundf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "roundf", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Roundf(): u32 {
    return 0;
}

pub fn isExactF32Roundf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `roundevenf`: domain R, range Z, max ULP <= 0
pub fn specF32Roundevenf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "roundevenf", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Roundevenf(): u32 {
    return 0;
}

pub fn isExactF32Roundevenf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `scalbnf`: domain R x Z, range R, max ULP <= 0
pub fn specF32Scalbnf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "scalbnf", domain: "R x Z", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Scalbnf(): u32 {
    return 0;
}

pub fn isExactF32Scalbnf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `sinf`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF32Sinf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "sinf", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Sinf(): u32 {
    return 1;
}

pub fn isExactF32Sinf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `sincosf`: domain (-inf, +inf), range [-1, 1]^2, max ULP <= 1
pub fn specF32Sincosf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "sincosf", domain: "(-inf, +inf)", range: "[-1, 1]^2", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Sincosf(): u32 {
    return 1;
}

pub fn isExactF32Sincosf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `sinhf`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 2
pub fn specF32Sinhf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "sinhf", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Sinhf(): u32 {
    return 2;
}

pub fn isExactF32Sinhf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `sqrtf`: domain [0, +inf), range [0, +inf), max ULP <= 0
pub fn specF32Sqrtf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "sqrtf", domain: "[0, +inf)", range: "[0, +inf)", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Sqrtf(): u32 {
    return 0;
}

pub fn isExactF32Sqrtf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `tanf`: domain R, range (-inf, +inf), max ULP <= 1
pub fn specF32Tanf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "tanf", domain: "R", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Tanf(): u32 {
    return 1;
}

pub fn isExactF32Tanf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `tanhf`: domain (-inf, +inf), range [-1, 1], max ULP <= 2
pub fn specF32Tanhf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "tanhf", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Tanhf(): u32 {
    return 2;
}

pub fn isExactF32Tanhf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `tgammaf`: domain R \ Z<=0, range R, max ULP <= 4
pub fn specF32Tgammaf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "tgammaf", domain: "R \ Z<=0", range: "R", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Tgammaf(): u32 {
    return 4;
}

pub fn isExactF32Tgammaf(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `truncf`: domain R, range Z, max ULP <= 0
pub fn specF32Truncf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "truncf", domain: "R", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Truncf(): u32 {
    return 0;
}

pub fn isExactF32Truncf(): bool {
    return true;
}

// IEEE-754 f32 intrinsic `y0f`: domain (0, +inf), range (-inf, +inf), max ULP <= 4
pub fn specF32Y0f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "y0f", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Y0f(): u32 {
    return 4;
}

pub fn isExactF32Y0f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `y1f`: domain (0, +inf), range (-inf, +inf), max ULP <= 4
pub fn specF32Y1f(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "y1f", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Y1f(): u32 {
    return 4;
}

pub fn isExactF32Y1f(): bool {
    return false;
}

// IEEE-754 f32 intrinsic `ynf`: domain Z x (0, +inf), range (-inf, +inf), max ULP <= 4
pub fn specF32Ynf(): LibmSpecF32 {
    return LibmSpecF32 { symbol: "ynf", domain: "Z x (0, +inf)", range: "(-inf, +inf)", max_ulp: 4, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF32Ynf(): u32 {
    return 4;
}

pub fn isExactF32Ynf(): bool {
    return false;
}

pub fn lookupLibmSpecF32(name: []const u8): (LibmSpecF32)? {
    if (std.mem.eql(u8, name, "acosf")) { return specF32Acosf(); }
    if (std.mem.eql(u8, name, "acoshf")) { return specF32Acoshf(); }
    if (std.mem.eql(u8, name, "asinf")) { return specF32Asinf(); }
    if (std.mem.eql(u8, name, "asinhf")) { return specF32Asinhf(); }
    if (std.mem.eql(u8, name, "atanf")) { return specF32Atanf(); }
    if (std.mem.eql(u8, name, "atan2f")) { return specF32Atan2f(); }
    if (std.mem.eql(u8, name, "atanhf")) { return specF32Atanhf(); }
    if (std.mem.eql(u8, name, "cbrtf")) { return specF32Cbrtf(); }
    if (std.mem.eql(u8, name, "ceilf")) { return specF32Ceilf(); }
    if (std.mem.eql(u8, name, "copysignf")) { return specF32Copysignf(); }
    if (std.mem.eql(u8, name, "cosf")) { return specF32Cosf(); }
    if (std.mem.eql(u8, name, "coshf")) { return specF32Coshf(); }
    if (std.mem.eql(u8, name, "erff")) { return specF32Erff(); }
    if (std.mem.eql(u8, name, "erfcf")) { return specF32Erfcf(); }
    if (std.mem.eql(u8, name, "expf")) { return specF32Expf(); }
    if (std.mem.eql(u8, name, "exp2f")) { return specF32Exp2f(); }
    if (std.mem.eql(u8, name, "exp10f")) { return specF32Exp10f(); }
    if (std.mem.eql(u8, name, "expm1f")) { return specF32Expm1f(); }
    if (std.mem.eql(u8, name, "fabsf")) { return specF32Fabsf(); }
    if (std.mem.eql(u8, name, "fdimf")) { return specF32Fdimf(); }
    if (std.mem.eql(u8, name, "floorf")) { return specF32Floorf(); }
    if (std.mem.eql(u8, name, "fmaf")) { return specF32Fmaf(); }
    if (std.mem.eql(u8, name, "fmaxf")) { return specF32Fmaxf(); }
    if (std.mem.eql(u8, name, "fminf")) { return specF32Fminf(); }
    if (std.mem.eql(u8, name, "fmaximumf")) { return specF32Fmaximumf(); }
    if (std.mem.eql(u8, name, "fminimumf")) { return specF32Fminimumf(); }
    if (std.mem.eql(u8, name, "fmodf")) { return specF32Fmodf(); }
    if (std.mem.eql(u8, name, "frexpf")) { return specF32Frexpf(); }
    if (std.mem.eql(u8, name, "hypotf")) { return specF32Hypotf(); }
    if (std.mem.eql(u8, name, "ilogbf")) { return specF32Ilogbf(); }
    if (std.mem.eql(u8, name, "j0f")) { return specF32J0f(); }
    if (std.mem.eql(u8, name, "j1f")) { return specF32J1f(); }
    if (std.mem.eql(u8, name, "jnf")) { return specF32Jnf(); }
    if (std.mem.eql(u8, name, "ldexpf")) { return specF32Ldexpf(); }
    if (std.mem.eql(u8, name, "lgammaf")) { return specF32Lgammaf(); }
    if (std.mem.eql(u8, name, "lgamma_rf")) { return specF32LgammaRf(); }
    if (std.mem.eql(u8, name, "logf")) { return specF32Logf(); }
    if (std.mem.eql(u8, name, "log1pf")) { return specF32Log1pf(); }
    if (std.mem.eql(u8, name, "log2f")) { return specF32Log2f(); }
    if (std.mem.eql(u8, name, "log10f")) { return specF32Log10f(); }
    if (std.mem.eql(u8, name, "modff")) { return specF32Modff(); }
    if (std.mem.eql(u8, name, "nextafterf")) { return specF32Nextafterf(); }
    if (std.mem.eql(u8, name, "powf")) { return specF32Powf(); }
    if (std.mem.eql(u8, name, "remainderf")) { return specF32Remainderf(); }
    if (std.mem.eql(u8, name, "remquof")) { return specF32Remquof(); }
    if (std.mem.eql(u8, name, "rintf")) { return specF32Rintf(); }
    if (std.mem.eql(u8, name, "roundf")) { return specF32Roundf(); }
    if (std.mem.eql(u8, name, "roundevenf")) { return specF32Roundevenf(); }
    if (std.mem.eql(u8, name, "scalbnf")) { return specF32Scalbnf(); }
    if (std.mem.eql(u8, name, "sinf")) { return specF32Sinf(); }
    if (std.mem.eql(u8, name, "sincosf")) { return specF32Sincosf(); }
    if (std.mem.eql(u8, name, "sinhf")) { return specF32Sinhf(); }
    if (std.mem.eql(u8, name, "sqrtf")) { return specF32Sqrtf(); }
    if (std.mem.eql(u8, name, "tanf")) { return specF32Tanf(); }
    if (std.mem.eql(u8, name, "tanhf")) { return specF32Tanhf(); }
    if (std.mem.eql(u8, name, "tgammaf")) { return specF32Tgammaf(); }
    if (std.mem.eql(u8, name, "truncf")) { return specF32Truncf(); }
    if (std.mem.eql(u8, name, "y0f")) { return specF32Y0f(); }
    if (std.mem.eql(u8, name, "y1f")) { return specF32Y1f(); }
    if (std.mem.eql(u8, name, "ynf")) { return specF32Ynf(); }
    return null;
}
