// packages/twoway/src/two_way.cp — Core O(n) time / O(1) space Two-Way searcher (forward & reverse)

const std = @import("std");

/// Sentinel value stored in `memory` / `memory_back` when the needle has a long period.
pub const LONG_PERIOD_SENTINEL: usize = std.math.maxInt(usize);

/// Pair of `(pos, period)` returned by maximal suffix / critical factorization computation.
pub struct MaximalSuffix {
    pub pos: usize,
    pub period: usize,
}

/// Half-open byte range `[start, end)` for a match or reject step.
pub struct MatchSpan {
    pub start: usize,
    pub end: usize,

    pub fn len(): usize {
        return _.end - _.start;
    }

    pub fn eql(other: MatchSpan): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// Incremental search step matching `core::str::pattern::SearchStep`.
pub enum SearchStep {
    /// A match spanning `[start, end)`.
    Match: MatchSpan,
    /// A non-matching region spanning `[start, end)`.
    Reject: MatchSpan,
    /// Search has reached the end of the haystack.
    Done,

    pub fn isMatch(): bool {
        return switch (_) {
            .Match => true,
            else => false,
        };
    }

    pub fn isReject(): bool {
        return switch (_) {
            .Reject => true,
            else => false,
        };
    }

    pub fn isDone(): bool {
        return switch (_) {
            .Done => true,
            else => false,
        };
    }
}

fn sliceEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

/// Stateful Two-Way substring searcher supporting independent forward (`next*`) and
/// reverse (`nextBack*`) cursors in O(n) worst-case time and O(1) auxiliary space.
pub struct TwoWaySearcher {
    /// Zero-based critical factorization position for forward search (`x = u v`, `|u| = crit_pos`).
    pub crit_pos: usize,
    /// Zero-based critical factorization position for reverse search (`x = u' v'`).
    pub crit_pos_back: usize,
    /// Exact period (short-period case) or lower bound `max(|u|, |v|) + 1` (long-period case).
    pub period: usize,
    /// 64-bit Bloom-like byte filter (`byte & 0x3f`) for fast rejection skips.
    pub byteset: u64,
    /// Current forward cursor position in haystack.
    pub position: usize,
    /// Current reverse cursor position in haystack.
    pub end: usize,
    /// Forward memorization cursor (`LONG_PERIOD_SENTINEL` denotes long-period mode).
    pub memory: usize,
    /// Reverse memorization cursor (`LONG_PERIOD_SENTINEL` denotes long-period mode).
    pub memory_back: usize,

    /// Construct a `TwoWaySearcher` for a non-empty `needle` and haystack length `haystack_len`.
    pub static fn new(needle: []const u8, haystack_len: usize): TwoWaySearcher {
        let cp = TwoWaySearcher.critParams(needle);
        let crit_pos = cp.pos;
        let period = cp.period;

        // Determine whether `u` is a suffix of `v[..period]` (Crochemore & Perrin Algorithm CP1 vs CP2).
        if (period + crit_pos <= needle.len && sliceEql(needle[0..crit_pos], needle[period..(period + crit_pos)])) {
            // Short-period case: period is exact. Compute reverse critical factorization.
            let rev_false = TwoWaySearcher.reverseMaximalSuffix(needle, period, false);
            let rev_true = TwoWaySearcher.reverseMaximalSuffix(needle, period, true);
            let max_rev = if (rev_false > rev_true) rev_false else rev_true;
            let crit_pos_back = needle.len - max_rev;

            return TwoWaySearcher {
                crit_pos: crit_pos,
                crit_pos_back: crit_pos_back,
                period: period,
                byteset: TwoWaySearcher.bytesetCreate(needle[0..period]),
                position: 0,
                end: haystack_len,
                memory: 0,
                memory_back: needle.len,
            };
        }

        // Long-period case: approximate period by `max(|u|, |v|) + 1`, no memorization needed.
        let right_len = needle.len - crit_pos;
        let approx_period = (if (crit_pos > right_len) crit_pos else right_len) + 1;
        return TwoWaySearcher {
            crit_pos: crit_pos,
            crit_pos_back: crit_pos,
            period: approx_period,
            byteset: TwoWaySearcher.bytesetCreate(needle),
            position: 0,
            end: haystack_len,
            memory: LONG_PERIOD_SENTINEL,
            memory_back: LONG_PERIOD_SENTINEL,
        };
    }

    /// Return true if this searcher is using the long-period (no-memorization) strategy.
    pub fn isLongPeriod(): bool {
        return _.memory == LONG_PERIOD_SENTINEL;
    }

    /// Reset forward and reverse cursors to search a new haystack of length `haystack_len`.
    pub fn reset(*_, needle_len: usize, haystack_len: usize) {
        _.position = 0;
        _.end = haystack_len;
        if (_.memory != LONG_PERIOD_SENTINEL) {
            _.memory = 0;
            _.memory_back = needle_len;
        }
    }

    /// Build the 64-bit byte presence mask for `bytes`.
    pub static fn bytesetCreate(bytes: []const u8): u64 {
        let mask: u64 = 0;
        for (b of bytes) {
            let shift: u6 = @intCast(b & 0x3F);
            mask |= (@as(u64, 1) << shift);
        }
        return mask;
    }

    /// Return true if `byte` passes the 64-bit byte presence filter.
    pub fn bytesetContains(byte: u8): bool {
        let shift: u6 = @intCast(byte & 0x3F);
        return ((_.byteset >> shift) & 1) != 0;
    }

    /// Compute the critical factorization `(crit_pos, period)` of `needle`.
    pub static fn critParams(needle: []const u8): MaximalSuffix {
        let m_false = TwoWaySearcher.maximalSuffix(needle, false);
        let m_true = TwoWaySearcher.maximalSuffix(needle, true);
        if (m_false.pos > m_true.pos) {
            return m_false;
        }
        return m_true;
    }

    /// Compute the lexicographically maximal suffix of `arr` under `<` (`order_greater = false`)
    /// or `>` (`order_greater = true`). Returns `(left, period)`.
    pub static fn maximalSuffix(arr: []const u8, order_greater: bool): MaximalSuffix {
        let left: usize = 0;
        let right: usize = 1;
        let offset: usize = 0;
        let period: usize = 1;

        while (right + offset < arr.len) {
            let a = arr[right + offset];
            let b = arr[left + offset];
            if ((a < b && !order_greater) || (a > b && order_greater)) {
                right += offset + 1;
                offset = 0;
                period = right - left;
            } else if (a == b) {
                if (offset + 1 == period) {
                    right += offset + 1;
                    offset = 0;
                } else {
                    offset += 1;
                }
            } else {
                left = right;
                right += 1;
                offset = 0;
                period = 1;
            }
        }
        return MaximalSuffix { pos: left, period: period };
    }

    /// Compute the maximal suffix of the reversed `arr`, stopping early once `known_period` is reached.
    pub static fn reverseMaximalSuffix(arr: []const u8, known_period: usize, order_greater: bool): usize {
        let left: usize = 0;
        let right: usize = 1;
        let offset: usize = 0;
        let period: usize = 1;
        let n = arr.len;

        while (right + offset < n) {
            let a = arr[n - (1 + right + offset)];
            let b = arr[n - (1 + left + offset)];
            if ((a < b && !order_greater) || (a > b && order_greater)) {
                right += offset + 1;
                offset = 0;
                period = right - left;
            } else if (a == b) {
                if (offset + 1 == period) {
                    right += offset + 1;
                    offset = 0;
                } else {
                    offset += 1;
                }
            } else {
                left = right;
                right += 1;
                offset = 0;
                period = 1;
            }
            if (period == known_period) {
                break;
            }
        }
        return left;
    }

    /// Advance forward to the next match of `needle` in `haystack` (MatchOnly strategy).
    pub fn nextMatch(*_, haystack: []const u8, needle: []const u8, long_period: bool): MatchSpan? {
        let needle_last = needle.len - 1;
        while (true) {
            if (_.position + needle_last >= haystack.len) {
                _.position = haystack.len;
                return null;
            }
            let tail_byte = haystack[_.position + needle_last];

            if (!_.bytesetContains(tail_byte)) {
                _.position += needle.len;
                if (!long_period) _.memory = 0;
                continue;
            }

            // Right half scan: left-to-right from `max(crit_pos, memory)`
            let start_right = if (long_period) _.crit_pos else (if (_.crit_pos > _.memory) _.crit_pos else _.memory);
            let mismatch_right = false;
            for (i of start_right..needle.len) {
                if (needle[i] != haystack[_.position + i]) {
                    _.position += i - _.crit_pos + 1;
                    if (!long_period) _.memory = 0;
                    mismatch_right = true;
                    break;
                }
            }
            if (mismatch_right) continue;

            // Left half scan: right-to-left from `crit_pos` down to `start_left`
            let start_left = if (long_period) @as(usize, 0) else _.memory;
            let mismatch_left = false;
            let idx = _.crit_pos;
            while (idx > start_left) {
                idx -= 1;
                if (needle[idx] != haystack[_.position + idx]) {
                    _.position += _.period;
                    if (!long_period) _.memory = needle.len - _.period;
                    mismatch_left = true;
                    break;
                }
            }
            if (mismatch_left) continue;

            let match_pos = _.position;
            _.position += needle.len;
            if (!long_period) _.memory = 0;
            return MatchSpan { start: match_pos, end: match_pos + needle.len };
        }
    }

    /// Advance forward to the next match, allowing overlapping matches (advances by `period`).
    pub fn nextMatchOverlapping(*_, haystack: []const u8, needle: []const u8, long_period: bool): MatchSpan? {
        let needle_last = needle.len - 1;
        while (true) {
            if (_.position + needle_last >= haystack.len) {
                _.position = haystack.len;
                return null;
            }
            let tail_byte = haystack[_.position + needle_last];

            if (!_.bytesetContains(tail_byte)) {
                _.position += needle.len;
                if (!long_period) _.memory = 0;
                continue;
            }

            let start_right = if (long_period) _.crit_pos else (if (_.crit_pos > _.memory) _.crit_pos else _.memory);
            let mismatch_right = false;
            for (i of start_right..needle.len) {
                if (needle[i] != haystack[_.position + i]) {
                    _.position += i - _.crit_pos + 1;
                    if (!long_period) _.memory = 0;
                    mismatch_right = true;
                    break;
                }
            }
            if (mismatch_right) continue;

            let start_left = if (long_period) @as(usize, 0) else _.memory;
            let mismatch_left = false;
            let idx = _.crit_pos;
            while (idx > start_left) {
                idx -= 1;
                if (needle[idx] != haystack[_.position + idx]) {
                    _.position += _.period;
                    if (!long_period) _.memory = needle.len - _.period;
                    mismatch_left = true;
                    break;
                }
            }
            if (mismatch_left) continue;

            let match_pos = _.position;
            _.position += _.period;
            if (!long_period) _.memory = needle.len - _.period;
            return MatchSpan { start: match_pos, end: match_pos + needle.len };
        }
    }

    /// Advance forward emitting both `Reject` and `Match` steps (RejectAndMatch strategy).
    pub fn nextStep(*_, haystack: []const u8, needle: []const u8, long_period: bool): SearchStep {
        let old_pos = _.position;
        let needle_last = needle.len - 1;
        while (true) {
            if (_.position + needle_last >= haystack.len) {
                _.position = haystack.len;
                if (old_pos == _.position) return .Done;
                return SearchStep { .Reject = MatchSpan { start: old_pos, end: _.position } };
            }
            if (old_pos != _.position) {
                return SearchStep { .Reject = MatchSpan { start: old_pos, end: _.position } };
            }

            let tail_byte = haystack[_.position + needle_last];
            if (!_.bytesetContains(tail_byte)) {
                _.position += needle.len;
                if (!long_period) _.memory = 0;
                continue;
            }

            let start_right = if (long_period) _.crit_pos else (if (_.crit_pos > _.memory) _.crit_pos else _.memory);
            let mismatch_right = false;
            for (i of start_right..needle.len) {
                if (needle[i] != haystack[_.position + i]) {
                    _.position += i - _.crit_pos + 1;
                    if (!long_period) _.memory = 0;
                    mismatch_right = true;
                    break;
                }
            }
            if (mismatch_right) continue;

            let start_left = if (long_period) @as(usize, 0) else _.memory;
            let mismatch_left = false;
            let idx = _.crit_pos;
            while (idx > start_left) {
                idx -= 1;
                if (needle[idx] != haystack[_.position + idx]) {
                    _.position += _.period;
                    if (!long_period) _.memory = needle.len - _.period;
                    mismatch_left = true;
                    break;
                }
            }
            if (mismatch_left) continue;

            let match_pos = _.position;
            _.position += needle.len;
            if (!long_period) _.memory = 0;
            return SearchStep { .Match = MatchSpan { start: match_pos, end: match_pos + needle.len } };
        }
    }

    /// Advance backward to the previous match of `needle` in `haystack` (MatchOnly strategy).
    pub fn nextBackMatch(*_, haystack: []const u8, needle: []const u8, long_period: bool): MatchSpan? {
        while (true) {
            if (_.end < needle.len) {
                _.end = 0;
                return null;
            }
            let start_idx = _.end - needle.len;
            let front_byte = haystack[start_idx];

            if (!_.bytesetContains(front_byte)) {
                _.end -= needle.len;
                if (!long_period) _.memory_back = needle.len;
                continue;
            }

            let crit = if (long_period) _.crit_pos_back else (if (_.crit_pos_back < _.memory_back) _.crit_pos_back else _.memory_back);
            let mismatch_left = false;
            let idx = crit;
            while (idx > 0) {
                idx -= 1;
                if (needle[idx] != haystack[start_idx + idx]) {
                    _.end -= _.crit_pos_back - idx;
                    if (!long_period) _.memory_back = needle.len;
                    mismatch_left = true;
                    break;
                }
            }
            if (mismatch_left) continue;

            let needle_end = if (long_period) needle.len else _.memory_back;
            let mismatch_right = false;
            for (i of _.crit_pos_back..needle_end) {
                if (needle[i] != haystack[start_idx + i]) {
                    _.end -= _.period;
                    if (!long_period) _.memory_back = _.period;
                    mismatch_right = true;
                    break;
                }
            }
            if (mismatch_right) continue;

            let match_pos = _.end - needle.len;
            _.end -= needle.len;
            if (!long_period) _.memory_back = needle.len;
            return MatchSpan { start: match_pos, end: match_pos + needle.len };
        }
    }

    /// Advance backward emitting both `Reject` and `Match` steps (RejectAndMatch strategy).
    pub fn nextBackStep(*_, haystack: []const u8, needle: []const u8, long_period: bool): SearchStep {
        let old_end = _.end;
        while (true) {
            if (_.end < needle.len) {
                _.end = 0;
                if (old_end == 0) return .Done;
                return SearchStep { .Reject = MatchSpan { start: 0, end: old_end } };
            }
            if (old_end != _.end) {
                return SearchStep { .Reject = MatchSpan { start: _.end, end: old_end } };
            }

            let start_idx = _.end - needle.len;
            let front_byte = haystack[start_idx];
            if (!_.bytesetContains(front_byte)) {
                _.end -= needle.len;
                if (!long_period) _.memory_back = needle.len;
                continue;
            }

            let crit = if (long_period) _.crit_pos_back else (if (_.crit_pos_back < _.memory_back) _.crit_pos_back else _.memory_back);
            let mismatch_left = false;
            let idx = crit;
            while (idx > 0) {
                idx -= 1;
                if (needle[idx] != haystack[start_idx + idx]) {
                    _.end -= _.crit_pos_back - idx;
                    if (!long_period) _.memory_back = needle.len;
                    mismatch_left = true;
                    break;
                }
            }
            if (mismatch_left) continue;

            let needle_end = if (long_period) needle.len else _.memory_back;
            let mismatch_right = false;
            for (i of _.crit_pos_back..needle_end) {
                if (needle[i] != haystack[start_idx + i]) {
                    _.end -= _.period;
                    if (!long_period) _.memory_back = _.period;
                    mismatch_right = true;
                    break;
                }
            }
            if (mismatch_right) continue;

            let match_pos = _.end - needle.len;
            _.end -= needle.len;
            if (!long_period) _.memory_back = needle.len;
            return SearchStep { .Match = MatchSpan { start: match_pos, end: match_pos + needle.len } };
        }
    }
}
