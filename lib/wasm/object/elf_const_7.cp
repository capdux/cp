// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 format constants part 7 mirroring `object::elf`.

import { DT_LOPROC } from "./elf_const_2.cp";

const FEATURE_OBJECT_ELF: bool = true;

pub const R_METAG_TLS_LDO_LO16: u32 = 50;

pub const R_METAG_TLS_LDO: u32 = 51;

pub const R_METAG_TLS_IE: u32 = 52;

pub const R_METAG_TLS_IENONPIC: u32 = 53;

pub const R_METAG_TLS_IENONPIC_HI16: u32 = 54;

pub const R_METAG_TLS_IENONPIC_LO16: u32 = 55;

pub const R_METAG_TLS_TPOFF: u32 = 56;

pub const R_METAG_TLS_DTPMOD: u32 = 57;

pub const R_METAG_TLS_DTPOFF: u32 = 58;

pub const R_METAG_TLS_LE: u32 = 59;

pub const R_METAG_TLS_LE_HI16: u32 = 60;

pub const R_METAG_TLS_LE_LO16: u32 = 61;

pub const R_NDS32_NONE: u32 = 0;

pub const R_NDS32_32_RELA: u32 = 20;

pub const R_NDS32_COPY: u32 = 39;

pub const R_NDS32_GLOB_DAT: u32 = 40;

pub const R_NDS32_JMP_SLOT: u32 = 41;

pub const R_NDS32_RELATIVE: u32 = 42;

pub const R_NDS32_TLS_TPOFF: u32 = 102;

pub const R_NDS32_TLS_DESC: u32 = 119;

/// Additional properties of the base ABI type, including the FP calling
/// convention.
pub const EF_LARCH_ABI_MODIFIER_MASK: u32 = 0x7;

/// Uses GPRs and the stack for parameter passing
pub const EF_LARCH_ABI_SOFT_FLOAT: u32 = 0x1;

/// Uses GPRs, 32-bit FPRs and the stack for parameter passing
pub const EF_LARCH_ABI_SINGLE_FLOAT: u32 = 0x2;

/// Uses GPRs, 64-bit FPRs and the stack for parameter passing
pub const EF_LARCH_ABI_DOUBLE_FLOAT: u32 = 0x3;

/// Uses relocation types directly writing to immediate slots
pub const EF_LARCH_OBJABI_V1: u32 = 0x40;

/// No reloc
pub const R_LARCH_NONE: u32 = 0;

/// Runtime address resolving
pub const R_LARCH_32: u32 = 1;

/// Runtime address resolving
pub const R_LARCH_64: u32 = 2;

/// Runtime fixup for load-address
pub const R_LARCH_RELATIVE: u32 = 3;

/// Runtime memory copy in executable
pub const R_LARCH_COPY: u32 = 4;

/// Runtime PLT supporting
pub const R_LARCH_JUMP_SLOT: u32 = 5;

/// Runtime relocation for TLS-GD
pub const R_LARCH_TLS_DTPMOD32: u32 = 6;

/// Runtime relocation for TLS-GD
pub const R_LARCH_TLS_DTPMOD64: u32 = 7;

/// Runtime relocation for TLS-GD
pub const R_LARCH_TLS_DTPREL32: u32 = 8;

/// Runtime relocation for TLS-GD
pub const R_LARCH_TLS_DTPREL64: u32 = 9;

/// Runtime relocation for TLE-IE
pub const R_LARCH_TLS_TPREL32: u32 = 10;

/// Runtime relocation for TLE-IE
pub const R_LARCH_TLS_TPREL64: u32 = 11;

/// Runtime local indirect function resolving
pub const R_LARCH_IRELATIVE: u32 = 12;

/// Mark la.abs: load absolute address for static link.
pub const R_LARCH_MARK_LA: u32 = 20;

/// Mark external label branch: access PC relative address for static link.
pub const R_LARCH_MARK_PCREL: u32 = 21;

/// Push PC-relative offset
pub const R_LARCH_SOP_PUSH_PCREL: u32 = 22;

/// Push constant or absolute address
pub const R_LARCH_SOP_PUSH_ABSOLUTE: u32 = 23;

/// Duplicate stack top
pub const R_LARCH_SOP_PUSH_DUP: u32 = 24;

/// Push for access GOT entry
pub const R_LARCH_SOP_PUSH_GPREL: u32 = 25;

/// Push for TLS-LE
pub const R_LARCH_SOP_PUSH_TLS_TPREL: u32 = 26;

/// Push for TLS-IE
pub const R_LARCH_SOP_PUSH_TLS_GOT: u32 = 27;

/// Push for TLS-GD
pub const R_LARCH_SOP_PUSH_TLS_GD: u32 = 28;

/// Push for external function calling
pub const R_LARCH_SOP_PUSH_PLT_PCREL: u32 = 29;

/// Assert stack top
pub const R_LARCH_SOP_ASSERT: u32 = 30;

/// Stack top logical not (unary)
pub const R_LARCH_SOP_NOT: u32 = 31;

/// Stack top subtraction (binary)
pub const R_LARCH_SOP_SUB: u32 = 32;

/// Stack top left shift (binary)
pub const R_LARCH_SOP_SL: u32 = 33;

/// Stack top right shift (binary)
pub const R_LARCH_SOP_SR: u32 = 34;

/// Stack top addition (binary)
pub const R_LARCH_SOP_ADD: u32 = 35;

/// Stack top bitwise and (binary)
pub const R_LARCH_SOP_AND: u32 = 36;

/// Stack top selection (tertiary)
pub const R_LARCH_SOP_IF_ELSE: u32 = 37;

/// Pop stack top to fill 5-bit signed immediate operand
pub const R_LARCH_SOP_POP_32_S_10_5: u32 = 38;

/// Pop stack top to fill 12-bit unsigned immediate operand
pub const R_LARCH_SOP_POP_32_U_10_12: u32 = 39;

/// Pop stack top to fill 12-bit signed immediate operand
pub const R_LARCH_SOP_POP_32_S_10_12: u32 = 40;

/// Pop stack top to fill 16-bit signed immediate operand
pub const R_LARCH_SOP_POP_32_S_10_16: u32 = 41;

/// Pop stack top to fill 18-bit signed immediate operand with two trailing
/// zeros implied
pub const R_LARCH_SOP_POP_32_S_10_16_S2: u32 = 42;

/// Pop stack top to fill 20-bit signed immediate operand
pub const R_LARCH_SOP_POP_32_S_5_20: u32 = 43;

/// Pop stack top to fill 23-bit signed immediate operand with two trailing
/// zeros implied
pub const R_LARCH_SOP_POP_32_S_0_5_10_16_S2: u32 = 44;

/// Pop stack top to fill 28-bit signed immediate operand with two trailing
/// zeros implied
pub const R_LARCH_SOP_POP_32_S_0_10_10_16_S2: u32 = 45;

/// Pop stack top to fill an instruction
pub const R_LARCH_SOP_POP_32_U: u32 = 46;

/// 8-bit in-place addition
pub const R_LARCH_ADD8: u32 = 47;

/// 16-bit in-place addition
pub const R_LARCH_ADD16: u32 = 48;

/// 24-bit in-place addition
pub const R_LARCH_ADD24: u32 = 49;

/// 32-bit in-place addition
pub const R_LARCH_ADD32: u32 = 50;

/// 64-bit in-place addition
pub const R_LARCH_ADD64: u32 = 51;

/// 8-bit in-place subtraction
pub const R_LARCH_SUB8: u32 = 52;

/// 16-bit in-place subtraction
pub const R_LARCH_SUB16: u32 = 53;

/// 24-bit in-place subtraction
pub const R_LARCH_SUB24: u32 = 54;

/// 32-bit in-place subtraction
pub const R_LARCH_SUB32: u32 = 55;

/// 64-bit in-place subtraction
pub const R_LARCH_SUB64: u32 = 56;

/// GNU C++ vtable hierarchy
pub const R_LARCH_GNU_VTINHERIT: u32 = 57;

/// GNU C++ vtable member usage
pub const R_LARCH_GNU_VTENTRY: u32 = 58;

/// 18-bit PC-relative jump offset with two trailing zeros
pub const R_LARCH_B16: u32 = 64;

/// 23-bit PC-relative jump offset with two trailing zeros
pub const R_LARCH_B21: u32 = 65;

/// 28-bit PC-relative jump offset with two trailing zeros
pub const R_LARCH_B26: u32 = 66;

/// 12..=31 bits of 32/64-bit absolute address
pub const R_LARCH_ABS_HI20: u32 = 67;

/// 0..=11 bits of 32/64-bit absolute address
pub const R_LARCH_ABS_LO12: u32 = 68;

/// 32..=51 bits of 64-bit absolute address
pub const R_LARCH_ABS64_LO20: u32 = 69;

/// 52..=63 bits of 64-bit absolute address
pub const R_LARCH_ABS64_HI12: u32 = 70;

/// The signed 32-bit offset `offs` from `PC & 0xfffff000` to
/// `(S + A + 0x800) & 0xfffff000`, with 12 trailing zeros removed.
///
/// We define the *PC relative anchor* for `S + A` as `PC + offs` (`offs`
/// is sign-extended to VA bits).
pub const R_LARCH_PCALA_HI20: u32 = 71;

/// Same as R_LARCH_ABS_LO12.  0..=11 bits of the 32/64-bit offset from the
/// [PC relative anchor][R_LARCH_PCALA_HI20].
pub const R_LARCH_PCALA_LO12: u32 = 72;

/// 32..=51 bits of the 64-bit offset from the
/// [PC relative anchor][R_LARCH_PCALA_HI20].
pub const R_LARCH_PCALA64_LO20: u32 = 73;

/// 52..=63 bits of the 64-bit offset from the
/// [PC relative anchor][R_LARCH_PCALA_HI20].
pub const R_LARCH_PCALA64_HI12: u32 = 74;

/// The signed 32-bit offset `offs` from `PC & 0xfffff000` to
/// `(GP + G + 0x800) & 0xfffff000`, with 12 trailing zeros removed.
///
/// We define the *PC relative anchor* for the GOT entry at `GP + G` as
/// `PC + offs` (`offs` is sign-extended to VA bits).
pub const R_LARCH_GOT_PC_HI20: u32 = 75;

/// 0..=11 bits of the 32/64-bit offset from the
/// [PC relative anchor][R_LARCH_GOT_PC_HI20] to the GOT entry.
pub const R_LARCH_GOT_PC_LO12: u32 = 76;

/// 32..=51 bits of the 64-bit offset from the
/// [PC relative anchor][R_LARCH_GOT_PC_HI20] to the GOT entry.
pub const R_LARCH_GOT64_PC_LO20: u32 = 77;

/// 52..=63 bits of the 64-bit offset from the
/// [PC relative anchor][R_LARCH_GOT_PC_HI20] to the GOT entry.
pub const R_LARCH_GOT64_PC_HI12: u32 = 78;

/// 12..=31 bits of 32/64-bit GOT entry absolute address
pub const R_LARCH_GOT_HI20: u32 = 79;

/// 0..=11 bits of 32/64-bit GOT entry absolute address
pub const R_LARCH_GOT_LO12: u32 = 80;

/// 32..=51 bits of 64-bit GOT entry absolute address
pub const R_LARCH_GOT64_LO20: u32 = 81;

/// 52..=63 bits of 64-bit GOT entry absolute address
pub const R_LARCH_GOT64_HI12: u32 = 82;

/// 12..=31 bits of TLS LE 32/64-bit offset from thread pointer
pub const R_LARCH_TLS_LE_HI20: u32 = 83;

/// 0..=11 bits of TLS LE 32/64-bit offset from thread pointer
pub const R_LARCH_TLS_LE_LO12: u32 = 84;

/// 32..=51 bits of TLS LE 64-bit offset from thread pointer
pub const R_LARCH_TLS_LE64_LO20: u32 = 85;

/// 52..=63 bits of TLS LE 64-bit offset from thread pointer
pub const R_LARCH_TLS_LE64_HI12: u32 = 86;

/// The signed 32-bit offset `offs` from `PC & 0xfffff000` to
/// `(GP + IE + 0x800) & 0xfffff000`, with 12 trailing zeros removed.
///
/// We define the *PC relative anchor* for the TLS IE GOT entry at
/// `GP + IE` as `PC + offs` (`offs` is sign-extended to VA bits).
pub const R_LARCH_TLS_IE_PC_HI20: u32 = 87;

/// 0..=12 bits of the 32/64-bit offset from the
/// [PC-relative anchor][R_LARCH_TLS_IE_PC_HI20] to the TLS IE GOT entry.
pub const R_LARCH_TLS_IE_PC_LO12: u32 = 88;

/// 32..=51 bits of the 64-bit offset from the
/// [PC-relative anchor][R_LARCH_TLS_IE_PC_HI20] to the TLS IE GOT entry.
pub const R_LARCH_TLS_IE64_PC_LO20: u32 = 89;

/// 52..=63 bits of the 64-bit offset from the
/// [PC-relative anchor][R_LARCH_TLS_IE_PC_HI20] to the TLS IE GOT entry.
pub const R_LARCH_TLS_IE64_PC_HI12: u32 = 90;

/// 12..=31 bits of TLS IE GOT entry 32/64-bit absolute address
pub const R_LARCH_TLS_IE_HI20: u32 = 91;

/// 0..=11 bits of TLS IE GOT entry 32/64-bit absolute address
pub const R_LARCH_TLS_IE_LO12: u32 = 92;

/// 32..=51 bits of TLS IE GOT entry 64-bit absolute address
pub const R_LARCH_TLS_IE64_LO20: u32 = 93;

/// 51..=63 bits of TLS IE GOT entry 64-bit absolute address
pub const R_LARCH_TLS_IE64_HI12: u32 = 94;

/// 12..=31 bits of the offset from `PC` to `GP + GD + 0x800`, where
/// `GP + GD` is a TLS LD GOT entry
pub const R_LARCH_TLS_LD_PC_HI20: u32 = 95;

/// 12..=31 bits of TLS LD GOT entry 32/64-bit absolute address
pub const R_LARCH_TLS_LD_HI20: u32 = 96;

/// 12..=31 bits of the 32/64-bit PC-relative offset to the PC-relative
/// anchor for the TLE GD GOT entry.
pub const R_LARCH_TLS_GD_PC_HI20: u32 = 97;

/// 12..=31 bits of TLS GD GOT entry 32/64-bit absolute address
pub const R_LARCH_TLS_GD_HI20: u32 = 98;

/// 32-bit PC relative
pub const R_LARCH_32_PCREL: u32 = 99;

/// Paired with a normal relocation at the same address to indicate the
/// instruction can be relaxed
pub const R_LARCH_RELAX: u32 = 100;

/// Reserved
pub const R_LARCH_DELETE: u32 = 101;

/// Delete some bytes to ensure the instruction at PC + A aligned to
/// `A.next_power_of_two()`-byte boundary
pub const R_LARCH_ALIGN: u32 = 102;

/// 22-bit PC-relative offset with two trailing zeros
pub const R_LARCH_PCREL20_S2: u32 = 103;

/// Reserved
pub const R_LARCH_CFA: u32 = 104;

/// 6-bit in-place addition
pub const R_LARCH_ADD6: u32 = 105;

/// 6-bit in-place subtraction
pub const R_LARCH_SUB6: u32 = 106;

/// LEB128 in-place addition
pub const R_LARCH_ADD_ULEB128: u32 = 107;

/// LEB128 in-place subtraction
pub const R_LARCH_SUB_ULEB128: u32 = 108;

/// 64-bit PC relative
pub const R_LARCH_64_PCREL: u32 = 109;

/// 18..=37 bits of `S + A - PC` into the `pcaddu18i` instruction at `PC`,
/// and 2..=17 bits of `S + A - PC` into the `jirl` instruction at `PC + 4`
pub const R_LARCH_CALL36: u32 = 110;

/// 12..=31 bits of 32/64-bit PC-relative offset to TLS DESC GOT entry
pub const R_LARCH_TLS_DESC_PC_HI20: u32 = 111;

/// 0..=11 bits of 32/64-bit TLS DESC GOT entry address
pub const R_LARCH_TLS_DESC_PC_LO12: u32 = 112;

/// 32..=51 bits of 64-bit PC-relative offset to TLS DESC GOT entry
pub const R_LARCH_TLS_DESC64_PC_LO20: u32 = 113;

/// 52..=63 bits of 64-bit PC-relative offset to TLS DESC GOT entry
pub const R_LARCH_TLS_DESC64_PC_HI12: u32 = 114;

/// 12..=31 bits of 32/64-bit TLS DESC GOT entry absolute address
pub const R_LARCH_TLS_DESC_HI20: u32 = 115;

/// 0..=11 bits of 32/64-bit TLS DESC GOT entry absolute address
pub const R_LARCH_TLS_DESC_LO12: u32 = 116;

/// 32..=51 bits of 64-bit TLS DESC GOT entry absolute address
pub const R_LARCH_TLS_DESC64_LO20: u32 = 117;

/// 52..=63 bits of 64-bit TLS DESC GOT entry absolute address
pub const R_LARCH_TLS_DESC64_HI12: u32 = 118;

/// Used on ld.{w,d} for TLS DESC to get the resolve function address
/// from GOT entry
pub const R_LARCH_TLS_DESC_LD: u32 = 119;

/// Used on jirl for TLS DESC to call the resolve function
pub const R_LARCH_TLS_DESC_CALL: u32 = 120;

/// 12..=31 bits of TLS LE 32/64-bit offset from TP register, can be relaxed
pub const R_LARCH_TLS_LE_HI20_R: u32 = 121;

/// TLS LE thread pointer usage, can be relaxed
pub const R_LARCH_TLS_LE_ADD_R: u32 = 122;

/// 0..=11 bits of TLS LE 32/64-bit offset from TP register, sign-extended,
/// can be relaxed.
pub const R_LARCH_TLS_LE_LO12_R: u32 = 123;

/// 22-bit PC-relative offset to TLS LD GOT entry
pub const R_LARCH_TLS_LD_PCREL20_S2: u32 = 124;

/// 22-bit PC-relative offset to TLS GD GOT entry
pub const R_LARCH_TLS_GD_PCREL20_S2: u32 = 125;

/// 22-bit PC-relative offset to TLS DESC GOT entry
pub const R_LARCH_TLS_DESC_PCREL20_S2: u32 = 126;

pub const R_XTENSA_NONE: u32 = 0;

pub const R_XTENSA_32: u32 = 1;

pub const R_XTENSA_RTLD: u32 = 2;

pub const R_XTENSA_GLOB_DAT: u32 = 3;

pub const R_XTENSA_JMP_SLOT: u32 = 4;

pub const R_XTENSA_RELATIVE: u32 = 5;

pub const R_XTENSA_PLT: u32 = 6;

pub const R_XTENSA_OP0: u32 = 8;

pub const R_XTENSA_OP1: u32 = 9;

pub const R_XTENSA_OP2: u32 = 10;

pub const R_XTENSA_ASM_EXPAND: u32 = 11;

pub const R_XTENSA_ASM_SIMPLIFY: u32 = 12;

pub const R_XTENSA_32_PCREL: u32 = 14;

pub const R_XTENSA_GNU_VTINHERIT: u32 = 15;

pub const R_XTENSA_GNU_VTENTRY: u32 = 16;

pub const R_XTENSA_DIFF8: u32 = 17;

pub const R_XTENSA_DIFF16: u32 = 18;

pub const R_XTENSA_DIFF32: u32 = 19;

pub const R_XTENSA_SLOT0_OP: u32 = 20;

pub const R_XTENSA_SLOT1_OP: u32 = 21;

pub const R_XTENSA_SLOT2_OP: u32 = 22;

pub const R_XTENSA_SLOT3_OP: u32 = 23;

pub const R_XTENSA_SLOT4_OP: u32 = 24;

pub const R_XTENSA_SLOT5_OP: u32 = 25;

pub const R_XTENSA_SLOT6_OP: u32 = 26;

pub const R_XTENSA_SLOT7_OP: u32 = 27;

pub const R_XTENSA_SLOT8_OP: u32 = 28;

pub const R_XTENSA_SLOT9_OP: u32 = 29;

pub const R_XTENSA_SLOT10_OP: u32 = 30;

pub const R_XTENSA_SLOT11_OP: u32 = 31;

pub const R_XTENSA_SLOT12_OP: u32 = 32;

pub const R_XTENSA_SLOT13_OP: u32 = 33;

pub const R_XTENSA_SLOT14_OP: u32 = 34;

pub const R_XTENSA_SLOT0_ALT: u32 = 35;

pub const R_XTENSA_SLOT1_ALT: u32 = 36;

pub const R_XTENSA_SLOT2_ALT: u32 = 37;

pub const R_XTENSA_SLOT3_ALT: u32 = 38;

pub const R_XTENSA_SLOT4_ALT: u32 = 39;

pub const R_XTENSA_SLOT5_ALT: u32 = 40;

pub const R_XTENSA_SLOT6_ALT: u32 = 41;

pub const R_XTENSA_SLOT7_ALT: u32 = 42;

pub const R_XTENSA_SLOT8_ALT: u32 = 43;

pub const R_XTENSA_SLOT9_ALT: u32 = 44;

pub const R_XTENSA_SLOT10_ALT: u32 = 45;

pub const R_XTENSA_SLOT11_ALT: u32 = 46;

pub const R_XTENSA_SLOT12_ALT: u32 = 47;

pub const R_XTENSA_SLOT13_ALT: u32 = 48;

pub const R_XTENSA_SLOT14_ALT: u32 = 49;

pub const R_XTENSA_TLSDESC_FN: u32 = 50;

pub const R_XTENSA_TLSDESC_ARG: u32 = 51;

pub const R_XTENSA_TLS_DTPOFF: u32 = 52;

pub const R_XTENSA_TLS_TPOFF: u32 = 53;

pub const R_XTENSA_TLS_FUNC: u32 = 54;

pub const R_XTENSA_TLS_ARG: u32 = 55;

pub const R_XTENSA_TLS_CALL: u32 = 56;

pub const R_XTENSA_PDIFF8: u32 = 57;

pub const R_XTENSA_PDIFF16: u32 = 58;

pub const R_XTENSA_PDIFF32: u32 = 59;

pub const R_XTENSA_NDIFF8: u32 = 60;

pub const R_XTENSA_NDIFF16: u32 = 61;

pub const R_XTENSA_NDIFF32: u32 = 62;

pub const EF_E2K_IPD: u32 = 3;

pub const EF_E2K_X86APP: u32 = 4;

pub const EF_E2K_4MB_PAGES: u32 = 8;

pub const EF_E2K_INCOMPAT: u32 = 16;

pub const EF_E2K_PM: u32 = 32;

pub const EF_E2K_PACK_SEGMENTS: u32 = 64;

/// -march=elbrus-v1 code.
///
/// Legacy. Shouldn't be created nowadays.
pub const E_E2K_MACH_EV1: u32 = 1;

/// -march=elbrus-v2 code.
pub const E_E2K_MACH_EV2: u32 = 2;

/// -march=elbrus-v3 code.
pub const E_E2K_MACH_EV3: u32 = 3;

/// -march=elbrus-v4 code.
pub const E_E2K_MACH_EV4: u32 = 4;

/// -march=elbrus-v5 code.
pub const E_E2K_MACH_EV5: u32 = 5;

/// -march=elbrus-v6 code.
pub const E_E2K_MACH_EV6: u32 = 6;

/// -march=elbrus-v7 code.
pub const E_E2K_MACH_EV7: u32 = 7;

/// -mtune=elbrus-8c code.
pub const E_E2K_MACH_8C: u32 = 19;

/// -mtune=elbrus-1c+ code.
pub const E_E2K_MACH_1CPLUS: u32 = 20;

/// -mtune=elbrus-12c code.
pub const E_E2K_MACH_12C: u32 = 21;

/// -mtune=elbrus-16c code.
pub const E_E2K_MACH_16C: u32 = 22;

/// -mtune=elbrus-2c3 code.
pub const E_E2K_MACH_2C3: u32 = 23;

/// -mtune=elbrus-48c code.
pub const E_E2K_MACH_48C: u32 = 24;

/// -mtune=elbrus-8v7 code.
pub const E_E2K_MACH_8V7: u32 = 25;

/// Direct 32 bit.
pub const R_E2K_32_ABS: u32 = 0;

/// PC relative 32 bit.
pub const R_E2K_32_PC: u32 = 2;

/// 32-bit offset of AP GOT entry.
pub const R_E2K_AP_GOT: u32 = 3;

/// 32-bit offset of PL GOT entry.
pub const R_E2K_PL_GOT: u32 = 4;

/// Create PLT entry.
pub const R_E2K_32_JMP_SLOT: u32 = 8;

/// Copy relocation, 32-bit case.
pub const R_E2K_32_COPY: u32 = 9;

/// Adjust by program base, 32-bit case.
pub const R_E2K_32_RELATIVE: u32 = 10;

/// Adjust indirectly by program base, 32-bit case.
pub const R_E2K_32_IRELATIVE: u32 = 11;

/// Size of symbol plus 32-bit addend.
pub const R_E2K_32_SIZE: u32 = 12;

/// Symbol value if resolved by the definition in the same
/// compilation unit or NULL otherwise, 32-bit case.
pub const R_E2K_32_DYNOPT: u32 = 13;

/// Direct 64 bit.
pub const R_E2K_64_ABS: u32 = 50;

/// Direct 64 bit for literal.
pub const R_E2K_64_ABS_LIT: u32 = 51;

/// PC relative 64 bit for literal.
pub const R_E2K_64_PC_LIT: u32 = 54;

/// Create PLT entry, 64-bit case.
pub const R_E2K_64_JMP_SLOT: u32 = 63;

/// Copy relocation, 64-bit case.
pub const R_E2K_64_COPY: u32 = 64;

/// Adjust by program base, 64-bit case.
pub const R_E2K_64_RELATIVE: u32 = 65;

/// Adjust by program base for literal, 64-bit case.
pub const R_E2K_64_RELATIVE_LIT: u32 = 66;

/// Adjust indirectly by program base, 64-bit case.
pub const R_E2K_64_IRELATIVE: u32 = 67;

/// Size of symbol plus 64-bit addend.
pub const R_E2K_64_SIZE: u32 = 68;

/// 64-bit offset of the symbol from GOT.
pub const R_E2K_64_GOTOFF: u32 = 69;

/// GOT entry for ID of module containing symbol.
pub const R_E2K_TLS_GDMOD: u32 = 70;

/// GOT entry for offset in module TLS block.
pub const R_E2K_TLS_GDREL: u32 = 71;

/// Static TLS block offset GOT entry.
pub const R_E2K_TLS_IE: u32 = 74;

/// Offset relative to static TLS block, 32-bit case.
pub const R_E2K_32_TLS_LE: u32 = 75;

/// Offset relative to static TLS block, 64-bit case.
pub const R_E2K_64_TLS_LE: u32 = 76;

/// ID of module containing symbol, 32-bit case.
pub const R_E2K_TLS_32_DTPMOD: u32 = 80;

/// Offset in module TLS block, 32-bit case.
pub const R_E2K_TLS_32_DTPREL: u32 = 81;

/// ID of module containing symbol, 64-bit case.
pub const R_E2K_TLS_64_DTPMOD: u32 = 82;

/// Offset in module TLS block, 64-bit case.
pub const R_E2K_TLS_64_DTPREL: u32 = 83;

/// Offset in static TLS block, 32-bit case.
pub const R_E2K_TLS_32_TPREL: u32 = 84;

/// Offset in static TLS block, 64-bit case.
pub const R_E2K_TLS_64_TPREL: u32 = 85;

/// Direct AP.
pub const R_E2K_AP: u32 = 100;

/// Direct PL.
pub const R_E2K_PL: u32 = 101;

/// 32-bit offset of the symbol's entry in GOT.
pub const R_E2K_GOT: u32 = 108;

/// 32-bit offset of the symbol from GOT.
pub const R_E2K_GOTOFF: u32 = 109;

/// PC relative 28 bit for DISP.
pub const R_E2K_DISP: u32 = 110;

/// Prefetch insn line containing the label (symbol).
pub const R_E2K_PREF: u32 = 111;

/// No reloc.
pub const R_E2K_NONE: u32 = 112;

/// 32-bit offset of the symbol's entry in .got.plt.
pub const R_E2K_GOTPLT: u32 = 114;

/// Is symbol resolved locally during the link.
/// The result is encoded in 5-bit ALS.src1.
pub const R_E2K_ISLOCAL: u32 = 115;

/// Is symbol resloved locally during the link.
/// The result is encoded in a long 32-bit LTS.
pub const R_E2K_ISLOCAL32: u32 = 118;

/// The symbol's offset from GOT encoded within a 64-bit literal.
pub const R_E2K_64_GOTOFF_LIT: u32 = 256;

/// Symbol value if resolved by the definition in the same
/// compilation unit or NULL otherwise, 64-bit case.
pub const R_E2K_64_DYNOPT: u32 = 257;

/// PC relative 64 bit in data.
pub const R_E2K_64_PC: u32 = 258;

pub const DT_E2K_LAZY: u32 = DT_LOPROC + 1;

pub const DT_E2K_LAZY_GOT: u32 = DT_LOPROC + 3;

pub const DT_E2K_INIT_GOT: u32 = DT_LOPROC + 0x101c;

pub const DT_E2K_EXPORT_PL: u32 = DT_LOPROC + 0x101d;

pub const DT_E2K_EXPORT_PLSZ: u32 = DT_LOPROC + 0x101e;

pub const DT_E2K_REAL_PLTGOT: u32 = DT_LOPROC + 0x101f;

pub const DT_E2K_NO_SELFINIT: u32 = DT_LOPROC + 0x1020;

pub const DT_E2K_NUM: u32 = 0x1021;

pub const Tag_File: u8 = 1;

pub const Tag_Section: u8 = 2;

pub const Tag_Symbol: u8 = 3;
