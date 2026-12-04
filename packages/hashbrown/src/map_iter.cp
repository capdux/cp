// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// HashMap key-value pair wrapper and full iterator suite:
// `MapEntryPair<K, V>`, `OccupiedError<K, V>`, `MapIter<K, V>`, `MapIterMut<K, V>`,
// `MapIntoIter<K, V>`, `Keys<K, V>`, `IntoKeys<K, V>`, `Values<K, V>`,
// `ValuesMut<K, V>`, `IntoValues<K, V>`, `MapDrain<K, V>`, `MapExtractIf<K, V>`
// migrated 1:1 from hashbrown 0.14.5 (`src/map.rs`).


/// Compile-time feature flag: enables `HashMap` iterator types.
pub const FEATURE_MAP_ITER: bool = true;

// ============================================================================
// MapEntryPair & OccupiedError
// ============================================================================

/// A key-value pair stored inside a `HashMap<K, V>` bucket, along with its
/// precomputed 64-bit hash for fast rehashing and raw entry inspection.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct MapEntryPair<K, V> {
    /// Stored key.
    pub key: K,
    /// Stored value.
    pub value: V,
    /// Cached 64-bit hash of `key`.
    pub cached_hash: u64,

    /// Creates a new `MapEntryPair<K, V>`.
    pub static fn new(key: K, value: V, cached_hash: u64): MapEntryPair<K, V> {
        return MapEntryPair<K, V> {
            key: key,
            value: value,
            cached_hash: cached_hash,
        };
    }

    /// Returns the stored key.
    pub fn getKey(): K {
        return _.key;
    }

    /// Returns the stored value.
    pub fn getValue(): V {
        return _.value;
    }

    /// Returns the cached 64-bit hash.
    pub fn getHash(): u64 {
        return _.cached_hash;
    }
}

/// Error returned by `HashMap.tryInsert` when the key already exists in the map.
///
/// Mirrors `hashbrown::hash_map::OccupiedError`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct OccupiedError<K, V> {
    /// The existing key-value pair currently occupying the map slot.
    pub existing: MapEntryPair<K, V>,
    /// The bucket index of the existing entry.
    pub bucket_index: usize,
    /// The value that was not inserted because the key was already occupied.
    pub value: V,

    /// Constructs a new `OccupiedError<K, V>`.
    pub static fn new(existing: MapEntryPair<K, V>, bucket_index: usize, value: V): OccupiedError<K, V> {
        return OccupiedError<K, V> {
            existing: existing,
            bucket_index: bucket_index,
            value: value,
        };
    }
}

/// Outcome of `HashMap.tryInsert`: either the newly inserted value or an `OccupiedError`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TryInsertResult<K, V> {
    /// `true` if the insertion succeeded (key was vacant).
    pub ok: bool,
    /// The inserted value (when `ok == true`) or the rejected value (when `ok == false`).
    pub value: V,
    /// The bucket index where the key resides.
    pub bucket_index: usize,
    /// Optional `OccupiedError` populated when `ok == false`.
    pub occupied: OccupiedError<K, V>?,

    /// Creates a successful `TryInsertResult`.
    pub static fn inserted(value: V, bucket_index: usize): TryInsertResult<K, V> {
        return TryInsertResult<K, V> {
            ok: true,
            value: value,
            bucket_index: bucket_index,
            occupied: null,
        };
    }

    /// Creates a failed `TryInsertResult` with `OccupiedError`.
    pub static fn alreadyOccupied(err_info: OccupiedError<K, V>): TryInsertResult<K, V> {
        return TryInsertResult<K, V> {
            ok: false,
            value: err_info.value,
            bucket_index: err_info.bucket_index,
            occupied: err_info,
        };
    }
}

// ============================================================================
// MapIter & MapIterMut
// ============================================================================

/// An iterator over the entries of a `HashMap<K, V>` in arbitrary order.
///
/// Mirrors `hashbrown::hash_map::Iter`.
@cfg(FEATURE_MAP_ITER)
pub struct MapIter<K, V> {
    /// Snapshot of live key-value pairs.
    pub pairs: Vec<MapEntryPair<K, V> >,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `MapIter<K, V>` over `pairs`.
    pub static fn new(pairs: Vec<MapEntryPair<K, V> >): MapIter<K, V> {
        return MapIter<K, V> { pairs: pairs, pos: 0 };
    }

    /// Advances the iterator and returns the next `MapEntryPair<K, V>`, or `null`.
    pub fn next(*_): MapEntryPair<K, V>? {
        if (_.pos >= _.pairs.len) {
            return null;
        }
        let item = _.pairs[_.pos];
        _.pos = _.pos + 1;
        return item;
    }

    /// Returns the exact number of remaining entries (`ExactSizeIterator::len`).
    pub fn len(): usize {
        if (_.pos >= _.pairs.len) {
            return 0;
        }
        return _.pairs.len - _.pos;
    }

    /// Returns `true` if no entries remain.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Clones the iterator at its current cursor position.
    pub fn cloneIter(): MapIter<K, V> {
        let copy: Vec<MapEntryPair<K, V> > = [];
        let i: usize = 0;
        while (i < _.pairs.len) {
            copy.push(_.pairs[i]);
            i = i + 1;
        }
        return MapIter<K, V> { pairs: copy, pos: _.pos };
    }

    /// Collects all remaining entries into a `Vec<MapEntryPair<K, V> >`.
    pub fn collect(*_): Vec<MapEntryPair<K, V> > {
        let out: Vec<MapEntryPair<K, V> > = [];
        while (_.pos < _.pairs.len) {
            out.push(_.pairs[_.pos]);
            _.pos = _.pos + 1;
        }
        return out;
    }
}

/// A mutable iterator over the entries of a `HashMap<K, V>` in arbitrary order.
///
/// Mirrors `hashbrown::hash_map::IterMut`.
@cfg(FEATURE_MAP_ITER)
pub struct MapIterMut<K, V> {
    /// Mutable snapshot of live key-value pairs.
    pub pairs: Vec<MapEntryPair<K, V> >,
    /// Corresponding bucket indices in the owning map.
    pub indices: Vec<usize>,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `MapIterMut<K, V>`.
    pub static fn new(pairs: Vec<MapEntryPair<K, V> >, indices: Vec<usize>): MapIterMut<K, V> {
        return MapIterMut<K, V> { pairs: pairs, indices: indices, pos: 0 };
    }

    /// Advances the iterator and returns the next `MapEntryPair<K, V>`, or `null`.
    pub fn next(*_): MapEntryPair<K, V>? {
        if (_.pos >= _.pairs.len) {
            return null;
        }
        let item = _.pairs[_.pos];
        _.pos = _.pos + 1;
        return item;
    }

    /// Updates the value at the most recently yielded position.
    pub fn setLastValue(*_, new_val: V) {
        if (_.pos > 0 && _.pos <= _.pairs.len) {
            let idx = _.pos - 1;
            let p = _.pairs[idx];
            _.pairs[idx] = MapEntryPair<K, V>.new(p.key, new_val, p.cached_hash);
        }
    }

    /// Returns the exact number of remaining entries.
    pub fn len(): usize {
        if (_.pos >= _.pairs.len) {
            return 0;
        }
        return _.pairs.len - _.pos;
    }

    /// Returns `true` if no entries remain.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// An owning iterator over the entries of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::IntoIter`.
@cfg(FEATURE_MAP_ITER)
pub struct MapIntoIter<K, V> {
    /// Owned key-value pairs.
    pub pairs: Vec<MapEntryPair<K, V> >,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `MapIntoIter<K, V>`.
    pub static fn new(pairs: Vec<MapEntryPair<K, V> >): MapIntoIter<K, V> {
        return MapIntoIter<K, V> { pairs: pairs, pos: 0 };
    }

    /// Yields the next owned `MapEntryPair<K, V>`, or `null`.
    pub fn next(*_): MapEntryPair<K, V>? {
        if (_.pos >= _.pairs.len) {
            return null;
        }
        let item = _.pairs[_.pos];
        _.pos = _.pos + 1;
        return item;
    }

    /// Returns the exact number of remaining entries.
    pub fn len(): usize {
        if (_.pos >= _.pairs.len) {
            return 0;
        }
        return _.pairs.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

// ============================================================================
// Keys, IntoKeys, Values, ValuesMut, IntoValues
// ============================================================================

/// An iterator over the keys of a `HashMap<K, V>` in arbitrary order.
///
/// Mirrors `hashbrown::hash_map::Keys`.
@cfg(FEATURE_MAP_ITER)
pub struct Keys<K, V> {
    /// Inner pair iterator.
    pub inner: MapIter<K, V>,

    /// Constructs a `Keys<K, V>` iterator from a `MapIter<K, V>`.
    pub static fn new(inner: MapIter<K, V>): Keys<K, V> {
        return Keys<K, V> { inner: inner };
    }

    /// Yields the next key, or `null`.
    pub fn next(*_): K? {
        if (pair := _.inner.next()) {
            return pair.key;
        }
        return null;
    }

    /// Returns the exact number of remaining keys.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if no keys remain.
    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    /// Clones this `Keys` iterator.
    pub fn cloneIter(): Keys<K, V> {
        return Keys<K, V> { inner: _.inner.cloneIter() };
    }
}

/// An owning iterator over the keys of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::IntoKeys`.
@cfg(FEATURE_MAP_ITER)
pub struct IntoKeys<K, V> {
    /// Inner owning iterator.
    pub inner: MapIntoIter<K, V>,

    /// Constructs an `IntoKeys<K, V>` iterator.
    pub static fn new(inner: MapIntoIter<K, V>): IntoKeys<K, V> {
        return IntoKeys<K, V> { inner: inner };
    }

    /// Yields the next owned key, or `null`.
    pub fn next(*_): K? {
        if (pair := _.inner.next()) {
            return pair.key;
        }
        return null;
    }

    /// Returns the exact number of remaining keys.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }
}

/// An iterator over the values of a `HashMap<K, V>` in arbitrary order.
///
/// Mirrors `hashbrown::hash_map::Values`.
@cfg(FEATURE_MAP_ITER)
pub struct Values<K, V> {
    /// Inner pair iterator.
    pub inner: MapIter<K, V>,

    /// Constructs a `Values<K, V>` iterator.
    pub static fn new(inner: MapIter<K, V>): Values<K, V> {
        return Values<K, V> { inner: inner };
    }

    /// Yields the next value, or `null`.
    pub fn next(*_): V? {
        if (pair := _.inner.next()) {
            return pair.value;
        }
        return null;
    }

    /// Returns the exact number of remaining values.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if no values remain.
    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    /// Clones this `Values` iterator.
    pub fn cloneIter(): Values<K, V> {
        return Values<K, V> { inner: _.inner.cloneIter() };
    }
}

/// A mutable iterator over the values of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::ValuesMut`.
@cfg(FEATURE_MAP_ITER)
pub struct ValuesMut<K, V> {
    /// Inner mutable pair iterator.
    pub inner: MapIterMut<K, V>,

    /// Constructs a `ValuesMut<K, V>` iterator.
    pub static fn new(inner: MapIterMut<K, V>): ValuesMut<K, V> {
        return ValuesMut<K, V> { inner: inner };
    }

    /// Yields the next value, or `null`.
    pub fn next(*_): V? {
        if (pair := _.inner.next()) {
            return pair.value;
        }
        return null;
    }

    /// Returns the exact number of remaining values.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }
}

/// An owning iterator over the values of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::IntoValues`.
@cfg(FEATURE_MAP_ITER)
pub struct IntoValues<K, V> {
    /// Inner owning pair iterator.
    pub inner: MapIntoIter<K, V>,

    /// Constructs an `IntoValues<K, V>` iterator.
    pub static fn new(inner: MapIntoIter<K, V>): IntoValues<K, V> {
        return IntoValues<K, V> { inner: inner };
    }

    /// Yields the next owned value, or `null`.
    pub fn next(*_): V? {
        if (pair := _.inner.next()) {
            return pair.value;
        }
        return null;
    }

    /// Returns the exact number of remaining values.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }
}

// ============================================================================
// MapDrain & MapExtractIf
// ============================================================================

/// A draining iterator over the entries of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::Drain`.
@cfg(FEATURE_MAP_ITER)
pub struct MapDrain<K, V> {
    /// Drained key-value pairs.
    pub pairs: Vec<MapEntryPair<K, V> >,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `MapDrain<K, V>`.
    pub static fn new(pairs: Vec<MapEntryPair<K, V> >): MapDrain<K, V> {
        return MapDrain<K, V> { pairs: pairs, pos: 0 };
    }

    /// Yields the next drained entry, or `null`.
    pub fn next(*_): MapEntryPair<K, V>? {
        if (_.pos >= _.pairs.len) {
            return null;
        }
        let item = _.pairs[_.pos];
        _.pos = _.pos + 1;
        return item;
    }

    /// Returns the exact number of remaining drained entries.
    pub fn len(): usize {
        if (_.pos >= _.pairs.len) {
            return 0;
        }
        return _.pairs.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// A conditional extraction iterator over the entries of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::ExtractIf`.
@cfg(FEATURE_MAP_ITER)
pub struct MapExtractIf<K, V> {
    /// Extracted key-value pairs that matched the predicate.
    pub pairs: Vec<MapEntryPair<K, V> >,
    /// Current cursor index.
    pub pos: usize,

    /// Constructs a `MapExtractIf<K, V>`.
    pub static fn new(pairs: Vec<MapEntryPair<K, V> >): MapExtractIf<K, V> {
        return MapExtractIf<K, V> { pairs: pairs, pos: 0 };
    }

    /// Yields the next extracted entry, or `null`.
    pub fn next(*_): MapEntryPair<K, V>? {
        if (_.pos >= _.pairs.len) {
            return null;
        }
        let item = _.pairs[_.pos];
        _.pos = _.pos + 1;
        return item;
    }

    /// Returns the exact number of remaining extracted entries.
    pub fn len(): usize {
        if (_.pos >= _.pairs.len) {
            return 0;
        }
        return _.pairs.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}
