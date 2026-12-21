// Complete integer and IEEE-754 floating-point LE/BE binary codecs and numeric utilities.
// Mirrors upstream `src/utils/number_utils.ts` and `src/utils/string_utils.ts`.
const std = @import("std");
import { BSONError } from "./error.cp";
import { BSON_INT32_MIN, BSON_INT32_MAX, JS_INT_MIN, JS_INT_MAX } from "./constants.cp";

pub fn getInt8(buf: []const u8, offset: usize): !i8 {
    if (offset + 1 > buf.len) return BSONError.OffsetOutOfBounds;
    return @bitCast(buf[offset]);
}

pub fn setInt8(buf: []u8, offset: usize, val: i8): !void {
    if (offset + 1 > buf.len) return BSONError.OffsetOutOfBounds;
    buf[offset] = @bitCast(val);
}

pub fn getUint8(buf: []const u8, offset: usize): !u8 {
    if (offset + 1 > buf.len) return BSONError.OffsetOutOfBounds;
    return buf[offset];
}

pub fn setUint8(buf: []u8, offset: usize, val: u8): !void {
    if (offset + 1 > buf.len) return BSONError.OffsetOutOfBounds;
    buf[offset] = val;
}

pub fn getInt16LE(buf: []const u8, offset: usize): !i16 {
    if (offset + 2 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(i16, buf[offset..(offset + 2)][0..2], .little);
}

pub fn setInt16LE(buf: []u8, offset: usize, val: i16): !void {
    if (offset + 2 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(i16, buf[offset..(offset + 2)][0..2], val, .little);
}

pub fn getInt16BE(buf: []const u8, offset: usize): !i16 {
    if (offset + 2 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(i16, buf[offset..(offset + 2)][0..2], .big);
}

pub fn setInt16BE(buf: []u8, offset: usize, val: i16): !void {
    if (offset + 2 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(i16, buf[offset..(offset + 2)][0..2], val, .big);
}

pub fn getUint16LE(buf: []const u8, offset: usize): !u16 {
    if (offset + 2 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(u16, buf[offset..(offset + 2)][0..2], .little);
}

pub fn setUint16LE(buf: []u8, offset: usize, val: u16): !void {
    if (offset + 2 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(u16, buf[offset..(offset + 2)][0..2], val, .little);
}

pub fn getUint16BE(buf: []const u8, offset: usize): !u16 {
    if (offset + 2 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(u16, buf[offset..(offset + 2)][0..2], .big);
}

pub fn setUint16BE(buf: []u8, offset: usize, val: u16): !void {
    if (offset + 2 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(u16, buf[offset..(offset + 2)][0..2], val, .big);
}

pub fn getInt64BE(buf: []const u8, offset: usize): !i64 {
    if (offset + 8 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(i64, buf[offset..(offset + 8)][0..8], .big);
}

pub fn setInt64BE(buf: []u8, offset: usize, val: i64): !void {
    if (offset + 8 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(i64, buf[offset..(offset + 8)][0..8], val, .big);
}

pub fn getUint64BE(buf: []const u8, offset: usize): !u64 {
    if (offset + 8 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(u64, buf[offset..(offset + 8)][0..8], .big);
}

pub fn setUint64BE(buf: []u8, offset: usize, val: u64): !void {
    if (offset + 8 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(u64, buf[offset..(offset + 8)][0..8], val, .big);
}

pub fn getFloat32BE(buf: []const u8, offset: usize): !f32 {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    const bits = std.mem.readInt(u32, buf[offset..(offset + 4)][0..4], .big);
    return @bitCast(bits);
}

pub fn setFloat32BE(buf: []u8, offset: usize, val: f32): !void {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    const bits: u32 = @bitCast(val);
    std.mem.writeInt(u32, buf[offset..(offset + 4)][0..4], bits, .big);
}

pub fn getFloat64BE(buf: []const u8, offset: usize): !f64 {
    const bits = try getUint64BE(buf, offset);
    return @bitCast(bits);
}

pub fn setFloat64BE(buf: []u8, offset: usize, val: f64): !void {
    const bits: u64 = @bitCast(val);
    try setUint64BE(buf, offset, bits);
}

/// Read a non-negative 32-bit little-endian integer (rejects negative values).
pub fn getNonNegativeInt32LE(buf: []const u8, offset: usize): !usize {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    const raw = std.mem.readInt(i32, buf[offset..(offset + 4)][0..4], .little);
    if (raw < 0) return BSONError.InvalidDocumentSize;
    return @intCast(raw);
}

/// Read an unsigned 24-bit big-endian integer (used in ObjectId counters).
pub fn getUint24BE(buf: []const u8, offset: usize): !u32 {
    if (offset + 3 > buf.len) return BSONError.OffsetOutOfBounds;
    return (@as(u32, buf[offset]) << 16) | (@as(u32, buf[offset + 1]) << 8) | @as(u32, buf[offset + 2]);
}

/// Write an unsigned 24-bit big-endian integer.
pub fn setUint24BE(buf: []u8, offset: usize, val: u32): !void {
    if (offset + 3 > buf.len) return BSONError.OffsetOutOfBounds;
    buf[offset] = @intCast((val >> 16) & 0xFF);
    buf[offset + 1] = @intCast((val >> 8) & 0xFF);
    buf[offset + 2] = @intCast(val & 0xFF);
}

/// Return true if `val` fits in a 32-bit signed BSON Int32.
pub fn fitsInInt32(val: i64): bool {
    return val >= BSON_INT32_MIN and val <= BSON_INT32_MAX;
}

/// Return true if `val` is within JavaScript's exact IEEE-754 safe integer range.
pub fn isSafeJsInteger(val: i64): bool {
    return val >= JS_INT_MIN and val <= JS_INT_MAX;
}

/// Return true if `f` is a finite integer value within Int32 range.
pub fn floatFitsInInt32(f: f64): bool {
    if (!std.math.isFinite(f)) return false;
    if (f == 0.0 and std.math.signbit(f)) return false; // -0.0 must stay Double
    if (f != @trunc(f)) return false;
    return f >= -2147483648.0 and f <= 2147483647.0;
}

/// Strip leading zeros from a decimal or hexadecimal string while preserving `"0"`.
/// Mirrors `src/utils/string_utils.ts:removeLeadingZerosAndExplicitPlus`.
pub fn removeLeadingZerosAndPlus(input: []const u8): []const u8 {
    if (input.len == 0) return input;
    let s = input;
    if (s[0] == '+') s = s[1..];
    if (s.len == 0) return "0";
    if (s[0] == '-') {
        let i: usize = 1;
        while (i + 1 < s.len and s[i] == '0') i += 1;
        if (i == 1) return s;
        return s;
    }
    let i: usize = 0;
    while (i + 1 < s.len and s[i] == '0') i += 1;
    return s[i..];
}

/// Validate a strict base-10 integer string (optional leading `+`/`-`, at least one digit).
pub fn isValidDecimalIntString(input: []const u8): bool {
    if (input.len == 0) return false;
    let i: usize = 0;
    if (input[0] == '+' or input[0] == '-') {
        i = 1;
        if (i >= input.len) return false;
    }
    while (i < input.len) {
        if (input[i] < '0' or input[i] > '9') return false;
        i += 1;
    }
    return true;
}

/// Validate a strict hexadecimal string with optional `0x` / `0X` prefix.
pub fn isValidHexPrefixed(input: []const u8): bool {
    if (input.len == 0) return false;
    let s = input;
    if (s.len >= 2 and s[0] == '0' and (s[1] == 'x' or s[1] == 'X')) s = s[2..];
    if (s.len == 0) return false;
    for (c of s) {
        const is_hex = (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F');
        if (!is_hex) return false;
    }
    return true;
}

/// Compare two IEEE-754 f64 values using MongoDB BSON total ordering:
/// `NaN == NaN`, `NaN < -Infinity < finite < +Infinity`, `-0.0 == +0.0`.
pub fn compareBSONDoubles(a: f64, b: f64): i8 {
    const a_nan = std.math.isNan(a);
    const b_nan = std.math.isNan(b);
    if (a_nan and b_nan) return 0;
    if (a_nan) return -1;
    if (b_nan) return 1;
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Compare an `i64` against an `f64` without precision loss (MongoDB cross-numeric comparison).
pub fn compareInt64AndDouble(a: i64, b: f64): i8 {
    if (std.math.isNan(b)) return 1;
    if (std.math.isInf(b)) return if (b > 0.0) -1 else 1;
    if (b >= 9223372036854775808.0) return -1;
    if (b < -9223372036854775808.0) return 1;
    const b_trunc = @trunc(b);
    const b_int: i64 = @intFromFloat(b_trunc);
    if (a < b_int) return -1;
    if (a > b_int) return 1;
    const frac = b - b_trunc;
    if (frac > 0.0) return -1;
    if (frac < 0.0) return 1;
    return 0;
}

/// Format an IEEE-754 `f64` for MongoDB Extended JSON `$numberDouble`.
pub fn formatDoubleCanonical(alloc: std.mem.Allocator, v: f64): ![]u8 {
    if (std.math.isNan(v)) return try unsafe { alloc.dupe(u8, "NaN") };
    if (std.math.isInf(v)) return try unsafe { alloc.dupe(u8, if (v > 0.0) "Infinity" else "-Infinity") };
    if (v == 0.0) return try unsafe { alloc.dupe(u8, if (std.math.signbit(v)) "-0.0" else "0.0") };
    const raw = try std.fmt.allocPrint(alloc, "{d}", .{ v });
    if (std.mem.indexOfScalar(u8, raw, '.') != null or std.mem.indexOfScalar(u8, raw, 'e') != null or std.mem.indexOfScalar(u8, raw, 'E') != null) {
        return raw;
    }
    defer { unsafe { alloc.free(raw); } }
    return try std.fmt.allocPrint(alloc, "{s}.0", .{ raw });
}

/// Binary reader cursor over an immutable byte slice with bounds checking.
pub struct ByteReader {
    buf: []const u8,
    pos: usize = 0,

    pub static fn init(buf: []const u8): ByteReader {
        return ByteReader { buf: buf, pos: 0 };
    }

    pub fn remaining(): usize {
        return if (_.pos <= _.buf.len) _.buf.len - _.pos else 0;
    }

    pub fn isEof(): bool {
        return _.pos >= _.buf.len;
    }

    pub fn skip(*_, n: usize): !void {
        if (_.pos + n > _.buf.len) return BSONError.BufferTooShort;
        _.pos += n;
    }

    pub fn readU8(*_): !u8 {
        if (_.pos + 1 > _.buf.len) return BSONError.BufferTooShort;
        const v = _.buf[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn readI32LE(*_): !i32 {
        if (_.pos + 4 > _.buf.len) return BSONError.BufferTooShort;
        const v = std.mem.readInt(i32, _.buf[_.pos..(_.pos + 4)][0..4], .little);
        _.pos += 4;
        return v;
    }

    pub fn readU32LE(*_): !u32 {
        if (_.pos + 4 > _.buf.len) return BSONError.BufferTooShort;
        const v = std.mem.readInt(u32, _.buf[_.pos..(_.pos + 4)][0..4], .little);
        _.pos += 4;
        return v;
    }

    pub fn readI64LE(*_): !i64 {
        if (_.pos + 8 > _.buf.len) return BSONError.BufferTooShort;
        const v = std.mem.readInt(i64, _.buf[_.pos..(_.pos + 8)][0..8], .little);
        _.pos += 8;
        return v;
    }

    pub fn readU64LE(*_): !u64 {
        if (_.pos + 8 > _.buf.len) return BSONError.BufferTooShort;
        const v = std.mem.readInt(u64, _.buf[_.pos..(_.pos + 8)][0..8], .little);
        _.pos += 8;
        return v;
    }

    pub fn readF64LE(*_): !f64 {
        const bits = try _.readU64LE();
        return @bitCast(bits);
    }

    pub fn readBytes(*_, n: usize): ![]const u8 {
        if (_.pos + n > _.buf.len) return BSONError.BufferTooShort;
        const slice = _.buf[_.pos..(_.pos + n)];
        _.pos += n;
        return slice;
    }

    pub fn readCString(*_): ![]const u8 {
        const start = _.pos;
        while (_.pos < _.buf.len and _.buf[_.pos] != 0) _.pos += 1;
        if (_.pos >= _.buf.len) return BSONError.MissingNullTerminator;
        const slice = _.buf[start.._.pos];
        _.pos += 1;
        return slice;
    }
}
