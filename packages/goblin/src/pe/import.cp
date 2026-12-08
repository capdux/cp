// goblin/src/pe/import.cp — PE Import Directory Table, Lookup Table, and Hint/Name Entries

import { GoblinError } from "../error.cp";
import { LE, preadU16, preadU32, preadU64, greadU32, preadCStr, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";

pub const SIZEOF_IMPORT_DIRECTORY_ENTRY: usize = 20;
pub const SIZEOF_DELAY_IMPORT_DESCRIPTOR: usize = 32;
pub const BITFIELD_ORDINAL_IMPORT_32: u32 = 0x8000_0000;
pub const BITFIELD_ORDINAL_IMPORT_64: u64 = 0x8000_0000_0000_0000;

/// Raw 20-byte PE Import Directory Table entry (`IMAGE_IMPORT_DESCRIPTOR`).
pub struct ImportDirectoryEntry {
    pub import_lookup_table_rva: u32;
    pub date_time_stamp: u32;
    pub forwarder_chain: u32;
    pub name_rva: u32;
    pub import_address_table_rva: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !ImportDirectoryEntry {
        const end = try checkedAdd(offset.*, SIZEOF_IMPORT_DIRECTORY_ENTRY);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const ilt_rva = try greadU32(bytes, offset, LE);
        const ts = try greadU32(bytes, offset, LE);
        const fwd = try greadU32(bytes, offset, LE);
        const name_rva = try greadU32(bytes, offset, LE);
        const iat_rva = try greadU32(bytes, offset, LE);
        return ImportDirectoryEntry{
            import_lookup_table_rva: ilt_rva,
            date_time_stamp: ts,
            forwarder_chain: fwd,
            name_rva: name_rva,
            import_address_table_rva: iat_rva,
        };
    }

    pub fn isNull(): bool {
        return _.import_lookup_table_rva == 0 and
            _.date_time_stamp == 0 and
            _.forwarder_chain == 0 and
            _.name_rva == 0 and
            _.import_address_table_rva == 0;
    }
}

/// Hint/Name Table entry.
pub struct HintNameTableEntry {
    pub hint: u16;
    pub name: []const u8;

    pub static fn parse(bytes: []const u8, offset: usize): !HintNameTableEntry {
        const hint = try preadU16(bytes, offset, LE);
        const name = try preadCStr(bytes, offset + 2);
        return HintNameTableEntry{ hint: hint, name: name };
    }
}

/// A single entry in the Import Lookup Table (either ordinal or hint/name).
pub union(enum) ImportLookupTableEntry {
    OrdinalNumber: u16,
    HintName: HintNameTableEntry,
}

/// High-level PE Import record.
pub struct PeImport {
    pub name: []const u8;
    pub dll: []const u8;
    pub ordinal: u16;
    pub offset: usize;
    pub rva: usize;
    pub size: usize;
    pub is_ordinal: bool;
}

/// Parsed synthetic import directory entry for one DLL.
pub struct SyntheticImportDirectoryEntry {
    pub import_directory_entry: ImportDirectoryEntry;
    pub name: []const u8;
    pub lookup_table: std.ArrayListUnmanaged(ImportLookupTableEntry);

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.lookup_table.deinit(allocator);
    }
}

/// Delay-load import descriptor (`ImgDelayDescr`, 32 bytes).
pub struct DelayLoadImportDirectoryEntry {
    pub attributes: u32;
    pub dll_name_rva: u32;
    pub module_handle_rva: u32;
    pub import_address_table_rva: u32;
    pub import_name_table_rva: u32;
    pub bound_import_address_table_rva: u32;
    pub unload_information_table_rva: u32;
    pub time_date_stamp: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !DelayLoadImportDirectoryEntry {
        const end = try checkedAdd(offset.*, SIZEOF_DELAY_IMPORT_DESCRIPTOR);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const attributes = try greadU32(bytes, offset, LE);
        const dll_name_rva = try greadU32(bytes, offset, LE);
        const module_handle_rva = try greadU32(bytes, offset, LE);
        const iat_rva = try greadU32(bytes, offset, LE);
        const int_rva = try greadU32(bytes, offset, LE);
        const biat_rva = try greadU32(bytes, offset, LE);
        const uit_rva = try greadU32(bytes, offset, LE);
        const ts = try greadU32(bytes, offset, LE);
        return DelayLoadImportDirectoryEntry{
            attributes: attributes,
            dll_name_rva: dll_name_rva,
            module_handle_rva: module_handle_rva,
            import_address_table_rva: iat_rva,
            import_name_table_rva: int_rva,
            bound_import_address_table_rva: biat_rva,
            unload_information_table_rva: uit_rva,
            time_date_stamp: ts,
        };
    }

    pub fn isNull(): bool {
        return _.attributes == 0 and _.dll_name_rva == 0 and _.import_address_table_rva == 0;
    }
}

/// Aggregated PE Import Data.
pub struct ImportData {
    pub import_data: std.ArrayListUnmanaged(SyntheticImportDirectoryEntry);
    pub imports: std.ArrayListUnmanaged(PeImport);
    pub libraries: std.ArrayListUnmanaged([]const u8);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        is_64: bool,
        opts: PeOptions,
    ): !ImportData {
        let import_data = std.ArrayListUnmanaged(SyntheticImportDirectoryEntry).empty;
        errdefer {
            let k: usize = 0;
            while (k < import_data.items.len) {
                import_data.items[k].deinit(allocator);
                k += 1;
            }
            import_data.deinit(allocator);
        }
        let imports = std.ArrayListUnmanaged(PeImport).empty;
        errdefer imports.deinit(allocator);
        let libraries = std.ArrayListUnmanaged([]const u8).empty;
        errdefer libraries.deinit(allocator);

        const dir_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        let cur: usize = dir_off + 0;
        const entry_size: usize = if (is_64) 8 else 4;

        while (cur + SIZEOF_IMPORT_DIRECTORY_ENTRY <= bytes.len) {
            const ide = try ImportDirectoryEntry.parse(bytes, *cur);
            if (ide.isNull()) break;

            let dll_name: []const u8 = "";
            if (noff := findOffset(@as(usize, ide.name_rva), sections, file_alignment, opts)) {
                dll_name = preadCStr(bytes, noff) catch "";
            }
            libraries.append(allocator, dll_name) catch return GoblinError.OutOfMemory;

            let lookup_table = std.ArrayListUnmanaged(ImportLookupTableEntry).empty;
            errdefer lookup_table.deinit(allocator);

            const table_rva = if (ide.import_lookup_table_rva != 0) ide.import_lookup_table_rva else ide.import_address_table_rva;
            if (toff := findOffset(@as(usize, table_rva), sections, file_alignment, opts)) {
                let tcur: usize = toff + 0;
                let idx: usize = 0;
                while (tcur + entry_size <= bytes.len) {
                    const raw_val: u64 = if (is_64)
                        try preadU64(bytes, tcur, LE)
                    else
                        @as(u64, try preadU32(bytes, tcur, LE));
                    if (raw_val == 0) break;

                    const is_ord = if (is_64)
                        (raw_val & BITFIELD_ORDINAL_IMPORT_64) != 0
                    else
                        ((@as(u32, @truncate(raw_val))) & BITFIELD_ORDINAL_IMPORT_32) != 0;

                    const iat_rva = @as(usize, ide.import_address_table_rva) + idx * entry_size;
                    const iat_off = findOffset(iat_rva, sections, file_alignment, opts) orelse tcur;

                    if (is_ord) {
                        const ord: u16 = @truncate(raw_val & 0xffff);
                        lookup_table.append(allocator, ImportLookupTableEntry{ OrdinalNumber: ord }) catch return GoblinError.OutOfMemory;
                        imports.append(allocator, PeImport{
                            name: "",
                            dll: dll_name,
                            ordinal: ord,
                            offset: iat_off,
                            rva: iat_rva,
                            size: entry_size,
                            is_ordinal: true,
                        }) catch return GoblinError.OutOfMemory;
                    } else {
                        const hint_rva: usize = @intCast(raw_val & 0x7fff_ffff);
                        if (hoff := findOffset(hint_rva, sections, file_alignment, opts)) {
                            if (hne := HintNameTableEntry.parse(bytes, hoff) catch null) {
                                lookup_table.append(allocator, ImportLookupTableEntry{ HintName: hne }) catch return GoblinError.OutOfMemory;
                                imports.append(allocator, PeImport{
                                    name: hne.name,
                                    dll: dll_name,
                                    ordinal: hne.hint,
                                    offset: iat_off,
                                    rva: iat_rva,
                                    size: entry_size,
                                    is_ordinal: false,
                                }) catch return GoblinError.OutOfMemory;
                            }
                        }
                    }
                    tcur += entry_size;
                    idx += 1;
                }
            }

            import_data.append(allocator, SyntheticImportDirectoryEntry{
                import_directory_entry: ide,
                name: dll_name,
                lookup_table: lookup_table,
            }) catch return GoblinError.OutOfMemory;
        }

        return ImportData{
            import_data: import_data,
            imports: imports,
            libraries: libraries,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.import_data.items.len) {
            _.import_data.items[i].deinit(_.allocator);
            i += 1;
        }
        _.import_data.deinit(_.allocator);
        _.imports.deinit(_.allocator);
        _.libraries.deinit(_.allocator);
    }
}
