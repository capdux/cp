// konst/src/chr.cp — Const UTF-8 char decoding, encoding, classification, and formatting.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/chr.rs`).

import { Vec } from "cap:collections";

pub struct EncodedChar {
    buf: [4]u8 = [0; 4];
    len: usize = 0;

    pub fn asBytes(): []const u8 {
        return _.buf[0 .. _.len];
    }

    pub fn asStr(): []const u8 {
        return _.buf[0 .. _.len];
    }

    pub fn byteLen(): usize {
        return _.len;
    }
}

pub fn isValidScalar(cp: u32): bool {
    if (cp > 0x10FFFF) {
        return false;
    }
    if (cp >= 0xD800 && cp <= 0xDFFF) {
        return false;
    }
    return true;
}

pub fn fromU32(cp: u32): u32? {
    if (isValidScalar(cp)) {
        return cp;
    }
    return null;
}

pub fn lenUtf8(cp: u32): usize {
    if (cp < 0x80) {
        return 1;
    }
    if (cp < 0x800) {
        return 2;
    }
    if (cp < 0x10000) {
        return 3;
    }
    return 4;
}

pub fn encodeUtf8(cp: u32): EncodedChar {
    let out = EncodedChar{ buf: [0; 4], len: 0 };
    if (cp < 0x80) {
        out.buf[0] = u8(cp);
        out.len = 1;
    } else if (cp < 0x800) {
        out.buf[0] = u8(0xC0 | (cp >> 6));
        out.buf[1] = u8(0x80 | (cp & 0x3F));
        out.len = 2;
    } else if (cp < 0x10000) {
        out.buf[0] = u8(0xE0 | (cp >> 12));
        out.buf[1] = u8(0x80 | ((cp >> 6) & 0x3F));
        out.buf[2] = u8(0x80 | (cp & 0x3F));
        out.len = 3;
    } else {
        out.buf[0] = u8(0xF0 | (cp >> 18));
        out.buf[1] = u8(0x80 | ((cp >> 12) & 0x3F));
        out.buf[2] = u8(0x80 | ((cp >> 6) & 0x3F));
        out.buf[3] = u8(0x80 | (cp & 0x3F));
        out.len = 4;
    }
    return out;
}

pub struct DecodedChar {
    cp: u32 = 0;
    byte_len: usize = 0;
}

pub fn decodeUtf8First(s: []const u8): DecodedChar? {
    if (s.len == 0) {
        return null;
    }
    const b0 = s[0];
    if (b0 < 0x80) {
        return DecodedChar{ cp: u32(b0), byte_len: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && s.len >= 2) {
        const cp = (u32(b0 & 0x1F) << 6) | u32(s[1] & 0x3F);
        return DecodedChar{ cp: cp, byte_len: 2 };
    }
    if ((b0 & 0xF0) == 0xE0 && s.len >= 3) {
        const cp = (u32(b0 & 0x0F) << 12) | (u32(s[1] & 0x3F) << 6) | u32(s[2] & 0x3F);
        return DecodedChar{ cp: cp, byte_len: 3 };
    }
    if ((b0 & 0xF8) == 0xF0 && s.len >= 4) {
        const cp = (u32(b0 & 0x07) << 18) | (u32(s[1] & 0x3F) << 12) | (u32(s[2] & 0x3F) << 6) | u32(s[3] & 0x3F);
        return DecodedChar{ cp: cp, byte_len: 4 };
    }
    return DecodedChar{ cp: 0xFFFD, byte_len: 1 };
}

pub fn decodeUtf8Last(s: []const u8): DecodedChar? {
    if (s.len == 0) {
        return null;
    }
    let i = s.len - 1;
    while (i > 0 && (s[i] & 0xC0) == 0x80) {
        i -= 1;
    }
    return decodeUtf8First(s[i .. s.len]);
}

pub fn isCharBoundary(s: []const u8, idx: usize): bool {
    if (idx == 0 || idx == s.len) {
        return true;
    }
    if (idx > s.len) {
        return false;
    }
    return (s[idx] & 0xC0) != 0x80;
}

pub fn isAscii(cp: u32): bool { return cp < 0x80; }
pub fn isAsciiAlphabetic(cp: u32): bool { return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z'); }
pub fn isAsciiUppercase(cp: u32): bool { return cp >= 'A' && cp <= 'Z'; }
pub fn isAsciiLowercase(cp: u32): bool { return cp >= 'a' && cp <= 'z'; }
pub fn isAsciiDigit(cp: u32): bool { return cp >= '0' && cp <= '9'; }
pub fn isAsciiHexDigit(cp: u32): bool { return isAsciiDigit(cp) || (cp >= 'a' && cp <= 'f') || (cp >= 'A' && cp <= 'F'); }
pub fn isAsciiAlphanumeric(cp: u32): bool { return isAsciiAlphabetic(cp) || isAsciiDigit(cp); }
pub fn isAsciiWhitespace(cp: u32): bool { return cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == 0x0C; }
pub fn isAsciiControl(cp: u32): bool { return cp < 0x20 || cp == 0x7F; }

pub fn toAsciiLowercase(cp: u32): u32 {
    if (cp >= 'A' && cp <= 'Z') {
        return cp + 32;
    }
    return cp;
}

pub fn toAsciiUppercase(cp: u32): u32 {
    if (cp >= 'a' && cp <= 'z') {
        return cp - 32;
    }
    return cp;
}

pub fn toDigit(cp: u32, radix: u32): u32? {
    if (radix < 2 || radix > 36) {
        return null;
    }
    let val: u32 = 99;
    if (cp >= '0' && cp <= '9') {
        val = cp - '0';
    } else if (cp >= 'a' && cp <= 'z') {
        val = cp - 'a' + 10;
    } else if (cp >= 'A' && cp <= 'Z') {
        val = cp - 'A' + 10;
    }
    if (val < radix) {
        return val;
    }
    return null;
}

pub fn fromDigit(num: u32, radix: u32): u32? {
    if (radix < 2 || radix > 36 || num >= radix) {
        return null;
    }
    if (num < 10) {
        return '0' + num;
    }
    return 'a' + (num - 10);
}
