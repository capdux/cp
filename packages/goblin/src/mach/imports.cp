// goblin/src/mach/imports.cp — Mach-O dyld Bind Opcode Interpreter for Imports

import { GoblinError } from "../error.cp";
import { greadU8, greadUleb128, greadSleb128, greadCStr, checkedAdd } from "../container.cp";
import {
    BIND_OPCODE_MASK,
    BIND_IMMEDIATE_MASK,
    BIND_OPCODE_DONE,
    BIND_OPCODE_SET_DYLIB_ORDINAL_IMM,
    BIND_OPCODE_SET_DYLIB_ORDINAL_ULEB,
    BIND_OPCODE_SET_DYLIB_SPECIAL_IMM,
    BIND_OPCODE_SET_SYMBOL_TRAILING_FLAGS_IMM,
    BIND_OPCODE_SET_TYPE_IMM,
    BIND_OPCODE_SET_ADDEND_SLEB,
    BIND_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB,
    BIND_OPCODE_ADD_ADDR_ULEB,
    BIND_OPCODE_DO_BIND,
    BIND_OPCODE_DO_BIND_ADD_ADDR_ULEB,
    BIND_OPCODE_DO_BIND_ADD_ADDR_IMM_SCALED,
    BIND_OPCODE_DO_BIND_ULEB_TIMES_SKIPPING_ULEB,
    BIND_TYPE_POINTER,
} from "./bind_opcodes.cp";
import { MachSegment } from "./segment.cp";

pub struct MachImport {
    pub name: []const u8;
    pub dylib: []const u8;
    pub is_lazy: bool;
    pub offset: u64;
    pub size: usize;
    pub address: u64;
    pub addend: i64;
    pub is_weak: bool;
}

/// Interprets a Mach-O dyld bind opcode stream (regular, weak, or lazy) into `MachImport` records.
pub fn parseBindOpcodes(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    bind_off: usize,
    bind_size: usize,
    segments: []const MachSegment,
    libs: []const []const u8,
    is_lazy: bool,
    is_64: bool,
): !std.ArrayListUnmanaged(MachImport) {
    let out = std.ArrayListUnmanaged(MachImport).empty;
    errdefer out.deinit(allocator);

    if (bind_size == 0) return out;
    const end = try checkedAdd(bind_off, bind_size);
    if (end > bytes.len) return GoblinError.BufferTooShort;
    const stream = bytes[bind_off..end];

    const ptr_size: u64 = if (is_64) 8 else 4;
    let off: usize = 0;
    let dylib_ordinal: i64 = 0;
    let symbol_name: []const u8 = "";
    let symbol_flags: u8 = 0;
    let bind_type: u8 = BIND_TYPE_POINTER;
    let addend: i64 = 0;
    let segment_index: usize = 0;
    let segment_offset: u64 = 0;

    while (off < stream.len) {
        const byte = try greadU8(stream, *off);
        const opcode = byte & BIND_OPCODE_MASK;
        const imm = byte & BIND_IMMEDIATE_MASK;

        switch (opcode) {
            BIND_OPCODE_DONE => {
                if (!is_lazy) break;
            },
            BIND_OPCODE_SET_DYLIB_ORDINAL_IMM => {
                dylib_ordinal = @as(i64, imm);
            },
            BIND_OPCODE_SET_DYLIB_ORDINAL_ULEB => {
                dylib_ordinal = @intCast(try greadUleb128(stream, *off));
            },
            BIND_OPCODE_SET_DYLIB_SPECIAL_IMM => {
                if (imm == 0) {
                    dylib_ordinal = 0;
                } else {
                    const signed_imm: i8 = @bitCast(BIND_OPCODE_MASK | imm);
                    dylib_ordinal = @as(i64, signed_imm);
                }
            },
            BIND_OPCODE_SET_SYMBOL_TRAILING_FLAGS_IMM => {
                symbol_flags = imm;
                symbol_name = try greadCStr(stream, *off);
            },
            BIND_OPCODE_SET_TYPE_IMM => {
                bind_type = imm;
                * = bind_type;
            },
            BIND_OPCODE_SET_ADDEND_SLEB => {
                addend = try greadSleb128(stream, *off);
            },
            BIND_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB => {
                segment_index = @as(usize, imm);
                segment_offset = try greadUleb128(stream, *off);
            },
            BIND_OPCODE_ADD_ADDR_ULEB => {
                const delta = try greadUleb128(stream, *off);
                segment_offset = segment_offset +% delta;
            },
            BIND_OPCODE_DO_BIND => {
                try emitImport(allocator, *out, segments, libs, segment_index, segment_offset, symbol_name, symbol_flags, dylib_ordinal, addend, is_lazy, ptr_size);
                segment_offset = segment_offset +% ptr_size;
            },
            BIND_OPCODE_DO_BIND_ADD_ADDR_ULEB => {
                try emitImport(allocator, *out, segments, libs, segment_index, segment_offset, symbol_name, symbol_flags, dylib_ordinal, addend, is_lazy, ptr_size);
                const delta = try greadUleb128(stream, *off);
                segment_offset = segment_offset +% ptr_size +% delta;
            },
            BIND_OPCODE_DO_BIND_ADD_ADDR_IMM_SCALED => {
                try emitImport(allocator, *out, segments, libs, segment_index, segment_offset, symbol_name, symbol_flags, dylib_ordinal, addend, is_lazy, ptr_size);
                segment_offset = segment_offset +% ptr_size +% (@as(u64, imm) * ptr_size);
            },
            BIND_OPCODE_DO_BIND_ULEB_TIMES_SKIPPING_ULEB => {
                const count = try greadUleb128(stream, *off);
                const skip = try greadUleb128(stream, *off);
                let k: u64 = 0;
                while (k < count) {
                    try emitImport(allocator, *out, segments, libs, segment_index, segment_offset, symbol_name, symbol_flags, dylib_ordinal, addend, is_lazy, ptr_size);
                    segment_offset = segment_offset +% ptr_size +% skip;
                    k += 1;
                }
            },
            else => return GoblinError.Malformed,
        }
    }

    return out;
}

fn emitImport(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(MachImport),
    segments: []const MachSegment,
    libs: []const []const u8,
    segment_index: usize,
    segment_offset: u64,
    symbol_name: []const u8,
    symbol_flags: u8,
    dylib_ordinal: i64,
    addend: i64,
    is_lazy: bool,
    ptr_size: u64,
): !void {
    let addr: u64 = segment_offset;
    let file_off: u64 = segment_offset;
    if (segment_index < segments.len) {
        addr = segments[segment_index].vmaddr +% segment_offset;
        file_off = segments[segment_index].fileoff +% segment_offset;
    }
    let dylib_name: []const u8 = "";
    if (dylib_ordinal >= 0) {
        const idx: usize = @intCast(dylib_ordinal);
        if (idx < libs.len) {
            dylib_name = libs[idx];
        }
    }
    out.append(allocator, MachImport{
        name: symbol_name,
        dylib: dylib_name,
        is_lazy: is_lazy,
        offset: file_off,
        size: @intCast(ptr_size),
        address: addr,
        addend: addend,
        is_weak: (symbol_flags & 0x1) != 0,
    }) catch return GoblinError.OutOfMemory;
}
