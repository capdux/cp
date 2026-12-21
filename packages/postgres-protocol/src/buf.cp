// Core wire types (`Oid`, `Lsn`, `IsNull`), big-endian buffer writer (`ByteBuf`),
// big-endian slice reader (`ByteCursor`), and hex/bounds helpers for `postgres-protocol`.
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// A Postgres OID.
pub type Oid = u32;

/// A Postgres Log Sequence Number (LSN).
pub type Lsn = u64;

/// An enum indicating if a SQL parameter or element is `NULL` or not.
pub enum IsNull {
    /// The value is `NULL`.
    Yes,
    /// The value is not `NULL`.
    No,
}

/// Checked conversion from `usize` to `i16` mirroring `FromUsize for i16`.
pub fn fromUsizeI16(x: usize): !i16 {
    if (x > @as(usize, @intCast(std.math.maxInt(i16)))) {
        return error.ValueTooLarge;
    }
    return @intCast(x);
}

/// Checked conversion from `usize` to `u16` mirroring `FromUsize for u16`.
pub fn fromUsizeU16(x: usize): !u16 {
    if (x > @as(usize, std.math.maxInt(u16))) {
        return error.ValueTooLarge;
    }
    return @intCast(x);
}

/// Checked conversion from `usize` to `i32` mirroring `FromUsize for i32`.
pub fn fromUsizeI32(x: usize): !i32 {
    if (x > @as(usize, @intCast(std.math.maxInt(i32)))) {
        return error.ValueTooLarge;
    }
    return @intCast(x);
}

/// Encodes `src` as lowercase hexadecimal into `dst` (`dst.len >= src.len * 2`).
/// Mirrors `postgres_protocol::hex::LowerHexWrapper`.
pub fn writeLowerHex(dst: []u8, src: []const u8): []const u8 {
    const digits = "0123456789abcdef";
    for (i of 0..src.len) {
        const b = src[i];
        dst[i * 2] = digits[b >> 4];
        dst[i * 2 + 1] = digits[b & 0x0F];
    }
    return dst[0 .. src.len * 2];
}

/// Dynamic growable big-endian byte buffer for PostgreSQL wire serialization.
pub struct ByteBuf {
    pub alloc: std.mem.Allocator,
    pub data: std.ArrayList(u8),

    pub static fn new(alloc: std.mem.Allocator): ByteBuf {
        return ByteBuf {
            alloc: alloc,
            data: std.ArrayList(u8).empty,
        };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): !ByteBuf {
        let list = OwnedBytes.init(alloc);
        try list.reserve(cap);
        return ByteBuf {
            alloc: alloc,
            data: list,
        };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
    }

    pub fn clear(*_) {
        _.data.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.data.items.len;
    }

    pub fn isEmpty(): bool {
        return _.data.items.len == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.data.items;
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return _.data.toOwnedSlice(_.alloc);
    }

    pub fn putU8(*_, v: u8): !void {
        try _.data.append(_.alloc, v);
    }

    pub fn putI8(*_, v: i8): !void {
        try _.data.append(_.alloc, @bitCast(v));
    }

    pub fn putU16(*_, v: u16): !void {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, &tmp, v, .big);
        try _.data.appendSlice(_.alloc, &tmp);
    }

    pub fn putI16(*_, v: i16): !void {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(i16, &tmp, v, .big);
        try _.data.appendSlice(_.alloc, &tmp);
    }

    pub fn putU32(*_, v: u32): !void {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .big);
        try _.data.appendSlice(_.alloc, &tmp);
    }

    pub fn putI32(*_, v: i32): !void {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(i32, &tmp, v, .big);
        try _.data.appendSlice(_.alloc, &tmp);
    }

    pub fn putU64(*_, v: u64): !void {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .big);
        try _.data.appendSlice(_.alloc, &tmp);
    }

    pub fn putI64(*_, v: i64): !void {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(i64, &tmp, v, .big);
        try _.data.appendSlice(_.alloc, &tmp);
    }

    pub fn putF32(*_, v: f32): !void {
        try _.putU32(@bitCast(v));
    }

    pub fn putF64(*_, v: f64): !void {
        try _.putU64(@bitCast(v));
    }

    pub fn putSlice(*_, slice: []const u8): !void {
        try _.data.appendSlice(_.alloc, slice);
    }

    /// Writes a NUL-terminated C string, rejecting embedded NUL bytes.
    pub fn putCstr(*_, s: []const u8): !void {
        if (std.mem.indexOfScalar(u8, s, 0) != null) {
            return error.InteriorNul;
        }
        try _.data.appendSlice(_.alloc, s);
        try _.data.append(_.alloc, 0);
    }

    /// Patches a 4-byte big-endian `i32` at byte offset `offset`.
    pub fn writeI32At(*_, offset: usize, v: i32) {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(i32, &tmp, v, .big);
        _.data.items[offset] = tmp[0];
        _.data.items[offset + 1] = tmp[1];
        _.data.items[offset + 2] = tmp[2];
        _.data.items[offset + 3] = tmp[3];
    }

    /// Reserves a 4-byte length prefix at the current position and returns its offset.
    pub fn beginLengthPrefixed(*_): !usize {
        const base = _.len();
        try _.putI32(0);
        return base;
    }

    /// Finalizes a length-prefixed PostgreSQL message (length includes the 4-byte length field).
    pub fn finishMessageLength(*_, base: usize): !void {
        const total = try fromUsizeI32(_.len() - base);
        _.writeI32At(base, total);
    }

    /// Finalizes a nullable value payload (length excludes the 4-byte length field, or `-1` for NULL).
    pub fn finishNullable(*_, base: usize, is_null: IsNull): !void {
        const size: i32 = switch (is_null) {
            .No => try fromUsizeI32(_.len() - base - 4),
            .Yes => -1,
        };
        _.writeI32At(base, size);
    }
}

/// Big-endian slice cursor for zero-copy PostgreSQL wire deserialization.
pub struct ByteCursor {
    pub slice: []const u8,
    pub pos: usize,

    pub static fn new(slice: []const u8): ByteCursor {
        return ByteCursor { slice: slice, pos: 0 };
    }

    pub fn remaining(): usize {
        return _.slice.len - _.pos;
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.slice.len;
    }

    pub fn rest(): []const u8 {
        return _.slice[_.pos..];
    }

    pub fn readU8(*_): !u8 {
        if (_.remaining() < 1) return error.UnexpectedEof;
        const v = _.slice[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn readI8(*_): !i8 {
        return @bitCast(try _.readU8());
    }

    pub fn readU16(*_): !u16 {
        if (_.remaining() < 2) return error.UnexpectedEof;
        const v = std.mem.readInt(u16, _.slice[_.pos..][0..2], .big);
        _.pos += 2;
        return v;
    }

    pub fn readI16(*_): !i16 {
        if (_.remaining() < 2) return error.UnexpectedEof;
        const v = std.mem.readInt(i16, _.slice[_.pos..][0..2], .big);
        _.pos += 2;
        return v;
    }

    pub fn readU32(*_): !u32 {
        if (_.remaining() < 4) return error.UnexpectedEof;
        const v = std.mem.readInt(u32, _.slice[_.pos..][0..4], .big);
        _.pos += 4;
        return v;
    }

    pub fn readI32(*_): !i32 {
        if (_.remaining() < 4) return error.UnexpectedEof;
        const v = std.mem.readInt(i32, _.slice[_.pos..][0..4], .big);
        _.pos += 4;
        return v;
    }

    pub fn readU64(*_): !u64 {
        if (_.remaining() < 8) return error.UnexpectedEof;
        const v = std.mem.readInt(u64, _.slice[_.pos..][0..8], .big);
        _.pos += 8;
        return v;
    }

    pub fn readI64(*_): !i64 {
        if (_.remaining() < 8) return error.UnexpectedEof;
        const v = std.mem.readInt(i64, _.slice[_.pos..][0..8], .big);
        _.pos += 8;
        return v;
    }

    pub fn readF32(*_): !f32 {
        return @bitCast(try _.readU32());
    }

    pub fn readF64(*_): !f64 {
        return @bitCast(try _.readU64());
    }

    pub fn readBytes(*_, n: usize): ![]const u8 {
        if (_.remaining() < n) return error.UnexpectedEof;
        const out = _.slice[_.pos .. _.pos + n];
        _.pos += n;
        return out;
    }

    /// Reads a NUL-terminated UTF-8 C string from the cursor.
    pub fn readCstr(*_): ![]const u8 {
        const rem = _.rest();
        const nul_idx = std.mem.indexOfScalar(u8, rem, 0) orelse return error.InvalidCstr;
        const s = rem[0..nul_idx];
        _.pos += nul_idx + 1;
        return s;
    }
}
