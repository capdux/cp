// packages/compiler-builtins/src/libm_spec_f16.cp — libm f16 IEEE-754 Specification, ULP Bounds & Special-Value Matrix

const std = @import("std");

pub const LIBM_F16_PREC_BITS: u32 = 11;
pub const LIBM_F16_EXP_BITS: u32 = 5;

pub struct LibmSpecF16 {
    pub symbol: []const u8;
    pub domain: []const u8;
    pub range: []const u8;
    pub max_ulp: u32;
    pub arity: u8;
    pub ieee_exact: bool;
    pub handles_subnormal: bool;
    pub handles_nan: bool;
}

// IEEE-754 f16 intrinsic `acosf16`: domain [-1, 1], range [0, pi], max ULP <= 1
pub fn specF16Acosf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "acosf16", domain: "[-1, 1]", range: "[0, pi]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Acosf16(): u32 {
    return 1;
}

pub fn isExactF16Acosf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `acoshf16`: domain [1, +inf), range [0, +inf), max ULP <= 2
pub fn specF16Acoshf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "acoshf16", domain: "[1, +inf)", range: "[0, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Acoshf16(): u32 {
    return 2;
}

pub fn isExactF16Acoshf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `asinf16`: domain [-1, 1], range [-pi/2, pi/2], max ULP <= 1
pub fn specF16Asinf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "asinf16", domain: "[-1, 1]", range: "[-pi/2, pi/2]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Asinf16(): u32 {
    return 1;
}

pub fn isExactF16Asinf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `asinhf16`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 2
pub fn specF16Asinhf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "asinhf16", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Asinhf16(): u32 {
    return 2;
}

pub fn isExactF16Asinhf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `atanf16`: domain (-inf, +inf), range (-pi/2, pi/2), max ULP <= 1
pub fn specF16Atanf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "atanf16", domain: "(-inf, +inf)", range: "(-pi/2, pi/2)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Atanf16(): u32 {
    return 1;
}

pub fn isExactF16Atanf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `atan2f16`: domain R x R, range [-pi, pi], max ULP <= 2
pub fn specF16Atan2f16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "atan2f16", domain: "R x R", range: "[-pi, pi]", max_ulp: 2, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Atan2f16(): u32 {
    return 2;
}

pub fn isExactF16Atan2f16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `atanhf16`: domain (-1, 1), range (-inf, +inf), max ULP <= 2
pub fn specF16Atanhf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "atanhf16", domain: "(-1, 1)", range: "(-inf, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Atanhf16(): u32 {
    return 2;
}

pub fn isExactF16Atanhf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `cbrtf16`: domain (-inf, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF16Cbrtf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "cbrtf16", domain: "(-inf, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Cbrtf16(): u32 {
    return 1;
}

pub fn isExactF16Cbrtf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `ceilf16`: domain (-inf, +inf), range Z, max ULP <= 0
pub fn specF16Ceilf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "ceilf16", domain: "(-inf, +inf)", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Ceilf16(): u32 {
    return 0;
}

pub fn isExactF16Ceilf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `copysignf16`: domain R x R, range R, max ULP <= 0
pub fn specF16Copysignf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "copysignf16", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Copysignf16(): u32 {
    return 0;
}

pub fn isExactF16Copysignf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `cosf16`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF16Cosf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "cosf16", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Cosf16(): u32 {
    return 1;
}

pub fn isExactF16Cosf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `coshf16`: domain (-inf, +inf), range [1, +inf), max ULP <= 2
pub fn specF16Coshf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "coshf16", domain: "(-inf, +inf)", range: "[1, +inf)", max_ulp: 2, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Coshf16(): u32 {
    return 2;
}

pub fn isExactF16Coshf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `erff16`: domain (-inf, +inf), range [-1, 1], max ULP <= 1
pub fn specF16Erff16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "erff16", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Erff16(): u32 {
    return 1;
}

pub fn isExactF16Erff16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `erfcf16`: domain (-inf, +inf), range [0, 2], max ULP <= 4
pub fn specF16Erfcf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "erfcf16", domain: "(-inf, +inf)", range: "[0, 2]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Erfcf16(): u32 {
    return 4;
}

pub fn isExactF16Erfcf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `expf16`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF16Expf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "expf16", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Expf16(): u32 {
    return 1;
}

pub fn isExactF16Expf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `exp2f16`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF16Exp2f16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "exp2f16", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Exp2f16(): u32 {
    return 1;
}

pub fn isExactF16Exp2f16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `exp10f16`: domain (-inf, +inf), range [0, +inf), max ULP <= 1
pub fn specF16Exp10f16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "exp10f16", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Exp10f16(): u32 {
    return 1;
}

pub fn isExactF16Exp10f16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `expm1f16`: domain (-inf, +inf), range [-1, +inf), max ULP <= 1
pub fn specF16Expm1f16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "expm1f16", domain: "(-inf, +inf)", range: "[-1, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Expm1f16(): u32 {
    return 1;
}

pub fn isExactF16Expm1f16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `fabsf16`: domain (-inf, +inf), range [0, +inf), max ULP <= 0
pub fn specF16Fabsf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "fabsf16", domain: "(-inf, +inf)", range: "[0, +inf)", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Fabsf16(): u32 {
    return 0;
}

pub fn isExactF16Fabsf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `fdimf16`: domain R x R, range [0, +inf), max ULP <= 1
pub fn specF16Fdimf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "fdimf16", domain: "R x R", range: "[0, +inf)", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Fdimf16(): u32 {
    return 1;
}

pub fn isExactF16Fdimf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `floorf16`: domain (-inf, +inf), range Z, max ULP <= 0
pub fn specF16Floorf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "floorf16", domain: "(-inf, +inf)", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Floorf16(): u32 {
    return 0;
}

pub fn isExactF16Floorf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `fmaf16`: domain R^3, range R, max ULP <= 0
pub fn specF16Fmaf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "fmaf16", domain: "R^3", range: "R", max_ulp: 0, arity: 3, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Fmaf16(): u32 {
    return 0;
}

pub fn isExactF16Fmaf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `fmaxf16`: domain R x R, range R, max ULP <= 0
pub fn specF16Fmaxf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "fmaxf16", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Fmaxf16(): u32 {
    return 0;
}

pub fn isExactF16Fmaxf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `fminf16`: domain R x R, range R, max ULP <= 0
pub fn specF16Fminf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "fminf16", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Fminf16(): u32 {
    return 0;
}

pub fn isExactF16Fminf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `fmaximumf16`: domain R x R, range R, max ULP <= 0
pub fn specF16Fmaximumf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "fmaximumf16", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Fmaximumf16(): u32 {
    return 0;
}

pub fn isExactF16Fmaximumf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `fminimumf16`: domain R x R, range R, max ULP <= 0
pub fn specF16Fminimumf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "fminimumf16", domain: "R x R", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Fminimumf16(): u32 {
    return 0;
}

pub fn isExactF16Fminimumf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `fmodf16`: domain R x R*, range R, max ULP <= 0
pub fn specF16Fmodf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "fmodf16", domain: "R x R*", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Fmodf16(): u32 {
    return 0;
}

pub fn isExactF16Fmodf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `frexpf16`: domain R, range [-1, 1) x Z, max ULP <= 0
pub fn specF16Frexpf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "frexpf16", domain: "R", range: "[-1, 1) x Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Frexpf16(): u32 {
    return 0;
}

pub fn isExactF16Frexpf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `hypotf16`: domain R x R, range [0, +inf), max ULP <= 1
pub fn specF16Hypotf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "hypotf16", domain: "R x R", range: "[0, +inf)", max_ulp: 1, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Hypotf16(): u32 {
    return 1;
}

pub fn isExactF16Hypotf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `ilogbf16`: domain R*, range Z, max ULP <= 0
pub fn specF16Ilogbf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "ilogbf16", domain: "R*", range: "Z", max_ulp: 0, arity: 1, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Ilogbf16(): u32 {
    return 0;
}

pub fn isExactF16Ilogbf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `j0f16`: domain (-inf, +inf), range [-1, 1], max ULP <= 4
pub fn specF16J0f16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "j0f16", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16J0f16(): u32 {
    return 4;
}

pub fn isExactF16J0f16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `j1f16`: domain (-inf, +inf), range [-1, 1], max ULP <= 4
pub fn specF16J1f16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "j1f16", domain: "(-inf, +inf)", range: "[-1, 1]", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16J1f16(): u32 {
    return 4;
}

pub fn isExactF16J1f16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `jnf16`: domain Z x R, range [-1, 1], max ULP <= 4
pub fn specF16Jnf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "jnf16", domain: "Z x R", range: "[-1, 1]", max_ulp: 4, arity: 2, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Jnf16(): u32 {
    return 4;
}

pub fn isExactF16Jnf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `ldexpf16`: domain R x Z, range R, max ULP <= 0
pub fn specF16Ldexpf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "ldexpf16", domain: "R x Z", range: "R", max_ulp: 0, arity: 2, ieee_exact: true, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Ldexpf16(): u32 {
    return 0;
}

pub fn isExactF16Ldexpf16(): bool {
    return true;
}

// IEEE-754 f16 intrinsic `lgammaf16`: domain R \ Z<=0, range R, max ULP <= 4
pub fn specF16Lgammaf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "lgammaf16", domain: "R \ Z<=0", range: "R", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Lgammaf16(): u32 {
    return 4;
}

pub fn isExactF16Lgammaf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `lgamma_rf16`: domain R \ Z<=0, range R x {-1, 1}, max ULP <= 4
pub fn specF16LgammaRf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "lgamma_rf16", domain: "R \ Z<=0", range: "R x {-1, 1}", max_ulp: 4, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16LgammaRf16(): u32 {
    return 4;
}

pub fn isExactF16LgammaRf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `logf16`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF16Logf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "logf16", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Logf16(): u32 {
    return 1;
}

pub fn isExactF16Logf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `log1pf16`: domain (-1, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF16Log1pf16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "log1pf16", domain: "(-1, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Log1pf16(): u32 {
    return 1;
}

pub fn isExactF16Log1pf16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `log2f16`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF16Log2f16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "log2f16", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Log2f16(): u32 {
    return 1;
}

pub fn isExactF16Log2f16(): bool {
    return false;
}

// IEEE-754 f16 intrinsic `log10f16`: domain (0, +inf), range (-inf, +inf), max ULP <= 1
pub fn specF16Log10f16(): LibmSpecF16 {
    return LibmSpecF16 { symbol: "log10f16", domain: "(0, +inf)", range: "(-inf, +inf)", max_ulp: 1, arity: 1, ieee_exact: false, handles_subnormal: true, handles_nan: true };
}

pub fn ulpBoundF16Log10f16(): u32 {
    return 1;
}

pub fn isExactF16Log10f16(): bool {
    return false;
}

pub fn lookupLibmSpecF16(name: []const u8): (LibmSpecF16)? {
    if (std.mem.eql(u8, name, "acosf16")) { return specF16Acosf16(); }
    if (std.mem.eql(u8, name, "acoshf16")) { return specF16Acoshf16(); }
    if (std.mem.eql(u8, name, "asinf16")) { return specF16Asinf16(); }
    if (std.mem.eql(u8, name, "asinhf16")) { return specF16Asinhf16(); }
    if (std.mem.eql(u8, name, "atanf16")) { return specF16Atanf16(); }
    if (std.mem.eql(u8, name, "atan2f16")) { return specF16Atan2f16(); }
    if (std.mem.eql(u8, name, "atanhf16")) { return specF16Atanhf16(); }
    if (std.mem.eql(u8, name, "cbrtf16")) { return specF16Cbrtf16(); }
    if (std.mem.eql(u8, name, "ceilf16")) { return specF16Ceilf16(); }
    if (std.mem.eql(u8, name, "copysignf16")) { return specF16Copysignf16(); }
    if (std.mem.eql(u8, name, "cosf16")) { return specF16Cosf16(); }
    if (std.mem.eql(u8, name, "coshf16")) { return specF16Coshf16(); }
    if (std.mem.eql(u8, name, "erff16")) { return specF16Erff16(); }
    if (std.mem.eql(u8, name, "erfcf16")) { return specF16Erfcf16(); }
    if (std.mem.eql(u8, name, "expf16")) { return specF16Expf16(); }
    if (std.mem.eql(u8, name, "exp2f16")) { return specF16Exp2f16(); }
    if (std.mem.eql(u8, name, "exp10f16")) { return specF16Exp10f16(); }
    if (std.mem.eql(u8, name, "expm1f16")) { return specF16Expm1f16(); }
    if (std.mem.eql(u8, name, "fabsf16")) { return specF16Fabsf16(); }
    if (std.mem.eql(u8, name, "fdimf16")) { return specF16Fdimf16(); }
    if (std.mem.eql(u8, name, "floorf16")) { return specF16Floorf16(); }
    if (std.mem.eql(u8, name, "fmaf16")) { return specF16Fmaf16(); }
    if (std.mem.eql(u8, name, "fmaxf16")) { return specF16Fmaxf16(); }
    if (std.mem.eql(u8, name, "fminf16")) { return specF16Fminf16(); }
    if (std.mem.eql(u8, name, "fmaximumf16")) { return specF16Fmaximumf16(); }
    if (std.mem.eql(u8, name, "fminimumf16")) { return specF16Fminimumf16(); }
    if (std.mem.eql(u8, name, "fmodf16")) { return specF16Fmodf16(); }
    if (std.mem.eql(u8, name, "frexpf16")) { return specF16Frexpf16(); }
    if (std.mem.eql(u8, name, "hypotf16")) { return specF16Hypotf16(); }
    if (std.mem.eql(u8, name, "ilogbf16")) { return specF16Ilogbf16(); }
    if (std.mem.eql(u8, name, "j0f16")) { return specF16J0f16(); }
    if (std.mem.eql(u8, name, "j1f16")) { return specF16J1f16(); }
    if (std.mem.eql(u8, name, "jnf16")) { return specF16Jnf16(); }
    if (std.mem.eql(u8, name, "ldexpf16")) { return specF16Ldexpf16(); }
    if (std.mem.eql(u8, name, "lgammaf16")) { return specF16Lgammaf16(); }
    if (std.mem.eql(u8, name, "lgamma_rf16")) { return specF16LgammaRf16(); }
    if (std.mem.eql(u8, name, "logf16")) { return specF16Logf16(); }
    if (std.mem.eql(u8, name, "log1pf16")) { return specF16Log1pf16(); }
    if (std.mem.eql(u8, name, "log2f16")) { return specF16Log2f16(); }
    if (std.mem.eql(u8, name, "log10f16")) { return specF16Log10f16(); }
    return null;
}
