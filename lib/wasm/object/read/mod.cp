// Source: crates.io/object (https://github.com/gimli-rs/object)
// Core binary object reading types, error handling, caches, string tables,
// symbol maps, imports/exports, relocations, and file-kind detection mirroring
// `object::read` (`mod.rs`, `read_ref.rs`, `read_cache.rs`, `util.rs`).

import {
    Architecture,
    BinaryFormat,
    ComdatKind,
    CompressionFormat,
    Endianness,
    FileFlags,
    RelocationEncoding,
    RelocationFlags,
    RelocationFlagsKind,
    RelocationKind,
    SectionFlags,
    SectionKind,
    SubArchitecture,
    SymbolFlags,
    SymbolKind,
    SymbolScope,
} from "../common.cp";
import { PodError, Bytes } from "../pod.cp";
import { u16FromBeBytes, u16FromLeBytes, u32FromBeBytes, u32FromLeBytes, u64FromBeBytes, u64FromLeBytes } from "../endian.cp";

const FEATURE_OBJECT_READ_CORE: bool = true;
const FEATURE_OBJECT_READ_CACHE: bool = true;
const FEATURE_OBJECT_COMPRESSION: bool = true;
const FEATURE_OBJECT_UNALIGNED: bool = true;

// ============================================================================
// Core Read Errors & Traits
// ============================================================================

/// Error returned when reading or parsing an object file fails.
pub err ReadObjError {
    /// Input file is too short or truncated.
    UnexpectedEof,
    /// Invalid file magic bytes or unrecognized format.
    InvalidMagic,
    /// Invalid or corrupt header field.
    InvalidHeader,
    /// Invalid section header or out-of-range section index.
    InvalidSection,
    /// Invalid segment / program header.
    InvalidSegment,
    /// Invalid symbol table or out-of-range symbol index.
    InvalidSymbol,
    /// Invalid relocation entry.
    InvalidRelocation,
    /// Invalid string table offset or missing NUL terminator.
    InvalidString,
    /// Invalid COMDAT group.
    InvalidComdat,
    /// Invalid archive member header or symbol table.
    InvalidArchive,
    /// Invalid compressed section header or unsupported compression format.
    InvalidCompression,
    /// Arithmetic overflow when computing file offset or size.
    Overflow,
    /// Unsupported binary format or architecture feature.
    Unsupported,
    /// Underlying I/O or cache read failure.
    IoError,
}

/// Trait mirroring `object::read::ReadError` for attaching parse context to errors.
pub trait ReadError {
    /// Return true if this value represents an error condition.
    fn isReadError(): bool;
    /// Return the error message associated with this read error.
    fn readErrorMessage(): string;
}

/// Trait mirroring `object::read::ReadRef` for random-access reading from a byte source.
pub trait ReadRef {
    /// Total length of the underlying data source in bytes.
    fn totalLen(): u64;
    /// Read a contiguous slice of `size` bytes starting at `offset`.
    fn readBytesAt(offset: u64, size: u64): ReadObjError![]const u8;
    /// Read a slice of bytes starting at `offset` until the end or `max_size`.
    fn readBytesAtUntil(offset: u64, delimiter: u8): ReadObjError![]const u8;
}

/// Trait mirroring `object::read::ReadCacheOps` for cached I/O backing stores.
@cfg(FEATURE_OBJECT_READ_CACHE)
pub trait ReadCacheOps {
    /// Return the total length of the underlying stream in bytes.
    fn streamLen(): ReadObjError!u64;
    /// Seek the stream to `pos` bytes from the beginning.
    fn seekTo(*_, pos: u64): ReadObjError!void;
    /// Read exact bytes into `buf`.
    fn readExact(*_, buf: []u8): ReadObjError!void;
}

/// Trait mirroring `object::read::SymbolMapEntry` for entries stored in a `SymbolMap`.
pub trait SymbolMapEntry {
    /// Return the starting virtual address of this symbol map entry.
    fn symbolAddress(): u64;
    /// Return the symbol name associated with this entry.
    fn symbolName(): string;
}

// ============================================================================
// High-Level Classification & Index Newtypes
// ============================================================================

/// The kind of an object file (executable, dynamic library, relocatable, core, etc.).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ObjectKind {
    /// Unknown object kind.
    Unknown,
    /// Relocatable object file (`.o`, `.obj`).
    Relocatable,
    /// Standalone executable binary.
    Executable,
    /// Shared/dynamic library (`.so`, `.dylib`, `.dll`).
    Dynamic,
    /// Core dump file.
    Core,
}

/// High-level binary file kind detected from magic bytes (`object::FileKind`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum FileKind {
    /// Unix/GNU/BSD/AIX archive (`.a`, `.lib`).
    Archive,
    /// Windows COFF relocatable object.
    Coff,
    /// Windows COFF bigobj relocatable object.
    CoffBig,
    /// Windows COFF import library member.
    CoffImport,
    /// Apple dyld shared cache.
    DyldCache,
    /// 32-bit ELF file.
    Elf32,
    /// 64-bit ELF file.
    Elf64,
    /// 32-bit Mach-O file.
    MachO32,
    /// 64-bit Mach-O file.
    MachO64,
    /// 32-bit Mach-O universal (fat) binary.
    MachOFat32,
    /// 64-bit Mach-O universal (fat) binary.
    MachOFat64,
    /// 32-bit PE/PE32 executable or DLL.
    Pe32,
    /// 64-bit PE32+ executable or DLL.
    Pe64,
    /// WebAssembly binary module.
    Wasm,
    /// 32-bit AIX XCOFF file.
    Xcoff32,
    /// 64-bit AIX XCOFF file.
    Xcoff64,

    /// Identify a binary file kind from its leading magic bytes.
    pub static fn parse(data: []const u8): ReadObjError!FileKind {
        if (data.len < 4) {
            return ReadObjError.UnexpectedEof;
        }
        // ELF: 0x7F 'E' 'L' 'F'
        if (data[0] == 0x7F && data[1] == 0x45 && data[2] == 0x4C && data[3] == 0x46) {
            if (data.len < 5) { return ReadObjError.UnexpectedEof; }
            if (data[4] == 1) { return FileKind.Elf32; }
            if (data[4] == 2) { return FileKind.Elf64; }
            return ReadObjError.InvalidMagic;
        }
        // WebAssembly: 0x00 'a' 's' 'm'
        if (data[0] == 0x00 && data[1] == 0x61 && data[2] == 0x73 && data[3] == 0x6D) {
            return FileKind.Wasm;
        }
        // Archive: "!<arch>\n", "!<thin>\n", "<bigaf>\n"
        if (data.len >= 8) {
            if (data[0] == 0x21 && data[1] == 0x3C && data[2] == 0x61 && data[3] == 0x72
                && data[4] == 0x63 && data[5] == 0x68 && data[6] == 0x3E && data[7] == 0x0A) {
                return FileKind.Archive;
            }
            if (data[0] == 0x21 && data[1] == 0x3C && data[2] == 0x74 && data[3] == 0x68
                && data[4] == 0x69 && data[5] == 0x6E && data[6] == 0x3E && data[7] == 0x0A) {
                return FileKind.Archive;
            }
            if (data[0] == 0x3C && data[1] == 0x62 && data[2] == 0x69 && data[3] == 0x67
                && data[4] == 0x61 && data[5] == 0x66 && data[6] == 0x3E && data[7] == 0x0A) {
                return FileKind.Archive;
            }
        }
        // Dyld shared cache: "dyld_v1 "
        if (data.len >= 8 && data[0] == 0x64 && data[1] == 0x79 && data[2] == 0x6C && data[3] == 0x64
            && data[4] == 0x5F && data[5] == 0x76 && data[6] == 0x31 && data[7] == 0x20) {
            return FileKind.DyldCache;
        }
        // Mach-O & Fat magic
        const b4: [4]u8 = [data[0], data[1], data[2], data[3]];
        const magic_be = u32FromBeBytes(b4);
        if (magic_be == 0xFEEDFACE || magic_be == 0xCEFAEDFE) {
            return FileKind.MachO32;
        }
        if (magic_be == 0xFEEDFACF || magic_be == 0xCFFAEDFE) {
            return FileKind.MachO64;
        }
        if (magic_be == 0xCAFEBABE || magic_be == 0xBEBAFECA) {
            return FileKind.MachOFat32;
        }
        if (magic_be == 0xCAFEBABF || magic_be == 0xBFBAFECA) {
            return FileKind.MachOFat64;
        }
        // PE: 'M' 'Z'
        if (data[0] == 0x4D && data[1] == 0x5A) {
            if (data.len >= 64) {
                const pe_off_b: [4]u8 = [data[60], data[61], data[62], data[63]];
                const pe_off = u32FromLeBytes(pe_off_b) as usize;
                if (pe_off + 26 <= data.len && data[pe_off] == 0x50 && data[pe_off + 1] == 0x45
                    && data[pe_off + 2] == 0 && data[pe_off + 3] == 0) {
                    const opt_b: [2]u8 = [data[pe_off + 24], data[pe_off + 25]];
                    const opt_magic = u16FromLeBytes(opt_b);
                    if (opt_magic == 0x010B) { return FileKind.Pe32; }
                    if (opt_magic == 0x020B) { return FileKind.Pe64; }
                }
            }
            return FileKind.Pe64;
        }
        // XCOFF: 0x01DF (32-bit), 0x01F7 (64-bit)
        const b2: [2]u8 = [data[0], data[1]];
        const magic16_be = u16FromBeBytes(b2);
        if (magic16_be == 0x01DF) { return FileKind.Xcoff32; }
        if (magic16_be == 0x01F7) { return FileKind.Xcoff64; }
        // COFF anonymous object (import / bigobj)
        const magic16_le = u16FromLeBytes(b2);
        if (magic16_le == 0x0000) {
            const m2_b: [2]u8 = [data[2], data[3]];
            if (u16FromLeBytes(m2_b) == 0xFFFF) {
                if (data.len >= 6) {
                    const ver_b: [2]u8 = [data[4], data[5]];
                    const ver = u16FromLeBytes(ver_b);
                    if (ver == 0) { return FileKind.CoffImport; }
                    if (ver >= 2) { return FileKind.CoffBig; }
                }
            }
        }
        // Standard COFF machine types
        if (magic16_le == 0x014C || magic16_le == 0x8664 || magic16_le == 0xAA64 || magic16_le == 0x01C4 || magic16_le == 0x5032 || magic16_le == 0x5064) {
            return FileKind.Coff;
        }
        return ReadObjError.InvalidMagic;
    }
}

/// The index used to identify a section in a file.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SectionIndex {
    /// Zero-based (or format-defined) section index.
    pub index: usize = 0,

    /// Construct a `SectionIndex`.
    pub static fn new(index: usize): SectionIndex {
        return SectionIndex { index: index };
    }
}

/// The index used to identify a symbol in a symbol table.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SymbolIndex {
    /// Zero-based symbol table index.
    pub index: usize = 0,

    /// Construct a `SymbolIndex`.
    pub static fn new(index: usize): SymbolIndex {
        return SymbolIndex { index: index };
    }
}

/// Discriminant for which section a symbol belongs to (`object::SymbolSection`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SymbolSectionKind {
    /// The section is unknown.
    Unknown,
    /// The section is not applicable for this symbol (file symbol).
    None,
    /// The symbol is undefined.
    Undefined,
    /// The symbol has an absolute value.
    Absolute,
    /// The symbol is a zero-initialized symbol that will be combined with duplicates.
    Common,
    /// The symbol is defined in a specific section.
    Section,
}

/// The section where a symbol is defined.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SymbolSection {
    /// Classification of the symbol's section.
    pub kind: SymbolSectionKind = SymbolSectionKind.Unknown,
    /// Section index when `kind == SymbolSectionKind.Section`.
    pub section: SectionIndex = SectionIndex { index: 0 },

    /// Unknown symbol section.
    pub static fn unknown(): SymbolSection {
        return SymbolSection { kind: SymbolSectionKind.Unknown, section: SectionIndex.new(0) };
    }

    /// Not applicable.
    pub static fn none(): SymbolSection {
        return SymbolSection { kind: SymbolSectionKind.None, section: SectionIndex.new(0) };
    }

    /// Undefined symbol.
    pub static fn undefinedSection(): SymbolSection {
        return SymbolSection { kind: SymbolSectionKind.Undefined, section: SectionIndex.new(0) };
    }

    /// Absolute symbol.
    pub static fn absolute(): SymbolSection {
        return SymbolSection { kind: SymbolSectionKind.Absolute, section: SectionIndex.new(0) };
    }

    /// Common symbol.
    pub static fn common(): SymbolSection {
        return SymbolSection { kind: SymbolSectionKind.Common, section: SectionIndex.new(0) };
    }

    /// Defined in the given section index.
    pub static fn inSection(idx: SectionIndex): SymbolSection {
        return SymbolSection { kind: SymbolSectionKind.Section, section: idx };
    }

    /// Return the section index if this symbol is defined in a concrete section.
    pub fn index(): SectionIndex? {
        if (_.kind == SymbolSectionKind.Section) {
            return _.section;
        }
        return null;
    }
}

/// Discriminant for the target of a relocation (`object::RelocationTarget`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum RelocationTargetKind {
    /// The target is a symbol.
    Symbol,
    /// The target is a section.
    Section,
    /// The offset is an absolute address.
    Absolute,
}

/// The target of a relocation.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct RelocationTarget {
    /// Target kind.
    pub kind: RelocationTargetKind = RelocationTargetKind.Absolute,
    /// Symbol or section index depending on `kind`.
    pub index: usize = 0,

    /// Target a symbol by index.
    pub static fn symbol(idx: SymbolIndex): RelocationTarget {
        return RelocationTarget { kind: RelocationTargetKind.Symbol, index: idx.index };
    }

    /// Target a section by index.
    pub static fn section(idx: SectionIndex): RelocationTarget {
        return RelocationTarget { kind: RelocationTargetKind.Section, index: idx.index };
    }

    /// Absolute relocation target.
    pub static fn absolute(): RelocationTarget {
        return RelocationTarget { kind: RelocationTargetKind.Absolute, index: 0 };
    }
}

/// A relocation entry read from a section (`object::Relocation`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Relocation {
    /// Virtual/section offset where the relocation applies.
    pub offset: u64 = 0,
    /// Target of the relocation.
    pub target: RelocationTarget = RelocationTarget { kind: RelocationTargetKind.Absolute, index: 0 },
    /// Constant addend applied to the relocation calculation.
    pub addend: i64 = 0,
    /// Whether the addend is stored implicitly at the relocation site.
    pub implicit_addend: bool = false,
    /// Format-specific or generic relocation flags.
    pub flags: RelocationFlags = RelocationFlags {
        kind: RelocationFlagsKind.Generic,
        reloc_kind: RelocationKind.Unknown,
        encoding: RelocationEncoding.Unknown,
        size: 0,
        r_type: 0,
        r_pcrel: false,
    },

    /// Return the generic relocation kind.
    pub fn kind(): RelocationKind {
        return _.flags.reloc_kind;
    }

    /// Return the generic relocation encoding.
    pub fn encoding(): RelocationEncoding {
        return _.flags.encoding;
    }

    /// Return the size in bits of the relocation site.
    pub fn size(): u8 {
        return _.flags.size;
    }

    /// Return true if the addend is implicit (stored in section data).
    pub fn hasImplicitAddend(): bool {
        return _.implicit_addend;
    }
}

/// A file range for a potentially compressed section (`object::CompressedFileRange`).
@cfg(FEATURE_OBJECT_COMPRESSION)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct CompressedFileRange {
    /// Compression format of the data.
    pub format: CompressionFormat = CompressionFormat.None,
    /// File offset of the compressed data.
    pub offset: u64 = 0,
    /// Size of the compressed data in bytes.
    pub compressed_size: u64 = 0,
    /// Size of the uncompressed data in bytes.
    pub uncompressed_size: u64 = 0,

    /// Construct an uncompressed file range.
    pub static fn none(offset: u64, size: u64): CompressedFileRange {
        return CompressedFileRange {
            format: CompressionFormat.None,
            offset: offset,
            compressed_size: size,
            uncompressed_size: size,
        };
    }

    /// Extract the compressed data slice from `data`.
    pub fn data(buf: []const u8): ReadObjError!CompressedData {
        const start = _.offset as usize;
        const len = _.compressed_size as usize;
        if (start > buf.len || len > buf.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return CompressedData {
            format: _.format,
            data: buf[start..(start + len)],
            uncompressed_size: _.uncompressed_size,
        };
    }
}

/// Potentially compressed section data (`object::CompressedData`).
@cfg(FEATURE_OBJECT_COMPRESSION)
@[derive(Clone, Copy, Debug)]
pub struct CompressedData {
    /// Compression format.
    pub format: CompressionFormat = CompressionFormat.None,
    /// Raw (possibly compressed) byte slice.
    pub data: []const u8,
    /// Uncompressed size in bytes.
    pub uncompressed_size: u64 = 0,

    /// Construct an uncompressed `CompressedData` wrapper.
    pub static fn none(data: []const u8): CompressedData {
        return CompressedData {
            format: CompressionFormat.None,
            data: data,
            uncompressed_size: data.len as u64,
        };
    }

    /// Return true if the data is compressed.
    pub fn isCompressed(): bool {
        return _.format != CompressionFormat.None;
    }
}

/// An imported symbol (`object::Import`).
@[derive(Clone, Copy, Debug)]
pub struct ObjectImport {
    /// Name of the imported symbol.
    pub name: []const u8,
    /// Name of the shared library providing the symbol.
    pub library: []const u8,
}

/// An exported symbol (`object::Export`).
@[derive(Clone, Copy, Debug)]
pub struct ObjectExport {
    /// Name of the exported symbol.
    pub name: []const u8,
    /// Virtual address of the exported symbol.
    pub address: u64 = 0,
}

/// CodeView PDB debug information embedded in a PE binary (`object::CodeView`).
@[derive(Clone, Copy, Debug)]
pub struct CodeView {
    /// 16-byte GUID identifying the PDB file.
    pub guid: [16]u8,
    /// Path to the PDB file.
    pub path: []const u8,
    /// Incremental build age counter.
    pub age: u32 = 0,
}

/// File range (offset + size) in bytes.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct FileRange {
    /// Byte offset from the start of the file.
    pub offset: u64 = 0,
    /// Length in bytes.
    pub size: u64 = 0,
}

/// Address range (start + size).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct AddressRange {
    /// Starting virtual address.
    pub start: u64 = 0,
    /// Length in bytes.
    pub size: u64 = 0,
}

// ============================================================================
// StringTable, ByteString, ReadCache, and SymbolMap
// ============================================================================

/// A table of NUL-terminated strings (`object::read::StringTable`).
@[derive(Clone, Copy, Debug)]
pub struct StringTable {
    /// Raw byte slice backing the string table.
    pub data: []const u8,

    /// Create a `StringTable` from a raw byte slice.
    pub static fn new(data: []const u8): StringTable {
        return StringTable { data: data };
    }

    /// Look up the NUL-terminated byte string starting at `offset`.
    pub fn get(offset: u32): ReadObjError![]const u8 {
        const start = offset as usize;
        if (start >= _.data.len) {
            return ReadObjError.InvalidString;
        }
        let i: usize = start;
        while (i < _.data.len) {
            if (_.data[i] == 0) {
                return _.data[start..i];
            }
            i += 1;
        }
        return _.data[start.._.data.len];
    }

    /// Return the total length of the string table in bytes.
    pub fn len(): usize {
        return _.data.len;
    }
}

/// A slice-backed `ReadRef` implementation for in-memory buffers.
@[derive(Clone, Copy, Debug)]
pub struct SliceReadRef {
    /// Backing byte slice.
    pub data: []const u8,

    /// Wrap a byte slice as a `SliceReadRef`.
    pub static fn new(data: []const u8): SliceReadRef {
        return SliceReadRef { data: data };
    }
}

impl ReadRef for SliceReadRef {
    fn totalLen(): u64 {
        return _.data.len as u64;
    }

    fn readBytesAt(offset: u64, size: u64): ReadObjError![]const u8 {
        const start = offset as usize;
        const len = size as usize;
        if (start > _.data.len || len > _.data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.data[start..(start + len)];
    }

    fn readBytesAtUntil(offset: u64, delimiter: u8): ReadObjError![]const u8 {
        const start = offset as usize;
        if (start > _.data.len) {
            return ReadObjError.UnexpectedEof;
        }
        let i: usize = start;
        while (i < _.data.len) {
            if (_.data[i] == delimiter) {
                return _.data[start..i];
            }
            i += 1;
        }
        return ReadObjError.UnexpectedEof;
    }
}

/// Entry stored inside a `SymbolMapName` lookup table (`object::SymbolMapName`).
@[derive(Clone, Copy, Debug)]
pub struct SymbolMapName {
    /// Starting virtual address of the symbol.
    pub address: u64 = 0,
    /// Name of the symbol.
    pub name: string = "",
}

impl SymbolMapEntry for SymbolMapName {
    fn symbolAddress(): u64 { return _.address; }
    fn symbolName(): string { return _.name; }
}

/// Binary-searchable map from virtual address to symbol name (`object::SymbolMap`).
@[derive(Clone, Debug)]
pub struct SymbolMap {
    /// Sorted slice of symbol entries by ascending address.
    pub entries: []const SymbolMapName,

    /// Create a `SymbolMap` from a pre-sorted slice of entries.
    pub static fn new(entries: []const SymbolMapName): SymbolMap {
        return SymbolMap { entries: entries };
    }

    /// Return the number of symbols in the map.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return true if the map contains no symbols.
    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    /// Find the symbol with the highest address less than or equal to `address`.
    pub fn get(address: u64): SymbolMapName? {
        if (_.entries.len == 0) {
            return null;
        }
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.entries[mid].address <= address) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo == 0) {
            return null;
        }
        return _.entries[lo - 1];
    }
}

/// In-memory cached reader mirroring `object::ReadCache`.
@cfg(FEATURE_OBJECT_READ_CACHE)
@[derive(Clone, Copy, Debug)]
pub struct ReadCache {
    /// Cached backing buffer.
    pub data: []const u8,
    /// Current stream cursor offset.
    pub position: u64 = 0,

    /// Construct a `ReadCache` over a byte buffer.
    pub static fn new(data: []const u8): ReadCache {
        return ReadCache { data: data, position: 0 };
    }

    /// Return the total length of the cached buffer.
    pub fn len(): u64 {
        return _.data.len as u64;
    }

    /// Read a range `[offset, offset + range_size)` from the cache.
    pub fn readRange(offset: u64, range_size: u64): ReadObjError![]const u8 {
        const start = offset as usize;
        const byte_len = range_size as usize;
        if (start > _.data.len || byte_len > _.data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.data[start..(start + byte_len)];
    }
}

impl ReadCacheOps for ReadCache {
    fn streamLen(): ReadObjError!u64 {
        return _.data.len as u64;
    }

    fn seekTo(*_, pos: u64): ReadObjError!void {
        if (pos > (_.data.len as u64)) {
            return ReadObjError.UnexpectedEof;
        }
        _.position = pos;
    }

    fn readExact(*_, buf: []u8): ReadObjError!void {
        const start = _.position as usize;
        if (start > _.data.len || buf.len > _.data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        let i: usize = 0;
        while (i < buf.len) {
            buf[i] = _.data[start + i];
            i += 1;
        }
        _.position += buf.len as u64;
    }
}

// ============================================================================
// Utility Functions (`object::read::util`)
// ============================================================================

/// Align `offset` up to the next multiple of `align` (must be power of two).
pub fn alignUp(offset: u64, align: u64): u64 {
    if (align <= 1) {
        return offset;
    }
    const mask = align - 1;
    return (offset + mask) & (0xFFFFFFFFFFFFFFFF - mask);
}

/// Align `offset` down to a multiple of `align` (must be power of two).
pub fn alignDown(offset: u64, align: u64): u64 {
    if (align <= 1) {
        return offset;
    }
    const mask = align - 1;
    return offset & (0xFFFFFFFFFFFFFFFF - mask);
}

/// Compare two byte slices for equality.
pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return true if `haystack` starts with `prefix`.
pub fn bytesStartsWith(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix.len) {
        if (haystack[i] != prefix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Trim trailing NUL bytes from a fixed-size byte slice (e.g., Mach-O / COFF section names).
pub fn trimNulBytes(bytes: []const u8): []const u8 {
    let end: usize = 0;
    while (end < bytes.len && bytes[end] != 0) {
        end += 1;
    }
    return bytes[0..end];
}

/// Trim trailing ASCII spaces (`0x20`) from an archive header field.
pub fn trimAsciiSpaces(bytes: []const u8): []const u8 {
    let end: usize = bytes.len;
    while (end > 0 && bytes[end - 1] == 0x20) {
        end -= 1;
    }
    return bytes[0..end];
}

/// Parse an unsigned decimal integer from ASCII bytes (ignoring trailing spaces).
pub fn parseDecimalU64(bytes: []const u8): ReadObjError!u64 {
    const trimmed = trimAsciiSpaces(bytes);
    if (trimmed.len == 0) {
        return 0;
    }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < trimmed.len) {
        const c = trimmed[i];
        if (c == 0x20) {
            i += 1;
            continue;
        }
        if (c < 0x30 || c > 0x39) {
            return ReadObjError.InvalidHeader;
        }
        const digit = (c - 0x30) as u64;
        if (acc > (0xFFFFFFFFFFFFFFFF - digit) / 10) {
            return ReadObjError.Overflow;
        }
        acc = acc * 10 + digit;
        i += 1;
    }
    return acc;
}

/// Parse an unsigned octal integer from ASCII bytes (ignoring trailing spaces).
pub fn parseOctalU64(bytes: []const u8): ReadObjError!u64 {
    const trimmed = trimAsciiSpaces(bytes);
    if (trimmed.len == 0) {
        return 0;
    }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < trimmed.len) {
        const c = trimmed[i];
        if (c == 0x20) {
            i += 1;
            continue;
        }
        if (c < 0x30 || c > 0x37) {
            return ReadObjError.InvalidHeader;
        }
        const digit = (c - 0x30) as u64;
        acc = (acc << 3) | digit;
        i += 1;
    }
    return acc;
}

/// Read an unsigned LEB128 integer from `bytes` starting at `offset`, returning `(value, next_offset)`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Uleb128Result {
    /// Decoded unsigned value.
    pub value: u64 = 0,
    /// Next byte offset after the encoded integer.
    pub next_offset: usize = 0,
}

/// Decode an unsigned LEB128 integer from `data` at `offset`.
pub fn readUleb128(data: []const u8, offset: usize): ReadObjError!Uleb128Result {
    let result: u64 = 0;
    let shift: u64 = 0;
    let pos: usize = offset;
    while (pos < data.len) {
        const byte = data[pos];
        pos += 1;
        if (shift >= 64) {
            return ReadObjError.Overflow;
        }
        result |= ((byte & 0x7F) as u64) << (shift as u6);
        if ((byte & 0x80) == 0) {
            return Uleb128Result { value: result, next_offset: pos };
        }
        shift += 7;
    }
    return ReadObjError.UnexpectedEof;
}

/// Result of decoding a signed LEB128 integer.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Sleb128Result {
    /// Decoded signed value.
    pub value: i64 = 0,
    /// Next byte offset after the encoded integer.
    pub next_offset: usize = 0,
}

/// Decode a signed LEB128 integer from `data` at `offset`.
pub fn readSleb128(data: []const u8, offset: usize): ReadObjError!Sleb128Result {
    let result: u64 = 0;
    let shift: u64 = 0;
    let pos: usize = offset;
    let byte: u8 = 0;
    while (pos < data.len) {
        byte = data[pos];
        pos += 1;
        if (shift >= 64) {
            return ReadObjError.Overflow;
        }
        result |= ((byte & 0x7F) as u64) << (shift as u6);
        shift += 7;
        if ((byte & 0x80) == 0) {
            if (shift < 64 && (byte & 0x40) != 0) {
                result |= (0xFFFFFFFFFFFFFFFF << (shift as u6));
            }
            return Sleb128Result { value: result as i64, next_offset: pos };
        }
    }
    return ReadObjError.UnexpectedEof;
}
