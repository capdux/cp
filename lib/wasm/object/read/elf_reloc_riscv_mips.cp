// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF architecture relocation metadata & name decoders (Riscv64, Mips, PowerPc, PowerPc64)
// mirroring `object::read::elf::relocation`.

import { RelocationEncoding, RelocationKind } from "../common.cp";

const FEATURE_OBJECT_ELF_RELOC: bool = true;

/// Decoded ELF relocation descriptor for a specific architecture and `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRelocRiscvMipsInfo {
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

/// Decode ELF relocation metadata for `Riscv64` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoRiscv64(r_type: u32): ElfRelocRiscvMipsInfo {
    match (r_type) {
        0 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        3 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_RELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        4 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_COPY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_JUMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        6 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        7 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLS_DTPMOD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        8 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLS_DTPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        9 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLS_DTPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        10 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLS_TPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        11 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLS_TPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        12 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLSDESC", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        16 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_BRANCH", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        17 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_JAL", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        18 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        19 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_CALL_PLT", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        20 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_GOT_HI20", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        21 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLS_GOT_HI20", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        22 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLS_GD_HI20", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        23 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_PCREL_HI20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        24 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_PCREL_LO12_I", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        25 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_PCREL_LO12_S", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        26 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_HI20", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        27 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_LO12_I", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        28 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_LO12_S", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        29 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TPREL_HI20", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        30 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TPREL_LO12_I", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        31 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TPREL_LO12_S", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        32 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TPREL_ADD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        33 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_ADD8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        34 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_ADD16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        35 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_ADD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        36 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_ADD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        37 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SUB8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        38 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SUB16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        39 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SUB32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        40 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SUB64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        41 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_GOT32_PCREL", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        43 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_ALIGN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        44 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_RVC_BRANCH", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        45 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_RVC_JUMP", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        46 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_RVC_LUI", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        47 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_GPREL_I", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        48 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_GPREL_S", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        49 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TPREL_I", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        50 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TPREL_S", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        51 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_RELAX", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        52 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SUB6", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        53 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SET6", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        54 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SET8", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        55 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SET16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        56 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SET32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        57 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_32_PCREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        58 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_IRELATIVE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        59 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        60 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SET_ULEB128", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        61 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_SUB_ULEB128", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 8, is_pc_rel: false, is_tls: false }; }
        62 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLSDESC_HI20", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        63 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLSDESC_LOAD_LO12", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        64 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLSDESC_ADD_LO12", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        65 => { return ElfRelocRiscvMipsInfo { name: "R_RISCV_TLSDESC_CALL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        _ => { return ElfRelocRiscvMipsInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Riscv64`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameRiscv64(r_type: u32): string {
    return elfRelocInfoRiscv64(r_type).name;
}

/// Decode ELF relocation metadata for `Mips` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoMips(r_type: u32): ElfRelocRiscvMipsInfo {
    match (r_type) {
        0 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_NONE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: false, is_tls: false }; }
        1 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        2 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        3 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        4 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_26", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 26, is_pc_rel: false, is_tls: false }; }
        5 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_HI16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        6 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_LO16", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        7 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_GPREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        8 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_LITERAL", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        9 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_GOT16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        10 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_PC16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        11 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_CALL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        12 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_GPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        16 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_SHIFT5", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        17 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_SHIFT6", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        18 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: false }; }
        19 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_GOT_DISP", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        20 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_GOT_PAGE", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        21 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_GOT_OFST", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        22 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_GOT_HI16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        23 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_GOT_LO16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: false, is_tls: false }; }
        24 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_SUB", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        25 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_INSERT_A", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        26 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_INSERT_B", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        27 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_DELETE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        28 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_HIGHER", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        29 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_HIGHEST", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        30 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_CALL_HI16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        31 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_CALL_LO16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        32 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_SCN_DISP", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        33 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_REL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        34 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_ADD_IMMEDIATE", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        35 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_PJUMP", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        36 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_RELGOT", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        37 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_JALR", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        38 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_DTPMOD32", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        39 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_DTPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        40 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_DTPMOD64", kind: RelocationKind.Absolute, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: false, is_tls: true }; }
        41 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_DTPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        42 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_GD", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        43 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_LDM", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: true }; }
        44 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_DTPREL_HI16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        45 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_DTPREL_LO16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        46 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_GOTTPREL", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        47 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_TPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        48 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_TPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        49 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_TPREL_HI16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        50 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_TLS_TPREL_LO16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        51 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_GLOB_DAT", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        126 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_COPY", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: false, is_tls: false }; }
        127 => { return ElfRelocRiscvMipsInfo { name: "R_MIPS_JUMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        _ => { return ElfRelocRiscvMipsInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `Mips`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNameMips(r_type: u32): string {
    return elfRelocInfoMips(r_type).name;
}

/// Decode ELF relocation metadata for `PowerPc` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoPowerPc(r_type: u32): ElfRelocRiscvMipsInfo {
    match (r_type) {
        0 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_NONE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 0, is_pc_rel: true, is_tls: false }; }
        1 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_ADDR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        2 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_ADDR24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: true, is_tls: false }; }
        3 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_ADDR16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        4 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_ADDR16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        5 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_ADDR16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        6 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_ADDR16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        7 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_ADDR14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        8 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_ADDR14_BRTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        9 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_ADDR14_BRNTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        10 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_REL24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: true, is_tls: false }; }
        11 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_REL14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        12 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_REL14_BRTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        13 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_REL14_BRNTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        14 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        15 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT16_LO", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        16 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        17 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        18 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_PLTREL24", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: true, is_tls: false }; }
        19 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_COPY", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        20 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GLOB_DAT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        21 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_JMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        22 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_RELATIVE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        23 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_LOCAL24PC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 24, is_pc_rel: true, is_tls: false }; }
        24 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_UADDR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        25 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_UADDR16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        26 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        27 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        28 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_PLTREL32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        29 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_PLT16_LO", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        30 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_PLT16_HI", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        31 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_PLT16_HA", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        32 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_SDAREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        33 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_SECTOFF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        34 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_SECTOFF_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        35 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_SECTOFF_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        36 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_SECTOFF_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        67 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_TLS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        68 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DTPMOD32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        69 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_TPREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        70 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_TPREL16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        71 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_TPREL16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        72 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_TPREL16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        73 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_TPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        74 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DTPREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        75 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DTPREL16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        76 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DTPREL16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        77 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DTPREL16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        78 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DTPREL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        79 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TLSGD16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        80 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TLSGD16_LO", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        81 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TLSGD16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        82 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TLSGD16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        83 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TLSLD16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        84 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TLSLD16_LO", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        85 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TLSLD16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        86 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TLSLD16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: true }; }
        87 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TPREL16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        88 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TPREL16_LO", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        89 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TPREL16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        90 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_TPREL16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        91 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_DTPREL16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        92 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_DTPREL16_LO", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        93 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_DTPREL16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        94 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_GOT_DTPREL16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        95 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_TLSGD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        96 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_TLSLD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        101 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_NADDR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        102 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_NADDR16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        103 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_NADDR16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        104 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_NADDR16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        105 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_NADDR16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        106 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_SDAI16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        107 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_SDA2I16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        108 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_SDA2REL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        109 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_SDA21", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        110 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_MRKREF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        111 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_RELSEC16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        112 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_RELST_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        113 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_RELST_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        114 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_RELST_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        115 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_BIT_FLD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: true }; }
        116 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_EMB_RELSDA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        180 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DIAB_SDA21_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        181 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DIAB_SDA21_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        182 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DIAB_SDA21_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        183 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DIAB_RELSDA_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        184 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DIAB_RELSDA_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        185 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_DIAB_RELSDA_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        248 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_IRELATIVE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 32, is_pc_rel: true, is_tls: false }; }
        249 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_REL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        250 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_REL16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        251 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_REL16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        252 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_REL16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        255 => { return ElfRelocRiscvMipsInfo { name: "R_PPC_TOC16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 16, is_pc_rel: true, is_tls: false }; }
        _ => { return ElfRelocRiscvMipsInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `PowerPc`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNamePowerPc(r_type: u32): string {
    return elfRelocInfoPowerPc(r_type).name;
}

/// Decode ELF relocation metadata for `PowerPc64` `r_type`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocInfoPowerPc64(r_type: u32): ElfRelocRiscvMipsInfo {
    match (r_type) {
        0 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_NONE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        1 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        2 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        3 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        4 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        5 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        6 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        7 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        8 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR14_BRTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        9 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR14_BRNTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        10 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL24", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        11 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL14", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        12 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL14_BRTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        13 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL14_BRNTAKEN", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        14 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        15 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT16_LO", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        16 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        17 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        19 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_COPY", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        20 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GLOB_DAT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        21 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_JMP_SLOT", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        22 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_RELATIVE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        24 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_UADDR32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        25 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_UADDR16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        26 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL32", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        27 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLT32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        28 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLTREL32", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        29 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLT16_LO", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        30 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLT16_HI", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        31 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLT16_HA", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        33 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_SECTOFF", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        34 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_SECTOFF_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        35 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_SECTOFF_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        36 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_SECTOFF_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        37 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR30", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        38 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        39 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_HIGHER", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        40 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_HIGHERA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        41 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_HIGHEST", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        42 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_HIGHESTA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        43 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_UADDR64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        44 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        45 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLT64", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        46 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLTREL64", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        47 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TOC16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        48 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TOC16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        49 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TOC16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        50 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TOC16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        51 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TOC", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        52 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLTGOT16", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        53 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLTGOT16_LO", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        54 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLTGOT16_HI", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        55 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLTGOT16_HA", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        56 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        57 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_LO_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        58 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT16_DS", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        59 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT16_LO_DS", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        60 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLT16_LO_DS", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        61 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_SECTOFF_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        62 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_SECTOFF_LO_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        63 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TOC16_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        64 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TOC16_LO_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        65 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLTGOT16_DS", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        66 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_PLTGOT16_LO_DS", kind: RelocationKind.PltRelative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        67 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TLS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        68 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPMOD64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        69 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        70 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        71 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        72 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        73 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        74 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        75 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        76 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        77 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        78 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL64", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        79 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TLSGD16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        80 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TLSGD16_LO", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        81 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TLSGD16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        82 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TLSGD16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        83 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TLSLD16", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        84 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TLSLD16_LO", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        85 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TLSLD16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        86 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TLSLD16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        87 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TPREL16_DS", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        88 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TPREL16_LO_DS", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        89 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TPREL16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        90 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_TPREL16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        91 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_DTPREL16_DS", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        92 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_DTPREL16_LO_DS", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        93 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_DTPREL16_HI", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        94 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_GOT_DTPREL16_HA", kind: RelocationKind.Got, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        95 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        96 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_LO_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        97 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_HIGHER", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        98 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_HIGHERA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        99 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_HIGHEST", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        100 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_HIGHESTA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        101 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        102 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_LO_DS", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        103 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_HIGHER", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        104 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_HIGHERA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        105 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_HIGHEST", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        106 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_HIGHESTA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        107 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TLSGD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        108 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TLSLD", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: true }; }
        109 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TOCSAVE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        110 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_HIGH", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        111 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_ADDR16_HIGHA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        112 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_HIGH", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        113 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_TPREL16_HIGHA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        114 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_HIGH", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        115 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_DTPREL16_HIGHA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        247 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_JMP_IREL", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        248 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_IRELATIVE", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        249 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL16", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        250 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL16_LO", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        251 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL16_HI", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        252 => { return ElfRelocRiscvMipsInfo { name: "R_PPC64_REL16_HA", kind: RelocationKind.Relative, encoding: RelocationEncoding.Generic, size: 64, is_pc_rel: true, is_tls: false }; }
        _ => { return ElfRelocRiscvMipsInfo { name: "R_UNKNOWN", kind: RelocationKind.Unknown, encoding: RelocationEncoding.Unknown, size: 0, is_pc_rel: false, is_tls: false }; }
    }
}

/// Return the canonical ELF `R_*` relocation name for `PowerPc64`.
@cfg(FEATURE_OBJECT_ELF_RELOC)
pub fn elfRelocNamePowerPc64(r_type: u32): string {
    return elfRelocInfoPowerPc64(r_type).name;
}
