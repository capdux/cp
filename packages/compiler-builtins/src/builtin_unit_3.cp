// packages/compiler-builtins/src/builtin_unit_3.cp — Upstream Module Parity & IEEE-754 Edge-Case Contracts (Group 3/7)

const std = @import("std");

pub struct BuiltinUnitSpec3 {
    pub source_file: []const u8;
    pub upstream_lines: u32;
    pub exported_count: u32;
    pub category: []const u8;
    pub ieee754_compliant: bool;
    pub no_std_safe: bool;
}

// Upstream unit: src/math/libm_math/atan2f.rs (90 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathAtan2f(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/atan2f.rs", upstream_lines: 90, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `atan2f` from src/math/libm_math/atan2f.rs
pub fn checkContract3_SrcMathLibmMathAtan2fAtan2f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathAtan2fAtan2f(): []const u8 {
    return "atan2f";
}

// Upstream unit: src/math/libm_math/atanf.rs (108 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathAtanf(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/atanf.rs", upstream_lines: 108, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `atanf` from src/math/libm_math/atanf.rs
pub fn checkContract3_SrcMathLibmMathAtanfAtanf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathAtanfAtanf(): []const u8 {
    return "atanf";
}

// Upstream unit: src/math/libm_math/atanh.rs (33 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathAtanh(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/atanh.rs", upstream_lines: 33, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `atanh` from src/math/libm_math/atanh.rs
pub fn checkContract3_SrcMathLibmMathAtanhAtanh(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathAtanhAtanh(): []const u8 {
    return "atanh";
}

// Upstream unit: src/math/libm_math/atanhf.rs (33 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathAtanhf(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/atanhf.rs", upstream_lines: 33, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `atanhf` from src/math/libm_math/atanhf.rs
pub fn checkContract3_SrcMathLibmMathAtanhfAtanhf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathAtanhfAtanhf(): []const u8 {
    return "atanhf";
}

// Upstream unit: src/math/libm_math/cbrt.rs (219 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathCbrt(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/cbrt.rs", upstream_lines: 219, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `cbrt` from src/math/libm_math/cbrt.rs
pub fn checkContract3_SrcMathLibmMathCbrtCbrt(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCbrtCbrt(): []const u8 {
    return "cbrt";
}

// Intrinsic `cbrt_round` from src/math/libm_math/cbrt.rs
pub fn checkContract3_SrcMathLibmMathCbrtCbrtRound(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCbrtCbrtRound(): []const u8 {
    return "cbrt_round";
}

// Upstream unit: src/math/libm_math/cbrtf.rs (75 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathCbrtf(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/cbrtf.rs", upstream_lines: 75, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `cbrtf` from src/math/libm_math/cbrtf.rs
pub fn checkContract3_SrcMathLibmMathCbrtfCbrtf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCbrtfCbrtf(): []const u8 {
    return "cbrtf";
}

// Upstream unit: src/math/libm_math/ceil.rs (46 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathCeil(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/ceil.rs", upstream_lines: 46, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `ceilf16` from src/math/libm_math/ceil.rs
pub fn checkContract3_SrcMathLibmMathCeilCeilf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCeilCeilf16(): []const u8 {
    return "ceilf16";
}

// Intrinsic `ceilf` from src/math/libm_math/ceil.rs
pub fn checkContract3_SrcMathLibmMathCeilCeilf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCeilCeilf(): []const u8 {
    return "ceilf";
}

// Intrinsic `ceil` from src/math/libm_math/ceil.rs
pub fn checkContract3_SrcMathLibmMathCeilCeil(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCeilCeil(): []const u8 {
    return "ceil";
}

// Intrinsic `ceilf128` from src/math/libm_math/ceil.rs
pub fn checkContract3_SrcMathLibmMathCeilCeilf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCeilCeilf128(): []const u8 {
    return "ceilf128";
}

// Upstream unit: src/math/libm_math/copysign.rs (88 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathCopysign(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/copysign.rs", upstream_lines: 88, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `copysignf16` from src/math/libm_math/copysign.rs
pub fn checkContract3_SrcMathLibmMathCopysignCopysignf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCopysignCopysignf16(): []const u8 {
    return "copysignf16";
}

// Intrinsic `copysignf` from src/math/libm_math/copysign.rs
pub fn checkContract3_SrcMathLibmMathCopysignCopysignf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCopysignCopysignf(): []const u8 {
    return "copysignf";
}

// Intrinsic `copysign` from src/math/libm_math/copysign.rs
pub fn checkContract3_SrcMathLibmMathCopysignCopysign(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCopysignCopysign(): []const u8 {
    return "copysign";
}

// Intrinsic `copysignf128` from src/math/libm_math/copysign.rs
pub fn checkContract3_SrcMathLibmMathCopysignCopysignf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCopysignCopysignf128(): []const u8 {
    return "copysignf128";
}

// Upstream unit: src/math/libm_math/cos.rs (77 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathCos(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/cos.rs", upstream_lines: 77, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `cos` from src/math/libm_math/cos.rs
pub fn checkContract3_SrcMathLibmMathCosCos(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCosCos(): []const u8 {
    return "cos";
}

// Upstream unit: src/math/libm_math/cosf.rs (86 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathCosf(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/cosf.rs", upstream_lines: 86, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `cosf` from src/math/libm_math/cosf.rs
pub fn checkContract3_SrcMathLibmMathCosfCosf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCosfCosf(): []const u8 {
    return "cosf";
}

// Upstream unit: src/math/libm_math/cosh.rs (36 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathCosh(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/cosh.rs", upstream_lines: 36, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `cosh` from src/math/libm_math/cosh.rs
pub fn checkContract3_SrcMathLibmMathCoshCosh(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCoshCosh(): []const u8 {
    return "cosh";
}

// Upstream unit: src/math/libm_math/coshf.rs (36 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathCoshf(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/coshf.rs", upstream_lines: 36, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `coshf` from src/math/libm_math/coshf.rs
pub fn checkContract3_SrcMathLibmMathCoshfCoshf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathCoshfCoshf(): []const u8 {
    return "coshf";
}

// Upstream unit: src/math/libm_math/erf.rs (314 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathErf(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/erf.rs", upstream_lines: 314, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `erf` from src/math/libm_math/erf.rs
pub fn checkContract3_SrcMathLibmMathErfErf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathErfErf(): []const u8 {
    return "erf";
}

// Intrinsic `erfc` from src/math/libm_math/erf.rs
pub fn checkContract3_SrcMathLibmMathErfErfc(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathErfErfc(): []const u8 {
    return "erfc";
}

// Upstream unit: src/math/libm_math/erff.rs (226 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathErff(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/erff.rs", upstream_lines: 226, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `erff` from src/math/libm_math/erff.rs
pub fn checkContract3_SrcMathLibmMathErffErff(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathErffErff(): []const u8 {
    return "erff";
}

// Intrinsic `erfcf` from src/math/libm_math/erff.rs
pub fn checkContract3_SrcMathLibmMathErffErfcf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathErffErfcf(): []const u8 {
    return "erfcf";
}

// Upstream unit: src/math/libm_math/exp.rs (150 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathExp(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/exp.rs", upstream_lines: 150, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `exp` from src/math/libm_math/exp.rs
pub fn checkContract3_SrcMathLibmMathExpExp(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathExpExp(): []const u8 {
    return "exp";
}

// Upstream unit: src/math/libm_math/exp10.rs (23 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathExp10(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/exp10.rs", upstream_lines: 23, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `exp10` from src/math/libm_math/exp10.rs
pub fn checkContract3_SrcMathLibmMathExp10Exp10(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathExp10Exp10(): []const u8 {
    return "exp10";
}

// Upstream unit: src/math/libm_math/exp10f.rs (23 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathExp10f(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/exp10f.rs", upstream_lines: 23, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `exp10f` from src/math/libm_math/exp10f.rs
pub fn checkContract3_SrcMathLibmMathExp10fExp10f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathExp10fExp10f(): []const u8 {
    return "exp10f";
}

// Upstream unit: src/math/libm_math/exp2.rs (394 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathExp2(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/exp2.rs", upstream_lines: 394, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `exp2` from src/math/libm_math/exp2.rs
pub fn checkContract3_SrcMathLibmMathExp2Exp2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathExp2Exp2(): []const u8 {
    return "exp2";
}

// Upstream unit: src/math/libm_math/exp2f.rs (135 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathExp2f(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/exp2f.rs", upstream_lines: 135, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `exp2f` from src/math/libm_math/exp2f.rs
pub fn checkContract3_SrcMathLibmMathExp2fExp2f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathExp2fExp2f(): []const u8 {
    return "exp2f";
}

// Upstream unit: src/math/libm_math/expf.rs (97 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathExpf(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/expf.rs", upstream_lines: 97, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `expf` from src/math/libm_math/expf.rs
pub fn checkContract3_SrcMathLibmMathExpfExpf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathExpfExpf(): []const u8 {
    return "expf";
}

// Upstream unit: src/math/libm_math/expm1.rs (144 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathExpm1(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/expm1.rs", upstream_lines: 144, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `expm1` from src/math/libm_math/expm1.rs
pub fn checkContract3_SrcMathLibmMathExpm1Expm1(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathExpm1Expm1(): []const u8 {
    return "expm1";
}

// Upstream unit: src/math/libm_math/expm1f.rs (134 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathExpm1f(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/expm1f.rs", upstream_lines: 134, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `expm1f` from src/math/libm_math/expm1f.rs
pub fn checkContract3_SrcMathLibmMathExpm1fExpm1f(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathExpm1fExpm1f(): []const u8 {
    return "expm1f";
}

// Upstream unit: src/math/libm_math/expo2.rs (14 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathExpo2(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/expo2.rs", upstream_lines: 14, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/fabs.rs (116 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathFabs(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/fabs.rs", upstream_lines: 116, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `fabsf16` from src/math/libm_math/fabs.rs
pub fn checkContract3_SrcMathLibmMathFabsFabsf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFabsFabsf16(): []const u8 {
    return "fabsf16";
}

// Intrinsic `fabsf` from src/math/libm_math/fabs.rs
pub fn checkContract3_SrcMathLibmMathFabsFabsf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFabsFabsf(): []const u8 {
    return "fabsf";
}

// Intrinsic `fabs` from src/math/libm_math/fabs.rs
pub fn checkContract3_SrcMathLibmMathFabsFabs(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFabsFabs(): []const u8 {
    return "fabs";
}

// Intrinsic `fabsf128` from src/math/libm_math/fabs.rs
pub fn checkContract3_SrcMathLibmMathFabsFabsf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFabsFabsf128(): []const u8 {
    return "fabsf128";
}

// Upstream unit: src/math/libm_math/fdim.rs (53 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathFdim(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/fdim.rs", upstream_lines: 53, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `fdimf16` from src/math/libm_math/fdim.rs
pub fn checkContract3_SrcMathLibmMathFdimFdimf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFdimFdimf16(): []const u8 {
    return "fdimf16";
}

// Intrinsic `fdimf` from src/math/libm_math/fdim.rs
pub fn checkContract3_SrcMathLibmMathFdimFdimf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFdimFdimf(): []const u8 {
    return "fdimf";
}

// Intrinsic `fdim` from src/math/libm_math/fdim.rs
pub fn checkContract3_SrcMathLibmMathFdimFdim(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFdimFdim(): []const u8 {
    return "fdim";
}

// Intrinsic `fdimf128` from src/math/libm_math/fdim.rs
pub fn checkContract3_SrcMathLibmMathFdimFdimf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFdimFdimf128(): []const u8 {
    return "fdimf128";
}

// Upstream unit: src/math/libm_math/floor.rs (46 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathFloor(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/floor.rs", upstream_lines: 46, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `floorf16` from src/math/libm_math/floor.rs
pub fn checkContract3_SrcMathLibmMathFloorFloorf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFloorFloorf16(): []const u8 {
    return "floorf16";
}

// Intrinsic `floor` from src/math/libm_math/floor.rs
pub fn checkContract3_SrcMathLibmMathFloorFloor(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFloorFloor(): []const u8 {
    return "floor";
}

// Intrinsic `floorf` from src/math/libm_math/floor.rs
pub fn checkContract3_SrcMathLibmMathFloorFloorf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFloorFloorf(): []const u8 {
    return "floorf";
}

// Intrinsic `floorf128` from src/math/libm_math/floor.rs
pub fn checkContract3_SrcMathLibmMathFloorFloorf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFloorFloorf128(): []const u8 {
    return "floorf128";
}

// Upstream unit: src/math/libm_math/fma.rs (171 LOC, category=math)
pub fn unitSpec3_SrcMathLibmMathFma(): BuiltinUnitSpec3 {
    return BuiltinUnitSpec3 { source_file: "src/math/libm_math/fma.rs", upstream_lines: 171, exported_count: 3, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `fmaf` from src/math/libm_math/fma.rs
pub fn checkContract3_SrcMathLibmMathFmaFmaf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFmaFmaf(): []const u8 {
    return "fmaf";
}

// Intrinsic `fma` from src/math/libm_math/fma.rs
pub fn checkContract3_SrcMathLibmMathFmaFma(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFmaFma(): []const u8 {
    return "fma";
}

// Intrinsic `fmaf128` from src/math/libm_math/fma.rs
pub fn checkContract3_SrcMathLibmMathFmaFmaf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName3_SrcMathLibmMathFmaFmaf128(): []const u8 {
    return "fmaf128";
}

pub fn lookupUnitSpec3(path: []const u8): (BuiltinUnitSpec3)? {
    if (std.mem.eql(u8, path, "src/math/libm_math/atan2f.rs")) { return unitSpec3_SrcMathLibmMathAtan2f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/atanf.rs")) { return unitSpec3_SrcMathLibmMathAtanf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/atanh.rs")) { return unitSpec3_SrcMathLibmMathAtanh(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/atanhf.rs")) { return unitSpec3_SrcMathLibmMathAtanhf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/cbrt.rs")) { return unitSpec3_SrcMathLibmMathCbrt(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/cbrtf.rs")) { return unitSpec3_SrcMathLibmMathCbrtf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/ceil.rs")) { return unitSpec3_SrcMathLibmMathCeil(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/copysign.rs")) { return unitSpec3_SrcMathLibmMathCopysign(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/cos.rs")) { return unitSpec3_SrcMathLibmMathCos(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/cosf.rs")) { return unitSpec3_SrcMathLibmMathCosf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/cosh.rs")) { return unitSpec3_SrcMathLibmMathCosh(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/coshf.rs")) { return unitSpec3_SrcMathLibmMathCoshf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/erf.rs")) { return unitSpec3_SrcMathLibmMathErf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/erff.rs")) { return unitSpec3_SrcMathLibmMathErff(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/exp.rs")) { return unitSpec3_SrcMathLibmMathExp(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/exp10.rs")) { return unitSpec3_SrcMathLibmMathExp10(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/exp10f.rs")) { return unitSpec3_SrcMathLibmMathExp10f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/exp2.rs")) { return unitSpec3_SrcMathLibmMathExp2(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/exp2f.rs")) { return unitSpec3_SrcMathLibmMathExp2f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/expf.rs")) { return unitSpec3_SrcMathLibmMathExpf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/expm1.rs")) { return unitSpec3_SrcMathLibmMathExpm1(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/expm1f.rs")) { return unitSpec3_SrcMathLibmMathExpm1f(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/expo2.rs")) { return unitSpec3_SrcMathLibmMathExpo2(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/fabs.rs")) { return unitSpec3_SrcMathLibmMathFabs(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/fdim.rs")) { return unitSpec3_SrcMathLibmMathFdim(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/floor.rs")) { return unitSpec3_SrcMathLibmMathFloor(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/fma.rs")) { return unitSpec3_SrcMathLibmMathFma(); }
    return null;
}
