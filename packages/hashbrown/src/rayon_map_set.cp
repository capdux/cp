// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Rayon-compatible parallel iterators for `HashMap` and `HashSet`:
// `MapParIter`, `MapParIterMut`, `MapParKeys`, `MapParValues`, `MapParValuesMut`,
// `MapIntoParIter`, `MapParDrain`, `SetParIter`, `SetIntoParIter`, `SetParDrain`,
// `SetParDifference`, `SetParIntersection`, `SetParSymmetricDifference`,
// `SetParUnion` migrated 1:1 from hashbrown 0.14.5
// (`src/external_trait_impls/rayon/{map.rs, set.rs}`).

import { MapEntryPair } from "./map_iter.cp";
import { SwissHashMap } from "./map_core.cp";
import { SwissHashSet } from "./set_core.cp";

/// Compile-time feature flag: enables `rayon` parallel iterators for `HashMap` and `HashSet`.
pub const FEATURE_RAYON: bool = true;

// ============================================================================
// HashMap Parallel Iterators (src/external_trait_impls/rayon/map.rs)
// ============================================================================

/// Parallel iterator over shared references to entries of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::rayon::ParIter`.
@cfg(FEATURE_RAYON)
pub struct MapParIter<K, V> {
    /// Captured key-value pairs.
    pub pairs: Vec<MapEntryPair<K, V> >,

    /// Constructs a `MapParIter<K, V>` from `map` (`HashMap::par_iter`).
    pub static fn fromMap(map: SwissHashMap<K, V>): MapParIter<K, V> {
        let it = map.iter();
        return MapParIter<K, V> { pairs: it.pairs };
    }

    /// Returns the number of entries.
    pub fn parLen(): usize {
        return _.pairs.len;
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.pairs.len == 0;
    }

    /// Executes `op(key, value)` on every entry.
    pub fn forEach(op: fn (key: K, value: V)) {
        let i: usize = 0;
        while (i < _.pairs.len) {
            let p = _.pairs[i];
            op(p.key, p.value);
            i = i + 1;
        }
    }

    /// Tests whether any entry satisfies `pred`.
    pub fn any(pred: fn (key: K, value: V) bool): bool {
        let i: usize = 0;
        while (i < _.pairs.len) {
            let p = _.pairs[i];
            if (pred(p.key, p.value)) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    /// Tests whether all entries satisfy `pred`.
    pub fn all(pred: fn (key: K, value: V) bool): bool {
        let i: usize = 0;
        while (i < _.pairs.len) {
            let p = _.pairs[i];
            if (!pred(p.key, p.value)) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Counts entries matching `pred`.
    pub fn countMatching(pred: fn (key: K, value: V) bool): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.pairs.len) {
            let p = _.pairs[i];
            if (pred(p.key, p.value)) {
                c = c + 1;
            }
            i = i + 1;
        }
        return c;
    }

    /// Filters entries by `pred` and collects them into a `Vec<MapEntryPair<K, V> >`.
    pub fn filterCollect(pred: fn (key: K, value: V) bool): Vec<MapEntryPair<K, V> > {
        let out: Vec<MapEntryPair<K, V> > = [];
        let i: usize = 0;
        while (i < _.pairs.len) {
            let p = _.pairs[i];
            if (pred(p.key, p.value)) {
                out.push(p);
            }
            i = i + 1;
        }
        return out;
    }

    /// Collects all entries into a `Vec<MapEntryPair<K, V> >`.
    pub fn collect(): Vec<MapEntryPair<K, V> > {
        let out: Vec<MapEntryPair<K, V> > = [];
        let i: usize = 0;
        while (i < _.pairs.len) {
            out.push(_.pairs[i]);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel iterator over shared references to keys of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::rayon::ParKeys`.
@cfg(FEATURE_RAYON)
pub struct MapParKeys<K, V> {
    /// Backing `MapParIter<K, V>`.
    pub inner: MapParIter<K, V>,

    /// Constructs a `MapParKeys<K, V>` from `map` (`HashMap::par_keys`).
    pub static fn fromMap(map: SwissHashMap<K, V>): MapParKeys<K, V> {
        return MapParKeys<K, V> { inner: MapParIter<K, V>.fromMap(map) };
    }

    /// Returns the number of keys.
    pub fn parLen(): usize {
        return _.inner.parLen();
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.inner.parIsEmpty();
    }

    /// Executes `op` on each key.
    pub fn forEach(op: fn (key: K)) {
        let i: usize = 0;
        while (i < _.inner.pairs.len) {
            op(_.inner.pairs[i].key);
            i = i + 1;
        }
    }

    /// Tests whether any key satisfies `pred`.
    pub fn any(pred: fn (key: K) bool): bool {
        let i: usize = 0;
        while (i < _.inner.pairs.len) {
            if (pred(_.inner.pairs[i].key)) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    /// Tests whether all keys satisfy `pred`.
    pub fn all(pred: fn (key: K) bool): bool {
        let i: usize = 0;
        while (i < _.inner.pairs.len) {
            if (!pred(_.inner.pairs[i].key)) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Collects all keys into a `Vec<K>`.
    pub fn collect(): Vec<K> {
        let out: Vec<K> = [];
        let i: usize = 0;
        while (i < _.inner.pairs.len) {
            out.push(_.inner.pairs[i].key);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel iterator over shared references to values of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::rayon::ParValues`.
@cfg(FEATURE_RAYON)
pub struct MapParValues<K, V> {
    /// Backing `MapParIter<K, V>`.
    pub inner: MapParIter<K, V>,

    /// Constructs a `MapParValues<K, V>` from `map` (`HashMap::par_values`).
    pub static fn fromMap(map: SwissHashMap<K, V>): MapParValues<K, V> {
        return MapParValues<K, V> { inner: MapParIter<K, V>.fromMap(map) };
    }

    /// Returns the number of values.
    pub fn parLen(): usize {
        return _.inner.parLen();
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.inner.parIsEmpty();
    }

    /// Executes `op` on each value.
    pub fn forEach(op: fn (value: V)) {
        let i: usize = 0;
        while (i < _.inner.pairs.len) {
            op(_.inner.pairs[i].value);
            i = i + 1;
        }
    }

    /// Tests whether any value satisfies `pred`.
    pub fn any(pred: fn (value: V) bool): bool {
        let i: usize = 0;
        while (i < _.inner.pairs.len) {
            if (pred(_.inner.pairs[i].value)) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    /// Tests whether all values satisfy `pred`.
    pub fn all(pred: fn (value: V) bool): bool {
        let i: usize = 0;
        while (i < _.inner.pairs.len) {
            if (!pred(_.inner.pairs[i].value)) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Collects all values into a `Vec<V>`.
    pub fn collect(): Vec<V> {
        let out: Vec<V> = [];
        let i: usize = 0;
        while (i < _.inner.pairs.len) {
            out.push(_.inner.pairs[i].value);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel mutable iterator over entries of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::rayon::ParIterMut`.
@cfg(FEATURE_RAYON)
pub struct MapParIterMut<K, V> {
    /// Captured entries.
    pub pairs: Vec<MapEntryPair<K, V> >,
    /// Corresponding bucket indices.
    pub indices: Vec<usize>,

    /// Constructs a `MapParIterMut<K, V>` from `map` (`HashMap::par_iter_mut`).
    pub static fn fromMap(map: SwissHashMap<K, V>): MapParIterMut<K, V> {
        let it = map.iterMut();
        return MapParIterMut<K, V> {
            pairs: it.pairs,
            indices: it.indices,
        };
    }

    /// Returns the number of entries.
    pub fn parLen(): usize {
        return _.pairs.len;
    }

    /// Transforms every entry's value in place using `f(key, value)`.
    pub fn forEachMut(*_, f: fn (key: K, value: V) V) {
        let i: usize = 0;
        while (i < _.pairs.len) {
            let p = _.pairs[i];
            _.pairs[i] = MapEntryPair<K, V>.new(p.key, f(p.key, p.value), p.cached_hash);
            i = i + 1;
        }
    }

    /// Commits modified entries back into `map`.
    pub fn commitTo(map: *SwissHashMap<K, V>) {
        let i: usize = 0;
        while (i < _.pairs.len && i < _.indices.len) {
            let _prev = map.setPairAt(_.indices[i], _.pairs[i]);
            i = i + 1;
        }
    }
}

/// Parallel mutable iterator over values of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::rayon::ParValuesMut`.
@cfg(FEATURE_RAYON)
pub struct MapParValuesMut<K, V> {
    /// Backing `MapParIterMut<K, V>`.
    pub inner: MapParIterMut<K, V>,

    /// Constructs a `MapParValuesMut<K, V>` from `map` (`HashMap::par_values_mut`).
    pub static fn fromMap(map: SwissHashMap<K, V>): MapParValuesMut<K, V> {
        return MapParValuesMut<K, V> { inner: MapParIterMut<K, V>.fromMap(map) };
    }

    /// Returns the number of values.
    pub fn parLen(): usize {
        return _.inner.parLen();
    }

    /// Transforms every value in place using `f(value)`.
    pub fn forEachMut(*_, f: fn (value: V) V) {
        let i: usize = 0;
        while (i < _.inner.pairs.len) {
            let p = _.inner.pairs[i];
            _.inner.pairs[i] = MapEntryPair<K, V>.new(p.key, f(p.value), p.cached_hash);
            i = i + 1;
        }
    }

    /// Commits modified values back into `map`.
    pub fn commitTo(map: *SwissHashMap<K, V>) {
        _.inner.commitTo(map);
    }
}

/// Parallel owning iterator over entries of a consumed `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::rayon::IntoParIter`.
@cfg(FEATURE_RAYON)
pub struct MapIntoParIter<K, V> {
    /// Owned key-value pairs.
    pub pairs: Vec<MapEntryPair<K, V> >,

    /// Constructs a `MapIntoParIter<K, V>` by consuming `map`.
    pub static fn fromMap(map: *SwissHashMap<K, V>): MapIntoParIter<K, V> {
        let it = map.intoIter();
        return MapIntoParIter<K, V> { pairs: it.pairs };
    }

    /// Returns the number of owned entries.
    pub fn parLen(): usize {
        return _.pairs.len;
    }

    /// Executes `op(key, value)` on each owned entry.
    pub fn forEach(op: fn (key: K, value: V)) {
        let i: usize = 0;
        while (i < _.pairs.len) {
            let p = _.pairs[i];
            op(p.key, p.value);
            i = i + 1;
        }
    }

    /// Collects all owned entries into a `Vec<MapEntryPair<K, V> >`.
    pub fn collect(): Vec<MapEntryPair<K, V> > {
        let out: Vec<MapEntryPair<K, V> > = [];
        let i: usize = 0;
        while (i < _.pairs.len) {
            out.push(_.pairs[i]);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel draining iterator over entries of a `HashMap<K, V>`.
///
/// Mirrors `hashbrown::hash_map::rayon::ParDrain`.
@cfg(FEATURE_RAYON)
pub struct MapParDrain<K, V> {
    /// Drained key-value pairs.
    pub pairs: Vec<MapEntryPair<K, V> >,

    /// Constructs a `MapParDrain<K, V>` by draining `map`.
    pub static fn fromMap(map: *SwissHashMap<K, V>): MapParDrain<K, V> {
        let dr = map.drain();
        return MapParDrain<K, V> { pairs: dr.pairs };
    }

    /// Returns the number of drained entries.
    pub fn parLen(): usize {
        return _.pairs.len;
    }

    /// Executes `op(key, value)` on each drained entry.
    pub fn forEach(op: fn (key: K, value: V)) {
        let i: usize = 0;
        while (i < _.pairs.len) {
            let p = _.pairs[i];
            op(p.key, p.value);
            i = i + 1;
        }
    }

    /// Collects all drained entries into a `Vec<MapEntryPair<K, V> >`.
    pub fn collect(): Vec<MapEntryPair<K, V> > {
        let out: Vec<MapEntryPair<K, V> > = [];
        let i: usize = 0;
        while (i < _.pairs.len) {
            out.push(_.pairs[i]);
            i = i + 1;
        }
        return out;
    }
}

// ============================================================================
// HashSet Parallel Iterators (src/external_trait_impls/rayon/set.rs)
// ============================================================================

/// Parallel iterator over shared references to elements of a `HashSet<T>`.
///
/// Mirrors `hashbrown::hash_set::rayon::ParIter`.
@cfg(FEATURE_RAYON)
pub struct SetParIter<T> {
    /// Captured set elements.
    pub items: Vec<T>,

    /// Constructs a `SetParIter<T>` from `set` (`HashSet::par_iter`).
    pub static fn fromSet(set: SwissHashSet<T>): SetParIter<T> {
        let it = set.iter();
        return SetParIter<T> { items: it.items };
    }

    /// Returns the number of elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.items.len == 0;
    }

    /// Executes `op` on each element.
    pub fn forEach(op: fn (item: T)) {
        let i: usize = 0;
        while (i < _.items.len) {
            op(_.items[i]);
            i = i + 1;
        }
    }

    /// Tests whether any element satisfies `pred`.
    pub fn any(pred: fn (item: T) bool): bool {
        let i: usize = 0;
        while (i < _.items.len) {
            if (pred(_.items[i])) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    /// Tests whether all elements satisfy `pred`.
    pub fn all(pred: fn (item: T) bool): bool {
        let i: usize = 0;
        while (i < _.items.len) {
            if (!pred(_.items[i])) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Collects all elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        let out: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            out.push(_.items[i]);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel owning iterator over elements of a consumed `HashSet<T>`.
///
/// Mirrors `hashbrown::hash_set::rayon::IntoParIter`.
@cfg(FEATURE_RAYON)
pub struct SetIntoParIter<T> {
    /// Owned elements.
    pub items: Vec<T>,

    /// Constructs a `SetIntoParIter<T>` by consuming `set`.
    pub static fn fromSet(set: *SwissHashSet<T>): SetIntoParIter<T> {
        let it = set.intoIter();
        return SetIntoParIter<T> { items: it.items };
    }

    /// Returns the number of owned elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Executes `op` on each element.
    pub fn forEach(op: fn (item: T)) {
        let i: usize = 0;
        while (i < _.items.len) {
            op(_.items[i]);
            i = i + 1;
        }
    }

    /// Collects all elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        let out: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            out.push(_.items[i]);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel draining iterator over elements of a `HashSet<T>`.
///
/// Mirrors `hashbrown::hash_set::rayon::ParDrain`.
@cfg(FEATURE_RAYON)
pub struct SetParDrain<T> {
    /// Drained elements.
    pub items: Vec<T>,

    /// Constructs a `SetParDrain<T>` by draining `set`.
    pub static fn fromSet(set: *SwissHashSet<T>): SetParDrain<T> {
        let dr = set.drain();
        return SetParDrain<T> { items: dr.items };
    }

    /// Returns the number of drained elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Executes `op` on each drained element.
    pub fn forEach(op: fn (item: T)) {
        let i: usize = 0;
        while (i < _.items.len) {
            op(_.items[i]);
            i = i + 1;
        }
    }

    /// Collects all drained elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        let out: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            out.push(_.items[i]);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel iterator over the difference of two `HashSet<T>`s (`self \ other`).
///
/// Mirrors `hashbrown::hash_set::rayon::ParDifference`.
@cfg(FEATURE_RAYON)
pub struct SetParDifference<T> {
    /// Elements in `self \ other`.
    pub items: Vec<T>,

    /// Constructs a `SetParDifference<T>` from `lhs` and `rhs`.
    pub static fn fromSets(lhs: SwissHashSet<T>, rhs: SwissHashSet<T>): SetParDifference<T> {
        let d = lhs.difference(rhs);
        return SetParDifference<T> { items: d.items };
    }

    /// Returns the number of elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Executes `op` on each element.
    pub fn forEach(op: fn (item: T)) {
        let i: usize = 0;
        while (i < _.items.len) {
            op(_.items[i]);
            i = i + 1;
        }
    }

    /// Collects all elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        let out: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            out.push(_.items[i]);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel iterator over the intersection of two `HashSet<T>`s (`self ∩ other`).
///
/// Mirrors `hashbrown::hash_set::rayon::ParIntersection`.
@cfg(FEATURE_RAYON)
pub struct SetParIntersection<T> {
    /// Elements in `self ∩ other`.
    pub items: Vec<T>,

    /// Constructs a `SetParIntersection<T>` from `lhs` and `rhs`.
    pub static fn fromSets(lhs: SwissHashSet<T>, rhs: SwissHashSet<T>): SetParIntersection<T> {
        let inter = lhs.intersection(rhs);
        return SetParIntersection<T> { items: inter.items };
    }

    /// Returns the number of elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Executes `op` on each element.
    pub fn forEach(op: fn (item: T)) {
        let i: usize = 0;
        while (i < _.items.len) {
            op(_.items[i]);
            i = i + 1;
        }
    }

    /// Collects all elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        let out: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            out.push(_.items[i]);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel iterator over the symmetric difference of two `HashSet<T>`s.
///
/// Mirrors `hashbrown::hash_set::rayon::ParSymmetricDifference`.
@cfg(FEATURE_RAYON)
pub struct SetParSymmetricDifference<T> {
    /// Elements in `(self \ other) ∪ (other \ self)`.
    pub items: Vec<T>,

    /// Constructs a `SetParSymmetricDifference<T>` from `lhs` and `rhs`.
    pub static fn fromSets(lhs: SwissHashSet<T>, rhs: SwissHashSet<T>): SetParSymmetricDifference<T> {
        let sym = lhs.symmetricDifference(rhs);
        return SetParSymmetricDifference<T> { items: sym.items };
    }

    /// Returns the number of elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Executes `op` on each element.
    pub fn forEach(op: fn (item: T)) {
        let i: usize = 0;
        while (i < _.items.len) {
            op(_.items[i]);
            i = i + 1;
        }
    }

    /// Collects all elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        let out: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            out.push(_.items[i]);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel iterator over the union of two `HashSet<T>`s (`self ∪ other`).
///
/// Mirrors `hashbrown::hash_set::rayon::ParUnion`.
@cfg(FEATURE_RAYON)
pub struct SetParUnion<T> {
    /// Elements in `self ∪ other`.
    pub items: Vec<T>,

    /// Constructs a `SetParUnion<T>` from `lhs` and `rhs`.
    pub static fn fromSets(lhs: SwissHashSet<T>, rhs: SwissHashSet<T>): SetParUnion<T> {
        let u = lhs.unionSet(rhs);
        return SetParUnion<T> { items: u.items };
    }

    /// Returns the number of elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Executes `op` on each element.
    pub fn forEach(op: fn (item: T)) {
        let i: usize = 0;
        while (i < _.items.len) {
            op(_.items[i]);
            i = i + 1;
        }
    }

    /// Collects all elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        let out: Vec<T> = [];
        let i: usize = 0;
        while (i < _.items.len) {
            out.push(_.items[i]);
            i = i + 1;
        }
        return out;
    }
}
