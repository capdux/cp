// goblin/src/mach/commands_ext.cp — Additional Mach-O Load Commands, Rebase Interpreter, and Binary Writers

import { GoblinError } from "../error.cp";
import { Endian, BE, greadU8, greadU32, greadU64, greadUleb128, pwriteU32, checkedAdd } from "../container.cp";
import { MachHeader, SIZEOF_HEADER_32, SIZEOF_HEADER_64 } from "./header.cp";
import { FatHeader, SIZEOF_FAT_HEADER } from "./fat.cp";
import { MachSegment } from "./segment.cp";
import {
    REBASE_OPCODE_MASK,
    REBASE_IMMEDIATE_MASK,
    REBASE_OPCODE_DONE,
    REBASE_OPCODE_SET_TYPE_IMM,
    REBASE_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB,
    REBASE_OPCODE_ADD_ADDR_ULEB,
    REBASE_OPCODE_ADD_ADDR_IMM_SCALED,
    REBASE_OPCODE_DO_REBASE_IMM_TIMES,
    REBASE_OPCODE_DO_REBASE_ULEB_TIMES,
    REBASE_OPCODE_DO_REBASE_ADD_ADDR_ULEB,
    REBASE_OPCODE_DO_REBASE_ULEB_TIMES_SKIPPING_ULEB,
    REBASE_TYPE_POINTER,
} from "./bind_opcodes.cp";

pub struct BuildToolVersion {
    pub tool: u32;
    pub version: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !BuildToolVersion {
        const tool = try greadU32(bytes, offset, endian);
        const version = try greadU32(bytes, offset, endian);
        return BuildToolVersion{ tool: tool, version: version };
    }
}

pub struct PreboundDylibCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub name: u32;
    pub nmodules: u32;
    pub linked_modules: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !PreboundDylibCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const name = try greadU32(bytes, *off, endian);
        const nmodules = try greadU32(bytes, *off, endian);
        const linked_modules = try greadU32(bytes, *off, endian);
        return PreboundDylibCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            name: name,
            nmodules: nmodules,
            linked_modules: linked_modules,
        };
    }
}

pub struct RoutinesCommand32 {
    pub cmd: u32;
    pub cmdsize: u32;
    pub init_address: u32;
    pub init_module: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !RoutinesCommand32 {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const init_address = try greadU32(bytes, *off, endian);
        const init_module = try greadU32(bytes, *off, endian);
        return RoutinesCommand32{
            cmd: cmd,
            cmdsize: cmdsize,
            init_address: init_address,
            init_module: init_module,
        };
    }
}

pub struct RoutinesCommand64 {
    pub cmd: u32;
    pub cmdsize: u32;
    pub init_address: u64;
    pub init_module: u64;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !RoutinesCommand64 {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const init_address = try greadU64(bytes, *off, endian);
        const init_module = try greadU64(bytes, *off, endian);
        return RoutinesCommand64{
            cmd: cmd,
            cmdsize: cmdsize,
            init_address: init_address,
            init_module: init_module,
        };
    }
}

pub struct TwolevelHintsCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub offset: u32;
    pub nhints: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !TwolevelHintsCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const hints_off = try greadU32(bytes, *off, endian);
        const nhints = try greadU32(bytes, *off, endian);
        return TwolevelHintsCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            offset: hints_off,
            nhints: nhints,
        };
    }
}

pub struct PrebindCksumCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub cksum: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !PrebindCksumCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const cksum = try greadU32(bytes, *off, endian);
        return PrebindCksumCommand{ cmd: cmd, cmdsize: cmdsize, cksum: cksum };
    }
}

pub struct FilesetEntryCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub vmaddr: u64;
    pub fileoff: u64;
    pub entry_id: u32;
    pub reserved: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !FilesetEntryCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const vmaddr = try greadU64(bytes, *off, endian);
        const fileoff = try greadU64(bytes, *off, endian);
        const entry_id = try greadU32(bytes, *off, endian);
        const reserved = try greadU32(bytes, *off, endian);
        return FilesetEntryCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            vmaddr: vmaddr,
            fileoff: fileoff,
            entry_id: entry_id,
            reserved: reserved,
        };
    }
}

/// Decoded Mach-O dyld rebase location.
pub struct RebaseEntry {
    pub segment_index: usize;
    pub segment_offset: u64;
    pub address: u64;
    pub file_offset: u64;
    pub rebase_type: u8;
}

/// Interprets a Mach-O dyld rebase opcode stream into `RebaseEntry` records.
pub fn parseRebaseOpcodes(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    rebase_off: usize,
    rebase_size: usize,
    segments: []const MachSegment,
    is_64: bool,
): !std.ArrayListUnmanaged(RebaseEntry) {
    let out = std.ArrayListUnmanaged(RebaseEntry).empty;
    errdefer out.deinit(allocator);
    if (rebase_size == 0) return out;
    const end = try checkedAdd(rebase_off, rebase_size);
    if (end > bytes.len) return GoblinError.BufferTooShort;
    const stream = bytes[rebase_off..end];

    const ptr_size: u64 = if (is_64) 8 else 4;
    let off: usize = 0;
    let rebase_type: u8 = REBASE_TYPE_POINTER;
    let seg_idx: usize = 0;
    let seg_off: u64 = 0;

    while (off < stream.len) {
        const byte = try greadU8(stream, *off);
        const op = byte & REBASE_OPCODE_MASK;
        const imm = byte & REBASE_IMMEDIATE_MASK;

        switch (op) {
            REBASE_OPCODE_DONE => break,
            REBASE_OPCODE_SET_TYPE_IMM => {
                rebase_type = imm;
            },
            REBASE_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB => {
                seg_idx = @as(usize, imm);
                seg_off = try greadUleb128(stream, *off);
            },
            REBASE_OPCODE_ADD_ADDR_ULEB => {
                const delta = try greadUleb128(stream, *off);
                seg_off = seg_off +% delta;
            },
            REBASE_OPCODE_ADD_ADDR_IMM_SCALED => {
                seg_off = seg_off +% (@as(u64, imm) * ptr_size);
            },
            REBASE_OPCODE_DO_REBASE_IMM_TIMES => {
                let k: u8 = 0;
                while (k < imm) {
                    try emitRebase(allocator, *out, segments, seg_idx, seg_off, rebase_type);
                    seg_off = seg_off +% ptr_size;
                    k += 1;
                }
            },
            REBASE_OPCODE_DO_REBASE_ULEB_TIMES => {
                const count = try greadUleb128(stream, *off);
                let k: u64 = 0;
                while (k < count) {
                    try emitRebase(allocator, *out, segments, seg_idx, seg_off, rebase_type);
                    seg_off = seg_off +% ptr_size;
                    k += 1;
                }
            },
            REBASE_OPCODE_DO_REBASE_ADD_ADDR_ULEB => {
                try emitRebase(allocator, *out, segments, seg_idx, seg_off, rebase_type);
                const delta = try greadUleb128(stream, *off);
                seg_off = seg_off +% ptr_size +% delta;
            },
            REBASE_OPCODE_DO_REBASE_ULEB_TIMES_SKIPPING_ULEB => {
                const count = try greadUleb128(stream, *off);
                const skip = try greadUleb128(stream, *off);
                let k: u64 = 0;
                while (k < count) {
                    try emitRebase(allocator, *out, segments, seg_idx, seg_off, rebase_type);
                    seg_off = seg_off +% ptr_size +% skip;
                    k += 1;
                }
            },
            else => return GoblinError.Malformed,
        }
    }
    return out;
}

fn emitRebase(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(RebaseEntry),
    segments: []const MachSegment,
    seg_idx: usize,
    seg_off: u64,
    rebase_type: u8,
): !void {
    let addr: u64 = seg_off;
    let file_off: u64 = seg_off;
    if (seg_idx < segments.len) {
        addr = segments[seg_idx].vmaddr +% seg_off;
        file_off = segments[seg_idx].fileoff +% seg_off;
    }
    out.append(allocator, RebaseEntry{
        segment_index: seg_idx,
        segment_offset: seg_off,
        address: addr,
        file_offset: file_off,
        rebase_type: rebase_type,
    }) catch return GoblinError.OutOfMemory;
}

/// Serializes a 32-bit or 64-bit `MachHeader` into `buf` at `offset`.
pub fn pwriteMachHeader(buf: []u8, offset: usize, hdr: MachHeader, endian: Endian): !usize {
    const is_64 = hdr.is64();
    const needed = if (is_64) SIZEOF_HEADER_64 else SIZEOF_HEADER_32;
    const end = try checkedAdd(offset, needed);
    if (end > buf.len) return GoblinError.BufferTooShort;
    try pwriteU32(buf, offset + 0, hdr.magic, endian);
    try pwriteU32(buf, offset + 4, hdr.cputype, endian);
    try pwriteU32(buf, offset + 8, hdr.cpusubtype, endian);
    try pwriteU32(buf, offset + 12, hdr.filetype, endian);
    try pwriteU32(buf, offset + 16, hdr.ncmds, endian);
    try pwriteU32(buf, offset + 20, hdr.sizeofcmds, endian);
    try pwriteU32(buf, offset + 24, hdr.flags, endian);
    if (is_64) {
        try pwriteU32(buf, offset + 28, hdr.reserved, endian);
        return SIZEOF_HEADER_64;
    }
    return SIZEOF_HEADER_32;
}

/// Serializes an 8-byte `FatHeader` (big-endian) into `buf` at `offset`.
pub fn pwriteFatHeader(buf: []u8, offset: usize, hdr: FatHeader): !usize {
    const end = try checkedAdd(offset, SIZEOF_FAT_HEADER);
    if (end > buf.len) return GoblinError.BufferTooShort;
    try pwriteU32(buf, offset + 0, hdr.magic, BE);
    try pwriteU32(buf, offset + 4, hdr.nfat_arch, BE);
    return SIZEOF_FAT_HEADER;
}
