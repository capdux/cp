// standback::v1_54_char — Rust 1.54+ char/ASCII/UTF-8/UTF-16 classification & escaping backports
const std = @import("std");

pub const CHAR_MAX: u21 = 0x10FFFF;
pub const REPLACEMENT_CHARACTER: u21 = 0xFFFD;
pub const UNICODE_VERSION_MAJOR: u8 = 15;
pub const UNICODE_VERSION_MINOR: u8 = 1;
pub const UNICODE_VERSION_PATCH: u8 = 0;

/// Validate whether a `u32` is a valid Unicode scalar value (`char::from_u32`).
pub fn charFromU32(code: u32): u21? {
    if (code > 0x10FFFF) return null;
    if (code >= 0xD800 and code <= 0xDFFF) return null;
    return @intCast(code);
}

/// `char::is_ascii`.
pub fn charIsAscii(c: u21): bool {
    return c <= 0x7F;
}

/// `u8::is_ascii_alphabetic`.
pub fn isAsciiAlphabetic(b: u8): bool {
    return (b >= 'a' and b <= 'z') or (b >= 'A' and b <= 'Z');
}

/// `u8::is_ascii_uppercase`.
pub fn isAsciiUppercase(b: u8): bool {
    return b >= 'A' and b <= 'Z';
}

/// `u8::is_ascii_lowercase`.
pub fn isAsciiLowercase(b: u8): bool {
    return b >= 'a' and b <= 'z';
}

/// `u8::is_ascii_digit`.
pub fn isAsciiDigit(b: u8): bool {
    return b >= '0' and b <= '9';
}

/// `u8::is_ascii_alphanumeric`.
pub fn isAsciiAlphanumeric(b: u8): bool {
    return isAsciiAlphabetic(b) or isAsciiDigit(b);
}

/// `u8::is_ascii_hexdigit`.
pub fn isAsciiHexdigit(b: u8): bool {
    return isAsciiDigit(b) or (b >= 'a' and b <= 'f') or (b >= 'A' and b <= 'F');
}

/// `u8::is_ascii_octdigit` (Rust 1.85).
pub fn isAsciiOctdigit(b: u8): bool {
    return b >= '0' and b <= '7';
}

/// `u8::is_ascii_whitespace`.
pub fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\n' or b == 0x0C or b == '\r';
}

/// `u8::is_ascii_control`.
pub fn isAsciiControl(b: u8): bool {
    return b <= 0x1F or b == 0x7F;
}

/// `u8::is_ascii_graphic`.
pub fn isAsciiGraphic(b: u8): bool {
    return b >= 0x21 and b <= 0x7E;
}

/// `u8::is_ascii_punctuation`.
pub fn isAsciiPunctuation(b: u8): bool {
    return (b >= 0x21 and b <= 0x2F) or
        (b >= 0x3A and b <= 0x40) or
        (b >= 0x5B and b <= 0x60) or
        (b >= 0x7B and b <= 0x7E);
}

/// `u8::to_ascii_uppercase`.
pub fn toAsciiUppercase(b: u8): u8 {
    if (b >= 'a' and b <= 'z') return b - 32;
    return b;
}

/// `u8::to_ascii_lowercase`.
pub fn toAsciiLowercase(b: u8): u8 {
    if (b >= 'A' and b <= 'Z') return b + 32;
    return b;
}

/// `char::len_utf8`.
pub fn charLenUtf8(c: u21): usize {
    if (c < 0x80) return 1;
    if (c < 0x800) return 2;
    if (c < 0x10000) return 3;
    return 4;
}

/// `char::len_utf16`.
pub fn charLenUtf16(c: u21): usize {
    if (c < 0x10000) return 1;
    return 2;
}

/// Encoded UTF-8 buffer result.
pub struct Utf8Encoded {
    pub bytes: [4]u8,
    pub len: usize,

    pub fn asSlice(): []const u8 {
        return _.bytes[0.._.len];
    }
}

/// `char::encode_utf8`.
pub fn charEncodeUtf8(c: u21): Utf8Encoded {
    let out = Utf8Encoded{ bytes: std.mem.zeroes([4]u8), len: 0 };
    if (c < 0x80) {
        out.bytes[0] = @intCast(c);
        out.len = 1;
    } else if (c < 0x800) {
        out.bytes[0] = @intCast(0xC0 | (c >> 6));
        out.bytes[1] = @intCast(0x80 | (c & 0x3F));
        out.len = 2;
    } else if (c < 0x10000) {
        out.bytes[0] = @intCast(0xE0 | (c >> 12));
        out.bytes[1] = @intCast(0x80 | ((c >> 6) & 0x3F));
        out.bytes[2] = @intCast(0x80 | (c & 0x3F));
        out.len = 3;
    } else {
        out.bytes[0] = @intCast(0xF0 | (c >> 18));
        out.bytes[1] = @intCast(0x80 | ((c >> 12) & 0x3F));
        out.bytes[2] = @intCast(0x80 | ((c >> 6) & 0x3F));
        out.bytes[3] = @intCast(0x80 | (c & 0x3F));
        out.len = 4;
    }
    return out;
}

/// Encoded UTF-16 buffer result.
pub struct Utf16Encoded {
    pub units: [2]u16,
    pub len: usize,
}

/// `char::encode_utf16`.
pub fn charEncodeUtf16(c: u21): Utf16Encoded {
    let out = Utf16Encoded{ units: std.mem.zeroes([2]u16), len: 0 };
    if (c < 0x10000) {
        out.units[0] = @intCast(c);
        out.len = 1;
    } else {
        let adj: u32 = @as(u32, c) - 0x10000;
        out.units[0] = @intCast(0xD800 | (adj >> 10));
        out.units[1] = @intCast(0xDC00 | (adj & 0x3FF));
        out.len = 2;
    }
    return out;
}

/// `char::to_digit(c, radix)` for radix 2..=36.
pub fn charToDigit(c: u21, radix: u32): u32? {
    if (radix < 2 or radix > 36) return null;
    let val: u32 = if (c >= '0' and c <= '9')
        @as(u32, c - '0')
    else if (c >= 'a' and c <= 'z')
        @as(u32, c - 'a' + 10)
    else if (c >= 'A' and c <= 'Z')
        @as(u32, c - 'A' + 10)
    else
        return null;
    if (val >= radix) return null;
    return val;
}

/// `char::from_digit(num, radix)` for radix 2..=36.
pub fn charFromDigit(num: u32, radix: u32): u21? {
    if (radix < 2 or radix > 36 or num >= radix) return null;
    if (num < 10) return @intCast('0' + num);
    return @intCast('a' + (num - 10));
}

/// `char::is_digit(c, radix)`.
pub fn charIsDigit(c: u21, radix: u32): bool {
    return charToDigit(c, radix) != null;
}

/// Escape a single Unicode scalar value into Rust `\u{XXXX}` / `\n` / `\t` debug form.
pub fn charEscapeDebug(allocator: std.mem.Allocator, c: u21): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    switch (c) {
        '\t' => try out.appendSlice(allocator, "\\t"),
        '\r' => try out.appendSlice(allocator, "\\r"),
        '\n' => try out.appendSlice(allocator, "\\n"),
        '\\' => try out.appendSlice(allocator, "\\\\"),
        '\'' => try out.appendSlice(allocator, "\\'"),
        '"' => try out.appendSlice(allocator, "\\\""),
        0 => try out.appendSlice(allocator, "\\0"),
        else => {
            if (c >= 0x20 and c <= 0x7E) {
                try out.append(allocator, @intCast(c));
            } else {
                try appendUnicodeEscape(allocator, &out, c);
            }
        },
    }
    return try out.toOwnedSlice(allocator);
}

/// Escape a Unicode scalar value strictly as `\u{...}` (`char::escape_unicode`).
pub fn charEscapeUnicode(allocator: std.mem.Allocator, c: u21): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try appendUnicodeEscape(allocator, &out, c);
    return try out.toOwnedSlice(allocator);
}

fn appendUnicodeEscape(allocator: std.mem.Allocator, out: *std.ArrayList(u8), c: u21): !void {
    let hex_digits = "0123456789abcdef";
    try out.appendSlice(allocator, "\\u{");
    let v: u32 = @as(u32, c);
    if (v == 0) {
        try out.append(allocator, '0');
    } else {
        let tmp: [8]u8 = std.mem.zeroes([8]u8);
        let n: usize = 0;
        let cur = v;
        while (cur > 0) {
            let nib: usize = @intCast(cur & 0xF);
            tmp[n] = hex_digits[nib];
            n += 1;
            cur >>= 4;
        }
        while (n > 0) {
            n -= 1;
            try out.append(allocator, tmp[n]);
        }
    }
    try out.append(allocator, '}');
}

/// UTF-8 scalar decoder cursor over a byte slice.
pub struct Utf8Chars {
    pub bytes: []const u8,
    pub pos: usize,

    pub static fn init(bytes: []const u8): Utf8Chars {
        return Utf8Chars{ bytes: bytes, pos: 0 };
    }

    pub fn next(*_): u21? {
        if (_.pos >= _.bytes.len) return null;
        let b0 = _.bytes[_.pos];
        if (b0 < 0x80) {
            _.pos += 1;
            return @as(u21, b0);
        }
        if ((b0 & 0xE0) == 0xC0 and _.pos + 1 < _.bytes.len) {
            let b1 = _.bytes[_.pos + 1];
            if ((b1 & 0xC0) == 0x80) {
                _.pos += 2;
                let cp: u32 = (@as(u32, b0 & 0x1F) << 6) | @as(u32, b1 & 0x3F);
                return charFromU32(cp) orelse REPLACEMENT_CHARACTER;
            }
        }
        if ((b0 & 0xF0) == 0xE0 and _.pos + 2 < _.bytes.len) {
            let b1 = _.bytes[_.pos + 1];
            let b2 = _.bytes[_.pos + 2];
            if ((b1 & 0xC0) == 0x80 and (b2 & 0xC0) == 0x80) {
                _.pos += 3;
                let cp: u32 = (@as(u32, b0 & 0x0F) << 12) | (@as(u32, b1 & 0x3F) << 6) | @as(u32, b2 & 0x3F);
                return charFromU32(cp) orelse REPLACEMENT_CHARACTER;
            }
        }
        if ((b0 & 0xF8) == 0xF0 and _.pos + 3 < _.bytes.len) {
            let b1 = _.bytes[_.pos + 1];
            let b2 = _.bytes[_.pos + 2];
            let b3 = _.bytes[_.pos + 3];
            if ((b1 & 0xC0) == 0x80 and (b2 & 0xC0) == 0x80 and (b3 & 0xC0) == 0x80) {
                _.pos += 4;
                let cp: u32 = (@as(u32, b0 & 0x07) << 18) | (@as(u32, b1 & 0x3F) << 12) | (@as(u32, b2 & 0x3F) << 6) | @as(u32, b3 & 0x3F);
                return charFromU32(cp) orelse REPLACEMENT_CHARACTER;
            }
        }
        _.pos += 1;
        return REPLACEMENT_CHARACTER;
    }

    pub static fn countChars(bytes: []const u8): usize {
        let it = Utf8Chars.init(bytes);
        let n: usize = 0;
        while (it.next() != null) : (n += 1) {}
        return n;
    }
}
