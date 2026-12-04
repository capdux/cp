// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Lazy consecutive grouping (`ChunkBy` / `GroupBy`), fixed-size `Chunks`,
// and hash-based `GroupingMap` / `GroupMap` aggregations
// (1:1 port from itertools-0.13.0/src/{groupbylazy.rs, grouping_map.rs, group_map.rs}).

import {
    Ordering,
    cmpI64,
    SizeHint,
    SliceIter,
    PairI64,
    MinMaxResult,
    saturatingSub,
} from "./types.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. `KeyFunction`, `ChunkBy` / `GroupBy`, and `IntoChunks` (`groupbylazy.rs`)
// ============================================================================

/// Trait abstracting key extraction for `ChunkBy` / `GroupBy` (`groupbylazy.rs`).
pub trait KeyFunction {
    /// Computes the grouping key for element `elt`.
    fn call_mut(*_, elt: i64): i64;
}

/// Closure-backed `KeyFunction` implementation.
@[Copy, Clone, Debug]
pub struct FnKeyFunction {
    pub f: fn(i64): i64,
}

impl KeyFunction for FnKeyFunction {
    fn call_mut(*_, elt: i64): i64 {
        return (_.f)(elt);
    }
}

/// A single consecutive group yielded by `ChunkBy` / `GroupBy` (`groupbylazy.rs`).
@[Copy, Clone, Debug]
pub struct GroupSlice {
    pub key: i64,
    pub iter: SliceIter,

    /// Returns the slice of elements belonging to this group.
    pub fn as_slice(): []const i64 {
        return _.iter.as_slice();
    }

    /// Returns the number of elements in this group.
    pub fn len(): usize {
        return _.iter.len();
    }
}

/// Lazy iterator that groups **consecutive** elements sharing the same key
/// (`groupbylazy.rs`: `ChunkBy` / `GroupBy`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct ChunkBy {
    pub data: []const i64,
    pub pos: usize,
    pub key_fn: fn(i64): i64,

    /// Creates a new `ChunkBy` over `iter` using `key_fn`.
    pub static fn new(iter: SliceIter, key_fn: fn(i64): i64): ChunkBy {
        return ChunkBy {
            data: iter.as_slice(),
            pos: 0,
            key_fn: key_fn,
        };
    }

    /// Yields the next consecutive `(key, group_iter)` run.
    pub fn next(*_): GroupSlice? {
        if (_.pos >= _.data.len) {
            return null;
        }
        let start = _.pos;
        let k = (_.key_fn)(_.data[start]);
        _.pos = _.pos + 1;
        while (_.pos < _.data.len && (_.key_fn)(_.data[_.pos]) == k) {
            _.pos = _.pos + 1;
        }
        return GroupSlice {
            key: k,
            iter: SliceIter.new(_.data[start.._.pos]),
        };
    }
}

/// Alias matching Rust `itertools::GroupBy` (deprecated alias for `ChunkBy` in 0.13).
@cfg(FEATURE_USE_ALLOC)
pub type GroupBy = ChunkBy;

/// Lazy iterator yielding contiguous chunks of size `chunk_size` (last chunk may be shorter)
/// (`groupbylazy.rs`: `IntoChunks` / `Chunks`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct IntoChunks {
    pub data: []const i64,
    pub pos: usize,
    pub chunk_size: usize,

    /// Creates a new `IntoChunks` over `iter` with fixed `chunk_size` (>= 1).
    pub static fn new(iter: SliceIter, chunk_size: usize): IntoChunks {
        let sz = if (chunk_size == 0) 1 else chunk_size;
        return IntoChunks {
            data: iter.as_slice(),
            pos: 0,
            chunk_size: sz,
        };
    }

    /// Yields the next chunk as a `SliceIter`.
    pub fn next(*_): SliceIter? {
        if (_.pos >= _.data.len) {
            return null;
        }
        let start = _.pos;
        let end = start + _.chunk_size;
        if (end > _.data.len) {
            end = _.data.len;
        }
        _.pos = end;
        return SliceIter.new(_.data[start..end]);
    }

    /// Exact number of remaining chunks.
    pub fn len(): usize {
        let rem = saturatingSub(_.data.len, _.pos);
        if (rem == 0) {
            return 0;
        }
        return (rem + _.chunk_size - 1) / _.chunk_size;
    }

    /// Exact size hint.
    pub fn size_hint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

/// Alias matching Rust `itertools::Chunks`.
@cfg(FEATURE_USE_ALLOC)
pub type Chunks = IntoChunks;

// ============================================================================
// 2. `GroupingMap` & `GroupMap` (`grouping_map.rs`, `group_map.rs`)
// ============================================================================

/// Key-value aggregation table returned by `GroupingMap` operations (zero-heap fixed capacity 128).
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct KeyValueMap {
    pub keys: [128]i64,
    pub values: [128]i64,
    pub count: usize,

    /// Creates an empty `KeyValueMap`.
    pub static fn empty(): KeyValueMap {
        return KeyValueMap {
            keys: [0; 128],
            values: [0; 128],
            count: 0,
        };
    }

    /// Looks up `key`, returning its slot index or `null`.
    pub fn find_slot(key: i64): usize? {
        let i: usize = 0;
        while (i < _.count) {
            if (_.keys[i] == key) {
                return i;
            }
            i = i + 1;
        }
        return null;
    }

    /// Looks up the value for `key`.
    pub fn get(key: i64): i64? {
        if (slot := _.find_slot(key)) {
            return _.values[slot];
        }
        return null;
    }

    /// Inserts or updates `(key, value)`. Returns true if stored.
    pub fn put(*_, key: i64, value: i64): bool {
        if (slot := _.find_slot(key)) {
            _.values[slot] = value;
            return true;
        }
        if (_.count >= 128) {
            return false;
        }
        _.keys[_.count] = key;
        _.values[_.count] = value;
        _.count = _.count + 1;
        return true;
    }
}

/// MinMax aggregation table returned by `GroupingMap::minmax` (`grouping_map.rs`).
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct KeyMinMaxMap {
    pub keys: [128]i64,
    pub results: [128]MinMaxResult,
    pub count: usize,

    /// Creates an empty `KeyMinMaxMap`.
    pub static fn empty(): KeyMinMaxMap {
        return KeyMinMaxMap {
            keys: [0; 128],
            results: [MinMaxResult.no_elements(); 128],
            count: 0,
        };
    }

    /// Looks up `MinMaxResult` for `key`.
    pub fn get(key: i64): MinMaxResult? {
        let i: usize = 0;
        while (i < _.count) {
            if (_.keys[i] == key) {
                return _.results[i];
            }
            i = i + 1;
        }
        return null;
    }

    /// Updates the minmax entry for `key` with observation `val`.
    pub fn observe(*_, key: i64, val: i64) {
        let i: usize = 0;
        while (i < _.count) {
            if (_.keys[i] == key) {
                let cur = _.results[i];
                let lo = if (val < cur.min) val else cur.min;
                let hi = if (val > cur.max) val else cur.max;
                _.results[i] = MinMaxResult.min_max(lo, hi);
                return;
            }
            i = i + 1;
        }
        if (_.count < 128) {
            _.keys[_.count] = key;
            _.results[_.count] = MinMaxResult.one_element(val);
            _.count = _.count + 1;
        }
    }
}

/// Grouped bucket map returned by `into_group_map` / `into_group_map_by` (`group_map.rs`).
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct GroupMap {
    pub keys: [64]i64,
    pub buckets: [64][32]i64,
    pub bucket_lens: [64]usize,
    pub num_groups: usize,

    /// Creates an empty `GroupMap`.
    pub static fn empty(): GroupMap {
        return GroupMap {
            keys: [0; 64],
            buckets: [[0; 32]; 64],
            bucket_lens: [0; 64],
            num_groups: 0,
        };
    }

    /// Appends `val` into the bucket for `key`.
    pub fn push(*_, key: i64, val: i64) {
        let i: usize = 0;
        while (i < _.num_groups) {
            if (_.keys[i] == key) {
                let bl = _.bucket_lens[i];
                if (bl < 32) {
                    _.buckets[i][bl] = val;
                    _.bucket_lens[i] = bl + 1;
                }
                return;
            }
            i = i + 1;
        }
        if (_.num_groups < 64) {
            let g = _.num_groups;
            _.keys[g] = key;
            _.buckets[g][0] = val;
            _.bucket_lens[g] = 1;
            _.num_groups = g + 1;
        }
    }

    /// Returns the slice of values collected under `key`.
    pub fn get(key: i64): []const i64 {
        let i: usize = 0;
        while (i < _.num_groups) {
            if (_.keys[i] == key) {
                return _.buckets[i][0.._.bucket_lens[i]];
            }
            i = i + 1;
        }
        return &[];
    }
}

/// A wrapper to allow for an easy specification of reductions on `(key, value)` pairs
/// (`grouping_map.rs`: `GroupingMap`).
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct GroupingMap {
    pub iter: SliceIter,
    pub key_fn: fn(i64): i64,

    /// Creates a new `GroupingMap` grouping elements of `iter` by `key_fn`.
    pub static fn new(iter: SliceIter, key_fn: fn(i64): i64): GroupingMap {
        return GroupingMap { iter: iter, key_fn: key_fn };
    }

    /// Aggregates each group using a custom accumulator (`GroupingMap::aggregate`).
    pub fn aggregate(*_, op: fn(i64?, i64, i64): i64?): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            let prev = map.get(k);
            if (nxt := op(prev, k, v)) {
                * = map.put(k, nxt);
            }
        }
        return map;
    }

    /// Folds each group starting from `init` (`GroupingMap::fold`).
    pub fn fold(*_, init: i64, op: fn(i64, i64, i64): i64): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            let acc = init;
            if (prev := map.get(k)) {
                acc = prev;
            }
            * = map.put(k, op(acc, k, v));
        }
        return map;
    }

    /// Reduces each group using the first element as the initial accumulator (`GroupingMap::reduce`).
    pub fn reduce(*_, op: fn(i64, i64, i64): i64): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            if (prev := map.get(k)) {
                * = map.put(k, op(prev, k, v));
            } else {
                * = map.put(k, v);
            }
        }
        return map;
    }

    /// Sums the values in each group (`GroupingMap::sum`).
    pub fn sum(*_): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            let acc: i64 = 0;
            if (prev := map.get(k)) {
                acc = prev;
            }
            * = map.put(k, acc + v);
        }
        return map;
    }

    /// Multiplies the values in each group (`GroupingMap::product`).
    pub fn product(*_): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            let acc: i64 = 1;
            if (prev := map.get(k)) {
                acc = prev;
            }
            * = map.put(k, acc * v);
        }
        return map;
    }

    /// Computes the maximum value in each group (`GroupingMap::max`).
    pub fn max(*_): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            if (prev := map.get(k)) {
                if (v >= prev) {
                    * = map.put(k, v);
                }
            } else {
                * = map.put(k, v);
            }
        }
        return map;
    }

    /// Computes the minimum value in each group (`GroupingMap::min`).
    pub fn min(*_): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            if (prev := map.get(k)) {
                if (v < prev) {
                    * = map.put(k, v);
                }
            } else {
                * = map.put(k, v);
            }
        }
        return map;
    }

    /// Computes both minimum and maximum in each group (`GroupingMap::minmax`).
    pub fn minmax(*_): KeyMinMaxMap {
        let map = KeyMinMaxMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            map.observe(k, v);
        }
        return map;
    }

    /// Counts occurrences of each key (`GroupingMap::counts`).
    pub fn counts(*_): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            let c: i64 = 0;
            if (prev := map.get(k)) {
                c = prev;
            }
            * = map.put(k, c + 1);
        }
        return map;
    }

    /// Collects all values per key into a `GroupMap` (`GroupingMap::collect`).
    pub fn collect(*_): GroupMap {
        let gm = GroupMap.empty();
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            gm.push(k, v);
        }
        return gm;
    }
}

/// Collects `(key, value)` pairs into a `GroupMap` (`group_map::into_group_map`).
@cfg(FEATURE_USE_STD)
pub fn intoGroupMap(pairs: []const PairI64): GroupMap {
    let gm = GroupMap.empty();
    let i: usize = 0;
    while (i < pairs.len) {
        gm.push(pairs[i].first, pairs[i].second);
        i = i + 1;
    }
    return gm;
}

/// Collects elements of `iter` grouped by `key_fn` into a `GroupMap` (`group_map::into_group_map_by`).
@cfg(FEATURE_USE_STD)
pub fn intoGroupMapBy(iter_in: SliceIter, key_fn: fn(i64): i64): GroupMap {
    let gm = GroupMap.empty();
    let it = iter_in.clone_iter();
    while (v := it.next()) {
        gm.push(key_fn(v), v);
    }
    return gm;
}
