// goblin/src/pe/delay_import.cp — PE Delay-Load Imports, Bound Imports, and Optional Header Writer

import { GoblinError } from "../error.cp";
import { LE, preadU32, preadU64, greadU16, greadU32, pwriteU16, pwriteU32, pwriteU64, preadCStr, checkedAdd } from "../container.cp";
import { DataDirectory, NUM_DATA_DIRECTORIES } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { OptionalHeader, MAGIC_32, MAGIC_64 } from "./optional_header.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";
import { DelayLoadImportDirectoryEntry, HintNameTableEntry, BITFIELD_ORDINAL_IMPORT_32, BITFIELD_ORDINAL_IMPORT_64 } from "./import.cp";

pub const SIZEOF_BOUND_IMPORT_DESCRIPTOR: usize = 8;
pub const SIZEOF_BOUND_FORWARDER_REF: usize = 8;

/// Bound Import Descriptor (`IMAGE_BOUND_IMPORT_DESCRIPTOR`, 8 bytes).
pub struct BoundImportDescriptor {
    pub time_date_stamp: u32;
    pub offset_module_name: u16;
    pub number_of_module_forwarder_refs: u16;
    pub module_name: []const u8;
}

/// Parsed PE Bound Import Directory (DataDirectory[11]).
pub struct BoundImportData {
    pub descriptors: std.ArrayListUnmanaged(BoundImportDescriptor);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        opts: PeOptions,
    ): !BoundImportData {
        let out = std.ArrayListUnmanaged(BoundImportDescriptor).empty;
        errdefer out.deinit(allocator);

        const base_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        const end = try checkedAdd(base_off, @as(usize, dd.size));
        if (end > bytes.len) return GoblinError.BufferTooShort;

        let cur: usize = base_off + 0;
        while (cur + SIZEOF_BOUND_IMPORT_DESCRIPTOR <= end) {
            const ts = try greadU32(bytes, *cur, LE);
            const name_off = try greadU16(bytes, *cur, LE);
            const num_fwd = try greadU16(bytes, *cur, LE);
            if (ts == 0 and name_off == 0 and num_fwd == 0) break;

            const abs_name = try checkedAdd(base_off, @as(usize, name_off));
            const mname = preadCStr(bytes, abs_name) catch "";
            out.append(allocator, BoundImportDescriptor{
                time_date_stamp: ts,
                offset_module_name: name_off,
                number_of_module_forwarder_refs: num_fwd,
                module_name: mname,
            }) catch return GoblinError.OutOfMemory;

            // Skip forwarder refs
            cur = try checkedAdd(cur, @as(usize, num_fwd) * SIZEOF_BOUND_FORWARDER_REF);
        }

        return BoundImportData{ descriptors: out, allocator: allocator };
    }

    pub fn deinit(*_) {
        _.descriptors.deinit(_.allocator);
    }
}

pub struct DelayImportSymbol {
    pub dll: []const u8;
    pub name: []const u8;
    pub ordinal: u16;
    pub is_ordinal: bool;
}

/// Parsed PE Delay-Load Import Directory (DataDirectory[13]).
pub struct DelayImportData {
    pub descriptors: std.ArrayListUnmanaged(DelayLoadImportDirectoryEntry);
    pub symbols: std.ArrayListUnmanaged(DelayImportSymbol);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        is_64: bool,
        opts: PeOptions,
    ): !DelayImportData {
        let descriptors = std.ArrayListUnmanaged(DelayLoadImportDirectoryEntry).empty;
        errdefer descriptors.deinit(allocator);
        let symbols = std.ArrayListUnmanaged(DelayImportSymbol).empty;
        errdefer symbols.deinit(allocator);

        const base_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        let cur: usize = base_off + 0;
        const entry_size: usize = if (is_64) 8 else 4;

        while (cur + 32 <= bytes.len) {
            const desc = try DelayLoadImportDirectoryEntry.parse(bytes, *cur);
            if (desc.isNull()) break;
            descriptors.append(allocator, desc) catch return GoblinError.OutOfMemory;

            let dll_name: []const u8 = "";
            if (noff := findOffset(@as(usize, desc.dll_name_rva), sections, file_alignment, opts)) {
                dll_name = preadCStr(bytes, noff) catch "";
            }

            if (int_off := findOffset(@as(usize, desc.import_name_table_rva), sections, file_alignment, opts)) {
                let tcur: usize = int_off + 0;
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

                    if (is_ord) {
                        symbols.append(allocator, DelayImportSymbol{
                            dll: dll_name,
                            name: "",
                            ordinal: @truncate(raw_val & 0xffff),
                            is_ordinal: true,
                        }) catch return GoblinError.OutOfMemory;
                    } else {
                        const hint_rva: usize = @intCast(raw_val & 0x7fff_ffff);
                        if (hoff := findOffset(hint_rva, sections, file_alignment, opts)) {
                            if (hne := HintNameTableEntry.parse(bytes, hoff) catch null) {
                                symbols.append(allocator, DelayImportSymbol{
                                    dll: dll_name,
                                    name: hne.name,
                                    ordinal: hne.hint,
                                    is_ordinal: false,
                                }) catch return GoblinError.OutOfMemory;
                            }
                        }
                    }
                    tcur += entry_size;
                }
            }
        }

        return DelayImportData{
            descriptors: descriptors,
            symbols: symbols,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.descriptors.deinit(_.allocator);
        _.symbols.deinit(_.allocator);
    }
}

/// Serializes a PE32 or PE32+ `OptionalHeader` (including 16 DataDirectories) into `buf` at `offset`.
pub fn pwriteOptionalHeader(buf: []u8, offset: usize, opt: OptionalHeader): !usize {
    const is_64 = opt.is64();
    const needed: usize = if (is_64) 240 else 224;
    const end = try checkedAdd(offset, needed);
    if (end > buf.len) return GoblinError.BufferTooShort;

    const sf = opt.standard_fields;
    const wf = opt.windows_fields;
    let cur = offset;

    try pwriteU16(buf, cur, sf.magic, LE);
    buf[cur + 2] = sf.major_linker_version;
    buf[cur + 3] = sf.minor_linker_version;
    try pwriteU32(buf, cur + 4, @truncate(sf.size_of_code), LE);
    try pwriteU32(buf, cur + 8, @truncate(sf.size_of_initialized_data), LE);
    try pwriteU32(buf, cur + 12, @truncate(sf.size_of_uninitialized_data), LE);
    try pwriteU32(buf, cur + 16, @truncate(sf.address_of_entry_point), LE);
    try pwriteU32(buf, cur + 20, @truncate(sf.base_of_code), LE);

    if (is_64) {
        cur += 24;
        try pwriteU64(buf, cur, wf.image_base, LE);
        cur += 8;
    } else {
        try pwriteU32(buf, cur + 24, sf.base_of_data, LE);
        cur += 28;
        try pwriteU32(buf, cur, @truncate(wf.image_base), LE);
        cur += 4;
    }

    try pwriteU32(buf, cur + 0, wf.section_alignment, LE);
    try pwriteU32(buf, cur + 4, wf.file_alignment, LE);
    try pwriteU16(buf, cur + 8, wf.major_operating_system_version, LE);
    try pwriteU16(buf, cur + 10, wf.minor_operating_system_version, LE);
    try pwriteU16(buf, cur + 12, wf.major_image_version, LE);
    try pwriteU16(buf, cur + 14, wf.minor_image_version, LE);
    try pwriteU16(buf, cur + 16, wf.major_subsystem_version, LE);
    try pwriteU16(buf, cur + 18, wf.minor_subsystem_version, LE);
    try pwriteU32(buf, cur + 20, wf.win32_version_value, LE);
    try pwriteU32(buf, cur + 24, wf.size_of_image, LE);
    try pwriteU32(buf, cur + 28, wf.size_of_headers, LE);
    try pwriteU32(buf, cur + 32, wf.check_sum, LE);
    try pwriteU16(buf, cur + 36, wf.subsystem, LE);
    try pwriteU16(buf, cur + 38, wf.dll_characteristics, LE);
    cur += 40;

    if (is_64) {
        try pwriteU64(buf, cur + 0, wf.size_of_stack_reserve, LE);
        try pwriteU64(buf, cur + 8, wf.size_of_stack_commit, LE);
        try pwriteU64(buf, cur + 16, wf.size_of_heap_reserve, LE);
        try pwriteU64(buf, cur + 24, wf.size_of_heap_commit, LE);
        cur += 32;
    } else {
        try pwriteU32(buf, cur + 0, @truncate(wf.size_of_stack_reserve), LE);
        try pwriteU32(buf, cur + 4, @truncate(wf.size_of_stack_commit), LE);
        try pwriteU32(buf, cur + 8, @truncate(wf.size_of_heap_reserve), LE);
        try pwriteU32(buf, cur + 12, @truncate(wf.size_of_heap_commit), LE);
        cur += 16;
    }

    try pwriteU32(buf, cur + 0, wf.loader_flags, LE);
    try pwriteU32(buf, cur + 4, wf.number_of_rva_and_sizes, LE);
    cur += 8;

    let i: usize = 0;
    while (i < NUM_DATA_DIRECTORIES) {
        if (dd := opt.data_directories.data_directories[i]) {
            try pwriteU32(buf, cur, dd.virtual_address, LE);
            try pwriteU32(buf, cur + 4, dd.size, LE);
        } else {
            try pwriteU32(buf, cur, 0, LE);
            try pwriteU32(buf, cur + 4, 0, LE);
        }
        cur += 8;
        i += 1;
    }

    return needed;
}
