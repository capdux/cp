// Source: npm/unique-string@3.0.0 (https://github.com/sindresorhus/unique-string, MIT) | Upstream LOC: 5 -> CP LOC: 111 (2220.0%)

const std = @import("std");

/// Default output length (32 lowercase hex characters, matching MD5 length).
pub const DEFAULT_LENGTH: usize = 32;

/// Hexadecimal alphabet used by `cryptoRandomString({ length: 32 })` (default `'hex'` type).
pub const HEX_ALPHABET: []const u8 = "0123456789abcdef";

/// Encode raw bytes into lowercase hexadecimal characters into `out`.
///
/// Each byte produces two hex characters; if `out.len` is odd, the high nibble
/// of the last byte is used for the final character.
pub fn encodeHexInto(raw_bytes: []const u8, out: []u8) -> usize {
    let i: usize = 0;
    let byte_idx: usize = 0;
    while (i < out.len && byte_idx < raw_bytes.len) {
        const b = raw_bytes[byte_idx];
        const hi: usize = @as(usize, (b >> 4) & 0x0F);
        const lo: usize = @as(usize, b & 0x0F);
        out[i] = HEX_ALPHABET[hi];
        i += 1;
        if (i < out.len) {
            out[i] = HEX_ALPHABET[lo];
            i += 1;
        }
        byte_idx += 1;
    }
    return i;
}

/// Generate a 32-character cryptographically random unique string into a fixed stack buffer.
///
/// Zero heap allocation equivalent of `uniqueString()`.
pub fn uniqueStringBuf() -> [32]u8 {
    let raw: [16]u8 = undefined;
    std.crypto.random.bytes(&raw);
    let out: [32]u8 = undefined;
    * = encodeHexInto(&raw, &out);
    return out;
}

/// Fill `out` with cryptographically random lowercase hexadecimal characters.
pub fn uniqueStringInto(out: []u8) -> []u8 {
    if (out.len == 0) {
        return out;
    }
    let pos: usize = 0;
    while (pos < out.len) {
        let chunk: [32]u8 = undefined;
        std.crypto.random.bytes(&chunk);
        const written = encodeHexInto(&chunk, out[pos..]);
        if (written == 0) {
            break;
        }
        pos += written;
    }
    return out;
}

/// Generate a unique random string.
///
/// Returns a 32-character lowercase hexadecimal string backed by OS cryptographic randomness,
/// matching the length of MD5 and 1:1 compatible with npm `unique-string@3.0.0`
/// (`cryptoRandomString({ length: 32 })`).
///
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn uniqueString(allocator: std.mem.Allocator) -> ![]u8 {
    return uniqueStringWithLength(allocator, DEFAULT_LENGTH);
}

/// Generate a cryptographically random lowercase hexadecimal string of custom `length`.
///
/// Mirrors `cryptoRandomString({ length })` in `'hex'` mode.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn uniqueStringWithLength(allocator: std.mem.Allocator, length: usize) -> ![]u8 {
    let out = try allocator.alloc(u8, length);
    errdefer allocator.free(out);
    * = uniqueStringInto(out);
    return out;
}

/// Deterministically format `raw_bytes` into a lowercase hexadecimal string of `length`.
///
/// Useful for reproducible tests or custom entropy sources.
pub fn uniqueStringFromBytes(allocator: std.mem.Allocator, raw_bytes: []const u8, length: usize) -> ![]u8 {
    let out = try allocator.alloc(u8, length);
    errdefer allocator.free(out);
    @memset(out, '0');
    * = encodeHexInto(raw_bytes, out);
    return out;
}

/// Returns `true` if `value` is a valid 32-character lowercase hexadecimal unique string.
pub fn isValidUniqueString(value: []const u8) -> bool {
    if (value.len != DEFAULT_LENGTH) {
        return false;
    }
    let i: usize = 0;
    while (i < value.len) {
        const c = value[i];
        const is_digit = c >= '0' && c <= '9';
        const is_hex = c >= 'a' && c <= 'f';
        if (!is_digit && !is_hex) {
            return false;
        }
        i += 1;
    }
    return true;
}
