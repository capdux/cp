// Source: crates.io/object (https://github.com/gimli-rs/object)
// Extended PE32/PE32+ directory readers: base relocation blocks, delay-load imports,
// export table resolution, debug directories, `.pdata` exception tables, TLS,
// and load configuration directories mirroring `object::read::pe::*`.

import {
    IMAGE_DIRECTORY_ENTRY_EXPORT,
    IMAGE_DIRECTORY_ENTRY_IMPORT,
    IMAGE_DIRECTORY_ENTRY_EXCEPTION,
    IMAGE_DIRECTORY_ENTRY_SECURITY,
    IMAGE_DIRECTORY_ENTRY_BASERELOC,
    IMAGE_DIRECTORY_ENTRY_DEBUG,
    IMAGE_DIRECTORY_ENTRY_TLS,
    IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG,
    IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT,
    IMAGE_DEBUG_TYPE_CODEVIEW,
    IMAGE_DEBUG_TYPE_REPRO,
    IMAGE_DEBUG_TYPE_POGO,
    IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS,
    IMAGE_REL_BASED_ABSOLUTE,
    IMAGE_REL_BASED_HIGH,
    IMAGE_REL_BASED_LOW,
    IMAGE_REL_BASED_HIGHLOW,
    IMAGE_REL_BASED_DIR64,
} from "../pe.cp";
import { CodeView, ObjectExport, ReadObjError, bytesEqual } from "./mod.cp";
import { coffReadU16, coffReadU32 } from "./coff.cp";
import { PeBaseRelocation, PeDataDirectory, PeFile, peReadU64 } from "./pe_file.cp";
import { ParsedPeExportDirectory, parseCodeViewRsds } from "./pe_tables.cp";

const FEATURE_OBJECT_PE_EXT: bool = true;

// ============================================================================
// Base Relocation Block Iterator (`IMAGE_DIRECTORY_ENTRY_BASERELOC`)
// ============================================================================

/// A single PE base relocation block header + raw entry slice.
@cfg(FEATURE_OBJECT_PE_EXT)
@[derive(Clone, Copy, Debug)]
pub struct PeBaseRelocBlock {
    /// Starting RVA of the 4KB page covered by this block.
    pub page_rva: u32 = 0,
    /// Total byte size of this block (including the 8-byte header).
    pub block_size: u32 = 0,
    /// Raw 16-bit relocation entries following the 8-byte header.
    pub entries_data: []const u8,

    /// Number of 16-bit entries in this block.
    pub fn entryCount(): usize {
        return _.entries_data.len / 2;
    }

    /// Decode the `idx`-th `PeBaseRelocation` in this block.
    pub fn entryAt(idx: usize): ReadObjError!PeBaseRelocation? {
        const off = idx * 2;
        if (off + 2 > _.entries_data.len) { return null; }
        const word = coffReadU16(_.entries_data, off)?;
        return PeBaseRelocation {
            typ: word >> 12,
            virtual_address: _.page_rva + ((word & 0x0FFF) as u32),
        };
    }
}

/// Iterator over all `PeBaseRelocBlock` records in `.reloc`.
@cfg(FEATURE_OBJECT_PE_EXT)
@[derive(Clone, Copy, Debug)]
pub struct PeBaseRelocBlockIterator {
    /// Raw `.reloc` directory bytes.
    pub data: []const u8,
    /// Current byte offset.
    pub offset: usize = 0,

    /// Advance and return the next `PeBaseRelocBlock`, or `null` at end.
    pub fn next(*_): ReadObjError!PeBaseRelocBlock? {
        if (_.offset + 8 > _.data.len) { return null; }
        const rva = coffReadU32(_.data, _.offset)?;
        const sz = coffReadU32(_.data, _.offset + 4)?;
        if (sz < 8 || (sz as usize) > _.data.len - _.offset) {
            return null;
        }
        const entries = _.data[(_.offset + 8)..(_.offset + (sz as usize))];
        _.offset += sz as usize;
        return PeBaseRelocBlock {
            page_rva: rva,
            block_size: sz,
            entries_data: entries,
        };
    }
}

// ============================================================================
// Delay-Load Import Table (`IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT`)
// ============================================================================

/// Parsed 32-byte `ImageDelayloadDescriptor`.
@cfg(FEATURE_OBJECT_PE_EXT)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedPeDelayLoadDescriptor {
    /// Attributes (bit 0 = RVA-based addressing).
    pub attributes: u32 = 0,
    /// RVA of the DLL name.
    pub dll_name_rva: u32 = 0,
    /// RVA of the module handle cache.
    pub module_handle_rva: u32 = 0,
    /// RVA of the delay-load Import Address Table.
    pub import_address_table_rva: u32 = 0,
    /// RVA of the delay-load Import Name Table.
    pub import_name_table_rva: u32 = 0,
    /// RVA of the bound delay-load IAT.
    pub bound_import_address_table_rva: u32 = 0,
    /// RVA of the unload information table.
    pub unload_information_table_rva: u32 = 0,
    /// Binding timestamp.
    pub time_date_stamp: u32 = 0,

    /// Parse a 32-byte delay-load descriptor at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!ParsedPeDelayLoadDescriptor {
        if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedPeDelayLoadDescriptor {
            attributes: coffReadU32(data, off)?,
            dll_name_rva: coffReadU32(data, off + 4)?,
            module_handle_rva: coffReadU32(data, off + 8)?,
            import_address_table_rva: coffReadU32(data, off + 12)?,
            import_name_table_rva: coffReadU32(data, off + 16)?,
            bound_import_address_table_rva: coffReadU32(data, off + 20)?,
            unload_information_table_rva: coffReadU32(data, off + 24)?,
            time_date_stamp: coffReadU32(data, off + 28)?,
        };
    }

    /// Return true if this is the terminating null descriptor.
    pub fn isNull(): bool {
        return _.dll_name_rva == 0 && _.import_name_table_rva == 0;
    }

    /// Return true if addresses are RVAs (bit 0 of `attributes`).
    pub fn usesRva(): bool {
        return (_.attributes & 1) != 0;
    }
}

// ============================================================================
// Export Table Resolution (`IMAGE_DIRECTORY_ENTRY_EXPORT`)
// ============================================================================

/// Resolved PE export entry (either an RVA target or a forwarder string).
@cfg(FEATURE_OBJECT_PE_EXT)
@[derive(Clone, Copy, Debug)]
pub struct PeResolvedExport {
    /// Exported symbol name bytes (empty if exported by ordinal only).
    pub name: []const u8,
    /// Export ordinal number (`ordinal_base + table_index`).
    pub ordinal: u32 = 0,
    /// Exported RVA (valid when `is_forwarder == false`).
    pub rva: u32 = 0,
    /// True if this export forwards to another DLL (`"DLL.Func"`).
    pub is_forwarder: bool = false,
    /// Forwarder string bytes (valid when `is_forwarder == true`).
    pub forwarder: []const u8,
}

/// Read a NUL-terminated C string at RVA `rva` inside a `PeFile`.
@cfg(FEATURE_OBJECT_PE_EXT)
pub fn peReadCStringAtRva(file: PeFile, rva: u32): ReadObjError![]const u8 {
    const off_opt = file.rvaToFileOffset(rva)?;
    if (off_opt == null) { return ReadObjError.InvalidString; }
    const start = off_opt ?? 0;
    let end = start;
    while (end < file.data.len && file.data[end] != 0) {
        end += 1;
    }
    return file.data[start..end];
}

/// Resolve the `name_idx`-th named export from a `PeFile`.
@cfg(FEATURE_OBJECT_PE_EXT)
pub fn peResolveNamedExport(file: PeFile, dir: PeDataDirectory, exp: ParsedPeExportDirectory, name_idx: u32): ReadObjError!PeResolvedExport? {
    if (name_idx >= exp.number_of_names) { return null; }
    const names_off_opt = file.rvaToFileOffset(exp.address_of_names)?;
    const ords_off_opt = file.rvaToFileOffset(exp.address_of_name_ordinals)?;
    const funcs_off_opt = file.rvaToFileOffset(exp.address_of_functions)?;
    if (names_off_opt == null || ords_off_opt == null || funcs_off_opt == null) {
        return ReadObjError.InvalidSection;
    }
    const name_rva = coffReadU32(file.data, (names_off_opt ?? 0) + (name_idx as usize) * 4)?;
    const ord_idx = coffReadU16(file.data, (ords_off_opt ?? 0) + (name_idx as usize) * 2)?;
    if ((ord_idx as u32) >= exp.number_of_functions) {
        return ReadObjError.InvalidSymbol;
    }
    const func_rva = coffReadU32(file.data, (funcs_off_opt ?? 0) + (ord_idx as usize) * 4)?;
    const sym_name = peReadCStringAtRva(file, name_rva)?;
    const is_fwd = func_rva >= dir.virtual_address && func_rva < dir.virtual_address + dir.size;
    let fwd_slice = file.data[0..0];
    if (is_fwd) {
        fwd_slice = peReadCStringAtRva(file, func_rva) catch file.data[0..0];
    }
    return PeResolvedExport {
        name: sym_name,
        ordinal: exp.base + (ord_idx as u32),
        rva: if (is_fwd) 0 else func_rva,
        is_forwarder: is_fwd,
        forwarder: fwd_slice,
    };
}

// ============================================================================
// Debug Directory, Exception Table (`.pdata`), TLS & Load Config
// ============================================================================

/// Parsed 28-byte `ImageDebugDirectory` entry.
@cfg(FEATURE_OBJECT_PE_EXT)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedPeDebugDirectory {
    /// Reserved flags.
    pub characteristics: u32 = 0,
    /// Creation timestamp.
    pub time_date_stamp: u32 = 0,
    /// Major version.
    pub major_version: u16 = 0,
    /// Minor version.
    pub minor_version: u16 = 0,
    /// Debug entry type (`IMAGE_DEBUG_TYPE_*`).
    pub typ: u32 = 0,
    /// Size of debug data in bytes.
    pub size_of_data: u32 = 0,
    /// RVA of debug data when mapped.
    pub address_of_raw_data: u32 = 0,
    /// Raw file offset of debug data.
    pub pointer_to_raw_data: u32 = 0,

    /// Parse a 28-byte `ImageDebugDirectory` entry at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!ParsedPeDebugDirectory {
        if (off + 28 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedPeDebugDirectory {
            characteristics: coffReadU32(data, off)?,
            time_date_stamp: coffReadU32(data, off + 4)?,
            major_version: coffReadU16(data, off + 8)?,
            minor_version: coffReadU16(data, off + 10)?,
            typ: coffReadU32(data, off + 12)?,
            size_of_data: coffReadU32(data, off + 16)?,
            address_of_raw_data: coffReadU32(data, off + 20)?,
            pointer_to_raw_data: coffReadU32(data, off + 24)?,
        };
    }

    /// Extract the raw debug record payload from `file_data`.
    pub fn rawData(file_data: []const u8): ReadObjError![]const u8 {
        const start = _.pointer_to_raw_data as usize;
        const byte_len = _.size_of_data as usize;
        if (start > file_data.len || byte_len > file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return file_data[start..(start + byte_len)];
    }
}

/// Find and parse the CodeView RSDS PDB record from a `PeFile`'s debug directory.
@cfg(FEATURE_OBJECT_PE_EXT)
pub fn peFindCodeView(file: PeFile): ReadObjError!CodeView? {
    const dir_opt = file.dataDirectory(IMAGE_DIRECTORY_ENTRY_DEBUG)?;
    if (dir_opt == null) { return null; }
    const dir = dir_opt ?? PeDataDirectory {};
    if (!dir.isPresent()) { return null; }
    const off_opt = file.rvaToFileOffset(dir.virtual_address)?;
    if (off_opt == null) { return null; }
    const base_off = off_opt ?? 0;
    const count = (dir.size as usize) / 28;
    let i: usize = 0;
    while (i < count) {
        const entry = ParsedPeDebugDirectory.parse(file.data, base_off + i * 28)?;
        if (entry.typ == IMAGE_DEBUG_TYPE_CODEVIEW) {
            const raw = entry.rawData(file.data)?;
            const cv = parseCodeViewRsds(raw)?;
            if (cv != null) { return cv; }
        }
        i += 1;
    }
    return null;
}

/// Parsed x86_64 `.pdata` `RuntimeFunction` entry (12 bytes).
@cfg(FEATURE_OBJECT_PE_EXT)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PeX64RuntimeFunction {
    /// Start RVA of the function.
    pub begin_address: u32 = 0,
    /// End RVA of the function.
    pub end_address: u32 = 0,
    /// RVA of the `UNWIND_INFO` structure.
    pub unwind_info_address: u32 = 0,

    /// Parse a 12-byte x64 `RuntimeFunction` at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!PeX64RuntimeFunction {
        if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
        return PeX64RuntimeFunction {
            begin_address: coffReadU32(data, off)?,
            end_address: coffReadU32(data, off + 4)?,
            unwind_info_address: coffReadU32(data, off + 8)?,
        };
    }

    /// Return the byte length of the function body.
    pub fn functionSize(): u32 {
        if (_.end_address >= _.begin_address) { return _.end_address - _.begin_address; }
        return 0;
    }
}

/// Parsed ARM64 `.pdata` `RuntimeFunction` entry (8 bytes).
@cfg(FEATURE_OBJECT_PE_EXT)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PeArm64RuntimeFunction {
    /// Start RVA of the function.
    pub begin_address: u32 = 0,
    /// Packed unwind data (if low 2 bits != 0) or RVA of `.xdata` record.
    pub unwind_data: u32 = 0,

    /// Parse an 8-byte ARM64 `RuntimeFunction` at `off`.
    pub static fn parse(data: []const u8, off: usize): ReadObjError!PeArm64RuntimeFunction {
        if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
        return PeArm64RuntimeFunction {
            begin_address: coffReadU32(data, off)?,
            unwind_data: coffReadU32(data, off + 4)?,
        };
    }

    /// Return true if `unwind_data` encodes packed unwind info rather than an `.xdata` RVA.
    pub fn isPacked(): bool {
        return (_.unwind_data & 0x03) != 0;
    }
}

/// Parsed PE TLS Directory (`ImageTlsDirectory32` / `ImageTlsDirectory64`).
@cfg(FEATURE_OBJECT_PE_EXT)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedPeTlsDirectory {
    /// Starting VA of the TLS template data.
    pub start_address_of_raw_data: u64 = 0,
    /// Ending VA of the TLS template data.
    pub end_address_of_raw_data: u64 = 0,
    /// VA of the TLS index variable.
    pub address_of_index: u64 = 0,
    /// VA of the null-terminated array of TLS callback functions.
    pub address_of_callbacks: u64 = 0,
    /// Size in bytes of zero-fill padding after raw data.
    pub size_of_zero_fill: u32 = 0,
    /// TLS alignment characteristics.
    pub characteristics: u32 = 0,

    /// Parse a PE32 (24-byte) or PE32+ (40-byte) TLS directory at `off`.
    pub static fn parse(data: []const u8, off: usize, is_64: bool): ReadObjError!ParsedPeTlsDirectory {
        if (is_64) {
            if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
            return ParsedPeTlsDirectory {
                start_address_of_raw_data: peReadU64(data, off)?,
                end_address_of_raw_data: peReadU64(data, off + 8)?,
                address_of_index: peReadU64(data, off + 16)?,
                address_of_callbacks: peReadU64(data, off + 24)?,
                size_of_zero_fill: coffReadU32(data, off + 32)?,
                characteristics: coffReadU32(data, off + 36)?,
            };
        }
        if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedPeTlsDirectory {
            start_address_of_raw_data: (coffReadU32(data, off)?) as u64,
            end_address_of_raw_data: (coffReadU32(data, off + 4)?) as u64,
            address_of_index: (coffReadU32(data, off + 8)?) as u64,
            address_of_callbacks: (coffReadU32(data, off + 12)?) as u64,
            size_of_zero_fill: coffReadU32(data, off + 16)?,
            characteristics: coffReadU32(data, off + 20)?,
        };
    }
}
