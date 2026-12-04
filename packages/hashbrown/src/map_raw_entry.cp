// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// HashMap Raw Entry API: `RawEntryBuilder<K, V>`, `RawEntryBuilderMut<K, V>`,
// `RawEntryMut<K, V>`, `RawOccupiedEntryMut<K, V>`, `RawVacantEntryMut<K, V>`
// migrated 1:1 from hashbrown 0.14.5 (`src/map.rs`).

import { h2 } from "./raw_bitmask.cp";
import { InsertSlot } from "./raw_layout.cp";
import { RawSlot } from "./raw_table.cp";
import { MapEntryPair } from "./map_iter.cp";
import { SwissHashMap } from "./map_core.cp";
import { EntryKind } from "./map_entry.cp";

/// Compile-time feature flag: enables `HashMap` Raw Entry API.
pub const FEATURE_RAW_ENTRY: bool = true;

// ============================================================================
// RawEntryBuilder<K, V> (Immutable Raw Lookup, src/map.rs)
// ============================================================================

/// A builder for computing where in a `SwissHashMap<K, V>` a key-value pair would be
/// stored without requiring ownership of the key or mutating the map.
///
/// Mirrors `hashbrown::hash_map::RawEntryBuilder`.
@cfg(FEATURE_RAW_ENTRY)
pub struct RawEntryBuilder<K, V> {
    /// Non-owning tag for immutable raw entry queries.
    pub tag: u8,

    /// Creates a new `RawEntryBuilder<K, V>` (`HashMap::raw_entry`).
    pub static fn new(): RawEntryBuilder<K, V> {
        return RawEntryBuilder<K, V> { tag: 0 };
    }

    /// Searches for an entry in `map` by `key`, computing the hash via `map.hashKey`.
    ///
    /// Mirrors `RawEntryBuilder::from_key`.
    pub fn fromKey(map: SwissHashMap<K, V>, key: K): MapEntryPair<K, V>? {
        let h = map.hashKey(key);
        return _.fromKeyHashedNocheck(map, h, key);
    }

    /// Searches for an entry in `map` by `key` using caller-supplied `hash_val`.
    ///
    /// Mirrors `RawEntryBuilder::from_key_hashed_nocheck`.
    pub fn fromKeyHashedNocheck(map: SwissHashMap<K, V>, hash_val: u64, key: K): MapEntryPair<K, V>? {
        if (idx := map.findBucketWithHash(hash_val, key)) {
            return map.getPairAt(idx);
        }
        return null;
    }

    /// Searches for an entry in `map` by `hash_val` and custom equality predicate `is_match`.
    ///
    /// Mirrors `RawEntryBuilder::from_hash`.
    pub fn fromHash(map: SwissHashMap<K, V>, hash_val: u64, is_match: fn (k: K) bool): MapEntryPair<K, V>? {
        if (map.table.isEmptySingleton()) {
            return null;
        }
        let ctrl_tag = h2(hash_val);
        let seq = map.table.probeSeq(hash_val);
        let limit = map.table.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = map.table.loadGroup(seq.pos);
            let mask_iter = group.matchByte(ctrl_tag).intoIter();
            while (mask_iter.hasNext()) {
                if (b := mask_iter.next()) {
                    let idx = (seq.pos + b) & map.table.bucket_mask;
                    if (map.table.ctrlByte(idx) == ctrl_tag && map.slots[idx].occupied) {
                        if (pair := map.slots[idx].value) {
                            if (is_match(pair.key)) {
                                return pair;
                            }
                        }
                    }
                }
            }
            if (group.matchEmpty().anyBitSet()) {
                return null;
            }
            seq.moveNext(map.table.bucket_mask);
            steps = steps + 1;
        }
        return null;
    }
}

// ============================================================================
// RawOccupiedEntryMut<K, V> (src/map.rs)
// ============================================================================

/// A view into an occupied raw entry in a `SwissHashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::RawOccupiedEntryMut`.
@cfg(FEATURE_RAW_ENTRY)
pub struct RawOccupiedEntryMut<K, V> {
    /// Bucket index in the owning `SwissHashMap<K, V>`.
    pub bucket_index: usize,
    /// Current key-value pair snapshot.
    pub pair: MapEntryPair<K, V>,

    /// Constructs a `RawOccupiedEntryMut<K, V>`.
    pub static fn new(bucket_index: usize, pair: MapEntryPair<K, V>): RawOccupiedEntryMut<K, V> {
        return RawOccupiedEntryMut<K, V> {
            bucket_index: bucket_index,
            pair: pair,
        };
    }

    /// Gets the key in the entry (`RawOccupiedEntryMut::key`).
    pub fn key(): K {
        return _.pair.key;
    }

    /// Gets the value in the entry (`RawOccupiedEntryMut::get`).
    pub fn get(): V {
        return _.pair.value;
    }

    /// Gets the key-value pair in the entry (`RawOccupiedEntryMut::get_key_value`).
    pub fn getKeyValue(): MapEntryPair<K, V> {
        return _.pair;
    }

    /// Sets the value of the entry in `map` and returns the old value.
    ///
    /// Mirrors `RawOccupiedEntryMut::insert`.
    pub fn insert(*_, map: *SwissHashMap<K, V>, value: V): V {
        let old = _.pair.value;
        _.pair = MapEntryPair<K, V>.new(_.pair.key, value, _.pair.cached_hash);
        let _prev = map.setPairAt(_.bucket_index, _.pair);
        return old;
    }

    /// Sets the key of the entry in `map` and returns the old key.
    ///
    /// Mirrors `RawOccupiedEntryMut::insert_key`.
    pub fn insertKey(*_, map: *SwissHashMap<K, V>, new_key: K): K {
        let old_key = _.pair.key;
        _.pair = MapEntryPair<K, V>.new(new_key, _.pair.value, _.pair.cached_hash);
        let _prev = map.setPairAt(_.bucket_index, _.pair);
        return old_key;
    }

    /// Removes the entry from `map` and returns its value.
    ///
    /// Mirrors `RawOccupiedEntryMut::remove`.
    pub fn remove(*_, map: *SwissHashMap<K, V>): V {
        if (removed := map.removeAt(_.bucket_index)) {
            return removed.value;
        }
        return _.pair.value;
    }

    /// Removes the entry from `map` and returns its `MapEntryPair<K, V>`.
    ///
    /// Mirrors `RawOccupiedEntryMut::remove_entry`.
    pub fn removeEntry(*_, map: *SwissHashMap<K, V>): MapEntryPair<K, V> {
        if (removed := map.removeAt(_.bucket_index)) {
            return removed;
        }
        return _.pair;
    }

    /// Replaces the stored key with the result of `f(key)`, or removes the entry if `f` returns `null`.
    ///
    /// Mirrors `RawOccupiedEntryMut::replace_key_with`.
    pub fn replaceKeyWith(*_, map: *SwissHashMap<K, V>, f: fn (k: K) K?): bool {
        if (new_k := f(_.pair.key)) {
            _.pair = MapEntryPair<K, V>.new(new_k, _.pair.value, _.pair.cached_hash);
            let _prev = map.setPairAt(_.bucket_index, _.pair);
            return true;
        }
        let _removed = map.removeAt(_.bucket_index);
        return false;
    }

    /// Replaces the stored value with the result of `f(key, val)`, or removes the entry if `f` returns `null`.
    ///
    /// Mirrors `RawOccupiedEntryMut::replace_entry_with`.
    pub fn replaceEntryWith(*_, map: *SwissHashMap<K, V>, f: fn (k: K, v: V) V?): bool {
        if (new_v := f(_.pair.key, _.pair.value)) {
            _.pair = MapEntryPair<K, V>.new(_.pair.key, new_v, _.pair.cached_hash);
            let _prev = map.setPairAt(_.bucket_index, _.pair);
            return true;
        }
        let _removed = map.removeAt(_.bucket_index);
        return false;
    }
}

// ============================================================================
// RawVacantEntryMut<K, V> (src/map.rs)
// ============================================================================

/// A view into a vacant raw entry in a `SwissHashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::RawVacantEntryMut`.
@cfg(FEATURE_RAW_ENTRY)
pub struct RawVacantEntryMut<K, V> {
    /// Cached hash from the query (0 if unspecified).
    pub hash_val: u64,

    /// Constructs a `RawVacantEntryMut<K, V>`.
    pub static fn new(hash_val: u64): RawVacantEntryMut<K, V> {
        return RawVacantEntryMut<K, V> { hash_val: hash_val };
    }

    /// Inserts `key` and `value` into `map`, computing the hash via `map.hashKey`.
    ///
    /// Mirrors `RawVacantEntryMut::insert`.
    pub fn insert(*_, map: *SwissHashMap<K, V>, key: K, value: V): MapEntryPair<K, V> {
        let h = map.hashKey(key);
        return _.insertHashedNocheck(map, h, key, value);
    }

    /// Inserts `key` and `value` into `map` using the caller-supplied `hash_val`.
    ///
    /// Mirrors `RawVacantEntryMut::insert_hashed_nocheck`.
    pub fn insertHashedNocheck(map: *SwissHashMap<K, V>, hash_val: u64, key: K, value: V): MapEntryPair<K, V> {
        let _prev_h = _.hash_val;
        map.reserve(1);
        let slot = map.table.findInsertSlot(hash_val);
        map.table.prepareInsertSlot(slot.index, hash_val);
        let pair = MapEntryPair<K, V>.new(key, value, hash_val);
        map.slots[slot.index] = RawSlot<MapEntryPair<K, V> >.full(pair);
        return pair;
    }

    /// Inserts `key` and `value` into `map` with a custom `hasher` function.
    ///
    /// Mirrors `RawVacantEntryMut::insert_with_hasher`.
    pub fn insertWithHasher(
        *_,
        map: *SwissHashMap<K, V>,
        hash_val: u64,
        key: K,
        value: V,
        hasher: fn (k: K) u64,
    ): MapEntryPair<K, V> {
        let _h = hasher(key);
        return _.insertHashedNocheck(map, hash_val, key, value);
    }
}

// ============================================================================
// RawEntryMut<K, V> & RawEntryBuilderMut<K, V> (src/map.rs)
// ============================================================================

/// A view into a single raw entry in a `SwissHashMap<K, V>`, which may either be
/// vacant or occupied.
///
/// Mirrors `hashbrown::hash_map::RawEntryMut`.
@cfg(FEATURE_RAW_ENTRY)
pub struct RawEntryMut<K, V> {
    /// Whether this raw entry is `Occupied` or `Vacant`.
    pub kind: EntryKind,
    /// Populated when `kind == EntryKind.Occupied`.
    pub occupied: RawOccupiedEntryMut<K, V>?,
    /// Populated when `kind == EntryKind.Vacant`.
    pub vacant: RawVacantEntryMut<K, V>?,

    /// Constructs an occupied `RawEntryMut<K, V>`.
    pub static fn occupiedEntry(occ: RawOccupiedEntryMut<K, V>): RawEntryMut<K, V> {
        return RawEntryMut<K, V> {
            kind: EntryKind.Occupied,
            occupied: occ,
            vacant: null,
        };
    }

    /// Constructs a vacant `RawEntryMut<K, V>`.
    pub static fn vacantEntry(vac: RawVacantEntryMut<K, V>): RawEntryMut<K, V> {
        return RawEntryMut<K, V> {
            kind: EntryKind.Vacant,
            occupied: null,
            vacant: vac,
        };
    }

    /// Returns `true` if occupied.
    pub fn isOccupied(): bool {
        return _.kind == EntryKind.Occupied;
    }

    /// Returns `true` if vacant.
    pub fn isVacant(): bool {
        return _.kind == EntryKind.Vacant;
    }

    /// Ensures a value is in the entry by inserting `default_key` and `default_val`
    /// if vacant, returning the entry's `MapEntryPair<K, V>`.
    ///
    /// Mirrors `RawEntryMut::or_insert`.
    pub fn orInsert(*_, map: *SwissHashMap<K, V>, default_key: K, default_val: V): MapEntryPair<K, V> {
        if (occ := _.occupied) {
            return occ.pair;
        }
        if (vac := _.vacant) {
            let v = vac;
            return v.insert(map, default_key, default_val);
        }
        return MapEntryPair<K, V>.new(default_key, default_val, 0);
    }

    /// Ensures a value is in the entry by inserting the result of `default_fn` if vacant.
    ///
    /// Mirrors `RawEntryMut::or_insert_with`.
    pub fn orInsertWith(*_, map: *SwissHashMap<K, V>, default_fn: fn () MapEntryPair<K, V>): MapEntryPair<K, V> {
        if (occ := _.occupied) {
            return occ.pair;
        }
        let generated = default_fn();
        if (vac := _.vacant) {
            let v = vac;
            return v.insert(map, generated.key, generated.value);
        }
        return generated;
    }

    /// Provides in-place modification of an occupied raw entry.
    ///
    /// Mirrors `RawEntryMut::and_modify`.
    pub fn andModify(*_, map: *SwissHashMap<K, V>, f: fn (k: K, v: V) V): RawEntryMut<K, V> {
        if (occ := _.occupied) {
            let o = occ;
            let new_v = f(o.pair.key, o.pair.value);
            let _old = o.insert(map, new_v);
            _.occupied = o;
        }
        return _;
    }
}

/// A mutable builder for computing where in a `SwissHashMap<K, V>` a key-value pair
/// would be stored, returning `RawEntryMut<K, V>`.
///
/// Mirrors `hashbrown::hash_map::RawEntryBuilderMut`.
@cfg(FEATURE_RAW_ENTRY)
pub struct RawEntryBuilderMut<K, V> {
    /// Non-owning tag for mutable raw entry queries.
    pub tag: u8,

    /// Creates a new `RawEntryBuilderMut<K, V>` (`HashMap::raw_entry_mut`).
    pub static fn new(): RawEntryBuilderMut<K, V> {
        return RawEntryBuilderMut<K, V> { tag: 0 };
    }

    /// Searches `map` for `key` using `map.hashKey`.
    ///
    /// Mirrors `RawEntryBuilderMut::from_key`.
    pub fn fromKey(map: *SwissHashMap<K, V>, key: K): RawEntryMut<K, V> {
        let h = map.hashKey(key);
        return _.fromKeyHashedNocheck(map, h, key);
    }

    /// Searches `map` for `key` using caller-supplied `hash_val`.
    ///
    /// Mirrors `RawEntryBuilderMut::from_key_hashed_nocheck`.
    pub fn fromKeyHashedNocheck(map: *SwissHashMap<K, V>, hash_val: u64, key: K): RawEntryMut<K, V> {
        if (idx := map.findBucketWithHash(hash_val, key)) {
            if (pair := map.getPairAt(idx)) {
                return RawEntryMut<K, V>.occupiedEntry(
                    RawOccupiedEntryMut<K, V>.new(idx, pair)
                );
            }
        }
        return RawEntryMut<K, V>.vacantEntry(RawVacantEntryMut<K, V>.new(hash_val));
    }

    /// Searches `map` by `hash_val` and custom equality predicate `is_match`.
    ///
    /// Mirrors `RawEntryBuilderMut::from_hash`.
    pub fn fromHash(map: *SwissHashMap<K, V>, hash_val: u64, is_match: fn (k: K) bool): RawEntryMut<K, V> {
        if (!map.table.isEmptySingleton()) {
            let ctrl_tag = h2(hash_val);
            let seq = map.table.probeSeq(hash_val);
            let limit = map.table.buckets();
            let steps: usize = 0;
            while (steps <= limit) {
                let group = map.table.loadGroup(seq.pos);
                let mask_iter = group.matchByte(ctrl_tag).intoIter();
                while (mask_iter.hasNext()) {
                    if (b := mask_iter.next()) {
                        let idx = (seq.pos + b) & map.table.bucket_mask;
                        if (map.table.ctrlByte(idx) == ctrl_tag && map.slots[idx].occupied) {
                            if (pair := map.slots[idx].value) {
                                if (is_match(pair.key)) {
                                    return RawEntryMut<K, V>.occupiedEntry(
                                        RawOccupiedEntryMut<K, V>.new(idx, pair)
                                    );
                                }
                            }
                        }
                    }
                }
                if (group.matchEmpty().anyBitSet()) {
                    break;
                }
                seq.moveNext(map.table.bucket_mask);
                steps = steps + 1;
            }
        }
        return RawEntryMut<K, V>.vacantEntry(RawVacantEntryMut<K, V>.new(hash_val));
    }
}
