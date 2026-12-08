// packages/epaint/src/text/unicode.cp — Unicode classification & line-breaking helpers (epaint::text::unicode)
const std = @import("std");

/// Decode the next UTF-8 codepoint starting at `byte_idx`, advancing `byte_idx`.
/// Returns `0xFFFD` on invalid sequences.
pub fn nextCodepoint(text: []const u8, byte_idx: *usize): u21? {
    const i = byte_idx.*;
    if (i >= text.len) return null;
    const b0 = text[i];
    if (b0 < 0x80) {
        byte_idx.* = i + 1;
        return @as(u21, @intCast(b0));
    }
    const seq_len: usize = std.unicode.utf8ByteSequenceLength(b0) catch {
        byte_idx.* = i + 1;
        return 0xFFFD;
    };
    if (i + seq_len > text.len) {
        byte_idx.* = text.len;
        return 0xFFFD;
    }
    const cp = std.unicode.utf8Decode(text[i..(i + seq_len)]) catch {
        byte_idx.* = i + 1;
        return 0xFFFD;
    };
    byte_idx.* = i + seq_len;
    return cp;
}

/// Count Unicode scalar values (characters) in a UTF-8 string.
pub fn countChars(text: []const u8): usize {
    let idx: usize = 0;
    let count: usize = 0;
    while (nextCodepoint(text, &idx) != null) {
        count += 1;
    }
    return count;
}

/// Code points that are always invisible (zero width).
pub fn invisibleChar(c: u21): bool {
    if (c == '\r') return true;
    switch (c) {
        0x200B, 0x200C, 0x200D, 0x200E, 0x200F,
        0x202A, 0x202B, 0x202C, 0x202D, 0x202E,
        0x2060, 0x2061, 0x2062, 0x2063, 0x2064,
        0x2066, 0x2067, 0x2068, 0x2069,
        0x206A, 0x206B, 0x206C, 0x206D, 0x206E, 0x206F,
        0xFEFF => return true,
        else => return false,
    }
}

/// Returns true if `c` is Unicode whitespace.
pub fn isWhitespace(c: u21): bool {
    switch (c) {
        0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x0020,
        0x0085, 0x00A0, 0x1680,
        0x2000, 0x2001, 0x2002, 0x2003, 0x2004, 0x2005,
        0x2006, 0x2007, 0x2008, 0x2009, 0x200A,
        0x2028, 0x2029, 0x202F, 0x205F, 0x3000 => return true,
        else => return false,
    }
}

/// Whitespace where a line may be broken.
/// Excludes no-break spaces (`U+00A0`, `U+2007`, `U+202F`).
pub fn isBreakingSpace(c: u21): bool {
    if (!isWhitespace(c)) return false;
    switch (c) {
        0x00A0, 0x2007, 0x202F => return false,
        else => return true,
    }
}

/// Returns true if `c` is a CJK Unified Ideograph.
pub fn isCjkIdeograph(c: u21): bool {
    return (c >= 0x4E00 && c <= 0x9FFF)
        || (c >= 0x3400 && c <= 0x4DBF)
        || (c >= 0x2B740 && c <= 0x2B81F);
}

/// Returns true if `c` is Japanese Hiragana or Katakana.
pub fn isKana(c: u21): bool {
    return (c >= 0x3040 && c <= 0x309F) || (c >= 0x30A0 && c <= 0x30FF);
}

/// Returns true if `c` is CJK ideograph or kana.
pub fn isCjk(c: u21): bool {
    return isCjkIdeograph(c) || isKana(c);
}

/// Returns true if a line break is permitted immediately before `c` in CJK text.
/// Implements East Asian kinsoku shori (characters not permitted at start of a line).
pub fn isCjkBreakAllowed(c: u21): bool {
    switch (c) {
        ')', ']', '\'', '"', '?', '!', ':', ';', ',', '.',
        0xFF09, 0xFF5D, 0x3015, 0x3009, 0x300B, 0x300D, 0x300F, 0x3011,
        0x3019, 0x3017, 0x301F, 0xFF60, 0x00BB,
        0x30FD, 0x30FE, 0x30FC,
        0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x30C3, 0x30E3, 0x30E5, 0x30E7, 0x30EE, 0x30F5, 0x30F6,
        0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087, 0x308E, 0x3095, 0x3096,
        0x31F0, 0x31F1, 0x31F2, 0x31F3, 0x31F4, 0x31F5, 0x31F6, 0x31F7,
        0x31F8, 0x31F9, 0x31FA, 0x31FB, 0x31FC, 0x31FD, 0x31FE, 0x31FF,
        0x3005, 0x303B, 0x2010, 0x30A0, 0x2013, 0x301C,
        0x203C, 0x2047, 0x2048, 0x2049,
        0x30FB, 0x3001, 0x3002,
        0xFF01, 0xFF05, 0xFF0C, 0xFF0E, 0xFF1A, 0xFF1B, 0xFF1F, 0xFF3D,
        0x201D, 0x2019, 0x2026 => return false,
        else => return true,
    }
}

/// Returns true if `c` is a Unicode combining mark (Mn, Mc, Me ranges).
pub fn isCombiningMark(c: u21): bool {
    return (c >= 0x0300 && c <= 0x036F)
        || (c >= 0x1AB0 && c <= 0x1AFF)
        || (c >= 0x1DC0 && c <= 0x1DFF)
        || (c >= 0x20D0 && c <= 0x20FF)
        || (c >= 0xFE20 && c <= 0xFE2F);
}
