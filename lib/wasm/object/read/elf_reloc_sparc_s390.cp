// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF architecture relocation metadata & name decoders (S390x, Sparc64, LoongArch64, Hexagon)
// mirroring `object::read::elf::relocation`.

import { RelocationEncoding, RelocationKind } from "../common.cp";

const FEATURE_OBJECT_ELF_RELOC: bool = true;

/// Decoded ELF relocation descriptor for a specific architecture and `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRelocSparcS390Info {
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

/// Decode ELF relocation metadata for `S390x` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoS390x(r_type: u32): ElfRelocSparcS390Info {
    match (r_type) {
        0 => { return ElfRelocSparcS390Info { name: "R_390_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocSparcS390Info { name: "R_390_8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocSparcS390Info { name: "R_390_12", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        3 => { return ElfRelocSparcS390Info { name: "R_390_16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocSparcS390Info { name: "R_390_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocSparcS390Info { name: "R_390_PC32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        6 => { return ElfRelocSparcS390Info { name: "R_390_GOT12", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        7 => { return ElfRelocSparcS390Info { name: "R_390_GOT32", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        8 => { return ElfRelocSparcS390Info { name: "R_390_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        9 => { return ElfRelocSparcS390Info { name: "R_390_COPY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        10 => { return ElfRelocSparcS390Info { name: "R_390_GLOB_DAT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        11 => { return ElfRelocSparcS390Info { name: "R_390_JMP_SLOT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        12 => { return ElfRelocSparcS390Info { name: "R_390_RELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        13 => { return ElfRelocSparcS390Info { name: "R_390_GOTOFF32", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        14 => { return ElfRelocSparcS390Info { name: "R_390_GOTPC", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        15 => { return ElfRelocSparcS390Info { name: "R_390_GOT16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        16 => { return ElfRelocSparcS390Info { name: "R_390_PC16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        17 => { return ElfRelocSparcS390Info { name: "R_390_PC16DBL", kind: RelocationKind.Relative, encoding: RelocationEncoding.S390xDbl, size: 16, is_pc_rel: true, is_tls: false }; }
        18 => { return ElfRelocSparcS390Info { name: "R_390_PLT16DBL", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.S390xDbl, size: 16, is_pc_rel: true, is_tls: false }; }
        19 => { return ElfRelocSparcS390Info { name: "R_390_PC32DBL", kind: RelocationKind.Relative, encoding: RelocationEncoding.S390xDbl, size: 32, is_pc_rel: true, is_tls: false }; }
        20 => { return ElfRelocSparcS390Info { name: "R_390_PLT32DBL", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.S390xDbl, size: 32, is_pc_rel: true, is_tls: false }; }
        21 => { return ElfRelocSparcS390Info { name: "R_390_GOTPCDBL", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.S390xDbl, size: 32, is_pc_rel: true, is_tls: false }; }
        22 => { return ElfRelocSparcS390Info { name: "R_390_64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        23 => { return ElfRelocSparcS390Info { name: "R_390_PC64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        24 => { return ElfRelocSparcS390Info { name: "R_390_GOT64", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        25 => { return ElfRelocSparcS390Info { name: "R_390_PLT64", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        26 => { return ElfRelocSparcS390Info { name: "R_390_GOTENT", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        27 => { return ElfRelocSparcS390Info { name: "R_390_GOTOFF16", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        28 => { return ElfRelocSparcS390Info { name: "R_390_GOTOFF64", kind: RelocationKind.GotBaseOffset, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        29 => { return ElfRelocSparcS390Info { name: "R_390_GOTPLT12", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        30 => { return ElfRelocSparcS390Info { name: "R_390_GOTPLT16", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        31 => { return ElfRelocSparcS390Info { name: "R_390_GOTPLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        32 => { return ElfRelocSparcS390Info { name: "R_390_GOTPLT64", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        33 => { return ElfRelocSparcS390Info { name: "R_390_GOTPLTENT", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        34 => { return ElfRelocSparcS390Info { name: "R_390_PLTOFF16", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        35 => { return ElfRelocSparcS390Info { name: "R_390_PLTOFF32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        36 => { return ElfRelocSparcS390Info { name: "R_390_PLTOFF64", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        37 => { return ElfRelocSparcS390Info { name: "R_390_TLS_LOAD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        38 => { return ElfRelocSparcS390Info { name: "R_390_TLS_GDCALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        39 => { return ElfRelocSparcS390Info { name: "R_390_TLS_LDCALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        40 => { return ElfRelocSparcS390Info { name: "R_390_TLS_GD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        41 => { return ElfRelocSparcS390Info { name: "R_390_TLS_GD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        42 => { return ElfRelocSparcS390Info { name: "R_390_TLS_GOTIE12", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        43 => { return ElfRelocSparcS390Info { name: "R_390_TLS_GOTIE32", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        44 => { return ElfRelocSparcS390Info { name: "R_390_TLS_GOTIE64", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        45 => { return ElfRelocSparcS390Info { name: "R_390_TLS_LDM32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        46 => { return ElfRelocSparcS390Info { name: "R_390_TLS_LDM64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        47 => { return ElfRelocSparcS390Info { name: "R_390_TLS_IE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        48 => { return ElfRelocSparcS390Info { name: "R_390_TLS_IE64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        49 => { return ElfRelocSparcS390Info { name: "R_390_TLS_IEENT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        50 => { return ElfRelocSparcS390Info { name: "R_390_TLS_LE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        51 => { return ElfRelocSparcS390Info { name: "R_390_TLS_LE64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        52 => { return ElfRelocSparcS390Info { name: "R_390_TLS_LDO32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        53 => { return ElfRelocSparcS390Info { name: "R_390_TLS_LDO64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        54 => { return ElfRelocSparcS390Info { name: "R_390_TLS_DTPMOD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        55 => { return ElfRelocSparcS390Info { name: "R_390_TLS_DTPOFF", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        56 => { return ElfRelocSparcS390Info { name: "R_390_TLS_TPOFF", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        57 => { return ElfRelocSparcS390Info { name: "R_390_20", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        58 => { return ElfRelocSparcS390Info { name: "R_390_GOT20", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        59 => { return ElfRelocSparcS390Info { name: "R_390_GOTPLT20", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        60 => { return ElfRelocSparcS390Info { name: "R_390_TLS_GOTIE20", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        61 => { return ElfRelocSparcS390Info { name: "R_390_IRELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocSparcS390Info { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `S390x`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameS390x(r_type: u32): string {
    return elfRelocInfoS390x(r_type).name;
}

/// Decode ELF relocation metadata for `Sparc64` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoSparc64(r_type: u32): ElfRelocSparcS390Info {
    match (r_type) {
        0 => { return ElfRelocSparcS390Info { name: "R_SPARC_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocSparcS390Info { name: "R_SPARC_8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocSparcS390Info { name: "R_SPARC_16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        3 => { return ElfRelocSparcS390Info { name: "R_SPARC_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocSparcS390Info { name: "R_SPARC_DISP8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocSparcS390Info { name: "R_SPARC_DISP16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocSparcS390Info { name: "R_SPARC_DISP32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        7 => { return ElfRelocSparcS390Info { name: "R_SPARC_WDISP30", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        8 => { return ElfRelocSparcS390Info { name: "R_SPARC_WDISP22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocSparcS390Info { name: "R_SPARC_HI22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        10 => { return ElfRelocSparcS390Info { name: "R_SPARC_22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        11 => { return ElfRelocSparcS390Info { name: "R_SPARC_13", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        12 => { return ElfRelocSparcS390Info { name: "R_SPARC_LO10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        13 => { return ElfRelocSparcS390Info { name: "R_SPARC_GOT10", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        14 => { return ElfRelocSparcS390Info { name: "R_SPARC_GOT13", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        15 => { return ElfRelocSparcS390Info { name: "R_SPARC_GOT22", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        16 => { return ElfRelocSparcS390Info { name: "R_SPARC_PC10", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        17 => { return ElfRelocSparcS390Info { name: "R_SPARC_PC22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        18 => { return ElfRelocSparcS390Info { name: "R_SPARC_WPLT30", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        19 => { return ElfRelocSparcS390Info { name: "R_SPARC_COPY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        20 => { return ElfRelocSparcS390Info { name: "R_SPARC_GLOB_DAT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        21 => { return ElfRelocSparcS390Info { name: "R_SPARC_JMP_SLOT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        22 => { return ElfRelocSparcS390Info { name: "R_SPARC_RELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        23 => { return ElfRelocSparcS390Info { name: "R_SPARC_UA32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        24 => { return ElfRelocSparcS390Info { name: "R_SPARC_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        25 => { return ElfRelocSparcS390Info { name: "R_SPARC_HIPLT22", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        26 => { return ElfRelocSparcS390Info { name: "R_SPARC_LOPLT10", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        27 => { return ElfRelocSparcS390Info { name: "R_SPARC_PCPLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        28 => { return ElfRelocSparcS390Info { name: "R_SPARC_PCPLT22", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        29 => { return ElfRelocSparcS390Info { name: "R_SPARC_PCPLT10", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        30 => { return ElfRelocSparcS390Info { name: "R_SPARC_10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        31 => { return ElfRelocSparcS390Info { name: "R_SPARC_11", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        32 => { return ElfRelocSparcS390Info { name: "R_SPARC_64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        33 => { return ElfRelocSparcS390Info { name: "R_SPARC_OLO10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        34 => { return ElfRelocSparcS390Info { name: "R_SPARC_HH22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        35 => { return ElfRelocSparcS390Info { name: "R_SPARC_HM10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        36 => { return ElfRelocSparcS390Info { name: "R_SPARC_LM22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        37 => { return ElfRelocSparcS390Info { name: "R_SPARC_PC_HH22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        38 => { return ElfRelocSparcS390Info { name: "R_SPARC_PC_HM10", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        39 => { return ElfRelocSparcS390Info { name: "R_SPARC_PC_LM22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        40 => { return ElfRelocSparcS390Info { name: "R_SPARC_WDISP16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        41 => { return ElfRelocSparcS390Info { name: "R_SPARC_WDISP19", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        42 => { return ElfRelocSparcS390Info { name: "R_SPARC_GLOB_JMP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        43 => { return ElfRelocSparcS390Info { name: "R_SPARC_7", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        44 => { return ElfRelocSparcS390Info { name: "R_SPARC_5", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        45 => { return ElfRelocSparcS390Info { name: "R_SPARC_6", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        46 => { return ElfRelocSparcS390Info { name: "R_SPARC_DISP64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        47 => { return ElfRelocSparcS390Info { name: "R_SPARC_PLT64", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        48 => { return ElfRelocSparcS390Info { name: "R_SPARC_HIX22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        49 => { return ElfRelocSparcS390Info { name: "R_SPARC_LOX10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        50 => { return ElfRelocSparcS390Info { name: "R_SPARC_H44", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        51 => { return ElfRelocSparcS390Info { name: "R_SPARC_M44", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        52 => { return ElfRelocSparcS390Info { name: "R_SPARC_L44", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        53 => { return ElfRelocSparcS390Info { name: "R_SPARC_REGISTER", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        54 => { return ElfRelocSparcS390Info { name: "R_SPARC_UA64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        55 => { return ElfRelocSparcS390Info { name: "R_SPARC_UA16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        56 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_GD_HI22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        57 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_GD_LO10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        58 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_GD_ADD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        59 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_GD_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        60 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_LDM_HI22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        61 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_LDM_LO10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        62 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_LDM_ADD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        63 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_LDM_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        64 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_LDO_HIX22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        65 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_LDO_LOX10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        66 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_LDO_ADD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        67 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_IE_HI22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        68 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_IE_LO10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        69 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_IE_LD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        70 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_IE_LDX", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        71 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_IE_ADD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        72 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_LE_HIX22", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        73 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_LE_LOX10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        74 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        75 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_DTPMOD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        76 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_DTPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        77 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_DTPOFF64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        78 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_TPOFF32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        79 => { return ElfRelocSparcS390Info { name: "R_SPARC_TLS_TPOFF64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        80 => { return ElfRelocSparcS390Info { name: "R_SPARC_GOTDATA_HIX22", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        81 => { return ElfRelocSparcS390Info { name: "R_SPARC_GOTDATA_LOX10", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        82 => { return ElfRelocSparcS390Info { name: "R_SPARC_GOTDATA_OP_HIX22", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        83 => { return ElfRelocSparcS390Info { name: "R_SPARC_GOTDATA_OP_LOX10", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        84 => { return ElfRelocSparcS390Info { name: "R_SPARC_GOTDATA_OP", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        85 => { return ElfRelocSparcS390Info { name: "R_SPARC_H34", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        86 => { return ElfRelocSparcS390Info { name: "R_SPARC_SIZE32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        87 => { return ElfRelocSparcS390Info { name: "R_SPARC_SIZE64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        88 => { return ElfRelocSparcS390Info { name: "R_SPARC_WDISP10", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        248 => { return ElfRelocSparcS390Info { name: "R_SPARC_JMP_IREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        249 => { return ElfRelocSparcS390Info { name: "R_SPARC_IRELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        250 => { return ElfRelocSparcS390Info { name: "R_SPARC_GNU_VTINHERIT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        251 => { return ElfRelocSparcS390Info { name: "R_SPARC_GNU_VTENTRY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        252 => { return ElfRelocSparcS390Info { name: "R_SPARC_REV32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocSparcS390Info { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Sparc64`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameSparc64(r_type: u32): string {
    return elfRelocInfoSparc64(r_type).name;
}

/// Decode ELF relocation metadata for `LoongArch64` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoLoongArch64(r_type: u32): ElfRelocSparcS390Info {
    match (r_type) {
        0 => { return ElfRelocSparcS390Info { name: "R_LARCH_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocSparcS390Info { name: "R_LARCH_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocSparcS390Info { name: "R_LARCH_64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        3 => { return ElfRelocSparcS390Info { name: "R_LARCH_RELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocSparcS390Info { name: "R_LARCH_COPY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocSparcS390Info { name: "R_LARCH_JUMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        6 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        7 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DTPMOD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        8 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DTPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        9 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DTPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        10 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_TPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        11 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_TPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        12 => { return ElfRelocSparcS390Info { name: "R_LARCH_IRELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        20 => { return ElfRelocSparcS390Info { name: "R_LARCH_MARK_LA", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        21 => { return ElfRelocSparcS390Info { name: "R_LARCH_MARK_PCREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        22 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_PUSH_PCREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        23 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_PUSH_ABSOLUTE", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        24 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_PUSH_DUP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        25 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_PUSH_GPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        26 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_PUSH_TLS_TPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        27 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_PUSH_TLS_GOT", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        28 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_PUSH_TLS_GD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        29 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_PUSH_PLT_PCREL", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        30 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_ASSERT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        31 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_NOT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        32 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_SUB", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        33 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_SL", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        34 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_SR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        35 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_ADD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        36 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_AND", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        37 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_IF_ELSE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        38 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_POP_32_S_10_5", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        39 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_POP_32_U_10_12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        40 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_POP_32_S_10_12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        41 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_POP_32_S_10_16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        42 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_POP_32_S_10_16_S2", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        43 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_POP_32_S_5_20", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        44 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_POP_32_S_0_5_10_16_S2", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        45 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_POP_32_S_0_10_10_16_S2", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        46 => { return ElfRelocSparcS390Info { name: "R_LARCH_SOP_POP_32_U", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        47 => { return ElfRelocSparcS390Info { name: "R_LARCH_ADD8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        48 => { return ElfRelocSparcS390Info { name: "R_LARCH_ADD16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        49 => { return ElfRelocSparcS390Info { name: "R_LARCH_ADD24", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: false, is_tls: false }; }
        50 => { return ElfRelocSparcS390Info { name: "R_LARCH_ADD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        51 => { return ElfRelocSparcS390Info { name: "R_LARCH_ADD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        52 => { return ElfRelocSparcS390Info { name: "R_LARCH_SUB8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        53 => { return ElfRelocSparcS390Info { name: "R_LARCH_SUB16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        54 => { return ElfRelocSparcS390Info { name: "R_LARCH_SUB24", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: false, is_tls: false }; }
        55 => { return ElfRelocSparcS390Info { name: "R_LARCH_SUB32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        56 => { return ElfRelocSparcS390Info { name: "R_LARCH_SUB64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        57 => { return ElfRelocSparcS390Info { name: "R_LARCH_GNU_VTINHERIT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        58 => { return ElfRelocSparcS390Info { name: "R_LARCH_GNU_VTENTRY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        64 => { return ElfRelocSparcS390Info { name: "R_LARCH_B16", kind: RelocationKind.Relative, encoding: RelocationEncoding.LoongArchBranch, size: 16, is_pc_rel: true, is_tls: false }; }
        65 => { return ElfRelocSparcS390Info { name: "R_LARCH_B21", kind: RelocationKind.Relative, encoding: RelocationEncoding.LoongArchBranch, size: 32, is_pc_rel: true, is_tls: false }; }
        66 => { return ElfRelocSparcS390Info { name: "R_LARCH_B26", kind: RelocationKind.Relative, encoding: RelocationEncoding.LoongArchBranch, size: 26, is_pc_rel: true, is_tls: false }; }
        67 => { return ElfRelocSparcS390Info { name: "R_LARCH_ABS_HI20", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        68 => { return ElfRelocSparcS390Info { name: "R_LARCH_ABS_LO12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        69 => { return ElfRelocSparcS390Info { name: "R_LARCH_ABS64_LO20", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        70 => { return ElfRelocSparcS390Info { name: "R_LARCH_ABS64_HI12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        71 => { return ElfRelocSparcS390Info { name: "R_LARCH_PCALA_HI20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        72 => { return ElfRelocSparcS390Info { name: "R_LARCH_PCALA_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        73 => { return ElfRelocSparcS390Info { name: "R_LARCH_PCALA64_LO20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        74 => { return ElfRelocSparcS390Info { name: "R_LARCH_PCALA64_HI12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        75 => { return ElfRelocSparcS390Info { name: "R_LARCH_GOT_PC_HI20", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        76 => { return ElfRelocSparcS390Info { name: "R_LARCH_GOT_PC_LO12", kind: RelocationKind.GotRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        77 => { return ElfRelocSparcS390Info { name: "R_LARCH_GOT64_PC_LO20", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        78 => { return ElfRelocSparcS390Info { name: "R_LARCH_GOT64_PC_HI12", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        79 => { return ElfRelocSparcS390Info { name: "R_LARCH_GOT_HI20", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        80 => { return ElfRelocSparcS390Info { name: "R_LARCH_GOT_LO12", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        81 => { return ElfRelocSparcS390Info { name: "R_LARCH_GOT64_LO20", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        82 => { return ElfRelocSparcS390Info { name: "R_LARCH_GOT64_HI12", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        83 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LE_HI20", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        84 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LE_LO12", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        85 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LE64_LO20", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        86 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LE64_HI12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        87 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_IE_PC_HI20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        88 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_IE_PC_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        89 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_IE64_PC_LO20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        90 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_IE64_PC_HI12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        91 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_IE_HI20", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        92 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_IE_LO12", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        93 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_IE64_LO20", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        94 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_IE64_HI12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        95 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LD_PC_HI20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        96 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LD_HI20", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        97 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_GD_PC_HI20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        98 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_GD_HI20", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        99 => { return ElfRelocSparcS390Info { name: "R_LARCH_32_PCREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        100 => { return ElfRelocSparcS390Info { name: "R_LARCH_RELAX", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        101 => { return ElfRelocSparcS390Info { name: "R_LARCH_DELETE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        102 => { return ElfRelocSparcS390Info { name: "R_LARCH_ALIGN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        103 => { return ElfRelocSparcS390Info { name: "R_LARCH_PCREL20_S2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        104 => { return ElfRelocSparcS390Info { name: "R_LARCH_CFA", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        105 => { return ElfRelocSparcS390Info { name: "R_LARCH_ADD6", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        106 => { return ElfRelocSparcS390Info { name: "R_LARCH_SUB6", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        107 => { return ElfRelocSparcS390Info { name: "R_LARCH_ADD_ULEB128", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        108 => { return ElfRelocSparcS390Info { name: "R_LARCH_SUB_ULEB128", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        109 => { return ElfRelocSparcS390Info { name: "R_LARCH_64_PCREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        110 => { return ElfRelocSparcS390Info { name: "R_LARCH_CALL36", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        111 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC_PC_HI20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        112 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC_PC_LO12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        113 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC64_PC_LO20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        114 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC64_PC_HI12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        115 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC_HI20", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        116 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC_LO12", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        117 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC64_LO20", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        118 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC64_HI12", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        119 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC_LD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        120 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        121 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LE_HI20_R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        122 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LE_ADD_R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        123 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LE_LO12_R", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        124 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_LD_PCREL20_S2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        125 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_GD_PCREL20_S2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        126 => { return ElfRelocSparcS390Info { name: "R_LARCH_TLS_DESC_PCREL20_S2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        _ => { return ElfRelocSparcS390Info { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `LoongArch64`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameLoongArch64(r_type: u32): string {
    return elfRelocInfoLoongArch64(r_type).name;
}

/// Decode ELF relocation metadata for `Hexagon` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoHexagon(r_type: u32): ElfRelocSparcS390Info {
    match (r_type) {
        6 => { return ElfRelocSparcS390Info { name: "R_HEX_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        _ => { return ElfRelocSparcS390Info { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Hexagon`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameHexagon(r_type: u32): string {
    return elfRelocInfoHexagon(r_type).name;
}
