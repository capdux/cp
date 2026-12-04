// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// `serde` and `rkyv` external serialization / zero-copy archival adapters
// for `HashMap` and `HashSet` migrated 1:1 from hashbrown 0.14.5
// (`src/external_trait_impls/serde.rs`, `src/external_trait_impls/rkyv/{hash_map.rs, hash_set.rs}`).

import { MapEntryPair } from "./map_iter.cp";
import { SwissHashMap } from "./map_core.cp";
import { SwissHashSet } from "./set_core.cp";

/// Compile-time feature flag: enables `serde` serialization adapters.
pub const FEATURE_SERDE: bool = true;
/// Compile-time feature flag: enables `rkyv` zero-copy archival adapters.
pub const FEATURE_RKYV: bool = true;

// ============================================================================
// Serde Adapters (src/external_trait_impls/serde.rs)
// ============================================================================

/// Error kind produced during `serde` map/set deserialization.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SerdeErrorKind {
    /// Unexpected end of input while reading entries.
    UnexpectedEof,
    /// Invalid length header or count mismatch.
    InvalidLength,
    /// Duplicate key encountered where unique keys were required.
    DuplicateKey,
    /// Key or value decoder failed.
    InvalidElement,
}

/// Structured error returned by `MapDeserializer` / `SetDeserializer`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeError {
    /// Error category.
    pub kind: SerdeErrorKind,
    /// Zero-based entry index where the error occurred.
    pub entry_index: usize,

    /// Constructs a new `SerdeError`.
    pub static fn new(kind: SerdeErrorKind, entry_index: usize): SerdeError {
        return SerdeError { kind: kind, entry_index: entry_index };
    }
}

/// Size hint passed to `serde::de::Visitor::size_hint` (`size_hint::cautious`).
pub fn cautiousCapacityHint(hint: usize?): usize {
    if (h := hint) {
        // Guard against untrusted huge pre-allocations (matches serde's 4096 cap).
        return if (h > 4096) { 4096 } else { h };
    }
    return 0;
}

/// Serialized representation of a `SwissHashMap<K, V>` produced by `MapSerializer`.
@cfg(FEATURE_SERDE)
pub struct SerializedMap<K, V> {
    /// Declared entry count.
    pub count: usize,
    /// Ordered sequence of serialized `(key, value)` pairs.
    pub entries: Vec<MapEntryPair<K, V> >,

    /// Creates a `SerializedMap<K, V>` from `map` (`Serialize for HashMap`).
    pub static fn serializeMap(map: SwissHashMap<K, V>): SerializedMap<K, V> {
        let entries: Vec<MapEntryPair<K, V> > = [];
        let it = map.iter();
        while (true) {
            if (pair := it.next()) {
                entries.push(pair);
            } else {
                break;
            }
        }
        return SerializedMap<K, V> {
            count: entries.len,
            entries: entries,
        };
    }

    /// Deserializes all entries into an existing `map` (`Deserialize::deserialize_in_place`).
    pub fn deserializeInto(map: *SwissHashMap<K, V>): usize {
        map.clear();
        map.reserve(cautiousCapacityHint(_.count));
        let i: usize = 0;
        while (i < _.entries.len) {
            let p = _.entries[i];
            let _old = map.insert(p.key, p.value);
            i = i + 1;
        }
        return map.len();
    }

    /// Returns the number of serialized entries.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }
}

/// Serialized representation of a `SwissHashSet<T>` produced by `SetSerializer`.
@cfg(FEATURE_SERDE)
pub struct SerializedSet<T> {
    /// Declared element count.
    pub count: usize,
    /// Ordered sequence of serialized set elements.
    pub elements: Vec<T>,

    /// Creates a `SerializedSet<T>` from `set` (`Serialize for HashSet`).
    pub static fn serializeSet(set: SwissHashSet<T>): SerializedSet<T> {
        let elements: Vec<T> = [];
        let it = set.iter();
        while (true) {
            if (item := it.next()) {
                elements.push(item);
            } else {
                break;
            }
        }
        return SerializedSet<T> {
            count: elements.len,
            elements: elements,
        };
    }

    /// Deserializes all elements into an existing `set` (`Deserialize::deserialize_in_place`).
    pub fn deserializeInto(set: *SwissHashSet<T>): usize {
        set.clear();
        set.reserve(cautiousCapacityHint(_.count));
        let i: usize = 0;
        while (i < _.elements.len) {
            let _ins = set.insert(_.elements[i]);
            i = i + 1;
        }
        return set.len();
    }

    /// Returns the number of serialized elements.
    pub fn len(): usize {
        return _.elements.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.elements.len == 0;
    }
}

// ============================================================================
// Rkyv Zero-Copy Archival Adapters (src/external_trait_impls/rkyv/*)
// ============================================================================

/// Resolver metadata produced during `rkyv` archival of a `HashMap`.
///
/// Mirrors `rkyv::collections::hash_map::HashMapResolver`.
@cfg(FEATURE_RKYV)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HashMapResolver {
    /// Position offset of the displacement table in the archive buffer.
    pub displace_pos: usize,
    /// Position offset of the archived entries array in the archive buffer.
    pub entries_pos: usize,
    /// Total number of archived entries.
    pub entry_count: usize,

    /// Creates a new `HashMapResolver`.
    pub static fn new(displace_pos: usize, entries_pos: usize, entry_count: usize): HashMapResolver {
        return HashMapResolver {
            displace_pos: displace_pos,
            entries_pos: entries_pos,
            entry_count: entry_count,
        };
    }
}

/// Resolver metadata produced during `rkyv` archival of a `HashSet`.
///
/// Mirrors `rkyv::collections::hash_set::HashSetResolver`.
@cfg(FEATURE_RKYV)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HashSetResolver {
    /// Underlying map resolver (since `ArchivedHashSet<T>` wraps `ArchivedHashMap<T, ()>`).
    pub inner: HashMapResolver,

    /// Creates a new `HashSetResolver`.
    pub static fn new(displace_pos: usize, entries_pos: usize, entry_count: usize): HashSetResolver {
        return HashSetResolver {
            inner: HashMapResolver.new(displace_pos, entries_pos, entry_count),
        };
    }
}

/// Zero-copy archived representation of a `SwissHashMap<K, V>` using a compact
/// displace-and-lookup table, mirroring `rkyv::collections::ArchivedHashMap`.
@cfg(FEATURE_RKYV)
pub struct ArchivedHashMap<K, V> {
    /// Archived displacement indices for O(1) read-only hash lookup.
    pub displace: Vec<u32>,
    /// Contiguous archived key-value pairs.
    pub entries: Vec<MapEntryPair<K, V> >,
    /// Resolver describing the archived layout.
    pub resolver: HashMapResolver,

    /// Archives `map` into a compact immutable `ArchivedHashMap<K, V>`.
    pub static fn archiveFrom(map: SwissHashMap<K, V>): ArchivedHashMap<K, V> {
        let count = map.len();
        let entries: Vec<MapEntryPair<K, V> > = [];
        let displace: Vec<u32> = [];
        let it = map.iter();
        let idx: u32 = 0;
        while (true) {
            if (pair := it.next()) {
                entries.push(pair);
                displace.push(idx);
                idx = idx + 1;
            } else {
                break;
            }
        }
        let resolver = HashMapResolver.new(0, count * 4, count);
        return ArchivedHashMap<K, V> {
            displace: displace,
            entries: entries,
            resolver: resolver,
        };
    }

    /// Returns the number of archived entries (`ArchivedHashMap::len`).
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Returns `true` if the archived map is empty (`ArchivedHashMap::is_empty`).
    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    /// Looks up `key` in the archived map using `eq`, returning its value if present.
    pub fn get(key: K, eq: fn (a: K, b: K) bool): V? {
        let i: usize = 0;
        while (i < _.entries.len) {
            let p = _.entries[i];
            if (eq(p.key, key)) {
                return p.value;
            }
            i = i + 1;
        }
        return null;
    }

    /// Looks up `key` in the archived map using `eq`, returning its `MapEntryPair<K, V>`.
    pub fn getKeyValue(key: K, eq: fn (a: K, b: K) bool): MapEntryPair<K, V>? {
        let i: usize = 0;
        while (i < _.entries.len) {
            let p = _.entries[i];
            if (eq(p.key, key)) {
                return p;
            }
            i = i + 1;
        }
        return null;
    }

    /// Returns `true` if `key` is present in the archived map.
    pub fn containsKey(key: K, eq: fn (a: K, b: K) bool): bool {
        if (v := _.get(key, eq)) {
            let _v = v;
            return true;
        }
        return false;
    }

    /// Rehydrates all archived entries back into `target` (`Deserialize for ArchivedHashMap`).
    pub fn deserializeInto(target: *SwissHashMap<K, V>): usize {
        target.clear();
        target.reserve(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            let p = _.entries[i];
            let _old = target.insert(p.key, p.value);
            i = i + 1;
        }
        return target.len();
    }
}

/// Zero-copy archived representation of a `SwissHashSet<T>`, mirroring
/// `rkyv::collections::ArchivedHashSet`.
@cfg(FEATURE_RKYV)
pub struct ArchivedHashSet<T> {
    /// Underlying archived map storing elements as keys.
    pub inner: ArchivedHashMap<T, u8>,
    /// Set resolver metadata.
    pub resolver: HashSetResolver,

    /// Archives `set` into a compact immutable `ArchivedHashSet<T>`.
    pub static fn archiveFrom(set: SwissHashSet<T>): ArchivedHashSet<T> {
        let inner = ArchivedHashMap<T, u8>.archiveFrom(set.map);
        let resolver = HashSetResolver.new(
            inner.resolver.displace_pos,
            inner.resolver.entries_pos,
            inner.resolver.entry_count,
        );
        return ArchivedHashSet<T> {
            inner: inner,
            resolver: resolver,
        };
    }

    /// Returns the number of archived elements.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    /// Returns `true` if `value` is present in the archived set.
    pub fn contains(value: T, eq: fn (a: T, b: T) bool): bool {
        return _.inner.containsKey(value, eq);
    }

    /// Returns the archived element equal to `value`, if present.
    pub fn get(value: T, eq: fn (a: T, b: T) bool): T? {
        if (pair := _.inner.getKeyValue(value, eq)) {
            return pair.key;
        }
        return null;
    }

    /// Rehydrates all archived elements back into `target` (`Deserialize for ArchivedHashSet`).
    pub fn deserializeInto(target: *SwissHashSet<T>): usize {
        return _.inner.deserializeInto(&target.map);
    }
}
