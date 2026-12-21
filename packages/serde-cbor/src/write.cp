// Port of `serde_cbor/src/write.rs` — Output sinks (`VecWrite`, `SliceWrite`,
// `CountingWrite`, `IoWrite`) used by `Serializer`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { CborError } from "./error.cp";

/// Growable heap-backed CBOR output writer (mirrors `Vec<u8>` writer).
export struct VecWrite {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    pub static fn init(alloc: std.mem.Allocator) -> VecWrite {
        return VecWrite {
            alloc: alloc,
            buf: std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub static fn initCapacity(alloc: std.mem.Allocator, cap: usize) -> !VecWrite {
        let list = OwnedBytes.init(alloc);
        try list.reserve(cap);
        return VecWrite { alloc: alloc, buf: list };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn writeAll(*_, data: []const u8) -> !void {
        _.buf.appendSlice(_.alloc, data) catch return CborError.OutOfMemory;
    }

    pub fn writeByte(*_, b: u8) -> !void {
        _.buf.append(_.alloc, b) catch return CborError.OutOfMemory;
    }

    pub fn writeU16Be(*_, v: u16) -> !void {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, &tmp, v, .big);
        try _.writeAll(&tmp);
    }

    pub fn writeU32Be(*_, v: u32) -> !void {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .big);
        try _.writeAll(&tmp);
    }

    pub fn writeU64Be(*_, v: u64) -> !void {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .big);
        try _.writeAll(&tmp);
    }

    pub fn asSlice() -> []const u8 {
        return _.buf.items;
    }

    pub fn len() -> usize {
        return _.buf.items.len;
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    /// Transfers ownership of the accumulated bytes as a tight `[]u8` slice.
    pub fn toOwnedSlice(*_) -> ![]u8 {
        return _.buf.toOwnedSlice(_.alloc) catch return CborError.OutOfMemory;
    }
}

/// Fixed-capacity caller-provided buffer writer (mirrors `serde_cbor::ser::SliceWrite`).
/// Performs zero heap allocations and returns `CborError.ScratchTooSmall` if full.
export struct SliceWrite {
    slice: []u8,
    index: usize,

    pub static fn init(buf: []u8) -> SliceWrite {
        return SliceWrite { slice: buf, index: 0 };
    }

    pub fn writeAll(*_, data: []const u8) -> !void {
        if (_.slice.len - _.index < data.len) {
            return CborError.ScratchTooSmall;
        }
        @memcpy(_.slice[_.index .. _.index + data.len], data);
        _.index += data.len;
    }

    pub fn writeByte(*_, b: u8) -> !void {
        if (_.index >= _.slice.len) {
            return CborError.ScratchTooSmall;
        }
        _.slice[_.index] = b;
        _.index += 1;
    }

    pub fn writeU16Be(*_, v: u16) -> !void {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, &tmp, v, .big);
        try _.writeAll(&tmp);
    }

    pub fn writeU32Be(*_, v: u32) -> !void {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .big);
        try _.writeAll(&tmp);
    }

    pub fn writeU64Be(*_, v: u64) -> !void {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .big);
        try _.writeAll(&tmp);
    }

    /// Returns the written prefix of the underlying buffer (`SliceWrite::into_inner`).
    pub fn written() -> []u8 {
        return _.slice[0.._.index];
    }

    pub fn asSlice() -> []const u8 {
        return _.slice[0.._.index];
    }

    pub fn remaining() -> usize {
        return _.slice.len - _.index;
    }

    pub fn len() -> usize {
        return _.index;
    }

    pub fn reset(*_) {
        _.index = 0;
    }
}

/// Zero-allocation byte-counting sink for computing exact CBOR encoded length.
export struct CountingWrite {
    count: usize,

    pub static fn init() -> CountingWrite {
        return CountingWrite { count: 0 };
    }

    pub fn writeAll(*_, data: []const u8) -> !void {
        _.count += data.len;
    }

    pub fn writeByte(*_, b: u8) -> !void {
        * = b;
        _.count += 1;
    }

    pub fn writeU16Be(*_, v: u16) -> !void {
        * = v;
        _.count += 2;
    }

    pub fn writeU32Be(*_, v: u32) -> !void {
        * = v;
        _.count += 4;
    }

    pub fn writeU64Be(*_, v: u64) -> !void {
        * = v;
        _.count += 8;
    }

    pub fn len() -> usize {
        return _.count;
    }

    pub fn reset(*_) {
        _.count = 0;
    }
}

/// Adapter wrapping any writer type exposing `writeAll([]const u8) -> !void`
/// (mirrors `serde_cbor::ser::IoWrite<W>`).
export fn IoWrite(comptime W: type) -> type {
    return struct {
        inner: W,
        written_bytes: usize,

        pub static fn init(writer: W) -> @This() {
            return @This() { inner: writer, written_bytes: 0 };
        }

        pub fn writeAll(*_, data: []const u8) -> !void {
            _.inner.writeAll(data) catch return CborError.Io;
            _.written_bytes += data.len;
        }

        pub fn writeByte(*_, b: u8) -> !void {
            const arr: [1]u8 = [b];
            try _.writeAll(&arr);
        }

        pub fn writeU16Be(*_, v: u16) -> !void {
            let tmp: [2]u8 = undefined;
            std.mem.writeInt(u16, &tmp, v, .big);
            try _.writeAll(&tmp);
        }

        pub fn writeU32Be(*_, v: u32) -> !void {
            let tmp: [4]u8 = undefined;
            std.mem.writeInt(u32, &tmp, v, .big);
            try _.writeAll(&tmp);
        }

        pub fn writeU64Be(*_, v: u64) -> !void {
            let tmp: [8]u8 = undefined;
            std.mem.writeInt(u64, &tmp, v, .big);
            try _.writeAll(&tmp);
        }

        pub fn intoInner() -> W {
            return _.inner;
        }

        pub fn bytesWritten() -> usize {
            return _.written_bytes;
        }
    };
}
