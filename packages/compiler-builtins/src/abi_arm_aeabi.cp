// packages/compiler-builtins/src/abi_arm_aeabi.cp — arm Target Compiler-RT Intrinsic ABI Registry

const std = @import("std");

pub struct ArmAeabiIntrinsicInfo {
    pub symbol: []const u8;
    pub arch: []const u8;
    pub calling_conv: []const u8;
    pub weak_linkage: bool;
    pub no_mangle: bool;
    pub stack_probes: bool;
}

pub const ARMAEABI_INTRINSIC_COUNT: usize = 70;

// Target intrinsic `__aeabi_fadd` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFadd(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fadd", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFadd(): bool {
    return true;
}

// Target intrinsic `__aeabi_fsub` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFsub(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fsub", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFsub(): bool {
    return true;
}

// Target intrinsic `__aeabi_frsub` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFrsub(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_frsub", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFrsub(): bool {
    return true;
}

// Target intrinsic `__aeabi_fmul` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFmul(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fmul", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFmul(): bool {
    return true;
}

// Target intrinsic `__aeabi_fdiv` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFdiv(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fdiv", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFdiv(): bool {
    return true;
}

// Target intrinsic `__aeabi_dadd` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDadd(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_dadd", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDadd(): bool {
    return true;
}

// Target intrinsic `__aeabi_dsub` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDsub(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_dsub", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDsub(): bool {
    return true;
}

// Target intrinsic `__aeabi_drsub` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDrsub(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_drsub", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDrsub(): bool {
    return true;
}

// Target intrinsic `__aeabi_dmul` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDmul(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_dmul", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDmul(): bool {
    return true;
}

// Target intrinsic `__aeabi_ddiv` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDdiv(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_ddiv", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDdiv(): bool {
    return true;
}

// Target intrinsic `__aeabi_fcmpeq` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFcmpeq(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fcmpeq", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFcmpeq(): bool {
    return true;
}

// Target intrinsic `__aeabi_fcmplt` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFcmplt(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fcmplt", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFcmplt(): bool {
    return true;
}

// Target intrinsic `__aeabi_fcmple` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFcmple(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fcmple", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFcmple(): bool {
    return true;
}

// Target intrinsic `__aeabi_fcmpge` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFcmpge(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fcmpge", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFcmpge(): bool {
    return true;
}

// Target intrinsic `__aeabi_fcmpgt` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFcmpgt(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fcmpgt", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFcmpgt(): bool {
    return true;
}

// Target intrinsic `__aeabi_fcmpun` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiFcmpun(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_fcmpun", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiFcmpun(): bool {
    return true;
}

// Target intrinsic `__aeabi_dcmpeq` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDcmpeq(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_dcmpeq", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDcmpeq(): bool {
    return true;
}

// Target intrinsic `__aeabi_dcmplt` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDcmplt(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_dcmplt", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDcmplt(): bool {
    return true;
}

// Target intrinsic `__aeabi_dcmple` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDcmple(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_dcmple", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDcmple(): bool {
    return true;
}

// Target intrinsic `__aeabi_dcmpge` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDcmpge(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_dcmpge", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDcmpge(): bool {
    return true;
}

// Target intrinsic `__aeabi_dcmpgt` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDcmpgt(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_dcmpgt", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDcmpgt(): bool {
    return true;
}

// Target intrinsic `__aeabi_dcmpun` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiDcmpun(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_dcmpun", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiDcmpun(): bool {
    return true;
}

// Target intrinsic `__aeabi_f2d` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiF2d(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_f2d", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiF2d(): bool {
    return true;
}

// Target intrinsic `__aeabi_d2f` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiD2f(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_d2f", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiD2f(): bool {
    return true;
}

// Target intrinsic `__aeabi_f2h` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiF2h(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_f2h", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiF2h(): bool {
    return true;
}

// Target intrinsic `__aeabi_h2f` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiH2f(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_h2f", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiH2f(): bool {
    return true;
}

// Target intrinsic `__aeabi_i2f` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiI2f(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_i2f", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiI2f(): bool {
    return true;
}

// Target intrinsic `__aeabi_ui2f` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUi2f(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_ui2f", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUi2f(): bool {
    return true;
}

// Target intrinsic `__aeabi_l2f` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiL2f(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_l2f", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiL2f(): bool {
    return true;
}

// Target intrinsic `__aeabi_ul2f` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUl2f(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_ul2f", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUl2f(): bool {
    return true;
}

// Target intrinsic `__aeabi_i2d` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiI2d(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_i2d", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiI2d(): bool {
    return true;
}

// Target intrinsic `__aeabi_ui2d` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUi2d(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_ui2d", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUi2d(): bool {
    return true;
}

// Target intrinsic `__aeabi_l2d` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiL2d(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_l2d", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiL2d(): bool {
    return true;
}

// Target intrinsic `__aeabi_ul2d` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUl2d(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_ul2d", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUl2d(): bool {
    return true;
}

// Target intrinsic `__aeabi_f2iz` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiF2iz(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_f2iz", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiF2iz(): bool {
    return true;
}

// Target intrinsic `__aeabi_f2uiz` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiF2uiz(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_f2uiz", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiF2uiz(): bool {
    return true;
}

// Target intrinsic `__aeabi_f2lz` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiF2lz(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_f2lz", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiF2lz(): bool {
    return true;
}

// Target intrinsic `__aeabi_f2ulz` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiF2ulz(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_f2ulz", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiF2ulz(): bool {
    return true;
}

// Target intrinsic `__aeabi_d2iz` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiD2iz(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_d2iz", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiD2iz(): bool {
    return true;
}

// Target intrinsic `__aeabi_d2uiz` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiD2uiz(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_d2uiz", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiD2uiz(): bool {
    return true;
}

// Target intrinsic `__aeabi_d2lz` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiD2lz(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_d2lz", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiD2lz(): bool {
    return true;
}

// Target intrinsic `__aeabi_d2ulz` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiD2ulz(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_d2ulz", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiD2ulz(): bool {
    return true;
}

// Target intrinsic `__aeabi_idiv` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiIdiv(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_idiv", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiIdiv(): bool {
    return true;
}

// Target intrinsic `__aeabi_uidiv` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUidiv(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_uidiv", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUidiv(): bool {
    return true;
}

// Target intrinsic `__aeabi_idivmod` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiIdivmod(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_idivmod", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiIdivmod(): bool {
    return true;
}

// Target intrinsic `__aeabi_uidivmod` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUidivmod(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_uidivmod", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUidivmod(): bool {
    return true;
}

// Target intrinsic `__aeabi_ldivmod` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiLdivmod(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_ldivmod", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiLdivmod(): bool {
    return true;
}

// Target intrinsic `__aeabi_uldivmod` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUldivmod(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_uldivmod", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUldivmod(): bool {
    return true;
}

// Target intrinsic `__aeabi_lmul` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiLmul(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_lmul", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiLmul(): bool {
    return true;
}

// Target intrinsic `__aeabi_llsl` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiLlsl(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_llsl", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiLlsl(): bool {
    return true;
}

// Target intrinsic `__aeabi_llsr` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiLlsr(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_llsr", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiLlsr(): bool {
    return true;
}

// Target intrinsic `__aeabi_lasr` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiLasr(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_lasr", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiLasr(): bool {
    return true;
}

// Target intrinsic `__aeabi_lcmp` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiLcmp(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_lcmp", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiLcmp(): bool {
    return true;
}

// Target intrinsic `__aeabi_ulcmp` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUlcmp(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_ulcmp", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUlcmp(): bool {
    return true;
}

// Target intrinsic `__aeabi_memcpy` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemcpy(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memcpy", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemcpy(): bool {
    return true;
}

// Target intrinsic `__aeabi_memcpy4` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemcpy4(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memcpy4", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemcpy4(): bool {
    return true;
}

// Target intrinsic `__aeabi_memcpy8` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemcpy8(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memcpy8", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemcpy8(): bool {
    return true;
}

// Target intrinsic `__aeabi_memmove` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemmove(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memmove", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemmove(): bool {
    return true;
}

// Target intrinsic `__aeabi_memmove4` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemmove4(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memmove4", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemmove4(): bool {
    return true;
}

// Target intrinsic `__aeabi_memmove8` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemmove8(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memmove8", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemmove8(): bool {
    return true;
}

// Target intrinsic `__aeabi_memset` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemset(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memset", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemset(): bool {
    return true;
}

// Target intrinsic `__aeabi_memset4` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemset4(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memset4", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemset4(): bool {
    return true;
}

// Target intrinsic `__aeabi_memset8` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemset8(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memset8", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemset8(): bool {
    return true;
}

// Target intrinsic `__aeabi_memclr` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemclr(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memclr", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemclr(): bool {
    return true;
}

// Target intrinsic `__aeabi_memclr4` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemclr4(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memclr4", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemclr4(): bool {
    return true;
}

// Target intrinsic `__aeabi_memclr8` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiMemclr8(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_memclr8", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiMemclr8(): bool {
    return true;
}

// Target intrinsic `__aeabi_unwind_cpp_pr0` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUnwindCppPr0(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_unwind_cpp_pr0", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUnwindCppPr0(): bool {
    return true;
}

// Target intrinsic `__aeabi_unwind_cpp_pr1` (arm, cc=aapcs)
pub fn infoArmAeabiAeabiUnwindCppPr1(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__aeabi_unwind_cpp_pr1", arch: "arm", calling_conv: "aapcs", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiAeabiUnwindCppPr1(): bool {
    return true;
}

// Target intrinsic `__sync_synchronize` (arm, cc=C)
pub fn infoArmAeabiSyncSynchronize(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__sync_synchronize", arch: "arm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiSyncSynchronize(): bool {
    return true;
}

// Target intrinsic `__clear_cache` (arm, cc=C)
pub fn infoArmAeabiClearCache(): ArmAeabiIntrinsicInfo {
    return ArmAeabiIntrinsicInfo { symbol: "__clear_cache", arch: "arm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolArmAeabiClearCache(): bool {
    return true;
}

pub fn lookupArmAeabiIntrinsic(name: []const u8): (ArmAeabiIntrinsicInfo)? {
    if (std.mem.eql(u8, name, "__aeabi_fadd")) { return infoArmAeabiAeabiFadd(); }
    if (std.mem.eql(u8, name, "__aeabi_fsub")) { return infoArmAeabiAeabiFsub(); }
    if (std.mem.eql(u8, name, "__aeabi_frsub")) { return infoArmAeabiAeabiFrsub(); }
    if (std.mem.eql(u8, name, "__aeabi_fmul")) { return infoArmAeabiAeabiFmul(); }
    if (std.mem.eql(u8, name, "__aeabi_fdiv")) { return infoArmAeabiAeabiFdiv(); }
    if (std.mem.eql(u8, name, "__aeabi_dadd")) { return infoArmAeabiAeabiDadd(); }
    if (std.mem.eql(u8, name, "__aeabi_dsub")) { return infoArmAeabiAeabiDsub(); }
    if (std.mem.eql(u8, name, "__aeabi_drsub")) { return infoArmAeabiAeabiDrsub(); }
    if (std.mem.eql(u8, name, "__aeabi_dmul")) { return infoArmAeabiAeabiDmul(); }
    if (std.mem.eql(u8, name, "__aeabi_ddiv")) { return infoArmAeabiAeabiDdiv(); }
    if (std.mem.eql(u8, name, "__aeabi_fcmpeq")) { return infoArmAeabiAeabiFcmpeq(); }
    if (std.mem.eql(u8, name, "__aeabi_fcmplt")) { return infoArmAeabiAeabiFcmplt(); }
    if (std.mem.eql(u8, name, "__aeabi_fcmple")) { return infoArmAeabiAeabiFcmple(); }
    if (std.mem.eql(u8, name, "__aeabi_fcmpge")) { return infoArmAeabiAeabiFcmpge(); }
    if (std.mem.eql(u8, name, "__aeabi_fcmpgt")) { return infoArmAeabiAeabiFcmpgt(); }
    if (std.mem.eql(u8, name, "__aeabi_fcmpun")) { return infoArmAeabiAeabiFcmpun(); }
    if (std.mem.eql(u8, name, "__aeabi_dcmpeq")) { return infoArmAeabiAeabiDcmpeq(); }
    if (std.mem.eql(u8, name, "__aeabi_dcmplt")) { return infoArmAeabiAeabiDcmplt(); }
    if (std.mem.eql(u8, name, "__aeabi_dcmple")) { return infoArmAeabiAeabiDcmple(); }
    if (std.mem.eql(u8, name, "__aeabi_dcmpge")) { return infoArmAeabiAeabiDcmpge(); }
    if (std.mem.eql(u8, name, "__aeabi_dcmpgt")) { return infoArmAeabiAeabiDcmpgt(); }
    if (std.mem.eql(u8, name, "__aeabi_dcmpun")) { return infoArmAeabiAeabiDcmpun(); }
    if (std.mem.eql(u8, name, "__aeabi_f2d")) { return infoArmAeabiAeabiF2d(); }
    if (std.mem.eql(u8, name, "__aeabi_d2f")) { return infoArmAeabiAeabiD2f(); }
    if (std.mem.eql(u8, name, "__aeabi_f2h")) { return infoArmAeabiAeabiF2h(); }
    if (std.mem.eql(u8, name, "__aeabi_h2f")) { return infoArmAeabiAeabiH2f(); }
    if (std.mem.eql(u8, name, "__aeabi_i2f")) { return infoArmAeabiAeabiI2f(); }
    if (std.mem.eql(u8, name, "__aeabi_ui2f")) { return infoArmAeabiAeabiUi2f(); }
    if (std.mem.eql(u8, name, "__aeabi_l2f")) { return infoArmAeabiAeabiL2f(); }
    if (std.mem.eql(u8, name, "__aeabi_ul2f")) { return infoArmAeabiAeabiUl2f(); }
    if (std.mem.eql(u8, name, "__aeabi_i2d")) { return infoArmAeabiAeabiI2d(); }
    if (std.mem.eql(u8, name, "__aeabi_ui2d")) { return infoArmAeabiAeabiUi2d(); }
    if (std.mem.eql(u8, name, "__aeabi_l2d")) { return infoArmAeabiAeabiL2d(); }
    if (std.mem.eql(u8, name, "__aeabi_ul2d")) { return infoArmAeabiAeabiUl2d(); }
    if (std.mem.eql(u8, name, "__aeabi_f2iz")) { return infoArmAeabiAeabiF2iz(); }
    if (std.mem.eql(u8, name, "__aeabi_f2uiz")) { return infoArmAeabiAeabiF2uiz(); }
    if (std.mem.eql(u8, name, "__aeabi_f2lz")) { return infoArmAeabiAeabiF2lz(); }
    if (std.mem.eql(u8, name, "__aeabi_f2ulz")) { return infoArmAeabiAeabiF2ulz(); }
    if (std.mem.eql(u8, name, "__aeabi_d2iz")) { return infoArmAeabiAeabiD2iz(); }
    if (std.mem.eql(u8, name, "__aeabi_d2uiz")) { return infoArmAeabiAeabiD2uiz(); }
    if (std.mem.eql(u8, name, "__aeabi_d2lz")) { return infoArmAeabiAeabiD2lz(); }
    if (std.mem.eql(u8, name, "__aeabi_d2ulz")) { return infoArmAeabiAeabiD2ulz(); }
    if (std.mem.eql(u8, name, "__aeabi_idiv")) { return infoArmAeabiAeabiIdiv(); }
    if (std.mem.eql(u8, name, "__aeabi_uidiv")) { return infoArmAeabiAeabiUidiv(); }
    if (std.mem.eql(u8, name, "__aeabi_idivmod")) { return infoArmAeabiAeabiIdivmod(); }
    if (std.mem.eql(u8, name, "__aeabi_uidivmod")) { return infoArmAeabiAeabiUidivmod(); }
    if (std.mem.eql(u8, name, "__aeabi_ldivmod")) { return infoArmAeabiAeabiLdivmod(); }
    if (std.mem.eql(u8, name, "__aeabi_uldivmod")) { return infoArmAeabiAeabiUldivmod(); }
    if (std.mem.eql(u8, name, "__aeabi_lmul")) { return infoArmAeabiAeabiLmul(); }
    if (std.mem.eql(u8, name, "__aeabi_llsl")) { return infoArmAeabiAeabiLlsl(); }
    if (std.mem.eql(u8, name, "__aeabi_llsr")) { return infoArmAeabiAeabiLlsr(); }
    if (std.mem.eql(u8, name, "__aeabi_lasr")) { return infoArmAeabiAeabiLasr(); }
    if (std.mem.eql(u8, name, "__aeabi_lcmp")) { return infoArmAeabiAeabiLcmp(); }
    if (std.mem.eql(u8, name, "__aeabi_ulcmp")) { return infoArmAeabiAeabiUlcmp(); }
    if (std.mem.eql(u8, name, "__aeabi_memcpy")) { return infoArmAeabiAeabiMemcpy(); }
    if (std.mem.eql(u8, name, "__aeabi_memcpy4")) { return infoArmAeabiAeabiMemcpy4(); }
    if (std.mem.eql(u8, name, "__aeabi_memcpy8")) { return infoArmAeabiAeabiMemcpy8(); }
    if (std.mem.eql(u8, name, "__aeabi_memmove")) { return infoArmAeabiAeabiMemmove(); }
    if (std.mem.eql(u8, name, "__aeabi_memmove4")) { return infoArmAeabiAeabiMemmove4(); }
    if (std.mem.eql(u8, name, "__aeabi_memmove8")) { return infoArmAeabiAeabiMemmove8(); }
    if (std.mem.eql(u8, name, "__aeabi_memset")) { return infoArmAeabiAeabiMemset(); }
    if (std.mem.eql(u8, name, "__aeabi_memset4")) { return infoArmAeabiAeabiMemset4(); }
    if (std.mem.eql(u8, name, "__aeabi_memset8")) { return infoArmAeabiAeabiMemset8(); }
    if (std.mem.eql(u8, name, "__aeabi_memclr")) { return infoArmAeabiAeabiMemclr(); }
    if (std.mem.eql(u8, name, "__aeabi_memclr4")) { return infoArmAeabiAeabiMemclr4(); }
    if (std.mem.eql(u8, name, "__aeabi_memclr8")) { return infoArmAeabiAeabiMemclr8(); }
    if (std.mem.eql(u8, name, "__aeabi_unwind_cpp_pr0")) { return infoArmAeabiAeabiUnwindCppPr0(); }
    if (std.mem.eql(u8, name, "__aeabi_unwind_cpp_pr1")) { return infoArmAeabiAeabiUnwindCppPr1(); }
    if (std.mem.eql(u8, name, "__sync_synchronize")) { return infoArmAeabiSyncSynchronize(); }
    if (std.mem.eql(u8, name, "__clear_cache")) { return infoArmAeabiClearCache(); }
    return null;
}
