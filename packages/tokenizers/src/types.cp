// Core types, errors, UTF-8 & Unicode character classification helpers for HuggingFace tokenizers
const std = @import("std");

pub err TokErr {
    InvalidUtf8,
    InvalidVocab,
    InvalidMerges,
    MissingUnkToken,
    TokenNotFound,
    InvalidTemplate,
    InvalidRange,
    InvalidPadding,
    InvalidTruncation,
    InvalidJson,
    EmptyInput,
    OutOfBounds,
    OutOfMemory,
}

pub struct Offsets {
    pub start: usize = 0;
    pub end: usize = 0;

    pub static fn init(start: usize, end: usize): Offsets {
        return Offsets{ start: start, end: end };
    }

    pub fn len(): usize {
        if (_.end <= _.start) { return 0; }
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn eql(other: Offsets): bool {
        return _.start == other.start && _.end == other.end;
    }

    pub fn shift(delta: usize): Offsets {
        return Offsets{ start: _.start + delta, end: _.end + delta };
    }
}

pub struct Token {
    pub id: u32 = 0;
    pub value: []u8 = &.{},
    pub offsets: Offsets = Offsets{},

    pub static fn init(id: u32, value: []u8, offsets: Offsets): Token {
        return Token{ id: id, value: value, offsets: offsets };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.value.len > 0) {
            unsafe { alloc.free(_.value); }
        }
        _.value = &.{};
    }

    pub fn clone(alloc: std.mem.Allocator): !Token {
        const dup = unsafe { alloc.dupe(u8, _.value) }?;
        return Token{ id: _.id, value: dup, offsets: _.offsets };
    }
}

pub struct AddedToken {
    pub content: []u8;
    pub single_word: bool = false;
    pub lstrip: bool = false;
    pub rstrip: bool = false;
    pub normalized: bool = true;
    pub special: bool = false;

    pub static fn init(alloc: std.mem.Allocator, content: string, special: bool): !AddedToken {
        const dup = unsafe { alloc.dupe(u8, content) }?;
        return AddedToken{
            content: dup,
            single_word: false,
            lstrip: false,
            rstrip: false,
            normalized: !special,
            special: special,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.content.len > 0) {
            unsafe { alloc.free(_.content); }
        }
        _.content = &.{};
    }

    pub fn clone(alloc: std.mem.Allocator): !AddedToken {
        const dup = unsafe { alloc.dupe(u8, _.content) }?;
        return AddedToken{
            content: dup,
            single_word: _.single_word,
            lstrip: _.lstrip,
            rstrip: _.rstrip,
            normalized: _.normalized,
            special: _.special,
        };
    }

    pub fn withSingleWord(*_, v: bool): *AddedToken { _.single_word = v; return _; }
    pub fn withLstrip(*_, v: bool): *AddedToken { _.lstrip = v; return _; }
    pub fn withRstrip(*_, v: bool): *AddedToken { _.rstrip = v; return _; }
    pub fn withNormalized(*_, v: bool): *AddedToken { _.normalized = v; return _; }
}

pub enum SplitDelimiterBehavior {
    Removed,
    Isolated,
    MergedWithPrevious,
    MergedWithNext,
    Contiguous,
}

pub enum OffsetReferential {
    Original,
    Normalized,
}

pub enum OffsetType {
    Byte,
    Char,
}

pub struct DecodedChar {
    pub cp: u32;
    pub byte_len: usize;
}

// Decode one UTF-8 codepoint starting at `bytes[0]`
pub fn decodeUtf8Char(bytes: []const u8): DecodedChar {
    if (bytes.len == 0) {
        return DecodedChar{ cp: 0, byte_len: 0 };
    }
    const b0 = bytes[0];
    if (b0 < 0x80) {
        return DecodedChar{ cp: b0 as u32, byte_len: 1 };
    }
    if ((b0 & 0xe0) == 0xc0 && bytes.len >= 2) {
        const cp = (((b0 & 0x1f) as u32) << 6) | ((bytes[1] & 0x3f) as u32);
        return DecodedChar{ cp: cp, byte_len: 2 };
    }
    if ((b0 & 0xf0) == 0xe0 && bytes.len >= 3) {
        const cp = (((b0 & 0x0f) as u32) << 12) |
                   (((bytes[1] & 0x3f) as u32) << 6) |
                   ((bytes[2] & 0x3f) as u32);
        return DecodedChar{ cp: cp, byte_len: 3 };
    }
    if ((b0 & 0xf8) == 0xf0 && bytes.len >= 4) {
        const cp = (((b0 & 0x07) as u32) << 18) |
                   (((bytes[1] & 0x3f) as u32) << 12) |
                   (((bytes[2] & 0x3f) as u32) << 6) |
                   ((bytes[3] & 0x3f) as u32);
        return DecodedChar{ cp: cp, byte_len: 4 };
    }
    // Replacement character for invalid byte
    return DecodedChar{ cp: 0xFFFD, byte_len: 1 };
}

// Encode a Unicode codepoint into UTF-8 buffer, returning bytes written (1..4)
pub fn encodeUtf8Char(cp: u32, out: *[4]u8): usize {
    if (cp < 0x80) {
        out[0] = cp as u8;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (0xc0 | (cp >> 6)) as u8;
        out[1] = (0x80 | (cp & 0x3f)) as u8;
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (0xe0 | (cp >> 12)) as u8;
        out[1] = (0x80 | ((cp >> 6) & 0x3f)) as u8;
        out[2] = (0x80 | (cp & 0x3f)) as u8;
        return 3;
    }
    out[0] = (0xf0 | ((cp >> 18) & 0x07)) as u8;
    out[1] = (0x80 | ((cp >> 12) & 0x3f)) as u8;
    out[2] = (0x80 | ((cp >> 6) & 0x3f)) as u8;
    out[3] = (0x80 | (cp & 0x3f)) as u8;
    return 4;
}

pub fn utf8CharCount(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const dc = decodeUtf8Char(s[i..]);
        if (dc.byte_len == 0) { break; }
        i += dc.byte_len;
        count += 1;
    }
    return count;
}

pub fn isWhitespaceCp(cp: u32): bool {
    if (cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == 0x0b || cp == 0x0c) {
        return true;
    }
    if (cp == 0x00A0 || cp == 0x1680 || cp == 0x202F || cp == 0x205F || cp == 0x3000) {
        return true;
    }
    if (cp >= 0x2000 && cp <= 0x200A) {
        return true;
    }
    return cp == 0x2028 || cp == 0x2029;
}

pub fn isControlCp(cp: u32): bool {
    if (cp == '\t' || cp == '\n' || cp == '\r') {
        return false;
    }
    if (cp <= 0x1F || (cp >= 0x7F && cp <= 0x9F)) {
        return true;
    }
    return cp == 0x0000 || cp == 0xFFFD || cp == 0xFEFF;
}

pub fn isAsciiPunctuation(cp: u32): bool {
    return (cp >= 33 && cp <= 47) ||
           (cp >= 58 && cp <= 64) ||
           (cp >= 91 && cp <= 96) ||
           (cp >= 123 && cp <= 126);
}

pub fn isPunctuationCp(cp: u32): bool {
    if (isAsciiPunctuation(cp)) {
        return true;
    }
    // Common Unicode General Punctuation & CJK Punctuation
    if (cp >= 0x2010 && cp <= 0x2027) { return true; }
    if (cp >= 0x2030 && cp <= 0x205E) { return true; }
    if (cp >= 0x3001 && cp <= 0x301F) { return true; }
    if (cp >= 0xFF01 && cp <= 0xFF0F) { return true; }
    if (cp >= 0xFF1A && cp <= 0xFF20) { return true; }
    if (cp >= 0xFF3B && cp <= 0xFF40) { return true; }
    if (cp >= 0xFF5B && cp <= 0xFF65) { return true; }
    return cp == 0x00A1 || cp == 0x00AB || cp == 0x00B7 || cp == 0x00BB || cp == 0x00BF;
}

pub fn isDigitCp(cp: u32): bool {
    return cp >= '0' && cp <= '9';
}

pub fn isAlnumCp(cp: u32): bool {
    return (cp >= '0' && cp <= '9') ||
           (cp >= 'A' && cp <= 'Z') ||
           (cp >= 'a' && cp <= 'z') ||
           cp == '_' ||
           cp >= 0x80;
}

// BERT Chinese character detection (CJK Unified Ideographs & extensions)
pub fn isChineseCp(cp: u32): bool {
    return (cp >= 0x4E00 && cp <= 0x9FFF) ||
           (cp >= 0x3400 && cp <= 0x4DBF) ||
           (cp >= 0x20000 && cp <= 0x2A6DF) ||
           (cp >= 0x2A700 && cp <= 0x2B73F) ||
           (cp >= 0x2B740 && cp <= 0x2B81F) ||
           (cp >= 0x2B820 && cp <= 0x2CEAF) ||
           (cp >= 0xF900 && cp <= 0xFAFF) ||
           (cp >= 0x2F800 && cp <= 0x2FA1F);
}

pub fn isCombiningMarkCp(cp: u32): bool {
    return (cp >= 0x0300 && cp <= 0x036F) ||
           (cp >= 0x1AB0 && cp <= 0x1AFF) ||
           (cp >= 0x1DC0 && cp <= 0x1DFF) ||
           (cp >= 0x20D0 && cp <= 0x20FF) ||
           (cp >= 0xFE20 && cp <= 0xFE2F);
}

// Lowercase ASCII + Latin-1 Supplement + Cyrillic/Greek common uppercase ranges
pub fn toLowerCp(cp: u32): u32 {
    if (cp >= 'A' && cp <= 'Z') {
        return cp + 32;
    }
    if (cp >= 0x00C0 && cp <= 0x00D6) {
        return cp + 32;
    }
    if (cp >= 0x00D8 && cp <= 0x00DE) {
        return cp + 32;
    }
    if (cp >= 0x0410 && cp <= 0x042F) {
        return cp + 32;
    }
    if (cp >= 0x0391 && cp <= 0x03A1) {
        return cp + 32;
    }
    if (cp >= 0x03A3 && cp <= 0x03AB) {
        return cp + 32;
    }
    return cp;
}

pub fn toUpperCp(cp: u32): u32 {
    if (cp >= 'a' && cp <= 'z') {
        return cp - 32;
    }
    if (cp >= 0x00E0 && cp <= 0x00F6) {
        return cp - 32;
    }
    if (cp >= 0x00F8 && cp <= 0x00FE) {
        return cp - 32;
    }
    return cp;
}

// Map common precomposed accented Latin characters to base ASCII letter (for StripAccents / BertNormalizer)
pub fn stripAccentCp(cp: u32): u32 {
    return switch (cp) {
        0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5 => 'A',
        0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5 => 'a',
        0x00C7 => 'C',
        0x00E7 => 'c',
        0x00C8, 0x00C9, 0x00CA, 0x00CB => 'E',
        0x00E8, 0x00E9, 0x00EA, 0x00EB => 'e',
        0x00CC, 0x00CD, 0x00CE, 0x00CF => 'I',
        0x00EC, 0x00ED, 0x00EE, 0x00EF => 'i',
        0x00D1 => 'N',
        0x00F1 => 'n',
        0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6 => 'O',
        0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6 => 'o',
        0x00D9, 0x00DA, 0x00DB, 0x00DC => 'U',
        0x00F9, 0x00FA, 0x00FB, 0x00FC => 'u',
        0x00DD => 'Y',
        0x00FD, 0x00FF => 'y',
        else => cp,
    };
}

pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h = h *% 0x100000001b3;
        i += 1;
    }
    return h;
}
