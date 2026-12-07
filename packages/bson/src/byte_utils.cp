// Low-level byte, number, hex, Base64, Latin-1, and UTF-8 utilities for BSON.
// Mirrors `utils/byte_utils.ts`, `utils/number_utils.ts`, `utils/string_utils.ts`,
// `utils/latin.ts`, and `parse_utf8.ts`.
const std = @import("std");
import { encode as b64Encode, decode as b64Decode, encodedLen as b64EncodedLen, decodedMaxLen as b64DecodedMaxLen } from "cap:base64";
import { BSONError } from "./error.cp";

// ============================================================================
// Little-Endian & Big-Endian Integer / Float Readers & Writers
// ============================================================================

pub fn getInt32LE(buf: []const u8, offset: usize): !i32 {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(i32, buf[offset..(offset + 4)][0..4], .little);
}

pub fn setInt32LE(buf: []u8, offset: usize, val: i32): !void {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(i32, buf[offset..(offset + 4)][0..4], val, .little);
}

pub fn getUint32LE(buf: []const u8, offset: usize): !u32 {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(u32, buf[offset..(offset + 4)][0..4], .little);
}

pub fn setUint32LE(buf: []u8, offset: usize, val: u32): !void {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(u32, buf[offset..(offset + 4)][0..4], val, .little);
}

pub fn getUint32BE(buf: []const u8, offset: usize): !u32 {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(u32, buf[offset..(offset + 4)][0..4], .big);
}

pub fn setUint32BE(buf: []u8, offset: usize, val: u32): !void {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(u32, buf[offset..(offset + 4)][0..4], val, .big);
}

pub fn getInt32BE(buf: []const u8, offset: usize): !i32 {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(i32, buf[offset..(offset + 4)][0..4], .big);
}

pub fn setInt32BE(buf: []u8, offset: usize, val: i32): !void {
    if (offset + 4 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(i32, buf[offset..(offset + 4)][0..4], val, .big);
}

pub fn getInt64LE(buf: []const u8, offset: usize): !i64 {
    if (offset + 8 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(i64, buf[offset..(offset + 8)][0..8], .little);
}

pub fn setInt64LE(buf: []u8, offset: usize, val: i64): !void {
    if (offset + 8 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(i64, buf[offset..(offset + 8)][0..8], val, .little);
}

pub fn getUint64LE(buf: []const u8, offset: usize): !u64 {
    if (offset + 8 > buf.len) return BSONError.OffsetOutOfBounds;
    return std.mem.readInt(u64, buf[offset..(offset + 8)][0..8], .little);
}

pub fn setUint64LE(buf: []u8, offset: usize, val: u64): !void {
    if (offset + 8 > buf.len) return BSONError.OffsetOutOfBounds;
    std.mem.writeInt(u64, buf[offset..(offset + 8)][0..8], val, .little);
}

pub fn getFloat64LE(buf: []const u8, offset: usize): !f64 {
    const bits = try getUint64LE(buf, offset);
    return @bitCast(bits);
}

pub fn setFloat64LE(buf: []u8, offset: usize, val: f64): !void {
    const bits: u64 = @bitCast(val);
    try setUint64LE(buf, offset, bits);
}

pub fn getFloat32LE(buf: []const u8, offset: usize): !f32 {
    const bits = try getUint32LE(buf, offset);
    return @bitCast(bits);
}

pub fn setFloat32LE(buf: []u8, offset: usize, val: f32): !void {
    const bits: u32 = @bitCast(val);
    try setUint32LE(buf, offset, bits);
}

// ============================================================================
// Hexadecimal Encoding & Decoding
// ============================================================================

const HEX_LOWER = "0123456789abcdef";

pub fn hexNibble(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn isValidHex(s: []const u8): bool {
    if (s.len % 2 != 0) return false;
    for (c of s) {
        if (hexNibble(c) == null) return false;
    }
    return true;
}

/// Encode bytes to lowercase hexadecimal string.
pub fn toHex(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out = try alloc.alloc(u8, bytes.len * 2);
    for (i of 0..bytes.len) {
        out[i * 2] = HEX_LOWER[bytes[i] >> 4];
        out[i * 2 + 1] = HEX_LOWER[bytes[i] & 0x0F];
    }
    return out;
}

/// Encode bytes into a caller-provided buffer (must be at least `bytes.len * 2`).
pub fn toHexBuf(bytes: []const u8, out: []u8) {
    for (i of 0..bytes.len) {
        out[i * 2] = HEX_LOWER[bytes[i] >> 4];
        out[i * 2 + 1] = HEX_LOWER[bytes[i] & 0x0F];
    }
}

/// Decode a hexadecimal string into an allocated byte slice.
pub fn fromHex(alloc: std.mem.Allocator, hex: []const u8): ![]u8 {
    if (hex.len % 2 != 0) return BSONError.InvalidObjectId;
    let out = try alloc.alloc(u8, hex.len / 2);
    errdefer alloc.free(out);
    for (i of 0..out.len) {
        const hi = hexNibble(hex[i * 2]) orelse return BSONError.InvalidObjectId;
        const lo = hexNibble(hex[i * 2 + 1]) orelse return BSONError.InvalidObjectId;
        out[i] = (hi << 4) | lo;
    }
    return out;
}

/// Decode a hexadecimal string directly into a fixed destination buffer.
pub fn fromHexInto(hex: []const u8, dest: []u8): !void {
    if (hex.len != dest.len * 2) return BSONError.InvalidObjectId;
    for (i of 0..dest.len) {
        const hi = hexNibble(hex[i * 2]) orelse return BSONError.InvalidObjectId;
        const lo = hexNibble(hex[i * 2 + 1]) orelse return BSONError.InvalidObjectId;
        dest[i] = (hi << 4) | lo;
    }
}

// ============================================================================
// Base64 Encoding & Decoding (reusing cap:base64)
// ============================================================================

pub fn toBase64(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    if (bytes.len == 0) return try alloc.dupe(u8, "");
    const need = b64EncodedLen(bytes.len);
    let out = try alloc.alloc(u8, need);
    const written = b64Encode(bytes, out);
    if (written == out.len) return out;
    const resized = try alloc.dupe(u8, out[0..written]);
    alloc.free(out);
    return resized;
}

pub fn fromBase64(alloc: std.mem.Allocator, b64: []const u8): ![]u8 {
    if (b64.len == 0) return try alloc.dupe(u8, "");
    const max_len = b64DecodedMaxLen(b64.len) + 4;
    let tmp = try alloc.alloc(u8, max_len);
    defer alloc.free(tmp);
    const written = b64Decode(b64, tmp);
    return try alloc.dupe(u8, tmp[0..written]);
}

// ============================================================================
// UTF-8, ASCII, Latin-1 & Byte Buffer Utilities
// ============================================================================

pub fn isAscii(bytes: []const u8): bool {
    for (b of bytes) {
        if (b >= 0x80) return false;
    }
    return true;
}

pub fn isValidUtf8(bytes: []const u8): bool {
    return std.unicode.utf8ValidateSlice(bytes);
}

/// Parse UTF-8 bytes from `buf[start..end]`, optionally enforcing strict UTF-8 validation.
pub fn parseUtf8(buf: []const u8, start: usize, end: usize, fatal: bool): ![]const u8 {
    if (start > end or end > buf.len) return BSONError.OffsetOutOfBounds;
    const slice = buf[start..end];
    if (fatal and !std.unicode.utf8ValidateSlice(slice)) {
        return BSONError.InvalidUtf8;
    }
    return slice;
}

/// Find the NUL terminator starting at `offset` within `buf[0..limit]`.
pub fn findNullTerminator(buf: []const u8, offset: usize, limit: usize): !usize {
    const end = @min(limit, buf.len);
    if (offset >= end) return BSONError.MissingNullTerminator;
    for (i of offset..end) {
        if (buf[i] == 0) return i;
    }
    return BSONError.MissingNullTerminator;
}

/// Fill `dest` with cryptographically strong random bytes.
pub fn randomBytes(dest: []u8) {
    std.crypto.random.bytes(dest);
}

/// Byte-wise equality comparison.
pub fn bytesEquals(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

/// Lexicographical comparison returning -1, 0, or 1.
pub fn bytesCompare(a: []const u8, b: []const u8): i8 {
    return switch (std.mem.order(u8, a, b)) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

/// Validate a BSON key name (rejects NUL bytes; if `check_keys` is true, rejects leading `$` and `.`).
pub fn validateKey(key: []const u8, check_keys: bool): !void {
    if (std.mem.indexOfScalar(u8, key, 0) != null) return BSONError.InvalidKey;
    if (check_keys) {
        if (key.len > 0 and key[0] == '$') return BSONError.InvalidKey;
        if (std.mem.indexOfScalar(u8, key, '.') != null) return BSONError.InvalidKey;
    }
}

/// Swap byte order of a 32-bit unsigned integer (in-place helper for legacy UUID/endianness).
pub fn swap32(v: u32): u32 {
    return @byteSwap(v);
}

/// Convert a byte slice to a hex-escaped debug string for inspection.
pub fn toDebugHex(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    return try toHex(alloc, bytes);
}
