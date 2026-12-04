// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Entry API (`Entry`, `OccupiedEntry`, `VacantEntry`, `IndexedEntry`)
// ported 1:1 from Rust `indexmap-2.14.2/src/inner/entry.rs` and `src/map/entry.rs`.

import { Bucket, HashValue, KeyValuePair } from "./util.cp";
import { Core, INDEX_TOMBSTONE } from "./inner_core.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

// ============================================================================
// `OccupiedEntry<K, V>` (mirroring `src/inner/entry.rs`)
// ============================================================================

/// A view into an occupied entry in an `IndexMap`.
///
/// Obtained from `IndexMap::entry`, `IndexMap::first_entry`, `IndexMap::last_entry`,
/// or `VacantEntry::insert_entry`. Mirrors `indexmap::map::OccupiedEntry`.
@[Clone, Debug]
pub struct OccupiedEntry<K, V> {
    /// Dense index of the occupied entry in `Core::entries`.
    pub entry_index: usize,
    /// Cached hash-table slot pointing to `entry_index`.
    pub table_slot: usize,
    /// Snapshot of the entry's key.
    pub entry_key: K,
    /// Snapshot of the entry's cached hash.
    pub entry_hash: HashValue,

    /// Construct an `OccupiedEntry` pointing to `(entry_index, table_slot)`.
    pub static fn new(entry_index: usize, table_slot: usize, entry_hash: HashValue, entry_key: K): OccupiedEntry<K, V> {
        return OccupiedEntry<K, V>{
            entry_index: entry_index,
            table_slot: table_slot,
            entry_key: entry_key,
            entry_hash: entry_hash,
        };
    }

    /// Return the index of the key-value pair in the map.
    ///
    /// Mirrors `OccupiedEntry::index`.
    pub fn index(): usize {
        return _.entry_index;
    }

    /// Return a reference/copy of the entry's key.
    ///
    /// Mirrors `OccupiedEntry::key`.
    pub fn key(core: Core<K, V>): K {
        return core.entries.get(_.entry_index).key;
    }

    /// Return the value in the entry.
    ///
    /// Mirrors `OccupiedEntry::get`.
    pub fn get(core: Core<K, V>): V {
        return core.entries.get(_.entry_index).value;
    }

    /// Return a mutable reference to the value in the entry.
    ///
    /// Mirrors `OccupiedEntry::get_mut`.
    pub fn getMut(core: *Core<K, V>): *V {
        let slice = core.asEntriesMut();
        return *slice[_.entry_index].value;
    }

    /// Sets the value of the entry to `value`, and returns the entry's old value.
    ///
    /// Mirrors `OccupiedEntry::insert`.
    pub fn insert(core: *Core<K, V>, value: V): V {
        let b = core.entries.get(_.entry_index);
        let old = b.value;
        core.entries.set(_.entry_index, Bucket<K, V>.new(b.hash, b.key, value));
        return old;
    }

    /// Remove and return the key-value pair stored in the map for this entry
    /// using O(1) swap-remove.
    ///
    /// Mirrors `OccupiedEntry::swap_remove_entry`.
    pub fn swapRemoveEntry(core: *Core<K, V>): KeyValuePair<K, V> {
        if (_.table_slot < core.indices.len) {
            core.indices.set(_.table_slot, INDEX_TOMBSTONE);
            core.tombstones += 1;
        }
        let removed = core.swapRemoveFinish(_.entry_index);
        return KeyValuePair<K, V>.new(removed.key, removed.value);
    }

    /// Remove and return the value stored in the map for this entry using O(1) swap-remove.
    ///
    /// Mirrors `OccupiedEntry::swap_remove`.
    pub fn swapRemove(core: *Core<K, V>): V {
        return _.swapRemoveEntry(core).value;
    }

    /// Remove and return the key-value pair stored in the map for this entry,
    /// preserving the order of all remaining entries.
    ///
    /// Mirrors `OccupiedEntry::shift_remove_entry`.
    pub fn shiftRemoveEntry(core: *Core<K, V>): KeyValuePair<K, V> {
        if (_.table_slot < core.indices.len) {
            core.indices.set(_.table_slot, INDEX_TOMBSTONE);
            core.tombstones += 1;
        }
        let removed = core.shiftRemoveFinish(_.entry_index);
        return KeyValuePair<K, V>.new(removed.key, removed.value);
    }

    /// Remove and return the value stored in the map for this entry, preserving order.
    ///
    /// Mirrors `OccupiedEntry::shift_remove`.
    pub fn shiftRemove(core: *Core<K, V>): V {
        return _.shiftRemoveEntry(core).value;
    }

    /// Move the position of the entry to a new index `to`, shifting intermediate entries.
    ///
    /// Mirrors `OccupiedEntry::move_index`.
    pub fn moveIndex(*_, core: *Core<K, V>, to: usize): bool {
        if (core.moveIndex(_.entry_index, to)) {
            _.entry_index = to;
            return true;
        }
        return false;
    }

    /// Swap the position of this entry with the entry at `other`.
    ///
    /// Mirrors `OccupiedEntry::swap_indices`.
    pub fn swapIndices(*_, core: *Core<K, V>, other: usize): bool {
        if (core.swapIndices(_.entry_index, other)) {
            _.entry_index = other;
            return true;
        }
        return false;
    }

    /// Mutably replace the key in place (used by `MutableEntryKey`).
    ///
    /// Caller must ensure the new key hashes and compares identically.
    pub fn replaceKeyInPlace(*_, core: *Core<K, V>, new_key: K): K {
        let b = core.entries.get(_.entry_index);
        let old = b.key;
        core.entries.set(_.entry_index, Bucket<K, V>.new(b.hash, new_key, b.value));
        _.entry_key = new_key;
        return old;
    }
}

// ============================================================================
// `VacantEntry<K, V>` (mirroring `src/inner/entry.rs`)
// ============================================================================

/// A view into a vacant entry in an `IndexMap`.
///
/// Mirrors `indexmap::map::VacantEntry`.
@[Clone, Debug]
pub struct VacantEntry<K, V> {
    /// Precomputed hash of the vacant key.
    pub entry_hash: HashValue,
    /// Key to be inserted if the vacant entry is filled.
    pub entry_key: K,
    /// Target dense index if inserted at the end (current `core.len()`).
    pub target_index: usize,

    /// Construct a `VacantEntry` for `(entry_hash, entry_key, target_index)`.
    pub static fn new(entry_hash: HashValue, entry_key: K, target_index: usize): VacantEntry<K, V> {
        return VacantEntry<K, V>{
            entry_hash: entry_hash,
            entry_key: entry_key,
            target_index: target_index,
        };
    }

    /// Return the index where a key-value pair may be inserted.
    ///
    /// Mirrors `VacantEntry::index`.
    pub fn index(): usize {
        return _.target_index;
    }

    /// Return the key that would be used when inserting a value.
    ///
    /// Mirrors `VacantEntry::key`.
    pub fn key(): K {
        return _.entry_key;
    }

    /// Take ownership of the key.
    ///
    /// Mirrors `VacantEntry::into_key`.
    pub fn intoKey(): K {
        return _.entry_key;
    }

    /// Insert `value` into the map at the end and return the new dense index.
    ///
    /// Mirrors `VacantEntry::insert`.
    pub fn insert(core: *Core<K, V>, value: V): usize {
        return core.pushEntry(_.entry_hash, _.entry_key, value);
    }

    /// Insert `value` into the map at the end and return an `OccupiedEntry<K, V>`.
    ///
    /// Mirrors `VacantEntry::insert_entry`.
    pub fn insertEntry(core: *Core<K, V>, value: V): OccupiedEntry<K, V> {
        let idx = core.pushEntry(_.entry_hash, _.entry_key, value);
        let slot: usize = 0;
        if (found_slot := core.findTableSlotForIndex(_.entry_hash, idx)) {
            slot = found_slot;
        }
        return OccupiedEntry<K, V>.new(idx, slot, _.entry_hash, _.entry_key);
    }

    /// Insert `value` into the map at a specific `index`, shifting existing entries right.
    ///
    /// Mirrors `VacantEntry::shift_insert`.
    pub fn shiftInsert(core: *Core<K, V>, target_idx: usize, value: V): usize {
        let target = if (target_idx > core.len()) { core.len() } else { target_idx };
        core.shiftInsertUnique(target, _.entry_hash, _.entry_key, value);
        return target;
    }
}

// ============================================================================
// `IndexedEntry<K, V>` (mirroring `src/map/entry.rs`)
// ============================================================================

/// A view into an occupied entry in an `IndexMap` obtained by index.
///
/// Mirrors `indexmap::map::IndexedEntry`.
@[Clone, Debug]
pub struct IndexedEntry<K, V> {
    /// Dense index of the entry in `Core::entries`.
    pub entry_index: usize,

    /// Construct an `IndexedEntry` pointing to `entry_index`.
    pub static fn new(entry_index: usize): IndexedEntry<K, V> {
        return IndexedEntry<K, V>{ entry_index: entry_index };
    }

    /// Return the index of the key-value pair.
    ///
    /// Mirrors `IndexedEntry::index`.
    pub fn index(): usize {
        return _.entry_index;
    }

    /// Return the entry's key.
    ///
    /// Mirrors `IndexedEntry::key`.
    pub fn key(core: Core<K, V>): K {
        return core.entries.get(_.entry_index).key;
    }

    /// Return the entry's value.
    ///
    /// Mirrors `IndexedEntry::get`.
    pub fn get(core: Core<K, V>): V {
        return core.entries.get(_.entry_index).value;
    }

    /// Return a mutable reference to the entry's value.
    ///
    /// Mirrors `IndexedEntry::get_mut`.
    pub fn getMut(core: *Core<K, V>): *V {
        let slice = core.asEntriesMut();
        return *slice[_.entry_index].value;
    }

    /// Replace the value of the entry and return the old value.
    ///
    /// Mirrors `IndexedEntry::insert`.
    pub fn insert(core: *Core<K, V>, value: V): V {
        let b = core.entries.get(_.entry_index);
        let old = b.value;
        core.entries.set(_.entry_index, Bucket<K, V>.new(b.hash, b.key, value));
        return old;
    }

    /// Remove and return the key-value pair using O(1) swap-remove.
    ///
    /// Mirrors `IndexedEntry::swap_remove_entry`.
    pub fn swapRemoveEntry(core: *Core<K, V>): KeyValuePair<K, V>? {
        if (b := core.swapRemoveIndex(_.entry_index)) {
            return KeyValuePair<K, V>.new(b.key, b.value);
        }
        return null;
    }

    /// Remove and return the value using O(1) swap-remove.
    ///
    /// Mirrors `IndexedEntry::swap_remove`.
    pub fn swapRemove(core: *Core<K, V>): V? {
        if (kv := _.swapRemoveEntry(core)) {
            return kv.value;
        }
        return null;
    }

    /// Remove and return the key-value pair preserving order.
    ///
    /// Mirrors `IndexedEntry::shift_remove_entry`.
    pub fn shiftRemoveEntry(core: *Core<K, V>): KeyValuePair<K, V>? {
        if (b := core.shiftRemoveIndex(_.entry_index)) {
            return KeyValuePair<K, V>.new(b.key, b.value);
        }
        return null;
    }

    /// Remove and return the value preserving order.
    ///
    /// Mirrors `IndexedEntry::shift_remove`.
    pub fn shiftRemove(core: *Core<K, V>): V? {
        if (kv := _.shiftRemoveEntry(core)) {
            return kv.value;
        }
        return null;
    }

    /// Move the position of this entry to `to`.
    ///
    /// Mirrors `IndexedEntry::move_index`.
    pub fn moveIndex(*_, core: *Core<K, V>, to: usize): bool {
        if (core.moveIndex(_.entry_index, to)) {
            _.entry_index = to;
            return true;
        }
        return false;
    }

    /// Swap the position of this entry with `other`.
    ///
    /// Mirrors `IndexedEntry::swap_indices`.
    pub fn swapIndices(*_, core: *Core<K, V>, other: usize): bool {
        if (core.swapIndices(_.entry_index, other)) {
            _.entry_index = other;
            return true;
        }
        return false;
    }

    /// Convert this `IndexedEntry` into an `OccupiedEntry`.
    pub fn intoOccupied(core: Core<K, V>): OccupiedEntry<K, V> {
        let b = core.entries.get(_.entry_index);
        let slot: usize = 0;
        if (found_slot := core.findTableSlotForIndex(b.hash, _.entry_index)) {
            slot = found_slot;
        }
        return OccupiedEntry<K, V>.new(_.entry_index, slot, b.hash, b.key);
    }

    /// Replace the key in place (used by `MutableEntryKey`).
    pub fn replaceKeyInPlace(core: *Core<K, V>, new_key: K): K {
        let b = core.entries.get(_.entry_index);
        let old = b.key;
        core.entries.set(_.entry_index, Bucket<K, V>.new(b.hash, new_key, b.value));
        return old;
    }
}

// ============================================================================
// `Entry<K, V>` (mirroring `src/map/entry.rs`)
// ============================================================================

/// Discriminant for `Entry<K, V>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EntryKind {
    /// Entry is already present in the map.
    Occupied,
    /// Entry is not yet present in the map.
    Vacant,
}

/// Entry for an existing key-value pair in an `IndexMap` or a vacant location to insert one.
///
/// Mirrors `indexmap::map::Entry<'a, K, V>`.
@[Clone, Debug]
pub struct Entry<K, V> {
    /// Whether this entry is `Occupied` or `Vacant`.
    pub kind: EntryKind,
    /// Occupied entry payload (valid when `kind == EntryKind.Occupied`).
    pub occupied: OccupiedEntry<K, V>?,
    /// Vacant entry payload (valid when `kind == EntryKind.Vacant`).
    pub vacant: VacantEntry<K, V>?,

    /// Construct an `Entry::Occupied`.
    pub static fn fromOccupied(occ: OccupiedEntry<K, V>): Entry<K, V> {
        return Entry<K, V>{
            kind: EntryKind.Occupied,
            occupied: occ,
            vacant: null,
        };
    }

    /// Construct an `Entry::Vacant`.
    pub static fn fromVacant(vac: VacantEntry<K, V>): Entry<K, V> {
        return Entry<K, V>{
            kind: EntryKind.Vacant,
            occupied: null,
            vacant: vac,
        };
    }

    /// Return `true` if this entry is occupied.
    pub fn isOccupied(): bool {
        return _.kind == EntryKind.Occupied;
    }

    /// Return `true` if this entry is vacant.
    pub fn isVacant(): bool {
        return _.kind == EntryKind.Vacant;
    }

    /// Return the index where the key-value pair exists or will be inserted.
    ///
    /// Mirrors `Entry::index`.
    pub fn index(): usize {
        if (occ := _.occupied) {
            return occ.index();
        }
        if (vac := _.vacant) {
            return vac.index();
        }
        return 0;
    }

    /// Return the key associated with this entry.
    ///
    /// Mirrors `Entry::key`.
    pub fn key(core: Core<K, V>): K? {
        if (occ := _.occupied) {
            return occ.key(core);
        }
        if (vac := _.vacant) {
            return vac.key();
        }
        return null;
    }

    /// Insert `default_val` if vacant, and return the dense index of the entry.
    ///
    /// Mirrors `Entry::or_insert`.
    pub fn orInsert(core: *Core<K, V>, default_val: V): usize {
        if (occ := _.occupied) {
            return occ.index();
        }
        if (vac := _.vacant) {
            return vac.insert(core, default_val);
        }
        return 0;
    }

    /// Insert the result of `call()` if vacant, and return the dense index of the entry.
    ///
    /// Mirrors `Entry::or_insert_with`.
    pub fn orInsertWith(core: *Core<K, V>, call: fn(): V): usize {
        if (occ := _.occupied) {
            return occ.index();
        }
        if (vac := _.vacant) {
            return vac.insert(core, call());
        }
        return 0;
    }

    /// Insert the result of `call(key)` if vacant, and return the dense index of the entry.
    ///
    /// Mirrors `Entry::or_insert_with_key`.
    pub fn orInsertWithKey(core: *Core<K, V>, call: fn(K): V): usize {
        if (occ := _.occupied) {
            return occ.index();
        }
        if (vac := _.vacant) {
            let v = call(vac.key());
            return vac.insert(core, v);
        }
        return 0;
    }

    /// Provides in-place mutable access to an occupied entry before any potential inserts.
    ///
    /// Mirrors `Entry::and_modify`.
    pub fn andModify(core: *Core<K, V>, f: fn(*V)): Entry<K, V> {
        if (occ := _.occupied) {
            let val_ptr = occ.getMut(core);
            f(val_ptr);
        }
        return _;
    }

    /// Set the value of the entry (updating if occupied or inserting if vacant) and
    /// return the resulting `OccupiedEntry<K, V>`.
    ///
    /// Mirrors `Entry::insert_entry`.
    pub fn insertEntry(core: *Core<K, V>, value: V): OccupiedEntry<K, V>? {
        if (occ := _.occupied) {
            * = occ.insert(core, value);
            return occ;
        }
        if (vac := _.vacant) {
            return vac.insertEntry(core, value);
        }
        return null;
    }
}
