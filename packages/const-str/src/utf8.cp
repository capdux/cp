// UTF-8 decoding, encoding, validation, and character iteration matching `const-str/src/utf8.rs`.

const std = @import("std");

/// UTF-8 decoding/validation error set.
pub error Utf8Error {
    InvalidByte,
    UnexpectedEof,
    OverlongEncoding,
    SurrogateCodepoint,
    CodepointTooLarge,
}

/// Decoded Unicode scalar value paired with its UTF-8 byte length.
pub struct DecodedChar {
    codepoint: u21;
    byte_len: usize;
}

/// Returns the expected UTF-8 byte length for a leading byte (1..4), or 0 if invalid.
pub fn utf8LeadByteLen(first: u8): usize {
    if (first < 0x80) return 1;
    if ((first & 0xE0) == 0xC0) return 2;
    if ((first & 0xF0) == 0xE0) return 3;
    if ((first & 0xF8) == 0xF0) return 4;
    return 0;
}

/// Returns the number of UTF-8 bytes required to encode Unicode scalar `cp`.
pub fn charLenUtf8(cp: u21): usize {
    if (cp <= 0x7F) return 1;
    if (cp <= 0x7FF) return 2;
    if (cp <= 0xFFFF) return 3;
    return 4;
}

/// Returns true if `cp` is a valid Unicode scalar value (not a surrogate and `<= 0x10FFFF`).
pub fn isValidScalar(cp: u32): bool {
    if (cp > 0x10FFFF) return false;
    if (cp >= 0xD800 and cp <= 0xDFFF) return false;
    return true;
}

/// Encodes Unicode scalar `cp` into `dst` (must be at least 4 bytes), returning bytes written.
pub fn encodeUtf8Char(cp: u21, dst: *[4]u8): Utf8Error!usize {
    if (cp >= 0xD800 and cp <= 0xDFFF) return Utf8Error.SurrogateCodepoint;
    if (cp > 0x10FFFF) return Utf8Error.CodepointTooLarge;
    if (cp <= 0x7F) {
        dst[0] = @intCast(cp);
        return 1;
    }
    if (cp <= 0x7FF) {
        dst[0] = @intCast(0xC0 | (cp >> 6));
        dst[1] = @intCast(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp <= 0xFFFF) {
        dst[0] = @intCast(0xE0 | (cp >> 12));
        dst[1] = @intCast(0x80 | ((cp >> 6) & 0x3F));
        dst[2] = @intCast(0x80 | (cp & 0x3F));
        return 3;
    }
    dst[0] = @intCast(0xF0 | (cp >> 18));
    dst[1] = @intCast(0x80 | ((cp >> 12) & 0x3F));
    dst[2] = @intCast(0x80 | ((cp >> 6) & 0x3F));
    dst[3] = @intCast(0x80 | (cp & 0x3F));
    return 4;
}

/// Decodes a single UTF-8 scalar from the start of `bytes`.
pub fn decodeUtf8Char(bytes: []const u8): Utf8Error!DecodedChar {
    if (bytes.len == 0) return Utf8Error.UnexpectedEof;
    const b0 = bytes[0];
    if (b0 < 0x80) {
        return .{ .codepoint = @as(u21, b0), .byte_len = 1 };
    }
    const need = utf8LeadByteLen(b0);
    if (need == 0) return Utf8Error.InvalidByte;
    if (bytes.len < need) return Utf8Error.UnexpectedEof;

    if (need == 2) {
        const b1 = bytes[1];
        if ((b1 & 0xC0) != 0x80) return Utf8Error.InvalidByte;
        const cp: u32 = (@as(u32, b0 & 0x1F) << 6) | @as(u32, b1 & 0x3F);
        if (cp < 0x80) return Utf8Error.OverlongEncoding;
        return .{ .codepoint = @intCast(cp), .byte_len = 2 };
    }
    if (need == 3) {
        const b1 = bytes[1];
        const b2 = bytes[2];
        if ((b1 & 0xC0) != 0x80 or (b2 & 0xC0) != 0x80) return Utf8Error.InvalidByte;
        const cp: u32 = (@as(u32, b0 & 0x0F) << 12) | (@as(u32, b1 & 0x3F) << 6) | @as(u32, b2 & 0x3F);
        if (cp < 0x800) return Utf8Error.OverlongEncoding;
        if (cp >= 0xD800 and cp <= 0xDFFF) return Utf8Error.SurrogateCodepoint;
        return .{ .codepoint = @intCast(cp), .byte_len = 3 };
    }
    const b1 = bytes[1];
    const b2 = bytes[2];
    const b3 = bytes[3];
    if ((b1 & 0xC0) != 0x80 or (b2 & 0xC0) != 0x80 or (b3 & 0xC0) != 0x80) return Utf8Error.InvalidByte;
    const cp: u32 = (@as(u32, b0 & 0x07) << 18) | (@as(u32, b1 & 0x3F) << 12) | (@as(u32, b2 & 0x3F) << 6) | @as(u32, b3 & 0x3F);
    if (cp < 0x10000) return Utf8Error.OverlongEncoding;
    if (cp > 0x10FFFF) return Utf8Error.CodepointTooLarge;
    return .{ .codepoint = @intCast(cp), .byte_len = 4 };
}

/// Validates that `bytes` is completely valid UTF-8.
pub fn validateUtf8(bytes: []const u8): Utf8Error!void {
    let i: usize = 0;
    while (i < bytes.len) {
        const decoded = try decodeUtf8Char(bytes[i..]);
        i += decoded.byte_len;
    }
}

/// Returns true if `bytes` is valid UTF-8.
pub fn isValidUtf8(bytes: []const u8): bool {
    validateUtf8(bytes) catch return false;
    return true;
}

/// Returns `bytes` if valid UTF-8, otherwise returns `Utf8Error`.
pub fn fromUtf8(bytes: []const u8): Utf8Error![]const u8 {
    try validateUtf8(bytes);
    return bytes;
}

/// Decodes UTF-8 lossily, replacing invalid byte sequences with U+FFFD (`\xEF\xBF\xBD`).
pub fn fromUtf8Lossy(allocator: std.mem.Allocator, bytes: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < bytes.len) {
        if (decoded := decodeUtf8Char(bytes[i..]) catch null) {
            try out.appendSlice(allocator, bytes[i .. i + decoded.byte_len]);
            i += decoded.byte_len;
        } else {
            try out.appendSlice(allocator, "\xEF\xBF\xBD");
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Counts the number of Unicode scalar values in valid UTF-8 string `s`.
pub fn countChars(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const len = utf8LeadByteLen(s[i]);
        i += if (len == 0) 1 else len;
        count += 1;
    }
    return count;
}

/// Returns true if byte offset `idx` lies on a UTF-8 character boundary.
pub fn isCharBoundary(s: []const u8, idx: usize): bool {
    if (idx == 0 or idx == s.len) return true;
    if (idx > s.len) return false;
    return (s[idx] & 0xC0) != 0x80;
}

/// Decodes all Unicode scalar values of `s` into a newly allocated slice of `u21`.
pub fn toCharArray(allocator: std.mem.Allocator, s: []const u8): ([]u21)! {
    let out = std.ArrayList(u21).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        const decoded = decodeUtf8Char(s[i..]) catch {
            try out.append(allocator, 0xFFFD);
            i += 1;
            continue;
        };
        try out.append(allocator, decoded.codepoint);
        i += decoded.byte_len;
    }
    return out.toOwnedSlice(allocator);
}

/// Copies `s` into a newly allocated `[]u8` byte array.
pub fn toByteArray(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    return allocator.dupe(u8, s);
}

/// Encodes a slice of Unicode scalars into an owned UTF-8 string.
pub fn fromCharArray(allocator: std.mem.Allocator, chars: []const u21): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let tmp: [4]u8 = undefined;
    for (cp of chars) {
        const n = encodeUtf8Char(cp, &tmp) catch continue;
        try out.appendSlice(allocator, tmp[0..n]);
    }
    return out.toOwnedSlice(allocator);
}

/// Returns the `n`-th Unicode scalar (0-indexed) in `s`, or `null`.
pub fn nthChar(s: []const u8, n: usize): u21? {
    let idx: usize = 0;
    let count: usize = 0;
    while (idx < s.len) {
        const decoded = decodeUtf8Char(s[idx..]) catch return null;
        if (count == n) return decoded.codepoint;
        idx += decoded.byte_len;
        count += 1;
    }
    return null;
}

/// Reverses a UTF-8 string by Unicode scalar values (preserving multi-byte sequences).
pub fn reverseChars(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    const chars = try toCharArray(allocator, s);
    defer allocator.free(chars);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let tmp: [4]u8 = undefined;
    let i = chars.len;
    while (i > 0) {
        i -= 1;
        const n = encodeUtf8Char(chars[i], &tmp) catch continue;
        try out.appendSlice(allocator, tmp[0..n]);
    }
    return out.toOwnedSlice(allocator);
}

/// Extracts a character-indexed substring `[char_start .. char_start + char_len]` from UTF-8 `s`.
pub fn charSubstr(s: []const u8, char_start: usize, char_len: usize): []const u8 {
    let byte_start: usize = s.len;
    let byte_end: usize = s.len;
    let idx: usize = 0;
    let cidx: usize = 0;
    while (idx < s.len) {
        if (cidx == char_start) byte_start = idx;
        if (cidx == char_start + char_len) {
            byte_end = idx;
            break;
        }
        const step = utf8LeadByteLen(s[idx]);
        idx += if (step == 0) 1 else step;
        cidx += 1;
    }
    if (byte_start > byte_end) return "";
    return s[byte_start..byte_end];
}

/// Iterator over `(byte_index, codepoint)` pairs in a UTF-8 string.
pub struct CharIndex {
    index: usize;
    codepoint: u21;
}

pub struct CharIndicesIter {
    src: []const u8;
    pos: usize = 0;

    pub static fn init(src: []const u8): CharIndicesIter {
        return .{ .src = src, .pos = 0 };
    }

    pub fn next(*_): CharIndex? {
        if (_.pos >= _.src.len) return null;
        const start = _.pos;
        const decoded = decodeUtf8Char(_.src[_.pos..]) catch {
            _.pos += 1;
            return .{ .index = start, .codepoint = 0xFFFD };
        };
        _.pos += decoded.byte_len;
        return .{ .index = start, .codepoint = decoded.codepoint };
    }
}
