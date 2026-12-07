// Source: npm/snake-case@4.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 5 -> CP LOC: 333 (6660.0%)

const std = @import("std");

/// Configuration options for `snakeCase`, `split`, and `toLower`.
/// Mirrors `Options` re-exported from `no-case@4.0.0` in `snake-case@4.0.0`.
pub struct Options {
    /// Separate digits from adjacent letters when splitting words
    /// (e.g. `"foo2bar"` -> `"foo_2_bar"` when `true`, `"foo2bar"` -> `"foo2bar"` when `false`).
    pub separateNumbers: bool = false,
    /// Optional delimiter override (defaults to `"_"` for `snakeCase`).
    pub delimiter: []const u8 = "_",
    /// Optional locale hint for lowercasing (e.g. `"tr"`, `"az"`, `"lt"`, or `""` for default).
    pub locale: []const u8 = "",
    /// Characters preserved as a leading prefix before the transformed string.
    pub prefixCharacters: []const u8 = "",
    /// Characters preserved as a trailing suffix after the transformed string.
    pub suffixCharacters: []const u8 = "",
}

/// Returns `true` if `cp` is a Unicode lowercase letter (`\p{Ll}`).
pub fn isLowerCodepoint(cp: u21) -> bool {
    if (cp >= 'a' && cp <= 'z') {
        return true;
    }
    if ((cp >= 0x00DF && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FF)) {
        return true;
    }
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
    if (cp >= 0x03B1 && cp <= 0x03C9) {
        return true;
    }
    if (cp >= 0x0430 && cp <= 0x044F) {
        return true;
    }
    return false;
}

/// Returns `true` if `cp` is a Unicode uppercase letter (`\p{Lu}`).
pub fn isUpperCodepoint(cp: u21) -> bool {
    if (cp >= 'A' && cp <= 'Z') {
        return true;
    }
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) {
        return true;
    }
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
    if (cp >= 0x0391 && cp <= 0x03A9) {
        return true;
    }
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

/// Lowercases a single Unicode codepoint, respecting Turkish/Azerbaijani dotted-I when requested.
pub fn toLowerCodepoint(cp: u21, locale: []const u8) -> u21 {
    const is_tr = std.ascii.eqlIgnoreCase(locale, "tr") || std.ascii.eqlIgnoreCase(locale, "az");
    if (is_tr) {
        if (cp == 'I') {
            return 0x0131; // Latin small letter dotless i (ı)
        }
        if (cp == 0x0130) {
            return 'i'; // Latin capital letter I with dot above (İ)
        }
    }
    if (cp >= 'A' && cp <= 'Z') {
        return cp + 32;
    }
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) {
        return cp + 32;
    }
    if (cp >= 0x0100 && cp <= 0x017F) {
        if (cp == 0x0130) {
            return 'i';
        }
        if (cp == 0x0178) {
            return 0x00FF;
        }
        if (isUpperCodepoint(cp)) {
            return cp + 1;
        }
    }
    if (cp >= 0x0391 && cp <= 0x03A9) {
        return cp + 32;
    }
    if (cp >= 0x0410 && cp <= 0x042F) {
        return cp + 32;
    }
    return cp;
}

/// Decode UTF-8 input into a slice of Unicode scalar values.
fn decodeCodepoints(allocator: std.mem.Allocator, input: []const u8) -> ![]u21 {
    let out: std.ArrayListUnmanaged(u21) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(input[i]) catch {
            try out.append(allocator, input[i]);
            i += 1;
            continue;
        };
        if (i + seq_len > input.len) {
            try out.append(allocator, input[i]);
            i += 1;
            continue;
        }
        const cp = std.unicode.utf8Decode(input[i .. i + seq_len]) catch {
            try out.append(allocator, input[i]);
            i += 1;
            continue;
        };
        try out.append(allocator, cp);
        i += seq_len;
    }
    return try out.toOwnedSlice(allocator);
}

/// Encode a single Unicode scalar value as UTF-8 into `out`.
fn encodeCodepoint(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21) -> !void {
    let buf: [4]u8 = [0; 4];
    const n = std.unicode.utf8Encode(cp, &buf) catch {
        try out.append(allocator, '?');
        return;
    };
    try out.appendSlice(allocator, buf[0..n]);
}

/// Lowercase an entire UTF-8 string using optional locale rules.
pub fn toLower(allocator: std.mem.Allocator, input: []const u8, locale: []const u8) -> ![]u8 {
    const cps = try decodeCodepoints(allocator, input);
    defer allocator.free(cps);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < cps.len) {
        try encodeCodepoint(allocator, &out, toLowerCodepoint(cps[i], locale));
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Split an input string into words following `no-case@4.0.0` word boundary rules.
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
            if ((isLowerCodepoint(prev) || isDigitCodepoint(prev)) && isUpperCodepoint(cp)) {
                boundary = true;
            }
            if (!boundary && isUpperCodepoint(prev) && isUpperCodepoint(cp) && (i + 1 < cps.len) && isLowerCodepoint(cps[i + 1])) {
                boundary = true;
            }
            if (!boundary && options.separateNumbers) {
                if (isDigitCodepoint(prev) && isLowerCodepoint(cp)) {
                    boundary = true;
                }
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

fn containsByte(haystack: []const u8, needle: u8) -> bool {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Transform `input` into a lower cased string with underscores (`"_"`) between words.
/// Mirrors `snakeCase(input, options)` from npm `snake-case@4.0.0`.
pub fn snakeCaseWithOptions(allocator: std.mem.Allocator, input: []const u8, options: Options) -> ![]u8 {
    let start: usize = 0;
    if (options.prefixCharacters.len > 0) {
        while (start < input.len && containsByte(options.prefixCharacters, input[start])) {
            start += 1;
        }
    }
    let end: usize = input.len;
    if (options.suffixCharacters.len > 0) {
        while (end > start && containsByte(options.suffixCharacters, input[end - 1])) {
            end -= 1;
        }
    }

    const prefix = input[0..start];
    const middle = input[start..end];
    const suffix = input[end..input.len];

    const words = try split(allocator, middle, options);
    defer freeWords(allocator, words);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, prefix);
    const sep = if (options.delimiter.len > 0) options.delimiter else "_";
    let i: usize = 0;
    while (i < words.len) {
        if (i > 0) {
            try out.appendSlice(allocator, sep);
        }
        const lowered = try toLower(allocator, words[i], options.locale);
        defer allocator.free(lowered);
        try out.appendSlice(allocator, lowered);
        i += 1;
    }
    try out.appendSlice(allocator, suffix);

    return try out.toOwnedSlice(allocator);
}

/// Transform `input` into `snake_case` using default `Options`.
pub fn snakeCase(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    return snakeCaseWithOptions(allocator, input, Options{});
}
