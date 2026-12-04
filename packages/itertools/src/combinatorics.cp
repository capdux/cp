// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Combinatorial iterators: Product, MultiProduct, Combinations, CombinationsWithReplacement,
// TupleCombinations (`impl_tuple_combination!`), Permutations, Powerset
// (1:1 port from itertools-0.13.0/src/{adaptors/mod.rs, adaptors/multi_product.rs,
//  combinations.rs, combinations_with_replacement.rs, permutations.rs, powerset.rs}).

import {
    SizeHint,
    SliceIter,
    PairI64,
    sizeHintMul,
    sizeHintAdd,
    checkedBinomial,
    checkedMul,
    saturatingMul,
    saturatingSub,
} from "./types.cp";
import { LazyBuffer } from "./sources.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. `Product` (2-way Cartesian Product, `adaptors/mod.rs`)
// ============================================================================

/// An iterator adaptor that iterates over the cartesian product of the element sets
/// of two iterators `a` and `b` (`adaptors/mod.rs`: `Product`).
@[Copy, Clone, Debug]
pub struct Product {
    pub a: SliceIter,
    pub a_cur: i64?,
    pub b: SliceIter,
    pub b_orig: SliceIter,

    /// Creates a new `Product` over `a` and `b`.
    pub static fn new(a_in: SliceIter, b_in: SliceIter): Product {
        let a = a_in.clone_iter();
        let first = a.next();
        return Product {
            a: a,
            a_cur: first,
            b: b_in.clone_iter(),
            b_orig: b_in.clone_iter(),
        };
    }

    /// Yields the next `(a_elem, b_elem)` pair in lexicographical order.
    pub fn next(*_): PairI64? {
        while (a_val := _.a_cur) {
            if (b_val := _.b.next()) {
                return PairI64 { first: a_val, second: b_val };
            }
            _.b = _.b_orig.clone_iter();
            _.a_cur = _.a.next();
        }
        return null;
    }

    /// Returns exact remaining pair count.
    pub fn len(): usize {
        if (_.a_cur == null) {
            return 0;
        }
        return _.b.len() + _.a.len() * _.b_orig.len();
    }

    /// Returns exact size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

// ============================================================================
// 2. `MultiProduct` (N-way Cartesian Product, `adaptors/multi_product.rs`)
// ============================================================================

/// Fixed-capacity vector of elements yielded by `MultiProduct`, `Combinations`,
/// `Permutations`, and `Powerset`.
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ComboVec {
    pub items: [32]i64,
    pub count: usize,

    /// Creates an empty `ComboVec`.
    pub static fn empty(): ComboVec {
        return ComboVec { items: [0; 32], count: 0 };
    }

    /// Returns a slice of the active items.
    pub fn as_slice(): []const i64 {
        return _.items[0.._.count];
    }

    /// Appends an item if capacity allows.
    pub fn push(*_, v: i64): bool {
        if (_.count >= 32) {
            return false;
        }
        _.items[_.count] = v;
        _.count = _.count + 1;
        return true;
    }
}

/// Internal per-axis state for `MultiProduct` (`adaptors/multi_product.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct MultiProductIter {
    pub cur: i64?,
    pub iter: SliceIter,
    pub iter_orig: SliceIter,
    pub in_progress: bool,

    /// Creates a new axis iterator.
    pub static fn new(iter: SliceIter): MultiProductIter {
        return MultiProductIter {
            cur: null,
            iter: iter.clone_iter(),
            iter_orig: iter.clone_iter(),
            in_progress: false,
        };
    }

    /// Advances this axis and stores the new current value.
    pub fn advance(*_): bool {
        if (v := _.iter.next()) {
            _.cur = v;
            _.in_progress = true;
            return true;
        }
        _.cur = null;
        return false;
    }

    /// Resets this axis back to its original iterator.
    pub fn reset(*_) {
        _.iter = _.iter_orig.clone_iter();
        _.in_progress = false;
        _.cur = null;
    }
}

/// An iterator adaptor that iterates over the cartesian product of multiple iterators
/// (`adaptors/multi_product.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct MultiProduct {
    pub axes: [16]MultiProductIter,
    pub num_axes: usize,
    pub started: bool,
    pub done: bool,

    /// Creates a new `MultiProduct` over up to 16 iterators.
    pub static fn new(iters: []const SliceIter): MultiProduct {
        let mp = MultiProduct {
            axes: [MultiProductIter.new(SliceIter.empty()); 16],
            num_axes: 0,
            started: false,
            done: false,
        };
        let i: usize = 0;
        while (i < iters.len && i < 16) {
            mp.axes[i] = MultiProductIter.new(iters[i]);
            mp.num_axes = mp.num_axes + 1;
            i = i + 1;
        }
        return mp;
    }

    /// Yields the next N-tuple as a `ComboVec`.
    pub fn next(*_): ComboVec? {
        if (_.done) {
            return null;
        }
        if (_.num_axes == 0) {
            _.done = true;
            return ComboVec.empty();
        }
        if (!_.started) {
            _.started = true;
            let i: usize = 0;
            while (i < _.num_axes) {
                if (!_.axes[i].advance()) {
                    _.done = true;
                    return null;
                }
                i = i + 1;
            }
        } else {
            let axis = _.num_axes;
            let advanced = false;
            while (axis > 0) {
                axis = axis - 1;
                if (_.axes[axis].advance()) {
                    let j = axis + 1;
                    while (j < _.num_axes) {
                        _.axes[j].reset();
                        * = _.axes[j].advance();
                        j = j + 1;
                    }
                    advanced = true;
                    break;
                }
            }
            if (!advanced) {
                _.done = true;
                return null;
            }
        }
        let out = ComboVec.empty();
        let k: usize = 0;
        while (k < _.num_axes) {
            if (v := _.axes[k].cur) {
                * = out.push(v);
            }
            k = k + 1;
        }
        return out;
    }
}

// ============================================================================
// 3. `Combinations` & `CombinationsWithReplacement`
//    (`combinations.rs`, `combinations_with_replacement.rs`)
// ============================================================================

/// An iterator to iterate through all the `k`-length combinations in an iterator
/// without replacement (`combinations.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct Combinations {
    pub indices: [32]usize,
    pub k: usize,
    pub pool: LazyBuffer,
    pub first: bool,
    pub done: bool,

    /// Creates a new `Combinations` yielding all `k`-element subsets of `iter`.
    pub static fn new(iter: SliceIter, k: usize): Combinations {
        let kk = if (k <= 32) k else 32;
        let idx: [32]usize = [0; 32];
        let i: usize = 0;
        while (i < kk) {
            idx[i] = i;
            i = i + 1;
        }
        return Combinations {
            indices: idx,
            k: kk,
            pool: LazyBuffer.new(iter),
            first: true,
            done: false,
        };
    }

    /// Resets the combination iterator to choose combinations of size `new_k` (`Combinations::reset`).
    pub fn reset(*_, new_k: usize) {
        let kk = if (new_k <= 32) new_k else 32;
        _.k = kk;
        let i: usize = 0;
        while (i < kk) {
            _.indices[i] = i;
            i = i + 1;
        }
        _.first = true;
        _.done = false;
    }

    /// Yields the next `k`-combination.
    pub fn next(*_): ComboVec? {
        if (_.done) {
            return null;
        }
        if (_.first) {
            _.pool.prefill(_.k);
            if (_.k > _.pool.len()) {
                _.done = true;
                return null;
            }
            _.first = false;
        } else {
            if (_.k == 0) {
                _.done = true;
                return null;
            }
            // Pull one more item if the last index is at the end of pool.
            if (_.indices[_.k - 1] + 1 >= _.pool.len()) {
                * = _.pool.get_next();
            }
            let n = _.pool.len();
            let i = _.k;
            let found = false;
            while (i > 0) {
                i = i - 1;
                if (_.indices[i] != i + n - _.k) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                _.done = true;
                return null;
            }
            _.indices[i] = _.indices[i] + 1;
            let j = i + 1;
            while (j < _.k) {
                _.indices[j] = _.indices[j - 1] + 1;
                j = j + 1;
            }
        }
        let out = ComboVec.empty();
        let m: usize = 0;
        while (m < _.k) {
            * = out.push(_.pool.buffer[_.indices[m]]);
            m = m + 1;
        }
        return out;
    }

    /// Computes binomial size hint `C(n, k)`.
    pub fn size_hint(): SizeHint {
        let n = _.pool.len() + _.pool.it.len();
        if (c := checkedBinomial(n, _.k)) {
            return SizeHint.new(0, c);
        }
        return SizeHint.unbounded();
    }
}

/// An iterator to iterate through all the `k`-length combinations in an iterator
/// **with replacement** (`combinations_with_replacement.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct CombinationsWithReplacement {
    pub indices: [32]usize,
    pub k: usize,
    pub pool: LazyBuffer,
    pub first: bool,
    pub done: bool,

    /// Creates a new `CombinationsWithReplacement` yielding all `k`-element multisets of `iter`.
    pub static fn new(iter: SliceIter, k: usize): CombinationsWithReplacement {
        return CombinationsWithReplacement {
            indices: [0; 32],
            k: if (k <= 32) k else 32,
            pool: LazyBuffer.new(iter),
            first: true,
            done: false,
        };
    }

    /// Yields the next `k`-combination with replacement.
    pub fn next(*_): ComboVec? {
        if (_.done) {
            return null;
        }
        if (_.first) {
            _.pool.prefill(1);
            if (_.k > 0 && _.pool.len() == 0) {
                _.done = true;
                return null;
            }
            _.first = false;
        } else {
            if (_.k == 0) {
                _.done = true;
                return null;
            }
            // Check if we can pull another element from pool.
            if (_.indices[_.k - 1] + 1 >= _.pool.len()) {
                * = _.pool.get_next();
            }
            let n = _.pool.len();
            let i = _.k;
            let found = false;
            while (i > 0) {
                i = i - 1;
                if (_.indices[i] + 1 < n) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                _.done = true;
                return null;
            }
            let next_idx = _.indices[i] + 1;
            let j = i;
            while (j < _.k) {
                _.indices[j] = next_idx;
                j = j + 1;
            }
        }
        let out = ComboVec.empty();
        let m: usize = 0;
        while (m < _.k) {
            * = out.push(_.pool.buffer[_.indices[m]]);
            m = m + 1;
        }
        return out;
    }

    /// Computes multiset binomial size hint `C(n + k - 1, k)`.
    pub fn size_hint(): SizeHint {
        let n = _.pool.len() + _.pool.it.len();
        if (_.k == 0) {
            return SizeHint.new(0, 1);
        }
        if (n == 0) {
            return SizeHint.exact(0);
        }
        if (c := checkedBinomial(n + _.k - 1, _.k)) {
            return SizeHint.new(0, c);
        }
        return SizeHint.unbounded();
    }
}

// ============================================================================
// 4. `HasCombination` & `TupleCombinations` (Migrated `impl_tuple_combination!` macro)
// ============================================================================

/// Fixed 3-tuple of `i64`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TripleI64 {
    pub a: i64,
    pub b: i64,
    pub c: i64,
}

/// Fixed 4-tuple of `i64`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct QuadI64 {
    pub a: i64,
    pub b: i64,
    pub c: i64,
    pub d: i64,
}

/// Trait implemented by tuple arities supporting zero-allocation `TupleCombinations`
/// (`adaptors/mod.rs`: `HasCombination`).
pub trait HasCombination {
    /// Returns the combination arity `k`.
    fn arity(): usize;
}

/// 1-tuple combination iterator (`adaptors/mod.rs`: `Tuple1Combination`).
@[Copy, Clone, Debug]
pub struct Tuple1Combination {
    pub iter: SliceIter,

    /// Creates a new `Tuple1Combination`.
    pub static fn new(iter: SliceIter): Tuple1Combination {
        return Tuple1Combination { iter: iter };
    }

    /// Yields the next 1-tuple element.
    pub fn next(*_): i64? {
        return _.iter.next();
    }
}

impl HasCombination for Tuple1Combination {
    fn arity(): usize {
        return 1;
    }
}

/// 2-tuple combination iterator (migrated from `impl_tuple_combination!` macro in `adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct Tuple2Combination {
    pub head: i64?,
    pub tail: SliceIter,
    pub iter: SliceIter,

    /// Creates a new `Tuple2Combination`.
    pub static fn new(iter_in: SliceIter): Tuple2Combination {
        let it = iter_in.clone_iter();
        let h = it.next();
        return Tuple2Combination {
            head: h,
            tail: it.clone_iter(),
            iter: it,
        };
    }

    /// Yields the next 2-combination pair `(a, b)`.
    pub fn next(*_): PairI64? {
        while (h := _.head) {
            if (t := _.tail.next()) {
                return PairI64 { first: h, second: t };
            }
            _.head = _.iter.next();
            _.tail = _.iter.clone_iter();
        }
        return null;
    }
}

impl HasCombination for Tuple2Combination {
    fn arity(): usize {
        return 2;
    }
}

/// 3-tuple combination iterator (migrated from `impl_tuple_combination!` macro in `adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct Tuple3Combination {
    pub head: i64?,
    pub tail: Tuple2Combination,
    pub iter: SliceIter,

    /// Creates a new `Tuple3Combination`.
    pub static fn new(iter_in: SliceIter): Tuple3Combination {
        let it = iter_in.clone_iter();
        let h = it.next();
        return Tuple3Combination {
            head: h,
            tail: Tuple2Combination.new(it.clone_iter()),
            iter: it,
        };
    }

    /// Yields the next 3-combination `(a, b, c)`.
    pub fn next(*_): TripleI64? {
        while (h := _.head) {
            if (p := _.tail.next()) {
                return TripleI64 { a: h, b: p.first, c: p.second };
            }
            _.head = _.iter.next();
            _.tail = Tuple2Combination.new(_.iter.clone_iter());
        }
        return null;
    }
}

impl HasCombination for Tuple3Combination {
    fn arity(): usize {
        return 3;
    }
}

/// 4-tuple combination iterator (migrated from `impl_tuple_combination!` macro in `adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct Tuple4Combination {
    pub head: i64?,
    pub tail: Tuple3Combination,
    pub iter: SliceIter,

    /// Creates a new `Tuple4Combination`.
    pub static fn new(iter_in: SliceIter): Tuple4Combination {
        let it = iter_in.clone_iter();
        let h = it.next();
        return Tuple4Combination {
            head: h,
            tail: Tuple3Combination.new(it.clone_iter()),
            iter: it,
        };
    }

    /// Yields the next 4-combination `(a, b, c, d)`.
    pub fn next(*_): QuadI64? {
        while (h := _.head) {
            if (t := _.tail.next()) {
                return QuadI64 { a: h, b: t.a, c: t.b, d: t.c };
            }
            _.head = _.iter.next();
            _.tail = Tuple3Combination.new(_.iter.clone_iter());
        }
        return null;
    }
}

impl HasCombination for Tuple4Combination {
    fn arity(): usize {
        return 4;
    }
}

// ============================================================================
// 5. `Permutations` (`permutations.rs`)
// ============================================================================

/// An iterator to iterate through all the `k`-length permutations of an iterator
/// (`permutations.rs`, cyclic index-rotation state machine).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct Permutations {
    pub vals: LazyBuffer,
    pub indices: [32]usize,
    pub cycles: [32]usize,
    pub k: usize,
    pub n: usize,
    pub started: bool,
    pub done: bool,

    /// Creates a new `Permutations` yielding all `k`-element ordered permutations of `iter`.
    pub static fn new(iter: SliceIter, k: usize): Permutations {
        return Permutations {
            vals: LazyBuffer.new(iter),
            indices: [0; 32],
            cycles: [0; 32],
            k: if (k <= 32) k else 32,
            n: 0,
            started: false,
            done: false,
        };
    }

    /// Yields the next `k`-permutation as a `ComboVec`.
    pub fn next(*_): ComboVec? {
        if (_.done) {
            return null;
        }
        if (!_.started) {
            _.started = true;
            _.vals.drain_all();
            _.n = if (_.vals.len() <= 32) _.vals.len() else 32;
            if (_.k > _.n) {
                _.done = true;
                return null;
            }
            let i: usize = 0;
            while (i < _.n) {
                _.indices[i] = i;
                i = i + 1;
            }
            let c: usize = 0;
            while (c < _.k) {
                _.cycles[c] = _.n - c;
                c = c + 1;
            }
            let out = ComboVec.empty();
            let m: usize = 0;
            while (m < _.k) {
                * = out.push(_.vals.buffer[_.indices[m]]);
                m = m + 1;
            }
            return out;
        }
        if (_.k == 0) {
            _.done = true;
            return null;
        }
        let i = _.k;
        while (i > 0) {
            i = i - 1;
            _.cycles[i] = _.cycles[i] - 1;
            if (_.cycles[i] == 0) {
                // Rotate indices[i..n] left by 1.
                let first_idx = _.indices[i];
                let j = i;
                while (j + 1 < _.n) {
                    _.indices[j] = _.indices[j + 1];
                    j = j + 1;
                }
                _.indices[_.n - 1] = first_idx;
                _.cycles[i] = _.n - i;
            } else {
                let swap_pos = _.n - _.cycles[i];
                let tmp = _.indices[i];
                _.indices[i] = _.indices[swap_pos];
                _.indices[swap_pos] = tmp;
                let out = ComboVec.empty();
                let m: usize = 0;
                while (m < _.k) {
                    * = out.push(_.vals.buffer[_.indices[m]]);
                    m = m + 1;
                }
                return out;
            }
        }
        _.done = true;
        return null;
    }
}

// ============================================================================
// 6. `Powerset` (`powerset.rs`)
// ============================================================================

/// An iterator to iterate through the powerset of the elements from an iterator
/// in increasing subset-size order (`powerset.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct Powerset {
    pub combs: Combinations,
    pub max_k: usize,
    pub done: bool,

    /// Creates a new `Powerset` iterator over `iter`.
    pub static fn new(iter: SliceIter): Powerset {
        let total = iter.len();
        let cap = if (total <= 32) total else 32;
        return Powerset {
            combs: Combinations.new(iter, 0),
            max_k: cap,
            done: false,
        };
    }

    /// Yields the next subset in the powerset (starting with the empty subset).
    pub fn next(*_): ComboVec? {
        if (_.done) {
            return null;
        }
        if (c := _.combs.next()) {
            return c;
        }
        if (_.combs.k < _.max_k) {
            let next_k = _.combs.k + 1;
            _.combs.reset(next_k);
            if (c2 := _.combs.next()) {
                return c2;
            }
        }
        _.done = true;
        return null;
    }
}
