// Source: npm/lower-case@3.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 53 -> CP LOC: 276 (520.8%)

// Source: ftp://ftp.unicode.org/Public/UCD/latest/ucd/SpecialCasing.txt
// Supports `lowerCase(str)` and `localeLowerCase(str, locale)` for locales:
// - `tr` (Turkish): U+0130 (İ) -> i, U+0049 U+0307 (İ) -> i, U+0049 (I) -> ı (U+0131)
// - `az` (Azerbaijani): U+0130 (İ) -> i
// - `lt` (Lithuanian): I -> i̇, J -> j̇, Į -> į̇, Ì -> i̇̀, Í -> i̇́, Ĩ -> i̇̃

const std = @import("std");

/// Locale identifier enum matching upstream `SUPPORTED_LOCALE` keys.
pub enum SupportedLocale {
    tr,
    az,
    lt,
}

/// ASCII case-insensitive equality check for short locale codes.
fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') {
            ca += 32;
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb += 32;
        }
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

/// Resolve a locale string (case-insensitively, e.g. `"tr"`, `"TR"`, `"az"`, `"lt"`)
/// into a `SupportedLocale`, or `null` if no special-casing table applies.
pub fn resolveLocale(locale: []const u8): SupportedLocale? {
    if (eqlIgnoreCaseAscii(locale, "tr")) {
        return SupportedLocale.tr;
    }
    if (eqlIgnoreCaseAscii(locale, "az")) {
        return SupportedLocale.az;
    }
    if (eqlIgnoreCaseAscii(locale, "lt")) {
        return SupportedLocale.lt;
    }
    return null;
}

/// Returns true if `locale` has special casing rules in `SUPPORTED_LOCALE`.
pub fn isSupportedLocale(locale: []const u8): bool {
    return resolveLocale(locale) != null;
}

/// Map a Unicode scalar value to its standard lowercase codepoint.
/// Covers ASCII, Latin-1 Supplement, Latin Extended-A, Greek, and Cyrillic.
pub fn toLowerCodepoint(cp: u21): u21 {
    // ASCII A-Z
    if (cp >= 'A' && cp <= 'Z') {
        return cp + 32;
    }
    // Latin-1 Supplement: À-Ö (0xC0..0xD6), Ø-Þ (0xD8..0xDE)
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) {
        return cp + 32;
    }
    // Latin Extended-A alternating pairs: 0x0100..0x012E (even -> +1)
    if (cp >= 0x0100 && cp <= 0x012E && (cp & 1) == 0) {
        return cp + 1;
    }
    // U+0130 (İ) -> 'i' in default lowerCase
    if (cp == 0x0130) {
        return 'i';
    }
    // Latin Extended-A: 0x0132..0x0136 (even -> +1)
    if (cp >= 0x0132 && cp <= 0x0136 && (cp & 1) == 0) {
        return cp + 1;
    }
    // Latin Extended-A: 0x0139..0x0147 (odd -> +1)
    if (cp >= 0x0139 && cp <= 0x0147 && (cp & 1) == 1) {
        return cp + 1;
    }
    // Latin Extended-A: 0x014A..0x0176 (even -> +1)
    if (cp >= 0x014A && cp <= 0x0176 && (cp & 1) == 0) {
        return cp + 1;
    }
    // Ÿ (0x0178) -> ÿ (0x00FF)
    if (cp == 0x0178) {
        return 0x00FF;
    }
    // Latin Extended-A: 0x0179..0x017D (odd -> +1)
    if (cp >= 0x0179 && cp <= 0x017D && (cp & 1) == 1) {
        return cp + 1;
    }
    // Greek uppercase: Α-Ρ (0x0391..0x03A1), Σ-Ω (0x03A3..0x03AB)
    if ((cp >= 0x0391 && cp <= 0x03A1) || (cp >= 0x03A3 && cp <= 0x03AB)) {
        return cp + 32;
    }
    // Cyrillic uppercase: А-Я (0x0410..0x042F)
    if (cp >= 0x0410 && cp <= 0x042F) {
        return cp + 32;
    }
    // Cyrillic extensions: Ѐ-Џ (0x0400..0x040F)
    if (cp >= 0x0400 && cp <= 0x040F) {
        return cp + 80;
    }
    return cp;
}

/// Append a single Unicode codepoint encoded as UTF-8 to `out`.
fn appendCodepoint(allocator: std.mem.Allocator, out: *std.ArrayList(u8), cp: u21): !void {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &buf) catch 0;
    if (n > 0) {
        try out.appendSlice(allocator, buf[0..n]);
    }
}

/// Lower case as a function.
/// Allocates and returns the lower-cased UTF-8 string.
pub fn lowerCase(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, str.len);

    let i: usize = 0;
    while (i < str.len) {
        const b = str[i];
        if (b < 0x80) {
            if (b >= 'A' && b <= 'Z') {
                try out.append(allocator, b + 32);
            } else {
                try out.append(allocator, b);
            }
            i += 1;
        } else {
            const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 1;
            if (i + seq_len <= str.len) {
                const cp = std.unicode.utf8Decode(str[i .. i + seq_len]) catch {
                    try out.append(allocator, b);
                    i += 1;
                    continue;
                };
                try appendCodepoint(allocator, &out, toLowerCodepoint(cp));
                i += seq_len;
            } else {
                try out.append(allocator, b);
                i += 1;
            }
        }
    }

    return out.toOwnedSlice(allocator);
}

/// Zero-allocation ASCII lower-case into a caller-provided buffer.
/// Returns the number of bytes written.
pub fn lowerCaseBuf(str: []const u8, out: []u8): usize {
    const n = if (str.len < out.len) str.len else out.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const b = str[i];
        out[i] = if (b >= 'A' && b <= 'Z') b + 32 else b;
    }
    return n;
}

/// Localized lower case.
/// Applies Unicode SpecialCasing replacements for `tr`, `az`, and `lt`,
/// then delegates remaining characters to `lowerCase`.
pub fn localeLowerCase(allocator: std.mem.Allocator, str: []const u8, locale: []const u8): ![]u8 {
    const maybe_lang = resolveLocale(locale);
    if (maybe_lang == null) {
        return lowerCase(allocator, str);
    }
    const lang = maybe_lang.?;

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, str.len);

    let i: usize = 0;
    while (i < str.len) {
        const b = str[i];
        if (lang == SupportedLocale.tr) {
            // U+0130 (İ: 0xC4 0xB0) -> 'i'
            if (b == 0xC4 && i + 1 < str.len && str[i + 1] == 0xB0) {
                try out.append(allocator, 'i');
                i += 2;
                continue;
            }
            // U+0049 U+0307 (I + combining dot above: 0x49 0xCC 0x87) -> 'i'
            if (b == 'I' && i + 2 < str.len && str[i + 1] == 0xCC && str[i + 2] == 0x87) {
                try out.append(allocator, 'i');
                i += 3;
                continue;
            }
            // U+0049 (I) -> U+0131 (ı: 0xC4 0xB1)
            if (b == 'I') {
                try out.appendSlice(allocator, "\xC4\xB1");
                i += 1;
                continue;
            }
        } else if (lang == SupportedLocale.az) {
            // Upstream `az` regexp: /\u0130/g -> 'i'
            if (b == 0xC4 && i + 1 < str.len && str[i + 1] == 0xB0) {
                try out.append(allocator, 'i');
                i += 2;
                continue;
            }
        } else if (lang == SupportedLocale.lt) {
            // I -> i + U+0307
            if (b == 'I') {
                try out.appendSlice(allocator, "i\xCC\x87");
                i += 1;
                continue;
            }
            // J -> j + U+0307
            if (b == 'J') {
                try out.appendSlice(allocator, "j\xCC\x87");
                i += 1;
                continue;
            }
            // Į (U+012E: 0xC4 0xAE) -> į (0xC4 0xAF) + U+0307
            if (b == 0xC4 && i + 1 < str.len && str[i + 1] == 0xAE) {
                try out.appendSlice(allocator, "\xC4\xAF\xCC\x87");
                i += 2;
                continue;
            }
            // Ì (U+00CC: 0xC3 0x8C) -> i + U+0307 + U+0300
            if (b == 0xC3 && i + 1 < str.len && str[i + 1] == 0x8C) {
                try out.appendSlice(allocator, "i\xCC\x87\xCC\x80");
                i += 2;
                continue;
            }
            // Í (U+00CD: 0xC3 0x8D) -> i + U+0307 + U+0301
            if (b == 0xC3 && i + 1 < str.len && str[i + 1] == 0x8D) {
                try out.appendSlice(allocator, "i\xCC\x87\xCC\x81");
                i += 2;
                continue;
            }
            // Ĩ (U+0128: 0xC4 0xA8) -> i + U+0307 + U+0303
            if (b == 0xC4 && i + 1 < str.len && str[i + 1] == 0xA8) {
                try out.appendSlice(allocator, "i\xCC\x87\xCC\x83");
                i += 2;
                continue;
            }
        }

        // Standard lowercasing for non-special characters
        if (b < 0x80) {
            try out.append(allocator, if (b >= 'A' && b <= 'Z') b + 32 else b);
            i += 1;
        } else {
            const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 1;
            if (i + seq_len <= str.len) {
                const cp = std.unicode.utf8Decode(str[i .. i + seq_len]) catch {
                    try out.append(allocator, b);
                    i += 1;
                    continue;
                };
                try appendCodepoint(allocator, &out, toLowerCodepoint(cp));
                i += seq_len;
            } else {
                try out.append(allocator, b);
                i += 1;
            }
        }
    }

    return out.toOwnedSlice(allocator);
}
