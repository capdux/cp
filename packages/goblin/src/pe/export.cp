// goblin/src/pe/export.cp — PE Export Directory Table and Exported Symbols

import { GoblinError } from "../error.cp";
import { LE, preadU16, preadU32, greadU16, greadU32, preadCStr, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { findOffset, isInRange } from "./utils.cp";

pub const SIZEOF_EXPORT_DIRECTORY_TABLE: usize = 40;

pub struct ExportDirectoryTable {
    pub export_flags: u32;
    pub time_date_stamp: u32;
    pub major_version: u16;
    pub minor_version: u16;
    pub name_rva: u32;
    pub ordinal_base: u32;
    pub address_table_entries: u32;
    pub number_of_name_pointers: u32;
    pub export_address_table_rva: u32;
    pub name_pointer_rva: u32;
    pub ordinal_table_rva: u32;

    pub static fn parse(bytes: []const u8, offset: usize): !ExportDirectoryTable {
        if (offset + SIZEOF_EXPORT_DIRECTORY_TABLE > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const export_flags = try greadU32(bytes, *off, LE);
        const time_date_stamp = try greadU32(bytes, *off, LE);
        const major_version = try greadU16(bytes, *off, LE);
        const minor_version = try greadU16(bytes, *off, LE);
        const name_rva = try greadU32(bytes, *off, LE);
        const ordinal_base = try greadU32(bytes, *off, LE);
        const address_table_entries = try greadU32(bytes, *off, LE);
        const number_of_name_pointers = try greadU32(bytes, *off, LE);
        const export_address_table_rva = try greadU32(bytes, *off, LE);
        const name_pointer_rva = try greadU32(bytes, *off, LE);
        const ordinal_table_rva = try greadU32(bytes, *off, LE);
        return ExportDirectoryTable{
            export_flags: export_flags,
            time_date_stamp: time_date_stamp,
            major_version: major_version,
            minor_version: minor_version,
            name_rva: name_rva,
            ordinal_base: ordinal_base,
            address_table_entries: address_table_entries,
            number_of_name_pointers: number_of_name_pointers,
            export_address_table_rva: export_address_table_rva,
            name_pointer_rva: name_pointer_rva,
            ordinal_table_rva: ordinal_table_rva,
        };
    }
}

pub union(enum) Reexport {
    DllName: struct { export_name: []const u8, lib: []const u8 },
    DllOrdinal: struct { ordinal: usize, lib: []const u8 },

    pub static fn parse(forwarder: []const u8): Reexport {
        let dot_idx: usize? = null;
        let i: usize = 0;
        while (i < forwarder.len) {
            if (forwarder[i] == '.') {
                dot_idx = i;
                break;
            }
            i += 1;
        }
        if (idx := dot_idx) {
            const lib = forwarder[0..idx];
            const rest = if (idx + 1 < forwarder.len) forwarder[idx + 1 ..] else "";
            if (rest.len > 1 and rest[0] == '#') {
                const ord = std.fmt.parseInt(usize, rest[1..], 10) catch 0;
                return Reexport{ DllOrdinal: .{ ordinal: ord, lib: lib } };
            }
            return Reexport{ DllName: .{ export_name: rest, lib: lib } };
        }
        return Reexport{ DllName: .{ export_name: forwarder, lib: "" } };
    }
}

/// High-level PE Export entry.
pub struct PeExport {
    pub name: ([]const u8)?;
    pub offset: usize?;
    pub rva: usize;
    pub size: usize;
    pub ordinal: u32;
    pub reexport: Reexport?;
}

/// Parsed PE Export Directory Data.
pub struct ExportData {
    pub name: []const u8;
    pub export_directory_table: ExportDirectoryTable;
    pub export_address_table: std.ArrayListUnmanaged(u32);
    pub export_name_pointer_table: std.ArrayListUnmanaged(u32);
    pub export_ordinal_table: std.ArrayListUnmanaged(u16);
    pub exports: std.ArrayListUnmanaged(PeExport);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        opts: PeOptions,
    ): !ExportData {
        const dir_rva: usize = @as(usize, dd.virtual_address);
        const dir_size: usize = @as(usize, dd.size);
        const dir_off = findOffset(dir_rva, sections, file_alignment, opts) orelse return GoblinError.Malformed;
        const edt = try ExportDirectoryTable.parse(bytes, dir_off);

        let dll_name: []const u8 = "";
        if (name_off := findOffset(@as(usize, edt.name_rva), sections, file_alignment, opts)) {
            dll_name = preadCStr(bytes, name_off) catch "";
        }

        let eat = std.ArrayListUnmanaged(u32).empty;
        errdefer eat.deinit(allocator);
        if (edt.address_table_entries > 0) {
            if (eat_off := findOffset(@as(usize, edt.export_address_table_rva), sections, file_alignment, opts)) {
                let i: u32 = 0;
                while (i < edt.address_table_entries) {
                    const entry_off = try checkedAdd(eat_off, @as(usize, i) * 4);
                    if (entry_off + 4 > bytes.len) break;
                    const rva = try preadU32(bytes, entry_off, LE);
                    eat.append(allocator, rva) catch return GoblinError.OutOfMemory;
                    i += 1;
                }
            }
        }

        let npt = std.ArrayListUnmanaged(u32).empty;
        errdefer npt.deinit(allocator);
        let ord_tbl = std.ArrayListUnmanaged(u16).empty;
        errdefer ord_tbl.deinit(allocator);

        if (edt.number_of_name_pointers > 0) {
            const npt_off_opt = findOffset(@as(usize, edt.name_pointer_rva), sections, file_alignment, opts);
            const ord_off_opt = findOffset(@as(usize, edt.ordinal_table_rva), sections, file_alignment, opts);
            if (npt_off_opt != null and ord_off_opt != null) {
                const npt_off = npt_off_opt.?;
                const ord_off = ord_off_opt.?;
                let i: u32 = 0;
                while (i < edt.number_of_name_pointers) {
                    const noff = try checkedAdd(npt_off, @as(usize, i) * 4);
                    const ooff = try checkedAdd(ord_off, @as(usize, i) * 2);
                    if (noff + 4 > bytes.len or ooff + 2 > bytes.len) break;
                    npt.append(allocator, try preadU32(bytes, noff, LE)) catch return GoblinError.OutOfMemory;
                    ord_tbl.append(allocator, try preadU16(bytes, ooff, LE)) catch return GoblinError.OutOfMemory;
                    i += 1;
                }
            }
        }

        let exports = std.ArrayListUnmanaged(PeExport).empty;
        errdefer exports.deinit(allocator);

        const count = if (npt.items.len < ord_tbl.items.len) npt.items.len else ord_tbl.items.len;
        let idx: usize = 0;
        while (idx < count) {
            const name_rva = @as(usize, npt.items[idx]);
            const ord_idx = @as(usize, ord_tbl.items[idx]);
            let sym_name: ([]const u8)? = null;
            if (soff := findOffset(name_rva, sections, file_alignment, opts)) {
                sym_name = preadCStr(bytes, soff) catch null;
            }
            if (ord_idx < eat.items.len) {
                const sym_rva: usize = @as(usize, eat.items[ord_idx]);
                let reexport: Reexport? = null;
                if (isInRange(sym_rva, dir_rva, dir_rva +| dir_size)) {
                    if (foff := findOffset(sym_rva, sections, file_alignment, opts)) {
                        if (fwd := preadCStr(bytes, foff) catch null) {
                            reexport = Reexport.parse(fwd);
                        }
                    }
                }
                const sym_off = findOffset(sym_rva, sections, file_alignment, opts);
                exports.append(allocator, PeExport{
                    name: sym_name,
                    offset: sym_off,
                    rva: sym_rva,
                    size: 0,
                    ordinal: edt.ordinal_base + @as(u32, @intCast(ord_idx)),
                    reexport: reexport,
                }) catch return GoblinError.OutOfMemory;
            }
            idx += 1;
        }

        return ExportData{
            name: dll_name,
            export_directory_table: edt,
            export_address_table: eat,
            export_name_pointer_table: npt,
            export_ordinal_table: ord_tbl,
            exports: exports,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.export_address_table.deinit(_.allocator);
        _.export_name_pointer_table.deinit(_.allocator);
        _.export_ordinal_table.deinit(_.allocator);
        _.exports.deinit(_.allocator);
    }
}
