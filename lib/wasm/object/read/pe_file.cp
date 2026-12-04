// Source: crates.io/object (https://github.com/gimli-rs/object)
// Portable Executable (PE32 / PE32+) file header, optional header, data directories,
// Rich header, base relocations, and section readers mirroring
// `object::read::pe::{file, data_directory, section, rich, relocation}`.

import {
    Architecture,
    BinaryFormat,
    Endianness,
    FileFlags,
    SectionFlags,
    SectionKind,
    SubArchitecture,
} from "../common.cp";
import { u16FromLeBytes, u32FromLeBytes, u64FromLeBytes } from "../endian.cp";
import {
    IMAGE_DOS_SIGNATURE,
    IMAGE_NT_SIGNATURE,
    IMAGE_NT_OPTIONAL_HDR32_MAGIC,
    IMAGE_NT_OPTIONAL_HDR64_MAGIC,
    IMAGE_FILE_DLL,
    IMAGE_DIRECTORY_ENTRY_EXPORT,
    IMAGE_DIRECTORY_ENTRY_IMPORT,
    IMAGE_DIRECTORY_ENTRY_RESOURCE,
    IMAGE_DIRECTORY_ENTRY_BASERELOC,
    IMAGE_DIRECTORY_ENTRY_DEBUG,
    IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT,
    IMAGE_NUMBEROF_DIRECTORY_ENTRIES,
} from "../pe.cp";
import {
    CodeView,
    CompressedData,
    CompressedFileRange,
    FileRange,
    ObjectKind,
    ReadObjError,
    SectionIndex,
    StringTable,
} from "./mod.cp";
import { Object, ObjectSection } from "./traits.cp";
import {
    ParsedCoffHeader,
    ParsedCoffSectionHeader,
    coffMachineArchitecture,
    coffMachineSubArchitecture,
    coffReadU16,
    coffReadU32,
} from "./coff.cp";

const FEATURE_OBJECT_PE: bool = true;

// ============================================================================
// PE Reader Traits (`ImageNtHeaders`, `ImageOptionalHeader`)
// ============================================================================

/// A trait for generic access to `ImageNtHeaders32` and `ImageNtHeaders64`
/// mirroring `object::read::pe::ImageNtHeaders`.
@cfg(FEATURE_OBJECT_PE)
pub trait ImageNtHeaders {
    /// Return true if this is a 64-bit PE32+ header.
    fn isType64(): bool;
    /// Return the NT signature (`PE\0\0`).
    fn signature(): u32;
    /// Return the COFF machine type.
    fn fileMachine(): u16;
    /// Return the number of sections.
    fn fileNumberOfSections(): u16;
    /// Return the COFF characteristics.
    fn fileCharacteristics(): u16;
}

/// A trait for generic access to `ImageOptionalHeader32` and `ImageOptionalHeader64`
/// mirroring `object::read::pe::ImageOptionalHeader`.
@cfg(FEATURE_OBJECT_PE)
pub trait ImageOptionalHeader {
    /// Optional header magic (`0x10B` for PE32, `0x20B` for PE32+).
    fn magic(): u16;
    /// Major linker version.
    fn majorLinkerVersion(): u8;
    /// Minor linker version.
    fn minorLinkerVersion(): u8;
    /// Size of code sections.
    fn sizeOfCode(): u32;
    /// RVA of the entry point.
    fn addressOfEntryPoint(): u32;
    /// Preferred image base address.
    fn imageBase(): u64;
    /// Section alignment in memory.
    fn sectionAlignment(): u32;
    /// File alignment of raw section data.
    fn fileAlignment(): u32;
    /// Total image size in memory.
    fn sizeOfImage(): u32;
    /// Combined size of headers.
    fn sizeOfHeaders(): u32;
    /// Subsystem identifier (`IMAGE_SUBSYSTEM_*`).
    fn subsystem(): u16;
    /// DLL characteristics flags.
    fn dllCharacteristics(): u16;
    /// Number of RVA/size data directory entries.
    fn numberOfRvaAndSizes(): u32;
}

/// Read a little-endian `u64` from `data` at `off`.
pub fn peReadU64(data: []const u8, off: usize): ReadObjError!u64 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [8]u8 = [
        data[off], data[off + 1], data[off + 2], data[off + 3],
        data[off + 4], data[off + 5], data[off + 6], data[off + 7],
    ];
    return u64FromLeBytes(b);
}

// ============================================================================
// Parsed Optional Header, NT Headers, Data Directory, Rich Header & Relocs
// ============================================================================

/// Decoded PE32 or PE32+ optional header implementing `ImageOptionalHeader`.
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedPeOptionalHeader {
    /// True if PE32+ (64-bit), false if PE32 (32-bit).
    pub is_64: bool = true,
    /// Magic word.
    pub opt_magic: u16 = IMAGE_NT_OPTIONAL_HDR64_MAGIC,
    /// Linker major version.
    pub major_linker: u8 = 0,
    /// Linker minor version.
    pub minor_linker: u8 = 0,
    /// Code size.
    pub size_of_code: u32 = 0,
    /// Entry point RVA.
    pub entry_point_rva: u32 = 0,
    /// Preferred image base.
    pub image_base: u64 = 0,
    /// Section alignment.
    pub section_alignment: u32 = 0,
    /// File alignment.
    pub file_alignment: u32 = 0,
    /// Image size.
    pub size_of_image: u32 = 0,
    /// Headers size.
    pub size_of_headers: u32 = 0,
    /// Subsystem.
    pub opt_subsystem: u16 = 0,
    /// DLL characteristics.
    pub dll_characteristics: u16 = 0,
    /// Data directory count.
    pub num_rva_and_sizes: u32 = 0,
    /// File offset where the `ImageDataDirectory` array starts.
    pub data_dirs_offset: usize = 0,

    /// Parse a PE32 or PE32+ optional header starting at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!ParsedPeOptionalHeader {
        if (off + 96 > data.len) { return ReadObjError.UnexpectedEof; }
        const magic_w = coffReadU16(data, off)?;
        if (magic_w == IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
            if (off + 112 > data.len) { return ReadObjError.UnexpectedEof; }
            return ParsedPeOptionalHeader {
                is_64: true,
                opt_magic: magic_w,
                major_linker: data[off + 2],
                minor_linker: data[off + 3],
                size_of_code: coffReadU32(data, off + 4)?,
                entry_point_rva: coffReadU32(data, off + 16)?,
                image_base: peReadU64(data, off + 24)?,
                section_alignment: coffReadU32(data, off + 32)?,
                file_alignment: coffReadU32(data, off + 36)?,
                size_of_image: coffReadU32(data, off + 56)?,
                size_of_headers: coffReadU32(data, off + 60)?,
                opt_subsystem: coffReadU16(data, off + 68)?,
                dll_characteristics: coffReadU16(data, off + 70)?,
                num_rva_and_sizes: coffReadU32(data, off + 108)?,
                data_dirs_offset: off + 112,
            };
        } else if (magic_w == IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
            return ParsedPeOptionalHeader {
                is_64: false,
                opt_magic: magic_w,
                major_linker: data[off + 2],
                minor_linker: data[off + 3],
                size_of_code: coffReadU32(data, off + 4)?,
                entry_point_rva: coffReadU32(data, off + 16)?,
                image_base: (coffReadU32(data, off + 28)?) as u64,
                section_alignment: coffReadU32(data, off + 32)?,
                file_alignment: coffReadU32(data, off + 36)?,
                size_of_image: coffReadU32(data, off + 56)?,
                size_of_headers: coffReadU32(data, off + 60)?,
                opt_subsystem: coffReadU16(data, off + 68)?,
                dll_characteristics: coffReadU16(data, off + 70)?,
                num_rva_and_sizes: coffReadU32(data, off + 92)?,
                data_dirs_offset: off + 96,
            };
        }
        return ReadObjError.InvalidHeader;
    }
}

impl ImageOptionalHeader for ParsedPeOptionalHeader {
    fn magic(): u16 { return _.opt_magic; }
    fn majorLinkerVersion(): u8 { return _.major_linker; }
    fn minorLinkerVersion(): u8 { return _.minor_linker; }
    fn sizeOfCode(): u32 { return _.size_of_code; }
    fn addressOfEntryPoint(): u32 { return _.entry_point_rva; }
    fn imageBase(): u64 { return _.image_base; }
    fn sectionAlignment(): u32 { return _.section_alignment; }
    fn fileAlignment(): u32 { return _.file_alignment; }
    fn sizeOfImage(): u32 { return _.size_of_image; }
    fn sizeOfHeaders(): u32 { return _.size_of_headers; }
    fn subsystem(): u16 { return _.opt_subsystem; }
    fn dllCharacteristics(): u16 { return _.dll_characteristics; }
    fn numberOfRvaAndSizes(): u32 { return _.num_rva_and_sizes; }
}

/// Decoded PE NT headers (`Signature` + `ImageFileHeader` + `ParsedPeOptionalHeader`).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedPeNtHeaders {
    /// NT signature (`IMAGE_NT_SIGNATURE`).
    pub nt_signature: u32 = IMAGE_NT_SIGNATURE,
    /// Embedded COFF file header.
    pub file_header: ParsedCoffHeader,
    /// Decoded optional header.
    pub optional_header: ParsedPeOptionalHeader,
}

impl ImageNtHeaders for ParsedPeNtHeaders {
    fn isType64(): bool { return _.optional_header.is_64; }
    fn signature(): u32 { return _.nt_signature; }
    fn fileMachine(): u16 { return _.file_header.machine_id; }
    fn fileNumberOfSections(): u16 { return _.file_header.num_sections as u16; }
    fn fileCharacteristics(): u16 { return _.file_header.file_characteristics; }
}

/// A PE data directory entry (RVA + byte size).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PeDataDirectory {
    /// Relative virtual address of the directory table.
    pub virtual_address: u32 = 0,
    /// Size of the directory table in bytes.
    pub size: u32 = 0,

    /// Return true if this directory is present (non-zero RVA and size).
    pub fn isPresent(): bool {
        return _.virtual_address != 0 && _.size != 0;
    }
}

/// Decoded MSVC Rich header entry (`object::read::pe::RichHeaderEntry`).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PeRichHeaderEntry {
    /// Compiler / tool component ID (`comp_id`).
    pub comp_id: u32 = 0,
    /// Number of object files produced by this tool.
    pub count: u32 = 0,
}

/// Parsed MSVC Rich header metadata (`object::read::pe::RichHeaderInfo`).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PeRichHeaderInfo {
    /// Offset of the `"DanS"` start marker in the DOS stub.
    pub offset: usize = 0,
    /// Length of the Rich header in bytes.
    pub length: usize = 0,
    /// XOR masking key stored after `"Rich"`.
    pub xor_key: u32 = 0,

    /// Scan the DOS stub of `data` (up to `pe_offset`) for a `"Rich"` header.
    pub static fn parse(data: []const u8, pe_offset: usize): PeRichHeaderInfo? {
        const limit = if (pe_offset <= data.len) pe_offset else data.len;
        if (limit < 0x80) { return null; }
        let rich_pos: usize = 0;
        let i: usize = 0x40;
        while (i + 8 <= limit) {
            if (data[i] == 0x52 && data[i + 1] == 0x69 && data[i + 2] == 0x63 && data[i + 3] == 0x68) {
                rich_pos = i;
                break;
            }
            i += 4;
        }
        if (rich_pos == 0) { return null; }
        const key = coffReadU32(data, rich_pos + 4) catch 0;
        const dans_xor = 0x536E6144 ^ key;
        let dans_pos: usize = 0;
        let j: usize = 0x40;
        while (j + 4 <= rich_pos) {
            const w = coffReadU32(data, j) catch 0;
            if (w == dans_xor) {
                dans_pos = j;
                break;
            }
            j += 4;
        }
        if (dans_pos == 0) { return null; }
        return PeRichHeaderInfo {
            offset: dans_pos,
            length: rich_pos - dans_pos,
            xor_key: key,
        };
    }
}

/// A single PE base relocation entry (`type` in top 4 bits, `offset` in low 12 bits).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PeBaseRelocation {
    /// Relocation type (`IMAGE_REL_BASED_*`).
    pub typ: u16 = 0,
    /// RVA of the relocation target (`block_rva + offset`).
    pub virtual_address: u32 = 0,
}

/// A PE section implementing `ObjectSection` (`object::read::pe::PeSection`).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug)]
pub struct PeSection {
    /// Complete PE file bytes.
    pub file_data: []const u8,
    /// 1-based section index.
    pub section_index: SectionIndex = SectionIndex { index: 0 },
    /// Image base address from optional header.
    pub image_base: u64 = 0,
    /// Decoded section header.
    pub header: ParsedCoffSectionHeader,
    /// Resolved section name.
    pub name: []const u8,
}

impl ObjectSection for PeSection {
    fn index(): SectionIndex { return _.section_index; }
    fn address(): u64 { return _.image_base + (_.header.virtual_address as u64); }
    fn size(): u64 {
        if (_.header.virtual_size != 0) { return _.header.virtual_size as u64; }
        return _.header.size_of_raw_data as u64;
    }
    fn alignment(): u64 { return _.header.sectionAlign(); }
    fn fileRange(): FileRange? {
        if (_.header.pointer_to_raw_data == 0 || _.header.size_of_raw_data == 0) {
            return null;
        }
        return FileRange {
            offset: _.header.pointer_to_raw_data as u64,
            size: _.header.size_of_raw_data as u64,
        };
    }
    fn data(): ReadObjError![]const u8 {
        if (_.header.pointer_to_raw_data == 0 || _.header.size_of_raw_data == 0) {
            return _.file_data[0..0];
        }
        const start = _.header.pointer_to_raw_data as usize;
        const byte_len = _.header.size_of_raw_data as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)? {
        const base = _.address();
        if (range_addr < base) { return null; }
        const rel = range_addr - base;
        const raw = _.data()?;
        if ((rel as usize) > raw.len || (range_size as usize) > raw.len - (rel as usize)) {
            return null;
        }
        return raw[(rel as usize)..((rel + range_size) as usize)];
    }
    fn compressedFileRange(): ReadObjError!CompressedFileRange {
        if (_.header.pointer_to_raw_data == 0) { return CompressedFileRange.none(0, 0); }
        return CompressedFileRange.none(_.header.pointer_to_raw_data as u64, _.header.size_of_raw_data as u64);
    }
    fn compressedData(): ReadObjError!CompressedData {
        const raw = _.data()?;
        return CompressedData.none(raw);
    }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn segmentNameBytes(): ReadObjError!([]const u8)? { return null; }
    fn kind(): SectionKind { return _.header.classifyKind(); }
    fn relocationCount(): usize { return _.header.number_of_relocations as usize; }
    fn flags(): SectionFlags { return SectionFlags.coff(_.header.characteristics); }
}

/// A parsed Portable Executable (PE32 or PE32+) file implementing `Object`
/// (`object::read::pe::PeFile`).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug)]
pub struct PeFile {
    /// Complete PE file bytes.
    pub data: []const u8,
    /// Offset of the NT header (`e_lfanew`).
    pub nt_offset: usize = 0,
    /// Decoded NT headers.
    pub nt_headers: ParsedPeNtHeaders,
    /// File offset where the section header table starts.
    pub sections_offset: usize = 0,
    /// COFF string table (if a COFF symbol table is present).
    pub strings: StringTable,

    /// Parse a PE32 or PE32+ executable or DLL from `data`.
    pub static fn parse(data: []const u8): ReadObjError!PeFile {
        if (data.len < 64) { return ReadObjError.UnexpectedEof; }
        const dos_sig = coffReadU16(data, 0)?;
        if (dos_sig != IMAGE_DOS_SIGNATURE) {
            return ReadObjError.InvalidMagic;
        }
        const pe_off = (coffReadU32(data, 60)?) as usize;
        if (pe_off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
        const nt_sig = coffReadU32(data, pe_off)?;
        if (nt_sig != IMAGE_NT_SIGNATURE) {
            return ReadObjError.InvalidMagic;
        }
        const file_hdr = ParsedCoffHeader.parse(data, pe_off + 4)?;
        const opt_off = pe_off + 24;
        const opt_hdr = ParsedPeOptionalHeader.parse(data, opt_off)?;
        const sec_off = opt_off + (file_hdr.opt_header_size as usize);

        let strtab = StringTable.new(data[0..0]);
        if (file_hdr.symtab_offset != 0) {
            const str_start = (file_hdr.symtab_offset as usize) + (file_hdr.num_symbols as usize) * 18;
            if (str_start + 4 <= data.len) {
                const str_len = (coffReadU32(data, str_start)?) as usize;
                const str_end = if (str_start + str_len <= data.len) (str_start + str_len) else data.len;
                strtab = StringTable.new(data[str_start..str_end]);
            }
        }

        return PeFile {
            data: data,
            nt_offset: pe_off,
            nt_headers: ParsedPeNtHeaders {
                nt_signature: nt_sig,
                file_header: file_hdr,
                optional_header: opt_hdr,
            },
            sections_offset: sec_off,
            strings: strtab,
        };
    }

    /// Read the `dir_idx`-th `PeDataDirectory` entry (e.g., `IMAGE_DIRECTORY_ENTRY_EXPORT`).
    pub fn dataDirectory(dir_idx: usize): ReadObjError!PeDataDirectory? {
        if (dir_idx >= (_.nt_headers.optional_header.num_rva_and_sizes as usize)) {
            return null;
        }
        const off = _.nt_headers.optional_header.data_dirs_offset + dir_idx * 8;
        if (off + 8 > _.data.len) { return null; }
        return PeDataDirectory {
            virtual_address: coffReadU32(_.data, off)?,
            size: coffReadU32(_.data, off + 4)?,
        };
    }

    /// Translate a Relative Virtual Address (RVA) to a raw file offset using the section table.
    pub fn rvaToFileOffset(rva: u32): ReadObjError!usize? {
        const count = _.nt_headers.file_header.num_sections as usize;
        let i: usize = 0;
        while (i < count) {
            const sh = ParsedCoffSectionHeader.parse(_.data, _.sections_offset + i * 40)?;
            const span = if (sh.virtual_size > sh.size_of_raw_data) sh.virtual_size else sh.size_of_raw_data;
            if (rva >= sh.virtual_address && rva < sh.virtual_address + span) {
                const delta = rva - sh.virtual_address;
                if (delta < sh.size_of_raw_data) {
                    return (sh.pointer_to_raw_data + delta) as usize;
                }
                return null;
            }
            i += 1;
        }
        return null;
    }

    /// Return the `idx`-th PE section (0-based).
    pub fn sectionAt(idx: usize): ReadObjError!PeSection? {
        if (idx >= (_.nt_headers.file_header.num_sections as usize)) {
            return null;
        }
        const sh = ParsedCoffSectionHeader.parse(_.data, _.sections_offset + idx * 40)?;
        const sname = sh.resolveName(_.strings) catch _.data[0..0];
        return PeSection {
            file_data: _.data,
            section_index: SectionIndex.new(idx + 1),
            image_base: _.nt_headers.optional_header.image_base,
            header: sh,
            name: sname,
        };
    }

    /// Parse the MSVC Rich header if present in the DOS stub.
    pub fn richHeaderInfo(): PeRichHeaderInfo? {
        return PeRichHeaderInfo.parse(_.data, _.nt_offset);
    }
}

impl Object for PeFile {
    fn architecture(): Architecture { return coffMachineArchitecture(_.nt_headers.file_header.machine_id); }
    fn subArchitecture(): SubArchitecture? { return coffMachineSubArchitecture(_.nt_headers.file_header.machine_id); }
    fn endianness(): Endianness { return Endianness.Little; }
    fn isLittleEndian(): bool { return true; }
    fn is64(): bool { return _.nt_headers.optional_header.is_64; }
    fn format(): BinaryFormat { return BinaryFormat.Pe; }
    fn kind(): ObjectKind {
        if ((_.nt_headers.file_header.file_characteristics & IMAGE_FILE_DLL) != 0) {
            return ObjectKind.Dynamic;
        }
        return ObjectKind.Executable;
    }
    fn hasDebugSymbols(): bool { return false; }
    fn machUuid(): ReadObjError!([16]u8)? { return null; }
    fn buildId(): ReadObjError!([]const u8)? { return null; }
    fn gnuDebuglink(): ReadObjError!([]const u8)? { return null; }
    fn pdbInfo(): ReadObjError!CodeView? { return null; }
    fn entry(): u64 {
        return _.nt_headers.optional_header.image_base + (_.nt_headers.optional_header.entry_point_rva as u64);
    }
    fn relativeAddressBase(): u64 { return _.nt_headers.optional_header.image_base; }
    fn flags(): FileFlags { return FileFlags.coff(_.nt_headers.file_header.file_characteristics); }
    fn segmentCount(): usize { return 0; }
    fn sectionCount(): usize { return _.nt_headers.file_header.num_sections as usize; }
    fn symbolCount(): usize { return _.nt_headers.file_header.num_symbols as usize; }
    fn dynamicSymbolCount(): usize { return 0; }
    fn comdatCount(): usize { return 0; }
}
