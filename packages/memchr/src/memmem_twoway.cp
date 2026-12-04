// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Two-Way substring search algorithm (`TwoWayFinder`, `TwoWayFinderRev`, `Shift`,
// `Suffix`, `ApproximateByteSet`), Shift-Or (`ShiftOrFinder`), and migrated
// `macro_rules! assert_suffix_min!` / `assert_suffix_max!`, mirrored from
// `src/arch/all/twoway.rs` and `src/arch/all/shiftor.rs`.

import { is_equal, is_prefix, is_suffix } from "./memmem_rabinkarp.cp";
import { Pre } from "./memmem_packedpair.cp";

const FEATURE_ALLOC: bool = true;

// ============================================================================
// ApproximateByteSet (64-bit Bloom Filter for Boyer-Moore Last-Byte Skipping)
// ============================================================================

/// A 64-bit approximate byte set used as a quick prefilter inside Two-Way.
///
/// Bit `i` is set if and only if `b % 64 == i` for at least one byte `b` in the
/// needle. If the last byte at the current candidate window is NOT in this set,
/// Two-Way can safely skip ahead by the entire needle length.
///
/// Mirrors Rust `memchr::arch::all::twoway::ApproximateByteSet`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct ApproximateByteSet {
    /// 64-bit residue bitmask.
    bits: u64,

    /// Builds an `ApproximateByteSet` from every byte in `needle`.
    pub static fn new(needle: []const u8): ApproximateByteSet {
        let mask: u64 = 0;
        let i: usize = 0;
        while (i < needle.len) : (i += 1) {
            const bit: u6 = (needle[i] & 63) as u6;
            mask |= (1 as u64) << bit;
        }
        return ApproximateByteSet { bits: mask };
    }

    /// Returns `true` if `byte` might be in the needle (zero false negatives).
    pub fn contains(byte: u8): bool {
        const bit: u6 = (byte & 63) as u6;
        return (_.bits & ((1 as u64) << bit)) != 0;
    }

    /// Returns the raw 64-bit mask.
    pub fn raw(): u64 {
        return _.bits;
    }
}

// ============================================================================
// Critical Factorization: `SuffixKind`, `SuffixOrdering`, `Suffix`, `Shift`
// ============================================================================

/// Direction/extremum of lexicographic suffix to extract for critical factorization.
///
/// Mirrors Rust `memchr::arch::all::twoway::SuffixKind`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum SuffixKind {
    /// Extract the minimal lexicographic suffix (inverted alphabet order).
    Minimal,
    /// Extract the maximal lexicographic suffix (standard alphabet order).
    Maximal,
}

/// Comparison decision when advancing candidate suffixes in Maximal-Suffix algorithm.
///
/// Mirrors Rust `memchr::arch::all::twoway::SuffixOrdering`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum SuffixOrdering {
    /// Candidate suffix strictly beats the current best suffix.
    Accept,
    /// Candidate suffix is strictly worse; skip ahead past it.
    Skip,
    /// Bytes are equal; continue comparing subsequent offsets.
    Push,
}

/// Compares `current` and `candidate` bytes according to `kind`.
pub fn suffix_kind_cmp(kind: SuffixKind, current: u8, candidate: u8): SuffixOrdering {
    switch (kind) {
        .Minimal => {
            if (candidate < current) {
                return SuffixOrdering.Accept;
            }
            if (candidate > current) {
                return SuffixOrdering.Skip;
            }
            return SuffixOrdering.Push;
        },
        .Maximal => {
            if (candidate > current) {
                return SuffixOrdering.Accept;
            }
            if (candidate < current) {
                return SuffixOrdering.Skip;
            }
            return SuffixOrdering.Push;
        },
    }
}

/// A suffix extracted from a needle along with its period lower bound.
///
/// Mirrors Rust `memchr::arch::all::twoway::Suffix`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Suffix {
    /// Starting position (inclusive for forward, exclusive end for reverse).
    pub pos: usize,
    /// Period of this suffix (`<= period(needle)`).
    pub period: usize,

    /// Computes the forward minimal or maximal suffix of `needle` in `O(m)` time.
    pub static fn forward(needle: []const u8, kind: SuffixKind): Suffix {
        let suffix = Suffix { pos: 0, period: 1 };
        let candidate_start: usize = 1;
        let offset: usize = 0;

        while (candidate_start + offset < needle.len) {
            const current = needle[suffix.pos + offset];
            const candidate = needle[candidate_start + offset];
            switch (suffix_kind_cmp(kind, current, candidate)) {
                .Accept => {
                    suffix = Suffix { pos: candidate_start, period: 1 };
                    candidate_start += 1;
                    offset = 0;
                },
                .Skip => {
                    candidate_start += offset + 1;
                    offset = 0;
                    suffix.period = candidate_start - suffix.pos;
                },
                .Push => {
                    if (offset + 1 == suffix.period) {
                        candidate_start += suffix.period;
                        offset = 0;
                    } else {
                        offset += 1;
                    }
                },
            }
        }
        return suffix;
    }

    /// Computes the reverse minimal or maximal suffix of `needle` in `O(m)` time.
    pub static fn reverse(needle: []const u8, kind: SuffixKind): Suffix {
        let suffix = Suffix { pos: needle.len, period: 1 };
        if (needle.len <= 1) {
            return suffix;
        }
        let candidate_start: usize = needle.len - 1;
        let offset: usize = 0;

        while (offset < candidate_start) {
            const current = needle[suffix.pos - offset - 1];
            const candidate = needle[candidate_start - offset - 1];
            switch (suffix_kind_cmp(kind, current, candidate)) {
                .Accept => {
                    suffix = Suffix { pos: candidate_start, period: 1 };
                    candidate_start -= 1;
                    offset = 0;
                },
                .Skip => {
                    candidate_start -= offset + 1;
                    offset = 0;
                    suffix.period = suffix.pos - candidate_start;
                },
                .Push => {
                    if (offset + 1 == suffix.period) {
                        candidate_start -= suffix.period;
                        offset = 0;
                    } else {
                        offset += 1;
                    }
                },
            }
        }
        return suffix;
    }
}

/// Discriminant for Two-Way shift strategy (`Small` periodic vs `Large` non-periodic).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum ShiftKind {
    /// Small period: `period(v) == period(needle)`, shift by exact `period`.
    Small,
    /// Large period: `period(needle) >= len/2`, shift by `max(critical_pos, len - critical_pos)`.
    Large,
}

/// Precomputed Two-Way shift parameters.
///
/// Mirrors Rust `memchr::arch::all::twoway::Shift`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Shift {
    /// Whether the needle has a small (exact) or large period.
    pub kind: ShiftKind,
    /// Period (when `Small`) or large shift amount (when `Large`).
    pub value: usize,

    /// Computes the forward shift for `needle` given `period_lower_bound` and `critical_pos`.
    pub static fn forward(
        needle: []const u8,
        period_lower_bound: usize,
        critical_pos: usize,
    ): Shift {
        let large = critical_pos;
        const right_len = needle.len - critical_pos;
        if (right_len > large) {
            large = right_len;
        }
        if (critical_pos * 2 >= needle.len) {
            return Shift { kind: ShiftKind.Large, value: large };
        }
        const u = needle[0..critical_pos];
        const v_prefix = needle[critical_pos .. critical_pos + period_lower_bound];
        if (!is_suffix(v_prefix, u)) {
            return Shift { kind: ShiftKind.Large, value: large };
        }
        return Shift { kind: ShiftKind.Small, value: period_lower_bound };
    }

    /// Computes the reverse shift for `needle` given `period_lower_bound` and `critical_pos`.
    pub static fn reverse(
        needle: []const u8,
        period_lower_bound: usize,
        critical_pos: usize,
    ): Shift {
        let large = critical_pos;
        const right_len = needle.len - critical_pos;
        if (right_len > large) {
            large = right_len;
        }
        if ((needle.len - critical_pos) * 2 >= needle.len) {
            return Shift { kind: ShiftKind.Large, value: large };
        }
        const v_suffix = needle[critical_pos - period_lower_bound .. critical_pos];
        const u = needle[critical_pos..needle.len];
        if (!is_prefix(v_suffix, u)) {
            return Shift { kind: ShiftKind.Large, value: large };
        }
        return Shift { kind: ShiftKind.Small, value: period_lower_bound };
    }
}

// ============================================================================
// Core `TwoWay`, `TwoWayFinder`, and `TwoWayFinderRev`
// ============================================================================

/// Internal state of a Two-Way substring searcher (`O(m)` preprocess, `O(1)` space, `O(n)` search).
///
/// Mirrors Rust `memchr::arch::all::twoway::TwoWay`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TwoWay {
    /// 64-bit Bloom filter over needle bytes.
    pub byteset: ApproximateByteSet,
    /// Critical factorization position.
    pub critical_pos: usize,
    /// Precomputed shift strategy (`Small` or `Large`).
    pub shift: Shift,
}

/// Forward substring searcher using the Crochemore-Perrin Two-Way algorithm.
///
/// Mirrors Rust `memchr::arch::all::twoway::Finder`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TwoWayFinder {
    /// Underlying Two-Way state.
    inner: TwoWay,

    /// Creates a forward Two-Way searcher for `needle`.
    pub static fn new(needle: []const u8): TwoWayFinder {
        const byteset = ApproximateByteSet.new(needle);
        const min_suffix = Suffix.forward(needle, SuffixKind.Minimal);
        const max_suffix = Suffix.forward(needle, SuffixKind.Maximal);
        let period_lower_bound = max_suffix.period;
        let crit_pos = max_suffix.pos;
        if (min_suffix.pos > max_suffix.pos) {
            period_lower_bound = min_suffix.period;
            crit_pos = min_suffix.pos;
        }
        const shift = Shift.forward(needle, period_lower_bound, crit_pos);
        return TwoWayFinder {
            inner: TwoWay {
                byteset: byteset,
                critical_pos: crit_pos,
                shift: shift,
            },
        };
    }

    /// Returns the critical factorization position.
    pub fn critical_pos(): usize {
        return _.inner.critical_pos;
    }

    /// Returns the first occurrence of `needle` in `haystack` without a prefilter.
    pub fn find(haystack: []const u8, needle: []const u8): usize? {
        switch (_.inner.shift.kind) {
            .Small => return _.find_small_no_pre(haystack, needle, _.inner.shift.value),
            .Large => return _.find_large_no_pre(haystack, needle, _.inner.shift.value),
        }
    }

    /// Returns the first occurrence of `needle` in `haystack`, accelerated by `pre`.
    pub fn find_with_prefilter(pre: *Pre, haystack: []const u8, needle: []const u8): usize? {
        switch (_.inner.shift.kind) {
            .Small => return _.find_small_pre(pre, haystack, needle, _.inner.shift.value),
            .Large => return _.find_large_pre(pre, haystack, needle, _.inner.shift.value),
        }
    }

    fn find_small_no_pre(haystack: []const u8, needle: []const u8, period: usize): usize? {
        if (needle.len == 0) {
            return 0;
        }
        const last_byte_pos = needle.len - 1;
        let pos: usize = 0;
        let shift: usize = 0;
        while (pos + needle.len <= haystack.len) {
            let i = _.inner.critical_pos;
            if (shift > i) {
                i = shift;
            }
            if (!_.inner.byteset.contains(haystack[pos + last_byte_pos])) {
                pos += needle.len;
                shift = 0;
                continue;
            }
            while (i < needle.len && needle[i] == haystack[pos + i]) {
                i += 1;
            }
            if (i < needle.len) {
                pos += i - _.inner.critical_pos + 1;
                shift = 0;
            } else {
                let j = _.inner.critical_pos;
                while (j > shift && needle[j] == haystack[pos + j]) {
                    j -= 1;
                }
                if (j <= shift && needle[shift] == haystack[pos + shift]) {
                    return pos;
                }
                pos += period;
                shift = needle.len - period;
            }
        }
        return null;
    }

    fn find_large_no_pre(haystack: []const u8, needle: []const u8, shift_val: usize): usize? {
        if (needle.len == 0) {
            return 0;
        }
        const last_byte_pos = needle.len - 1;
        let pos: usize = 0;
        while (pos + needle.len <= haystack.len) {
            if (!_.inner.byteset.contains(haystack[pos + last_byte_pos])) {
                pos += needle.len;
                continue;
            }
            let i = _.inner.critical_pos;
            while (i < needle.len && needle[i] == haystack[pos + i]) {
                i += 1;
            }
            if (i < needle.len) {
                pos += i - _.inner.critical_pos + 1;
            } else {
                let j = _.inner.critical_pos;
                let left_matched = true;
                while (j > 0) {
                    j -= 1;
                    if (needle[j] != haystack[pos + j]) {
                        left_matched = false;
                        break;
                    }
                }
                if (left_matched) {
                    return pos;
                }
                pos += shift_val;
            }
        }
        return null;
    }

    fn find_small_pre(pre: *Pre, haystack: []const u8, needle: []const u8, period: usize): usize? {
        if (needle.len == 0) {
            return 0;
        }
        const last_byte_pos = needle.len - 1;
        let pos: usize = 0;
        let shift: usize = 0;
        while (pos + needle.len <= haystack.len) {
            let i = _.inner.critical_pos;
            if (shift > i) {
                i = shift;
            }
            if (pre.is_effective()) {
                if (rel := pre.find(haystack[pos..haystack.len])) {
                    pos += rel;
                    shift = 0;
                    i = _.inner.critical_pos;
                    if (pos + needle.len > haystack.len) {
                        return null;
                    }
                } else {
                    return null;
                }
            }
            if (!_.inner.byteset.contains(haystack[pos + last_byte_pos])) {
                pos += needle.len;
                shift = 0;
                continue;
            }
            while (i < needle.len && needle[i] == haystack[pos + i]) {
                i += 1;
            }
            if (i < needle.len) {
                pos += i - _.inner.critical_pos + 1;
                shift = 0;
            } else {
                let j = _.inner.critical_pos;
                while (j > shift && needle[j] == haystack[pos + j]) {
                    j -= 1;
                }
                if (j <= shift && needle[shift] == haystack[pos + shift]) {
                    return pos;
                }
                pos += period;
                shift = needle.len - period;
            }
        }
        return null;
    }

    fn find_large_pre(pre: *Pre, haystack: []const u8, needle: []const u8, shift_val: usize): usize? {
        if (needle.len == 0) {
            return 0;
        }
        const last_byte_pos = needle.len - 1;
        let pos: usize = 0;
        while (pos + needle.len <= haystack.len) {
            if (pre.is_effective()) {
                if (rel := pre.find(haystack[pos..haystack.len])) {
                    pos += rel;
                    if (pos + needle.len > haystack.len) {
                        return null;
                    }
                } else {
                    return null;
                }
            }
            if (!_.inner.byteset.contains(haystack[pos + last_byte_pos])) {
                pos += needle.len;
                continue;
            }
            let i = _.inner.critical_pos;
            while (i < needle.len && needle[i] == haystack[pos + i]) {
                i += 1;
            }
            if (i < needle.len) {
                pos += i - _.inner.critical_pos + 1;
            } else {
                let j = _.inner.critical_pos;
                let left_matched = true;
                while (j > 0) {
                    j -= 1;
                    if (needle[j] != haystack[pos + j]) {
                        left_matched = false;
                        break;
                    }
                }
                if (left_matched) {
                    return pos;
                }
                pos += shift_val;
            }
        }
        return null;
    }
}

/// Reverse substring searcher using the Crochemore-Perrin Two-Way algorithm.
///
/// Mirrors Rust `memchr::arch::all::twoway::FinderRev`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TwoWayFinderRev {
    /// Underlying Two-Way state.
    inner: TwoWay,

    /// Creates a reverse Two-Way searcher for `needle`.
    pub static fn new(needle: []const u8): TwoWayFinderRev {
        const byteset = ApproximateByteSet.new(needle);
        const min_suffix = Suffix.reverse(needle, SuffixKind.Minimal);
        const max_suffix = Suffix.reverse(needle, SuffixKind.Maximal);
        let period_lower_bound = max_suffix.period;
        let critical_pos = max_suffix.pos;
        if (min_suffix.pos < max_suffix.pos) {
            period_lower_bound = min_suffix.period;
            critical_pos = min_suffix.pos;
        }
        const shift = Shift.reverse(needle, period_lower_bound, critical_pos);
        return TwoWayFinderRev {
            inner: TwoWay {
                byteset: byteset,
                critical_pos: critical_pos,
                shift: shift,
            },
        };
    }

    /// Returns the last occurrence of `needle` in `haystack`, or `null`.
    pub fn rfind(haystack: []const u8, needle: []const u8): usize? {
        switch (_.inner.shift.kind) {
            .Small => return _.rfind_small_imp(haystack, needle, _.inner.shift.value),
            .Large => return _.rfind_large_imp(haystack, needle, _.inner.shift.value),
        }
    }

    fn rfind_small_imp(haystack: []const u8, needle: []const u8, period: usize): usize? {
        const nlen = needle.len;
        let pos = haystack.len;
        if (nlen == 0) {
            return pos;
        }
        let shift = nlen;
        const first_byte = needle[0];
        while (pos >= nlen) {
            if (!_.inner.byteset.contains(haystack[pos - nlen])) {
                pos -= nlen;
                shift = nlen;
                continue;
            }
            let i = _.inner.critical_pos;
            if (shift < i) {
                i = shift;
            }
            while (i > 0 && needle[i - 1] == haystack[pos - nlen + i - 1]) {
                i -= 1;
            }
            if (i > 0 || first_byte != haystack[pos - nlen]) {
                pos -= _.inner.critical_pos - i + 1;
                shift = nlen;
            } else {
                let j = _.inner.critical_pos;
                while (j < shift && needle[j] == haystack[pos - nlen + j]) {
                    j += 1;
                }
                if (j >= shift) {
                    return pos - nlen;
                }
                pos -= period;
                shift = period;
            }
        }
        return null;
    }

    fn rfind_large_imp(haystack: []const u8, needle: []const u8, shift_val: usize): usize? {
        const nlen = needle.len;
        let pos = haystack.len;
        if (nlen == 0) {
            return pos;
        }
        const first_byte = needle[0];
        while (pos >= nlen) {
            if (!_.inner.byteset.contains(haystack[pos - nlen])) {
                pos -= nlen;
                continue;
            }
            let i = _.inner.critical_pos;
            while (i > 0 && needle[i - 1] == haystack[pos - nlen + i - 1]) {
                i -= 1;
            }
            if (i > 0 || first_byte != haystack[pos - nlen]) {
                pos -= _.inner.critical_pos - i + 1;
            } else {
                let j = _.inner.critical_pos;
                while (j < nlen && needle[j] == haystack[pos - nlen + j]) {
                    j += 1;
                }
                if (j == nlen) {
                    return pos - nlen;
                }
                pos -= shift_val;
            }
        }
        return null;
    }
}

// ============================================================================
// Shift-Or (Bitap) Substring Searcher (`src/arch/all/shiftor.rs`)
// ============================================================================

/// Forward substring searcher using the Shift-Or (Bitap) bit-parallel algorithm.
///
/// Supports needles up to `MAX_NEEDLE_LEN = 15` bytes (`u16` mask table of 256 entries).
/// Does not require passing the needle again at search time.
///
/// Mirrors Rust `memchr::arch::all::shiftor::Finder`.
@cfg(FEATURE_ALLOC)
@[Copy, Clone, Debug]
pub struct ShiftOrFinder {
    /// 256-entry bitmask table (`0` bit at position `i` indicates needle[i] == byte).
    masks: [256]u16,
    /// Length of the compiled needle (`<= 15`).
    needle_len: usize,

    /// Maximum supported needle length (`16 - 1 = 15`).
    pub const MAX_NEEDLE_LEN: usize = 15;

    /// Creates a new Shift-Or forward searcher for `needle`, or `null` if `needle.len > 15`.
    pub static fn new(needle: []const u8): ShiftOrFinder? {
        if (needle.len > ShiftOrFinder.MAX_NEEDLE_LEN) {
            return null;
        }
        let masks: [256]u16 = [~(0 as u16); 256];
        let i: usize = 0;
        while (i < needle.len) : (i += 1) {
            const b = needle[i] as usize;
            const shift_amt: u4 = i as u4;
            masks[b] &= ~((1 as u16) << shift_amt);
        }
        return ShiftOrFinder {
            masks: masks,
            needle_len: needle.len,
        };
    }

    /// Returns the first occurrence of the compiled needle in `haystack`, or `null`.
    pub fn find(haystack: []const u8): usize? {
        if (_.needle_len == 0) {
            return 0;
        }
        let result: u16 = ~(1 as u16);
        const match_bit: u16 = (1 as u16) << (_.needle_len as u4);
        let i: usize = 0;
        while (i < haystack.len) : (i += 1) {
            result |= _.masks[haystack[i] as usize];
            result = result << 1;
            if ((result & match_bit) == 0) {
                return i + 1 - _.needle_len;
            }
        }
        return null;
    }
}

// ============================================================================
// Migrated Rust `macro_rules!` #6 & #7: `assert_suffix_min!` & `assert_suffix_max!`
// (from `src/arch/all/twoway.rs:734-807`)
// ============================================================================

/// Result of extracting a suffix slice and period for verification.
@[Copy, Clone, Debug]
pub struct SuffixSlice {
    /// Extracted suffix slice.
    pub bytes: []const u8,
    /// Computed period.
    pub period: usize,
}

/// Convenience wrapper for computing the forward suffix slice and period.
pub fn get_suffix_forward(needle: []const u8, kind: SuffixKind): SuffixSlice {
    const s = Suffix.forward(needle, kind);
    return SuffixSlice {
        bytes: needle[s.pos..needle.len],
        period: s.period,
    };
}

/// Convenience wrapper for computing the reverse suffix slice and period.
pub fn get_suffix_reverse(needle: []const u8, kind: SuffixKind): SuffixSlice {
    const s = Suffix.reverse(needle, kind);
    return SuffixSlice {
        bytes: needle[0..s.pos],
        period: s.period,
    };
}

/// Ported from Rust `macro_rules! assert_suffix_min!` (forward, `twoway.rs:734-741`).
pub fn assert_suffix_min_forward(given: []const u8, expected: []const u8, expected_period: usize): bool {
    const got = get_suffix_forward(given, SuffixKind.Minimal);
    return is_equal(got.bytes, expected) && got.period == expected_period;
}

/// Ported from Rust `macro_rules! assert_suffix_max!` (forward, `twoway.rs:743-750`).
pub fn assert_suffix_max_forward(given: []const u8, expected: []const u8, expected_period: usize): bool {
    const got = get_suffix_forward(given, SuffixKind.Maximal);
    return is_equal(got.bytes, expected) && got.period == expected_period;
}

/// Ported from Rust `macro_rules! assert_suffix_min!` (reverse, `twoway.rs:791-798`).
pub fn assert_suffix_min_reverse(given: []const u8, expected: []const u8, expected_period: usize): bool {
    const got = get_suffix_reverse(given, SuffixKind.Minimal);
    return is_equal(got.bytes, expected) && got.period == expected_period;
}

/// Ported from Rust `macro_rules! assert_suffix_max!` (reverse, `twoway.rs:800-807`).
pub fn assert_suffix_max_reverse(given: []const u8, expected: []const u8, expected_period: usize): bool {
    const got = get_suffix_reverse(given, SuffixKind.Maximal);
    return is_equal(got.bytes, expected) && got.period == expected_period;
}
