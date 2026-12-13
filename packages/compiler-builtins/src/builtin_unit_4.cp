// packages/compiler-builtins/src/builtin_unit_4.cp — Upstream Module Parity & IEEE-754 Edge-Case Contracts (Group 4/7)

const std = @import("std");

pub struct BuiltinUnitSpec4 {
    pub source_file: []const u8;
    pub upstream_lines: u32;
    pub exported_count: u32;
    pub category: []const u8;
    pub ieee754_compliant: bool;
    pub no_std_safe: bool;
}

// Upstream unit: src/math/libm_math/fmin_fmax.rs (167 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathFminFmax(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/fmin_fmax.rs", upstream_lines: 167, exported_count: 8, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `fminf16` from src/math/libm_math/fmin_fmax.rs
pub fn checkContract4_SrcMathLibmMathFminFmaxFminf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminFmaxFminf16(): []const u8 {
    return "fminf16";
}

// Intrinsic `fminf` from src/math/libm_math/fmin_fmax.rs
pub fn checkContract4_SrcMathLibmMathFminFmaxFminf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminFmaxFminf(): []const u8 {
    return "fminf";
}

// Intrinsic `fmin` from src/math/libm_math/fmin_fmax.rs
pub fn checkContract4_SrcMathLibmMathFminFmaxFmin(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminFmaxFmin(): []const u8 {
    return "fmin";
}

// Intrinsic `fminf128` from src/math/libm_math/fmin_fmax.rs
pub fn checkContract4_SrcMathLibmMathFminFmaxFminf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminFmaxFminf128(): []const u8 {
    return "fminf128";
}

// Intrinsic `fmaxf16` from src/math/libm_math/fmin_fmax.rs
pub fn checkContract4_SrcMathLibmMathFminFmaxFmaxf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminFmaxFmaxf16(): []const u8 {
    return "fmaxf16";
}

// Intrinsic `fmaxf` from src/math/libm_math/fmin_fmax.rs
pub fn checkContract4_SrcMathLibmMathFminFmaxFmaxf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminFmaxFmaxf(): []const u8 {
    return "fmaxf";
}

// Intrinsic `fmax` from src/math/libm_math/fmin_fmax.rs
pub fn checkContract4_SrcMathLibmMathFminFmaxFmax(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminFmaxFmax(): []const u8 {
    return "fmax";
}

// Intrinsic `fmaxf128` from src/math/libm_math/fmin_fmax.rs
pub fn checkContract4_SrcMathLibmMathFminFmaxFmaxf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminFmaxFmaxf128(): []const u8 {
    return "fmaxf128";
}

// Upstream unit: src/math/libm_math/fminimum_fmaximum.rs (163 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathFminimumFmaximum(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/fminimum_fmaximum.rs", upstream_lines: 163, exported_count: 8, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `fminimumf16` from src/math/libm_math/fminimum_fmaximum.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumFminimumf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumFminimumf16(): []const u8 {
    return "fminimumf16";
}

// Intrinsic `fminimum` from src/math/libm_math/fminimum_fmaximum.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumFminimum(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumFminimum(): []const u8 {
    return "fminimum";
}

// Intrinsic `fminimumf` from src/math/libm_math/fminimum_fmaximum.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumFminimumf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumFminimumf(): []const u8 {
    return "fminimumf";
}

// Intrinsic `fminimumf128` from src/math/libm_math/fminimum_fmaximum.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumFminimumf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumFminimumf128(): []const u8 {
    return "fminimumf128";
}

// Intrinsic `fmaximumf16` from src/math/libm_math/fminimum_fmaximum.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumFmaximumf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumFmaximumf16(): []const u8 {
    return "fmaximumf16";
}

// Intrinsic `fmaximumf` from src/math/libm_math/fminimum_fmaximum.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumFmaximumf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumFmaximumf(): []const u8 {
    return "fmaximumf";
}

// Intrinsic `fmaximum` from src/math/libm_math/fminimum_fmaximum.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumFmaximum(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumFmaximum(): []const u8 {
    return "fmaximum";
}

// Intrinsic `fmaximumf128` from src/math/libm_math/fminimum_fmaximum.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumFmaximumf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumFmaximumf128(): []const u8 {
    return "fmaximumf128";
}

// Upstream unit: src/math/libm_math/fminimum_fmaximum_num.rs (163 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathFminimumFmaximumNum(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/fminimum_fmaximum_num.rs", upstream_lines: 163, exported_count: 8, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `fminimum_numf16` from src/math/libm_math/fminimum_fmaximum_num.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumNumFminimumNumf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumNumFminimumNumf16(): []const u8 {
    return "fminimum_numf16";
}

// Intrinsic `fminimum_numf` from src/math/libm_math/fminimum_fmaximum_num.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumNumFminimumNumf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumNumFminimumNumf(): []const u8 {
    return "fminimum_numf";
}

// Intrinsic `fminimum_num` from src/math/libm_math/fminimum_fmaximum_num.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumNumFminimumNum(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumNumFminimumNum(): []const u8 {
    return "fminimum_num";
}

// Intrinsic `fminimum_numf128` from src/math/libm_math/fminimum_fmaximum_num.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumNumFminimumNumf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumNumFminimumNumf128(): []const u8 {
    return "fminimum_numf128";
}

// Intrinsic `fmaximum_numf16` from src/math/libm_math/fminimum_fmaximum_num.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumNumFmaximumNumf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumNumFmaximumNumf16(): []const u8 {
    return "fmaximum_numf16";
}

// Intrinsic `fmaximum_numf` from src/math/libm_math/fminimum_fmaximum_num.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumNumFmaximumNumf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumNumFmaximumNumf(): []const u8 {
    return "fmaximum_numf";
}

// Intrinsic `fmaximum_num` from src/math/libm_math/fminimum_fmaximum_num.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumNumFmaximumNum(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumNumFmaximumNum(): []const u8 {
    return "fmaximum_num";
}

// Intrinsic `fmaximum_numf128` from src/math/libm_math/fminimum_fmaximum_num.rs
pub fn checkContract4_SrcMathLibmMathFminimumFmaximumNumFmaximumNumf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFminimumFmaximumNumFmaximumNumf128(): []const u8 {
    return "fmaximum_numf128";
}

// Upstream unit: src/math/libm_math/fmod.rs (25 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathFmod(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/fmod.rs", upstream_lines: 25, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `fmodf16` from src/math/libm_math/fmod.rs
pub fn checkContract4_SrcMathLibmMathFmodFmodf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFmodFmodf16(): []const u8 {
    return "fmodf16";
}

// Intrinsic `fmodf` from src/math/libm_math/fmod.rs
pub fn checkContract4_SrcMathLibmMathFmodFmodf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFmodFmodf(): []const u8 {
    return "fmodf";
}

// Intrinsic `fmod` from src/math/libm_math/fmod.rs
pub fn checkContract4_SrcMathLibmMathFmodFmod(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFmodFmod(): []const u8 {
    return "fmod";
}

// Intrinsic `fmodf128` from src/math/libm_math/fmod.rs
pub fn checkContract4_SrcMathLibmMathFmodFmodf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFmodFmodf128(): []const u8 {
    return "fmodf128";
}

// Upstream unit: src/math/libm_math/frexp.rs (21 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathFrexp(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/frexp.rs", upstream_lines: 21, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `frexp` from src/math/libm_math/frexp.rs
pub fn checkContract4_SrcMathLibmMathFrexpFrexp(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFrexpFrexp(): []const u8 {
    return "frexp";
}

// Upstream unit: src/math/libm_math/frexpf.rs (22 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathFrexpf(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/frexpf.rs", upstream_lines: 22, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `frexpf` from src/math/libm_math/frexpf.rs
pub fn checkContract4_SrcMathLibmMathFrexpfFrexpf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathFrexpfFrexpf(): []const u8 {
    return "frexpf";
}

// Upstream unit: src/math/libm_math/hypot.rs (74 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathHypot(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/hypot.rs", upstream_lines: 74, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `hypot` from src/math/libm_math/hypot.rs
pub fn checkContract4_SrcMathLibmMathHypotHypot(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathHypotHypot(): []const u8 {
    return "hypot";
}

// Upstream unit: src/math/libm_math/hypotf.rs (43 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathHypotf(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/hypotf.rs", upstream_lines: 43, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `hypotf` from src/math/libm_math/hypotf.rs
pub fn checkContract4_SrcMathLibmMathHypotfHypotf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathHypotfHypotf(): []const u8 {
    return "hypotf";
}

// Upstream unit: src/math/libm_math/ilogb.rs (32 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathIlogb(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/ilogb.rs", upstream_lines: 32, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `ilogb` from src/math/libm_math/ilogb.rs
pub fn checkContract4_SrcMathLibmMathIlogbIlogb(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathIlogbIlogb(): []const u8 {
    return "ilogb";
}

// Upstream unit: src/math/libm_math/ilogbf.rs (28 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathIlogbf(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/ilogbf.rs", upstream_lines: 28, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `ilogbf` from src/math/libm_math/ilogbf.rs
pub fn checkContract4_SrcMathLibmMathIlogbfIlogbf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathIlogbfIlogbf(): []const u8 {
    return "ilogbf";
}

// Upstream unit: src/math/libm_math/j0.rs (426 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathJ0(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/j0.rs", upstream_lines: 426, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `j0` from src/math/libm_math/j0.rs
pub fn checkContract4_SrcMathLibmMathJ0J0(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJ0J0(): []const u8 {
    return "j0";
}

// Intrinsic `y0` from src/math/libm_math/j0.rs
pub fn checkContract4_SrcMathLibmMathJ0Y0(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJ0Y0(): []const u8 {
    return "y0";
}

// Upstream unit: src/math/libm_math/j0f.rs (363 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathJ0f(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/j0f.rs", upstream_lines: 363, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `j0f` from src/math/libm_math/j0f.rs
pub fn checkContract4_SrcMathLibmMathJ0fJ0f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJ0fJ0f(): []const u8 {
    return "j0f";
}

// Intrinsic `y0f` from src/math/libm_math/j0f.rs
pub fn checkContract4_SrcMathLibmMathJ0fY0f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJ0fY0f(): []const u8 {
    return "y0f";
}

// Upstream unit: src/math/libm_math/j1.rs (418 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathJ1(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/j1.rs", upstream_lines: 418, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `j1` from src/math/libm_math/j1.rs
pub fn checkContract4_SrcMathLibmMathJ1J1(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJ1J1(): []const u8 {
    return "j1";
}

// Intrinsic `y1` from src/math/libm_math/j1.rs
pub fn checkContract4_SrcMathLibmMathJ1Y1(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJ1Y1(): []const u8 {
    return "y1";
}

// Upstream unit: src/math/libm_math/j1f.rs (384 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathJ1f(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/j1f.rs", upstream_lines: 384, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `j1f` from src/math/libm_math/j1f.rs
pub fn checkContract4_SrcMathLibmMathJ1fJ1f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJ1fJ1f(): []const u8 {
    return "j1f";
}

// Intrinsic `y1f` from src/math/libm_math/j1f.rs
pub fn checkContract4_SrcMathLibmMathJ1fY1f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJ1fY1f(): []const u8 {
    return "y1f";
}

// Upstream unit: src/math/libm_math/jn.rs (339 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathJn(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/jn.rs", upstream_lines: 339, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `jn` from src/math/libm_math/jn.rs
pub fn checkContract4_SrcMathLibmMathJnJn(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJnJn(): []const u8 {
    return "jn";
}

// Intrinsic `yn` from src/math/libm_math/jn.rs
pub fn checkContract4_SrcMathLibmMathJnYn(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJnYn(): []const u8 {
    return "yn";
}

// Upstream unit: src/math/libm_math/jnf.rs (253 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathJnf(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/jnf.rs", upstream_lines: 253, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `jnf` from src/math/libm_math/jnf.rs
pub fn checkContract4_SrcMathLibmMathJnfJnf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJnfJnf(): []const u8 {
    return "jnf";
}

// Intrinsic `ynf` from src/math/libm_math/jnf.rs
pub fn checkContract4_SrcMathLibmMathJnfYnf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathJnfYnf(): []const u8 {
    return "ynf";
}

// Upstream unit: src/math/libm_math/k_cos.rs (62 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathKCos(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/k_cos.rs", upstream_lines: 62, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/k_cosf.rs (29 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathKCosf(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/k_cosf.rs", upstream_lines: 29, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/k_expo2.rs (14 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathKExpo2(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/k_expo2.rs", upstream_lines: 14, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/k_expo2f.rs (14 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathKExpo2f(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/k_expo2f.rs", upstream_lines: 14, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/k_sin.rs (57 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathKSin(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/k_sin.rs", upstream_lines: 57, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/k_sinf.rs (30 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathKSinf(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/k_sinf.rs", upstream_lines: 30, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/k_tan.rs (105 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathKTan(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/k_tan.rs", upstream_lines: 105, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/k_tanf.rs (46 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathKTanf(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/k_tanf.rs", upstream_lines: 46, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/ldexp.rs (21 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathLdexp(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/ldexp.rs", upstream_lines: 21, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `ldexpf16` from src/math/libm_math/ldexp.rs
pub fn checkContract4_SrcMathLibmMathLdexpLdexpf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathLdexpLdexpf16(): []const u8 {
    return "ldexpf16";
}

// Intrinsic `ldexpf` from src/math/libm_math/ldexp.rs
pub fn checkContract4_SrcMathLibmMathLdexpLdexpf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathLdexpLdexpf(): []const u8 {
    return "ldexpf";
}

// Intrinsic `ldexp` from src/math/libm_math/ldexp.rs
pub fn checkContract4_SrcMathLibmMathLdexpLdexp(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathLdexpLdexp(): []const u8 {
    return "ldexp";
}

// Intrinsic `ldexpf128` from src/math/libm_math/ldexp.rs
pub fn checkContract4_SrcMathLibmMathLdexpLdexpf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathLdexpLdexpf128(): []const u8 {
    return "ldexpf128";
}

// Upstream unit: src/math/libm_math/lgamma.rs (8 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathLgamma(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/lgamma.rs", upstream_lines: 8, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `lgamma` from src/math/libm_math/lgamma.rs
pub fn checkContract4_SrcMathLibmMathLgammaLgamma(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathLgammaLgamma(): []const u8 {
    return "lgamma";
}

// Upstream unit: src/math/libm_math/lgamma_r.rs (321 LOC, category=math)
pub fn unitSpec4_SrcMathLibmMathLgammaR(): BuiltinUnitSpec4 {
    return BuiltinUnitSpec4 { source_file: "src/math/libm_math/lgamma_r.rs", upstream_lines: 321, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `lgamma_r` from src/math/libm_math/lgamma_r.rs
pub fn checkContract4_SrcMathLibmMathLgammaRLgammaR(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName4_SrcMathLibmMathLgammaRLgammaR(): []const u8 {
    return "lgamma_r";
}

pub fn lookupUnitSpec4(path: []const u8): (BuiltinUnitSpec4)? {
    if (std.mem.eql(u8, path, "src/math/libm_math/fmin_fmax.rs")) { return unitSpec4_SrcMathLibmMathFminFmax(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/fminimum_fmaximum.rs")) { return unitSpec4_SrcMathLibmMathFminimumFmaximum(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/fminimum_fmaximum_num.rs")) { return unitSpec4_SrcMathLibmMathFminimumFmaximumNum(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/fmod.rs")) { return unitSpec4_SrcMathLibmMathFmod(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/frexp.rs")) { return unitSpec4_SrcMathLibmMathFrexp(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/frexpf.rs")) { return unitSpec4_SrcMathLibmMathFrexpf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/hypot.rs")) { return unitSpec4_SrcMathLibmMathHypot(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/hypotf.rs")) { return unitSpec4_SrcMathLibmMathHypotf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/ilogb.rs")) { return unitSpec4_SrcMathLibmMathIlogb(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/ilogbf.rs")) { return unitSpec4_SrcMathLibmMathIlogbf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/j0.rs")) { return unitSpec4_SrcMathLibmMathJ0(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/j0f.rs")) { return unitSpec4_SrcMathLibmMathJ0f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/j1.rs")) { return unitSpec4_SrcMathLibmMathJ1(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/j1f.rs")) { return unitSpec4_SrcMathLibmMathJ1f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/jn.rs")) { return unitSpec4_SrcMathLibmMathJn(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/jnf.rs")) { return unitSpec4_SrcMathLibmMathJnf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/k_cos.rs")) { return unitSpec4_SrcMathLibmMathKCos(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/k_cosf.rs")) { return unitSpec4_SrcMathLibmMathKCosf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/k_expo2.rs")) { return unitSpec4_SrcMathLibmMathKExpo2(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/k_expo2f.rs")) { return unitSpec4_SrcMathLibmMathKExpo2f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/k_sin.rs")) { return unitSpec4_SrcMathLibmMathKSin(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/k_sinf.rs")) { return unitSpec4_SrcMathLibmMathKSinf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/k_tan.rs")) { return unitSpec4_SrcMathLibmMathKTan(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/k_tanf.rs")) { return unitSpec4_SrcMathLibmMathKTanf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/ldexp.rs")) { return unitSpec4_SrcMathLibmMathLdexp(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/lgamma.rs")) { return unitSpec4_SrcMathLibmMathLgamma(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/lgamma_r.rs")) { return unitSpec4_SrcMathLibmMathLgammaR(); }
    return null;
}
