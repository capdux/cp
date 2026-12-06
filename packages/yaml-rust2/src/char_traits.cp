// Character classification predicates and UTF-8 scalar decoding/encoding helpers.
// Ported 1:1 from `yaml-rust2@0.13.2/src/char_traits.rs`.

/// Unicode BOM code point (`U+FEFF`).
pub const UNICODE_BOM: u32 = 0xFEFF;

/// Unicode Next Line (`\N` -> `U+0085`).
pub const UNICODE_NEL: u32 = 0x0085;

/// Unicode Non-Breaking Space (`\_` -> `U+00A0`).
pub const UNICODE_NBSP: u32 = 0x00A0;

/// Unicode Line Separator (`\L` -> `U+2028`).
pub const UNICODE_LS: u32 = 0x2028;

/// Unicode Paragraph Separator (`\P` -> `U+2029`).
pub const UNICODE_PS: u32 = 0x2029;

/// Unicode Replacement Character (`U+FFFD`).
pub const UNICODE_REPLACEMENT: u32 = 0xFFFD;

/// Check whether the character is nil (`\0`).
pub fn isZ(c: u32): bool {
    return c == 0;
}

/// Check whether the character is a line break (`\r` or `\n`).
pub fn isBreak(c: u32): bool {
    return c == '\n' || c == '\r';
}

/// Check whether the character is nil or a line break (`\0`, `\r`, `\n`).
pub fn isBreakz(c: u32): bool {
    return isBreak(c) || isZ(c);
}

/// Check whether the character is a whitespace (` ` or `\t`).
pub fn isBlank(c: u32): bool {
    return c == ' ' || c == '\t';
}

/// Check whether the character is nil, a linebreak or a whitespace (`\0`, ` `, `\t`, `\n`, `\r`).
pub fn isBlankOrBreakz(c: u32): bool {
    return isBlank(c) || isBreakz(c);
}

/// Check whether the character is an ASCII digit (`0..=9`).
pub fn isDigit(c: u32): bool {
    return c >= '0' && c <= '9';
}

/// Check whether the character is an ASCII letter (`a..=z`, `A..=Z`).
pub fn isAsciiLetter(c: u32): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/// Check whether the character is a digit, letter, `_` or `-`.
pub fn isAlpha(c: u32): bool {
    return isDigit(c) || isAsciiLetter(c) || c == '_' || c == '-';
}

/// Check whether the character is a hexadecimal character (case insensitive).
pub fn isHex(c: u32): bool {
    return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/// Convert a hexadecimal ASCII character to its integer value (`0..=15`).
pub fn asHex(c: u32): u32 {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return 0;
}

/// Check whether the character is a YAML flow character (one of `,[]{}`).
pub fn isFlow(c: u32): bool {
    return c == ',' || c == '[' || c == ']' || c == '{' || c == '}';
}

/// Check whether the character is the BOM character (`U+FEFF`).
pub fn isBom(c: u32): bool {
    return c == UNICODE_BOM;
}

/// Check whether the character is a YAML non-breaking character.
pub fn isYamlNonBreak(c: u32): bool {
    return !isBreak(c) && !isBom(c);
}

/// Check whether the character is NOT a YAML whitespace (` ` / `\t`).
pub fn isYamlNonSpace(c: u32): bool {
    return isYamlNonBreak(c) && !isBlank(c);
}

/// Check whether the character is a valid YAML anchor name character.
pub fn isAnchorChar(c: u32): bool {
    return isYamlNonSpace(c) && !isFlow(c) && !isZ(c);
}

/// Check whether the character is a valid word character (`is_alpha(c) && c != '_'`).
pub fn isWordChar(c: u32): bool {
    return isAlpha(c) && c != '_';
}

/// Check whether the character is a valid URI character per RFC 3986 / YAML 1.2.
pub fn isUriChar(c: u32): bool {
    if (isWordChar(c)) {
        return true;
    }
    return c == '#' || c == ';' || c == '/' || c == '?' || c == ':'
        || c == '@' || c == '&' || c == '=' || c == '+' || c == '$'
        || c == ',' || c == '_' || c == '.' || c == '!' || c == '~'
        || c == '*' || c == '\'' || c == '(' || c == ')' || c == '['
        || c == ']' || c == '%';
}

/// Check whether the character is a valid tag character.
pub fn isTagChar(c: u32): bool {
    return isUriChar(c) && !isFlow(c) && c != '!';
}

/// Check whether a Unicode scalar value is allowed in a YAML literal block scalar.
pub fn isLiteralBlockScalarChar(c: u32): bool {
    if (c == '\t' || c == '\n') {
        return true;
    }
    if (c >= 0x20 && c <= 0x7E) {
        return true;
    }
    if (c == 0x0085) {
        return true;
    }
    if (c >= 0x00A0 && c <= 0xD7FF) {
        return true;
    }
    if (c >= 0xE000 && c <= 0xFFFD && c != 0xFEFF) {
        return true;
    }
    if (c >= 0x10000 && c <= 0x10FFFF) {
        return true;
    }
    return false;
}

/// Check if the entire UTF-8 string can be expressed as a valid literal block scalar.
/// Mirrors `char_traits::is_valid_literal_block_scalar`.
pub fn isValidLiteralBlockScalar(src: []const u8): bool {
    let idx: usize = 0;
    while (idx < src.len) {
        const decoded = decodeUtf8At(src, idx);
        if (!isLiteralBlockScalarChar(decoded.codepoint)) {
            return false;
        }
        idx += decoded.width;
    }
    return true;
}

/// Result of decoding one UTF-8 character at a byte offset.
pub struct DecodedChar {
    pub codepoint: u32,
    pub width: usize,
    pub valid: bool,
}

/// Decodes one UTF-8 scalar value from `src` starting at byte index `pos`.
/// Returns `codepoint = 0, width = 0` at EOF.
pub fn decodeUtf8At(src: []const u8, pos: usize): DecodedChar {
    if (pos >= src.len) {
        return DecodedChar { codepoint: 0, width: 0, valid: true };
    }
    const b0: u32 = @as(u32, @intCast(src[pos]));
    if (b0 < 0x80) {
        return DecodedChar { codepoint: b0, width: 1, valid: true };
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < src.len) {
        const b1: u32 = @as(u32, @intCast(src[pos + 1]));
        if ((b1 & 0xC0) == 0x80) {
            const cp = ((b0 & 0x1F) << 6) | (b1 & 0x3F);
            if (cp >= 0x80) {
                return DecodedChar { codepoint: cp, width: 2, valid: true };
            }
        }
    } else if ((b0 & 0xF0) == 0xE0 && pos + 2 < src.len) {
        const b1: u32 = @as(u32, @intCast(src[pos + 1]));
        const b2: u32 = @as(u32, @intCast(src[pos + 2]));
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp = ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
            if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) {
                return DecodedChar { codepoint: cp, width: 3, valid: true };
            }
        }
    } else if ((b0 & 0xF8) == 0xF0 && pos + 3 < src.len) {
        const b1: u32 = @as(u32, @intCast(src[pos + 1]));
        const b2: u32 = @as(u32, @intCast(src[pos + 2]));
        const b3: u32 = @as(u32, @intCast(src[pos + 3]));
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp = ((b0 & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
            if (cp >= 0x10000 && cp <= 0x10FFFF) {
                return DecodedChar { codepoint: cp, width: 4, valid: true };
            }
        }
    }
    return DecodedChar { codepoint: UNICODE_REPLACEMENT, width: 1, valid: false };
}

/// Encodes a Unicode scalar value `cp` into UTF-8 bytes in `out[0..4]` and returns byte length (`1..=4`).
pub struct EncodedUtf8 {
    pub bytes: [4]u8,
    pub len: usize,
}

pub fn encodeUtf8(cp: u32): EncodedUtf8 {
    let out = EncodedUtf8 { bytes: [0, 0, 0, 0], len: 0 };
    if (cp < 0x80) {
        out.bytes[0] = @as(u8, @intCast(cp));
        out.len = 1;
    } else if (cp < 0x800) {
        out.bytes[0] = @as(u8, @intCast(0xC0 | (cp >> 6)));
        out.bytes[1] = @as(u8, @intCast(0x80 | (cp & 0x3F)));
        out.len = 2;
    } else if (cp < 0x10000) {
        out.bytes[0] = @as(u8, @intCast(0xE0 | (cp >> 12)));
        out.bytes[1] = @as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F)));
        out.bytes[2] = @as(u8, @intCast(0x80 | (cp & 0x3F)));
        out.len = 3;
    } else if (cp <= 0x10FFFF) {
        out.bytes[0] = @as(u8, @intCast(0xF0 | (cp >> 18)));
        out.bytes[1] = @as(u8, @intCast(0x80 | ((cp >> 12) & 0x3F)));
        out.bytes[2] = @as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F)));
        out.bytes[3] = @as(u8, @intCast(0x80 | (cp & 0x3F)));
        out.len = 4;
    } else {
        out.bytes[0] = 0xEF;
        out.bytes[1] = 0xBF;
        out.bytes[2] = 0xBD;
        out.len = 3;
    }
    return out;
}

/// Byte-wise equality comparison between two byte slices.
pub fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Checks whether `haystack` starts with `prefix`.
pub fn bytesStartsWith(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix.len) {
        if (haystack[i] != prefix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}
