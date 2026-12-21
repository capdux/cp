// Compile-time & runtime primitive parsing and formatting matching `const-str/__ctfe/{parse, to_str}.rs`.

const std = @import("std");
import { equal } from "./bytes.cp";
import { decodeUtf8Char, encodeUtf8Char } from "./utf8.cp";

/// Error set for primitive parsing (`const_str::parse!`).
pub error ParseError {
    EmptyInput,
    InvalidDigit,
    InvalidRadix,
    Overflow,
    Underflow,
    InvalidBool,
    InvalidChar,
    InvalidFloat,
}

/// Parses `"true"` or `"false"` into a `bool`.
pub fn parseBool(s: []const u8): ParseError!bool {
    if (equal(s, "true")) return true;
    if (equal(s, "false")) return false;
    return ParseError.InvalidBool;
}

/// Parses a single Unicode scalar character from a UTF-8 string.
pub fn parseChar(s: []const u8): ParseError!u21 {
    if (s.len == 0) return ParseError.EmptyInput;
    const decoded = decodeUtf8Char(s) catch return ParseError.InvalidChar;
    if (decoded.byte_len != s.len) return ParseError.InvalidChar;
    return decoded.codepoint;
}

fn digitVal(c: u8, radix: u8): ParseError!u8 {
    let val: u8 = 255;
    if (c >= '0' and c <= '9') {
        val = c - '0';
    } else if (c >= 'a' and c <= 'z') {
        val = c - 'a' + 10;
    } else if (c >= 'A' and c <= 'Z') {
        val = c - 'A' + 10;
    }
    if (val >= radix) return ParseError.InvalidDigit;
    return val;
}

/// Parses an unsigned 128-bit integer with base `radix` (2..36).
pub fn parseU128Radix(s: []const u8, radix: u8): ParseError!u128 {
    if (radix < 2 or radix > 36) return ParseError.InvalidRadix;
    if (s.len == 0) return ParseError.EmptyInput;
    let start: usize = 0;
    if (s[0] == '+') {
        start = 1;
        if (start >= s.len) return ParseError.EmptyInput;
    }
    let acc: u128 = 0;
    const r: u128 = radix;
    for (i of start..s.len) {
        const d = try digitVal(s[i], radix);
        const mul = @mulWithOverflow(acc, r);
        if (mul[1] != 0) return ParseError.Overflow;
        const add = @addWithOverflow(mul[0], @as(u128, d));
        if (add[1] != 0) return ParseError.Overflow;
        acc = add[0];
    }
    return acc;
}

/// Parses a signed 128-bit integer with base `radix` (2..36).
pub fn parseI128Radix(s: []const u8, radix: u8): ParseError!i128 {
    if (radix < 2 or radix > 36) return ParseError.InvalidRadix;
    if (s.len == 0) return ParseError.EmptyInput;
    let neg = false;
    let start: usize = 0;
    if (s[0] == '-') {
        neg = true;
        start = 1;
    } else if (s[0] == '+') {
        start = 1;
    }
    if (start >= s.len) return ParseError.EmptyInput;

    const mag = try parseU128Radix(s[start..], radix);
    const max_pos: u128 = @intCast(std.math.maxInt(i128));
    if (!neg) {
        if (mag > max_pos) return ParseError.Overflow;
        return @intCast(mag);
    }
    const max_neg_mag: u128 = max_pos + 1;
    if (mag > max_neg_mag) return ParseError.Underflow;
    if (mag == max_neg_mag) return std.math.minInt(i128);
    return -@as(i128, @intCast(mag));
}

pub fn parseU8(s: []const u8): ParseError!u8 {
    const v = try parseU128Radix(s, 10);
    if (v > std.math.maxInt(u8)) return ParseError.Overflow;
    return @intCast(v);
}

pub fn parseU16(s: []const u8): ParseError!u16 {
    const v = try parseU128Radix(s, 10);
    if (v > std.math.maxInt(u16)) return ParseError.Overflow;
    return @intCast(v);
}

pub fn parseU32(s: []const u8): ParseError!u32 {
    const v = try parseU128Radix(s, 10);
    if (v > std.math.maxInt(u32)) return ParseError.Overflow;
    return @intCast(v);
}

pub fn parseU64(s: []const u8): ParseError!u64 {
    const v = try parseU128Radix(s, 10);
    if (v > std.math.maxInt(u64)) return ParseError.Overflow;
    return @intCast(v);
}

pub fn parseU128(s: []const u8): ParseError!u128 {
    return parseU128Radix(s, 10);
}

pub fn parseUsize(s: []const u8): ParseError!usize {
    const v = try parseU128Radix(s, 10);
    if (v > std.math.maxInt(usize)) return ParseError.Overflow;
    return @intCast(v);
}

pub fn parseI8(s: []const u8): ParseError!i8 {
    const v = try parseI128Radix(s, 10);
    if (v > std.math.maxInt(i8)) return ParseError.Overflow;
    if (v < std.math.minInt(i8)) return ParseError.Underflow;
    return @intCast(v);
}

pub fn parseI16(s: []const u8): ParseError!i16 {
    const v = try parseI128Radix(s, 10);
    if (v > std.math.maxInt(i16)) return ParseError.Overflow;
    if (v < std.math.minInt(i16)) return ParseError.Underflow;
    return @intCast(v);
}

pub fn parseI32(s: []const u8): ParseError!i32 {
    const v = try parseI128Radix(s, 10);
    if (v > std.math.maxInt(i32)) return ParseError.Overflow;
    if (v < std.math.minInt(i32)) return ParseError.Underflow;
    return @intCast(v);
}

pub fn parseI64(s: []const u8): ParseError!i64 {
    const v = try parseI128Radix(s, 10);
    if (v > std.math.maxInt(i64)) return ParseError.Overflow;
    if (v < std.math.minInt(i64)) return ParseError.Underflow;
    return @intCast(v);
}

pub fn parseI128(s: []const u8): ParseError!i128 {
    return parseI128Radix(s, 10);
}

pub fn parseIsize(s: []const u8): ParseError!isize {
    const v = try parseI128Radix(s, 10);
    if (v > std.math.maxInt(isize)) return ParseError.Overflow;
    if (v < std.math.minInt(isize)) return ParseError.Underflow;
    return @intCast(v);
}

pub fn parseHexU32(s: []const u8): ParseError!u32 {
    const trimmed = if (s.len >= 2 and s[0] == '0' and (s[1] == 'x' or s[1] == 'X')) s[2..] else s;
    const v = try parseU128Radix(trimmed, 16);
    if (v > std.math.maxInt(u32)) return ParseError.Overflow;
    return @intCast(v);
}

pub fn parseHexU64(s: []const u8): ParseError!u64 {
    const trimmed = if (s.len >= 2 and s[0] == '0' and (s[1] == 'x' or s[1] == 'X')) s[2..] else s;
    const v = try parseU128Radix(trimmed, 16);
    if (v > std.math.maxInt(u64)) return ParseError.Overflow;
    return @intCast(v);
}

pub fn parseBinU64(s: []const u8): ParseError!u64 {
    const trimmed = if (s.len >= 2 and s[0] == '0' and (s[1] == 'b' or s[1] == 'B')) s[2..] else s;
    const v = try parseU128Radix(trimmed, 2);
    if (v > std.math.maxInt(u64)) return ParseError.Overflow;
    return @intCast(v);
}

pub fn parseOctU64(s: []const u8): ParseError!u64 {
    const trimmed = if (s.len >= 2 and s[0] == '0' and (s[1] == 'o' or s[1] == 'O')) s[2..] else s;
    const v = try parseU128Radix(trimmed, 8);
    if (v > std.math.maxInt(u64)) return ParseError.Overflow;
    return @intCast(v);
}

pub fn parseF64(s: []const u8): ParseError!f64 {
    if (s.len == 0) return ParseError.EmptyInput;
    return std.fmt.parseFloat(f64, s) catch ParseError.InvalidFloat;
}

pub fn parseF32(s: []const u8): ParseError!f32 {
    if (s.len == 0) return ParseError.EmptyInput;
    return std.fmt.parseFloat(f32, s) catch ParseError.InvalidFloat;
}

/// Converts a boolean to `"true"` or `"false"`.
pub fn boolToStr(b: bool): []const u8 {
    return if (b) "true" else "false";
}

/// Formats an unsigned 128-bit integer in base `radix` (2..36).
pub fn uintToStrRadix(allocator: std.mem.Allocator, val: u128, radix: u8, uppercase: bool): ([]u8)! {
    const digits: []const u8 = if (uppercase) "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ" else "0123456789abcdefghijklmnopqrstuvwxyz";
    const r: u128 = if (radix >= 2 and radix <= 36) radix else 10;
    if (val == 0) return unsafe { allocator.dupe(u8, "0") };

    let tmp: [128]u8 = undefined;
    let pos: usize = tmp.len;
    let n = val;
    while (n > 0) {
        pos -= 1;
        tmp[pos] = digits[@as(usize, @intCast(n % r))];
        n /= r;
    }
    return unsafe { allocator.dupe(u8, tmp[pos..]) };
}

/// Formats a signed 128-bit integer in base `radix` (2..36).
pub fn intToStrRadix(allocator: std.mem.Allocator, val: i128, radix: u8, uppercase: bool): ([]u8)! {
    if (val >= 0) return uintToStrRadix(allocator, @intCast(val), radix, uppercase);
    const mag: u128 = @intCast(-(val + 1));
    const body = try uintToStrRadix(allocator, mag + 1, radix, uppercase);
    defer { unsafe { allocator.free(body); } }
    let out = try unsafe { allocator.alloc(u8, body.len + 1) };
    out[0] = '-';
    @memcpy(out[1..], body);
    return out;
}

/// Formats a signed integer in base 10 (`const_str::to_str!`).
pub fn intToStr(allocator: std.mem.Allocator, val: i128): ([]u8)! {
    return intToStrRadix(allocator, val, 10, false);
}

/// Formats an unsigned integer in base 10 (`const_str::to_str!`).
pub fn uintToStr(allocator: std.mem.Allocator, val: u128): ([]u8)! {
    return uintToStrRadix(allocator, val, 10, false);
}

/// Formats a Unicode scalar as an owned UTF-8 string.
pub fn charToUtf8Str(allocator: std.mem.Allocator, cp: u21): ([]u8)! {
    let tmp: [4]u8 = undefined;
    const n = encodeUtf8Char(cp, &tmp) catch return unsafe { allocator.dupe(u8, "") };
    return unsafe { allocator.dupe(u8, tmp[0..n]) };
}

/// Formats a float to string.
pub fn floatToStr(allocator: std.mem.Allocator, val: f64): ([]u8)! {
    return std.fmt.allocPrint(allocator, "{d}", .{val});
}
