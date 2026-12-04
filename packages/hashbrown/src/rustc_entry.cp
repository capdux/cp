// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Rustc internal entry API (`RustcEntry`, `RustcOccupiedEntry`, `RustcVacantEntry`)
// migrated 1:1 from hashbrown 0.14.5 (`src/rustc_entry.rs`).

import { MapEntryPair } from "./map_iter.cp";
import { SwissHashMap } from "./map_core.cp";
import { EntryKind } from "./map_entry.cp";

/// Compile-time feature flag: enables `rustc-internal-api` entry types.
pub const FEATURE_RUSTC_INTERNAL_API: bool = true;

// ============================================================================
// RustcOccupiedEntry<K, V> (src/rustc_entry.rs:87)
// ============================================================================

/// A view into an occupied entry in a `SwissHashMap<K, V>` for `rustc-internal-api`.
///
/// Mirrors `hashbrown::rustc_entry::RustcOccupiedEntry`.
@cfg(FEATURE_RUSTC_INTERNAL_API)
pub struct RustcOccupiedEntry<K, V> {
    /// Cached 64-bit hash of the key.
    pub hash_val: u64,
    /// Bucket index in the owning `SwissHashMap<K, V>`.
    pub bucket_index: usize,
    /// Key stored in the occupied bucket.
    pub entry_key: K,
    /// Value stored in the occupied bucket.
    pub entry_val: V,

    /// Creates a new `RustcOccupiedEntry<K, V>`.
    pub static fn new(hash_val: u64, bucket_index: usize, k: K, val: V): RustcOccupiedEntry<K, V> {
        return RustcOccupiedEntry<K, V> {
            hash_val: hash_val,
            bucket_index: bucket_index,
            entry_key: k,
            entry_val: val,
        };
    }

    /// Gets the key in the entry (`RustcOccupiedEntry::key`).
    pub fn key(): K {
        return _.entry_key;
    }

    /// Gets the value in the entry (`RustcOccupiedEntry::get`).
    pub fn get(): V {
        return _.entry_val;
    }

    /// Sets the value of the entry in `map` and returns the old value.
    ///
    /// Mirrors `RustcOccupiedEntry::insert`.
    pub fn insert(*_, map: *SwissHashMap<K, V>, value: V): V {
        let old = _.entry_val;
        _.entry_val = value;
        let _prev = map.setPairAt(_.bucket_index, MapEntryPair<K, V>.new(_.entry_key, value, _.hash_val));
        return old;
    }

    /// Applies `f` to modify the value in place in `map`.
    pub fn modify(*_, map: *SwissHashMap<K, V>, f: fn (v: V) V): V {
        let updated = f(_.entry_val);
        _.entry_val = updated;
        let _prev = map.setPairAt(_.bucket_index, MapEntryPair<K, V>.new(_.entry_key, updated, _.hash_val));
        return updated;
    }

    /// Takes the value out of the entry in `map` and returns it.
    ///
    /// Mirrors `RustcOccupiedEntry::remove`.
    pub fn remove(*_, map: *SwissHashMap<K, V>): V {
        if (pair := map.removeAt(_.bucket_index)) {
            return pair.value;
        }
        return _.entry_val;
    }

    /// Takes ownership of the key and value from `map`.
    ///
    /// Mirrors `RustcOccupiedEntry::remove_entry`.
    pub fn removeEntry(*_, map: *SwissHashMap<K, V>): MapEntryPair<K, V> {
        if (pair := map.removeAt(_.bucket_index)) {
            return pair;
        }
        return MapEntryPair<K, V>.new(_.entry_key, _.entry_val, _.hash_val);
    }

    /// Replaces the key in the entry with `new_key` and returns the old key.
    ///
    /// Mirrors `RustcOccupiedEntry::replace_key`.
    pub fn replaceKey(*_, map: *SwissHashMap<K, V>, new_key: K): K {
        let old_key = _.entry_key;
        _.entry_key = new_key;
        let _prev = map.setPairAt(_.bucket_index, MapEntryPair<K, V>.new(new_key, _.entry_val, _.hash_val));
        return old_key;
    }

    /// Replaces the entry in `map` with `value`, returning the old `MapEntryPair<K, V>`.
    ///
    /// Mirrors `RustcOccupiedEntry::replace_entry`.
    pub fn replaceEntry(*_, map: *SwissHashMap<K, V>, value: V): MapEntryPair<K, V> {
        let old_pair = MapEntryPair<K, V>.new(_.entry_key, _.entry_val, _.hash_val);
        _.entry_val = value;
        let _prev = map.setPairAt(_.bucket_index, MapEntryPair<K, V>.new(_.entry_key, value, _.hash_val));
        return old_pair;
    }
}

// ============================================================================
// RustcVacantEntry<K, V> (src/rustc_entry.rs:124)
// ============================================================================

/// A view into a vacant entry in a `SwissHashMap<K, V>` for `rustc-internal-api`.
///
/// Mirrors `hashbrown::rustc_entry::RustcVacantEntry`.
@cfg(FEATURE_RUSTC_INTERNAL_API)
pub struct RustcVacantEntry<K, V> {
    /// Cached 64-bit hash of the key.
    pub hash_val: u64,
    /// Key to be inserted.
    pub entry_key: K,
    /// Optional value hint preserving generic parameter `V`.
    pub value_hint: V?,

    /// Creates a new `RustcVacantEntry<K, V>`.
    pub static fn new(hash_val: u64, k: K): RustcVacantEntry<K, V> {
        return RustcVacantEntry<K, V> {
            hash_val: hash_val,
            entry_key: k,
            value_hint: null,
        };
    }

    /// Gets the key that would be inserted (`RustcVacantEntry::key`).
    pub fn key(): K {
        return _.entry_key;
    }

    /// Takes ownership of the key (`RustcVacantEntry::into_key`).
    pub fn intoKey(): K {
        return _.entry_key;
    }

    /// Inserts `value` into `map` at this vacant entry and returns the inserted value.
    ///
    /// Mirrors `RustcVacantEntry::insert`.
    pub fn insert(*_, map: *SwissHashMap<K, V>, value: V): V {
        let _old = map.insert(_.entry_key, value);
        return value;
    }

    /// Inserts `value` into `map` and returns a `RustcOccupiedEntry<K, V>`.
    ///
    /// Mirrors `RustcVacantEntry::insert_entry`.
    pub fn insertEntry(*_, map: *SwissHashMap<K, V>, value: V): RustcOccupiedEntry<K, V> {
        let _old = map.insert(_.entry_key, value);
        let idx: usize = map.findBucketWithHash(_.hash_val, _.entry_key) ?? 0;
        return RustcOccupiedEntry<K, V>.new(_.hash_val, idx, _.entry_key, value);
    }
}

// ============================================================================
// RustcEntry<K, V> (src/rustc_entry.rs:63)
// ============================================================================

/// A view into a single entry in a `SwissHashMap<K, V>` for `rustc-internal-api`.
///
/// Mirrors `hashbrown::rustc_entry::RustcEntry`.
@cfg(FEATURE_RUSTC_INTERNAL_API)
pub struct RustcEntry<K, V> {
    /// Whether this entry is `Occupied` or `Vacant`.
    pub kind: EntryKind,
    /// Populated when `kind == EntryKind.Occupied`.
    pub occupied: RustcOccupiedEntry<K, V>?,
    /// Populated when `kind == EntryKind.Vacant`.
    pub vacant: RustcVacantEntry<K, V>?,

    /// Probes `map` for `key` and returns a `RustcEntry<K, V>`.
    ///
    /// Mirrors `HashMap::rustc_entry`.
    pub static fn probe(map: *SwissHashMap<K, V>, k: K): RustcEntry<K, V> {
        let h = map.hashKey(k);
        if (idx := map.findBucketWithHash(h, k)) {
            if (pair := map.getPairAt(idx)) {
                return RustcEntry<K, V> {
                    kind: EntryKind.Occupied,
                    occupied: RustcOccupiedEntry<K, V>.new(h, idx, pair.key, pair.value),
                    vacant: null,
                };
            }
        }
        return RustcEntry<K, V> {
            kind: EntryKind.Vacant,
            occupied: null,
            vacant: RustcVacantEntry<K, V>.new(h, k),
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

    /// Returns the entry's key (`RustcEntry::key`).
    pub fn key(): K? {
        if (occ := _.occupied) {
            return occ.entry_key;
        }
        if (vac := _.vacant) {
            return vac.entry_key;
        }
        return null;
    }

    /// Ensures a value is in the entry by inserting `default_val` if empty.
    ///
    /// Mirrors `RustcEntry::or_insert`.
    pub fn orInsert(*_, map: *SwissHashMap<K, V>, default_val: V): V {
        if (occ := _.occupied) {
            return occ.entry_val;
        }
        if (vac := _.vacant) {
            let v = vac;
            return v.insert(map, default_val);
        }
        return default_val;
    }

    /// Ensures a value is in the entry by inserting the result of `default_fn` if empty.
    ///
    /// Mirrors `RustcEntry::or_insert_with`.
    pub fn orInsertWith(*_, map: *SwissHashMap<K, V>, default_fn: fn () V): V {
        if (occ := _.occupied) {
            return occ.entry_val;
        }
        let val = default_fn();
        if (vac := _.vacant) {
            let v = vac;
            return v.insert(map, val);
        }
        return val;
    }

    /// Ensures a value is in the entry by calling `default_fn(key)` if empty.
    ///
    /// Mirrors `RustcEntry::or_insert_with_key`.
    pub fn orInsertWithKey(*_, map: *SwissHashMap<K, V>, default_fn: fn (k: K) V): V {
        if (occ := _.occupied) {
            return occ.entry_val;
        }
        if (vac := _.vacant) {
            let v = vac;
            let val = default_fn(v.entry_key);
            return v.insert(map, val);
        }
        return default_fn(_.key() ?? undefined);
    }

    /// Modifies an occupied entry in place before potential inserts.
    ///
    /// Mirrors `RustcEntry::and_modify`.
    pub fn andModify(*_, map: *SwissHashMap<K, V>, f: fn (v: V) V): RustcEntry<K, V> {
        if (occ := _.occupied) {
            let o = occ;
            let _updated = o.modify(map, f);
            _.occupied = o;
        }
        return _;
    }
}
