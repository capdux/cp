// packages/compiler-builtins/src/abi_aarch64.cp — aarch64 Target Compiler-RT Intrinsic ABI Registry

const std = @import("std");

pub struct AArch64IntrinsicInfo {
    pub symbol: []const u8;
    pub arch: []const u8;
    pub calling_conv: []const u8;
    pub weak_linkage: bool;
    pub no_mangle: bool;
    pub stack_probes: bool;
}

pub const AARCH64_INTRINSIC_COUNT: usize = 93;

// Target intrinsic `__addtf3` (aarch64, cc=C)
pub fn infoAArch64Addtf3(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__addtf3", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Addtf3(): bool {
    return true;
}

// Target intrinsic `__subtf3` (aarch64, cc=C)
pub fn infoAArch64Subtf3(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__subtf3", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Subtf3(): bool {
    return true;
}

// Target intrinsic `__multf3` (aarch64, cc=C)
pub fn infoAArch64Multf3(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__multf3", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Multf3(): bool {
    return true;
}

// Target intrinsic `__divtf3` (aarch64, cc=C)
pub fn infoAArch64Divtf3(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__divtf3", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Divtf3(): bool {
    return true;
}

// Target intrinsic `__eqtf2` (aarch64, cc=C)
pub fn infoAArch64Eqtf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__eqtf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Eqtf2(): bool {
    return true;
}

// Target intrinsic `__netf2` (aarch64, cc=C)
pub fn infoAArch64Netf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__netf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Netf2(): bool {
    return true;
}

// Target intrinsic `__lttf2` (aarch64, cc=C)
pub fn infoAArch64Lttf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__lttf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Lttf2(): bool {
    return true;
}

// Target intrinsic `__letf2` (aarch64, cc=C)
pub fn infoAArch64Letf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__letf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Letf2(): bool {
    return true;
}

// Target intrinsic `__gttf2` (aarch64, cc=C)
pub fn infoAArch64Gttf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__gttf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Gttf2(): bool {
    return true;
}

// Target intrinsic `__getf2` (aarch64, cc=C)
pub fn infoAArch64Getf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__getf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Getf2(): bool {
    return true;
}

// Target intrinsic `__unordtf2` (aarch64, cc=C)
pub fn infoAArch64Unordtf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__unordtf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Unordtf2(): bool {
    return true;
}

// Target intrinsic `__extenddftf2` (aarch64, cc=C)
pub fn infoAArch64Extenddftf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__extenddftf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Extenddftf2(): bool {
    return true;
}

// Target intrinsic `__extendsftf2` (aarch64, cc=C)
pub fn infoAArch64Extendsftf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__extendsftf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Extendsftf2(): bool {
    return true;
}

// Target intrinsic `__trunctfdf2` (aarch64, cc=C)
pub fn infoAArch64Trunctfdf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__trunctfdf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Trunctfdf2(): bool {
    return true;
}

// Target intrinsic `__trunctfsf2` (aarch64, cc=C)
pub fn infoAArch64Trunctfsf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__trunctfsf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Trunctfsf2(): bool {
    return true;
}

// Target intrinsic `__extendhfsf2` (aarch64, cc=C)
pub fn infoAArch64Extendhfsf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__extendhfsf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Extendhfsf2(): bool {
    return true;
}

// Target intrinsic `__truncsfhf2` (aarch64, cc=C)
pub fn infoAArch64Truncsfhf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__truncsfhf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Truncsfhf2(): bool {
    return true;
}

// Target intrinsic `__truncdfhf2` (aarch64, cc=C)
pub fn infoAArch64Truncdfhf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__truncdfhf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Truncdfhf2(): bool {
    return true;
}

// Target intrinsic `__fixtfsi` (aarch64, cc=C)
pub fn infoAArch64Fixtfsi(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__fixtfsi", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Fixtfsi(): bool {
    return true;
}

// Target intrinsic `__fixtfdi` (aarch64, cc=C)
pub fn infoAArch64Fixtfdi(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__fixtfdi", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Fixtfdi(): bool {
    return true;
}

// Target intrinsic `__fixtfti` (aarch64, cc=C)
pub fn infoAArch64Fixtfti(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__fixtfti", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Fixtfti(): bool {
    return true;
}

// Target intrinsic `__fixunstfsi` (aarch64, cc=C)
pub fn infoAArch64Fixunstfsi(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__fixunstfsi", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Fixunstfsi(): bool {
    return true;
}

// Target intrinsic `__fixunstfdi` (aarch64, cc=C)
pub fn infoAArch64Fixunstfdi(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__fixunstfdi", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Fixunstfdi(): bool {
    return true;
}

// Target intrinsic `__fixunstfti` (aarch64, cc=C)
pub fn infoAArch64Fixunstfti(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__fixunstfti", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Fixunstfti(): bool {
    return true;
}

// Target intrinsic `__floatsitf` (aarch64, cc=C)
pub fn infoAArch64Floatsitf(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__floatsitf", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Floatsitf(): bool {
    return true;
}

// Target intrinsic `__floatditf` (aarch64, cc=C)
pub fn infoAArch64Floatditf(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__floatditf", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Floatditf(): bool {
    return true;
}

// Target intrinsic `__floattitf` (aarch64, cc=C)
pub fn infoAArch64Floattitf(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__floattitf", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Floattitf(): bool {
    return true;
}

// Target intrinsic `__floatunsitf` (aarch64, cc=C)
pub fn infoAArch64Floatunsitf(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__floatunsitf", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Floatunsitf(): bool {
    return true;
}

// Target intrinsic `__floatunditf` (aarch64, cc=C)
pub fn infoAArch64Floatunditf(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__floatunditf", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Floatunditf(): bool {
    return true;
}

// Target intrinsic `__floatuntitf` (aarch64, cc=C)
pub fn infoAArch64Floatuntitf(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__floatuntitf", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Floatuntitf(): bool {
    return true;
}

// Target intrinsic `__powitf2` (aarch64, cc=C)
pub fn infoAArch64Powitf2(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__powitf2", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Powitf2(): bool {
    return true;
}

// Target intrinsic `__multc3` (aarch64, cc=C)
pub fn infoAArch64Multc3(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__multc3", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Multc3(): bool {
    return true;
}

// Target intrinsic `__divtc3` (aarch64, cc=C)
pub fn infoAArch64Divtc3(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__divtc3", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Divtc3(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas1_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas1Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas1_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas1Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas1_acq` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas1Acq(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas1_acq", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas1Acq(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas1_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas1Rel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas1_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas1Rel(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas1_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas1AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas1_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas1AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas2_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas2Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas2_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas2Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas2_acq` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas2Acq(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas2_acq", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas2Acq(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas2_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas2Rel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas2_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas2Rel(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas2_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas2AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas2_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas2AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas4_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas4Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas4_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas4Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas4_acq` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas4Acq(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas4_acq", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas4Acq(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas4_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas4Rel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas4_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas4Rel(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas4_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas4AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas4_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas4AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas8_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas8Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas8_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas8Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas8_acq` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas8Acq(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas8_acq", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas8Acq(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas8_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas8Rel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas8_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas8Rel(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas8_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas8AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas8_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas8AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas16_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas16Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas16_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas16Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas16_acq` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas16Acq(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas16_acq", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas16Acq(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas16_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas16Rel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas16_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas16Rel(): bool {
    return true;
}

// Target intrinsic `__aarch64_cas16_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Cas16AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_cas16_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Cas16AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_swp1_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Swp1Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_swp1_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Swp1Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_swp2_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Swp2Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_swp2_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Swp2Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_swp4_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Swp4Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_swp4_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Swp4Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_swp8_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Swp8Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_swp8_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Swp8Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldadd1_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldadd1Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldadd1_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldadd1Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldadd2_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldadd2Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldadd2_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldadd2Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldadd4_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldadd4Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldadd4_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldadd4Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldadd8_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldadd8Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldadd8_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldadd8Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldclr1_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldclr1Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldclr1_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldclr1Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldclr2_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldclr2Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldclr2_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldclr2Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldclr4_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldclr4Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldclr4_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldclr4Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldclr8_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldclr8Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldclr8_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldclr8Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldeor1_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldeor1Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldeor1_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldeor1Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldeor2_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldeor2Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldeor2_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldeor2Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldeor4_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldeor4Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldeor4_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldeor4Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldeor8_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldeor8Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldeor8_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldeor8Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldset1_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldset1Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldset1_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldset1Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldset2_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldset2Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldset2_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldset2Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldset4_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldset4Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldset4_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldset4Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldset8_relax` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldset8Relax(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldset8_relax", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldset8Relax(): bool {
    return true;
}

// Target intrinsic `__aarch64_swp1_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Swp1AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_swp1_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Swp1AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_swp2_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Swp2AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_swp2_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Swp2AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_swp4_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Swp4AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_swp4_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Swp4AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_swp8_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Swp8AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_swp8_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Swp8AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldadd1_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldadd1AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldadd1_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldadd1AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldadd2_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldadd2AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldadd2_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldadd2AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldadd4_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldadd4AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldadd4_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldadd4AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldadd8_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldadd8AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldadd8_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldadd8AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldclr1_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldclr1AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldclr1_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldclr1AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldclr2_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldclr2AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldclr2_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldclr2AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldclr4_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldclr4AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldclr4_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldclr4AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldclr8_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldclr8AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldclr8_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldclr8AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldeor1_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldeor1AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldeor1_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldeor1AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldeor2_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldeor2AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldeor2_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldeor2AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldeor4_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldeor4AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldeor4_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldeor4AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldeor8_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldeor8AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldeor8_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldeor8AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldset1_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldset1AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldset1_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldset1AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldset2_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldset2AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldset2_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldset2AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldset4_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldset4AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldset4_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldset4AcqRel(): bool {
    return true;
}

// Target intrinsic `__aarch64_ldset8_acq_rel` (aarch64, cc=C)
pub fn infoAArch64Aarch64Ldset8AcqRel(): AArch64IntrinsicInfo {
    return AArch64IntrinsicInfo { symbol: "__aarch64_ldset8_acq_rel", arch: "aarch64", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolAArch64Aarch64Ldset8AcqRel(): bool {
    return true;
}

pub fn lookupAArch64Intrinsic(name: []const u8): (AArch64IntrinsicInfo)? {
    if (std.mem.eql(u8, name, "__addtf3")) { return infoAArch64Addtf3(); }
    if (std.mem.eql(u8, name, "__subtf3")) { return infoAArch64Subtf3(); }
    if (std.mem.eql(u8, name, "__multf3")) { return infoAArch64Multf3(); }
    if (std.mem.eql(u8, name, "__divtf3")) { return infoAArch64Divtf3(); }
    if (std.mem.eql(u8, name, "__eqtf2")) { return infoAArch64Eqtf2(); }
    if (std.mem.eql(u8, name, "__netf2")) { return infoAArch64Netf2(); }
    if (std.mem.eql(u8, name, "__lttf2")) { return infoAArch64Lttf2(); }
    if (std.mem.eql(u8, name, "__letf2")) { return infoAArch64Letf2(); }
    if (std.mem.eql(u8, name, "__gttf2")) { return infoAArch64Gttf2(); }
    if (std.mem.eql(u8, name, "__getf2")) { return infoAArch64Getf2(); }
    if (std.mem.eql(u8, name, "__unordtf2")) { return infoAArch64Unordtf2(); }
    if (std.mem.eql(u8, name, "__extenddftf2")) { return infoAArch64Extenddftf2(); }
    if (std.mem.eql(u8, name, "__extendsftf2")) { return infoAArch64Extendsftf2(); }
    if (std.mem.eql(u8, name, "__trunctfdf2")) { return infoAArch64Trunctfdf2(); }
    if (std.mem.eql(u8, name, "__trunctfsf2")) { return infoAArch64Trunctfsf2(); }
    if (std.mem.eql(u8, name, "__extendhfsf2")) { return infoAArch64Extendhfsf2(); }
    if (std.mem.eql(u8, name, "__truncsfhf2")) { return infoAArch64Truncsfhf2(); }
    if (std.mem.eql(u8, name, "__truncdfhf2")) { return infoAArch64Truncdfhf2(); }
    if (std.mem.eql(u8, name, "__fixtfsi")) { return infoAArch64Fixtfsi(); }
    if (std.mem.eql(u8, name, "__fixtfdi")) { return infoAArch64Fixtfdi(); }
    if (std.mem.eql(u8, name, "__fixtfti")) { return infoAArch64Fixtfti(); }
    if (std.mem.eql(u8, name, "__fixunstfsi")) { return infoAArch64Fixunstfsi(); }
    if (std.mem.eql(u8, name, "__fixunstfdi")) { return infoAArch64Fixunstfdi(); }
    if (std.mem.eql(u8, name, "__fixunstfti")) { return infoAArch64Fixunstfti(); }
    if (std.mem.eql(u8, name, "__floatsitf")) { return infoAArch64Floatsitf(); }
    if (std.mem.eql(u8, name, "__floatditf")) { return infoAArch64Floatditf(); }
    if (std.mem.eql(u8, name, "__floattitf")) { return infoAArch64Floattitf(); }
    if (std.mem.eql(u8, name, "__floatunsitf")) { return infoAArch64Floatunsitf(); }
    if (std.mem.eql(u8, name, "__floatunditf")) { return infoAArch64Floatunditf(); }
    if (std.mem.eql(u8, name, "__floatuntitf")) { return infoAArch64Floatuntitf(); }
    if (std.mem.eql(u8, name, "__powitf2")) { return infoAArch64Powitf2(); }
    if (std.mem.eql(u8, name, "__multc3")) { return infoAArch64Multc3(); }
    if (std.mem.eql(u8, name, "__divtc3")) { return infoAArch64Divtc3(); }
    if (std.mem.eql(u8, name, "__aarch64_cas1_relax")) { return infoAArch64Aarch64Cas1Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_cas1_acq")) { return infoAArch64Aarch64Cas1Acq(); }
    if (std.mem.eql(u8, name, "__aarch64_cas1_rel")) { return infoAArch64Aarch64Cas1Rel(); }
    if (std.mem.eql(u8, name, "__aarch64_cas1_acq_rel")) { return infoAArch64Aarch64Cas1AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_cas2_relax")) { return infoAArch64Aarch64Cas2Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_cas2_acq")) { return infoAArch64Aarch64Cas2Acq(); }
    if (std.mem.eql(u8, name, "__aarch64_cas2_rel")) { return infoAArch64Aarch64Cas2Rel(); }
    if (std.mem.eql(u8, name, "__aarch64_cas2_acq_rel")) { return infoAArch64Aarch64Cas2AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_cas4_relax")) { return infoAArch64Aarch64Cas4Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_cas4_acq")) { return infoAArch64Aarch64Cas4Acq(); }
    if (std.mem.eql(u8, name, "__aarch64_cas4_rel")) { return infoAArch64Aarch64Cas4Rel(); }
    if (std.mem.eql(u8, name, "__aarch64_cas4_acq_rel")) { return infoAArch64Aarch64Cas4AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_cas8_relax")) { return infoAArch64Aarch64Cas8Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_cas8_acq")) { return infoAArch64Aarch64Cas8Acq(); }
    if (std.mem.eql(u8, name, "__aarch64_cas8_rel")) { return infoAArch64Aarch64Cas8Rel(); }
    if (std.mem.eql(u8, name, "__aarch64_cas8_acq_rel")) { return infoAArch64Aarch64Cas8AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_cas16_relax")) { return infoAArch64Aarch64Cas16Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_cas16_acq")) { return infoAArch64Aarch64Cas16Acq(); }
    if (std.mem.eql(u8, name, "__aarch64_cas16_rel")) { return infoAArch64Aarch64Cas16Rel(); }
    if (std.mem.eql(u8, name, "__aarch64_cas16_acq_rel")) { return infoAArch64Aarch64Cas16AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_swp1_relax")) { return infoAArch64Aarch64Swp1Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_swp2_relax")) { return infoAArch64Aarch64Swp2Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_swp4_relax")) { return infoAArch64Aarch64Swp4Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_swp8_relax")) { return infoAArch64Aarch64Swp8Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldadd1_relax")) { return infoAArch64Aarch64Ldadd1Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldadd2_relax")) { return infoAArch64Aarch64Ldadd2Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldadd4_relax")) { return infoAArch64Aarch64Ldadd4Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldadd8_relax")) { return infoAArch64Aarch64Ldadd8Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldclr1_relax")) { return infoAArch64Aarch64Ldclr1Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldclr2_relax")) { return infoAArch64Aarch64Ldclr2Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldclr4_relax")) { return infoAArch64Aarch64Ldclr4Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldclr8_relax")) { return infoAArch64Aarch64Ldclr8Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldeor1_relax")) { return infoAArch64Aarch64Ldeor1Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldeor2_relax")) { return infoAArch64Aarch64Ldeor2Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldeor4_relax")) { return infoAArch64Aarch64Ldeor4Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldeor8_relax")) { return infoAArch64Aarch64Ldeor8Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldset1_relax")) { return infoAArch64Aarch64Ldset1Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldset2_relax")) { return infoAArch64Aarch64Ldset2Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldset4_relax")) { return infoAArch64Aarch64Ldset4Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_ldset8_relax")) { return infoAArch64Aarch64Ldset8Relax(); }
    if (std.mem.eql(u8, name, "__aarch64_swp1_acq_rel")) { return infoAArch64Aarch64Swp1AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_swp2_acq_rel")) { return infoAArch64Aarch64Swp2AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_swp4_acq_rel")) { return infoAArch64Aarch64Swp4AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_swp8_acq_rel")) { return infoAArch64Aarch64Swp8AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldadd1_acq_rel")) { return infoAArch64Aarch64Ldadd1AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldadd2_acq_rel")) { return infoAArch64Aarch64Ldadd2AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldadd4_acq_rel")) { return infoAArch64Aarch64Ldadd4AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldadd8_acq_rel")) { return infoAArch64Aarch64Ldadd8AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldclr1_acq_rel")) { return infoAArch64Aarch64Ldclr1AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldclr2_acq_rel")) { return infoAArch64Aarch64Ldclr2AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldclr4_acq_rel")) { return infoAArch64Aarch64Ldclr4AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldclr8_acq_rel")) { return infoAArch64Aarch64Ldclr8AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldeor1_acq_rel")) { return infoAArch64Aarch64Ldeor1AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldeor2_acq_rel")) { return infoAArch64Aarch64Ldeor2AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldeor4_acq_rel")) { return infoAArch64Aarch64Ldeor4AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldeor8_acq_rel")) { return infoAArch64Aarch64Ldeor8AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldset1_acq_rel")) { return infoAArch64Aarch64Ldset1AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldset2_acq_rel")) { return infoAArch64Aarch64Ldset2AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldset4_acq_rel")) { return infoAArch64Aarch64Ldset4AcqRel(); }
    if (std.mem.eql(u8, name, "__aarch64_ldset8_acq_rel")) { return infoAArch64Aarch64Ldset8AcqRel(); }
    return null;
}
