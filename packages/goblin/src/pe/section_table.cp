// goblin/src/pe/section_table.cp — PE/COFF Section Table (`IMAGE_SECTION_HEADER`)

import { GoblinError } from "../error.cp";
import { LE, greadU16, greadU32, greadSlice, checkedAdd, checkedMul } from "../container.cp";
import { Strtab } from "../strtab.cp";

pub const SIZEOF_SECTION_TABLE: usize = 40;

// Section characteristics flags (IMAGE_SCN_*)
pub const IMAGE_SCN_TYPE_NO_PAD: u32 = 0x0000_0008;
pub const IMAGE_SCN_CNT_CODE: u32 = 0x0000_0020;
pub const IMAGE_SCN_CNT_INITIALIZED_DATA: u32 = 0x0000_0040;
pub const IMAGE_SCN_CNT_UNINITIALIZED_DATA: u32 = 0x0000_0080;
pub const IMAGE_SCN_LNK_OTHER: u32 = 0x0000_0100;
pub const IMAGE_SCN_LNK_INFO: u32 = 0x0000_0200;
pub const IMAGE_SCN_LNK_REMOVE: u32 = 0x0000_0800;
pub const IMAGE_SCN_LNK_COMDAT: u32 = 0x0000_1000;
pub const IMAGE_SCN_GPREL: u32 = 0x0000_8000;
pub const IMAGE_SCN_MEM_PURGEABLE: u32 = 0x0002_0000;
pub const IMAGE_SCN_MEM_16BIT: u32 = 0x0002_0000;
pub const IMAGE_SCN_MEM_LOCKED: u32 = 0x0004_0000;
pub const IMAGE_SCN_MEM_PRELOAD: u32 = 0x0008_0000;
pub const IMAGE_SCN_ALIGN_1BYTES: u32 = 0x0010_0000;
pub const IMAGE_SCN_ALIGN_2BYTES: u32 = 0x0020_0000;
pub const IMAGE_SCN_ALIGN_4BYTES: u32 = 0x0030_0000;
pub const IMAGE_SCN_ALIGN_8BYTES: u32 = 0x0040_0000;
pub const IMAGE_SCN_ALIGN_16BYTES: u32 = 0x0050_0000;
pub const IMAGE_SCN_ALIGN_32BYTES: u32 = 0x0060_0000;
pub const IMAGE_SCN_ALIGN_64BYTES: u32 = 0x0070_0000;
pub const IMAGE_SCN_ALIGN_128BYTES: u32 = 0x0080_0000;
pub const IMAGE_SCN_ALIGN_256BYTES: u32 = 0x0090_0000;
pub const IMAGE_SCN_ALIGN_512BYTES: u32 = 0x00A0_0000;
pub const IMAGE_SCN_ALIGN_1024BYTES: u32 = 0x00B0_0000;
pub const IMAGE_SCN_ALIGN_2048BYTES: u32 = 0x00C0_0000;
pub const IMAGE_SCN_ALIGN_4096BYTES: u32 = 0x00D0_0000;
pub const IMAGE_SCN_ALIGN_8192BYTES: u32 = 0x00E0_0000;
pub const IMAGE_SCN_LNK_NRELOC_OVFL: u32 = 0x0100_0000;
pub const IMAGE_SCN_MEM_DISCARDABLE: u32 = 0x0200_0000;
pub const IMAGE_SCN_MEM_NOT_CACHED: u32 = 0x0400_0000;
pub const IMAGE_SCN_MEM_NOT_PAGED: u32 = 0x0800_0000;
pub const IMAGE_SCN_MEM_SHARED: u32 = 0x1000_0000;
pub const IMAGE_SCN_MEM_EXECUTE: u32 = 0x2000_0000;
pub const IMAGE_SCN_MEM_READ: u32 = 0x4000_0000;
pub const IMAGE_SCN_MEM_WRITE: u32 = 0x8000_0000;

fn trimNull8(arr: *const [8]u8): []const u8 {
    let len: usize = 0;
    while (len < 8 and arr.*[len] != 0) {
        len += 1;
    }
    return arr.*[0..len];
}

/// 40-byte PE/COFF Section Table entry (`IMAGE_SECTION_HEADER`).
pub struct SectionTable {
    pub name: [8]u8;
    pub real_name: ([]const u8)?;
    pub virtual_size: u32;
    pub virtual_address: u32;
    pub size_of_raw_data: u32;
    pub pointer_to_raw_data: u32;
    pub pointer_to_relocations: u32;
    pub pointer_to_linenumbers: u32;
    pub number_of_relocations: u16;
    pub number_of_linenumbers: u16;
    pub characteristics: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, strtab: Strtab?): !SectionTable {
        const end = try checkedAdd(offset.*, SIZEOF_SECTION_TABLE);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const raw_name = try greadSlice(bytes, offset, 8);
        let name: [8]u8 = [0; 8];
        @memcpy(name[0..8], raw_name);
        const virtual_size = try greadU32(bytes, offset, LE);
        const virtual_address = try greadU32(bytes, offset, LE);
        const size_of_raw_data = try greadU32(bytes, offset, LE);
        const pointer_to_raw_data = try greadU32(bytes, offset, LE);
        const pointer_to_relocations = try greadU32(bytes, offset, LE);
        const pointer_to_linenumbers = try greadU32(bytes, offset, LE);
        const number_of_relocations = try greadU16(bytes, offset, LE);
        const number_of_linenumbers = try greadU16(bytes, offset, LE);
        const characteristics = try greadU32(bytes, offset, LE);

        let real_name: ([]const u8)? = null;
        if (name[0] == '/' and strtab != null) {
            let nlen: usize = 1;
            while (nlen < 8 and name[nlen] != 0) {
                nlen += 1;
            }
            const num_str = name[1..nlen];
            const idx_opt: usize? = std.fmt.parseInt(usize, num_str, 10) catch null;
            if (idx := idx_opt) {
                real_name = strtab.?.getAt(idx);
            }
        }

        return SectionTable{
            name: name,
            real_name: real_name,
            virtual_size: virtual_size,
            virtual_address: virtual_address,
            size_of_raw_data: size_of_raw_data,
            pointer_to_raw_data: pointer_to_raw_data,
            pointer_to_relocations: pointer_to_relocations,
            pointer_to_linenumbers: pointer_to_linenumbers,
            number_of_relocations: number_of_relocations,
            number_of_linenumbers: number_of_linenumbers,
            characteristics: characteristics,
        };
    }

    pub static fn parseAll(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        offset: usize,
        count: usize,
        strtab: Strtab?,
    ): !std.ArrayListUnmanaged(SectionTable) {
        let out = std.ArrayListUnmanaged(SectionTable).empty;
        errdefer out.deinit(allocator);
        if (count == 0) return out;
        const total = try checkedMul(count, SIZEOF_SECTION_TABLE);
        const end = try checkedAdd(offset, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;

        let cur: usize = offset + 0;
        let i: usize = 0;
        while (i < count) {
            const sec = try SectionTable.parse(bytes, *cur, strtab);
            out.append(allocator, sec) catch return GoblinError.OutOfMemory;
            i += 1;
        }
        return out;
    }

    pub fn nameStr(*_): []const u8 {
        if (rn := _.real_name) {
            return rn;
        }
        return trimNull8(&_.name);
    }

    pub fn isExecutable(): bool {
        return (_.characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
    }

    pub fn isReadable(): bool {
        return (_.characteristics & IMAGE_SCN_MEM_READ) != 0;
    }

    pub fn isWritable(): bool {
        return (_.characteristics & IMAGE_SCN_MEM_WRITE) != 0;
    }

    pub fn isDiscardable(): bool {
        return (_.characteristics & IMAGE_SCN_MEM_DISCARDABLE) != 0;
    }

    pub fn data(bytes: []const u8): ![]const u8 {
        const start: usize = @as(usize, _.pointer_to_raw_data);
        const sz: usize = @as(usize, _.size_of_raw_data);
        const end = try checkedAdd(start, sz);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return bytes[start..end];
    }
}
