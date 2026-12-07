// Source: npm/abab@2.0.6 (https://github.com/jsdom/abab, BSD-3-Clause) | Upstream LOC: 174 -> CP LOC: 217 (124.7%)

const std = @import("std");

/// Base64 alphabet from Table 1 of RFC 4648 used by both `atob()` and `btoa()`.
pub const KEYSTR: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// A lookup table for `atob()`, which converts an ASCII character to the
/// corresponding six-bit number, or returns `null` if not in the alphabet.
pub fn atobLookup(chr: u8): u8? {
    let i: usize = 0;
    while (i < KEYSTR.len) {
        if (KEYSTR[i] == chr) {
            return @as(u8, @intCast(i));
        }
        i += 1;
    }
    return null;
}

/// Lookup table for `btoa()`, which converts a six-bit number (0..63) into the
/// corresponding ASCII character, or returns `null` if out of range.
pub fn btoaLookup(index: usize): u8? {
    if (index < 64) {
        return KEYSTR[index];
    }
    return null;
}

/// Returns true if `c` is WHATWG Infra ASCII whitespace:
/// U+0009 TAB, U+000A LF, U+000C FF, U+000D CR, or U+0020 SPACE.
fn isAsciiWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == 0x0C || c == '\r';
}

/// Returns true if `c` is a valid Base64 alphabet character (`[+/0-9A-Za-z]`).
fn isBase64Char(c: u8): bool {
    if (c >= 'A' && c <= 'Z') return true;
    if (c >= 'a' && c <= 'z') return true;
    if (c >= '0' && c <= '9') return true;
    return c == '+' || c == '/';
}

/// Implementation of `atob()` according to the WHATWG HTML and Infra specs,
/// except that instead of throwing `INVALID_CHARACTER_ERR` we return `null`.
///
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn atob(allocator: std.mem.Allocator, data: []const u8): !([]u8)? {
    // "Remove all ASCII whitespace from data."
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

    // "If data's length divides by 4 leaving no remainder, then: if data ends
    // with one or two U+003D (=) code points, then remove them from data."
    let effective_len: usize = cleaned.items.len;
    if (effective_len % 4 == 0 && effective_len > 0) {
        if (cleaned.items[effective_len - 1] == '=') {
            effective_len -= 1;
            if (effective_len > 0 && cleaned.items[effective_len - 1] == '=') {
                effective_len -= 1;
            }
        }
    }

    // "If data's length divides by 4 leaving a remainder of 1, then return failure."
    // "If data contains a code point that is not one of U+002B (+), U+002F (/),
    // or ASCII alphanumeric, then return failure."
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

    // "Let output be an empty byte sequence."
    let output = std.ArrayListUnmanaged(u8).empty;
    errdefer output.deinit(allocator);

    // "Let buffer be an empty buffer that can have bits appended to it."
    // We append bits via left-shift and or. accumulated_bits tracks when we
    // have reached 24 bits.
    let buffer: u32 = 0;
    let accumulated_bits: u8 = 0;

    // "While position does not point past the end of data:"
    let i: usize = 0;
    while (i < effective_len) {
        // "Find the code point pointed to by position in Table 1 of RFC 4648.
        // Append to buffer the six bits corresponding to n, MSB first."
        const val = atobLookup(cleaned.items[i]) orelse return null;
        buffer <<= 6;
        buffer |= @as(u32, val);
        accumulated_bits += 6;

        // "If buffer has accumulated 24 bits, interpret them as three 8-bit
        // big-endian numbers. Append three bytes and empty buffer."
        if (accumulated_bits == 24) {
            try output.append(allocator, @as(u8, @intCast((buffer & 0xff0000) >> 16)));
            try output.append(allocator, @as(u8, @intCast((buffer & 0x00ff00) >> 8)));
            try output.append(allocator, @as(u8, @intCast(buffer & 0x0000ff)));
            buffer = 0;
            accumulated_bits = 0;
        }
        i += 1;
    }

    // "If buffer is not empty, it contains either 12 or 18 bits.
    // 12 bits: discard last 4, emit 1 byte.
    // 18 bits: discard last 2, emit 2 bytes."
    if (accumulated_bits == 12) {
        buffer >>= 4;
        try output.append(allocator, @as(u8, @intCast(buffer & 0xff)));
    } else if (accumulated_bits == 18) {
        buffer >>= 2;
        try output.append(allocator, @as(u8, @intCast((buffer & 0xff00) >> 8)));
        try output.append(allocator, @as(u8, @intCast(buffer & 0x00ff)));
    }

    return try output.toOwnedSlice(allocator);
}

/// Encode a raw Latin-1 byte sequence (each byte in 0..255) into Base64 per RFC 4648.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn btoaBytes(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < data.len) {
        let g0: u8? = data[i] >> 2;
        let g1: u8? = (data[i] & 0x03) << 4;
        let g2: u8? = null;
        let g3: u8? = null;

        if (data.len > i + 1) {
            g1 = g1.? | (data[i + 1] >> 4);
            g2 = (data[i + 1] & 0x0f) << 2;
        }
        if (data.len > i + 2) {
            g2 = g2.? | (data[i + 2] >> 6);
            g3 = data[i + 2] & 0x3f;
        }

        const groups: [4]u8? = [g0, g1, g2, g3];
        let j: usize = 0;
        while (j < 4) {
            if (groups[j] == null) {
                try out.append(allocator, '=');
            } else {
                const ch = btoaLookup(@as(usize, groups[j].?)) orelse '=';
                try out.append(allocator, ch);
            }
            j += 1;
        }
        i += 3;
    }

    return try out.toOwnedSlice(allocator);
}

/// `btoa()` over a slice of Unicode scalar values (`u21`).
/// Returns `null` if any code point is greater than U+00FF (255).
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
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

/// `btoa()` as defined by the WHATWG HTML and Infra specs, which references
/// RFC 4648.
///
/// Interprets UTF-8 input as Unicode code points: returns `null` if any code
/// point is greater than U+00FF (255), matching the spec's InvalidCharacterError
/// behavior. For non-UTF-8 raw byte buffers, use `btoaBytes`.
///
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn btoa(allocator: std.mem.Allocator, s: []const u8): !([]u8)? {
    let latin1 = std.ArrayListUnmanaged(u8).empty;
    defer latin1.deinit(allocator);

    if (view := std.unicode.Utf8View.init(s)) {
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
