// Source: crates.io/lazy-regex@3.6.2 (https://github.com/Canop/lazy-regex, MIT) | Upstream LOC: 601 -> CP LOC: 526 (87.5%)
// Lazy-compiled cached regex engine reusing `packages/regex-lite` (`LazyRegex`, `RegexCache`, `regexIsMatch`, `regexFind`, `regexReplace`, `regexReplaceAll`, `regexRemove`, `regexSplit`).

const std = @import("std");
import { RegexLite, RegexMatch } from "../../regex-lite/src/index.cp";

export { RegexLite, RegexMatch };

pub const LazyRegexError = error{
    InvalidPattern,
    OutOfMemory,
};

/// A lazily-compiled regex that compiles `pattern` on first use and caches the compiled `RegexLite`.
pub struct LazyRegex {
    pub pattern: []const u8,
    pub compiled: RegexLite?,
    pub init_done: bool,

    pub static fn init(pattern: []const u8): LazyRegex {
        return LazyRegex{
            .pattern = pattern,
            .compiled = null,
            .init_done = false,
        };
    }

    pub fn get(*_): !RegexLite {
        if (!_.init_done) {
            const re = RegexLite.compile(_.pattern);
            _.init_done = true;
            if (re.isOk()) {
                _.compiled = re;
            }
        }
        if (c := _.compiled) {
            return c;
        }
        return LazyRegexError.InvalidPattern;
    }

    pub fn isMatch(*_, text: []const u8): !bool {
        const re = try _.get();
        return re.findAt(text, 0).matched;
    }

    pub fn find(*_, text: []const u8): !(RegexMatch?) {
        const re = try _.get();
        const m = re.findAt(text, 0);
        if (m.matched) return m;
        return null;
    }

    pub fn findStr(*_, text: []const u8): !(([]const u8)?) {
        if (m := try _.find(text)) {
            return text[m.start..m.end];
        }
        return null;
    }

    pub fn findAll(*_, allocator: std.mem.Allocator, text: []const u8): ![]RegexMatch {
        const re = try _.get();
        return findAllWith(allocator, re, text);
    }

    pub fn replace(*_, allocator: std.mem.Allocator, text: []const u8, replacement: []const u8): ![]u8 {
        const re = try _.get();
        return replaceFirstWith(allocator, re, text, replacement);
    }

    pub fn replaceAll(*_, allocator: std.mem.Allocator, text: []const u8, replacement: []const u8): ![]u8 {
        const re = try _.get();
        return replaceAllWith(allocator, re, text, replacement);
    }

    pub fn remove(*_, allocator: std.mem.Allocator, text: []const u8): ![]u8 {
        return _.replace(allocator, text, "");
    }

    pub fn removeAll(*_, allocator: std.mem.Allocator, text: []const u8): ![]u8 {
        return _.replaceAll(allocator, text, "");
    }

    pub fn split(*_, allocator: std.mem.Allocator, text: []const u8): ![][]const u8 {
        const re = try _.get();
        return splitWith(allocator, re, text);
    }

    pub fn countMatches(*_, text: []const u8): !usize {
        const re = try _.get();
        return countMatchesWith(re, text);
    }
}

pub struct CacheEntry {
    pub pattern: []u8,
    pub regex: RegexLite,
}

/// Thread-local / instance cache of compiled `RegexLite` patterns (avoids repeated compilation).
pub struct RegexCache {
    pub allocator: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(CacheEntry),
    pub hits: u64,
    pub misses: u64,

    pub static fn init(allocator: std.mem.Allocator): RegexCache {
        return RegexCache{
            .allocator = allocator,
            .entries = std.ArrayListUnmanaged(CacheEntry).empty,
            .hits = 0,
            .misses = 0,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.allocator.free(_.entries.items[i].pattern);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn getOrCompile(*_, pattern: []const u8): !RegexLite {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].pattern, pattern)) {
                _.hits += 1;
                return _.entries.items[i].regex;
            }
            i += 1;
        }
        _.misses += 1;
        const re = RegexLite.compile(pattern);
        if (!re.isOk()) return LazyRegexError.InvalidPattern;
        const pat_copy = try _.allocator.dupe(u8, pattern);
        errdefer _.allocator.free(pat_copy);
        try _.entries.append(_.allocator, CacheEntry{ .pattern = pat_copy, .regex = re });
        return re;
    }

    pub fn isMatch(*_, pattern: []const u8, text: []const u8): !bool {
        const re = try _.getOrCompile(pattern);
        return re.findAt(text, 0).matched;
    }

    pub fn find(*_, pattern: []const u8, text: []const u8): !(RegexMatch?) {
        const re = try _.getOrCompile(pattern);
        const m = re.findAt(text, 0);
        if (m.matched) return m;
        return null;
    }

    pub fn replace(*_, pattern: []const u8, text: []const u8, replacement: []const u8): ![]u8 {
        const re = try _.getOrCompile(pattern);
        return replaceFirstWith(_.allocator, re, text, replacement);
    }

    pub fn replaceAll(*_, pattern: []const u8, text: []const u8, replacement: []const u8): ![]u8 {
        const re = try _.getOrCompile(pattern);
        return replaceAllWith(_.allocator, re, text, replacement);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.allocator.free(_.entries.items[i].pattern);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
        _.hits = 0;
        _.misses = 0;
    }
}

/// Remove the first regex match from `buf` in place (mirrors `lazy_regex::remove_match`).
pub struct RemoveResult {
    pub removed: bool,
    pub start: usize,
    pub end: usize,
    pub new_len: usize,
}

/// Find all non-overlapping matches of `re` in `text`.
pub fn findAllWith(allocator: std.mem.Allocator, re: RegexLite, text: []const u8): ![]RegexMatch {
    let out = std.ArrayListUnmanaged(RegexMatch).empty;
    errdefer out.deinit(allocator);
    let pos: usize = 0;
    while (pos <= text.len) {
        const m = re.findAt(text, pos);
        if (!m.matched) break;
        try out.append(allocator, m);
        if (m.end > pos) {
            pos = m.end;
        } else {
            pos += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Count all non-overlapping matches of `re` in `text`.
pub fn countMatchesWith(re: RegexLite, text: []const u8): usize {
    let count: usize = 0;
    let pos: usize = 0;
    while (pos <= text.len) {
        const m = re.findAt(text, pos);
        if (!m.matched) break;
        count += 1;
        if (m.end > pos) {
            pos = m.end;
        } else {
            pos += 1;
        }
    }
    return count;
}

/// Replace the first occurrence matching `re` in `text` with `replacement`.
pub fn replaceFirstWith(
    allocator: std.mem.Allocator,
    re: RegexLite,
    text: []const u8,
    replacement: []const u8,
): ![]u8 {
    const m = re.findAt(text, 0);
    if (!m.matched) return allocator.dupe(u8, text);
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, text[0..m.start]);
    try out.appendSlice(allocator, replacement);
    try out.appendSlice(allocator, text[m.end..]);
    return out.toOwnedSlice(allocator);
}

/// Replace all non-overlapping occurrences matching `re` in `text` with `replacement`.
pub fn replaceAllWith(
    allocator: std.mem.Allocator,
    re: RegexLite,
    text: []const u8,
    replacement: []const u8,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let last_end: usize = 0;
    let pos: usize = 0;
    while (pos <= text.len) {
        const m = re.findAt(text, pos);
        if (!m.matched) break;
        try out.appendSlice(allocator, text[last_end..m.start]);
        try out.appendSlice(allocator, replacement);
        last_end = m.end;
        if (m.end > pos) {
            pos = m.end;
        } else {
            if (pos < text.len) {
                try out.append(allocator, text[pos]);
                last_end = pos + 1;
            }
            pos += 1;
        }
    }
    if (last_end <= text.len) {
        try out.appendSlice(allocator, text[last_end..]);
    }
    return out.toOwnedSlice(allocator);
}

/// Split `text` on every match of `re`.
pub fn splitWith(allocator: std.mem.Allocator, re: RegexLite, text: []const u8): ![][]const u8 {
    let parts = std.ArrayListUnmanaged([]const u8).empty;
    errdefer parts.deinit(allocator);
    let last_end: usize = 0;
    let pos: usize = 0;
    while (pos <= text.len) {
        const m = re.findAt(text, pos);
        if (!m.matched) break;
        try parts.append(allocator, text[last_end..m.start]);
        last_end = m.end;
        if (m.end > pos) {
            pos = m.end;
        } else {
            pos += 1;
        }
    }
    try parts.append(allocator, text[last_end..]);
    return parts.toOwnedSlice(allocator);
}

/// Remove the first match of `re` in place from a mutable byte list (mirrors `lazy_regex::remove_match`).
pub fn removeMatchInPlace(re: RegexLite, buf: *std.ArrayListUnmanaged(u8)): RemoveResult {
    const m = re.findAt(buf.items, 0);
    if (!m.matched) {
        return RemoveResult{ .removed = false, .start = 0, .end = 0, .new_len = buf.items.len };
    }
    const tail_len = buf.items.len - m.end;
    if (tail_len > 0) {
        let i: usize = 0;
        while (i < tail_len) {
            buf.items[m.start + i] = buf.items[m.end + i];
            i += 1;
        }
    }
    buf.items.len = m.start + tail_len;
    return RemoveResult{ .removed = true, .start = m.start, .end = m.end, .new_len = buf.items.len };
}

/// Remove all non-overlapping matches of `re` in place from a mutable byte list.
pub fn removeAllMatchesInPlace(re: RegexLite, buf: *std.ArrayListUnmanaged(u8)): usize {
    let removed_count: usize = 0;
    while (true) {
        const r = removeMatchInPlace(re, buf);
        if (!r.removed) break;
        removed_count += 1;
        if (r.start == r.end) break;
    }
    return removed_count;
}

/// One-shot convenience helpers mirroring `regex_is_match!`, `regex_find!`, `regex_replace!`, `regex_replace_all!`.
pub fn regexIsMatch(pattern: []const u8, text: []const u8): !bool {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    return re.findAt(text, 0).matched;
}

pub fn regexFind(pattern: []const u8, text: []const u8): !(([]const u8)?) {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    const m = re.findAt(text, 0);
    if (m.matched) return text[m.start..m.end];
    return null;
}

pub fn regexReplace(
    allocator: std.mem.Allocator,
    pattern: []const u8,
    text: []const u8,
    replacement: []const u8,
): ![]u8 {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    return replaceFirstWith(allocator, re, text, replacement);
}

pub fn regexReplaceAll(
    allocator: std.mem.Allocator,
    pattern: []const u8,
    text: []const u8,
    replacement: []const u8,
): ![]u8 {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    return replaceAllWith(allocator, re, text, replacement);
}

pub fn regexSplit(allocator: std.mem.Allocator, pattern: []const u8, text: []const u8): ![][]const u8 {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    return splitWith(allocator, re, text);
}

/// Multi-branch pattern switch (mirrors `regex_switch!`): returns index of first matching pattern, or `null`.
pub fn regexSwitch(patterns: []const []const u8, text: []const u8): !(usize?) {
    let i: usize = 0;
    while (i < patterns.len) {
        if (try regexIsMatch(patterns[i], text)) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Replace each match of `re` by invoking a dynamic callback `replacer(ctx, allocator, matched_slice)`.
pub fn replaceAllCallback(
    allocator: std.mem.Allocator,
    re: RegexLite,
    text: []const u8,
    ctx: anytype,
    replacer: *const fn (@TypeOf(ctx), std.mem.Allocator, []const u8) anyerror![]u8,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let last_end: usize = 0;
    let pos: usize = 0;
    while (pos <= text.len) {
        const m = re.findAt(text, pos);
        if (!m.matched) break;
        try out.appendSlice(allocator, text[last_end..m.start]);
        const rep = try replacer(ctx, allocator, text[m.start..m.end]);
        defer allocator.free(rep);
        try out.appendSlice(allocator, rep);
        last_end = m.end;
        if (m.end > pos) {
            pos = m.end;
        } else {
            if (pos < text.len) {
                try out.append(allocator, text[pos]);
                last_end = pos + 1;
            }
            pos += 1;
        }
    }
    if (last_end <= text.len) {
        try out.appendSlice(allocator, text[last_end..]);
    }
    return out.toOwnedSlice(allocator);
}

/// Extract all matching substrings into an allocated slice of slices.
pub fn extractAll(allocator: std.mem.Allocator, pattern: []const u8, text: []const u8): ![][]const u8 {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    const matches = try findAllWith(allocator, re, text);
    defer allocator.free(matches);
    let out = try allocator.alloc([]const u8, matches.len);
    let i: usize = 0;
    while (i < matches.len) {
        out[i] = text[matches[i].start..matches[i].end];
        i += 1;
    }
    return out;
}

/// Test whether `text` matches `pattern` across the entire string (anchored start-to-end).
pub fn isFullMatch(pattern: []const u8, text: []const u8): !bool {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    const m = re.findAt(text, 0);
    return m.matched and m.start == 0 and m.end == text.len;
}

/// Return true if `pattern` compiles cleanly without syntax errors.
pub fn isValidPattern(pattern: []const u8): bool {
    return RegexLite.compile(pattern).isOk();
}

/// Trim leading and trailing substrings matching `pattern` from `text`.
pub fn trimMatches(allocator: std.mem.Allocator, pattern: []const u8, text: []const u8): ![]u8 {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    let start: usize = 0;
    while (start < text.len) {
        const m = re.findAt(text, start);
        if (m.matched and m.start == start and m.end > start) {
            start = m.end;
        } else {
            break;
        }
    }
    let end: usize = text.len;
    while (end > start) {
        const matches = try findAllWith(allocator, re, text[start..end]);
        defer allocator.free(matches);
        if (matches.len == 0) break;
        const last = matches[matches.len - 1];
        if (start + last.end == end and last.end > last.start) {
            end = start + last.start;
        } else {
            break;
        }
    }
    return allocator.dupe(u8, text[start..end]);
}

/// Check if any of the given `patterns` matches `text`.
pub fn matchesAny(patterns: []const []const u8, text: []const u8): !bool {
    return (try regexSwitch(patterns, text)) != null;
}

/// Check if every pattern in `patterns` matches `text`.
pub fn matchesAll(patterns: []const []const u8, text: []const u8): !bool {
    let i: usize = 0;
    while (i < patterns.len) {
        if (!(try regexIsMatch(patterns[i], text))) return false;
        i += 1;
    }
    return true;
}

/// Return the slice before the first match of `pattern` in `text`, or the whole `text` if no match.
pub fn beforeFirstMatch(pattern: []const u8, text: []const u8): ![]const u8 {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    const m = re.findAt(text, 0);
    if (m.matched) return text[0..m.start];
    return text;
}

/// Return the slice after the first match of `pattern` in `text`, or empty slice if no match.
pub fn afterFirstMatch(pattern: []const u8, text: []const u8): ![]const u8 {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    const m = re.findAt(text, 0);
    if (m.matched) return text[m.end..];
    return "";
}

/// Partition `text` around the first match of `pattern` into `(before, matched, after)`.
pub struct PartitionResult {
    pub matched: bool,
    pub before: []const u8,
    pub match_str: []const u8,
    pub after: []const u8,
}

pub fn partitionFirst(pattern: []const u8, text: []const u8): !PartitionResult {
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return LazyRegexError.InvalidPattern;
    const m = re.findAt(text, 0);
    if (!m.matched) {
        return PartitionResult{ .matched = false, .before = text, .match_str = "", .after = "" };
    }
    return PartitionResult{
        .matched = true,
        .before = text[0..m.start],
        .match_str = text[m.start..m.end],
        .after = text[m.end..],
    };
}
