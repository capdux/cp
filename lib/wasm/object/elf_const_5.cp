// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 format constants part 5 mirroring `object::elf`.

import { SHT_LOPROC, PT_LOPROC, PT_LOOS } from "./elf_const_1.cp";
import { DT_LOPROC } from "./elf_const_2.cp";

const FEATURE_OBJECT_ELF: bool = true;

/// PC relative X & 0x7E (Thumb16 `CBZ`, `CBNZ`).
pub const R_ARM_THM_JUMP6: u32 = 52;

/// PC relative 12 bit (Thumb32 `ADR.W`).
pub const R_ARM_THM_ALU_PREL_11_0: u32 = 53;

/// PC relative 12 bit (Thumb32 `LDR{D,SB,H,SH}`).
pub const R_ARM_THM_PC12: u32 = 54;

/// Direct 32-bit.
pub const R_ARM_ABS32_NOI: u32 = 55;

/// PC relative 32-bit.
pub const R_ARM_REL32_NOI: u32 = 56;

/// PC relative (`ADD`, `SUB`).
pub const R_ARM_ALU_PC_G0_NC: u32 = 57;

/// PC relative (`ADD`, `SUB`).
pub const R_ARM_ALU_PC_G0: u32 = 58;

/// PC relative (`ADD`, `SUB`).
pub const R_ARM_ALU_PC_G1_NC: u32 = 59;

/// PC relative (`ADD`, `SUB`).
pub const R_ARM_ALU_PC_G1: u32 = 60;

/// PC relative (`ADD`, `SUB`).
pub const R_ARM_ALU_PC_G2: u32 = 61;

/// PC relative (`LDR`,`STR`,`LDRB`,`STRB`).
pub const R_ARM_LDR_PC_G1: u32 = 62;

/// PC relative (`LDR`,`STR`,`LDRB`,`STRB`).
pub const R_ARM_LDR_PC_G2: u32 = 63;

/// PC relative (`STR{D,H}`, `LDR{D,SB,H,SH}`).
pub const R_ARM_LDRS_PC_G0: u32 = 64;

/// PC relative (`STR{D,H}`, `LDR{D,SB,H,SH}`).
pub const R_ARM_LDRS_PC_G1: u32 = 65;

/// PC relative (`STR{D,H}`, `LDR{D,SB,H,SH}`).
pub const R_ARM_LDRS_PC_G2: u32 = 66;

/// PC relative (`LDC`, `STC`).
pub const R_ARM_LDC_PC_G0: u32 = 67;

/// PC relative (`LDC`, `STC`).
pub const R_ARM_LDC_PC_G1: u32 = 68;

/// PC relative (`LDC`, `STC`).
pub const R_ARM_LDC_PC_G2: u32 = 69;

/// Program base relative (`ADD`,`SUB`).
pub const R_ARM_ALU_SB_G0_NC: u32 = 70;

/// Program base relative (`ADD`,`SUB`).
pub const R_ARM_ALU_SB_G0: u32 = 71;

/// Program base relative (`ADD`,`SUB`).
pub const R_ARM_ALU_SB_G1_NC: u32 = 72;

/// Program base relative (`ADD`,`SUB`).
pub const R_ARM_ALU_SB_G1: u32 = 73;

/// Program base relative (`ADD`,`SUB`).
pub const R_ARM_ALU_SB_G2: u32 = 74;

/// Program base relative (`LDR`, `STR`, `LDRB`, `STRB`).
pub const R_ARM_LDR_SB_G0: u32 = 75;

/// Program base relative (`LDR`, `STR`, `LDRB`, `STRB`).
pub const R_ARM_LDR_SB_G1: u32 = 76;

/// Program base relative (`LDR`, `STR`, `LDRB`, `STRB`).
pub const R_ARM_LDR_SB_G2: u32 = 77;

/// Program base relative (`LDR`, `STR`, `LDRB`, `STRB`).
pub const R_ARM_LDRS_SB_G0: u32 = 78;

/// Program base relative (`LDR`, `STR`, `LDRB`, `STRB`).
pub const R_ARM_LDRS_SB_G1: u32 = 79;

/// Program base relative (`LDR`, `STR`, `LDRB`, `STRB`).
pub const R_ARM_LDRS_SB_G2: u32 = 80;

/// Program base relative (`LDC`,`STC`).
pub const R_ARM_LDC_SB_G0: u32 = 81;

/// Program base relative (`LDC`,`STC`).
pub const R_ARM_LDC_SB_G1: u32 = 82;

/// Program base relative (`LDC`,`STC`).
pub const R_ARM_LDC_SB_G2: u32 = 83;

/// Program base relative 16 bit (`MOVW`).
pub const R_ARM_MOVW_BREL_NC: u32 = 84;

/// Program base relative high 16 bit (`MOVT`).
pub const R_ARM_MOVT_BREL: u32 = 85;

/// Program base relative 16 bit (`MOVW`).
pub const R_ARM_MOVW_BREL: u32 = 86;

/// Program base relative 16 bit (Thumb32 `MOVW`).
pub const R_ARM_THM_MOVW_BREL_NC: u32 = 87;

/// Program base relative high 16 bit (Thumb32 `MOVT`).
pub const R_ARM_THM_MOVT_BREL: u32 = 88;

/// Program base relative 16 bit (Thumb32 `MOVW`).
pub const R_ARM_THM_MOVW_BREL: u32 = 89;

pub const R_ARM_TLS_GOTDESC: u32 = 90;

pub const R_ARM_TLS_CALL: u32 = 91;

/// TLS relaxation.
pub const R_ARM_TLS_DESCSEQ: u32 = 92;

pub const R_ARM_THM_TLS_CALL: u32 = 93;

pub const R_ARM_PLT32_ABS: u32 = 94;

/// GOT entry.
pub const R_ARM_GOT_ABS: u32 = 95;

/// PC relative GOT entry.
pub const R_ARM_GOT_PREL: u32 = 96;

/// GOT entry relative to GOT origin (`LDR`).
pub const R_ARM_GOT_BREL12: u32 = 97;

/// 12 bit, GOT entry relative to GOT origin (`LDR`, `STR`).
pub const R_ARM_GOTOFF12: u32 = 98;

pub const R_ARM_GOTRELAX: u32 = 99;

pub const R_ARM_GNU_VTENTRY: u32 = 100;

pub const R_ARM_GNU_VTINHERIT: u32 = 101;

/// PC relative & 0xFFE (Thumb16 `B`).
pub const R_ARM_THM_PC11: u32 = 102;

/// PC relative & 0x1FE (Thumb16 `B`/`B<cond>`).
pub const R_ARM_THM_PC9: u32 = 103;

/// PC-rel 32 bit for global dynamic thread local data
pub const R_ARM_TLS_GD32: u32 = 104;

/// PC-rel 32 bit for local dynamic thread local data
pub const R_ARM_TLS_LDM32: u32 = 105;

/// 32 bit offset relative to TLS block
pub const R_ARM_TLS_LDO32: u32 = 106;

/// PC-rel 32 bit for GOT entry of static TLS block offset
pub const R_ARM_TLS_IE32: u32 = 107;

/// 32 bit offset relative to static TLS block
pub const R_ARM_TLS_LE32: u32 = 108;

/// 12 bit relative to TLS block (`LDR`, `STR`).
pub const R_ARM_TLS_LDO12: u32 = 109;

/// 12 bit relative to static TLS block (`LDR`, `STR`).
pub const R_ARM_TLS_LE12: u32 = 110;

/// 12 bit GOT entry relative to GOT origin (`LDR`).
pub const R_ARM_TLS_IE12GP: u32 = 111;

/// Obsolete.
pub const R_ARM_ME_TOO: u32 = 128;

pub const R_ARM_THM_TLS_DESCSEQ: u32 = 129;

pub const R_ARM_THM_TLS_DESCSEQ16: u32 = 129;

pub const R_ARM_THM_TLS_DESCSEQ32: u32 = 130;

/// GOT entry relative to GOT origin, 12 bit (Thumb32 `LDR`).
pub const R_ARM_THM_GOT_BREL12: u32 = 131;

pub const R_ARM_IRELATIVE: u32 = 160;

pub const R_ARM_RXPC25: u32 = 249;

pub const R_ARM_RSBREL32: u32 = 250;

pub const R_ARM_THM_RPC22: u32 = 251;

pub const R_ARM_RREL32: u32 = 252;

pub const R_ARM_RABS22: u32 = 253;

pub const R_ARM_RPC24: u32 = 254;

pub const R_ARM_RBASE: u32 = 255;

/// no reloc
pub const R_CKCORE_NONE: u32 = 0;

/// direct 32 bit (S + A)
pub const R_CKCORE_ADDR32: u32 = 1;

/// disp ((S + A - P) >> 2) & 0xff
pub const R_CKCORE_PCRELIMM8BY4: u32 = 2;

/// disp ((S + A - P) >> 1) & 0x7ff
pub const R_CKCORE_PCRELIMM11BY2: u32 = 3;

/// 32-bit rel (S + A - P)
pub const R_CKCORE_PCREL32: u32 = 5;

/// disp ((S + A - P) >>1) & 0x7ff
pub const R_CKCORE_PCRELJSR_IMM11BY2: u32 = 6;

/// 32 bit adjust program base(B + A)
pub const R_CKCORE_RELATIVE: u32 = 9;

/// 32 bit adjust by program base
pub const R_CKCORE_COPY: u32 = 10;

/// off between got and sym (S)
pub const R_CKCORE_GLOB_DAT: u32 = 11;

/// PLT entry (S)
pub const R_CKCORE_JUMP_SLOT: u32 = 12;

/// offset to GOT (S + A - GOT)
pub const R_CKCORE_GOTOFF: u32 = 13;

/// PC offset to GOT (GOT + A - P)
pub const R_CKCORE_GOTPC: u32 = 14;

/// 32 bit GOT entry (G)
pub const R_CKCORE_GOT32: u32 = 15;

/// 32 bit PLT entry (G)
pub const R_CKCORE_PLT32: u32 = 16;

/// GOT entry in GLOB_DAT (GOT + G)
pub const R_CKCORE_ADDRGOT: u32 = 17;

/// PLT entry in GLOB_DAT (GOT + G)
pub const R_CKCORE_ADDRPLT: u32 = 18;

/// ((S + A - P) >> 1) & 0x3ff_ffff
pub const R_CKCORE_PCREL_IMM26BY2: u32 = 19;

/// disp ((S + A - P) >> 1) & 0xffff
pub const R_CKCORE_PCREL_IMM16BY2: u32 = 20;

/// disp ((S + A - P) >> 2) & 0xffff
pub const R_CKCORE_PCREL_IMM16BY4: u32 = 21;

/// disp ((S + A - P) >> 1) & 0x3ff
pub const R_CKCORE_PCREL_IMM10BY2: u32 = 22;

/// disp ((S + A - P) >> 2) & 0x3ff
pub const R_CKCORE_PCREL_IMM10BY4: u32 = 23;

/// high & low 16 bit ADDR, ((S + A) >> 16) & 0xffff
pub const R_CKCORE_ADDR_HI16: u32 = 24;

/// (S + A) & 0xffff
pub const R_CKCORE_ADDR_LO16: u32 = 25;

/// high & low 16 bit GOTPC, ((GOT + A - P) >> 16) & 0xffff
pub const R_CKCORE_GOTPC_HI16: u32 = 26;

/// (GOT + A - P) & 0xffff
pub const R_CKCORE_GOTPC_LO16: u32 = 27;

/// high & low 16 bit GOTOFF, ((S + A - GOT) >> 16) & 0xffff
pub const R_CKCORE_GOTOFF_HI16: u32 = 28;

/// (S + A - GOT) & 0xffff
pub const R_CKCORE_GOTOFF_LO16: u32 = 29;

/// 12 bit disp GOT entry (G)
pub const R_CKCORE_GOT12: u32 = 30;

/// high & low 16 bit GOT, (G >> 16) & 0xffff
pub const R_CKCORE_GOT_HI16: u32 = 31;

/// (G & 0xffff)
pub const R_CKCORE_GOT_LO16: u32 = 32;

/// 12 bit disp PLT entry (G)
pub const R_CKCORE_PLT12: u32 = 33;

/// high & low 16 bit PLT, (G >> 16) & 0xffff
pub const R_CKCORE_PLT_HI16: u32 = 34;

/// G & 0xffff
pub const R_CKCORE_PLT_LO16: u32 = 35;

/// high & low 16 bit ADDRGOT, (GOT + G * 4) & 0xffff
pub const R_CKCORE_ADDRGOT_HI16: u32 = 36;

/// (GOT + G * 4) & 0xffff
pub const R_CKCORE_ADDRGOT_LO16: u32 = 37;

/// high & low 16 bit ADDRPLT, ((GOT + G * 4) >> 16) & 0xFFFF
pub const R_CKCORE_ADDRPLT_HI16: u32 = 38;

/// (GOT+G*4) & 0xffff
pub const R_CKCORE_ADDRPLT_LO16: u32 = 39;

/// disp ((S+A-P) >>1) & x3ff_ffff
pub const R_CKCORE_PCREL_JSR_IMM26BY2: u32 = 40;

/// (S+A-BTEXT) & 0xffff
pub const R_CKCORE_TOFFSET_LO16: u32 = 41;

/// (S+A-BTEXT) & 0xffff
pub const R_CKCORE_DOFFSET_LO16: u32 = 42;

/// disp ((S+A-P) >>1) & 0x3ffff
pub const R_CKCORE_PCREL_IMM18BY2: u32 = 43;

/// disp (S+A-BDATA) & 0x3ffff
pub const R_CKCORE_DOFFSET_IMM18: u32 = 44;

/// disp ((S+A-BDATA)>>1) & 0x3ffff
pub const R_CKCORE_DOFFSET_IMM18BY2: u32 = 45;

/// disp ((S+A-BDATA)>>2) & 0x3ffff
pub const R_CKCORE_DOFFSET_IMM18BY4: u32 = 46;

/// disp (G >> 2)
pub const R_CKCORE_GOT_IMM18BY4: u32 = 48;

/// disp (G >> 2)
pub const R_CKCORE_PLT_IMM18BY4: u32 = 49;

/// disp ((S+A-P) >>2) & 0x7f
pub const R_CKCORE_PCREL_IMM7BY4: u32 = 50;

/// 32 bit offset to TLS block
pub const R_CKCORE_TLS_LE32: u32 = 51;

pub const R_CKCORE_TLS_IE32: u32 = 52;

pub const R_CKCORE_TLS_GD32: u32 = 53;

pub const R_CKCORE_TLS_LDM32: u32 = 54;

pub const R_CKCORE_TLS_LDO32: u32 = 55;

pub const R_CKCORE_TLS_DTPMOD32: u32 = 56;

pub const R_CKCORE_TLS_DTPOFF32: u32 = 57;

pub const R_CKCORE_TLS_TPOFF32: u32 = 58;

pub const EF_CSKY_ABIMASK: u32 = 0xF000_0000;

pub const EF_CSKY_OTHER: u32 = 0x0FFF_0000;

pub const EF_CSKY_PROCESSOR: u32 = 0x0000_FFFF;

pub const EF_CSKY_ABIV1: u32 = 0x1000_0000;

pub const EF_CSKY_ABIV2: u32 = 0x2000_0000;

/// C-SKY attributes section.
pub const SHT_CSKY_ATTRIBUTES: u32 = SHT_LOPROC + 1;

/// os-specific flags
pub const EF_IA_64_MASKOS: u32 = 0x0000_000f;

/// 64-bit ABI
pub const EF_IA_64_ABI64: u32 = 0x0000_0010;

/// arch. version mask
pub const EF_IA_64_ARCH: u32 = 0xff00_0000;

/// arch extension bits
pub const PT_IA_64_ARCHEXT: u32 = PT_LOPROC + 0;

/// ia64 unwind bits
pub const PT_IA_64_UNWIND: u32 = PT_LOPROC + 1;

pub const PT_IA_64_HP_OPT_ANOT: u32 = PT_LOOS + 0x12;

pub const PT_IA_64_HP_HSL_ANOT: u32 = PT_LOOS + 0x13;

pub const PT_IA_64_HP_STACK: u32 = PT_LOOS + 0x14;

/// spec insns w/o recovery
pub const PF_IA_64_NORECOV: u32 = 0x8000_0000;

/// extension bits
pub const SHT_IA_64_EXT: u32 = SHT_LOPROC + 0;

/// unwind bits
pub const SHT_IA_64_UNWIND: u32 = SHT_LOPROC + 1;

/// section near gp
pub const SHF_IA_64_SHORT: u32 = 0x1000_0000;

/// spec insns w/o recovery
pub const SHF_IA_64_NORECOV: u32 = 0x2000_0000;

pub const DT_IA_64_PLT_RESERVE: u32 = DT_LOPROC + 0;

/// none
pub const R_IA64_NONE: u32 = 0x00;

/// symbol + addend, add imm14
pub const R_IA64_IMM14: u32 = 0x21;

/// symbol + addend, add imm22
pub const R_IA64_IMM22: u32 = 0x22;

/// symbol + addend, mov imm64
pub const R_IA64_IMM64: u32 = 0x23;

/// symbol + addend, data4 MSB
pub const R_IA64_DIR32MSB: u32 = 0x24;

/// symbol + addend, data4 LSB
pub const R_IA64_DIR32LSB: u32 = 0x25;

/// symbol + addend, data8 MSB
pub const R_IA64_DIR64MSB: u32 = 0x26;

/// symbol + addend, data8 LSB
pub const R_IA64_DIR64LSB: u32 = 0x27;

/// @gprel(sym + add), add imm22
pub const R_IA64_GPREL22: u32 = 0x2a;

/// @gprel(sym + add), mov imm64
pub const R_IA64_GPREL64I: u32 = 0x2b;

/// @gprel(sym + add), data4 MSB
pub const R_IA64_GPREL32MSB: u32 = 0x2c;

/// @gprel(sym + add), data4 LSB
pub const R_IA64_GPREL32LSB: u32 = 0x2d;

/// @gprel(sym + add), data8 MSB
pub const R_IA64_GPREL64MSB: u32 = 0x2e;

/// @gprel(sym + add), data8 LSB
pub const R_IA64_GPREL64LSB: u32 = 0x2f;

/// @ltoff(sym + add), add imm22
pub const R_IA64_LTOFF22: u32 = 0x32;

/// @ltoff(sym + add), mov imm64
pub const R_IA64_LTOFF64I: u32 = 0x33;

/// @pltoff(sym + add), add imm22
pub const R_IA64_PLTOFF22: u32 = 0x3a;

/// @pltoff(sym + add), mov imm64
pub const R_IA64_PLTOFF64I: u32 = 0x3b;

/// @pltoff(sym + add), data8 MSB
pub const R_IA64_PLTOFF64MSB: u32 = 0x3e;

/// @pltoff(sym + add), data8 LSB
pub const R_IA64_PLTOFF64LSB: u32 = 0x3f;

/// @fptr(sym + add), mov imm64
pub const R_IA64_FPTR64I: u32 = 0x43;

/// @fptr(sym + add), data4 MSB
pub const R_IA64_FPTR32MSB: u32 = 0x44;

/// @fptr(sym + add), data4 LSB
pub const R_IA64_FPTR32LSB: u32 = 0x45;

/// @fptr(sym + add), data8 MSB
pub const R_IA64_FPTR64MSB: u32 = 0x46;

/// @fptr(sym + add), data8 LSB
pub const R_IA64_FPTR64LSB: u32 = 0x47;

/// @pcrel(sym + add), brl
pub const R_IA64_PCREL60B: u32 = 0x48;

/// @pcrel(sym + add), ptb, call
pub const R_IA64_PCREL21B: u32 = 0x49;

/// @pcrel(sym + add), chk.s
pub const R_IA64_PCREL21M: u32 = 0x4a;

/// @pcrel(sym + add), fchkf
pub const R_IA64_PCREL21F: u32 = 0x4b;

/// @pcrel(sym + add), data4 MSB
pub const R_IA64_PCREL32MSB: u32 = 0x4c;

/// @pcrel(sym + add), data4 LSB
pub const R_IA64_PCREL32LSB: u32 = 0x4d;

/// @pcrel(sym + add), data8 MSB
pub const R_IA64_PCREL64MSB: u32 = 0x4e;

/// @pcrel(sym + add), data8 LSB
pub const R_IA64_PCREL64LSB: u32 = 0x4f;

/// @ltoff(@fptr(s+a)), imm22
pub const R_IA64_LTOFF_FPTR22: u32 = 0x52;

/// @ltoff(@fptr(s+a)), imm64
pub const R_IA64_LTOFF_FPTR64I: u32 = 0x53;

/// @ltoff(@fptr(s+a)), data4 MSB
pub const R_IA64_LTOFF_FPTR32MSB: u32 = 0x54;

/// @ltoff(@fptr(s+a)), data4 LSB
pub const R_IA64_LTOFF_FPTR32LSB: u32 = 0x55;

/// @ltoff(@fptr(s+a)), data8 MSB
pub const R_IA64_LTOFF_FPTR64MSB: u32 = 0x56;

/// @ltoff(@fptr(s+a)), data8 LSB
pub const R_IA64_LTOFF_FPTR64LSB: u32 = 0x57;

/// @segrel(sym + add), data4 MSB
pub const R_IA64_SEGREL32MSB: u32 = 0x5c;

/// @segrel(sym + add), data4 LSB
pub const R_IA64_SEGREL32LSB: u32 = 0x5d;

/// @segrel(sym + add), data8 MSB
pub const R_IA64_SEGREL64MSB: u32 = 0x5e;

/// @segrel(sym + add), data8 LSB
pub const R_IA64_SEGREL64LSB: u32 = 0x5f;

/// @secrel(sym + add), data4 MSB
pub const R_IA64_SECREL32MSB: u32 = 0x64;

/// @secrel(sym + add), data4 LSB
pub const R_IA64_SECREL32LSB: u32 = 0x65;

/// @secrel(sym + add), data8 MSB
pub const R_IA64_SECREL64MSB: u32 = 0x66;

/// @secrel(sym + add), data8 LSB
pub const R_IA64_SECREL64LSB: u32 = 0x67;

/// data 4 + REL
pub const R_IA64_REL32MSB: u32 = 0x6c;

/// data 4 + REL
pub const R_IA64_REL32LSB: u32 = 0x6d;

/// data 8 + REL
pub const R_IA64_REL64MSB: u32 = 0x6e;

/// data 8 + REL
pub const R_IA64_REL64LSB: u32 = 0x6f;

/// symbol + addend, data4 MSB
pub const R_IA64_LTV32MSB: u32 = 0x74;

/// symbol + addend, data4 LSB
pub const R_IA64_LTV32LSB: u32 = 0x75;

/// symbol + addend, data8 MSB
pub const R_IA64_LTV64MSB: u32 = 0x76;

/// symbol + addend, data8 LSB
pub const R_IA64_LTV64LSB: u32 = 0x77;

/// @pcrel(sym + add), 21bit inst
pub const R_IA64_PCREL21BI: u32 = 0x79;

/// @pcrel(sym + add), 22bit inst
pub const R_IA64_PCREL22: u32 = 0x7a;

/// @pcrel(sym + add), 64bit inst
pub const R_IA64_PCREL64I: u32 = 0x7b;

/// dynamic reloc, imported PLT, MSB
pub const R_IA64_IPLTMSB: u32 = 0x80;

/// dynamic reloc, imported PLT, LSB
pub const R_IA64_IPLTLSB: u32 = 0x81;

/// copy relocation
pub const R_IA64_COPY: u32 = 0x84;

/// Addend and symbol difference
pub const R_IA64_SUB: u32 = 0x85;

/// LTOFF22, relaxable.
pub const R_IA64_LTOFF22X: u32 = 0x86;

/// Use of LTOFF22X.
pub const R_IA64_LDXMOV: u32 = 0x87;

/// @tprel(sym + add), imm14
pub const R_IA64_TPREL14: u32 = 0x91;

/// @tprel(sym + add), imm22
pub const R_IA64_TPREL22: u32 = 0x92;

/// @tprel(sym + add), imm64
pub const R_IA64_TPREL64I: u32 = 0x93;

/// @tprel(sym + add), data8 MSB
pub const R_IA64_TPREL64MSB: u32 = 0x96;

/// @tprel(sym + add), data8 LSB
pub const R_IA64_TPREL64LSB: u32 = 0x97;

/// @ltoff(@tprel(s+a)), imm2
pub const R_IA64_LTOFF_TPREL22: u32 = 0x9a;

/// @dtpmod(sym + add), data8 MSB
pub const R_IA64_DTPMOD64MSB: u32 = 0xa6;

/// @dtpmod(sym + add), data8 LSB
pub const R_IA64_DTPMOD64LSB: u32 = 0xa7;

/// @ltoff(@dtpmod(sym + add)), imm22
pub const R_IA64_LTOFF_DTPMOD22: u32 = 0xaa;

/// @dtprel(sym + add), imm14
pub const R_IA64_DTPREL14: u32 = 0xb1;

/// @dtprel(sym + add), imm22
pub const R_IA64_DTPREL22: u32 = 0xb2;

/// @dtprel(sym + add), imm64
pub const R_IA64_DTPREL64I: u32 = 0xb3;

/// @dtprel(sym + add), data4 MSB
pub const R_IA64_DTPREL32MSB: u32 = 0xb4;

/// @dtprel(sym + add), data4 LSB
pub const R_IA64_DTPREL32LSB: u32 = 0xb5;

/// @dtprel(sym + add), data8 MSB
pub const R_IA64_DTPREL64MSB: u32 = 0xb6;

/// @dtprel(sym + add), data8 LSB
pub const R_IA64_DTPREL64LSB: u32 = 0xb7;

/// @ltoff(@dtprel(s+a)), imm22
pub const R_IA64_LTOFF_DTPREL22: u32 = 0xba;

pub const EF_SH_MACH_MASK: u32 = 0x1f;

pub const EF_SH_UNKNOWN: u32 = 0x0;

pub const EF_SH1: u32 = 0x1;

pub const EF_SH2: u32 = 0x2;

pub const EF_SH3: u32 = 0x3;

pub const EF_SH_DSP: u32 = 0x4;

pub const EF_SH3_DSP: u32 = 0x5;

pub const EF_SH4AL_DSP: u32 = 0x6;

pub const EF_SH3E: u32 = 0x8;

pub const EF_SH4: u32 = 0x9;

pub const EF_SH2E: u32 = 0xb;

pub const EF_SH4A: u32 = 0xc;

pub const EF_SH2A: u32 = 0xd;

pub const EF_SH4_NOFPU: u32 = 0x10;

pub const EF_SH4A_NOFPU: u32 = 0x11;

pub const EF_SH4_NOMMU_NOFPU: u32 = 0x12;

pub const EF_SH2A_NOFPU: u32 = 0x13;

pub const EF_SH3_NOMMU: u32 = 0x14;

pub const EF_SH2A_SH4_NOFPU: u32 = 0x15;

pub const EF_SH2A_SH3_NOFPU: u32 = 0x16;

pub const EF_SH2A_SH4: u32 = 0x17;

pub const EF_SH2A_SH3E: u32 = 0x18;

pub const R_SH_NONE: u32 = 0;

pub const R_SH_DIR32: u32 = 1;

pub const R_SH_REL32: u32 = 2;

pub const R_SH_DIR8WPN: u32 = 3;

pub const R_SH_IND12W: u32 = 4;

pub const R_SH_DIR8WPL: u32 = 5;

pub const R_SH_DIR8WPZ: u32 = 6;

pub const R_SH_DIR8BP: u32 = 7;

pub const R_SH_DIR8W: u32 = 8;

pub const R_SH_DIR8L: u32 = 9;

pub const R_SH_SWITCH16: u32 = 25;

pub const R_SH_SWITCH32: u32 = 26;

pub const R_SH_USES: u32 = 27;

pub const R_SH_COUNT: u32 = 28;

pub const R_SH_ALIGN: u32 = 29;

pub const R_SH_CODE: u32 = 30;

pub const R_SH_DATA: u32 = 31;

pub const R_SH_LABEL: u32 = 32;

pub const R_SH_SWITCH8: u32 = 33;

pub const R_SH_GNU_VTINHERIT: u32 = 34;

pub const R_SH_GNU_VTENTRY: u32 = 35;

pub const R_SH_TLS_GD_32: u32 = 144;

pub const R_SH_TLS_LD_32: u32 = 145;

pub const R_SH_TLS_LDO_32: u32 = 146;

pub const R_SH_TLS_IE_32: u32 = 147;

pub const R_SH_TLS_LE_32: u32 = 148;

pub const R_SH_TLS_DTPMOD32: u32 = 149;

pub const R_SH_TLS_DTPOFF32: u32 = 150;

pub const R_SH_TLS_TPOFF32: u32 = 151;

pub const R_SH_GOT32: u32 = 160;

pub const R_SH_PLT32: u32 = 161;

pub const R_SH_COPY: u32 = 162;

pub const R_SH_GLOB_DAT: u32 = 163;

pub const R_SH_JMP_SLOT: u32 = 164;

pub const R_SH_RELATIVE: u32 = 165;

pub const R_SH_GOTOFF: u32 = 166;

pub const R_SH_GOTPC: u32 = 167;

/// High GPRs kernel facility needed.
pub const EF_S390_HIGH_GPRS: u32 = 0x0000_0001;

/// No reloc.
pub const R_390_NONE: u32 = 0;

/// Direct 8 bit.
pub const R_390_8: u32 = 1;

/// Direct 12 bit.
pub const R_390_12: u32 = 2;

/// Direct 16 bit.
pub const R_390_16: u32 = 3;

/// Direct 32 bit.
pub const R_390_32: u32 = 4;

/// PC relative 32 bit.
pub const R_390_PC32: u32 = 5;

/// 12 bit GOT offset.
pub const R_390_GOT12: u32 = 6;

/// 32 bit GOT offset.
pub const R_390_GOT32: u32 = 7;

/// 32 bit PC relative PLT address.
pub const R_390_PLT32: u32 = 8;

/// Copy symbol at runtime.
pub const R_390_COPY: u32 = 9;

/// Create GOT entry.
pub const R_390_GLOB_DAT: u32 = 10;

/// Create PLT entry.
pub const R_390_JMP_SLOT: u32 = 11;

/// Adjust by program base.
pub const R_390_RELATIVE: u32 = 12;

/// 32 bit offset to GOT.
pub const R_390_GOTOFF32: u32 = 13;

/// 32 bit PC relative offset to GOT.
pub const R_390_GOTPC: u32 = 14;

/// 16 bit GOT offset.
pub const R_390_GOT16: u32 = 15;

/// PC relative 16 bit.
pub const R_390_PC16: u32 = 16;

/// PC relative 16 bit shifted by 1.
pub const R_390_PC16DBL: u32 = 17;

/// 16 bit PC rel. PLT shifted by 1.
pub const R_390_PLT16DBL: u32 = 18;

/// PC relative 32 bit shifted by 1.
pub const R_390_PC32DBL: u32 = 19;

/// 32 bit PC rel. PLT shifted by 1.
pub const R_390_PLT32DBL: u32 = 20;

/// 32 bit PC rel. GOT shifted by 1.
pub const R_390_GOTPCDBL: u32 = 21;

/// Direct 64 bit.
pub const R_390_64: u32 = 22;

/// PC relative 64 bit.
pub const R_390_PC64: u32 = 23;

/// 64 bit GOT offset.
pub const R_390_GOT64: u32 = 24;

/// 64 bit PC relative PLT address.
pub const R_390_PLT64: u32 = 25;

/// 32 bit PC rel. to GOT entry >> 1.
pub const R_390_GOTENT: u32 = 26;

/// 16 bit offset to GOT.
pub const R_390_GOTOFF16: u32 = 27;

/// 64 bit offset to GOT.
pub const R_390_GOTOFF64: u32 = 28;

/// 12 bit offset to jump slot.
pub const R_390_GOTPLT12: u32 = 29;

/// 16 bit offset to jump slot.
pub const R_390_GOTPLT16: u32 = 30;

/// 32 bit offset to jump slot.
pub const R_390_GOTPLT32: u32 = 31;

/// 64 bit offset to jump slot.
pub const R_390_GOTPLT64: u32 = 32;

/// 32 bit rel. offset to jump slot.
pub const R_390_GOTPLTENT: u32 = 33;

/// 16 bit offset from GOT to PLT.
pub const R_390_PLTOFF16: u32 = 34;

/// 32 bit offset from GOT to PLT.
pub const R_390_PLTOFF32: u32 = 35;

/// 16 bit offset from GOT to PLT.
pub const R_390_PLTOFF64: u32 = 36;

/// Tag for load insn in TLS code.
pub const R_390_TLS_LOAD: u32 = 37;

/// Tag for function call in general dynamic TLS code.
pub const R_390_TLS_GDCALL: u32 = 38;

/// Tag for function call in local dynamic TLS code.
pub const R_390_TLS_LDCALL: u32 = 39;

/// Direct 32 bit for general dynamic thread local data.
pub const R_390_TLS_GD32: u32 = 40;

/// Direct 64 bit for general dynamic thread local data.
pub const R_390_TLS_GD64: u32 = 41;

/// 12 bit GOT offset for static TLS block offset.
pub const R_390_TLS_GOTIE12: u32 = 42;

/// 32 bit GOT offset for static TLS block offset.
pub const R_390_TLS_GOTIE32: u32 = 43;

/// 64 bit GOT offset for static TLS block offset.
pub const R_390_TLS_GOTIE64: u32 = 44;

/// Direct 32 bit for local dynamic thread local data in LE code.
pub const R_390_TLS_LDM32: u32 = 45;

/// Direct 64 bit for local dynamic thread local data in LE code.
pub const R_390_TLS_LDM64: u32 = 46;

/// 32 bit address of GOT entry for negated static TLS block offset.
pub const R_390_TLS_IE32: u32 = 47;

/// 64 bit address of GOT entry for negated static TLS block offset.
pub const R_390_TLS_IE64: u32 = 48;

/// 32 bit rel. offset to GOT entry for negated static TLS block offset.
pub const R_390_TLS_IEENT: u32 = 49;

/// 32 bit negated offset relative to static TLS block.
pub const R_390_TLS_LE32: u32 = 50;

/// 64 bit negated offset relative to static TLS block.
pub const R_390_TLS_LE64: u32 = 51;

/// 32 bit offset relative to TLS block.
pub const R_390_TLS_LDO32: u32 = 52;

/// 64 bit offset relative to TLS block.
pub const R_390_TLS_LDO64: u32 = 53;

/// ID of module containing symbol.
pub const R_390_TLS_DTPMOD: u32 = 54;

/// Offset in TLS block.
pub const R_390_TLS_DTPOFF: u32 = 55;

/// Negated offset in static TLS block.
pub const R_390_TLS_TPOFF: u32 = 56;

/// Direct 20 bit.
pub const R_390_20: u32 = 57;

/// 20 bit GOT offset.
pub const R_390_GOT20: u32 = 58;

/// 20 bit offset to jump slot.
pub const R_390_GOTPLT20: u32 = 59;

/// 20 bit GOT offset for static TLS block offset.
pub const R_390_TLS_GOTIE20: u32 = 60;

/// STT_GNU_IFUNC relocation.
pub const R_390_IRELATIVE: u32 = 61;

pub const R_CRIS_NONE: u32 = 0;

pub const R_CRIS_8: u32 = 1;

pub const R_CRIS_16: u32 = 2;

pub const R_CRIS_32: u32 = 3;

pub const R_CRIS_8_PCREL: u32 = 4;

pub const R_CRIS_16_PCREL: u32 = 5;

pub const R_CRIS_32_PCREL: u32 = 6;

pub const R_CRIS_GNU_VTINHERIT: u32 = 7;

pub const R_CRIS_GNU_VTENTRY: u32 = 8;

pub const R_CRIS_COPY: u32 = 9;

pub const R_CRIS_GLOB_DAT: u32 = 10;

pub const R_CRIS_JUMP_SLOT: u32 = 11;

pub const R_CRIS_RELATIVE: u32 = 12;

pub const R_CRIS_16_GOT: u32 = 13;

pub const R_CRIS_32_GOT: u32 = 14;

pub const R_CRIS_16_GOTPLT: u32 = 15;

pub const R_CRIS_32_GOTPLT: u32 = 16;

pub const R_CRIS_32_GOTREL: u32 = 17;

pub const R_CRIS_32_PLT_GOTREL: u32 = 18;

pub const R_CRIS_32_PLT_PCREL: u32 = 19;

/// No reloc
pub const R_X86_64_NONE: u32 = 0;

/// Direct 64 bit
pub const R_X86_64_64: u32 = 1;

/// PC relative 32 bit signed
pub const R_X86_64_PC32: u32 = 2;

/// 32 bit GOT entry
pub const R_X86_64_GOT32: u32 = 3;

/// 32 bit PLT address
pub const R_X86_64_PLT32: u32 = 4;

/// Copy symbol at runtime
pub const R_X86_64_COPY: u32 = 5;

/// Create GOT entry
pub const R_X86_64_GLOB_DAT: u32 = 6;

/// Create PLT entry
pub const R_X86_64_JUMP_SLOT: u32 = 7;

/// Adjust by program base
pub const R_X86_64_RELATIVE: u32 = 8;

/// 32 bit signed PC relative offset to GOT
pub const R_X86_64_GOTPCREL: u32 = 9;

/// Direct 32 bit zero extended
pub const R_X86_64_32: u32 = 10;

/// Direct 32 bit sign extended
pub const R_X86_64_32S: u32 = 11;

/// Direct 16 bit zero extended
pub const R_X86_64_16: u32 = 12;

/// 16 bit sign extended pc relative
pub const R_X86_64_PC16: u32 = 13;

/// Direct 8 bit sign extended
pub const R_X86_64_8: u32 = 14;

/// 8 bit sign extended pc relative
pub const R_X86_64_PC8: u32 = 15;

/// ID of module containing symbol
pub const R_X86_64_DTPMOD64: u32 = 16;

/// Offset in module's TLS block
pub const R_X86_64_DTPOFF64: u32 = 17;

/// Offset in initial TLS block
pub const R_X86_64_TPOFF64: u32 = 18;

/// 32 bit signed PC relative offset to two GOT entries for GD symbol
pub const R_X86_64_TLSGD: u32 = 19;

/// 32 bit signed PC relative offset to two GOT entries for LD symbol
pub const R_X86_64_TLSLD: u32 = 20;

/// Offset in TLS block
pub const R_X86_64_DTPOFF32: u32 = 21;

/// 32 bit signed PC relative offset to GOT entry for IE symbol
pub const R_X86_64_GOTTPOFF: u32 = 22;

/// Offset in initial TLS block
pub const R_X86_64_TPOFF32: u32 = 23;

/// PC relative 64 bit
pub const R_X86_64_PC64: u32 = 24;

/// 64 bit offset to GOT
pub const R_X86_64_GOTOFF64: u32 = 25;

/// 32 bit signed pc relative offset to GOT
pub const R_X86_64_GOTPC32: u32 = 26;

/// 64-bit GOT entry offset
pub const R_X86_64_GOT64: u32 = 27;

/// 64-bit PC relative offset to GOT entry
pub const R_X86_64_GOTPCREL64: u32 = 28;

/// 64-bit PC relative offset to GOT
pub const R_X86_64_GOTPC64: u32 = 29;

/// like GOT64, says PLT entry needed
pub const R_X86_64_GOTPLT64: u32 = 30;

/// 64-bit GOT relative offset to PLT entry
pub const R_X86_64_PLTOFF64: u32 = 31;

/// Size of symbol plus 32-bit addend
pub const R_X86_64_SIZE32: u32 = 32;

/// Size of symbol plus 64-bit addend
pub const R_X86_64_SIZE64: u32 = 33;

/// GOT offset for TLS descriptor.
pub const R_X86_64_GOTPC32_TLSDESC: u32 = 34;

/// Marker for call through TLS descriptor.
pub const R_X86_64_TLSDESC_CALL: u32 = 35;

/// TLS descriptor.
pub const R_X86_64_TLSDESC: u32 = 36;

/// Adjust indirectly by program base
pub const R_X86_64_IRELATIVE: u32 = 37;

/// 64-bit adjust by program base
pub const R_X86_64_RELATIVE64: u32 = 38;

/// Load from 32 bit signed pc relative offset to GOT entry without REX prefix, relaxable.
pub const R_X86_64_GOTPCRELX: u32 = 41;

/// Load from 32 bit signed pc relative offset to GOT entry with REX prefix, relaxable.
pub const R_X86_64_REX_GOTPCRELX: u32 = 42;

/// Unwind information.
pub const SHT_X86_64_UNWIND: u32 = 0x7000_0001;

/// No reloc.
pub const R_MN10300_NONE: u32 = 0;

/// Direct 32 bit.
pub const R_MN10300_32: u32 = 1;

/// Direct 16 bit.
pub const R_MN10300_16: u32 = 2;

/// Direct 8 bit.
pub const R_MN10300_8: u32 = 3;

/// PC-relative 32-bit.
pub const R_MN10300_PCREL32: u32 = 4;

/// PC-relative 16-bit signed.
pub const R_MN10300_PCREL16: u32 = 5;

/// PC-relative 8-bit signed.
pub const R_MN10300_PCREL8: u32 = 6;

/// Ancient C++ vtable garbage...
pub const R_MN10300_GNU_VTINHERIT: u32 = 7;

/// ... collection annotation.
pub const R_MN10300_GNU_VTENTRY: u32 = 8;

/// Direct 24 bit.
pub const R_MN10300_24: u32 = 9;

/// 32-bit PCrel offset to GOT.
pub const R_MN10300_GOTPC32: u32 = 10;

/// 16-bit PCrel offset to GOT.
pub const R_MN10300_GOTPC16: u32 = 11;

/// 32-bit offset from GOT.
pub const R_MN10300_GOTOFF32: u32 = 12;

/// 24-bit offset from GOT.
pub const R_MN10300_GOTOFF24: u32 = 13;

/// 16-bit offset from GOT.
pub const R_MN10300_GOTOFF16: u32 = 14;

/// 32-bit PCrel to PLT entry.
pub const R_MN10300_PLT32: u32 = 15;

/// 16-bit PCrel to PLT entry.
pub const R_MN10300_PLT16: u32 = 16;

/// 32-bit offset to GOT entry.
pub const R_MN10300_GOT32: u32 = 17;

/// 24-bit offset to GOT entry.
pub const R_MN10300_GOT24: u32 = 18;

/// 16-bit offset to GOT entry.
pub const R_MN10300_GOT16: u32 = 19;

/// Copy symbol at runtime.
pub const R_MN10300_COPY: u32 = 20;

/// Create GOT entry.
pub const R_MN10300_GLOB_DAT: u32 = 21;

/// Create PLT entry.
pub const R_MN10300_JMP_SLOT: u32 = 22;

/// Adjust by program base.
pub const R_MN10300_RELATIVE: u32 = 23;

/// 32-bit offset for global dynamic.
pub const R_MN10300_TLS_GD: u32 = 24;

/// 32-bit offset for local dynamic.
pub const R_MN10300_TLS_LD: u32 = 25;

/// Module-relative offset.
pub const R_MN10300_TLS_LDO: u32 = 26;

/// GOT offset for static TLS block offset.
pub const R_MN10300_TLS_GOTIE: u32 = 27;

/// GOT address for static TLS block offset.
pub const R_MN10300_TLS_IE: u32 = 28;

/// Offset relative to static TLS block.
pub const R_MN10300_TLS_LE: u32 = 29;

/// ID of module containing symbol.
pub const R_MN10300_TLS_DTPMOD: u32 = 30;

/// Offset in module TLS block.
pub const R_MN10300_TLS_DTPOFF: u32 = 31;

/// Offset in static TLS block.
pub const R_MN10300_TLS_TPOFF: u32 = 32;

/// Adjustment for next reloc as needed by linker relaxation.
pub const R_MN10300_SYM_DIFF: u32 = 33;
