// Forward and reverse-byte-order hexadecimal encoding/decoding for Bitcoin hashes.
// Bitcoin displays double-SHA256 hashes (Txid, BlockHash) in reversed byte order
// (`DISPLAY_BACKWARD = true`), while standard hashes display in forward order.

const std = @import("std");
import { hexCharLower, hexCharUpper } from "cap:ascii";

pub const HashError = error{
    InvalidLength,
    InvalidHexChar,
    OddHexLength,
    OutOfMemory,
};

/// Decodes a single ASCII hex nibble (`0-9`, `a-f`, `A-F`), returning `null` if invalid.
pub fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Encodes `src` bytes into lowercase forward-order hex inside `dst` (`dst.len >= src.len * 2`).
pub fn encodeHexLower(src: []const u8, dst: []u8): HashError![]const u8 {
    if (dst.len < src.len * 2) return HashError.InvalidLength;
    for (i of 0..src.len) {
        const b = src[i];
        dst[i * 2] = hexCharLower(b >> 4);
        dst[i * 2 + 1] = hexCharLower(b & 0x0f);
    }
    return dst[0 .. src.len * 2];
}

/// Encodes `src` bytes into uppercase forward-order hex inside `dst`.
pub fn encodeHexUpper(src: []const u8, dst: []u8): HashError![]const u8 {
    if (dst.len < src.len * 2) return HashError.InvalidLength;
    for (i of 0..src.len) {
        const b = src[i];
        dst[i * 2] = hexCharUpper(b >> 4);
        dst[i * 2 + 1] = hexCharUpper(b & 0x0f);
    }
    return dst[0 .. src.len * 2];
}

/// Encodes `src` bytes in reverse byte order (Bitcoin `DISPLAY_BACKWARD` convention)
/// into lowercase hex inside `dst`.
pub fn encodeHexReversedLower(src: []const u8, dst: []u8): HashError![]const u8 {
    if (dst.len < src.len * 2) return HashError.InvalidLength;
    for (i of 0..src.len) {
        const b = src[src.len - 1 - i];
        dst[i * 2] = hexCharLower(b >> 4);
        dst[i * 2 + 1] = hexCharLower(b & 0x0f);
    }
    return dst[0 .. src.len * 2];
}

/// Encodes `src` bytes in reverse byte order into uppercase hex inside `dst`.
pub fn encodeHexReversedUpper(src: []const u8, dst: []u8): HashError![]const u8 {
    if (dst.len < src.len * 2) return HashError.InvalidLength;
    for (i of 0..src.len) {
        const b = src[src.len - 1 - i];
        dst[i * 2] = hexCharUpper(b >> 4);
        dst[i * 2 + 1] = hexCharUpper(b & 0x0f);
    }
    return dst[0 .. src.len * 2];
}

/// Decodes forward-order hex string `hex` into `dst` (must have `hex.len == dst.len * 2`).
pub fn decodeHexExact(hex: []const u8, dst: []u8): HashError!void {
    if (hex.len % 2 != 0) return HashError.OddHexLength;
    if (hex.len != dst.len * 2) return HashError.InvalidLength;
    for (i of 0..dst.len) {
        const hi = hexNibble(hex[i * 2]) ?? return HashError.InvalidHexChar;
        const lo = hexNibble(hex[i * 2 + 1]) ?? return HashError.InvalidHexChar;
        dst[i] = (hi << 4) | lo;
    }
}

/// Decodes Bitcoin reverse-byte-order hex string `hex` into `dst` (must have `hex.len == dst.len * 2`).
pub fn decodeHexReversedExact(hex: []const u8, dst: []u8): HashError!void {
    if (hex.len % 2 != 0) return HashError.OddHexLength;
    if (hex.len != dst.len * 2) return HashError.InvalidLength;
    for (i of 0..dst.len) {
        const hi = hexNibble(hex[i * 2]) ?? return HashError.InvalidHexChar;
        const lo = hexNibble(hex[i * 2 + 1]) ?? return HashError.InvalidHexChar;
        dst[dst.len - 1 - i] = (hi << 4) | lo;
    }
}

/// Decodes a hex string with optional `"0x"` / `"0X"` prefix into `dst`.
pub fn decodeHexOptionalPrefix(hex: []const u8, dst: []u8, reversed: bool): HashError!void {
    let s = hex;
    if (s.len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s = s[2..];
    }
    if (reversed) {
        return decodeHexReversedExact(s, dst);
    }
    return decodeHexExact(s, dst);
}

/// Returns true if `hex` is a valid even-length hexadecimal string of `expected_bytes * 2` chars.
pub fn isValidHexOfLen(hex: []const u8, expected_bytes: usize): bool {
    if (hex.len != expected_bytes * 2) return false;
    for (i of 0..hex.len) {
        if (hexNibble(hex[i]) == null) return false;
    }
    return true;
}

/// Reverses a fixed-size byte array in place.
pub fn reverseBytesInPlace(buf: []u8) {
    let lo: usize = 0;
    let hi: usize = buf.len;
    while (lo + 1 < hi) {
        hi -= 1;
        const tmp = buf[lo];
        buf[lo] = buf[hi];
        buf[hi] = tmp;
        lo += 1;
    }
}
