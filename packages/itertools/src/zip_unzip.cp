// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// ZipLongest, ZipEq, MultiZip (`impl_zip_iter!`), MultiUnzip (`impl_unzip_iter!`),
// and ConsTuples (`impl_cons_iter!`) across arities 1..12
// (1:1 port from itertools-0.13.0/src/{zip_longest.rs, zip_eq_impl.rs, ziptuple.rs,
//  unziptuple.rs, cons_tuples_impl.rs}).

import {
    SizeHint,
    SliceIter,
    PairI64,
    EitherOrBoth,
    sizeHintMax,
    sizeHintMin,
} from "./types.cp";
import {
    Tuple2,
    Tuple3,
    Tuple4,
    Tuple5,
    Tuple6,
    FixedTuple,
} from "./tuples.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. `ZipLongest` (`zip_longest.rs`)
// ============================================================================

/// An iterator which iterates two other iterators simultaneously, yielding
/// `EitherOrBoth<i64, i64>` until **both** are exhausted (`zip_longest.rs`).
@[Copy, Clone, Debug]
pub struct ZipLongest {
    pub a: SliceIter,
    pub b: SliceIter,

    /// Creates a new `ZipLongest` over `a` and `b`.
    pub static fn new(a: SliceIter, b: SliceIter): ZipLongest {
        return ZipLongest { a: a, b: b };
    }

    /// Advances both iterators and returns `Both`, `Left`, `Right`, or `null`.
    pub fn next(*_): EitherOrBoth<i64, i64>? {
        let av = _.a.next();
        let bv = _.b.next();
        if (x := av) {
            if (y := bv) {
                return EitherOrBoth<i64, i64>.make_both(x, y);
            }
            return EitherOrBoth<i64, i64>.make_left(x);
        }
        if (y := bv) {
            return EitherOrBoth<i64, i64>.make_right(y);
        }
        return null;
    }

    /// Double-ended support aligning the tail of the longer iterator first (`zip_longest.rs`).
    pub fn next_back(*_): EitherOrBoth<i64, i64>? {
        let al = _.a.len();
        let bl = _.b.len();
        if (al > bl) {
            if (x := _.a.next_back()) {
                return EitherOrBoth<i64, i64>.make_left(x);
            }
            return null;
        }
        if (bl > al) {
            if (y := _.b.next_back()) {
                return EitherOrBoth<i64, i64>.make_right(y);
            }
            return null;
        }
        if (al == 0) {
            return null;
        }
        let av = _.a.next_back();
        let bv = _.b.next_back();
        if (x := av) {
            if (y := bv) {
                return EitherOrBoth<i64, i64>.make_both(x, y);
            }
        }
        return null;
    }

    /// Exact remaining length `max(a.len(), b.len())`.
    pub fn len(): usize {
        let al = _.a.len();
        let bl = _.b.len();
        return if (al > bl) al else bl;
    }

    /// Size hint `max(a.size_hint(), b.size_hint())`.
    pub fn size_hint(): SizeHint {
        return sizeHintMax(_.a.size_hint(), _.b.size_hint());
    }
}

// ============================================================================
// 2. `ZipEq` (`zip_eq_impl.rs`)
// ============================================================================

/// Result of `ZipEq::next_checked`, flagging unequal-length mismatches without panicking.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ZipEqStep {
    pub has_pair: bool,
    pub length_mismatch: bool,
    pub first: i64,
    pub second: i64,
}

/// An iterator which iterates two other iterators simultaneously and verifies
/// that they have equal lengths (`zip_eq_impl.rs`).
@[Copy, Clone, Debug]
pub struct ZipEq {
    pub a: SliceIter,
    pub b: SliceIter,
    pub mismatched: bool,

    /// Creates a new `ZipEq` over `a` and `b`.
    pub static fn new(a: SliceIter, b: SliceIter): ZipEq {
        return ZipEq { a: a, b: b, mismatched: false };
    }

    /// Advances both iterators and detects any length mismatch.
    pub fn next_checked(*_): ZipEqStep {
        let av = _.a.next();
        let bv = _.b.next();
        if (x := av) {
            if (y := bv) {
                return ZipEqStep {
                    has_pair: true,
                    length_mismatch: false,
                    first: x,
                    second: y,
                };
            }
            _.mismatched = true;
            return ZipEqStep {
                has_pair: false,
                length_mismatch: true,
                first: 0,
                second: 0,
            };
        }
        if (bv != null) {
            _.mismatched = true;
            return ZipEqStep {
                has_pair: false,
                length_mismatch: true,
                first: 0,
                second: 0,
            };
        }
        return ZipEqStep {
            has_pair: false,
            length_mismatch: false,
            first: 0,
            second: 0,
        };
    }

    /// Standard `next()` returning `PairI64?` (sets `_.mismatched = true` if lengths differ).
    pub fn next(*_): PairI64? {
        let step = _.next_checked();
        if (step.has_pair) {
            return PairI64 { first: step.first, second: step.second };
        }
        return null;
    }

    /// Size hint `min(a.size_hint(), b.size_hint())`.
    pub fn size_hint(): SizeHint {
        return sizeHintMin(_.a.size_hint(), _.b.size_hint());
    }

    /// Returns true if both underlying iterators currently have identical remaining lengths.
    pub fn lengths_match(): bool {
        return _.a.len() == _.b.len();
    }
}

// ============================================================================
// 3. `Zip` / `MultiZip` — Migrated `impl_zip_iter!` Macro (`ziptuple.rs`)
// ============================================================================

/// 2-way lock-step zip iterator (migrated from `impl_zip_iter!` arity 2 in `ziptuple.rs`).
@[Copy, Clone, Debug]
pub struct Zip2 {
    pub a: SliceIter,
    pub b: SliceIter,

    /// Creates a new `Zip2`.
    pub static fn new(a: SliceIter, b: SliceIter): Zip2 {
        return Zip2 { a: a, b: b };
    }

    /// Advances both iterators in lock-step.
    pub fn next(*_): Tuple2? {
        if (v0 := _.a.next()) {
            if (v1 := _.b.next()) {
                return Tuple2 { e0: v0, e1: v1 };
            }
        }
        return null;
    }

    /// Double-ended lock-step advance from back.
    pub fn next_back(*_): Tuple2? {
        let m = _.len();
        while (_.a.len() > m) {
            * = _.a.next_back();
        }
        while (_.b.len() > m) {
            * = _.b.next_back();
        }
        if (v0 := _.a.next_back()) {
            if (v1 := _.b.next_back()) {
                return Tuple2 { e0: v0, e1: v1 };
            }
        }
        return null;
    }

    /// Exact remaining length `min(a.len(), b.len())`.
    pub fn len(): usize {
        let al = _.a.len();
        let bl = _.b.len();
        return if (al < bl) al else bl;
    }

    /// Size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

/// 3-way lock-step zip iterator (migrated from `impl_zip_iter!` arity 3 in `ziptuple.rs`).
@[Copy, Clone, Debug]
pub struct Zip3 {
    pub a: SliceIter,
    pub b: SliceIter,
    pub c: SliceIter,

    /// Creates a new `Zip3`.
    pub static fn new(a: SliceIter, b: SliceIter, c: SliceIter): Zip3 {
        return Zip3 { a: a, b: b, c: c };
    }

    /// Advances all 3 iterators in lock-step.
    pub fn next(*_): Tuple3? {
        if (v0 := _.a.next()) {
            if (v1 := _.b.next()) {
                if (v2 := _.c.next()) {
                    return Tuple3 { e0: v0, e1: v1, e2: v2 };
                }
            }
        }
        return null;
    }

    /// Exact remaining length.
    pub fn len(): usize {
        let m = if (_.a.len() < _.b.len()) _.a.len() else _.b.len();
        return if (m < _.c.len()) m else _.c.len();
    }

    /// Size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

/// 4-way lock-step zip iterator (migrated from `impl_zip_iter!` arity 4 in `ziptuple.rs`).
@[Copy, Clone, Debug]
pub struct Zip4 {
    pub a: SliceIter,
    pub b: SliceIter,
    pub c: SliceIter,
    pub d: SliceIter,

    /// Creates a new `Zip4`.
    pub static fn new(a: SliceIter, b: SliceIter, c: SliceIter, d: SliceIter): Zip4 {
        return Zip4 { a: a, b: b, c: c, d: d };
    }

    /// Advances all 4 iterators in lock-step.
    pub fn next(*_): Tuple4? {
        if (v0 := _.a.next()) {
            if (v1 := _.b.next()) {
                if (v2 := _.c.next()) {
                    if (v3 := _.d.next()) {
                        return Tuple4 { e0: v0, e1: v1, e2: v2, e3: v3 };
                    }
                }
            }
        }
        return null;
    }

    /// Exact remaining length.
    pub fn len(): usize {
        let m1 = if (_.a.len() < _.b.len()) _.a.len() else _.b.len();
        let m2 = if (_.c.len() < _.d.len()) _.c.len() else _.d.len();
        return if (m1 < m2) m1 else m2;
    }

    /// Size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

/// General N-way lock-step zip iterator for arities 1..=12
/// (migrated from `impl_zip_iter!` arities 1..12 in `ziptuple.rs`).
@[Copy, Clone, Debug]
pub struct Zip {
    pub iters: [12]SliceIter,
    pub arity: usize,

    /// Creates a new `Zip` over up to 12 iterators.
    pub static fn new(sources: []const SliceIter): Zip {
        let z = Zip {
            iters: [SliceIter.empty(); 12],
            arity: 0,
        };
        let i: usize = 0;
        while (i < sources.len && i < 12) {
            z.iters[i] = sources[i].clone_iter();
            z.arity = z.arity + 1;
            i = i + 1;
        }
        return z;
    }

    /// Advances all `arity` iterators in lock-step, returning a `FixedTuple?`.
    pub fn next(*_): FixedTuple? {
        if (_.arity == 0) {
            return null;
        }
        let out = FixedTuple.empty(_.arity);
        let i: usize = 0;
        while (i < _.arity) {
            if (v := _.iters[i].next()) {
                out.items[i] = v;
            } else {
                return null;
            }
            i = i + 1;
        }
        return out;
    }

    /// Exact remaining length (minimum across all component iterators).
    pub fn len(): usize {
        if (_.arity == 0) {
            return 0;
        }
        let m = _.iters[0].len();
        let i: usize = 1;
        while (i < _.arity) {
            let l = _.iters[i].len();
            if (l < m) {
                m = l;
            }
            i = i + 1;
        }
        return m;
    }

    /// Exact size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

// ============================================================================
// 4. `MultiUnzip` Trait — Migrated `impl_unzip_iter!` Macro (`unziptuple.rs`)
// ============================================================================

/// An iterator that can be unzipped into multiple separate output collections
/// (`unziptuple.rs`: `MultiUnzip`).
pub trait MultiUnzip {
    /// Returns the number of target output columns.
    fn unzip_arity(): usize;
}

/// Output buffer for `multiUnzip` holding up to 12 unzipped columns (migrated from `impl_unzip_iter!`).
@[Copy, Clone, Debug]
pub struct MultiUnzipResult {
    pub columns: [12][64]i64,
    pub arity: usize,
    pub row_count: usize,

    /// Creates an empty `MultiUnzipResult` for `arity` columns (1..=12).
    pub static fn empty(arity: usize): MultiUnzipResult {
        return MultiUnzipResult {
            columns: [[0; 64]; 12],
            arity: if (arity <= 12) arity else 12,
            row_count: 0,
        };
    }

    /// Returns a slice of the `col`-th unzipped column.
    pub fn column(col: usize): []const i64 {
        if (col >= _.arity) {
            return &[];
        }
        return _.columns[col][0.._.row_count];
    }
}

impl MultiUnzip for MultiUnzipResult {
    fn unzip_arity(): usize {
        return _.arity;
    }
}

/// Unzips a slice of `Tuple2` into two caller-provided slices (`impl_unzip_iter!` arity 2).
pub fn multiUnzip2(items: []const Tuple2, out0: []i64, out1: []i64): usize {
    let n = items.len;
    if (out0.len < n) { n = out0.len; }
    if (out1.len < n) { n = out1.len; }
    let i: usize = 0;
    while (i < n) {
        out0[i] = items[i].e0;
        out1[i] = items[i].e1;
        i = i + 1;
    }
    return n;
}

/// Unzips a slice of `Tuple3` into three caller-provided slices (`impl_unzip_iter!` arity 3).
pub fn multiUnzip3(items: []const Tuple3, out0: []i64, out1: []i64, out2: []i64): usize {
    let n = items.len;
    if (out0.len < n) { n = out0.len; }
    if (out1.len < n) { n = out1.len; }
    if (out2.len < n) { n = out2.len; }
    let i: usize = 0;
    while (i < n) {
        out0[i] = items[i].e0;
        out1[i] = items[i].e1;
        out2[i] = items[i].e2;
        i = i + 1;
    }
    return n;
}

/// Unzips a slice of `Tuple4` into four caller-provided slices (`impl_unzip_iter!` arity 4).
pub fn multiUnzip4(
    items: []const Tuple4,
    out0: []i64,
    out1: []i64,
    out2: []i64,
    out3: []i64
): usize {
    let n = items.len;
    if (out0.len < n) { n = out0.len; }
    if (out1.len < n) { n = out1.len; }
    if (out2.len < n) { n = out2.len; }
    if (out3.len < n) { n = out3.len; }
    let i: usize = 0;
    while (i < n) {
        out0[i] = items[i].e0;
        out1[i] = items[i].e1;
        out2[i] = items[i].e2;
        out3[i] = items[i].e3;
        i = i + 1;
    }
    return n;
}

/// Unzips a slice of `FixedTuple` (arity 1..=12) into a `MultiUnzipResult`
/// (migrated from `impl_unzip_iter!` arities 1..12 in `unziptuple.rs`).
pub fn multiUnzipFixed(items: []const FixedTuple, arity: usize): MultiUnzipResult {
    let res = MultiUnzipResult.empty(arity);
    let i: usize = 0;
    while (i < items.len && i < 64) {
        let c: usize = 0;
        while (c < res.arity) {
            res.columns[c][i] = items[i].items[c];
            c = c + 1;
        }
        res.row_count = res.row_count + 1;
        i = i + 1;
    }
    return res;
}

// ============================================================================
// 5. `ConsTuples` — Migrated `impl_cons_iter!` Macro (`cons_tuples_impl.rs`)
// ============================================================================

/// Nested left-associated pair `((a, b), c)` flattened by `ConsTuples` (`cons_tuples_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NestedPair {
    pub prefix: FixedTuple,
    pub tail: i64,
}

/// An iterator adaptor that flattens nested `((...((a, b), c)...), z)` tuples into flat
/// `FixedTuple`s (migrated from `impl_cons_iter!` arities 2..12 in `cons_tuples_impl.rs`).
@[Copy, Clone, Debug]
pub struct ConsTuples {
    pub data: []const NestedPair,
    pub pos: usize,

    /// Creates a new `ConsTuples` adaptor over `data`.
    pub static fn new(data: []const NestedPair): ConsTuples {
        return ConsTuples { data: data, pos: 0 };
    }

    /// Yields the next flattened `FixedTuple`.
    pub fn next(*_): FixedTuple? {
        if (_.pos >= _.data.len) {
            return null;
        }
        let item = _.data[_.pos];
        _.pos = _.pos + 1;
        return consFlattenOne(item.prefix, item.tail);
    }

    /// Exact remaining length.
    pub fn len(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }

    /// Exact size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

/// Appends `tail` onto `prefix` to produce a flattened `FixedTuple` of arity `prefix.arity + 1`.
pub fn consFlattenOne(prefix: FixedTuple, tail: i64): FixedTuple {
    let next_arity = if (prefix.arity < 12) prefix.arity + 1 else 12;
    let out = FixedTuple { items: prefix.items, arity: next_arity };
    if (prefix.arity < 12) {
        out.items[prefix.arity] = tail;
    }
    return out;
}
