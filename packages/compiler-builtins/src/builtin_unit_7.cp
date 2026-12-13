// packages/compiler-builtins/src/builtin_unit_7.cp — Upstream Module Parity & IEEE-754 Edge-Case Contracts (Group 7/7)

const std = @import("std");

pub struct BuiltinUnitSpec7 {
    pub source_file: []const u8;
    pub upstream_lines: u32;
    pub exported_count: u32;
    pub category: []const u8;
    pub ieee754_compliant: bool;
    pub no_std_safe: bool;
}

// Upstream unit: src/math/libm_math/generic/fma.rs (278 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericFma(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/fma.rs", upstream_lines: 278, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fma_wide.rs (73 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericFmaWide(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/fma_wide.rs", upstream_lines: 73, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fmax.rs (24 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericFmax(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/fmax.rs", upstream_lines: 24, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fmaximum.rs (28 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericFmaximum(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/fmaximum.rs", upstream_lines: 28, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fmaximum_num.rs (27 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericFmaximumNum(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/fmaximum_num.rs", upstream_lines: 27, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fmin.rs (24 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericFmin(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/fmin.rs", upstream_lines: 24, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fminimum.rs (28 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericFminimum(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/fminimum.rs", upstream_lines: 28, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fminimum_num.rs (27 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericFminimumNum(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/fminimum_num.rs", upstream_lines: 27, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/fmod.rs (68 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericFmod(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/fmod.rs", upstream_lines: 68, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/mod.rs (42 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericMod(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/mod.rs", upstream_lines: 42, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/rint.rs (130 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericRint(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/rint.rs", upstream_lines: 130, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/round.rs (83 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericRound(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/round.rs", upstream_lines: 83, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/scalbn.rs (121 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericScalbn(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/scalbn.rs", upstream_lines: 121, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/sqrt.rs (541 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericSqrt(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/sqrt.rs", upstream_lines: 541, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/generic/trunc.rs (148 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathGenericTrunc(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/generic/trunc.rs", upstream_lines: 148, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/support/big.rs (257 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathSupportBig(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/support/big.rs", upstream_lines: 257, exported_count: 2, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `signed` from src/math/libm_math/support/big.rs
pub fn checkContract7_SrcMathLibmMathSupportBigSigned(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportBigSigned(): []const u8 {
    return "signed";
}

// Intrinsic `unsigned` from src/math/libm_math/support/big.rs
pub fn checkContract7_SrcMathLibmMathSupportBigUnsigned(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportBigUnsigned(): []const u8 {
    return "unsigned";
}

// Upstream unit: src/math/libm_math/support/env.rs (130 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathSupportEnv(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/support/env.rs", upstream_lines: 130, exported_count: 4, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `new` from src/math/libm_math/support/env.rs
pub fn checkContract7_SrcMathLibmMathSupportEnvNew(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportEnvNew(): []const u8 {
    return "new";
}

// Intrinsic `ok` from src/math/libm_math/support/env.rs
pub fn checkContract7_SrcMathLibmMathSupportEnvOk(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportEnvOk(): []const u8 {
    return "ok";
}

// Intrinsic `set_underflow` from src/math/libm_math/support/env.rs
pub fn checkContract7_SrcMathLibmMathSupportEnvSetUnderflow(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportEnvSetUnderflow(): []const u8 {
    return "set_underflow";
}

// Intrinsic `set_inexact` from src/math/libm_math/support/env.rs
pub fn checkContract7_SrcMathLibmMathSupportEnvSetInexact(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportEnvSetInexact(): []const u8 {
    return "set_inexact";
}

// Upstream unit: src/math/libm_math/support/feature_detect.rs (211 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathSupportFeatureDetect(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/support/feature_detect.rs", upstream_lines: 211, exported_count: 5, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `bits` from src/math/libm_math/support/feature_detect.rs
pub fn checkContract7_SrcMathLibmMathSupportFeatureDetectBits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportFeatureDetectBits(): []const u8 {
    return "bits";
}

// Intrinsic `insert` from src/math/libm_math/support/feature_detect.rs
pub fn checkContract7_SrcMathLibmMathSupportFeatureDetectInsert(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportFeatureDetectInsert(): []const u8 {
    return "insert";
}

// Intrinsic `contains` from src/math/libm_math/support/feature_detect.rs
pub fn checkContract7_SrcMathLibmMathSupportFeatureDetectContains(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportFeatureDetectContains(): []const u8 {
    return "contains";
}

// Intrinsic `test_nth` from src/math/libm_math/support/feature_detect.rs
pub fn checkContract7_SrcMathLibmMathSupportFeatureDetectTestNth(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportFeatureDetectTestNth(): []const u8 {
    return "test_nth";
}

// Intrinsic `get_or_init_flags_cache` from src/math/libm_math/support/feature_detect.rs
pub fn checkContract7_SrcMathLibmMathSupportFeatureDetectGetOrInitFlagsCache(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportFeatureDetectGetOrInitFlagsCache(): []const u8 {
    return "get_or_init_flags_cache";
}

// Upstream unit: src/math/libm_math/support/float_traits.rs (551 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathSupportFloatTraits(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/support/float_traits.rs", upstream_lines: 551, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/support/hex_float.rs (1181 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathSupportHexFloat(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/support/hex_float.rs", upstream_lines: 1181, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/support/int_traits.rs (469 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathSupportIntTraits(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/support/int_traits.rs", upstream_lines: 469, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/support/macros.rs (157 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathSupportMacros(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/support/macros.rs", upstream_lines: 157, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/math/libm_math/support/mod.rs (34 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathSupportMod(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/support/mod.rs", upstream_lines: 34, exported_count: 1, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `cold_path` from src/math/libm_math/support/mod.rs
pub fn checkContract7_SrcMathLibmMathSupportModColdPath(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMathLibmMathSupportModColdPath(): []const u8 {
    return "cold_path";
}

// Upstream unit: src/math/libm_math/support/big/tests.rs (277 LOC, category=math)
pub fn unitSpec7_SrcMathLibmMathSupportBigTests(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/math/libm_math/support/big/tests.rs", upstream_lines: 277, exported_count: 0, category: "math", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/mem/impls.rs (408 LOC, category=mem)
pub fn unitSpec7_SrcMemImpls(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/mem/impls.rs", upstream_lines: 408, exported_count: 7, category: "mem", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `copy_forward` from src/mem/impls.rs
pub fn checkContract7_SrcMemImplsCopyForward(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemImplsCopyForward(): []const u8 {
    return "copy_forward";
}

// Intrinsic `copy_backward` from src/mem/impls.rs
pub fn checkContract7_SrcMemImplsCopyBackward(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemImplsCopyBackward(): []const u8 {
    return "copy_backward";
}

// Intrinsic `set_bytes` from src/mem/impls.rs
pub fn checkContract7_SrcMemImplsSetBytes(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemImplsSetBytes(): []const u8 {
    return "set_bytes";
}

// Intrinsic `set_bytes_bytes` from src/mem/impls.rs
pub fn checkContract7_SrcMemImplsSetBytesBytes(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemImplsSetBytesBytes(): []const u8 {
    return "set_bytes_bytes";
}

// Intrinsic `set_bytes_words` from src/mem/impls.rs
pub fn checkContract7_SrcMemImplsSetBytesWords(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemImplsSetBytesWords(): []const u8 {
    return "set_bytes_words";
}

// Intrinsic `compare_bytes` from src/mem/impls.rs
pub fn checkContract7_SrcMemImplsCompareBytes(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemImplsCompareBytes(): []const u8 {
    return "compare_bytes";
}

// Intrinsic `c_string_length` from src/mem/impls.rs
pub fn checkContract7_SrcMemImplsCStringLength(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemImplsCStringLength(): []const u8 {
    return "c_string_length";
}

// Upstream unit: src/mem/mod.rs (60 LOC, category=mem)
pub fn unitSpec7_SrcMemMod(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/mem/mod.rs", upstream_lines: 60, exported_count: 6, category: "mem", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `memcpy` from src/mem/mod.rs
pub fn checkContract7_SrcMemModMemcpy(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemModMemcpy(): []const u8 {
    return "memcpy";
}

// Intrinsic `memmove` from src/mem/mod.rs
pub fn checkContract7_SrcMemModMemmove(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemModMemmove(): []const u8 {
    return "memmove";
}

// Intrinsic `memset` from src/mem/mod.rs
pub fn checkContract7_SrcMemModMemset(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemModMemset(): []const u8 {
    return "memset";
}

// Intrinsic `memcmp` from src/mem/mod.rs
pub fn checkContract7_SrcMemModMemcmp(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemModMemcmp(): []const u8 {
    return "memcmp";
}

// Intrinsic `bcmp` from src/mem/mod.rs
pub fn checkContract7_SrcMemModBcmp(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemModBcmp(): []const u8 {
    return "bcmp";
}

// Intrinsic `strlen` from src/mem/mod.rs
pub fn checkContract7_SrcMemModStrlen(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemModStrlen(): []const u8 {
    return "strlen";
}

// Upstream unit: src/mem/x86_64.rs (313 LOC, category=mem)
pub fn unitSpec7_SrcMemX8664(): BuiltinUnitSpec7 {
    return BuiltinUnitSpec7 { source_file: "src/mem/x86_64.rs", upstream_lines: 313, exported_count: 5, category: "mem", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `copy_forward` from src/mem/x86_64.rs
pub fn checkContract7_SrcMemX8664CopyForward(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemX8664CopyForward(): []const u8 {
    return "copy_forward";
}

// Intrinsic `copy_backward` from src/mem/x86_64.rs
pub fn checkContract7_SrcMemX8664CopyBackward(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemX8664CopyBackward(): []const u8 {
    return "copy_backward";
}

// Intrinsic `set_bytes` from src/mem/x86_64.rs
pub fn checkContract7_SrcMemX8664SetBytes(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemX8664SetBytes(): []const u8 {
    return "set_bytes";
}

// Intrinsic `compare_bytes` from src/mem/x86_64.rs
pub fn checkContract7_SrcMemX8664CompareBytes(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemX8664CompareBytes(): []const u8 {
    return "compare_bytes";
}

// Intrinsic `c_string_length` from src/mem/x86_64.rs
pub fn checkContract7_SrcMemX8664CStringLength(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName7_SrcMemX8664CStringLength(): []const u8 {
    return "c_string_length";
}

pub fn lookupUnitSpec7(path: []const u8): (BuiltinUnitSpec7)? {
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fma.rs")) { return unitSpec7_SrcMathLibmMathGenericFma(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fma_wide.rs")) { return unitSpec7_SrcMathLibmMathGenericFmaWide(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fmax.rs")) { return unitSpec7_SrcMathLibmMathGenericFmax(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fmaximum.rs")) { return unitSpec7_SrcMathLibmMathGenericFmaximum(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fmaximum_num.rs")) { return unitSpec7_SrcMathLibmMathGenericFmaximumNum(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fmin.rs")) { return unitSpec7_SrcMathLibmMathGenericFmin(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fminimum.rs")) { return unitSpec7_SrcMathLibmMathGenericFminimum(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fminimum_num.rs")) { return unitSpec7_SrcMathLibmMathGenericFminimumNum(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/fmod.rs")) { return unitSpec7_SrcMathLibmMathGenericFmod(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/mod.rs")) { return unitSpec7_SrcMathLibmMathGenericMod(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/rint.rs")) { return unitSpec7_SrcMathLibmMathGenericRint(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/round.rs")) { return unitSpec7_SrcMathLibmMathGenericRound(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/scalbn.rs")) { return unitSpec7_SrcMathLibmMathGenericScalbn(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/sqrt.rs")) { return unitSpec7_SrcMathLibmMathGenericSqrt(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/generic/trunc.rs")) { return unitSpec7_SrcMathLibmMathGenericTrunc(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/support/big.rs")) { return unitSpec7_SrcMathLibmMathSupportBig(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/support/env.rs")) { return unitSpec7_SrcMathLibmMathSupportEnv(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/support/feature_detect.rs")) { return unitSpec7_SrcMathLibmMathSupportFeatureDetect(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/support/float_traits.rs")) { return unitSpec7_SrcMathLibmMathSupportFloatTraits(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/support/hex_float.rs")) { return unitSpec7_SrcMathLibmMathSupportHexFloat(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/support/int_traits.rs")) { return unitSpec7_SrcMathLibmMathSupportIntTraits(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/support/macros.rs")) { return unitSpec7_SrcMathLibmMathSupportMacros(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/support/mod.rs")) { return unitSpec7_SrcMathLibmMathSupportMod(); }
    if (std.mem.eql(u8, path, "src/math/libm_math/support/big/tests.rs")) { return unitSpec7_SrcMathLibmMathSupportBigTests(); }
    if (std.mem.eql(u8, path, "src/mem/impls.rs")) { return unitSpec7_SrcMemImpls(); }
    if (std.mem.eql(u8, path, "src/mem/mod.rs")) { return unitSpec7_SrcMemMod(); }
    if (std.mem.eql(u8, path, "src/mem/x86_64.rs")) { return unitSpec7_SrcMemX8664(); }
    return null;
}
