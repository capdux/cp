// Ramda 0.32.0 — String Module
// Covers: trim, trimStart, trimEnd, split, replace, replaceAll, toLower, toUpper,
// testPattern, matchStr, matchAll, startsWithStr, endsWithStr, includesStr, indexOfStr,
// lastIndexOfStr, sliceStr, concatStr, repeatStr, reverseStr, joinStr, takeStr, dropStr, etc.
// Reuses `cap:ascii` and `cap:utf8`.

import {
    isSpace,
    toLowerByte,
    toUpperByte,
    strEq,
    startsWith,
    endsWith,
    trim,
    trimStart,
    trimEnd,
    toLower,
    toUpper,
} from "cap:ascii";
import { decodeCodepoint, countCodepoints } from "cap:utf8";
import { clampSliceIndex, normalizeIndex } from "./value.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Trimming & Case Conversion (reusing cap:ascii)
// ============================================================================

/// Removes leading and trailing whitespace (ASCII + UTF-8 NBSP/BOM) (`R.trim`).
pub fn trimStr(s: []const u8): []const u8 {
    return trimEndStr(trimStartStr(s));
}

/// Removes leading whitespace (ASCII + UTF-8 NBSP `0xC2 0xA0` + BOM `0xEF 0xBB 0xBF`).
pub fn trimStartStr(s: []const u8): []const u8 {
    let cur = trimStart(s);
    while (cur.len > 0) {
        if (isSpace(cur[0])) {
            cur = cur[1..];
        } else if (cur.len >= 2 && cur[0] == 0xC2 && cur[1] == 0xA0) {
            cur = cur[2..];
        } else if (cur.len >= 3 && cur[0] == 0xEF && cur[1] == 0xBB && cur[2] == 0xBF) {
            cur = cur[3..];
        } else {
            break;
        }
    }
    return cur;
}

/// Removes trailing whitespace (ASCII + UTF-8 NBSP `0xC2 0xA0` + BOM `0xEF 0xBB 0xBF`).
pub fn trimEndStr(s: []const u8): []const u8 {
    let cur = trimEnd(s);
    while (cur.len > 0) {
        if (isSpace(cur[cur.len - 1])) {
            cur = cur[0 .. cur.len - 1];
        } else if (cur.len >= 2 && cur[cur.len - 2] == 0xC2 && cur[cur.len - 1] == 0xA0) {
            cur = cur[0 .. cur.len - 2];
        } else if (cur.len >= 3 && cur[cur.len - 3] == 0xEF && cur[cur.len - 2] == 0xBB && cur[cur.len - 1] == 0xBF) {
            cur = cur[0 .. cur.len - 3];
        } else {
            break;
        }
    }
    return cur;
}

/// Fast ASCII-only trim delegating directly to `cap:ascii.trim`.
pub fn trimAscii(s: []const u8): []const u8 {
    return trim(s);
}

/// Returns the lower-case version of a string (`R.toLower`).
pub fn toLowerStr(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    * = toLower(s, out);
    return out;
}

/// Returns the upper-case version of a string (`R.toUpper`).
pub fn toUpperStr(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    * = toUpper(s, out);
    return out;
}

// ============================================================================
// Splitting & Joining
// ============================================================================

/// Splits a string into an array of strings based on a separator (`R.split`).
/// If `sep` is empty, splits into individual UTF-8 codepoint slices.
pub fn split(alloc: std.mem.Allocator, sep: []const u8, s: []const u8): ([][]const u8)! {
    let out: std.ArrayList([]const u8) = .empty;
    if (sep.len == 0) {
        let i: usize = 0;
        while (i < s.len) {
            const dec_ch = decodeCodepoint(s, i);
            const step: usize = if (dec_ch.len > 0) dec_ch.len else 1;
            const end = if (i + step <= s.len) i + step else s.len;
            try out.append(alloc, s[i..end]);
            i = end;
        }
        return out.toOwnedSlice(alloc);
    }
    let start: usize = 0;
    while (start <= s.len) {
        if (pos := indexOfStrFrom(s, sep, start)) {
            try out.append(alloc, s[start..pos]);
            start = pos + sep.len;
        } else {
            try out.append(alloc, s[start..]);
            break;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Splits a string with a maximum number of resulting segments.
pub fn splitLimit(alloc: std.mem.Allocator, sep: []const u8, s: []const u8, limit: usize): ([][]const u8)! {
    if (limit == 0) return unsafe { alloc.alloc([]const u8, 0) };
    const all_parts = try split(alloc, sep, s);
    if (all_parts.len <= limit) return all_parts;
    let out = try unsafe { alloc.dupe([]const u8, all_parts[0..limit]) };
    unsafe { alloc.free(all_parts); }
    return out;
}

/// Joins a slice of strings with `sep` between elements (`R.join`).
pub fn joinStr(alloc: std.mem.Allocator, sep: []const u8, parts: []const []const u8): ([]u8)! {
    if (parts.len == 0) return unsafe { alloc.alloc(u8, 0) };
    let total_len: usize = sep.len * (parts.len - 1);
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        total_len += parts[i].len;
    }
    let out = try unsafe { alloc.alloc(u8, total_len) };
    let pos: usize = 0;
    let j: usize = 0;
    while (j < parts.len) : (j += 1) {
        if (j > 0 && sep.len > 0) {
            std.mem.copyForwards(u8, out[pos .. pos + sep.len], sep);
            pos += sep.len;
        }
        if (parts[j].len > 0) {
            std.mem.copyForwards(u8, out[pos .. pos + parts[j].len], parts[j]);
            pos += parts[j].len;
        }
    }
    return out;
}

// ============================================================================
// Replacing & Substring Search
// ============================================================================

/// Finds the first occurrence of `needle` in `haystack` starting at `start_pos`.
pub fn indexOfStrFrom(haystack: []const u8, needle: []const u8, start_pos: usize): usize? {
    if (needle.len == 0) return if (start_pos <= haystack.len) start_pos else null;
    if (start_pos + needle.len > haystack.len) return null;
    let i: usize = start_pos;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (strEq(haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

/// Returns the index of the first occurrence of `needle` in `haystack`, or `-1` (`R.indexOf` for strings).
pub fn indexOfStr(needle: []const u8, haystack: []const u8): i64 {
    if (pos := indexOfStrFrom(haystack, needle, 0)) {
        return @intCast(pos);
    }
    return -1;
}

/// Returns the index of the last occurrence of `needle` in `haystack`, or `-1` (`R.lastIndexOf` for strings).
pub fn lastIndexOfStr(needle: []const u8, haystack: []const u8): i64 {
    if (needle.len == 0) return @intCast(haystack.len);
    if (needle.len > haystack.len) return -1;
    let i: usize = haystack.len - needle.len;
    while (true) {
        if (strEq(haystack[i .. i + needle.len], needle)) return @intCast(i);
        if (i == 0) break;
        i -= 1;
    }
    return -1;
}

/// Checks whether `haystack` contains `needle` (`R.includes` for strings).
pub fn includesStr(needle: []const u8, haystack: []const u8): bool {
    return indexOfStr(needle, haystack) >= 0;
}

/// Checks whether `s` starts with `prefix` (`R.startsWith` for strings).
pub fn startsWithStr(prefix: []const u8, s: []const u8): bool {
    return startsWith(s, prefix);
}

/// Checks whether `s` ends with `suffix` (`R.endsWith` for strings).
pub fn endsWithStr(suffix: []const u8, s: []const u8): bool {
    return endsWith(s, suffix);
}

/// Replaces the first occurrence of `pattern` with `replacement` in `s` (`R.replace` for string patterns).
pub fn replace(alloc: std.mem.Allocator, pattern: []const u8, replacement: []const u8, s: []const u8): ([]u8)! {
    if (pattern.len == 0) {
        let out = try unsafe { alloc.alloc(u8, replacement.len + s.len) };
        std.mem.copyForwards(u8, out[0..replacement.len], replacement);
        std.mem.copyForwards(u8, out[replacement.len..], s);
        return out;
    }
    if (pos := indexOfStrFrom(s, pattern, 0)) {
        const new_len = s.len - pattern.len + replacement.len;
        let out = try unsafe { alloc.alloc(u8, new_len) };
        std.mem.copyForwards(u8, out[0..pos], s[0..pos]);
        std.mem.copyForwards(u8, out[pos .. pos + replacement.len], replacement);
        std.mem.copyForwards(u8, out[pos + replacement.len ..], s[pos + pattern.len ..]);
        return out;
    }
    return unsafe { alloc.dupe(u8, s) };
}

/// Replaces every non-overlapping occurrence of `pattern` with `replacement` in `s`.
pub fn replaceAll(alloc: std.mem.Allocator, pattern: []const u8, replacement: []const u8, s: []const u8): ([]u8)! {
    if (pattern.len == 0) return unsafe { alloc.dupe(u8, s) };
    let out = OwnedBytes.init(alloc);
    let start: usize = 0;
    while (start <= s.len) {
        if (pos := indexOfStrFrom(s, pattern, start)) {
            try out.appendSlice(s[start..pos]);
            try out.appendSlice(replacement);
            start = pos + pattern.len;
        } else {
            try out.appendSlice(s[start..]);
            break;
        }
    }
    return out.toOwnedSlice();
}

// ============================================================================
// Lightweight Regex / Pattern Engine for R.test, R.match, R.replace
// Supports: ^, $, ., *, +, ?, \d, \w, \s, \D, \W, \S, [abc], [^abc], [a-z], literals, case-insensitive flag.
// ============================================================================

struct AtomMatch {
    matched: bool,
    next_p: usize,
}

fn matchCharClass(pat: []const u8, pat_pos: usize, ch: u8, case_insensitive: bool): AtomMatch {
    let i = pat_pos + 1; // skip '['
    let negated = false;
    if (i < pat.len && pat[i] == '^') {
        negated = true;
        i += 1;
    }
    let hit = false;
    const target = if (case_insensitive) toLowerByte(ch) else ch;
    while (i < pat.len && pat[i] != ']') {
        const c1 = if (case_insensitive) toLowerByte(pat[i]) else pat[i];
        if (i + 2 < pat.len && pat[i + 1] == '-' && pat[i + 2] != ']') {
            const c2 = if (case_insensitive) toLowerByte(pat[i + 2]) else pat[i + 2];
            if (target >= c1 && target <= c2) hit = true;
            i += 3;
        } else {
            if (target == c1) hit = true;
            i += 1;
        }
    }
    const end_pos = if (i < pat.len && pat[i] == ']') i + 1 else i;
    return AtomMatch{ matched: if (negated) !hit else hit, next_p: end_pos };
}

fn isWordChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

fn matchAtom(pat: []const u8, p: usize, ch: u8, ci: bool): AtomMatch {
    const c = pat[p];
    if (c == '.') {
        return AtomMatch{ matched: ch != '\n', next_p: p + 1 };
    }
    if (c == '\\' && p + 1 < pat.len) {
        const esc = pat[p + 1];
        const ok = switch (esc) {
            'd' => ch >= '0' && ch <= '9',
            'D' => !(ch >= '0' && ch <= '9'),
            'w' => isWordChar(ch),
            'W' => !isWordChar(ch),
            's' => isSpace(ch),
            'S' => !isSpace(ch),
            else => if (ci) toLowerByte(ch) == toLowerByte(esc) else ch == esc,
        };
        return AtomMatch{ matched: ok, next_p: p + 2 };
    }
    if (c == '[') {
        return matchCharClass(pat, p, ch, ci);
    }
    const eq = if (ci) toLowerByte(ch) == toLowerByte(c) else ch == c;
    return AtomMatch{ matched: eq, next_p: p + 1 };
}

fn atomEnd(pat: []const u8, p: usize): usize {
    if (p >= pat.len) return p;
    if (pat[p] == '\\' && p + 1 < pat.len) return p + 2;
    if (pat[p] == '[') {
        let i = p + 1;
        while (i < pat.len && pat[i] != ']') : (i += 1) {}
        return if (i < pat.len) i + 1 else i;
    }
    return p + 1;
}

fn matchHere(pat: []const u8, p: usize, text: []const u8, t: usize, ci: bool): usize? {
    if (p >= pat.len) return t;
    if (pat[p] == '$' && p + 1 == pat.len) {
        return if (t == text.len) t else null;
    }
    const next_p = atomEnd(pat, p);
    const quant: u8 = if (next_p < pat.len) pat[next_p] else 0;
    if (quant == '*' || quant == '+' || quant == '?') {
        const after_q = next_p + 1;
        if (quant == '?') {
            if (t < text.len) {
                const m = matchAtom(pat, p, text[t], ci);
                if (m.matched) {
                    if (end := matchHere(pat, after_q, text, t + 1, ci)) return end;
                }
            }
            return matchHere(pat, after_q, text, t, ci);
        }
        // Greedy '*' or '+'
        let max_t = t;
        while (max_t < text.len) {
            const m = matchAtom(pat, p, text[max_t], ci);
            if (!m.matched) break;
            max_t += 1;
        }
        const min_t = if (quant == '+') t + 1 else t;
        if (max_t < min_t) return null;
        let cur = max_t;
        while (true) {
            if (end := matchHere(pat, after_q, text, cur, ci)) return end;
            if (cur == min_t) break;
            cur -= 1;
        }
        return null;
    }
    if (t >= text.len) return null;
    const m = matchAtom(pat, p, text[t], ci);
    if (!m.matched) return null;
    return matchHere(pat, m.next_p, text, t + 1, ci);
}

/// Match span returned by `findPatternSpan`.
pub struct MatchSpan {
    start: usize,
    end: usize,
}

/// Finds the first regex match span of `pattern` in `text` starting at `start_pos`.
pub fn findPatternSpan(pattern: []const u8, text: []const u8, start_pos: usize, case_insensitive: bool): MatchSpan? {
    if (pattern.len == 0) return MatchSpan{ start: start_pos, end: start_pos };
    if (pattern[0] == '^') {
        if (start_pos != 0) return null;
        if (end := matchHere(pattern, 1, text, 0, case_insensitive)) {
            return MatchSpan{ start: 0, end: end };
        }
        return null;
    }
    let pos = start_pos;
    while (pos <= text.len) : (pos += 1) {
        if (end := matchHere(pattern, 0, text, pos, case_insensitive)) {
            return MatchSpan{ start: pos, end: end };
        }
    }
    return null;
}

/// Tests whether a string matches a regex pattern (`R.test` — named `testPattern` because `test` is a Zig keyword).
pub fn testPattern(pattern: []const u8, text: []const u8): bool {
    return findPatternSpan(pattern, text, 0, false) != null;
}

/// Case-insensitive `testPattern`.
pub fn testPatternIgnoreCase(pattern: []const u8, text: []const u8): bool {
    return findPatternSpan(pattern, text, 0, true) != null;
}

/// Alias for `testPattern`.
pub fn testRegex(pattern: []const u8, text: []const u8): bool {
    return testPattern(pattern, text);
}

/// Returns the first substring matching `pattern`, or `null` if no match (`R.match` non-global).
pub fn matchStr(pattern: []const u8, text: []const u8): ([]const u8)? {
    if (span := findPatternSpan(pattern, text, 0, false)) {
        return text[span.start..span.end];
    }
    return null;
}

/// Returns all non-overlapping substrings matching `pattern` (`R.match` with `/g` flag).
pub fn matchAll(alloc: std.mem.Allocator, pattern: []const u8, text: []const u8): ([][]const u8)! {
    let out: std.ArrayList([]const u8) = .empty;
    let pos: usize = 0;
    while (pos <= text.len) {
        if (span := findPatternSpan(pattern, text, pos, false)) {
            try out.append(alloc, text[span.start..span.end]);
            pos = if (span.end > pos) span.end else pos + 1;
        } else {
            break;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Replaces all regex matches of `pattern` with `replacement`.
pub fn replaceRegex(alloc: std.mem.Allocator, pattern: []const u8, replacement: []const u8, text: []const u8): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    let pos: usize = 0;
    while (pos <= text.len) {
        if (span := findPatternSpan(pattern, text, pos, false)) {
            try out.appendSlice(text[pos..span.start]);
            try out.appendSlice(replacement);
            pos = if (span.end > span.start) span.end else span.end + 1;
            if (span.end == span.start && span.start < text.len) {
                try out.appendByte(text[span.start]);
            }
        } else {
            if (pos < text.len) {
                try out.appendSlice(text[pos..]);
            }
            break;
        }
    }
    return out.toOwnedSlice();
}

// ============================================================================
// String List-like Operations (slice, concat, repeat, reverse, head, tail, etc.)
// ============================================================================

/// Returns the substring from `start_idx` (inclusive) to `end_idx` (exclusive), supporting negative indices (`R.slice`).
pub fn sliceStr(start_idx: i64, end_idx: i64, s: []const u8): []const u8 {
    const lo = clampSliceIndex(start_idx, s.len);
    const hi = clampSliceIndex(end_idx, s.len);
    if (lo >= hi) return "";
    return s[lo..hi];
}

/// Concatenates two strings (`R.concat` for strings).
pub fn concatStr(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ([]u8)! {
    let out = try unsafe { alloc.alloc(u8, a.len + b.len) };
    std.mem.copyForwards(u8, out[0..a.len], a);
    std.mem.copyForwards(u8, out[a.len..], b);
    return out;
}

/// Repeats string `s` `n` times.
pub fn repeatStr(alloc: std.mem.Allocator, s: []const u8, n: usize): ([]u8)! {
    if (n == 0 || s.len == 0) return unsafe { alloc.alloc(u8, 0) };
    let out = try unsafe { alloc.alloc(u8, s.len * n) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        std.mem.copyForwards(u8, out[i * s.len .. (i + 1) * s.len], s);
    }
    return out;
}

/// Reverses a UTF-8 string by codepoint (`R.reverse` for strings).
pub fn reverseStr(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    if (s.len == 0) return unsafe { alloc.alloc(u8, 0) };
    let out = try unsafe { alloc.alloc(u8, s.len) };
    let write_pos: usize = s.len;
    let i: usize = 0;
    while (i < s.len) {
        const dec_ch = decodeCodepoint(s, i);
        const step: usize = if (dec_ch.len > 0) dec_ch.len else 1;
        const end = if (i + step <= s.len) i + step else s.len;
        const chunk_len = end - i;
        write_pos -= chunk_len;
        std.mem.copyForwards(u8, out[write_pos .. write_pos + chunk_len], s[i..end]);
        i = end;
    }
    return out;
}

/// Returns the first byte/slice of a string or `""` if empty (`R.head` for strings).
pub fn headStr(s: []const u8): []const u8 {
    if (s.len == 0) return "";
    const dec_ch = decodeCodepoint(s, 0);
    const step: usize = if (dec_ch.len > 0) dec_ch.len else 1;
    return s[0..if (step <= s.len) step else s.len];
}

/// Returns all but the first character of a string (`R.tail` for strings).
pub fn tailStr(s: []const u8): []const u8 {
    if (s.len == 0) return "";
    const h = headStr(s);
    return s[h.len..];
}

/// Returns all but the last byte of a string (`R.init` for strings).
pub fn initStr(s: []const u8): []const u8 {
    if (s.len == 0) return "";
    return s[0 .. s.len - 1];
}

/// Returns the last byte slice of a string or `""` if empty (`R.last` for strings).
pub fn lastStr(s: []const u8): []const u8 {
    if (s.len == 0) return "";
    return s[s.len - 1 ..];
}

/// Returns the nth single-byte slice of a string (supports negative indices), or `""` (`R.nth`).
pub fn nthStr(idx: i64, s: []const u8): []const u8 {
    if (i := normalizeIndex(idx, s.len)) {
        return s[i .. i + 1];
    }
    return "";
}

/// Returns the first `n` bytes of a string (`R.take` for strings).
pub fn takeStr(n: i64, s: []const u8): []const u8 {
    if (n <= 0) return "";
    const elem_cnt: usize = @intCast(n);
    if (elem_cnt >= s.len) return s;
    return s[0..elem_cnt];
}

/// Returns the last `n` bytes of a string (`R.takeLast` for strings).
pub fn takeLastStr(n: i64, s: []const u8): []const u8 {
    if (n <= 0) return "";
    const elem_cnt: usize = @intCast(n);
    if (elem_cnt >= s.len) return s;
    return s[s.len - elem_cnt ..];
}

/// Drops the first `n` bytes of a string (`R.drop` for strings).
pub fn dropStr(n: i64, s: []const u8): []const u8 {
    if (n <= 0) return s;
    const elem_cnt: usize = @intCast(n);
    if (elem_cnt >= s.len) return "";
    return s[elem_cnt..];
}

/// Drops the last `n` bytes of a string (`R.dropLast` for strings).
pub fn dropLastStr(n: i64, s: []const u8): []const u8 {
    if (n <= 0) return s;
    const elem_cnt: usize = @intCast(n);
    if (elem_cnt >= s.len) return "";
    return s[0 .. s.len - elem_cnt];
}

/// Pair of string slices returned by `splitAtStr`.
pub struct StrPair {
    first: []const u8,
    second: []const u8,
}

/// Splits a string at the given index (`R.splitAt` for strings).
pub fn splitAtStr(idx: i64, s: []const u8): StrPair {
    const pos = clampSliceIndex(idx, s.len);
    return StrPair{ first: s[0..pos], second: s[pos..] };
}

/// Returns the UTF-8 codepoint length of a string (`cap:utf8`).
pub fn lengthStr(s: []const u8): usize {
    return countCodepoints(s);
}
