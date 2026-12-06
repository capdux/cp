// Source: npm/no-case@4.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 53 -> CP LOC: 357 (673.6%)

const std = @import("std");

/// Configuration options for `noCase` and `split`.
pub struct Options {
    /// Separate digits from adjacent letters when splitting words
    /// (mirrors `options.separateNumbers` in npm `no-case@4.0.0`).
    pub separateNumbers: bool = false,
    /// Custom delimiter between words in `noCaseWithDelimiter` (default `" "`).
    pub delimiter: []const u8 = " ",
    /// Locale hint (mirrors `options.locale` in npm `no-case@4.0.0`; empty uses default Unicode casing).
    pub locale: []const u8 = "",
}

/// Returns `true` if `cp` is a Unicode lowercase letter (`\p{Ll}` across ASCII, Latin-1,
/// Latin Extended-A, Greek, and Cyrillic).
pub fn isLowerCodepoint(cp: u21) -> bool {
    if (cp >= 'a' && cp <= 'z') {
        return true;
    }
    // Latin-1 Supplement lowercase: ß (0xDF) .. ö (0xF6), ø (0xF8) .. ÿ (0xFF)
    if ((cp >= 0x00DF && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FF)) {
        return true;
    }
    // Latin Extended-A alternating pairs
    if (cp >= 0x0100 && cp <= 0x017F) {
        if (cp <= 0x0137) {
            return (cp & 1) == 1;
        }
        if (cp >= 0x0139 && cp <= 0x0148) {
            return (cp & 1) == 0;
        }
        if (cp >= 0x014A && cp <= 0x0177) {
            return (cp & 1) == 1;
        }
        if (cp >= 0x0179 && cp <= 0x017E) {
            return (cp & 1) == 0;
        }
    }
    // Greek lowercase
    if (cp >= 0x03B1 && cp <= 0x03C9) {
        return true;
    }
    // Cyrillic lowercase
    if (cp >= 0x0430 && cp <= 0x044F) {
        return true;
    }
    return false;
}

/// Returns `true` if `cp` is a Unicode uppercase letter (`\p{Lu}` across ASCII, Latin-1,
/// Latin Extended-A, Greek, and Cyrillic).
pub fn isUpperCodepoint(cp: u21) -> bool {
    if (cp >= 'A' && cp <= 'Z') {
        return true;
    }
    // Latin-1 Supplement uppercase: À (0xC0) .. Ö (0xD6), Ø (0xD8) .. Þ (0xDE)
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) {
        return true;
    }
    // Latin Extended-A alternating pairs
    if (cp >= 0x0100 && cp <= 0x017F) {
        if (cp <= 0x0137) {
            return (cp & 1) == 0;
        }
        if (cp >= 0x0139 && cp <= 0x0148) {
            return (cp & 1) == 1;
        }
        if (cp >= 0x014A && cp <= 0x0177) {
            return (cp & 1) == 0;
        }
        if (cp == 0x0178) {
            return true;
        }
        if (cp >= 0x0179 && cp <= 0x017E) {
            return (cp & 1) == 1;
        }
    }
    // Greek uppercase
    if (cp >= 0x0391 && cp <= 0x03A9) {
        return true;
    }
    // Cyrillic uppercase
    if (cp >= 0x0410 && cp <= 0x042F) {
        return true;
    }
    return false;
}

/// Returns `true` if `cp` is an ASCII decimal digit (`0`..`9`).
pub fn isDigitCodepoint(cp: u21) -> bool {
    return cp >= '0' && cp <= '9';
}

/// Returns `true` if `cp` is a Unicode letter (`\p{L}`).
pub fn isLetterCodepoint(cp: u21) -> bool {
    if (isLowerCodepoint(cp) || isUpperCodepoint(cp)) {
        return true;
    }
    // CJK Unified Ideographs, Hiragana, Katakana, Hangul Syllables
    if (cp >= 0x3040 && cp <= 0x30FF) {
        return true;
    }
    if (cp >= 0x4E00 && cp <= 0x9FFF) {
        return true;
    }
    if (cp >= 0xAC00 && cp <= 0xD7A3) {
        return true;
    }
    return false;
}

/// Returns `true` if `cp` is a word character (`\p{L}` or `\d`).
pub fn isWordCodepoint(cp: u21) -> bool {
    return isLetterCodepoint(cp) || isDigitCodepoint(cp);
}

/// Lowercases a single Unicode codepoint.
pub fn toLowerCodepoint(cp: u21) -> u21 {
    if (cp >= 'A' && cp <= 'Z') {
        return cp + 32;
    }
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) {
        return cp + 32;
    }
    if (cp >= 0x0100 && cp <= 0x0136 && (cp & 1) == 0) {
        return cp + 1;
    }
    if (cp >= 0x0139 && cp <= 0x0147 && (cp & 1) == 1) {
        return cp + 1;
    }
    if (cp >= 0x014A && cp <= 0x0176 && (cp & 1) == 0) {
        return cp + 1;
    }
    if (cp == 0x0178) {
        return 0x00FF;
    }
    if (cp >= 0x0179 && cp <= 0x017D && (cp & 1) == 1) {
        return cp + 1;
    }
    if (cp >= 0x0391 && cp <= 0x03A9) {
        return cp + 32;
    }
    if (cp >= 0x0410 && cp <= 0x042F) {
        return cp + 32;
    }
    return cp;
}

/// Uppercases a single Unicode codepoint.
pub fn toUpperCodepoint(cp: u21) -> u21 {
    if (cp >= 'a' && cp <= 'z') {
        return cp - 32;
    }
    if ((cp >= 0x00E0 && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FE)) {
        return cp - 32;
    }
    if (cp == 0x00FF) {
        return 0x0178;
    }
    if (cp >= 0x0101 && cp <= 0x0137 && (cp & 1) == 1) {
        return cp - 1;
    }
    if (cp >= 0x013A && cp <= 0x0148 && (cp & 1) == 0) {
        return cp - 1;
    }
    if (cp >= 0x014B && cp <= 0x0177 && (cp & 1) == 1) {
        return cp - 1;
    }
    if (cp >= 0x017A && cp <= 0x017E && (cp & 1) == 0) {
        return cp - 1;
    }
    if (cp >= 0x03B1 && cp <= 0x03C9) {
        return cp - 32;
    }
    if (cp >= 0x0430 && cp <= 0x044F) {
        return cp - 32;
    }
    return cp;
}

fn decodeCodepoints(allocator: std.mem.Allocator, input: []const u8) -> ![]u21 {
    let cps: std.ArrayListUnmanaged(u21) = .{};
    errdefer cps.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(input[i]) catch 1;
        if (i + seq_len <= input.len) {
            const cp = std.unicode.utf8Decode(input[i..i + seq_len]) catch @as(u21, input[i]);
            try cps.append(allocator, cp);
            i += seq_len;
        } else {
            try cps.append(allocator, @as(u21, input[i]));
            i += 1;
        }
    }
    return try cps.toOwnedSlice(allocator);
}

fn encodeCodepoint(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21) -> !void {
    let buf: [4]u8 = [0; 4];
    const n = std.unicode.utf8Encode(cp, &buf) catch {
        try out.append(allocator, '?');
        return;
    };
    try out.appendSlice(allocator, buf[0..n]);
}

/// Convert a UTF-8 string to lowercase (mirrors `toLower` in npm `no-case@4.0.0`).
pub fn toLower(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    const cps = try decodeCodepoints(allocator, input);
    defer allocator.free(cps);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < cps.len) {
        try encodeCodepoint(allocator, &out, toLowerCodepoint(cps[i]));
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Convert a UTF-8 string to uppercase (mirrors `toUpper` in npm `no-case@4.0.0`).
pub fn toUpper(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    const cps = try decodeCodepoints(allocator, input);
    defer allocator.free(cps);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < cps.len) {
        try encodeCodepoint(allocator, &out, toUpperCodepoint(cps[i]));
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Split any cased input string (camelCase, PascalCase, snake_case, kebab-case,
/// CONSTANT_CASE, dot.case, path/case, acronyms like `XMLHttpRequest`) into an array of words.
///
/// Mirrors `split(input, options)` in npm `no-case@4.0.0`:
/// - `SPLIT_LOWER_UPPER_RE`: `([\p{Ll}\d])(\p{Lu})`
/// - `SPLIT_UPPER_UPPER_RE`: `(\p{Lu})([\p{Lu}][\p{Ll}])`
/// - `SPLIT_NUMBER_LOWER_RE`: `(\d)(\p{Ll})` (when `options.separateNumbers == true`)
/// - `SPLIT_LETTER_NUMBER_RE`: `(\p{L})(\d)` (when `options.separateNumbers == true`)
/// - `DEFAULT_STRIP_REGEXP`: `[^\p{L}\d]+`
pub fn split(allocator: std.mem.Allocator, input: []const u8, options: Options) -> ![][]u8 {
    const cps = try decodeCodepoints(allocator, input);
    defer allocator.free(cps);

    let words: std.ArrayListUnmanaged([]u8) = .{};
    errdefer {
        let k: usize = 0;
        while (k < words.items.len) {
            allocator.free(words.items[k]);
            k += 1;
        }
        words.deinit(allocator);
    }

    let current: std.ArrayListUnmanaged(u8) = .{};
    defer current.deinit(allocator);

    let i: usize = 0;
    while (i < cps.len) {
        const cp = cps[i];
        if (!isWordCodepoint(cp)) {
            if (current.items.len > 0) {
                try words.append(allocator, try current.toOwnedSlice(allocator));
            }
            i += 1;
            continue;
        }

        if (current.items.len > 0 && i > 0) {
            const prev = cps[i - 1];
            let boundary = false;

            // SPLIT_LOWER_UPPER_RE: ([\p{Ll}\d])(\p{Lu})
            if ((isLowerCodepoint(prev) || isDigitCodepoint(prev)) && isUpperCodepoint(cp)) {
                boundary = true;
            }
            // SPLIT_UPPER_UPPER_RE: (\p{Lu})([\p{Lu}][\p{Ll}])
            if (!boundary && isUpperCodepoint(prev) && isUpperCodepoint(cp) && (i + 1 < cps.len) && isLowerCodepoint(cps[i + 1])) {
                boundary = true;
            }
            // Optional number/letter boundaries when separateNumbers is enabled
            if (!boundary && options.separateNumbers) {
                // SPLIT_NUMBER_LOWER_RE: (\d)(\p{Ll})
                if (isDigitCodepoint(prev) && isLowerCodepoint(cp)) {
                    boundary = true;
                }
                // SPLIT_LETTER_NUMBER_RE: (\p{L})(\d)
                if (isLetterCodepoint(prev) && isDigitCodepoint(cp)) {
                    boundary = true;
                }
            }

            if (boundary) {
                try words.append(allocator, try current.toOwnedSlice(allocator));
            }
        }

        try encodeCodepoint(allocator, &current, cp);
        i += 1;
    }

    if (current.items.len > 0) {
        try words.append(allocator, try current.toOwnedSlice(allocator));
    }

    return try words.toOwnedSlice(allocator);
}

/// Free a slice of words returned by `split`.
pub fn freeWords(allocator: std.mem.Allocator, words: [][]u8) {
    let i: usize = 0;
    while (i < words.len) {
        allocator.free(words[i]);
        i += 1;
    }
    allocator.free(words);
}

/// Convert any string into a lower-case string joined by `options.delimiter` (defaults to `" "`).
///
/// Mirrors `noCase(input, options)` in npm `no-case@4.0.0`.
pub fn noCase(allocator: std.mem.Allocator, input: []const u8, options: Options) -> ![]u8 {
    const words = try split(allocator, input, options);
    defer freeWords(allocator, words);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < words.len) {
        if (i > 0) {
            try out.appendSlice(allocator, options.delimiter);
        }
        const lowered = try toLower(allocator, words[i]);
        defer allocator.free(lowered);
        try out.appendSlice(allocator, lowered);
        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}

/// Convenience helper equivalent to `noCase` with an explicit delimiter (e.g. `"-"`, `"_"`, `"."`).
pub fn noCaseWithDelimiter(allocator: std.mem.Allocator, input: []const u8, delimiter: []const u8, options: Options) -> ![]u8 {
    return noCase(allocator, input, Options{
        .delimiter = delimiter,
        .locale = options.locale,
        .separate_numbers = options.separate_numbers,
        .prefix_characters = options.prefix_characters,
        .suffix_characters = options.suffix_characters,
    });
}
