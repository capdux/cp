// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF architecture relocation metadata & name decoders (X86_64, I386, Aarch64, Arm)
// mirroring `object::read::elf::relocation`.

import { RelocationEncoding, RelocationKind } from "../common.cp";

const FEATURE_OBJECT_ELF_RELOC: bool = true;

/// Decoded ELF relocation descriptor for a specific architecture and `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRelocX86ArmInfo {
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

/// Decode ELF relocation metadata for `X86_64` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoX86_64(r_type: u32): ElfRelocX86ArmInfo {
    match (r_type) {
        0 => { return ElfRelocX86ArmInfo { name: "R_X86_64_NONE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocX86ArmInfo { name: "R_X86_64_64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocX86ArmInfo { name: "R_X86_64_PC32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        3 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOT32", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocX86ArmInfo { name: "R_X86_64_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        5 => { return ElfRelocX86ArmInfo { name: "R_X86_64_COPY", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GLOB_DAT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        7 => { return ElfRelocX86ArmInfo { name: "R_X86_64_JUMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        8 => { return ElfRelocX86ArmInfo { name: "R_X86_64_RELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOTPCREL", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        10 => { return ElfRelocX86ArmInfo { name: "R_X86_64_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        11 => { return ElfRelocX86ArmInfo { name: "R_X86_64_32S", kind: RelocationKind.Absolute, encoding: RelocationEncoding.X86Signed, size: 64, is_pc_rel: false, is_tls: false }; }
        12 => { return ElfRelocX86ArmInfo { name: "R_X86_64_16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        13 => { return ElfRelocX86ArmInfo { name: "R_X86_64_PC16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        14 => { return ElfRelocX86ArmInfo { name: "R_X86_64_8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        15 => { return ElfRelocX86ArmInfo { name: "R_X86_64_PC8", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        16 => { return ElfRelocX86ArmInfo { name: "R_X86_64_DTPMOD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        17 => { return ElfRelocX86ArmInfo { name: "R_X86_64_DTPOFF64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        18 => { return ElfRelocX86ArmInfo { name: "R_X86_64_TPOFF64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        19 => { return ElfRelocX86ArmInfo { name: "R_X86_64_TLSGD", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        20 => { return ElfRelocX86ArmInfo { name: "R_X86_64_TLSLD", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        21 => { return ElfRelocX86ArmInfo { name: "R_X86_64_DTPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        22 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOTTPOFF", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        23 => { return ElfRelocX86ArmInfo { name: "R_X86_64_TPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        24 => { return ElfRelocX86ArmInfo { name: "R_X86_64_PC64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        25 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOTOFF64", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        26 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOTPC32", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        27 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOT64", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        28 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOTPCREL64", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        29 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOTPC64", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        30 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOTPLT64", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        31 => { return ElfRelocX86ArmInfo { name: "R_X86_64_PLTOFF64", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        32 => { return ElfRelocX86ArmInfo { name: "R_X86_64_SIZE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        33 => { return ElfRelocX86ArmInfo { name: "R_X86_64_SIZE64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        34 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOTPC32_TLSDESC", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        35 => { return ElfRelocX86ArmInfo { name: "R_X86_64_TLSDESC_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        36 => { return ElfRelocX86ArmInfo { name: "R_X86_64_TLSDESC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        37 => { return ElfRelocX86ArmInfo { name: "R_X86_64_IRELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        38 => { return ElfRelocX86ArmInfo { name: "R_X86_64_RELATIVE64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        41 => { return ElfRelocX86ArmInfo { name: "R_X86_64_GOTPCRELX", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.X86RipRelative, size: 64, is_pc_rel: true, is_tls: false }; }
        42 => { return ElfRelocX86ArmInfo { name: "R_X86_64_REX_GOTPCRELX", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.X86RipRelativeMovq, size: 64, is_pc_rel: true, is_tls: false }; }
        _ => { return ElfRelocX86ArmInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `X86_64`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameX86_64(r_type: u32): string {
    return elfRelocInfoX86_64(r_type).name;
}

/// Decode ELF relocation metadata for `I386` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoI386(r_type: u32): ElfRelocX86ArmInfo {
    match (r_type) {
        0 => { return ElfRelocX86ArmInfo { name: "R_386_NONE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocX86ArmInfo { name: "R_386_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocX86ArmInfo { name: "R_386_PC32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        3 => { return ElfRelocX86ArmInfo { name: "R_386_GOT32", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocX86ArmInfo { name: "R_386_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        5 => { return ElfRelocX86ArmInfo { name: "R_386_COPY", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocX86ArmInfo { name: "R_386_GLOB_DAT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        7 => { return ElfRelocX86ArmInfo { name: "R_386_JMP_SLOT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        8 => { return ElfRelocX86ArmInfo { name: "R_386_RELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocX86ArmInfo { name: "R_386_GOTOFF", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        10 => { return ElfRelocX86ArmInfo { name: "R_386_GOTPC", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        11 => { return ElfRelocX86ArmInfo { name: "R_386_32PLT", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        14 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_TPOFF", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        15 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_IE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        16 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_GOTIE", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        17 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_LE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        18 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_GD", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        19 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_LDM", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        20 => { return ElfRelocX86ArmInfo { name: "R_386_16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        21 => { return ElfRelocX86ArmInfo { name: "R_386_PC16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        22 => { return ElfRelocX86ArmInfo { name: "R_386_8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        23 => { return ElfRelocX86ArmInfo { name: "R_386_PC8", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        24 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_GD_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        25 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_GD_PUSH", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        26 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_GD_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: true }; }
        27 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_GD_POP", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        28 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_LDM_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        29 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_LDM_PUSH", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        30 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_LDM_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: true }; }
        31 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_LDM_POP", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        32 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_LDO_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        33 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_IE_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        34 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_LE_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        35 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        36 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_DTPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        37 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_TPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        38 => { return ElfRelocX86ArmInfo { name: "R_386_SIZE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        39 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_GOTDESC", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        40 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_DESC_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: true }; }
        41 => { return ElfRelocX86ArmInfo { name: "R_386_TLS_DESC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: true }; }
        42 => { return ElfRelocX86ArmInfo { name: "R_386_IRELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        43 => { return ElfRelocX86ArmInfo { name: "R_386_GOT32X", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocX86ArmInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `I386`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameI386(r_type: u32): string {
    return elfRelocInfoI386(r_type).name;
}

/// Decode ELF relocation metadata for `Aarch64` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoAarch64(r_type: u32): ElfRelocX86ArmInfo {
    match (r_type) {
        0 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_NONE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_ABS32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        180 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_COPY", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        181 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_GLOB_DAT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        182 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_JUMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        183 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_RELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        184 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_TLS_DTPMOD", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        185 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_TLS_DTPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        186 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_TLS_TPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        187 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_TLSDESC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        188 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_P32_IRELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        257 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_ABS64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        258 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_ABS32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        259 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_ABS16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        260 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_PREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        261 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_PREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        262 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_PREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        263 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_UABS_G0", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        264 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_UABS_G0_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        265 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_UABS_G1", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        266 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_UABS_G1_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        267 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_UABS_G2", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        268 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_UABS_G2_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        269 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_UABS_G3", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        270 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_SABS_G0", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        271 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_SABS_G1", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        272 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_SABS_G2", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        273 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_LD_PREL_LO19", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        274 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_ADR_PREL_LO21", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        275 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_ADR_PREL_PG_HI21", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        276 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_ADR_PREL_PG_HI21_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        277 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_ADD_ABS_LO12_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        278 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_LDST8_ABS_LO12_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        279 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TSTBR14", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        280 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_CONDBR19", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        282 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_JUMP26", kind: RelocationKind.Relative, encoding: RelocationEncoding.AArch64Call, size: 64, is_pc_rel: true, is_tls: false }; }
        283 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_CALL26", kind: RelocationKind.Relative, encoding: RelocationEncoding.AArch64Call, size: 64, is_pc_rel: true, is_tls: false }; }
        284 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_LDST16_ABS_LO12_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        285 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_LDST32_ABS_LO12_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        286 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_LDST64_ABS_LO12_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        287 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_PREL_G0", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        288 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_PREL_G0_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        289 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_PREL_G1", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        290 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_PREL_G1_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        291 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_PREL_G2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        292 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_PREL_G2_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        293 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_PREL_G3", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        299 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_LDST128_ABS_LO12_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        300 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_GOTOFF_G0", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        301 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_GOTOFF_G0_NC", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        302 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_GOTOFF_G1", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        303 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_GOTOFF_G1_NC", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        304 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_GOTOFF_G2", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        305 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_GOTOFF_G2_NC", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        306 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_MOVW_GOTOFF_G3", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        307 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_GOTREL64", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        308 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_GOTREL32", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        309 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_GOT_LD_PREL19", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        310 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_LD64_GOTOFF_LO15", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        311 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_ADR_GOT_PAGE", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        312 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_LD64_GOT_LO12_NC", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        313 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_LD64_GOTPAGE_LO15", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        512 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSGD_ADR_PREL21", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        513 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSGD_ADR_PAGE21", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        514 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSGD_ADD_LO12_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        515 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSGD_MOVW_G1", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        516 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSGD_MOVW_G0_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        517 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_ADR_PREL21", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        518 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_ADR_PAGE21", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        519 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_ADD_LO12_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        520 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_MOVW_G1", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        521 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_MOVW_G0_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        522 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LD_PREL19", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        523 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_MOVW_DTPREL_G2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        524 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_MOVW_DTPREL_G1", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        525 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_MOVW_DTPREL_G1_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        526 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_MOVW_DTPREL_G0", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        527 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_MOVW_DTPREL_G0_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        528 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_ADD_DTPREL_HI12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        529 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_ADD_DTPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        530 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_ADD_DTPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        531 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST8_DTPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        532 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST8_DTPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        533 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST16_DTPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        534 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST16_DTPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        535 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST32_DTPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        536 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST32_DTPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        537 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST64_DTPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        538 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST64_DTPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        539 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSIE_MOVW_GOTTPREL_G1", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        540 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSIE_MOVW_GOTTPREL_G0_NC", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        541 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSIE_ADR_GOTTPREL_PAGE21", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        542 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSIE_LD64_GOTTPREL_LO12_NC", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        543 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSIE_LD_GOTTPREL_PREL19", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        544 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_MOVW_TPREL_G2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        545 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_MOVW_TPREL_G1", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        546 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_MOVW_TPREL_G1_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        547 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_MOVW_TPREL_G0", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        548 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_MOVW_TPREL_G0_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        549 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_ADD_TPREL_HI12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        550 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_ADD_TPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        551 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_ADD_TPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        552 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST8_TPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        553 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST8_TPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        554 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST16_TPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        555 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST16_TPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        556 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST32_TPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        557 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST32_TPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        558 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST64_TPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        559 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST64_TPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        560 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_LD_PREL19", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        561 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_ADR_PREL21", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        562 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_ADR_PAGE21", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        563 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_LD64_LO12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        564 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_ADD_LO12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        565 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_OFF_G1", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        566 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_OFF_G0_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        567 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_LDR", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        568 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_ADD", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        569 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        570 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST128_TPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        571 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLE_LDST128_TPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        572 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST128_DTPREL_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        573 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSLD_LDST128_DTPREL_LO12_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        1024 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_COPY", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        1025 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_GLOB_DAT", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        1026 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_JUMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        1027 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_RELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        1028 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLS_DTPMOD", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        1029 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLS_DTPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        1030 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLS_TPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        1031 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_TLSDESC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        1032 => { return ElfRelocX86ArmInfo { name: "R_AARCH64_IRELATIVE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocX86ArmInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Aarch64`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameAarch64(r_type: u32): string {
    return elfRelocInfoAarch64(r_type).name;
}

/// Decode ELF relocation metadata for `Arm` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoArm(r_type: u32): ElfRelocX86ArmInfo {
    match (r_type) {
        0 => { return ElfRelocX86ArmInfo { name: "R_ARM_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocX86ArmInfo { name: "R_ARM_PC24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: true, is_tls: false }; }
        2 => { return ElfRelocX86ArmInfo { name: "R_ARM_ABS32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        3 => { return ElfRelocX86ArmInfo { name: "R_ARM_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        4 => { return ElfRelocX86ArmInfo { name: "R_ARM_PC13", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        5 => { return ElfRelocX86ArmInfo { name: "R_ARM_ABS16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocX86ArmInfo { name: "R_ARM_ABS12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        7 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_ABS5", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        8 => { return ElfRelocX86ArmInfo { name: "R_ARM_ABS8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocX86ArmInfo { name: "R_ARM_SBREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        10 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_PC22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        11 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_PC8", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        12 => { return ElfRelocX86ArmInfo { name: "R_ARM_AMP_VCALL9", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        13 => { return ElfRelocX86ArmInfo { name: "R_ARM_SWI24", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: false, is_tls: false }; }
        14 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_SWI8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        15 => { return ElfRelocX86ArmInfo { name: "R_ARM_XPC25", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        16 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_XPC22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        17 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        18 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_DTPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        19 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_TPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        20 => { return ElfRelocX86ArmInfo { name: "R_ARM_COPY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        21 => { return ElfRelocX86ArmInfo { name: "R_ARM_GLOB_DAT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        22 => { return ElfRelocX86ArmInfo { name: "R_ARM_JUMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        23 => { return ElfRelocX86ArmInfo { name: "R_ARM_RELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        24 => { return ElfRelocX86ArmInfo { name: "R_ARM_GOTOFF", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        25 => { return ElfRelocX86ArmInfo { name: "R_ARM_GOTPC", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        26 => { return ElfRelocX86ArmInfo { name: "R_ARM_GOT32", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        27 => { return ElfRelocX86ArmInfo { name: "R_ARM_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        28 => { return ElfRelocX86ArmInfo { name: "R_ARM_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        29 => { return ElfRelocX86ArmInfo { name: "R_ARM_JUMP24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: true, is_tls: false }; }
        30 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_JUMP24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: true, is_tls: false }; }
        31 => { return ElfRelocX86ArmInfo { name: "R_ARM_BASE_ABS", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        32 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_PCREL_7_0", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        33 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_PCREL_15_8", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: true, is_tls: false }; }
        34 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_PCREL_23_15", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        35 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDR_SBREL_11_0", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        36 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_SBREL_19_12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        37 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_SBREL_27_20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        38 => { return ElfRelocX86ArmInfo { name: "R_ARM_TARGET1", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        39 => { return ElfRelocX86ArmInfo { name: "R_ARM_SBREL31", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        40 => { return ElfRelocX86ArmInfo { name: "R_ARM_V4BX", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        41 => { return ElfRelocX86ArmInfo { name: "R_ARM_TARGET2", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        42 => { return ElfRelocX86ArmInfo { name: "R_ARM_PREL31", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        43 => { return ElfRelocX86ArmInfo { name: "R_ARM_MOVW_ABS_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        44 => { return ElfRelocX86ArmInfo { name: "R_ARM_MOVT_ABS", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        45 => { return ElfRelocX86ArmInfo { name: "R_ARM_MOVW_PREL_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        46 => { return ElfRelocX86ArmInfo { name: "R_ARM_MOVT_PREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        47 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_MOVW_ABS_NC", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        48 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_MOVT_ABS", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        49 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_MOVW_PREL_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        50 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_MOVT_PREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        51 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_JUMP19", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        52 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_JUMP6", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        53 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_ALU_PREL_11_0", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        54 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_PC12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        55 => { return ElfRelocX86ArmInfo { name: "R_ARM_ABS32_NOI", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        56 => { return ElfRelocX86ArmInfo { name: "R_ARM_REL32_NOI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        57 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_PC_G0_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        58 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_PC_G0", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        59 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_PC_G1_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        60 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_PC_G1", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        61 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_PC_G2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        62 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDR_PC_G1", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        63 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDR_PC_G2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        64 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDRS_PC_G0", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        65 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDRS_PC_G1", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        66 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDRS_PC_G2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        67 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDC_PC_G0", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        68 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDC_PC_G1", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        69 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDC_PC_G2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        70 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_SB_G0_NC", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        71 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_SB_G0", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        72 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_SB_G1_NC", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        73 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_SB_G1", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        74 => { return ElfRelocX86ArmInfo { name: "R_ARM_ALU_SB_G2", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        75 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDR_SB_G0", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        76 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDR_SB_G1", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        77 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDR_SB_G2", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        78 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDRS_SB_G0", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        79 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDRS_SB_G1", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        80 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDRS_SB_G2", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        81 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDC_SB_G0", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        82 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDC_SB_G1", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        83 => { return ElfRelocX86ArmInfo { name: "R_ARM_LDC_SB_G2", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        84 => { return ElfRelocX86ArmInfo { name: "R_ARM_MOVW_BREL_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        85 => { return ElfRelocX86ArmInfo { name: "R_ARM_MOVT_BREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        86 => { return ElfRelocX86ArmInfo { name: "R_ARM_MOVW_BREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        87 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_MOVW_BREL_NC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        88 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_MOVT_BREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        89 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_MOVW_BREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        90 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_GOTDESC", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        91 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        92 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_DESCSEQ", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        93 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_TLS_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        94 => { return ElfRelocX86ArmInfo { name: "R_ARM_PLT32_ABS", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        95 => { return ElfRelocX86ArmInfo { name: "R_ARM_GOT_ABS", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        96 => { return ElfRelocX86ArmInfo { name: "R_ARM_GOT_PREL", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        97 => { return ElfRelocX86ArmInfo { name: "R_ARM_GOT_BREL12", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        98 => { return ElfRelocX86ArmInfo { name: "R_ARM_GOTOFF12", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        99 => { return ElfRelocX86ArmInfo { name: "R_ARM_GOTRELAX", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        100 => { return ElfRelocX86ArmInfo { name: "R_ARM_GNU_VTENTRY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        101 => { return ElfRelocX86ArmInfo { name: "R_ARM_GNU_VTINHERIT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        102 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_PC11", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        103 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_PC9", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        104 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_GD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        105 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_LDM32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        106 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_LDO32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        107 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_IE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        108 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_LE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        109 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_LDO12", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        110 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_LE12", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        111 => { return ElfRelocX86ArmInfo { name: "R_ARM_TLS_IE12GP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        128 => { return ElfRelocX86ArmInfo { name: "R_ARM_ME_TOO", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        129 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_TLS_DESCSEQ", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        130 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_TLS_DESCSEQ32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        131 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_GOT_BREL12", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        160 => { return ElfRelocX86ArmInfo { name: "R_ARM_IRELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        249 => { return ElfRelocX86ArmInfo { name: "R_ARM_RXPC25", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        250 => { return ElfRelocX86ArmInfo { name: "R_ARM_RSBREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        251 => { return ElfRelocX86ArmInfo { name: "R_ARM_THM_RPC22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        252 => { return ElfRelocX86ArmInfo { name: "R_ARM_RREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        253 => { return ElfRelocX86ArmInfo { name: "R_ARM_RABS22", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        254 => { return ElfRelocX86ArmInfo { name: "R_ARM_RPC24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: true, is_tls: false }; }
        255 => { return ElfRelocX86ArmInfo { name: "R_ARM_RBASE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocX86ArmInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Arm`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameArm(r_type: u32): string {
    return elfRelocInfoArm(r_type).name;
}
