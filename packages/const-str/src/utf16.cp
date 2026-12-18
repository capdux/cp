// UTF-16 and UTF-32 encoding/decoding matching `const-str/src/utf16.rs` & `__ctfe/encode.rs`.

const std = @import("std");
import { decodeUtf8Char, encodeUtf8Char } from "./utf8.cp";

/// UTF-16 decoding error set.
pub error Utf16Error {
    LoneLeadingSurrogate,
    LoneTrailingSurrogate,
    InvalidCodepoint,
    OutOfMemory,
}

/// Returns true if `unit` is a UTF-16 high (leading) surrogate (`0xD800..0xDBFF`).
pub fn isHighSurrogate(unit: u16): bool {
    return unit >= 0xD800 and unit <= 0xDBFF;
}

/// Returns true if `unit` is a UTF-16 low (trailing) surrogate (`0xDC00..0xDFFF`).
pub fn isLowSurrogate(unit: u16): bool {
    return unit >= 0xDC00 and unit <= 0xDFFF;
}

/// Returns the number of UTF-16 code units needed to encode Unicode scalar `cp`.
pub fn charLenUtf16(cp: u21): usize {
    return if (cp > 0xFFFF) 2 else 1;
}

/// Computes the total UTF-16 code unit count for UTF-8 string `s`.
pub fn utf16Len(s: []const u8): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const decoded = decodeUtf8Char(s[i..]) catch {
            total += 1;
            i += 1;
            continue;
        };
        total += charLenUtf16(decoded.codepoint);
        i += decoded.byte_len;
    }
    return total;
}

/// Encodes a single Unicode scalar into 1 or 2 UTF-16 code units.
pub fn encodeUtf16Char(cp: u21, dst: *[2]u16): usize {
    if (cp <= 0xFFFF) {
        dst[0] = @intCast(cp);
        return 1;
    }
    const adj = cp - 0x10000;
    dst[0] = @intCast(0xD800 + (adj >> 10));
    dst[1] = @intCast(0xDC00 + (adj & 0x3FF));
    return 2;
}

/// Decodes a UTF-16 surrogate pair `(high, low)` into a Unicode scalar value.
pub fn decodeSurrogatePair(high: u16, low: u16): Utf16Error!u21 {
    if (!isHighSurrogate(high)) return Utf16Error.LoneTrailingSurrogate;
    if (!isLowSurrogate(low)) return Utf16Error.LoneLeadingSurrogate;
    const cp: u32 = 0x10000 + ((@as(u32, high - 0xD800) << 10) | @as(u32, low - 0xDC00));
    return @intCast(cp);
}

/// Encodes UTF-8 string `s` into a newly allocated UTF-16 slice.
pub fn encodeUtf16(allocator: std.mem.Allocator, s: []const u8): ([]u16)! {
    let out = std.ArrayList(u16).empty;
    errdefer out.deinit(allocator);
    let tmp: [2]u16 = undefined;
    let i: usize = 0;
    while (i < s.len) {
        const decoded = decodeUtf8Char(s[i..]) catch {
            try out.append(allocator, 0xFFFD);
            i += 1;
            continue;
        };
        const n = encodeUtf16Char(decoded.codepoint, &tmp);
        try out.appendSlice(allocator, tmp[0..n]);
        i += decoded.byte_len;
    }
    return out.toOwnedSlice(allocator);
}

/// Encodes UTF-8 string `s` into a null-terminated UTF-16 wide string (`encode_utf16_z` / `wide!`).
pub fn encodeUtf16Z(allocator: std.mem.Allocator, s: []const u8): ([]u16)! {
    let out = std.ArrayList(u16).empty;
    errdefer out.deinit(allocator);
    let tmp: [2]u16 = undefined;
    let i: usize = 0;
    while (i < s.len) {
        const decoded = decodeUtf8Char(s[i..]) catch {
            try out.append(allocator, 0xFFFD);
            i += 1;
            continue;
        };
        const n = encodeUtf16Char(decoded.codepoint, &tmp);
        try out.appendSlice(allocator, tmp[0..n]);
        i += decoded.byte_len;
    }
    try out.append(allocator, 0);
    return out.toOwnedSlice(allocator);
}

/// Decodes a UTF-16 slice into a newly allocated UTF-8 string.
pub fn decodeUtf16(allocator: std.mem.Allocator, units: []const u16): Utf16Error![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let tmp: [4]u8 = undefined;
    let i: usize = 0;
    while (i < units.len) {
        const u = units[i];
        if (isHighSurrogate(u)) {
            if (i + 1 >= units.len) return Utf16Error.LoneLeadingSurrogate;
            const cp = try decodeSurrogatePair(u, units[i + 1]);
            const n = encodeUtf8Char(cp, &tmp) catch return Utf16Error.InvalidCodepoint;
            out.appendSlice(allocator, tmp[0..n]) catch return Utf16Error.OutOfMemory;
            i += 2;
        } else if (isLowSurrogate(u)) {
            return Utf16Error.LoneTrailingSurrogate;
        } else {
            const n = encodeUtf8Char(@as(u21, u), &tmp) catch return Utf16Error.InvalidCodepoint;
            out.appendSlice(allocator, tmp[0..n]) catch return Utf16Error.OutOfMemory;
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator) catch return Utf16Error.OutOfMemory;
}

/// Encodes UTF-8 string `s` into a newly allocated UTF-32 (`u32`) slice.
pub fn encodeUtf32(allocator: std.mem.Allocator, s: []const u8): ([]u32)! {
    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        const decoded = decodeUtf8Char(s[i..]) catch {
            try out.append(allocator, 0xFFFD);
            i += 1;
            continue;
        };
        try out.append(allocator, @as(u32, decoded.codepoint));
        i += decoded.byte_len;
    }
    return out.toOwnedSlice(allocator);
}

/// Encodes UTF-8 string `s` into a null-terminated UTF-32 slice.
pub fn encodeUtf32Z(allocator: std.mem.Allocator, s: []const u8): ([]u32)! {
    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        const decoded = decodeUtf8Char(s[i..]) catch {
            try out.append(allocator, 0xFFFD);
            i += 1;
            continue;
        };
        try out.append(allocator, @as(u32, decoded.codepoint));
        i += decoded.byte_len;
    }
    try out.append(allocator, 0);
    return out.toOwnedSlice(allocator);
}

/// Decodes a UTF-32 slice into a newly allocated UTF-8 string.
pub fn decodeUtf32(allocator: std.mem.Allocator, units: []const u32): Utf16Error![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let tmp: [4]u8 = undefined;
    for (u of units) {
        if (u > 0x10FFFF or (u >= 0xD800 and u <= 0xDFFF)) return Utf16Error.InvalidCodepoint;
        const n = encodeUtf8Char(@intCast(u), &tmp) catch return Utf16Error.InvalidCodepoint;
        out.appendSlice(allocator, tmp[0..n]) catch return Utf16Error.OutOfMemory;
    }
    return out.toOwnedSlice(allocator) catch return Utf16Error.OutOfMemory;
}

/// Encodes UTF-8 string `s` into a null-terminated UTF-8 byte slice (`encode_z`).
pub fn encodeUtf8Z(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try allocator.alloc(u8, s.len + 1);
    @memcpy(out[0..s.len], s);
    out[s.len] = 0;
    return out;
}
