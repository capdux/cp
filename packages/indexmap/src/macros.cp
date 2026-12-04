// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Complete 1:1 migration of ALL 11 Rust `macro_rules!` from `indexmap-2.14.2`:
//   1. `indexmap_with_default!` (`src/macros.rs`)
//   2. `indexmap!` (`src/macros.rs`, `@cfg(FEATURE_STD)`)
//   3. `indexset_with_default!` (`src/macros.rs`)
//   4. `indexset!` (`src/macros.rs`, `@cfg(FEATURE_STD)`)
//   5. `iterator_methods!` (`src/macros.rs`)
//   6. `double_ended_iterator_methods!` (`src/macros.rs`)
//   7. `parallel_iterator_methods!` (`src/macros.rs`, `@cfg(FEATURE_RAYON)`)
//   8. `indexed_parallel_iterator_methods!` (`src/macros.rs`, `@cfg(FEATURE_RAYON)`)
//   9. `map::slice::impl_index!` (`src/map/slice.rs`)
//  10. `set::slice::impl_index!` (`src/set/slice.rs`)
//  11. `map::tests::move_index_oob!` (`src/map/tests.rs`)

import { Vec } from "cap:collections";
import {
    Bucket,
    BuildHasherDefault,
    KeyValuePair,
    RandomState,
    RangeSpec,
    eqI64,
    eqString,
    eqU64,
    eqUsize,
} from "./util.cp";
import {
    IndexMap,
    fnvHashI64,
    fnvHashString,
    fnvHashU64,
    fnvHashUsize,
    randomHashI64,
    randomHashString,
    randomHashU64,
    randomHashUsize,
} from "./map.cp";
import { MapSlice } from "./map_slice.cp";
import { MapIter, SizeHint } from "./map_iter.cp";
import { IndexSet } from "./set.cp";
import { SetSlice } from "./set_slice.cp";
import { SetIter } from "./set_iter.cp";
import { MapParIter, SetParIter } from "./rayon_ext.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;
/// Compile-time feature gate mirroring Cargo `rayon` feature.
const FEATURE_RAYON: bool = true;

// ============================================================================
// Macro #1: `indexmap_with_default!` (`src/macros.rs:42`)
// ============================================================================

/// Create an empty `IndexMap<K, V, BuildHasherDefault>` (no-std compatible).
///
/// Ported from Rust `macro_rules! indexmap_with_default!` (`indexmap_with_default!()`).
pub fn indexmapWithDefaultEmpty<K, V>(
    hash_fn: fn(BuildHasherDefault, K): u64,
    eq_fn: fn(K, K): bool
): IndexMap<K, V, BuildHasherDefault> {
    return IndexMap<K, V, BuildHasherDefault>.withHasher(BuildHasherDefault.new(), hash_fn, eq_fn);
}

/// Create an `IndexMap<K, V, BuildHasherDefault>` pre-populated from `pairs`.
///
/// Ported from Rust `macro_rules! indexmap_with_default!` (`indexmap_with_default!{ H; k => v, ... }`).
pub fn indexmapWithDefault<K, V>(
    pairs: []const KeyValuePair<K, V>,
    hash_fn: fn(BuildHasherDefault, K): u64,
    eq_fn: fn(K, K): bool
): IndexMap<K, V, BuildHasherDefault> {
    let map = IndexMap<K, V, BuildHasherDefault>.withCapacityAndHasher(
        pairs.len,
        BuildHasherDefault.new(),
        hash_fn,
        eq_fn
    );
    let i: usize = 0;
    while (i < pairs.len) {
        let p = pairs[i];
        * = map.insert(p.key, p.value);
        i += 1;
    }
    return map;
}

/// Convenience `indexmap_with_default!` specialization for `u64 -> i64`.
pub fn indexmapWithDefaultU64(pairs: []const KeyValuePair<u64, i64>): IndexMap<u64, i64, BuildHasherDefault> {
    let map = IndexMap<u64, i64, BuildHasherDefault>.withCapacityAndHasher(
        pairs.len,
        BuildHasherDefault.new(),
        fnvHashU64,
        eqU64
    );
    let i: usize = 0;
    while (i < pairs.len) {
        let p = pairs[i];
        * = map.insert(p.key, p.value);
        i += 1;
    }
    return map;
}

/// Convenience `indexmap_with_default!` specialization for `string -> i64`.
pub fn indexmapWithDefaultStr(pairs: []const KeyValuePair<string, i64>): IndexMap<string, i64, BuildHasherDefault> {
    let map = IndexMap<string, i64, BuildHasherDefault>.withCapacityAndHasher(
        pairs.len,
        BuildHasherDefault.new(),
        fnvHashString,
        eqString
    );
    let i: usize = 0;
    while (i < pairs.len) {
        let p = pairs[i];
        * = map.insert(p.key, p.value);
        i += 1;
    }
    return map;
}

// ============================================================================
// Macro #2: `indexmap!` (`src/macros.rs:91`, `@cfg(FEATURE_STD)`)
// ============================================================================

/// Create an empty `IndexMap<K, V, RandomState>` (`indexmap!{}`).
///
/// Ported from Rust `macro_rules! indexmap!`.
@cfg(FEATURE_STD)
pub fn indexmapEmpty<K, V>(
    hash_fn: fn(RandomState, K): u64,
    eq_fn: fn(K, K): bool
): IndexMap<K, V, RandomState> {
    return IndexMap<K, V, RandomState>.withHasher(RandomState.new(), hash_fn, eq_fn);
}

/// Create an `IndexMap<K, V, RandomState>` pre-populated from `pairs` (`indexmap!{ k => v, ... }`).
///
/// Ported from Rust `macro_rules! indexmap!`.
@cfg(FEATURE_STD)
pub fn indexmapFromPairs<K, V>(
    pairs: []const KeyValuePair<K, V>,
    hash_fn: fn(RandomState, K): u64,
    eq_fn: fn(K, K): bool
): IndexMap<K, V, RandomState> {
    let map = IndexMap<K, V, RandomState>.withCapacityAndHasher(
        pairs.len,
        RandomState.new(),
        hash_fn,
        eq_fn
    );
    let i: usize = 0;
    while (i < pairs.len) {
        let p = pairs[i];
        * = map.insert(p.key, p.value);
        i += 1;
    }
    return map;
}

/// Convenience `indexmap!` specialization for `u64 -> i64`.
@cfg(FEATURE_STD)
pub fn indexmapU64(pairs: []const KeyValuePair<u64, i64>): IndexMap<u64, i64, RandomState> {
    let map = IndexMap<u64, i64, RandomState>.withCapacityAndHasher(
        pairs.len,
        RandomState.new(),
        randomHashU64,
        eqU64
    );
    let i: usize = 0;
    while (i < pairs.len) {
        let p = pairs[i];
        * = map.insert(p.key, p.value);
        i += 1;
    }
    return map;
}

/// Convenience `indexmap!` specialization for `string -> i64`.
@cfg(FEATURE_STD)
pub fn indexmapStr(pairs: []const KeyValuePair<string, i64>): IndexMap<string, i64, RandomState> {
    let map = IndexMap<string, i64, RandomState>.withCapacityAndHasher(
        pairs.len,
        RandomState.new(),
        randomHashString,
        eqString
    );
    let i: usize = 0;
    while (i < pairs.len) {
        let p = pairs[i];
        * = map.insert(p.key, p.value);
        i += 1;
    }
    return map;
}

/// Convenience `indexmap!` specialization for `i64 -> i64`.
@cfg(FEATURE_STD)
pub fn indexmapI64(pairs: []const KeyValuePair<i64, i64>): IndexMap<i64, i64, RandomState> {
    let map = IndexMap<i64, i64, RandomState>.withCapacityAndHasher(
        pairs.len,
        RandomState.new(),
        randomHashI64,
        eqI64
    );
    let i: usize = 0;
    while (i < pairs.len) {
        let p = pairs[i];
        * = map.insert(p.key, p.value);
        i += 1;
    }
    return map;
}

// ============================================================================
// Macro #3: `indexset_with_default!` (`src/macros.rs:149`)
// ============================================================================

/// Create an empty `IndexSet<T, BuildHasherDefault>` (no-std compatible).
///
/// Ported from Rust `macro_rules! indexset_with_default!`.
pub fn indexsetWithDefaultEmpty<T>(
    hash_fn: fn(BuildHasherDefault, T): u64,
    eq_fn: fn(T, T): bool
): IndexSet<T, BuildHasherDefault> {
    return IndexSet<T, BuildHasherDefault>.withHasher(BuildHasherDefault.new(), hash_fn, eq_fn);
}

/// Create an `IndexSet<T, BuildHasherDefault>` pre-populated from `values`.
///
/// Ported from Rust `macro_rules! indexset_with_default!`.
pub fn indexsetWithDefault<T>(
    values: []const T,
    hash_fn: fn(BuildHasherDefault, T): u64,
    eq_fn: fn(T, T): bool
): IndexSet<T, BuildHasherDefault> {
    let set = IndexSet<T, BuildHasherDefault>.withCapacityAndHasher(
        values.len,
        BuildHasherDefault.new(),
        hash_fn,
        eq_fn
    );
    let i: usize = 0;
    while (i < values.len) {
        * = set.insert(values[i]);
        i += 1;
    }
    return set;
}

/// Convenience `indexset_with_default!` specialization for `u64`.
pub fn indexsetWithDefaultU64(values: []const u64): IndexSet<u64, BuildHasherDefault> {
    let set = IndexSet<u64, BuildHasherDefault>.withCapacityAndHasher(
        values.len,
        BuildHasherDefault.new(),
        fnvHashU64,
        eqU64
    );
    let i: usize = 0;
    while (i < values.len) {
        * = set.insert(values[i]);
        i += 1;
    }
    return set;
}

/// Convenience `indexset_with_default!` specialization for `string`.
pub fn indexsetWithDefaultStr(values: []const string): IndexSet<string, BuildHasherDefault> {
    let set = IndexSet<string, BuildHasherDefault>.withCapacityAndHasher(
        values.len,
        BuildHasherDefault.new(),
        fnvHashString,
        eqString
    );
    let i: usize = 0;
    while (i < values.len) {
        * = set.insert(values[i]);
        i += 1;
    }
    return set;
}

// ============================================================================
// Macro #4: `indexset!` (`src/macros.rs:198`, `@cfg(FEATURE_STD)`)
// ============================================================================

/// Create an empty `IndexSet<T, RandomState>` (`indexset!{}`).
///
/// Ported from Rust `macro_rules! indexset!`.
@cfg(FEATURE_STD)
pub fn indexsetEmpty<T>(
    hash_fn: fn(RandomState, T): u64,
    eq_fn: fn(T, T): bool
): IndexSet<T, RandomState> {
    return IndexSet<T, RandomState>.withHasher(RandomState.new(), hash_fn, eq_fn);
}

/// Create an `IndexSet<T, RandomState>` pre-populated from `values` (`indexset!{ v1, v2, ... }`).
///
/// Ported from Rust `macro_rules! indexset!`.
@cfg(FEATURE_STD)
pub fn indexsetFromSlice<T>(
    values: []const T,
    hash_fn: fn(RandomState, T): u64,
    eq_fn: fn(T, T): bool
): IndexSet<T, RandomState> {
    let set = IndexSet<T, RandomState>.withCapacityAndHasher(
        values.len,
        RandomState.new(),
        hash_fn,
        eq_fn
    );
    let i: usize = 0;
    while (i < values.len) {
        * = set.insert(values[i]);
        i += 1;
    }
    return set;
}

/// Convenience `indexset!` specialization for `u64`.
@cfg(FEATURE_STD)
pub fn indexsetU64(values: []const u64): IndexSet<u64, RandomState> {
    let set = IndexSet<u64, RandomState>.withCapacityAndHasher(
        values.len,
        RandomState.new(),
        randomHashU64,
        eqU64
    );
    let i: usize = 0;
    while (i < values.len) {
        * = set.insert(values[i]);
        i += 1;
    }
    return set;
}

/// Convenience `indexset!` specialization for `string`.
@cfg(FEATURE_STD)
pub fn indexsetStr(values: []const string): IndexSet<string, RandomState> {
    let set = IndexSet<string, RandomState>.withCapacityAndHasher(
        values.len,
        RandomState.new(),
        randomHashString,
        eqString
    );
    let i: usize = 0;
    while (i < values.len) {
        * = set.insert(values[i]);
        i += 1;
    }
    return set;
}

/// Convenience `indexset!` specialization for `usize`.
@cfg(FEATURE_STD)
pub fn indexsetUsize(values: []const usize): IndexSet<usize, RandomState> {
    let set = IndexSet<usize, RandomState>.withCapacityAndHasher(
        values.len,
        RandomState.new(),
        randomHashUsize,
        eqUsize
    );
    let i: usize = 0;
    while (i < values.len) {
        * = set.insert(values[i]);
        i += 1;
    }
    return set;
}

// ============================================================================
// Macro #5 & #6: `iterator_methods!` & `double_ended_iterator_methods!` (`src/macros.rs:215, 250`)
// ============================================================================

/// Forward `Iterator::next` with element projection `map_elt` (migrated from `iterator_methods!`).
pub fn iterNextMapped<K, V, R>(it: *MapIter<K, V>, map_elt: fn(KeyValuePair<K, V>): R): R? {
    if (item := it.next()) {
        return map_elt(item);
    }
    return null;
}

/// Forward `Iterator::size_hint` (migrated from `iterator_methods!`).
pub fn iterSizeHint<K, V>(it: MapIter<K, V>): SizeHint {
    return it.sizeHint();
}

/// Forward `Iterator::count` (migrated from `iterator_methods!`).
pub fn iterCount<K, V>(it: *MapIter<K, V>): usize {
    return it.count();
}

/// Forward `Iterator::nth` with element projection `map_elt` (migrated from `iterator_methods!`).
pub fn iterNthMapped<K, V, R>(it: *MapIter<K, V>, n: usize, map_elt: fn(KeyValuePair<K, V>): R): R? {
    if (item := it.nth(n)) {
        return map_elt(item);
    }
    return null;
}

/// Forward `Iterator::last` with element projection `map_elt` (migrated from `iterator_methods!`).
pub fn iterLastMapped<K, V, R>(it: *MapIter<K, V>, map_elt: fn(KeyValuePair<K, V>): R): R? {
    if (item := it.last()) {
        return map_elt(item);
    }
    return null;
}

/// Forward `DoubleEndedIterator::next_back` with element projection `map_elt`
/// (migrated from `double_ended_iterator_methods!`).
pub fn iterNextBackMapped<K, V, R>(it: *MapIter<K, V>, map_elt: fn(KeyValuePair<K, V>): R): R? {
    if (item := it.nextBack()) {
        return map_elt(item);
    }
    return null;
}

/// Forward `DoubleEndedIterator::nth_back` with element projection `map_elt`
/// (migrated from `double_ended_iterator_methods!`).
pub fn iterNthBackMapped<K, V, R>(it: *MapIter<K, V>, n: usize, map_elt: fn(KeyValuePair<K, V>): R): R? {
    if (item := it.nthBack(n)) {
        return map_elt(item);
    }
    return null;
}

// ============================================================================
// Macro #7 & #8: `parallel_iterator_methods!` & `indexed_parallel_iterator_methods!`
// (`src/macros.rs:267, 292`, `@cfg(FEATURE_RAYON)`)
// ============================================================================

/// Forward `ParallelIterator::opt_len` (migrated from `parallel_iterator_methods!`).
@cfg(FEATURE_RAYON)
pub fn parIterOptLen<K, V>(pit: MapParIter<K, V>): usize? {
    return pit.optLen();
}

/// Forward `ParallelIterator::drive_unindexed` via `consume(key, value)`
/// (migrated from `parallel_iterator_methods!`).
@cfg(FEATURE_RAYON)
pub fn parIterDriveUnindexed<K, V>(pit: MapParIter<K, V>, consume: fn(K, V)) {
    pit.forEach(consume);
}

/// Forward `IndexedParallelIterator::len` (migrated from `indexed_parallel_iterator_methods!`).
@cfg(FEATURE_RAYON)
pub fn parIterLen<K, V>(pit: MapParIter<K, V>): usize {
    return pit.len();
}

/// Forward `IndexedParallelIterator::drive` via `consume(idx, key, value)`
/// (migrated from `indexed_parallel_iterator_methods!`).
@cfg(FEATURE_RAYON)
pub fn parIterDriveIndexed<K, V>(pit: MapParIter<K, V>, consume: fn(usize, K, V)) {
    let i: usize = 0;
    while (i < pit.entries.len) {
        let b = pit.entries[i];
        consume(i, b.key, b.value);
        i += 1;
    }
}

/// Forward `IndexedParallelIterator::with_producer` on a `SetParIter<T>`
/// (migrated from `indexed_parallel_iterator_methods!`).
@cfg(FEATURE_RAYON)
pub fn setParIterDriveIndexed<T>(pit: SetParIter<T>, consume: fn(usize, T)) {
    let i: usize = 0;
    while (i < pit.entries.len) {
        consume(i, pit.entries[i].key);
        i += 1;
    }
}

// ============================================================================
// Macro #9 & #10: `map::slice::impl_index!` & `set::slice::impl_index!`
// (`src/map/slice.rs:515` & `src/set/slice.rs:352`)
// ============================================================================

/// Range-index a `MapSlice<K, V>` by any `RangeSpec` (migrated from `map::slice::impl_index!`).
pub fn mapSliceIndex<K, V>(slice: MapSlice<K, V>, spec: RangeSpec): MapSlice<K, V>? {
    return slice.getRange(spec);
}

/// Range-index a `SetSlice<T>` by any `RangeSpec` (migrated from `set::slice::impl_index!`).
pub fn setSliceIndex<T>(slice: SetSlice<T>, spec: RangeSpec): SetSlice<T>? {
    return slice.getRange(spec);
}

// ============================================================================
// Macro #11: `map::tests::move_index_oob!` (`src/map/tests.rs:1023`)
// ============================================================================

/// Validate that `move_index(from_idx, to)` on an `IndexMap` of `len` elements
/// rejects out-of-bounds indices without mutating the map.
///
/// Ported from Rust `macro_rules! move_index_oob!` in `src/map/tests.rs`.
pub fn moveIndexOobCheck<K, V, S>(map: *IndexMap<K, V, S>, from_idx: usize, to: usize): bool {
    let n = map.len();
    let expected_ok = from_idx < n && to < n;
    let actual_ok = map.moveIndex(from_idx, to);
    return actual_ok == expected_ok;
}
