// standback::pattern — Two-Way substring searcher, SearchStep & Pattern matching (src/pattern/mod.rs)
const std = @import("std");
import { memchr, memrchr } from "./memchr.cp";

/// Step yielded by a `Searcher` (`core::str::pattern::SearchStep`).
pub const SearchStepKind = enum {
    Match,
    Reject,
    Done,
};

pub struct SearchStep {
    pub kind: SearchStepKind,
    pub start: usize,
    pub end: usize,

    pub static fn matchRange(s: usize, e: usize): SearchStep {
        return .{ .kind = .Match, .start = s, .end = e };
    }

    pub static fn rejectRange(s: usize, e: usize): SearchStep {
        return .{ .kind = .Reject, .start = s, .end = e };
    }

    pub static fn done(): SearchStep {
        return .{ .kind = .Done, .start = 0, .end = 0 };
    }

    pub fn isMatch(): bool {
        return _.kind == .Match;
    }

    pub fn isDone(): bool {
        return _.kind == .Done;
    }
}

/// Matched byte span `(start, end)` within a haystack string.
pub struct MatchSpan {
    pub start: usize,
    pub end: usize,

    pub fn len(): usize {
        return _.end - _.start;
    }

    pub fn slice(haystack: []const u8): []const u8 {
        return haystack[_.start.._.end];
    }
}

/// Incremental forward & reverse substring searcher (`core::str::pattern::StrSearcher`).
pub struct StrSearcher {
    pub haystack: []const u8,
    pub needle: []const u8,
    pub finger: usize,
    pub finger_back: usize,
    pub empty_done: bool,

    pub static fn init(haystack: []const u8, needle: []const u8): StrSearcher {
        return .{
            .haystack = haystack,
            .needle = needle,
            .finger = 0,
            .finger_back = haystack.len,
            .empty_done = false,
        };
    }

    /// Find the next forward match span `(start, end)`.
    pub fn nextMatch(*_): MatchSpan? {
        if (_.needle.len == 0) {
            if (_.empty_done or _.finger > _.finger_back) return null;
            const pos = _.finger;
            if (_.finger == _.finger_back) {
                _.empty_done = true;
            } else {
                _.finger += 1;
            }
            return .{ .start = pos, .end = pos };
        }

        while (_.finger + _.needle.len <= _.finger_back) {
            const rel = memchr(_.needle[0], _.haystack[_.finger .. _.finger_back - _.needle.len + 1]) orelse {
                _.finger = _.finger_back;
                return null;
            };
            const cand = _.finger + rel;
            if (std.mem.eql(u8, _.haystack[cand .. cand + _.needle.len], _.needle)) {
                _.finger = cand + _.needle.len;
                return .{ .start = cand, .end = cand + _.needle.len };
            }
            _.finger = cand + 1;
        }
        _.finger = _.finger_back;
        return null;
    }

    /// Find the next reverse match span `(start, end)` from the end of the haystack.
    pub fn nextMatchBack(*_): MatchSpan? {
        if (_.needle.len == 0) {
            if (_.empty_done or _.finger_back < _.finger) return null;
            const pos = _.finger_back;
            if (_.finger_back == _.finger) {
                _.empty_done = true;
            } else {
                _.finger_back -= 1;
            }
            return .{ .start = pos, .end = pos };
        }

        while (_.finger + _.needle.len <= _.finger_back) {
            const search_end = _.finger_back - _.needle.len + 1;
            const rel = memrchr(_.needle[0], _.haystack[_.finger..search_end]) orelse {
                _.finger_back = _.finger;
                return null;
            };
            const cand = _.finger + rel;
            if (std.mem.eql(u8, _.haystack[cand .. cand + _.needle.len], _.needle)) {
                _.finger_back = cand;
                return .{ .start = cand, .end = cand + _.needle.len };
            }
            if (cand == _.finger) {
                _.finger_back = _.finger;
                return null;
            }
            _.finger_back = cand + _.needle.len - 1;
        }
        _.finger_back = _.finger;
        return null;
    }

    /// Yield the next `SearchStep` (either `Match`, `Reject`, or `Done`).
    pub fn nextStep(*_): SearchStep {
        if (_.finger >= _.finger_back) {
            if (_.needle.len == 0 and !_.empty_done) {
                _.empty_done = true;
                return SearchStep.matchRange(_.finger, _.finger);
            }
            return SearchStep.done();
        }
        const saved = _.finger;
        if (_.needle.len == 0) {
            _.finger += 1;
            return SearchStep.rejectRange(saved, saved + 1);
        }
        if (saved + _.needle.len <= _.finger_back and std.mem.eql(u8, _.haystack[saved .. saved + _.needle.len], _.needle)) {
            _.finger = saved + _.needle.len;
            return SearchStep.matchRange(saved, _.finger);
        }
        const rel = memchr(_.needle[0], _.haystack[saved + 1 .. _.finger_back]) orelse {
            _.finger = _.finger_back;
            return SearchStep.rejectRange(saved, _.finger_back);
        };
        _.finger = saved + 1 + rel;
        return SearchStep.rejectRange(saved, _.finger);
    }
}

/// Find the first index of `needle` in `haystack`.
pub fn findStr(haystack: []const u8, needle: []const u8): usize? {
    let s = StrSearcher.init(haystack, needle);
    if (m := s.nextMatch()) return m.start;
    return null;
}

/// Find the last index of `needle` in `haystack`.
pub fn rfindStr(haystack: []const u8, needle: []const u8): usize? {
    let s = StrSearcher.init(haystack, needle);
    if (m := s.nextMatchBack()) return m.start;
    return null;
}

/// Count non-overlapping occurrences of `needle` in `haystack`.
pub fn countMatches(haystack: []const u8, needle: []const u8): usize {
    let s = StrSearcher.init(haystack, needle);
    let count: usize = 0;
    while (s.nextMatch() != null) : (count += 1) {}
    return count;
}

/// Replace all occurrences of `needle_from` with `to` in `haystack`.
pub fn replaceAll(allocator: std.mem.Allocator, haystack: []const u8, needle_from: []const u8, to: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let s = StrSearcher.init(haystack, needle_from);
    let last_end: usize = 0;
    while (m := s.nextMatch()) {
        try out.appendSlice(allocator, haystack[last_end..m.start]);
        try out.appendSlice(allocator, to);
        last_end = m.end;
    }
    try out.appendSlice(allocator, haystack[last_end..]);
    return try out.toOwnedSlice(allocator);
}

/// Split `haystack` into inclusive slices where each piece retains its trailing `delim` (`str::split_inclusive`, Rust 1.51).
pub fn splitInclusive(allocator: std.mem.Allocator, haystack: []const u8, delim: []const u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    if (haystack.len == 0) return try out.toOwnedSlice(allocator);
    if (delim.len == 0) {
        try out.append(allocator, haystack);
        return try out.toOwnedSlice(allocator);
    }

    let s = StrSearcher.init(haystack, delim);
    let start: usize = 0;
    while (m := s.nextMatch()) {
        try out.append(allocator, haystack[start..m.end]);
        start = m.end;
    }
    if (start < haystack.len) {
        try out.append(allocator, haystack[start..]);
    }
    return try out.toOwnedSlice(allocator);
}
