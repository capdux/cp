// Source: npm/lodash.snakecase@4.1.1 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 435 -> CP LOC: 403 (92.6%)
const std = @import("std");
import { isAlpha, isDigit, isAlnum, toLowerByte } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";

/// Used as references for various `Number` constants.
pub const INFINITY: f64 = std.math.inf(f64);
pub const SYMBOL_TAG: []const u8 = "[object Symbol]";

/// Character classification matching lodash's `reUnicodeWord` character classes.
pub enum CharClass {
    break_char,
    upper,
    lower,
    digit,
    misc,
    emoji,
}

/// Returns true if `cp` is a combining diacritical mark or combining mark for symbols
/// (`\u0300-\u036f`, `\ufe20-\ufe23`, `\u20d0-\u20f0`).
pub fn isComboMark(cp: u32): bool {
    return (cp >= 0x0300 && cp <= 0x036F) ||
        (cp >= 0xFE20 && cp <= 0xFE23) ||
        (cp >= 0x20D0 && cp <= 0x20F0);
}

/// Returns true if `cp` is an ASCII apostrophe (`'`) or Unicode right single quotation mark (`\u2019`).
pub fn isApostrophe(cp: u32): bool {
    return cp == 0x27 || cp == 0x2019;
}

/// Returns true if `cp` is a Unicode whitespace character in lodash's `rsSpaceRange`.
pub fn isUnicodeSpace(cp: u32): bool {
    return switch (cp) {
        0x20, 0x09, 0x0B, 0x0C, 0x0A, 0x0D,
        0xA0, 0xFEFF, 0x2028, 0x2029, 0x1680, 0x180E,
        0x202F, 0x205F, 0x3000,
        => true,
        else => (cp >= 0x2000 && cp <= 0x200A),
    };
}

/// Returns true if `cp` is in lodash's `rsBreakRange` (math ops, non-chars, punctuation, space).
pub fn isBreakCodepoint(cp: u32): bool {
    if (isUnicodeSpace(cp)) return true;
    if (cp <= 0x2F) return true;
    if (cp >= 0x3A && cp <= 0x40) return true;
    if (cp >= 0x5B && cp <= 0x60) return true;
    if (cp >= 0x7B && cp <= 0xBF) return true;
    if (cp == 0xD7 || cp == 0xF7) return true;
    if (cp >= 0x2000 && cp <= 0x206F) return true;
    return false;
}

/// Returns true if `cp` is in lodash's `rsUpperRange` (`A-Z`, `\xc0-\xd6`, `\xd8-\xde`).
pub fn isUpperCodepoint(cp: u32): bool {
    return (cp >= 'A' && cp <= 'Z') ||
        (cp >= 0xC0 && cp <= 0xD6) ||
        (cp >= 0xD8 && cp <= 0xDE);
}

/// Returns true if `cp` is in lodash's `rsLowerRange` (`a-z`, `\xdf-\xf6`, `\xf8-\xff`).
pub fn isLowerCodepoint(cp: u32): bool {
    return (cp >= 'a' && cp <= 'z') ||
        (cp >= 0xDF && cp <= 0xF6) ||
        (cp >= 0xF8 && cp <= 0xFF);
}

/// Returns true if `cp` is a dingbat or astral emoji codepoint.
pub fn isEmojiCodepoint(cp: u32): bool {
    return (cp >= 0x2700 && cp <= 0x27BF) || (cp >= 0x10000);
}

/// Returns true if `cp` is a variation selector (`\ufe0e`, `\ufe0f`), ZWJ (`\u200d`), or Fitzpatrick modifier.
pub fn isEmojiExtend(cp: u32): bool {
    return cp == 0xFE0E || cp == 0xFE0F || cp == 0x200D ||
        (cp >= 0x1F3FB && cp <= 0x1F3FF) || isComboMark(cp);
}

/// Classifies a Unicode scalar value according to lodash's `reUnicodeWord` character groups.
pub fn classifyCodepoint(cp: u32): CharClass {
    if (isBreakCodepoint(cp)) return CharClass.break_char;
    if (cp >= '0' && cp <= '9') return CharClass.digit;
    if (isUpperCodepoint(cp)) return CharClass.upper;
    if (isLowerCodepoint(cp)) return CharClass.lower;
    if (isEmojiCodepoint(cp)) return CharClass.emoji;
    return CharClass.misc;
}

/// Maps Latin-1 Supplement and Latin Extended-A Unicode codepoints to basic Latin letters,
/// matching lodash's `deburredLetters` lookup table in `lodash.snakecase@4.1.1`.
pub fn deburrLetter(cp: u32): ([]const u8)? {
    return switch (cp) {
        // Latin-1 Supplement block
        0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5 => "A",
        0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5 => "a",
        0xC7 => "C",
        0xE7 => "c",
        0xD0 => "D",
        0xF0 => "d",
        0xC8, 0xC9, 0xCA, 0xCB => "E",
        0xE8, 0xE9, 0xEA, 0xEB => "e",
        0xCC, 0xCD, 0xCE, 0xCF => "I",
        0xEC, 0xED, 0xEE, 0xEF => "i",
        0xD1 => "N",
        0xF1 => "n",
        0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD8 => "O",
        0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF8 => "o",
        0xD9, 0xDA, 0xDB, 0xDC => "U",
        0xF9, 0xFA, 0xFB, 0xFC => "u",
        0xDD => "Y",
        0xFD, 0xFF => "y",
        0xC6 => "Ae",
        0xE6 => "ae",
        0xDE => "Th",
        0xFE => "th",
        0xDF => "ss",
        // Latin Extended-A block
        0x0100, 0x0102, 0x0104 => "A",
        0x0101, 0x0103, 0x0105 => "a",
        0x0106, 0x0108, 0x010A, 0x010C => "C",
        0x0107, 0x0109, 0x010B, 0x010D => "c",
        0x010E, 0x0110 => "D",
        0x010F, 0x0111 => "d",
        0x0112, 0x0114, 0x0116, 0x0118, 0x011A => "E",
        0x0113, 0x0115, 0x0117, 0x0119, 0x011B => "e",
        0x011C, 0x011E, 0x0120, 0x0122 => "G",
        0x011D, 0x011F, 0x0121, 0x0123 => "g",
        0x0124, 0x0126 => "H",
        0x0125, 0x0127 => "h",
        0x0128, 0x012A, 0x012C, 0x012E, 0x0130 => "I",
        0x0129, 0x012B, 0x012D, 0x012F, 0x0131 => "i",
        0x0134 => "J",
        0x0135 => "j",
        0x0136 => "K",
        0x0137, 0x0138 => "k",
        0x0139, 0x013B, 0x013D, 0x013F, 0x0141 => "L",
        0x013A, 0x013C, 0x013E, 0x0140, 0x0142 => "l",
        0x0143, 0x0145, 0x0147, 0x014A => "N",
        0x0144, 0x0146, 0x0148, 0x014B => "n",
        0x014C, 0x014E, 0x0150 => "O",
        0x014D, 0x014F, 0x0151 => "o",
        0x0154, 0x0156, 0x0158 => "R",
        0x0155, 0x0157, 0x0159 => "r",
        0x015A, 0x015C, 0x015E, 0x0160 => "S",
        0x015B, 0x015D, 0x015F, 0x0161 => "s",
        0x0162, 0x0164, 0x0166 => "T",
        0x0163, 0x0165, 0x0167 => "t",
        0x0168, 0x016A, 0x016C, 0x016E, 0x0170, 0x0172 => "U",
        0x0169, 0x016B, 0x016D, 0x016F, 0x0171, 0x0173 => "u",
        0x0174 => "W",
        0x0175 => "w",
        0x0176, 0x0178 => "Y",
        0x0177 => "y",
        0x0179, 0x017B, 0x017D => "Z",
        0x017A, 0x017C, 0x017E => "z",
        0x0132 => "IJ",
        0x0133 => "ij",
        0x0152 => "Oe",
        0x0153 => "oe",
        0x0149 => "'n",
        0x017F => "ss",
        else => null,
    };
}

/// Deburrs `input` by converting Latin-1 Supplement and Latin Extended-A letters to
/// basic Latin letters and removing combining diacritical marks.
pub fn deburr(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, input.len);

    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b < 0x80) {
            try out.append(allocator, b);
            i += 1;
            continue;
        }
        const decoded = decodeCodepoint(input, i);
        const step: usize = if (decoded.len > 0) decoded.len else 1;
        if (decoded.valid) {
            if (isComboMark(decoded.codepoint)) {
                i += step;
                continue;
            }
            if (mapped := deburrLetter(decoded.codepoint)) {
                try out.appendSlice(allocator, mapped);
                i += step;
                continue;
            }
        }
        try out.appendSlice(allocator, input[i .. i + step]);
        i += step;
    }
    return try out.toOwnedSlice(allocator);
}

/// Removes ASCII apostrophes (`'`) and Unicode right single quotation marks (`\u2019`).
pub fn stripApostrophes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\'') {
            i += 1;
            continue;
        }
        if (input[i] == 0xE2 && i + 2 < input.len && input[i + 1] == 0x80 && input[i + 2] == 0x99) {
            i += 3;
            continue;
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Checks if `input` contains a compound or Unicode word needing `unicodeWords`
/// (equivalent to `/[a-z][A-Z]|[A-Z]{2,}[a-z]|[0-9][a-zA-Z]|[a-zA-Z][0-9]|[^a-zA-Z0-9 ]/`).
pub fn hasUnicodeWord(input: []const u8): bool {
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const c = input[i];
        if (!isAlnum(c) && c != ' ') return true;
        if (i + 1 < input.len) {
            const next = input[i + 1];
            const c_lower = (c >= 'a' && c <= 'z');
            const c_upper = (c >= 'A' && c <= 'Z');
            const c_digit = isDigit(c);
            const n_lower = (next >= 'a' && next <= 'z');
            const n_upper = (next >= 'A' && next <= 'Z');
            const n_digit = isDigit(next);
            if (c_lower && n_upper) return true;
            if (c_digit && isAlpha(next)) return true;
            if (isAlpha(c) && n_digit) return true;
            if (c_upper && n_upper && i + 2 < input.len) {
                const third = input[i + 2];
                if (third >= 'a' && third <= 'z') return true;
            }
        }
    }
    return false;
}

/// Splits an ASCII `input` string into an array of alphanumeric words (`asciiWords`).
pub fn asciiWords(allocator: std.mem.Allocator, input: []const u8): ![][]const u8 {
    let list: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer list.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        while (i < input.len && !isAlnum(input[i])) : (i += 1) {}
        const start = i;
        while (i < input.len && isAlnum(input[i])) : (i += 1) {}
        if (i > start) {
            try list.append(allocator, input[start..i]);
        }
    }
    return try list.toOwnedSlice(allocator);
}

/// Decoded codepoint token used by `unicodeWords`.
struct CpToken {
    cp: u32,
    start: usize,
    end: usize,
    cls: CharClass,
}

fn tokenizeCodepoints(allocator: std.mem.Allocator, input: []const u8): ![]CpToken {
    let tokens: std.ArrayListUnmanaged(CpToken) = .empty;
    errdefer tokens.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const decoded = decodeCodepoint(input, i);
        const step: usize = if (decoded.len > 0) decoded.len else 1;
        try tokens.append(allocator, CpToken {
            cp: decoded.codepoint,
            start: i,
            end: i + step,
            cls: classifyCodepoint(decoded.codepoint),
        });
        i += step;
    }
    return try tokens.toOwnedSlice(allocator);
}

/// Splits a Unicode / camelCase / compound `input` string into words (`unicodeWords`).
pub fn unicodeWords(allocator: std.mem.Allocator, input: []const u8): ![][]const u8 {
    const tokens = try tokenizeCodepoints(allocator, input);
    defer allocator.free(tokens);

    let list: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer list.deinit(allocator);

    let i: usize = 0;
    const n = tokens.len;
    while (i < n) {
        const cls = tokens[i].cls;
        if (cls == CharClass.break_char) {
            i += 1;
            continue;
        }
        const word_start = tokens[i].start;

        if (cls == CharClass.digit) {
            while (i < n && tokens[i].cls == CharClass.digit) : (i += 1) {}
            try list.append(allocator, input[word_start..tokens[i - 1].end]);
            continue;
        }

        if (cls == CharClass.emoji) {
            i += 1;
            while (i < n && (isEmojiExtend(tokens[i].cp) ||
                (i > 0 && tokens[i - 1].cp == 0x200D && tokens[i].cls != CharClass.break_char))) : (i += 1)
            {}
            try list.append(allocator, input[word_start..tokens[i - 1].end]);
            continue;
        }

        if (cls == CharClass.upper) {
            // Check if followed by lower (TitleCase word like "Foo")
            if (i + 1 < n && tokens[i + 1].cls == CharClass.lower) {
                i += 1;
                while (i < n && (tokens[i].cls == CharClass.lower || tokens[i].cls == CharClass.misc)) : (i += 1) {}
                try list.append(allocator, input[word_start..tokens[i - 1].end]);
                continue;
            }
            // Run of upper/misc letters (acronym like "XML" in "XMLHttp" or "FOO")
            i += 1;
            while (i < n && (tokens[i].cls == CharClass.upper || tokens[i].cls == CharClass.misc)) {
                // Stop before the last Upper if it starts a TitleCase word (e.g. "XML" | "Http")
                if (tokens[i].cls == CharClass.upper && i + 1 < n && tokens[i + 1].cls == CharClass.lower) {
                    break;
                }
                i += 1;
            }
            try list.append(allocator, input[word_start..tokens[i - 1].end]);
            continue;
        }

        // Lowercase or misc word
        while (i < n && (tokens[i].cls == CharClass.lower || tokens[i].cls == CharClass.misc)) : (i += 1) {}
        try list.append(allocator, input[word_start..tokens[i - 1].end]);
    }
    return try list.toOwnedSlice(allocator);
}

/// Splits `input` into an array of its words (matching `_.words(string)`).
pub fn words(allocator: std.mem.Allocator, input: []const u8): ![][]const u8 {
    if (input.len == 0) {
        return try allocator.alloc([]const u8, 0);
    }
    if (hasUnicodeWord(input)) {
        return try unicodeWords(allocator, input);
    }
    return try asciiWords(allocator, input);
}

/// Converts `input` to snake case (matching `lodash.snakecase@4.1.1`).
///
/// Examples:
/// - `snakeCase(alloc, "Foo Bar")` => `"foo_bar"`
/// - `snakeCase(alloc, "fooBar")` => `"foo_bar"`
/// - `snakeCase(alloc, "--FOO-BAR--")` => `"foo_bar"`
/// - `snakeCase(alloc, "déjà vu")` => `"deja_vu"`
pub fn snakeCase(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    if (input.len == 0) {
        return try allocator.dupe(u8, "");
    }
    const deburred = try deburr(allocator, input);
    defer allocator.free(deburred);

    const cleaned = try stripApostrophes(allocator, deburred);
    defer allocator.free(cleaned);

    const word_list = try words(allocator, cleaned);
    defer allocator.free(word_list);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    for (idx of 0..word_list.len) {
        if (idx > 0) {
            try out.append(allocator, '_');
        }
        const w = word_list[idx];
        for (j of 0..w.len) {
            try out.append(allocator, toLowerByte(w[j]));
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Converts an optional string to snake case (`null` returns `""`, matching `_.snakeCase(null)`).
pub fn snakeCaseOptional(allocator: std.mem.Allocator, input: ([]const u8)?): ![]u8 {
    const s = input orelse return try allocator.dupe(u8, "");
    return try snakeCase(allocator, s);
}
