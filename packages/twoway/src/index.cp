// Source: crates.io/twoway@0.2.2 (https://github.com/bluss/twoway, MIT/Apache-2.0) | Upstream LOC: 1635 -> CP LOC: 1375 (84.1%)
//
// Fast O(n) time / O(1) space substring and byte-slice search using the Crochemore & Perrin
// Two-Way algorithm, with 16-byte SIMD prefiltering, Boyer-Moore-Horspool, and StrSearcher.

const std = @import("std");

export {
    LONG_PERIOD_SENTINEL,
    MaximalSuffix,
    MatchSpan,
    SearchStep,
    TwoWaySearcher,
} from "./two_way.cp";

export {
    SIMD_LANES,
    simdFindByte,
    simdRfindByte,
    simdSliceEql,
    simdFindGeneric,
    simdRfindGeneric,
    findInnerSimd,
    simdCountByte,
} from "./simd.cp";

export {
    BmhTable,
    bmhFind,
    bmhRfind,
} from "./bmh.cp";

export {
    computeMaxSufPos,
    maxsufAndPeriod,
    classicMaximalSuffix,
    critPeriod,
    classicFindFirst,
    classicFindAll,
} from "./classic.cp";

import { TwoWaySearcher, MatchSpan, SearchStep } from "./two_way.cp";
import { simdFindByte, simdRfindByte, findInnerSimd, simdSliceEql } from "./simd.cp";

/// Find the first occurrence of byte-slice `pattern` in `text`.
/// Uses 16-byte SIMD acceleration where beneficial and Two-Way O(n)/O(1) search otherwise.
pub fn find_bytes(text: []const u8, pattern: []const u8): usize? {
    if (pattern.len == 0) return 0;
    if (text.len < pattern.len) return null;
    if (pattern.len == 1) return simdFindByte(text, pattern[0]);
    return findInnerSimd(text, pattern);
}

/// Find the first occurrence of UTF-8 substring `pattern` in `text`.
pub fn find_str(text: []const u8, pattern: []const u8): usize? {
    return find_bytes(text, pattern);
}

/// Find the last occurrence of byte-slice `pattern` in `text`, returning its start index.
pub fn rfind_bytes(text: []const u8, pattern: []const u8): usize? {
    if (pattern.len == 0) return text.len;
    if (text.len < pattern.len) return null;
    if (pattern.len == 1) return simdRfindByte(text, pattern[0]);

    let searcher = TwoWaySearcher.new(pattern, text.len);
    let is_long = searcher.isLongPeriod();
    if (span := searcher.nextBackMatch(text, pattern, is_long)) {
        return span.start;
    }
    return null;
}

/// Find the last occurrence of UTF-8 substring `pattern` in `text`, returning its start index.
pub fn rfind_str(text: []const u8, pattern: []const u8): usize? {
    return rfind_bytes(text, pattern);
}

/// CamelCase aliases matching CP naming conventions.
pub fn findBytes(text: []const u8, pattern: []const u8): usize? { return find_bytes(text, pattern); }
pub fn rfindBytes(text: []const u8, pattern: []const u8): usize? { return rfind_bytes(text, pattern); }
pub fn findStr(text: []const u8, pattern: []const u8): usize? { return find_str(text, pattern); }
pub fn rfindStr(text: []const u8, pattern: []const u8): usize? { return rfind_str(text, pattern); }

/// Return true if `text` contains `pattern`.
pub fn containsBytes(text: []const u8, pattern: []const u8): bool {
    return find_bytes(text, pattern) != null;
}

/// Return true if UTF-8 string `text` contains `pattern`.
pub fn containsStr(text: []const u8, pattern: []const u8): bool {
    return find_str(text, pattern) != null;
}

/// Return true if `pattern` is a prefix of `text`.
pub fn isPrefixOf(pattern: []const u8, text: []const u8): bool {
    if (pattern.len > text.len) return false;
    return simdSliceEql(text[0..pattern.len], pattern);
}

/// Return true if `pattern` is a suffix of `text`.
pub fn isSuffixOf(pattern: []const u8, text: []const u8): bool {
    if (pattern.len > text.len) return false;
    return simdSliceEql(text[(text.len - pattern.len)..text.len], pattern);
}

/// Count non-overlapping occurrences of `pattern` in `text`.
pub fn countMatches(text: []const u8, pattern: []const u8): usize {
    if (pattern.len == 0) return text.len + 1;
    if (text.len < pattern.len) return 0;
    let count: usize = 0;
    let pos: usize = 0;
    while (pos + pattern.len <= text.len) {
        if (found := find_bytes(text[pos..], pattern)) {
            count += 1;
            pos += found + pattern.len;
        } else {
            break;
        }
    }
    return count;
}

/// Non-allocating UTF-8 substring searcher mirroring upstream `twoway::StrSearcher`.
/// Handles empty needles by emitting empty matches at every UTF-8 codepoint boundary.
pub struct StrSearcher {
    pub haystack: []const u8,
    pub needle: []const u8,
    pub is_empty_needle: bool,
    pub empty_pos: usize,
    pub empty_end: usize,
    pub empty_match_fw: bool,
    pub empty_match_bw: bool,
    pub two_way: TwoWaySearcher,

    /// Create a new `StrSearcher` for searching `needle` within `haystack`.
    pub static fn new(haystack: []const u8, needle: []const u8): StrSearcher {
        if (needle.len == 0) {
            return StrSearcher {
                haystack: haystack,
                needle: needle,
                is_empty_needle: true,
                empty_pos: 0,
                empty_end: haystack.len,
                empty_match_fw: true,
                empty_match_bw: true,
                two_way: TwoWaySearcher {
                    crit_pos: 0,
                    crit_pos_back: 0,
                    period: 1,
                    byteset: 0,
                    position: 0,
                    end: 0,
                    memory: 0,
                    memory_back: 0,
                },
            };
        }
        return StrSearcher {
            haystack: haystack,
            needle: needle,
            is_empty_needle: false,
            empty_pos: 0,
            empty_end: 0,
            empty_match_fw: false,
            empty_match_bw: false,
            two_way: TwoWaySearcher.new(needle, haystack.len),
        };
    }

    /// Return the next `SearchStep` moving forward through `haystack`.
    pub fn next(*_): SearchStep {
        if (_.is_empty_needle) {
            if (_.empty_match_fw) {
                _.empty_match_fw = false;
                if (_.empty_pos <= _.empty_end) {
                    return SearchStep { .Match = MatchSpan { start: _.empty_pos, end: _.empty_pos } };
                }
                return .Done;
            }
            if (_.empty_pos >= _.empty_end) return .Done;
            let start = _.empty_pos;
            let clen = std.unicode.utf8ByteSequenceLength(_.haystack[start]) catch 1;
            let next_pos = if (start + clen <= _.empty_end) start + clen else _.empty_end;
            _.empty_pos = next_pos;
            _.empty_match_fw = true;
            return SearchStep { .Reject = MatchSpan { start: start, end: next_pos } };
        }
        let is_long = _.two_way.isLongPeriod();
        return _.two_way.nextStep(_.haystack, _.needle, is_long);
    }

    /// Return the next `SearchStep` moving backward through `haystack`.
    pub fn nextBack(*_): SearchStep {
        if (_.is_empty_needle) {
            if (_.empty_match_bw) {
                _.empty_match_bw = false;
                if (_.empty_end >= _.empty_pos) {
                    return SearchStep { .Match = MatchSpan { start: _.empty_end, end: _.empty_end } };
                }
                return .Done;
            }
            if (_.empty_end <= _.empty_pos) return .Done;
            let end_pos = _.empty_end;
            let prev = end_pos - 1;
            while (prev > _.empty_pos && (_.haystack[prev] & 0xC0) == 0x80) {
                prev -= 1;
            }
            _.empty_end = prev;
            _.empty_match_bw = true;
            return SearchStep { .Reject = MatchSpan { start: prev, end: end_pos } };
        }
        let is_long = _.two_way.isLongPeriod();
        return _.two_way.nextBackStep(_.haystack, _.needle, is_long);
    }

    /// Advance forward to the next `MatchSpan`, skipping all `Reject` steps.
    pub fn nextMatch(*_): MatchSpan? {
        while (true) {
            let step = _.next();
            switch (step) {
                .Match => |span| return span,
                .Reject => continue,
                .Done => return null,
            }
        }
    }

    /// Advance backward to the previous `MatchSpan`, skipping all `Reject` steps.
    pub fn nextMatchBack(*_): MatchSpan? {
        while (true) {
            let step = _.nextBack();
            switch (step) {
                .Match => |span| return span,
                .Reject => continue,
                .Done => return null,
            }
        }
    }
}

/// Forward iterator yielding all non-overlapping match start indices of `needle` in `haystack`.
pub struct MatchIter {
    pub haystack: []const u8,
    pub needle: []const u8,
    pub searcher: TwoWaySearcher,
    pub is_long: bool,
    pub done: bool,

    pub static fn init(haystack: []const u8, needle: []const u8): MatchIter {
        let s = if (needle.len > 0) TwoWaySearcher.new(needle, haystack.len) else TwoWaySearcher {
            crit_pos: 0, crit_pos_back: 0, period: 1, byteset: 0, position: 0, end: haystack.len, memory: 0, memory_back: 0,
        };
        return MatchIter {
            haystack: haystack,
            needle: needle,
            searcher: s,
            is_long: s.isLongPeriod(),
            done: needle.len == 0 || haystack.len < needle.len,
        };
    }

    pub fn next(*_): usize? {
        if (_.done) return null;
        if (span := _.searcher.nextMatch(_.haystack, _.needle, _.is_long)) {
            return span.start;
        }
        _.done = true;
        return null;
    }
}

/// Reverse iterator yielding all non-overlapping match start indices from right to left.
pub struct RevMatchIter {
    pub haystack: []const u8,
    pub needle: []const u8,
    pub searcher: TwoWaySearcher,
    pub is_long: bool,
    pub done: bool,

    pub static fn init(haystack: []const u8, needle: []const u8): RevMatchIter {
        let s = if (needle.len > 0) TwoWaySearcher.new(needle, haystack.len) else TwoWaySearcher {
            crit_pos: 0, crit_pos_back: 0, period: 1, byteset: 0, position: 0, end: haystack.len, memory: 0, memory_back: 0,
        };
        return RevMatchIter {
            haystack: haystack,
            needle: needle,
            searcher: s,
            is_long: s.isLongPeriod(),
            done: needle.len == 0 || haystack.len < needle.len,
        };
    }

    pub fn next(*_): usize? {
        if (_.done) return null;
        if (span := _.searcher.nextBackMatch(_.haystack, _.needle, _.is_long)) {
            return span.start;
        }
        _.done = true;
        return null;
    }
}

/// Forward iterator yielding all (including overlapping) match start indices.
pub struct OverlappingMatchIter {
    pub haystack: []const u8,
    pub needle: []const u8,
    pub searcher: TwoWaySearcher,
    pub is_long: bool,
    pub done: bool,

    pub static fn init(haystack: []const u8, needle: []const u8): OverlappingMatchIter {
        let s = if (needle.len > 0) TwoWaySearcher.new(needle, haystack.len) else TwoWaySearcher {
            crit_pos: 0, crit_pos_back: 0, period: 1, byteset: 0, position: 0, end: haystack.len, memory: 0, memory_back: 0,
        };
        return OverlappingMatchIter {
            haystack: haystack,
            needle: needle,
            searcher: s,
            is_long: s.isLongPeriod(),
            done: needle.len == 0 || haystack.len < needle.len,
        };
    }

    pub fn next(*_): usize? {
        if (_.done) return null;
        if (span := _.searcher.nextMatchOverlapping(_.haystack, _.needle, _.is_long)) {
            return span.start;
        }
        _.done = true;
        return null;
    }
}

/// Pure Two-Way forward search bypassing the SIMD prefilter (guaranteed O(n) worst-case).
pub fn findBytesPureTwoWay(text: []const u8, pattern: []const u8): usize? {
    if (pattern.len == 0) return 0;
    if (text.len < pattern.len) return null;
    if (pattern.len == 1) return simdFindByte(text, pattern[0]);
    let searcher = TwoWaySearcher.new(pattern, text.len);
    let is_long = searcher.isLongPeriod();
    if (span := searcher.nextMatch(text, pattern, is_long)) {
        return span.start;
    }
    return null;
}
