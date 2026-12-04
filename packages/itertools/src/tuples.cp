// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Homogeneous tuple collection, chunked tuples, sliding tuple windows, and circular windows
// (1:1 port from itertools-0.13.0/src/tuple_impl.rs, migrating `rev_for_each_ident!`,
//  `impl_tuple_collect!`, and `replace_item!` macros across arities 1..12).

import {
    SizeHint,
    SliceIter,
    Iterator,
    ExactSizeIterator,
    FusedIterator,
    saturatingSub,
} from "./types.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. `TupleCollect` & `HomogeneousTuple` Traits (`tuple_impl.rs`)
// ============================================================================

/// Helper trait for collecting fixed-size homogeneous tuples from an iterator
/// (`tuple_impl.rs`: `TupleCollect`).
pub trait TupleCollect {
    /// Returns the fixed number of elements in this tuple type.
    fn num_items(): usize;

    /// Returns the number of elements currently stored.
    fn filled_len(): usize;
}

/// Implemented for homogeneous tuples of size 1 up to 12 (`tuple_impl.rs`: `HomogeneousTuple`).
pub trait HomogeneousTuple {
    /// Returns the tuple arity (1..=12).
    fn tuple_arity(): usize;

    /// Reads the `idx`-th element of the tuple.
    fn get_at(idx: usize): i64;
}

// ============================================================================
// 2. Homogeneous Tuple Types `Tuple1`..`Tuple12`
//    (Migrated from `rev_for_each_ident!`, `impl_tuple_collect!`, `replace_item!`)
// ============================================================================

/// 1-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple1 {
    pub e0: i64,
}

impl TupleCollect for Tuple1 {
    fn num_items(): usize { return 1; }
    fn filled_len(): usize { return 1; }
}

impl HomogeneousTuple for Tuple1 {
    fn tuple_arity(): usize { return 1; }
    fn get_at(idx: usize): i64 { return if (idx == 0) _.e0 else 0; }
}

/// 2-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple2 {
    pub e0: i64,
    pub e1: i64,
}

impl TupleCollect for Tuple2 {
    fn num_items(): usize { return 2; }
    fn filled_len(): usize { return 2; }
}

impl HomogeneousTuple for Tuple2 {
    fn tuple_arity(): usize { return 2; }
    fn get_at(idx: usize): i64 {
        if (idx == 0) { return _.e0; }
        if (idx == 1) { return _.e1; }
        return 0;
    }
}

/// 3-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple3 {
    pub e0: i64,
    pub e1: i64,
    pub e2: i64,
}

impl TupleCollect for Tuple3 {
    fn num_items(): usize { return 3; }
    fn filled_len(): usize { return 3; }
}

impl HomogeneousTuple for Tuple3 {
    fn tuple_arity(): usize { return 3; }
    fn get_at(idx: usize): i64 {
        if (idx == 0) { return _.e0; }
        if (idx == 1) { return _.e1; }
        if (idx == 2) { return _.e2; }
        return 0;
    }
}

/// 4-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple4 {
    pub e0: i64,
    pub e1: i64,
    pub e2: i64,
    pub e3: i64,
}

impl TupleCollect for Tuple4 {
    fn num_items(): usize { return 4; }
    fn filled_len(): usize { return 4; }
}

impl HomogeneousTuple for Tuple4 {
    fn tuple_arity(): usize { return 4; }
    fn get_at(idx: usize): i64 {
        if (idx == 0) { return _.e0; }
        if (idx == 1) { return _.e1; }
        if (idx == 2) { return _.e2; }
        if (idx == 3) { return _.e3; }
        return 0;
    }
}

/// 5-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple5 {
    pub e0: i64,
    pub e1: i64,
    pub e2: i64,
    pub e3: i64,
    pub e4: i64,
}

impl TupleCollect for Tuple5 {
    fn num_items(): usize { return 5; }
    fn filled_len(): usize { return 5; }
}

impl HomogeneousTuple for Tuple5 {
    fn tuple_arity(): usize { return 5; }
    fn get_at(idx: usize): i64 {
        if (idx == 0) { return _.e0; }
        if (idx == 1) { return _.e1; }
        if (idx == 2) { return _.e2; }
        if (idx == 3) { return _.e3; }
        if (idx == 4) { return _.e4; }
        return 0;
    }
}

/// 6-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple6 {
    pub e0: i64,
    pub e1: i64,
    pub e2: i64,
    pub e3: i64,
    pub e4: i64,
    pub e5: i64,
}

impl TupleCollect for Tuple6 {
    fn num_items(): usize { return 6; }
    fn filled_len(): usize { return 6; }
}

impl HomogeneousTuple for Tuple6 {
    fn tuple_arity(): usize { return 6; }
    fn get_at(idx: usize): i64 {
        if (idx == 0) { return _.e0; }
        if (idx == 1) { return _.e1; }
        if (idx == 2) { return _.e2; }
        if (idx == 3) { return _.e3; }
        if (idx == 4) { return _.e4; }
        if (idx == 5) { return _.e5; }
        return 0;
    }
}

/// 7-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple7 {
    pub items: [7]i64,
}

impl TupleCollect for Tuple7 {
    fn num_items(): usize { return 7; }
    fn filled_len(): usize { return 7; }
}

impl HomogeneousTuple for Tuple7 {
    fn tuple_arity(): usize { return 7; }
    fn get_at(idx: usize): i64 { return if (idx < 7) _.items[idx] else 0; }
}

/// 8-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple8 {
    pub items: [8]i64,
}

impl TupleCollect for Tuple8 {
    fn num_items(): usize { return 8; }
    fn filled_len(): usize { return 8; }
}

impl HomogeneousTuple for Tuple8 {
    fn tuple_arity(): usize { return 8; }
    fn get_at(idx: usize): i64 { return if (idx < 8) _.items[idx] else 0; }
}

/// 9-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple9 {
    pub items: [9]i64,
}

impl TupleCollect for Tuple9 {
    fn num_items(): usize { return 9; }
    fn filled_len(): usize { return 9; }
}

impl HomogeneousTuple for Tuple9 {
    fn tuple_arity(): usize { return 9; }
    fn get_at(idx: usize): i64 { return if (idx < 9) _.items[idx] else 0; }
}

/// 10-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple10 {
    pub items: [10]i64,
}

impl TupleCollect for Tuple10 {
    fn num_items(): usize { return 10; }
    fn filled_len(): usize { return 10; }
}

impl HomogeneousTuple for Tuple10 {
    fn tuple_arity(): usize { return 10; }
    fn get_at(idx: usize): i64 { return if (idx < 10) _.items[idx] else 0; }
}

/// 11-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple11 {
    pub items: [11]i64,
}

impl TupleCollect for Tuple11 {
    fn num_items(): usize { return 11; }
    fn filled_len(): usize { return 11; }
}

impl HomogeneousTuple for Tuple11 {
    fn tuple_arity(): usize { return 11; }
    fn get_at(idx: usize): i64 { return if (idx < 11) _.items[idx] else 0; }
}

/// 12-element homogeneous tuple (`tuple_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple12 {
    pub items: [12]i64,
}

impl TupleCollect for Tuple12 {
    fn num_items(): usize { return 12; }
    fn filled_len(): usize { return 12; }
}

impl HomogeneousTuple for Tuple12 {
    fn tuple_arity(): usize { return 12; }
    fn get_at(idx: usize): i64 { return if (idx < 12) _.items[idx] else 0; }
}

/// Generic fixed-arity homogeneous tuple value (arity 1..=12) used by `Tuples`,
/// `TupleWindows`, and `CircularTupleWindows`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FixedTuple {
    pub items: [12]i64,
    pub arity: usize,

    /// Creates an empty `FixedTuple`.
    pub static fn empty(arity: usize): FixedTuple {
        return FixedTuple { items: [0; 12], arity: if (arity <= 12) arity else 12 };
    }

    /// Returns a slice of the active elements.
    pub fn as_slice(): []const i64 {
        return _.items[0.._.arity];
    }

    /// Converts to `Tuple2` (if arity >= 2).
    pub fn to_tuple2(): Tuple2 {
        return Tuple2 { e0: _.items[0], e1: _.items[1] };
    }

    /// Converts to `Tuple3` (if arity >= 3).
    pub fn to_tuple3(): Tuple3 {
        return Tuple3 { e0: _.items[0], e1: _.items[1], e2: _.items[2] };
    }

    /// Converts to `Tuple4` (if arity >= 4).
    pub fn to_tuple4(): Tuple4 {
        return Tuple4 { e0: _.items[0], e1: _.items[1], e2: _.items[2], e3: _.items[3] };
    }
}

// ============================================================================
// 3. `TupleBuffer` (`tuple_impl.rs`)
// ============================================================================

/// An iterator over a incomplete buffered tuple left over by `Tuples::into_buffer`
/// (`tuple_impl.rs`: `TupleBuffer`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TupleBuffer {
    pub cur: usize,
    pub buf: [12]i64,
    pub buf_len: usize,

    /// Creates a new `TupleBuffer` from `items[0..count]`.
    pub static fn new(items: [12]i64, count: usize): TupleBuffer {
        return TupleBuffer {
            cur: 0,
            buf: items,
            buf_len: if (count <= 12) count else 12,
        };
    }

    /// Yields the next leftover element.
    pub fn next(*_): i64? {
        if (_.cur >= _.buf_len) {
            return null;
        }
        let v = _.buf[_.cur];
        _.cur = _.cur + 1;
        return v;
    }

    /// Exact remaining length.
    pub fn len(): usize {
        return saturatingSub(_.buf_len, _.cur);
    }

    /// Exact size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

impl Iterator for TupleBuffer {
    fn next(*_): i64? {
        if (_.cur >= _.buf_len) {
            return null;
        }
        let v = _.buf[_.cur];
        _.cur = _.cur + 1;
        return v;
    }

    fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

impl ExactSizeIterator for TupleBuffer {
    fn len(): usize {
        return saturatingSub(_.buf_len, _.cur);
    }

    fn is_empty(): bool {
        return _.cur >= _.buf_len;
    }
}

// ============================================================================
// 4. `Tuples` (`tuple_impl.rs`)
// ============================================================================

/// An iterator that groups elements into non-overlapping fixed-size tuples of arity `k` (1..=12),
/// storing any incomplete trailing items in an internal buffer accessible via `into_buffer()`
/// (`tuple_impl.rs`: `Tuples`).
@[Copy, Clone, Debug]
pub struct Tuples {
    pub iter: SliceIter,
    pub arity: usize,
    pub buf: [12]i64,
    pub buf_len: usize,

    /// Creates a new `Tuples` adaptor of arity `k` (clamped to 1..=12).
    pub static fn new(iter: SliceIter, k: usize): Tuples {
        let clamped = if (k < 1) 1 else if (k > 12) 12 else k;
        return Tuples {
            iter: iter,
            arity: clamped,
            buf: [0; 12],
            buf_len: 0,
        };
    }

    /// Yields the next complete `k`-tuple, or buffers any trailing remainder and returns `null`.
    pub fn next(*_): FixedTuple? {
        while (_.buf_len < _.arity) {
            if (v := _.iter.next()) {
                _.buf[_.buf_len] = v;
                _.buf_len = _.buf_len + 1;
            } else {
                return null;
            }
        }
        let out = FixedTuple { items: _.buf, arity: _.arity };
        _.buf_len = 0;
        return out;
    }

    /// Returns an iterator over any incomplete trailing elements that did not form a full tuple.
    pub fn into_buffer(): TupleBuffer {
        return TupleBuffer.new(_.buf, _.buf_len);
    }

    /// Exact number of complete tuples remaining.
    pub fn len(): usize {
        return (_.buf_len + _.iter.len()) / _.arity;
    }

    /// Exact size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

// ============================================================================
// 5. `TupleWindows` (`tuple_impl.rs`)
// ============================================================================

/// An iterator over all contiguous sliding windows of length `k` (1..=12)
/// (`tuple_impl.rs`: `TupleWindows`).
@[Copy, Clone, Debug]
pub struct TupleWindows {
    pub iter: SliceIter,
    pub arity: usize,
    pub last: FixedTuple,
    pub has_last: bool,

    /// Creates a new `TupleWindows` adaptor of window size `k` (1..=12).
    pub static fn new(iter: SliceIter, k: usize): TupleWindows {
        let clamped = if (k < 1) 1 else if (k > 12) 12 else k;
        return TupleWindows {
            iter: iter,
            arity: clamped,
            last: FixedTuple.empty(clamped),
            has_last: false,
        };
    }

    /// Yields the next sliding `k`-window.
    pub fn next(*_): FixedTuple? {
        if (!_.has_last) {
            let i: usize = 0;
            while (i < _.arity) {
                if (v := _.iter.next()) {
                    _.last.items[i] = v;
                } else {
                    return null;
                }
                i = i + 1;
            }
            _.has_last = true;
            return _.last;
        }
        if (nxt := _.iter.next()) {
            let i: usize = 0;
            while (i + 1 < _.arity) {
                _.last.items[i] = _.last.items[i + 1];
                i = i + 1;
            }
            _.last.items[_.arity - 1] = nxt;
            return _.last;
        }
        return null;
    }

    /// Exact number of remaining windows.
    pub fn len(): usize {
        let rem = _.iter.len();
        if (_.has_last) {
            return rem;
        }
        if (rem < _.arity) {
            return 0;
        }
        return rem - _.arity + 1;
    }

    /// Exact size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

// ============================================================================
// 6. `CircularTupleWindows` (`tuple_impl.rs`)
// ============================================================================

/// An iterator over all contiguous circular (wrap-around) windows of length `k` (1..=12)
/// (`tuple_impl.rs`: `CircularTupleWindows`).
@[Copy, Clone, Debug]
pub struct CircularTupleWindows {
    pub data: []const i64,
    pub arity: usize,
    pub pos: usize,

    /// Creates a new `CircularTupleWindows` over `iter` with window size `k` (1..=12).
    pub static fn new(iter: SliceIter, k: usize): CircularTupleWindows {
        let clamped = if (k < 1) 1 else if (k > 12) 12 else k;
        return CircularTupleWindows {
            data: iter.as_slice(),
            arity: clamped,
            pos: 0,
        };
    }

    /// Yields the next wrap-around `k`-window (`data.len` windows total when non-empty).
    pub fn next(*_): FixedTuple? {
        if (_.data.len == 0 || _.pos >= _.data.len) {
            return null;
        }
        let out = FixedTuple.empty(_.arity);
        let i: usize = 0;
        while (i < _.arity) {
            out.items[i] = _.data[(_.pos + i) % _.data.len];
            i = i + 1;
        }
        _.pos = _.pos + 1;
        return out;
    }

    /// Exact remaining circular windows.
    pub fn len(): usize {
        return saturatingSub(_.data.len, _.pos);
    }

    /// Exact size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}
