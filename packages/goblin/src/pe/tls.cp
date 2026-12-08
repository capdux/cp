// goblin/src/pe/tls.cp — PE Thread Local Storage (TLS) Directory

import { GoblinError } from "../error.cp";
import { LE, preadU32, preadU64, greadU32, greadU64, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";

pub const SIZEOF_TLS_DIRECTORY_32: usize = 24;
pub const SIZEOF_TLS_DIRECTORY_64: usize = 40;

/// Unified 32/64-bit PE TLS Directory (`IMAGE_TLS_DIRECTORY`).
pub struct ImageTlsDirectory {
    pub start_address_of_raw_data: u64;
    pub end_address_of_raw_data: u64;
    pub address_of_index: u64;
    pub address_of_callbacks: u64;
    pub size_of_zero_fill: u32;
    pub characteristics: u32;

    pub static fn parse32(bytes: []const u8, offset: usize): !ImageTlsDirectory {
        if (offset + SIZEOF_TLS_DIRECTORY_32 > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const start_raw = try greadU32(bytes, *off, LE);
        const end_raw = try greadU32(bytes, *off, LE);
        const addr_idx = try greadU32(bytes, *off, LE);
        const addr_cb = try greadU32(bytes, *off, LE);
        const zero_fill = try greadU32(bytes, *off, LE);
        const chars = try greadU32(bytes, *off, LE);
        return ImageTlsDirectory{
            start_address_of_raw_data: @as(u64, start_raw),
            end_address_of_raw_data: @as(u64, end_raw),
            address_of_index: @as(u64, addr_idx),
            address_of_callbacks: @as(u64, addr_cb),
            size_of_zero_fill: zero_fill,
            characteristics: chars,
        };
    }

    pub static fn parse64(bytes: []const u8, offset: usize): !ImageTlsDirectory {
        if (offset + SIZEOF_TLS_DIRECTORY_64 > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const start_raw = try greadU64(bytes, *off, LE);
        const end_raw = try greadU64(bytes, *off, LE);
        const addr_idx = try greadU64(bytes, *off, LE);
        const addr_cb = try greadU64(bytes, *off, LE);
        const zero_fill = try greadU32(bytes, *off, LE);
        const chars = try greadU32(bytes, *off, LE);
        return ImageTlsDirectory{
            start_address_of_raw_data: start_raw,
            end_address_of_raw_data: end_raw,
            address_of_index: addr_idx,
            address_of_callbacks: addr_cb,
            size_of_zero_fill: zero_fill,
            characteristics: chars,
        };
    }
}

/// Parsed PE TLS Data including optional raw template slice and callback VAs.
pub struct TlsData {
    pub image_tls_directory: ImageTlsDirectory;
    pub raw_data: ([]const u8)?;
    pub callbacks: std.ArrayListUnmanaged(u64);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        image_base: u64,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        is_64: bool,
        opts: PeOptions,
    ): !TlsData {
        const dir_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        const dir = if (is_64)
            try ImageTlsDirectory.parse64(bytes, dir_off)
        else
            try ImageTlsDirectory.parse32(bytes, dir_off);

        let raw_data: ([]const u8)? = null;
        if (dir.start_address_of_raw_data >= image_base and dir.end_address_of_raw_data > dir.start_address_of_raw_data) {
            const raw_rva: usize = @intCast(dir.start_address_of_raw_data - image_base);
            const raw_len: usize = @intCast(dir.end_address_of_raw_data - dir.start_address_of_raw_data);
            if (roff := findOffset(raw_rva, sections, file_alignment, opts)) {
                if (roff + raw_len <= bytes.len) {
                    raw_data = bytes[roff .. roff + raw_len];
                }
            }
        }

        let callbacks = std.ArrayListUnmanaged(u64).empty;
        errdefer callbacks.deinit(allocator);
        if (dir.address_of_callbacks >= image_base and dir.address_of_callbacks != 0) {
            const cb_rva: usize = @intCast(dir.address_of_callbacks - image_base);
            if (cboff := findOffset(cb_rva, sections, file_alignment, opts)) {
                let cur: usize = cboff + 0;
                const step: usize = if (is_64) 8 else 4;
                while (cur + step <= bytes.len) {
                    const va: u64 = if (is_64)
                        try preadU64(bytes, cur, LE)
                    else
                        @as(u64, try preadU32(bytes, cur, LE));
                    if (va == 0) break;
                    callbacks.append(allocator, va) catch return GoblinError.OutOfMemory;
                    cur += step;
                }
            }
        }

        return TlsData{
            image_tls_directory: dir,
            raw_data: raw_data,
            callbacks: callbacks,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.callbacks.deinit(_.allocator);
    }
}
