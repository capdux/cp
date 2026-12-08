// goblin/src/pe/resource.cp — PE Resource Directory Table (`.rsrc`)

import { GoblinError } from "../error.cp";
import { LE, preadU16, preadU32, greadU16, greadU32, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";

pub const SIZEOF_RESOURCE_DIRECTORY_TABLE: usize = 16;
pub const SIZEOF_RESOURCE_DIRECTORY_ENTRY: usize = 8;
pub const SIZEOF_RESOURCE_DATA_ENTRY: usize = 16;

// Standard Win32 Resource Types (RT_*)
pub const RT_CURSOR: u32 = 1;
pub const RT_BITMAP: u32 = 2;
pub const RT_ICON: u32 = 3;
pub const RT_MENU: u32 = 4;
pub const RT_DIALOG: u32 = 5;
pub const RT_STRING: u32 = 6;
pub const RT_FONTDIR: u32 = 7;
pub const RT_FONT: u32 = 8;
pub const RT_ACCELERATOR: u32 = 9;
pub const RT_RCDATA: u32 = 10;
pub const RT_MESSAGETABLE: u32 = 11;
pub const RT_GROUP_CURSOR: u32 = 12;
pub const RT_GROUP_ICON: u32 = 14;
pub const RT_VERSION: u32 = 16;
pub const RT_DLGINCLUDE: u32 = 17;
pub const RT_PLUGPLAY: u32 = 19;
pub const RT_VXD: u32 = 20;
pub const RT_ANICURSOR: u32 = 21;
pub const RT_ANIICON: u32 = 22;
pub const RT_HTML: u32 = 23;
pub const RT_MANIFEST: u32 = 24;

pub fn resourceTypeToStr(rt: u32): []const u8 {
    switch (rt) {
        RT_CURSOR => return "RT_CURSOR",
        RT_BITMAP => return "RT_BITMAP",
        RT_ICON => return "RT_ICON",
        RT_MENU => return "RT_MENU",
        RT_DIALOG => return "RT_DIALOG",
        RT_STRING => return "RT_STRING",
        RT_FONTDIR => return "RT_FONTDIR",
        RT_FONT => return "RT_FONT",
        RT_ACCELERATOR => return "RT_ACCELERATOR",
        RT_RCDATA => return "RT_RCDATA",
        RT_MESSAGETABLE => return "RT_MESSAGETABLE",
        RT_GROUP_CURSOR => return "RT_GROUP_CURSOR",
        RT_GROUP_ICON => return "RT_GROUP_ICON",
        RT_VERSION => return "RT_VERSION",
        RT_DLGINCLUDE => return "RT_DLGINCLUDE",
        RT_PLUGPLAY => return "RT_PLUGPLAY",
        RT_VXD => return "RT_VXD",
        RT_ANICURSOR => return "RT_ANICURSOR",
        RT_ANIICON => return "RT_ANIICON",
        RT_HTML => return "RT_HTML",
        RT_MANIFEST => return "RT_MANIFEST",
        else => return "RT_UNKNOWN",
    }
}

/// 16-byte Resource Directory Table Header (`IMAGE_RESOURCE_DIRECTORY`).
pub struct ResourceDirectoryTable {
    pub characteristics: u32;
    pub time_date_stamp: u32;
    pub major_version: u16;
    pub minor_version: u16;
    pub number_of_name_entries: u16;
    pub number_of_id_entries: u16;

    pub static fn parse(bytes: []const u8, offset: *usize): !ResourceDirectoryTable {
        const end = try checkedAdd(offset.*, SIZEOF_RESOURCE_DIRECTORY_TABLE);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const characteristics = try greadU32(bytes, offset, LE);
        const time_date_stamp = try greadU32(bytes, offset, LE);
        const major_version = try greadU16(bytes, offset, LE);
        const minor_version = try greadU16(bytes, offset, LE);
        const number_of_name_entries = try greadU16(bytes, offset, LE);
        const number_of_id_entries = try greadU16(bytes, offset, LE);
        return ResourceDirectoryTable{
            characteristics: characteristics,
            time_date_stamp: time_date_stamp,
            major_version: major_version,
            minor_version: minor_version,
            number_of_name_entries: number_of_name_entries,
            number_of_id_entries: number_of_id_entries,
        };
    }

    pub fn totalEntries(): usize {
        return @as(usize, _.number_of_name_entries) + @as(usize, _.number_of_id_entries);
    }
}

/// 8-byte Resource Directory Entry (`IMAGE_RESOURCE_DIRECTORY_ENTRY`).
pub struct ResourceDirectoryEntry {
    pub name_or_id: u32;
    pub offset_to_data_or_subdir: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !ResourceDirectoryEntry {
        const name_or_id = try greadU32(bytes, offset, LE);
        const offset_to_data = try greadU32(bytes, offset, LE);
        return ResourceDirectoryEntry{
            name_or_id: name_or_id,
            offset_to_data_or_subdir: offset_to_data,
        };
    }

    pub fn isNamed(): bool {
        return (_.name_or_id & 0x8000_0000) != 0;
    }

    pub fn id(): u32 {
        return _.name_or_id & 0x7fff_ffff;
    }

    pub fn nameOffset(): usize {
        return @as(usize, _.name_or_id & 0x7fff_ffff);
    }

    pub fn isSubdirectory(): bool {
        return (_.offset_to_data_or_subdir & 0x8000_0000) != 0;
    }

    pub fn dataOffset(): usize {
        return @as(usize, _.offset_to_data_or_subdir & 0x7fff_ffff);
    }
}

/// 16-byte Resource Data Entry (`IMAGE_RESOURCE_DATA_ENTRY`).
pub struct ResourceDataEntry {
    pub data_rva: u32;
    pub size: u32;
    pub codepage: u32;
    pub reserved: u32;

    pub static fn parse(bytes: []const u8, offset: usize): !ResourceDataEntry {
        const end = try checkedAdd(offset, SIZEOF_RESOURCE_DATA_ENTRY);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const data_rva = try greadU32(bytes, *off, LE);
        const size = try greadU32(bytes, *off, LE);
        const codepage = try greadU32(bytes, *off, LE);
        const reserved = try greadU32(bytes, *off, LE);
        return ResourceDataEntry{
            data_rva: data_rva,
            size: size,
            codepage: codepage,
            reserved: reserved,
        };
    }
}

/// Flattened leaf resource entry with its 3-level IDs (Type / Name / Language).
pub struct ResourceLeaf {
    pub type_id: u32;
    pub name_id: u32;
    pub lang_id: u32;
    pub data_entry: ResourceDataEntry;
}

/// Parsed PE Resource Directory (`.rsrc`).
pub struct ResourceData {
    pub root_table: ResourceDirectoryTable;
    pub root_entries: std.ArrayListUnmanaged(ResourceDirectoryEntry);
    pub leaves: std.ArrayListUnmanaged(ResourceLeaf);
    pub base_offset: usize;
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        opts: PeOptions,
    ): !ResourceData {
        const base_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        let cur: usize = base_off + 0;
        const root_table = try ResourceDirectoryTable.parse(bytes, *cur);

        let root_entries = std.ArrayListUnmanaged(ResourceDirectoryEntry).empty;
        errdefer root_entries.deinit(allocator);
        let leaves = std.ArrayListUnmanaged(ResourceLeaf).empty;
        errdefer leaves.deinit(allocator);

        const total = root_table.totalEntries();
        let i: usize = 0;
        while (i < total) {
            const entry = try ResourceDirectoryEntry.parse(bytes, *cur);
            root_entries.append(allocator, entry) catch return GoblinError.OutOfMemory;
            if (entry.isSubdirectory()) {
                try walkLevel2(allocator, bytes, base_off, entry.id(), entry.dataOffset(), *leaves);
            } else {
                const de = try ResourceDataEntry.parse(bytes, base_off + entry.dataOffset());
                leaves.append(allocator, ResourceLeaf{
                    type_id: entry.id(),
                    name_id: 0,
                    lang_id: 0,
                    data_entry: de,
                }) catch return GoblinError.OutOfMemory;
            }
            i += 1;
        }

        return ResourceData{
            root_table: root_table,
            root_entries: root_entries,
            leaves: leaves,
            base_offset: base_off,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.root_entries.deinit(_.allocator);
        _.leaves.deinit(_.allocator);
    }
}

fn walkLevel2(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    base_off: usize,
    type_id: u32,
    rel_off: usize,
    leaves: *std.ArrayListUnmanaged(ResourceLeaf),
): !void {
    let cur = try checkedAdd(base_off, rel_off);
    const tbl = try ResourceDirectoryTable.parse(bytes, *cur);
    const total = tbl.totalEntries();
    let i: usize = 0;
    while (i < total) {
        const entry = try ResourceDirectoryEntry.parse(bytes, *cur);
        if (entry.isSubdirectory()) {
            try walkLevel3(allocator, bytes, base_off, type_id, entry.id(), entry.dataOffset(), leaves);
        } else {
            const de = try ResourceDataEntry.parse(bytes, base_off + entry.dataOffset());
            leaves.append(allocator, ResourceLeaf{
                type_id: type_id,
                name_id: entry.id(),
                lang_id: 0,
                data_entry: de,
            }) catch return GoblinError.OutOfMemory;
        }
        i += 1;
    }
}

fn walkLevel3(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    base_off: usize,
    type_id: u32,
    name_id: u32,
    rel_off: usize,
    leaves: *std.ArrayListUnmanaged(ResourceLeaf),
): !void {
    let cur = try checkedAdd(base_off, rel_off);
    const tbl = try ResourceDirectoryTable.parse(bytes, *cur);
    const total = tbl.totalEntries();
    let i: usize = 0;
    while (i < total) {
        const entry = try ResourceDirectoryEntry.parse(bytes, *cur);
        if (!entry.isSubdirectory()) {
            const de = try ResourceDataEntry.parse(bytes, base_off + entry.dataOffset());
            leaves.append(allocator, ResourceLeaf{
                type_id: type_id,
                name_id: name_id,
                lang_id: entry.id(),
                data_entry: de,
            }) catch return GoblinError.OutOfMemory;
        }
        i += 1;
    }
}
