// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 format constants part 6 mirroring `object::elf`.

import { SHT_LOPROC } from "./elf_const_1.cp";

const FEATURE_OBJECT_ELF: bool = true;

/// Alignment requirement for linker relaxation.
pub const R_MN10300_ALIGN: u32 = 34;

/// No reloc.
pub const R_M32R_NONE: u32 = 0;

/// Direct 16 bit.
pub const R_M32R_16: u32 = 1;

/// Direct 32 bit.
pub const R_M32R_32: u32 = 2;

/// Direct 24 bit.
pub const R_M32R_24: u32 = 3;

/// PC relative 10 bit shifted.
pub const R_M32R_10_PCREL: u32 = 4;

/// PC relative 18 bit shifted.
pub const R_M32R_18_PCREL: u32 = 5;

/// PC relative 26 bit shifted.
pub const R_M32R_26_PCREL: u32 = 6;

/// High 16 bit with unsigned low.
pub const R_M32R_HI16_ULO: u32 = 7;

/// High 16 bit with signed low.
pub const R_M32R_HI16_SLO: u32 = 8;

/// Low 16 bit.
pub const R_M32R_LO16: u32 = 9;

/// 16 bit offset in SDA.
pub const R_M32R_SDA16: u32 = 10;

pub const R_M32R_GNU_VTINHERIT: u32 = 11;

pub const R_M32R_GNU_VTENTRY: u32 = 12;

/// Direct 16 bit.
pub const R_M32R_16_RELA: u32 = 33;

/// Direct 32 bit.
pub const R_M32R_32_RELA: u32 = 34;

/// Direct 24 bit.
pub const R_M32R_24_RELA: u32 = 35;

/// PC relative 10 bit shifted.
pub const R_M32R_10_PCREL_RELA: u32 = 36;

/// PC relative 18 bit shifted.
pub const R_M32R_18_PCREL_RELA: u32 = 37;

/// PC relative 26 bit shifted.
pub const R_M32R_26_PCREL_RELA: u32 = 38;

/// High 16 bit with unsigned low
pub const R_M32R_HI16_ULO_RELA: u32 = 39;

/// High 16 bit with signed low
pub const R_M32R_HI16_SLO_RELA: u32 = 40;

/// Low 16 bit
pub const R_M32R_LO16_RELA: u32 = 41;

/// 16 bit offset in SDA
pub const R_M32R_SDA16_RELA: u32 = 42;

pub const R_M32R_RELA_GNU_VTINHERIT: u32 = 43;

pub const R_M32R_RELA_GNU_VTENTRY: u32 = 44;

/// PC relative 32 bit.
pub const R_M32R_REL32: u32 = 45;

/// 24 bit GOT entry
pub const R_M32R_GOT24: u32 = 48;

/// 26 bit PC relative to PLT shifted
pub const R_M32R_26_PLTREL: u32 = 49;

/// Copy symbol at runtime
pub const R_M32R_COPY: u32 = 50;

/// Create GOT entry
pub const R_M32R_GLOB_DAT: u32 = 51;

/// Create PLT entry
pub const R_M32R_JMP_SLOT: u32 = 52;

/// Adjust by program base
pub const R_M32R_RELATIVE: u32 = 53;

/// 24 bit offset to GOT
pub const R_M32R_GOTOFF: u32 = 54;

/// 24 bit PC relative offset to GOT
pub const R_M32R_GOTPC24: u32 = 55;

/// High 16 bit GOT entry with unsigned low
pub const R_M32R_GOT16_HI_ULO: u32 = 56;

/// High 16 bit GOT entry with signed low
pub const R_M32R_GOT16_HI_SLO: u32 = 57;

/// Low 16 bit GOT entry
pub const R_M32R_GOT16_LO: u32 = 58;

/// High 16 bit PC relative offset to GOT with unsigned low
pub const R_M32R_GOTPC_HI_ULO: u32 = 59;

/// High 16 bit PC relative offset to GOT with signed low
pub const R_M32R_GOTPC_HI_SLO: u32 = 60;

/// Low 16 bit PC relative offset to GOT
pub const R_M32R_GOTPC_LO: u32 = 61;

/// High 16 bit offset to GOT with unsigned low
pub const R_M32R_GOTOFF_HI_ULO: u32 = 62;

/// High 16 bit offset to GOT with signed low
pub const R_M32R_GOTOFF_HI_SLO: u32 = 63;

/// Low 16 bit offset to GOT
pub const R_M32R_GOTOFF_LO: u32 = 64;

/// Keep this the last entry.
pub const R_M32R_NUM: u32 = 256;

/// No reloc.
pub const R_MICROBLAZE_NONE: u32 = 0;

/// Direct 32 bit.
pub const R_MICROBLAZE_32: u32 = 1;

/// PC relative 32 bit.
pub const R_MICROBLAZE_32_PCREL: u32 = 2;

/// PC relative 64 bit.
pub const R_MICROBLAZE_64_PCREL: u32 = 3;

/// Low 16 bits of PCREL32.
pub const R_MICROBLAZE_32_PCREL_LO: u32 = 4;

/// Direct 64 bit.
pub const R_MICROBLAZE_64: u32 = 5;

/// Low 16 bit.
pub const R_MICROBLAZE_32_LO: u32 = 6;

/// Read-only small data area.
pub const R_MICROBLAZE_SRO32: u32 = 7;

/// Read-write small data area.
pub const R_MICROBLAZE_SRW32: u32 = 8;

/// No reloc.
pub const R_MICROBLAZE_64_NONE: u32 = 9;

/// Symbol Op Symbol relocation.
pub const R_MICROBLAZE_32_SYM_OP_SYM: u32 = 10;

/// GNU C++ vtable hierarchy.
pub const R_MICROBLAZE_GNU_VTINHERIT: u32 = 11;

/// GNU C++ vtable member usage.
pub const R_MICROBLAZE_GNU_VTENTRY: u32 = 12;

/// PC-relative GOT offset.
pub const R_MICROBLAZE_GOTPC_64: u32 = 13;

/// GOT entry offset.
pub const R_MICROBLAZE_GOT_64: u32 = 14;

/// PLT offset (PC-relative).
pub const R_MICROBLAZE_PLT_64: u32 = 15;

/// Adjust by program base.
pub const R_MICROBLAZE_REL: u32 = 16;

/// Create PLT entry.
pub const R_MICROBLAZE_JUMP_SLOT: u32 = 17;

/// Create GOT entry.
pub const R_MICROBLAZE_GLOB_DAT: u32 = 18;

/// 64 bit offset to GOT.
pub const R_MICROBLAZE_GOTOFF_64: u32 = 19;

/// 32 bit offset to GOT.
pub const R_MICROBLAZE_GOTOFF_32: u32 = 20;

/// Runtime copy.
pub const R_MICROBLAZE_COPY: u32 = 21;

/// TLS Reloc.
pub const R_MICROBLAZE_TLS: u32 = 22;

/// TLS General Dynamic.
pub const R_MICROBLAZE_TLSGD: u32 = 23;

/// TLS Local Dynamic.
pub const R_MICROBLAZE_TLSLD: u32 = 24;

/// TLS Module ID.
pub const R_MICROBLAZE_TLSDTPMOD32: u32 = 25;

/// TLS Offset Within TLS Block.
pub const R_MICROBLAZE_TLSDTPREL32: u32 = 26;

/// TLS Offset Within TLS Block.
pub const R_MICROBLAZE_TLSDTPREL64: u32 = 27;

/// TLS Offset From Thread Pointer.
pub const R_MICROBLAZE_TLSGOTTPREL32: u32 = 28;

/// TLS Offset From Thread Pointer.
pub const R_MICROBLAZE_TLSTPREL32: u32 = 29;

/// Address of _gp.
pub const DT_NIOS2_GP: u32 = 0x7000_0002;

/// No reloc.
pub const R_NIOS2_NONE: u32 = 0;

/// Direct signed 16 bit.
pub const R_NIOS2_S16: u32 = 1;

/// Direct unsigned 16 bit.
pub const R_NIOS2_U16: u32 = 2;

/// PC relative 16 bit.
pub const R_NIOS2_PCREL16: u32 = 3;

/// Direct call.
pub const R_NIOS2_CALL26: u32 = 4;

/// 5 bit constant expression.
pub const R_NIOS2_IMM5: u32 = 5;

/// 5 bit expression, shift 22.
pub const R_NIOS2_CACHE_OPX: u32 = 6;

/// 6 bit constant expression.
pub const R_NIOS2_IMM6: u32 = 7;

/// 8 bit constant expression.
pub const R_NIOS2_IMM8: u32 = 8;

/// High 16 bit.
pub const R_NIOS2_HI16: u32 = 9;

/// Low 16 bit.
pub const R_NIOS2_LO16: u32 = 10;

/// High 16 bit, adjusted.
pub const R_NIOS2_HIADJ16: u32 = 11;

/// 32 bit symbol value + addend.
pub const R_NIOS2_BFD_RELOC_32: u32 = 12;

/// 16 bit symbol value + addend.
pub const R_NIOS2_BFD_RELOC_16: u32 = 13;

/// 8 bit symbol value + addend.
pub const R_NIOS2_BFD_RELOC_8: u32 = 14;

/// 16 bit GP pointer offset.
pub const R_NIOS2_GPREL: u32 = 15;

/// GNU C++ vtable hierarchy.
pub const R_NIOS2_GNU_VTINHERIT: u32 = 16;

/// GNU C++ vtable member usage.
pub const R_NIOS2_GNU_VTENTRY: u32 = 17;

/// Unconditional branch.
pub const R_NIOS2_UJMP: u32 = 18;

/// Conditional branch.
pub const R_NIOS2_CJMP: u32 = 19;

/// Indirect call through register.
pub const R_NIOS2_CALLR: u32 = 20;

/// Alignment requirement for linker relaxation.
pub const R_NIOS2_ALIGN: u32 = 21;

/// 16 bit GOT entry.
pub const R_NIOS2_GOT16: u32 = 22;

/// 16 bit GOT entry for function.
pub const R_NIOS2_CALL16: u32 = 23;

/// %lo of offset to GOT pointer.
pub const R_NIOS2_GOTOFF_LO: u32 = 24;

/// %hiadj of offset to GOT pointer.
pub const R_NIOS2_GOTOFF_HA: u32 = 25;

/// %lo of PC relative offset.
pub const R_NIOS2_PCREL_LO: u32 = 26;

/// %hiadj of PC relative offset.
pub const R_NIOS2_PCREL_HA: u32 = 27;

/// 16 bit GOT offset for TLS GD.
pub const R_NIOS2_TLS_GD16: u32 = 28;

/// 16 bit GOT offset for TLS LDM.
pub const R_NIOS2_TLS_LDM16: u32 = 29;

/// 16 bit module relative offset.
pub const R_NIOS2_TLS_LDO16: u32 = 30;

/// 16 bit GOT offset for TLS IE.
pub const R_NIOS2_TLS_IE16: u32 = 31;

/// 16 bit LE TP-relative offset.
pub const R_NIOS2_TLS_LE16: u32 = 32;

/// Module number.
pub const R_NIOS2_TLS_DTPMOD: u32 = 33;

/// Module-relative offset.
pub const R_NIOS2_TLS_DTPREL: u32 = 34;

/// TP-relative offset.
pub const R_NIOS2_TLS_TPREL: u32 = 35;

/// Copy symbol at runtime.
pub const R_NIOS2_COPY: u32 = 36;

/// Create GOT entry.
pub const R_NIOS2_GLOB_DAT: u32 = 37;

/// Create PLT entry.
pub const R_NIOS2_JUMP_SLOT: u32 = 38;

/// Adjust by program base.
pub const R_NIOS2_RELATIVE: u32 = 39;

/// 16 bit offset to GOT pointer.
pub const R_NIOS2_GOTOFF: u32 = 40;

/// Direct call in .noat section.
pub const R_NIOS2_CALL26_NOAT: u32 = 41;

/// %lo() of GOT entry.
pub const R_NIOS2_GOT_LO: u32 = 42;

/// %hiadj() of GOT entry.
pub const R_NIOS2_GOT_HA: u32 = 43;

/// %lo() of function GOT entry.
pub const R_NIOS2_CALL_LO: u32 = 44;

/// %hiadj() of function GOT entry.
pub const R_NIOS2_CALL_HA: u32 = 45;

/// No reloc
pub const R_TILEPRO_NONE: u32 = 0;

/// Direct 32 bit
pub const R_TILEPRO_32: u32 = 1;

/// Direct 16 bit
pub const R_TILEPRO_16: u32 = 2;

/// Direct 8 bit
pub const R_TILEPRO_8: u32 = 3;

/// PC relative 32 bit
pub const R_TILEPRO_32_PCREL: u32 = 4;

/// PC relative 16 bit
pub const R_TILEPRO_16_PCREL: u32 = 5;

/// PC relative 8 bit
pub const R_TILEPRO_8_PCREL: u32 = 6;

/// Low 16 bit
pub const R_TILEPRO_LO16: u32 = 7;

/// High 16 bit
pub const R_TILEPRO_HI16: u32 = 8;

/// High 16 bit, adjusted
pub const R_TILEPRO_HA16: u32 = 9;

/// Copy relocation
pub const R_TILEPRO_COPY: u32 = 10;

/// Create GOT entry
pub const R_TILEPRO_GLOB_DAT: u32 = 11;

/// Create PLT entry
pub const R_TILEPRO_JMP_SLOT: u32 = 12;

/// Adjust by program base
pub const R_TILEPRO_RELATIVE: u32 = 13;

/// X1 pipe branch offset
pub const R_TILEPRO_BROFF_X1: u32 = 14;

/// X1 pipe jump offset
pub const R_TILEPRO_JOFFLONG_X1: u32 = 15;

/// X1 pipe jump offset to PLT
pub const R_TILEPRO_JOFFLONG_X1_PLT: u32 = 16;

/// X0 pipe 8-bit
pub const R_TILEPRO_IMM8_X0: u32 = 17;

/// Y0 pipe 8-bit
pub const R_TILEPRO_IMM8_Y0: u32 = 18;

/// X1 pipe 8-bit
pub const R_TILEPRO_IMM8_X1: u32 = 19;

/// Y1 pipe 8-bit
pub const R_TILEPRO_IMM8_Y1: u32 = 20;

/// X1 pipe mtspr
pub const R_TILEPRO_MT_IMM15_X1: u32 = 21;

/// X1 pipe mfspr
pub const R_TILEPRO_MF_IMM15_X1: u32 = 22;

/// X0 pipe 16-bit
pub const R_TILEPRO_IMM16_X0: u32 = 23;

/// X1 pipe 16-bit
pub const R_TILEPRO_IMM16_X1: u32 = 24;

/// X0 pipe low 16-bit
pub const R_TILEPRO_IMM16_X0_LO: u32 = 25;

/// X1 pipe low 16-bit
pub const R_TILEPRO_IMM16_X1_LO: u32 = 26;

/// X0 pipe high 16-bit
pub const R_TILEPRO_IMM16_X0_HI: u32 = 27;

/// X1 pipe high 16-bit
pub const R_TILEPRO_IMM16_X1_HI: u32 = 28;

/// X0 pipe high 16-bit, adjusted
pub const R_TILEPRO_IMM16_X0_HA: u32 = 29;

/// X1 pipe high 16-bit, adjusted
pub const R_TILEPRO_IMM16_X1_HA: u32 = 30;

/// X0 pipe PC relative 16 bit
pub const R_TILEPRO_IMM16_X0_PCREL: u32 = 31;

/// X1 pipe PC relative 16 bit
pub const R_TILEPRO_IMM16_X1_PCREL: u32 = 32;

/// X0 pipe PC relative low 16 bit
pub const R_TILEPRO_IMM16_X0_LO_PCREL: u32 = 33;

/// X1 pipe PC relative low 16 bit
pub const R_TILEPRO_IMM16_X1_LO_PCREL: u32 = 34;

/// X0 pipe PC relative high 16 bit
pub const R_TILEPRO_IMM16_X0_HI_PCREL: u32 = 35;

/// X1 pipe PC relative high 16 bit
pub const R_TILEPRO_IMM16_X1_HI_PCREL: u32 = 36;

/// X0 pipe PC relative ha() 16 bit
pub const R_TILEPRO_IMM16_X0_HA_PCREL: u32 = 37;

/// X1 pipe PC relative ha() 16 bit
pub const R_TILEPRO_IMM16_X1_HA_PCREL: u32 = 38;

/// X0 pipe 16-bit GOT offset
pub const R_TILEPRO_IMM16_X0_GOT: u32 = 39;

/// X1 pipe 16-bit GOT offset
pub const R_TILEPRO_IMM16_X1_GOT: u32 = 40;

/// X0 pipe low 16-bit GOT offset
pub const R_TILEPRO_IMM16_X0_GOT_LO: u32 = 41;

/// X1 pipe low 16-bit GOT offset
pub const R_TILEPRO_IMM16_X1_GOT_LO: u32 = 42;

/// X0 pipe high 16-bit GOT offset
pub const R_TILEPRO_IMM16_X0_GOT_HI: u32 = 43;

/// X1 pipe high 16-bit GOT offset
pub const R_TILEPRO_IMM16_X1_GOT_HI: u32 = 44;

/// X0 pipe ha() 16-bit GOT offset
pub const R_TILEPRO_IMM16_X0_GOT_HA: u32 = 45;

/// X1 pipe ha() 16-bit GOT offset
pub const R_TILEPRO_IMM16_X1_GOT_HA: u32 = 46;

/// X0 pipe mm "start"
pub const R_TILEPRO_MMSTART_X0: u32 = 47;

/// X0 pipe mm "end"
pub const R_TILEPRO_MMEND_X0: u32 = 48;

/// X1 pipe mm "start"
pub const R_TILEPRO_MMSTART_X1: u32 = 49;

/// X1 pipe mm "end"
pub const R_TILEPRO_MMEND_X1: u32 = 50;

/// X0 pipe shift amount
pub const R_TILEPRO_SHAMT_X0: u32 = 51;

/// X1 pipe shift amount
pub const R_TILEPRO_SHAMT_X1: u32 = 52;

/// Y0 pipe shift amount
pub const R_TILEPRO_SHAMT_Y0: u32 = 53;

/// Y1 pipe shift amount
pub const R_TILEPRO_SHAMT_Y1: u32 = 54;

/// X1 pipe destination 8-bit
pub const R_TILEPRO_DEST_IMM8_X1: u32 = 55;

/// "jal" for TLS GD
pub const R_TILEPRO_TLS_GD_CALL: u32 = 60;

/// X0 pipe "addi" for TLS GD
pub const R_TILEPRO_IMM8_X0_TLS_GD_ADD: u32 = 61;

/// X1 pipe "addi" for TLS GD
pub const R_TILEPRO_IMM8_X1_TLS_GD_ADD: u32 = 62;

/// Y0 pipe "addi" for TLS GD
pub const R_TILEPRO_IMM8_Y0_TLS_GD_ADD: u32 = 63;

/// Y1 pipe "addi" for TLS GD
pub const R_TILEPRO_IMM8_Y1_TLS_GD_ADD: u32 = 64;

/// "lw_tls" for TLS IE
pub const R_TILEPRO_TLS_IE_LOAD: u32 = 65;

/// X0 pipe 16-bit TLS GD offset
pub const R_TILEPRO_IMM16_X0_TLS_GD: u32 = 66;

/// X1 pipe 16-bit TLS GD offset
pub const R_TILEPRO_IMM16_X1_TLS_GD: u32 = 67;

/// X0 pipe low 16-bit TLS GD offset
pub const R_TILEPRO_IMM16_X0_TLS_GD_LO: u32 = 68;

/// X1 pipe low 16-bit TLS GD offset
pub const R_TILEPRO_IMM16_X1_TLS_GD_LO: u32 = 69;

/// X0 pipe high 16-bit TLS GD offset
pub const R_TILEPRO_IMM16_X0_TLS_GD_HI: u32 = 70;

/// X1 pipe high 16-bit TLS GD offset
pub const R_TILEPRO_IMM16_X1_TLS_GD_HI: u32 = 71;

/// X0 pipe ha() 16-bit TLS GD offset
pub const R_TILEPRO_IMM16_X0_TLS_GD_HA: u32 = 72;

/// X1 pipe ha() 16-bit TLS GD offset
pub const R_TILEPRO_IMM16_X1_TLS_GD_HA: u32 = 73;

/// X0 pipe 16-bit TLS IE offset
pub const R_TILEPRO_IMM16_X0_TLS_IE: u32 = 74;

/// X1 pipe 16-bit TLS IE offset
pub const R_TILEPRO_IMM16_X1_TLS_IE: u32 = 75;

/// X0 pipe low 16-bit TLS IE offset
pub const R_TILEPRO_IMM16_X0_TLS_IE_LO: u32 = 76;

/// X1 pipe low 16-bit TLS IE offset
pub const R_TILEPRO_IMM16_X1_TLS_IE_LO: u32 = 77;

/// X0 pipe high 16-bit TLS IE offset
pub const R_TILEPRO_IMM16_X0_TLS_IE_HI: u32 = 78;

/// X1 pipe high 16-bit TLS IE offset
pub const R_TILEPRO_IMM16_X1_TLS_IE_HI: u32 = 79;

/// X0 pipe ha() 16-bit TLS IE offset
pub const R_TILEPRO_IMM16_X0_TLS_IE_HA: u32 = 80;

/// X1 pipe ha() 16-bit TLS IE offset
pub const R_TILEPRO_IMM16_X1_TLS_IE_HA: u32 = 81;

/// ID of module containing symbol
pub const R_TILEPRO_TLS_DTPMOD32: u32 = 82;

/// Offset in TLS block
pub const R_TILEPRO_TLS_DTPOFF32: u32 = 83;

/// Offset in static TLS block
pub const R_TILEPRO_TLS_TPOFF32: u32 = 84;

/// X0 pipe 16-bit TLS LE offset
pub const R_TILEPRO_IMM16_X0_TLS_LE: u32 = 85;

/// X1 pipe 16-bit TLS LE offset
pub const R_TILEPRO_IMM16_X1_TLS_LE: u32 = 86;

/// X0 pipe low 16-bit TLS LE offset
pub const R_TILEPRO_IMM16_X0_TLS_LE_LO: u32 = 87;

/// X1 pipe low 16-bit TLS LE offset
pub const R_TILEPRO_IMM16_X1_TLS_LE_LO: u32 = 88;

/// X0 pipe high 16-bit TLS LE offset
pub const R_TILEPRO_IMM16_X0_TLS_LE_HI: u32 = 89;

/// X1 pipe high 16-bit TLS LE offset
pub const R_TILEPRO_IMM16_X1_TLS_LE_HI: u32 = 90;

/// X0 pipe ha() 16-bit TLS LE offset
pub const R_TILEPRO_IMM16_X0_TLS_LE_HA: u32 = 91;

/// X1 pipe ha() 16-bit TLS LE offset
pub const R_TILEPRO_IMM16_X1_TLS_LE_HA: u32 = 92;

/// GNU C++ vtable hierarchy
pub const R_TILEPRO_GNU_VTINHERIT: u32 = 128;

/// GNU C++ vtable member usage
pub const R_TILEPRO_GNU_VTENTRY: u32 = 129;

/// No reloc
pub const R_TILEGX_NONE: u32 = 0;

/// Direct 64 bit
pub const R_TILEGX_64: u32 = 1;

/// Direct 32 bit
pub const R_TILEGX_32: u32 = 2;

/// Direct 16 bit
pub const R_TILEGX_16: u32 = 3;

/// Direct 8 bit
pub const R_TILEGX_8: u32 = 4;

/// PC relative 64 bit
pub const R_TILEGX_64_PCREL: u32 = 5;

/// PC relative 32 bit
pub const R_TILEGX_32_PCREL: u32 = 6;

/// PC relative 16 bit
pub const R_TILEGX_16_PCREL: u32 = 7;

/// PC relative 8 bit
pub const R_TILEGX_8_PCREL: u32 = 8;

/// hword 0 16-bit
pub const R_TILEGX_HW0: u32 = 9;

/// hword 1 16-bit
pub const R_TILEGX_HW1: u32 = 10;

/// hword 2 16-bit
pub const R_TILEGX_HW2: u32 = 11;

/// hword 3 16-bit
pub const R_TILEGX_HW3: u32 = 12;

/// last hword 0 16-bit
pub const R_TILEGX_HW0_LAST: u32 = 13;

/// last hword 1 16-bit
pub const R_TILEGX_HW1_LAST: u32 = 14;

/// last hword 2 16-bit
pub const R_TILEGX_HW2_LAST: u32 = 15;

/// Copy relocation
pub const R_TILEGX_COPY: u32 = 16;

/// Create GOT entry
pub const R_TILEGX_GLOB_DAT: u32 = 17;

/// Create PLT entry
pub const R_TILEGX_JMP_SLOT: u32 = 18;

/// Adjust by program base
pub const R_TILEGX_RELATIVE: u32 = 19;

/// X1 pipe branch offset
pub const R_TILEGX_BROFF_X1: u32 = 20;

/// X1 pipe jump offset
pub const R_TILEGX_JUMPOFF_X1: u32 = 21;

/// X1 pipe jump offset to PLT
pub const R_TILEGX_JUMPOFF_X1_PLT: u32 = 22;

/// X0 pipe 8-bit
pub const R_TILEGX_IMM8_X0: u32 = 23;

/// Y0 pipe 8-bit
pub const R_TILEGX_IMM8_Y0: u32 = 24;

/// X1 pipe 8-bit
pub const R_TILEGX_IMM8_X1: u32 = 25;

/// Y1 pipe 8-bit
pub const R_TILEGX_IMM8_Y1: u32 = 26;

/// X1 pipe destination 8-bit
pub const R_TILEGX_DEST_IMM8_X1: u32 = 27;

/// X1 pipe mtspr
pub const R_TILEGX_MT_IMM14_X1: u32 = 28;

/// X1 pipe mfspr
pub const R_TILEGX_MF_IMM14_X1: u32 = 29;

/// X0 pipe mm "start"
pub const R_TILEGX_MMSTART_X0: u32 = 30;

/// X0 pipe mm "end"
pub const R_TILEGX_MMEND_X0: u32 = 31;

/// X0 pipe shift amount
pub const R_TILEGX_SHAMT_X0: u32 = 32;

/// X1 pipe shift amount
pub const R_TILEGX_SHAMT_X1: u32 = 33;

/// Y0 pipe shift amount
pub const R_TILEGX_SHAMT_Y0: u32 = 34;

/// Y1 pipe shift amount
pub const R_TILEGX_SHAMT_Y1: u32 = 35;

/// X0 pipe hword 0
pub const R_TILEGX_IMM16_X0_HW0: u32 = 36;

/// X1 pipe hword 0
pub const R_TILEGX_IMM16_X1_HW0: u32 = 37;

/// X0 pipe hword 1
pub const R_TILEGX_IMM16_X0_HW1: u32 = 38;

/// X1 pipe hword 1
pub const R_TILEGX_IMM16_X1_HW1: u32 = 39;

/// X0 pipe hword 2
pub const R_TILEGX_IMM16_X0_HW2: u32 = 40;

/// X1 pipe hword 2
pub const R_TILEGX_IMM16_X1_HW2: u32 = 41;

/// X0 pipe hword 3
pub const R_TILEGX_IMM16_X0_HW3: u32 = 42;

/// X1 pipe hword 3
pub const R_TILEGX_IMM16_X1_HW3: u32 = 43;

/// X0 pipe last hword 0
pub const R_TILEGX_IMM16_X0_HW0_LAST: u32 = 44;

/// X1 pipe last hword 0
pub const R_TILEGX_IMM16_X1_HW0_LAST: u32 = 45;

/// X0 pipe last hword 1
pub const R_TILEGX_IMM16_X0_HW1_LAST: u32 = 46;

/// X1 pipe last hword 1
pub const R_TILEGX_IMM16_X1_HW1_LAST: u32 = 47;

/// X0 pipe last hword 2
pub const R_TILEGX_IMM16_X0_HW2_LAST: u32 = 48;

/// X1 pipe last hword 2
pub const R_TILEGX_IMM16_X1_HW2_LAST: u32 = 49;

/// X0 pipe PC relative hword 0
pub const R_TILEGX_IMM16_X0_HW0_PCREL: u32 = 50;

/// X1 pipe PC relative hword 0
pub const R_TILEGX_IMM16_X1_HW0_PCREL: u32 = 51;

/// X0 pipe PC relative hword 1
pub const R_TILEGX_IMM16_X0_HW1_PCREL: u32 = 52;

/// X1 pipe PC relative hword 1
pub const R_TILEGX_IMM16_X1_HW1_PCREL: u32 = 53;

/// X0 pipe PC relative hword 2
pub const R_TILEGX_IMM16_X0_HW2_PCREL: u32 = 54;

/// X1 pipe PC relative hword 2
pub const R_TILEGX_IMM16_X1_HW2_PCREL: u32 = 55;

/// X0 pipe PC relative hword 3
pub const R_TILEGX_IMM16_X0_HW3_PCREL: u32 = 56;

/// X1 pipe PC relative hword 3
pub const R_TILEGX_IMM16_X1_HW3_PCREL: u32 = 57;

/// X0 pipe PC-rel last hword 0
pub const R_TILEGX_IMM16_X0_HW0_LAST_PCREL: u32 = 58;

/// X1 pipe PC-rel last hword 0
pub const R_TILEGX_IMM16_X1_HW0_LAST_PCREL: u32 = 59;

/// X0 pipe PC-rel last hword 1
pub const R_TILEGX_IMM16_X0_HW1_LAST_PCREL: u32 = 60;

/// X1 pipe PC-rel last hword 1
pub const R_TILEGX_IMM16_X1_HW1_LAST_PCREL: u32 = 61;

/// X0 pipe PC-rel last hword 2
pub const R_TILEGX_IMM16_X0_HW2_LAST_PCREL: u32 = 62;

/// X1 pipe PC-rel last hword 2
pub const R_TILEGX_IMM16_X1_HW2_LAST_PCREL: u32 = 63;

/// X0 pipe hword 0 GOT offset
pub const R_TILEGX_IMM16_X0_HW0_GOT: u32 = 64;

/// X1 pipe hword 0 GOT offset
pub const R_TILEGX_IMM16_X1_HW0_GOT: u32 = 65;

/// X0 pipe PC-rel PLT hword 0
pub const R_TILEGX_IMM16_X0_HW0_PLT_PCREL: u32 = 66;

/// X1 pipe PC-rel PLT hword 0
pub const R_TILEGX_IMM16_X1_HW0_PLT_PCREL: u32 = 67;

/// X0 pipe PC-rel PLT hword 1
pub const R_TILEGX_IMM16_X0_HW1_PLT_PCREL: u32 = 68;

/// X1 pipe PC-rel PLT hword 1
pub const R_TILEGX_IMM16_X1_HW1_PLT_PCREL: u32 = 69;

/// X0 pipe PC-rel PLT hword 2
pub const R_TILEGX_IMM16_X0_HW2_PLT_PCREL: u32 = 70;

/// X1 pipe PC-rel PLT hword 2
pub const R_TILEGX_IMM16_X1_HW2_PLT_PCREL: u32 = 71;

/// X0 pipe last hword 0 GOT offset
pub const R_TILEGX_IMM16_X0_HW0_LAST_GOT: u32 = 72;

/// X1 pipe last hword 0 GOT offset
pub const R_TILEGX_IMM16_X1_HW0_LAST_GOT: u32 = 73;

/// X0 pipe last hword 1 GOT offset
pub const R_TILEGX_IMM16_X0_HW1_LAST_GOT: u32 = 74;

/// X1 pipe last hword 1 GOT offset
pub const R_TILEGX_IMM16_X1_HW1_LAST_GOT: u32 = 75;

/// X0 pipe PC-rel PLT hword 3
pub const R_TILEGX_IMM16_X0_HW3_PLT_PCREL: u32 = 76;

/// X1 pipe PC-rel PLT hword 3
pub const R_TILEGX_IMM16_X1_HW3_PLT_PCREL: u32 = 77;

/// X0 pipe hword 0 TLS GD offset
pub const R_TILEGX_IMM16_X0_HW0_TLS_GD: u32 = 78;

/// X1 pipe hword 0 TLS GD offset
pub const R_TILEGX_IMM16_X1_HW0_TLS_GD: u32 = 79;

/// X0 pipe hword 0 TLS LE offset
pub const R_TILEGX_IMM16_X0_HW0_TLS_LE: u32 = 80;

/// X1 pipe hword 0 TLS LE offset
pub const R_TILEGX_IMM16_X1_HW0_TLS_LE: u32 = 81;

/// X0 pipe last hword 0 LE off
pub const R_TILEGX_IMM16_X0_HW0_LAST_TLS_LE: u32 = 82;

/// X1 pipe last hword 0 LE off
pub const R_TILEGX_IMM16_X1_HW0_LAST_TLS_LE: u32 = 83;

/// X0 pipe last hword 1 LE off
pub const R_TILEGX_IMM16_X0_HW1_LAST_TLS_LE: u32 = 84;

/// X1 pipe last hword 1 LE off
pub const R_TILEGX_IMM16_X1_HW1_LAST_TLS_LE: u32 = 85;

/// X0 pipe last hword 0 GD off
pub const R_TILEGX_IMM16_X0_HW0_LAST_TLS_GD: u32 = 86;

/// X1 pipe last hword 0 GD off
pub const R_TILEGX_IMM16_X1_HW0_LAST_TLS_GD: u32 = 87;

/// X0 pipe last hword 1 GD off
pub const R_TILEGX_IMM16_X0_HW1_LAST_TLS_GD: u32 = 88;

/// X1 pipe last hword 1 GD off
pub const R_TILEGX_IMM16_X1_HW1_LAST_TLS_GD: u32 = 89;

/// X0 pipe hword 0 TLS IE offset
pub const R_TILEGX_IMM16_X0_HW0_TLS_IE: u32 = 92;

/// X1 pipe hword 0 TLS IE offset
pub const R_TILEGX_IMM16_X1_HW0_TLS_IE: u32 = 93;

/// X0 pipe PC-rel PLT last hword 0
pub const R_TILEGX_IMM16_X0_HW0_LAST_PLT_PCREL: u32 = 94;

/// X1 pipe PC-rel PLT last hword 0
pub const R_TILEGX_IMM16_X1_HW0_LAST_PLT_PCREL: u32 = 95;

/// X0 pipe PC-rel PLT last hword 1
pub const R_TILEGX_IMM16_X0_HW1_LAST_PLT_PCREL: u32 = 96;

/// X1 pipe PC-rel PLT last hword 1
pub const R_TILEGX_IMM16_X1_HW1_LAST_PLT_PCREL: u32 = 97;

/// X0 pipe PC-rel PLT last hword 2
pub const R_TILEGX_IMM16_X0_HW2_LAST_PLT_PCREL: u32 = 98;

/// X1 pipe PC-rel PLT last hword 2
pub const R_TILEGX_IMM16_X1_HW2_LAST_PLT_PCREL: u32 = 99;

/// X0 pipe last hword 0 IE off
pub const R_TILEGX_IMM16_X0_HW0_LAST_TLS_IE: u32 = 100;

/// X1 pipe last hword 0 IE off
pub const R_TILEGX_IMM16_X1_HW0_LAST_TLS_IE: u32 = 101;

/// X0 pipe last hword 1 IE off
pub const R_TILEGX_IMM16_X0_HW1_LAST_TLS_IE: u32 = 102;

/// X1 pipe last hword 1 IE off
pub const R_TILEGX_IMM16_X1_HW1_LAST_TLS_IE: u32 = 103;

/// 64-bit ID of symbol's module
pub const R_TILEGX_TLS_DTPMOD64: u32 = 106;

/// 64-bit offset in TLS block
pub const R_TILEGX_TLS_DTPOFF64: u32 = 107;

/// 64-bit offset in static TLS block
pub const R_TILEGX_TLS_TPOFF64: u32 = 108;

/// 32-bit ID of symbol's module
pub const R_TILEGX_TLS_DTPMOD32: u32 = 109;

/// 32-bit offset in TLS block
pub const R_TILEGX_TLS_DTPOFF32: u32 = 110;

/// 32-bit offset in static TLS block
pub const R_TILEGX_TLS_TPOFF32: u32 = 111;

/// "jal" for TLS GD
pub const R_TILEGX_TLS_GD_CALL: u32 = 112;

/// X0 pipe "addi" for TLS GD
pub const R_TILEGX_IMM8_X0_TLS_GD_ADD: u32 = 113;

/// X1 pipe "addi" for TLS GD
pub const R_TILEGX_IMM8_X1_TLS_GD_ADD: u32 = 114;

/// Y0 pipe "addi" for TLS GD
pub const R_TILEGX_IMM8_Y0_TLS_GD_ADD: u32 = 115;

/// Y1 pipe "addi" for TLS GD
pub const R_TILEGX_IMM8_Y1_TLS_GD_ADD: u32 = 116;

/// "ld_tls" for TLS IE
pub const R_TILEGX_TLS_IE_LOAD: u32 = 117;

/// X0 pipe "addi" for TLS GD/IE
pub const R_TILEGX_IMM8_X0_TLS_ADD: u32 = 118;

/// X1 pipe "addi" for TLS GD/IE
pub const R_TILEGX_IMM8_X1_TLS_ADD: u32 = 119;

/// Y0 pipe "addi" for TLS GD/IE
pub const R_TILEGX_IMM8_Y0_TLS_ADD: u32 = 120;

/// Y1 pipe "addi" for TLS GD/IE
pub const R_TILEGX_IMM8_Y1_TLS_ADD: u32 = 121;

/// GNU C++ vtable hierarchy
pub const R_TILEGX_GNU_VTINHERIT: u32 = 128;

/// GNU C++ vtable member usage
pub const R_TILEGX_GNU_VTENTRY: u32 = 129;

pub const EF_RISCV_RVC: u32 = 0x0001;

pub const EF_RISCV_FLOAT_ABI: u32 = 0x0006;

pub const EF_RISCV_FLOAT_ABI_SOFT: u32 = 0x0000;

pub const EF_RISCV_FLOAT_ABI_SINGLE: u32 = 0x0002;

pub const EF_RISCV_FLOAT_ABI_DOUBLE: u32 = 0x0004;

pub const EF_RISCV_FLOAT_ABI_QUAD: u32 = 0x0006;

pub const EF_RISCV_RVE: u32 = 0x0008;

pub const EF_RISCV_TSO: u32 = 0x0010;

pub const EF_RISCV_RV64ILP32: u32 = 0x0020;

/// RISC-V attributes section.
pub const SHT_RISCV_ATTRIBUTES: u32 = SHT_LOPROC + 3;

pub const R_RISCV_NONE: u32 = 0;

pub const R_RISCV_32: u32 = 1;

pub const R_RISCV_64: u32 = 2;

pub const R_RISCV_RELATIVE: u32 = 3;

pub const R_RISCV_COPY: u32 = 4;

pub const R_RISCV_JUMP_SLOT: u32 = 5;

pub const R_RISCV_TLS_DTPMOD32: u32 = 6;

pub const R_RISCV_TLS_DTPMOD64: u32 = 7;

pub const R_RISCV_TLS_DTPREL32: u32 = 8;

pub const R_RISCV_TLS_DTPREL64: u32 = 9;

pub const R_RISCV_TLS_TPREL32: u32 = 10;

pub const R_RISCV_TLS_TPREL64: u32 = 11;

pub const R_RISCV_TLSDESC: u32 = 12;

pub const R_RISCV_BRANCH: u32 = 16;

pub const R_RISCV_JAL: u32 = 17;

pub const R_RISCV_CALL: u32 = 18;

pub const R_RISCV_CALL_PLT: u32 = 19;

pub const R_RISCV_GOT_HI20: u32 = 20;

pub const R_RISCV_TLS_GOT_HI20: u32 = 21;

pub const R_RISCV_TLS_GD_HI20: u32 = 22;

pub const R_RISCV_PCREL_HI20: u32 = 23;

pub const R_RISCV_PCREL_LO12_I: u32 = 24;

pub const R_RISCV_PCREL_LO12_S: u32 = 25;

pub const R_RISCV_HI20: u32 = 26;

pub const R_RISCV_LO12_I: u32 = 27;

pub const R_RISCV_LO12_S: u32 = 28;

pub const R_RISCV_TPREL_HI20: u32 = 29;

pub const R_RISCV_TPREL_LO12_I: u32 = 30;

pub const R_RISCV_TPREL_LO12_S: u32 = 31;

pub const R_RISCV_TPREL_ADD: u32 = 32;

pub const R_RISCV_ADD8: u32 = 33;

pub const R_RISCV_ADD16: u32 = 34;

pub const R_RISCV_ADD32: u32 = 35;

pub const R_RISCV_ADD64: u32 = 36;

pub const R_RISCV_SUB8: u32 = 37;

pub const R_RISCV_SUB16: u32 = 38;

pub const R_RISCV_SUB32: u32 = 39;

pub const R_RISCV_SUB64: u32 = 40;

pub const R_RISCV_GOT32_PCREL: u32 = 41;

pub const R_RISCV_ALIGN: u32 = 43;

pub const R_RISCV_RVC_BRANCH: u32 = 44;

pub const R_RISCV_RVC_JUMP: u32 = 45;

pub const R_RISCV_RVC_LUI: u32 = 46;

pub const R_RISCV_GPREL_I: u32 = 47;

pub const R_RISCV_GPREL_S: u32 = 48;

pub const R_RISCV_TPREL_I: u32 = 49;

pub const R_RISCV_TPREL_S: u32 = 50;

pub const R_RISCV_RELAX: u32 = 51;

pub const R_RISCV_SUB6: u32 = 52;

pub const R_RISCV_SET6: u32 = 53;

pub const R_RISCV_SET8: u32 = 54;

pub const R_RISCV_SET16: u32 = 55;

pub const R_RISCV_SET32: u32 = 56;

pub const R_RISCV_32_PCREL: u32 = 57;

pub const R_RISCV_IRELATIVE: u32 = 58;

pub const R_RISCV_PLT32: u32 = 59;

pub const R_RISCV_SET_ULEB128: u32 = 60;

pub const R_RISCV_SUB_ULEB128: u32 = 61;

pub const R_RISCV_TLSDESC_HI20: u32 = 62;

pub const R_RISCV_TLSDESC_LOAD_LO12: u32 = 63;

pub const R_RISCV_TLSDESC_ADD_LO12: u32 = 64;

pub const R_RISCV_TLSDESC_CALL: u32 = 65;

/// No reloc
pub const R_BPF_NONE: u32 = 0;

pub const R_BPF_64_64: u32 = 1;

pub const R_BPF_64_32: u32 = 10;

/// No reloc
pub const R_SBF_NONE: u32 = 0;

pub const R_SBF_64_64: u32 = 1;

pub const R_SBF_64_32: u32 = 10;

pub const R_METAG_HIADDR16: u32 = 0;

pub const R_METAG_LOADDR16: u32 = 1;

/// 32bit absolute address
pub const R_METAG_ADDR32: u32 = 2;

/// No reloc
pub const R_METAG_NONE: u32 = 3;

pub const R_METAG_RELBRANCH: u32 = 4;

pub const R_METAG_GETSETOFF: u32 = 5;

pub const R_METAG_REG32OP1: u32 = 6;

pub const R_METAG_REG32OP2: u32 = 7;

pub const R_METAG_REG32OP3: u32 = 8;

pub const R_METAG_REG16OP1: u32 = 9;

pub const R_METAG_REG16OP2: u32 = 10;

pub const R_METAG_REG16OP3: u32 = 11;

pub const R_METAG_REG32OP4: u32 = 12;

pub const R_METAG_HIOG: u32 = 13;

pub const R_METAG_LOOG: u32 = 14;

pub const R_METAG_REL8: u32 = 15;

pub const R_METAG_REL16: u32 = 16;

pub const R_METAG_GNU_VTINHERIT: u32 = 30;

pub const R_METAG_GNU_VTENTRY: u32 = 31;

pub const R_METAG_HI16_GOTOFF: u32 = 32;

pub const R_METAG_LO16_GOTOFF: u32 = 33;

pub const R_METAG_GETSET_GOTOFF: u32 = 34;

pub const R_METAG_GETSET_GOT: u32 = 35;

pub const R_METAG_HI16_GOTPC: u32 = 36;

pub const R_METAG_LO16_GOTPC: u32 = 37;

pub const R_METAG_HI16_PLT: u32 = 38;

pub const R_METAG_LO16_PLT: u32 = 39;

pub const R_METAG_RELBRANCH_PLT: u32 = 40;

pub const R_METAG_GOTOFF: u32 = 41;

pub const R_METAG_PLT: u32 = 42;

pub const R_METAG_COPY: u32 = 43;

pub const R_METAG_JMP_SLOT: u32 = 44;

pub const R_METAG_RELATIVE: u32 = 45;

pub const R_METAG_GLOB_DAT: u32 = 46;

pub const R_METAG_TLS_GD: u32 = 47;

pub const R_METAG_TLS_LDM: u32 = 48;

pub const R_METAG_TLS_LDO_HI16: u32 = 49;
