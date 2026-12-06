// Source: npm/pascal-case@4.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 12 -> CP LOC: 418 (3483.3%)

const std = @import("std");

/// Configuration options for `pascalCase`, `split`, `toLower`, and `toUpper`.
/// Mirrors `Options` re-exported from `no-case@4.0.0` in `pascal-case@4.0.0`.
pub struct Options {
    /// Separate digits from adjacent letters when splitting words (`separateNumbers`).
    pub separateNumbers: bool = false,
    /// Optional locale string (e.g. `"tr"`, `"tr-TR"`, `"en-US"`); empty uses default Unicode casing.
    pub locale: []const u8 = "",
    /// Characters to preserve as prefix before the transformed result.
    pub prefixCharacters: []const u8 = "",
    /// Characters to preserve as suffix after the transformed result.
    pub suffixCharacters: []const u8 = "",
    /// When `true`, do not insert `"_"` before a non-initial word starting with a digit
    /// (mirrors `pascalCaseTransformMerge`).
    pub mergeAmbiguousCharacters: bool = false,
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

/// Returns `true` if `cp` is an ASCII decimal digit (`0-9`).
pub fn isDigitCodepoint(cp: u21) -> bool {
    return cp >= '0' && cp <= '9';
}

/// Returns `true` if `cp` is a Unicode letter.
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

/// Returns `true` if `cp` is a word character (letter or digit).
pub fn isWordCodepoint(cp: u21) -> bool {
    return isLetterCodepoint(cp) || isDigitCodepoint(cp);
}

fn isTurkicLocale(locale: []const u8) -> bool {
    if (locale.len < 2) {
        return false;
    }
    const c0 = std.ascii.toLower(locale[0]);
    const c1 = std.ascii.toLower(locale[1]);
    return (c0 == 't' && c1 == 'r') || (c0 == 'a' && c1 == 'z');
}

/// Convert a single Unicode codepoint to lowercase, respecting optional Turkic locale.
pub fn toLowerCodepoint(cp: u21, locale: []const u8) -> u21 {
    if (isTurkicLocale(locale)) {
        if (cp == 'I') {
            return 0x0131; // dotless i
        }
        if (cp == 0x0130) {
            return 'i';
        }
    }
    if (cp >= 'A' && cp <= 'Z') {
        return cp + 32;
    }
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) {
        return cp + 32;
    }
    if (cp == 0x0178) {
        return 0x00FF;
    }
    if (cp >= 0x0100 && cp <= 0x017E && isUpperCodepoint(cp)) {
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

/// Convert a single Unicode codepoint to uppercase, respecting optional Turkic locale.
pub fn toUpperCodepoint(cp: u21, locale: []const u8) -> u21 {
    if (isTurkicLocale(locale)) {
        if (cp == 'i') {
            return 0x0130; // dotted I
        }
        if (cp == 0x0131) {
            return 'I';
        }
    }
    if (cp >= 'a' && cp <= 'z') {
        return cp - 32;
    }
    if ((cp >= 0x00E0 && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FE)) {
        return cp - 32;
    }
    if (cp == 0x00FF) {
        return 0x0178;
    }
    if (cp >= 0x0101 && cp <= 0x017F && isLowerCodepoint(cp)) {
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
    let list: std.ArrayListUnmanaged(u21) = .{};
    errdefer list.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(input[i]) catch 1;
        if (i + seq_len <= input.len) {
            const cp = std.unicode.utf8Decode(input[i .. i + seq_len]) catch @as(u21, input[i]);
            try list.append(allocator, cp);
            i += seq_len;
        } else {
            try list.append(allocator, @as(u21, input[i]));
            i += 1;
        }
    }
    return try list.toOwnedSlice(allocator);
}

fn encodeCodepoint(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21) -> !void {
    let buf: [4]u8 = [0; 4];
    const len = std.unicode.utf8Encode(cp, &buf) catch {
        try out.append(allocator, '?');
        return;
    };
    try out.appendSlice(allocator, buf[0..len]);
}

/// Convert a UTF-8 string to lowercase (mirrors `toLower(locale)(str)` from `no-case`).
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

/// Convert a UTF-8 string to uppercase (mirrors `toUpper(locale)(str)` from `no-case`).
pub fn toUpper(allocator: std.mem.Allocator, input: []const u8, locale: []const u8) -> ![]u8 {
    const cps = try decodeCodepoints(allocator, input);
    defer allocator.free(cps);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < cps.len) {
        try encodeCodepoint(allocator, &out, toUpperCodepoint(cps[i], locale));
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Split `input` into words using the exact `no-case@4.0.0` word-boundary rules.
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

/// Transform a single word for `pascalCase` at position `index`.
///
/// Matches the default `pascalCase` transform in npm `pascal-case@4.0.0`:
/// - `index > 0` and `word[0]` is a digit `'0'..'9'`: prefixes `"_"` before `word[0]`
///   and lowercases the rest.
/// - Otherwise: uppercases the first codepoint and lowercases the remainder.
pub fn pascalCaseTransform(allocator: std.mem.Allocator, word: []const u8, index: usize, locale: []const u8) -> ![]u8 {
    if (word.len == 0) {
        return try allocator.alloc(u8, 0);
    }
    const char0 = word[0];
    if (index > 0 && char0 >= '0' && char0 <= '9') {
        const rest = try toLower(allocator, word[1..], locale);
        defer allocator.free(rest);
        return std.fmt.allocPrint(allocator, "_{c}{s}", .{ char0, rest });
    }
    const seq_len = std.unicode.utf8ByteSequenceLength(char0) catch 1;
    const end0 = if (seq_len <= word.len) seq_len else word.len;
    const head = try toUpper(allocator, word[0..end0], locale);
    defer allocator.free(head);
    const tail = try toLower(allocator, word[end0..], locale);
    defer allocator.free(tail);
    return std.fmt.allocPrint(allocator, "{s}{s}", .{ head, tail });
}

/// Transform a single word for `pascalCase` without inserting `"_"` before leading digits
/// (mirrors `pascalCaseTransformMerge`).
pub fn pascalCaseTransformMerge(allocator: std.mem.Allocator, word: []const u8, locale: []const u8) -> ![]u8 {
    if (word.len == 0) {
        return try allocator.alloc(u8, 0);
    }
    const seq_len = std.unicode.utf8ByteSequenceLength(word[0]) catch 1;
    const end0 = if (seq_len <= word.len) seq_len else word.len;
    const head = try toUpper(allocator, word[0..end0], locale);
    defer allocator.free(head);
    const tail = try toLower(allocator, word[end0..], locale);
    defer allocator.free(tail);
    return std.fmt.allocPrint(allocator, "{s}{s}", .{ head, tail });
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

/// Transform `input` into a PascalCase string of capitalized words without separators.
///
/// Mirrors `pascalCase(input, options)` in npm `pascal-case@4.0.0`.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn pascalCaseWithOptions(allocator: std.mem.Allocator, input: []const u8, options: Options) -> ![]u8 {
    let prefix_end: usize = 0;
    if (options.prefixCharacters.len > 0) {
        while (prefix_end < input.len && containsByte(options.prefixCharacters, input[prefix_end])) {
            prefix_end += 1;
        }
    }

    let suffix_start: usize = input.len;
    if (options.suffixCharacters.len > 0) {
        while (suffix_start > prefix_end && containsByte(options.suffixCharacters, input[suffix_start - 1])) {
            suffix_start -= 1;
        }
    }

    const prefix = input[0..prefix_end];
    const core = input[prefix_end..suffix_start];
    const suffix = input[suffix_start..];

    const words = try split(allocator, core, options);
    defer freeWords(allocator, words);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, prefix);

    let i: usize = 0;
    while (i < words.len) {
        const piece = if (options.mergeAmbiguousCharacters)
            try pascalCaseTransformMerge(allocator, words[i], options.locale)
        else
            try pascalCaseTransform(allocator, words[i], i, options.locale);
        defer allocator.free(piece);
        try out.appendSlice(allocator, piece);
        i += 1;
    }

    try out.appendSlice(allocator, suffix);
    return try out.toOwnedSlice(allocator);
}

/// Transform `input` into `PascalCase` using default `Options`.
pub fn pascalCase(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    return pascalCaseWithOptions(allocator, input, Options{});
}
