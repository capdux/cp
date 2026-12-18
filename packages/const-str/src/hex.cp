// Hex, C-string, Base64, and percent encoding/decoding matching `const-str/__ctfe/{hex, cstr, encode}.rs`.

const std = @import("std");
import { isAsciiWhitespace } from "./bytes.cp";

const HEX_LOWER: []const u8 = "0123456789abcdef";
const HEX_UPPER: []const u8 = "0123456789ABCDEF";
const B64_ALPHABET: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// Encoding/decoding errors for hex and C-string utilities.
pub error CodecError {
    OddLength,
    InvalidHexDigit,
    InteriorNul,
    MissingNulTerminator,
    InvalidBase64,
    InvalidPercentEscape,
    OutOfMemory,
}

/// Decodes a single ASCII hex digit into `0..15`.
pub fn hexNibble(c: u8): CodecError!u8 {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return CodecError.InvalidHexDigit;
}

/// Encodes raw bytes to lowercase hex string (`const_str::hex!`).
pub fn hexEncodeLower(allocator: std.mem.Allocator, bytes: []const u8): ([]u8)! {
    let out = try allocator.alloc(u8, bytes.len * 2);
    for (i of 0..bytes.len) {
        out[i * 2] = HEX_LOWER[bytes[i] >> 4];
        out[i * 2 + 1] = HEX_LOWER[bytes[i] & 0x0F];
    }
    return out;
}

/// Encodes raw bytes to uppercase hex string.
pub fn hexEncodeUpper(allocator: std.mem.Allocator, bytes: []const u8): ([]u8)! {
    let out = try allocator.alloc(u8, bytes.len * 2);
    for (i of 0..bytes.len) {
        out[i * 2] = HEX_UPPER[bytes[i] >> 4];
        out[i * 2 + 1] = HEX_UPPER[bytes[i] & 0x0F];
    }
    return out;
}

/// Decodes a hex string (strict: even length, no whitespace) into owned bytes.
pub fn hexDecode(allocator: std.mem.Allocator, hex_str: []const u8): CodecError![]u8 {
    if ((hex_str.len & 1) != 0) return CodecError.OddLength;
    let out = allocator.alloc(u8, hex_str.len / 2) catch return CodecError.OutOfMemory;
    errdefer allocator.free(out);
    for (i of 0..out.len) {
        const hi = try hexNibble(hex_str[i * 2]);
        const lo = try hexNibble(hex_str[i * 2 + 1]);
        out[i] = (hi << 4) | lo;
    }
    return out;
}

/// Decodes a hex string ignoring ASCII whitespace (matching `const_str::hex!(["01 02", "0304"])`).
pub fn hexDecodeIgnoreWhitespace(allocator: std.mem.Allocator, hex_str: []const u8): CodecError![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let hi_opt: u8? = null;
    for (c of hex_str) {
        if (isAsciiWhitespace(c)) continue;
        const nib = try hexNibble(c);
        if (hi := hi_opt) {
            out.append(allocator, (hi << 4) | nib) catch return CodecError.OutOfMemory;
            hi_opt = null;
        } else {
            hi_opt = nib;
        }
    }
    if (hi_opt != null) return CodecError.OddLength;
    return out.toOwnedSlice(allocator) catch return CodecError.OutOfMemory;
}

/// Returns true if `s` is a valid strict hex string.
pub fn isValidHex(s: []const u8): bool {
    if ((s.len & 1) != 0) return false;
    for (c of s) {
        * = hexNibble(c) catch return false;
    }
    return true;
}

/// Formats bytes as space-separated uppercase hex pairs (e.g. `"DE AD BE EF"`).
pub fn hexFormatSpaced(allocator: std.mem.Allocator, bytes: []const u8): ([]u8)! {
    if (bytes.len == 0) return allocator.alloc(u8, 0);
    let out = try allocator.alloc(u8, bytes.len * 3 - 1);
    for (i of 0..bytes.len) {
        const base = i * 3;
        out[base] = HEX_UPPER[bytes[i] >> 4];
        out[base + 1] = HEX_UPPER[bytes[i] & 0x0F];
        if (i + 1 < bytes.len) out[base + 2] = ' ';
    }
    return out;
}

/// Validates that `bytes` has no interior NUL and returns a null-terminated C-string copy (`const_str::cstr!`).
pub fn toCStr(allocator: std.mem.Allocator, bytes: []const u8): CodecError![:0]u8 {
    for (b of bytes) {
        if (b == 0) return CodecError.InteriorNul;
    }
    let out = allocator.allocSentinel(u8, bytes.len, 0) catch return CodecError.OutOfMemory;
    @memcpy(out[0..bytes.len], bytes);
    return out;
}

/// Validates a null-terminated C-string byte slice (must end with `\0` and have no interior `\0`).
pub fn validateCStrBytes(bytes: []const u8): CodecError![]const u8 {
    if (bytes.len == 0 or bytes[bytes.len - 1] != 0) return CodecError.MissingNulTerminator;
    for (i of 0..(bytes.len - 1)) {
        if (bytes[i] == 0) return CodecError.InteriorNul;
    }
    return bytes[0 .. bytes.len - 1];
}

/// Computes the length of a NUL-terminated byte slice up to the first `\0`.
pub fn cstrLen(bytes: []const u8): usize {
    for (i of 0..bytes.len) {
        if (bytes[i] == 0) return i;
    }
    return bytes.len;
}

/// Standard Base64 encoder (`RFC 4648`).
pub fn base64Encode(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    if (input.len == 0) return allocator.alloc(u8, 0);
    const out_len = ((input.len + 2) / 3) * 4;
    let out = try allocator.alloc(u8, out_len);
    let i: usize = 0;
    let o: usize = 0;
    while (i < input.len) {
        const b0: u32 = input[i];
        const has1 = i + 1 < input.len;
        const has2 = i + 2 < input.len;
        const b1: u32 = if (has1) input[i + 1] else 0;
        const b2: u32 = if (has2) input[i + 2] else 0;
        const triple = (b0 << 16) | (b1 << 8) | b2;

        out[o] = B64_ALPHABET[(triple >> 18) & 0x3F];
        out[o + 1] = B64_ALPHABET[(triple >> 12) & 0x3F];
        out[o + 2] = if (has1) B64_ALPHABET[(triple >> 6) & 0x3F] else '=';
        out[o + 3] = if (has2) B64_ALPHABET[triple & 0x3F] else '=';
        i += 3;
        o += 4;
    }
    return out;
}

fn b64Val(c: u8): CodecError!u8 {
    if (c >= 'A' and c <= 'Z') return c - 'A';
    if (c >= 'a' and c <= 'z') return c - 'a' + 26;
    if (c >= '0' and c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return CodecError.InvalidBase64;
}

/// Standard Base64 decoder (`RFC 4648`).
pub fn base64Decode(allocator: std.mem.Allocator, input: []const u8): CodecError![]u8 {
    if (input.len == 0) return allocator.alloc(u8, 0) catch return CodecError.OutOfMemory;
    if ((input.len % 4) != 0) return CodecError.InvalidBase64;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) : (i += 4) {
        const v0: u32 = try b64Val(input[i]);
        const v1: u32 = try b64Val(input[i + 1]);
        const pad2 = input[i + 2] == '=';
        const pad3 = input[i + 3] == '=';
        const v2: u32 = if (pad2) 0 else try b64Val(input[i + 2]);
        const v3: u32 = if (pad3) 0 else try b64Val(input[i + 3]);

        const triple = (v0 << 18) | (v1 << 12) | (v2 << 6) | v3;
        out.append(allocator, @intCast((triple >> 16) & 0xFF)) catch return CodecError.OutOfMemory;
        if (!pad2) {
            out.append(allocator, @intCast((triple >> 8) & 0xFF)) catch return CodecError.OutOfMemory;
        }
        if (!pad3) {
            out.append(allocator, @intCast(triple & 0xFF)) catch return CodecError.OutOfMemory;
        }
    }
    return out.toOwnedSlice(allocator) catch return CodecError.OutOfMemory;
}

/// URL percent-encoding (RFC 3986 unreserved characters remain unescaped).
pub fn percentEncode(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (b of input) {
        const unreserved = (b >= 'A' and b <= 'Z') or (b >= 'a' and b <= 'z') or
            (b >= '0' and b <= '9') or b == '-' or b == '_' or b == '.' or b == '~';
        if (unreserved) {
            try out.append(allocator, b);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, HEX_UPPER[b >> 4]);
            try out.append(allocator, HEX_UPPER[b & 0x0F]);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// URL percent-decoding.
pub fn percentDecode(allocator: std.mem.Allocator, input: []const u8): CodecError![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%') {
            if (i + 2 >= input.len) return CodecError.InvalidPercentEscape;
            const hi = hexNibble(input[i + 1]) catch return CodecError.InvalidPercentEscape;
            const lo = hexNibble(input[i + 2]) catch return CodecError.InvalidPercentEscape;
            out.append(allocator, (hi << 4) | lo) catch return CodecError.OutOfMemory;
            i += 3;
        } else {
            out.append(allocator, input[i]) catch return CodecError.OutOfMemory;
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator) catch return CodecError.OutOfMemory;
}
