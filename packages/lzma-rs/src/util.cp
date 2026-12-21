//! Core utilities: 2D probability matrix (`Vec2D`), streaming cursors, sinks,
//! byte counters, and CRC32 digesting adapters.

const std = @import("std");
import { Crc32Hasher } from "crc32fast";
import { Error } from "./error.cp";

/// A 2-dimensional matrix in row-major order backed by a contiguous heap slice.
/// Mirrors upstream `util::vec2d::Vec2D<u16>`.
pub struct Vec2D {
    allocator: std.mem.Allocator,
    data: []u16,
    rows: usize,
    cols: usize,

    /// Initialize a grid of size `(rows, cols)` filled with `init_val`.
    pub static fn init(allocator: std.mem.Allocator, init_val: u16, rows: usize, cols: usize) -> anyerror!Vec2D {
        const total = std.math.mul(usize, rows, cols) catch return error.LzmaError;
        const buf = unsafe { allocator.alloc(u16, total) } catch return error.OutOfMemory;
        @memset(buf, init_val);
        return Vec2D {
            allocator: allocator,
            data: buf,
            rows: rows,
            cols: cols,
        };
    }

    /// Fills the entire grid with `value`.
    pub fn fill(*_, value: u16) {
        @memset(_.data, value);
    }

    /// Returns a read-only slice for `row`.
    pub fn rowSlice(row: usize) -> []const u16 {
        const start = row * _.cols;
        return _.data[start .. start + _.cols];
    }

    /// Returns a mutable slice for `row`.
    pub fn rowSliceMut(*_, row: usize) -> []u16 {
        const start = row * _.cols;
        return _.data[start .. start + _.cols];
    }

    /// Frees the backing slice.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.data); }
        _.data = &.{};
        _.rows = 0;
        _.cols = 0;
    }
}

/// Buffered slice reader supporting byte-order reads, tags, zero-padding checks,
/// and bounded sub-slice views.
pub struct ByteCursor {
    pub data: []const u8,
    pub pos: usize,

    pub static fn init(data: []const u8) -> ByteCursor {
        return ByteCursor {
            data: data,
            pos: 0,
        };
    }

    /// Returns remaining unread bytes without advancing the cursor.
    pub fn fillBuf() -> []const u8 {
        return _.data[_.pos..];
    }

    /// Advances the cursor by `amt` bytes.
    pub fn consume(*_, amt: usize) {
        const avail = _.data.len - _.pos;
        const step = if (amt > avail) avail else amt;
        _.pos += step;
    }

    /// Returns `true` if no unread bytes remain.
    pub fn isEof() -> bool {
        return _.pos >= _.data.len;
    }

    /// Number of unread bytes remaining.
    pub fn remaining() -> usize {
        return _.data.len - _.pos;
    }

    /// Reads up to `dst.len` bytes into `dst`, returning the count read.
    pub fn read(*_, dst: []u8) -> usize {
        const avail = _.data.len - _.pos;
        const n = if (dst.len < avail) dst.len else avail;
        if (n > 0) {
            @memcpy(dst[0..n], _.data[_.pos .. _.pos + n]);
            _.pos += n;
        }
        return n;
    }

    /// Reads exactly `dst.len` bytes, returning `error.IoError` on short input.
    pub fn readExact(*_, dst: []u8) -> anyerror!void {
        if (_.data.len - _.pos < dst.len) {
            return error.IoError;
        }
        @memcpy(dst, _.data[_.pos .. _.pos + dst.len]);
        _.pos += dst.len;
    }

    /// Reads a slice of exactly `len` bytes without copying.
    pub fn readSlice(*_, len: usize) -> anyerror![]const u8 {
        if (_.data.len - _.pos < len) {
            return error.IoError;
        }
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }

    /// Reads a single `u8`.
    pub fn readU8(*_) -> anyerror!u8 {
        if (_.pos >= _.data.len) {
            return error.IoError;
        }
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    /// Reads a big-endian `u16`.
    pub fn readU16Be(*_) -> anyerror!u16 {
        const s = try _.readSlice(2);
        return (@as(u16, s[0]) << 8) | @as(u16, s[1]);
    }

    /// Reads a big-endian `u32`.
    pub fn readU32Be(*_) -> anyerror!u32 {
        const s = try _.readSlice(4);
        return (@as(u32, s[0]) << 24) |
            (@as(u32, s[1]) << 16) |
            (@as(u32, s[2]) << 8) |
            @as(u32, s[3]);
    }

    /// Reads a little-endian `u32`.
    pub fn readU32Le(*_) -> anyerror!u32 {
        const s = try _.readSlice(4);
        return @as(u32, s[0]) |
            (@as(u32, s[1]) << 8) |
            (@as(u32, s[2]) << 16) |
            (@as(u32, s[3]) << 24);
    }

    /// Reads a little-endian `u64`.
    pub fn readU64Le(*_) -> anyerror!u64 {
        const lo = @as(u64, try _.readU32Le());
        const hi = @as(u64, try _.readU32Le());
        return lo | (hi << 32);
    }

    /// Reads `tag.len` bytes and returns `true` iff they equal `tag`.
    pub fn readTag(*_, tag: []const u8) -> anyerror!bool {
        const s = try _.readSlice(tag.len);
        return std.mem.eql(u8, s, tag);
    }

    /// Consumes all remaining bytes in this cursor and returns `true` iff every byte is `0`.
    pub fn flushZeroPadding(*_) -> bool {
        while (_.pos < _.data.len) {
            if (_.data[_.pos] != 0) {
                return false;
            }
            _.pos += 1;
        }
        return true;
    }

    /// Creates a bounded sub-cursor covering the next `limit` bytes (clamped to available)
    /// and advances this cursor past them.
    pub fn takeSlice(*_, limit: usize) -> ByteCursor {
        const avail = _.data.len - _.pos;
        const n = if (limit < avail) limit else avail;
        const sub = _.data[_.pos .. _.pos + n];
        _.pos += n;
        return ByteCursor.init(sub);
    }
}

/// Growable output byte sink backed by `std.ArrayListUnmanaged(u8)`.
pub struct ByteSink {
    pub allocator: std.mem.Allocator,
    pub list: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator) -> ByteSink {
        return ByteSink {
            allocator: allocator,
            list: std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub fn writeU8(*_, b: u8) -> anyerror!void {
        _.list.append(_.allocator, b) catch return error.OutOfMemory;
    }

    pub fn writeU16Be(*_, v: u16) -> anyerror!void {
        const bytes: [2]u8 = [
            @as(u8, @truncate(v >> 8)),
            @as(u8, @truncate(v)),
        ];
        _.list.appendSlice(_.allocator, &bytes) catch return error.OutOfMemory;
    }

    pub fn writeU32Le(*_, v: u32) -> anyerror!void {
        const bytes: [4]u8 = [
            @as(u8, @truncate(v)),
            @as(u8, @truncate(v >> 8)),
            @as(u8, @truncate(v >> 16)),
            @as(u8, @truncate(v >> 24)),
        ];
        _.list.appendSlice(_.allocator, &bytes) catch return error.OutOfMemory;
    }

    pub fn writeU64Le(*_, v: u64) -> anyerror!void {
        try _.writeU32Le(@as(u32, @truncate(v)));
        try _.writeU32Le(@as(u32, @truncate(v >> 32)));
    }

    pub fn writeAll(*_, data: []const u8) -> anyerror!void {
        _.list.appendSlice(_.allocator, data) catch return error.OutOfMemory;
    }

    pub fn writeZeros(*_, count: usize) -> anyerror!void {
        let i: usize = 0;
        while (i < count) {
            try _.writeU8(0);
            i += 1;
        }
    }

    pub fn items() -> []const u8 {
        return _.list.items;
    }

    pub fn len() -> usize {
        return _.list.items.len;
    }

    pub fn toOwnedSlice(*_) -> anyerror![]u8 {
        return _.list.toOwnedSlice(_.allocator) catch return error.OutOfMemory;
    }

    pub fn deinit(*_) {
        _.list.deinit(_.allocator);
    }
}

/// Computes a CRC32 over bytes read from `cursor` between `start_pos` and `cursor.pos`.
pub fn crc32Range(cursor: *const ByteCursor, start_pos: usize) -> u32 {
    let hasher = Crc32Hasher.new();
    hasher.update(cursor.data[start_pos..cursor.pos]);
    return hasher.finalize();
}

/// Computes a CRC32 over bytes written to `sink` between `start_len` and `sink.len()`.
pub fn crc32SinkRange(sink: *const ByteSink, start_len: usize) -> u32 {
    let hasher = Crc32Hasher.new();
    hasher.update(sink.list.items[start_len..]);
    return hasher.finalize();
}
