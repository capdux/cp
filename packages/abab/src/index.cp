// Source: npm/abab@2.0.6 (https://github.com/jsdom/abab, BSD-3-Clause) | Upstream LOC: 174 -> CP LOC: 147 (84.5%)

const std = @import("std");
import {
    Base64Variant,
    STANDARD_ALPHABET,
    STANDARD_DECODE_TABLE,
    INVALID_INDEX,
    encodeAlloc,
} from "cap:base64";

/// Base64 alphabet from Table 1 of RFC 4648 used by both `atob()` and `btoa()`.
pub const KEYSTR: []const u8 = STANDARD_ALPHABET[0..64];

/// Lookup table for `atob()`: converts an ASCII character to its 6-bit value, or `null`.
pub fn atobLookup(chr: u8): u8? {
    const v = STANDARD_DECODE_TABLE[@as(usize, chr)];
    if (v == INVALID_INDEX) return null;
    return v;
}

/// Lookup table for `btoa()`: converts a 6-bit index (0..63) to its ASCII character, or `null`.
pub fn btoaLookup(index: usize): u8? {
    if (index < 64) return KEYSTR[index];
    return null;
}

/// WHATWG Infra ASCII whitespace: TAB, LF, FF, CR, SPACE.
fn isAsciiWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == 0x0C || c == '\r';
}

/// Returns true if `c` is a valid RFC 4648 Table 1 Base64 character (`[+/0-9A-Za-z]`).
fn isBase64Char(c: u8): bool {
    return STANDARD_DECODE_TABLE[@as(usize, c)] != INVALID_INDEX;
}

/// Implementation of `atob()` per WHATWG HTML & Infra specs (returns `null` instead of throwing).
pub fn atob(allocator: std.mem.Allocator, data: []const u8): !([]u8)? {
    let cleaned = std.ArrayListUnmanaged(u8).empty;
    defer cleaned.deinit(allocator);

    let k: usize = 0;
    while (k < data.len) {
        const ch = data[k];
        if (!isAsciiWhitespace(ch)) {
            try cleaned.append(allocator, ch);
        }
        k += 1;
    }

    // If length % 4 == 0, strip up to two trailing '=' padding bytes.
    let effective_len: usize = cleaned.items.len;
    if (effective_len % 4 == 0 && effective_len > 0) {
        if (cleaned.items[effective_len - 1] == '=') {
            effective_len -= 1;
            if (effective_len > 0 && cleaned.items[effective_len - 1] == '=') {
                effective_len -= 1;
            }
        }
    }

    if (effective_len % 4 == 1) {
        return null;
    }
    let v: usize = 0;
    while (v < effective_len) {
        if (!isBase64Char(cleaned.items[v])) {
            return null;
        }
        v += 1;
    }

    let output = std.ArrayListUnmanaged(u8).empty;
    errdefer output.deinit(allocator);

    let buffer: u32 = 0;
    let accumulated_bits: u8 = 0;

    let i: usize = 0;
    while (i < effective_len) {
        const val = atobLookup(cleaned.items[i]) orelse return null;
        buffer = (buffer << 6) | @as(u32, val);
        accumulated_bits += 6;

        if (accumulated_bits == 24) {
            try output.append(allocator, @as(u8, @intCast((buffer >> 16) & 0xff)));
            try output.append(allocator, @as(u8, @intCast((buffer >> 8) & 0xff)));
            try output.append(allocator, @as(u8, @intCast(buffer & 0xff)));
            buffer = 0;
            accumulated_bits = 0;
        }
        i += 1;
    }

    if (accumulated_bits == 12) {
        buffer >>= 4;
        try output.append(allocator, @as(u8, @intCast(buffer & 0xff)));
    } else if (accumulated_bits == 18) {
        buffer >>= 2;
        try output.append(allocator, @as(u8, @intCast((buffer >> 8) & 0xff)));
        try output.append(allocator, @as(u8, @intCast(buffer & 0xff)));
    }

    return try output.toOwnedSlice(allocator);
}

/// Encode a raw Latin-1 byte sequence (0..255) into standard Base64 via `cap:base64`.
pub fn btoaBytes(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
    return try encodeAlloc(allocator, data, Base64Variant.Standard);
}

/// `btoa()` over Unicode scalar values (`u21`); returns `null` if any code point > U+00FF.
pub fn btoaCodePoints(allocator: std.mem.Allocator, codepoints: []const u21): !([]u8)? {
    let latin1 = std.ArrayListUnmanaged(u8).empty;
    defer latin1.deinit(allocator);

    let i: usize = 0;
    while (i < codepoints.len) {
        if (codepoints[i] > 255) {
            return null;
        }
        try latin1.append(allocator, @as(u8, @intCast(codepoints[i])));
        i += 1;
    }

    return try btoaBytes(allocator, latin1.items);
}

/// `btoa()` per WHATWG HTML & Infra specs: returns `null` if any code point > U+00FF.
pub fn btoa(allocator: std.mem.Allocator, s: []const u8): !([]u8)? {
    let latin1 = std.ArrayListUnmanaged(u8).empty;
    defer latin1.deinit(allocator);

    const maybe_view: std.unicode.Utf8View? = std.unicode.Utf8View.init(s) catch null;
    if (view := maybe_view) {
        let it = view.iterator();
        while (cp := it.nextCodepoint()) {
            if (cp > 255) {
                return null;
            }
            try latin1.append(allocator, @as(u8, @intCast(cp)));
        }
        return try btoaBytes(allocator, latin1.items);
    } else {
        return try btoaBytes(allocator, s);
    }
}
