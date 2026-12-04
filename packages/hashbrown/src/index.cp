// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Unified public exports for pure CP `hashbrown` 0.14.5 SwissTable crate:
// - Core macros, feature flags, Equivalent, Allocator, Global, TryReserveError, ScopeGuard
// - `raw::*` SwissTable engine (Tag, BitMask, BitMask16, ProbeSeq, Group, GroupSse2,
//   GroupNeon, TableLayout, Fallibility, InsertSlot, RawTableInner, Sse2RawTableInner,
//   NeonRawTableInner, Bucket, RawTable, RawIter, RawIterRange, RawIntoIter, RawDrain,
//   RawExtractIf, RawIterHash, RawTableInspector)
// - `hash_map::*` (HashMap / SwissHashMap, Entry, OccupiedEntry, VacantEntry, EntryRef,
//   RawEntryBuilder, RawEntryBuilderMut, RawEntryMut, RawOccupiedEntryMut, RawVacantEntryMut,
//   RustcEntry, RustcOccupiedEntry, RustcVacantEntry, Iter/Keys/Values/Drain/ExtractIf,
//   DefaultHashBuilder, AHasher)
// - `hash_set::*` (HashSet / SwissHashSet, SetEntry, SetOccupiedEntry, SetVacantEntry,
//   Difference, Intersection, Union, SymmetricDifference, SetIter/Drain/IntoIter/ExtractIf)
// - `hash_table::*` (HashTable, TableEntry, TableOccupiedEntry, TableVacantEntry,
//   TableAbsentEntry, TableIter/Drain/IntoIter/ExtractIf, TableCursor)
// - `rayon`, `serde`, `rkyv` external trait adapters
// - Backward-compatible legacy thin wrappers (`HashMapU64`, `HashSetU64`, `HbGetResult`,
//   `HbInsertResult`, `HASHBROWN_SLOTS`, `HASHBROWN_MAX_LOAD`).

// ============================================================================
// Re-exports from all 20 modular SwissTable submodules
// ============================================================================

export * from "./macros.cp";
export * from "./raw_bitmask.cp";
export * from "./raw_group.cp";
export * from "./raw_layout.cp";
export * from "./raw_inner.cp";
export * from "./raw_table.cp";
export * from "./raw_probing.cp";
export * from "./hasher.cp";
export * from "./map_iter.cp";
export * from "./map_core.cp";
export * from "./map_entry.cp";
export * from "./map_raw_entry.cp";
export * from "./rustc_entry.cp";
export * from "./set_iter.cp";
export * from "./set_core.cp";
export * from "./table.cp";
export * from "./rayon_raw_table.cp";
export * from "./rayon_map_set.cp";
export * from "./serde_rkyv.cp";
export * from "./map_specialized.cp";
export * from "./set_specialized.cp";
export * from "./table_specialized.cp";
export * from "./map_ops.cp";

import { HashMapU64V } from "./map_specialized.cp";
import { HashSetU64V } from "./set_specialized.cp";

// ============================================================================
// Backward-Compatible Legacy Thin Wrappers (preserved 100% API compatibility)
// ============================================================================

/// Legacy default slot count constant preserved for existing callers.
pub const HASHBROWN_SLOTS: usize = 128;

/// Legacy max-load constant preserved for existing callers.
pub const HASHBROWN_MAX_LOAD: usize = 96;

/// Legacy lookup result returned by `HashMapU64.get` and `HashMapU64.remove`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HbGetResult {
    /// `true` if the key was found.
    pub found: bool,
    /// The associated value when `found == true` (0 otherwise).
    pub value: i64,
}

/// Legacy insertion result returned by `HashMapU64.insert`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HbInsertResult {
    /// `true` if the insertion succeeded.
    pub ok: bool,
    /// `true` if an existing value was replaced.
    pub replaced: bool,
    /// Previous value when `replaced == true` (0 otherwise).
    pub old_value: i64,
}

/// Legacy thin wrapper `HashMapU64` (`u64 -> i64`) backed by the full SwissTable `HashMapU64V<i64>`.
pub struct HashMapU64 {
    /// Backing SwissTable map.
    inner: HashMapU64V<i64>,

    /// Creates a new `HashMapU64` pre-sized for `HASHBROWN_MAX_LOAD` entries.
    pub static fn new(): HashMapU64 {
        return HashMapU64 { inner: HashMapU64V<i64>.withCapacity(HASHBROWN_MAX_LOAD) };
    }

    /// Returns the number of entries in the map.
    pub fn len(): usize { return _.inner.len(); }

    /// Returns the map's current capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }

    /// Returns `true` if the map is empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }

    /// Removes all entries from the map.
    pub fn clear(*_) { _.inner.clear(); }

    /// Returns `true` if `key` exists in the map.
    pub fn containsKey(key: u64): bool { return _.inner.containsKey(key); }

    /// Looks up `key`, returning `HbGetResult`.
    pub fn get(key: u64): HbGetResult {
        if (v := _.inner.get(key)) {
            return HbGetResult { found: true, value: v };
        }
        return HbGetResult { found: false, value: 0 };
    }

    /// Inserts `(key, value)`, returning `HbInsertResult`.
    pub fn insert(*_, key: u64, value: i64): HbInsertResult {
        if (_.inner.len() >= HASHBROWN_MAX_LOAD && !_.inner.containsKey(key)) {
            return HbInsertResult { ok: false, replaced: false, old_value: 0 };
        }
        if (old := _.inner.insert(key, value)) {
            return HbInsertResult { ok: true, replaced: true, old_value: old };
        }
        return HbInsertResult { ok: true, replaced: false, old_value: 0 };
    }

    /// Removes `key`, returning `HbGetResult`.
    pub fn remove(*_, key: u64): HbGetResult {
        if (old := _.inner.remove(key)) {
            return HbGetResult { found: true, value: old };
        }
        return HbGetResult { found: false, value: 0 };
    }
}

/// Legacy thin wrapper `HashSetU64` (`u64` set) backed by the full SwissTable `HashSetU64V`.
pub struct HashSetU64 {
    /// Backing SwissTable set.
    inner: HashSetU64V,

    /// Creates a new `HashSetU64`.
    pub static fn new(): HashSetU64 {
        return HashSetU64 { inner: HashSetU64V.withCapacity(HASHBROWN_MAX_LOAD) };
    }

    /// Returns the number of elements in the set.
    pub fn len(): usize { return _.inner.len(); }

    /// Returns `true` if the set is empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }

    /// Removes all elements from the set.
    pub fn clear(*_) { _.inner.clear(); }

    /// Inserts `key`; returns `true` if newly inserted.
    pub fn insert(*_, key: u64): bool { return _.inner.insert(key); }

    /// Returns `true` if `key` is present.
    pub fn contains(key: u64): bool { return _.inner.contains(key); }

    /// Removes `key`; returns `true` if present.
    pub fn remove(*_, key: u64): bool { return _.inner.remove(key); }
}
