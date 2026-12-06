// Core streaming iterator contracts, SizeHint algebra, and generic algorithm helpers.
// 1:1 port of `StreamingIterator`, `DoubleEndedStreamingIterator`,
// `StreamingIteratorMut`, and `DoubleEndedStreamingIteratorMut` default methods
// from `streaming-iterator/src/lib.rs`.

const std = @import("std");
import { Vec } from "cap:collections";

/// Lexicographical comparison ordering matching `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Bounds on the remaining length of a streaming iterator: `(lower, upper)`.
/// Mirrors `StreamingIterator::size_hint(&self) -> (usize, Option<usize>)`.
pub struct SizeHint {
    pub lower: usize = 0;
    pub upper: usize? = null;

    /// Constructs a `SizeHint` with an exact known remaining length.
    pub static fn exact(n: usize): SizeHint {
        return SizeHint { lower: n, upper: n };
    }

    /// Constructs a `SizeHint` with a lower bound and no upper bound.
    pub static fn unbounded(lower: usize): SizeHint {
        return SizeHint { lower: lower, upper: null };
    }

    /// Constructs a `SizeHint` with explicit lower and optional upper bounds.
    pub static fn new(lower: usize, upper: usize?): SizeHint {
        return SizeHint { lower: lower, upper: upper };
    }

    /// Saturating addition of two `SizeHint` bounds (used by `Chain`).
    pub fn add(other: SizeHint): SizeHint {
        const low = _.lower +| other.lower;
        let high: usize? = null;
        if (a := _.upper) {
            if (b := other.upper) {
                const sum = @addWithOverflow(a, b);
                if (sum[1] == 0) {
                    high = sum[0];
                }
            }
        }
        return SizeHint { lower: low, upper: high };
    }

    /// Clamps both bounds by `limit` (used by `Take`).
    pub fn clampMax(limit: usize): SizeHint {
        const low = if (_.lower < limit) _.lower else limit;
        let high: usize? = limit;
        if (u := _.upper) {
            high = if (u < limit) u else limit;
        }
        return SizeHint { lower: low, upper: high };
    }

    /// Subtracts `n` with saturation from both bounds (used by `Skip`).
    pub fn saturatingSub(n: usize): SizeHint {
        const low = _.lower -| n;
        let high: usize? = null;
        if (u := _.upper) {
            high = u -| n;
        }
        return SizeHint { lower: low, upper: high };
    }

    /// Returns `true` if `self` and `other` have identical lower and upper bounds.
    pub fn eql(other: SizeHint): bool {
        if (_.lower != other.lower) return false;
        if (a := _.upper) {
            if (b := other.upper) {
                return a == b;
            }
            return false;
        }
        return other.upper == null;
    }
}

/// Generic default algorithms for any `StreamingIterator` type `Iter` yielding `Item`.
///
/// Mirrors all default methods on `StreamingIterator`, `DoubleEndedStreamingIterator`,
/// `StreamingIteratorMut`, and `DoubleEndedStreamingIteratorMut` in `streaming-iterator/src/lib.rs`.
pub fn StreamingOps(comptime Iter: type, comptime Item: type): type {
    return struct {
        /// Advances `iter` and returns the next item, or `null` when exhausted.
        /// Mirrors `StreamingIterator::next`.
        pub static fn next(iter: *Iter): Item? {
            iter.advance();
            return iter.get();
        }

        /// Advances `iter` from the back and returns the next back item, or `null`.
        /// Mirrors `DoubleEndedStreamingIterator::next_back`.
        pub static fn nextBack(iter: *Iter): Item? {
            iter.advanceBack();
            return iter.get();
        }

        /// Advances `iter` and returns a mutable pointer to the next item.
        /// Mirrors `StreamingIteratorMut::next_mut`.
        pub static fn nextMut(iter: *Iter): (*Item)? {
            iter.advance();
            return iter.getMut();
        }

        /// Advances `iter` from the back and returns a mutable pointer to the next item.
        /// Mirrors `DoubleEndedStreamingIteratorMut::next_back_mut`.
        pub static fn nextBackMut(iter: *Iter): (*Item)? {
            iter.advanceBack();
            return iter.getMut();
        }

        /// Consumes the iterator, counting the number of remaining elements.
        /// Mirrors `StreamingIterator::count`.
        pub static fn count(iter: *Iter): usize {
            let n: usize = 0;
            while (true) {
                iter.advance();
                if (iter.get() == null) {
                    break;
                }
                n += 1;
            }
            return n;
        }

        /// Advances the iterator by `n` steps and returns the `n`th element (0-indexed).
        /// Mirrors `StreamingIterator::nth`.
        pub static fn nth(iter: *Iter, n: usize): Item? {
            let i: usize = 0;
            while (i <= n) {
                iter.advance();
                if (iter.get() == null) {
                    return null;
                }
                i += 1;
            }
            return iter.get();
        }

        /// Advances the iterator by `n` steps and returns a mutable pointer to the `n`th element.
        /// Mirrors `StreamingIteratorMut::nth_mut`.
        pub static fn nthMut(iter: *Iter, n: usize): (*Item)? {
            let i: usize = 0;
            while (i <= n) {
                iter.advance();
                if (iter.get() == null) {
                    return null;
                }
                i += 1;
            }
            return iter.getMut();
        }

        /// Consumes the iterator and returns the last element, or `null` if empty.
        /// Mirrors `StreamingIterator::last`.
        pub static fn last(iter: *Iter): Item? {
            let result: Item? = null;
            while (true) {
                iter.advance();
                if (v := iter.get()) {
                    result = v;
                } else {
                    break;
                }
            }
            return result;
        }

        /// Calls `func` on each remaining element of `iter`.
        /// Mirrors `StreamingIterator::for_each`.
        pub static fn forEach(iter: *Iter, comptime F: type, func: F) {
            while (true) {
                iter.advance();
                if (v := iter.get()) {
                    func(v);
                } else {
                    break;
                }
            }
        }

        /// Calls `func` on a mutable pointer to each remaining element of `iter`.
        /// Mirrors `StreamingIteratorMut::for_each_mut`.
        pub static fn forEachMut(iter: *Iter, comptime F: type, func: F) {
            while (true) {
                iter.advance();
                if (v := iter.getMut()) {
                    func(v);
                } else {
                    break;
                }
            }
        }

        /// Folds every element into an accumulator starting from `init`.
        /// Mirrors `StreamingIterator::fold`.
        pub static fn fold(iter: *Iter, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (true) {
                iter.advance();
                if (v := iter.get()) {
                    acc = func(acc, v);
                } else {
                    break;
                }
            }
            return acc;
        }

        /// Folds every element mutably into an accumulator starting from `init`.
        /// Mirrors `StreamingIteratorMut::fold_mut`.
        pub static fn foldMut(iter: *Iter, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (true) {
                iter.advance();
                if (v := iter.getMut()) {
                    acc = func(acc, v);
                } else {
                    break;
                }
            }
            return acc;
        }

        /// Folds every element from the back into an accumulator starting from `init`.
        /// Mirrors `DoubleEndedStreamingIterator::rfold`.
        pub static fn rfold(iter: *Iter, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (true) {
                iter.advanceBack();
                if (v := iter.get()) {
                    acc = func(acc, v);
                } else {
                    break;
                }
            }
            return acc;
        }

        /// Folds every element mutably from the back into an accumulator starting from `init`.
        /// Mirrors `DoubleEndedStreamingIteratorMut::rfold_mut`.
        pub static fn rfoldMut(iter: *Iter, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (true) {
                iter.advanceBack();
                if (v := iter.getMut()) {
                    acc = func(acc, v);
                } else {
                    break;
                }
            }
            return acc;
        }

        /// Tests if every element of `iter` matches `pred`. Short-circuits on first `false`.
        /// Mirrors `StreamingIterator::all`.
        pub static fn all(iter: *Iter, comptime F: type, pred: F): bool {
            while (true) {
                iter.advance();
                if (v := iter.get()) {
                    if (!pred(v)) {
                        return false;
                    }
                } else {
                    break;
                }
            }
            return true;
        }

        /// Tests if any element of `iter` matches `pred`. Short-circuits on first `true`.
        /// Mirrors `StreamingIterator::any`.
        pub static fn any(iter: *Iter, comptime F: type, pred: F): bool {
            while (true) {
                iter.advance();
                if (v := iter.get()) {
                    if (pred(v)) {
                        return true;
                    }
                } else {
                    break;
                }
            }
            return false;
        }

        /// Searches for the first element matching `pred` and returns it.
        /// Mirrors `StreamingIterator::find`.
        pub static fn find(iter: *Iter, comptime F: type, pred: F): Item? {
            while (true) {
                iter.advance();
                if (v := iter.get()) {
                    if (pred(v)) {
                        return v;
                    }
                } else {
                    break;
                }
            }
            return null;
        }

        /// Searches for the first element matching `pred` and returns its 0-based index.
        /// Mirrors `StreamingIterator::position`.
        pub static fn position(iter: *Iter, comptime F: type, pred: F): usize? {
            let idx: usize = 0;
            while (true) {
                iter.advance();
                if (v := iter.get()) {
                    if (pred(v)) {
                        return idx;
                    }
                    idx += 1;
                } else {
                    break;
                }
            }
            return null;
        }

        /// Searches from the back for an element matching `pred` and returns its
        /// reverse 0-based index (from the end).
        /// Mirrors `DoubleEndedStreamingIterator::rposition`.
        pub static fn rposition(iter: *Iter, comptime F: type, pred: F): usize? {
            let idx: usize = 0;
            while (true) {
                iter.advanceBack();
                if (v := iter.get()) {
                    if (pred(v)) {
                        return idx;
                    }
                    idx += 1;
                } else {
                    break;
                }
            }
            return null;
        }

        /// Advances `iter` by up to `n` elements. Returns `0` if all `n` steps
        /// succeeded, or the number of remaining unadvanced steps if exhausted early.
        /// Mirrors `StreamingIterator::advance_by`.
        pub static fn advanceBy(iter: *Iter, n: usize): usize {
            let i: usize = 0;
            while (i < n) {
                iter.advance();
                if (iter.get() == null) {
                    return n - i;
                }
                i += 1;
            }
            return 0;
        }

        /// Lexicographically compares two streaming iterators element by element.
        /// Mirrors `StreamingIterator::cmp`.
        pub static fn cmpWith(a: *Iter, b: *Iter, comptime CmpFn: type, cmp_fn: CmpFn): Ordering {
            while (true) {
                a.advance();
                b.advance();
                const va = a.get();
                const vb = b.get();
                if (va == null && vb == null) return Ordering.Equal;
                if (va == null) return Ordering.Less;
                if (vb == null) return Ordering.Greater;
                const ord = cmp_fn(va.?, vb.?);
                if (ord != Ordering.Equal) return ord;
            }
        }

        /// Returns `true` if two streaming iterators yield equal sequences.
        /// Mirrors `StreamingIterator::eq`.
        pub static fn eqWith(a: *Iter, b: *Iter, comptime EqFn: type, eq_fn: EqFn): bool {
            while (true) {
                a.advance();
                b.advance();
                const va = a.get();
                const vb = b.get();
                if (va == null && vb == null) return true;
                if (va == null || vb == null) return false;
                if (!eq_fn(va.?, vb.?)) return false;
            }
        }

        /// Collects all remaining elements yielded by `iter` into a `Vec<Item>`.
        pub static fn collectVec(iter: *Iter): Vec<Item> {
            let out: Vec<Item> = Vec.new();
            while (true) {
                iter.advance();
                if (v := iter.get()) {
                    out.push(v);
                } else {
                    break;
                }
            }
            return out;
        }
    };
}
