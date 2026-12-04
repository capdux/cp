// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// High-level multi-key lookup, batch algebra, frequency counting, deduplication,
// and debug/diagnostic utilities for `HashMap` and `HashSet` migrated from
// hashbrown 0.14.5 (`src/map.rs` and `src/set.rs`).

import { MapEntryPair } from "./map_iter.cp";
import { HashMapU64V, HashMapI64V, HashMapUsizeV, HashMapStrV } from "./map_specialized.cp";
import { HashSetU64V, HashSetI64V, HashSetUsizeV, HashSetStrV } from "./set_specialized.cp";
import { RawTableInspector, ProbeChainStats } from "./raw_probing.cp";

/// Compile-time feature flag: enables multi-key & batch map/set operations.
pub const FEATURE_MAP_OPS: bool = true;

// ============================================================================
// Disjoint Multi-Key Lookup (`get_many_mut` / `get_many_key_value_mut` parity)
// ============================================================================

/// Error returned by disjoint multi-key lookup operations when requested keys
/// contain duplicates (`HashMap::get_many_mut` overlap check).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GetManyMutError {
    /// No error; all requested keys were distinct.
    None,
    /// Two or more requested keys were identical (overlapping mutable borrow).
    OverlappingKeys,
}

/// Result of a disjoint multi-key lookup over `HashMapU64V<V>`.
@cfg(FEATURE_MAP_OPS)
pub struct GetManyResult<V> {
    /// `true` if all requested keys were distinct (no duplicates).
    pub ok: bool,
    /// Error status (`OverlappingKeys` if duplicate keys were supplied).
    pub err: GetManyMutError,
    /// Values corresponding 1-to-1 to the requested keys (`null` for absent keys).
    pub values: Vec<V?>,

    /// Constructs a successful `GetManyResult<V>`.
    pub static fn success(values: Vec<V?>): GetManyResult<V> {
        return GetManyResult<V> {
            ok: true,
            err: GetManyMutError.None,
            values: values,
        };
    }

    /// Constructs an overlap-error `GetManyResult<V>`.
    pub static fn overlapError(): GetManyResult<V> {
        return GetManyResult<V> {
            ok: false,
            err: GetManyMutError.OverlappingKeys,
            values: [],
        };
    }
}

/// Result of a disjoint multi-key pair lookup (`get_many_key_value_mut`).
@cfg(FEATURE_MAP_OPS)
pub struct GetManyPairsResult<K, V> {
    /// `true` if all requested keys were distinct.
    pub ok: bool,
    /// Error status.
    pub err: GetManyMutError,
    /// Key-value pairs corresponding 1-to-1 to requested keys.
    pub pairs: Vec<MapEntryPair<K, V>?>,

    /// Constructs a successful `GetManyPairsResult<K, V>`.
    pub static fn success(pairs: Vec<MapEntryPair<K, V>?>): GetManyPairsResult<K, V> {
        return GetManyPairsResult<K, V> {
            ok: true,
            err: GetManyMutError.None,
            pairs: pairs,
        };
    }

    /// Constructs an overlap-error `GetManyPairsResult<K, V>`.
    pub static fn overlapError(): GetManyPairsResult<K, V> {
        return GetManyPairsResult<K, V> {
            ok: false,
            err: GetManyMutError.OverlappingKeys,
            pairs: [],
        };
    }
}

/// Checks whether a slice of `u64` keys contains any duplicate keys.
pub fn hasDuplicateU64Keys(keys_in: []u64): bool {
    let i: usize = 0;
    while (i < keys_in.len) {
        let j = i + 1;
        while (j < keys_in.len) {
            if (keys_in[i] == keys_in[j]) {
                return true;
            }
            j = j + 1;
        }
        i = i + 1;
    }
    return false;
}

/// Checks whether a slice of `string` keys contains any duplicate keys.
pub fn hasDuplicateStrKeys(keys_in: []string): bool {
    let i: usize = 0;
    while (i < keys_in.len) {
        let j = i + 1;
        while (j < keys_in.len) {
            if (keys_in[i] == keys_in[j]) {
                return true;
            }
            j = j + 1;
        }
        i = i + 1;
    }
    return false;
}

/// Disjoint multi-key lookup on `HashMapU64V<i64>`, returning `OverlappingKeys`
/// if any two keys in `keys_in` are equal (`HashMap::get_many_mut`).
@cfg(FEATURE_MAP_OPS)
pub fn getManyMutU64I64(map: HashMapU64V<i64>, keys_in: []u64): GetManyResult<i64> {
    if (hasDuplicateU64Keys(keys_in)) {
        return GetManyResult<i64>.overlapError();
    }
    return GetManyResult<i64>.success(map.getMany(keys_in));
}

/// Disjoint multi-key pair lookup on `HashMapU64V<i64>` (`HashMap::get_many_key_value_mut`).
@cfg(FEATURE_MAP_OPS)
pub fn getManyKeyValueMutU64I64(map: HashMapU64V<i64>, keys_in: []u64): GetManyPairsResult<u64, i64> {
    if (hasDuplicateU64Keys(keys_in)) {
        return GetManyPairsResult<u64, i64>.overlapError();
    }
    return GetManyPairsResult<u64, i64>.success(map.inner.getManyKeyValue(keys_in));
}

/// Unchecked multi-key lookup on `HashMapU64V<i64>` skipping duplicate checks
/// (`HashMap::get_many_unchecked_mut`).
@cfg(FEATURE_MAP_OPS)
pub fn getManyUncheckedU64I64(map: HashMapU64V<i64>, keys_in: []u64): Vec<i64?> {
    return map.getMany(keys_in);
}

/// Disjoint multi-key lookup on `HashMapStrV<i64>`.
@cfg(FEATURE_MAP_OPS)
pub fn getManyMutStrI64(map: HashMapStrV<i64>, keys_in: []string): GetManyResult<i64> {
    if (hasDuplicateStrKeys(keys_in)) {
        return GetManyResult<i64>.overlapError();
    }
    return GetManyResult<i64>.success(map.inner.getMany(keys_in));
}

/// Disjoint multi-key pair lookup on `HashMapStrV<i64>`.
@cfg(FEATURE_MAP_OPS)
pub fn getManyKeyValueMutStrI64(map: HashMapStrV<i64>, keys_in: []string): GetManyPairsResult<string, i64> {
    if (hasDuplicateStrKeys(keys_in)) {
        return GetManyPairsResult<string, i64>.overlapError();
    }
    return GetManyPairsResult<string, i64>.success(map.inner.getManyKeyValue(keys_in));
}

// ============================================================================
// Batch Map & Set Algebra Operations
// ============================================================================

/// Merges two `HashMapU64V<i64>` maps into a new map; on key collision `rhs` wins.
@cfg(FEATURE_MAP_OPS)
pub fn mergeMapsU64I64(lhs: HashMapU64V<i64>, rhs: HashMapU64V<i64>): HashMapU64V<i64> {
    let out = HashMapU64V<i64>.withCapacity(lhs.len() + rhs.len());
    let it1 = lhs.iter();
    while (true) {
        if (p := it1.next()) {
            let _old = out.insert(p.key, p.value);
        } else {
            break;
        }
    }
    let it2 = rhs.iter();
    while (true) {
        if (p := it2.next()) {
            let _old = out.insert(p.key, p.value);
        } else {
            break;
        }
    }
    return out;
}

/// Merges two `HashMapU64V<i64>` maps using `combine(lhs_val, rhs_val)` on key collisions.
@cfg(FEATURE_MAP_OPS)
pub fn mergeMapsWithU64I64(
    lhs: HashMapU64V<i64>,
    rhs: HashMapU64V<i64>,
    combine: fn (a: i64, b: i64) i64,
): HashMapU64V<i64> {
    let out = lhs.cloneMap();
    let it = rhs.iter();
    while (true) {
        if (p := it.next()) {
            if (existing := out.get(p.key)) {
                let _old = out.insert(p.key, combine(existing, p.value));
            } else {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Returns a new `HashMapU64V<i64>` containing only keys present in both `lhs` and `rhs`
/// (preserving values from `lhs`).
@cfg(FEATURE_MAP_OPS)
pub fn intersectMapsU64I64(lhs: HashMapU64V<i64>, rhs: HashMapU64V<i64>): HashMapU64V<i64> {
    let out = HashMapU64V<i64>.new();
    let it = lhs.iter();
    while (true) {
        if (p := it.next()) {
            if (rhs.containsKey(p.key)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Returns a new `HashMapU64V<i64>` containing entries in `lhs` whose keys are not in `rhs`.
@cfg(FEATURE_MAP_OPS)
pub fn diffMapsU64I64(lhs: HashMapU64V<i64>, rhs: HashMapU64V<i64>): HashMapU64V<i64> {
    let out = HashMapU64V<i64>.new();
    let it = lhs.iter();
    while (true) {
        if (p := it.next()) {
            if (!rhs.containsKey(p.key)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Returns a new `HashMapU64V<i64>` containing only entries matching `pred(key, value)`.
@cfg(FEATURE_MAP_OPS)
pub fn filterMapU64I64(map: HashMapU64V<i64>, pred: fn (k: u64, v: i64) bool): HashMapU64V<i64> {
    let out = HashMapU64V<i64>.new();
    let it = map.iter();
    while (true) {
        if (p := it.next()) {
            if (pred(p.key, p.value)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Returns a new `HashMapU64V<i64>` with every value transformed by `f(key, value)`.
@cfg(FEATURE_MAP_OPS)
pub fn mapValuesU64I64(map: HashMapU64V<i64>, f: fn (k: u64, v: i64) i64): HashMapU64V<i64> {
    let out = HashMapU64V<i64>.withCapacity(map.len());
    let it = map.iter();
    while (true) {
        if (p := it.next()) {
            let _old = out.insert(p.key, f(p.key, p.value));
        } else {
            break;
        }
    }
    return out;
}

/// Computes the sum of all values in a `HashMapU64V<i64>`.
@cfg(FEATURE_MAP_OPS)
pub fn sumMapValuesU64I64(map: HashMapU64V<i64>): i64 {
    let total: i64 = 0;
    let it = map.values();
    while (true) {
        if (v := it.next()) {
            total = total + v;
        } else {
            break;
        }
    }
    return total;
}

/// Builds a frequency histogram (`key -> occurrence count`) from a slice of `u64` items.
@cfg(FEATURE_MAP_OPS)
pub fn countFrequenciesU64(items: []u64): HashMapU64V<usize> {
    let counts = HashMapU64V<usize>.withCapacity(items.len);
    let i: usize = 0;
    while (i < items.len) {
        let k = items[i];
        let prev: usize = counts.get(k) ?? 0;
        let _old = counts.insert(k, prev + 1);
        i = i + 1;
    }
    return counts;
}

/// Builds a frequency histogram (`key -> occurrence count`) from a slice of `string` items.
@cfg(FEATURE_MAP_OPS)
pub fn countFrequenciesStr(items: []string): HashMapStrV<usize> {
    let counts = HashMapStrV<usize>.withCapacity(items.len);
    let i: usize = 0;
    while (i < items.len) {
        let k = items[i];
        let prev: usize = counts.get(k) ?? 0;
        let _old = counts.insert(k, prev + 1);
        i = i + 1;
    }
    return counts;
}

/// Deduplicates a slice of `u64` values while preserving first-seen order.
@cfg(FEATURE_MAP_OPS)
pub fn dedupSliceU64(items: []u64): Vec<u64> {
    let seen = HashSetU64V.withCapacity(items.len);
    let out: Vec<u64> = [];
    let i: usize = 0;
    while (i < items.len) {
        if (seen.insert(items[i])) {
            out.push(items[i]);
        }
        i = i + 1;
    }
    return out;
}

/// Deduplicates a slice of `string` values while preserving first-seen order.
@cfg(FEATURE_MAP_OPS)
pub fn dedupSliceStr(items: []string): Vec<string> {
    let seen = HashSetStrV.withCapacity(items.len);
    let out: Vec<string> = [];
    let i: usize = 0;
    while (i < items.len) {
        if (seen.insert(items[i])) {
            out.push(items[i]);
        }
        i = i + 1;
    }
    return out;
}

/// Deduplicates a slice of `usize` values while preserving first-seen order.
@cfg(FEATURE_MAP_OPS)
pub fn dedupSliceUsize(items: []usize): Vec<usize> {
    let seen = HashSetUsizeV.withCapacity(items.len);
    let out: Vec<usize> = [];
    let i: usize = 0;
    while (i < items.len) {
        if (seen.insert(items[i])) {
            out.push(items[i]);
        }
        i = i + 1;
    }
    return out;
}

/// Deduplicates a slice of `i64` values while preserving first-seen order.
@cfg(FEATURE_MAP_OPS)
pub fn dedupSliceI64(items: []i64): Vec<i64> {
    let seen = HashSetI64V.withCapacity(items.len);
    let out: Vec<i64> = [];
    let i: usize = 0;
    while (i < items.len) {
        if (seen.insert(items[i])) {
            out.push(items[i]);
        }
        i = i + 1;
    }
    return out;
}

// ============================================================================
// Debug / Inspection Summary Snapshots
// ============================================================================

/// Structured debug summary of a `HashMap` or `HashSet`, mirroring `Debug`
/// inspection diagnostics.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CollectionDebugSummary {
    /// Number of stored items.
    pub len: usize,
    /// Effective capacity.
    pub capacity: usize,
    /// Number of buckets.
    pub buckets: usize,
    /// Backing allocation size in bytes.
    pub allocation_bytes: usize,
    /// Detailed probe-chain statistics.
    pub probe_stats: ProbeChainStats,
}

/// Inspects a `HashMapU64V<i64>` and returns its `CollectionDebugSummary`.
@cfg(FEATURE_MAP_OPS)
pub fn debugSummaryMapU64I64(map: HashMapU64V<i64>): CollectionDebugSummary {
    return CollectionDebugSummary {
        len: map.len(),
        capacity: map.capacity(),
        buckets: map.inner.table.buckets(),
        allocation_bytes: map.allocationSize(),
        probe_stats: RawTableInspector.inspect(map.inner.table),
    };
}

/// Inspects a `HashSetU64V` and returns its `CollectionDebugSummary`.
@cfg(FEATURE_MAP_OPS)
pub fn debugSummarySetU64(set: HashSetU64V): CollectionDebugSummary {
    return CollectionDebugSummary {
        len: set.len(),
        capacity: set.capacity(),
        buckets: set.inner.map.table.buckets(),
        allocation_bytes: set.allocationSize(),
        probe_stats: RawTableInspector.inspect(set.inner.map.table),
    };
}

// ============================================================================
// String / i64 / usize Batch Map & Multi-Set Algebra Operations
// ============================================================================

/// Merges two `HashMapStrV<i64>` maps into a new map; on key collision `rhs` wins.
@cfg(FEATURE_MAP_OPS)
pub fn mergeMapsStrI64(lhs: HashMapStrV<i64>, rhs: HashMapStrV<i64>): HashMapStrV<i64> {
    let out = HashMapStrV<i64>.withCapacity(lhs.len() + rhs.len());
    let it1 = lhs.iter();
    while (true) {
        if (p := it1.next()) {
            let _old = out.insert(p.key, p.value);
        } else {
            break;
        }
    }
    let it2 = rhs.iter();
    while (true) {
        if (p := it2.next()) {
            let _old = out.insert(p.key, p.value);
        } else {
            break;
        }
    }
    return out;
}

/// Merges two `HashMapStrV<i64>` maps using `combine(lhs_val, rhs_val)` on key collisions.
@cfg(FEATURE_MAP_OPS)
pub fn mergeMapsWithStrI64(
    lhs: HashMapStrV<i64>,
    rhs: HashMapStrV<i64>,
    combine: fn (a: i64, b: i64) i64,
): HashMapStrV<i64> {
    let out = lhs.cloneMap();
    let it = rhs.iter();
    while (true) {
        if (p := it.next()) {
            if (existing := out.get(p.key)) {
                let _old = out.insert(p.key, combine(existing, p.value));
            } else {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Returns entries in `lhs` whose keys also exist in `rhs`.
@cfg(FEATURE_MAP_OPS)
pub fn intersectMapsStrI64(lhs: HashMapStrV<i64>, rhs: HashMapStrV<i64>): HashMapStrV<i64> {
    let out = HashMapStrV<i64>.new();
    let it = lhs.iter();
    while (true) {
        if (p := it.next()) {
            if (rhs.containsKey(p.key)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Returns entries in `lhs` whose keys are absent from `rhs`.
@cfg(FEATURE_MAP_OPS)
pub fn diffMapsStrI64(lhs: HashMapStrV<i64>, rhs: HashMapStrV<i64>): HashMapStrV<i64> {
    let out = HashMapStrV<i64>.new();
    let it = lhs.iter();
    while (true) {
        if (p := it.next()) {
            if (!rhs.containsKey(p.key)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Filters a `HashMapStrV<i64>` by predicate `pred(key, value)`.
@cfg(FEATURE_MAP_OPS)
pub fn filterMapStrI64(map: HashMapStrV<i64>, pred: fn (k: string, v: i64) bool): HashMapStrV<i64> {
    let out = HashMapStrV<i64>.new();
    let it = map.iter();
    while (true) {
        if (p := it.next()) {
            if (pred(p.key, p.value)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Transforms all values of a `HashMapStrV<i64>` via `f(key, value)`.
@cfg(FEATURE_MAP_OPS)
pub fn mapValuesStrI64(map: HashMapStrV<i64>, f: fn (k: string, v: i64) i64): HashMapStrV<i64> {
    let out = HashMapStrV<i64>.withCapacity(map.len());
    let it = map.iter();
    while (true) {
        if (p := it.next()) {
            let _old = out.insert(p.key, f(p.key, p.value));
        } else {
            break;
        }
    }
    return out;
}

/// Sums all `i64` values in a `HashMapStrV<i64>`.
@cfg(FEATURE_MAP_OPS)
pub fn sumMapValuesStrI64(map: HashMapStrV<i64>): i64 {
    let total: i64 = 0;
    let it = map.values();
    while (true) {
        if (v := it.next()) {
            total = total + v;
        } else {
            break;
        }
    }
    return total;
}

/// Merges two `HashMapI64V<i64>` maps (`rhs` overrides on conflict).
@cfg(FEATURE_MAP_OPS)
pub fn mergeMapsI64I64(lhs: HashMapI64V<i64>, rhs: HashMapI64V<i64>): HashMapI64V<i64> {
    let out = HashMapI64V<i64>.withCapacity(lhs.len() + rhs.len());
    let it1 = lhs.iter();
    while (true) {
        if (p := it1.next()) {
            let _old = out.insert(p.key, p.value);
        } else {
            break;
        }
    }
    let it2 = rhs.iter();
    while (true) {
        if (p := it2.next()) {
            let _old = out.insert(p.key, p.value);
        } else {
            break;
        }
    }
    return out;
}

/// Intersects two `HashMapI64V<i64>` maps by key.
@cfg(FEATURE_MAP_OPS)
pub fn intersectMapsI64I64(lhs: HashMapI64V<i64>, rhs: HashMapI64V<i64>): HashMapI64V<i64> {
    let out = HashMapI64V<i64>.new();
    let it = lhs.iter();
    while (true) {
        if (p := it.next()) {
            if (rhs.containsKey(p.key)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Computes key difference `lhs \ rhs` for `HashMapI64V<i64>`.
@cfg(FEATURE_MAP_OPS)
pub fn diffMapsI64I64(lhs: HashMapI64V<i64>, rhs: HashMapI64V<i64>): HashMapI64V<i64> {
    let out = HashMapI64V<i64>.new();
    let it = lhs.iter();
    while (true) {
        if (p := it.next()) {
            if (!rhs.containsKey(p.key)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Merges two `HashMapUsizeV<i64>` maps (`rhs` overrides on conflict).
@cfg(FEATURE_MAP_OPS)
pub fn mergeMapsUsizeI64(lhs: HashMapUsizeV<i64>, rhs: HashMapUsizeV<i64>): HashMapUsizeV<i64> {
    let out = HashMapUsizeV<i64>.withCapacity(lhs.len() + rhs.len());
    let it1 = lhs.iter();
    while (true) {
        if (p := it1.next()) {
            let _old = out.insert(p.key, p.value);
        } else {
            break;
        }
    }
    let it2 = rhs.iter();
    while (true) {
        if (p := it2.next()) {
            let _old = out.insert(p.key, p.value);
        } else {
            break;
        }
    }
    return out;
}

/// Intersects two `HashMapUsizeV<i64>` maps by key.
@cfg(FEATURE_MAP_OPS)
pub fn intersectMapsUsizeI64(lhs: HashMapUsizeV<i64>, rhs: HashMapUsizeV<i64>): HashMapUsizeV<i64> {
    let out = HashMapUsizeV<i64>.new();
    let it = lhs.iter();
    while (true) {
        if (p := it.next()) {
            if (rhs.containsKey(p.key)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

/// Computes key difference `lhs \ rhs` for `HashMapUsizeV<i64>`.
@cfg(FEATURE_MAP_OPS)
pub fn diffMapsUsizeI64(lhs: HashMapUsizeV<i64>, rhs: HashMapUsizeV<i64>): HashMapUsizeV<i64> {
    let out = HashMapUsizeV<i64>.new();
    let it = lhs.iter();
    while (true) {
        if (p := it.next()) {
            if (!rhs.containsKey(p.key)) {
                let _old = out.insert(p.key, p.value);
            }
        } else {
            break;
        }
    }
    return out;
}

// ============================================================================
// Multi-Set Similarity & Partition Helpers
// ============================================================================

/// Computes the Jaccard similarity coefficient (`|A ∩ B| / |A ∪ B|`) in basis
/// points (`0..=10000`) for two `HashSetU64V` sets. Returns `10000` if both are empty.
@cfg(FEATURE_MAP_OPS)
pub fn jaccardSimilarityBpsU64(a: HashSetU64V, b: HashSetU64V): usize {
    if (a.isEmpty() && b.isEmpty()) {
        return 10000;
    }
    let inter_len = a.intersection(b).len();
    let union_len = a.len() + b.len() - inter_len;
    if (union_len == 0) {
        return 10000;
    }
    return (inter_len * 10000) / union_len;
}

/// Computes the Jaccard similarity coefficient in basis points (`0..=10000`)
/// for two `HashSetStrV` sets.
@cfg(FEATURE_MAP_OPS)
pub fn jaccardSimilarityBpsStr(a: HashSetStrV, b: HashSetStrV): usize {
    if (a.isEmpty() && b.isEmpty()) {
        return 10000;
    }
    let inter_len = a.intersection(b).len();
    let union_len = a.len() + b.len() - inter_len;
    if (union_len == 0) {
        return 10000;
    }
    return (inter_len * 10000) / union_len;
}

/// Returns the cardinality of the symmetric difference `|(A \ B) ∪ (B \ A)|` for `HashSetU64V`.
@cfg(FEATURE_MAP_OPS)
pub fn symmetricDiffCountU64(a: HashSetU64V, b: HashSetU64V): usize {
    return a.symmetricDifference(b).len();
}

/// Returns the cardinality of the symmetric difference for `HashSetStrV`.
@cfg(FEATURE_MAP_OPS)
pub fn symmetricDiffCountStr(a: HashSetStrV, b: HashSetStrV): usize {
    return a.symmetricDifference(b).len();
}

/// Computes the union of an array of `HashSetU64V` sets.
@cfg(FEATURE_MAP_OPS)
pub fn unionAllU64(sets: []HashSetU64V): HashSetU64V {
    let out = HashSetU64V.new();
    let i: usize = 0;
    while (i < sets.len) {
        let it = sets[i].iter();
        while (true) {
            if (v := it.next()) {
                let _ins = out.insert(v);
            } else {
                break;
            }
        }
        i = i + 1;
    }
    return out;
}

/// Computes the intersection of an array of `HashSetU64V` sets.
@cfg(FEATURE_MAP_OPS)
pub fn intersectAllU64(sets: []HashSetU64V): HashSetU64V {
    if (sets.len == 0) {
        return HashSetU64V.new();
    }
    let out = sets[0].cloneSet();
    let i: usize = 1;
    while (i < sets.len) {
        out = out.bitAnd(sets[i]);
        if (out.isEmpty()) {
            return out;
        }
        i = i + 1;
    }
    return out;
}

/// Computes the union of an array of `HashSetStrV` sets.
@cfg(FEATURE_MAP_OPS)
pub fn unionAllStr(sets: []HashSetStrV): HashSetStrV {
    let out = HashSetStrV.new();
    let i: usize = 0;
    while (i < sets.len) {
        let it = sets[i].iter();
        while (true) {
            if (v := it.next()) {
                let _ins = out.insert(v);
            } else {
                break;
            }
        }
        i = i + 1;
    }
    return out;
}

/// Computes the intersection of an array of `HashSetStrV` sets.
@cfg(FEATURE_MAP_OPS)
pub fn intersectAllStr(sets: []HashSetStrV): HashSetStrV {
    if (sets.len == 0) {
        return HashSetStrV.new();
    }
    let out = sets[0].cloneSet();
    let i: usize = 1;
    while (i < sets.len) {
        out = out.bitAnd(sets[i]);
        if (out.isEmpty()) {
            return out;
        }
        i = i + 1;
    }
    return out;
}

/// Checks whether all sets in `sets` are pairwise disjoint.
@cfg(FEATURE_MAP_OPS)
pub fn isPairwiseDisjointU64(sets: []HashSetU64V): bool {
    let seen = HashSetU64V.new();
    let i: usize = 0;
    while (i < sets.len) {
        let it = sets[i].iter();
        while (true) {
            if (v := it.next()) {
                if (!seen.insert(v)) {
                    return false;
                }
            } else {
                break;
            }
        }
        i = i + 1;
    }
    return true;
}

// ============================================================================
// Runtime SwissTable Self-Check Suite
// ============================================================================

/// Result of `runSwissTableSelfCheck`, reporting how many checks passed/failed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelfCheckReport {
    /// Total checks executed.
    pub total_checks: usize,
    /// Number of checks that passed.
    pub passed_checks: usize,
    /// `true` iff all checks passed (`passed_checks == total_checks`).
    pub all_passed: bool,
}

/// Executes a self-contained runtime verification of SwissTable `HashMapU64V`,
/// `HashSetU64V`, resizing, tombstoning, rehash-in-place, and set algebra invariants.
@cfg(FEATURE_MAP_OPS)
pub fn runSwissTableSelfCheck(): SelfCheckReport {
    let total: usize = 0;
    let passed: usize = 0;

    // 1. Insert 64 entries into HashMapU64V<i64> (triggers multiple SwissTable growths)
    let m = HashMapU64V<i64>.new();
    let i: u64 = 0;
    while (i < 64) {
        let _old = m.insert(i * 17 + 3, (i as i64) * 100);
        i = i + 1;
    }
    total = total + 1;
    if (m.len() == 64) { passed = passed + 1; }

    // 2. Verify all 64 lookups & SwissTable invariants
    let lookups_ok: bool = true;
    let j: u64 = 0;
    while (j < 64) {
        if (v := m.get(j * 17 + 3)) {
            if (v != (j as i64) * 100) { lookups_ok = false; }
        } else {
            lookups_ok = false;
        }
        j = j + 1;
    }
    total = total + 1;
    if (lookups_ok) { passed = passed + 1; }

    let summary = debugSummaryMapU64I64(m);
    total = total + 1;
    if (summary.probe_stats.invariants_valid) { passed = passed + 1; }

    // 3. Remove half the entries (tests tombstoning & empty-window optimization)
    let k: u64 = 0;
    while (k < 32) {
        let _rem = m.remove(k * 17 + 3);
        k = k + 1;
    }
    total = total + 1;
    if (m.len() == 32) { passed = passed + 1; }

    // 4. Shrink to fit & re-verify remaining 32 entries
    m.shrinkToFit();
    let remain_ok: bool = true;
    let r: u64 = 32;
    while (r < 64) {
        if (v := m.get(r * 17 + 3)) {
            if (v != (r as i64) * 100) { remain_ok = false; }
        } else {
            remain_ok = false;
        }
        r = r + 1;
    }
    total = total + 1;
    if (remain_ok) { passed = passed + 1; }

    // 5. Verify HashSetU64V set algebra (union, intersection, difference, symmetric diff)
    let a = HashSetU64V.new();
    let b = HashSetU64V.new();
    let _a1 = a.insert(1);
    let _a2 = a.insert(2);
    let _a3 = a.insert(3);
    let _b1 = b.insert(2);
    let _b2 = b.insert(3);
    let _b3 = b.insert(4);
    let u = a.bitOr(b);
    let inter = a.bitAnd(b);
    let diff = a.sub(b);
    let sym = a.bitXor(b);
    total = total + 1;
    if (u.len() == 4 && inter.len() == 2 && diff.len() == 1 && sym.len() == 2) {
        passed = passed + 1;
    }

    return SelfCheckReport {
        total_checks: total,
        passed_checks: passed,
        all_passed: passed == total,
    };
}
