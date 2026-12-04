// Source: crates.io/object (https://github.com/gimli-rs/object)
// Complete ELF GNU symbol versioning (`Verdef`, `Verdaux`, `Verneed`, `Vernaux`),
// dynamic table parsing, GNU property notes, and build attributes decoders
// mirroring `object::read::elf::{version, dynamic, note, attributes}`.

import { Endianness } from "../common.cp";
import {
    DT_NULL,
    DT_NEEDED,
    DT_PLTRELSZ,
    DT_PLTGOT,
    DT_HASH,
    DT_STRTAB,
    DT_SYMTAB,
    DT_RELA,
    DT_RELASZ,
    DT_RELAENT,
    DT_STRSZ,
    DT_SYMENT,
    DT_INIT,
    DT_FINI,
    DT_SONAME,
    DT_RPATH,
    DT_SYMBOLIC,
    DT_REL,
    DT_RELSZ,
    DT_RELENT,
    DT_PLTREL,
    DT_DEBUG,
    DT_TEXTREL,
    DT_JMPREL,
    DT_BIND_NOW,
    DT_INIT_ARRAY,
    DT_FINI_ARRAY,
    DT_INIT_ARRAYSZ,
    DT_FINI_ARRAYSZ,
    DT_RUNPATH,
    DT_FLAGS,
    DT_PREINIT_ARRAY,
    DT_PREINIT_ARRAYSZ,
    DT_SYMTAB_SHNDX,
    DT_RELRSZ,
    DT_RELR,
    DT_RELRENT,
    DT_GNU_HASH,
    DT_VERSYM,
    DT_RELACOUNT,
    DT_RELCOUNT,
    DT_FLAGS_1,
    DT_VERDEF,
    DT_VERDEFNUM,
    DT_VERNEED,
    DT_VERNEEDNUM,
    VER_FLG_BASE,
    VER_FLG_WEAK,
    VER_FLG_INFO,
    NT_GNU_ABI_TAG,
    NT_GNU_HWCAP,
    NT_GNU_BUILD_ID,
    NT_GNU_GOLD_VERSION,
    NT_GNU_PROPERTY_TYPE_0,
    GNU_PROPERTY_STACK_SIZE,
    GNU_PROPERTY_NO_COPY_ON_PROTECTED,
    GNU_PROPERTY_AARCH64_FEATURE_1_AND,
    GNU_PROPERTY_X86_ISA_1_USED,
    GNU_PROPERTY_X86_ISA_1_NEEDED,
    GNU_PROPERTY_X86_FEATURE_1_AND,
} from "../elf.cp";
import { ReadObjError, StringTable, alignUp, readUleb128 } from "./mod.cp";
import { elfReadU16, elfReadU32, elfReadU64, ParsedElfDyn } from "./elf_file.cp";

const FEATURE_OBJECT_ELF_VERSION: bool = true;

// ============================================================================
// GNU Symbol Versioning (`SHT_GNU_VERDEF`, `SHT_GNU_VERNEED`)
// ============================================================================

/// Parsed `Verdef` record (`object::read::elf::Verdef`).
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedVerdef {
    /// Version structure revision (`VER_DEF_CURRENT = 1`).
    pub vd_version: u16 = 1,
    /// Version flags (`VER_FLG_BASE`, `VER_FLG_WEAK`, `VER_FLG_INFO`).
    pub vd_flags: u16 = 0,
    /// Version index referenced by `SHT_GNU_VERSYM`.
    pub vd_ndx: u16 = 0,
    /// Number of associated `Verdaux` entries.
    pub vd_cnt: u16 = 0,
    /// SysV ELF hash of the version name.
    pub vd_hash: u32 = 0,
    /// Byte offset from this `Verdef` to its first `Verdaux`.
    pub vd_aux: u32 = 0,
    /// Byte offset from this `Verdef` to the next `Verdef` (0 if last).
    pub vd_next: u32 = 0,

    /// Parse a 20-byte `Verdef` record from `data` at `off`.
    pub static fn parse(data: []const u8, off: usize, endian: Endianness): ReadObjError!ParsedVerdef {
        if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedVerdef {
            vd_version: elfReadU16(data, off, endian)?,
            vd_flags: elfReadU16(data, off + 2, endian)?,
            vd_ndx: elfReadU16(data, off + 4, endian)?,
            vd_cnt: elfReadU16(data, off + 6, endian)?,
            vd_hash: elfReadU32(data, off + 8, endian)?,
            vd_aux: elfReadU32(data, off + 12, endian)?,
            vd_next: elfReadU32(data, off + 16, endian)?,
        };
    }

    /// Return true if this is the base version definition (`VER_FLG_BASE`).
    pub fn isBase(): bool { return (_.vd_flags & VER_FLG_BASE) != 0; }
    /// Return true if this version definition is weak (`VER_FLG_WEAK`).
    pub fn isWeak(): bool { return (_.vd_flags & VER_FLG_WEAK) != 0; }
    /// Return true if this is an informational version (`VER_FLG_INFO`).
    pub fn isInfo(): bool { return (_.vd_flags & VER_FLG_INFO) != 0; }
}

/// Parsed `Verdaux` auxiliary version name record (`object::read::elf::Verdaux`).
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug)]
pub struct ParsedVerdaux {
    /// Offset into `.dynstr` for the version name.
    pub vda_name: u32 = 0,
    /// Byte offset to the next `Verdaux` entry (0 if last).
    pub vda_next: u32 = 0,
    /// Resolved version name bytes.
    pub name: []const u8,

    /// Parse an 8-byte `Verdaux` entry at `off`.
    pub static fn parse(data: []const u8, off: usize, strings: StringTable, endian: Endianness): ReadObjError!ParsedVerdaux {
        if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
        const name_off = elfReadU32(data, off, endian)?;
        const next_off = elfReadU32(data, off + 4, endian)?;
        const sname = strings.get(name_off) catch data[0..0];
        return ParsedVerdaux { vda_name: name_off, vda_next: next_off, name: sname };
    }
}

/// Iterator over `Verdef` entries in a `SHT_GNU_VERDEF` section.
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug)]
pub struct VerdefIterator {
    /// Raw `SHT_GNU_VERDEF` section bytes.
    pub data: []const u8,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,
    /// Current byte offset.
    pub offset: usize = 0,
    /// True once iteration has reached the end.
    pub done: bool = false,

    /// Advance and return the next `ParsedVerdef`, or `null` when done.
    pub fn next(*_): ReadObjError!ParsedVerdef? {
        if (_.done || _.offset + 20 > _.data.len) {
            _.done = true;
            return null;
        }
        const vd = ParsedVerdef.parse(_.data, _.offset, _.endian)?;
        if (vd.vd_next == 0) {
            _.done = true;
        } else {
            _.offset += vd.vd_next as usize;
        }
        return vd;
    }
}

/// Parsed `Verneed` record (`object::read::elf::Verneed`).
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug)]
pub struct ParsedVerneed {
    /// Version structure revision (`VER_NEED_CURRENT = 1`).
    pub vn_version: u16 = 1,
    /// Number of associated `Vernaux` entries.
    pub vn_cnt: u16 = 0,
    /// Offset into `.dynstr` for the shared library filename.
    pub vn_file: u32 = 0,
    /// Byte offset from this `Verneed` to its first `Vernaux`.
    pub vn_aux: u32 = 0,
    /// Byte offset from this `Verneed` to the next `Verneed` (0 if last).
    pub vn_next: u32 = 0,
    /// Resolved shared library filename bytes.
    pub file_name: []const u8,

    /// Parse a 16-byte `Verneed` record at `off`.
    pub static fn parse(data: []const u8, off: usize, strings: StringTable, endian: Endianness): ReadObjError!ParsedVerneed {
        if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
        const file_off = elfReadU32(data, off + 4, endian)?;
        const fname = strings.get(file_off) catch data[0..0];
        return ParsedVerneed {
            vn_version: elfReadU16(data, off, endian)?,
            vn_cnt: elfReadU16(data, off + 2, endian)?,
            vn_file: file_off,
            vn_aux: elfReadU32(data, off + 8, endian)?,
            vn_next: elfReadU32(data, off + 12, endian)?,
            file_name: fname,
        };
    }
}

/// Parsed `Vernaux` record (`object::read::elf::Vernaux`).
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug)]
pub struct ParsedVernaux {
    /// SysV ELF hash of the version name.
    pub vna_hash: u32 = 0,
    /// Version flags (`VER_FLG_WEAK`, etc.).
    pub vna_flags: u16 = 0,
    /// Version index referenced by `SHT_GNU_VERSYM`.
    pub vna_other: u16 = 0,
    /// Offset into `.dynstr` for the version name.
    pub vna_name: u32 = 0,
    /// Byte offset to the next `Vernaux` entry (0 if last).
    pub vna_next: u32 = 0,
    /// Resolved version name bytes.
    pub name: []const u8,

    /// Parse a 16-byte `Vernaux` record at `off`.
    pub static fn parse(data: []const u8, off: usize, strings: StringTable, endian: Endianness): ReadObjError!ParsedVernaux {
        if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
        const name_off = elfReadU32(data, off + 8, endian)?;
        const sname = strings.get(name_off) catch data[0..0];
        return ParsedVernaux {
            vna_hash: elfReadU32(data, off, endian)?,
            vna_flags: elfReadU16(data, off + 4, endian)?,
            vna_other: elfReadU16(data, off + 6, endian)?,
            vna_name: name_off,
            vna_next: elfReadU32(data, off + 12, endian)?,
            name: sname,
        };
    }
}

/// Iterator over `Verneed` entries in a `SHT_GNU_VERNEED` section.
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug)]
pub struct VerneedIterator {
    /// Raw `SHT_GNU_VERNEED` section bytes.
    pub data: []const u8,
    /// Associated `.dynstr` string table.
    pub strings: StringTable,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,
    /// Current byte offset.
    pub offset: usize = 0,
    /// True once iteration has reached the end.
    pub done: bool = false,

    /// Advance and return the next `ParsedVerneed`, or `null` when done.
    pub fn next(*_): ReadObjError!ParsedVerneed? {
        if (_.done || _.offset + 16 > _.data.len) {
            _.done = true;
            return null;
        }
        const vn = ParsedVerneed.parse(_.data, _.offset, _.strings, _.endian)?;
        if (vn.vn_next == 0) {
            _.done = true;
        } else {
            _.offset += vn.vn_next as usize;
        }
        return vn;
    }
}

// ============================================================================
// ELF Dynamic Section Summary & Iterator
// ============================================================================

/// Summary of key entries decoded from an ELF `.dynamic` section / `PT_DYNAMIC` segment.
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfDynamicSummary {
    /// Address of `.dynstr` (`DT_STRTAB`).
    pub strtab: u64 = 0,
    /// Size of `.dynstr` (`DT_STRSZ`).
    pub strsz: u64 = 0,
    /// Address of `.dynsym` (`DT_SYMTAB`).
    pub symtab: u64 = 0,
    /// Entry size of `.dynsym` (`DT_SYMENT`).
    pub syment: u64 = 0,
    /// Address of SysV hash table (`DT_HASH`).
    pub hash: u64 = 0,
    /// Address of GNU hash table (`DT_GNU_HASH`).
    pub gnu_hash: u64 = 0,
    /// Address of `.rela.dyn` (`DT_RELA`).
    pub rela: u64 = 0,
    /// Byte size of `.rela.dyn` (`DT_RELASZ`).
    pub relasz: u64 = 0,
    /// Entry size of `.rela.dyn` (`DT_RELAENT`).
    pub relaent: u64 = 0,
    /// Address of `.rel.dyn` (`DT_REL`).
    pub rel: u64 = 0,
    /// Byte size of `.rel.dyn` (`DT_RELSZ`).
    pub relsz: u64 = 0,
    /// Address of `.relr.dyn` (`DT_RELR`).
    pub relr: u64 = 0,
    /// Byte size of `.relr.dyn` (`DT_RELRSZ`).
    pub relrsz: u64 = 0,
    /// Address of `.rela.plt` / `.rel.plt` (`DT_JMPREL`).
    pub jmprel: u64 = 0,
    /// Byte size of PLT relocations (`DT_PLTRELSZ`).
    pub pltrelsz: u64 = 0,
    /// Address of `.init` (`DT_INIT`).
    pub init_addr: u64 = 0,
    /// Address of `.fini` (`DT_FINI`).
    pub fini_addr: u64 = 0,
    /// Address of `.init_array` (`DT_INIT_ARRAY`).
    pub init_array: u64 = 0,
    /// Byte size of `.init_array` (`DT_INIT_ARRAYSZ`).
    pub init_arraysz: u64 = 0,
    /// Address of `.fini_array` (`DT_FINI_ARRAY`).
    pub fini_array: u64 = 0,
    /// Byte size of `.fini_array` (`DT_FINI_ARRAYSZ`).
    pub fini_arraysz: u64 = 0,
    /// Address of `.gnu.version` (`DT_VERSYM`).
    pub versym: u64 = 0,
    /// Address of `.gnu.version_d` (`DT_VERDEF`).
    pub verdef: u64 = 0,
    /// Count of `Verdef` entries (`DT_VERDEFNUM`).
    pub verdefnum: u64 = 0,
    /// Address of `.gnu.version_r` (`DT_VERNEED`).
    pub verneed: u64 = 0,
    /// Count of `Verneed` entries (`DT_VERNEEDNUM`).
    pub verneednum: u64 = 0,
    /// `DT_FLAGS` bitmask.
    pub flags: u64 = 0,
    /// `DT_FLAGS_1` bitmask.
    pub flags_1: u64 = 0,
    /// String offset of `DT_SONAME`.
    pub soname_off: u64 = 0,
    /// String offset of `DT_RPATH`.
    pub rpath_off: u64 = 0,
    /// String offset of `DT_RUNPATH`.
    pub runpath_off: u64 = 0,
    /// Number of `DT_NEEDED` shared library dependencies.
    pub needed_count: usize = 0,

    /// Parse all entries of a `.dynamic` table into an `ElfDynamicSummary`.
    pub static fn parse(data: []const u8, is_64: bool, endian: Endianness): ReadObjError!ElfDynamicSummary {
        let out = ElfDynamicSummary {};
        const esz: usize = if (is_64) 16 else 8;
        let off: usize = 0;
        while (off + esz <= data.len) {
            const d = ParsedElfDyn.parse(data, off, is_64, endian)?;
            off += esz;
            if (d.tag == (DT_NULL as u64)) {
                break;
            }
            const t32 = d.tag as u32;
            if (t32 == DT_NEEDED) { out.needed_count += 1; }
            else if (t32 == DT_STRTAB) { out.strtab = d.val; }
            else if (t32 == DT_STRSZ) { out.strsz = d.val; }
            else if (t32 == DT_SYMTAB) { out.symtab = d.val; }
            else if (t32 == DT_SYMENT) { out.syment = d.val; }
            else if (t32 == DT_HASH) { out.hash = d.val; }
            else if (t32 == DT_GNU_HASH) { out.gnu_hash = d.val; }
            else if (t32 == DT_RELA) { out.rela = d.val; }
            else if (t32 == DT_RELASZ) { out.relasz = d.val; }
            else if (t32 == DT_RELAENT) { out.relaent = d.val; }
            else if (t32 == DT_REL) { out.rel = d.val; }
            else if (t32 == DT_RELSZ) { out.relsz = d.val; }
            else if (t32 == DT_RELR) { out.relr = d.val; }
            else if (t32 == DT_RELRSZ) { out.relrsz = d.val; }
            else if (t32 == DT_JMPREL) { out.jmprel = d.val; }
            else if (t32 == DT_PLTRELSZ) { out.pltrelsz = d.val; }
            else if (t32 == DT_INIT) { out.init_addr = d.val; }
            else if (t32 == DT_FINI) { out.fini_addr = d.val; }
            else if (t32 == DT_INIT_ARRAY) { out.init_array = d.val; }
            else if (t32 == DT_INIT_ARRAYSZ) { out.init_arraysz = d.val; }
            else if (t32 == DT_FINI_ARRAY) { out.fini_array = d.val; }
            else if (t32 == DT_FINI_ARRAYSZ) { out.fini_arraysz = d.val; }
            else if (t32 == DT_VERSYM) { out.versym = d.val; }
            else if (t32 == DT_VERDEF) { out.verdef = d.val; }
            else if (t32 == DT_VERDEFNUM) { out.verdefnum = d.val; }
            else if (t32 == DT_VERNEED) { out.verneed = d.val; }
            else if (t32 == DT_VERNEEDNUM) { out.verneednum = d.val; }
            else if (t32 == DT_FLAGS) { out.flags = d.val; }
            else if (t32 == DT_FLAGS_1) { out.flags_1 = d.val; }
            else if (t32 == DT_SONAME) { out.soname_off = d.val; }
            else if (t32 == DT_RPATH) { out.rpath_off = d.val; }
            else if (t32 == DT_RUNPATH) { out.runpath_off = d.val; }
        }
        return out;
    }

    /// Return true if `DT_BIND_NOW` / `DF_BIND_NOW` or `DF_1_NOW` is set.
    pub fn isBindNow(): bool {
        return (_.flags & 0x08) != 0 || (_.flags_1 & 0x01) != 0;
    }

    /// Return true if this binary is marked as a PIE executable (`DF_1_PIE`).
    pub fn isPie(): bool {
        return (_.flags_1 & 0x08000000) != 0;
    }
}

// ============================================================================
// GNU Property Notes (`NT_GNU_PROPERTY_TYPE_0`) & ABI Tag Notes
// ============================================================================

/// Parsed GNU property item inside an `NT_GNU_PROPERTY_TYPE_0` note.
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug)]
pub struct ParsedGnuProperty {
    /// Property type (`GNU_PROPERTY_*`).
    pub pr_type: u32 = 0,
    /// Property payload byte length.
    pub pr_datasz: u32 = 0,
    /// Raw property payload bytes.
    pub data: []const u8,

    /// Decode a 32-bit property value (for ISA/feature bitmasks).
    pub fn valueU32(endian: Endianness): ReadObjError!u32 {
        return elfReadU32(_.data, 0, endian);
    }

    /// Decode a 64-bit property value (for `GNU_PROPERTY_STACK_SIZE`).
    pub fn valueU64(endian: Endianness): ReadObjError!u64 {
        return elfReadU64(_.data, 0, endian);
    }
}

/// Iterator over GNU property entries inside a `NT_GNU_PROPERTY_TYPE_0` note descriptor.
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug)]
pub struct GnuPropertyIterator {
    /// Raw note descriptor bytes.
    pub data: []const u8,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,
    /// Entry alignment (8 for ELF64, 4 for ELF32).
    pub prop_align: u64 = 8,
    /// Current byte offset.
    pub offset: usize = 0,

    /// Advance and return the next `ParsedGnuProperty`, or `null` at end.
    pub fn next(*_): ReadObjError!ParsedGnuProperty? {
        if (_.offset + 8 > _.data.len) {
            return null;
        }
        const pr_type = elfReadU32(_.data, _.offset, _.endian)?;
        const pr_datasz = elfReadU32(_.data, _.offset + 4, _.endian)?;
        const start = _.offset + 8;
        const dlen = pr_datasz as usize;
        if (dlen > _.data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        const payload = _.data[start..(start + dlen)];
        _.offset = alignUp((start + dlen) as u64, _.prop_align) as usize;
        return ParsedGnuProperty {
            pr_type: pr_type,
            pr_datasz: pr_datasz,
            data: payload,
        };
    }
}

/// Parsed `NT_GNU_ABI_TAG` note descriptor (OS kind + major.minor.subminor kernel version).
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct GnuAbiTag {
    /// OS descriptor (0 = Linux, 1 = Hurd, 2 = Solaris, 3 = FreeBSD, 4 = NetBSD).
    pub os: u32 = 0,
    /// Minimum OS major version.
    pub major: u32 = 0,
    /// Minimum OS minor version.
    pub minor: u32 = 0,
    /// Minimum OS subminor version.
    pub subminor: u32 = 0,

    /// Parse a 16-byte `NT_GNU_ABI_TAG` descriptor.
    pub static fn parse(desc: []const u8, endian: Endianness): ReadObjError!GnuAbiTag {
        if (desc.len < 16) { return ReadObjError.UnexpectedEof; }
        return GnuAbiTag {
            os: elfReadU32(desc, 0, endian)?,
            major: elfReadU32(desc, 4, endian)?,
            minor: elfReadU32(desc, 8, endian)?,
            subminor: elfReadU32(desc, 12, endian)?,
        };
    }

    /// Return the human-readable OS name for `_.os`.
    pub fn osName(): string {
        match (_.os) {
            0 => { return "Linux"; }
            1 => { return "GNU/Hurd"; }
            2 => { return "Solaris"; }
            3 => { return "FreeBSD"; }
            4 => { return "NetBSD"; }
            _ => { return "Unknown"; }
        }
    }
}

/// Parsed ELF build attribute subsection header (e.g., `.ARM.attributes` / `.riscv.attributes`).
@cfg(FEATURE_OBJECT_ELF_VERSION)
@[derive(Clone, Copy, Debug)]
pub struct ElfAttributeSubsection {
    /// Total length of this subsection (including the 4-byte length field).
    pub length: u32 = 0,
    /// Vendor name bytes (e.g., `"aeabi"`, `"riscv"`).
    pub vendor: []const u8,
    /// Remaining sub-subsection attribute payload bytes.
    pub payload: []const u8,

    /// Parse a build attribute subsection starting at `off` in `section_data` (after `'A'` byte).
    pub static fn parse(section_data: []const u8, off: usize, endian: Endianness): ReadObjError!ElfAttributeSubsection {
        if (off + 4 > section_data.len) { return ReadObjError.UnexpectedEof; }
        const len_val = elfReadU32(section_data, off, endian)?;
        const end = off + (len_val as usize);
        if (len_val < 5 || end > section_data.len) { return ReadObjError.InvalidSection; }
        let v_end = off + 4;
        while (v_end < end && section_data[v_end] != 0) {
            v_end += 1;
        }
        if (v_end >= end) { return ReadObjError.InvalidString; }
        return ElfAttributeSubsection {
            length: len_val,
            vendor: section_data[(off + 4)..v_end],
            payload: section_data[(v_end + 1)..end],
        };
    }
}
