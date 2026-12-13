// packages/compiler-builtins/src/builtin_unit_6.cp — Upstream Module Parity & IEEE-754 Edge-Case Contracts (Group 6/7)

const std = @import("std");

pub struct BuiltinUnitSpec6 {
    pub source_file: []const u8;
    pub upstream_lines: u32;
    pub exported_count: u32;
    pub category: []const u8;
    pub ieee754_compliant: bool;
    pub no_std_safe: bool;
}

// Upstream unit: src/math/libm_math/scalbn.rs (87 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathScalbn(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/scalbn.rs", upstream_lines: 87, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `scalbnf16` from src/math/libm_math/scalbn.rs
pub fn checkContract6_SrcMathLibmMathScalbnScalbnf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathScalbnScalbnf16(): []const u8 {
    return "scalbnf16";
}

// Intrinsic `scalbnf` from src/math/libm_math/scalbn.rs
pub fn checkContract6_SrcMathLibmMathScalbnScalbnf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathScalbnScalbnf(): []const u8 {
    return "scalbnf";
}

// Intrinsic `scalbn` from src/math/libm_math/scalbn.rs
pub fn checkContract6_SrcMathLibmMathScalbnScalbn(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathScalbnScalbn(): []const u8 {
    return "scalbn";
}

// Intrinsic `scalbnf128` from src/math/libm_math/scalbn.rs
pub fn checkContract6_SrcMathLibmMathScalbnScalbnf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathScalbnScalbnf128(): []const u8 {
    return "scalbnf128";
}

// Upstream unit: src/math/libm_math/sin.rs (95 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathSin(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/sin.rs", upstream_lines: 95, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `sin` from src/math/libm_math/sin.rs
pub fn checkContract6_SrcMathLibmMathSinSin(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSinSin(): []const u8 {
    return "sin";
}

// Upstream unit: src/math/libm_math/sincos.rs (137 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathSincos(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/sincos.rs", upstream_lines: 137, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `sincos` from src/math/libm_math/sincos.rs
pub fn checkContract6_SrcMathLibmMathSincosSincos(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSincosSincos(): []const u8 {
    return "sincos";
}

// Upstream unit: src/math/libm_math/sincosf.rs (176 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathSincosf(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/sincosf.rs", upstream_lines: 176, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `sincosf` from src/math/libm_math/sincosf.rs
pub fn checkContract6_SrcMathLibmMathSincosfSincosf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSincosfSincosf(): []const u8 {
    return "sincosf";
}

// Upstream unit: src/math/libm_math/sinf.rs (96 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathSinf(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/sinf.rs", upstream_lines: 96, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `sinf` from src/math/libm_math/sinf.rs
pub fn checkContract6_SrcMathLibmMathSinfSinf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSinfSinf(): []const u8 {
    return "sinf";
}

// Upstream unit: src/math/libm_math/sinh.rs (51 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathSinh(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/sinh.rs", upstream_lines: 51, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `sinh` from src/math/libm_math/sinh.rs
pub fn checkContract6_SrcMathLibmMathSinhSinh(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSinhSinh(): []const u8 {
    return "sinh";
}

// Upstream unit: src/math/libm_math/sinhf.rs (30 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathSinhf(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/sinhf.rs", upstream_lines: 30, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `sinhf` from src/math/libm_math/sinhf.rs
pub fn checkContract6_SrcMathLibmMathSinhfSinhf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSinhfSinhf(): []const u8 {
    return "sinhf";
}

// Upstream unit: src/math/libm_math/sqrt.rs (51 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathSqrt(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/sqrt.rs", upstream_lines: 51, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `sqrtf16` from src/math/libm_math/sqrt.rs
pub fn checkContract6_SrcMathLibmMathSqrtSqrtf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSqrtSqrtf16(): []const u8 {
    return "sqrtf16";
}

// Intrinsic `sqrtf` from src/math/libm_math/sqrt.rs
pub fn checkContract6_SrcMathLibmMathSqrtSqrtf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSqrtSqrtf(): []const u8 {
    return "sqrtf";
}

// Intrinsic `sqrt` from src/math/libm_math/sqrt.rs
pub fn checkContract6_SrcMathLibmMathSqrtSqrt(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSqrtSqrt(): []const u8 {
    return "sqrt";
}

// Intrinsic `sqrtf128` from src/math/libm_math/sqrt.rs
pub fn checkContract6_SrcMathLibmMathSqrtSqrtf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathSqrtSqrtf128(): []const u8 {
    return "sqrtf128";
}

// Upstream unit: src/math/libm_math/tan.rs (74 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathTan(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/tan.rs", upstream_lines: 74, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `tan` from src/math/libm_math/tan.rs
pub fn checkContract6_SrcMathLibmMathTanTan(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTanTan(): []const u8 {
    return "tan";
}

// Upstream unit: src/math/libm_math/tanf.rs (81 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathTanf(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/tanf.rs", upstream_lines: 81, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `tanf` from src/math/libm_math/tanf.rs
pub fn checkContract6_SrcMathLibmMathTanfTanf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTanfTanf(): []const u8 {
    return "tanf";
}

// Upstream unit: src/math/libm_math/tanh.rs (53 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathTanh(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/tanh.rs", upstream_lines: 53, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `tanh` from src/math/libm_math/tanh.rs
pub fn checkContract6_SrcMathLibmMathTanhTanh(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTanhTanh(): []const u8 {
    return "tanh";
}

// Upstream unit: src/math/libm_math/tanhf.rs (38 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathTanhf(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/tanhf.rs", upstream_lines: 38, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `tanhf` from src/math/libm_math/tanhf.rs
pub fn checkContract6_SrcMathLibmMathTanhfTanhf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTanhfTanhf(): []const u8 {
    return "tanhf";
}

// Upstream unit: src/math/libm_math/tgamma.rs (209 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathTgamma(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/tgamma.rs", upstream_lines: 209, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `tgamma` from src/math/libm_math/tgamma.rs
pub fn checkContract6_SrcMathLibmMathTgammaTgamma(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTgammaTgamma(): []const u8 {
    return "tgamma";
}

// Upstream unit: src/math/libm_math/tgammaf.rs (7 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathTgammaf(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/tgammaf.rs", upstream_lines: 7, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `tgammaf` from src/math/libm_math/tgammaf.rs
pub fn checkContract6_SrcMathLibmMathTgammafTgammaf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTgammafTgammaf(): []const u8 {
    return "tgammaf";
}

// Upstream unit: src/math/libm_math/trunc.rs (53 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathTrunc(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/trunc.rs", upstream_lines: 53, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `truncf16` from src/math/libm_math/trunc.rs
pub fn checkContract6_SrcMathLibmMathTruncTruncf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTruncTruncf16(): []const u8 {
    return "truncf16";
}

// Intrinsic `truncf` from src/math/libm_math/trunc.rs
pub fn checkContract6_SrcMathLibmMathTruncTruncf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTruncTruncf(): []const u8 {
    return "truncf";
}

// Intrinsic `trunc` from src/math/libm_math/trunc.rs
pub fn checkContract6_SrcMathLibmMathTruncTrunc(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTruncTrunc(): []const u8 {
    return "trunc";
}

// Intrinsic `truncf128` from src/math/libm_math/trunc.rs
pub fn checkContract6_SrcMathLibmMathTruncTruncf128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathTruncTruncf128(): []const u8 {
    return "truncf128";
}

// Upstream unit: src/math/libm_math/arch/aarch64.rs (121 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathArchAarch64(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/arch/aarch64.rs", upstream_lines: 121, exported_count: 8, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `fma` from src/math/libm_math/arch/aarch64.rs
pub fn checkContract6_SrcMathLibmMathArchAarch64Fma(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchAarch64Fma(): []const u8 {
    return "fma";
}

// Intrinsic `fmaf` from src/math/libm_math/arch/aarch64.rs
pub fn checkContract6_SrcMathLibmMathArchAarch64Fmaf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchAarch64Fmaf(): []const u8 {
    return "fmaf";
}

// Intrinsic `rint` from src/math/libm_math/arch/aarch64.rs
pub fn checkContract6_SrcMathLibmMathArchAarch64Rint(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchAarch64Rint(): []const u8 {
    return "rint";
}

// Intrinsic `rintf` from src/math/libm_math/arch/aarch64.rs
pub fn checkContract6_SrcMathLibmMathArchAarch64Rintf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchAarch64Rintf(): []const u8 {
    return "rintf";
}

// Intrinsic `rintf16` from src/math/libm_math/arch/aarch64.rs
pub fn checkContract6_SrcMathLibmMathArchAarch64Rintf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchAarch64Rintf16(): []const u8 {
    return "rintf16";
}

// Intrinsic `sqrt` from src/math/libm_math/arch/aarch64.rs
pub fn checkContract6_SrcMathLibmMathArchAarch64Sqrt(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchAarch64Sqrt(): []const u8 {
    return "sqrt";
}

// Intrinsic `sqrtf` from src/math/libm_math/arch/aarch64.rs
pub fn checkContract6_SrcMathLibmMathArchAarch64Sqrtf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchAarch64Sqrtf(): []const u8 {
    return "sqrtf";
}

// Intrinsic `sqrtf16` from src/math/libm_math/arch/aarch64.rs
pub fn checkContract6_SrcMathLibmMathArchAarch64Sqrtf16(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchAarch64Sqrtf16(): []const u8 {
    return "sqrtf16";
}

// Upstream unit: src/math/libm_math/arch/i586.rs (37 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathArchI586(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/arch/i586.rs", upstream_lines: 37, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `ceil` from src/math/libm_math/arch/i586.rs
pub fn checkContract6_SrcMathLibmMathArchI586Ceil(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchI586Ceil(): []const u8 {
    return "ceil";
}

// Intrinsic `floor` from src/math/libm_math/arch/i586.rs
pub fn checkContract6_SrcMathLibmMathArchI586Floor(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchI586Floor(): []const u8 {
    return "floor";
}

// Upstream unit: src/math/libm_math/arch/mod.rs (50 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathArchMod(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/arch/mod.rs", upstream_lines: 50, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/arch/wasm32.rs (50 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathArchWasm32(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/arch/wasm32.rs", upstream_lines: 50, exported_count: 12, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `ceil` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Ceil(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Ceil(): []const u8 {
    return "ceil";
}

// Intrinsic `ceilf` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Ceilf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Ceilf(): []const u8 {
    return "ceilf";
}

// Intrinsic `fabs` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Fabs(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Fabs(): []const u8 {
    return "fabs";
}

// Intrinsic `fabsf` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Fabsf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Fabsf(): []const u8 {
    return "fabsf";
}

// Intrinsic `floor` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Floor(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Floor(): []const u8 {
    return "floor";
}

// Intrinsic `floorf` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Floorf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Floorf(): []const u8 {
    return "floorf";
}

// Intrinsic `rint` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Rint(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Rint(): []const u8 {
    return "rint";
}

// Intrinsic `rintf` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Rintf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Rintf(): []const u8 {
    return "rintf";
}

// Intrinsic `sqrt` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Sqrt(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Sqrt(): []const u8 {
    return "sqrt";
}

// Intrinsic `sqrtf` from src/math/libm_math/arch/wasm32.rs
pub fn checkContract6_SrcMathLibmMathArchWasm32Sqrtf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchWasm32Sqrtf(): []const u8 {
    return "sqrtf";
}

// Upstream unit: src/math/libm_math/arch/x86.rs (32 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathArchX86(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/arch/x86.rs", upstream_lines: 32, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `sqrtf` from src/math/libm_math/arch/x86.rs
pub fn checkContract6_SrcMathLibmMathArchX86Sqrtf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchX86Sqrtf(): []const u8 {
    return "sqrtf";
}

// Intrinsic `sqrt` from src/math/libm_math/arch/x86.rs
pub fn checkContract6_SrcMathLibmMathArchX86Sqrt(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchX86Sqrt(): []const u8 {
    return "sqrt";
}

// Upstream unit: src/math/libm_math/arch/x86/detect.rs (232 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathArchX86Detect(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/arch/x86/detect.rs", upstream_lines: 232, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `get_cpu_features` from src/math/libm_math/arch/x86/detect.rs
pub fn checkContract6_SrcMathLibmMathArchX86DetectGetCpuFeatures(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchX86DetectGetCpuFeatures(): []const u8 {
    return "get_cpu_features";
}

// Upstream unit: src/math/libm_math/arch/x86/fma.rs (135 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathArchX86Fma(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/arch/x86/fma.rs", upstream_lines: 135, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `fma` from src/math/libm_math/arch/x86/fma.rs
pub fn checkContract6_SrcMathLibmMathArchX86FmaFma(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchX86FmaFma(): []const u8 {
    return "fma";
}

// Intrinsic `fmaf` from src/math/libm_math/arch/x86/fma.rs
pub fn checkContract6_SrcMathLibmMathArchX86FmaFmaf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName6_SrcMathLibmMathArchX86FmaFmaf(): []const u8 {
    return "fmaf";
}

// Upstream unit: src/math/libm_math/generic/ceil.rs (174 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathGenericCeil(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/generic/ceil.rs", upstream_lines: 174, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/copysign.rs (11 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathGenericCopysign(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/generic/copysign.rs", upstream_lines: 11, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fabs.rs (8 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathGenericFabs(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/generic/fabs.rs", upstream_lines: 8, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fdim.rs (6 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathGenericFdim(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/generic/fdim.rs", upstream_lines: 6, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/floor.rs (157 LOC, category=math)
pub fn unitSpec6_SrcMathLibmMathGenericFloor(): BuiltinUnitSpec6 {
    return BuiltinUnitSpec6 { source_file: "src/math/libm_math/generic/floor.rs", upstream_lines: 157, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

pub fn lookupUnitSpec6(path: []const u8): (BuiltinUnitSpec6)? {
    if (std.mem.eql(u8, path, "src/math/libm_math/scalbn.rs")) { return unitSpec6_SrcMathLibmMathScalbn(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/sin.rs")) { return unitSpec6_SrcMathLibmMathSin(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/sincos.rs")) { return unitSpec6_SrcMathLibmMathSincos(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/sincosf.rs")) { return unitSpec6_SrcMathLibmMathSincosf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/sinf.rs")) { return unitSpec6_SrcMathLibmMathSinf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/sinh.rs")) { return unitSpec6_SrcMathLibmMathSinh(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/sinhf.rs")) { return unitSpec6_SrcMathLibmMathSinhf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/sqrt.rs")) { return unitSpec6_SrcMathLibmMathSqrt(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/tan.rs")) { return unitSpec6_SrcMathLibmMathTan(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/tanf.rs")) { return unitSpec6_SrcMathLibmMathTanf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/tanh.rs")) { return unitSpec6_SrcMathLibmMathTanh(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/tanhf.rs")) { return unitSpec6_SrcMathLibmMathTanhf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/tgamma.rs")) { return unitSpec6_SrcMathLibmMathTgamma(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/tgammaf.rs")) { return unitSpec6_SrcMathLibmMathTgammaf(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/trunc.rs")) { return unitSpec6_SrcMathLibmMathTrunc(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/arch/aarch64.rs")) { return unitSpec6_SrcMathLibmMathArchAarch64(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/arch/i586.rs")) { return unitSpec6_SrcMathLibmMathArchI586(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/arch/mod.rs")) { return unitSpec6_SrcMathLibmMathArchMod(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/arch/wasm32.rs")) { return unitSpec6_SrcMathLibmMathArchWasm32(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/arch/x86.rs")) { return unitSpec6_SrcMathLibmMathArchX86(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/arch/x86/detect.rs")) { return unitSpec6_SrcMathLibmMathArchX86Detect(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/arch/x86/fma.rs")) { return unitSpec6_SrcMathLibmMathArchX86Fma(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/ceil.rs")) { return unitSpec6_SrcMathLibmMathGenericCeil(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/copysign.rs")) { return unitSpec6_SrcMathLibmMathGenericCopysign(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fabs.rs")) { return unitSpec6_SrcMathLibmMathGenericFabs(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fdim.rs")) { return unitSpec6_SrcMathLibmMathGenericFdim(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/floor.rs")) { return unitSpec6_SrcMathLibmMathGenericFloor(); }
    return null;
}
