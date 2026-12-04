// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Raw entry API v1 (`RawEntryApiV1`, `RawEntryBuilder`, `RawEntryBuilderMut`,
// `RawEntryMut`, `RawOccupiedEntryMut`, `RawVacantEntryMut`) ported 1:1 from Rust
// `indexmap-2.14.2/src/map/raw_entry_v1.rs`.

import {
    Bucket,
    FullEntry,
    HashValue,
    KeyValuePair,
    RandomState,
} from "./util.cp";
import { Core, INDEX_TOMBSTONE } from "./inner_core.cp";
import { IndexMap } from "./map.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

// ============================================================================
// `RawEntryApiV1` Trait (mirroring `indexmap::map::raw_entry_v1::RawEntryApiV1`)
// ============================================================================

/// Opt-in raw entry API for `IndexMap`, mirroring `indexmap::map::raw_entry_v1::RawEntryApiV1`.
///
/// Allows looking up, inserting, and mutating map entries by precomputed hash
/// and custom key-equivalence predicates without constructing an owned key up front.
pub trait RawEntryApiV1<K, V, S> {
    /// Create a read-only raw entry builder (mirrors `RawEntryApiV1::raw_entry_v1`).
    fn rawEntryV1(): RawEntryBuilder<K, V, S>;

    /// Create a mutable raw entry builder (mirrors `RawEntryApiV1::raw_entry_mut_v1`).
    fn rawEntryMutV1(*_): RawEntryBuilderMut<K, V, S>;
}

// ============================================================================
// `RawEntryBuilder<K, V, S>` (read-only raw lookups)
// ============================================================================

/// Builder for read-only raw entry lookups in an `IndexMap`.
///
/// Mirrors `indexmap::map::raw_entry_v1::RawEntryBuilder<'a, K, V, S>`.
@[Clone, Debug]
pub struct RawEntryBuilder<K, V, S> {
    /// Hasher builder snapshot.
    pub hash_builder: S,
    /// Key hash function.
    pub hash_fn: fn(S, K): u64,
    /// Key equality comparator.
    pub eq_fn: fn(K, K): bool,

    /// Construct a `RawEntryBuilder` from an `IndexMap`.
    pub static fn fromMap(map: IndexMap<K, V, S>): RawEntryBuilder<K, V, S> {
        return RawEntryBuilder<K, V, S>{
            hash_builder: map.hash_builder,
            hash_fn: map.hash_fn,
            eq_fn: map.eq_fn,
        };
    }

    /// Access an entry by key (mirrors `RawEntryBuilder::from_key`).
    pub fn fromKey(map: IndexMap<K, V, S>, key: K): KeyValuePair<K, V>? {
        let h = _.hash_fn(_.hash_builder, key);
        return _.fromKeyHashedNocheck(map, h, key);
    }

    /// Access an entry by key with a precomputed 64-bit `hash`
    /// (mirrors `RawEntryBuilder::from_key_hashed_nocheck`).
    pub fn fromKeyHashedNocheck(map: IndexMap<K, V, S>, hash: u64, key: K): KeyValuePair<K, V>? {
        let hv = HashValue.fromU64(hash);
        if (idx := map.core.getIndexOf(hv, key, _.eq_fn)) {
            let b = map.core.entries.get(idx);
            return KeyValuePair<K, V>.new(b.key, b.value);
        }
        return null;
    }

    /// Access an entry by precomputed `hash` and custom predicate `is_match(key)`
    /// (mirrors `RawEntryBuilder::from_hash`).
    pub fn fromHash(map: IndexMap<K, V, S>, hash: u64, is_match: fn(K): bool): KeyValuePair<K, V>? {
        if (idx := _.indexFromHash(map, hash, is_match)) {
            let b = map.core.entries.get(idx);
            return KeyValuePair<K, V>.new(b.key, b.value);
        }
        return null;
    }

    /// Access the full `(index, key, value)` triple by precomputed `hash` and `is_match`.
    pub fn fullFromHash(map: IndexMap<K, V, S>, hash: u64, is_match: fn(K): bool): FullEntry<K, V>? {
        if (idx := _.indexFromHash(map, hash, is_match)) {
            let b = map.core.entries.get(idx);
            return FullEntry<K, V>.new(idx, b.key, b.value);
        }
        return null;
    }

    /// Access the dense index of an entry by precomputed `hash` and `is_match`
    /// (mirrors `RawEntryBuilder::index_from_hash`).
    pub fn indexFromHash(map: IndexMap<K, V, S>, hash: u64, is_match: fn(K): bool): usize? {
        let hv = HashValue.fromU64(hash);
        let probe = map.core.probeWithPred(hv, is_match);
        if (probe.found) {
            return probe.entry_index;
        }
        return null;
    }
}

// ============================================================================
// `RawOccupiedEntryMut<K, V, S>` & `RawVacantEntryMut<K, V, S>`
// ============================================================================

/// A mutable view into an occupied raw entry in an `IndexMap`.
///
/// Mirrors `indexmap::map::raw_entry_v1::RawOccupiedEntryMut<'a, K, V, S>`.
@[Clone, Debug]
pub struct RawOccupiedEntryMut<K, V, S> {
    /// Dense index of the occupied entry in `Core::entries`.
    pub entry_index: usize,
    /// Hash table slot pointing to `entry_index`.
    pub table_slot: usize,
    /// Hasher builder snapshot.
    pub hash_builder: S,
    /// Key hash function.
    pub hash_fn: fn(S, K): u64,

    /// Construct a `RawOccupiedEntryMut`.
    pub static fn new(
        entry_index: usize,
        table_slot: usize,
        hash_builder: S,
        hash_fn: fn(S, K): u64
    ): RawOccupiedEntryMut<K, V, S> {
        return RawOccupiedEntryMut<K, V, S>{
            entry_index: entry_index,
            table_slot: table_slot,
            hash_builder: hash_builder,
            hash_fn: hash_fn,
        };
    }

    /// Return the dense index of this entry (mirrors `RawOccupiedEntryMut::index`).
    pub fn index(): usize {
        return _.entry_index;
    }

    /// Return the entry's key (mirrors `RawOccupiedEntryMut::key`).
    pub fn key(map: IndexMap<K, V, S>): K {
        return map.core.entries.get(_.entry_index).key;
    }

    /// Return a mutable reference to the entry's key (mirrors `RawOccupiedEntryMut::key_mut`).
    pub fn keyMut(map: *IndexMap<K, V, S>): *K {
        let slice = map.core.asEntriesMut();
        return *slice[_.entry_index].key;
    }

    /// Return the entry's value (mirrors `RawOccupiedEntryMut::get`).
    pub fn get(map: IndexMap<K, V, S>): V {
        return map.core.entries.get(_.entry_index).value;
    }

    /// Return a mutable reference to the entry's value (mirrors `RawOccupiedEntryMut::get_mut`).
    pub fn getMut(map: *IndexMap<K, V, S>): *V {
        let slice = map.core.asEntriesMut();
        return *slice[_.entry_index].value;
    }

    /// Replace the value and return the old value (mirrors `RawOccupiedEntryMut::insert`).
    pub fn insert(map: *IndexMap<K, V, S>, value: V): V {
        let b = map.core.entries.get(_.entry_index);
        let old = b.value;
        map.core.entries.set(_.entry_index, Bucket<K, V>.new(b.hash, b.key, value));
        return old;
    }

    /// Replace the key and return the old key (mirrors `RawOccupiedEntryMut::insert_key`).
    pub fn insertKey(map: *IndexMap<K, V, S>, new_key: K): K {
        let b = map.core.entries.get(_.entry_index);
        let old = b.key;
        map.core.entries.set(_.entry_index, Bucket<K, V>.new(b.hash, new_key, b.value));
        return old;
    }

    /// Remove and return `(key, value)` using O(1) swap-remove
    /// (mirrors `RawOccupiedEntryMut::swap_remove_entry`).
    pub fn swapRemoveEntry(map: *IndexMap<K, V, S>): KeyValuePair<K, V> {
        if (_.table_slot < map.core.indices.len) {
            map.core.indices.set(_.table_slot, INDEX_TOMBSTONE);
            map.core.tombstones += 1;
        }
        let removed = map.core.swapRemoveFinish(_.entry_index);
        return KeyValuePair<K, V>.new(removed.key, removed.value);
    }

    /// Remove and return value using O(1) swap-remove (mirrors `RawOccupiedEntryMut::swap_remove`).
    pub fn swapRemove(map: *IndexMap<K, V, S>): V {
        return _.swapRemoveEntry(map).value;
    }

    /// Remove and return `(key, value)` preserving order
    /// (mirrors `RawOccupiedEntryMut::shift_remove_entry`).
    pub fn shiftRemoveEntry(map: *IndexMap<K, V, S>): KeyValuePair<K, V> {
        if (_.table_slot < map.core.indices.len) {
            map.core.indices.set(_.table_slot, INDEX_TOMBSTONE);
            map.core.tombstones += 1;
        }
        let removed = map.core.shiftRemoveFinish(_.entry_index);
        return KeyValuePair<K, V>.new(removed.key, removed.value);
    }

    /// Remove and return value preserving order (mirrors `RawOccupiedEntryMut::shift_remove`).
    pub fn shiftRemove(map: *IndexMap<K, V, S>): V {
        return _.shiftRemoveEntry(map).value;
    }

    /// Move this entry to dense index `to` (mirrors `RawOccupiedEntryMut::move_index`).
    pub fn moveIndex(*_, map: *IndexMap<K, V, S>, to: usize): bool {
        if (map.core.moveIndex(_.entry_index, to)) {
            _.entry_index = to;
            return true;
        }
        return false;
    }

    /// Swap this entry with the entry at `other` (mirrors `RawOccupiedEntryMut::swap_indices`).
    pub fn swapIndices(*_, map: *IndexMap<K, V, S>, other: usize): bool {
        if (map.core.swapIndices(_.entry_index, other)) {
            _.entry_index = other;
            return true;
        }
        return false;
    }
}

/// A mutable view into a vacant raw entry in an `IndexMap`.
///
/// Mirrors `indexmap::map::raw_entry_v1::RawVacantEntryMut<'a, K, V, S>`.
@[Clone, Debug]
pub struct RawVacantEntryMut<K, V, S> {
    /// Target dense index if inserted at the end.
    pub target_index: usize,
    /// Hasher builder snapshot.
    pub hash_builder: S,
    /// Key hash function.
    pub hash_fn: fn(S, K): u64,

    /// Construct a `RawVacantEntryMut`.
    pub static fn new(
        target_index: usize,
        hash_builder: S,
        hash_fn: fn(S, K): u64
    ): RawVacantEntryMut<K, V, S> {
        return RawVacantEntryMut<K, V, S>{
            target_index: target_index,
            hash_builder: hash_builder,
            hash_fn: hash_fn,
        };
    }

    /// Return the index where a new entry would be appended (mirrors `RawVacantEntryMut::index`).
    pub fn index(): usize {
        return _.target_index;
    }

    /// Insert `(key, value)` computing the hash via `hash_builder`
    /// (mirrors `RawVacantEntryMut::insert`).
    pub fn insert(map: *IndexMap<K, V, S>, key: K, value: V): usize {
        let h = HashValue.fromU64(_.hash_fn(_.hash_builder, key));
        return map.core.pushEntry(h, key, value);
    }

    /// Insert `(key, value)` using an explicit precomputed `hash`
    /// (mirrors `RawVacantEntryMut::insert_hashed_nocheck`).
    pub fn insertHashedNocheck(map: *IndexMap<K, V, S>, hash: u64, key: K, value: V): usize {
        let hv = HashValue.fromU64(hash);
        return map.core.pushEntry(hv, key, value);
    }

    /// Insert `(key, value)` at `target_idx`, shifting existing entries right
    /// (mirrors `RawVacantEntryMut::shift_insert`).
    pub fn shiftInsert(map: *IndexMap<K, V, S>, target_idx: usize, key: K, value: V): usize {
        let h = HashValue.fromU64(_.hash_fn(_.hash_builder, key));
        let clamped = if (target_idx > map.core.len()) { map.core.len() } else { target_idx };
        map.core.shiftInsertUnique(clamped, h, key, value);
        return clamped;
    }

    /// Insert `(key, value)` at `target_idx` using a precomputed `hash`
    /// (mirrors `RawVacantEntryMut::shift_insert_hashed_nocheck`).
    pub fn shiftInsertHashedNocheck(map: *IndexMap<K, V, S>, target_idx: usize, hash: u64, key: K, value: V): usize {
        let hv = HashValue.fromU64(hash);
        let clamped = if (target_idx > map.core.len()) { map.core.len() } else { target_idx };
        map.core.shiftInsertUnique(clamped, hv, key, value);
        return clamped;
    }
}

// ============================================================================
// `RawEntryMut<K, V, S>` & `RawEntryBuilderMut<K, V, S>`
// ============================================================================

/// Discriminant for `RawEntryMut<K, V, S>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RawEntryKind {
    /// Entry already exists in the map.
    Occupied,
    /// Entry is absent and may be inserted.
    Vacant,
}

/// Mutable view into either an occupied or vacant raw entry in an `IndexMap`.
///
/// Mirrors `indexmap::map::raw_entry_v1::RawEntryMut<'a, K, V, S>`.
@[Clone, Debug]
pub struct RawEntryMut<K, V, S> {
    /// Occupied or vacant discriminant.
    pub kind: RawEntryKind,
    /// Occupied payload when `kind == RawEntryKind.Occupied`.
    pub occupied: RawOccupiedEntryMut<K, V, S>?,
    /// Vacant payload when `kind == RawEntryKind.Vacant`.
    pub vacant: RawVacantEntryMut<K, V, S>?,

    /// Construct an occupied `RawEntryMut`.
    pub static fn fromOccupied(occ: RawOccupiedEntryMut<K, V, S>): RawEntryMut<K, V, S> {
        return RawEntryMut<K, V, S>{
            kind: RawEntryKind.Occupied,
            occupied: occ,
            vacant: null,
        };
    }

    /// Construct a vacant `RawEntryMut`.
    pub static fn fromVacant(vac: RawVacantEntryMut<K, V, S>): RawEntryMut<K, V, S> {
        return RawEntryMut<K, V, S>{
            kind: RawEntryKind.Vacant,
            occupied: null,
            vacant: vac,
        };
    }

    /// Return `true` if occupied.
    pub fn isOccupied(): bool {
        return _.kind == RawEntryKind.Occupied;
    }

    /// Return `true` if vacant.
    pub fn isVacant(): bool {
        return _.kind == RawEntryKind.Vacant;
    }

    /// Return the entry's dense index (or insertion index if vacant)
    /// (mirrors `RawEntryMut::index`).
    pub fn index(): usize {
        if (occ := _.occupied) {
            return occ.index();
        }
        if (vac := _.vacant) {
            return vac.index();
        }
        return 0;
    }

    /// Ensure an entry exists by inserting `(default_key, default_val)` if vacant,
    /// returning the dense index (mirrors `RawEntryMut::or_insert`).
    pub fn orInsert(map: *IndexMap<K, V, S>, default_key: K, default_val: V): usize {
        if (occ := _.occupied) {
            return occ.index();
        }
        if (vac := _.vacant) {
            return vac.insert(map, default_key, default_val);
        }
        return 0;
    }

    /// Ensure an entry exists by calling `default_fn()` if vacant
    /// (mirrors `RawEntryMut::or_insert_with`).
    pub fn orInsertWith(map: *IndexMap<K, V, S>, default_fn: fn(): KeyValuePair<K, V>): usize {
        if (occ := _.occupied) {
            return occ.index();
        }
        if (vac := _.vacant) {
            let kv = default_fn();
            return vac.insert(map, kv.key, kv.value);
        }
        return 0;
    }

    /// Mutate an occupied entry in place before inserting (mirrors `RawEntryMut::and_modify`).
    pub fn andModify(map: *IndexMap<K, V, S>, f: fn(*K, *V)): RawEntryMut<K, V, S> {
        if (occ := _.occupied) {
            let slice = map.core.asEntriesMut();
            f(*slice[occ.entry_index].key, *slice[occ.entry_index].value);
        }
        return _;
    }
}

/// Builder for mutable raw entry lookups in an `IndexMap`.
///
/// Mirrors `indexmap::map::raw_entry_v1::RawEntryBuilderMut<'a, K, V, S>`.
@[Clone, Debug]
pub struct RawEntryBuilderMut<K, V, S> {
    /// Hasher builder snapshot.
    pub hash_builder: S,
    /// Key hash function.
    pub hash_fn: fn(S, K): u64,
    /// Key equality comparator.
    pub eq_fn: fn(K, K): bool,

    /// Construct a `RawEntryBuilderMut` from an `IndexMap`.
    pub static fn fromMap(map: IndexMap<K, V, S>): RawEntryBuilderMut<K, V, S> {
        return RawEntryBuilderMut<K, V, S>{
            hash_builder: map.hash_builder,
            hash_fn: map.hash_fn,
            eq_fn: map.eq_fn,
        };
    }

    /// Look up a mutable raw entry by `key` (mirrors `RawEntryBuilderMut::from_key`).
    pub fn fromKey(map: IndexMap<K, V, S>, key: K): RawEntryMut<K, V, S> {
        let h = _.hash_fn(_.hash_builder, key);
        return _.fromKeyHashedNocheck(map, h, key);
    }

    /// Look up a mutable raw entry by `key` with precomputed `hash`
    /// (mirrors `RawEntryBuilderMut::from_key_hashed_nocheck`).
    pub fn fromKeyHashedNocheck(map: IndexMap<K, V, S>, hash: u64, key: K): RawEntryMut<K, V, S> {
        let hv = HashValue.fromU64(hash);
        let probe = map.core.probeByHash(hv, key, _.eq_fn);
        if (probe.found) {
            return RawEntryMut<K, V, S>.fromOccupied(
                RawOccupiedEntryMut<K, V, S>.new(probe.entry_index, probe.table_slot, _.hash_builder, _.hash_fn)
            );
        }
        return RawEntryMut<K, V, S>.fromVacant(
            RawVacantEntryMut<K, V, S>.new(map.core.len(), _.hash_builder, _.hash_fn)
        );
    }

    /// Look up a mutable raw entry by precomputed `hash` and custom predicate `is_match(key)`
    /// (mirrors `RawEntryBuilderMut::from_hash`).
    pub fn fromHash(map: IndexMap<K, V, S>, hash: u64, is_match: fn(K): bool): RawEntryMut<K, V, S> {
        let hv = HashValue.fromU64(hash);
        let probe = map.core.probeWithPred(hv, is_match);
        if (probe.found) {
            return RawEntryMut<K, V, S>.fromOccupied(
                RawOccupiedEntryMut<K, V, S>.new(probe.entry_index, probe.table_slot, _.hash_builder, _.hash_fn)
            );
        }
        return RawEntryMut<K, V, S>.fromVacant(
            RawVacantEntryMut<K, V, S>.new(map.core.len(), _.hash_builder, _.hash_fn)
        );
    }
}

/// Concrete `IndexMap<u64, i64, RandomState>` specialization for `RawEntryApiV1`.
pub type RawEntryMapU64 = IndexMap<u64, i64, RandomState>;
/// Concrete `IndexMap<string, i64, RandomState>` specialization for `RawEntryApiV1`.
pub type RawEntryMapStr = IndexMap<string, i64, RandomState>;

/// Concrete `RawEntryApiV1` implementation for `RawEntryMapU64`.
impl RawEntryApiV1<u64, i64, RandomState> for RawEntryMapU64 {
    fn rawEntryV1(): RawEntryBuilder<u64, i64, RandomState> {
        return RawEntryBuilder<u64, i64, RandomState>.fromMap(_);
    }

    fn rawEntryMutV1(*_): RawEntryBuilderMut<u64, i64, RandomState> {
        return RawEntryBuilderMut<u64, i64, RandomState>.fromMap(_);
    }
}

/// Concrete `RawEntryApiV1` implementation for `RawEntryMapStr`.
impl RawEntryApiV1<string, i64, RandomState> for RawEntryMapStr {
    fn rawEntryV1(): RawEntryBuilder<string, i64, RandomState> {
        return RawEntryBuilder<string, i64, RandomState>.fromMap(_);
    }

    fn rawEntryMutV1(*_): RawEntryBuilderMut<string, i64, RandomState> {
        return RawEntryBuilderMut<string, i64, RandomState>.fromMap(_);
    }
}

/// Generic `RawEntryApiV1::raw_entry_v1` helper for any `IndexMap<K, V, S>`.
pub fn mapRawEntryV1<K, V, S>(map: IndexMap<K, V, S>): RawEntryBuilder<K, V, S> {
    return RawEntryBuilder<K, V, S>.fromMap(map);
}

/// Generic `RawEntryApiV1::raw_entry_mut_v1` helper for any `IndexMap<K, V, S>`.
pub fn mapRawEntryMutV1<K, V, S>(map: IndexMap<K, V, S>): RawEntryBuilderMut<K, V, S> {
    return RawEntryBuilderMut<K, V, S>.fromMap(map);
}
