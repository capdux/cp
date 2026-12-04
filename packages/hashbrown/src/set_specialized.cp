// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Ergonomic zero-closure specialized SwissTable `HashSet` wrappers for standard
// CP element types (`HashSetU64V`, `HashSetI64V`, `HashSetUsizeV`, `HashSetStrV`)
// built directly on `SwissHashSet<T>` and `DefaultHashBuilder`.

import { Global } from "./macros.cp";
import { AllocationInfo } from "./raw_layout.cp";
import { ReserveOutcome, TableMetrics } from "./raw_inner.cp";
import {
    DefaultHashBuilder,
    makeHashU64,
    makeHashI64,
    makeHashUsize,
    makeHashStr,
} from "./hasher.cp";
import { eqU64, eqI64, eqUsize, eqStr } from "./map_specialized.cp";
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
import { SwissHashSet, SetEntry } from "./set_core.cp";

/// Compile-time feature flag: enables ergonomic typed `HashSet` wrappers.
pub const FEATURE_SPECIALIZED_SETS: bool = true;

// ============================================================================
// HashSetU64V — Zero-Closure SwissTable Set for u64 Elements
// ============================================================================

/// Ergonomic SwissTable `HashSet<u64>` requiring no manual hasher/equality callbacks.
@cfg(FEATURE_SPECIALIZED_SETS)
pub struct HashSetU64V {
    /// Backing generic `SwissHashSet<u64>`.
    pub inner: SwissHashSet<u64>,

    /// Creates an empty `HashSetU64V`.
    pub static fn new(): HashSetU64V {
        return HashSetU64V {
            inner: SwissHashSet<u64>.new(makeHashU64, eqU64),
        };
    }

    /// Creates an empty `HashSetU64V` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashSetU64V {
        return HashSetU64V {
            inner: SwissHashSet<u64>.withCapacity(cap, makeHashU64, eqU64),
        };
    }

    /// Creates an empty `HashSetU64V` with a custom `DefaultHashBuilder`.
    pub static fn withHasher(builder: DefaultHashBuilder): HashSetU64V {
        return HashSetU64V {
            inner: SwissHashSet<u64>.withHasher(builder, makeHashU64, eqU64),
        };
    }

    /// Constructs a `HashSetU64V` from a slice of `u64` values.
    pub static fn fromSlice(values: []u64): HashSetU64V {
        let s = HashSetU64V.withCapacity(values.len);
        s.extendFromSlice(values);
        return s;
    }

    /// Returns the number of elements in the set.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns the hash builder.
    pub fn hasher(): DefaultHashBuilder { return _.inner.hasher(); }
    /// Returns the allocator.
    pub fn allocator(): Global { return _.inner.allocator(); }
    /// Returns backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Returns allocation layout metadata.
    pub fn allocationInfo(): AllocationInfo { return _.inner.allocationInfo(); }
    /// Returns occupancy metrics.
    pub fn metrics(): TableMetrics { return _.inner.metrics(); }

    /// Clears the set while retaining capacity.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity for at least `additional` more elements.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional); }
    /// Fallibly reserves capacity.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome { return _.inner.tryReserve(additional); }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(); }
    /// Shrinks capacity with lower limit `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap); }

    /// Returns `true` if `value` is in the set.
    pub fn contains(value: u64): bool { return _.inner.contains(value); }
    /// Returns the stored value if present.
    pub fn get(value: u64): u64? { return _.inner.get(value); }
    /// Inserts `value` if absent and returns it.
    pub fn getOrInsert(*_, value: u64): u64 { return _.inner.getOrInsert(value); }
    /// Inserts `value`; returns `true` if newly inserted.
    pub fn insert(*_, value: u64): bool { return _.inner.insert(value); }
    /// Replaces an existing value or inserts a new one.
    pub fn replace(*_, value: u64): u64? { return _.inner.replace(value); }
    /// Removes `value`; returns `true` if present.
    pub fn remove(*_, value: u64): bool { return _.inner.remove(value); }
    /// Removes and returns `value` if present.
    pub fn take(*_, value: u64): u64? { return _.inner.take(value); }
    /// Retains only elements satisfying `f`.
    pub fn retain(*_, f: fn (v: u64) bool) { _.inner.retain(f); }
    /// Inserts all elements from `values`.
    pub fn extendFromSlice(*_, values: []u64) { _.inner.extendFromSlice(values); }

    /// Returns `true` if `self` and `other` have no elements in common.
    pub fn isDisjoint(other: HashSetU64V): bool { return _.inner.isDisjoint(other.inner); }
    /// Returns `true` if `self` is a subset of `other`.
    pub fn isSubset(other: HashSetU64V): bool { return _.inner.isSubset(other.inner); }
    /// Returns `true` if `self` is a superset of `other`.
    pub fn isSuperset(other: HashSetU64V): bool { return _.inner.isSuperset(other.inner); }
    /// Returns a `Difference<u64>` iterator (`self \ other`).
    pub fn difference(other: HashSetU64V): Difference<u64> { return _.inner.difference(other.inner); }
    /// Returns a `SymmetricDifference<u64>` iterator.
    pub fn symmetricDifference(other: HashSetU64V): SymmetricDifference<u64> {
        return _.inner.symmetricDifference(other.inner);
    }
    /// Returns an `Intersection<u64>` iterator (`self ∩ other`).
    pub fn intersection(other: HashSetU64V): Intersection<u64> { return _.inner.intersection(other.inner); }
    /// Returns a `Union<u64>` iterator (`self ∪ other`).
    pub fn unionSet(other: HashSetU64V): Union<u64> { return _.inner.unionSet(other.inner); }

    /// Returns `self | other` as a new `HashSetU64V`.
    pub fn bitOr(other: HashSetU64V): HashSetU64V { return HashSetU64V { inner: _.inner.bitOr(other.inner) }; }
    /// Returns `self & other` as a new `HashSetU64V`.
    pub fn bitAnd(other: HashSetU64V): HashSetU64V { return HashSetU64V { inner: _.inner.bitAnd(other.inner) }; }
    /// Returns `self ^ other` as a new `HashSetU64V`.
    pub fn bitXor(other: HashSetU64V): HashSetU64V { return HashSetU64V { inner: _.inner.bitXor(other.inner) }; }
    /// Returns `self - other` as a new `HashSetU64V`.
    pub fn sub(other: HashSetU64V): HashSetU64V { return HashSetU64V { inner: _.inner.sub(other.inner) }; }

    /// Returns a `SetEntry<u64>` for `value`.
    pub fn entry(*_, value: u64): SetEntry<u64> { return SetEntry<u64>.probe(&_.inner, value); }
    /// Returns an iterator over all elements.
    pub fn iter(): SetIter<u64> { return _.inner.iter(); }
    /// Drains all elements while retaining capacity.
    pub fn drain(*_): SetDrain<u64> { return _.inner.drain(); }
    /// Consumes the set into an owning iterator.
    pub fn intoIter(*_): SetIntoIter<u64> { return _.inner.intoIter(); }
    /// Extracts elements matching `pred`.
    pub fn extractIf(*_, pred: fn (v: u64) bool): SetExtractIf<u64> { return _.inner.extractIf(pred); }
    /// Deep-clones this set.
    pub fn cloneSet(): HashSetU64V { return HashSetU64V { inner: _.inner.cloneSet() }; }
    /// Checks set equality.
    pub fn eqSet(other: HashSetU64V): bool { return _.inner.eqSet(other.inner); }
}

// ============================================================================
// HashSetI64V — Zero-Closure SwissTable Set for i64 Elements
// ============================================================================

/// Ergonomic SwissTable `HashSet<i64>` requiring no manual hasher/equality callbacks.
@cfg(FEATURE_SPECIALIZED_SETS)
pub struct HashSetI64V {
    /// Backing generic `SwissHashSet<i64>`.
    pub inner: SwissHashSet<i64>,

    /// Creates an empty `HashSetI64V`.
    pub static fn new(): HashSetI64V {
        return HashSetI64V {
            inner: SwissHashSet<i64>.new(makeHashI64, eqI64),
        };
    }

    /// Creates an empty `HashSetI64V` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashSetI64V {
        return HashSetI64V {
            inner: SwissHashSet<i64>.withCapacity(cap, makeHashI64, eqI64),
        };
    }

    /// Constructs a `HashSetI64V` from a slice of `i64` values.
    pub static fn fromSlice(values: []i64): HashSetI64V {
        let s = HashSetI64V.withCapacity(values.len);
        s.extendFromSlice(values);
        return s;
    }

    /// Returns the number of elements in the set.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Clears the set.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional); }
    /// Fallibly reserves capacity.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome { return _.inner.tryReserve(additional); }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(); }
    /// Shrinks capacity with lower limit `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap); }

    /// Returns `true` if `value` is in the set.
    pub fn contains(value: i64): bool { return _.inner.contains(value); }
    /// Returns the stored value if present.
    pub fn get(value: i64): i64? { return _.inner.get(value); }
    /// Inserts `value`; returns `true` if newly inserted.
    pub fn insert(*_, value: i64): bool { return _.inner.insert(value); }
    /// Replaces an existing value or inserts a new one.
    pub fn replace(*_, value: i64): i64? { return _.inner.replace(value); }
    /// Removes `value`; returns `true` if present.
    pub fn remove(*_, value: i64): bool { return _.inner.remove(value); }
    /// Removes and returns `value` if present.
    pub fn take(*_, value: i64): i64? { return _.inner.take(value); }
    /// Retains only elements satisfying `f`.
    pub fn retain(*_, f: fn (v: i64) bool) { _.inner.retain(f); }
    /// Inserts all elements from `values`.
    pub fn extendFromSlice(*_, values: []i64) { _.inner.extendFromSlice(values); }

    /// Returns `true` if disjoint.
    pub fn isDisjoint(other: HashSetI64V): bool { return _.inner.isDisjoint(other.inner); }
    /// Returns `true` if subset.
    pub fn isSubset(other: HashSetI64V): bool { return _.inner.isSubset(other.inner); }
    /// Returns `true` if superset.
    pub fn isSuperset(other: HashSetI64V): bool { return _.inner.isSuperset(other.inner); }
    /// Returns `Difference<i64>`.
    pub fn difference(other: HashSetI64V): Difference<i64> { return _.inner.difference(other.inner); }
    /// Returns `SymmetricDifference<i64>`.
    pub fn symmetricDifference(other: HashSetI64V): SymmetricDifference<i64> {
        return _.inner.symmetricDifference(other.inner);
    }
    /// Returns `Intersection<i64>`.
    pub fn intersection(other: HashSetI64V): Intersection<i64> { return _.inner.intersection(other.inner); }
    /// Returns `Union<i64>`.
    pub fn unionSet(other: HashSetI64V): Union<i64> { return _.inner.unionSet(other.inner); }
    /// Returns `self | other`.
    pub fn bitOr(other: HashSetI64V): HashSetI64V { return HashSetI64V { inner: _.inner.bitOr(other.inner) }; }
    /// Returns `self & other`.
    pub fn bitAnd(other: HashSetI64V): HashSetI64V { return HashSetI64V { inner: _.inner.bitAnd(other.inner) }; }
    /// Returns `self ^ other`.
    pub fn bitXor(other: HashSetI64V): HashSetI64V { return HashSetI64V { inner: _.inner.bitXor(other.inner) }; }
    /// Returns `self - other`.
    pub fn sub(other: HashSetI64V): HashSetI64V { return HashSetI64V { inner: _.inner.sub(other.inner) }; }

    /// Returns an iterator over all elements.
    pub fn iter(): SetIter<i64> { return _.inner.iter(); }
    /// Drains all elements.
    pub fn drain(*_): SetDrain<i64> { return _.inner.drain(); }
    /// Extracts elements matching `pred`.
    pub fn extractIf(*_, pred: fn (v: i64) bool): SetExtractIf<i64> { return _.inner.extractIf(pred); }
    /// Deep-clones this set.
    pub fn cloneSet(): HashSetI64V { return HashSetI64V { inner: _.inner.cloneSet() }; }
    /// Checks set equality.
    pub fn eqSet(other: HashSetI64V): bool { return _.inner.eqSet(other.inner); }
}

// ============================================================================
// HashSetUsizeV — Zero-Closure SwissTable Set for usize Elements
// ============================================================================

/// Ergonomic SwissTable `HashSet<usize>` requiring no manual hasher/equality callbacks.
@cfg(FEATURE_SPECIALIZED_SETS)
pub struct HashSetUsizeV {
    /// Backing generic `SwissHashSet<usize>`.
    pub inner: SwissHashSet<usize>,

    /// Creates an empty `HashSetUsizeV`.
    pub static fn new(): HashSetUsizeV {
        return HashSetUsizeV {
            inner: SwissHashSet<usize>.new(makeHashUsize, eqUsize),
        };
    }

    /// Creates an empty `HashSetUsizeV` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashSetUsizeV {
        return HashSetUsizeV {
            inner: SwissHashSet<usize>.withCapacity(cap, makeHashUsize, eqUsize),
        };
    }

    /// Constructs a `HashSetUsizeV` from a slice of `usize` values.
    pub static fn fromSlice(values: []usize): HashSetUsizeV {
        let s = HashSetUsizeV.withCapacity(values.len);
        s.extendFromSlice(values);
        return s;
    }

    /// Returns the number of elements in the set.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Clears the set.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional); }
    /// Fallibly reserves capacity.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome { return _.inner.tryReserve(additional); }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(); }
    /// Shrinks capacity with lower limit `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap); }

    /// Returns `true` if `value` is in the set.
    pub fn contains(value: usize): bool { return _.inner.contains(value); }
    /// Returns the stored value if present.
    pub fn get(value: usize): usize? { return _.inner.get(value); }
    /// Inserts `value`; returns `true` if newly inserted.
    pub fn insert(*_, value: usize): bool { return _.inner.insert(value); }
    /// Replaces an existing value or inserts a new one.
    pub fn replace(*_, value: usize): usize? { return _.inner.replace(value); }
    /// Removes `value`; returns `true` if present.
    pub fn remove(*_, value: usize): bool { return _.inner.remove(value); }
    /// Removes and returns `value` if present.
    pub fn take(*_, value: usize): usize? { return _.inner.take(value); }
    /// Retains only elements satisfying `f`.
    pub fn retain(*_, f: fn (v: usize) bool) { _.inner.retain(f); }
    /// Inserts all elements from `values`.
    pub fn extendFromSlice(*_, values: []usize) { _.inner.extendFromSlice(values); }

    /// Returns `true` if disjoint.
    pub fn isDisjoint(other: HashSetUsizeV): bool { return _.inner.isDisjoint(other.inner); }
    /// Returns `true` if subset.
    pub fn isSubset(other: HashSetUsizeV): bool { return _.inner.isSubset(other.inner); }
    /// Returns `true` if superset.
    pub fn isSuperset(other: HashSetUsizeV): bool { return _.inner.isSuperset(other.inner); }
    /// Returns `Difference<usize>`.
    pub fn difference(other: HashSetUsizeV): Difference<usize> { return _.inner.difference(other.inner); }
    /// Returns `SymmetricDifference<usize>`.
    pub fn symmetricDifference(other: HashSetUsizeV): SymmetricDifference<usize> {
        return _.inner.symmetricDifference(other.inner);
    }
    /// Returns `Intersection<usize>`.
    pub fn intersection(other: HashSetUsizeV): Intersection<usize> { return _.inner.intersection(other.inner); }
    /// Returns `Union<usize>`.
    pub fn unionSet(other: HashSetUsizeV): Union<usize> { return _.inner.unionSet(other.inner); }
    /// Returns `self | other`.
    pub fn bitOr(other: HashSetUsizeV): HashSetUsizeV { return HashSetUsizeV { inner: _.inner.bitOr(other.inner) }; }
    /// Returns `self & other`.
    pub fn bitAnd(other: HashSetUsizeV): HashSetUsizeV { return HashSetUsizeV { inner: _.inner.bitAnd(other.inner) }; }
    /// Returns `self ^ other`.
    pub fn bitXor(other: HashSetUsizeV): HashSetUsizeV { return HashSetUsizeV { inner: _.inner.bitXor(other.inner) }; }
    /// Returns `self - other`.
    pub fn sub(other: HashSetUsizeV): HashSetUsizeV { return HashSetUsizeV { inner: _.inner.sub(other.inner) }; }

    /// Returns an iterator over all elements.
    pub fn iter(): SetIter<usize> { return _.inner.iter(); }
    /// Drains all elements.
    pub fn drain(*_): SetDrain<usize> { return _.inner.drain(); }
    /// Extracts elements matching `pred`.
    pub fn extractIf(*_, pred: fn (v: usize) bool): SetExtractIf<usize> { return _.inner.extractIf(pred); }
    /// Deep-clones this set.
    pub fn cloneSet(): HashSetUsizeV { return HashSetUsizeV { inner: _.inner.cloneSet() }; }
    /// Checks set equality.
    pub fn eqSet(other: HashSetUsizeV): bool { return _.inner.eqSet(other.inner); }
}

// ============================================================================
// HashSetStrV — Zero-Closure SwissTable Set for string Elements
// ============================================================================

/// Ergonomic SwissTable `HashSet<string>` requiring no manual hasher/equality callbacks.
@cfg(FEATURE_SPECIALIZED_SETS)
pub struct HashSetStrV {
    /// Backing generic `SwissHashSet<string>`.
    pub inner: SwissHashSet<string>,

    /// Creates an empty `HashSetStrV`.
    pub static fn new(): HashSetStrV {
        return HashSetStrV {
            inner: SwissHashSet<string>.new(makeHashStr, eqStr),
        };
    }

    /// Creates an empty `HashSetStrV` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashSetStrV {
        return HashSetStrV {
            inner: SwissHashSet<string>.withCapacity(cap, makeHashStr, eqStr),
        };
    }

    /// Constructs a `HashSetStrV` from a slice of `string` values.
    pub static fn fromSlice(values: []string): HashSetStrV {
        let s = HashSetStrV.withCapacity(values.len);
        s.extendFromSlice(values);
        return s;
    }

    /// Returns the number of elements in the set.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Clears the set.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional); }
    /// Fallibly reserves capacity.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome { return _.inner.tryReserve(additional); }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(); }
    /// Shrinks capacity with lower limit `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap); }

    /// Returns `true` if `value` is in the set.
    pub fn contains(value: string): bool { return _.inner.contains(value); }
    /// Returns the stored value if present.
    pub fn get(value: string): string? { return _.inner.get(value); }
    /// Inserts `value`; returns `true` if newly inserted.
    pub fn insert(*_, value: string): bool { return _.inner.insert(value); }
    /// Replaces an existing value or inserts a new one.
    pub fn replace(*_, value: string): string? { return _.inner.replace(value); }
    /// Removes `value`; returns `true` if present.
    pub fn remove(*_, value: string): bool { return _.inner.remove(value); }
    /// Removes and returns `value` if present.
    pub fn take(*_, value: string): string? { return _.inner.take(value); }
    /// Retains only elements satisfying `f`.
    pub fn retain(*_, f: fn (v: string) bool) { _.inner.retain(f); }
    /// Inserts all elements from `values`.
    pub fn extendFromSlice(*_, values: []string) { _.inner.extendFromSlice(values); }

    /// Returns `true` if disjoint.
    pub fn isDisjoint(other: HashSetStrV): bool { return _.inner.isDisjoint(other.inner); }
    /// Returns `true` if subset.
    pub fn isSubset(other: HashSetStrV): bool { return _.inner.isSubset(other.inner); }
    /// Returns `true` if superset.
    pub fn isSuperset(other: HashSetStrV): bool { return _.inner.isSuperset(other.inner); }
    /// Returns `Difference<string>`.
    pub fn difference(other: HashSetStrV): Difference<string> { return _.inner.difference(other.inner); }
    /// Returns `SymmetricDifference<string>`.
    pub fn symmetricDifference(other: HashSetStrV): SymmetricDifference<string> {
        return _.inner.symmetricDifference(other.inner);
    }
    /// Returns `Intersection<string>`.
    pub fn intersection(other: HashSetStrV): Intersection<string> { return _.inner.intersection(other.inner); }
    /// Returns `Union<string>`.
    pub fn unionSet(other: HashSetStrV): Union<string> { return _.inner.unionSet(other.inner); }
    /// Returns `self | other`.
    pub fn bitOr(other: HashSetStrV): HashSetStrV { return HashSetStrV { inner: _.inner.bitOr(other.inner) }; }
    /// Returns `self & other`.
    pub fn bitAnd(other: HashSetStrV): HashSetStrV { return HashSetStrV { inner: _.inner.bitAnd(other.inner) }; }
    /// Returns `self ^ other`.
    pub fn bitXor(other: HashSetStrV): HashSetStrV { return HashSetStrV { inner: _.inner.bitXor(other.inner) }; }
    /// Returns `self - other`.
    pub fn sub(other: HashSetStrV): HashSetStrV { return HashSetStrV { inner: _.inner.sub(other.inner) }; }

    /// Returns an iterator over all elements.
    pub fn iter(): SetIter<string> { return _.inner.iter(); }
    /// Drains all elements.
    pub fn drain(*_): SetDrain<string> { return _.inner.drain(); }
    /// Extracts elements matching `pred`.
    pub fn extractIf(*_, pred: fn (v: string) bool): SetExtractIf<string> { return _.inner.extractIf(pred); }
    /// Deep-clones this set.
    pub fn cloneSet(): HashSetStrV { return HashSetStrV { inner: _.inner.cloneSet() }; }
    /// Checks set equality.
    pub fn eqSet(other: HashSetStrV): bool { return _.inner.eqSet(other.inner); }
}
