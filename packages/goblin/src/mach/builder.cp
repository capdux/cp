// goblin/src/mach/builder.cp — Mach-O 32/64 & Universal Fat Binary In-Memory Builders

import { GoblinError } from "../error.cp";
import { Endian, LE, BE, pwriteU32, pwriteU64 } from "../container.cp";
import { MachHeader, MH_MAGIC, MH_MAGIC_64, MH_EXECUTE, SIZEOF_HEADER_32, SIZEOF_HEADER_64 } from "./header.cp";
import { CpuType, CpuSubType, CPU_TYPE_X86_64, CPU_SUBTYPE_X86_64_ALL, CPU_TYPE_I386, CPU_SUBTYPE_I386_ALL } from "./cputype.cp";
import { LC_SEGMENT, LC_SEGMENT_64, LC_UUID, LC_MAIN, LC_LOAD_DYLIB, SIZEOF_SEGMENT_COMMAND_32, SIZEOF_SEGMENT_COMMAND_64 } from "./load_command.cp";
import { FatHeader, FAT_MAGIC, SIZEOF_FAT_HEADER, SIZEOF_FAT_ARCH_32 } from "./fat.cp";
import { pwriteMachHeader, pwriteFatHeader } from "./commands_ext.cp";

pub struct MachSegmentSpec {
    pub name: []const u8;
    pub vmaddr: u64;
    pub vmsize: u64;
    pub fileoff: u64;
    pub filesize: u64;
    pub maxprot: u32;
    pub initprot: u32;
}

/// In-memory Mach-O 32/64-bit binary builder.
pub struct MachOBuilder {
    pub is_64: bool;
    pub endian: Endian;
    pub cputype: CpuType;
    pub cpusubtype: CpuSubType;
    pub filetype: u32;
    pub flags: u32;
    pub segments: std.ArrayListUnmanaged(MachSegmentSpec);
    pub dylibs: std.ArrayListUnmanaged([]const u8);
    pub uuid: ([16]u8)?;
    pub entry_offset: u64?;
    pub allocator: std.mem.Allocator;

    pub static fn init64(allocator: std.mem.Allocator): MachOBuilder {
        return MachOBuilder{
            is_64: true,
            endian: LE,
            cputype: CPU_TYPE_X86_64,
            cpusubtype: CPU_SUBTYPE_X86_64_ALL,
            filetype: MH_EXECUTE,
            flags: 0x0020_0085,
            segments: std.ArrayListUnmanaged(MachSegmentSpec).empty,
            dylibs: std.ArrayListUnmanaged([]const u8).empty,
            uuid: null,
            entry_offset: null,
            allocator: allocator,
        };
    }

    pub static fn init32(allocator: std.mem.Allocator): MachOBuilder {
        return MachOBuilder{
            is_64: false,
            endian: LE,
            cputype: CPU_TYPE_I386,
            cpusubtype: CPU_SUBTYPE_I386_ALL,
            filetype: MH_EXECUTE,
            flags: 0x0000_0085,
            segments: std.ArrayListUnmanaged(MachSegmentSpec).empty,
            dylibs: std.ArrayListUnmanaged([]const u8).empty,
            uuid: null,
            entry_offset: null,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.segments.deinit(_.allocator);
        _.dylibs.deinit(_.allocator);
    }

    pub fn addSegment(*_, spec: MachSegmentSpec): !void {
        _.segments.append(_.allocator, spec) catch return GoblinError.OutOfMemory;
    }

    pub fn addDylib(*_, path: []const u8): !void {
        _.dylibs.append(_.allocator, path) catch return GoblinError.OutOfMemory;
    }

    pub fn setUuid(*_, uuid: [16]u8) {
        _.uuid = uuid;
    }

    pub fn setEntryOffset(*_, entryoff: u64) {
        _.entry_offset = entryoff;
    }

    /// Serializes the configured Mach-O image into a newly allocated byte buffer.
    pub fn build(allocator: std.mem.Allocator): ![]u8 {
        let cmds = std.ArrayListUnmanaged(u8).empty;
        defer cmds.deinit(allocator);
        let ncmds: u32 = 0;

        // 1. Segment commands
        let si: usize = 0;
        while (si < _.segments.items.len) {
            const seg = _.segments.items[si];
            if (_.is_64) {
                let raw: [SIZEOF_SEGMENT_COMMAND_64]u8 = [0; SIZEOF_SEGMENT_COMMAND_64];
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_64], 0, LC_SEGMENT_64, _.endian);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_64], 4, @intCast(SIZEOF_SEGMENT_COMMAND_64), _.endian);
                const nlen = if (seg.name.len <= 16) seg.name.len else 16;
                @memcpy(raw[8 .. 8 + nlen], seg.name[0..nlen]);
                try pwriteU64(raw[0..SIZEOF_SEGMENT_COMMAND_64], 24, seg.vmaddr, _.endian);
                try pwriteU64(raw[0..SIZEOF_SEGMENT_COMMAND_64], 32, seg.vmsize, _.endian);
                try pwriteU64(raw[0..SIZEOF_SEGMENT_COMMAND_64], 40, seg.fileoff, _.endian);
                try pwriteU64(raw[0..SIZEOF_SEGMENT_COMMAND_64], 48, seg.filesize, _.endian);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_64], 56, seg.maxprot, _.endian);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_64], 60, seg.initprot, _.endian);
                cmds.appendSlice(allocator, raw[0..SIZEOF_SEGMENT_COMMAND_64]) catch return GoblinError.OutOfMemory;
            } else {
                let raw: [SIZEOF_SEGMENT_COMMAND_32]u8 = [0; SIZEOF_SEGMENT_COMMAND_32];
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_32], 0, LC_SEGMENT, _.endian);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_32], 4, @intCast(SIZEOF_SEGMENT_COMMAND_32), _.endian);
                const nlen = if (seg.name.len <= 16) seg.name.len else 16;
                @memcpy(raw[8 .. 8 + nlen], seg.name[0..nlen]);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_32], 24, @truncate(seg.vmaddr), _.endian);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_32], 28, @truncate(seg.vmsize), _.endian);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_32], 32, @truncate(seg.fileoff), _.endian);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_32], 36, @truncate(seg.filesize), _.endian);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_32], 40, seg.maxprot, _.endian);
                try pwriteU32(raw[0..SIZEOF_SEGMENT_COMMAND_32], 44, seg.initprot, _.endian);
                cmds.appendSlice(allocator, raw[0..SIZEOF_SEGMENT_COMMAND_32]) catch return GoblinError.OutOfMemory;
            }
            ncmds += 1;
            si += 1;
        }

        // 2. LC_LOAD_DYLIB commands
        let di: usize = 0;
        while (di < _.dylibs.items.len) {
            const path = _.dylibs.items[di];
            const raw_len = 24 + path.len + 1;
            const padded = (raw_len + 7) & ~@as(usize, 7);
            const buf = allocator.alloc(u8, padded) catch return GoblinError.OutOfMemory;
            defer allocator.free(buf);
            @memset(buf, 0);
            try pwriteU32(buf, 0, LC_LOAD_DYLIB, _.endian);
            try pwriteU32(buf, 4, @intCast(padded), _.endian);
            try pwriteU32(buf, 8, 24, _.endian);
            try pwriteU32(buf, 12, 2, _.endian);
            try pwriteU32(buf, 16, 0x0001_0000, _.endian);
            try pwriteU32(buf, 20, 0x0001_0000, _.endian);
            @memcpy(buf[24 .. 24 + path.len], path);
            cmds.appendSlice(allocator, buf) catch return GoblinError.OutOfMemory;
            ncmds += 1;
            di += 1;
        }

        // 3. LC_UUID
        if (u := _.uuid) {
            let raw: [24]u8 = [0; 24];
            try pwriteU32(raw[0..24], 0, LC_UUID, _.endian);
            try pwriteU32(raw[0..24], 4, 24, _.endian);
            @memcpy(raw[8..24], u[0..16]);
            cmds.appendSlice(allocator, raw[0..24]) catch return GoblinError.OutOfMemory;
            ncmds += 1;
        }

        // 4. LC_MAIN
        if (ep := _.entry_offset) {
            let raw: [24]u8 = [0; 24];
            try pwriteU32(raw[0..24], 0, LC_MAIN, _.endian);
            try pwriteU32(raw[0..24], 4, 24, _.endian);
            try pwriteU64(raw[0..24], 8, ep, _.endian);
            try pwriteU64(raw[0..24], 16, 0, _.endian);
            cmds.appendSlice(allocator, raw[0..24]) catch return GoblinError.OutOfMemory;
            ncmds += 1;
        }

        const hdr_sz = if (_.is_64) SIZEOF_HEADER_64 else SIZEOF_HEADER_32;
        const total = hdr_sz + cmds.items.len;
        const out = allocator.alloc(u8, total) catch return GoblinError.OutOfMemory;
        @memset(out, 0);

        const hdr = MachHeader{
            magic: if (_.is_64) MH_MAGIC_64 else MH_MAGIC,
            cputype: _.cputype,
            cpusubtype: _.cpusubtype,
            filetype: _.filetype,
            ncmds: ncmds,
            sizeofcmds: @intCast(cmds.items.len),
            flags: _.flags,
            reserved: 0,
        };
        * = try pwriteMachHeader(out, 0, hdr, _.endian);
        @memcpy(out[hdr_sz..total], cmds.items);
        return out;
    }
}

pub struct FatSliceSpec {
    pub cputype: CpuType;
    pub cpusubtype: CpuSubType;
    pub data: []const u8;
}

/// Builds a 32-bit Universal Fat Mach-O archive combining multiple architecture slices.
pub fn buildFatMachO(allocator: std.mem.Allocator, slices: []const FatSliceSpec): ![]u8 {
    const hdr_total = SIZEOF_FAT_HEADER + slices.len * SIZEOF_FAT_ARCH_32;
    let cur = (hdr_total + 15) & ~@as(usize, 15);
    let offsets = std.ArrayListUnmanaged(usize).empty;
    defer offsets.deinit(allocator);

    let i: usize = 0;
    while (i < slices.len) {
        offsets.append(allocator, cur) catch return GoblinError.OutOfMemory;
        cur += (slices[i].data.len + 15) & ~@as(usize, 15);
        i += 1;
    }

    const out = allocator.alloc(u8, cur) catch return GoblinError.OutOfMemory;
    @memset(out, 0);

    * = try pwriteFatHeader(out, 0, FatHeader{
        magic: FAT_MAGIC,
        nfat_arch: @intCast(slices.len),
    });

    let j: usize = 0;
    while (j < slices.len) {
        const aoff = SIZEOF_FAT_HEADER + j * SIZEOF_FAT_ARCH_32;
        try pwriteU32(out, aoff + 0, slices[j].cputype, BE);
        try pwriteU32(out, aoff + 4, slices[j].cpusubtype, BE);
        try pwriteU32(out, aoff + 8, @intCast(offsets.items[j]), BE);
        try pwriteU32(out, aoff + 12, @intCast(slices[j].data.len), BE);
        try pwriteU32(out, aoff + 16, 4, BE);
        @memcpy(out[offsets.items[j] .. offsets.items[j] + slices[j].data.len], slices[j].data);
        j += 1;
    }
    return out;
}
