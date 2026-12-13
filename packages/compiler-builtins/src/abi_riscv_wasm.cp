// packages/compiler-builtins/src/abi_riscv_wasm.cp — riscv_wasm Target Compiler-RT Intrinsic ABI Registry

const std = @import("std");

pub struct RiscvWasmIntrinsicInfo {
    pub symbol: []const u8;
    pub arch: []const u8;
    pub calling_conv: []const u8;
    pub weak_linkage: bool;
    pub no_mangle: bool;
    pub stack_probes: bool;
}

pub const RISCVWASM_INTRINSIC_COUNT: usize = 57;

// Target intrinsic `__mulsi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmMulsi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__mulsi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmMulsi3(): bool {
    return true;
}

// Target intrinsic `__muldi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmMuldi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__muldi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmMuldi3(): bool {
    return true;
}

// Target intrinsic `__divsi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmDivsi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__divsi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmDivsi3(): bool {
    return true;
}

// Target intrinsic `__udivsi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmUdivsi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__udivsi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmUdivsi3(): bool {
    return true;
}

// Target intrinsic `__modsi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmModsi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__modsi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmModsi3(): bool {
    return true;
}

// Target intrinsic `__umodsi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmUmodsi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__umodsi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmUmodsi3(): bool {
    return true;
}

// Target intrinsic `__divdi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmDivdi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__divdi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmDivdi3(): bool {
    return true;
}

// Target intrinsic `__udivdi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmUdivdi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__udivdi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmUdivdi3(): bool {
    return true;
}

// Target intrinsic `__moddi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmModdi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__moddi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmModdi3(): bool {
    return true;
}

// Target intrinsic `__umoddi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmUmoddi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__umoddi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmUmoddi3(): bool {
    return true;
}

// Target intrinsic `__divmodsi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmDivmodsi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__divmodsi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmDivmodsi4(): bool {
    return true;
}

// Target intrinsic `__udivmodsi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmUdivmodsi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__udivmodsi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmUdivmodsi4(): bool {
    return true;
}

// Target intrinsic `__divmoddi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmDivmoddi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__divmoddi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmDivmoddi4(): bool {
    return true;
}

// Target intrinsic `__udivmoddi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmUdivmoddi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__udivmoddi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmUdivmoddi4(): bool {
    return true;
}

// Target intrinsic `__ashldi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmAshldi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__ashldi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmAshldi3(): bool {
    return true;
}

// Target intrinsic `__ashrdi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmAshrdi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__ashrdi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmAshrdi3(): bool {
    return true;
}

// Target intrinsic `__lshrdi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmLshrdi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__lshrdi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmLshrdi3(): bool {
    return true;
}

// Target intrinsic `__addvsi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmAddvsi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__addvsi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmAddvsi3(): bool {
    return true;
}

// Target intrinsic `__addvdi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmAddvdi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__addvdi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmAddvdi3(): bool {
    return true;
}

// Target intrinsic `__subvsi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmSubvsi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__subvsi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmSubvsi3(): bool {
    return true;
}

// Target intrinsic `__subvdi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmSubvdi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__subvdi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmSubvdi3(): bool {
    return true;
}

// Target intrinsic `__mulvsi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmMulvsi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__mulvsi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmMulvsi3(): bool {
    return true;
}

// Target intrinsic `__mulvdi3` (riscv_wasm, cc=C)
pub fn infoRiscvWasmMulvdi3(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__mulvdi3", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmMulvdi3(): bool {
    return true;
}

// Target intrinsic `__negvsi2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmNegvsi2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__negvsi2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmNegvsi2(): bool {
    return true;
}

// Target intrinsic `__negvdi2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmNegvdi2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__negvdi2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmNegvdi2(): bool {
    return true;
}

// Target intrinsic `__absvsi2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmAbsvsi2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__absvsi2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmAbsvsi2(): bool {
    return true;
}

// Target intrinsic `__absvdi2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmAbsvdi2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__absvdi2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmAbsvdi2(): bool {
    return true;
}

// Target intrinsic `__cmpdi2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmCmpdi2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__cmpdi2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmCmpdi2(): bool {
    return true;
}

// Target intrinsic `__ucmpdi2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmUcmpdi2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__ucmpdi2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmUcmpdi2(): bool {
    return true;
}

// Target intrinsic `__addosi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmAddosi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__addosi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmAddosi4(): bool {
    return true;
}

// Target intrinsic `__addodi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmAddodi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__addodi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmAddodi4(): bool {
    return true;
}

// Target intrinsic `__subosi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmSubosi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__subosi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmSubosi4(): bool {
    return true;
}

// Target intrinsic `__subodi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmSubodi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__subodi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmSubodi4(): bool {
    return true;
}

// Target intrinsic `__mulosi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmMulosi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__mulosi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmMulosi4(): bool {
    return true;
}

// Target intrinsic `__mulodi4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmMulodi4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__mulodi4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmMulodi4(): bool {
    return true;
}

// Target intrinsic `__addoti4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmAddoti4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__addoti4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmAddoti4(): bool {
    return true;
}

// Target intrinsic `__suboti4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmSuboti4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__suboti4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmSuboti4(): bool {
    return true;
}

// Target intrinsic `__muloti4` (riscv_wasm, cc=C)
pub fn infoRiscvWasmMuloti4(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__muloti4", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmMuloti4(): bool {
    return true;
}

// Target intrinsic `__bswapti2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmBswapti2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__bswapti2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmBswapti2(): bool {
    return true;
}

// Target intrinsic `__ffsti2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmFfsti2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__ffsti2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmFfsti2(): bool {
    return true;
}

// Target intrinsic `__parityti2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmParityti2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__parityti2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmParityti2(): bool {
    return true;
}

// Target intrinsic `__gnu_h2f_ieee` (riscv_wasm, cc=C)
pub fn infoRiscvWasmGnuH2fIeee(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__gnu_h2f_ieee", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmGnuH2fIeee(): bool {
    return true;
}

// Target intrinsic `__gnu_f2h_ieee` (riscv_wasm, cc=C)
pub fn infoRiscvWasmGnuF2hIeee(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__gnu_f2h_ieee", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmGnuF2hIeee(): bool {
    return true;
}

// Target intrinsic `__extendbfsf2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmExtendbfsf2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__extendbfsf2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmExtendbfsf2(): bool {
    return true;
}

// Target intrinsic `__truncsfbf2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmTruncsfbf2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__truncsfbf2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmTruncsfbf2(): bool {
    return true;
}

// Target intrinsic `__truncdfbf2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmTruncdfbf2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__truncdfbf2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmTruncdfbf2(): bool {
    return true;
}

// Target intrinsic `__riscv_save_0` (riscv_wasm, cc=C)
pub fn infoRiscvWasmRiscvSave0(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__riscv_save_0", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmRiscvSave0(): bool {
    return true;
}

// Target intrinsic `__riscv_save_1` (riscv_wasm, cc=C)
pub fn infoRiscvWasmRiscvSave1(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__riscv_save_1", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmRiscvSave1(): bool {
    return true;
}

// Target intrinsic `__riscv_save_2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmRiscvSave2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__riscv_save_2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmRiscvSave2(): bool {
    return true;
}

// Target intrinsic `__riscv_restore_0` (riscv_wasm, cc=C)
pub fn infoRiscvWasmRiscvRestore0(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__riscv_restore_0", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmRiscvRestore0(): bool {
    return true;
}

// Target intrinsic `__riscv_restore_1` (riscv_wasm, cc=C)
pub fn infoRiscvWasmRiscvRestore1(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__riscv_restore_1", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmRiscvRestore1(): bool {
    return true;
}

// Target intrinsic `__riscv_restore_2` (riscv_wasm, cc=C)
pub fn infoRiscvWasmRiscvRestore2(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__riscv_restore_2", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmRiscvRestore2(): bool {
    return true;
}

// Target intrinsic `__wasm_memory_fill` (riscv_wasm, cc=C)
pub fn infoRiscvWasmWasmMemoryFill(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__wasm_memory_fill", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmWasmMemoryFill(): bool {
    return true;
}

// Target intrinsic `__wasm_memory_copy` (riscv_wasm, cc=C)
pub fn infoRiscvWasmWasmMemoryCopy(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__wasm_memory_copy", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmWasmMemoryCopy(): bool {
    return true;
}

// Target intrinsic `__wasm_i128_mul` (riscv_wasm, cc=C)
pub fn infoRiscvWasmWasmI128Mul(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__wasm_i128_mul", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmWasmI128Mul(): bool {
    return true;
}

// Target intrinsic `__wasm_i128_udiv` (riscv_wasm, cc=C)
pub fn infoRiscvWasmWasmI128Udiv(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__wasm_i128_udiv", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmWasmI128Udiv(): bool {
    return true;
}

// Target intrinsic `__wasm_i128_sdiv` (riscv_wasm, cc=C)
pub fn infoRiscvWasmWasmI128Sdiv(): RiscvWasmIntrinsicInfo {
    return RiscvWasmIntrinsicInfo { symbol: "__wasm_i128_sdiv", arch: "riscv_wasm", calling_conv: "C", weak_linkage: true, no_mangle: true, stack_probes: false };
}

pub fn hasSymbolRiscvWasmWasmI128Sdiv(): bool {
    return true;
}

pub fn lookupRiscvWasmIntrinsic(name: []const u8): (RiscvWasmIntrinsicInfo)? {
    if (std.mem.eql(u8, name, "__mulsi3")) { return infoRiscvWasmMulsi3(); }
    if (std.mem.eql(u8, name, "__muldi3")) { return infoRiscvWasmMuldi3(); }
    if (std.mem.eql(u8, name, "__divsi3")) { return infoRiscvWasmDivsi3(); }
    if (std.mem.eql(u8, name, "__udivsi3")) { return infoRiscvWasmUdivsi3(); }
    if (std.mem.eql(u8, name, "__modsi3")) { return infoRiscvWasmModsi3(); }
    if (std.mem.eql(u8, name, "__umodsi3")) { return infoRiscvWasmUmodsi3(); }
    if (std.mem.eql(u8, name, "__divdi3")) { return infoRiscvWasmDivdi3(); }
    if (std.mem.eql(u8, name, "__udivdi3")) { return infoRiscvWasmUdivdi3(); }
    if (std.mem.eql(u8, name, "__moddi3")) { return infoRiscvWasmModdi3(); }
    if (std.mem.eql(u8, name, "__umoddi3")) { return infoRiscvWasmUmoddi3(); }
    if (std.mem.eql(u8, name, "__divmodsi4")) { return infoRiscvWasmDivmodsi4(); }
    if (std.mem.eql(u8, name, "__udivmodsi4")) { return infoRiscvWasmUdivmodsi4(); }
    if (std.mem.eql(u8, name, "__divmoddi4")) { return infoRiscvWasmDivmoddi4(); }
    if (std.mem.eql(u8, name, "__udivmoddi4")) { return infoRiscvWasmUdivmoddi4(); }
    if (std.mem.eql(u8, name, "__ashldi3")) { return infoRiscvWasmAshldi3(); }
    if (std.mem.eql(u8, name, "__ashrdi3")) { return infoRiscvWasmAshrdi3(); }
    if (std.mem.eql(u8, name, "__lshrdi3")) { return infoRiscvWasmLshrdi3(); }
    if (std.mem.eql(u8, name, "__addvsi3")) { return infoRiscvWasmAddvsi3(); }
    if (std.mem.eql(u8, name, "__addvdi3")) { return infoRiscvWasmAddvdi3(); }
    if (std.mem.eql(u8, name, "__subvsi3")) { return infoRiscvWasmSubvsi3(); }
    if (std.mem.eql(u8, name, "__subvdi3")) { return infoRiscvWasmSubvdi3(); }
    if (std.mem.eql(u8, name, "__mulvsi3")) { return infoRiscvWasmMulvsi3(); }
    if (std.mem.eql(u8, name, "__mulvdi3")) { return infoRiscvWasmMulvdi3(); }
    if (std.mem.eql(u8, name, "__negvsi2")) { return infoRiscvWasmNegvsi2(); }
    if (std.mem.eql(u8, name, "__negvdi2")) { return infoRiscvWasmNegvdi2(); }
    if (std.mem.eql(u8, name, "__absvsi2")) { return infoRiscvWasmAbsvsi2(); }
    if (std.mem.eql(u8, name, "__absvdi2")) { return infoRiscvWasmAbsvdi2(); }
    if (std.mem.eql(u8, name, "__cmpdi2")) { return infoRiscvWasmCmpdi2(); }
    if (std.mem.eql(u8, name, "__ucmpdi2")) { return infoRiscvWasmUcmpdi2(); }
    if (std.mem.eql(u8, name, "__addosi4")) { return infoRiscvWasmAddosi4(); }
    if (std.mem.eql(u8, name, "__addodi4")) { return infoRiscvWasmAddodi4(); }
    if (std.mem.eql(u8, name, "__subosi4")) { return infoRiscvWasmSubosi4(); }
    if (std.mem.eql(u8, name, "__subodi4")) { return infoRiscvWasmSubodi4(); }
    if (std.mem.eql(u8, name, "__mulosi4")) { return infoRiscvWasmMulosi4(); }
    if (std.mem.eql(u8, name, "__mulodi4")) { return infoRiscvWasmMulodi4(); }
    if (std.mem.eql(u8, name, "__addoti4")) { return infoRiscvWasmAddoti4(); }
    if (std.mem.eql(u8, name, "__suboti4")) { return infoRiscvWasmSuboti4(); }
    if (std.mem.eql(u8, name, "__muloti4")) { return infoRiscvWasmMuloti4(); }
    if (std.mem.eql(u8, name, "__bswapti2")) { return infoRiscvWasmBswapti2(); }
    if (std.mem.eql(u8, name, "__ffsti2")) { return infoRiscvWasmFfsti2(); }
    if (std.mem.eql(u8, name, "__parityti2")) { return infoRiscvWasmParityti2(); }
    if (std.mem.eql(u8, name, "__gnu_h2f_ieee")) { return infoRiscvWasmGnuH2fIeee(); }
    if (std.mem.eql(u8, name, "__gnu_f2h_ieee")) { return infoRiscvWasmGnuF2hIeee(); }
    if (std.mem.eql(u8, name, "__extendbfsf2")) { return infoRiscvWasmExtendbfsf2(); }
    if (std.mem.eql(u8, name, "__truncsfbf2")) { return infoRiscvWasmTruncsfbf2(); }
    if (std.mem.eql(u8, name, "__truncdfbf2")) { return infoRiscvWasmTruncdfbf2(); }
    if (std.mem.eql(u8, name, "__riscv_save_0")) { return infoRiscvWasmRiscvSave0(); }
    if (std.mem.eql(u8, name, "__riscv_save_1")) { return infoRiscvWasmRiscvSave1(); }
    if (std.mem.eql(u8, name, "__riscv_save_2")) { return infoRiscvWasmRiscvSave2(); }
    if (std.mem.eql(u8, name, "__riscv_restore_0")) { return infoRiscvWasmRiscvRestore0(); }
    if (std.mem.eql(u8, name, "__riscv_restore_1")) { return infoRiscvWasmRiscvRestore1(); }
    if (std.mem.eql(u8, name, "__riscv_restore_2")) { return infoRiscvWasmRiscvRestore2(); }
    if (std.mem.eql(u8, name, "__wasm_memory_fill")) { return infoRiscvWasmWasmMemoryFill(); }
    if (std.mem.eql(u8, name, "__wasm_memory_copy")) { return infoRiscvWasmWasmMemoryCopy(); }
    if (std.mem.eql(u8, name, "__wasm_i128_mul")) { return infoRiscvWasmWasmI128Mul(); }
    if (std.mem.eql(u8, name, "__wasm_i128_udiv")) { return infoRiscvWasmWasmI128Udiv(); }
    if (std.mem.eql(u8, name, "__wasm_i128_sdiv")) { return infoRiscvWasmWasmI128Sdiv(); }
    return null;
}
