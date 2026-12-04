// Source: crates.io/object (https://github.com/gimli-rs/object)
// Complete COFF/PE relocation metadata, machine/subsystem/debug-type
// name formatters, and base relocation decoders mirroring `object::read::{coff,pe}`.

import { RelocationEncoding, RelocationKind } from "../common.cp";

const FEATURE_OBJECT_COFF_RELOC: bool = true;

/// Decoded COFF relocation metadata descriptor.
@cfg(FEATURE_OBJECT_COFF_RELOC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct CoffRelocInfo {
    /// Canonical `IMAGE_REL_*` constant name.
    pub name: string = "IMAGE_REL_UNKNOWN",
    /// High-level relocation kind.
    pub kind: RelocationKind = RelocationKind.Unknown,
    /// Encoding variant.
    pub encoding: RelocationEncoding = RelocationEncoding.Generic,
    /// Bit width of the relocation site.
    pub size: u8 = 0,
}

/// Decode COFF relocation metadata for `I386` relocation type `typ`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn coffRelocInfoI386(typ: u16): CoffRelocInfo {
    match (typ) {
        0 => { return CoffRelocInfo { name: "IMAGE_REL_I386_ABSOLUTE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8 }; }
        1 => { return CoffRelocInfo { name: "IMAGE_REL_I386_DIR16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16 }; }
        2 => { return CoffRelocInfo { name: "IMAGE_REL_I386_REL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16 }; }
        6 => { return CoffRelocInfo { name: "IMAGE_REL_I386_DIR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        7 => { return CoffRelocInfo { name: "IMAGE_REL_I386_DIR32NB", kind: RelocationKind.ImageOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        9 => { return CoffRelocInfo { name: "IMAGE_REL_I386_SEG12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8 }; }
        10 => { return CoffRelocInfo { name: "IMAGE_REL_I386_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 8 }; }
        11 => { return CoffRelocInfo { name: "IMAGE_REL_I386_SECREL", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 8 }; }
        12 => { return CoffRelocInfo { name: "IMAGE_REL_I386_TOKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8 }; }
        13 => { return CoffRelocInfo { name: "IMAGE_REL_I386_SECREL7", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 8 }; }
        20 => { return CoffRelocInfo { name: "IMAGE_REL_I386_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        _ => { return CoffRelocInfo { name: "IMAGE_REL_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0 }; }
    }
}

/// Decode COFF relocation metadata for `Mips` relocation type `typ`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn coffRelocInfoMips(typ: u16): CoffRelocInfo {
    match (typ) {
        0 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_ABSOLUTE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        1 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_REFHALF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        2 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_REFWORD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        3 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_JMPADDR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        4 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_REFHI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        5 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_REFLO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        6 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_GPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        7 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_LITERAL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        10 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 32 }; }
        11 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_SECREL", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        12 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_SECRELLO", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        13 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_SECRELHI", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        14 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_TOKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        16 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_JMPADDR16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16 }; }
        34 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_REFWORDNB", kind: RelocationKind.ImageOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        37 => { return CoffRelocInfo { name: "IMAGE_REL_MIPS_PAIR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        _ => { return CoffRelocInfo { name: "IMAGE_REL_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0 }; }
    }
}

/// Decode COFF relocation metadata for `Ppc` relocation type `typ`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn coffRelocInfoPpc(typ: u16): CoffRelocInfo {
    match (typ) {
        0 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_ABSOLUTE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        1 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_ADDR64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        2 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_ADDR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        3 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_ADDR24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24 }; }
        4 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_ADDR16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16 }; }
        5 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_ADDR14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        6 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_REL24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24 }; }
        7 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_REL14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        8 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_TOCREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16 }; }
        9 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_TOCREL14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        10 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_ADDR32NB", kind: RelocationKind.ImageOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        11 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_SECREL", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        12 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 32 }; }
        13 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_IFGLUE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        14 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_IMGLUE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        15 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_SECREL16", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 16 }; }
        16 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_REFHI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        17 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_REFLO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        18 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_PAIR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        19 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_SECRELLO", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        20 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_SECRELHI", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        21 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_GPREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        22 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_TOKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        255 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_TYPEMASK", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        256 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_NEG", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        512 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_BRTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        1024 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_BRNTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        2048 => { return CoffRelocInfo { name: "IMAGE_REL_PPC_TOCDEFN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        _ => { return CoffRelocInfo { name: "IMAGE_REL_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0 }; }
    }
}

/// Decode COFF relocation metadata for `Sh3` relocation type `typ`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn coffRelocInfoSh3(typ: u16): CoffRelocInfo {
    match (typ) {
        0 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_ABSOLUTE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        1 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_DIRECT16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16 }; }
        2 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_DIRECT32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        3 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_DIRECT8", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8 }; }
        4 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_DIRECT8_WORD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8 }; }
        5 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_DIRECT8_LONG", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8 }; }
        6 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_DIRECT4", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        7 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_DIRECT4_WORD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        8 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_DIRECT4_LONG", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        9 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_PCREL8_WORD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8 }; }
        10 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_PCREL8_LONG", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 8 }; }
        11 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_PCREL12_WORD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        12 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_STARTOF_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 32 }; }
        13 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_SIZEOF_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 32 }; }
        14 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 32 }; }
        15 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_SECREL", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        16 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_DIRECT32_NB", kind: RelocationKind.ImageOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        17 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_GPREL4_LONG", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        18 => { return CoffRelocInfo { name: "IMAGE_REL_SH3_TOKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        _ => { return CoffRelocInfo { name: "IMAGE_REL_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0 }; }
    }
}

/// Decode COFF relocation metadata for `Arm` relocation type `typ`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn coffRelocInfoArm(typ: u16): CoffRelocInfo {
    match (typ) {
        0 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_ABSOLUTE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        1 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_ADDR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        2 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_ADDR32NB", kind: RelocationKind.ImageOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        3 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_BRANCH24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24 }; }
        4 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_BRANCH11", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        5 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_TOKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        6 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_GPREL12", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        7 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_GPREL7", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        8 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_BLX24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24 }; }
        9 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_BLX11", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        10 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        14 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 32 }; }
        15 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_SECREL", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        16 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_MOV32A", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        17 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_MOV32T", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        18 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_BRANCH20T", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        20 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_BRANCH24T", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24 }; }
        21 => { return CoffRelocInfo { name: "IMAGE_REL_ARM_BLX23T", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        _ => { return CoffRelocInfo { name: "IMAGE_REL_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0 }; }
    }
}

/// Decode COFF relocation metadata for `Arm64` relocation type `typ`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn coffRelocInfoArm64(typ: u16): CoffRelocInfo {
    match (typ) {
        0 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_ABSOLUTE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        1 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_ADDR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        2 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_ADDR32NB", kind: RelocationKind.ImageOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        3 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_BRANCH26", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        4 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_PAGEBASE_REL21", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        5 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_REL21", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        6 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_PAGEOFFSET_12A", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        7 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_PAGEOFFSET_12L", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        8 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_SECREL", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        9 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_SECREL_LOW12A", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        10 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_SECREL_HIGH12A", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        11 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_SECREL_LOW12L", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        12 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_TOKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        13 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 64 }; }
        14 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_ADDR64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        15 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_BRANCH19", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        16 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_BRANCH14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        17 => { return CoffRelocInfo { name: "IMAGE_REL_ARM64_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        _ => { return CoffRelocInfo { name: "IMAGE_REL_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0 }; }
    }
}

/// Decode COFF relocation metadata for `Amd64` relocation type `typ`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn coffRelocInfoAmd64(typ: u16): CoffRelocInfo {
    match (typ) {
        0 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_ABSOLUTE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        1 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_ADDR64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        2 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_ADDR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        3 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_ADDR32NB", kind: RelocationKind.ImageOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        4 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        5 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_REL32_1", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        6 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_REL32_2", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        7 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_REL32_3", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        8 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_REL32_4", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        9 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_REL32_5", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        10 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 64 }; }
        11 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_SECREL", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        12 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_SECREL7", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        13 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_TOKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        14 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_SREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        15 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_PAIR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        16 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_SSPAN32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        17 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_EHANDLER", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        18 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_IMPORT_BR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        19 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_IMPORT_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        20 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_CFG_BR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        21 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_CFG_BR_REX", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        22 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_CFG_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        23 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_INDIR_BR", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        24 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_INDIR_BR_REX", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        25 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_INDIR_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        32 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_INDIR_BR_SWITCHTABLE_FIRST", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        47 => { return CoffRelocInfo { name: "IMAGE_REL_AMD64_INDIR_BR_SWITCHTABLE_LAST", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        _ => { return CoffRelocInfo { name: "IMAGE_REL_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0 }; }
    }
}

/// Decode COFF relocation metadata for `Ia64` relocation type `typ`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn coffRelocInfoIa64(typ: u16): CoffRelocInfo {
    match (typ) {
        0 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_ABSOLUTE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        1 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_IMM14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        2 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_IMM22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        3 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_IMM64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        4 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_DIR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        5 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_DIR64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        6 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_PCREL21B", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        7 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_PCREL21M", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        8 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_PCREL21F", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        9 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_GPREL22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        10 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_LTOFF22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        11 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 64 }; }
        12 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_SECREL22", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        13 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_SECREL64I", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        14 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_SECREL32", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        16 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_DIR32NB", kind: RelocationKind.ImageOffset, encoding: RelocationEncoding.Generic, size: 64 }; }
        17 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_SREL14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        18 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_SREL22", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        19 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_SREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        20 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_UREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        21 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_PCREL60X", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        22 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_PCREL60B", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        23 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_PCREL60F", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        24 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_PCREL60I", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        25 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_PCREL60M", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        26 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_IMMGPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        27 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_TOKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        28 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_GPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        31 => { return CoffRelocInfo { name: "IMAGE_REL_IA64_ADDEND", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64 }; }
        _ => { return CoffRelocInfo { name: "IMAGE_REL_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0 }; }
    }
}

/// Decode COFF relocation metadata for `Ebc` relocation type `typ`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn coffRelocInfoEbc(typ: u16): CoffRelocInfo {
    match (typ) {
        0 => { return CoffRelocInfo { name: "IMAGE_REL_EBC_ABSOLUTE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        1 => { return CoffRelocInfo { name: "IMAGE_REL_EBC_ADDR32NB", kind: RelocationKind.ImageOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        2 => { return CoffRelocInfo { name: "IMAGE_REL_EBC_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32 }; }
        3 => { return CoffRelocInfo { name: "IMAGE_REL_EBC_SECTION", kind: RelocationKind.SectionIndex, encoding: RelocationEncoding.Generic, size: 32 }; }
        4 => { return CoffRelocInfo { name: "IMAGE_REL_EBC_SECREL", kind: RelocationKind.SectionOffset, encoding: RelocationEncoding.Generic, size: 32 }; }
        _ => { return CoffRelocInfo { name: "IMAGE_REL_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0 }; }
    }
}

/// Return the canonical `IMAGE_FILE_MACHINE_*` name for `machine`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn peMachineName(val: u16): string {
    match (val) {
        0 => { return "IMAGE_FILE_MACHINE_UNKNOWN"; }
        1 => { return "IMAGE_FILE_MACHINE_TARGET_HOST"; }
        332 => { return "IMAGE_FILE_MACHINE_I386"; }
        354 => { return "IMAGE_FILE_MACHINE_R3000"; }
        358 => { return "IMAGE_FILE_MACHINE_R4000"; }
        360 => { return "IMAGE_FILE_MACHINE_R10000"; }
        361 => { return "IMAGE_FILE_MACHINE_WCEMIPSV2"; }
        388 => { return "IMAGE_FILE_MACHINE_ALPHA"; }
        418 => { return "IMAGE_FILE_MACHINE_SH3"; }
        419 => { return "IMAGE_FILE_MACHINE_SH3DSP"; }
        420 => { return "IMAGE_FILE_MACHINE_SH3E"; }
        422 => { return "IMAGE_FILE_MACHINE_SH4"; }
        424 => { return "IMAGE_FILE_MACHINE_SH5"; }
        448 => { return "IMAGE_FILE_MACHINE_ARM"; }
        450 => { return "IMAGE_FILE_MACHINE_THUMB"; }
        452 => { return "IMAGE_FILE_MACHINE_ARMNT"; }
        467 => { return "IMAGE_FILE_MACHINE_AM33"; }
        496 => { return "IMAGE_FILE_MACHINE_POWERPC"; }
        497 => { return "IMAGE_FILE_MACHINE_POWERPCFP"; }
        498 => { return "IMAGE_FILE_MACHINE_POWERPCBE"; }
        512 => { return "IMAGE_FILE_MACHINE_IA64"; }
        614 => { return "IMAGE_FILE_MACHINE_MIPS16"; }
        644 => { return "IMAGE_FILE_MACHINE_ALPHA64"; }
        870 => { return "IMAGE_FILE_MACHINE_MIPSFPU"; }
        1126 => { return "IMAGE_FILE_MACHINE_MIPSFPU16"; }
        1312 => { return "IMAGE_FILE_MACHINE_TRICORE"; }
        3311 => { return "IMAGE_FILE_MACHINE_CEF"; }
        3772 => { return "IMAGE_FILE_MACHINE_EBC"; }
        34404 => { return "IMAGE_FILE_MACHINE_AMD64"; }
        36929 => { return "IMAGE_FILE_MACHINE_M32R"; }
        43620 => { return "IMAGE_FILE_MACHINE_ARM64"; }
        42561 => { return "IMAGE_FILE_MACHINE_ARM64EC"; }
        49390 => { return "IMAGE_FILE_MACHINE_CEE"; }
        20530 => { return "IMAGE_FILE_MACHINE_RISCV32"; }
        20580 => { return "IMAGE_FILE_MACHINE_RISCV64"; }
        20776 => { return "IMAGE_FILE_MACHINE_RISCV128"; }
        42574 => { return "IMAGE_FILE_MACHINE_ARM64X"; }
        14948 => { return "IMAGE_FILE_MACHINE_CHPE_X86"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical `IMAGE_SUBSYSTEM_*` name for `subsystem`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn peSubsystemName(val: u16): string {
    match (val) {
        0 => { return "IMAGE_SUBSYSTEM_UNKNOWN"; }
        1 => { return "IMAGE_SUBSYSTEM_NATIVE"; }
        2 => { return "IMAGE_SUBSYSTEM_WINDOWS_GUI"; }
        3 => { return "IMAGE_SUBSYSTEM_WINDOWS_CUI"; }
        5 => { return "IMAGE_SUBSYSTEM_OS2_CUI"; }
        7 => { return "IMAGE_SUBSYSTEM_POSIX_CUI"; }
        8 => { return "IMAGE_SUBSYSTEM_NATIVE_WINDOWS"; }
        9 => { return "IMAGE_SUBSYSTEM_WINDOWS_CE_GUI"; }
        10 => { return "IMAGE_SUBSYSTEM_EFI_APPLICATION"; }
        11 => { return "IMAGE_SUBSYSTEM_EFI_BOOT_SERVICE_DRIVER"; }
        12 => { return "IMAGE_SUBSYSTEM_EFI_RUNTIME_DRIVER"; }
        13 => { return "IMAGE_SUBSYSTEM_EFI_ROM"; }
        14 => { return "IMAGE_SUBSYSTEM_XBOX"; }
        16 => { return "IMAGE_SUBSYSTEM_WINDOWS_BOOT_APPLICATION"; }
        17 => { return "IMAGE_SUBSYSTEM_XBOX_CODE_CATALOG"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical `IMAGE_DEBUG_TYPE_*` name for `debug_type`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn peDebugTypeName(val: u32): string {
    match (val) {
        0 => { return "IMAGE_DEBUG_TYPE_UNKNOWN"; }
        1 => { return "IMAGE_DEBUG_TYPE_COFF"; }
        2 => { return "IMAGE_DEBUG_TYPE_CODEVIEW"; }
        3 => { return "IMAGE_DEBUG_TYPE_FPO"; }
        4 => { return "IMAGE_DEBUG_TYPE_MISC"; }
        5 => { return "IMAGE_DEBUG_TYPE_EXCEPTION"; }
        6 => { return "IMAGE_DEBUG_TYPE_FIXUP"; }
        7 => { return "IMAGE_DEBUG_TYPE_OMAP_TO_SRC"; }
        8 => { return "IMAGE_DEBUG_TYPE_OMAP_FROM_SRC"; }
        9 => { return "IMAGE_DEBUG_TYPE_BORLAND"; }
        10 => { return "IMAGE_DEBUG_TYPE_RESERVED10"; }
        11 => { return "IMAGE_DEBUG_TYPE_CLSID"; }
        12 => { return "IMAGE_DEBUG_TYPE_VC_FEATURE"; }
        13 => { return "IMAGE_DEBUG_TYPE_POGO"; }
        14 => { return "IMAGE_DEBUG_TYPE_ILTCG"; }
        15 => { return "IMAGE_DEBUG_TYPE_MPX"; }
        16 => { return "IMAGE_DEBUG_TYPE_REPRO"; }
        _ => { return "UNKNOWN"; }
    }
}

/// Return the canonical `IMAGE_REL_BASED_*` name for `reloc_type`.
@cfg(FEATURE_OBJECT_COFF_RELOC)
pub fn peBaseRelocName(val: u16): string {
    match (val) {
        0 => { return "IMAGE_REL_BASED_ABSOLUTE"; }
        1 => { return "IMAGE_REL_BASED_HIGH"; }
        2 => { return "IMAGE_REL_BASED_LOW"; }
        3 => { return "IMAGE_REL_BASED_HIGHLOW"; }
        4 => { return "IMAGE_REL_BASED_HIGHADJ"; }
        5 => { return "IMAGE_REL_BASED_MACHINE_SPECIFIC_5"; }
        6 => { return "IMAGE_REL_BASED_RESERVED"; }
        7 => { return "IMAGE_REL_BASED_MACHINE_SPECIFIC_7"; }
        8 => { return "IMAGE_REL_BASED_MACHINE_SPECIFIC_8"; }
        9 => { return "IMAGE_REL_BASED_MACHINE_SPECIFIC_9"; }
        10 => { return "IMAGE_REL_BASED_DIR64"; }
        _ => { return "UNKNOWN"; }
    }
}
