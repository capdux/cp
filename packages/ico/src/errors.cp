// packages/ico/src/errors.cp — Error definitions and little-endian byte I/O helpers
const std = @import("std");

pub const IcoError = error{
    InvalidData,
    InvalidInput,
    UnexpectedEof,
    UnsupportedFormat,
    ImageTooLarge,
    TooManyEntries,
    ResourceTypeMismatch,
    OutOfMemory,
};

/// Cursor-based little-endian reader over a byte slice.
pub struct ByteReader {
    data: []const u8,
    pos: usize,

    pub static fn init(data: []const u8): ByteReader {
        return ByteReader { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn readU8(*_): IcoError!u8 {
        if (_.pos >= _.data.len) return IcoError.UnexpectedEof;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn readU16Le(*_): IcoError!u16 {
        if (_.pos + 2 > _.data.len) return IcoError.UnexpectedEof;
        const v = std.mem.readInt(u16, _.data[_.pos .. _.pos + 2][0..2], .little);
        _.pos += 2;
        return v;
    }

    pub fn readU32Le(*_): IcoError!u32 {
        if (_.pos + 4 > _.data.len) return IcoError.UnexpectedEof;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    pub fn readI32Le(*_): IcoError!i32 {
        if (_.pos + 4 > _.data.len) return IcoError.UnexpectedEof;
        const v = std.mem.readInt(i32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    pub fn skip(*_, n: usize): IcoError!void {
        if (_.pos + n > _.data.len) return IcoError.UnexpectedEof;
        _.pos += n;
    }
}

/// Growable little-endian byte writer backed by an `ArrayListUnmanaged(u8)`.
pub struct ByteWriter {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator): ByteWriter {
        return ByteWriter { allocator: allocator, buf: .empty };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn ensureCapacity(*_, cap: usize): IcoError!void {
        _.buf.ensureTotalCapacity(_.allocator, cap) catch return IcoError.OutOfMemory;
    }

    pub fn writeU8(*_, v: u8): IcoError!void {
        _.buf.append(_.allocator, v) catch return IcoError.OutOfMemory;
    }

    pub fn writeU16Le(*_, v: u16): IcoError!void {
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, v, .little);
        _.buf.appendSlice(_.allocator, &bytes) catch return IcoError.OutOfMemory;
    }

    pub fn writeU32Le(*_, v: u32): IcoError!void {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, v, .little);
        _.buf.appendSlice(_.allocator, &bytes) catch return IcoError.OutOfMemory;
    }

    pub fn writeI32Le(*_, v: i32): IcoError!void {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(i32, &bytes, v, .little);
        _.buf.appendSlice(_.allocator, &bytes) catch return IcoError.OutOfMemory;
    }

    pub fn writeAll(*_, data: []const u8): IcoError!void {
        _.buf.appendSlice(_.allocator, data) catch return IcoError.OutOfMemory;
    }

    pub fn writeZeros(*_, count: usize): IcoError!void {
        _.buf.appendNTimes(_.allocator, 0, count) catch return IcoError.OutOfMemory;
    }

    pub fn toOwnedSlice(*_): IcoError![]u8 {
        return _.buf.toOwnedSlice(_.allocator) catch return IcoError.OutOfMemory;
    }
}
