// Source: crates.io/object (https://github.com/gimli-rs/object)
// PE import tables, delay-load imports, export tables, resource directories,
// and CodeView PDB debug directory parsing mirroring
// `object::read::pe::{import, export, resource}`.

import {
    IMAGE_ORDINAL_FLAG32,
    IMAGE_ORDINAL_FLAG64,
    IMAGE_RESOURCE_DATA_IS_DIRECTORY,
    IMAGE_RESOURCE_NAME_IS_STRING,
    IMAGE_DEBUG_TYPE_CODEVIEW,
} from "../pe.cp";
import { CodeView, ObjectExport, ObjectImport, ReadObjError } from "./mod.cp";
import { coffReadU16, coffReadU32 } from "./coff.cp";
import { PeFile, peReadU64 } from "./pe_file.cp";

const FEATURE_OBJECT_PE: bool = true;

// ============================================================================
// ImageThunkData Trait & Implementation
// ============================================================================

/// A trait for generic access to `ImageThunkData32` and `ImageThunkData64`
/// mirroring `object::read::pe::ImageThunkData`.
@cfg(FEATURE_OBJECT_PE)
pub trait ImageThunkData {
    /// Raw thunk value (32-bit or 64-bit).
    fn raw(): u64;
    /// Return true if this thunk imports by ordinal rather than by name.
    fn isOrdinal(): bool;
    /// Return the 16-bit ordinal number (valid when `isOrdinal()` is true).
    fn ordinal(): u16;
    /// Return the RVA of the `ImageImportByName` structure (valid when `isOrdinal()` is false).
    fn address(): u32;
}

/// Decoded PE32 or PE32+ import thunk entry implementing `ImageThunkData`.
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedImageThunkData {
    /// Raw 64-bit (zero-extended if PE32) thunk word.
    pub raw_val: u64 = 0,
    /// True if PE32+ (64-bit thunk).
    pub is_64: bool = true,

    /// Parse a thunk entry from `data` at `off`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool): ReadObjError!ParsedImageThunkData {
        if (is_64) {
            return ParsedImageThunkData { raw_val: peReadU64(data, off)?, is_64: true };
        }
        return ParsedImageThunkData { raw_val: (coffReadU32(data, off)?) as u64, is_64: false };
    }
}

impl ImageThunkData for ParsedImageThunkData {
    fn raw(): u64 { return _.raw_val; }
    fn isOrdinal(): bool {
        if (_.is_64) { return (_.raw_val & IMAGE_ORDINAL_FLAG64) != 0; }
        return ((_.raw_val as u32) & IMAGE_ORDINAL_FLAG32) != 0;
    }
    fn ordinal(): u16 { return (_.raw_val & 0xFFFF) as u16; }
    fn address(): u32 { return (_.raw_val & 0x7FFFFFFF) as u32; }
}

// ============================================================================
// PE Import & Delay-Load Import Tables
// ============================================================================

/// Parsed `ImageImportDescriptor` entry (`object::read::pe::ImportDescriptor`).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedPeImportDescriptor {
    /// RVA of the Import Lookup Table (ILT / OriginalFirstThunk).
    pub original_first_thunk: u32 = 0,
    /// Binding timestamp.
    pub time_date_stamp: u32 = 0,
    /// Forwarder chain index.
    pub forwarder_chain: u32 = 0,
    /// RVA of the NUL-terminated DLL name.
    pub name_rva: u32 = 0,
    /// RVA of the Import Address Table (IAT / FirstThunk).
    pub first_thunk: u32 = 0,

    /// Parse a 20-byte `ImageImportDescriptor` at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!ParsedPeImportDescriptor {
        if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedPeImportDescriptor {
            original_first_thunk: coffReadU32(data, off)?,
            time_date_stamp: coffReadU32(data, off + 4)?,
            forwarder_chain: coffReadU32(data, off + 8)?,
            name_rva: coffReadU32(data, off + 12)?,
            first_thunk: coffReadU32(data, off + 16)?,
        };
    }

    /// Return true if this is the all-zero terminating descriptor.
    pub fn isNull(): bool {
        return _.original_first_thunk == 0 && _.name_rva == 0 && _.first_thunk == 0;
    }

    /// Return the RVA of the thunk table to inspect (ILT if non-zero, else IAT).
    pub fn thunkRva(): u32 {
        if (_.original_first_thunk != 0) { return _.original_first_thunk; }
        return _.first_thunk;
    }
}

/// Parsed `ImageImportByName` (2-byte hint + NUL-terminated ASCII name).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug)]
pub struct PeImportByName {
    /// Hint index into the exporting DLL's export name pointer table.
    pub hint: u16 = 0,
    /// Imported symbol name bytes.
    pub name: []const u8,

    /// Parse an `ImageImportByName` starting at file offset `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!PeImportByName {
        if (off + 2 > data.len) { return ReadObjError.UnexpectedEof; }
        const h = coffReadU16(data, off)?;
        let end = off + 2;
        while (end < data.len && data[end] != 0) { end += 1; }
        return PeImportByName { hint: h, name: data[(off + 2)..end] };
    }
}

/// Parsed PE Export Directory (`object::read::pe::ExportTable`).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedPeExportDirectory {
    /// Export flags (reserved, 0).
    pub characteristics: u32 = 0,
    /// Creation timestamp.
    pub time_date_stamp: u32 = 0,
    /// Major version.
    pub major_version: u16 = 0,
    /// Minor version.
    pub minor_version: u16 = 0,
    /// RVA of the DLL name.
    pub name_rva: u32 = 0,
    /// Starting ordinal number (Ordinal Base).
    pub base: u32 = 1,
    /// Number of entries in the Export Address Table.
    pub number_of_functions: u32 = 0,
    /// Number of entries in the Name Pointer & Ordinal tables.
    pub number_of_names: u32 = 0,
    /// RVA of the Export Address Table.
    pub address_of_functions: u32 = 0,
    /// RVA of the Export Name Pointer Table.
    pub address_of_names: u32 = 0,
    /// RVA of the Export Ordinal Table.
    pub address_of_name_ordinals: u32 = 0,

    /// Parse a 40-byte `ImageExportDirectory` from `data` at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!ParsedPeExportDirectory {
        if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedPeExportDirectory {
            characteristics: coffReadU32(data, off)?,
            time_date_stamp: coffReadU32(data, off + 4)?,
            major_version: coffReadU16(data, off + 8)?,
            minor_version: coffReadU16(data, off + 10)?,
            name_rva: coffReadU32(data, off + 12)?,
            base: coffReadU32(data, off + 16)?,
            number_of_functions: coffReadU32(data, off + 20)?,
            number_of_names: coffReadU32(data, off + 24)?,
            address_of_functions: coffReadU32(data, off + 28)?,
            address_of_names: coffReadU32(data, off + 32)?,
            address_of_name_ordinals: coffReadU32(data, off + 36)?,
        };
    }
}

/// Parsed PE Resource Directory header (`object::read::pe::ResourceDirectory`).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedPeResourceDirectory {
    /// Resource flags (reserved).
    pub characteristics: u32 = 0,
    /// Creation timestamp.
    pub time_date_stamp: u32 = 0,
    /// Major version.
    pub major_version: u16 = 0,
    /// Minor version.
    pub minor_version: u16 = 0,
    /// Number of named entries immediately following this header.
    pub number_of_named_entries: u16 = 0,
    /// Number of ID entries following the named entries.
    pub number_of_id_entries: u16 = 0,

    /// Parse a 16-byte `ImageResourceDirectory` at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!ParsedPeResourceDirectory {
        if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedPeResourceDirectory {
            characteristics: coffReadU32(data, off)?,
            time_date_stamp: coffReadU32(data, off + 4)?,
            major_version: coffReadU16(data, off + 8)?,
            minor_version: coffReadU16(data, off + 10)?,
            number_of_named_entries: coffReadU16(data, off + 12)?,
            number_of_id_entries: coffReadU16(data, off + 14)?,
        };
    }

    /// Total number of directory entries (named + ID).
    pub fn totalEntries(): usize {
        return (_.number_of_named_entries as usize) + (_.number_of_id_entries as usize);
    }
}

/// Parsed PE Resource Directory Entry (`object::read::pe::ResourceDirectoryEntry`).
@cfg(FEATURE_OBJECT_PE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedPeResourceEntry {
    /// Name offset (if high bit set) or integer ID.
    pub name_or_id: u32 = 0,
    /// Subdirectory offset (if high bit set) or data entry offset.
    pub offset_to_data: u32 = 0,

    /// Parse an 8-byte `ImageResourceDirectoryEntry` at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!ParsedPeResourceEntry {
        if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedPeResourceEntry {
            name_or_id: coffReadU32(data, off)?,
            offset_to_data: coffReadU32(data, off + 4)?,
        };
    }

    /// Return true if the entry is identified by a UTF-16LE string name.
    pub fn isNamed(): bool {
        return (_.name_or_id & IMAGE_RESOURCE_NAME_IS_STRING) != 0;
    }

    /// Return true if the entry points to a child resource directory.
    pub fn isSubdirectory(): bool {
        return (_.offset_to_data & IMAGE_RESOURCE_DATA_IS_DIRECTORY) != 0;
    }

    /// Return the masked 31-bit offset into the `.rsrc` section.
    pub fn dataOffset(): u32 {
        return _.offset_to_data & 0x7FFFFFFF;
    }
}

/// Parse a CodeView RSDS PDB record (`"RSDS"` + 16-byte GUID + 4-byte age + NUL-terminated path).
@cfg(FEATURE_OBJECT_PE)
pub fn parseCodeViewRsds(record: []const u8): ReadObjError!CodeView? {
    if (record.len < 25) {
        return null;
    }
    // Check "RSDS" magic
    if (record[0] != 0x52 || record[1] != 0x53 || record[2] != 0x44 || record[3] != 0x53) {
        return null;
    }
    let guid: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < 16) {
        guid[i] = record[4 + i];
        i += 1;
    }
    const age = coffReadU32(record, 20)?;
    let end: usize = 24;
    while (end < record.len && record[end] != 0) {
        end += 1;
    }
    return CodeView {
        guid: guid,
        path: record[24..end],
        age: age,
    };
}
