// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// `SwissHashSet<T>` (`HashSet<T>`) and Set Entry API (`SetEntry<T>`,
// `SetOccupiedEntry<T>`, `SetVacantEntry<T>`) migrated 1:1 from hashbrown 0.14.5
// (`src/set.rs`).

import { Global } from "./macros.cp";
import { AllocationInfo } from "./raw_layout.cp";
import { ReserveOutcome, TableMetrics } from "./raw_inner.cp";
import { DefaultHashBuilder } from "./hasher.cp";
import { SwissHashMap } from "./map_core.cp";
import { EntryKind } from "./map_entry.cp";
import {
    SetIter,
    SetIntoIter,
    SetDrain,
    SetExtractIf,
    Intersection,
    Difference,
    SymmetricDifference,
    Union,
} from "./set_iter.cp";

/// Compile-time feature flag: enables `HashSet` APIs.
pub const FEATURE_SET: bool = true;

// ============================================================================
// SwissHashSet<T> (HashSet<T>, src/set.rs:115)
// ============================================================================

/// A hash set implemented as a `SwissHashMap<T, u8>` where the value is a unit byte.
///
/// Mirrors `hashbrown::HashSet<T, S = DefaultHashBuilder, A = Global>`.
@cfg(FEATURE_SET)
pub struct SwissHashSet<T> {
    /// Backing SwissTable map storing elements as keys.
    pub map: SwissHashMap<T, u8>,

    /// Creates an empty `SwissHashSet<T>`.
    ///
    /// Mirrors `HashSet::new`.
    pub static fn new(
        key_hasher: fn (builder: DefaultHashBuilder, key: T) u64,
        key_eq: fn (a: T, b: T) bool,
    ): SwissHashSet<T> {
        return SwissHashSet<T> {
            map: SwissHashMap<T, u8>.new(key_hasher, key_eq),
        };
    }

    /// Creates an empty `SwissHashSet<T>` with at least `cap` capacity.
    ///
    /// Mirrors `HashSet::with_capacity`.
    pub static fn withCapacity(
        cap: usize,
        key_hasher: fn (builder: DefaultHashBuilder, key: T) u64,
        key_eq: fn (a: T, b: T) bool,
    ): SwissHashSet<T> {
        return SwissHashSet<T> {
            map: SwissHashMap<T, u8>.withCapacity(cap, key_hasher, key_eq),
        };
    }

    /// Creates an empty `SwissHashSet<T>` with allocator `alloc`.
    ///
    /// Mirrors `HashSet::new_in`.
    pub static fn newIn(
        alloc: Global,
        key_hasher: fn (builder: DefaultHashBuilder, key: T) u64,
        key_eq: fn (a: T, b: T) bool,
    ): SwissHashSet<T> {
        return SwissHashSet<T> {
            map: SwissHashMap<T, u8>.newIn(alloc, key_hasher, key_eq),
        };
    }

    /// Creates an empty `SwissHashSet<T>` with `cap` and allocator `alloc`.
    ///
    /// Mirrors `HashSet::with_capacity_in`.
    pub static fn withCapacityIn(
        cap: usize,
        alloc: Global,
        key_hasher: fn (builder: DefaultHashBuilder, key: T) u64,
        key_eq: fn (a: T, b: T) bool,
    ): SwissHashSet<T> {
        return SwissHashSet<T> {
            map: SwissHashMap<T, u8>.withCapacityIn(cap, alloc, key_hasher, key_eq),
        };
    }

    /// Creates an empty `SwissHashSet<T>` with a custom `DefaultHashBuilder`.
    ///
    /// Mirrors `HashSet::with_hasher`.
    pub static fn withHasher(
        hash_builder: DefaultHashBuilder,
        key_hasher: fn (builder: DefaultHashBuilder, key: T) u64,
        key_eq: fn (a: T, b: T) bool,
    ): SwissHashSet<T> {
        return SwissHashSet<T> {
            map: SwissHashMap<T, u8>.withHasher(hash_builder, key_hasher, key_eq),
        };
    }

    /// Creates an empty `SwissHashSet<T>` with `cap` and `hash_builder`.
    ///
    /// Mirrors `HashSet::with_capacity_and_hasher`.
    pub static fn withCapacityAndHasher(
        cap: usize,
        hash_builder: DefaultHashBuilder,
        key_hasher: fn (builder: DefaultHashBuilder, key: T) u64,
        key_eq: fn (a: T, b: T) bool,
    ): SwissHashSet<T> {
        return SwissHashSet<T> {
            map: SwissHashMap<T, u8>.withCapacityAndHasher(cap, hash_builder, key_hasher, key_eq),
        };
    }

    /// Creates an empty `SwissHashSet<T>` with `cap`, `hash_builder`, and `alloc`.
    ///
    /// Mirrors `HashSet::with_capacity_and_hasher_in`.
    pub static fn withCapacityAndHasherIn(
        cap: usize,
        hash_builder: DefaultHashBuilder,
        alloc: Global,
        key_hasher: fn (builder: DefaultHashBuilder, key: T) u64,
        key_eq: fn (a: T, b: T) bool,
    ): SwissHashSet<T> {
        return SwissHashSet<T> {
            map: SwissHashMap<T, u8>.withCapacityAndHasherIn(cap, hash_builder, alloc, key_hasher, key_eq),
        };
    }

    /// Returns a copy of the set's `DefaultHashBuilder` (`HashSet::hasher`).
    pub fn hasher(): DefaultHashBuilder {
        return _.map.hasher();
    }

    /// Returns a copy of the set's allocator (`HashSet::allocator`).
    pub fn allocator(): Global {
        return _.map.allocator();
    }

    /// Returns the number of elements the set can hold without reallocating (`HashSet::capacity`).
    pub fn capacity(): usize {
        return _.map.capacity();
    }

    /// Returns the number of elements in the set (`HashSet::len`).
    pub fn len(): usize {
        return _.map.len();
    }

    /// Returns `true` if the set contains no elements (`HashSet::is_empty`).
    pub fn isEmpty(): bool {
        return _.map.isEmpty();
    }

    /// Returns the total byte size of the backing allocation (`HashSet::allocation_size`).
    pub fn allocationSize(): usize {
        return _.map.allocationSize();
    }

    /// Returns allocation layout metadata for the underlying SwissTable.
    pub fn allocationInfo(): AllocationInfo {
        return _.map.allocationInfo();
    }

    /// Returns occupancy metrics for the underlying SwissTable.
    pub fn metrics(): TableMetrics {
        return _.map.metrics();
    }

    /// Clears the set, removing all values while keeping allocated capacity (`HashSet::clear`).
    pub fn clear(*_) {
        _.map.clear();
    }

    /// Reserves capacity for at least `additional` more elements (`HashSet::reserve`).
    pub fn reserve(*_, additional: usize) {
        _.map.reserve(additional);
    }

    /// Fallibly reserves capacity for at least `additional` more elements (`HashSet::try_reserve`).
    pub fn tryReserve(*_, additional: usize): ReserveOutcome {
        return _.map.tryReserve(additional);
    }

    /// Shrinks the capacity of the set as much as possible (`HashSet::shrink_to_fit`).
    pub fn shrinkToFit(*_) {
        _.map.shrinkToFit();
    }

    /// Shrinks the capacity of the set with a lower limit of `min_capacity` (`HashSet::shrink_to`).
    pub fn shrinkTo(*_, min_capacity: usize) {
        _.map.shrinkTo(min_capacity);
    }

    /// Returns `true` if the set contains `value` (`HashSet::contains`).
    pub fn contains(value: T): bool {
        return _.map.containsKey(value);
    }

    /// Returns the stored element equal to `value`, if any (`HashSet::get`).
    pub fn get(value: T): T? {
        if (pair := _.map.getKeyValue(value)) {
            return pair.key;
        }
        return null;
    }

    /// Inserts `value` if it is not already in the set, returning the value in the set.
    ///
    /// Mirrors `HashSet::get_or_insert`.
    pub fn getOrInsert(*_, value: T): T {
        if (existing := _.get(value)) {
            return existing;
        }
        let _inserted = _.insert(value);
        return value;
    }

    /// Inserts a value computed by `f(value)` if `value` is not already in the set.
    ///
    /// Mirrors `HashSet::get_or_insert_with`.
    pub fn getOrInsertWith(*_, value: T, f: fn (v: T) T): T {
        if (existing := _.get(value)) {
            return existing;
        }
        let created = f(value);
        let _inserted = _.insert(created);
        return created;
    }

    /// Adds a value to the set. Returns `true` if the value was newly inserted,
    /// `false` if it was already present (`HashSet::insert`).
    pub fn insert(*_, value: T): bool {
        if (old := _.map.insert(value, 0)) {
            let _o = old;
            return false;
        }
        return true;
    }

    /// Adds a value to the set assuming it is not already present.
    ///
    /// Mirrors `HashSet::insert_unique_unchecked`.
    pub fn insertUniqueUnchecked(*_, value: T): T {
        let pair = _.map.insertUniqueUnchecked(value, 0);
        return pair.key;
    }

    /// Adds `value` to the set, replacing the existing equal element if any and
    /// returning the replaced element (`HashSet::replace`).
    pub fn replace(*_, value: T): T? {
        if (old := _.take(value)) {
            let _ins = _.insert(value);
            return old;
        }
        let _ins = _.insert(value);
        return null;
    }

    /// Removes `value` from the set. Returns `true` if the value was present (`HashSet::remove`).
    pub fn remove(*_, value: T): bool {
        if (old := _.map.remove(value)) {
            let _o = old;
            return true;
        }
        return false;
    }

    /// Removes and returns the value in the set equal to `value`, if any (`HashSet::take`).
    pub fn take(*_, value: T): T? {
        if (pair := _.map.removeEntry(value)) {
            return pair.key;
        }
        return null;
    }

    /// Retains only the elements specified by predicate `f` (`HashSet::retain`).
    pub fn retain(*_, f: fn (v: T) bool) {
        let num_buckets = _.map.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.map.table.isBucketFull(i) && _.map.slots[i].occupied) {
                if (pair := _.map.slots[i].value) {
                    if (!f(pair.key)) {
                        let _removed = _.map.removeAt(i);
                    }
                }
            }
            i = i + 1;
        }
    }

    /// Returns a `SetIter<T>` visiting all elements in arbitrary order (`HashSet::iter`).
    pub fn iter(): SetIter<T> {
        let out: Vec<T> = [];
        let it = _.map.iter();
        while (true) {
            if (pair := it.next()) {
                out.push(pair.key);
            } else {
                break;
            }
        }
        return SetIter<T>.new(out);
    }

    /// Clears the set, returning all elements as a `SetDrain<T>` (`HashSet::drain`).
    pub fn drain(*_): SetDrain<T> {
        let out: Vec<T> = [];
        let dr = _.map.drain();
        while (true) {
            if (pair := dr.next()) {
                out.push(pair.key);
            } else {
                break;
            }
        }
        return SetDrain<T>.new(out);
    }

    /// Consumes the set into a `SetIntoIter<T>` (`HashSet::into_iter`).
    pub fn intoIter(*_): SetIntoIter<T> {
        let out: Vec<T> = [];
        let it = _.map.intoIter();
        while (true) {
            if (pair := it.next()) {
                out.push(pair.key);
            } else {
                break;
            }
        }
        return SetIntoIter<T>.new(out);
    }

    /// Extracts all elements for which `pred` returns `true` (`HashSet::extract_if`).
    pub fn extractIf(*_, pred: fn (v: T) bool): SetExtractIf<T> {
        let extracted: Vec<T> = [];
        let num_buckets = _.map.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.map.table.isBucketFull(i) && _.map.slots[i].occupied) {
                if (pair := _.map.slots[i].value) {
                    if (pred(pair.key)) {
                        extracted.push(pair.key);
                        let _removed = _.map.removeAt(i);
                    }
                }
            }
            i = i + 1;
        }
        return SetExtractIf<T>.new(extracted);
    }

    /// Returns `true` if `self` has no elements in common with `other` (`HashSet::is_disjoint`).
    pub fn isDisjoint(other: SwissHashSet<T>): bool {
        if (_.len() <= other.len()) {
            let it = _.iter();
            while (true) {
                if (v := it.next()) {
                    if (other.contains(v)) {
                        return false;
                    }
                } else {
                    break;
                }
            }
            return true;
        }
        let it2 = other.iter();
        while (true) {
            if (v := it2.next()) {
                if (_.contains(v)) {
                    return false;
                }
            } else {
                break;
            }
        }
        return true;
    }

    /// Returns `true` if `self` is a subset of `other` (`HashSet::is_subset`).
    pub fn isSubset(other: SwissHashSet<T>): bool {
        if (_.len() > other.len()) {
            return false;
        }
        let it = _.iter();
        while (true) {
            if (v := it.next()) {
                if (!other.contains(v)) {
                    return false;
                }
            } else {
                break;
            }
        }
        return true;
    }

    /// Returns `true` if `self` is a superset of `other` (`HashSet::is_superset`).
    pub fn isSuperset(other: SwissHashSet<T>): bool {
        return other.isSubset(_);
    }

    /// Visits the values representing the difference `self \ other` (`HashSet::difference`).
    pub fn difference(other: SwissHashSet<T>): Difference<T> {
        let out: Vec<T> = [];
        let it = _.iter();
        while (true) {
            if (v := it.next()) {
                if (!other.contains(v)) {
                    out.push(v);
                }
            } else {
                break;
            }
        }
        return Difference<T>.new(out);
    }

    /// Visits the values representing the symmetric difference `(self \ other) ∪ (other \ self)`.
    ///
    /// Mirrors `HashSet::symmetric_difference`.
    pub fn symmetricDifference(other: SwissHashSet<T>): SymmetricDifference<T> {
        let out: Vec<T> = [];
        let it1 = _.iter();
        while (true) {
            if (v := it1.next()) {
                if (!other.contains(v)) {
                    out.push(v);
                }
            } else {
                break;
            }
        }
        let it2 = other.iter();
        while (true) {
            if (v := it2.next()) {
                if (!_.contains(v)) {
                    out.push(v);
                }
            } else {
                break;
            }
        }
        return SymmetricDifference<T>.new(out);
    }

    /// Visits the values representing the intersection `self ∩ other` (`HashSet::intersection`).
    pub fn intersection(other: SwissHashSet<T>): Intersection<T> {
        let out: Vec<T> = [];
        if (_.len() <= other.len()) {
            let it = _.iter();
            while (true) {
                if (v := it.next()) {
                    if (other.contains(v)) {
                        out.push(v);
                    }
                } else {
                    break;
                }
            }
        } else {
            let it2 = other.iter();
            while (true) {
                if (v := it2.next()) {
                    if (_.contains(v)) {
                        out.push(v);
                    }
                } else {
                    break;
                }
            }
        }
        return Intersection<T>.new(out);
    }

    /// Visits the values representing the union `self ∪ other` (`HashSet::union`).
    pub fn unionSet(other: SwissHashSet<T>): Union<T> {
        let out: Vec<T> = [];
        let it1 = _.iter();
        while (true) {
            if (v := it1.next()) {
                out.push(v);
            } else {
                break;
            }
        }
        let it2 = other.iter();
        while (true) {
            if (v := it2.next()) {
                if (!_.contains(v)) {
                    out.push(v);
                }
            } else {
                break;
            }
        }
        return Union<T>.new(out);
    }

    /// Returns a new `SwissHashSet<T>` containing the union `self | other` (`BitOr`).
    pub fn bitOr(other: SwissHashSet<T>): SwissHashSet<T> {
        let res = SwissHashSet<T>.withCapacityAndHasherIn(
            _.len() + other.len(),
            _.hasher(),
            _.allocator(),
            _.map.key_hasher,
            _.map.key_eq,
        );
        let u = _.unionSet(other);
        while (true) {
            if (v := u.next()) {
                let _ins = res.insert(v);
            } else {
                break;
            }
        }
        return res;
    }

    /// Returns a new `SwissHashSet<T>` containing the intersection `self & other` (`BitAnd`).
    pub fn bitAnd(other: SwissHashSet<T>): SwissHashSet<T> {
        let res = SwissHashSet<T>.withCapacityAndHasherIn(
            0,
            _.hasher(),
            _.allocator(),
            _.map.key_hasher,
            _.map.key_eq,
        );
        let inter = _.intersection(other);
        while (true) {
            if (v := inter.next()) {
                let _ins = res.insert(v);
            } else {
                break;
            }
        }
        return res;
    }

    /// Returns a new `SwissHashSet<T>` containing the symmetric difference `self ^ other` (`BitXor`).
    pub fn bitXor(other: SwissHashSet<T>): SwissHashSet<T> {
        let res = SwissHashSet<T>.withCapacityAndHasherIn(
            0,
            _.hasher(),
            _.allocator(),
            _.map.key_hasher,
            _.map.key_eq,
        );
        let sym = _.symmetricDifference(other);
        while (true) {
            if (v := sym.next()) {
                let _ins = res.insert(v);
            } else {
                break;
            }
        }
        return res;
    }

    /// Returns a new `SwissHashSet<T>` containing the difference `self - other` (`Sub`).
    pub fn sub(other: SwissHashSet<T>): SwissHashSet<T> {
        let res = SwissHashSet<T>.withCapacityAndHasherIn(
            0,
            _.hasher(),
            _.allocator(),
            _.map.key_hasher,
            _.map.key_eq,
        );
        let diff = _.difference(other);
        while (true) {
            if (v := diff.next()) {
                let _ins = res.insert(v);
            } else {
                break;
            }
        }
        return res;
    }

    /// Deep-clones this `SwissHashSet<T>` (`Clone`).
    pub fn cloneSet(): SwissHashSet<T> {
        return SwissHashSet<T> { map: _.map.cloneMap() };
    }

    /// Overwrites this set with elements cloned from `source` (`Clone::clone_from`).
    pub fn cloneFrom(*_, source: SwissHashSet<T>) {
        _.map.cloneFrom(source.map);
    }

    /// Checks set equality (`PartialEq`).
    pub fn eqSet(other: SwissHashSet<T>): bool {
        if (_.len() != other.len()) {
            return false;
        }
        return _.isSubset(other);
    }

    /// Inserts all elements from `values` into the set (`Extend`).
    pub fn extendFromSlice(*_, values: []T) {
        _.reserve(values.len);
        let i: usize = 0;
        while (i < values.len) {
            let _ins = _.insert(values[i]);
            i = i + 1;
        }
    }
}

// ============================================================================
// Set Entry API: SetEntry, SetOccupiedEntry, SetVacantEntry (src/set.rs:2101)
// ============================================================================

/// A view into an occupied entry in a `SwissHashSet<T>`.
///
/// Mirrors `hashbrown::hash_set::OccupiedEntry`.
@cfg(FEATURE_SET)
pub struct SetOccupiedEntry<T> {
    /// Cached 64-bit hash of the element.
    pub hash_val: u64,
    /// Bucket index in the backing map.
    pub bucket_index: usize,
    /// Stored element value.
    pub value: T,

    /// Creates a new `SetOccupiedEntry<T>`.
    pub static fn new(hash_val: u64, bucket_index: usize, value: T): SetOccupiedEntry<T> {
        return SetOccupiedEntry<T> {
            hash_val: hash_val,
            bucket_index: bucket_index,
            value: value,
        };
    }

    /// Gets the value in the entry (`OccupiedEntry::get`).
    pub fn get(): T {
        return _.value;
    }

    /// Removes and returns the value from `set` (`OccupiedEntry::remove`).
    pub fn remove(*_, set: *SwissHashSet<T>): T {
        if (pair := set.map.removeAt(_.bucket_index)) {
            return pair.key;
        }
        return _.value;
    }
}

/// A view into a vacant entry in a `SwissHashSet<T>`.
///
/// Mirrors `hashbrown::hash_set::VacantEntry`.
@cfg(FEATURE_SET)
pub struct SetVacantEntry<T> {
    /// Cached 64-bit hash of the element.
    pub hash_val: u64,
    /// Element to be inserted.
    pub value: T,

    /// Creates a new `SetVacantEntry<T>`.
    pub static fn new(hash_val: u64, value: T): SetVacantEntry<T> {
        return SetVacantEntry<T> {
            hash_val: hash_val,
            value: value,
        };
    }

    /// Gets the value that would be inserted (`VacantEntry::get`).
    pub fn get(): T {
        return _.value;
    }

    /// Takes ownership of the value (`VacantEntry::into_value`).
    pub fn intoValue(): T {
        return _.value;
    }

    /// Inserts the value into `set` (`VacantEntry::insert`).
    pub fn insert(*_, set: *SwissHashSet<T>): SetOccupiedEntry<T> {
        let _ins = set.insert(_.value);
        let idx: usize = set.map.findBucketWithHash(_.hash_val, _.value) ?? 0;
        return SetOccupiedEntry<T>.new(_.hash_val, idx, _.value);
    }
}

/// A view into a single entry in a `SwissHashSet<T>`, which may either be vacant or occupied.
///
/// Mirrors `hashbrown::hash_set::Entry`.
@cfg(FEATURE_SET)
pub struct SetEntry<T> {
    /// Whether this entry is `Occupied` or `Vacant`.
    pub kind: EntryKind,
    /// Populated when `kind == EntryKind.Occupied`.
    pub occupied: SetOccupiedEntry<T>?,
    /// Populated when `kind == EntryKind.Vacant`.
    pub vacant: SetVacantEntry<T>?,

    /// Probes `set` for `value` and returns a `SetEntry<T>` (`HashSet::entry`).
    pub static fn probe(set: *SwissHashSet<T>, value: T): SetEntry<T> {
        let h = set.map.hashKey(value);
        if (idx := set.map.findBucketWithHash(h, value)) {
            if (pair := set.map.getPairAt(idx)) {
                return SetEntry<T> {
                    kind: EntryKind.Occupied,
                    occupied: SetOccupiedEntry<T>.new(h, idx, pair.key),
                    vacant: null,
                };
            }
        }
        return SetEntry<T> {
            kind: EntryKind.Vacant,
            occupied: null,
            vacant: SetVacantEntry<T>.new(h, value),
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

    /// Gets the element value of this entry (`Entry::get`).
    pub fn get(): T? {
        if (occ := _.occupied) {
            return occ.value;
        }
        if (vac := _.vacant) {
            return vac.value;
        }
        return null;
    }

    /// Inserts the entry's value into `set` if vacant (`Entry::or_insert`).
    pub fn orInsert(*_, set: *SwissHashSet<T>): SetOccupiedEntry<T> {
        if (occ := _.occupied) {
            return occ;
        }
        if (vac := _.vacant) {
            let v = vac;
            let o = v.insert(set);
            _.kind = EntryKind.Occupied;
            _.occupied = o;
            _.vacant = null;
            return o;
        }
        return SetOccupiedEntry<T>.new(0, 0, undefined);
    }

    /// Sets the value of the entry in `set`, replacing if occupied (`Entry::insert`).
    pub fn insert(*_, set: *SwissHashSet<T>): SetOccupiedEntry<T> {
        if (occ := _.occupied) {
            return occ;
        }
        return _.orInsert(set);
    }
}
