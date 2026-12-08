// goblin/src/mach/fat.cp — Mach-O Fat (Universal / Multi-Architecture) binary parser

import { GoblinError } from "../error.cp";
import { BE, preadU32, greadU32, greadU64, checkedAdd, checkedMul } from "../container.cp";
import { CpuType, CpuSubType } from "./cputype.cp";

pub const FAT_MAGIC: u32 = 0xcafe_babe;
pub const FAT_CIGAM: u32 = 0xbeba_feca;
pub const FAT_MAGIC_64: u32 = 0xcafe_babf;
pub const FAT_CIGAM_64: u32 = 0xbfba_feca;

pub const SIZEOF_FAT_HEADER: usize = 8;
pub const SIZEOF_FAT_ARCH_32: usize = 20;
pub const SIZEOF_FAT_ARCH_64: usize = 32;

pub struct FatHeader {
    pub magic: u32;
    pub nfat_arch: u32;

    pub static fn parse(bytes: []const u8): !FatHeader {
        if (bytes.len < SIZEOF_FAT_HEADER) return GoblinError.BufferTooShort;
        const magic = try preadU32(bytes, 0, BE);
        if (magic != FAT_MAGIC and magic != FAT_MAGIC_64) {
            return GoblinError.BadMagic;
        }
        const nfat_arch = try preadU32(bytes, 4, BE);
        return FatHeader{ magic: magic, nfat_arch: nfat_arch };
    }

    pub fn is64(): bool {
        return _.magic == FAT_MAGIC_64;
    }
}

pub struct FatArch32 {
    pub cputype: CpuType;
    pub cpusubtype: CpuSubType;
    pub offset: u32;
    pub size: u32;
    pub align_val: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !FatArch32 {
        const cputype = try greadU32(bytes, offset, BE);
        const cpusubtype = try greadU32(bytes, offset, BE);
        const arch_off = try greadU32(bytes, offset, BE);
        const sz = try greadU32(bytes, offset, BE);
        const align_val = try greadU32(bytes, offset, BE);
        return FatArch32{
            cputype: cputype,
            cpusubtype: cpusubtype,
            offset: arch_off,
            size: sz,
            align_val: align_val,
        };
    }

    pub fn toFatArch(): FatArch {
        return FatArch{
            cputype: _.cputype,
            cpusubtype: _.cpusubtype,
            offset: @as(u64, _.offset),
            size: @as(u64, _.size),
            align_val: _.align_val,
        };
    }
}

pub struct FatArch64 {
    pub cputype: CpuType;
    pub cpusubtype: CpuSubType;
    pub offset: u64;
    pub size: u64;
    pub align_val: u32;
    pub reserved: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !FatArch64 {
        const cputype = try greadU32(bytes, offset, BE);
        const cpusubtype = try greadU32(bytes, offset, BE);
        const arch_off = try greadU64(bytes, offset, BE);
        const sz = try greadU64(bytes, offset, BE);
        const align_val = try greadU32(bytes, offset, BE);
        const reserved = try greadU32(bytes, offset, BE);
        return FatArch64{
            cputype: cputype,
            cpusubtype: cpusubtype,
            offset: arch_off,
            size: sz,
            align_val: align_val,
            reserved: reserved,
        };
    }

    pub fn toFatArch(): FatArch {
        return FatArch{
            cputype: _.cputype,
            cpusubtype: _.cpusubtype,
            offset: _.offset,
            size: _.size,
            align_val: _.align_val,
        };
    }
}

/// Unified platform-independent Fat architecture slice descriptor.
pub struct FatArch {
    pub cputype: CpuType;
    pub cpusubtype: CpuSubType;
    pub offset: u64;
    pub size: u64;
    pub align_val: u32;

    pub fn slice(bytes: []const u8): ![]const u8 {
        const start: usize = @intCast(_.offset);
        const sz: usize = @intCast(_.size);
        const end = try checkedAdd(start, sz);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return bytes[start..end];
    }
}

/// A parsed Fat (Universal) Mach-O container.
pub struct MultiArch {
    pub data: []const u8;
    pub header: FatHeader;
    pub arches: std.ArrayListUnmanaged(FatArch);
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !MultiArch {
        const header = try FatHeader.parse(bytes);
        const is_64 = header.is64();
        const ent_size = if (is_64) SIZEOF_FAT_ARCH_64 else SIZEOF_FAT_ARCH_32;
        const total = try checkedMul(@as(usize, header.nfat_arch), ent_size);
        const end = try checkedAdd(SIZEOF_FAT_HEADER, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;

        let arches = std.ArrayListUnmanaged(FatArch).empty;
        errdefer arches.deinit(allocator);

        let cur: usize = SIZEOF_FAT_HEADER;
        let i: u32 = 0;
        while (i < header.nfat_arch) {
            if (is_64) {
                const a64 = try FatArch64.parse(bytes, *cur);
                arches.append(allocator, a64.toFatArch()) catch return GoblinError.OutOfMemory;
            } else {
                const a32 = try FatArch32.parse(bytes, *cur);
                arches.append(allocator, a32.toFatArch()) catch return GoblinError.OutOfMemory;
            }
            i += 1;
        }

        return MultiArch{
            data: bytes,
            header: header,
            arches: arches,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.arches.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.arches.items.len;
    }

    pub fn findCputype(cputype: CpuType): FatArch? {
        let i: usize = 0;
        while (i < _.arches.items.len) {
            if (_.arches.items[i].cputype == cputype) {
                return _.arches.items[i];
            }
            i += 1;
        }
        return null;
    }
}
