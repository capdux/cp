// String algorithms and iterators shared by `ArcStr` and `Substr`:
// searching, prefix/suffix stripping, trimming, splitting, line/char iteration,
// ASCII case transformation, and lossy UTF-8 decoding.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ArcStrError, Range, isAsciiWhitespace } from "./packed.cp";

/// Pair of byte slices returned by single-split operations (`splitOnce`, `rsplitOnce`).
pub struct SplitPair {
    pub left: []const u8,
    pub right: []const u8,
}

/// Pair of byte ranges returned by range-based split operations.
pub struct SplitRangePair {
    pub left: Range,
    pub right: Range,
}

/// Returns `true` if `haystack` begins with `prefix`.
pub fn startsWith(haystack: []const u8, prefix: []const u8): bool {
    return std.mem.startsWith(u8, haystack, prefix);
}

/// Returns `true` if `haystack` ends with `suffix`.
pub fn endsWith(haystack: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, haystack, suffix);
}

/// Returns `true` if `haystack` contains `needle` as a contiguous substring.
pub fn contains(haystack: []const u8, needle: []const u8): bool {
    return find(haystack, needle) != null;
}

/// Finds the first byte offset of `needle` inside `haystack`, or `null`.
pub fn find(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) {
        return 0;
    }
    return std.mem.indexOf(u8, haystack, needle);
}

/// Finds the last byte offset of `needle` inside `haystack`, or `null`.
pub fn rfind(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) {
        return haystack.len;
    }
    return std.mem.lastIndexOf(u8, haystack, needle);
}

/// Finds the first occurrence of byte `b` in `haystack`.
pub fn findByte(haystack: []const u8, b: u8): usize? {
    return std.mem.indexOfScalar(u8, haystack, b);
}

/// Finds the last occurrence of byte `b` in `haystack`.
pub fn rfindByte(haystack: []const u8, b: u8): usize? {
    return std.mem.lastIndexOfScalar(u8, haystack, b);
}

/// Counts non-overlapping occurrences of `needle` in `haystack`.
pub fn countMatches(haystack: []const u8, needle: []const u8): usize {
    if (needle.len == 0) {
        return haystack.len + 1;
    }
    let count: usize = 0;
    let pos: usize = 0;
    while (pos + needle.len <= haystack.len) {
        if (idx := std.mem.indexOf(u8, haystack[pos..], needle)) {
            count += 1;
            pos += idx + needle.len;
        } else {
            break;
        }
    }
    return count;
}

/// Returns the sub-range of `s` with leading ASCII whitespace removed.
pub fn trimStartRange(s: []const u8): Range {
    let start: usize = 0;
    while (start < s.len && isAsciiWhitespace(s[start])) {
        start += 1;
    }
    return Range.new(start, s.len);
}

/// Returns the sub-range of `s` with trailing ASCII whitespace removed.
pub fn trimEndRange(s: []const u8): Range {
    let end: usize = s.len;
    while (end > 0 && isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return Range.new(0, end);
}

/// Returns the sub-range of `s` with both leading and trailing ASCII whitespace removed.
pub fn trimRange(s: []const u8): Range {
    let start: usize = 0;
    while (start < s.len && isAsciiWhitespace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return Range.new(start, end);
}

/// Returns `s` with leading and trailing ASCII whitespace removed.
pub fn trimSlice(s: []const u8): []const u8 {
    const r = trimRange(s);
    return s[r.start..r.end];
}

/// Returns `s` with leading ASCII whitespace removed.
pub fn trimStartSlice(s: []const u8): []const u8 {
    const r = trimStartRange(s);
    return s[r.start..r.end];
}

/// Returns `s` with trailing ASCII whitespace removed.
pub fn trimEndSlice(s: []const u8): []const u8 {
    const r = trimEndRange(s);
    return s[r.start..r.end];
}

/// Returns the sub-range after removing `prefix` if present, or `null`.
pub fn stripPrefixRange(s: []const u8, prefix: []const u8): Range? {
    if (!startsWith(s, prefix)) {
        return null;
    }
    return Range.new(prefix.len, s.len);
}

/// Returns the sub-range after removing `suffix` if present, or `null`.
pub fn stripSuffixRange(s: []const u8, suffix: []const u8): Range? {
    if (!endsWith(s, suffix)) {
        return null;
    }
    return Range.new(0, s.len - suffix.len);
}

/// Splits `s` on the first occurrence of `delim`, returning the two ranges.
pub fn splitOnceRanges(s: []const u8, delim: []const u8): SplitRangePair? {
    const idx = find(s, delim) ?? return null;
    return SplitRangePair {
        left: Range.new(0, idx),
        right: Range.new(idx + delim.len, s.len),
    };
}

/// Splits `s` on the last occurrence of `delim`, returning the two ranges.
pub fn rsplitOnceRanges(s: []const u8, delim: []const u8): SplitRangePair? {
    const idx = rfind(s, delim) ?? return null;
    return SplitRangePair {
        left: Range.new(0, idx),
        right: Range.new(idx + delim.len, s.len),
    };
}

/// Splits `s` on the first occurrence of `delim`, returning two slices.
pub fn splitOnce(s: []const u8, delim: []const u8): SplitPair? {
    const pair = splitOnceRanges(s, delim) ?? return null;
    return SplitPair {
        left: s[pair.left.start..pair.left.end],
        right: s[pair.right.start..pair.right.end],
    };
}

/// Splits `s` on the last occurrence of `delim`, returning two slices.
pub fn rsplitOnce(s: []const u8, delim: []const u8): SplitPair? {
    const pair = rsplitOnceRanges(s, delim) ?? return null;
    return SplitPair {
        left: s[pair.left.start..pair.left.end],
        right: s[pair.right.start..pair.right.end],
    };
}

/// Returns `true` if every byte in `s` is 7-bit ASCII (`< 0x80`).
pub fn isAscii(s: []const u8): bool {
    for (i of 0..s.len) {
        if (s[i] >= 0x80) {
            return false;
        }
    }
    return true;
}

/// Compares two byte slices ignoring ASCII letter case.
pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    return std.ascii.eqlIgnoreCase(a, b);
}

/// Returns the number of Unicode scalar values in a valid UTF-8 slice.
pub fn charCount(s: []const u8): usize {
    return std.unicode.utf8CountCodepoints(s) catch s.len;
}

/// Returns `true` if `bytes` is valid UTF-8.
pub fn isValidUtf8(bytes: []const u8): bool {
    return std.unicode.utf8ValidateSlice(bytes);
}

/// Allocates a new UTF-8 buffer replacing any invalid byte sequences with U+FFFD.
pub fn decodeUtf8Lossy(alloc: std.mem.Allocator, bytes: []const u8): ArcStrError![]u8 {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < bytes.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(bytes[i]) catch {
            out.appendSlice("\xef\xbf\xbd") catch return ArcStrError.OutOfMemory;
            i += 1;
            continue;
        };
        if (i + seq_len <= bytes.len) {
            const slice = bytes[i .. i + seq_len];
            if (std.unicode.utf8ValidateSlice(slice)) {
                out.appendSlice(slice) catch return ArcStrError.OutOfMemory;
                i += seq_len;
                continue;
            }
        }
        out.appendSlice("\xef\xbf\xbd") catch return ArcStrError.OutOfMemory;
        i += 1;
    }

    return out.toOwnedSlice() catch return ArcStrError.OutOfMemory;
}

/// Allocates a new ASCII-lowercased copy of `s`.
pub fn toAsciiLowercase(alloc: std.mem.Allocator, s: []const u8): ArcStrError![]u8 {
    let out = unsafe { alloc.alloc(u8, s.len) } catch return ArcStrError.OutOfMemory;
    for (i of 0..s.len) {
        out[i] = std.ascii.toLower(s[i]);
    }
    return out;
}

/// Allocates a new ASCII-uppercased copy of `s`.
pub fn toAsciiUppercase(alloc: std.mem.Allocator, s: []const u8): ArcStrError![]u8 {
    let out = unsafe { alloc.alloc(u8, s.len) } catch return ArcStrError.OutOfMemory;
    for (i of 0..s.len) {
        out[i] = std.ascii.toUpper(s[i]);
    }
    return out;
}

/// Iterator over `\n` / `\r\n`-delimited lines of a string slice.
pub struct LineIter {
    rest: []const u8,
    done: bool,

    pub static fn new(s: []const u8): LineIter {
        return LineIter {
            rest: s,
            done: s.len == 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.done) {
            return null;
        }
        if (idx := findByte(_.rest, '\n')) {
            let line = _.rest[0..idx];
            if (line.len > 0 && line[line.len - 1] == '\r') {
                line = line[0 .. line.len - 1];
            }
            _.rest = _.rest[idx + 1 ..];
            if (_.rest.len == 0) {
                _.done = true;
            }
            return line;
        }
        const tail = _.rest;
        _.rest = "";
        _.done = true;
        return tail;
    }
}

/// Iterator over substrings separated by a delimiter slice.
pub struct SplitIter {
    rest: []const u8,
    delim: []const u8,
    done: bool,

    pub static fn new(s: []const u8, delim: []const u8): SplitIter {
        return SplitIter {
            rest: s,
            delim: delim,
            done: false,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.done) {
            return null;
        }
        if (_.delim.len == 0) {
            _.done = true;
            return _.rest;
        }
        if (idx := find(_.rest, _.delim)) {
            const part = _.rest[0..idx];
            _.rest = _.rest[idx + _.delim.len ..];
            return part;
        }
        const tail = _.rest;
        _.rest = "";
        _.done = true;
        return tail;
    }
}

/// Iterator over UTF-8 Unicode scalar values (`u21`) of a valid UTF-8 string.
pub struct CharIter {
    bytes: []const u8,
    pos: usize,

    pub static fn new(s: []const u8): CharIter {
        return CharIter { bytes: s, pos: 0 };
    }

    pub fn next(*_): u21? {
        if (_.pos >= _.bytes.len) {
            return null;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(_.bytes[_.pos]) catch {
            _.pos += 1;
            return 0xFFFD;
        };
        if (_.pos + seq_len > _.bytes.len) {
            _.pos = _.bytes.len;
            return 0xFFFD;
        }
        const cp = std.unicode.utf8Decode(_.bytes[_.pos .. _.pos + seq_len]) catch {
            _.pos += 1;
            return 0xFFFD;
        };
        _.pos += seq_len;
        return cp;
    }
}
