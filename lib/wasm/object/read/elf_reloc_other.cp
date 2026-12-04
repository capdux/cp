// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF architecture relocation metadata & name decoders (M68k, Msp430, SuperH, Xtensa, Sharc)
// mirroring `object::read::elf::relocation`.

import { RelocationEncoding, RelocationKind } from "../common.cp";

const FEATURE_OBJECT_ELF_RELOC: bool = true;

/// Decoded ELF relocation descriptor for a specific architecture and `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRelocOtherInfo {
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

/// Decode ELF relocation metadata for `M68k` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoM68k(r_type: u32): ElfRelocOtherInfo {
    match (r_type) {
        0 => { return ElfRelocOtherInfo { name: "R_68K_NONE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocOtherInfo { name: "R_68K_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocOtherInfo { name: "R_68K_16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        3 => { return ElfRelocOtherInfo { name: "R_68K_8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocOtherInfo { name: "R_68K_PC32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        5 => { return ElfRelocOtherInfo { name: "R_68K_PC16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        6 => { return ElfRelocOtherInfo { name: "R_68K_PC8", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        7 => { return ElfRelocOtherInfo { name: "R_68K_GOT32", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        8 => { return ElfRelocOtherInfo { name: "R_68K_GOT16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocOtherInfo { name: "R_68K_GOT8", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        10 => { return ElfRelocOtherInfo { name: "R_68K_GOT32O", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        11 => { return ElfRelocOtherInfo { name: "R_68K_GOT16O", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        12 => { return ElfRelocOtherInfo { name: "R_68K_GOT8O", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        13 => { return ElfRelocOtherInfo { name: "R_68K_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        14 => { return ElfRelocOtherInfo { name: "R_68K_PLT16", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        15 => { return ElfRelocOtherInfo { name: "R_68K_PLT8", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        16 => { return ElfRelocOtherInfo { name: "R_68K_PLT32O", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        17 => { return ElfRelocOtherInfo { name: "R_68K_PLT16O", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        18 => { return ElfRelocOtherInfo { name: "R_68K_PLT8O", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        19 => { return ElfRelocOtherInfo { name: "R_68K_COPY", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        20 => { return ElfRelocOtherInfo { name: "R_68K_GLOB_DAT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        21 => { return ElfRelocOtherInfo { name: "R_68K_JMP_SLOT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        22 => { return ElfRelocOtherInfo { name: "R_68K_RELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        25 => { return ElfRelocOtherInfo { name: "R_68K_TLS_GD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        26 => { return ElfRelocOtherInfo { name: "R_68K_TLS_GD16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: true }; }
        27 => { return ElfRelocOtherInfo { name: "R_68K_TLS_GD8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        28 => { return ElfRelocOtherInfo { name: "R_68K_TLS_LDM32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        29 => { return ElfRelocOtherInfo { name: "R_68K_TLS_LDM16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: true }; }
        30 => { return ElfRelocOtherInfo { name: "R_68K_TLS_LDM8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        31 => { return ElfRelocOtherInfo { name: "R_68K_TLS_LDO32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        32 => { return ElfRelocOtherInfo { name: "R_68K_TLS_LDO16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: true }; }
        33 => { return ElfRelocOtherInfo { name: "R_68K_TLS_LDO8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        34 => { return ElfRelocOtherInfo { name: "R_68K_TLS_IE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        35 => { return ElfRelocOtherInfo { name: "R_68K_TLS_IE16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: true }; }
        36 => { return ElfRelocOtherInfo { name: "R_68K_TLS_IE8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        37 => { return ElfRelocOtherInfo { name: "R_68K_TLS_LE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        38 => { return ElfRelocOtherInfo { name: "R_68K_TLS_LE16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: true }; }
        39 => { return ElfRelocOtherInfo { name: "R_68K_TLS_LE8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        40 => { return ElfRelocOtherInfo { name: "R_68K_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        41 => { return ElfRelocOtherInfo { name: "R_68K_TLS_DTPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        42 => { return ElfRelocOtherInfo { name: "R_68K_TLS_TPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        _ => { return ElfRelocOtherInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `M68k`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameM68k(r_type: u32): string {
    return elfRelocInfoM68k(r_type).name;
}

/// Decode ELF relocation metadata for `Msp430` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoMsp430(r_type: u32): ElfRelocOtherInfo {
    match (r_type) {
        1 => { return ElfRelocOtherInfo { name: "R_MSP430_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocOtherInfo { name: "R_MSP430_16_BYTE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocOtherInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Msp430`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameMsp430(r_type: u32): string {
    return elfRelocInfoMsp430(r_type).name;
}

/// Decode ELF relocation metadata for `SuperH` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoSuperH(r_type: u32): ElfRelocOtherInfo {
    match (r_type) {
        0 => { return ElfRelocOtherInfo { name: "R_SH_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocOtherInfo { name: "R_SH_DIR32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocOtherInfo { name: "R_SH_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        3 => { return ElfRelocOtherInfo { name: "R_SH_DIR8WPN", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocOtherInfo { name: "R_SH_IND12W", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocOtherInfo { name: "R_SH_DIR8WPL", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocOtherInfo { name: "R_SH_DIR8WPZ", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        7 => { return ElfRelocOtherInfo { name: "R_SH_DIR8BP", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        8 => { return ElfRelocOtherInfo { name: "R_SH_DIR8W", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocOtherInfo { name: "R_SH_DIR8L", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        25 => { return ElfRelocOtherInfo { name: "R_SH_SWITCH16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        26 => { return ElfRelocOtherInfo { name: "R_SH_SWITCH32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        27 => { return ElfRelocOtherInfo { name: "R_SH_USES", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        28 => { return ElfRelocOtherInfo { name: "R_SH_COUNT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        29 => { return ElfRelocOtherInfo { name: "R_SH_ALIGN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        30 => { return ElfRelocOtherInfo { name: "R_SH_CODE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        31 => { return ElfRelocOtherInfo { name: "R_SH_DATA", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        32 => { return ElfRelocOtherInfo { name: "R_SH_LABEL", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        33 => { return ElfRelocOtherInfo { name: "R_SH_SWITCH8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        34 => { return ElfRelocOtherInfo { name: "R_SH_GNU_VTINHERIT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        35 => { return ElfRelocOtherInfo { name: "R_SH_GNU_VTENTRY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        144 => { return ElfRelocOtherInfo { name: "R_SH_TLS_GD_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        145 => { return ElfRelocOtherInfo { name: "R_SH_TLS_LD_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        146 => { return ElfRelocOtherInfo { name: "R_SH_TLS_LDO_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        147 => { return ElfRelocOtherInfo { name: "R_SH_TLS_IE_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        148 => { return ElfRelocOtherInfo { name: "R_SH_TLS_LE_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        149 => { return ElfRelocOtherInfo { name: "R_SH_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        150 => { return ElfRelocOtherInfo { name: "R_SH_TLS_DTPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        151 => { return ElfRelocOtherInfo { name: "R_SH_TLS_TPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        160 => { return ElfRelocOtherInfo { name: "R_SH_GOT32", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        161 => { return ElfRelocOtherInfo { name: "R_SH_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        162 => { return ElfRelocOtherInfo { name: "R_SH_COPY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        163 => { return ElfRelocOtherInfo { name: "R_SH_GLOB_DAT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        164 => { return ElfRelocOtherInfo { name: "R_SH_JMP_SLOT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        165 => { return ElfRelocOtherInfo { name: "R_SH_RELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        166 => { return ElfRelocOtherInfo { name: "R_SH_GOTOFF", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        167 => { return ElfRelocOtherInfo { name: "R_SH_GOTPC", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        _ => { return ElfRelocOtherInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `SuperH`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameSuperH(r_type: u32): string {
    return elfRelocInfoSuperH(r_type).name;
}

/// Decode ELF relocation metadata for `Xtensa` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoXtensa(r_type: u32): ElfRelocOtherInfo {
    match (r_type) {
        0 => { return ElfRelocOtherInfo { name: "R_XTENSA_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocOtherInfo { name: "R_XTENSA_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocOtherInfo { name: "R_XTENSA_RTLD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        3 => { return ElfRelocOtherInfo { name: "R_XTENSA_GLOB_DAT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocOtherInfo { name: "R_XTENSA_JMP_SLOT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocOtherInfo { name: "R_XTENSA_RELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocOtherInfo { name: "R_XTENSA_PLT", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        8 => { return ElfRelocOtherInfo { name: "R_XTENSA_OP0", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocOtherInfo { name: "R_XTENSA_OP1", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        10 => { return ElfRelocOtherInfo { name: "R_XTENSA_OP2", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        11 => { return ElfRelocOtherInfo { name: "R_XTENSA_ASM_EXPAND", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        12 => { return ElfRelocOtherInfo { name: "R_XTENSA_ASM_SIMPLIFY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        14 => { return ElfRelocOtherInfo { name: "R_XTENSA_32_PCREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        15 => { return ElfRelocOtherInfo { name: "R_XTENSA_GNU_VTINHERIT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        16 => { return ElfRelocOtherInfo { name: "R_XTENSA_GNU_VTENTRY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        17 => { return ElfRelocOtherInfo { name: "R_XTENSA_DIFF8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        18 => { return ElfRelocOtherInfo { name: "R_XTENSA_DIFF16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        19 => { return ElfRelocOtherInfo { name: "R_XTENSA_DIFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        20 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT0_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        21 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT1_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        22 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT2_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        23 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT3_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        24 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT4_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        25 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT5_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        26 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT6_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        27 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT7_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        28 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT8_OP", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        29 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT9_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        30 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT10_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        31 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT11_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        32 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT12_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        33 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT13_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        34 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT14_OP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        35 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT0_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        36 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT1_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        37 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT2_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        38 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT3_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        39 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT4_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        40 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT5_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        41 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT6_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        42 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT7_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        43 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT8_ALT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        44 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT9_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        45 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT10_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        46 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT11_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        47 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT12_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        48 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT13_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        49 => { return ElfRelocOtherInfo { name: "R_XTENSA_SLOT14_ALT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        50 => { return ElfRelocOtherInfo { name: "R_XTENSA_TLSDESC_FN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        51 => { return ElfRelocOtherInfo { name: "R_XTENSA_TLSDESC_ARG", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        52 => { return ElfRelocOtherInfo { name: "R_XTENSA_TLS_DTPOFF", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        53 => { return ElfRelocOtherInfo { name: "R_XTENSA_TLS_TPOFF", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        54 => { return ElfRelocOtherInfo { name: "R_XTENSA_TLS_FUNC", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        55 => { return ElfRelocOtherInfo { name: "R_XTENSA_TLS_ARG", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        56 => { return ElfRelocOtherInfo { name: "R_XTENSA_TLS_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        57 => { return ElfRelocOtherInfo { name: "R_XTENSA_PDIFF8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        58 => { return ElfRelocOtherInfo { name: "R_XTENSA_PDIFF16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        59 => { return ElfRelocOtherInfo { name: "R_XTENSA_PDIFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        60 => { return ElfRelocOtherInfo { name: "R_XTENSA_NDIFF8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        61 => { return ElfRelocOtherInfo { name: "R_XTENSA_NDIFF16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        62 => { return ElfRelocOtherInfo { name: "R_XTENSA_NDIFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocOtherInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Xtensa`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameXtensa(r_type: u32): string {
    return elfRelocInfoXtensa(r_type).name;
}

/// Decode ELF relocation metadata for `Sharc` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoSharc(r_type: u32): ElfRelocOtherInfo {
    match (r_type) {
        11 => { return ElfRelocOtherInfo { name: "R_SHARC_ADDR24_V3", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: false, is_tls: false }; }
        12 => { return ElfRelocOtherInfo { name: "R_SHARC_ADDR32_V3", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        13 => { return ElfRelocOtherInfo { name: "R_SHARC_ADDR_VAR_V3", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        14 => { return ElfRelocOtherInfo { name: "R_SHARC_PCRSHORT_V3", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        15 => { return ElfRelocOtherInfo { name: "R_SHARC_PCRLONG_V3", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        16 => { return ElfRelocOtherInfo { name: "R_SHARC_DATA6_V3", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        17 => { return ElfRelocOtherInfo { name: "R_SHARC_DATA16_V3", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        18 => { return ElfRelocOtherInfo { name: "R_SHARC_DATA6_VISA_V3", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        19 => { return ElfRelocOtherInfo { name: "R_SHARC_DATA7_VISA_V3", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        20 => { return ElfRelocOtherInfo { name: "R_SHARC_DATA16_VISA_V3", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        23 => { return ElfRelocOtherInfo { name: "R_SHARC_PCR6_VISA_V3", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        25 => { return ElfRelocOtherInfo { name: "R_SHARC_ADDR_VAR16_V3", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        224 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_PUSH_ADDR", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        225 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_PUSH_ADDEND", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        226 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_ADD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        227 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_SUB", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        228 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_MUL", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        229 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_DIV", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        230 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_MOD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        231 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_LSHIFT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        232 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_RSHIFT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        233 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_AND", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        234 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_OR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        235 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_XOR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        236 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_PUSH_LEN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        246 => { return ElfRelocOtherInfo { name: "R_SHARC_CALC_NOT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocOtherInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Sharc`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameSharc(r_type: u32): string {
    return elfRelocInfoSharc(r_type).name;
}
