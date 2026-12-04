// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 format constants part 4 mirroring `object::elf`.

import { STT_LOPROC, STT_HIPROC, PT_LOPROC, SHT_LOPROC } from "./elf_const_1.cp";
import { DT_LOPROC } from "./elf_const_2.cp";
import { R_PPC_NONE, R_PPC_ADDR32, R_PPC_ADDR24, R_PPC_ADDR16, R_PPC_ADDR16_LO, R_PPC_ADDR16_HI, R_PPC_ADDR16_HA, R_PPC_ADDR14, R_PPC_ADDR14_BRTAKEN, R_PPC_ADDR14_BRNTAKEN, R_PPC_REL24, R_PPC_REL14, R_PPC_REL14_BRTAKEN, R_PPC_REL14_BRNTAKEN, R_PPC_GOT16, R_PPC_GOT16_LO, R_PPC_GOT16_HI, R_PPC_GOT16_HA, R_PPC_COPY, R_PPC_GLOB_DAT, R_PPC_JMP_SLOT, R_PPC_RELATIVE, R_PPC_UADDR32, R_PPC_UADDR16, R_PPC_REL32, R_PPC_PLT32, R_PPC_PLTREL32, R_PPC_PLT16_LO, R_PPC_PLT16_HI, R_PPC_PLT16_HA, R_PPC_SECTOFF, R_PPC_SECTOFF_LO, R_PPC_SECTOFF_HI, R_PPC_SECTOFF_HA } from "./elf_const_3.cp";

const FEATURE_OBJECT_ELF: bool = true;

/// half16* (sym+add)@got@tprel
pub const R_PPC_GOT_TPREL16: u32 = 87;

/// half16  (sym+add)@got@tprel@l
pub const R_PPC_GOT_TPREL16_LO: u32 = 88;

/// half16  (sym+add)@got@tprel@h
pub const R_PPC_GOT_TPREL16_HI: u32 = 89;

/// half16  (sym+add)@got@tprel@ha
pub const R_PPC_GOT_TPREL16_HA: u32 = 90;

/// half16* (sym+add)@got@dtprel
pub const R_PPC_GOT_DTPREL16: u32 = 91;

/// half16* (sym+add)@got@dtprel@l
pub const R_PPC_GOT_DTPREL16_LO: u32 = 92;

/// half16* (sym+add)@got@dtprel@h
pub const R_PPC_GOT_DTPREL16_HI: u32 = 93;

/// half16* (sym+add)@got@dtprel@ha
pub const R_PPC_GOT_DTPREL16_HA: u32 = 94;

/// none    (sym+add)@tlsgd
pub const R_PPC_TLSGD: u32 = 95;

/// none    (sym+add)@tlsld
pub const R_PPC_TLSLD: u32 = 96;

pub const R_PPC_EMB_NADDR32: u32 = 101;

pub const R_PPC_EMB_NADDR16: u32 = 102;

pub const R_PPC_EMB_NADDR16_LO: u32 = 103;

pub const R_PPC_EMB_NADDR16_HI: u32 = 104;

pub const R_PPC_EMB_NADDR16_HA: u32 = 105;

pub const R_PPC_EMB_SDAI16: u32 = 106;

pub const R_PPC_EMB_SDA2I16: u32 = 107;

pub const R_PPC_EMB_SDA2REL: u32 = 108;

/// 16 bit offset in SDA
pub const R_PPC_EMB_SDA21: u32 = 109;

pub const R_PPC_EMB_MRKREF: u32 = 110;

pub const R_PPC_EMB_RELSEC16: u32 = 111;

pub const R_PPC_EMB_RELST_LO: u32 = 112;

pub const R_PPC_EMB_RELST_HI: u32 = 113;

pub const R_PPC_EMB_RELST_HA: u32 = 114;

pub const R_PPC_EMB_BIT_FLD: u32 = 115;

/// 16 bit relative offset in SDA
pub const R_PPC_EMB_RELSDA: u32 = 116;

/// like EMB_SDA21, but lower 16 bit
pub const R_PPC_DIAB_SDA21_LO: u32 = 180;

/// like EMB_SDA21, but high 16 bit
pub const R_PPC_DIAB_SDA21_HI: u32 = 181;

/// like EMB_SDA21, adjusted high 16
pub const R_PPC_DIAB_SDA21_HA: u32 = 182;

/// like EMB_RELSDA, but lower 16 bit
pub const R_PPC_DIAB_RELSDA_LO: u32 = 183;

/// like EMB_RELSDA, but high 16 bit
pub const R_PPC_DIAB_RELSDA_HI: u32 = 184;

/// like EMB_RELSDA, adjusted high 16
pub const R_PPC_DIAB_RELSDA_HA: u32 = 185;

/// GNU extension to support local ifunc.
pub const R_PPC_IRELATIVE: u32 = 248;

/// half16   (sym+add-.)
pub const R_PPC_REL16: u32 = 249;

/// half16   (sym+add-.)@l
pub const R_PPC_REL16_LO: u32 = 250;

/// half16   (sym+add-.)@h
pub const R_PPC_REL16_HI: u32 = 251;

/// half16   (sym+add-.)@ha
pub const R_PPC_REL16_HA: u32 = 252;

/// This is a phony reloc to handle any old fashioned TOC16 references that may
/// still be in object files.
pub const R_PPC_TOC16: u32 = 255;

pub const DT_PPC_GOT: u32 = DT_LOPROC + 0;

pub const DT_PPC_OPT: u32 = DT_LOPROC + 1;

pub const PPC_OPT_TLS: u32 = 1;

pub const R_PPC64_NONE: u32 = R_PPC_NONE;

/// 32bit absolute address
pub const R_PPC64_ADDR32: u32 = R_PPC_ADDR32;

/// 26bit address, word aligned
pub const R_PPC64_ADDR24: u32 = R_PPC_ADDR24;

/// 16bit absolute address
pub const R_PPC64_ADDR16: u32 = R_PPC_ADDR16;

/// lower 16bits of address
pub const R_PPC64_ADDR16_LO: u32 = R_PPC_ADDR16_LO;

/// high 16bits of address.
pub const R_PPC64_ADDR16_HI: u32 = R_PPC_ADDR16_HI;

/// adjusted high 16bits.
pub const R_PPC64_ADDR16_HA: u32 = R_PPC_ADDR16_HA;

/// 16bit address, word aligned
pub const R_PPC64_ADDR14: u32 = R_PPC_ADDR14;

pub const R_PPC64_ADDR14_BRTAKEN: u32 = R_PPC_ADDR14_BRTAKEN;

pub const R_PPC64_ADDR14_BRNTAKEN: u32 = R_PPC_ADDR14_BRNTAKEN;

/// PC-rel. 26 bit, word aligned
pub const R_PPC64_REL24: u32 = R_PPC_REL24;

/// PC relative 16 bit
pub const R_PPC64_REL14: u32 = R_PPC_REL14;

pub const R_PPC64_REL14_BRTAKEN: u32 = R_PPC_REL14_BRTAKEN;

pub const R_PPC64_REL14_BRNTAKEN: u32 = R_PPC_REL14_BRNTAKEN;

pub const R_PPC64_GOT16: u32 = R_PPC_GOT16;

pub const R_PPC64_GOT16_LO: u32 = R_PPC_GOT16_LO;

pub const R_PPC64_GOT16_HI: u32 = R_PPC_GOT16_HI;

pub const R_PPC64_GOT16_HA: u32 = R_PPC_GOT16_HA;

pub const R_PPC64_COPY: u32 = R_PPC_COPY;

pub const R_PPC64_GLOB_DAT: u32 = R_PPC_GLOB_DAT;

pub const R_PPC64_JMP_SLOT: u32 = R_PPC_JMP_SLOT;

pub const R_PPC64_RELATIVE: u32 = R_PPC_RELATIVE;

pub const R_PPC64_UADDR32: u32 = R_PPC_UADDR32;

pub const R_PPC64_UADDR16: u32 = R_PPC_UADDR16;

pub const R_PPC64_REL32: u32 = R_PPC_REL32;

pub const R_PPC64_PLT32: u32 = R_PPC_PLT32;

pub const R_PPC64_PLTREL32: u32 = R_PPC_PLTREL32;

pub const R_PPC64_PLT16_LO: u32 = R_PPC_PLT16_LO;

pub const R_PPC64_PLT16_HI: u32 = R_PPC_PLT16_HI;

pub const R_PPC64_PLT16_HA: u32 = R_PPC_PLT16_HA;

pub const R_PPC64_SECTOFF: u32 = R_PPC_SECTOFF;

pub const R_PPC64_SECTOFF_LO: u32 = R_PPC_SECTOFF_LO;

pub const R_PPC64_SECTOFF_HI: u32 = R_PPC_SECTOFF_HI;

pub const R_PPC64_SECTOFF_HA: u32 = R_PPC_SECTOFF_HA;

/// word30 (S + A - P) >> 2
pub const R_PPC64_ADDR30: u32 = 37;

/// doubleword64 S + A
pub const R_PPC64_ADDR64: u32 = 38;

/// half16 #higher(S + A)
pub const R_PPC64_ADDR16_HIGHER: u32 = 39;

/// half16 #highera(S + A)
pub const R_PPC64_ADDR16_HIGHERA: u32 = 40;

/// half16 #highest(S + A)
pub const R_PPC64_ADDR16_HIGHEST: u32 = 41;

/// half16 #highesta(S + A)
pub const R_PPC64_ADDR16_HIGHESTA: u32 = 42;

/// doubleword64 S + A
pub const R_PPC64_UADDR64: u32 = 43;

/// doubleword64 S + A - P
pub const R_PPC64_REL64: u32 = 44;

/// doubleword64 L + A
pub const R_PPC64_PLT64: u32 = 45;

/// doubleword64 L + A - P
pub const R_PPC64_PLTREL64: u32 = 46;

/// half16* S + A - .TOC
pub const R_PPC64_TOC16: u32 = 47;

/// half16 #lo(S + A - .TOC.)
pub const R_PPC64_TOC16_LO: u32 = 48;

/// half16 #hi(S + A - .TOC.)
pub const R_PPC64_TOC16_HI: u32 = 49;

/// half16 #ha(S + A - .TOC.)
pub const R_PPC64_TOC16_HA: u32 = 50;

/// doubleword64 .TOC
pub const R_PPC64_TOC: u32 = 51;

/// half16* M + A
pub const R_PPC64_PLTGOT16: u32 = 52;

/// half16 #lo(M + A)
pub const R_PPC64_PLTGOT16_LO: u32 = 53;

/// half16 #hi(M + A)
pub const R_PPC64_PLTGOT16_HI: u32 = 54;

/// half16 #ha(M + A)
pub const R_PPC64_PLTGOT16_HA: u32 = 55;

/// half16ds* (S + A) >> 2
pub const R_PPC64_ADDR16_DS: u32 = 56;

/// half16ds  #lo(S + A) >> 2
pub const R_PPC64_ADDR16_LO_DS: u32 = 57;

/// half16ds* (G + A) >> 2
pub const R_PPC64_GOT16_DS: u32 = 58;

/// half16ds  #lo(G + A) >> 2
pub const R_PPC64_GOT16_LO_DS: u32 = 59;

/// half16ds  #lo(L + A) >> 2
pub const R_PPC64_PLT16_LO_DS: u32 = 60;

/// half16ds* (R + A) >> 2
pub const R_PPC64_SECTOFF_DS: u32 = 61;

/// half16ds  #lo(R + A) >> 2
pub const R_PPC64_SECTOFF_LO_DS: u32 = 62;

/// half16ds* (S + A - .TOC.) >> 2
pub const R_PPC64_TOC16_DS: u32 = 63;

/// half16ds  #lo(S + A - .TOC.) >> 2
pub const R_PPC64_TOC16_LO_DS: u32 = 64;

/// half16ds* (M + A) >> 2
pub const R_PPC64_PLTGOT16_DS: u32 = 65;

/// half16ds  #lo(M + A) >> 2
pub const R_PPC64_PLTGOT16_LO_DS: u32 = 66;

/// none    (sym+add)@tls
pub const R_PPC64_TLS: u32 = 67;

/// doubleword64 (sym+add)@dtpmod
pub const R_PPC64_DTPMOD64: u32 = 68;

/// half16* (sym+add)@tprel
pub const R_PPC64_TPREL16: u32 = 69;

/// half16  (sym+add)@tprel@l
pub const R_PPC64_TPREL16_LO: u32 = 70;

/// half16  (sym+add)@tprel@h
pub const R_PPC64_TPREL16_HI: u32 = 71;

/// half16  (sym+add)@tprel@ha
pub const R_PPC64_TPREL16_HA: u32 = 72;

/// doubleword64 (sym+add)@tprel
pub const R_PPC64_TPREL64: u32 = 73;

/// half16* (sym+add)@dtprel
pub const R_PPC64_DTPREL16: u32 = 74;

/// half16  (sym+add)@dtprel@l
pub const R_PPC64_DTPREL16_LO: u32 = 75;

/// half16  (sym+add)@dtprel@h
pub const R_PPC64_DTPREL16_HI: u32 = 76;

/// half16  (sym+add)@dtprel@ha
pub const R_PPC64_DTPREL16_HA: u32 = 77;

/// doubleword64 (sym+add)@dtprel
pub const R_PPC64_DTPREL64: u32 = 78;

/// half16* (sym+add)@got@tlsgd
pub const R_PPC64_GOT_TLSGD16: u32 = 79;

/// half16  (sym+add)@got@tlsgd@l
pub const R_PPC64_GOT_TLSGD16_LO: u32 = 80;

/// half16  (sym+add)@got@tlsgd@h
pub const R_PPC64_GOT_TLSGD16_HI: u32 = 81;

/// half16  (sym+add)@got@tlsgd@ha
pub const R_PPC64_GOT_TLSGD16_HA: u32 = 82;

/// half16* (sym+add)@got@tlsld
pub const R_PPC64_GOT_TLSLD16: u32 = 83;

/// half16  (sym+add)@got@tlsld@l
pub const R_PPC64_GOT_TLSLD16_LO: u32 = 84;

/// half16  (sym+add)@got@tlsld@h
pub const R_PPC64_GOT_TLSLD16_HI: u32 = 85;

/// half16  (sym+add)@got@tlsld@ha
pub const R_PPC64_GOT_TLSLD16_HA: u32 = 86;

/// half16ds* (sym+add)@got@tprel
pub const R_PPC64_GOT_TPREL16_DS: u32 = 87;

/// half16ds (sym+add)@got@tprel@l
pub const R_PPC64_GOT_TPREL16_LO_DS: u32 = 88;

/// half16  (sym+add)@got@tprel@h
pub const R_PPC64_GOT_TPREL16_HI: u32 = 89;

/// half16  (sym+add)@got@tprel@ha
pub const R_PPC64_GOT_TPREL16_HA: u32 = 90;

/// half16ds* (sym+add)@got@dtprel
pub const R_PPC64_GOT_DTPREL16_DS: u32 = 91;

/// half16ds (sym+add)@got@dtprel@l
pub const R_PPC64_GOT_DTPREL16_LO_DS: u32 = 92;

/// half16  (sym+add)@got@dtprel@h
pub const R_PPC64_GOT_DTPREL16_HI: u32 = 93;

/// half16  (sym+add)@got@dtprel@ha
pub const R_PPC64_GOT_DTPREL16_HA: u32 = 94;

/// half16ds* (sym+add)@tprel
pub const R_PPC64_TPREL16_DS: u32 = 95;

/// half16ds (sym+add)@tprel@l
pub const R_PPC64_TPREL16_LO_DS: u32 = 96;

/// half16  (sym+add)@tprel@higher
pub const R_PPC64_TPREL16_HIGHER: u32 = 97;

/// half16  (sym+add)@tprel@highera
pub const R_PPC64_TPREL16_HIGHERA: u32 = 98;

/// half16  (sym+add)@tprel@highest
pub const R_PPC64_TPREL16_HIGHEST: u32 = 99;

/// half16  (sym+add)@tprel@highesta
pub const R_PPC64_TPREL16_HIGHESTA: u32 = 100;

/// half16ds* (sym+add)@dtprel
pub const R_PPC64_DTPREL16_DS: u32 = 101;

/// half16ds (sym+add)@dtprel@l
pub const R_PPC64_DTPREL16_LO_DS: u32 = 102;

/// half16  (sym+add)@dtprel@higher
pub const R_PPC64_DTPREL16_HIGHER: u32 = 103;

/// half16  (sym+add)@dtprel@highera
pub const R_PPC64_DTPREL16_HIGHERA: u32 = 104;

/// half16  (sym+add)@dtprel@highest
pub const R_PPC64_DTPREL16_HIGHEST: u32 = 105;

/// half16  (sym+add)@dtprel@highesta
pub const R_PPC64_DTPREL16_HIGHESTA: u32 = 106;

/// none    (sym+add)@tlsgd
pub const R_PPC64_TLSGD: u32 = 107;

/// none    (sym+add)@tlsld
pub const R_PPC64_TLSLD: u32 = 108;

/// none
pub const R_PPC64_TOCSAVE: u32 = 109;

pub const R_PPC64_ADDR16_HIGH: u32 = 110;

pub const R_PPC64_ADDR16_HIGHA: u32 = 111;

pub const R_PPC64_TPREL16_HIGH: u32 = 112;

pub const R_PPC64_TPREL16_HIGHA: u32 = 113;

pub const R_PPC64_DTPREL16_HIGH: u32 = 114;

pub const R_PPC64_DTPREL16_HIGHA: u32 = 115;

/// GNU extension to support local ifunc.
pub const R_PPC64_JMP_IREL: u32 = 247;

/// GNU extension to support local ifunc.
pub const R_PPC64_IRELATIVE: u32 = 248;

/// half16   (sym+add-.)
pub const R_PPC64_REL16: u32 = 249;

/// half16   (sym+add-.)@l
pub const R_PPC64_REL16_LO: u32 = 250;

/// half16   (sym+add-.)@h
pub const R_PPC64_REL16_HI: u32 = 251;

/// half16   (sym+add-.)@ha
pub const R_PPC64_REL16_HA: u32 = 252;

/// PowerPC64 bits specifying ABI.
///
/// 1 for original function descriptor using ABI,
/// 2 for revised ABI without function descriptors,
/// 0 for unspecified or not using any features affected by the differences.
pub const EF_PPC64_ABI: u32 = 3;

pub const DT_PPC64_GLINK: u32 = DT_LOPROC + 0;

pub const DT_PPC64_OPD: u32 = DT_LOPROC + 1;

pub const DT_PPC64_OPDSZ: u32 = DT_LOPROC + 2;

pub const DT_PPC64_OPT: u32 = DT_LOPROC + 3;

pub const PPC64_OPT_TLS: u32 = 1;

pub const PPC64_OPT_MULTI_TOC: u32 = 2;

pub const PPC64_OPT_LOCALENTRY: u32 = 4;

pub const STO_PPC64_LOCAL_BIT: u8 = 5;

pub const STO_PPC64_LOCAL_MASK: u8 = (7 << STO_PPC64_LOCAL_BIT) as u8;

pub const EF_ARM_RELEXEC: u32 = 0x01;

pub const EF_ARM_HASENTRY: u32 = 0x02;

pub const EF_ARM_INTERWORK: u32 = 0x04;

pub const EF_ARM_APCS_26: u32 = 0x08;

pub const EF_ARM_APCS_FLOAT: u32 = 0x10;

pub const EF_ARM_PIC: u32 = 0x20;

/// 8-bit structure alignment is in use
pub const EF_ARM_ALIGN8: u32 = 0x40;

pub const EF_ARM_NEW_ABI: u32 = 0x80;

pub const EF_ARM_OLD_ABI: u32 = 0x100;

pub const EF_ARM_SOFT_FLOAT: u32 = 0x200;

pub const EF_ARM_VFP_FLOAT: u32 = 0x400;

pub const EF_ARM_MAVERICK_FLOAT: u32 = 0x800;

/// NB conflicts with EF_ARM_SOFT_FLOAT
pub const EF_ARM_ABI_FLOAT_SOFT: u32 = 0x200;

/// NB conflicts with EF_ARM_VFP_FLOAT
pub const EF_ARM_ABI_FLOAT_HARD: u32 = 0x400;

pub const EF_ARM_SYMSARESORTED: u32 = 0x04;

pub const EF_ARM_DYNSYMSUSESEGIDX: u32 = 0x08;

pub const EF_ARM_MAPSYMSFIRST: u32 = 0x10;

pub const EF_ARM_BE8: u32 = 0x0080_0000;

pub const EF_ARM_LE8: u32 = 0x0040_0000;

pub const EF_ARM_EABIMASK: u32 = 0xff00_0000;

pub const EF_ARM_EABI_UNKNOWN: u32 = 0x0000_0000;

pub const EF_ARM_EABI_VER1: u32 = 0x0100_0000;

pub const EF_ARM_EABI_VER2: u32 = 0x0200_0000;

pub const EF_ARM_EABI_VER3: u32 = 0x0300_0000;

pub const EF_ARM_EABI_VER4: u32 = 0x0400_0000;

pub const EF_ARM_EABI_VER5: u32 = 0x0500_0000;

/// A Thumb function.
pub const STT_ARM_TFUNC: u8 = STT_LOPROC;

/// A Thumb label.
pub const STT_ARM_16BIT: u8 = STT_HIPROC;

/// Section contains an entry point
pub const SHF_ARM_ENTRYSECT: u32 = 0x1000_0000;

/// Section may be multiply defined in the input to a link step.
pub const SHF_ARM_COMDEF: u32 = 0x8000_0000;

/// Segment contains the location addressed by the static base.
pub const PF_ARM_SB: u32 = 0x1000_0000;

/// Position-independent segment.
pub const PF_ARM_PI: u32 = 0x2000_0000;

/// Absolute segment.
pub const PF_ARM_ABS: u32 = 0x4000_0000;

/// ARM unwind segment.
pub const PT_ARM_EXIDX: u32 = PT_LOPROC + 1;

/// ARM unwind section.
pub const SHT_ARM_EXIDX: u32 = SHT_LOPROC + 1;

/// Preemption details.
pub const SHT_ARM_PREEMPTMAP: u32 = SHT_LOPROC + 2;

/// ARM attributes section.
pub const SHT_ARM_ATTRIBUTES: u32 = SHT_LOPROC + 3;

/// AArch64 attributes section.
pub const SHT_AARCH64_ATTRIBUTES: u32 = SHT_LOPROC + 3;

/// No relocation.
pub const R_AARCH64_NONE: u32 = 0;

/// Direct 32 bit.
pub const R_AARCH64_P32_ABS32: u32 = 1;

/// Copy symbol at runtime.
pub const R_AARCH64_P32_COPY: u32 = 180;

/// Create GOT entry.
pub const R_AARCH64_P32_GLOB_DAT: u32 = 181;

/// Create PLT entry.
pub const R_AARCH64_P32_JUMP_SLOT: u32 = 182;

/// Adjust by program base.
pub const R_AARCH64_P32_RELATIVE: u32 = 183;

/// Module number, 32 bit.
pub const R_AARCH64_P32_TLS_DTPMOD: u32 = 184;

/// Module-relative offset, 32 bit.
pub const R_AARCH64_P32_TLS_DTPREL: u32 = 185;

/// TP-relative offset, 32 bit.
pub const R_AARCH64_P32_TLS_TPREL: u32 = 186;

/// TLS Descriptor.
pub const R_AARCH64_P32_TLSDESC: u32 = 187;

/// STT_GNU_IFUNC relocation.
pub const R_AARCH64_P32_IRELATIVE: u32 = 188;

/// Direct 64 bit.
pub const R_AARCH64_ABS64: u32 = 257;

/// Direct 32 bit.
pub const R_AARCH64_ABS32: u32 = 258;

/// Direct 16-bit.
pub const R_AARCH64_ABS16: u32 = 259;

/// PC-relative 64-bit.
pub const R_AARCH64_PREL64: u32 = 260;

/// PC-relative 32-bit.
pub const R_AARCH64_PREL32: u32 = 261;

/// PC-relative 16-bit.
pub const R_AARCH64_PREL16: u32 = 262;

/// Dir. MOVZ imm. from bits 15:0.
pub const R_AARCH64_MOVW_UABS_G0: u32 = 263;

/// Likewise for MOVK; no check.
pub const R_AARCH64_MOVW_UABS_G0_NC: u32 = 264;

/// Dir. MOVZ imm. from bits 31:16.
pub const R_AARCH64_MOVW_UABS_G1: u32 = 265;

/// Likewise for MOVK; no check.
pub const R_AARCH64_MOVW_UABS_G1_NC: u32 = 266;

/// Dir. MOVZ imm. from bits 47:32.
pub const R_AARCH64_MOVW_UABS_G2: u32 = 267;

/// Likewise for MOVK; no check.
pub const R_AARCH64_MOVW_UABS_G2_NC: u32 = 268;

/// Dir. MOV{K,Z} imm. from 63:48.
pub const R_AARCH64_MOVW_UABS_G3: u32 = 269;

/// Dir. MOV{N,Z} imm. from 15:0.
pub const R_AARCH64_MOVW_SABS_G0: u32 = 270;

/// Dir. MOV{N,Z} imm. from 31:16.
pub const R_AARCH64_MOVW_SABS_G1: u32 = 271;

/// Dir. MOV{N,Z} imm. from 47:32.
pub const R_AARCH64_MOVW_SABS_G2: u32 = 272;

/// PC-rel. LD imm. from bits 20:2.
pub const R_AARCH64_LD_PREL_LO19: u32 = 273;

/// PC-rel. ADR imm. from bits 20:0.
pub const R_AARCH64_ADR_PREL_LO21: u32 = 274;

/// Page-rel. ADRP imm. from 32:12.
pub const R_AARCH64_ADR_PREL_PG_HI21: u32 = 275;

/// Likewise; no overflow check.
pub const R_AARCH64_ADR_PREL_PG_HI21_NC: u32 = 276;

/// Dir. ADD imm. from bits 11:0.
pub const R_AARCH64_ADD_ABS_LO12_NC: u32 = 277;

/// Likewise for LD/ST; no check.
pub const R_AARCH64_LDST8_ABS_LO12_NC: u32 = 278;

/// PC-rel. TBZ/TBNZ imm. from 15:2.
pub const R_AARCH64_TSTBR14: u32 = 279;

/// PC-rel. cond. br. imm. from 20:2.
pub const R_AARCH64_CONDBR19: u32 = 280;

/// PC-rel. B imm. from bits 27:2.
pub const R_AARCH64_JUMP26: u32 = 282;

/// Likewise for CALL.
pub const R_AARCH64_CALL26: u32 = 283;

/// Dir. ADD imm. from bits 11:1.
pub const R_AARCH64_LDST16_ABS_LO12_NC: u32 = 284;

/// Likewise for bits 11:2.
pub const R_AARCH64_LDST32_ABS_LO12_NC: u32 = 285;

/// Likewise for bits 11:3.
pub const R_AARCH64_LDST64_ABS_LO12_NC: u32 = 286;

/// PC-rel. MOV{N,Z} imm. from 15:0.
pub const R_AARCH64_MOVW_PREL_G0: u32 = 287;

/// Likewise for MOVK; no check.
pub const R_AARCH64_MOVW_PREL_G0_NC: u32 = 288;

/// PC-rel. MOV{N,Z} imm. from 31:16.
pub const R_AARCH64_MOVW_PREL_G1: u32 = 289;

/// Likewise for MOVK; no check.
pub const R_AARCH64_MOVW_PREL_G1_NC: u32 = 290;

/// PC-rel. MOV{N,Z} imm. from 47:32.
pub const R_AARCH64_MOVW_PREL_G2: u32 = 291;

/// Likewise for MOVK; no check.
pub const R_AARCH64_MOVW_PREL_G2_NC: u32 = 292;

/// PC-rel. MOV{N,Z} imm. from 63:48.
pub const R_AARCH64_MOVW_PREL_G3: u32 = 293;

/// Dir. ADD imm. from bits 11:4.
pub const R_AARCH64_LDST128_ABS_LO12_NC: u32 = 299;

/// GOT-rel. off. MOV{N,Z} imm. 15:0.
pub const R_AARCH64_MOVW_GOTOFF_G0: u32 = 300;

/// Likewise for MOVK; no check.
pub const R_AARCH64_MOVW_GOTOFF_G0_NC: u32 = 301;

/// GOT-rel. o. MOV{N,Z} imm. 31:16.
pub const R_AARCH64_MOVW_GOTOFF_G1: u32 = 302;

/// Likewise for MOVK; no check.
pub const R_AARCH64_MOVW_GOTOFF_G1_NC: u32 = 303;

/// GOT-rel. o. MOV{N,Z} imm. 47:32.
pub const R_AARCH64_MOVW_GOTOFF_G2: u32 = 304;

/// Likewise for MOVK; no check.
pub const R_AARCH64_MOVW_GOTOFF_G2_NC: u32 = 305;

/// GOT-rel. o. MOV{N,Z} imm. 63:48.
pub const R_AARCH64_MOVW_GOTOFF_G3: u32 = 306;

/// GOT-relative 64-bit.
pub const R_AARCH64_GOTREL64: u32 = 307;

/// GOT-relative 32-bit.
pub const R_AARCH64_GOTREL32: u32 = 308;

/// PC-rel. GOT off. load imm. 20:2.
pub const R_AARCH64_GOT_LD_PREL19: u32 = 309;

/// GOT-rel. off. LD/ST imm. 14:3.
pub const R_AARCH64_LD64_GOTOFF_LO15: u32 = 310;

/// P-page-rel. GOT off. ADRP 32:12.
pub const R_AARCH64_ADR_GOT_PAGE: u32 = 311;

/// Dir. GOT off. LD/ST imm. 11:3.
pub const R_AARCH64_LD64_GOT_LO12_NC: u32 = 312;

/// GOT-page-rel. GOT off. LD/ST 14:3
pub const R_AARCH64_LD64_GOTPAGE_LO15: u32 = 313;

/// PC-relative ADR imm. 20:0.
pub const R_AARCH64_TLSGD_ADR_PREL21: u32 = 512;

/// page-rel. ADRP imm. 32:12.
pub const R_AARCH64_TLSGD_ADR_PAGE21: u32 = 513;

/// direct ADD imm. from 11:0.
pub const R_AARCH64_TLSGD_ADD_LO12_NC: u32 = 514;

/// GOT-rel. MOV{N,Z} 31:16.
pub const R_AARCH64_TLSGD_MOVW_G1: u32 = 515;

/// GOT-rel. MOVK imm. 15:0.
pub const R_AARCH64_TLSGD_MOVW_G0_NC: u32 = 516;

/// Like 512; local dynamic model.
pub const R_AARCH64_TLSLD_ADR_PREL21: u32 = 517;

/// Like 513; local dynamic model.
pub const R_AARCH64_TLSLD_ADR_PAGE21: u32 = 518;

/// Like 514; local dynamic model.
pub const R_AARCH64_TLSLD_ADD_LO12_NC: u32 = 519;

/// Like 515; local dynamic model.
pub const R_AARCH64_TLSLD_MOVW_G1: u32 = 520;

/// Like 516; local dynamic model.
pub const R_AARCH64_TLSLD_MOVW_G0_NC: u32 = 521;

/// TLS PC-rel. load imm. 20:2.
pub const R_AARCH64_TLSLD_LD_PREL19: u32 = 522;

/// TLS DTP-rel. MOV{N,Z} 47:32.
pub const R_AARCH64_TLSLD_MOVW_DTPREL_G2: u32 = 523;

/// TLS DTP-rel. MOV{N,Z} 31:16.
pub const R_AARCH64_TLSLD_MOVW_DTPREL_G1: u32 = 524;

/// Likewise; MOVK; no check.
pub const R_AARCH64_TLSLD_MOVW_DTPREL_G1_NC: u32 = 525;

/// TLS DTP-rel. MOV{N,Z} 15:0.
pub const R_AARCH64_TLSLD_MOVW_DTPREL_G0: u32 = 526;

/// Likewise; MOVK; no check.
pub const R_AARCH64_TLSLD_MOVW_DTPREL_G0_NC: u32 = 527;

/// DTP-rel. ADD imm. from 23:12.
pub const R_AARCH64_TLSLD_ADD_DTPREL_HI12: u32 = 528;

/// DTP-rel. ADD imm. from 11:0.
pub const R_AARCH64_TLSLD_ADD_DTPREL_LO12: u32 = 529;

/// Likewise; no ovfl. check.
pub const R_AARCH64_TLSLD_ADD_DTPREL_LO12_NC: u32 = 530;

/// DTP-rel. LD/ST imm. 11:0.
pub const R_AARCH64_TLSLD_LDST8_DTPREL_LO12: u32 = 531;

/// Likewise; no check.
pub const R_AARCH64_TLSLD_LDST8_DTPREL_LO12_NC: u32 = 532;

/// DTP-rel. LD/ST imm. 11:1.
pub const R_AARCH64_TLSLD_LDST16_DTPREL_LO12: u32 = 533;

/// Likewise; no check.
pub const R_AARCH64_TLSLD_LDST16_DTPREL_LO12_NC: u32 = 534;

/// DTP-rel. LD/ST imm. 11:2.
pub const R_AARCH64_TLSLD_LDST32_DTPREL_LO12: u32 = 535;

/// Likewise; no check.
pub const R_AARCH64_TLSLD_LDST32_DTPREL_LO12_NC: u32 = 536;

/// DTP-rel. LD/ST imm. 11:3.
pub const R_AARCH64_TLSLD_LDST64_DTPREL_LO12: u32 = 537;

/// Likewise; no check.
pub const R_AARCH64_TLSLD_LDST64_DTPREL_LO12_NC: u32 = 538;

/// GOT-rel. MOV{N,Z} 31:16.
pub const R_AARCH64_TLSIE_MOVW_GOTTPREL_G1: u32 = 539;

/// GOT-rel. MOVK 15:0.
pub const R_AARCH64_TLSIE_MOVW_GOTTPREL_G0_NC: u32 = 540;

/// Page-rel. ADRP 32:12.
pub const R_AARCH64_TLSIE_ADR_GOTTPREL_PAGE21: u32 = 541;

/// Direct LD off. 11:3.
pub const R_AARCH64_TLSIE_LD64_GOTTPREL_LO12_NC: u32 = 542;

/// PC-rel. load imm. 20:2.
pub const R_AARCH64_TLSIE_LD_GOTTPREL_PREL19: u32 = 543;

/// TLS TP-rel. MOV{N,Z} 47:32.
pub const R_AARCH64_TLSLE_MOVW_TPREL_G2: u32 = 544;

/// TLS TP-rel. MOV{N,Z} 31:16.
pub const R_AARCH64_TLSLE_MOVW_TPREL_G1: u32 = 545;

/// Likewise; MOVK; no check.
pub const R_AARCH64_TLSLE_MOVW_TPREL_G1_NC: u32 = 546;

/// TLS TP-rel. MOV{N,Z} 15:0.
pub const R_AARCH64_TLSLE_MOVW_TPREL_G0: u32 = 547;

/// Likewise; MOVK; no check.
pub const R_AARCH64_TLSLE_MOVW_TPREL_G0_NC: u32 = 548;

/// TP-rel. ADD imm. 23:12.
pub const R_AARCH64_TLSLE_ADD_TPREL_HI12: u32 = 549;

/// TP-rel. ADD imm. 11:0.
pub const R_AARCH64_TLSLE_ADD_TPREL_LO12: u32 = 550;

/// Likewise; no ovfl. check.
pub const R_AARCH64_TLSLE_ADD_TPREL_LO12_NC: u32 = 551;

/// TP-rel. LD/ST off. 11:0.
pub const R_AARCH64_TLSLE_LDST8_TPREL_LO12: u32 = 552;

/// Likewise; no ovfl. check.
pub const R_AARCH64_TLSLE_LDST8_TPREL_LO12_NC: u32 = 553;

/// TP-rel. LD/ST off. 11:1.
pub const R_AARCH64_TLSLE_LDST16_TPREL_LO12: u32 = 554;

/// Likewise; no check.
pub const R_AARCH64_TLSLE_LDST16_TPREL_LO12_NC: u32 = 555;

/// TP-rel. LD/ST off. 11:2.
pub const R_AARCH64_TLSLE_LDST32_TPREL_LO12: u32 = 556;

/// Likewise; no check.
pub const R_AARCH64_TLSLE_LDST32_TPREL_LO12_NC: u32 = 557;

/// TP-rel. LD/ST off. 11:3.
pub const R_AARCH64_TLSLE_LDST64_TPREL_LO12: u32 = 558;

/// Likewise; no check.
pub const R_AARCH64_TLSLE_LDST64_TPREL_LO12_NC: u32 = 559;

/// PC-rel. load immediate 20:2.
pub const R_AARCH64_TLSDESC_LD_PREL19: u32 = 560;

/// PC-rel. ADR immediate 20:0.
pub const R_AARCH64_TLSDESC_ADR_PREL21: u32 = 561;

/// Page-rel. ADRP imm. 32:12.
pub const R_AARCH64_TLSDESC_ADR_PAGE21: u32 = 562;

/// Direct LD off. from 11:3.
pub const R_AARCH64_TLSDESC_LD64_LO12: u32 = 563;

/// Direct ADD imm. from 11:0.
pub const R_AARCH64_TLSDESC_ADD_LO12: u32 = 564;

/// GOT-rel. MOV{N,Z} imm. 31:16.
pub const R_AARCH64_TLSDESC_OFF_G1: u32 = 565;

/// GOT-rel. MOVK imm. 15:0; no ck.
pub const R_AARCH64_TLSDESC_OFF_G0_NC: u32 = 566;

/// Relax LDR.
pub const R_AARCH64_TLSDESC_LDR: u32 = 567;

/// Relax ADD.
pub const R_AARCH64_TLSDESC_ADD: u32 = 568;

/// Relax BLR.
pub const R_AARCH64_TLSDESC_CALL: u32 = 569;

/// TP-rel. LD/ST off. 11:4.
pub const R_AARCH64_TLSLE_LDST128_TPREL_LO12: u32 = 570;

/// Likewise; no check.
pub const R_AARCH64_TLSLE_LDST128_TPREL_LO12_NC: u32 = 571;

/// DTP-rel. LD/ST imm. 11:4.
pub const R_AARCH64_TLSLD_LDST128_DTPREL_LO12: u32 = 572;

/// Likewise; no check.
pub const R_AARCH64_TLSLD_LDST128_DTPREL_LO12_NC: u32 = 573;

/// Copy symbol at runtime.
pub const R_AARCH64_COPY: u32 = 1024;

/// Create GOT entry.
pub const R_AARCH64_GLOB_DAT: u32 = 1025;

/// Create PLT entry.
pub const R_AARCH64_JUMP_SLOT: u32 = 1026;

/// Adjust by program base.
pub const R_AARCH64_RELATIVE: u32 = 1027;

/// Module number, 64 bit.
pub const R_AARCH64_TLS_DTPMOD: u32 = 1028;

/// Module-relative offset, 64 bit.
pub const R_AARCH64_TLS_DTPREL: u32 = 1029;

/// TP-relative offset, 64 bit.
pub const R_AARCH64_TLS_TPREL: u32 = 1030;

/// TLS Descriptor.
pub const R_AARCH64_TLSDESC: u32 = 1031;

/// STT_GNU_IFUNC relocation.
pub const R_AARCH64_IRELATIVE: u32 = 1032;

/// Bitmask for `EF_AVR_ARCH_*`.
pub const EF_AVR_ARCH: u32 = 0x7F;

/// If set, it is assumed that the elf file uses local symbols as reference
/// for the relocations so that linker relaxation is possible.
pub const EF_AVR_LINKRELAX_PREPARED: u32 = 0x80;

pub const EF_AVR_ARCH_AVR1: u32 = 1;

pub const EF_AVR_ARCH_AVR2: u32 = 2;

pub const EF_AVR_ARCH_AVR25: u32 = 25;

pub const EF_AVR_ARCH_AVR3: u32 = 3;

pub const EF_AVR_ARCH_AVR31: u32 = 31;

pub const EF_AVR_ARCH_AVR35: u32 = 35;

pub const EF_AVR_ARCH_AVR4: u32 = 4;

pub const EF_AVR_ARCH_AVR5: u32 = 5;

pub const EF_AVR_ARCH_AVR51: u32 = 51;

pub const EF_AVR_ARCH_AVR6: u32 = 6;

pub const EF_AVR_ARCH_AVRTINY: u32 = 100;

pub const EF_AVR_ARCH_XMEGA1: u32 = 101;

pub const EF_AVR_ARCH_XMEGA2: u32 = 102;

pub const EF_AVR_ARCH_XMEGA3: u32 = 103;

pub const EF_AVR_ARCH_XMEGA4: u32 = 104;

pub const EF_AVR_ARCH_XMEGA5: u32 = 105;

pub const EF_AVR_ARCH_XMEGA6: u32 = 106;

pub const EF_AVR_ARCH_XMEGA7: u32 = 107;

pub const R_AVR_NONE: u32 = 0;

/// Direct 32 bit
pub const R_AVR_32: u32 = 1;

pub const R_AVR_7_PCREL: u32 = 2;

pub const R_AVR_13_PCREL: u32 = 3;

/// Direct 16 bit
pub const R_AVR_16: u32 = 4;

pub const R_AVR_16_PM: u32 = 5;

pub const R_AVR_LO8_LDI: u32 = 6;

pub const R_AVR_HI8_LDI: u32 = 7;

pub const R_AVR_HH8_LDI: u32 = 8;

pub const R_AVR_LO8_LDI_NEG: u32 = 9;

pub const R_AVR_HI8_LDI_NEG: u32 = 10;

pub const R_AVR_HH8_LDI_NEG: u32 = 11;

pub const R_AVR_LO8_LDI_PM: u32 = 12;

pub const R_AVR_HI8_LDI_PM: u32 = 13;

pub const R_AVR_HH8_LDI_PM: u32 = 14;

pub const R_AVR_LO8_LDI_PM_NEG: u32 = 15;

pub const R_AVR_HI8_LDI_PM_NEG: u32 = 16;

pub const R_AVR_HH8_LDI_PM_NEG: u32 = 17;

pub const R_AVR_CALL: u32 = 18;

pub const R_AVR_LDI: u32 = 19;

pub const R_AVR_6: u32 = 20;

pub const R_AVR_6_ADIW: u32 = 21;

pub const R_AVR_MS8_LDI: u32 = 22;

pub const R_AVR_MS8_LDI_NEG: u32 = 23;

pub const R_AVR_LO8_LDI_GS: u32 = 24;

pub const R_AVR_HI8_LDI_GS: u32 = 25;

pub const R_AVR_8: u32 = 26;

pub const R_AVR_8_LO8: u32 = 27;

pub const R_AVR_8_HI8: u32 = 28;

pub const R_AVR_8_HLO8: u32 = 29;

pub const R_AVR_DIFF8: u32 = 30;

pub const R_AVR_DIFF16: u32 = 31;

pub const R_AVR_DIFF32: u32 = 32;

pub const R_AVR_LDS_STS_16: u32 = 33;

pub const R_AVR_PORT6: u32 = 34;

pub const R_AVR_PORT5: u32 = 35;

pub const R_AVR_32_PCREL: u32 = 36;

/// Direct 32 bit
pub const R_MSP430_32: u32 = 1;

/// Direct 16 bit
pub const R_MSP430_16_BYTE: u32 = 5;

/// Direct 32 bit
pub const R_HEX_32: u32 = 6;

/// No reloc
pub const R_ARM_NONE: u32 = 0;

/// Deprecated PC relative 26 bit branch.
pub const R_ARM_PC24: u32 = 1;

/// Direct 32 bit
pub const R_ARM_ABS32: u32 = 2;

/// PC relative 32 bit
pub const R_ARM_REL32: u32 = 3;

pub const R_ARM_PC13: u32 = 4;

/// Direct 16 bit
pub const R_ARM_ABS16: u32 = 5;

/// Direct 12 bit
pub const R_ARM_ABS12: u32 = 6;

/// Direct & 0x7C (`LDR`, `STR`).
pub const R_ARM_THM_ABS5: u32 = 7;

/// Direct 8 bit
pub const R_ARM_ABS8: u32 = 8;

pub const R_ARM_SBREL32: u32 = 9;

/// PC relative 24 bit (Thumb32 `BL`).
pub const R_ARM_THM_PC22: u32 = 10;

/// PC relative & 0x3FC (Thumb16 `LDR`, `ADD`, `ADR`).
pub const R_ARM_THM_PC8: u32 = 11;

pub const R_ARM_AMP_VCALL9: u32 = 12;

/// Obsolete static relocation.
pub const R_ARM_SWI24: u32 = 13;

/// Dynamic relocation.
pub const R_ARM_TLS_DESC: u32 = 13;

/// Reserved.
pub const R_ARM_THM_SWI8: u32 = 14;

/// Reserved.
pub const R_ARM_XPC25: u32 = 15;

/// Reserved.
pub const R_ARM_THM_XPC22: u32 = 16;

/// ID of module containing symbol
pub const R_ARM_TLS_DTPMOD32: u32 = 17;

/// Offset in TLS block
pub const R_ARM_TLS_DTPOFF32: u32 = 18;

/// Offset in static TLS block
pub const R_ARM_TLS_TPOFF32: u32 = 19;

/// Copy symbol at runtime
pub const R_ARM_COPY: u32 = 20;

/// Create GOT entry
pub const R_ARM_GLOB_DAT: u32 = 21;

/// Create PLT entry
pub const R_ARM_JUMP_SLOT: u32 = 22;

/// Adjust by program base
pub const R_ARM_RELATIVE: u32 = 23;

/// 32 bit offset to GOT
pub const R_ARM_GOTOFF: u32 = 24;

/// 32 bit PC relative offset to GOT
pub const R_ARM_GOTPC: u32 = 25;

/// 32 bit GOT entry
pub const R_ARM_GOT32: u32 = 26;

/// Deprecated, 32 bit PLT address.
pub const R_ARM_PLT32: u32 = 27;

/// PC relative 24 bit (`BL`, `BLX`).
pub const R_ARM_CALL: u32 = 28;

/// PC relative 24 bit (`B`, `BL<cond>`).
pub const R_ARM_JUMP24: u32 = 29;

/// PC relative 24 bit (Thumb32 `B.W`).
pub const R_ARM_THM_JUMP24: u32 = 30;

/// Adjust by program base.
pub const R_ARM_BASE_ABS: u32 = 31;

/// Obsolete.
pub const R_ARM_ALU_PCREL_7_0: u32 = 32;

/// Obsolete.
pub const R_ARM_ALU_PCREL_15_8: u32 = 33;

/// Obsolete.
pub const R_ARM_ALU_PCREL_23_15: u32 = 34;

/// Deprecated, prog. base relative.
pub const R_ARM_LDR_SBREL_11_0: u32 = 35;

/// Deprecated, prog. base relative.
pub const R_ARM_ALU_SBREL_19_12: u32 = 36;

/// Deprecated, prog. base relative.
pub const R_ARM_ALU_SBREL_27_20: u32 = 37;

pub const R_ARM_TARGET1: u32 = 38;

/// Program base relative.
pub const R_ARM_SBREL31: u32 = 39;

pub const R_ARM_V4BX: u32 = 40;

pub const R_ARM_TARGET2: u32 = 41;

/// 32 bit PC relative.
pub const R_ARM_PREL31: u32 = 42;

/// Direct 16-bit (`MOVW`).
pub const R_ARM_MOVW_ABS_NC: u32 = 43;

/// Direct high 16-bit (`MOVT`).
pub const R_ARM_MOVT_ABS: u32 = 44;

/// PC relative 16-bit (`MOVW`).
pub const R_ARM_MOVW_PREL_NC: u32 = 45;

/// PC relative (MOVT).
pub const R_ARM_MOVT_PREL: u32 = 46;

/// Direct 16 bit (Thumb32 `MOVW`).
pub const R_ARM_THM_MOVW_ABS_NC: u32 = 47;

/// Direct high 16 bit (Thumb32 `MOVT`).
pub const R_ARM_THM_MOVT_ABS: u32 = 48;

/// PC relative 16 bit (Thumb32 `MOVW`).
pub const R_ARM_THM_MOVW_PREL_NC: u32 = 49;

/// PC relative high 16 bit (Thumb32 `MOVT`).
pub const R_ARM_THM_MOVT_PREL: u32 = 50;

/// PC relative 20 bit (Thumb32 `B<cond>.W`).
pub const R_ARM_THM_JUMP19: u32 = 51;
