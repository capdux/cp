// goblin/src/mach/segment.cp — Mach-O Segment and Section parsing

import { GoblinError } from "../error.cp";
import { Ctx, Endian, greadU32, greadU64, greadSlice, checkedAdd, checkedMul } from "../container.cp";
import { SegmentCommand32, SegmentCommand64, SIZEOF_SEGMENT_COMMAND_32, SIZEOF_SEGMENT_COMMAND_64, SIZEOF_SECTION_32, SIZEOF_SECTION_64 } from "./load_command.cp";

fn trimNull16(arr: *const [16]u8): []const u8 {
    let len: usize = 0;
    while (len < 16 and arr.*[len] != 0) {
        len += 1;
    }
    return arr.*[0..len];
}

pub struct Section32 {
    pub sectname: [16]u8;
    pub segname: [16]u8;
    pub addr: u32;
    pub size: u32;
    pub offset: u32;
    pub align_val: u32;
    pub reloff: u32;
    pub nreloc: u32;
    pub flags: u32;
    pub reserved1: u32;
    pub reserved2: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Section32 {
        const raw_sect = try greadSlice(bytes, offset, 16);
        let sectname: [16]u8 = [0; 16];
        @memcpy(sectname[0..16], raw_sect);
        const raw_seg = try greadSlice(bytes, offset, 16);
        let segname: [16]u8 = [0; 16];
        @memcpy(segname[0..16], raw_seg);
        const addr = try greadU32(bytes, offset, endian);
        const sz = try greadU32(bytes, offset, endian);
        const sec_off = try greadU32(bytes, offset, endian);
        const align_val = try greadU32(bytes, offset, endian);
        const reloff = try greadU32(bytes, offset, endian);
        const nreloc = try greadU32(bytes, offset, endian);
        const flags = try greadU32(bytes, offset, endian);
        const reserved1 = try greadU32(bytes, offset, endian);
        const reserved2 = try greadU32(bytes, offset, endian);
        return Section32{
            sectname: sectname,
            segname: segname,
            addr: addr,
            size: sz,
            offset: sec_off,
            align_val: align_val,
            reloff: reloff,
            nreloc: nreloc,
            flags: flags,
            reserved1: reserved1,
            reserved2: reserved2,
        };
    }

    pub fn toSection(): MachSection {
        return MachSection{
            sectname: _.sectname,
            segname: _.segname,
            addr: @as(u64, _.addr),
            size: @as(u64, _.size),
            offset: _.offset,
            align_val: _.align_val,
            reloff: _.reloff,
            nreloc: _.nreloc,
            flags: _.flags,
            reserved1: _.reserved1,
            reserved2: _.reserved2,
            reserved3: 0,
        };
    }
}

pub struct Section64 {
    pub sectname: [16]u8;
    pub segname: [16]u8;
    pub addr: u64;
    pub size: u64;
    pub offset: u32;
    pub align_val: u32;
    pub reloff: u32;
    pub nreloc: u32;
    pub flags: u32;
    pub reserved1: u32;
    pub reserved2: u32;
    pub reserved3: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Section64 {
        const raw_sect = try greadSlice(bytes, offset, 16);
        let sectname: [16]u8 = [0; 16];
        @memcpy(sectname[0..16], raw_sect);
        const raw_seg = try greadSlice(bytes, offset, 16);
        let segname: [16]u8 = [0; 16];
        @memcpy(segname[0..16], raw_seg);
        const addr = try greadU64(bytes, offset, endian);
        const sz = try greadU64(bytes, offset, endian);
        const sec_off = try greadU32(bytes, offset, endian);
        const align_val = try greadU32(bytes, offset, endian);
        const reloff = try greadU32(bytes, offset, endian);
        const nreloc = try greadU32(bytes, offset, endian);
        const flags = try greadU32(bytes, offset, endian);
        const reserved1 = try greadU32(bytes, offset, endian);
        const reserved2 = try greadU32(bytes, offset, endian);
        const reserved3 = try greadU32(bytes, offset, endian);
        return Section64{
            sectname: sectname,
            segname: segname,
            addr: addr,
            size: sz,
            offset: sec_off,
            align_val: align_val,
            reloff: reloff,
            nreloc: nreloc,
            flags: flags,
            reserved1: reserved1,
            reserved2: reserved2,
            reserved3: reserved3,
        };
    }

    pub fn toSection(): MachSection {
        return MachSection{
            sectname: _.sectname,
            segname: _.segname,
            addr: _.addr,
            size: _.size,
            offset: _.offset,
            align_val: _.align_val,
            reloff: _.reloff,
            nreloc: _.nreloc,
            flags: _.flags,
            reserved1: _.reserved1,
            reserved2: _.reserved2,
            reserved3: _.reserved3,
        };
    }
}

/// Unified platform-independent Mach-O Section.
pub struct MachSection {
    pub sectname: [16]u8;
    pub segname: [16]u8;
    pub addr: u64;
    pub size: u64;
    pub offset: u32;
    pub align_val: u32;
    pub reloff: u32;
    pub nreloc: u32;
    pub flags: u32;
    pub reserved1: u32;
    pub reserved2: u32;
    pub reserved3: u32;

    pub fn name(*_): []const u8 {
        return trimNull16(&_.sectname);
    }

    pub fn segName(*_): []const u8 {
        return trimNull16(&_.segname);
    }

    pub fn data(bytes: []const u8): ![]const u8 {
        const start: usize = @as(usize, _.offset);
        const sz: usize = @intCast(_.size);
        const end = try checkedAdd(start, sz);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return bytes[start..end];
    }
}

/// Unified platform-independent Mach-O Segment.
pub struct MachSegment {
    pub cmd: u32;
    pub cmdsize: u32;
    pub segname: [16]u8;
    pub vmaddr: u64;
    pub vmsize: u64;
    pub fileoff: u64;
    pub filesize: u64;
    pub maxprot: u32;
    pub initprot: u32;
    pub nsects: u32;
    pub flags: u32;
    pub sections_offset: usize;
    pub ctx: Ctx;

    pub static fn from32(cmd: SegmentCommand32, cmd_offset: usize, ctx: Ctx): MachSegment {
        return MachSegment{
            cmd: cmd.cmd,
            cmdsize: cmd.cmdsize,
            segname: cmd.segname,
            vmaddr: @as(u64, cmd.vmaddr),
            vmsize: @as(u64, cmd.vmsize),
            fileoff: @as(u64, cmd.fileoff),
            filesize: @as(u64, cmd.filesize),
            maxprot: cmd.maxprot,
            initprot: cmd.initprot,
            nsects: cmd.nsects,
            flags: cmd.flags,
            sections_offset: cmd_offset + SIZEOF_SEGMENT_COMMAND_32,
            ctx: ctx,
        };
    }

    pub static fn from64(cmd: SegmentCommand64, cmd_offset: usize, ctx: Ctx): MachSegment {
        return MachSegment{
            cmd: cmd.cmd,
            cmdsize: cmd.cmdsize,
            segname: cmd.segname,
            vmaddr: cmd.vmaddr,
            vmsize: cmd.vmsize,
            fileoff: cmd.fileoff,
            filesize: cmd.filesize,
            maxprot: cmd.maxprot,
            initprot: cmd.initprot,
            nsects: cmd.nsects,
            flags: cmd.flags,
            sections_offset: cmd_offset + SIZEOF_SEGMENT_COMMAND_64,
            ctx: ctx,
        };
    }

    pub fn name(*_): []const u8 {
        return trimNull16(&_.segname);
    }

    pub fn data(bytes: []const u8): ![]const u8 {
        const start: usize = @intCast(_.fileoff);
        const sz: usize = @intCast(_.filesize);
        const end = try checkedAdd(start, sz);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return bytes[start..end];
    }

    pub fn sections(allocator: std.mem.Allocator, bytes: []const u8): !std.ArrayListUnmanaged(MachSection) {
        let out = std.ArrayListUnmanaged(MachSection).empty;
        errdefer out.deinit(allocator);
        if (_.nsects == 0) return out;

        const ent_size = if (_.ctx.isBig()) SIZEOF_SECTION_64 else SIZEOF_SECTION_32;
        const total = try checkedMul(@as(usize, _.nsects), ent_size);
        const end = try checkedAdd(_.sections_offset, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;

        let cur: usize = _.sections_offset + 0;
        let i: u32 = 0;
        while (i < _.nsects) {
            if (_.ctx.isBig()) {
                const s64 = try Section64.parse(bytes, *cur, _.ctx.le);
                out.append(allocator, s64.toSection()) catch return GoblinError.OutOfMemory;
            } else {
                const s32 = try Section32.parse(bytes, *cur, _.ctx.le);
                out.append(allocator, s32.toSection()) catch return GoblinError.OutOfMemory;
            }
            i += 1;
        }
        return out;
    }
}
