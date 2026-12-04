// Source: crates.io/object (https://github.com/gimli-rs/object)
// AIX XCOFF32/XCOFF64 binary object writer mirroring `object::write::xcoff`.

import { Endianness, SectionKindTag } from "../common.cp";
import {
    MAGIC_32,
    MAGIC_64,
    STYP_TEXT,
    STYP_DATA,
    STYP_BSS,
    STYP_TDATA,
    STYP_TBSS,
    STYP_DWARF,
} from "../xcoff.cp";
import { alignUp } from "../read/mod.cp";
import { SliceWriter, WriteObjError, WriteSectionSpec } from "./mod.cp";

const FEATURE_OBJECT_WRITE_XCOFF: bool = true;

/// Derive XCOFF `s_flags` (`STYP_*`) from a `WriteSectionSpec`.
@cfg(FEATURE_OBJECT_WRITE_XCOFF)
pub fn xcoffSectionFlags(spec: WriteSectionSpec): u32 {
    match (spec.kind.tag) {
        SectionKindTag.Text => { return STYP_TEXT; }
        SectionKindTag.Data => { return STYP_DATA; }
        SectionKindTag.ReadOnlyData => { return STYP_TEXT; }
        SectionKindTag.UninitializedData => { return STYP_BSS; }
        SectionKindTag.Tls => { return STYP_TDATA; }
        SectionKindTag.UninitializedTls => { return STYP_TBSS; }
        SectionKindTag.Debug => { return STYP_DWARF; }
        _ => { return STYP_DATA; }
    }
}

/// Parameters for writing an XCOFF32/64 section header.
@cfg(FEATURE_OBJECT_WRITE_XCOFF)
@[derive(Clone, Copy, Debug)]
pub struct XcoffWriteSectionHeader {
    /// 8-byte NUL-padded section name.
    pub s_name: [8]u8,
    /// Physical address.
    pub s_paddr: u64 = 0,
    /// Virtual address.
    pub s_vaddr: u64 = 0,
    /// Section size in bytes.
    pub s_size: u64 = 0,
    /// File offset of raw data.
    pub s_scnptr: u64 = 0,
    /// File offset of relocations.
    pub s_relptr: u64 = 0,
    /// Number of relocations.
    pub s_nreloc: u32 = 0,
    /// Section flags (`STYP_*`).
    pub s_flags: u32 = 0,
}

/// Parameters for writing an XCOFF32/64 symbol entry.
@cfg(FEATURE_OBJECT_WRITE_XCOFF)
@[derive(Clone, Copy, Debug)]
pub struct XcoffWriteSymbol {
    /// String table offset (XCOFF64) or inline 8-byte name (XCOFF32).
    pub name_offset: u32 = 0,
    /// Symbol value / virtual address.
    pub n_value: u64 = 0,
    /// 1-based section number.
    pub n_scnum: i16 = 0,
    /// Symbol type word.
    pub n_type: u16 = 0,
    /// Storage class (`C_*`).
    pub n_sclass: u8 = 0,
    /// Number of auxiliary entries.
    pub n_numaux: u8 = 0,
}

/// Two-pass AIX XCOFF32/XCOFF64 binary writer (`object::write::xcoff::Writer`).
@cfg(FEATURE_OBJECT_WRITE_XCOFF)
@[derive(Clone, Copy, Debug)]
pub struct XcoffWriter {
    /// True for XCOFF64, false for XCOFF32.
    pub is_64: bool = true,
    /// Current reserved file length.
    pub reserved_len: usize = 0,
    /// Number of sections.
    pub nscns: u16 = 0,
    /// Symbol table file offset.
    pub symptr: u64 = 0,
    /// Symbol count.
    pub nsyms: u32 = 0,

    /// Create a new `XcoffWriter`.
    pub static fn new(is_64: bool): XcoffWriter {
        return XcoffWriter { is_64: is_64, reserved_len: 0, nscns: 0, symptr: 0, nsyms: 0 };
    }

    /// File header size (24 for XCOFF64, 20 for XCOFF32).
    pub fn fileHeaderSize(): usize { return if (_.is_64) 24 else 20; }

    /// Section header size (72 for XCOFF64, 40 for XCOFF32).
    pub fn sectionHeaderSize(): usize { return if (_.is_64) 72 else 40; }

    /// Relocation entry size (14 for XCOFF64, 10 for XCOFF32).
    pub fn relocSize(): usize { return if (_.is_64) 14 else 10; }

    /// Pass 1: reserve file header and `num_sections` section headers.
    pub fn reserveHeaders(*_, num_sections: u16) {
        _.nscns = num_sections;
        _.reserved_len = _.fileHeaderSize() + (num_sections as usize) * _.sectionHeaderSize();
    }

    /// Pass 1: reserve `size` bytes aligned to `align_to`.
    pub fn reserve(*_, size: usize, align_to: usize): u64 {
        const aligned = alignUp(_.reserved_len as u64, align_to as u64) as usize;
        _.reserved_len = aligned + size;
        return aligned as u64;
    }

    /// Pass 2: write the big-endian XCOFF32 or XCOFF64 file header.
    pub fn writeFileHeader(out: *SliceWriter, timdat: i32, opthdr: u16, flags: u16): WriteObjError!void {
        if (_.is_64) {
            out.writeU16(MAGIC_64, Endianness.Big)?;
            out.writeU16(_.nscns, Endianness.Big)?;
            out.writeU32(timdat as u32, Endianness.Big)?;
            out.writeU64(_.symptr, Endianness.Big)?;
            out.writeU16(opthdr, Endianness.Big)?;
            out.writeU16(flags, Endianness.Big)?;
            out.writeU32(_.nsyms, Endianness.Big)?;
        } else {
            out.writeU16(MAGIC_32, Endianness.Big)?;
            out.writeU16(_.nscns, Endianness.Big)?;
            out.writeU32(timdat as u32, Endianness.Big)?;
            out.writeU32(_.symptr as u32, Endianness.Big)?;
            out.writeU32(_.nsyms, Endianness.Big)?;
            out.writeU16(opthdr, Endianness.Big)?;
            out.writeU16(flags, Endianness.Big)?;
        }
    }

    /// Pass 2: write one big-endian XCOFF32 or XCOFF64 section header.
    pub fn writeSectionHeader(out: *SliceWriter, sh: XcoffWriteSectionHeader): WriteObjError!void {
        out.writeBytes(sh.s_name[0..8])?;
        if (_.is_64) {
            out.writeU64(sh.s_paddr, Endianness.Big)?;
            out.writeU64(sh.s_vaddr, Endianness.Big)?;
            out.writeU64(sh.s_size, Endianness.Big)?;
            out.writeU64(sh.s_scnptr, Endianness.Big)?;
            out.writeU64(sh.s_relptr, Endianness.Big)?;
            out.writeU64(0, Endianness.Big)?; // s_lnnoptr
            out.writeU32(sh.s_nreloc, Endianness.Big)?;
            out.writeU32(0, Endianness.Big)?; // s_nlnno
            out.writeU32(sh.s_flags, Endianness.Big)?;
            out.writeU32(0, Endianness.Big)?; // s_reserve
        } else {
            out.writeU32(sh.s_paddr as u32, Endianness.Big)?;
            out.writeU32(sh.s_vaddr as u32, Endianness.Big)?;
            out.writeU32(sh.s_size as u32, Endianness.Big)?;
            out.writeU32(sh.s_scnptr as u32, Endianness.Big)?;
            out.writeU32(sh.s_relptr as u32, Endianness.Big)?;
            out.writeU32(0, Endianness.Big)?; // s_lnnoptr
            out.writeU16(sh.s_nreloc as u16, Endianness.Big)?;
            out.writeU16(0, Endianness.Big)?; // s_nlnno
            out.writeU32(sh.s_flags, Endianness.Big)?;
        }
    }

    /// Pass 2: write one 18-byte big-endian XCOFF symbol entry.
    pub fn writeSymbol(out: *SliceWriter, sym: XcoffWriteSymbol): WriteObjError!void {
        if (_.is_64) {
            out.writeU64(sym.n_value, Endianness.Big)?;
            out.writeU32(sym.name_offset, Endianness.Big)?;
            out.writeU16(sym.n_scnum as u16, Endianness.Big)?;
            out.writeU16(sym.n_type, Endianness.Big)?;
            out.writeU8(sym.n_sclass)?;
            out.writeU8(sym.n_numaux)?;
        } else {
            out.writeU32(0, Endianness.Big)?;
            out.writeU32(sym.name_offset, Endianness.Big)?;
            out.writeU32(sym.n_value as u32, Endianness.Big)?;
            out.writeU16(sym.n_scnum as u16, Endianness.Big)?;
            out.writeU16(sym.n_type, Endianness.Big)?;
            out.writeU8(sym.n_sclass)?;
            out.writeU8(sym.n_numaux)?;
        }
    }

    /// Pass 2: write one big-endian XCOFF relocation entry.
    pub fn writeRelocation(out: *SliceWriter, r_vaddr: u64, r_symndx: u32, r_rsize: u8, r_rtype: u8): WriteObjError!void {
        if (_.is_64) {
            out.writeU64(r_vaddr, Endianness.Big)?;
        } else {
            out.writeU32(r_vaddr as u32, Endianness.Big)?;
        }
        out.writeU32(r_symndx, Endianness.Big)?;
        out.writeU8(r_rsize)?;
        out.writeU8(r_rtype)?;
    }
}
