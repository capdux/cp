// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 section headers, sections, compression headers, COMDAT groups,
// GNU symbol versioning, and build attributes mirroring
// `object::read::elf::{section, compression, comdat, version, attributes}`.

import {
    ComdatKind,
    CompressionFormat,
    Endianness,
    SectionFlags,
    SectionKind,
} from "../common.cp";
import {
    SHT_NULL,
    SHT_PROGBITS,
    SHT_SYMTAB,
    SHT_STRTAB,
    SHT_RELA,
    SHT_HASH,
    SHT_DYNAMIC,
    SHT_NOTE,
    SHT_NOBITS,
    SHT_REL,
    SHT_DYNSYM,
    SHT_INIT_ARRAY,
    SHT_FINI_ARRAY,
    SHT_PREINIT_ARRAY,
    SHT_GROUP,
    SHT_SYMTAB_SHNDX,
    SHT_RELR,
    SHT_GNU_HASH,
    SHT_GNU_VERDEF,
    SHT_GNU_VERNEED,
    SHT_GNU_VERSYM,
    SHF_WRITE,
    SHF_ALLOC,
    SHF_EXECINSTR,
    SHF_MERGE,
    SHF_STRINGS,
    SHF_TLS,
    SHF_COMPRESSED,
    ELFCOMPRESS_ZLIB,
    ELFCOMPRESS_ZSTD,
    GRP_COMDAT,
    VERSYM_HIDDEN,
    VERSYM_VERSION,
} from "../elf.cp";
import {
    CompressedData,
    CompressedFileRange,
    FileRange,
    ReadObjError,
    SectionIndex,
    StringTable,
    SymbolIndex,
    bytesStartsWith,
    readUleb128,
} from "./mod.cp";
import { ObjectComdat, ObjectSection } from "./traits.cp";
import { gnuCompressedData, gnuCompressedFileRange, isGnuCompressedSectionName } from "./gnu_compression.cp";
import { ElfFile, elfReadU16, elfReadU32, elfReadU64 } from "./elf_file.cp";

const FEATURE_OBJECT_ELF: bool = true;
const FEATURE_OBJECT_COMPRESSION: bool = true;

// ============================================================================
// ELF Section & Compression Header Traits
// ============================================================================

/// A trait for generic access to `ElfSectionHeader32` and `ElfSectionHeader64`
/// mirroring `object::read::elf::SectionHeader`.
@cfg(FEATURE_OBJECT_ELF)
pub trait ElfSectionHeader {
    /// Offset into the section header string table (`sh_name`).
    fn shName(): u32;
    /// Section type (`sh_type`).
    fn shType(): u32;
    /// Section flags (`sh_flags`).
    fn shFlags(): u64;
    /// Virtual address in memory (`sh_addr`).
    fn shAddr(): u64;
    /// File offset of section contents (`sh_offset`).
    fn shOffset(): u64;
    /// Section size in bytes (`sh_size`).
    fn shSize(): u64;
    /// Associated section index (`sh_link`).
    fn shLink(): u32;
    /// Extra section information (`sh_info`).
    fn shInfo(): u32;
    /// Address alignment constraint (`sh_addralign`).
    fn shAddralign(): u64;
    /// Entry size for fixed-size tables (`sh_entsize`).
    fn shEntsize(): u64;
}

/// A trait for generic access to `ElfCompressionHeader32` and `ElfCompressionHeader64`
/// mirroring `object::read::elf::CompressionHeader`.
@cfg(FEATURE_OBJECT_COMPRESSION)
pub trait ElfCompressionHeader {
    /// Compression algorithm (`ELFCOMPRESS_ZLIB` or `ELFCOMPRESS_ZSTD`).
    fn chType(): u32;
    /// Uncompressed data size in bytes.
    fn chSize(): u64;
    /// Required alignment of the uncompressed data.
    fn chAddralign(): u64;
}

// ============================================================================
// Parsed ELF Section Header & Compression Header
// ============================================================================

/// Decoded ELF32 or ELF64 section header implementing `ElfSectionHeader`.
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedElfSectionHeader {
    /// String table offset of section name.
    pub name_off: u32 = 0,
    /// Section type (`SHT_*`).
    pub sh_type: u32 = 0,
    /// Section flags (`SHF_*`).
    pub sh_flags: u64 = 0,
    /// Virtual address.
    pub sh_addr: u64 = 0,
    /// File offset.
    pub sh_offset: u64 = 0,
    /// Size in bytes.
    pub sh_size: u64 = 0,
    /// Section link index.
    pub sh_link: u32 = 0,
    /// Section info field.
    pub sh_info: u32 = 0,
    /// Alignment.
    pub sh_addralign: u64 = 0,
    /// Entry size.
    pub sh_entsize: u64 = 0,

    /// Parse an ELF32 or ELF64 section header from `data` at `off`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool, endian: Endianness): ReadObjError!ParsedElfSectionHeader {
        if (is_64) {
            if (off + 64 > data.len) { return ReadObjError.UnexpectedEof; }
            return ParsedElfSectionHeader {
                name_off: elfReadU32(data, off, endian)?,
                sh_type: elfReadU32(data, off + 4, endian)?,
                sh_flags: elfReadU64(data, off + 8, endian)?,
                sh_addr: elfReadU64(data, off + 16, endian)?,
                sh_offset: elfReadU64(data, off + 24, endian)?,
                sh_size: elfReadU64(data, off + 32, endian)?,
                sh_link: elfReadU32(data, off + 40, endian)?,
                sh_info: elfReadU32(data, off + 44, endian)?,
                sh_addralign: elfReadU64(data, off + 48, endian)?,
                sh_entsize: elfReadU64(data, off + 56, endian)?,
            };
        }
        if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedElfSectionHeader {
            name_off: elfReadU32(data, off, endian)?,
            sh_type: elfReadU32(data, off + 4, endian)?,
            sh_flags: (elfReadU32(data, off + 8, endian)?) as u64,
            sh_addr: (elfReadU32(data, off + 12, endian)?) as u64,
            sh_offset: (elfReadU32(data, off + 16, endian)?) as u64,
            sh_size: (elfReadU32(data, off + 20, endian)?) as u64,
            sh_link: elfReadU32(data, off + 24, endian)?,
            sh_info: elfReadU32(data, off + 28, endian)?,
            sh_addralign: (elfReadU32(data, off + 32, endian)?) as u64,
            sh_entsize: (elfReadU32(data, off + 36, endian)?) as u64,
        };
    }

    /// Classify this section header into a format-independent `SectionKind`.
    pub fn classifyKind(): SectionKind {
        match (_.sh_type) {
            SHT_PROGBITS => {
                if ((_.sh_flags & (SHF_ALLOC as u64)) != 0) {
                    if ((_.sh_flags & (SHF_EXECINSTR as u64)) != 0) {
                        return SectionKind.text();
                    }
                    if ((_.sh_flags & (SHF_TLS as u64)) != 0) {
                        return SectionKind.tls();
                    }
                    if ((_.sh_flags & (SHF_WRITE as u64)) != 0) {
                        return SectionKind.data();
                    }
                    if ((_.sh_flags & (SHF_STRINGS as u64)) != 0) {
                        return SectionKind.readOnlyString();
                    }
                    return SectionKind.readOnlyData();
                }
                if ((_.sh_flags & (SHF_STRINGS as u64)) != 0) {
                    return SectionKind.otherString();
                }
                return SectionKind.other();
            }
            SHT_NOBITS => {
                if ((_.sh_flags & (SHF_TLS as u64)) != 0) {
                    return SectionKind.uninitializedTls();
                }
                return SectionKind.uninitializedData();
            }
            SHT_NOTE => { return SectionKind.note(); }
            SHT_NULL => { return SectionKind.metadata(); }
            SHT_SYMTAB => { return SectionKind.metadata(); }
            SHT_STRTAB => { return SectionKind.metadata(); }
            SHT_RELA => { return SectionKind.metadata(); }
            SHT_REL => { return SectionKind.metadata(); }
            SHT_RELR => { return SectionKind.metadata(); }
            SHT_HASH => { return SectionKind.metadata(); }
            SHT_GNU_HASH => { return SectionKind.metadata(); }
            SHT_DYNAMIC => { return SectionKind.metadata(); }
            SHT_DYNSYM => { return SectionKind.metadata(); }
            SHT_GROUP => { return SectionKind.metadata(); }
            SHT_SYMTAB_SHNDX => { return SectionKind.metadata(); }
            SHT_INIT_ARRAY => { return SectionKind.data(); }
            SHT_FINI_ARRAY => { return SectionKind.data(); }
            SHT_PREINIT_ARRAY => { return SectionKind.data(); }
            _ => { return SectionKind.elf(_.sh_type); }
        }
    }
}

impl ElfSectionHeader for ParsedElfSectionHeader {
    fn shName(): u32 { return _.name_off; }
    fn shType(): u32 { return _.sh_type; }
    fn shFlags(): u64 { return _.sh_flags; }
    fn shAddr(): u64 { return _.sh_addr; }
    fn shOffset(): u64 { return _.sh_offset; }
    fn shSize(): u64 { return _.sh_size; }
    fn shLink(): u32 { return _.sh_link; }
    fn shInfo(): u32 { return _.sh_info; }
    fn shAddralign(): u64 { return _.sh_addralign; }
    fn shEntsize(): u64 { return _.sh_entsize; }
}

/// Decoded ELF32 or ELF64 `SHF_COMPRESSED` header implementing `ElfCompressionHeader`.
@cfg(FEATURE_OBJECT_COMPRESSION)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedElfCompressionHeader {
    /// Compression algorithm (`ELFCOMPRESS_ZLIB`, `ELFCOMPRESS_ZSTD`).
    pub ch_type: u32 = 0,
    /// Uncompressed size in bytes.
    pub ch_size: u64 = 0,
    /// Uncompressed alignment.
    pub ch_addralign: u64 = 0,
    /// Header size in bytes (12 for ELF32, 24 for ELF64).
    pub header_size: usize = 24,

    /// Parse an ELF compression header from `data`.
    pub static fn parse(data: []const u8, is_64: bool, endian: Endianness): ReadObjError!ParsedElfCompressionHeader {
        if (is_64) {
            if (data.len < 24) { return ReadObjError.InvalidCompression; }
            return ParsedElfCompressionHeader {
                ch_type: elfReadU32(data, 0, endian)?,
                ch_size: elfReadU64(data, 8, endian)?,
                ch_addralign: elfReadU64(data, 16, endian)?,
                header_size: 24,
            };
        }
        if (data.len < 12) { return ReadObjError.InvalidCompression; }
        return ParsedElfCompressionHeader {
            ch_type: elfReadU32(data, 0, endian)?,
            ch_size: (elfReadU32(data, 4, endian)?) as u64,
            ch_addralign: (elfReadU32(data, 8, endian)?) as u64,
            header_size: 12,
        };
    }

    /// Map `ch_type` to a `CompressionFormat`.
    pub fn format(): CompressionFormat {
        if (_.ch_type == ELFCOMPRESS_ZLIB) { return CompressionFormat.Zlib; }
        if (_.ch_type == ELFCOMPRESS_ZSTD) { return CompressionFormat.Zstd; }
        return CompressionFormat.Unknown;
    }
}

impl ElfCompressionHeader for ParsedElfCompressionHeader {
    fn chType(): u32 { return _.ch_type; }
    fn chSize(): u64 { return _.ch_size; }
    fn chAddralign(): u64 { return _.ch_addralign; }
}

// ============================================================================
// ElfSection & ElfComdat
// ============================================================================

/// A section inside an ELF file implementing `ObjectSection` (`object::read::elf::ElfSection`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfSection {
    /// Complete ELF file data.
    pub file_data: []const u8,
    /// Section index.
    pub section_index: SectionIndex = SectionIndex { index: 0 },
    /// Decoded section header.
    pub header: ParsedElfSectionHeader,
    /// Resolved section name bytes.
    pub name: []const u8,
    /// True if ELF64.
    pub is_64: bool = true,
    /// File endianness.
    pub endian: Endianness = Endianness.Little,
}

impl ObjectSection for ElfSection {
    fn index(): SectionIndex { return _.section_index; }
    fn address(): u64 { return _.header.sh_addr; }
    fn size(): u64 { return _.header.sh_size; }
    fn alignment(): u64 { return _.header.sh_addralign; }
    fn fileRange(): FileRange? {
        if (_.header.sh_type == SHT_NOBITS) {
            return null;
        }
        return FileRange { offset: _.header.sh_offset, size: _.header.sh_size };
    }
    fn data(): ReadObjError![]const u8 {
        if (_.header.sh_type == SHT_NOBITS) {
            return _.file_data[0..0];
        }
        const start = _.header.sh_offset as usize;
        const byte_len = _.header.sh_size as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)? {
        if (_.header.sh_type == SHT_NOBITS || range_addr < _.header.sh_addr) {
            return null;
        }
        const rel = range_addr - _.header.sh_addr;
        if (rel > _.header.sh_size || range_size > _.header.sh_size - rel) {
            return null;
        }
        const start = (_.header.sh_offset + rel) as usize;
        const byte_len = range_size as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn compressedFileRange(): ReadObjError!CompressedFileRange {
        if (_.header.sh_type == SHT_NOBITS) {
            return CompressedFileRange.none(0, 0);
        }
        if ((_.header.sh_flags & (SHF_COMPRESSED as u64)) != 0) {
            const raw = _.data()?;
            const ch = ParsedElfCompressionHeader.parse(raw, _.is_64, _.endian)?;
            return CompressedFileRange {
                format: ch.format(),
                offset: _.header.sh_offset + (ch.header_size as u64),
                compressed_size: _.header.sh_size - (ch.header_size as u64),
                uncompressed_size: ch.ch_size,
            };
        }
        if (isGnuCompressedSectionName(_.name)) {
            return gnuCompressedFileRange(_.file_data, _.header.sh_offset, _.header.sh_size);
        }
        return CompressedFileRange.none(_.header.sh_offset, _.header.sh_size);
    }
    fn compressedData(): ReadObjError!CompressedData {
        const raw = _.data()?;
        if ((_.header.sh_flags & (SHF_COMPRESSED as u64)) != 0) {
            const ch = ParsedElfCompressionHeader.parse(raw, _.is_64, _.endian)?;
            return CompressedData {
                format: ch.format(),
                data: raw[ch.header_size..raw.len],
                uncompressed_size: ch.ch_size,
            };
        }
        if (isGnuCompressedSectionName(_.name)) {
            return gnuCompressedData(raw);
        }
        return CompressedData.none(raw);
    }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn segmentNameBytes(): ReadObjError!([]const u8)? { return null; }
    fn kind(): SectionKind { return _.header.classifyKind(); }
    fn relocationCount(): usize { return 0; }
    fn flags(): SectionFlags { return SectionFlags.elf(_.header.sh_flags); }
}

/// An ELF COMDAT `SHT_GROUP` section implementing `ObjectComdat` (`object::read::elf::ElfComdat`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfComdat {
    /// Raw group section data (leading `u32` flags followed by `u32` section indices).
    pub data: []const u8,
    /// Symbol index from `sh_info`.
    pub sym_index: SymbolIndex = SymbolIndex { index: 0 },
    /// Group symbol name bytes.
    pub name: []const u8,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,

    /// Return the raw group flags word (first `u32` in the group section).
    pub fn groupFlags(): ReadObjError!u32 {
        return elfReadU32(_.data, 0, _.endian);
    }

    /// Return the `i`-th member section index in this COMDAT group.
    pub fn memberSection(i: usize): ReadObjError!SectionIndex? {
        const off = 4 + i * 4;
        if (off + 4 > _.data.len) {
            return null;
        }
        const raw = elfReadU32(_.data, off, _.endian)?;
        return SectionIndex.new(raw as usize);
    }
}

impl ObjectComdat for ElfComdat {
    fn kind(): ComdatKind {
        const fl = _.groupFlags() catch 0;
        if (fl == GRP_COMDAT) { return ComdatKind.Any; }
        return ComdatKind.Unknown;
    }
    fn symbol(): SymbolIndex { return _.sym_index; }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn sectionCount(): usize {
        if (_.data.len <= 4) { return 0; }
        return (_.data.len - 4) / 4;
    }
}

// ============================================================================
// Section Table Lookup Helpers
// ============================================================================

/// Read the section header string table (`shstrtab`) for an `ElfFile`.
@cfg(FEATURE_OBJECT_ELF)
pub fn elfSectionStringTable(file: ElfFile): ReadObjError!StringTable {
    if (file.header.shoff == 0 || file.shstr_index >= file.num_sections) {
        return StringTable.new(file.data[0..0]);
    }
    const entry_sz = file.header.shentsize as usize;
    const off = (file.header.shoff as usize) + file.shstr_index * entry_sz;
    const sh = ParsedElfSectionHeader.parse(file.data, off, file.header.is_64, file.header.endian)?;
    const start = sh.sh_offset as usize;
    const byte_len = sh.sh_size as usize;
    if (start > file.data.len || byte_len > file.data.len - start) {
        return ReadObjError.UnexpectedEof;
    }
    return StringTable.new(file.data[start..(start + byte_len)]);
}

/// Read the `idx`-th `ElfSection` from an `ElfFile`.
@cfg(FEATURE_OBJECT_ELF)
pub fn elfSectionAt(file: ElfFile, idx: usize): ReadObjError!ElfSection? {
    if (file.header.shoff == 0 || idx >= file.num_sections) {
        return null;
    }
    const entry_sz = file.header.shentsize as usize;
    const off = (file.header.shoff as usize) + idx * entry_sz;
    const sh = ParsedElfSectionHeader.parse(file.data, off, file.header.is_64, file.header.endian)?;
    const strtab = elfSectionStringTable(file)?;
    const sname = strtab.get(sh.name_off) catch file.data[0..0];
    return ElfSection {
        file_data: file.data,
        section_index: SectionIndex.new(idx),
        header: sh,
        name: sname,
        is_64: file.header.is_64,
        endian: file.header.endian,
    };
}

// ============================================================================
// GNU Symbol Versioning (`SHT_GNU_VERSYM` / `VERDEF` / `VERNEED`) & Attributes
// ============================================================================

/// Resolved symbol version entry (`object::read::elf::VersionIndex`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfVersionIndex {
    /// Raw 16-bit `ElfVersym` value.
    pub raw: u16 = 0,

    /// Version index number (low 15 bits).
    pub fn index(): u16 {
        return _.raw & VERSYM_VERSION;
    }

    /// True if the symbol is local (`index == 0`).
    pub fn isLocal(): bool {
        return _.index() == 0;
    }

    /// True if the symbol is global unversioned (`index == 1`).
    pub fn isGlobal(): bool {
        return _.index() == 1;
    }

    /// True if the symbol version is hidden (`VERSYM_HIDDEN`).
    pub fn isHidden(): bool {
        return (_.raw & VERSYM_HIDDEN) != 0;
    }
}

/// Parsed GNU symbol version entry (`object::read::elf::Version`).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfVersion {
    /// Version name bytes (e.g., `GLIBC_2.34`).
    pub name: []const u8,
    /// ELF hash of the version name.
    pub hash: u32 = 0,
    /// True if this version is a definition (`VERDEF`), false if needed (`VERNEED`).
    pub is_def: bool = false,
}

/// Parsed ELF build attributes section (`.ARM.attributes`, `.riscv.attributes`, etc.).
@cfg(FEATURE_OBJECT_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfAttributesSection {
    /// Format version byte (must be `'A'` = `0x41`).
    pub version: u8 = 0x41,
    /// Raw subsection bytes following the version byte.
    pub data: []const u8,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,

    /// Parse an ELF build attributes section from `data`.
    pub static fn parse(data: []const u8, endian: Endianness): ReadObjError!ElfAttributesSection {
        if (data.len < 1 || data[0] != 0x41) {
            return ReadObjError.InvalidSection;
        }
        return ElfAttributesSection {
            version: data[0],
            data: data[1..data.len],
            endian: endian,
        };
    }

    /// Decode a single `(tag, uleb128_value)` pair starting at `offset` in `_.data`.
    pub fn readTagValue(offset: usize): ReadObjError!u64 {
        const tag_res = readUleb128(_.data, offset)?;
        const val_res = readUleb128(_.data, tag_res.next_offset)?;
        return val_res.value;
    }
}
