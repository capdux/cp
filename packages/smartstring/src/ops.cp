// String iterators, search, trimming, ordering, and hashing operations
// for smartstring (crates.io/smartstring@2.0.0).
// Mirrors upstream src/iter.rs and src/ops.rs.

const std = @import("std");
import { decodeUtf8At, prevCharBoundary } from "./marker";

/// Three-way lexicographical ordering result.
pub enum StrOrder {
    Less,
    Equal,
    Greater,
}

/// Pair of `(byte_index, codepoint)` yielded by `CharIndicesIter`.
pub struct CharIndex {
    index: usize,
    codepoint: u21,
}

/// Bidirectional UTF-8 codepoint iterator over a borrowed UTF-8 slice.
pub struct CharsIter {
    slice: []const u8,
    start: usize = 0,
    end: usize,

    pub static fn init(s: []const u8): CharsIter {
        return CharsIter{
            slice: s,
            start: 0,
            end: s.len,
        };
    }

    /// Yields the next Unicode scalar codepoint from the front.
    pub fn next(*_): u21? {
        if (_.start >= _.end) return null;
        const decoded = decodeUtf8At(_.slice[0.._.end], _.start) catch return null;
        _.start += decoded.byte_len;
        return decoded.codepoint;
    }

    /// Yields the next Unicode scalar codepoint from the back.
    pub fn nextBack(*_): u21? {
        if (_.start >= _.end) return null;
        const prev = prevCharBoundary(_.slice, _.end) orelse return null;
        if (prev < _.start) return null;
        const decoded = decodeUtf8At(_.slice[0.._.end], prev) catch return null;
        _.end = prev;
        return decoded.codepoint;
    }

    /// Returns the remaining unconsumed UTF-8 slice.
    pub fn asStr(): []const u8 {
        return _.slice[_.start.._.end];
    }

    /// Consumes the iterator and returns total remaining codepoints.
    pub fn count(*_): usize {
        let n: usize = 0;
        while (_.next() != null) {
            n += 1;
        }
        return n;
    }
}

/// Iterator yielding `(byte_offset, codepoint)` pairs from a UTF-8 slice.
pub struct CharIndicesIter {
    slice: []const u8,
    pos: usize = 0,

    pub static fn init(s: []const u8): CharIndicesIter {
        return CharIndicesIter{
            slice: s,
            pos: 0,
        };
    }

    pub fn next(*_): CharIndex? {
        if (_.pos >= _.slice.len) return null;
        const idx = _.pos;
        const decoded = decodeUtf8At(_.slice, idx) catch return null;
        _.pos += decoded.byte_len;
        return CharIndex{
            index: idx,
            codepoint: decoded.codepoint,
        };
    }
}

/// Iterator splitting a string slice on a single ASCII byte delimiter.
pub struct SplitByteIter {
    slice: []const u8,
    delim: u8,
    pos: usize = 0,
    finished: bool = false,

    pub static fn init(s: []const u8, delim: u8): SplitByteIter {
        return SplitByteIter{
            slice: s,
            delim: delim,
            pos: 0,
            finished: false,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.finished) return null;
        let i: usize = _.pos;
        while (i < _.slice.len) {
            if (_.slice[i] == _.delim) {
                const part = _.slice[_.pos..i];
                _.pos = i + 1;
                return part;
            }
            i += 1;
        }
        _.finished = true;
        return _.slice[_.pos.._.slice.len];
    }
}

/// Iterator splitting a string slice into lines (`\n` or `\r\n`).
pub struct LinesIter {
    slice: []const u8,
    pos: usize = 0,

    pub static fn init(s: []const u8): LinesIter {
        return LinesIter{
            slice: s,
            pos: 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.slice.len) return null;
        const start = _.pos;
        let i: usize = start;
        while (i < _.slice.len && _.slice[i] != '\n') {
            i += 1;
        }
        let line_end = i;
        if (line_end > start && _.slice[line_end - 1] == '\r') {
            line_end -= 1;
        }
        _.pos = if (i < _.slice.len) (i + 1) else _.slice.len;
        return _.slice[start..line_end];
    }
}

/// Lexicographical comparison of two byte/UTF-8 slices.
pub fn strCmp(a: []const u8, b: []const u8): StrOrder {
    const min_len = @min(a.len, b.len);
    for (i of 0..min_len) {
        if (a[i] < b[i]) return .Less;
        if (a[i] > b[i]) return .Greater;
    }
    if (a.len < b.len) return .Less;
    if (a.len > b.len) return .Greater;
    return .Equal;
}

/// Exact byte equality of two UTF-8 slices.
pub fn strEql(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

/// ASCII case-insensitive equality of two slices.
pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

/// Returns true if `haystack` begins with `prefix`.
pub fn strStartsWith(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return std.mem.eql(u8, haystack[0..prefix.len], prefix);
}

/// Returns true if `haystack` ends with `suffix`.
pub fn strEndsWith(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    return std.mem.eql(u8, haystack[haystack.len - suffix.len .. haystack.len], suffix);
}

/// Finds the first byte offset of `needle` inside `haystack`, or `null`.
pub fn strFind(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    const limit = haystack.len - needle.len + 1;
    for (i of 0..limit) {
        if (haystack[i] == needle[0] && std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

/// Finds the last byte offset of `needle` inside `haystack`, or `null`.
pub fn strRfind(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return haystack.len;
    if (needle.len > haystack.len) return null;
    let i: usize = haystack.len - needle.len + 1;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle[0] && std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

/// Returns true if `haystack` contains `needle`.
pub fn strContains(haystack: []const u8, needle: []const u8): bool {
    return strFind(haystack, needle) != null;
}

/// Returns true if `b` is ASCII whitespace (`' '`, `\t`, `\n`, `\r`, `\x0B`, `\x0C`).
pub fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C;
}

/// Trims leading ASCII whitespace from `s`.
pub fn strTrimStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isAsciiWhitespace(s[i])) {
        i += 1;
    }
    return s[i..s.len];
}

/// Trims trailing ASCII whitespace from `s`.
pub fn strTrimEnd(s: []const u8): []const u8 {
    let end: usize = s.len;
    while (end > 0 && isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[0..end];
}

/// Trims leading and trailing ASCII whitespace from `s`.
pub fn strTrim(s: []const u8): []const u8 {
    return strTrimEnd(strTrimStart(s));
}

/// Counts the number of UTF-8 Unicode scalar codepoints in `s`.
pub fn countChars(s: []const u8): usize {
    let it = CharsIter.init(s);
    return it.count();
}

/// Deterministic 64-bit FNV-1a hash of a UTF-8 string (consistent regardless of
/// whether the `SmartString` is stored inline or boxed).
pub fn hashFnv1a64(s: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of s) {
        h ^= @as(u64, b);
        h *%= 0x100000001b3;
    }
    return h;
}

/// Pair of slices returned by `strSplitOnce` / `strRsplitOnce`.
pub struct SplitPair {
    before: []const u8,
    after: []const u8,
}

/// Strips `prefix` from `s` if present, returning the remainder or `null`.
pub fn strStripPrefix(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (!strStartsWith(s, prefix)) return null;
    return s[prefix.len..s.len];
}

/// Strips `suffix` from `s` if present, returning the remainder or `null`.
pub fn strStripSuffix(s: []const u8, suffix: []const u8): ([]const u8)? {
    if (!strEndsWith(s, suffix)) return null;
    return s[0 .. s.len - suffix.len];
}

/// Splits `s` on the first occurrence of `delim`, returning `(before, after)` or `null`.
pub fn strSplitOnce(s: []const u8, delim: []const u8): SplitPair? {
    const pos = strFind(s, delim) orelse return null;
    return SplitPair{
        before: s[0..pos],
        after: s[pos + delim.len .. s.len],
    };
}

/// Splits `s` on the last occurrence of `delim`, returning `(before, after)` or `null`.
pub fn strRsplitOnce(s: []const u8, delim: []const u8): SplitPair? {
    const pos = strRfind(s, delim) orelse return null;
    return SplitPair{
        before: s[0..pos],
        after: s[pos + delim.len .. s.len],
    };
}

/// Counts non-overlapping occurrences of `needle` in `haystack`.
pub fn strCountMatches(haystack: []const u8, needle: []const u8): usize {
    if (needle.len == 0) return countChars(haystack) + 1;
    if (needle.len > haystack.len) return 0;
    let count: usize = 0;
    let pos: usize = 0;
    while (pos + needle.len <= haystack.len) {
        if (rel := strFind(haystack[pos..haystack.len], needle)) {
            count += 1;
            pos += rel + needle.len;
        } else {
            break;
        }
    }
    return count;
}

/// Returns true if all bytes in `s` are 7-bit ASCII (`< 0x80`).
pub fn isAscii(s: []const u8): bool {
    for (b of s) {
        if (b >= 0x80) return false;
    }
    return true;
}

/// Replaces all non-overlapping occurrences of `from` with `to`, allocating a new slice.
pub fn strReplaceAlloc(
    alloc: std.mem.Allocator,
    haystack: []const u8,
    needle: []const u8,
    replacement: []const u8,
): ![]u8 {
    if (needle.len == 0) return alloc.dupe(u8, haystack);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let pos: usize = 0;
    while (pos < haystack.len) {
        if (rel := strFind(haystack[pos..haystack.len], needle)) {
            try out.appendSlice(alloc, haystack[pos .. pos + rel]);
            try out.appendSlice(alloc, replacement);
            pos += rel + needle.len;
        } else {
            try out.appendSlice(alloc, haystack[pos..haystack.len]);
            break;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Joins `parts` with `sep` into a newly allocated buffer.
pub fn strJoinAlloc(
    alloc: std.mem.Allocator,
    parts: []const []const u8,
    sep: []const u8,
): ![]u8 {
    let total: usize = 0;
    for (i of 0..parts.len) {
        total += parts[i].len;
        if (i + 1 < parts.len) total += sep.len;
    }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, total);
    for (i of 0..parts.len) {
        if (i > 0) try out.appendSlice(alloc, sep);
        try out.appendSlice(alloc, parts[i]);
    }
    return out.toOwnedSlice(alloc);
}
