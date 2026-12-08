// goblin/src/mach/relocation.cp — Mach-O Section Relocations (regular and scattered)

import { GoblinError } from "../error.cp";
import { Endian, greadI32, greadU32, checkedAdd, checkedMul } from "../container.cp";

pub const SIZEOF_RELOCATION_INFO: usize = 8;
pub const R_SCATTERED: u32 = 0x8000_0000;
pub const R_ABS: u8 = 0;

// Generic relocation types
pub const GENERIC_RELOC_VANILLA: u8 = 0;
pub const GENERIC_RELOC_PAIR: u8 = 1;
pub const GENERIC_RELOC_SECTDIFF: u8 = 2;
pub const GENERIC_RELOC_PB_LA_PTR: u8 = 3;
pub const GENERIC_RELOC_LOCAL_SECTDIFF: u8 = 4;
pub const GENERIC_RELOC_TLV: u8 = 5;

// x86_64 relocation types
pub const X86_64_RELOC_UNSIGNED: u8 = 0;
pub const X86_64_RELOC_SIGNED: u8 = 1;
pub const X86_64_RELOC_BRANCH: u8 = 2;
pub const X86_64_RELOC_GOT_LOAD: u8 = 3;
pub const X86_64_RELOC_GOT: u8 = 4;
pub const X86_64_RELOC_SUBTRACTOR: u8 = 5;
pub const X86_64_RELOC_SIGNED_1: u8 = 6;
pub const X86_64_RELOC_SIGNED_2: u8 = 7;
pub const X86_64_RELOC_SIGNED_4: u8 = 8;
pub const X86_64_RELOC_TLV: u8 = 9;

// ARM64 relocation types
pub const ARM64_RELOC_UNSIGNED: u8 = 0;
pub const ARM64_RELOC_SUBTRACTOR: u8 = 1;
pub const ARM64_RELOC_BRANCH26: u8 = 2;
pub const ARM64_RELOC_PAGE21: u8 = 3;
pub const ARM64_RELOC_PAGEOFF12: u8 = 4;
pub const ARM64_RELOC_GOT_LOAD_PAGE21: u8 = 5;
pub const ARM64_RELOC_GOT_LOAD_PAGEOFF12: u8 = 6;
pub const ARM64_RELOC_POINTER_TO_GOT: u8 = 7;
pub const ARM64_RELOC_TLVP_LOAD_PAGE21: u8 = 8;
pub const ARM64_RELOC_TLVP_LOAD_PAGEOFF12: u8 = 9;
pub const ARM64_RELOC_ADDEND: u8 = 10;

/// Mach-O relocation entry (8 bytes).
pub struct RelocationInfo {
    pub r_address: i32;
    pub r_info: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !RelocationInfo {
        const r_address = try greadI32(bytes, offset, endian);
        const r_info = try greadU32(bytes, offset, endian);
        return RelocationInfo{ r_address: r_address, r_info: r_info };
    }

    pub fn isScattered(): bool {
        const addr_u: u32 = @bitCast(_.r_address);
        return (addr_u & R_SCATTERED) != 0;
    }

    pub fn rSymbolnum(): usize {
        return @as(usize, _.r_info & 0x00ff_ffff);
    }

    pub fn rPcrel(): u8 {
        return @truncate((_.r_info >> 24) & 1);
    }

    pub fn rLength(): u8 {
        return @truncate((_.r_info >> 25) & 3);
    }

    pub fn rExtern(): u8 {
        return @truncate((_.r_info >> 27) & 1);
    }

    pub fn rType(): u8 {
        return @truncate((_.r_info >> 28) & 0xf);
    }

    pub fn isExtern(): bool {
        return _.rExtern() != 0;
    }

    pub fn isPic(): bool {
        return _.rPcrel() != 0;
    }
}

/// Iterator over relocations in a Mach-O section.
pub struct MachRelocationIterator {
    pub data: []const u8;
    pub count: usize;
    pub index: usize;
    pub endian: Endian;

    pub static fn init(bytes: []const u8, reloff: usize, nreloc: usize, endian: Endian): !MachRelocationIterator {
        if (nreloc == 0) {
            return MachRelocationIterator{ data: "", count: 0, index: 0, endian: endian };
        }
        const total = try checkedMul(nreloc, SIZEOF_RELOCATION_INFO);
        const end = try checkedAdd(reloff, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return MachRelocationIterator{
            data: bytes[reloff..end],
            count: nreloc,
            index: 0,
            endian: endian,
        };
    }

    pub fn next(*_): !(RelocationInfo?) {
        if (_.index >= _.count) return null;
        let off = _.index * SIZEOF_RELOCATION_INFO;
        const r = try RelocationInfo.parse(_.data, *off, _.endian);
        _.index += 1;
        return r;
    }
}
