// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Iterator sources, lazy buffering, reference-counted & tee iterators, and range indexing
// (1:1 port from itertools-0.13.0/src/{sources.rs, repeatn.rs, concat_impl.rs,
//  lazy_buffer.rs, rciter_impl.rs, tee.rs, iter_index.rs}).

import {
    SizeHint,
    SliceIter,
    Iterator,
    DoubleEndedIterator,
    ExactSizeIterator,
    FusedIterator,
    sizeHintAddScalar,
    saturatingSub,
} from "./types.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. `Unfold` & `Iterate` (`sources.rs`)
// ============================================================================

/// An iterator that passes mutable state to a closure and yields the result (`sources.rs`).
@[Copy, Clone, Debug]
pub struct Unfold {
    pub state: i64,
    pub step_fn: fn(*i64): i64?,

    /// Creates a new `Unfold` iterator with initial `state` and closure `f`.
    pub static fn new(initial_state: i64, f: fn(*i64): i64?): Unfold {
        return Unfold {
            state: initial_state,
            step_fn: f,
        };
    }

    /// Advances the unfold state machine and yields the next item.
    pub fn next(*_): i64? {
        return (_.step_fn)(&_.state);
    }

    /// Returns an unbounded size hint `(0, null)`.
    pub fn size_hint(): SizeHint {
        return SizeHint.unbounded();
    }
}

impl Iterator for Unfold {
    fn next(*_): i64? {
        return (_.step_fn)(&_.state);
    }

    fn size_hint(): SizeHint {
        return SizeHint.unbounded();
    }
}

/// Creates a new unfold source with the specified closure as the "iterator function"
/// and an initial state to eventually pass to the closure (`sources::unfold`).
pub fn unfoldSource(initial_state: i64, f: fn(*i64): i64?): Unfold {
    return Unfold.new(initial_state, f);
}

/// An iterator that repeatedly applies a given function, starting from a given seed value (`sources.rs`).
@[Copy, Clone, Debug]
pub struct Iterate {
    pub state: i64,
    pub has_started: bool,
    pub next_fn: fn(i64): i64,

    /// Creates a new `Iterate` starting at `seed` and advancing via `f`.
    pub static fn new(seed: i64, f: fn(i64): i64): Iterate {
        return Iterate {
            state: seed,
            has_started: false,
            next_fn: f,
        };
    }

    /// Yields the current seed on the first call, then applies `next_fn` on each subsequent call.
    pub fn next(*_): i64? {
        if (!_.has_started) {
            _.has_started = true;
            return _.state;
        }
        _.state = (_.next_fn)(_.state);
        return _.state;
    }

    /// Infinite iterator size hint `(usize::MAX, null)`.
    pub fn size_hint(): SizeHint {
        return SizeHint.new(~(0 as usize), null);
    }
}

impl Iterator for Iterate {
    fn next(*_): i64? {
        if (!_.has_started) {
            _.has_started = true;
            return _.state;
        }
        _.state = (_.next_fn)(_.state);
        return _.state;
    }

    fn size_hint(): SizeHint {
        return SizeHint.new(~(0 as usize), null);
    }
}

/// Creates a new iterator that infinitely applies function to value and yields results (`sources::iterate`).
pub fn iterateSource(initial_value: i64, f: fn(i64): i64): Iterate {
    return Iterate.new(initial_value, f);
}

// ============================================================================
// 2. `RepeatN` (`repeatn.rs`)
// ============================================================================

/// An iterator that produces `n` repetitions of an element and then ends (`repeatn.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RepeatN<A> {
    pub elt: A?,
    pub n: usize,

    /// Creates an iterator that produces `element` `n` times.
    pub static fn new(element: A, n: usize): RepeatN<A> {
        if (n == 0) {
            return RepeatN<A> { elt: null, n: 0 };
        }
        return RepeatN<A> { elt: element, n: n };
    }

    /// Returns the next repetition, or `null` when exhausted.
    pub fn next(*_): A? {
        if (_.n > 1) {
            _.n = _.n - 1;
            return _.elt;
        }
        if (_.n == 1) {
            _.n = 0;
            let v = _.elt;
            _.elt = null;
            return v;
        }
        return null;
    }

    /// Double-ended support: identical to `next`.
    pub fn next_back(*_): A? {
        return _.next();
    }

    /// Exact remaining count.
    pub fn len(): usize {
        return _.n;
    }

    /// Returns true if exhausted.
    pub fn is_empty(): bool {
        return _.n == 0;
    }

    /// Exact size hint `(n, n)`.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.n);
    }

    /// Skips `count` elements and returns the next element if present.
    pub fn nth(*_, count: usize): A? {
        if (count >= _.n) {
            _.n = 0;
            _.elt = null;
            return null;
        }
        _.n = _.n - count;
        return _.next();
    }

    /// Consumes the iterator and returns the last element if non-empty.
    pub fn last(*_): A? {
        if (_.n == 0) {
            return null;
        }
        _.n = 0;
        let v = _.elt;
        _.elt = null;
        return v;
    }
}

/// Create an iterator that produces `n` repetitions of `element` (`repeatn::repeat_n`).
pub fn repeatN(element: i64, n: usize): RepeatN<i64> {
    return RepeatN<i64>.new(element, n);
}

// ============================================================================
// 3. `Concat` (`concat_impl.rs`)
// ============================================================================

/// Combine all slices in an iterator of slices into a single contiguous output buffer
/// (`concat_impl.rs`). Returns the number of elements written.
pub fn concatSlices(slices: []const []const i64, out: []i64): usize {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < slices.len && pos < out.len) {
        let s = slices[i];
        let j: usize = 0;
        while (j < s.len && pos < out.len) {
            out[pos] = s[j];
            pos = pos + 1;
            j = j + 1;
        }
        i = i + 1;
    }
    return pos;
}

/// Computes the total length of concatenated slices.
pub fn concatTotalLen(slices: []const []const i64): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < slices.len) {
        total = total + slices[i].len;
        i = i + 1;
    }
    return total;
}

// ============================================================================
// 4. `LazyBuffer` (`lazy_buffer.rs`)
// ============================================================================

/// Fixed-capacity lazy buffer over an iterator (`lazy_buffer.rs`), storing pulled
/// items on demand so combinatorics (`Combinations`, `Permutations`, `Powerset`)
/// can index into previously seen elements without eagerly draining the source.
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct LazyBuffer {
    pub it: SliceIter,
    pub done: bool,
    pub buffer: [256]i64,
    pub buf_len: usize,

    /// Creates a new `LazyBuffer` wrapping `it`.
    pub static fn new(it: SliceIter): LazyBuffer {
        return LazyBuffer {
            it: it,
            done: false,
            buffer: [0; 256],
            buf_len: 0,
        };
    }

    /// Returns the number of items currently cached in the buffer.
    pub fn len(): usize {
        return _.buf_len;
    }

    /// Returns true if no items are cached yet.
    pub fn is_empty(): bool {
        return _.buf_len == 0;
    }

    /// Pulls at most one more element from `it` into the buffer. Returns true if an element was pulled.
    pub fn get_next(*_): bool {
        if (_.done || _.buf_len >= 256) {
            _.done = true;
            return false;
        }
        if (v := _.it.next()) {
            _.buffer[_.buf_len] = v;
            _.buf_len = _.buf_len + 1;
            return true;
        }
        _.done = true;
        return false;
    }

    /// Ensures the buffer contains at least `target_len` elements by pulling lazily from `it`.
    pub fn prefill(*_, target_len: usize) {
        while (_.buf_len < target_len && !_.done) {
            if (!_.get_next()) {
                break;
            }
        }
    }

    /// Returns the element at `index`, pulling lazily if needed.
    pub fn get(*_, index: usize): i64? {
        if (index >= _.buf_len) {
            _.prefill(index + 1);
        }
        if (index < _.buf_len) {
            return _.buffer[index];
        }
        return null;
    }

    /// Returns a read-only slice of all currently buffered items.
    pub fn as_slice(): []const i64 {
        return _.buffer[0.._.buf_len];
    }

    /// Drains the entire underlying iterator into the buffer (up to capacity 256).
    pub fn drain_all(*_) {
        while (!_.done && _.buf_len < 256) {
            if (!_.get_next()) {
                break;
            }
        }
    }
}

// ============================================================================
// 5. `RcIter` (`rciter_impl.rs`)
// ============================================================================

/// Shared mutable iterator cell backing `RcIter` (`rciter_impl.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct RcIterCell {
    pub iter: SliceIter,
}

/// A wrapper for any iterator that allows sharing mutable access to the same
/// underlying iterator across multiple handles (`rciter_impl.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct RcIter {
    pub cell: *RcIterCell,

    /// Creates a new `RcIter` referencing `cell`.
    pub static fn new(cell: *RcIterCell): RcIter {
        return RcIter { cell: cell };
    }

    /// Advances the shared underlying iterator.
    pub fn next(*_): i64? {
        return _.cell.iter.next();
    }

    /// Advances the shared underlying iterator from the back.
    pub fn next_back(*_): i64? {
        return _.cell.iter.next_back();
    }

    /// Returns the remaining size hint of the shared iterator.
    pub fn size_hint(): SizeHint {
        return _.cell.iter.size_hint();
    }

    /// Clones the handle (pointing to the same underlying cell).
    pub fn clone_handle(): RcIter {
        return RcIter { cell: _.cell };
    }
}

// ============================================================================
// 6. `Tee` (`tee.rs`)
// ============================================================================

/// Shared ring-buffer state for two `Tee` iterators (`tee.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct TeeBuffer {
    pub iter: SliceIter,
    pub backlog: [256]i64,
    pub head: usize,
    pub len: usize,
    /// Which side (0 = left, 1 = right) currently owns the backlog items to consume.
    pub owner: u8,

    /// Creates a new `TeeBuffer` wrapping `iter`.
    pub static fn new(iter: SliceIter): TeeBuffer {
        return TeeBuffer {
            iter: iter,
            backlog: [0; 256],
            head: 0,
            len: 0,
            owner: 0,
        };
    }

    /// Pushes an item onto the backlog ring buffer.
    pub fn push_backlog(*_, val: i64): bool {
        if (_.len >= 256) {
            return false;
        }
        let idx = (_.head + _.len) % 256;
        _.backlog[idx] = val;
        _.len = _.len + 1;
        return true;
    }

    /// Pops the oldest item from the backlog ring buffer.
    pub fn pop_backlog(*_): i64? {
        if (_.len == 0) {
            return null;
        }
        let val = _.backlog[_.head];
        _.head = (_.head + 1) % 256;
        _.len = _.len - 1;
        return val;
    }
}

/// Pair of two `Tee` iterators returned by `Tee.pair`.
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct TeePair {
    pub left: Tee,
    pub right: Tee,
}

/// One half of an iterator split into two independent streams (`tee.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct Tee {
    pub id: u8,
    pub rc_buf: *TeeBuffer,

    /// Creates a pair of `Tee` iterators sharing `buf`.
    pub static fn pair(buf: *TeeBuffer): TeePair {
        return TeePair {
            left: Tee { id: 0, rc_buf: buf },
            right: Tee { id: 1, rc_buf: buf },
        };
    }

    /// Advances this side of the `Tee`, either draining its backlog or pulling
    /// from the underlying iterator and queueing the element for the other side.
    pub fn next(*_): i64? {
        if (_.rc_buf.len > 0 && _.rc_buf.owner == _.id) {
            return _.rc_buf.pop_backlog();
        }
        if (val := _.rc_buf.iter.next()) {
            let other: u8 = if (_.id == 0) 1 else 0;
            _.rc_buf.owner = other;
            * = _.rc_buf.push_backlog(val);
            return val;
        }
        return null;
    }

    /// Returns the size hint for this side of the `Tee`.
    pub fn size_hint(): SizeHint {
        let extra: usize = if (_.rc_buf.owner == _.id) _.rc_buf.len else 0;
        return sizeHintAddScalar(_.rc_buf.iter.size_hint(), extra);
    }

    /// Returns the exact remaining length for this side.
    pub fn len(): usize {
        let extra: usize = if (_.rc_buf.owner == _.id) _.rc_buf.len else 0;
        return extra + _.rc_buf.iter.len();
    }
}

// ============================================================================
// 7. `IteratorIndex` & `Sealed` Range Traits (`iter_index.rs`)
// ============================================================================

/// Sealed marker trait preventing external implementations of `IteratorIndex` (`iter_index.rs`).
pub trait Sealed {
    /// Marker method confirming sealed range type.
    fn is_sealed_range(): bool;
}

/// Used by `Itertools::get` to know which iterator to turn different ranges into (`iter_index.rs`).
pub trait IteratorIndex {
    /// Slices `iter` according to the range bounds represented by `self`.
    fn index_iter(iter: SliceIter): SliceIter;
}

/// Half-open range `start..end` (`core::ops::Range<usize>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Range {
    pub start: usize,
    pub end: usize,
}

impl Sealed for Range {
    fn is_sealed_range(): bool {
        return true;
    }
}

impl IteratorIndex for Range {
    fn index_iter(iter: SliceIter): SliceIter {
        let s = iter.as_slice();
        let lo = if (_.start < s.len) _.start else s.len;
        let hi = if (_.end < s.len) _.end else s.len;
        if (hi <= lo) {
            return SliceIter.empty();
        }
        return SliceIter.new(s[lo..hi]);
    }
}

/// Range bounded inclusively below `start..` (`core::ops::RangeFrom<usize>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeFrom {
    pub start: usize,
}

impl Sealed for RangeFrom {
    fn is_sealed_range(): bool {
        return true;
    }
}

impl IteratorIndex for RangeFrom {
    fn index_iter(iter: SliceIter): SliceIter {
        let s = iter.as_slice();
        let lo = if (_.start < s.len) _.start else s.len;
        return SliceIter.new(s[lo..s.len]);
    }
}

/// Range bounded exclusively above `..end` (`core::ops::RangeTo<usize>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeTo {
    pub end: usize,
}

impl Sealed for RangeTo {
    fn is_sealed_range(): bool {
        return true;
    }
}

impl IteratorIndex for RangeTo {
    fn index_iter(iter: SliceIter): SliceIter {
        let s = iter.as_slice();
        let hi = if (_.end < s.len) _.end else s.len;
        return SliceIter.new(s[0..hi]);
    }
}

/// Unbounded range `..` (`core::ops::RangeFull`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeFull {
    pub _marker: u8,
}

impl Sealed for RangeFull {
    fn is_sealed_range(): bool {
        return true;
    }
}

impl IteratorIndex for RangeFull {
    fn index_iter(iter: SliceIter): SliceIter {
        return iter;
    }
}

/// Closed range `start..=end` (`core::ops::RangeInclusive<usize>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeInclusive {
    pub start: usize,
    pub end: usize,
}

impl Sealed for RangeInclusive {
    fn is_sealed_range(): bool {
        return true;
    }
}

impl IteratorIndex for RangeInclusive {
    fn index_iter(iter: SliceIter): SliceIter {
        let s = iter.as_slice();
        if (_.start > _.end || _.start >= s.len) {
            return SliceIter.empty();
        }
        let hi_excl = if (_.end + 1 < s.len) _.end + 1 else s.len;
        return SliceIter.new(s[_.start..hi_excl]);
    }
}

/// Range bounded inclusively above `..=end` (`core::ops::RangeToInclusive<usize>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeToInclusive {
    pub end: usize,
}

impl Sealed for RangeToInclusive {
    fn is_sealed_range(): bool {
        return true;
    }
}

impl IteratorIndex for RangeToInclusive {
    fn index_iter(iter: SliceIter): SliceIter {
        let s = iter.as_slice();
        let hi_excl = if (_.end + 1 < s.len) _.end + 1 else s.len;
        return SliceIter.new(s[0..hi_excl]);
    }
}
