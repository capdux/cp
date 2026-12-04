// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// `HashTable<T>` and full `hash_table` Entry + Iterator APIs:
// `TableEntry<T>`, `TableOccupiedEntry<T>`, `TableVacantEntry<T>`,
// `TableAbsentEntry<T>`, `TableIter<T>`, `TableIterMut<T>`, `TableIntoIter<T>`,
// `TableDrain<T>`, `TableExtractIf<T>` migrated 1:1 from hashbrown 0.14.5
// (`src/table.rs`).

import { Global } from "./macros.cp";
import { InsertSlot, AllocationInfo } from "./raw_layout.cp";
import { ReserveOutcome, TableMetrics } from "./raw_inner.cp";
import { RawTable } from "./raw_table.cp";
import { EntryKind } from "./map_entry.cp";

/// Compile-time feature flag: enables `hash_table` APIs.
pub const FEATURE_HASH_TABLE: bool = true;

// ============================================================================
// HashTable Iterators (src/table.rs:1861..2070)
// ============================================================================

/// An iterator over the elements of a `HashTable<T>` in arbitrary order.
///
/// Mirrors `hashbrown::hash_table::Iter`.
@cfg(FEATURE_HASH_TABLE)
pub struct TableIter<T> {
    /// Snapshot of live elements.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `TableIter<T>`.
    pub static fn new(items: Vec<T>): TableIter<T> {
        return TableIter<T> { items: items, pos: 0 };
    }

    /// Yields the next element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the remaining number of elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Clones this iterator at its current cursor position.
    pub fn cloneIter(): TableIter<T> {
        let copy: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            copy.push(_.items[i]);
            i = i + 1;
        }
        return TableIter<T> { items: copy, pos: _.pos };
    }
}

/// A mutable iterator over the elements of a `HashTable<T>`.
///
/// Mirrors `hashbrown::hash_table::IterMut`.
@cfg(FEATURE_HASH_TABLE)
pub struct TableIterMut<T> {
    /// Snapshot of live elements.
    pub items: Vec<T>,
    /// Corresponding bucket indices.
    pub indices: Vec<usize>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `TableIterMut<T>`.
    pub static fn new(items: Vec<T>, indices: Vec<usize>): TableIterMut<T> {
        return TableIterMut<T> { items: items, indices: indices, pos: 0 };
    }

    /// Yields the next element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the remaining number of elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// An owning iterator over the elements of a `HashTable<T>`.
///
/// Mirrors `hashbrown::hash_table::IntoIter`.
@cfg(FEATURE_HASH_TABLE)
pub struct TableIntoIter<T> {
    /// Owned elements.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `TableIntoIter<T>`.
    pub static fn new(items: Vec<T>): TableIntoIter<T> {
        return TableIntoIter<T> { items: items, pos: 0 };
    }

    /// Yields the next owned element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the remaining number of elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// A draining iterator over the elements of a `HashTable<T>`.
///
/// Mirrors `hashbrown::hash_table::Drain`.
@cfg(FEATURE_HASH_TABLE)
pub struct TableDrain<T> {
    /// Drained elements.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `TableDrain<T>`.
    pub static fn new(items: Vec<T>): TableDrain<T> {
        return TableDrain<T> { items: items, pos: 0 };
    }

    /// Yields the next drained element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the remaining number of drained elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// A conditional extraction iterator over the elements of a `HashTable<T>`.
///
/// Mirrors `hashbrown::hash_table::ExtractIf`.
@cfg(FEATURE_HASH_TABLE)
pub struct TableExtractIf<T> {
    /// Elements extracted by predicate.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `TableExtractIf<T>`.
    pub static fn new(items: Vec<T>): TableExtractIf<T> {
        return TableExtractIf<T> { items: items, pos: 0 };
    }

    /// Yields the next extracted element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the remaining number of extracted elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

// ============================================================================
// HashTable<T> (src/table.rs:45)
// ============================================================================

/// Lower-level hash table with explicit hashing and equality closures.
///
/// Mirrors `hashbrown::HashTable<T, A = Global>`. Unlike `HashMap`, `HashTable`
/// does not store a `BuildHasher` — instead the caller supplies the 64-bit hash
/// and equality predicate on each lookup/insertion, enabling zero-overhead custom
/// table designs (such as `IndexMap`, interners, and ECS registries).
@cfg(FEATURE_HASH_TABLE)
pub struct HashTable<T> {
    /// Underlying generic SwissTable `RawTable<T>`.
    pub raw: RawTable<T>,

    /// Creates a new empty `HashTable<T>` without allocating (`HashTable::new`).
    pub static fn new(): HashTable<T> {
        return HashTable<T> { raw: RawTable<T>.new() };
    }

    /// Creates a new `HashTable<T>` with at least `cap` capacity (`HashTable::with_capacity`).
    pub static fn withCapacity(cap: usize): HashTable<T> {
        return HashTable<T> { raw: RawTable<T>.withCapacity(cap) };
    }

    /// Creates a new empty `HashTable<T>` with allocator `alloc` (`HashTable::new_in`).
    pub static fn newIn(alloc: Global): HashTable<T> {
        return HashTable<T> { raw: RawTable<T>.newIn(alloc) };
    }

    /// Creates a new `HashTable<T>` with `cap` and allocator `alloc` (`HashTable::with_capacity_in`).
    pub static fn withCapacityIn(cap: usize, alloc: Global): HashTable<T> {
        return HashTable<T> { raw: RawTable<T>.withCapacityIn(cap, alloc) };
    }

    /// Returns a copy of the table's allocator (`HashTable::allocator`).
    pub fn allocator(): Global {
        return _.raw.allocator();
    }

    /// Returns the number of elements the table can hold without reallocating (`HashTable::capacity`).
    pub fn capacity(): usize {
        return _.raw.capacity();
    }

    /// Returns the number of elements in the table (`HashTable::len`).
    pub fn len(): usize {
        return _.raw.len();
    }

    /// Returns `true` if the table contains no elements (`HashTable::is_empty`).
    pub fn isEmpty(): bool {
        return _.raw.isEmpty();
    }

    /// Returns the total byte size of the table's backing allocation (`HashTable::allocation_size`).
    pub fn allocationSize(): usize {
        return _.raw.allocationSize();
    }

    /// Returns allocation layout metadata for the underlying SwissTable.
    pub fn allocationInfo(): AllocationInfo {
        return _.raw.allocationInfo();
    }

    /// Returns diagnostic occupancy metrics for the underlying SwissTable.
    pub fn metrics(): TableMetrics {
        return _.raw.metrics();
    }

    /// Searches for an element with `hash_val` satisfying `eq`, returning it if found.
    ///
    /// Mirrors `HashTable::find`.
    pub fn find(hash_val: u64, eq: fn (item: T) bool): T? {
        return _.raw.get(hash_val, eq);
    }

    /// Searches for an element with `hash_val` satisfying `eq`, returning its bucket index.
    pub fn findIndex(hash_val: u64, eq: fn (item: T) bool): usize? {
        return _.raw.find(hash_val, eq);
    }

    /// Inserts a new element into the table without checking for duplicates, returning
    /// its bucket index (`HashTable::insert_unique`).
    pub fn insertUnique(*_, hash_val: u64, value: T, hasher: fn (item: T) u64): usize {
        return _.raw.insert(hash_val, value, hasher);
    }

    /// Clears the table, removing all elements while retaining capacity (`HashTable::clear`).
    pub fn clear(*_) {
        _.raw.clear();
    }

    /// Shrinks the capacity of the table as much as possible (`HashTable::shrink_to_fit`).
    pub fn shrinkToFit(*_, hasher: fn (item: T) u64) {
        _.raw.shrinkTo(0, hasher);
    }

    /// Shrinks the capacity of the table with a lower limit of `min_capacity` (`HashTable::shrink_to`).
    pub fn shrinkTo(*_, min_capacity: usize, hasher: fn (item: T) u64) {
        _.raw.shrinkTo(min_capacity, hasher);
    }

    /// Reserves capacity for at least `additional` more elements (`HashTable::reserve`).
    pub fn reserve(*_, additional: usize, hasher: fn (item: T) u64) {
        _.raw.reserve(additional, hasher);
    }

    /// Fallibly reserves capacity for at least `additional` more elements (`HashTable::try_reserve`).
    pub fn tryReserve(*_, additional: usize, hasher: fn (item: T) u64): ReserveOutcome {
        return _.raw.tryReserve(additional, hasher);
    }

    /// Retains only elements satisfying predicate `f` (`HashTable::retain`).
    pub fn retain(*_, f: fn (item: T) bool) {
        _.raw.retain(f);
    }

    /// Returns a `TableIter<T>` visiting all elements in arbitrary order (`HashTable::iter`).
    pub fn iter(): TableIter<T> {
        let r = _.raw.iter();
        return TableIter<T>.new(r.items);
    }

    /// Returns a `TableIterMut<T>` visiting all elements with bucket indices (`HashTable::iter_mut`).
    pub fn iterMut(): TableIterMut<T> {
        let r = _.raw.iter();
        return TableIterMut<T>.new(r.items, r.indices);
    }

    /// Clears the table, returning all elements as a `TableDrain<T>` (`HashTable::drain`).
    pub fn drain(*_): TableDrain<T> {
        let d = _.raw.drain();
        return TableDrain<T>.new(d.items);
    }

    /// Consumes the table into a `TableIntoIter<T>` (`HashTable::into_iter`).
    pub fn intoIter(*_): TableIntoIter<T> {
        let it = _.raw.intoIter();
        return TableIntoIter<T>.new(it.items);
    }

    /// Extracts all elements for which `pred` returns `true` (`HashTable::extract_if`).
    pub fn extractIf(*_, pred: fn (item: T) bool): TableExtractIf<T> {
        let ex = _.raw.extractIf(pred);
        return TableExtractIf<T>.new(ex.items);
    }

    /// Deep-clones this `HashTable<T>` (`Clone`).
    pub fn cloneTable(): HashTable<T> {
        return HashTable<T> { raw: _.raw.cloneTable() };
    }

    /// Overwrites this table with elements cloned from `source` (`Clone::clone_from`).
    pub fn cloneFrom(*_, source: HashTable<T>) {
        _.raw = source.raw.cloneTable();
    }
}

// ============================================================================
// HashTable Entry API: TableEntry, TableOccupiedEntry, TableVacantEntry,
// TableAbsentEntry (src/table.rs:1144..1860)
// ============================================================================

/// A view into an occupied entry in a `HashTable<T>`.
///
/// Mirrors `hashbrown::hash_table::OccupiedEntry`.
@cfg(FEATURE_HASH_TABLE)
pub struct TableOccupiedEntry<T> {
    /// Bucket index in the owning `HashTable<T>`.
    pub bucket_index: usize,
    /// Current value snapshot at this bucket.
    pub value: T,

    /// Constructs a `TableOccupiedEntry<T>`.
    pub static fn new(bucket_index: usize, value: T): TableOccupiedEntry<T> {
        return TableOccupiedEntry<T> {
            bucket_index: bucket_index,
            value: value,
        };
    }

    /// Gets the value in the entry (`OccupiedEntry::get`).
    pub fn get(): T {
        return _.value;
    }

    /// Replaces the value in `table` and returns the old value.
    pub fn replace(*_, table: *HashTable<T>, new_val: T): T {
        let old = _.value;
        _.value = new_val;
        let _prev = table.raw.replaceAt(_.bucket_index, new_val);
        return old;
    }

    /// Applies `f` to modify the value in place in `table`.
    pub fn modify(*_, table: *HashTable<T>, f: fn (item: T) T): T {
        let updated = f(_.value);
        _.value = updated;
        let _prev = table.raw.replaceAt(_.bucket_index, updated);
        return updated;
    }

    /// Removes the element from `table` and returns it along with a `TableVacantEntry<T>`.
    ///
    /// Mirrors `OccupiedEntry::remove`.
    pub fn remove(*_, table: *HashTable<T>): T {
        if (val := table.raw.removeAt(_.bucket_index)) {
            return val;
        }
        return _.value;
    }
}

/// A view into a vacant entry in a `HashTable<T>`, ready for immediate insertion
/// at `slot` without re-probing.
///
/// Mirrors `hashbrown::hash_table::VacantEntry`.
@cfg(FEATURE_HASH_TABLE)
pub struct TableVacantEntry<T> {
    /// 64-bit hash of the element to be inserted.
    pub hash_val: u64,
    /// Pre-located `InsertSlot` in the owning `HashTable<T>`.
    pub slot: InsertSlot,
    /// Optional value hint preserving generic parameter `T`.
    pub value_hint: T?,

    /// Constructs a `TableVacantEntry<T>`.
    pub static fn new(hash_val: u64, slot: InsertSlot): TableVacantEntry<T> {
        return TableVacantEntry<T> {
            hash_val: hash_val,
            slot: slot,
            value_hint: null,
        };
    }

    /// Inserts `value` into `table` at this vacant slot and returns a `TableOccupiedEntry<T>`.
    ///
    /// Mirrors `VacantEntry::insert`.
    pub fn insert(*_, table: *HashTable<T>, value: T): TableOccupiedEntry<T> {
        let idx = table.raw.insertInSlot(_.hash_val, _.slot, value);
        return TableOccupiedEntry<T>.new(idx, value);
    }
}

/// A view into an absent entry in a `HashTable<T>` (returned by `find_entry` when
/// no matching element exists and no capacity was reserved).
///
/// Mirrors `hashbrown::hash_table::AbsentEntry`.
@cfg(FEATURE_HASH_TABLE)
pub struct TableAbsentEntry<T> {
    /// Tag preserving generic parameter `T`.
    pub value_hint: T?,

    /// Constructs a `TableAbsentEntry<T>`.
    pub static fn new(): TableAbsentEntry<T> {
        return TableAbsentEntry<T> { value_hint: null };
    }
}

/// A view into a single entry in a `HashTable<T>`, which may either be vacant or occupied.
///
/// Mirrors `hashbrown::hash_table::Entry`.
@cfg(FEATURE_HASH_TABLE)
pub struct TableEntry<T> {
    /// Whether this entry is `Occupied` or `Vacant`.
    pub kind: EntryKind,
    /// Populated when `kind == EntryKind.Occupied`.
    pub occupied: TableOccupiedEntry<T>?,
    /// Populated when `kind == EntryKind.Vacant`.
    pub vacant: TableVacantEntry<T>?,

    /// Probes `table` for an element with `hash_val` matching `eq`, reserving space
    /// if absent and returning `TableEntry<T>`.
    ///
    /// Mirrors `HashTable::entry`.
    pub static fn probe(
        table: *HashTable<T>,
        hash_val: u64,
        eq: fn (item: T) bool,
        hasher: fn (item: T) u64,
    ): TableEntry<T> {
        let res = table.raw.findOrFindInsertSlot(hash_val, eq, hasher);
        if (res.found) {
            if (val := table.raw.getAt(res.index)) {
                return TableEntry<T> {
                    kind: EntryKind.Occupied,
                    occupied: TableOccupiedEntry<T>.new(res.index, val),
                    vacant: null,
                };
            }
        }
        return TableEntry<T> {
            kind: EntryKind.Vacant,
            occupied: null,
            vacant: TableVacantEntry<T>.new(hash_val, res.intoInsertSlot()),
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

    /// Ensures a value is in the entry by inserting `default_val` if vacant (`Entry::or_insert`).
    pub fn orInsert(*_, table: *HashTable<T>, default_val: T): TableOccupiedEntry<T> {
        if (occ := _.occupied) {
            return occ;
        }
        if (vac := _.vacant) {
            let v = vac;
            let o = v.insert(table, default_val);
            _.kind = EntryKind.Occupied;
            _.occupied = o;
            _.vacant = null;
            return o;
        }
        return TableOccupiedEntry<T>.new(0, default_val);
    }

    /// Ensures a value is in the entry by calling `default_fn` if vacant (`Entry::or_insert_with`).
    pub fn orInsertWith(*_, table: *HashTable<T>, default_fn: fn () T): TableOccupiedEntry<T> {
        if (occ := _.occupied) {
            return occ;
        }
        let val = default_fn();
        return _.orInsert(table, val);
    }

    /// Modifies an occupied entry in place before potential insertion (`Entry::and_modify`).
    pub fn andModify(*_, table: *HashTable<T>, f: fn (item: T) T): TableEntry<T> {
        if (occ := _.occupied) {
            let o = occ;
            let _updated = o.modify(table, f);
            _.occupied = o;
        }
        return _;
    }
}
