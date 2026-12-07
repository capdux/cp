// High-level string slicing, case-insensitive search, indentation, hashing, and pattern matching utilities.

const std = @import("std");
import {
    asciiToLower,
    equal,
    eqIgnoreAsciiCase,
    startsWith,
    endsWith,
    startsWithIgnoreAsciiCase,
    endsWithIgnoreAsciiCase,
    isAsciiWhitespace,
} from "./bytes.cp";

/// Result of splitting a string at a byte index.
pub struct SplitAtResult {
    head: []const u8;
    tail: []const u8;
}

/// Splits `s` at byte index `mid`, clamping to `s.len`.
pub fn splitAt(s: []const u8, mid: usize): SplitAtResult {
    const idx = if (mid > s.len) s.len else mid;
    return .{ .head = s[0..idx], .tail = s[idx..] };
}

/// Splits `s` at byte index `mid`, returning `null` if `mid > s.len`.
pub fn splitAtChecked(s: []const u8, mid: usize): SplitAtResult? {
    if (mid > s.len) return null;
    return .{ .head = s[0..mid], .tail = s[mid..] };
}

/// Returns true if `s` starts with any prefix in `prefixes`.
pub fn startsWithAny(s: []const u8, prefixes: []const []const u8): bool {
    for (p of prefixes) {
        if (startsWith(s, p)) return true;
    }
    return false;
}

/// Returns true if `s` ends with any suffix in `suffixes`.
pub fn endsWithAny(s: []const u8, suffixes: []const []const u8): bool {
    for (suf of suffixes) {
        if (endsWith(s, suf)) return true;
    }
    return false;
}

/// Case-insensitive ASCII substring search returning first byte index or `null`.
pub fn findIgnoreAsciiCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    const limit = haystack.len - needle.len + 1;
    for (i of 0..limit) {
        if (eqIgnoreAsciiCase(haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

/// Case-insensitive ASCII reverse substring search returning last byte index or `null`.
pub fn rfindIgnoreAsciiCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return haystack.len;
    if (needle.len > haystack.len) return null;
    let i = haystack.len - needle.len;
    while (true) {
        if (eqIgnoreAsciiCase(haystack[i .. i + needle.len], needle)) return i;
        if (i == 0) break;
        i -= 1;
    }
    return null;
}

/// Returns true if `haystack` contains `needle` ignoring ASCII case.
pub fn containsIgnoreAsciiCase(haystack: []const u8, needle: []const u8): bool {
    return findIgnoreAsciiCase(haystack, needle) != null;
}

/// Strips `prefix` ignoring ASCII case, returning the remainder or `null`.
pub fn stripPrefixIgnoreAsciiCase(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (!startsWithIgnoreAsciiCase(s, prefix)) return null;
    return s[prefix.len..];
}

/// Strips `suffix` ignoring ASCII case, returning the remainder or `null`.
pub fn stripSuffixIgnoreAsciiCase(s: []const u8, suffix: []const u8): ([]const u8)? {
    if (!endsWithIgnoreAsciiCase(s, suffix)) return null;
    return s[0 .. s.len - suffix.len];
}

/// Zero-allocation line iterator (`\n` and `\r\n` aware).
pub struct LinesIter {
    src: []const u8;
    pos: usize = 0;

    pub static fn init(src: []const u8): LinesIter {
        return .{ .src = src, .pos = 0 };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.src.len) return null;
        const start = _.pos;
        while (_.pos < _.src.len and _.src[_.pos] != '\n') : (_.pos += 1) {}
        const raw_end = _.pos;
        if (_.pos < _.src.len and _.src[_.pos] == '\n') _.pos += 1;
        const line_end = if (raw_end > start and _.src[raw_end - 1] == '\r') raw_end - 1 else raw_end;
        return _.src[start..line_end];
    }
}

/// Zero-allocation ASCII whitespace word iterator.
pub struct WordsIter {
    src: []const u8;
    pos: usize = 0;

    pub static fn init(src: []const u8): WordsIter {
        return .{ .src = src, .pos = 0 };
    }

    pub fn next(*_): ([]const u8)? {
        while (_.pos < _.src.len and isAsciiWhitespace(_.src[_.pos])) : (_.pos += 1) {}
        if (_.pos >= _.src.len) return null;
        const start = _.pos;
        while (_.pos < _.src.len and !isAsciiWhitespace(_.src[_.pos])) : (_.pos += 1) {}
        return _.src[start.._.pos];
    }
}

/// Indents every non-empty line in `s` with `prefix`.
pub fn indentLines(allocator: std.mem.Allocator, s: []const u8, prefix: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let it = LinesIter.init(s);
    let first = true;
    while (line := it.next()) {
        if (!first) try out.append(allocator, '\n');
        first = false;
        if (line.len > 0) {
            try out.appendSlice(allocator, prefix);
            try out.appendSlice(allocator, line);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Removes the smallest common leading indentation from all non-empty lines in `s`.
pub fn dedentLines(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let min_indent: usize? = null;
    let it1 = LinesIter.init(s);
    while (line := it1.next()) {
        let ind: usize = 0;
        while (ind < line.len and (line[ind] == ' ' or line[ind] == '\t')) : (ind += 1) {}
        if (ind < line.len) {
            if (cur := min_indent) {
                if (ind < cur) min_indent = ind;
            } else {
                min_indent = ind;
            }
        }
    }
    const strip_n = min_indent orelse 0;

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let it2 = LinesIter.init(s);
    let first = true;
    while (line := it2.next()) {
        if (!first) try out.append(allocator, '\n');
        first = false;
        if (line.len > strip_n) {
            try out.appendSlice(allocator, line[strip_n..]);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Computes the 64-bit FNV-1a hash of a byte slice (deterministic compile-time & runtime hash).
pub fn fnv1aHash64(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of bytes) {
        h ^= @as(u64, b);
        h *%= 0x100000001b3;
    }
    return h;
}

/// Computes the 32-bit FNV-1a hash of a byte slice.
pub fn fnv1aHash32(bytes: []const u8): u32 {
    let h: u32 = 0x811c9dc5;
    for (b of bytes) {
        h ^= @as(u32, b);
        h *%= 0x01000193;
    }
    return h;
}

/// Computes the classic DJB2 64-bit hash of a byte slice.
pub fn djb2Hash64(bytes: []const u8): u64 {
    let h: u64 = 5381;
    for (b of bytes) {
        h = ((h << 5) +% h) +% @as(u64, b);
    }
    return h;
}

/// Computes the Hamming distance between two equal-length byte slices, or `null` if lengths differ.
pub fn hammingDistance(a: []const u8, b: []const u8): usize? {
    if (a.len != b.len) return null;
    let dist: usize = 0;
    for (i of 0..a.len) {
        if (a[i] != b[i]) dist += 1;
    }
    return dist;
}

/// Computes the Levenshtein edit distance between two byte strings.
pub fn levenshteinDistance(allocator: std.mem.Allocator, a: []const u8, b: []const u8): (usize)! {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;
    let prev = try allocator.alloc(usize, b.len + 1);
    defer allocator.free(prev);
    let curr = try allocator.alloc(usize, b.len + 1);
    defer allocator.free(curr);

    for (j of 0..(b.len + 1)) prev[j] = j;
    for (i of 0..a.len) {
        curr[0] = i + 1;
        for (j of 0..b.len) {
            const cost: usize = if (a[i] == b[j]) 0 else 1;
            const del = prev[j + 1] + 1;
            const ins = curr[j] + 1;
            const sub = prev[j] + cost;
            let best = if (del < ins) del else ins;
            if (sub < best) best = sub;
            curr[j + 1] = best;
        }
        @memcpy(prev, curr);
    }
    return prev[b.len];
}

/// Simple wildcard glob matcher supporting `*` (any sequence) and `?` (single byte).
pub fn globMatch(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_p: usize? = null;
    let star_t: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len and (pattern[pi] == '?' or pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len and pattern[pi] == '*') {
            star_p = pi;
            star_t = ti;
            pi += 1;
        } else if (sp := star_p) {
            pi = sp + 1;
            star_t += 1;
            ti = star_t;
        } else {
            return false;
        }
    }
    while (pi < pattern.len and pattern[pi] == '*') : (pi += 1) {}
    return pi == pattern.len;
}

/// Checks if a string is a valid ASCII identifier (`[A-Za-z_][A-Za-z0-9_]*`).
pub fn isAsciiIdentifier(s: []const u8): bool {
    if (s.len == 0) return false;
    const c0 = s[0];
    if (!(c0 == '_' or (c0 >= 'a' and c0 <= 'z') or (c0 >= 'A' and c0 <= 'Z'))) return false;
    for (i of 1..s.len) {
        const c = s[i];
        const ok = c == '_' or (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9');
        if (!ok) return false;
    }
    return true;
}

/// Wraps text to lines of at most `max_width` bytes on ASCII word boundaries.
pub fn wrapText(allocator: std.mem.Allocator, text: []const u8, max_width: usize): ([]u8)! {
    if (max_width == 0) return allocator.dupe(u8, text);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let it = WordsIter.init(text);
    let line_len: usize = 0;
    while (word := it.next()) {
        if (line_len == 0) {
            try out.appendSlice(allocator, word);
            line_len = word.len;
        } else if (line_len + 1 + word.len <= max_width) {
            try out.append(allocator, ' ');
            try out.appendSlice(allocator, word);
            line_len += 1 + word.len;
        } else {
            try out.append(allocator, '\n');
            try out.appendSlice(allocator, word);
            line_len = word.len;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Counts occurrences of a single byte `b` in `s`.
pub fn countByte(s: []const u8, b: u8): usize {
    let n: usize = 0;
    for (c of s) {
        if (c == b) n += 1;
    }
    return n;
}

/// Returns true if `s` consists solely of ASCII decimal digits (and is non-empty).
pub fn isAllAsciiDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    for (c of s) {
        if (c < '0' or c > '9') return false;
    }
    return true;
}

/// Returns true if `s` consists solely of ASCII whitespace (or is empty).
pub fn isBlank(s: []const u8): bool {
    for (c of s) {
        if (!isAsciiWhitespace(c)) return false;
    }
    return true;
}

/// Returns true if `s` is a palindrome by bytes.
pub fn isPalindromeBytes(s: []const u8): bool {
    if (s.len <= 1) return true;
    let i: usize = 0;
    let j = s.len - 1;
    while (i < j) {
        if (s[i] != s[j]) return false;
        i += 1;
        j -= 1;
    }
    return true;
}

/// Returns a slice of `s` with leading/trailing matching pair `(open_c, close_c)` removed if both present.
pub fn stripSurrounding(s: []const u8, open_c: u8, close_c: u8): []const u8 {
    if (s.len >= 2 and s[0] == open_c and s[s.len - 1] == close_c) {
        return s[1 .. s.len - 1];
    }
    return s;
}

/// Extracts the substring between the first `open_delim` and the subsequent `close_delim`, or `null`.
pub fn sliceBetween(s: []const u8, open_delim: []const u8, close_delim: []const u8): ([]const u8)? {
    if (open_delim.len == 0 or close_delim.len == 0) return null;
    const start_pos = std.mem.indexOf(u8, s, open_delim) orelse return null;
    const after_open = start_pos + open_delim.len;
    const rel_close = std.mem.indexOf(u8, s[after_open..], close_delim) orelse return null;
    return s[after_open .. after_open + rel_close];
}
