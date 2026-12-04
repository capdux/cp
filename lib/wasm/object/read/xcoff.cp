// Source: crates.io/object (https://github.com/gimli-rs/object)
// AIX XCOFF32/XCOFF64 file header, auxiliary header, section, symbol, csect,
// and relocation readers mirroring `object::read::xcoff::*`.

import {
    Architecture,
    BinaryFormat,
    Endianness,
    FileFlags,
    RelocationFlags,
    SectionFlags,
    SectionKind,
    SubArchitecture,
    SymbolFlags,
    SymbolKind,
    SymbolScope,
} from "../common.cp";
import { u16FromBeBytes, u32FromBeBytes, u64FromBeBytes } from "../endian.cp";
import {
    MAGIC_32,
    MAGIC_64,
    XCOFF_F_EXEC,
    XCOFF_F_SHROBJ,
    STYP_TEXT,
    STYP_DATA,
    STYP_BSS,
    STYP_TDATA,
    STYP_TBSS,
    STYP_DWARF,
    XCOFF_C_EXT,
    XCOFF_C_STAT,
    XCOFF_C_FILE,
    XCOFF_C_WEAKEXT,
    XCOFF_C_HIDEXT,
    N_UNDEF,
    N_ABS,
    N_DEBUG,
} from "../xcoff.cp";
import {
    CodeView,
    CompressedData,
    CompressedFileRange,
    FileRange,
    ObjectKind,
    ReadObjError,
    Relocation,
    RelocationTarget,
    SectionIndex,
    StringTable,
    SymbolIndex,
    SymbolSection,
    trimNulBytes,
} from "./mod.cp";
import {
    Object,
    ObjectSection,
    ObjectSymbol,
    ObjectSymbolTable,
} from "./traits.cp";

const FEATURE_OBJECT_XCOFF: bool = true;

// ============================================================================
// All 7 XCOFF Reader Traits
// ============================================================================

/// Trait for generic access to `XcoffFileHeader32` and `XcoffFileHeader64`
/// mirroring `object::read::xcoff::FileHeader`.
@cfg(FEATURE_OBJECT_XCOFF)
pub trait XcoffFileHeader {
    /// Return true if XCOFF64, false if XCOFF32.
    fn isType64(): bool;
    /// Magic number (`0x01DF` for 32-bit, `0x01F7` for 64-bit).
    fn fMagic(): u16;
    /// Number of sections.
    fn fNscns(): u16;
    /// Timestamp.
    fn fTimdat(): i32;
    /// File offset of symbol table.
    fn fSymptr(): u64;
    /// Number of symbol table entries.
    fn fNsyms(): u32;
    /// Size of optional auxiliary header.
    fn fOpthdr(): u16;
    /// File flags (`F_*`).
    fn fFlags(): u16;
}

/// Trait for generic access to `XcoffAuxHeader32` and `XcoffAuxHeader64`
/// mirroring `object::read::xcoff::AuxHeader`.
@cfg(FEATURE_OBJECT_XCOFF)
pub trait XcoffAuxHeader {
    /// Magic number.
    fn oMflag(): u16;
    /// Version stamp.
    fn oVstamp(): u16;
    /// Text section size.
    fn oTsize(): u64;
    /// Initialized data size.
    fn oDsize(): u64;
    /// Uninitialized data size.
    fn oBsize(): u64;
    /// Entry point virtual address.
    fn oEntry(): u64;
    /// Text start address.
    fn oTextStart(): u64;
    /// Data start address.
    fn oDataStart(): u64;
}

/// Trait for generic access to `XcoffSectionHeader32` and `XcoffSectionHeader64`
/// mirroring `object::read::xcoff::SectionHeader`.
@cfg(FEATURE_OBJECT_XCOFF)
pub trait XcoffSectionHeader {
    /// 8-byte section name.
    fn sName(): [8]u8;
    /// Physical address.
    fn sPaddr(): u64;
    /// Virtual address.
    fn sVaddr(): u64;
    /// Section size in bytes.
    fn sSize(): u64;
    /// File offset to raw data.
    fn sScnptr(): u64;
    /// File offset to relocations.
    fn sRelptr(): u64;
    /// Number of relocations.
    fn sNreloc(): u32;
    /// Section flags (`STYP_*`).
    fn sFlags(): u32;
}

/// Trait for generic access to `XcoffSymbol32` and `XcoffSymbol64`
/// mirroring `object::read::xcoff::Symbol`.
@cfg(FEATURE_OBJECT_XCOFF)
pub trait XcoffSymbolTrait {
    /// Symbol value / virtual address.
    fn nValue(): u64;
    /// Signed 1-based section number.
    fn nScnum(): i16;
    /// Symbol type word.
    fn nType(): u16;
    /// Storage class (`C_*`).
    fn nSclass(): u8;
    /// Number of auxiliary entries.
    fn nNumaux(): u8;
}

/// Trait for generic access to `XcoffFileAux32` and `XcoffFileAux64`
/// mirroring `object::read::xcoff::FileAux`.
@cfg(FEATURE_OBJECT_XCOFF)
pub trait XcoffFileAux {
    /// Raw 14-byte inline filename or string table offset.
    fn xFname(): [14]u8;
    /// File auxiliary type (`XFT_*`).
    fn xFtype(): u8;
}

/// Trait for generic access to `XcoffCsectAux32` and `XcoffCsectAux64`
/// mirroring `object::read::xcoff::CsectAux`.
@cfg(FEATURE_OBJECT_XCOFF)
pub trait XcoffCsectAux {
    /// Section length or containing csect symbol index.
    fn xScnlen(): u64;
    /// Symbol alignment and type (`x_smtyp`).
    fn xSmtyp(): u8;
    /// Storage mapping class (`x_smclas`).
    fn xSmclas(): u8;
}

/// Trait for generic access to `XcoffRel32` and `XcoffRel64`
/// mirroring `object::read::xcoff::Rel`.
@cfg(FEATURE_OBJECT_XCOFF)
pub trait XcoffRel {
    /// Virtual address of the relocation site.
    fn rVaddr(): u64;
    /// Symbol table index.
    fn rSymndx(): u32;
    /// Bit length and sign/fixup flags (`r_rsize`).
    fn rRsize(): u8;
    /// Relocation type (`R_*`).
    fn rRtype(): u8;
}

// ============================================================================
// Big-Endian Helpers & Parsed XCOFF Types
// ============================================================================

/// Read a big-endian `u16` from `data` at `off`.
pub fn xcoffReadU16(data: []const u8, off: usize): ReadObjError!u16 {
    if (off + 2 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [2]u8 = [data[off], data[off + 1]];
    return u16FromBeBytes(b);
}

/// Read a big-endian `u32` from `data` at `off`.
pub fn xcoffReadU32(data: []const u8, off: usize): ReadObjError!u32 {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [4]u8 = [data[off], data[off + 1], data[off + 2], data[off + 3]];
    return u32FromBeBytes(b);
}

/// Read a big-endian `u64` from `data` at `off`.
pub fn xcoffReadU64(data: []const u8, off: usize): ReadObjError!u64 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [8]u8 = [
        data[off], data[off + 1], data[off + 2], data[off + 3],
        data[off + 4], data[off + 5], data[off + 6], data[off + 7],
    ];
    return u64FromBeBytes(b);
}

/// Decoded XCOFF32 or XCOFF64 file header implementing `XcoffFileHeader`.
@cfg(FEATURE_OBJECT_XCOFF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedXcoffHeader {
    /// True if XCOFF64.
    pub is_64: bool = true,
    /// Magic word.
    pub magic: u16 = MAGIC_64,
    /// Number of sections.
    pub nscns: u16 = 0,
    /// Timestamp.
    pub timdat: i32 = 0,
    /// Symbol table file offset.
    pub symptr: u64 = 0,
    /// Symbol count.
    pub nsyms: u32 = 0,
    /// Auxiliary header byte length.
    pub opthdr: u16 = 0,
    /// File flags.
    pub file_flags: u16 = 0,
    /// File header byte size (20 for 32-bit, 24 for 64-bit).
    pub header_size: usize = 24,

    /// Parse an XCOFF32 or XCOFF64 file header from `data`.
    pub static fn parse(data: []const u8): ReadObjError!ParsedXcoffHeader {
        if (data.len < 20) { return ReadObjError.UnexpectedEof; }
        const magic_w = xcoffReadU16(data, 0)?;
        if (magic_w == MAGIC_64) {
            if (data.len < 24) { return ReadObjError.UnexpectedEof; }
            return ParsedXcoffHeader {
                is_64: true,
                magic: magic_w,
                nscns: xcoffReadU16(data, 2)?,
                timdat: (xcoffReadU32(data, 4)?) as i32,
                symptr: xcoffReadU64(data, 8)?,
                opthdr: xcoffReadU16(data, 16)?,
                file_flags: xcoffReadU16(data, 18)?,
                nsyms: xcoffReadU32(data, 20)?,
                header_size: 24,
            };
        } else if (magic_w == MAGIC_32) {
            return ParsedXcoffHeader {
                is_64: false,
                magic: magic_w,
                nscns: xcoffReadU16(data, 2)?,
                timdat: (xcoffReadU32(data, 4)?) as i32,
                symptr: (xcoffReadU32(data, 8)?) as u64,
                nsyms: xcoffReadU32(data, 12)?,
                opthdr: xcoffReadU16(data, 16)?,
                file_flags: xcoffReadU16(data, 18)?,
                header_size: 20,
            };
        }
        return ReadObjError.InvalidMagic;
    }
}

impl XcoffFileHeader for ParsedXcoffHeader {
    fn isType64(): bool { return _.is_64; }
    fn fMagic(): u16 { return _.magic; }
    fn fNscns(): u16 { return _.nscns; }
    fn fTimdat(): i32 { return _.timdat; }
    fn fSymptr(): u64 { return _.symptr; }
    fn fNsyms(): u32 { return _.nsyms; }
    fn fOpthdr(): u16 { return _.opthdr; }
    fn fFlags(): u16 { return _.file_flags; }
}

/// Decoded XCOFF32 or XCOFF64 section implementing `XcoffSectionHeader` and `ObjectSection`.
@cfg(FEATURE_OBJECT_XCOFF)
@[derive(Clone, Copy, Debug)]
pub struct XcoffSection {
    /// Complete XCOFF file bytes.
    pub file_data: []const u8,
    /// 1-based section index.
    pub section_index: SectionIndex = SectionIndex { index: 0 },
    /// 8-byte section name.
    pub s_name: [8]u8,
    /// Physical address.
    pub s_paddr: u64 = 0,
    /// Virtual address.
    pub s_vaddr: u64 = 0,
    /// Size in bytes.
    pub s_size: u64 = 0,
    /// Raw data file offset.
    pub s_scnptr: u64 = 0,
    /// Relocation file offset.
    pub s_relptr: u64 = 0,
    /// Number of relocations.
    pub s_nreloc: u32 = 0,
    /// Section flags (`STYP_*`).
    pub s_flags: u32 = 0,

    /// Parse an XCOFF32 (40-byte) or XCOFF64 (72-byte) section header at `off`.
    pub static fn parse(file_data: []const u8, off: usize, sec_idx: usize, is_64: bool): ReadObjError!XcoffSection {
        const esz: usize = if (is_64) 72 else 40;
        if (off + esz > file_data.len) { return ReadObjError.UnexpectedEof; }
        const sn: [8]u8 = [
            file_data[off], file_data[off + 1], file_data[off + 2], file_data[off + 3],
            file_data[off + 4], file_data[off + 5], file_data[off + 6], file_data[off + 7],
        ];
        if (is_64) {
            return XcoffSection {
                file_data: file_data,
                section_index: SectionIndex.new(sec_idx),
                s_name: sn,
                s_paddr: xcoffReadU64(file_data, off + 8)?,
                s_vaddr: xcoffReadU64(file_data, off + 16)?,
                s_size: xcoffReadU64(file_data, off + 24)?,
                s_scnptr: xcoffReadU64(file_data, off + 32)?,
                s_relptr: xcoffReadU64(file_data, off + 40)?,
                s_nreloc: xcoffReadU32(file_data, off + 56)?,
                s_flags: xcoffReadU32(file_data, off + 64)?,
            };
        }
        return XcoffSection {
            file_data: file_data,
            section_index: SectionIndex.new(sec_idx),
            s_name: sn,
            s_paddr: (xcoffReadU32(file_data, off + 8)?) as u64,
            s_vaddr: (xcoffReadU32(file_data, off + 12)?) as u64,
            s_size: (xcoffReadU32(file_data, off + 16)?) as u64,
            s_scnptr: (xcoffReadU32(file_data, off + 20)?) as u64,
            s_relptr: (xcoffReadU32(file_data, off + 24)?) as u64,
            s_nreloc: (xcoffReadU16(file_data, off + 32)?) as u32,
            s_flags: xcoffReadU32(file_data, off + 36)?,
        };
    }

    /// Classify XCOFF `s_flags` into a `SectionKind`.
    pub fn classifyKind(): SectionKind {
        const low = _.s_flags & 0xFFFF;
        if (low == STYP_TEXT) { return SectionKind.text(); }
        if (low == STYP_DATA) { return SectionKind.data(); }
        if (low == STYP_BSS) { return SectionKind.uninitializedData(); }
        if (low == STYP_TDATA) { return SectionKind.tls(); }
        if (low == STYP_TBSS) { return SectionKind.uninitializedTls(); }
        if (low == STYP_DWARF) { return SectionKind.debug(); }
        return SectionKind.other();
    }
}

impl XcoffSectionHeader for XcoffSection {
    fn sName(): [8]u8 { return _.s_name; }
    fn sPaddr(): u64 { return _.s_paddr; }
    fn sVaddr(): u64 { return _.s_vaddr; }
    fn sSize(): u64 { return _.s_size; }
    fn sScnptr(): u64 { return _.s_scnptr; }
    fn sRelptr(): u64 { return _.s_relptr; }
    fn sNreloc(): u32 { return _.s_nreloc; }
    fn sFlags(): u32 { return _.s_flags; }
}

impl ObjectSection for XcoffSection {
    fn index(): SectionIndex { return _.section_index; }
    fn address(): u64 { return _.s_vaddr; }
    fn size(): u64 { return _.s_size; }
    fn alignment(): u64 { return 1; }
    fn fileRange(): FileRange? {
        if (_.s_scnptr == 0 || (_.s_flags & 0xFFFF) == STYP_BSS || (_.s_flags & 0xFFFF) == STYP_TBSS) {
            return null;
        }
        return FileRange { offset: _.s_scnptr, size: _.s_size };
    }
    fn data(): ReadObjError![]const u8 {
        if (_.s_scnptr == 0) { return _.file_data[0..0]; }
        const start = _.s_scnptr as usize;
        const byte_len = _.s_size as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)? {
        if (range_addr < _.s_vaddr) { return null; }
        const rel = range_addr - _.s_vaddr;
        const raw = _.data()?;
        if ((rel as usize) > raw.len || (range_size as usize) > raw.len - (rel as usize)) {
            return null;
        }
        return raw[(rel as usize)..((rel + range_size) as usize)];
    }
    fn compressedFileRange(): ReadObjError!CompressedFileRange {
        return CompressedFileRange.none(_.s_scnptr, _.s_size);
    }
    fn compressedData(): ReadObjError!CompressedData {
        const raw = _.data()?;
        return CompressedData.none(raw);
    }
    fn nameBytes(): ReadObjError![]const u8 { return trimNulBytes(_.s_name[0..8]); }
    fn segmentNameBytes(): ReadObjError!([]const u8)? { return null; }
    fn kind(): SectionKind { return _.classifyKind(); }
    fn relocationCount(): usize { return _.s_nreloc as usize; }
    fn flags(): SectionFlags { return SectionFlags.xcoff(_.s_flags); }
}

/// Decoded XCOFF32/64 symbol implementing `XcoffSymbolTrait` and `ObjectSymbol`.
@cfg(FEATURE_OBJECT_XCOFF)
@[derive(Clone, Copy, Debug)]
pub struct ParsedXcoffSymbol {
    /// Symbol index.
    pub sym_index: SymbolIndex = SymbolIndex { index: 0 },
    /// Symbol value / virtual address.
    pub n_value: u64 = 0,
    /// Signed section number.
    pub n_scnum: i16 = 0,
    /// Symbol type word.
    pub n_type: u16 = 0,
    /// Storage class.
    pub n_sclass: u8 = 0,
    /// Number of auxiliary entries.
    pub n_numaux: u8 = 0,
    /// Resolved symbol name bytes.
    pub name: []const u8,
}

impl XcoffSymbolTrait for ParsedXcoffSymbol {
    fn nValue(): u64 { return _.n_value; }
    fn nScnum(): i16 { return _.n_scnum; }
    fn nType(): u16 { return _.n_type; }
    fn nSclass(): u8 { return _.n_sclass; }
    fn nNumaux(): u8 { return _.n_numaux; }
}

impl ObjectSymbol for ParsedXcoffSymbol {
    fn index(): SymbolIndex { return _.sym_index; }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn address(): u64 { return _.n_value; }
    fn size(): u64 { return 0; }
    fn kind(): SymbolKind {
        if (_.n_sclass == XCOFF_C_FILE) { return SymbolKind.File; }
        if ((_.n_type & 0x20) != 0) { return SymbolKind.Text; }
        return SymbolKind.Data;
    }
    fn section(): SymbolSection {
        if (_.n_scnum == N_UNDEF) { return SymbolSection.undefinedSection(); }
        if (_.n_scnum == N_ABS) { return SymbolSection.absolute(); }
        if (_.n_scnum == N_DEBUG) { return SymbolSection.none(); }
        if (_.n_scnum > 0) { return SymbolSection.inSection(SectionIndex.new(_.n_scnum as usize)); }
        return SymbolSection.unknown();
    }
    fn sectionIndex(): SectionIndex? { return _.section().index(); }
    fn isUndefined(): bool { return _.n_scnum == N_UNDEF; }
    fn isDefinition(): bool { return _.n_scnum > 0 || _.n_scnum == N_ABS; }
    fn isCommon(): bool { return false; }
    fn isWeak(): bool { return _.n_sclass == XCOFF_C_WEAKEXT; }
    fn scope(): SymbolScope {
        if (_.n_sclass == XCOFF_C_EXT || _.n_sclass == XCOFF_C_WEAKEXT) { return SymbolScope.Dynamic; }
        if (_.n_sclass == XCOFF_C_STAT || _.n_sclass == XCOFF_C_HIDEXT) { return SymbolScope.Compilation; }
        return SymbolScope.Unknown;
    }
    fn isGlobal(): bool { return _.n_sclass == XCOFF_C_EXT || _.n_sclass == XCOFF_C_WEAKEXT; }
    fn isLocal(): bool { return _.n_sclass == XCOFF_C_STAT || _.n_sclass == XCOFF_C_HIDEXT; }
    fn flags(): SymbolFlags { return SymbolFlags.xcoff(_.n_sclass, 0, 0, null); }
}

/// Decoded XCOFF relocation entry implementing `XcoffRel`.
@cfg(FEATURE_OBJECT_XCOFF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedXcoffRel {
    /// Virtual address of the relocation site.
    pub vaddr: u64 = 0,
    /// Symbol table index.
    pub symndx: u32 = 0,
    /// Relocation bit length / flags.
    pub rsize: u8 = 0,
    /// Relocation type.
    pub rtype: u8 = 0,

    /// Parse an XCOFF32 (10-byte) or XCOFF64 (14-byte) relocation at `off`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool): ReadObjError!ParsedXcoffRel {
        if (is_64) {
            if (off + 14 > data.len) { return ReadObjError.UnexpectedEof; }
            return ParsedXcoffRel {
                vaddr: xcoffReadU64(data, off)?,
                symndx: xcoffReadU32(data, off + 8)?,
                rsize: data[off + 12],
                rtype: data[off + 13],
            };
        }
        if (off + 10 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedXcoffRel {
            vaddr: (xcoffReadU32(data, off)?) as u64,
            symndx: xcoffReadU32(data, off + 4)?,
            rsize: data[off + 8],
            rtype: data[off + 9],
        };
    }

    /// Convert to a generic `Relocation`.
    pub fn toRelocation(): Relocation {
        return Relocation {
            offset: _.vaddr,
            target: RelocationTarget.symbol(SymbolIndex.new(_.symndx as usize)),
            addend: 0,
            implicit_addend: true,
            flags: RelocationFlags.xcoff(_.rtype, _.rsize),
        };
    }
}

impl XcoffRel for ParsedXcoffRel {
    fn rVaddr(): u64 { return _.vaddr; }
    fn rSymndx(): u32 { return _.symndx; }
    fn rRsize(): u8 { return _.rsize; }
    fn rRtype(): u8 { return _.rtype; }
}

/// A parsed AIX XCOFF32 or XCOFF64 file implementing `Object` (`object::read::xcoff::XcoffFile`).
@cfg(FEATURE_OBJECT_XCOFF)
@[derive(Clone, Copy, Debug)]
pub struct XcoffFile {
    /// Complete XCOFF file bytes.
    pub data: []const u8,
    /// Decoded file header.
    pub header: ParsedXcoffHeader,
    /// File offset where the section header table starts.
    pub sections_offset: usize = 24,

    /// Parse an XCOFF32 or XCOFF64 file from `data`.
    pub static fn parse(data: []const u8): ReadObjError!XcoffFile {
        const hdr = ParsedXcoffHeader.parse(data)?;
        return XcoffFile {
            data: data,
            header: hdr,
            sections_offset: hdr.header_size + (hdr.opthdr as usize),
        };
    }

    /// Parse the `idx`-th XCOFF section (0-based).
    pub fn sectionAt(idx: usize): ReadObjError!XcoffSection? {
        if (idx >= (_.header.nscns as usize)) { return null; }
        const esz: usize = if (_.header.is_64) 72 else 40;
        return XcoffSection.parse(_.data, _.sections_offset + idx * esz, idx + 1, _.header.is_64);
    }
}

impl Object for XcoffFile {
    fn architecture(): Architecture {
        if (_.header.is_64) { return Architecture.PowerPc64; }
        return Architecture.PowerPc;
    }
    fn subArchitecture(): SubArchitecture? { return null; }
    fn endianness(): Endianness { return Endianness.Big; }
    fn isLittleEndian(): bool { return false; }
    fn is64(): bool { return _.header.is_64; }
    fn format(): BinaryFormat { return BinaryFormat.Xcoff; }
    fn kind(): ObjectKind {
        if ((_.header.file_flags & XCOFF_F_SHROBJ) != 0) { return ObjectKind.Dynamic; }
        if ((_.header.file_flags & XCOFF_F_EXEC) != 0) { return ObjectKind.Executable; }
        return ObjectKind.Relocatable;
    }
    fn hasDebugSymbols(): bool { return false; }
    fn machUuid(): ReadObjError!([16]u8)? { return null; }
    fn buildId(): ReadObjError!([]const u8)? { return null; }
    fn gnuDebuglink(): ReadObjError!([]const u8)? { return null; }
    fn pdbInfo(): ReadObjError!CodeView? { return null; }
    fn entry(): u64 { return 0; }
    fn relativeAddressBase(): u64 { return 0; }
    fn flags(): FileFlags { return FileFlags.xcoff(_.header.file_flags); }
    fn segmentCount(): usize { return 0; }
    fn sectionCount(): usize { return _.header.nscns as usize; }
    fn symbolCount(): usize { return _.header.nsyms as usize; }
    fn dynamicSymbolCount(): usize { return 0; }
    fn comdatCount(): usize { return 0; }
}
