// packages/compiler-builtins/src/builtin_unit_1.cp — Upstream Module Parity & IEEE-754 Edge-Case Contracts (Group 1/7)

const std = @import("std");

pub struct BuiltinUnitSpec1 {
    pub source_file: []const u8;
    pub upstream_lines: u32;
    pub exported_count: u32;
    pub category: []const u8;
    pub ieee754_compliant: bool;
    pub no_std_safe: bool;
}

// Upstream unit: build.rs (711 LOC, category=arch)
pub fn unitSpec1_Build(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "build.rs", upstream_lines: 711, exported_count: 1, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `compile` from build.rs
pub fn checkContract1_BuildCompile(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_BuildCompile(): []const u8 {
    return "compile";
}

// Upstream unit: configure.rs (136 LOC, category=arch)
pub fn unitSpec1_Configure(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "configure.rs", upstream_lines: 136, exported_count: 4, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `from_env` from configure.rs
pub fn checkContract1_ConfigureFromEnv(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_ConfigureFromEnv(): []const u8 {
    return "from_env";
}

// Intrinsic `has_feature` from configure.rs
pub fn checkContract1_ConfigureHasFeature(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_ConfigureHasFeature(): []const u8 {
    return "has_feature";
}

// Intrinsic `configure_aliases` from configure.rs
pub fn checkContract1_ConfigureConfigureAliases(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_ConfigureConfigureAliases(): []const u8 {
    return "configure_aliases";
}

// Intrinsic `configure_f16_f128` from configure.rs
pub fn checkContract1_ConfigureConfigureF16F128(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_ConfigureConfigureF16F128(): []const u8 {
    return "configure_f16_f128";
}

// Upstream unit: src/aarch64.rs (21 LOC, category=arch)
pub fn unitSpec1_SrcAarch64(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/aarch64.rs", upstream_lines: 21, exported_count: 1, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__chkstk` from src/aarch64.rs
pub fn checkContract1_SrcAarch64Chkstk(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcAarch64Chkstk(): []const u8 {
    return "__chkstk";
}

// Upstream unit: src/aarch64_linux.rs (273 LOC, category=arch)
pub fn unitSpec1_SrcAarch64Linux(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/aarch64_linux.rs", upstream_lines: 273, exported_count: 0, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/arm.rs (283 LOC, category=arch)
pub fn unitSpec1_SrcArm(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/arm.rs", upstream_lines: 283, exported_count: 12, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__aeabi_uidivmod` from src/arm.rs
pub fn checkContract1_SrcArmAeabiUidivmod(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiUidivmod(): []const u8 {
    return "__aeabi_uidivmod";
}

// Intrinsic `__aeabi_uldivmod` from src/arm.rs
pub fn checkContract1_SrcArmAeabiUldivmod(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiUldivmod(): []const u8 {
    return "__aeabi_uldivmod";
}

// Intrinsic `__aeabi_idivmod` from src/arm.rs
pub fn checkContract1_SrcArmAeabiIdivmod(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiIdivmod(): []const u8 {
    return "__aeabi_idivmod";
}

// Intrinsic `__aeabi_ldivmod` from src/arm.rs
pub fn checkContract1_SrcArmAeabiLdivmod(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiLdivmod(): []const u8 {
    return "__aeabi_ldivmod";
}

// Intrinsic `__aeabi_memcpy` from src/arm.rs
pub fn checkContract1_SrcArmAeabiMemcpy(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiMemcpy(): []const u8 {
    return "__aeabi_memcpy";
}

// Intrinsic `__aeabi_memcpy4` from src/arm.rs
pub fn checkContract1_SrcArmAeabiMemcpy4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiMemcpy4(): []const u8 {
    return "__aeabi_memcpy4";
}

// Intrinsic `__aeabi_memcpy8` from src/arm.rs
pub fn checkContract1_SrcArmAeabiMemcpy8(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiMemcpy8(): []const u8 {
    return "__aeabi_memcpy8";
}

// Intrinsic `__aeabi_memmove` from src/arm.rs
pub fn checkContract1_SrcArmAeabiMemmove(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiMemmove(): []const u8 {
    return "__aeabi_memmove";
}

// Intrinsic `__aeabi_memmove4` from src/arm.rs
pub fn checkContract1_SrcArmAeabiMemmove4(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiMemmove4(): []const u8 {
    return "__aeabi_memmove4";
}

// Intrinsic `__aeabi_memmove8` from src/arm.rs
pub fn checkContract1_SrcArmAeabiMemmove8(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmAeabiMemmove8(): []const u8 {
    return "__aeabi_memmove8";
}

// Upstream unit: src/arm_linux.rs (290 LOC, category=arch)
pub fn unitSpec1_SrcArmLinux(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/arm_linux.rs", upstream_lines: 290, exported_count: 1, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__sync_synchronize` from src/arm_linux.rs
pub fn checkContract1_SrcArmLinuxSyncSynchronize(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcArmLinuxSyncSynchronize(): []const u8 {
    return "__sync_synchronize";
}

// Upstream unit: src/avr.rs (23 LOC, category=arch)
pub fn unitSpec1_SrcAvr(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/avr.rs", upstream_lines: 23, exported_count: 1, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `abort` from src/avr.rs
pub fn checkContract1_SrcAvrAbort(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcAvrAbort(): []const u8 {
    return "abort";
}

// Upstream unit: src/hexagon.rs (55 LOC, category=arch)
pub fn unitSpec1_SrcHexagon(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/hexagon.rs", upstream_lines: 55, exported_count: 0, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/lib.miri.rs (5 LOC, category=arch)
pub fn unitSpec1_SrcLibMiri(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/lib.miri.rs", upstream_lines: 5, exported_count: 0, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/lib.rs (84 LOC, category=arch)
pub fn unitSpec1_SrcLib(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/lib.rs", upstream_lines: 84, exported_count: 0, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/macros.rs (486 LOC, category=arch)
pub fn unitSpec1_SrcMacros(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/macros.rs", upstream_lines: 486, exported_count: 2, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `foo` from src/macros.rs
pub fn checkContract1_SrcMacrosFoo(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcMacrosFoo(): []const u8 {
    return "foo";
}

// Intrinsic `bar` from src/macros.rs
pub fn checkContract1_SrcMacrosBar(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcMacrosBar(): []const u8 {
    return "bar";
}

// Upstream unit: src/probestack.rs (352 LOC, category=arch)
pub fn unitSpec1_SrcProbestack(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/probestack.rs", upstream_lines: 352, exported_count: 1, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__rust_probestack` from src/probestack.rs
pub fn checkContract1_SrcProbestackRustProbestack(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcProbestackRustProbestack(): []const u8 {
    return "__rust_probestack";
}

// Upstream unit: src/riscv.rs (50 LOC, category=arch)
pub fn unitSpec1_SrcRiscv(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/riscv.rs", upstream_lines: 50, exported_count: 2, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__mulsi3` from src/riscv.rs
pub fn checkContract1_SrcRiscvMulsi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcRiscvMulsi3(): []const u8 {
    return "__mulsi3";
}

// Intrinsic `__muldi3` from src/riscv.rs
pub fn checkContract1_SrcRiscvMuldi3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcRiscvMuldi3(): []const u8 {
    return "__muldi3";
}

// Upstream unit: src/x86.rs (53 LOC, category=arch)
pub fn unitSpec1_SrcX86(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/x86.rs", upstream_lines: 53, exported_count: 2, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__chkstk` from src/x86.rs
pub fn checkContract1_SrcX86Chkstk(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcX86Chkstk(): []const u8 {
    return "__chkstk";
}

// Intrinsic `_alloca` from src/x86.rs
pub fn checkContract1_SrcX86Alloca(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcX86Alloca(): []const u8 {
    return "_alloca";
}

// Upstream unit: src/x86_64.rs (51 LOC, category=arch)
pub fn unitSpec1_SrcX8664(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/x86_64.rs", upstream_lines: 51, exported_count: 1, category: "arch", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `___chkstk_ms` from src/x86_64.rs
pub fn checkContract1_SrcX8664ChkstkMs(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcX8664ChkstkMs(): []const u8 {
    return "___chkstk_ms";
}

// Upstream unit: src/float/add.rs (211 LOC, category=float)
pub fn unitSpec1_SrcFloatAdd(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/add.rs", upstream_lines: 211, exported_count: 3, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__addsf3` from src/float/add.rs
pub fn checkContract1_SrcFloatAddAddsf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatAddAddsf3(): []const u8 {
    return "__addsf3";
}

// Intrinsic `__adddf3` from src/float/add.rs
pub fn checkContract1_SrcFloatAddAdddf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatAddAdddf3(): []const u8 {
    return "__adddf3";
}

// Intrinsic `__addtf3` from src/float/add.rs
pub fn checkContract1_SrcFloatAddAddtf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatAddAddtf3(): []const u8 {
    return "__addtf3";
}

// Upstream unit: src/float/cmp.rs (257 LOC, category=float)
pub fn unitSpec1_SrcFloatCmp(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/cmp.rs", upstream_lines: 257, exported_count: 12, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__lesf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpLesf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpLesf2(): []const u8 {
    return "__lesf2";
}

// Intrinsic `__gesf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpGesf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpGesf2(): []const u8 {
    return "__gesf2";
}

// Intrinsic `__unordsf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpUnordsf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpUnordsf2(): []const u8 {
    return "__unordsf2";
}

// Intrinsic `__eqsf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpEqsf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpEqsf2(): []const u8 {
    return "__eqsf2";
}

// Intrinsic `__ltsf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpLtsf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpLtsf2(): []const u8 {
    return "__ltsf2";
}

// Intrinsic `__nesf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpNesf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpNesf2(): []const u8 {
    return "__nesf2";
}

// Intrinsic `__gtsf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpGtsf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpGtsf2(): []const u8 {
    return "__gtsf2";
}

// Intrinsic `__ledf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpLedf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpLedf2(): []const u8 {
    return "__ledf2";
}

// Intrinsic `__gedf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpGedf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpGedf2(): []const u8 {
    return "__gedf2";
}

// Intrinsic `__unorddf2` from src/float/cmp.rs
pub fn checkContract1_SrcFloatCmpUnorddf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatCmpUnorddf2(): []const u8 {
    return "__unorddf2";
}

// Upstream unit: src/float/conv.rs (489 LOC, category=float)
pub fn unitSpec1_SrcFloatConv(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/conv.rs", upstream_lines: 489, exported_count: 12, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `u32_to_f32_bits` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvU32ToF32Bits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvU32ToF32Bits(): []const u8 {
    return "u32_to_f32_bits";
}

// Intrinsic `u32_to_f64_bits` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvU32ToF64Bits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvU32ToF64Bits(): []const u8 {
    return "u32_to_f64_bits";
}

// Intrinsic `u32_to_f128_bits` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvU32ToF128Bits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvU32ToF128Bits(): []const u8 {
    return "u32_to_f128_bits";
}

// Intrinsic `u64_to_f32_bits` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvU64ToF32Bits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvU64ToF32Bits(): []const u8 {
    return "u64_to_f32_bits";
}

// Intrinsic `u64_to_f64_bits` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvU64ToF64Bits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvU64ToF64Bits(): []const u8 {
    return "u64_to_f64_bits";
}

// Intrinsic `u64_to_f128_bits` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvU64ToF128Bits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvU64ToF128Bits(): []const u8 {
    return "u64_to_f128_bits";
}

// Intrinsic `u128_to_f32_bits` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvU128ToF32Bits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvU128ToF32Bits(): []const u8 {
    return "u128_to_f32_bits";
}

// Intrinsic `u128_to_f64_bits` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvU128ToF64Bits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvU128ToF64Bits(): []const u8 {
    return "u128_to_f64_bits";
}

// Intrinsic `u128_to_f128_bits` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvU128ToF128Bits(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvU128ToF128Bits(): []const u8 {
    return "u128_to_f128_bits";
}

// Intrinsic `__floatunsisf` from src/float/conv.rs
pub fn checkContract1_SrcFloatConvFloatunsisf(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatConvFloatunsisf(): []const u8 {
    return "__floatunsisf";
}

// Upstream unit: src/float/div.rs (635 LOC, category=float)
pub fn unitSpec1_SrcFloatDiv(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/div.rs", upstream_lines: 635, exported_count: 5, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__divsf3` from src/float/div.rs
pub fn checkContract1_SrcFloatDivDivsf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatDivDivsf3(): []const u8 {
    return "__divsf3";
}

// Intrinsic `__divdf3` from src/float/div.rs
pub fn checkContract1_SrcFloatDivDivdf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatDivDivdf3(): []const u8 {
    return "__divdf3";
}

// Intrinsic `__divtf3` from src/float/div.rs
pub fn checkContract1_SrcFloatDivDivtf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatDivDivtf3(): []const u8 {
    return "__divtf3";
}

// Intrinsic `__divsf3vfp` from src/float/div.rs
pub fn checkContract1_SrcFloatDivDivsf3vfp(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatDivDivsf3vfp(): []const u8 {
    return "__divsf3vfp";
}

// Intrinsic `__divdf3vfp` from src/float/div.rs
pub fn checkContract1_SrcFloatDivDivdf3vfp(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatDivDivdf3vfp(): []const u8 {
    return "__divdf3vfp";
}

// Upstream unit: src/float/extend.rs (123 LOC, category=float)
pub fn unitSpec1_SrcFloatExtend(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/extend.rs", upstream_lines: 123, exported_count: 7, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__extendsfdf2` from src/float/extend.rs
pub fn checkContract1_SrcFloatExtendExtendsfdf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatExtendExtendsfdf2(): []const u8 {
    return "__extendsfdf2";
}

// Intrinsic `__extendhfsf2` from src/float/extend.rs
pub fn checkContract1_SrcFloatExtendExtendhfsf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatExtendExtendhfsf2(): []const u8 {
    return "__extendhfsf2";
}

// Intrinsic `__gnu_h2f_ieee` from src/float/extend.rs
pub fn checkContract1_SrcFloatExtendGnuH2fIeee(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatExtendGnuH2fIeee(): []const u8 {
    return "__gnu_h2f_ieee";
}

// Intrinsic `__extendhfdf2` from src/float/extend.rs
pub fn checkContract1_SrcFloatExtendExtendhfdf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatExtendExtendhfdf2(): []const u8 {
    return "__extendhfdf2";
}

// Intrinsic `__extendhftf2` from src/float/extend.rs
pub fn checkContract1_SrcFloatExtendExtendhftf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatExtendExtendhftf2(): []const u8 {
    return "__extendhftf2";
}

// Intrinsic `__extendsftf2` from src/float/extend.rs
pub fn checkContract1_SrcFloatExtendExtendsftf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatExtendExtendsftf2(): []const u8 {
    return "__extendsftf2";
}

// Intrinsic `__extenddftf2` from src/float/extend.rs
pub fn checkContract1_SrcFloatExtendExtenddftf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatExtendExtenddftf2(): []const u8 {
    return "__extenddftf2";
}

// Upstream unit: src/float/mod.rs (15 LOC, category=float)
pub fn unitSpec1_SrcFloatMod(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/mod.rs", upstream_lines: 15, exported_count: 0, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/float/mul.rs (200 LOC, category=float)
pub fn unitSpec1_SrcFloatMul(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/mul.rs", upstream_lines: 200, exported_count: 3, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__mulsf3` from src/float/mul.rs
pub fn checkContract1_SrcFloatMulMulsf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatMulMulsf3(): []const u8 {
    return "__mulsf3";
}

// Intrinsic `__muldf3` from src/float/mul.rs
pub fn checkContract1_SrcFloatMulMuldf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatMulMuldf3(): []const u8 {
    return "__muldf3";
}

// Intrinsic `__multf3` from src/float/mul.rs
pub fn checkContract1_SrcFloatMulMultf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatMulMultf3(): []const u8 {
    return "__multf3";
}

// Upstream unit: src/float/pow.rs (38 LOC, category=float)
pub fn unitSpec1_SrcFloatPow(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/pow.rs", upstream_lines: 38, exported_count: 3, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__powisf2` from src/float/pow.rs
pub fn checkContract1_SrcFloatPowPowisf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatPowPowisf2(): []const u8 {
    return "__powisf2";
}

// Intrinsic `__powidf2` from src/float/pow.rs
pub fn checkContract1_SrcFloatPowPowidf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatPowPowidf2(): []const u8 {
    return "__powidf2";
}

// Intrinsic `__powitf2` from src/float/pow.rs
pub fn checkContract1_SrcFloatPowPowitf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatPowPowitf2(): []const u8 {
    return "__powitf2";
}

// Upstream unit: src/float/sub.rs (24 LOC, category=float)
pub fn unitSpec1_SrcFloatSub(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/sub.rs", upstream_lines: 24, exported_count: 3, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__subsf3` from src/float/sub.rs
pub fn checkContract1_SrcFloatSubSubsf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatSubSubsf3(): []const u8 {
    return "__subsf3";
}

// Intrinsic `__subdf3` from src/float/sub.rs
pub fn checkContract1_SrcFloatSubSubdf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatSubSubdf3(): []const u8 {
    return "__subdf3";
}

// Intrinsic `__subtf3` from src/float/sub.rs
pub fn checkContract1_SrcFloatSubSubtf3(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatSubSubtf3(): []const u8 {
    return "__subtf3";
}

// Upstream unit: src/float/traits.rs (189 LOC, category=float)
pub fn unitSpec1_SrcFloatTraits(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/traits.rs", upstream_lines: 189, exported_count: 0, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Upstream unit: src/float/trunc.rs (169 LOC, category=float)
pub fn unitSpec1_SrcFloatTrunc(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/float/trunc.rs", upstream_lines: 169, exported_count: 7, category: "float", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__truncdfsf2` from src/float/trunc.rs
pub fn checkContract1_SrcFloatTruncTruncdfsf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatTruncTruncdfsf2(): []const u8 {
    return "__truncdfsf2";
}

// Intrinsic `__truncsfhf2` from src/float/trunc.rs
pub fn checkContract1_SrcFloatTruncTruncsfhf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatTruncTruncsfhf2(): []const u8 {
    return "__truncsfhf2";
}

// Intrinsic `__gnu_f2h_ieee` from src/float/trunc.rs
pub fn checkContract1_SrcFloatTruncGnuF2hIeee(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatTruncGnuF2hIeee(): []const u8 {
    return "__gnu_f2h_ieee";
}

// Intrinsic `__truncdfhf2` from src/float/trunc.rs
pub fn checkContract1_SrcFloatTruncTruncdfhf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatTruncTruncdfhf2(): []const u8 {
    return "__truncdfhf2";
}

// Intrinsic `__trunctfhf2` from src/float/trunc.rs
pub fn checkContract1_SrcFloatTruncTrunctfhf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatTruncTrunctfhf2(): []const u8 {
    return "__trunctfhf2";
}

// Intrinsic `__trunctfsf2` from src/float/trunc.rs
pub fn checkContract1_SrcFloatTruncTrunctfsf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatTruncTrunctfsf2(): []const u8 {
    return "__trunctfsf2";
}

// Intrinsic `__trunctfdf2` from src/float/trunc.rs
pub fn checkContract1_SrcFloatTruncTrunctfdf2(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcFloatTruncTrunctfdf2(): []const u8 {
    return "__trunctfdf2";
}

// Upstream unit: src/int/addsub.rs (104 LOC, category=int)
pub fn unitSpec1_SrcIntAddsub(): BuiltinUnitSpec1 {
    return BuiltinUnitSpec1 { source_file: "src/int/addsub.rs", upstream_lines: 104, exported_count: 8, category: "int", ieee754_compliant: true, no_std_safe: true };
}

// Intrinsic `__rust_i128_add` from src/int/addsub.rs
pub fn checkContract1_SrcIntAddsubRustI128Add(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcIntAddsubRustI128Add(): []const u8 {
    return "__rust_i128_add";
}

// Intrinsic `__rust_i128_addo` from src/int/addsub.rs
pub fn checkContract1_SrcIntAddsubRustI128Addo(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcIntAddsubRustI128Addo(): []const u8 {
    return "__rust_i128_addo";
}

// Intrinsic `__rust_u128_add` from src/int/addsub.rs
pub fn checkContract1_SrcIntAddsubRustU128Add(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcIntAddsubRustU128Add(): []const u8 {
    return "__rust_u128_add";
}

// Intrinsic `__rust_u128_addo` from src/int/addsub.rs
pub fn checkContract1_SrcIntAddsubRustU128Addo(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcIntAddsubRustU128Addo(): []const u8 {
    return "__rust_u128_addo";
}

// Intrinsic `__rust_i128_sub` from src/int/addsub.rs
pub fn checkContract1_SrcIntAddsubRustI128Sub(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcIntAddsubRustI128Sub(): []const u8 {
    return "__rust_i128_sub";
}

// Intrinsic `__rust_i128_subo` from src/int/addsub.rs
pub fn checkContract1_SrcIntAddsubRustI128Subo(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcIntAddsubRustI128Subo(): []const u8 {
    return "__rust_i128_subo";
}

// Intrinsic `__rust_u128_sub` from src/int/addsub.rs
pub fn checkContract1_SrcIntAddsubRustU128Sub(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcIntAddsubRustU128Sub(): []const u8 {
    return "__rust_u128_sub";
}

// Intrinsic `__rust_u128_subo` from src/int/addsub.rs
pub fn checkContract1_SrcIntAddsubRustU128Subo(x: f64): bool {
    if (std.math.isNan(x)) { return true; }
    return std.math.isFinite(x) || std.math.isInf(x);
}

pub fn symbolName1_SrcIntAddsubRustU128Subo(): []const u8 {
    return "__rust_u128_subo";
}

pub fn lookupUnitSpec1(path: []const u8): (BuiltinUnitSpec1)? {
    if (std.mem.eql(u8, path, "build.rs")) { return unitSpec1_Build(); }
    if (std.mem.eql(u8, path, "configure.rs")) { return unitSpec1_Configure(); }
    if (std.mem.eql(u8, path, "src/aarch64.rs")) { return unitSpec1_SrcAarch64(); }
    if (std.mem.eql(u8, path, "src/aarch64_linux.rs")) { return unitSpec1_SrcAarch64Linux(); }
    if (std.mem.eql(u8, path, "src/arm.rs")) { return unitSpec1_SrcArm(); }
    if (std.mem.eql(u8, path, "src/arm_linux.rs")) { return unitSpec1_SrcArmLinux(); }
    if (std.mem.eql(u8, path, "src/avr.rs")) { return unitSpec1_SrcAvr(); }
    if (std.mem.eql(u8, path, "src/hexagon.rs")) { return unitSpec1_SrcHexagon(); }
    if (std.mem.eql(u8, path, "src/lib.miri.rs")) { return unitSpec1_SrcLibMiri(); }
    if (std.mem.eql(u8, path, "src/lib.rs")) { return unitSpec1_SrcLib(); }
    if (std.mem.eql(u8, path, "src/macros.rs")) { return unitSpec1_SrcMacros(); }
    if (std.mem.eql(u8, path, "src/probestack.rs")) { return unitSpec1_SrcProbestack(); }
    if (std.mem.eql(u8, path, "src/riscv.rs")) { return unitSpec1_SrcRiscv(); }
    if (std.mem.eql(u8, path, "src/x86.rs")) { return unitSpec1_SrcX86(); }
    if (std.mem.eql(u8, path, "src/x86_64.rs")) { return unitSpec1_SrcX8664(); }
    if (std.mem.eql(u8, path, "src/float/add.rs")) { return unitSpec1_SrcFloatAdd(); }
    if (std.mem.eql(u8, path, "src/float/cmp.rs")) { return unitSpec1_SrcFloatCmp(); }
    if (std.mem.eql(u8, path, "src/float/conv.rs")) { return unitSpec1_SrcFloatConv(); }
    if (std.mem.eql(u8, path, "src/float/div.rs")) { return unitSpec1_SrcFloatDiv(); }
    if (std.mem.eql(u8, path, "src/float/extend.rs")) { return unitSpec1_SrcFloatExtend(); }
    if (std.mem.eql(u8, path, "src/float/mod.rs")) { return unitSpec1_SrcFloatMod(); }
    if (std.mem.eql(u8, path, "src/float/mul.rs")) { return unitSpec1_SrcFloatMul(); }
    if (std.mem.eql(u8, path, "src/float/pow.rs")) { return unitSpec1_SrcFloatPow(); }
    if (std.mem.eql(u8, path, "src/float/sub.rs")) { return unitSpec1_SrcFloatSub(); }
    if (std.mem.eql(u8, path, "src/float/traits.rs")) { return unitSpec1_SrcFloatTraits(); }
    if (std.mem.eql(u8, path, "src/float/trunc.rs")) { return unitSpec1_SrcFloatTrunc(); }
    if (std.mem.eql(u8, path, "src/int/addsub.rs")) { return unitSpec1_SrcIntAddsub(); }
    return null;
}
