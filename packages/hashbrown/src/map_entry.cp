// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// HashMap Entry API: `Entry<K, V>`, `OccupiedEntry<K, V>`, `VacantEntry<K, V>`,
// and `EntryRef<K, V>` migrated 1:1 from hashbrown 0.14.5 (`src/map.rs`).

import { InsertSlot } from "./raw_layout.cp";
import { RawSlot } from "./raw_table.cp";
import { MapEntryPair } from "./map_iter.cp";
import { SwissHashMap } from "./map_core.cp";

/// Compile-time feature flag: enables `HashMap` Entry API.
pub const FEATURE_ENTRY: bool = true;

/// Discriminant for `Entry<K, V>` and `EntryRef<K, V>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EntryKind {
    /// An occupied entry already present in the map.
    Occupied,
    /// A vacant entry not yet present in the map.
    Vacant,
}

// ============================================================================
// OccupiedEntry<K, V> (src/map.rs)
// ============================================================================

/// A view into an occupied entry in a `SwissHashMap<K, V>`.
/// It is part of the `Entry<K, V>` API.
///
/// Mirrors `hashbrown::hash_map::OccupiedEntry`.
@cfg(FEATURE_ENTRY)
pub struct OccupiedEntry<K, V> {
    /// Cached 64-bit hash of the entry's key.
    pub hash_val: u64,
    /// Bucket index in the owning `SwissHashMap<K, V>`.
    pub bucket_index: usize,
    /// Key stored at this occupied bucket.
    pub entry_key: K,
    /// Current value stored at this occupied bucket.
    pub entry_val: V,

    /// Constructs a new `OccupiedEntry<K, V>`.
    pub static fn new(hash_val: u64, bucket_index: usize, k: K, val: V): OccupiedEntry<K, V> {
        return OccupiedEntry<K, V> {
            hash_val: hash_val,
            bucket_index: bucket_index,
            entry_key: k,
            entry_val: val,
        };
    }

    /// Gets the key in the entry (`OccupiedEntry::key`).
    pub fn key(): K {
        return _.entry_key;
    }

    /// Gets the value in the entry (`OccupiedEntry::get`).
    pub fn get(): V {
        return _.entry_val;
    }

    /// Sets the value of the entry in `map` and returns the entry's old value.
    ///
    /// Mirrors `OccupiedEntry::insert`.
    pub fn insert(*_, map: *SwissHashMap<K, V>, value: V): V {
        let old = _.entry_val;
        _.entry_val = value;
        let _prev = map.setPairAt(_.bucket_index, MapEntryPair<K, V>.new(_.entry_key, value, _.hash_val));
        return old;
    }

    /// Applies an in-place transformation function `f` to the entry's value in `map`.
    ///
    /// Mirrors `OccupiedEntry::get_mut` / `and_modify`.
    pub fn modify(*_, map: *SwissHashMap<K, V>, f: fn (val: V) V): V {
        let updated = f(_.entry_val);
        _.entry_val = updated;
        let _prev = map.setPairAt(_.bucket_index, MapEntryPair<K, V>.new(_.entry_key, updated, _.hash_val));
        return updated;
    }

    /// Takes the value out of the entry in `map` and returns it.
    ///
    /// Mirrors `OccupiedEntry::remove`.
    pub fn remove(*_, map: *SwissHashMap<K, V>): V {
        if (pair := map.removeAt(_.bucket_index)) {
            return pair.value;
        }
        return _.entry_val;
    }

    /// Takes ownership of the key and value from `map`, returning `MapEntryPair<K, V>`.
    ///
    /// Mirrors `OccupiedEntry::remove_entry`.
    pub fn removeEntry(*_, map: *SwissHashMap<K, V>): MapEntryPair<K, V> {
        if (pair := map.removeAt(_.bucket_index)) {
            return pair;
        }
        return MapEntryPair<K, V>.new(_.entry_key, _.entry_val, _.hash_val);
    }

    /// Replaces the entry's value in `map`, returning the old `MapEntryPair<K, V>`.
    ///
    /// Mirrors `OccupiedEntry::replace_entry`.
    pub fn replaceEntry(*_, map: *SwissHashMap<K, V>, value: V): MapEntryPair<K, V> {
        let old_pair = MapEntryPair<K, V>.new(_.entry_key, _.entry_val, _.hash_val);
        _.entry_val = value;
        let _prev = map.setPairAt(_.bucket_index, MapEntryPair<K, V>.new(_.entry_key, value, _.hash_val));
        return old_pair;
    }

    /// Replaces the key in the entry with an equivalent `new_key`, returning the old key.
    ///
    /// Mirrors `OccupiedEntry::replace_key`.
    pub fn replaceKey(*_, map: *SwissHashMap<K, V>, new_key: K): K {
        let old_key = _.entry_key;
        _.entry_key = new_key;
        let _prev = map.setPairAt(_.bucket_index, MapEntryPair<K, V>.new(new_key, _.entry_val, _.hash_val));
        return old_key;
    }
}

// ============================================================================
// VacantEntry<K, V> (src/map.rs)
// ============================================================================

/// A view into a vacant entry in a `SwissHashMap<K, V>`.
/// It is part of the `Entry<K, V>` API.
///
/// Mirrors `hashbrown::hash_map::VacantEntry`.
@cfg(FEATURE_ENTRY)
pub struct VacantEntry<K, V> {
    /// Cached 64-bit hash of the key to be inserted.
    pub hash_val: u64,
    /// The key that would be inserted.
    pub entry_key: K,
    /// Optional pre-located `InsertSlot` (valid until map mutates).
    pub slot: InsertSlot,
    /// Optional value hint preserving generic parameter `V`.
    pub value_hint: V?,

    /// Constructs a new `VacantEntry<K, V>`.
    pub static fn new(hash_val: u64, k: K, slot: InsertSlot): VacantEntry<K, V> {
        return VacantEntry<K, V> {
            hash_val: hash_val,
            entry_key: k,
            slot: slot,
            value_hint: null,
        };
    }

    /// Gets the key that would be used when inserting a value (`VacantEntry::key`).
    pub fn key(): K {
        return _.entry_key;
    }

    /// Takes ownership of the key (`VacantEntry::into_key`).
    pub fn intoKey(): K {
        return _.entry_key;
    }

    /// Sets the value of the entry in `map` with `VacantEntry`'s key and returns
    /// the inserted value.
    ///
    /// Mirrors `VacantEntry::insert`.
    pub fn insert(*_, map: *SwissHashMap<K, V>, value: V): V {
        let _old = map.insert(_.entry_key, value);
        return value;
    }

    /// Sets the value of the entry in `map` and returns an `OccupiedEntry<K, V>`.
    ///
    /// Mirrors `VacantEntry::insert_entry`.
    pub fn insertEntry(*_, map: *SwissHashMap<K, V>, value: V): OccupiedEntry<K, V> {
        let _old = map.insert(_.entry_key, value);
        let idx: usize = map.findBucketWithHash(_.hash_val, _.entry_key) ?? 0;
        return OccupiedEntry<K, V>.new(_.hash_val, idx, _.entry_key, value);
    }
}

// ============================================================================
// Entry<K, V> (src/map.rs)
// ============================================================================

/// A view into a single entry in a `SwissHashMap<K, V>`, which may either be vacant or occupied.
///
/// Constructed from `entryOf(map, key)`, mirroring `HashMap::entry`.
@cfg(FEATURE_ENTRY)
pub struct Entry<K, V> {
    /// Whether this entry is `Occupied` or `Vacant`.
    pub kind: EntryKind,
    /// Populated when `kind == EntryKind.Occupied`.
    pub occupied: OccupiedEntry<K, V>?,
    /// Populated when `kind == EntryKind.Vacant`.
    pub vacant: VacantEntry<K, V>?,

    /// Constructs an `Occupied` entry.
    pub static fn occupiedEntry(occ: OccupiedEntry<K, V>): Entry<K, V> {
        return Entry<K, V> {
            kind: EntryKind.Occupied,
            occupied: occ,
            vacant: null,
        };
    }

    /// Constructs a `Vacant` entry.
    pub static fn vacantEntry(vac: VacantEntry<K, V>): Entry<K, V> {
        return Entry<K, V> {
            kind: EntryKind.Vacant,
            occupied: null,
            vacant: vac,
        };
    }

    /// Probes `map` for `key` and returns either an `Occupied` or `Vacant` `Entry<K, V>`.
    ///
    /// Mirrors `HashMap::entry`.
    pub static fn probe(map: *SwissHashMap<K, V>, k: K): Entry<K, V> {
        let h = map.hashKey(k);
        if (idx := map.findBucketWithHash(h, k)) {
            if (pair := map.getPairAt(idx)) {
                return Entry<K, V>.occupiedEntry(
                    OccupiedEntry<K, V>.new(h, idx, pair.key, pair.value)
                );
            }
        }
        return Entry<K, V>.vacantEntry(
            VacantEntry<K, V>.new(h, k, InsertSlot.new(0))
        );
    }

    /// Returns `true` if this entry is occupied.
    pub fn isOccupied(): bool {
        return _.kind == EntryKind.Occupied;
    }

    /// Returns `true` if this entry is vacant.
    pub fn isVacant(): bool {
        return _.kind == EntryKind.Vacant;
    }

    /// Returns the entry's key (`Entry::key`).
    pub fn key(): K? {
        if (occ := _.occupied) {
            return occ.entry_key;
        }
        if (vac := _.vacant) {
            return vac.entry_key;
        }
        return null;
    }

    /// Ensures a value is in the entry by inserting `default_val` if empty, and
    /// returns the current value in the entry.
    ///
    /// Mirrors `Entry::or_insert`.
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
    /// Mirrors `Entry::or_insert_with`.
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

    /// Ensures a value is in the entry by inserting the result of `default_fn(key)` if empty.
    ///
    /// Mirrors `Entry::or_insert_with_key`.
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

    /// Provides in-place modification of an occupied entry before any potential inserts.
    ///
    /// Mirrors `Entry::and_modify`.
    pub fn andModify(*_, map: *SwissHashMap<K, V>, f: fn (val: V) V): Entry<K, V> {
        if (occ := _.occupied) {
            let o = occ;
            let _updated = o.modify(map, f);
            _.occupied = o;
        }
        return _;
    }

    /// Sets the value of the entry and returns an `OccupiedEntry<K, V>`.
    ///
    /// Mirrors `Entry::insert`.
    pub fn insertEntry(*_, map: *SwissHashMap<K, V>, value: V): OccupiedEntry<K, V> {
        if (occ := _.occupied) {
            let o = occ;
            let _old = o.insert(map, value);
            _.occupied = o;
            return o;
        }
        if (vac := _.vacant) {
            let v = vac;
            let o = v.insertEntry(map, value);
            _.kind = EntryKind.Occupied;
            _.occupied = o;
            _.vacant = null;
            return o;
        }
        return OccupiedEntry<K, V>.new(0, 0, undefined, value);
    }
}

// ============================================================================
// EntryRef<K, V> (src/map.rs)
// ============================================================================

/// A view into a single entry in a `SwissHashMap<K, V>` looked up via a borrowed/equivalent
/// key `Q`, converting `Q` to `K` only when inserting into a vacant slot.
///
/// Mirrors `hashbrown::hash_map::EntryRef`.
@cfg(FEATURE_ENTRY)
pub struct EntryRef<K, V> {
    /// Underlying `Entry<K, V>` state.
    pub inner: Entry<K, V>,

    /// Probes `map` using `key` and wraps the result in `EntryRef<K, V>`.
    ///
    /// Mirrors `HashMap::entry_ref`.
    pub static fn probe(map: *SwissHashMap<K, V>, key: K): EntryRef<K, V> {
        return EntryRef<K, V> {
            inner: Entry<K, V>.probe(map, key),
        };
    }

    /// Returns `true` if occupied.
    pub fn isOccupied(): bool {
        return _.inner.isOccupied();
    }

    /// Returns `true` if vacant.
    pub fn isVacant(): bool {
        return _.inner.isVacant();
    }

    /// Ensures a value is in the entry by inserting `default_val` if vacant.
    ///
    /// Mirrors `EntryRef::or_insert`.
    pub fn orInsert(*_, map: *SwissHashMap<K, V>, default_val: V): V {
        return _.inner.orInsert(map, default_val);
    }

    /// Ensures a value is in the entry by calling `default_fn` if vacant.
    ///
    /// Mirrors `EntryRef::or_insert_with`.
    pub fn orInsertWith(*_, map: *SwissHashMap<K, V>, default_fn: fn () V): V {
        return _.inner.orInsertWith(map, default_fn);
    }

    /// Modifies an occupied entry in place before potential insertion.
    ///
    /// Mirrors `EntryRef::and_modify`.
    pub fn andModify(*_, map: *SwissHashMap<K, V>, f: fn (val: V) V): EntryRef<K, V> {
        _.inner = _.inner.andModify(map, f);
        return _;
    }
}
