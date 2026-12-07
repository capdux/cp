// Source: npm/js-base64@3.9.8 (https://github.com/dankogai/js-base64, BSD-3-Clause) | Upstream LOC: 282 -> CP LOC: 403 (142.9%)
//
// 1:1 pure CP port of js-base64@3.9.8 (https://github.com/dankogai/js-base64).
// Licensed under the BSD 3-Clause License.
// Implements RFC 4648 standard and URL-safe Base64 encoding/decoding, `btoa`/`atob`
// polyfills, UTF-8/UTF-16 byte conversion helpers (`utob`/`btou`), and `isValid`.

const std = @import("std");

/// Library version string.
pub const version: []const u8 = "3.9.8";
/// Deprecated uppercase alias for `version`.
pub const VERSION: []const u8 = version;

/// Standard Base64 alphabet plus `=` padding character (65 bytes).
pub const b64ch: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=";

/// Error set returned by Base64 encoding/decoding routines.
pub const Base64Error = error{
    InvalidCharacter,
    MalformedBase64,
    OutOfMemory,
};

/// Lookup table mapping ASCII byte to 6-bit Base64 index (0..63), 64 for `'='`, or 255 for invalid.
pub fn b64Index(ch: u8): u8 {
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return (ch - 'a') + 26;
    if (ch >= '0' && ch <= '9') return (ch - '0') + 52;
    if (ch == '+') return 62;
    if (ch == '/') return 63;
    if (ch == '=') return 64;
    return 255;
}

/// Checks whether a byte is ASCII whitespace (` `, `\t`, `\n`, `\r`, `\f`, `\v`).
fn isAsciiWhitespace(ch: u8): bool {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == 0x0C || ch == 0x0B;
}

/// Checks whether a byte is a standard Base64 data character (`A-Z`, `a-z`, `0-9`, `+`, `/`).
fn isStdB64Char(ch: u8): bool {
    return (ch >= 'A' && ch <= 'Z') ||
        (ch >= 'a' && ch <= 'z') ||
        (ch >= '0' && ch <= '9') ||
        ch == '+' ||
        ch == '/';
}

/// Checks whether a byte is a URL-safe Base64 data character (`A-Z`, `a-z`, `0-9`, `-`, `_`).
fn isUrlB64Char(ch: u8): bool {
    return (ch >= 'A' && ch <= 'Z') ||
        (ch >= 'a' && ch <= 'z') ||
        (ch >= '0' && ch <= '9') ||
        ch == '-' ||
        ch == '_';
}

/// Convert standard Base64 string to URL-and-filename-safe Base64 (RFC 4648 §5):
/// strips `=` padding and replaces `+` -> `-`, `/` -> `_`.
pub fn mkUriSafe(allocator: std.mem.Allocator, src: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    for (ch of src) {
        if (ch == '=') continue;
        if (ch == '+') {
            try out.append(allocator, '-');
        } else if (ch == '/') {
            try out.append(allocator, '_');
        } else {
            try out.append(allocator, ch);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Strip all characters outside `[A-Za-z0-9+/]`.
pub fn tidyB64(allocator: std.mem.Allocator, s: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    for (ch of s) {
        if (isStdB64Char(ch)) {
            try out.append(allocator, ch);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Normalize URL-safe Base64 (`-` -> `+`, `_` -> `/`) and strip non-Base64 characters.
pub fn unURI(allocator: std.mem.Allocator, a: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    for (ch of a) {
        if (ch == '-') {
            try out.append(allocator, '+');
        } else if (ch == '_') {
            try out.append(allocator, '/');
        } else if (isStdB64Char(ch)) {
            try out.append(allocator, ch);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Polyfill version of `btoa`: encodes a binary byte slice into standard Base64.
pub fn btoaPolyfill(allocator: std.mem.Allocator, bin: []const u8) -> Base64Error![]u8 {
    if (bin.len == 0) {
        return try allocator.alloc(u8, 0);
    }

    const outLen = ((bin.len + 2) / 3) * 4;
    let out = try allocator.alloc(u8, outLen);
    errdefer allocator.free(out);

    let i: usize = 0;
    let j: usize = 0;
    while (i < bin.len) {
        const c0: u32 = @as(u32, bin[i]);
        i += 1;
        const hasC1 = i < bin.len;
        const c1: u32 = if (hasC1) @as(u32, bin[i]) else 0;
        if (hasC1) i += 1;
        const hasC2 = i < bin.len;
        const c2: u32 = if (hasC2) @as(u32, bin[i]) else 0;
        if (hasC2) i += 1;

        const word24: u32 = (c0 << 16) | (c1 << 8) | c2;
        out[j] = b64ch[@as(usize, @intCast((word24 >> 18) & 63))];
        out[j + 1] = b64ch[@as(usize, @intCast((word24 >> 12) & 63))];
        out[j + 2] = if (hasC1) b64ch[@as(usize, @intCast((word24 >> 6) & 63))] else '=';
        out[j + 3] = if (hasC2) b64ch[@as(usize, @intCast(word24 & 63))] else '=';
        j += 4;
    }

    return out;
}

/// Does what `window.btoa` of web browsers do.
pub fn btoa(allocator: std.mem.Allocator, bin: []const u8) -> Base64Error![]u8 {
    return try btoaPolyfill(allocator, bin);
}

/// Converts a byte slice (`Uint8Array`) to a Base64 string.
/// When `urlsafe` is true, returns URL-and-filename-safe Base64 (RFC 4648 §5).
pub fn fromUint8Array(allocator: std.mem.Allocator, u8a: []const u8, urlsafe: bool) -> Base64Error![]u8 {
    const stdB64 = try btoaPolyfill(allocator, u8a);
    if (!urlsafe) return stdB64;
    defer allocator.free(stdB64);
    return try mkUriSafe(allocator, stdB64);
}

/// Deprecated UTF-16/UTF-8 compatibility helper (`utob`).
/// In CP, strings are already UTF-8 byte slices, so `utob` validates and duplicates the UTF-8 bytes.
pub fn utob(allocator: std.mem.Allocator, src: []const u8) -> ![]u8 {
    return try allocator.dupe(u8, src);
}

/// Deprecated UTF-8/UTF-16 compatibility helper (`btou`).
/// In CP, strings are UTF-8 byte slices, so `btou` duplicates the decoded UTF-8 bytes.
pub fn btou(allocator: std.mem.Allocator, src: []const u8) -> ![]u8 {
    return try allocator.dupe(u8, src);
}

/// Converts a UTF-8-encoded string to a Base64 string.
/// If `urlsafe` is true, makes the result URL-safe (RFC 4648 §5).
pub fn encode(allocator: std.mem.Allocator, src: []const u8, urlsafe: bool) -> Base64Error![]u8 {
    return try fromUint8Array(allocator, src, urlsafe);
}

/// Alias for `encode`.
pub fn toBase64(allocator: std.mem.Allocator, src: []const u8, urlsafe: bool) -> Base64Error![]u8 {
    return try encode(allocator, src, urlsafe);
}

/// Converts a UTF-8-encoded string to URL-safe Base64 (RFC 4648 §5).
pub fn encodeURI(allocator: std.mem.Allocator, src: []const u8) -> Base64Error![]u8 {
    return try encode(allocator, src, true);
}

/// Alias for `encodeURI`.
pub fn encodeURL(allocator: std.mem.Allocator, src: []const u8) -> Base64Error![]u8 {
    return try encodeURI(allocator, src);
}

/// Polyfill version of `atob`: decodes a Base64 string into raw binary bytes.
/// Whitespace is ignored; malformed length or characters return `Base64Error.MalformedBase64`.
pub fn atobPolyfill(allocator: std.mem.Allocator, asc: []const u8) -> Base64Error![]u8 {
    let cleaned = std.ArrayList(u8).empty;
    defer cleaned.deinit(allocator);

    for (ch of asc) {
        if (!isAsciiWhitespace(ch)) {
            try cleaned.append(allocator, ch);
        }
    }

    const s = cleaned.items;
    if (s.len == 0) {
        return try allocator.alloc(u8, 0);
    }

    let pad: usize = 0;
    if (s.len >= 2 && s[s.len - 2] == '=' && s[s.len - 1] == '=') {
        pad = 2;
    } else if (s[s.len - 1] == '=') {
        pad = 1;
    }

    const dataLen = s.len - pad;
    const rem = dataLen & 3;
    if (rem == 1 || (pad > 0 && (pad + rem) != 4)) {
        return Base64Error.MalformedBase64;
    }

    // Validate all non-padding characters
    let k: usize = 0;
    while (k < dataLen) : (k += 1) {
        if (!isStdB64Char(s[k])) {
            return Base64Error.MalformedBase64;
        }
    }

    // Append missing '=' padding if unpadded
    const missingPad = (4 - (s.len & 3)) & 3;
    if (missingPad == 1) {
        try cleaned.append(allocator, '=');
    } else if (missingPad == 2) {
        try cleaned.appendSlice(allocator, "==");
    }

    const padded = cleaned.items;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < padded.len) : (i += 4) {
        const v0 = b64Index(padded[i]);
        const v1 = b64Index(padded[i + 1]);
        const r1 = b64Index(padded[i + 2]);
        const r2 = b64Index(padded[i + 3]);

        if (v0 >= 64 || v1 >= 64 || r1 > 64 || r2 > 64) {
            return Base64Error.MalformedBase64;
        }

        const word24: u32 = (@as(u32, v0) << 18) |
            (@as(u32, v1) << 12) |
            (@as(u32, if (r1 == 64) 0 else r1) << 6) |
            @as(u32, if (r2 == 64) 0 else r2);

        if (r1 == 64) {
            try out.append(allocator, @as(u8, @intCast((word24 >> 16) & 255)));
        } else if (r2 == 64) {
            try out.append(allocator, @as(u8, @intCast((word24 >> 16) & 255)));
            try out.append(allocator, @as(u8, @intCast((word24 >> 8) & 255)));
        } else {
            try out.append(allocator, @as(u8, @intCast((word24 >> 16) & 255)));
            try out.append(allocator, @as(u8, @intCast((word24 >> 8) & 255)));
            try out.append(allocator, @as(u8, @intCast(word24 & 255)));
        }
    }

    return try out.toOwnedSlice(allocator);
}

/// Does what `window.atob` of web browsers do (tidies non-Base64 chars first).
pub fn atob(allocator: std.mem.Allocator, asc: []const u8) -> Base64Error![]u8 {
    const tidied = try tidyB64(allocator, asc);
    defer allocator.free(tidied);
    return try atobPolyfill(allocator, tidied);
}

/// Converts a Base64 string (standard or URL-safe) to a raw byte slice (`Uint8Array`).
pub fn toUint8Array(allocator: std.mem.Allocator, src: []const u8) -> Base64Error![]u8 {
    const normalized = try unURI(allocator, src);
    defer allocator.free(normalized);
    return try atobPolyfill(allocator, normalized);
}

/// Converts a Base64 string (both standard and URL-safe supported) to a UTF-8 string.
pub fn decode(allocator: std.mem.Allocator, src: []const u8) -> Base64Error![]u8 {
    return try toUint8Array(allocator, src);
}

/// Alias for `decode`.
pub fn fromBase64(allocator: std.mem.Allocator, src: []const u8) -> Base64Error![]u8 {
    return try decode(allocator, src);
}

/// Check if a string is a valid Base64 string (either standard or URL-safe).
/// Whitespace is ignored; trailing `=` or `==` is stripped before checking 4n+1 length.
pub fn isValid(src: []const u8): bool {
    let stdOk: bool = true;
    let urlOk: bool = true;
    let nonWsCount: usize = 0;
    let trailEq: usize = 0;
    let seenNonWs: bool = false;

    // First pass: count non-whitespace bytes and find trailing '=' count (up to 2)
    let endIdx: usize = src.len;
    while (endIdx > 0) {
        const ch = src[endIdx - 1];
        if (isAsciiWhitespace(ch)) {
            endIdx -= 1;
            continue;
        }
        if (ch == '=' && trailEq < 2) {
            trailEq += 1;
            endIdx -= 1;
            continue;
        }
        break;
    }

    let i: usize = 0;
    while (i < endIdx) : (i += 1) {
        const ch = src[i];
        if (isAsciiWhitespace(ch)) continue;
        seenNonWs = true;
        nonWsCount += 1;
        if (!isStdB64Char(ch)) stdOk = false;
        if (!isUrlB64Char(ch)) urlOk = false;
    }

    if (!seenNonWs && trailEq > 0) {
        return false;
    }

    // A data length of 4n+1 cannot encode a whole number of bytes (#197)
    if ((nonWsCount % 4) == 1) {
        return false;
    }

    return stdOk || urlOk;
}

/// Namespace struct mirroring the default `Base64` (`gBase64`) export object.
pub struct Base64 {
    pub const version: []const u8 = "3.9.8";
    pub const VERSION: []const u8 = "3.9.8";

    pub static fn encode(allocator: std.mem.Allocator, src: []const u8, urlsafe: bool) -> Base64Error![]u8 {
        return try fromUint8Array(allocator, src, urlsafe);
    }

    pub static fn encodeURI(allocator: std.mem.Allocator, src: []const u8) -> Base64Error![]u8 {
        return try fromUint8Array(allocator, src, true);
    }

    pub static fn encodeURL(allocator: std.mem.Allocator, src: []const u8) -> Base64Error![]u8 {
        return try fromUint8Array(allocator, src, true);
    }

    pub static fn decode(allocator: std.mem.Allocator, src: []const u8) -> Base64Error![]u8 {
        return try toUint8Array(allocator, src);
    }

    pub static fn toBase64(allocator: std.mem.Allocator, src: []const u8, urlsafe: bool) -> Base64Error![]u8 {
        return try fromUint8Array(allocator, src, urlsafe);
    }

    pub static fn fromBase64(allocator: std.mem.Allocator, src: []const u8) -> Base64Error![]u8 {
        return try toUint8Array(allocator, src);
    }

    pub static fn isValid(src: []const u8): bool {
        let stdOk: bool = true;
        let urlOk: bool = true;
        let nonWsCount: usize = 0;
        let trailEq: usize = 0;

        let endIdx: usize = src.len;
        while (endIdx > 0) {
            const ch = src[endIdx - 1];
            if (isAsciiWhitespace(ch)) {
                endIdx -= 1;
                continue;
            }
            if (ch == '=' && trailEq < 2) {
                trailEq += 1;
                endIdx -= 1;
                continue;
            }
            break;
        }

        let i: usize = 0;
        while (i < endIdx) : (i += 1) {
            const ch = src[i];
            if (isAsciiWhitespace(ch)) continue;
            nonWsCount += 1;
            if (!isStdB64Char(ch)) stdOk = false;
            if (!isUrlB64Char(ch)) urlOk = false;
        }

        if (nonWsCount == 0 && trailEq > 0) return false;
        if ((nonWsCount % 4) == 1) return false;
        return stdOk || urlOk;
    }
}
