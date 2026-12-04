// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Opt-in mutable key access traits (`MutableKeys`, `MutableEntryKey`) and disjoint
// lookup helpers ported 1:1 from Rust `indexmap-2.14.2/src/map/mutable.rs` and `src/map/disjoint.rs`.

import { Vec } from "cap:collections";
import {
    Bucket,
    GetDisjointMutError,
    KeyValuePair,
    RandomState,
    validateDisjointIndices,
} from "./util.cp";
import { Core } from "./inner_core.cp";
import { IndexedEntry, OccupiedEntry } from "./inner_entry.cp";
import { MapIterMut2 } from "./map_iter.cp";
import { IndexMap } from "./map.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

/// Mutable key-value pair handle returned by `MutableKeys` methods.
@[Clone, Debug]
pub struct MutableKeyValueSlot<K, V> {
    /// Dense index of the entry.
    pub index: usize,
    /// Snapshot of key before mutation.
    pub key: K,
    /// Snapshot of value before mutation.
    pub value: V,

    /// Construct a `MutableKeyValueSlot`.
    pub static fn new(index: usize, key: K, value: V): MutableKeyValueSlot<K, V> {
        return MutableKeyValueSlot<K, V>{ index: index, key: key, value: value };
    }
}

/// Opt-in mutable access to `IndexMap` keys.
///
/// Mirrors `indexmap::map::MutableKeys` (`src/map/mutable.rs`).
///
/// These methods expose mutable access to keys, which requires care: it is a logic
/// error to mutate a key in a way that changes its hash or equality relative to other
/// keys in the map without rebuilding the hash table.
pub trait MutableKeys<K, V> {
    /// Return `(index, key, value)` for `key` with mutable key replacement capability
    /// (mirrors `MutableKeys::get_full_mut2`).
    fn getFullMut2(*_, key: K): MutableKeyValueSlot<K, V>?;

    /// Return the entry at `idx` for mutable key/value access
    /// (mirrors `MutableKeys::get_index_mut2`).
    fn getIndexMut2(*_, idx: usize): MutableKeyValueSlot<K, V>?;

    /// Return a mutable iterator over `(*K, *V)` pairs in order
    /// (mirrors `MutableKeys::iter_mut2`).
    fn iterMut2(*_): MapIterMut2<K, V>;

    /// Retain only entries for which `keep(*key, *value)` returns `true`, preserving order
    /// (mirrors `MutableKeys::retain2`).
    fn retain2(*_, keep: fn(*K, *V): bool);
}

/// Opt-in mutable access to an entry's key.
///
/// Mirrors `indexmap::map::MutableEntryKey` (`src/map/mutable.rs`).
pub trait MutableEntryKey<K, V> {
    /// Replace the key in place while preserving the entry's position and cached hash
    /// (mirrors `MutableEntryKey::key_mut`).
    fn keyMutReplace(*_, core: *Core<K, V>, new_key: K): K;
}

/// Concrete `IndexMap<u64, i64, RandomState>` specialization for `MutableKeys`.
pub type MutableMapU64 = IndexMap<u64, i64, RandomState>;
/// Concrete `IndexMap<string, i64, RandomState>` specialization for `MutableKeys`.
pub type MutableMapStr = IndexMap<string, i64, RandomState>;
/// Concrete `OccupiedEntry<u64, i64>` specialization for `MutableEntryKey`.
pub type MutableOccupiedU64 = OccupiedEntry<u64, i64>;
/// Concrete `IndexedEntry<u64, i64>` specialization for `MutableEntryKey`.
pub type MutableIndexedU64 = IndexedEntry<u64, i64>;

/// Concrete `MutableKeys` implementation for `MutableMapU64`.
impl MutableKeys<u64, i64> for MutableMapU64 {
    fn getFullMut2(*_, key: u64): MutableKeyValueSlot<u64, i64>? {
        if (idx := _.getIndexOf(key)) {
            let b = _.core.entries.get(idx);
            return MutableKeyValueSlot<u64, i64>.new(idx, b.key, b.value);
        }
        return null;
    }

    fn getIndexMut2(*_, idx: usize): MutableKeyValueSlot<u64, i64>? {
        if (idx >= _.core.len()) {
            return null;
        }
        let b = _.core.entries.get(idx);
        return MutableKeyValueSlot<u64, i64>.new(idx, b.key, b.value);
    }

    fn iterMut2(*_): MapIterMut2<u64, i64> {
        return MapIterMut2<u64, i64>.new(_.core.asEntriesMut());
    }

    fn retain2(*_, keep: fn(*u64, *i64): bool) {
        let n = _.core.len();
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        let slice = _.core.asEntriesMut();
        while (read_idx < n) {
            let kept = keep(*slice[read_idx].key, *slice[read_idx].value);
            if (kept) {
                if (write_idx != read_idx) {
                    slice[write_idx] = slice[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        if (write_idx < n) {
            _.core.entries.truncate(write_idx);
            _.core.rebuildHashTable();
        }
    }
}

/// Concrete `MutableKeys` implementation for `MutableMapStr`.
impl MutableKeys<string, i64> for MutableMapStr {
    fn getFullMut2(*_, key: string): MutableKeyValueSlot<string, i64>? {
        if (idx := _.getIndexOf(key)) {
            let b = _.core.entries.get(idx);
            return MutableKeyValueSlot<string, i64>.new(idx, b.key, b.value);
        }
        return null;
    }

    fn getIndexMut2(*_, idx: usize): MutableKeyValueSlot<string, i64>? {
        if (idx >= _.core.len()) {
            return null;
        }
        let b = _.core.entries.get(idx);
        return MutableKeyValueSlot<string, i64>.new(idx, b.key, b.value);
    }

    fn iterMut2(*_): MapIterMut2<string, i64> {
        return MapIterMut2<string, i64>.new(_.core.asEntriesMut());
    }

    fn retain2(*_, keep: fn(*string, *i64): bool) {
        let n = _.core.len();
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        let slice = _.core.asEntriesMut();
        while (read_idx < n) {
            let kept = keep(*slice[read_idx].key, *slice[read_idx].value);
            if (kept) {
                if (write_idx != read_idx) {
                    slice[write_idx] = slice[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        if (write_idx < n) {
            _.core.entries.truncate(write_idx);
            _.core.rebuildHashTable();
        }
    }
}

/// Concrete `MutableEntryKey` implementation for `MutableOccupiedU64`.
impl MutableEntryKey<u64, i64> for MutableOccupiedU64 {
    fn keyMutReplace(*_, core: *Core<u64, i64>, new_key: u64): u64 {
        return _.replaceKeyInPlace(core, new_key);
    }
}

/// Concrete `MutableEntryKey` implementation for `MutableIndexedU64`.
impl MutableEntryKey<u64, i64> for MutableIndexedU64 {
    fn keyMutReplace(*_, core: *Core<u64, i64>, new_key: u64): u64 {
        return _.replaceKeyInPlace(core, new_key);
    }
}

/// Generic `MutableKeys::get_full_mut2` for any `IndexMap<K, V, S>` via single-key slice.
pub fn mapGetFullMut2<K, V, S>(map: *IndexMap<K, V, S>, key_slice: []const K): MutableKeyValueSlot<K, V>? {
    if (key_slice.len == 0) {
        return null;
    }
    if (idx := map.getIndexOf(key_slice[0])) {
        let b = map.core.entries.get(idx);
        return MutableKeyValueSlot<K, V>.new(idx, b.key, b.value);
    }
    return null;
}

/// Generic `MutableKeys::get_index_mut2` for any `IndexMap<K, V, S>`.
pub fn mapGetIndexMut2<K, V, S>(map: *IndexMap<K, V, S>, idx: usize): MutableKeyValueSlot<K, V>? {
    if (idx >= map.core.len()) {
        return null;
    }
    let b = map.core.entries.get(idx);
    return MutableKeyValueSlot<K, V>.new(idx, b.key, b.value);
}

/// Generic `MutableKeys::iter_mut2` for any `IndexMap<K, V, S>`.
pub fn mapIterMut2<K, V, S>(map: *IndexMap<K, V, S>): MapIterMut2<K, V> {
    return MapIterMut2<K, V>.new(map.core.asEntriesMut());
}

/// Generic `MutableKeys::retain2` for any `IndexMap<K, V, S>`.
pub fn mapRetain2<K, V, S>(map: *IndexMap<K, V, S>, keep: fn(*K, *V): bool) {
    let n = map.core.len();
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    let slice = map.core.asEntriesMut();
    while (read_idx < n) {
        let kept = keep(*slice[read_idx].key, *slice[read_idx].value);
        if (kept) {
            if (write_idx != read_idx) {
                slice[write_idx] = slice[read_idx];
            }
            write_idx += 1;
        }
        read_idx += 1;
    }
    if (write_idx < n) {
        map.core.entries.truncate(write_idx);
        map.core.rebuildHashTable();
    }
}

// ============================================================================
// Standalone Mutable-Key & Disjoint Helpers (mirroring `map/mutable.rs` & `map/disjoint.rs`)
// ============================================================================

/// Mutate the key at dense `idx` in `map` via `f(*key)` without changing its hash/equality.
pub fn mapMutateKeyAt<K, V, S>(map: *IndexMap<K, V, S>, idx: usize, f: fn(*K)): bool {
    if (idx >= map.core.len()) {
        return false;
    }
    let slice = map.core.asEntriesMut();
    f(*slice[idx].key);
    return true;
}

/// Mutate both key and value at dense `idx` in `map` via `f(*key, *value)`.
pub fn mapMutateKeyValueAt<K, V, S>(map: *IndexMap<K, V, S>, idx: usize, f: fn(*K, *V)): bool {
    if (idx >= map.core.len()) {
        return false;
    }
    let slice = map.core.asEntriesMut();
    f(*slice[idx].key, *slice[idx].value);
    return true;
}

/// Apply `f(*value)` to every entry at pairwise-disjoint `indices` in `map`.
///
/// Returns `GetDisjointMutError` if any index is out of bounds or duplicated
/// (mirrors `IndexMap::get_disjoint_indices_mut` mutation workflow).
pub fn mapApplyDisjointIndicesMut<K, V, S>(
    map: *IndexMap<K, V, S>,
    indices: []const usize,
    f: fn(usize, *V)
): GetDisjointMutError? {
    if (err := validateDisjointIndices(indices, map.core.len())) {
        return err;
    }
    let slice = map.core.asEntriesMut();
    let i: usize = 0;
    while (i < indices.len) {
        let idx = indices[i];
        f(idx, *slice[idx].value);
        i += 1;
    }
    return null;
}

/// Apply `f(key, *value)` to entries matching pairwise-distinct `keys` in `map`.
///
/// Returns `GetDisjointMutError.OverlappingIndices` if two keys map to the same entry.
pub fn mapApplyDisjointKeysMut<K, V, S>(
    map: *IndexMap<K, V, S>,
    keys: []const K,
    f: fn(K, *V)
): GetDisjointMutError? {
    let resolved = Vec<usize>.withCapacity(keys.len);
    let i: usize = 0;
    while (i < keys.len) {
        if (idx := map.getIndexOf(keys[i])) {
            let j: usize = 0;
            while (j < resolved.len) {
                if (resolved.get(j) == idx) {
                    return GetDisjointMutError.OverlappingIndices;
                }
                j += 1;
            }
            resolved.push(idx);
        }
        i += 1;
    }
    let slice = map.core.asEntriesMut();
    let ri: usize = 0;
    while (ri < resolved.len) {
        let idx = resolved.get(ri);
        let k = slice[idx].key;
        f(k, *slice[idx].value);
        ri += 1;
    }
    return null;
}
