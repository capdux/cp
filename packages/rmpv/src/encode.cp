// MessagePack dynamic encoder for `Value` and `ValueRef` (`rmpv::encode`).
// Writes compact canonical MessagePack wire encodings using `cap:bin` big-endian writers.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { writeU16BE, writeU32BE, writeU64BE } from "cap:bin";
import {
    Marker,
    writeI8,
    writeI16BE,
    writeI32BE,
    writeI64BE,
    writeF32BE,
    writeF64BE,
} from "./marker.cp";
import { Integer } from "./integer.cp";
import { ValueRef } from "./value_ref.cp";
import { Value } from "./value.cp";

/// Errors returned while encoding a `Value` or `ValueRef` into MessagePack bytes.
pub const EncodeError = error{
    /// Fixed output slice did not have enough space.
    BufferTooSmall,
    /// Payload length exceeded MessagePack 32-bit maximum (`u32::MAX`).
    LengthOverflow,
    /// Allocator ran out of memory.
    OutOfMemory,
};

/// Growable heap-backed MessagePack byte writer.
pub struct ByteWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    pub static fn init(alloc: std.mem.Allocator): ByteWriter {
        return ByteWriter{
            .alloc = alloc,
            .buf = std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub static fn initCapacity(alloc: std.mem.Allocator, cap: usize): EncodeError!ByteWriter {
        let list = OwnedBytes.init(alloc);
        list.reserve(cap) catch return EncodeError.OutOfMemory;
        return ByteWriter{ .alloc = alloc, .buf = list };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn toOwnedSlice(*_): EncodeError![]u8 {
        return _.buf.toOwnedSlice(_.alloc) catch return EncodeError.OutOfMemory;
    }

    pub fn writeByte(*_, b: u8): EncodeError!void {
        _.buf.append(_.alloc, b) catch return EncodeError.OutOfMemory;
    }

    pub fn writeAll(*_, bytes: []const u8): EncodeError!void {
        _.buf.appendSlice(_.alloc, bytes) catch return EncodeError.OutOfMemory;
    }

    pub fn writeU16(*_, v: u16): EncodeError!void {
        let tmp: [2]u8 = undefined;
        * = writeU16BE(&tmp, 0, v);
        try _.writeAll(&tmp);
    }

    pub fn writeU32(*_, v: u32): EncodeError!void {
        let tmp: [4]u8 = undefined;
        * = writeU32BE(&tmp, 0, v);
        try _.writeAll(&tmp);
    }

    pub fn writeU64(*_, v: u64): EncodeError!void {
        let tmp: [8]u8 = undefined;
        * = writeU64BE(&tmp, 0, v);
        try _.writeAll(&tmp);
    }

    pub fn writeI8Val(*_, v: i8): EncodeError!void {
        let tmp: [1]u8 = undefined;
        * = writeI8(&tmp, 0, v);
        try _.writeAll(&tmp);
    }

    pub fn writeI16(*_, v: i16): EncodeError!void {
        let tmp: [2]u8 = undefined;
        * = writeI16BE(&tmp, 0, v);
        try _.writeAll(&tmp);
    }

    pub fn writeI32(*_, v: i32): EncodeError!void {
        let tmp: [4]u8 = undefined;
        * = writeI32BE(&tmp, 0, v);
        try _.writeAll(&tmp);
    }

    pub fn writeI64(*_, v: i64): EncodeError!void {
        let tmp: [8]u8 = undefined;
        * = writeI64BE(&tmp, 0, v);
        try _.writeAll(&tmp);
    }

    pub fn writeF32(*_, v: f32): EncodeError!void {
        let tmp: [4]u8 = undefined;
        * = writeF32BE(&tmp, 0, v);
        try _.writeAll(&tmp);
    }

    pub fn writeF64(*_, v: f64): EncodeError!void {
        let tmp: [8]u8 = undefined;
        * = writeF64BE(&tmp, 0, v);
        try _.writeAll(&tmp);
    }
}

/// Zero-allocation fixed-buffer MessagePack byte writer.
pub struct SliceWriter {
    dst: []u8,
    pos: usize,

    pub static fn init(dst: []u8): SliceWriter {
        return SliceWriter{ .dst = dst, .pos = 0 };
    }

    pub fn written(): []const u8 {
        return _.dst[0.._.pos];
    }

    pub fn remaining(): usize {
        return _.dst.len - _.pos;
    }

    pub fn writeByte(*_, b: u8): EncodeError!void {
        if (_.pos >= _.dst.len) {
            return EncodeError.BufferTooSmall;
        }
        _.dst[_.pos] = b;
        _.pos += 1;
    }

    pub fn writeAll(*_, bytes: []const u8): EncodeError!void {
        if (bytes.len > _.remaining()) {
            return EncodeError.BufferTooSmall;
        }
        @memcpy(_.dst[_.pos .. _.pos + bytes.len], bytes);
        _.pos += bytes.len;
    }
}

/// Write a canonical MessagePack integer into `wr`.
pub fn writeInteger(wr: *ByteWriter, v: Integer): EncodeError!void {
    switch (v.n) {
        .PosInt => |n| {
            if (n <= 0x7F) {
                try wr.writeByte(@intCast(n));
            } else if (n <= 0xFF) {
                try wr.writeByte(Marker{ .U8 = {} }.toU8());
                try wr.writeByte(@intCast(n));
            } else if (n <= 0xFFFF) {
                try wr.writeByte(Marker{ .U16 = {} }.toU8());
                try wr.writeU16(@intCast(n));
            } else if (n <= 0xFFFFFFFF) {
                try wr.writeByte(Marker{ .U32 = {} }.toU8());
                try wr.writeU32(@intCast(n));
            } else {
                try wr.writeByte(Marker{ .U64 = {} }.toU8());
                try wr.writeU64(n);
            }
        },
        .NegInt => |n| {
            if (n >= -32) {
                const b: i8 = @intCast(n);
                try wr.writeI8Val(b);
            } else if (n >= -128) {
                try wr.writeByte(Marker{ .I8 = {} }.toU8());
                try wr.writeI8Val(@intCast(n));
            } else if (n >= -32768) {
                try wr.writeByte(Marker{ .I16 = {} }.toU8());
                try wr.writeI16(@intCast(n));
            } else if (n >= -2147483648) {
                try wr.writeByte(Marker{ .I32 = {} }.toU8());
                try wr.writeI32(@intCast(n));
            } else {
                try wr.writeByte(Marker{ .I64 = {} }.toU8());
                try wr.writeI64(n);
            }
        },
    }
}

/// Write a MessagePack string header + payload bytes.
pub fn writeStrBytes(wr: *ByteWriter, bytes: []const u8): EncodeError!void {
    const n = bytes.len;
    if (n <= 31) {
        try wr.writeByte(Marker{ .FixStr = @intCast(n) }.toU8());
    } else if (n <= 0xFF) {
        try wr.writeByte(Marker{ .Str8 = {} }.toU8());
        try wr.writeByte(@intCast(n));
    } else if (n <= 0xFFFF) {
        try wr.writeByte(Marker{ .Str16 = {} }.toU8());
        try wr.writeU16(@intCast(n));
    } else if (n <= 0xFFFFFFFF) {
        try wr.writeByte(Marker{ .Str32 = {} }.toU8());
        try wr.writeU32(@intCast(n));
    } else {
        return EncodeError.LengthOverflow;
    }
    try wr.writeAll(bytes);
}

/// Write a MessagePack binary header + payload bytes.
pub fn writeBinBytes(wr: *ByteWriter, bytes: []const u8): EncodeError!void {
    const n = bytes.len;
    if (n <= 0xFF) {
        try wr.writeByte(Marker{ .Bin8 = {} }.toU8());
        try wr.writeByte(@intCast(n));
    } else if (n <= 0xFFFF) {
        try wr.writeByte(Marker{ .Bin16 = {} }.toU8());
        try wr.writeU16(@intCast(n));
    } else if (n <= 0xFFFFFFFF) {
        try wr.writeByte(Marker{ .Bin32 = {} }.toU8());
        try wr.writeU32(@intCast(n));
    } else {
        return EncodeError.LengthOverflow;
    }
    try wr.writeAll(bytes);
}

/// Write a MessagePack array length prefix.
pub fn writeArrayLen(wr: *ByteWriter, count: usize): EncodeError!void {
    if (count <= 15) {
        try wr.writeByte(Marker{ .FixArray = @intCast(count) }.toU8());
    } else if (count <= 0xFFFF) {
        try wr.writeByte(Marker{ .Array16 = {} }.toU8());
        try wr.writeU16(@intCast(count));
    } else if (count <= 0xFFFFFFFF) {
        try wr.writeByte(Marker{ .Array32 = {} }.toU8());
        try wr.writeU32(@intCast(count));
    } else {
        return EncodeError.LengthOverflow;
    }
}

/// Write a MessagePack map pair-count prefix.
pub fn writeMapLen(wr: *ByteWriter, count: usize): EncodeError!void {
    if (count <= 15) {
        try wr.writeByte(Marker{ .FixMap = @intCast(count) }.toU8());
    } else if (count <= 0xFFFF) {
        try wr.writeByte(Marker{ .Map16 = {} }.toU8());
        try wr.writeU16(@intCast(count));
    } else if (count <= 0xFFFFFFFF) {
        try wr.writeByte(Marker{ .Map32 = {} }.toU8());
        try wr.writeU32(@intCast(count));
    } else {
        return EncodeError.LengthOverflow;
    }
}

/// Write a MessagePack extension header + type id + payload bytes.
pub fn writeExtBytes(wr: *ByteWriter, type_id: i8, data: []const u8): EncodeError!void {
    const n = data.len;
    if (n == 1) {
        try wr.writeByte(Marker{ .FixExt1 = {} }.toU8());
    } else if (n == 2) {
        try wr.writeByte(Marker{ .FixExt2 = {} }.toU8());
    } else if (n == 4) {
        try wr.writeByte(Marker{ .FixExt4 = {} }.toU8());
    } else if (n == 8) {
        try wr.writeByte(Marker{ .FixExt8 = {} }.toU8());
    } else if (n == 16) {
        try wr.writeByte(Marker{ .FixExt16 = {} }.toU8());
    } else if (n <= 0xFF) {
        try wr.writeByte(Marker{ .Ext8 = {} }.toU8());
        try wr.writeByte(@intCast(n));
    } else if (n <= 0xFFFF) {
        try wr.writeByte(Marker{ .Ext16 = {} }.toU8());
        try wr.writeU16(@intCast(n));
    } else if (n <= 0xFFFFFFFF) {
        try wr.writeByte(Marker{ .Ext32 = {} }.toU8());
        try wr.writeU32(@intCast(n));
    } else {
        return EncodeError.LengthOverflow;
    }
    try wr.writeI8Val(type_id);
    try wr.writeAll(data);
}

/// Encode an owned `Value` into `wr` (`rmpv::encode::write_value`).
pub fn writeValue(wr: *ByteWriter, val: Value): EncodeError!void {
    switch (val) {
        .Nil => try wr.writeByte(Marker{ .Null = {} }.toU8()),
        .Boolean => |b| try wr.writeByte(if (b) Marker{ .True = {} }.toU8() else Marker{ .False = {} }.toU8()),
        .Integer => |v| try writeInteger(wr, v),
        .F32 => |v| {
            try wr.writeByte(Marker{ .F32 = {} }.toU8());
            try wr.writeF32(v);
        },
        .F64 => |v| {
            try wr.writeByte(Marker{ .F64 = {} }.toU8());
            try wr.writeF64(v);
        },
        .String => |s| try writeStrBytes(wr, s.asBytes()),
        .Binary => |b| try writeBinBytes(wr, b),
        .Array => |items| {
            try writeArrayLen(wr, items.len);
            for (i of 0..items.len) {
                try writeValue(wr, items[i]);
            }
        },
        .Map => |entries| {
            try writeMapLen(wr, entries.len);
            for (i of 0..entries.len) {
                try writeValue(wr, entries[i].key);
                try writeValue(wr, entries[i].val);
            }
        },
        .Ext => |e| try writeExtBytes(wr, e.type_id, e.data),
    }
}

/// Encode a zero-copy `ValueRef` into `wr` (`rmpv::encode::write_value_ref`).
pub fn writeValueRef(wr: *ByteWriter, val: ValueRef): EncodeError!void {
    switch (val) {
        .Nil => try wr.writeByte(Marker{ .Null = {} }.toU8()),
        .Boolean => |b| try wr.writeByte(if (b) Marker{ .True = {} }.toU8() else Marker{ .False = {} }.toU8()),
        .Integer => |v| try writeInteger(wr, v),
        .F32 => |v| {
            try wr.writeByte(Marker{ .F32 = {} }.toU8());
            try wr.writeF32(v);
        },
        .F64 => |v| {
            try wr.writeByte(Marker{ .F64 = {} }.toU8());
            try wr.writeF64(v);
        },
        .String => |s| try writeStrBytes(wr, s.asBytes()),
        .Binary => |b| try writeBinBytes(wr, b),
        .Array => |items| {
            try writeArrayLen(wr, items.len);
            for (i of 0..items.len) {
                try writeValueRef(wr, items[i]);
            }
        },
        .Map => |entries| {
            try writeMapLen(wr, entries.len);
            for (i of 0..entries.len) {
                try writeValueRef(wr, entries[i].key);
                try writeValueRef(wr, entries[i].val);
            }
        },
        .Ext => |e| try writeExtBytes(wr, e.type_id, e.data),
    }
}

/// Compute exact MessagePack wire byte size for an owned `Value` without allocating.
pub fn encodedSizeValue(val: Value): usize {
    switch (val) {
        .Nil, .Boolean => return 1,
        .Integer => |v| return v.encodedSize(),
        .F32 => return 5,
        .F64 => return 9,
        .String => |s| return encodedStrSize(s.len()),
        .Binary => |b| return encodedBinSize(b.len),
        .Array => |items| {
            let total: usize = encodedContainerHeaderSize(items.len);
            for (i of 0..items.len) {
                total += encodedSizeValue(items[i]);
            }
            return total;
        },
        .Map => |entries| {
            let total: usize = encodedContainerHeaderSize(entries.len);
            for (i of 0..entries.len) {
                total += encodedSizeValue(entries[i].key);
                total += encodedSizeValue(entries[i].val);
            }
            return total;
        },
        .Ext => |e| return encodedExtSize(e.data.len),
    }
}

/// Compute exact MessagePack wire byte size for a `ValueRef` without allocating.
pub fn encodedSizeValueRef(val: ValueRef): usize {
    switch (val) {
        .Nil, .Boolean => return 1,
        .Integer => |v| return v.encodedSize(),
        .F32 => return 5,
        .F64 => return 9,
        .String => |s| return encodedStrSize(s.len()),
        .Binary => |b| return encodedBinSize(b.len),
        .Array => |items| {
            let total: usize = encodedContainerHeaderSize(items.len);
            for (i of 0..items.len) {
                total += encodedSizeValueRef(items[i]);
            }
            return total;
        },
        .Map => |entries| {
            let total: usize = encodedContainerHeaderSize(entries.len);
            for (i of 0..entries.len) {
                total += encodedSizeValueRef(entries[i].key);
                total += encodedSizeValueRef(entries[i].val);
            }
            return total;
        },
        .Ext => |e| return encodedExtSize(e.data.len),
    }
}

fn encodedStrSize(n: usize): usize {
    if (n <= 31) { return 1 + n; }
    if (n <= 0xFF) { return 2 + n; }
    if (n <= 0xFFFF) { return 3 + n; }
    return 5 + n;
}

fn encodedBinSize(n: usize): usize {
    if (n <= 0xFF) { return 2 + n; }
    if (n <= 0xFFFF) { return 3 + n; }
    return 5 + n;
}

fn encodedContainerHeaderSize(n: usize): usize {
    if (n <= 15) { return 1; }
    if (n <= 0xFFFF) { return 3; }
    return 5;
}

fn encodedExtSize(n: usize): usize {
    if (n == 1 || n == 2 || n == 4 || n == 8 || n == 16) {
        return 2 + n;
    }
    if (n <= 0xFF) { return 3 + n; }
    if (n <= 0xFFFF) { return 4 + n; }
    return 6 + n;
}

/// Encode `val` into a newly allocated byte slice (caller frees with `alloc.free`).
pub fn encodeValueToVec(alloc: std.mem.Allocator, val: Value): EncodeError![]u8 {
    const cap = encodedSizeValue(val);
    let wr = try ByteWriter.initCapacity(alloc, cap);
    errdefer wr.deinit();
    try writeValue(&wr, val);
    return wr.toOwnedSlice();
}

/// Encode `val` (`ValueRef`) into a newly allocated byte slice (caller frees with `alloc.free`).
pub fn encodeValueRefToVec(alloc: std.mem.Allocator, val: ValueRef): EncodeError![]u8 {
    const cap = encodedSizeValueRef(val);
    let wr = try ByteWriter.initCapacity(alloc, cap);
    errdefer wr.deinit();
    try writeValueRef(&wr, val);
    return wr.toOwnedSlice();
}

/// Encode `val` into a caller-provided fixed buffer `dst`, returning the written subslice.
pub fn encodeValueToSlice(alloc: std.mem.Allocator, val: Value, dst: []u8): EncodeError![]const u8 {
    const need = encodedSizeValue(val);
    if (need > dst.len) {
        return EncodeError.BufferTooSmall;
    }
    const bytes = try encodeValueToVec(alloc, val);
    defer { unsafe { alloc.free(bytes); } }
    @memcpy(dst[0..bytes.len], bytes);
    return dst[0..bytes.len];
}

/// Encode `val` (`ValueRef`) into a caller-provided fixed buffer `dst`, returning the written subslice.
pub fn encodeValueRefToSlice(alloc: std.mem.Allocator, val: ValueRef, dst: []u8): EncodeError![]const u8 {
    const need = encodedSizeValueRef(val);
    if (need > dst.len) {
        return EncodeError.BufferTooSmall;
    }
    const bytes = try encodeValueRefToVec(alloc, val);
    defer { unsafe { alloc.free(bytes); } }
    @memcpy(dst[0..bytes.len], bytes);
    return dst[0..bytes.len];
}
