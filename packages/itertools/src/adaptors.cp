// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Core iterator adaptors: Interleave, Intersperse, PadUsing, Batching, WhileSome,
// Positions, Update, FilterOk, FilterMapOk, MapOk, MapInto, FlattenOk, ProcessResults
// (1:1 port from itertools-0.13.0/src/{adaptors/mod.rs, adaptors/map.rs, intersperse.rs,
//  pad_tail.rs, flatten_ok.rs, process_results_impl.rs}).

import {
    SizeHint,
    SliceIter,
    Iterator,
    DoubleEndedIterator,
    ExactSizeIterator,
    FusedIterator,
    sizeHintAdd,
    sizeHintAddScalar,
    sizeHintMin,
    sizeHintMulScalar,
    saturatingSub,
} from "./types.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. `Interleave` & `InterleaveShortest` (`adaptors/mod.rs`)
// ============================================================================

/// An iterator adaptor that alternates elements from two iterators until both run out
/// (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct Interleave {
    pub i: SliceIter,
    pub j: SliceIter,
    pub flag: bool,

    /// Creates a new `Interleave` alternating `i` and `j`.
    pub static fn new(i: SliceIter, j: SliceIter): Interleave {
        return Interleave { i: i, j: j, flag: false };
    }

    /// Yields the next interleaved element.
    pub fn next(*_): i64? {
        _.flag = !_.flag;
        if (_.flag) {
            if (v := _.i.next()) {
                return v;
            }
            return _.j.next();
        } else {
            if (v := _.j.next()) {
                return v;
            }
            return _.i.next();
        }
    }

    /// Returns the combined size hint `add(i.size_hint(), j.size_hint())`.
    pub fn size_hint(): SizeHint {
        return sizeHintAdd(_.i.size_hint(), _.j.size_hint());
    }

    /// Returns exact remaining length.
    pub fn len(): usize {
        return _.i.len() + _.j.len();
    }
}

impl Iterator for Interleave {
    fn next(*_): i64? {
        _.flag = !_.flag;
        if (_.flag) {
            if (v := _.i.next()) {
                return v;
            }
            return _.j.next();
        }
        if (v := _.j.next()) {
            return v;
        }
        return _.i.next();
    }

    fn size_hint(): SizeHint {
        return sizeHintAdd(_.i.size_hint(), _.j.size_hint());
    }
}

impl FusedIterator for Interleave {
    fn is_fused(): bool {
        return true;
    }
}

/// An iterator adaptor that alternates elements from two iterators until one runs out
/// (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct InterleaveShortest {
    pub it0: SliceIter,
    pub it1: SliceIter,
    pub phase: bool,

    /// Creates a new `InterleaveShortest` over `a` and `b`.
    pub static fn new(a: SliceIter, b: SliceIter): InterleaveShortest {
        return InterleaveShortest { it0: a, it1: b, phase: false };
    }

    /// Yields the next interleaved element, stopping as soon as the active side is exhausted.
    pub fn next(*_): i64? {
        if (!_.phase) {
            if (e := _.it0.next()) {
                _.phase = true;
                return e;
            }
            return null;
        } else {
            if (e := _.it1.next()) {
                _.phase = false;
                return e;
            }
            return null;
        }
    }

    /// Computes exact shortest-interleave size hint.
    pub fn size_hint(): SizeHint {
        let a = _.it0.size_hint();
        let b = _.it1.size_hint();
        let min_sh = sizeHintMin(a, b);
        let doubled = sizeHintMulScalar(min_sh, 2);
        return sizeHintAddScalar(doubled, 1);
    }
}

impl Iterator for InterleaveShortest {
    fn next(*_): i64? {
        if (!_.phase) {
            if (e := _.it0.next()) {
                _.phase = true;
                return e;
            }
            return null;
        }
        if (e := _.it1.next()) {
            _.phase = false;
            return e;
        }
        return null;
    }

    fn size_hint(): SizeHint {
        let min_sh = sizeHintMin(_.it0.size_hint(), _.it1.size_hint());
        return sizeHintAddScalar(sizeHintMulScalar(min_sh, 2), 1);
    }
}

// ============================================================================
// 2. `IntersperseElement`, `IntersperseWith`, `Intersperse` (`intersperse.rs`)
// ============================================================================

/// Trait for generating separator elements in `IntersperseWith` (`intersperse.rs`).
pub trait IntersperseElement {
    /// Generates the next separator value.
    fn generate(*_): i64;
}

/// Simple constant-value separator generator (`intersperse.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IntersperseElementSimple {
    pub element: i64,
}

impl IntersperseElement for IntersperseElementSimple {
    fn generate(*_): i64 {
        return _.element;
    }
}

/// Closure-backed separator generator (`intersperse.rs`).
@[Copy, Clone, Debug]
pub struct IntersperseElementFn {
    pub generator: fn(): i64,
}

impl IntersperseElement for IntersperseElementFn {
    fn generate(*_): i64 {
        return (_.generator)();
    }
}

/// An iterator adaptor that inserts a separator element between adjacent items
/// (`intersperse.rs`).
@[Copy, Clone, Debug]
pub struct Intersperse {
    pub element: i64,
    pub iter: SliceIter,
    pub peek: i64?,
    pub started: bool,

    /// Creates a new `Intersperse` adaptor inserting `element` between items of `iter`.
    pub static fn new(iter_in: SliceIter, element: i64): Intersperse {
        let it = iter_in.clone_iter();
        let first = it.next();
        return Intersperse {
            element: element,
            iter: it,
            peek: first,
            started: false,
        };
    }

    /// Yields the next item or separator.
    pub fn next(*_): i64? {
        if (_.peek == null) {
            return null;
        }
        if (_.started) {
            _.started = false;
            return _.element;
        }
        let current = _.peek;
        _.peek = _.iter.next();
        if (_.peek != null) {
            _.started = true;
        }
        return current;
    }

    /// Returns the exact size hint `2 * n - 1` (or `0` when empty).
    pub fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        let has_peek: usize = if (_.peek != null) 1 else 0;
        let total_items = sizeHintAddScalar(sh, has_peek);
        if (total_items.lower == 0 && total_items.upper != null) {
            if (u := total_items.upper) {
                if (u == 0) {
                    return SizeHint.exact(0);
                }
            }
        }
        let doubled = sizeHintMulScalar(total_items, 2);
        let sub_val: usize = if (_.started) 0 else 1;
        return SizeHint.new(
            saturatingSub(doubled.lower, sub_val),
            if (u := doubled.upper) saturatingSub(u, sub_val) else null
        );
    }
}

impl Iterator for Intersperse {
    fn next(*_): i64? {
        if (_.peek == null) {
            return null;
        }
        if (_.started) {
            _.started = false;
            return _.element;
        }
        let current = _.peek;
        _.peek = _.iter.next();
        if (_.peek != null) {
            _.started = true;
        }
        return current;
    }

    fn size_hint(): SizeHint {
        let n = _.iter.len() + (if (_.peek != null) 1 else 0);
        if (n == 0) {
            return SizeHint.exact(0);
        }
        let extra: usize = if (_.started) 0 else 1;
        return SizeHint.exact(saturatingSub(n * 2, extra));
    }
}

/// An iterator adaptor that inserts a closure-generated separator between adjacent items
/// (`intersperse.rs`).
@[Copy, Clone, Debug]
pub struct IntersperseWith {
    pub gen_fn: fn(): i64,
    pub iter: SliceIter,
    pub peek: i64?,
    pub emit_sep: bool,

    /// Creates a new `IntersperseWith` adaptor.
    pub static fn new(iter_in: SliceIter, f: fn(): i64): IntersperseWith {
        let it = iter_in.clone_iter();
        let first = it.next();
        return IntersperseWith {
            gen_fn: f,
            iter: it,
            peek: first,
            emit_sep: false,
        };
    }

    /// Yields the next item or freshly generated separator.
    pub fn next(*_): i64? {
        if (_.peek == null) {
            return null;
        }
        if (_.emit_sep) {
            _.emit_sep = false;
            return (_.gen_fn)();
        }
        let current = _.peek;
        _.peek = _.iter.next();
        if (_.peek != null) {
            _.emit_sep = true;
        }
        return current;
    }

    /// Returns the size hint.
    pub fn size_hint(): SizeHint {
        let n = _.iter.len() + (if (_.peek != null) 1 else 0);
        if (n == 0) {
            return SizeHint.exact(0);
        }
        let extra: usize = if (_.emit_sep) 0 else 1;
        return SizeHint.exact(saturatingSub(n * 2, extra));
    }
}

// ============================================================================
// 3. `PadUsing` (`pad_tail.rs`)
// ============================================================================

/// An iterator adaptor that pads a sequence to a minimum length by filling
/// missing elements using a closure `fn(usize): i64` (`pad_tail.rs`).
@[Copy, Clone, Debug]
pub struct PadUsing {
    pub iter: SliceIter,
    pub min_len: usize,
    pub pos: usize,
    pub filler: fn(usize): i64,

    /// Creates a new `PadUsing` adaptor.
    pub static fn new(iter: SliceIter, min_len: usize, filler: fn(usize): i64): PadUsing {
        return PadUsing {
            iter: iter,
            min_len: min_len,
            pos: 0,
            filler: filler,
        };
    }

    /// Advances the iterator, falling back to `filler(pos)` until `pos >= min_len`.
    pub fn next(*_): i64? {
        if (v := _.iter.next()) {
            _.pos = _.pos + 1;
            return v;
        }
        if (_.pos < _.min_len) {
            let v = (_.filler)(_.pos);
            _.pos = _.pos + 1;
            return v;
        }
        return null;
    }

    /// Double-ended support (`pad_tail.rs`).
    pub fn next_back(*_): i64? {
        let remaining_total = _.len();
        if (remaining_total == 0) {
            return null;
        }
        if (_.pos + _.iter.len() < _.min_len) {
            _.min_len = _.min_len - 1;
            return (_.filler)(_.min_len);
        }
        return _.iter.next_back();
    }

    /// Returns the exact remaining length.
    pub fn len(): usize {
        let it_len = _.iter.len();
        let pad_rem = saturatingSub(_.min_len, _.pos);
        return if (it_len > pad_rem) it_len else pad_rem;
    }

    /// Returns the size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

impl Iterator for PadUsing {
    fn next(*_): i64? {
        if (v := _.iter.next()) {
            _.pos = _.pos + 1;
            return v;
        }
        if (_.pos < _.min_len) {
            let v = (_.filler)(_.pos);
            _.pos = _.pos + 1;
            return v;
        }
        return null;
    }

    fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

impl DoubleEndedIterator for PadUsing {
    fn next_back(*_): i64? {
        if (_.len() == 0) {
            return null;
        }
        if (_.pos + _.iter.len() < _.min_len) {
            _.min_len = _.min_len - 1;
            return (_.filler)(_.min_len);
        }
        return _.iter.next_back();
    }
}

impl ExactSizeIterator for PadUsing {
    fn len(): usize {
        let it_len = _.iter.len();
        let pad_rem = saturatingSub(_.min_len, _.pos);
        return if (it_len > pad_rem) it_len else pad_rem;
    }

    fn is_empty(): bool {
        return _.len() == 0;
    }
}

// ============================================================================
// 4. `Batching`, `WhileSome`, `Positions`, `Update` (`adaptors/mod.rs`)
// ============================================================================

/// An iterator adaptor that lets a closure consume arbitrary numbers of elements
/// from the inner iterator to produce each output item (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct Batching {
    pub f: fn(*SliceIter): i64?,
    pub iter: SliceIter,

    /// Creates a new `Batching` adaptor.
    pub static fn new(iter: SliceIter, f: fn(*SliceIter): i64?): Batching {
        return Batching { f: f, iter: iter };
    }

    /// Calls `f(&_.iter)` to produce the next batch item.
    pub fn next(*_): i64? {
        return (_.f)(&_.iter);
    }

    /// Returns unbounded size hint `(0, null)`.
    pub fn size_hint(): SizeHint {
        return SizeHint.unbounded();
    }
}

impl Iterator for Batching {
    fn next(*_): i64? {
        return (_.f)(&_.iter);
    }

    fn size_hint(): SizeHint {
        return SizeHint.unbounded();
    }
}

/// An iterator adaptor that yields unwrapped elements from a slice of `i64?`
/// until the first `null` is encountered (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct WhileSome {
    pub data: []const i64?,
    pub pos: usize,
    pub done: bool,

    /// Creates a new `WhileSome` over `data`.
    pub static fn new(data: []const i64?): WhileSome {
        return WhileSome { data: data, pos: 0, done: false };
    }

    /// Yields the next non-null value, stopping permanently at the first `null`.
    pub fn next(*_): i64? {
        if (_.done || _.pos >= _.data.len) {
            _.done = true;
            return null;
        }
        let item = _.data[_.pos];
        _.pos = _.pos + 1;
        if (v := item) {
            return v;
        }
        _.done = true;
        return null;
    }

    /// Returns `(0, remaining)`.
    pub fn size_hint(): SizeHint {
        if (_.done) {
            return SizeHint.exact(0);
        }
        return SizeHint.new(0, saturatingSub(_.data.len, _.pos));
    }
}

/// An iterator adaptor that yields the 0-based indices of all elements satisfying
/// a predicate (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct Positions {
    pub iter: SliceIter,
    pub predicate: fn(i64): bool,
    pub count: usize,

    /// Creates a new `Positions` adaptor.
    pub static fn new(iter: SliceIter, predicate: fn(i64): bool): Positions {
        return Positions { iter: iter, predicate: predicate, count: 0 };
    }

    /// Advances until the next element matches `predicate` and returns its index.
    pub fn next(*_): usize? {
        while (v := _.iter.next()) {
            let idx = _.count;
            _.count = _.count + 1;
            if ((_.predicate)(v)) {
                return idx;
            }
        }
        return null;
    }

    /// Returns `(0, iter.size_hint().upper)`.
    pub fn size_hint(): SizeHint {
        return SizeHint.new(0, _.iter.size_hint().upper);
    }
}

/// An iterator adaptor that mutates each element in place via a closure before yielding it
/// (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct Update {
    pub iter: SliceIter,
    pub updater: fn(*i64),

    /// Creates a new `Update` adaptor.
    pub static fn new(iter: SliceIter, updater: fn(*i64)): Update {
        return Update { iter: iter, updater: updater };
    }

    /// Pulls the next item, applies `updater(&v)`, and yields the updated value.
    pub fn next(*_): i64? {
        if (v := _.iter.next()) {
            let mut_v = v;
            (_.updater)(&mut_v);
            return mut_v;
        }
        return null;
    }

    /// Pulls from the back, applies `updater(&v)`, and yields the updated value.
    pub fn next_back(*_): i64? {
        if (v := _.iter.next_back()) {
            let mut_v = v;
            (_.updater)(&mut_v);
            return mut_v;
        }
        return null;
    }

    /// Returns exact size hint of inner iterator.
    pub fn size_hint(): SizeHint {
        return _.iter.size_hint();
    }

    /// Returns exact remaining length.
    pub fn len(): usize {
        return _.iter.len();
    }
}

impl Iterator for Update {
    fn next(*_): i64? {
        if (v := _.iter.next()) {
            let mut_v = v;
            (_.updater)(&mut_v);
            return mut_v;
        }
        return null;
    }

    fn size_hint(): SizeHint {
        return _.iter.size_hint();
    }
}

// ============================================================================
// 5. Result-Aware Adaptors: `ResultItem`, `FilterOk`, `FilterMapOk`,
//    `MapSpecialCaseFn`, `MapOk`, `MapInto`, `FlattenOk`, `ProcessResults`
//    (`adaptors/mod.rs`, `adaptors/map.rs`, `flatten_ok.rs`, `process_results_impl.rs`)
// ============================================================================

/// Value-or-error item mirroring `Result<i64, i64>` for fallible iterator adaptors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ResultItem {
    pub is_ok: bool,
    pub ok_val: i64,
    pub err_val: i64,

    /// Constructs an `Ok(v)` item.
    pub static fn ok(v: i64): ResultItem {
        return ResultItem { is_ok: true, ok_val: v, err_val: 0 };
    }

    /// Constructs an `Err(e)` item.
    pub static fn err(e: i64): ResultItem {
        return ResultItem { is_ok: false, ok_val: 0, err_val: e };
    }
}

/// Iterator over a slice of `ResultItem`.
@[Copy, Clone, Debug]
pub struct ResultSliceIter {
    pub data: []const ResultItem,
    pub front: usize,
    pub back: usize,

    /// Creates a new `ResultSliceIter`.
    pub static fn new(data: []const ResultItem): ResultSliceIter {
        return ResultSliceIter { data: data, front: 0, back: data.len };
    }

    /// Advances from front.
    pub fn next(*_): ResultItem? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.data[_.front];
        _.front = _.front + 1;
        return v;
    }

    /// Advances from back.
    pub fn next_back(*_): ResultItem? {
        if (_.front >= _.back) {
            return null;
        }
        _.back = _.back - 1;
        return _.data[_.back];
    }

    /// Remaining length.
    pub fn len(): usize {
        if (_.front >= _.back) {
            return 0;
        }
        return _.back - _.front;
    }
}

/// Trait for special-case map adaptors (`adaptors/map.rs`: `MapOk`, `MapInto`).
pub trait MapSpecialCaseFn {
    /// Applies the mapping function to a `ResultItem`.
    fn call(*_, item: ResultItem): ResultItem;
}

/// Special-case mapper applying a function to `Ok` values while passing `Err` through (`MapOk`).
@[Copy, Clone, Debug]
pub struct MapSpecialCaseFnOk {
    pub f: fn(i64): i64,
}

impl MapSpecialCaseFn for MapSpecialCaseFnOk {
    fn call(*_, item: ResultItem): ResultItem {
        if (item.is_ok) {
            return ResultItem.ok((_.f)(item.ok_val));
        }
        return item;
    }
}

/// An iterator adaptor that maps `Ok` values while passing `Err` values through unchanged
/// (`adaptors/map.rs`).
@[Copy, Clone, Debug]
pub struct MapOk {
    pub iter: ResultSliceIter,
    pub f: fn(i64): i64,

    /// Creates a new `MapOk` adaptor.
    pub static fn new(iter: ResultSliceIter, f: fn(i64): i64): MapOk {
        return MapOk { iter: iter, f: f };
    }

    /// Yields the next mapped `ResultItem`.
    pub fn next(*_): ResultItem? {
        if (item := _.iter.next()) {
            if (item.is_ok) {
                return ResultItem.ok((_.f)(item.ok_val));
            }
            return item;
        }
        return null;
    }

    /// Exact remaining length.
    pub fn len(): usize {
        return _.iter.len();
    }
}

/// An iterator adaptor that converts each `i64` element into `f64` (`adaptors/map.rs`: `MapInto`).
@[Copy, Clone, Debug]
pub struct MapIntoF64 {
    pub iter: SliceIter,

    /// Creates a new `MapIntoF64` adaptor.
    pub static fn new(iter: SliceIter): MapIntoF64 {
        return MapIntoF64 { iter: iter };
    }

    /// Yields the next element converted to `f64`.
    pub fn next(*_): f64? {
        if (v := _.iter.next()) {
            return v as f64;
        }
        return null;
    }

    /// Exact remaining length.
    pub fn len(): usize {
        return _.iter.len();
    }
}

/// An iterator adaptor that filters `Ok` values while passing `Err` values through unchanged
/// (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct FilterOk {
    pub iter: ResultSliceIter,
    pub predicate: fn(i64): bool,

    /// Creates a new `FilterOk` adaptor.
    pub static fn new(iter: ResultSliceIter, predicate: fn(i64): bool): FilterOk {
        return FilterOk { iter: iter, predicate: predicate };
    }

    /// Yields the next `Err` or `Ok` matching `predicate`.
    pub fn next(*_): ResultItem? {
        while (item := _.iter.next()) {
            if (!item.is_ok) {
                return item;
            }
            if ((_.predicate)(item.ok_val)) {
                return item;
            }
        }
        return null;
    }
}

/// An iterator adaptor that filters and maps `Ok` values while passing `Err` values through
/// (`adaptors/mod.rs`).
@[Copy, Clone, Debug]
pub struct FilterMapOk {
    pub iter: ResultSliceIter,
    pub f: fn(i64): i64?,

    /// Creates a new `FilterMapOk` adaptor.
    pub static fn new(iter: ResultSliceIter, f: fn(i64): i64?): FilterMapOk {
        return FilterMapOk { iter: iter, f: f };
    }

    /// Yields the next `Err` or mapped `Ok`.
    pub fn next(*_): ResultItem? {
        while (item := _.iter.next()) {
            if (!item.is_ok) {
                return item;
            }
            if (mapped := (_.f)(item.ok_val)) {
                return ResultItem.ok(mapped);
            }
        }
        return null;
    }
}

/// Result slice item used by `FlattenOk`: either `Ok(slice)` or `Err(code)`.
@[Copy, Clone, Debug]
pub struct ResultSliceChunk {
    pub is_ok: bool,
    pub slice: []const i64,
    pub err_val: i64,
}

/// An iterator adaptor that flattens `Ok(slice)` elements while passing `Err` elements through
/// (`flatten_ok.rs`).
@[Copy, Clone, Debug]
pub struct FlattenOk {
    pub outer: []const ResultSliceChunk,
    pub outer_pos: usize,
    pub inner: SliceIter,
    pub has_inner: bool,

    /// Creates a new `FlattenOk` over `outer`.
    pub static fn new(outer: []const ResultSliceChunk): FlattenOk {
        return FlattenOk {
            outer: outer,
            outer_pos: 0,
            inner: SliceIter.empty(),
            has_inner: false,
        };
    }

    /// Yields the next flattened `Ok(item)` or `Err(code)`.
    pub fn next(*_): ResultItem? {
        while (true) {
            if (_.has_inner) {
                if (v := _.inner.next()) {
                    return ResultItem.ok(v);
                }
                _.has_inner = false;
            }
            if (_.outer_pos >= _.outer.len) {
                return null;
            }
            let chunk = _.outer[_.outer_pos];
            _.outer_pos = _.outer_pos + 1;
            if (!chunk.is_ok) {
                return ResultItem.err(chunk.err_val);
            }
            _.inner = SliceIter.new(chunk.slice);
            _.has_inner = true;
        }
        return null;
    }
}

/// An iterator that unwraps `Ok` values and short-circuits on the first `Err`,
/// storing the error in `err_slot` (`process_results_impl.rs`).
@[Copy, Clone, Debug]
pub struct ProcessResults {
    pub iter: ResultSliceIter,
    pub err_slot: *i64?,

    /// Creates a new `ProcessResults` adaptor.
    pub static fn new(iter: ResultSliceIter, err_slot: *i64?): ProcessResults {
        return ProcessResults { iter: iter, err_slot: err_slot };
    }

    /// Yields the next `Ok` value, or records the `Err` and returns `null`.
    pub fn next(*_): i64? {
        if (_.err_slot.* != null) {
            return null;
        }
        if (item := _.iter.next()) {
            if (item.is_ok) {
                return item.ok_val;
            }
            _.err_slot.* = item.err_val;
            return null;
        }
        return null;
    }

    /// Returns `(0, iter.len())`.
    pub fn size_hint(): SizeHint {
        return SizeHint.new(0, _.iter.len());
    }
}

/// "Lift" a function of the values of an iterator so that it can process an iterator of `ResultItem`
/// (`process_results_impl::process_results`).
pub fn processResults(
    iter: ResultSliceIter,
    processor: fn(*ProcessResults): i64
): ResultItem {
    let err_val: i64? = null;
    let pr = ProcessResults.new(iter, &err_val);
    let out = processor(&pr);
    if (e := err_val) {
        return ResultItem.err(e);
    }
    return ResultItem.ok(out);
}
