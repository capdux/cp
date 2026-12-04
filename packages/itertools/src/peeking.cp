// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Peeking, lookahead, put-back, and take-while iterator adaptors
// (1:1 port from itertools-0.13.0/src/{peeking_take_while.rs, multipeek_impl.rs,
//  peek_nth.rs, put_back_n_impl.rs, take_while_inclusive.rs, adaptors/mod.rs}).

import {
    SizeHint,
    SliceIter,
    Iterator,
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
// 1. `PeekingNext` Trait & `PeekingTakeWhile` (`peeking_take_while.rs`)
// ============================================================================

/// An iterator that allows peeking at an element before deciding to accept it
/// (`peeking_take_while.rs`).
pub trait PeekingNext {
    /// Pass a reference to the next iterator element to the closure `accept`;
    /// if `accept` returns `true`, return it as the next element,
    /// else `null` and the element stays in the iterator.
    fn peeking_next(*_, accept: fn(i64): bool): i64?;
}

impl PeekingNext for SliceIter {
    fn peeking_next(*_, accept: fn(i64): bool): i64? {
        if (v := _.peek()) {
            if (accept(v)) {
                return _.next();
            }
        }
        return null;
    }
}

/// Migrated from Rust `peeking_next_by_clone!` macro in `peeking_take_while.rs`.
/// Implements `peeking_next` for any cloneable `SliceIter` by testing a cloned
/// copy and only advancing the original if `accept` returns true.
pub fn peekingNextByClone(iter: *SliceIter, accept: fn(i64): bool): i64? {
    let clone_it = iter.clone_iter();
    if (v := clone_it.next()) {
        if (accept(v)) {
            iter.* = clone_it;
            return v;
        }
    }
    return null;
}

/// An iterator adaptor that takes elements while a predicate holds without
/// consuming the first element for which the predicate returns false
/// (`peeking_take_while.rs`).
@[Copy, Clone, Debug]
pub struct PeekingTakeWhile {
    pub iter: *SliceIter,
    pub predicate: fn(i64): bool,

    /// Creates a new `PeekingTakeWhile` borrowing `iter`.
    pub static fn new(iter: *SliceIter, predicate: fn(i64): bool): PeekingTakeWhile {
        return PeekingTakeWhile {
            iter: iter,
            predicate: predicate,
        };
    }

    /// Advances the underlying iterator only if the next element satisfies `predicate`.
    pub fn next(*_): i64? {
        return peekingNextByClone(_.iter, _.predicate);
    }

    /// Returns `(0, iter.size_hint().upper)`.
    pub fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        return SizeHint.new(0, sh.upper);
    }
}

impl Iterator for PeekingTakeWhile {
    fn next(*_): i64? {
        return peekingNextByClone(_.iter, _.predicate);
    }

    fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        return SizeHint.new(0, sh.upper);
    }
}

// ============================================================================
// 2. `MultiPeek` (`multipeek_impl.rs`)
// ============================================================================

/// An iterator adaptor that allows the user to peek at multiple `.next()` values
/// without advancing the base iterator (`multipeek_impl.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct MultiPeek {
    pub iter: SliceIter,
    pub buf: [256]i64,
    pub buf_head: usize,
    pub buf_len: usize,
    pub index: usize,

    /// Creates a new `MultiPeek` wrapping `iter`.
    pub static fn new(iter: SliceIter): MultiPeek {
        return MultiPeek {
            iter: iter,
            buf: [0; 256],
            buf_head: 0,
            buf_len: 0,
            index: 0,
        };
    }

    /// Reset the peeking cursor back to the next unconsumed element.
    pub fn reset_peek(*_) {
        _.index = 0;
    }

    /// Works exactly like `.next()` with the only difference that it doesn't
    /// advance itself. Repeated calls peek further ahead until `reset_peek()` or `next()`.
    pub fn peek(*_): i64? {
        if (_.index < _.buf_len) {
            let slot = (_.buf_head + _.index) % 256;
            _.index = _.index + 1;
            return _.buf[slot];
        }
        if (_.buf_len >= 256) {
            return null;
        }
        if (val := _.iter.next()) {
            let slot = (_.buf_head + _.buf_len) % 256;
            _.buf[slot] = val;
            _.buf_len = _.buf_len + 1;
            _.index = _.index + 1;
            return val;
        }
        return null;
    }

    /// Advances the iterator, resetting the peek cursor.
    pub fn next(*_): i64? {
        _.index = 0;
        if (_.buf_len > 0) {
            let val = _.buf[_.buf_head];
            _.buf_head = (_.buf_head + 1) % 256;
            _.buf_len = _.buf_len - 1;
            return val;
        }
        return _.iter.next();
    }

    /// Returns the combined size hint of buffered + remaining elements.
    pub fn size_hint(): SizeHint {
        return sizeHintAddScalar(_.iter.size_hint(), _.buf_len);
    }

    /// Returns the exact remaining length.
    pub fn len(): usize {
        return _.buf_len + _.iter.len();
    }

    /// Returns true if no elements remain.
    pub fn is_empty(): bool {
        return _.buf_len == 0 && _.iter.is_empty();
    }
}

@cfg(FEATURE_USE_ALLOC)
impl Iterator for MultiPeek {
    fn next(*_): i64? {
        _.index = 0;
        if (_.buf_len > 0) {
            let val = _.buf[_.buf_head];
            _.buf_head = (_.buf_head + 1) % 256;
            _.buf_len = _.buf_len - 1;
            return val;
        }
        return _.iter.next();
    }

    fn size_hint(): SizeHint {
        return sizeHintAddScalar(_.iter.size_hint(), _.buf_len);
    }
}

@cfg(FEATURE_USE_ALLOC)
impl PeekingNext for MultiPeek {
    fn peeking_next(*_, accept: fn(i64): bool): i64? {
        if (_.buf_len == 0) {
            if (r := _.iter.next()) {
                let slot = (_.buf_head + _.buf_len) % 256;
                _.buf[slot] = r;
                _.buf_len = _.buf_len + 1;
            }
        }
        if (_.buf_len > 0) {
            let front_val = _.buf[_.buf_head];
            if (accept(front_val)) {
                _.index = 0;
                _.buf_head = (_.buf_head + 1) % 256;
                _.buf_len = _.buf_len - 1;
                return front_val;
            }
        }
        return null;
    }
}

/// An iterator adaptor that allows peeking at multiple elements (`multipeek_impl::multipeek`).
@cfg(FEATURE_USE_ALLOC)
pub fn makeMultiPeek(iter: SliceIter): MultiPeek {
    return MultiPeek.new(iter);
}

// ============================================================================
// 3. `PeekNth` (`peek_nth.rs`)
// ============================================================================

/// An iterator adaptor that allows peeking at any `n`-th future element by index
/// (`peek_nth.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct PeekNth {
    pub iter: SliceIter,
    pub buf: [256]i64,
    pub buf_head: usize,
    pub buf_len: usize,

    /// Creates a new `PeekNth` wrapping `iter`.
    pub static fn new(iter: SliceIter): PeekNth {
        return PeekNth {
            iter: iter,
            buf: [0; 256],
            buf_head: 0,
            buf_len: 0,
        };
    }

    /// Returns the next element without advancing (`peek_nth(0)`).
    pub fn peek(*_): i64? {
        return _.peek_nth(0);
    }

    /// Returns the `n`-th element from the current position without advancing.
    pub fn peek_nth(*_, n: usize): i64? {
        while (_.buf_len <= n && _.buf_len < 256) {
            if (val := _.iter.next()) {
                let slot = (_.buf_head + _.buf_len) % 256;
                _.buf[slot] = val;
                _.buf_len = _.buf_len + 1;
            } else {
                break;
            }
        }
        if (n < _.buf_len) {
            let slot = (_.buf_head + n) % 256;
            return _.buf[slot];
        }
        return null;
    }

    /// Consume and return the next value if `func` returns true for it (`next_if`).
    pub fn next_if(*_, func: fn(i64): bool): i64? {
        if (v := _.peek()) {
            if (func(v)) {
                return _.next();
            }
        }
        return null;
    }

    /// Consume and return the next value if it equals `expected` (`next_if_eq`).
    pub fn next_if_eq(*_, expected: i64): i64? {
        if (v := _.peek()) {
            if (v == expected) {
                return _.next();
            }
        }
        return null;
    }

    /// Advances the iterator by one element.
    pub fn next(*_): i64? {
        if (_.buf_len > 0) {
            let val = _.buf[_.buf_head];
            _.buf_head = (_.buf_head + 1) % 256;
            _.buf_len = _.buf_len - 1;
            return val;
        }
        return _.iter.next();
    }

    /// Advances by `n` elements and returns the `n`-th element.
    pub fn nth(*_, n: usize): i64? {
        if (n < _.buf_len) {
            _.buf_head = (_.buf_head + n) % 256;
            _.buf_len = _.buf_len - n;
            return _.next();
        }
        let skip = n - _.buf_len;
        _.buf_head = 0;
        _.buf_len = 0;
        return _.iter.nth(skip);
    }

    /// Returns the combined size hint.
    pub fn size_hint(): SizeHint {
        return sizeHintAddScalar(_.iter.size_hint(), _.buf_len);
    }

    /// Returns the exact remaining length.
    pub fn len(): usize {
        return _.buf_len + _.iter.len();
    }
}

@cfg(FEATURE_USE_ALLOC)
impl Iterator for PeekNth {
    fn next(*_): i64? {
        if (_.buf_len > 0) {
            let val = _.buf[_.buf_head];
            _.buf_head = (_.buf_head + 1) % 256;
            _.buf_len = _.buf_len - 1;
            return val;
        }
        return _.iter.next();
    }

    fn size_hint(): SizeHint {
        return sizeHintAddScalar(_.iter.size_hint(), _.buf_len);
    }
}

@cfg(FEATURE_USE_ALLOC)
impl PeekingNext for PeekNth {
    fn peeking_next(*_, accept: fn(i64): bool): i64? {
        return _.next_if(accept);
    }
}

/// Creates a `PeekNth` iterator adaptor (`peek_nth::peek_nth`).
@cfg(FEATURE_USE_ALLOC)
pub fn makePeekNth(iter: SliceIter): PeekNth {
    return PeekNth.new(iter);
}

// ============================================================================
// 4. `PutBack` (`adaptors/mod.rs`) & `PutBackN` (`put_back_n_impl.rs`)
// ============================================================================

/// An iterator adaptor that allows putting back a single item to the front of the iterator
/// (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct PutBack {
    pub top: i64?,
    pub iter: SliceIter,

    /// Creates a new `PutBack` wrapping `iter`.
    pub static fn new(iter: SliceIter): PutBack {
        return PutBack { top: null, iter: iter };
    }

    /// Put back value `value` (returns the previous put-back value if slot was occupied).
    pub fn put_back(*_, value: i64): i64? {
        let prev = _.top;
        _.top = value;
        return prev;
    }

    /// Creates a `PutBack` with an initial item already pushed to the front.
    pub static fn with_value(value: i64, iter: SliceIter): PutBack {
        return PutBack { top: value, iter: iter };
    }

    /// Advances the iterator, yielding the put-back item first if present.
    pub fn next(*_): i64? {
        if (v := _.top) {
            _.top = null;
            return v;
        }
        return _.iter.next();
    }

    /// Returns the combined size hint.
    pub fn size_hint(): SizeHint {
        let extra: usize = if (_.top != null) 1 else 0;
        return sizeHintAddScalar(_.iter.size_hint(), extra);
    }

    /// Returns the exact remaining length.
    pub fn len(): usize {
        let extra: usize = if (_.top != null) 1 else 0;
        return extra + _.iter.len();
    }
}

impl Iterator for PutBack {
    fn next(*_): i64? {
        if (v := _.top) {
            _.top = null;
            return v;
        }
        return _.iter.next();
    }

    fn size_hint(): SizeHint {
        let extra: usize = if (_.top != null) 1 else 0;
        return sizeHintAddScalar(_.iter.size_hint(), extra);
    }
}

/// An iterator adaptor that allows putting multiple items in front of the iterator
/// in LIFO order (`put_back_n_impl.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct PutBackN {
    pub top: [256]i64,
    pub top_len: usize,
    pub iter: SliceIter,

    /// Creates a new `PutBackN` wrapping `iter`.
    pub static fn new(iter: SliceIter): PutBackN {
        return PutBackN {
            top: [0; 256],
            top_len: 0,
            iter: iter,
        };
    }

    /// Puts `x` in front of the iterator. The values are yielded in order of the most
    /// recently put back values first.
    pub fn put_back(*_, x: i64): bool {
        if (_.top_len >= 256) {
            return false;
        }
        _.top[_.top_len] = x;
        _.top_len = _.top_len + 1;
        return true;
    }

    /// Advances the iterator, popping from the LIFO stack before reading `iter`.
    pub fn next(*_): i64? {
        if (_.top_len > 0) {
            _.top_len = _.top_len - 1;
            return _.top[_.top_len];
        }
        return _.iter.next();
    }

    /// Returns the combined size hint.
    pub fn size_hint(): SizeHint {
        return sizeHintAddScalar(_.iter.size_hint(), _.top_len);
    }

    /// Returns the exact remaining length.
    pub fn len(): usize {
        return _.top_len + _.iter.len();
    }
}

@cfg(FEATURE_USE_ALLOC)
impl Iterator for PutBackN {
    fn next(*_): i64? {
        if (_.top_len > 0) {
            _.top_len = _.top_len - 1;
            return _.top[_.top_len];
        }
        return _.iter.next();
    }

    fn size_hint(): SizeHint {
        return sizeHintAddScalar(_.iter.size_hint(), _.top_len);
    }
}

// ============================================================================
// 5. `TakeWhileRef` (`adaptors/mod.rs`) & `TakeWhileInclusive` (`take_while_inclusive.rs`)
// ============================================================================

/// A borrowing iterator adaptor that takes elements while `predicate` returns true,
/// leaving the remaining elements in the borrowed iterator (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct TakeWhileRef {
    pub iter: *SliceIter,
    pub predicate: fn(i64): bool,
    pub flag: bool,

    /// Creates a new `TakeWhileRef` borrowing `iter`.
    pub static fn new(iter: *SliceIter, predicate: fn(i64): bool): TakeWhileRef {
        return TakeWhileRef {
            iter: iter,
            predicate: predicate,
            flag: false,
        };
    }

    /// Advances while `predicate` holds; sets `flag` once false.
    pub fn next(*_): i64? {
        if (_.flag) {
            return null;
        }
        if (v := _.iter.next()) {
            if ((_.predicate)(v)) {
                return v;
            }
            _.flag = true;
        }
        return null;
    }

    /// Returns `(0, iter.size_hint().upper)` or `(0, 0)` if already stopped.
    pub fn size_hint(): SizeHint {
        if (_.flag) {
            return SizeHint.exact(0);
        }
        return SizeHint.new(0, _.iter.size_hint().upper);
    }
}

impl Iterator for TakeWhileRef {
    fn next(*_): i64? {
        if (_.flag) {
            return null;
        }
        if (v := _.iter.next()) {
            if ((_.predicate)(v)) {
                return v;
            }
            _.flag = true;
        }
        return null;
    }

    fn size_hint(): SizeHint {
        if (_.flag) {
            return SizeHint.exact(0);
        }
        return SizeHint.new(0, _.iter.size_hint().upper);
    }
}

/// An iterator adaptor that consumes elements while the given predicate is true,
/// **including** the first element for which the predicate returns false
/// (`take_while_inclusive.rs`).
@[Copy, Clone, Debug]
pub struct TakeWhileInclusive {
    pub iter: SliceIter,
    pub predicate: fn(i64): bool,
    pub done: bool,

    /// Creates a new `TakeWhileInclusive` wrapping `iter`.
    pub static fn new(iter: SliceIter, predicate: fn(i64): bool): TakeWhileInclusive {
        return TakeWhileInclusive {
            iter: iter,
            predicate: predicate,
            done: false,
        };
    }

    /// Advances the iterator, yielding the first failing element before terminating.
    pub fn next(*_): i64? {
        if (_.done) {
            return null;
        }
        if (item := _.iter.next()) {
            if (!(_.predicate)(item)) {
                _.done = true;
            }
            return item;
        }
        _.done = true;
        return null;
    }

    /// Returns `(0, 0)` if done, else `(min(1, lo), hi)`.
    pub fn size_hint(): SizeHint {
        if (_.done) {
            return SizeHint.exact(0);
        }
        let sh = _.iter.size_hint();
        let lo: usize = if (sh.lower > 0) 1 else 0;
        return SizeHint.new(lo, sh.upper);
    }
}

impl Iterator for TakeWhileInclusive {
    fn next(*_): i64? {
        if (_.done) {
            return null;
        }
        if (item := _.iter.next()) {
            if (!(_.predicate)(item)) {
                _.done = true;
            }
            return item;
        }
        _.done = true;
        return null;
    }

    fn size_hint(): SizeHint {
        if (_.done) {
            return SizeHint.exact(0);
        }
        let sh = _.iter.size_hint();
        let lo: usize = if (sh.lower > 0) 1 else 0;
        return SizeHint.new(lo, sh.upper);
    }
}

impl FusedIterator for TakeWhileInclusive {
    fn is_fused(): bool {
        return true;
    }
}
