// Source: Absorbed from /data/dev/bun/src/md/helpers.cp | Synced: 2026-11-23T21:59:45Z
// lib/md/helpers.cp
// CommonMark/GFM Character Classification, Unicode Punctuation Ranges, UTF-8 Codec,
// HTML Entity Decoding & Deduplicated Heading Slug Tracker

const std = @import("std");
import { ManagedStringMap, OwnedBytes } from "cap:col";
import { lookup } from "./entity.cp";
import { OFF, TextType } from "./types.cp";

pub fn isWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C || c == 0x0B;
}

pub fn isBlank(c: u8): bool {
    return c == ' ' || c == '\t';
}

pub fn isNewline(c: u8): bool {
    return c == '\n' || c == '\r';
}

pub fn isNewlineOrNul(c: u8): bool {
    return c == '\n' || c == '\r' || c == 0;
}

pub fn isAlphaNum(c: u8): bool {
    return std.ascii.isAlphanumeric(c);
}

pub fn isAlpha(c: u8): bool {
    return std.ascii.isAlphabetic(c);
}

pub fn isDigit(c: u8): bool {
    return std.ascii.isDigit(c);
}

pub fn isHexDigit(c: u8): bool {
    return std.ascii.isHex(c);
}

pub fn isUnicodeWhitespace(codepoint: u21): bool {
    if (codepoint < 128) return isWhitespace(@intCast(codepoint & 0x7F));
    if (codepoint == 0x00A0 || codepoint == 0x1680 || codepoint == 0x202F || codepoint == 0x205F || codepoint == 0x3000) {
        return true;
    }
    return codepoint >= 0x2000 && codepoint <= 0x200A;
}

pub fn isAsciiPunctuation(c: u8): bool {
    return (c >= '!' && c <= '/') ||
        (c >= ':' && c <= '@') ||
        (c >= '[' && c <= '`') ||
        (c >= '{' && c <= '~');
}

pub fn isUnicodePunctuation(codepoint: u21): bool {
    if (codepoint < 128) return isAsciiPunctuation(@intCast(codepoint & 0x7F));
    return isUnicodePunctuationExtended(codepoint);
}

fn isUnicodePunctuationExtended(codepoint: u21): bool {
    for (r of unicode_punctuation_ranges) {
        if (codepoint >= r[0] && codepoint <= r[1]) return true;
        if (codepoint < r[0]) return false;
    }
    return false;
}

pub fn isAnyOf(text: []const u8, off: OFF, chars: []const u8): bool {
    if ((off as usize) >= text.len) return false;
    const c = text[off];
    for (ch of chars) {
        if (c == ch) return true;
    }
    return false;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineIndentResult {
    indent: u32 = 0,
    off: OFF = 0,
}

pub fn lineIndentation(text: []const u8, total_indent: u32, off_start: u32): LineIndentResult {
    let off: u32 = off_start;
    let indent: u32 = 0;
    while ((off as usize) < text.len && isBlank(text[off])) {
        if (text[off] == '\t') {
            indent = ((total_indent + indent + 4) / 4) * 4 - total_indent;
        } else {
            indent += 1;
        }
        off += 1;
    }
    return LineIndentResult{ indent: indent, off: off };
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Utf8DecodeResult {
    codepoint: u21 = 0,
    len: u3 = 1,
}

pub fn utf8SeqLen(b0: u8): u3 {
    if (b0 < 0x80) return 1;
    if ((b0 & 0xE0) == 0xC0) return 2;
    if ((b0 & 0xF0) == 0xE0) return 3;
    if ((b0 & 0xF8) == 0xF0) return 4;
    return 0;
}

pub fn decodeUtf8(text: []const u8, off: usize): Utf8DecodeResult {
    if (off >= text.len) return Utf8DecodeResult{ codepoint: 0, len: 1 };
    const b0 = text[off];
    if (b0 < 0x80) return Utf8DecodeResult{ codepoint: b0 as u21, len: 1 };

    const seq_len = utf8SeqLen(b0);
    if (seq_len == 0) return Utf8DecodeResult{ codepoint: 0xFFFD, len: 1 };
    const remaining = text.len - off;
    if (remaining < (seq_len as usize)) return Utf8DecodeResult{ codepoint: 0xFFFD, len: 1 };

    const n = seq_len as usize;
    const cp = std.unicode.utf8Decode(text[off .. off + n]) catch {
        return Utf8DecodeResult{ codepoint: 0xFFFD, len: 1 };
    };
    return Utf8DecodeResult{ codepoint: cp, len: seq_len };
}

pub fn decodeUtf8Backward(text: []const u8, off: usize): Utf8DecodeResult {
    if (off == 0 || off > text.len) return Utf8DecodeResult{ codepoint: 0, len: 1 };
    const last = text[off - 1];
    if (last < 0x80) return Utf8DecodeResult{ codepoint: last as u21, len: 1 };
    let start: usize = off - 1;
    while (start > 0 && (text[start] & 0xC0) == 0x80) {
        start -= 1;
    }
    return decodeUtf8(text, start);
}

pub fn encodeUtf8(codepoint: u21, buf: *[4]u8): u3 {
    const n = std.unicode.utf8Encode(codepoint, buf) catch {
        buf[0] = 0xEF;
        buf[1] = 0xBF;
        buf[2] = 0xBD;
        return 3;
    };
    return @intCast(n);
}

pub fn skipUtf8Bom(text: []const u8): []const u8 {
    if (text.len >= 3 && text[0] == 0xEF && text[1] == 0xBB && text[2] == 0xBF) {
        return text[3..];
    }
    return text;
}

pub fn asciiCaseEql(a: []const u8, b: []const u8): bool {
    return std.ascii.eqlIgnoreCase(a, b);
}

pub fn findEntity(content: []const u8, start: usize): usize? {
    if (start + 2 >= content.len) return null;

    if (content[start + 1] == '#') {
        let pos = start + 2;
        if (pos < content.len && (content[pos] == 'x' || content[pos] == 'X')) {
            pos += 1;
            const digit_start = pos;
            while (pos < content.len && isHexDigit(content[pos]) && (pos - digit_start) < 6) {
                pos += 1;
            }
            if (pos > digit_start && pos < content.len && content[pos] == ';') {
                return pos + 1;
            }
        } else {
            const digit_start = pos;
            while (pos < content.len && isDigit(content[pos]) && (pos - digit_start) < 7) {
                pos += 1;
            }
            if (pos > digit_start && pos < content.len && content[pos] == ';') {
                return pos + 1;
            }
        }
        return null;
    }

    let pos = start + 1;
    if (pos < content.len && isAlpha(content[pos])) {
        pos += 1;
        while (pos < content.len && isAlphaNum(content[pos]) && (pos - start) < 48) {
            pos += 1;
        }
        if (pos < content.len && content[pos] == ';') {
            if (lookup(content[start .. pos + 1]) != null) {
                return pos + 1;
            }
        }
    }

    return null;
}

const unicode_punctuation_ranges: [335][2]u21 = [
    [0x00A1, 0x00A9], [0x00AB, 0x00AC], [0x00AE, 0x00B1], [0x00B4, 0x00B4],
    [0x00B6, 0x00B8], [0x00BB, 0x00BB], [0x00BF, 0x00BF], [0x00D7, 0x00D7],
    [0x00F7, 0x00F7], [0x02C2, 0x02C5], [0x02D2, 0x02DF], [0x02E5, 0x02EB],
    [0x02ED, 0x02ED], [0x02EF, 0x02FF], [0x0375, 0x0375], [0x037E, 0x037E],
    [0x0384, 0x0385], [0x0387, 0x0387], [0x03F6, 0x03F6], [0x0482, 0x0482],
    [0x055A, 0x055F], [0x0589, 0x058A], [0x058D, 0x058F], [0x05BE, 0x05BE],
    [0x05C0, 0x05C0], [0x05C3, 0x05C3], [0x05C6, 0x05C6], [0x05F3, 0x05F4],
    [0x0606, 0x060F], [0x061B, 0x061B], [0x061D, 0x061F], [0x066A, 0x066D],
    [0x06D4, 0x06D4], [0x06DE, 0x06DE], [0x06E9, 0x06E9], [0x06FD, 0x06FE],
    [0x0700, 0x070D], [0x07F6, 0x07F9], [0x07FE, 0x07FF], [0x0830, 0x083E],
    [0x085E, 0x085E], [0x0888, 0x0888], [0x0964, 0x0965], [0x0970, 0x0970],
    [0x09F2, 0x09F3], [0x09FA, 0x09FB], [0x09FD, 0x09FD], [0x0A76, 0x0A76],
    [0x0AF0, 0x0AF1], [0x0B70, 0x0B70], [0x0BF3, 0x0BFA], [0x0C77, 0x0C77],
    [0x0C7F, 0x0C7F], [0x0C84, 0x0C84], [0x0D4F, 0x0D4F], [0x0D79, 0x0D79],
    [0x0DF4, 0x0DF4], [0x0E3F, 0x0E3F], [0x0E4F, 0x0E4F], [0x0E5A, 0x0E5B],
    [0x0F01, 0x0F17], [0x0F1A, 0x0F1F], [0x0F34, 0x0F34], [0x0F36, 0x0F36],
    [0x0F38, 0x0F38], [0x0F3A, 0x0F3D], [0x0F85, 0x0F85], [0x0FBE, 0x0FC5],
    [0x0FC7, 0x0FCC], [0x0FCE, 0x0FDA], [0x104A, 0x104F], [0x109E, 0x109F],
    [0x10FB, 0x10FB], [0x1360, 0x1368], [0x1390, 0x1399], [0x1400, 0x1400],
    [0x166D, 0x166E], [0x169B, 0x169C], [0x16EB, 0x16ED], [0x1735, 0x1736],
    [0x17D4, 0x17D6], [0x17D8, 0x17DB], [0x1800, 0x180A], [0x1940, 0x1940],
    [0x1944, 0x1945], [0x19DE, 0x19FF], [0x1A1E, 0x1A1F], [0x1AA0, 0x1AA6],
    [0x1AA8, 0x1AAD], [0x1B5A, 0x1B6A], [0x1B74, 0x1B7E], [0x1BFC, 0x1BFF],
    [0x1C3B, 0x1C3F], [0x1C7E, 0x1C7F], [0x1CC0, 0x1CC7], [0x1CD3, 0x1CD3],
    [0x1FBD, 0x1FBD], [0x1FBF, 0x1FC1], [0x1FCD, 0x1FCF], [0x1FDD, 0x1FDF],
    [0x1FED, 0x1FEF], [0x1FFD, 0x1FFE], [0x2010, 0x2027], [0x2030, 0x205E],
    [0x207A, 0x207E], [0x208A, 0x208E], [0x20A0, 0x20C0], [0x2100, 0x2101],
    [0x2103, 0x2106], [0x2108, 0x2109], [0x2114, 0x2114], [0x2116, 0x2118],
    [0x211E, 0x2123], [0x2125, 0x2125], [0x2127, 0x2127], [0x2129, 0x2129],
    [0x212E, 0x212E], [0x213A, 0x213B], [0x2140, 0x2144], [0x214A, 0x214D],
    [0x214F, 0x214F], [0x218A, 0x218B], [0x2190, 0x2426], [0x2440, 0x244A],
    [0x249C, 0x24E9], [0x2500, 0x2775], [0x2794, 0x2B73], [0x2B76, 0x2B95],
    [0x2B97, 0x2BFF], [0x2CE5, 0x2CEA], [0x2CF9, 0x2CFC], [0x2CFE, 0x2CFF],
    [0x2D70, 0x2D70], [0x2E00, 0x2E2E], [0x2E30, 0x2E5D], [0x2E80, 0x2E99],
    [0x2E9B, 0x2EF3], [0x2F00, 0x2FD5], [0x2FF0, 0x2FFF], [0x3001, 0x3004],
    [0x3008, 0x3020], [0x3030, 0x3030], [0x3036, 0x3037], [0x303D, 0x303F],
    [0x309B, 0x309C], [0x30A0, 0x30A0], [0x30FB, 0x30FB], [0x3190, 0x3191],
    [0x3196, 0x319F], [0x31C0, 0x31E3], [0x31EF, 0x31EF], [0x3200, 0x321E],
    [0x322A, 0x3247], [0x3250, 0x3250], [0x3260, 0x327F], [0x328A, 0x32B0],
    [0x32C0, 0x33FF], [0x4DC0, 0x4DFF], [0xA490, 0xA4C6], [0xA4FE, 0xA4FF],
    [0xA60D, 0xA60F], [0xA673, 0xA673], [0xA67E, 0xA67E], [0xA6F2, 0xA6F7],
    [0xA700, 0xA716], [0xA720, 0xA721], [0xA789, 0xA78A], [0xA828, 0xA82B],
    [0xA836, 0xA839], [0xA874, 0xA877], [0xA8CE, 0xA8CF], [0xA8F8, 0xA8FA],
    [0xA8FC, 0xA8FC], [0xA92E, 0xA92F], [0xA95F, 0xA95F], [0xA9C1, 0xA9CD],
    [0xA9DE, 0xA9DF], [0xAA5C, 0xAA5F], [0xAA77, 0xAA79], [0xAADE, 0xAADF],
    [0xAAF0, 0xAAF1], [0xAB5B, 0xAB5B], [0xAB6A, 0xAB6B], [0xABEB, 0xABEB],
    [0xFB29, 0xFB29], [0xFBB2, 0xFBC2], [0xFD3E, 0xFD4F], [0xFDCF, 0xFDCF],
    [0xFDFC, 0xFDFF], [0xFE10, 0xFE19], [0xFE30, 0xFE52], [0xFE54, 0xFE66],
    [0xFE68, 0xFE6B], [0xFF01, 0xFF0F], [0xFF1A, 0xFF20], [0xFF3B, 0xFF40],
    [0xFF5B, 0xFF65], [0xFFE0, 0xFFE6], [0xFFE8, 0xFFEE], [0xFFFC, 0xFFFD],
    [0x10100, 0x10102], [0x10137, 0x1013F], [0x10179, 0x10189], [0x1018C, 0x1018E],
    [0x10190, 0x1019C], [0x101A0, 0x101A0], [0x101D0, 0x101FC], [0x1039F, 0x1039F],
    [0x103D0, 0x103D0], [0x1056F, 0x1056F], [0x10857, 0x10857], [0x10877, 0x10878],
    [0x1091F, 0x1091F], [0x1093F, 0x1093F], [0x10A50, 0x10A58], [0x10A7F, 0x10A7F],
    [0x10AC8, 0x10AC8], [0x10AF0, 0x10AF6], [0x10B39, 0x10B3F], [0x10B99, 0x10B9C],
    [0x10EAD, 0x10EAD], [0x10F55, 0x10F59], [0x10F86, 0x10F89], [0x11047, 0x1104D],
    [0x110BB, 0x110BC], [0x110BE, 0x110C1], [0x11140, 0x11143], [0x11174, 0x11175],
    [0x111C5, 0x111C8], [0x111CD, 0x111CD], [0x111DB, 0x111DB], [0x111DD, 0x111DF],
    [0x11238, 0x1123D], [0x112A9, 0x112A9], [0x1144B, 0x1144F], [0x1145A, 0x1145B],
    [0x1145D, 0x1145D], [0x114C6, 0x114C6], [0x115C1, 0x115D7], [0x11641, 0x11643],
    [0x11660, 0x1166C], [0x116B9, 0x116B9], [0x1173C, 0x1173F], [0x1183B, 0x1183B],
    [0x11944, 0x11946], [0x119E2, 0x119E2], [0x11A3F, 0x11A46], [0x11A9A, 0x11A9C],
    [0x11A9E, 0x11AA2], [0x11B00, 0x11B09], [0x11C41, 0x11C45], [0x11C70, 0x11C71],
    [0x11EF7, 0x11EF8], [0x11F43, 0x11F4F], [0x11FD5, 0x11FF1], [0x11FFF, 0x11FFF],
    [0x12470, 0x12474], [0x12FF1, 0x12FF2], [0x16A6E, 0x16A6F], [0x16AF5, 0x16AF5],
    [0x16B37, 0x16B3F], [0x16B44, 0x16B45], [0x16E97, 0x16E9A], [0x16FE2, 0x16FE2],
    [0x1BC9C, 0x1BC9C], [0x1BC9F, 0x1BC9F], [0x1CF50, 0x1CFC3], [0x1D000, 0x1D0F5],
    [0x1D100, 0x1D126], [0x1D129, 0x1D164], [0x1D16A, 0x1D16C], [0x1D183, 0x1D184],
    [0x1D18C, 0x1D1A9], [0x1D1AE, 0x1D1EA], [0x1D200, 0x1D241], [0x1D245, 0x1D245],
    [0x1D300, 0x1D356], [0x1D6C1, 0x1D6C1], [0x1D6DB, 0x1D6DB], [0x1D6FB, 0x1D6FB],
    [0x1D715, 0x1D715], [0x1D735, 0x1D735], [0x1D74F, 0x1D74F], [0x1D76F, 0x1D76F],
    [0x1D789, 0x1D789], [0x1D7A9, 0x1D7A9], [0x1D7C3, 0x1D7C3], [0x1D800, 0x1D9FF],
    [0x1DA37, 0x1DA3A], [0x1DA6D, 0x1DA74], [0x1DA76, 0x1DA83], [0x1DA85, 0x1DA8B],
    [0x1E14F, 0x1E14F], [0x1E2FF, 0x1E2FF], [0x1E95E, 0x1E95F], [0x1ECAC, 0x1ECAC],
    [0x1ECB0, 0x1ECB0], [0x1ED2E, 0x1ED2E], [0x1EEF0, 0x1EEF1],
    [0x1F000, 0x1F02B], [0x1F030, 0x1F093], [0x1F0A0, 0x1F0AE], [0x1F0B1, 0x1F0BF],
    [0x1F0C1, 0x1F0CF], [0x1F0D1, 0x1F0F5], [0x1F10D, 0x1F1AD], [0x1F1E6, 0x1F202],
    [0x1F210, 0x1F23B], [0x1F240, 0x1F248], [0x1F250, 0x1F251], [0x1F260, 0x1F265],
    [0x1F300, 0x1F6D7], [0x1F6DC, 0x1F6EC], [0x1F6F0, 0x1F6FC], [0x1F700, 0x1F776],
    [0x1F77B, 0x1F7D9], [0x1F7E0, 0x1F7EB], [0x1F7F0, 0x1F7F0], [0x1F800, 0x1F80B],
    [0x1F810, 0x1F847], [0x1F850, 0x1F859], [0x1F860, 0x1F887], [0x1F890, 0x1F8AD],
    [0x1F8B0, 0x1F8B1], [0x1F900, 0x1FA53], [0x1FA60, 0x1FA6D], [0x1FA70, 0x1FA7C],
    [0x1FA80, 0x1FA88], [0x1FA90, 0x1FABD], [0x1FABF, 0x1FAC5], [0x1FACE, 0x1FADB],
    [0x1FAE0, 0x1FAE8], [0x1FAF0, 0x1FAF8], [0x1FB00, 0x1FB92], [0x1FB94, 0x1FBCA],
];

pub fn parseEntityCodepoint(entity_text: []const u8): u21? {
    if (entity_text.len < 4 || entity_text[0] != '&' || entity_text[1] != '#') return null;
    let cp: u32 = 0;
    if (entity_text[2] == 'x' || entity_text[2] == 'X') {
        for (ec of entity_text[3..]) {
            if (ec == ';') break;
            let digit: u32 = 0;
            if (ec >= '0' && ec <= '9') {
                digit = (ec - '0') as u32;
            } else if (ec >= 'a' && ec <= 'f') {
                digit = (ec - 'a' + 10) as u32;
            } else if (ec >= 'A' && ec <= 'F') {
                digit = (ec - 'A' + 10) as u32;
            }
            cp = cp *% 16 +% digit;
        }
    } else {
        for (ec of entity_text[2..]) {
            if (ec == ';') break;
            cp = cp *% 10 +% ((ec - '0') as u32);
        }
    }
    if (cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        cp = 0xFFFD;
    }
    return @intCast(cp);
}

pub fn decodeEntityToUtf8(entity_text: []const u8, out: *[8]u8): ([]const u8)? {
    if (cp := parseEntityCodepoint(entity_text)) {
        let buf4: [4]u8 = undefined;
        const len = encodeUtf8(cp, &buf4) as usize;
        @memcpy(out[0..len], buf4[0..len]);
        return out[0..len];
    }
    if (codepoints := lookup(entity_text)) {
        let buf4: [4]u8 = undefined;
        const len1 = encodeUtf8(codepoints[0], &buf4) as usize;
        @memcpy(out[0..len1], buf4[0..len1]);
        if (codepoints[1] != 0) {
            let tmp: [4]u8 = undefined;
            const len2 = encodeUtf8(codepoints[1], &tmp) as usize;
            @memcpy(out[len1 .. len1 + len2], tmp[0..len2]);
            return out[0 .. len1 + len2];
        }
        return out[0..len1];
    }
    return null;
}

pub fn generateSlug(
    text_buf: *OwnedBytes,
    slug_counts: *ManagedStringMap<u32>,
    allocator: std.mem.Allocator,
): []const u8 {
    if (text_buf.capacity() == 0) text_buf.alloc = allocator;
    if (slug_counts.capacity() == 0) slug_counts.alloc = allocator;
    const text_items = text_buf.items;
    let out_len: usize = 0;
    let prev_hyphen: bool = true;

    for (c of text_items) {
        if (c >= 'A' && c <= 'Z') {
            text_buf.items[out_len] = c + 32;
            out_len += 1;
            prev_hyphen = false;
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            text_buf.items[out_len] = c;
            out_len += 1;
            prev_hyphen = false;
        } else if (c == '-' || c == ' ') {
            if (!prev_hyphen) {
                text_buf.items[out_len] = '-';
                out_len += 1;
                prev_hyphen = true;
            }
        }
    }

    while (out_len > 0 && text_buf.items[out_len - 1] == '-') {
        out_len -= 1;
    }

    const base_slug = text_buf.items[0..out_len];

    if (existing := slug_counts.getPtr(base_slug)) {
        const count = unsafe { existing.* } + 1;
        unsafe { existing.* = count; }
        text_buf.len = out_len;
        text_buf.items = if (out_len == 0) text_buf.buf[0..0] else text_buf.buf[0..out_len];
        text_buf.appendByte('-') catch return base_slug;

        let dec_buf: [10]u8 = undefined;
        let v = count;
        let i: usize = dec_buf.len;
        while (v > 0) {
            i -= 1;
            dec_buf[i] = @intCast('0' + (v % 10));
            v /= 10;
        }
        text_buf.appendSlice(dec_buf[i..]) catch return base_slug;
        return text_buf.items;
    }

    slug_counts.put(base_slug, 0) catch return base_slug;
    return base_slug;
}

pub struct HeadingIdTracker {
    enabled: bool = false,
    in_heading: bool = false,
    text_buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    slug_counts: ManagedStringMap<u32> = ManagedStringMap<u32>.init(std.heap.page_allocator),

    pub static fn init(enabled: bool): HeadingIdTracker {
        return HeadingIdTracker{ enabled: enabled };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.text_buf.deinit();
        _.slug_counts.deinit();
    }

    pub fn enterHeading(*_) {
        if (_.enabled) _.in_heading = true;
    }

    pub fn trackText(*_, text_type: TextType, content: []const u8, allocator: std.mem.Allocator) {
        if (!_.in_heading) return;
        if (_.text_buf.capacity() == 0) _.text_buf.alloc = allocator;
        switch (text_type) {
            .null_char => _.text_buf.appendSlice("\xEF\xBF\xBD") catch {},
            .br, .softbr => _.text_buf.appendSlice(" ") catch {},
            .html => {},
            .entity => {
                let buf: [8]u8 = undefined;
                const decoded = decodeEntityToUtf8(content, &buf) ?? content;
                _.text_buf.appendSlice(decoded) catch {};
            },
            else => _.text_buf.appendSlice(content) catch {},
        }
    }

    pub fn leaveHeading(*_, allocator: std.mem.Allocator): ([]const u8)? {
        if (!_.enabled) return null;
        _.in_heading = false;
        return generateSlug(&_.text_buf, &_.slug_counts, allocator);
    }

    pub fn clearAfterHeading(*_) {
        _.text_buf.clearRetainingCapacity();
    }
}
