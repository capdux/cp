// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF architecture relocation metadata & name decoders (Alpha, Avr, Bpf, Csky, E2K64, Hppa)
// mirroring `object::read::elf::relocation`.

import { RelocationEncoding, RelocationKind } from "../common.cp";

const FEATURE_OBJECT_ELF_RELOC: bool = true;

/// Decoded ELF relocation descriptor for a specific architecture and `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRelocEmbeddedInfo {
    /// Canonical ELF `R_*` symbol name.
    pub name: string = "R_UNKNOWN",
    /// High-level relocation operation kind.
    pub kind: RelocationKind = RelocationKind.Unknown,
    /// Architecture-specific encoding.
    pub encoding: RelocationEncoding = RelocationEncoding.Unknown,
    /// Bit width of the relocation site.
    pub size: u8 = 0,
    /// True if the relocation is PC-relative.
    pub is_pc_rel: bool = false,
    /// True if the relocation operates on thread-local storage (TLS).
    pub is_tls: bool = false,
}

/// Decode ELF relocation metadata for `Alpha` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoAlpha(r_type: u32): ElfRelocEmbeddedInfo {
    match (r_type) {
        0 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_REFLONG", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_REFQUAD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        3 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_GPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        4 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_LITERAL", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_LITUSE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_GPDISP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        7 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_BRADDR", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        8 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_HINT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_SREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        10 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_SREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        11 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_SREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        17 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_GPRELHIGH", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        18 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_GPRELLOW", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        19 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_GPREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        24 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_COPY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        25 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_GLOB_DAT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        26 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_JMP_SLOT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        27 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_RELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        28 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_TLS_GD_HI", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        29 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_TLSGD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        30 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_TLS_LDM", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        31 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_DTPMOD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        32 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_GOTDTPREL", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        33 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_DTPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        34 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_DTPRELHI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        35 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_DTPRELLO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        36 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_DTPREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        37 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_GOTTPREL", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        38 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_TPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        39 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_TPRELHI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        40 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_TPRELLO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        41 => { return ElfRelocEmbeddedInfo { name: "R_ALPHA_TPREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        _ => { return ElfRelocEmbeddedInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Alpha`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameAlpha(r_type: u32): string {
    return elfRelocInfoAlpha(r_type).name;
}

/// Decode ELF relocation metadata for `Avr` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoAvr(r_type: u32): ElfRelocEmbeddedInfo {
    match (r_type) {
        0 => { return ElfRelocEmbeddedInfo { name: "R_AVR_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocEmbeddedInfo { name: "R_AVR_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocEmbeddedInfo { name: "R_AVR_7_PCREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        3 => { return ElfRelocEmbeddedInfo { name: "R_AVR_13_PCREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        4 => { return ElfRelocEmbeddedInfo { name: "R_AVR_16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocEmbeddedInfo { name: "R_AVR_16_PM", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocEmbeddedInfo { name: "R_AVR_LO8_LDI", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        7 => { return ElfRelocEmbeddedInfo { name: "R_AVR_HI8_LDI", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        8 => { return ElfRelocEmbeddedInfo { name: "R_AVR_HH8_LDI", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        9 => { return ElfRelocEmbeddedInfo { name: "R_AVR_LO8_LDI_NEG", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        10 => { return ElfRelocEmbeddedInfo { name: "R_AVR_HI8_LDI_NEG", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        11 => { return ElfRelocEmbeddedInfo { name: "R_AVR_HH8_LDI_NEG", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        12 => { return ElfRelocEmbeddedInfo { name: "R_AVR_LO8_LDI_PM", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        13 => { return ElfRelocEmbeddedInfo { name: "R_AVR_HI8_LDI_PM", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        14 => { return ElfRelocEmbeddedInfo { name: "R_AVR_HH8_LDI_PM", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        15 => { return ElfRelocEmbeddedInfo { name: "R_AVR_LO8_LDI_PM_NEG", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        16 => { return ElfRelocEmbeddedInfo { name: "R_AVR_HI8_LDI_PM_NEG", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        17 => { return ElfRelocEmbeddedInfo { name: "R_AVR_HH8_LDI_PM_NEG", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        18 => { return ElfRelocEmbeddedInfo { name: "R_AVR_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        19 => { return ElfRelocEmbeddedInfo { name: "R_AVR_LDI", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        20 => { return ElfRelocEmbeddedInfo { name: "R_AVR_6", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        21 => { return ElfRelocEmbeddedInfo { name: "R_AVR_6_ADIW", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        22 => { return ElfRelocEmbeddedInfo { name: "R_AVR_MS8_LDI", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        23 => { return ElfRelocEmbeddedInfo { name: "R_AVR_MS8_LDI_NEG", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        24 => { return ElfRelocEmbeddedInfo { name: "R_AVR_LO8_LDI_GS", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        25 => { return ElfRelocEmbeddedInfo { name: "R_AVR_HI8_LDI_GS", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        26 => { return ElfRelocEmbeddedInfo { name: "R_AVR_8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        27 => { return ElfRelocEmbeddedInfo { name: "R_AVR_8_LO8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        28 => { return ElfRelocEmbeddedInfo { name: "R_AVR_8_HI8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        29 => { return ElfRelocEmbeddedInfo { name: "R_AVR_8_HLO8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        30 => { return ElfRelocEmbeddedInfo { name: "R_AVR_DIFF8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        31 => { return ElfRelocEmbeddedInfo { name: "R_AVR_DIFF16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        32 => { return ElfRelocEmbeddedInfo { name: "R_AVR_DIFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        33 => { return ElfRelocEmbeddedInfo { name: "R_AVR_LDS_STS_16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: true }; }
        34 => { return ElfRelocEmbeddedInfo { name: "R_AVR_PORT6", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        35 => { return ElfRelocEmbeddedInfo { name: "R_AVR_PORT5", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        36 => { return ElfRelocEmbeddedInfo { name: "R_AVR_32_PCREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        _ => { return ElfRelocEmbeddedInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Avr`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameAvr(r_type: u32): string {
    return elfRelocInfoAvr(r_type).name;
}

/// Decode ELF relocation metadata for `Bpf` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoBpf(r_type: u32): ElfRelocEmbeddedInfo {
    match (r_type) {
        0 => { return ElfRelocEmbeddedInfo { name: "R_BPF_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocEmbeddedInfo { name: "R_BPF_64_64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        10 => { return ElfRelocEmbeddedInfo { name: "R_BPF_64_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocEmbeddedInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Bpf`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameBpf(r_type: u32): string {
    return elfRelocInfoBpf(r_type).name;
}

/// Decode ELF relocation metadata for `Csky` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoCsky(r_type: u32): ElfRelocEmbeddedInfo {
    match (r_type) {
        0 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_ADDR32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCRELIMM8BY4", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        3 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCRELIMM11BY2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        5 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        6 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCRELJSR_IMM11BY2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        9 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_RELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        10 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_COPY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        11 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GLOB_DAT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        12 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_JUMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        13 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOTOFF", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        14 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOTPC", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        15 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOT32", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        16 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        17 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_ADDRGOT", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        18 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_ADDRPLT", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        19 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCREL_IMM26BY2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 26, is_pc_rel: true, is_tls: false }; }
        20 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCREL_IMM16BY2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        21 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCREL_IMM16BY4", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        22 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCREL_IMM10BY2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        23 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCREL_IMM10BY4", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        24 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_ADDR_HI16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        25 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_ADDR_LO16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        26 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOTPC_HI16", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        27 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOTPC_LO16", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        28 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOTOFF_HI16", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        29 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOTOFF_LO16", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        30 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOT12", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        31 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOT_HI16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        32 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOT_LO16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        33 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PLT12", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        34 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PLT_HI16", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        35 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PLT_LO16", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        36 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_ADDRGOT_HI16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        37 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_ADDRGOT_LO16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        38 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_ADDRPLT_HI16", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        39 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_ADDRPLT_LO16", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        40 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCREL_JSR_IMM26BY2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 26, is_pc_rel: true, is_tls: false }; }
        41 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_TOFFSET_LO16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        42 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_DOFFSET_LO16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        43 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCREL_IMM18BY2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        44 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_DOFFSET_IMM18", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        45 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_DOFFSET_IMM18BY2", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        46 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_DOFFSET_IMM18BY4", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        48 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_GOT_IMM18BY4", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        49 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PLT_IMM18BY4", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        50 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_PCREL_IMM7BY4", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        51 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_TLS_LE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        52 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_TLS_IE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        53 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_TLS_GD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        54 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_TLS_LDM32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        55 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_TLS_LDO32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        56 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        57 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_TLS_DTPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        58 => { return ElfRelocEmbeddedInfo { name: "R_CKCORE_TLS_TPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        _ => { return ElfRelocEmbeddedInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Csky`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameCsky(r_type: u32): string {
    return elfRelocInfoCsky(r_type).name;
}

/// Decode ELF relocation metadata for `E2K64` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoE2K64(r_type: u32): ElfRelocEmbeddedInfo {
    match (r_type) {
        0 => { return ElfRelocEmbeddedInfo { name: "R_E2K_32_ABS", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocEmbeddedInfo { name: "R_E2K_32_PC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        3 => { return ElfRelocEmbeddedInfo { name: "R_E2K_AP_GOT", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocEmbeddedInfo { name: "R_E2K_PL_GOT", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        8 => { return ElfRelocEmbeddedInfo { name: "R_E2K_32_JMP_SLOT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocEmbeddedInfo { name: "R_E2K_32_COPY", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        10 => { return ElfRelocEmbeddedInfo { name: "R_E2K_32_RELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        11 => { return ElfRelocEmbeddedInfo { name: "R_E2K_32_IRELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        12 => { return ElfRelocEmbeddedInfo { name: "R_E2K_32_SIZE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        13 => { return ElfRelocEmbeddedInfo { name: "R_E2K_32_DYNOPT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        50 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_ABS", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        51 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_ABS_LIT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        54 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_PC_LIT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        63 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_JMP_SLOT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        64 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_COPY", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        65 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_RELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        66 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_RELATIVE_LIT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        67 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_IRELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        68 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_SIZE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        69 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_GOTOFF", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        70 => { return ElfRelocEmbeddedInfo { name: "R_E2K_TLS_GDMOD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        71 => { return ElfRelocEmbeddedInfo { name: "R_E2K_TLS_GDREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        74 => { return ElfRelocEmbeddedInfo { name: "R_E2K_TLS_IE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        75 => { return ElfRelocEmbeddedInfo { name: "R_E2K_32_TLS_LE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        76 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_TLS_LE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        80 => { return ElfRelocEmbeddedInfo { name: "R_E2K_TLS_32_DTPMOD", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        81 => { return ElfRelocEmbeddedInfo { name: "R_E2K_TLS_32_DTPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        82 => { return ElfRelocEmbeddedInfo { name: "R_E2K_TLS_64_DTPMOD", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        83 => { return ElfRelocEmbeddedInfo { name: "R_E2K_TLS_64_DTPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        84 => { return ElfRelocEmbeddedInfo { name: "R_E2K_TLS_32_TPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        85 => { return ElfRelocEmbeddedInfo { name: "R_E2K_TLS_64_TPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        100 => { return ElfRelocEmbeddedInfo { name: "R_E2K_AP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        101 => { return ElfRelocEmbeddedInfo { name: "R_E2K_PL", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        108 => { return ElfRelocEmbeddedInfo { name: "R_E2K_GOT", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        109 => { return ElfRelocEmbeddedInfo { name: "R_E2K_GOTOFF", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        110 => { return ElfRelocEmbeddedInfo { name: "R_E2K_DISP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        111 => { return ElfRelocEmbeddedInfo { name: "R_E2K_PREF", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        112 => { return ElfRelocEmbeddedInfo { name: "R_E2K_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        114 => { return ElfRelocEmbeddedInfo { name: "R_E2K_GOTPLT", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        115 => { return ElfRelocEmbeddedInfo { name: "R_E2K_ISLOCAL", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        118 => { return ElfRelocEmbeddedInfo { name: "R_E2K_ISLOCAL32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        256 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_GOTOFF_LIT", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        257 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_DYNOPT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        258 => { return ElfRelocEmbeddedInfo { name: "R_E2K_64_PC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        _ => { return ElfRelocEmbeddedInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `E2K64`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameE2K64(r_type: u32): string {
    return elfRelocInfoE2K64(r_type).name;
}

/// Decode ELF relocation metadata for `Hppa` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoHppa(r_type: u32): ElfRelocEmbeddedInfo {
    match (r_type) {
        0 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR21L", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        3 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR17R", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR17F", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR14R", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        10 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL21L", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        11 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL17R", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        12 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL17F", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        14 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL14R", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        18 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DPREL21L", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        22 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DPREL14R", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        26 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GPREL21L", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        30 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GPREL14R", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        34 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF21L", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        38 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF14R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        41 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_SECREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        48 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_SEGBASE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        49 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_SEGREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        50 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLTOFF21L", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        54 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLTOFF14R", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        57 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_FPTR32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        58 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_FPTR21L", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        62 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_FPTR14R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        64 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_FPTR64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        65 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLABEL32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        66 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLABEL21L", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        70 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLABEL14R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        72 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        74 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL22F", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        75 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL14WR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        76 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL14DR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        77 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL16F", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        78 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL16WF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        79 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PCREL16DF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        80 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        83 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR14WR", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        84 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR14DR", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        85 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR16F", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        86 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR16WF", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        87 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_DIR16DF", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        88 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        91 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GPREL14WR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        92 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GPREL14DR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        93 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GPREL16F", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        94 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GPREL16WF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        95 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GPREL16DF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        96 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        99 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF14WR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        100 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF14DR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        101 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF16F", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        102 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF16WF", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        103 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF16DF", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        104 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_SECREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        112 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_SEGREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        115 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLTOFF14WR", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        116 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLTOFF14DR", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        117 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLTOFF16F", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        118 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLTOFF16WF", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        119 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_PLTOFF16DF", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        120 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_FPTR64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        123 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_FPTR14WR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        124 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_FPTR14DR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        125 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_FPTR16F", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        126 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_FPTR16WF", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        127 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_FPTR16DF", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        128 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LORESERVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        129 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_IPLT", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        130 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_EPLT", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        153 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        154 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TPREL21L", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        158 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TPREL14R", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        162 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_TP21L", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        166 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_TP14R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        167 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_TP14F", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        216 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        219 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TPREL14WR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        220 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TPREL14DR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        221 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TPREL16F", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        222 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TPREL16WF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        223 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TPREL16DF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        224 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_TP64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        227 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_TP14WR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        228 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_TP14DR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        229 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_TP16F", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        230 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_TP16WF", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        231 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_LTOFF_TP16DF", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        232 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GNU_VTENTRY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        233 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_GNU_VTINHERIT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        234 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_GD21L", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        235 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_GD14R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        236 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_GDCALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        237 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_LDM21L", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        238 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_LDM14R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        239 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_LDMCALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        240 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_LDO21L", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        241 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_LDO14R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        242 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        243 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_DTPMOD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        244 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_DTPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        245 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_TLS_DTPOFF64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        255 => { return ElfRelocEmbeddedInfo { name: "R_PARISC_HIRESERVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocEmbeddedInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Hppa`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameHppa(r_type: u32): string {
    return elfRelocInfoHppa(r_type).name;
}
