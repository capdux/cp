// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Ergonomic zero-closure specialized SwissTable `HashMap` wrappers for standard
// CP key types (`HashMapU64V<V>`, `HashMapI64V<V>`, `HashMapUsizeV<V>`,
// `HashMapStrV<V>`) built directly on `SwissHashMap<K, V>` and `DefaultHashBuilder`.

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
import {
    MapEntryPair,
    TryInsertResult,
    MapIter,
    MapIterMut,
    MapIntoIter,
    Keys,
    IntoKeys,
    Values,
    ValuesMut,
    IntoValues,
    MapDrain,
    MapExtractIf,
} from "./map_iter.cp";
import { SwissHashMap } from "./map_core.cp";
import { Entry, EntryRef } from "./map_entry.cp";
import { RawEntryBuilder, RawEntryBuilderMut } from "./map_raw_entry.cp";

/// Compile-time feature flag: enables ergonomic typed `HashMap` wrappers.
pub const FEATURE_SPECIALIZED_MAPS: bool = true;

/// Built-in equality helper for `u64` keys.
pub fn eqU64(a: u64, b: u64): bool {
    return a == b;
}

/// Built-in equality helper for `i64` keys.
pub fn eqI64(a: i64, b: i64): bool {
    return a == b;
}

/// Built-in equality helper for `usize` keys.
pub fn eqUsize(a: usize, b: usize): bool {
    return a == b;
}

/// Built-in equality helper for `string` keys.
pub fn eqStr(a: string, b: string): bool {
    return a == b;
}

// ============================================================================
// HashMapU64V<V> — Zero-Closure SwissTable Map for u64 Keys
// ============================================================================

/// Ergonomic SwissTable `HashMap<u64, V>` requiring no manual hasher/equality callbacks.
@cfg(FEATURE_SPECIALIZED_MAPS)
pub struct HashMapU64V<V> {
    /// Backing generic `SwissHashMap<u64, V>`.
    pub inner: SwissHashMap<u64, V>,

    /// Creates an empty `HashMapU64V<V>`.
    pub static fn new(): HashMapU64V<V> {
        return HashMapU64V<V> {
            inner: SwissHashMap<u64, V>.new(makeHashU64, eqU64),
        };
    }

    /// Creates an empty `HashMapU64V<V>` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashMapU64V<V> {
        return HashMapU64V<V> {
            inner: SwissHashMap<u64, V>.withCapacity(cap, makeHashU64, eqU64),
        };
    }

    /// Creates an empty `HashMapU64V<V>` with a custom `DefaultHashBuilder`.
    pub static fn withHasher(builder: DefaultHashBuilder): HashMapU64V<V> {
        return HashMapU64V<V> {
            inner: SwissHashMap<u64, V>.withHasher(builder, makeHashU64, eqU64),
        };
    }

    /// Creates an empty `HashMapU64V<V>` with `cap` and `builder`.
    pub static fn withCapacityAndHasher(cap: usize, builder: DefaultHashBuilder): HashMapU64V<V> {
        return HashMapU64V<V> {
            inner: SwissHashMap<u64, V>.withCapacityAndHasher(cap, builder, makeHashU64, eqU64),
        };
    }

    /// Constructs a `HashMapU64V<V>` from parallel key and value slices.
    pub static fn fromSlices(keys_in: []u64, vals_in: []V): HashMapU64V<V> {
        let n = if (keys_in.len < vals_in.len) { keys_in.len } else { vals_in.len };
        let m = HashMapU64V<V>.withCapacity(n);
        let i: usize = 0;
        while (i < n) {
            let _old = m.insert(keys_in[i], vals_in[i]);
            i = i + 1;
        }
        return m;
    }

    /// Returns the number of elements in the map.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the number of elements the map can hold without reallocating.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if the map contains no elements.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns the hash builder.
    pub fn hasher(): DefaultHashBuilder { return _.inner.hasher(); }
    /// Returns the allocator.
    pub fn allocator(): Global { return _.inner.allocator(); }
    /// Returns total backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Returns allocation layout metadata.
    pub fn allocationInfo(): AllocationInfo { return _.inner.allocationInfo(); }
    /// Returns occupancy metrics.
    pub fn metrics(): TableMetrics { return _.inner.metrics(); }

    /// Clears the map while retaining allocated capacity.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity for at least `additional` more elements.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional); }
    /// Fallibly reserves capacity for at least `additional` more elements.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome { return _.inner.tryReserve(additional); }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(); }
    /// Shrinks capacity with lower limit `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap); }

    /// Returns `true` if `key` is present.
    pub fn containsKey(key: u64): bool { return _.inner.containsKey(key); }
    /// Returns the value for `key`, or `null`.
    pub fn get(key: u64): V? { return _.inner.get(key); }
    /// Returns the `MapEntryPair<u64, V>` for `key`, or `null`.
    pub fn getKeyValue(key: u64): MapEntryPair<u64, V>? { return _.inner.getKeyValue(key); }
    /// Looks up multiple keys at once.
    pub fn getMany(keys_in: []u64): Vec<V?> { return _.inner.getMany(keys_in); }

    /// Inserts `(key, value)`, returning the previous value if replaced.
    pub fn insert(*_, key: u64, value: V): V? { return _.inner.insert(key, value); }
    /// Inserts `(key, value)` assuming `key` is not already present.
    pub fn insertUniqueUnchecked(*_, key: u64, value: V): MapEntryPair<u64, V> {
        return _.inner.insertUniqueUnchecked(key, value);
    }
    /// Tries to insert `(key, value)`, failing with `OccupiedError` if present.
    pub fn tryInsert(*_, key: u64, value: V): TryInsertResult<u64, V> {
        return _.inner.tryInsert(key, value);
    }
    /// Removes `key`, returning its previous value if present.
    pub fn remove(*_, key: u64): V? { return _.inner.remove(key); }
    /// Removes `key`, returning its `MapEntryPair<u64, V>` if present.
    pub fn removeEntry(*_, key: u64): MapEntryPair<u64, V>? { return _.inner.removeEntry(key); }
    /// Retains only entries satisfying `f(key, value)`.
    pub fn retain(*_, f: fn (key: u64, value: V) bool) { _.inner.retain(f); }

    /// Returns an `Entry<u64, V>` for `key`.
    pub fn entry(*_, key: u64): Entry<u64, V> { return Entry<u64, V>.probe(&_.inner, key); }
    /// Returns an `EntryRef<u64, V>` for `key`.
    pub fn entryRef(*_, key: u64): EntryRef<u64, V> { return EntryRef<u64, V>.probe(&_.inner, key); }
    /// Returns an immutable `RawEntryBuilder<u64, V>`.
    pub fn rawEntry(): RawEntryBuilder<u64, V> { return RawEntryBuilder<u64, V>.new(); }
    /// Returns a mutable `RawEntryBuilderMut<u64, V>`.
    pub fn rawEntryMut(): RawEntryBuilderMut<u64, V> { return RawEntryBuilderMut<u64, V>.new(); }

    /// Returns an iterator over all entries.
    pub fn iter(): MapIter<u64, V> { return _.inner.iter(); }
    /// Returns a mutable iterator over all entries.
    pub fn iterMut(): MapIterMut<u64, V> { return _.inner.iterMut(); }
    /// Returns an iterator over all keys.
    pub fn keys(): Keys<u64, V> { return _.inner.keys(); }
    /// Returns an iterator over all values.
    pub fn values(): Values<u64, V> { return _.inner.values(); }
    /// Returns a mutable iterator over all values.
    pub fn valuesMut(): ValuesMut<u64, V> { return _.inner.valuesMut(); }
    /// Drains all entries while retaining capacity.
    pub fn drain(*_): MapDrain<u64, V> { return _.inner.drain(); }
    /// Consumes the map into an owning iterator.
    pub fn intoIter(*_): MapIntoIter<u64, V> { return _.inner.intoIter(); }
    /// Consumes the map into an owning key iterator.
    pub fn intoKeys(*_): IntoKeys<u64, V> { return _.inner.intoKeys(); }
    /// Consumes the map into an owning value iterator.
    pub fn intoValues(*_): IntoValues<u64, V> { return _.inner.intoValues(); }
    /// Extracts entries matching `pred`.
    pub fn extractIf(*_, pred: fn (key: u64, value: V) bool): MapExtractIf<u64, V> {
        return _.inner.extractIf(pred);
    }
    /// Deep-clones this map.
    pub fn cloneMap(): HashMapU64V<V> { return HashMapU64V<V> { inner: _.inner.cloneMap() }; }
    /// Checks structural equality with `other` using `val_eq`.
    pub fn eqMap(other: HashMapU64V<V>, val_eq: fn (a: V, b: V) bool): bool {
        return _.inner.eqMap(other.inner, val_eq);
    }
}

// ============================================================================
// HashMapI64V<V> — Zero-Closure SwissTable Map for i64 Keys
// ============================================================================

/// Ergonomic SwissTable `HashMap<i64, V>` requiring no manual hasher/equality callbacks.
@cfg(FEATURE_SPECIALIZED_MAPS)
pub struct HashMapI64V<V> {
    /// Backing generic `SwissHashMap<i64, V>`.
    pub inner: SwissHashMap<i64, V>,

    /// Creates an empty `HashMapI64V<V>`.
    pub static fn new(): HashMapI64V<V> {
        return HashMapI64V<V> {
            inner: SwissHashMap<i64, V>.new(makeHashI64, eqI64),
        };
    }

    /// Creates an empty `HashMapI64V<V>` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashMapI64V<V> {
        return HashMapI64V<V> {
            inner: SwissHashMap<i64, V>.withCapacity(cap, makeHashI64, eqI64),
        };
    }

    /// Creates an empty `HashMapI64V<V>` with a custom `DefaultHashBuilder`.
    pub static fn withHasher(builder: DefaultHashBuilder): HashMapI64V<V> {
        return HashMapI64V<V> {
            inner: SwissHashMap<i64, V>.withHasher(builder, makeHashI64, eqI64),
        };
    }

    /// Constructs a `HashMapI64V<V>` from parallel key and value slices.
    pub static fn fromSlices(keys_in: []i64, vals_in: []V): HashMapI64V<V> {
        let n = if (keys_in.len < vals_in.len) { keys_in.len } else { vals_in.len };
        let m = HashMapI64V<V>.withCapacity(n);
        let i: usize = 0;
        while (i < n) {
            let _old = m.insert(keys_in[i], vals_in[i]);
            i = i + 1;
        }
        return m;
    }

    /// Returns the number of elements in the map.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the number of elements the map can hold without reallocating.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns total backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Returns occupancy metrics.
    pub fn metrics(): TableMetrics { return _.inner.metrics(); }
    /// Clears the map while retaining allocated capacity.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity for at least `additional` more elements.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional); }
    /// Fallibly reserves capacity.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome { return _.inner.tryReserve(additional); }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(); }
    /// Shrinks capacity with lower limit `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap); }

    /// Returns `true` if `key` is present.
    pub fn containsKey(key: i64): bool { return _.inner.containsKey(key); }
    /// Returns the value for `key`, or `null`.
    pub fn get(key: i64): V? { return _.inner.get(key); }
    /// Returns the `MapEntryPair<i64, V>` for `key`, or `null`.
    pub fn getKeyValue(key: i64): MapEntryPair<i64, V>? { return _.inner.getKeyValue(key); }
    /// Inserts `(key, value)`, returning the previous value if replaced.
    pub fn insert(*_, key: i64, value: V): V? { return _.inner.insert(key, value); }
    /// Tries to insert `(key, value)`.
    pub fn tryInsert(*_, key: i64, value: V): TryInsertResult<i64, V> {
        return _.inner.tryInsert(key, value);
    }
    /// Removes `key`, returning its previous value if present.
    pub fn remove(*_, key: i64): V? { return _.inner.remove(key); }
    /// Removes `key`, returning its `MapEntryPair<i64, V>` if present.
    pub fn removeEntry(*_, key: i64): MapEntryPair<i64, V>? { return _.inner.removeEntry(key); }
    /// Retains only entries satisfying `f(key, value)`.
    pub fn retain(*_, f: fn (key: i64, value: V) bool) { _.inner.retain(f); }
    /// Returns an `Entry<i64, V>` for `key`.
    pub fn entry(*_, key: i64): Entry<i64, V> { return Entry<i64, V>.probe(&_.inner, key); }
    /// Returns an iterator over all entries.
    pub fn iter(): MapIter<i64, V> { return _.inner.iter(); }
    /// Returns an iterator over all keys.
    pub fn keys(): Keys<i64, V> { return _.inner.keys(); }
    /// Returns an iterator over all values.
    pub fn values(): Values<i64, V> { return _.inner.values(); }
    /// Drains all entries while retaining capacity.
    pub fn drain(*_): MapDrain<i64, V> { return _.inner.drain(); }
    /// Extracts entries matching `pred`.
    pub fn extractIf(*_, pred: fn (key: i64, value: V) bool): MapExtractIf<i64, V> {
        return _.inner.extractIf(pred);
    }
    /// Deep-clones this map.
    pub fn cloneMap(): HashMapI64V<V> { return HashMapI64V<V> { inner: _.inner.cloneMap() }; }
    /// Checks structural equality with `other`.
    pub fn eqMap(other: HashMapI64V<V>, val_eq: fn (a: V, b: V) bool): bool {
        return _.inner.eqMap(other.inner, val_eq);
    }
}

// ============================================================================
// HashMapUsizeV<V> — Zero-Closure SwissTable Map for usize Keys
// ============================================================================

/// Ergonomic SwissTable `HashMap<usize, V>` requiring no manual hasher/equality callbacks.
@cfg(FEATURE_SPECIALIZED_MAPS)
pub struct HashMapUsizeV<V> {
    /// Backing generic `SwissHashMap<usize, V>`.
    pub inner: SwissHashMap<usize, V>,

    /// Creates an empty `HashMapUsizeV<V>`.
    pub static fn new(): HashMapUsizeV<V> {
        return HashMapUsizeV<V> {
            inner: SwissHashMap<usize, V>.new(makeHashUsize, eqUsize),
        };
    }

    /// Creates an empty `HashMapUsizeV<V>` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashMapUsizeV<V> {
        return HashMapUsizeV<V> {
            inner: SwissHashMap<usize, V>.withCapacity(cap, makeHashUsize, eqUsize),
        };
    }

    /// Creates an empty `HashMapUsizeV<V>` with a custom `DefaultHashBuilder`.
    pub static fn withHasher(builder: DefaultHashBuilder): HashMapUsizeV<V> {
        return HashMapUsizeV<V> {
            inner: SwissHashMap<usize, V>.withHasher(builder, makeHashUsize, eqUsize),
        };
    }

    /// Constructs a `HashMapUsizeV<V>` from parallel key and value slices.
    pub static fn fromSlices(keys_in: []usize, vals_in: []V): HashMapUsizeV<V> {
        let n = if (keys_in.len < vals_in.len) { keys_in.len } else { vals_in.len };
        let m = HashMapUsizeV<V>.withCapacity(n);
        let i: usize = 0;
        while (i < n) {
            let _old = m.insert(keys_in[i], vals_in[i]);
            i = i + 1;
        }
        return m;
    }

    /// Returns the number of elements in the map.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns total backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Returns occupancy metrics.
    pub fn metrics(): TableMetrics { return _.inner.metrics(); }
    /// Clears the map.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional); }
    /// Fallibly reserves capacity.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome { return _.inner.tryReserve(additional); }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(); }
    /// Shrinks capacity with lower limit `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap); }

    /// Returns `true` if `key` is present.
    pub fn containsKey(key: usize): bool { return _.inner.containsKey(key); }
    /// Returns the value for `key`, or `null`.
    pub fn get(key: usize): V? { return _.inner.get(key); }
    /// Returns the `MapEntryPair<usize, V>` for `key`, or `null`.
    pub fn getKeyValue(key: usize): MapEntryPair<usize, V>? { return _.inner.getKeyValue(key); }
    /// Inserts `(key, value)`.
    pub fn insert(*_, key: usize, value: V): V? { return _.inner.insert(key, value); }
    /// Tries to insert `(key, value)`.
    pub fn tryInsert(*_, key: usize, value: V): TryInsertResult<usize, V> {
        return _.inner.tryInsert(key, value);
    }
    /// Removes `key`.
    pub fn remove(*_, key: usize): V? { return _.inner.remove(key); }
    /// Removes `key`, returning its pair.
    pub fn removeEntry(*_, key: usize): MapEntryPair<usize, V>? { return _.inner.removeEntry(key); }
    /// Retains only entries satisfying `f`.
    pub fn retain(*_, f: fn (key: usize, value: V) bool) { _.inner.retain(f); }
    /// Returns an `Entry<usize, V>` for `key`.
    pub fn entry(*_, key: usize): Entry<usize, V> { return Entry<usize, V>.probe(&_.inner, key); }
    /// Returns an iterator over all entries.
    pub fn iter(): MapIter<usize, V> { return _.inner.iter(); }
    /// Returns an iterator over all keys.
    pub fn keys(): Keys<usize, V> { return _.inner.keys(); }
    /// Returns an iterator over all values.
    pub fn values(): Values<usize, V> { return _.inner.values(); }
    /// Drains all entries.
    pub fn drain(*_): MapDrain<usize, V> { return _.inner.drain(); }
    /// Extracts entries matching `pred`.
    pub fn extractIf(*_, pred: fn (key: usize, value: V) bool): MapExtractIf<usize, V> {
        return _.inner.extractIf(pred);
    }
    /// Deep-clones this map.
    pub fn cloneMap(): HashMapUsizeV<V> { return HashMapUsizeV<V> { inner: _.inner.cloneMap() }; }
    /// Checks structural equality with `other`.
    pub fn eqMap(other: HashMapUsizeV<V>, val_eq: fn (a: V, b: V) bool): bool {
        return _.inner.eqMap(other.inner, val_eq);
    }
}

// ============================================================================
// HashMapStrV<V> — Zero-Closure SwissTable Map for string Keys
// ============================================================================

/// Ergonomic SwissTable `HashMap<string, V>` requiring no manual hasher/equality callbacks.
@cfg(FEATURE_SPECIALIZED_MAPS)
pub struct HashMapStrV<V> {
    /// Backing generic `SwissHashMap<string, V>`.
    pub inner: SwissHashMap<string, V>,

    /// Creates an empty `HashMapStrV<V>`.
    pub static fn new(): HashMapStrV<V> {
        return HashMapStrV<V> {
            inner: SwissHashMap<string, V>.new(makeHashStr, eqStr),
        };
    }

    /// Creates an empty `HashMapStrV<V>` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashMapStrV<V> {
        return HashMapStrV<V> {
            inner: SwissHashMap<string, V>.withCapacity(cap, makeHashStr, eqStr),
        };
    }

    /// Creates an empty `HashMapStrV<V>` with a custom `DefaultHashBuilder`.
    pub static fn withHasher(builder: DefaultHashBuilder): HashMapStrV<V> {
        return HashMapStrV<V> {
            inner: SwissHashMap<string, V>.withHasher(builder, makeHashStr, eqStr),
        };
    }

    /// Constructs a `HashMapStrV<V>` from parallel key and value slices.
    pub static fn fromSlices(keys_in: []string, vals_in: []V): HashMapStrV<V> {
        let n = if (keys_in.len < vals_in.len) { keys_in.len } else { vals_in.len };
        let m = HashMapStrV<V>.withCapacity(n);
        let i: usize = 0;
        while (i < n) {
            let _old = m.insert(keys_in[i], vals_in[i]);
            i = i + 1;
        }
        return m;
    }

    /// Returns the number of elements in the map.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns total backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Returns occupancy metrics.
    pub fn metrics(): TableMetrics { return _.inner.metrics(); }
    /// Clears the map.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional); }
    /// Fallibly reserves capacity.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome { return _.inner.tryReserve(additional); }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(); }
    /// Shrinks capacity with lower limit `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap); }

    /// Returns `true` if `key` is present.
    pub fn containsKey(key: string): bool { return _.inner.containsKey(key); }
    /// Returns the value for `key`, or `null`.
    pub fn get(key: string): V? { return _.inner.get(key); }
    /// Returns the `MapEntryPair<string, V>` for `key`, or `null`.
    pub fn getKeyValue(key: string): MapEntryPair<string, V>? { return _.inner.getKeyValue(key); }
    /// Inserts `(key, value)`.
    pub fn insert(*_, key: string, value: V): V? { return _.inner.insert(key, value); }
    /// Tries to insert `(key, value)`.
    pub fn tryInsert(*_, key: string, value: V): TryInsertResult<string, V> {
        return _.inner.tryInsert(key, value);
    }
    /// Removes `key`.
    pub fn remove(*_, key: string): V? { return _.inner.remove(key); }
    /// Removes `key`, returning its pair.
    pub fn removeEntry(*_, key: string): MapEntryPair<string, V>? { return _.inner.removeEntry(key); }
    /// Retains only entries satisfying `f`.
    pub fn retain(*_, f: fn (key: string, value: V) bool) { _.inner.retain(f); }
    /// Returns an `Entry<string, V>` for `key`.
    pub fn entry(*_, key: string): Entry<string, V> { return Entry<string, V>.probe(&_.inner, key); }
    /// Returns an iterator over all entries.
    pub fn iter(): MapIter<string, V> { return _.inner.iter(); }
    /// Returns an iterator over all keys.
    pub fn keys(): Keys<string, V> { return _.inner.keys(); }
    /// Returns an iterator over all values.
    pub fn values(): Values<string, V> { return _.inner.values(); }
    /// Drains all entries.
    pub fn drain(*_): MapDrain<string, V> { return _.inner.drain(); }
    /// Extracts entries matching `pred`.
    pub fn extractIf(*_, pred: fn (key: string, value: V) bool): MapExtractIf<string, V> {
        return _.inner.extractIf(pred);
    }
    /// Deep-clones this map.
    pub fn cloneMap(): HashMapStrV<V> { return HashMapStrV<V> { inner: _.inner.cloneMap() }; }
    /// Checks structural equality with `other`.
    pub fn eqMap(other: HashMapStrV<V>, val_eq: fn (a: V, b: V) bool): bool {
        return _.inner.eqMap(other.inner, val_eq);
    }
}
