// Prefixed WebAssembly instructions: 0xFB (GC), 0xFC (Bulk Memory/Table/Sat-Trunc),
// 0xFD (SIMD 128-bit), and 0xFE (Threads & Atomics).
// Ported from crates.io/wasmprinter@0.264.0 src/operator.rs.

import { BinaryReader } from "./reader.cp";
import { PrintBuffer } from "./print.cp";
import { MemArg, ModuleNames, readHeapType } from "./types.cp";
import { OperatorState } from "./operand_stack.cp";
import { simdFullOpcodeName } from "./simd_full.cp";

const std = @import("std");

/// Dispatch multi-byte prefixed WebAssembly instructions (`0xFB`, `0xFC`, `0xFD`, `0xFE`).
pub fn printPrefixedOp(
    prefix: u8,
    r: *BinaryReader,
    p: *PrintBuffer,
    names: *const ModuleNames,
    state: *OperatorState,
): !void {
    * = names;
    * = state;
    switch (prefix) {
        0xfb => try printGcOp(r, p),
        0xfc => try printMiscOp(r, p),
        0xfd => try printSimdOp(r, p),
        0xfe => try printAtomicOp(r, p),
        else => return error.UnknownOpcodePrefix,
    }
}

/// 0xFB — WebAssembly GC proposal instructions.
fn printGcOp(r: *BinaryReader, p: *PrintBuffer): !void {
    const sub = try r.readVarU32();
    switch (sub) {
        0x00 => { try p.writeKeyword("struct.new"); try p.writeSpace(); try p.writeU32(try r.readVarU32()); },
        0x01 => { try p.writeKeyword("struct.new_default"); try p.writeSpace(); try p.writeU32(try r.readVarU32()); },
        0x02 => {
            try p.writeKeyword("struct.get");
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
        },
        0x03 => {
            try p.writeKeyword("struct.get_s");
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
        },
        0x04 => {
            try p.writeKeyword("struct.get_u");
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
        },
        0x05 => {
            try p.writeKeyword("struct.set");
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
        },
        0x06 => { try p.writeKeyword("array.new"); try p.writeSpace(); try p.writeU32(try r.readVarU32()); },
        0x07 => { try p.writeKeyword("array.new_default"); try p.writeSpace(); try p.writeU32(try r.readVarU32()); },
        0x08 => {
            try p.writeKeyword("array.new_fixed");
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
        },
        0x09 => {
            try p.writeKeyword("array.new_data");
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
        },
        0x0a => {
            try p.writeKeyword("array.new_elem");
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
        },
        0x0b => { try p.writeKeyword("array.get"); try p.writeSpace(); try p.writeU32(try r.readVarU32()); },
        0x0c => { try p.writeKeyword("array.get_s"); try p.writeSpace(); try p.writeU32(try r.readVarU32()); },
        0x0d => { try p.writeKeyword("array.get_u"); try p.writeSpace(); try p.writeU32(try r.readVarU32()); },
        0x0e => { try p.writeKeyword("array.set"); try p.writeSpace(); try p.writeU32(try r.readVarU32()); },
        0x0f => try p.writeKeyword("array.len"),
        0x10 => { try p.writeKeyword("array.fill"); try p.writeSpace(); try p.writeU32(try r.readVarU32()); },
        0x11 => {
            try p.writeKeyword("array.copy");
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
            try p.writeSpace();
            try p.writeU32(try r.readVarU32());
        },
        0x14 => {
            const ht = try readHeapType(r);
            try p.writeKeyword("ref.test");
            try p.writeStr(" (");
            try p.writeType("ref");
            try p.writeSpace();
            try ht.print(p);
            try p.writeStr(")");
        },
        0x15 => {
            const ht = try readHeapType(r);
            try p.writeKeyword("ref.test");
            try p.writeStr(" (");
            try p.writeType("ref null");
            try p.writeSpace();
            try ht.print(p);
            try p.writeStr(")");
        },
        0x16 => {
            const ht = try readHeapType(r);
            try p.writeKeyword("ref.cast");
            try p.writeStr(" (");
            try p.writeType("ref");
            try p.writeSpace();
            try ht.print(p);
            try p.writeStr(")");
        },
        0x17 => {
            const ht = try readHeapType(r);
            try p.writeKeyword("ref.cast");
            try p.writeStr(" (");
            try p.writeType("ref null");
            try p.writeSpace();
            try ht.print(p);
            try p.writeStr(")");
        },
        0x1a => try p.writeKeyword("any.convert_extern"),
        0x1b => try p.writeKeyword("extern.convert_any"),
        0x1c => try p.writeKeyword("ref.i31"),
        0x1d => try p.writeKeyword("i31.get_s"),
        0x1e => try p.writeKeyword("i31.get_u"),
        else => return error.UnknownGcOpcode,
    }
}

/// 0xFC — Saturating truncation, bulk memory, and bulk table operations.
fn printMiscOp(r: *BinaryReader, p: *PrintBuffer): !void {
    const sub = try r.readVarU32();
    switch (sub) {
        0x00 => try p.writeKeyword("i32.trunc_sat_f32_s"),
        0x01 => try p.writeKeyword("i32.trunc_sat_f32_u"),
        0x02 => try p.writeKeyword("i32.trunc_sat_f64_s"),
        0x03 => try p.writeKeyword("i32.trunc_sat_f64_u"),
        0x04 => try p.writeKeyword("i64.trunc_sat_f32_s"),
        0x05 => try p.writeKeyword("i64.trunc_sat_f32_u"),
        0x06 => try p.writeKeyword("i64.trunc_sat_f64_s"),
        0x07 => try p.writeKeyword("i64.trunc_sat_f64_u"),
        0x08 => {
            const data_idx = try r.readVarU32();
            const mem_idx = try r.readVarU32();
            try p.writeKeyword("memory.init");
            if (mem_idx != 0) { try p.writeSpace(); try p.writeU32(mem_idx); }
            try p.writeSpace();
            try p.writeU32(data_idx);
        },
        0x09 => {
            const data_idx = try r.readVarU32();
            try p.writeKeyword("data.drop");
            try p.writeSpace();
            try p.writeU32(data_idx);
        },
        0x0a => {
            const dst_mem = try r.readVarU32();
            const src_mem = try r.readVarU32();
            try p.writeKeyword("memory.copy");
            if (dst_mem != 0 or src_mem != 0) {
                try p.writeSpace();
                try p.writeU32(dst_mem);
                try p.writeSpace();
                try p.writeU32(src_mem);
            }
        },
        0x0b => {
            const mem_idx = try r.readVarU32();
            try p.writeKeyword("memory.fill");
            if (mem_idx != 0) { try p.writeSpace(); try p.writeU32(mem_idx); }
        },
        0x0c => {
            const elem_idx = try r.readVarU32();
            const table_idx = try r.readVarU32();
            try p.writeKeyword("table.init");
            if (table_idx != 0) { try p.writeSpace(); try p.writeU32(table_idx); }
            try p.writeSpace();
            try p.writeU32(elem_idx);
        },
        0x0d => {
            const elem_idx = try r.readVarU32();
            try p.writeKeyword("elem.drop");
            try p.writeSpace();
            try p.writeU32(elem_idx);
        },
        0x0e => {
            const dst_t = try r.readVarU32();
            const src_t = try r.readVarU32();
            try p.writeKeyword("table.copy");
            if (dst_t != 0 or src_t != 0) {
                try p.writeSpace();
                try p.writeU32(dst_t);
                try p.writeSpace();
                try p.writeU32(src_t);
            }
        },
        0x0f => {
            const t = try r.readVarU32();
            try p.writeKeyword("table.grow");
            if (t != 0) { try p.writeSpace(); try p.writeU32(t); }
        },
        0x10 => {
            const t = try r.readVarU32();
            try p.writeKeyword("table.size");
            if (t != 0) { try p.writeSpace(); try p.writeU32(t); }
        },
        0x11 => {
            const t = try r.readVarU32();
            try p.writeKeyword("table.fill");
            if (t != 0) { try p.writeSpace(); try p.writeU32(t); }
        },
        else => return error.UnknownMiscOpcode,
    }
}

/// 0xFD — WebAssembly 128-bit SIMD instructions.
fn printSimdOp(r: *BinaryReader, p: *PrintBuffer): !void {
    const sub = try r.readVarU32();
    switch (sub) {
        0x00 => try printSimdMem("v128.load", 4, r, p),
        0x01 => try printSimdMem("v128.load8x8_s", 3, r, p),
        0x02 => try printSimdMem("v128.load8x8_u", 3, r, p),
        0x03 => try printSimdMem("v128.load16x4_s", 3, r, p),
        0x04 => try printSimdMem("v128.load16x4_u", 3, r, p),
        0x05 => try printSimdMem("v128.load32x2_s", 3, r, p),
        0x06 => try printSimdMem("v128.load32x2_u", 3, r, p),
        0x07 => try printSimdMem("v128.load8_splat", 0, r, p),
        0x08 => try printSimdMem("v128.load16_splat", 1, r, p),
        0x09 => try printSimdMem("v128.load32_splat", 2, r, p),
        0x0a => try printSimdMem("v128.load64_splat", 3, r, p),
        0x0b => try printSimdMem("v128.store", 4, r, p),
        0x0c => {
            const bytes = try r.readV128();
            try p.writeKeyword("v128.const");
            try p.writeStr(" i32x4");
            let k: usize = 0;
            while (k < 4) {
                const w: u32 = @as(u32, bytes[k * 4]) |
                    (@as(u32, bytes[k * 4 + 1]) << 8) |
                    (@as(u32, bytes[k * 4 + 2]) << 16) |
                    (@as(u32, bytes[k * 4 + 3]) << 24);
                try p.writeStr(" 0x");
                try p.writeHexU32(w);
                k += 1;
            }
        },
        0x0d => {
            const lanes = try r.readV128();
            try p.writeKeyword("i8x16.shuffle");
            for (l of lanes) {
                try p.writeSpace();
                try p.writeU32(@as(u32, l));
            }
        },
        0x0e => try p.writeKeyword("i8x16.swizzle"),
        0x0f => try p.writeKeyword("i8x16.splat"),
        0x10 => try p.writeKeyword("i16x8.splat"),
        0x11 => try p.writeKeyword("i32x4.splat"),
        0x12 => try p.writeKeyword("i64x2.splat"),
        0x13 => try p.writeKeyword("f32x4.splat"),
        0x14 => try p.writeKeyword("f64x2.splat"),
        0x15 => try printLaneOp("i8x16.extract_lane_s", r, p),
        0x16 => try printLaneOp("i8x16.extract_lane_u", r, p),
        0x17 => try printLaneOp("i8x16.replace_lane", r, p),
        0x18 => try printLaneOp("i16x8.extract_lane_s", r, p),
        0x19 => try printLaneOp("i16x8.extract_lane_u", r, p),
        0x1a => try printLaneOp("i16x8.replace_lane", r, p),
        0x1b => try printLaneOp("i32x4.extract_lane", r, p),
        0x1c => try printLaneOp("i32x4.replace_lane", r, p),
        0x1d => try printLaneOp("i64x2.extract_lane", r, p),
        0x1e => try printLaneOp("i64x2.replace_lane", r, p),
        0x1f => try printLaneOp("f32x4.extract_lane", r, p),
        0x20 => try printLaneOp("f32x4.replace_lane", r, p),
        0x21 => try printLaneOp("f64x2.extract_lane", r, p),
        0x22 => try printLaneOp("f64x2.replace_lane", r, p),
        0x54 => try printSimdMemLane("v128.load8_lane", 0, r, p),
        0x55 => try printSimdMemLane("v128.load16_lane", 1, r, p),
        0x56 => try printSimdMemLane("v128.load32_lane", 2, r, p),
        0x57 => try printSimdMemLane("v128.load64_lane", 3, r, p),
        0x58 => try printSimdMemLane("v128.store8_lane", 0, r, p),
        0x59 => try printSimdMemLane("v128.store16_lane", 1, r, p),
        0x5a => try printSimdMemLane("v128.store32_lane", 2, r, p),
        0x5b => try printSimdMemLane("v128.store64_lane", 3, r, p),
        0x5c => try printSimdMem("v128.load32_zero", 2, r, p),
        0x5d => try printSimdMem("v128.load64_zero", 3, r, p),
        else => {
            if (name := simdFullOpcodeName(sub)) {
                try p.writeKeyword(name);
            } else {
                try p.writeKeyword("simd.op");
                try p.writeSpace();
                try p.writeU32(sub);
            }
        },
    }
}

fn printSimdMem(name: []const u8, natural_align: u32, r: *BinaryReader, p: *PrintBuffer): !void {
    const ma = try MemArg.read(r);
    try p.writeKeyword(name);
    try ma.print(p, natural_align);
}

fn printSimdMemLane(name: []const u8, natural_align: u32, r: *BinaryReader, p: *PrintBuffer): !void {
    const ma = try MemArg.read(r);
    const lane = try r.readByte();
    try p.writeKeyword(name);
    try ma.print(p, natural_align);
    try p.writeSpace();
    try p.writeU32(@as(u32, lane));
}

fn printLaneOp(name: []const u8, r: *BinaryReader, p: *PrintBuffer): !void {
    const lane = try r.readByte();
    try p.writeKeyword(name);
    try p.writeSpace();
    try p.writeU32(@as(u32, lane));
}

fn simdUnaryBinaryName(sub: u32): ([]const u8)? {
    switch (sub) {
        0x23 => return "i8x16.eq",
        0x24 => return "i8x16.ne",
        0x25 => return "i8x16.lt_s",
        0x26 => return "i8x16.lt_u",
        0x27 => return "i8x16.gt_s",
        0x28 => return "i8x16.gt_u",
        0x29 => return "i8x16.le_s",
        0x2a => return "i8x16.le_u",
        0x2b => return "i8x16.ge_s",
        0x2c => return "i8x16.ge_u",
        0x2d => return "i16x8.eq",
        0x2e => return "i16x8.ne",
        0x37 => return "i32x4.eq",
        0x38 => return "i32x4.ne",
        0x41 => return "f32x4.eq",
        0x42 => return "f32x4.ne",
        0x47 => return "f64x2.eq",
        0x48 => return "f64x2.ne",
        0x4d => return "v128.not",
        0x4e => return "v128.and",
        0x4f => return "v128.andnot",
        0x50 => return "v128.or",
        0x51 => return "v128.xor",
        0x52 => return "v128.bitselect",
        0x53 => return "v128.any_true",
        0x60 => return "i8x16.abs",
        0x61 => return "i8x16.neg",
        0x62 => return "i8x16.popcnt",
        0x63 => return "i8x16.all_true",
        0x64 => return "i8x16.bitmask",
        0x6e => return "i8x16.add",
        0x71 => return "i8x16.sub",
        0x80 => return "i16x8.abs",
        0x81 => return "i16x8.neg",
        0x8e => return "i16x8.add",
        0x91 => return "i16x8.sub",
        0x95 => return "i16x8.mul",
        0xa0 => return "i32x4.abs",
        0xa1 => return "i32x4.neg",
        0xae => return "i32x4.add",
        0xb1 => return "i32x4.sub",
        0xb5 => return "i32x4.mul",
        0xce => return "i64x2.add",
        0xd1 => return "i64x2.sub",
        0xd5 => return "i64x2.mul",
        0xe0 => return "f32x4.abs",
        0xe1 => return "f32x4.neg",
        0xe3 => return "f32x4.sqrt",
        0xe4 => return "f32x4.add",
        0xe5 => return "f32x4.sub",
        0xe6 => return "f32x4.mul",
        0xe7 => return "f32x4.div",
        0xe8 => return "f32x4.min",
        0xe9 => return "f32x4.max",
        0xec => return "f64x2.abs",
        0xed => return "f64x2.neg",
        0xef => return "f64x2.sqrt",
        0xf0 => return "f64x2.add",
        0xf1 => return "f64x2.sub",
        0xf2 => return "f64x2.mul",
        0xf3 => return "f64x2.div",
        0xf4 => return "f64x2.min",
        0xf5 => return "f64x2.max",
        else => return null,
    }
}

/// 0xFE — WebAssembly Threads & Atomics instructions.
fn printAtomicOp(r: *BinaryReader, p: *PrintBuffer): !void {
    const sub = try r.readVarU32();
    if (sub == 0x03) {
        * = try r.readByte();
        try p.writeKeyword("atomic.fence");
        return;
    }
    const ma = try MemArg.read(r);
    const name: []const u8 = switch (sub) {
        0x00 => "memory.atomic.notify",
        0x01 => "memory.atomic.wait32",
        0x02 => "memory.atomic.wait64",
        0x10 => "i32.atomic.load",
        0x11 => "i64.atomic.load",
        0x12 => "i32.atomic.load8_u",
        0x13 => "i32.atomic.load16_u",
        0x14 => "i64.atomic.load8_u",
        0x15 => "i64.atomic.load16_u",
        0x16 => "i64.atomic.load32_u",
        0x17 => "i32.atomic.store",
        0x18 => "i64.atomic.store",
        0x19 => "i32.atomic.store8",
        0x1a => "i32.atomic.store16",
        0x1b => "i64.atomic.store8",
        0x1c => "i64.atomic.store16",
        0x1d => "i64.atomic.store32",
        0x1e => "i32.atomic.rmw.add",
        0x1f => "i64.atomic.rmw.add",
        0x25 => "i32.atomic.rmw.sub",
        0x26 => "i64.atomic.rmw.sub",
        0x2c => "i32.atomic.rmw.and",
        0x2d => "i64.atomic.rmw.and",
        0x33 => "i32.atomic.rmw.or",
        0x34 => "i64.atomic.rmw.or",
        0x3a => "i32.atomic.rmw.xor",
        0x3b => "i64.atomic.rmw.xor",
        0x41 => "i32.atomic.rmw.xchg",
        0x42 => "i64.atomic.rmw.xchg",
        0x48 => "i32.atomic.rmw.cmpxchg",
        0x49 => "i64.atomic.rmw.cmpxchg",
        else => return error.UnknownAtomicOpcode,
    };
    try p.writeKeyword(name);
    try ma.print(p, 2);
}
