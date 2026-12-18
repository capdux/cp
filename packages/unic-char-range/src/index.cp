// Source: crates.io/unic-char-range@0.9.0 (https://github.com/open-i18n/rust-unic/, MIT/Apache-2.0) | Upstream LOC: 689 -> CP LOC: 646 (93.8%)
//
// UNIC — Unicode Character Tools — Character Range
//
// A simple, zero-allocation way to represent and iterate over a contiguous
// range of Unicode Scalar Values (`u32` code points in `0x0000..=0x10FFFF`
// excluding UTF-16 surrogates `0xD800..=0xDFFF`).
//
// Ported 1:1 from `unic-char-range` (`range.rs`, `iter.rs`, `step.rs`,
// `par_iter.rs`, `pkg_info.rs`, `iter_fused.rs`, `iter_trusted_len.rs`).

import { CpVec } from "cap:col";

// ============================================================================
// Package Metadata (mirrors `src/pkg_info.rs`)
// ============================================================================

/// The name of this package.
pub const PKG_NAME: string = "unic-char-range";

/// The version of this package.
pub const PKG_VERSION: string = "0.9.0";

/// The description of this package.
pub const PKG_DESCRIPTION: string = "UNIC — Unicode Character Tools — Character Range";

// ============================================================================
// Unicode Scalar Value & Surrogate Constants (mirrors `src/step.rs`)
// ============================================================================

/// Minimum valid Unicode Scalar Value (`U+0000`).
pub const CHAR_MIN: u32 = 0x0000;

/// Maximum valid Unicode Scalar Value (`U+10FFFF`).
pub const CHAR_MAX: u32 = 0x10FFFF;

/// Highest valid Unicode Scalar Value immediately before the surrogate range (`U+D7FF`).
pub const BEFORE_SURROGATE: u32 = 0xD7FF;

/// Lowest valid Unicode Scalar Value immediately after the surrogate range (`U+E000`).
pub const AFTER_SURROGATE: u32 = 0xE000;

/// Start of the UTF-16 surrogate code point range (inclusive, `U+D800`).
pub const SURROGATE_START: u32 = 0xD800;

/// End of the UTF-16 surrogate code point range (exclusive, `U+E000`).
pub const SURROGATE_END: u32 = 0xE000;

/// Number of excluded surrogate code points (`0xE000 - 0xD800 = 2048`).
pub const SURROGATE_LEN: u32 = 0x0800;

/// Highest code point in assigned normal Unicode Planes (Planes 0, 1, 2: `U+2FFFF`).
pub const ASSIGNED_NORMAL_PLANES_MAX: u32 = 0x2FFFF;

/// Total number of valid Unicode Scalar Values (`0x110000 - 0x0800 = 1_112_064`).
pub const TOTAL_UNICODE_SCALARS: usize = 1112064;

/// Returns `true` if `cp` is a valid Unicode Scalar Value
/// (`0x0000..=0xD7FF` or `0xE000..=0x10FFFF`).
pub fn isValidScalar(cp: u32): bool {
    return (cp <= BEFORE_SURROGATE) || (cp >= AFTER_SURROGATE && cp <= CHAR_MAX);
}

/// Step a Unicode Scalar Value one step forward towards `CHAR_MAX`,
/// automatically skipping the surrogate range `0xD800..=0xDFFF`.
///
/// Mirrors `unic_char_range::step::forward`.
pub fn stepForward(ch: u32): u32 {
    if (ch == BEFORE_SURROGATE) {
        return AFTER_SURROGATE;
    }
    return ch + 1;
}

/// Step a Unicode Scalar Value one step backward towards `CHAR_MIN` (`'\0'`),
/// automatically skipping the surrogate range `0xD800..=0xDFFF`.
///
/// Mirrors `unic_char_range::step::backward`.
pub fn stepBackward(ch: u32): u32 {
    if (ch == AFTER_SURROGATE) {
        return BEFORE_SURROGATE;
    }
    return ch - 1;
}

// ============================================================================
// Ordering, Bounds, and SizeHint Types
// ============================================================================

/// Result of comparing a `CharRange` against a character (mirrors `core::cmp::Ordering`).
pub enum Ordering {
    /// The range lies strictly before the character (`high < ch`).
    Less,
    /// The character is contained within the range (`low <= ch <= high`).
    Equal,
    /// The range lies strictly after the character (`low > ch`).
    Greater,

    /// Returns `true` if `self` is `Ordering.Less`.
    pub fn isLt(): bool {
        return _ == Ordering.Less;
    }

    /// Returns `true` if `self` is `Ordering.Equal`.
    pub fn isEq(): bool {
        return _ == Ordering.Equal;
    }

    /// Returns `true` if `self` is `Ordering.Greater`.
    pub fn isGt(): bool {
        return _ == Ordering.Greater;
    }
}

/// Bound kind for constructing a `CharRange` via `CharRange.bound`
/// (mirrors `std::ops::Bound<char>`).
pub enum BoundKind {
    /// An inclusive bound.
    Included,
    /// An exclusive bound.
    Excluded,
    /// An infinite (unbounded) endpoint.
    Unbounded,
}

/// A single endpoint bound for `CharRange.bound`.
pub struct CharBound {
    pub kind: BoundKind = BoundKind.Unbounded;
    pub value: u32 = 0;

    /// Constructs an inclusive character bound.
    pub static fn included(ch: u32): CharBound {
        return CharBound { kind: BoundKind.Included, value: ch };
    }

    /// Constructs an exclusive character bound.
    pub static fn excluded(ch: u32): CharBound {
        return CharBound { kind: BoundKind.Excluded, value: ch };
    }

    /// Constructs an unbounded endpoint.
    pub static fn unbounded(): CharBound {
        return CharBound { kind: BoundKind.Unbounded, value: 0 };
    }
}

/// Exact size hint returned by `CharIter.sizeHint`
/// (mirrors `Iterator::size_hint` -> `(usize, Option<usize>)`).
pub struct SizeHint {
    pub lower: usize = 0;
    pub upper: usize? = null;
}

/// Contiguous compact index range `[start..end)` with the surrogate gap collapsed
/// (mirrors `CharRange::compact_range` in `src/par_iter.rs`).
pub struct CompactRange {
    pub start: u32 = 0;
    pub end: u32 = 0;

    /// Returns the number of scalar values in this compact range.
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return (_.end - _.start) as usize;
    }

    /// Returns `true` if the compact range is empty.
    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    /// Maps a compact index `c` back to its Unicode Scalar Value by
    /// re-inserting the surrogate gap (`SURROGATE_LEN`).
    pub static fn toScalar(compact_idx: u32): u32 {
        if (compact_idx > BEFORE_SURROGATE) {
            return compact_idx + SURROGATE_LEN;
        }
        return compact_idx;
    }

    /// Maps a valid Unicode Scalar Value `ch` to its compact index.
    pub static fn fromScalar(ch: u32): u32 {
        if (ch >= AFTER_SURROGATE) {
            return ch - SURROGATE_LEN;
        }
        return ch;
    }
}

/// Pair of `CharRange` values produced by `CharRange.splitAt`.
pub struct CharRangePair {
    pub left: CharRange = CharRange.empty();
    pub right: CharRange = CharRange.empty();
}

// ============================================================================
// CharRange (mirrors `src/range.rs`)
// ============================================================================

/// A range of Unicode Scalar Values (`u32` code points).
///
/// If constructed in reverse order, such that `self.high` is ordered before
/// `self.low`, the range is empty. If you want to iterate in decreasing order,
/// use `.iter().rev()`. All empty ranges are considered equal no matter their
/// internal `low`/`high` fields.
pub struct CharRange {
    /// The lowest character in this range (inclusive).
    pub low: u32 = CHAR_MAX;
    /// The highest character in this range (inclusive).
    pub high: u32 = CHAR_MIN;

    /// Construct a closed range of characters `[start..=stop]`.
    ///
    /// If `stop` is ordered before `start`, the resulting range will be empty.
    pub static fn closed(start: u32, stop: u32): CharRange {
        return CharRange { low: start, high: stop };
    }

    /// Construct a half-open (right) range of characters `[start..stop)`.
    pub static fn openRight(start: u32, stop: u32): CharRange {
        let it = CharRange.closed(start, stop).iter();
        const _discard = it.nextBack();
        return it.toRange();
    }

    /// Construct a half-open (left) range of characters `(start..=stop]`.
    pub static fn openLeft(start: u32, stop: u32): CharRange {
        let it = CharRange.closed(start, stop).iter();
        const _discard = it.next();
        return it.toRange();
    }

    /// Construct a fully open range of characters `(start..stop)`.
    pub static fn open(start: u32, stop: u32): CharRange {
        let it = CharRange.closed(start, stop).iter();
        const _d1 = it.next();
        const _d2 = it.nextBack();
        return it.toRange();
    }

    /// Construct a range of characters from arbitrary `CharBound` endpoints.
    ///
    /// Mirrors `CharRange::bound(Bound<char>, Bound<char>)`.
    pub static fn bound(start: CharBound, stop: CharBound): CharRange {
        let s_kind = start.kind;
        let s_val = start.value;
        if (s_kind == BoundKind.Unbounded) {
            s_kind = BoundKind.Included;
            s_val = CHAR_MIN;
        }
        let e_kind = stop.kind;
        let e_val = stop.value;
        if (e_kind == BoundKind.Unbounded) {
            e_kind = BoundKind.Included;
            e_val = CHAR_MAX;
        }
        if (s_kind == BoundKind.Included && e_kind == BoundKind.Included) {
            return CharRange.closed(s_val, e_val);
        }
        if (s_kind == BoundKind.Excluded && e_kind == BoundKind.Excluded) {
            return CharRange.open(s_val, e_val);
        }
        if (s_kind == BoundKind.Included && e_kind == BoundKind.Excluded) {
            return CharRange.openRight(s_val, e_val);
        }
        return CharRange.openLeft(s_val, e_val);
    }

    /// Construct a range over all Unicode characters (Unicode Scalar Values).
    pub static fn all(): CharRange {
        return CharRange.closed(CHAR_MIN, CHAR_MAX);
    }

    /// Construct a range over all characters of *assigned* normal Unicode Planes:
    /// - Plane 0: Basic Multilingual Plane (BMP)
    /// - Plane 1: Supplementary Multilingual Plane (SMP)
    /// - Plane 2: Supplementary Ideographic Plane (SIP)
    ///
    /// Mirrors `CharRange::assigned_normal_planes`.
    pub static fn assignedNormalPlanes(): CharRange {
        return CharRange.closed(CHAR_MIN, ASSIGNED_NORMAL_PLANES_MAX);
    }

    /// Construct a canonical empty `CharRange`.
    pub static fn empty(): CharRange {
        return CharRange { low: CHAR_MAX, high: CHAR_MIN };
    }

    /// Construct a `CharRange` containing a single character `[ch..=ch]`.
    pub static fn single(ch: u32): CharRange {
        return CharRange { low: ch, high: ch };
    }

    /// Returns `true` if this range includes the character `ch`.
    pub fn contains(ch: u32): bool {
        if (_.low > _.high) {
            return false;
        }
        if (!isValidScalar(ch)) {
            return false;
        }
        return _.low <= ch && ch <= _.high;
    }

    /// Determine the ordering of this range and a character `ch`.
    ///
    /// Returns `null` if the range is empty (safe non-panicking variant).
    pub fn tryCmpChar(ch: u32): Ordering? {
        if (_.isEmpty()) {
            return null;
        }
        if (_.high < ch) {
            return Ordering.Less;
        }
        if (_.low > ch) {
            return Ordering.Greater;
        }
        return Ordering.Equal;
    }

    /// Determine the ordering of this range and a character `ch`.
    ///
    /// Mirrors `CharRange::cmp_char`. For non-empty ranges returns `Less`,
    /// `Equal`, or `Greater`. For empty ranges returns `Greater` (never `Equal`).
    pub fn cmpChar(ch: u32): Ordering {
        if (_.isEmpty()) {
            return Ordering.Greater;
        }
        if (_.high < ch) {
            return Ordering.Less;
        }
        if (_.low > ch) {
            return Ordering.Greater;
        }
        return Ordering.Equal;
    }

    /// Returns the exact number of Unicode Scalar Values in this range.
    pub fn len(): usize {
        return _.iter().len();
    }

    /// Returns `true` if this range contains no characters (`low > high`).
    pub fn isEmpty(): bool {
        return _.low > _.high;
    }

    /// Creates a double-ended, exact-size, fused iterator over this range.
    pub fn iter(): CharIter {
        return CharIter.fromRange(CharRange { low: _.low, high: _.high });
    }

    /// Equality comparison where all empty ranges are considered equal,
    /// mirroring `impl PartialEq for CharRange`.
    pub fn equals(other: CharRange): bool {
        if (_.isEmpty() && other.isEmpty()) {
            return true;
        }
        return _.low == other.low && _.high == other.high;
    }

    /// Computes the surrogate-collapsed compact index range `[start..end)`
    /// mirroring `CharRange::compact_range` in `src/par_iter.rs`.
    pub fn compactRange(): CompactRange {
        if (_.isEmpty()) {
            return CompactRange { start: 0, end: 0 };
        }
        const start_c = CompactRange.fromScalar(_.low);
        const end_c = CompactRange.fromScalar(_.high) + 1;
        return CompactRange { start: start_c, end: end_c };
    }

    /// Returns the `index`-th character in this range in O(1) time, or `null`
    /// if `index >= len()`.
    pub fn nth(index: usize): u32? {
        const cr = _.compactRange();
        if (index >= cr.len()) {
            return null;
        }
        return CompactRange.toScalar(cr.start + (index as u32));
    }

    /// Splits this range at `mid` elements into two disjoint sub-ranges
    /// (`left` has `min(mid, len)` elements, `right` has the remainder).
    /// Useful for parallel/chunked traversal mirroring `par_iter.rs`.
    pub fn splitAt(mid: usize): CharRangePair {
        const total = _.len();
        if (mid == 0) {
            return CharRangePair {
                left: CharRange.empty(),
                right: CharRange { low: _.low, high: _.high },
            };
        }
        if (mid >= total) {
            return CharRangePair {
                left: CharRange { low: _.low, high: _.high },
                right: CharRange.empty(),
            };
        }
        const cr = _.compactRange();
        const left_high = CompactRange.toScalar(cr.start + (mid as u32) - 1);
        const right_low = CompactRange.toScalar(cr.start + (mid as u32));
        return CharRangePair {
            left: CharRange.closed(_.low, left_high),
            right: CharRange.closed(right_low, _.high),
        };
    }
}

// ============================================================================
// CharIter (mirrors `src/iter.rs`, `iter_fused.rs`, `iter_trusted_len.rs`)
// ============================================================================

/// A double-ended, exact-size, fused iterator over a range of Unicode code points.
///
/// Constructed via `CharRange.iter()` or `CharIter.fromRange(range)`.
/// Automatically skips the UTF-16 surrogate range `U+D800..=U+DFFF` in both
/// forward (`next`) and reverse (`nextBack`) directions.
pub struct CharIter {
    /// The lowest uniterated character (inclusive).
    /// Iteration is finished if `low > high`.
    pub low: u32 = CHAR_MAX;
    /// The highest uniterated character (inclusive).
    /// Iteration is finished if `high < low`.
    pub high: u32 = CHAR_MIN;

    /// Constructs a `CharIter` from a `CharRange` (mirrors `From<CharRange> for CharIter`).
    pub static fn fromRange(range: CharRange): CharIter {
        return CharIter { low: range.low, high: range.high };
    }

    /// Converts the remaining uniterated portion back into a `CharRange`
    /// (mirrors `From<CharIter> for CharRange`).
    pub fn toRange(): CharRange {
        return CharRange { low: _.low, high: _.high };
    }

    /// Advances `low` by one scalar value. When `low == CHAR_MAX`, sets
    /// `high = 0` so `low > high` marks the iterator finished.
    fn stepForwardInternal(*_) {
        if (_.low == CHAR_MAX) {
            _.high = CHAR_MIN;
        } else {
            _.low = stepForward(_.low);
        }
    }

    /// Moves `high` back by one scalar value. When `high == 0`, sets
    /// `low = CHAR_MAX` so `low > high` marks the iterator finished.
    fn stepBackwardInternal(*_) {
        if (_.high == CHAR_MIN) {
            _.low = CHAR_MAX;
        } else {
            _.high = stepBackward(_.high);
        }
    }

    /// Returns `true` if no characters remain in the iterator.
    pub fn isFinished(): bool {
        return _.low > _.high;
    }

    /// ExactSizeIterator `is_empty` (mirrors `ExactSizeIterator::is_empty`).
    pub fn isEmpty(): bool {
        return _.low > _.high;
    }

    /// Advances the iterator from the front and returns the next Unicode Scalar Value,
    /// or `null` when finished (fused: always returns `null` once exhausted).
    pub fn next(*_): u32? {
        if (_.isFinished()) {
            return null;
        }
        const ch = _.low;
        _.stepForwardInternal();
        return ch;
    }

    /// Advances the iterator from the back and returns the highest remaining
    /// Unicode Scalar Value, or `null` when finished (mirrors `DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): u32? {
        if (_.isFinished()) {
            return null;
        }
        const ch = _.high;
        _.stepBackwardInternal();
        return ch;
    }

    /// Peeks at the next character from the front without consuming it.
    pub fn peek(): u32? {
        if (_.isFinished()) {
            return null;
        }
        return _.low;
    }

    /// Peeks at the next character from the back without consuming it.
    pub fn peekBack(): u32? {
        if (_.isFinished()) {
            return null;
        }
        return _.high;
    }

    /// Returns the exact number of remaining characters in the iterator
    /// (mirrors `ExactSizeIterator::len`), accounting for the surrogate gap.
    pub fn len(): usize {
        if (_.isFinished()) {
            return 0;
        }
        const start: u32 = _.low;
        const end: u32 = _.high + 1;
        const naive_len: u32 = end - start;
        if (start <= SURROGATE_START && SURROGATE_END <= end) {
            return (naive_len - SURROGATE_LEN) as usize;
        }
        return naive_len as usize;
    }

    /// Returns the exact `(lower, Some(upper))` bounds on the remaining length
    /// (mirrors `Iterator::size_hint` and `TrustedLen`).
    pub fn sizeHint(): SizeHint {
        const remaining = _.len();
        return SizeHint { lower: remaining, upper: remaining };
    }

    /// Returns the last element of the iterator in O(1) time without stepping
    /// (mirrors `Iterator::last`).
    pub fn last(): u32? {
        if (_.isFinished()) {
            return null;
        }
        return _.high;
    }

    /// Returns the maximum element in the iterator (mirrors `Iterator::max`).
    pub fn max(): u32? {
        return _.last();
    }

    /// Returns the minimum element in the iterator (mirrors `Iterator::min`).
    pub fn min(*_): u32? {
        return _.next();
    }

    /// Advances the iterator by `n` elements in O(1) time and returns the
    /// `n`-th element (0-indexed), or `null` if fewer than `n + 1` elements remain.
    pub fn nth(*_, n: usize): u32? {
        const remaining = _.len();
        if (n >= remaining) {
            _.low = CHAR_MAX;
            _.high = CHAR_MIN;
            return null;
        }
        const cr = _.toRange().compactRange();
        const ch = CompactRange.toScalar(cr.start + (n as u32));
        if (n + 1 >= remaining) {
            _.low = CHAR_MAX;
            _.high = CHAR_MIN;
        } else {
            _.low = CompactRange.toScalar(cr.start + (n as u32) + 1);
        }
        return ch;
    }

    /// Consumes the iterator and returns the total count of remaining characters.
    pub fn count(*_): usize {
        const n = _.len();
        _.low = CHAR_MAX;
        _.high = CHAR_MIN;
        return n;
    }

    /// Returns a reversed iterator wrapper yielding characters from `high` down to `low`.
    pub fn rev(): RevCharIter {
        return RevCharIter { inner: CharIter { low: _.low, high: _.high } };
    }

    /// Collects all remaining characters into a `CpVec<u32>`.
    pub fn collect(*_): CpVec<u32> {
        let out = CpVec<u32>.new();
        while (!_.isFinished()) {
            const ch = _.low;
            _.stepForwardInternal();
            out.push(ch);
        }
        return out;
    }
}

/// Reversed adapter over `CharIter` (mirrors `core::iter::Rev<CharIter>`).
pub struct RevCharIter {
    pub inner: CharIter = CharIter.fromRange(CharRange.empty());

    /// Returns the next character from the back of the underlying `CharIter`.
    pub fn next(*_): u32? {
        return _.inner.nextBack();
    }

    /// Returns the next character from the front of the underlying `CharIter`.
    pub fn nextBack(*_): u32? {
        return _.inner.next();
    }

    /// Returns the exact number of remaining characters.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if no characters remain.
    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    /// Collects all remaining characters in descending order into a `CpVec<u32>`.
    pub fn collect(*_): CpVec<u32> {
        let out = CpVec<u32>.new();
        while (!_.inner.isFinished()) {
            const ch = _.inner.high;
            _.inner.stepBackwardInternal();
            out.push(ch);
        }
        return out;
    }
}

// ============================================================================
// Macro-equivalent Convenience Constructors (mirrors `src/macros.rs`)
// ============================================================================

/// Equivalent to Rust `chars!(start..=stop)`.
pub fn charsClosed(start: u32, stop: u32): CharRange {
    return CharRange.closed(start, stop);
}

/// Equivalent to Rust `chars!(start..stop)`.
pub fn charsOpenRight(start: u32, stop: u32): CharRange {
    return CharRange.openRight(start, stop);
}

/// Equivalent to Rust `chars!(..)`.
pub fn charsAll(): CharRange {
    return CharRange.all();
}
