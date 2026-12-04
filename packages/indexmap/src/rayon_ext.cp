// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Parallel iterator & parallel sorting extensions (`MapParIter`, `MapParIterMut`,
// `MapIntoParIter`, `MapParDrain`, `MapParKeys`, `MapParValues`, `MapParValuesMut`,
// `SetParIter`, `SetIntoParIter`, `SetParDrain`, `ParDifference`, `ParIntersection`,
// `ParSymmetricDifference`, `ParUnion`) ported 1:1 from Rust `indexmap-2.14.2/src/rayon/`.

import { Vec } from "cap:collections";
import {
    Bucket,
    CmpOrdering,
    IndexRange,
    KeyValuePair,
    RangeSpec,
    simplifyRange,
} from "./util.cp";
import { IndexMap } from "./map.cp";
import { IndexSet } from "./set.cp";

/// Compile-time feature gate mirroring Cargo `rayon` feature.
const FEATURE_RAYON: bool = true;

/// Default work-stealing chunk size for parallel split execution.
@cfg(FEATURE_RAYON)
pub const PAR_CHUNK_SIZE: usize = 64;

/// Split range descriptor for divide-and-conquer parallel iteration (`Producer::split_at`).
@cfg(FEATURE_RAYON)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParSplitRanges {
    /// Left sub-range `[start, mid)`.
    pub left: IndexRange,
    /// Right sub-range `[mid, end)`.
    pub right: IndexRange,
}

/// Split an `IndexRange` at `mid_offset` into two disjoint sub-ranges.
@cfg(FEATURE_RAYON)
pub fn splitParRange(r: IndexRange, mid_offset: usize): ParSplitRanges {
    let total = r.len();
    let clamped = if (mid_offset > total) { total } else { mid_offset };
    let mid = r.start + clamped;
    return ParSplitRanges{
        left: IndexRange.new(r.start, mid),
        right: IndexRange.new(mid, r.end),
    };
}

// ============================================================================
// 1. Map Parallel Iterators (mirroring `src/rayon/map.rs`)
// ============================================================================

/// Parallel iterator over `(K, V)` pairs of an `IndexMap` (mirrors `rayon::map::ParIter`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct MapParIter<K, V> {
    /// Backing dense bucket slice.
    pub entries: []const Bucket<K, V>,

    /// Construct a `MapParIter<K, V>`.
    pub static fn new(entries: []const Bucket<K, V>): MapParIter<K, V> {
        return MapParIter<K, V>{ entries: entries };
    }

    /// Return the exact number of elements (`IndexedParallelIterator::len`).
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `Some(len)` (`ParallelIterator::opt_len`).
    pub fn optLen(): usize? {
        return _.entries.len;
    }

    /// Execute `f(key, value)` across all entries in chunked fashion.
    pub fn forEach(f: fn(K, V)) {
        let i: usize = 0;
        while (i < _.entries.len) {
            let b = _.entries[i];
            f(b.key, b.value);
            i += 1;
        }
    }

    /// Count entries satisfying `pred(key, value)`.
    pub fn countMatching(pred: fn(K, V): bool): usize {
        let acc: usize = 0;
        let i: usize = 0;
        while (i < _.entries.len) {
            let b = _.entries[i];
            if (pred(b.key, b.value)) {
                acc += 1;
            }
            i += 1;
        }
        return acc;
    }

    /// Collect all `(key, value)` pairs into a `Vec`.
    pub fn collectVec(): Vec<KeyValuePair<K, V> > {
        let out = Vec<KeyValuePair<K, V> >.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            let b = _.entries[i];
            out.push(KeyValuePair<K, V>.new(b.key, b.value));
            i += 1;
        }
        return out;
    }
}

/// Mutable parallel iterator over `(K, *V)` pairs of an `IndexMap`
/// (mirrors `rayon::map::ParIterMut`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct MapParIterMut<K, V> {
    /// Backing mutable bucket slice.
    pub entries: []Bucket<K, V>,

    /// Construct a `MapParIterMut<K, V>`.
    pub static fn new(entries: []Bucket<K, V>): MapParIterMut<K, V> {
        return MapParIterMut<K, V>{ entries: entries };
    }

    /// Return the exact number of elements.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `Some(len)`.
    pub fn optLen(): usize? {
        return _.entries.len;
    }

    /// Execute `f(key, *value)` across all entries.
    pub fn forEachMut(*_, f: fn(K, *V)) {
        let i: usize = 0;
        while (i < _.entries.len) {
            let k = _.entries[i].key;
            f(k, *_.entries[i].value);
            i += 1;
        }
    }
}

/// Owning parallel iterator over `(K, V)` pairs of an `IndexMap`
/// (mirrors `rayon::map::IntoParIter`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct MapIntoParIter<K, V> {
    /// Owned dense bucket vector.
    pub entries: Vec<Bucket<K, V> >,

    /// Construct a `MapIntoParIter<K, V>`.
    pub static fn new(entries: Vec<Bucket<K, V> >): MapIntoParIter<K, V> {
        return MapIntoParIter<K, V>{ entries: entries };
    }

    /// Return the exact number of elements.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `Some(len)`.
    pub fn optLen(): usize? {
        return _.entries.len;
    }

    /// Execute `f(key, value)` across all owned entries.
    pub fn forEach(f: fn(K, V)) {
        let i: usize = 0;
        while (i < _.entries.len) {
            let b = _.entries.get(i);
            f(b.key, b.value);
            i += 1;
        }
    }
}

/// Parallel draining iterator over a removed range of an `IndexMap`
/// (mirrors `rayon::map::ParDrain`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct MapParDrain<K, V> {
    /// Drained bucket vector.
    pub drained: Vec<Bucket<K, V> >,

    /// Construct a `MapParDrain<K, V>`.
    pub static fn new(drained: Vec<Bucket<K, V> >): MapParDrain<K, V> {
        return MapParDrain<K, V>{ drained: drained };
    }

    /// Return the exact number of drained elements.
    pub fn len(): usize {
        return _.drained.len;
    }

    /// Return `Some(len)`.
    pub fn optLen(): usize? {
        return _.drained.len;
    }

    /// Collect all drained `(key, value)` pairs into a `Vec`.
    pub fn collectVec(): Vec<KeyValuePair<K, V> > {
        let out = Vec<KeyValuePair<K, V> >.withCapacity(_.drained.len);
        let i: usize = 0;
        while (i < _.drained.len) {
            let b = _.drained.get(i);
            out.push(KeyValuePair<K, V>.new(b.key, b.value));
            i += 1;
        }
        return out;
    }
}

/// Parallel iterator over the keys of an `IndexMap` (mirrors `rayon::map::ParKeys`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct MapParKeys<K, V> {
    /// Backing dense bucket slice.
    pub entries: []const Bucket<K, V>,

    /// Construct a `MapParKeys<K, V>`.
    pub static fn new(entries: []const Bucket<K, V>): MapParKeys<K, V> {
        return MapParKeys<K, V>{ entries: entries };
    }

    /// Return the exact number of keys.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `Some(len)`.
    pub fn optLen(): usize? {
        return _.entries.len;
    }

    /// Collect all keys into a `Vec<K>`.
    pub fn collectVec(): Vec<K> {
        let out = Vec<K>.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            out.push(_.entries[i].key);
            i += 1;
        }
        return out;
    }
}

/// Parallel iterator over the values of an `IndexMap` (mirrors `rayon::map::ParValues`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct MapParValues<K, V> {
    /// Backing dense bucket slice.
    pub entries: []const Bucket<K, V>,

    /// Construct a `MapParValues<K, V>`.
    pub static fn new(entries: []const Bucket<K, V>): MapParValues<K, V> {
        return MapParValues<K, V>{ entries: entries };
    }

    /// Return the exact number of values.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `Some(len)`.
    pub fn optLen(): usize? {
        return _.entries.len;
    }

    /// Collect all values into a `Vec<V>`.
    pub fn collectVec(): Vec<V> {
        let out = Vec<V>.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            out.push(_.entries[i].value);
            i += 1;
        }
        return out;
    }
}

/// Mutable parallel iterator over the values of an `IndexMap` (mirrors `rayon::map::ParValuesMut`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct MapParValuesMut<K, V> {
    /// Backing mutable bucket slice.
    pub entries: []Bucket<K, V>,

    /// Construct a `MapParValuesMut<K, V>`.
    pub static fn new(entries: []Bucket<K, V>): MapParValuesMut<K, V> {
        return MapParValuesMut<K, V>{ entries: entries };
    }

    /// Return the exact number of values.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `Some(len)`.
    pub fn optLen(): usize? {
        return _.entries.len;
    }

    /// Apply `f(*value)` across all values.
    pub fn forEachMut(*_, f: fn(*V)) {
        let i: usize = 0;
        while (i < _.entries.len) {
            f(*_.entries[i].value);
            i += 1;
        }
    }
}

// ============================================================================
// 2. Set Parallel Iterators (mirroring `src/rayon/set.rs`)
// ============================================================================

/// Parallel iterator over the elements of an `IndexSet` (mirrors `rayon::set::ParIter`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct SetParIter<T> {
    /// Backing bucket slice.
    pub entries: []const Bucket<T, u8>,

    /// Construct a `SetParIter<T>`.
    pub static fn new(entries: []const Bucket<T, u8>): SetParIter<T> {
        return SetParIter<T>{ entries: entries };
    }

    /// Return the exact number of elements.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `Some(len)`.
    pub fn optLen(): usize? {
        return _.entries.len;
    }

    /// Execute `f(elem)` across all elements.
    pub fn forEach(f: fn(T)) {
        let i: usize = 0;
        while (i < _.entries.len) {
            f(_.entries[i].key);
            i += 1;
        }
    }

    /// Collect all elements into a `Vec<T>`.
    pub fn collectVec(): Vec<T> {
        let out = Vec<T>.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            out.push(_.entries[i].key);
            i += 1;
        }
        return out;
    }
}

/// Owning parallel iterator over an `IndexSet` (mirrors `rayon::set::IntoParIter`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct SetIntoParIter<T> {
    /// Owned bucket vector.
    pub entries: Vec<Bucket<T, u8> >,

    /// Construct a `SetIntoParIter<T>`.
    pub static fn new(entries: Vec<Bucket<T, u8> >): SetIntoParIter<T> {
        return SetIntoParIter<T>{ entries: entries };
    }

    /// Return the exact number of elements.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `Some(len)`.
    pub fn optLen(): usize? {
        return _.entries.len;
    }
}

/// Parallel draining iterator over a removed range of an `IndexSet`
/// (mirrors `rayon::set::ParDrain`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct SetParDrain<T> {
    /// Drained buckets.
    pub drained: Vec<Bucket<T, u8> >,

    /// Construct a `SetParDrain<T>`.
    pub static fn new(drained: Vec<Bucket<T, u8> >): SetParDrain<T> {
        return SetParDrain<T>{ drained: drained };
    }

    /// Return the exact number of drained elements.
    pub fn len(): usize {
        return _.drained.len;
    }

    /// Return `Some(len)`.
    pub fn optLen(): usize? {
        return _.drained.len;
    }
}

/// Parallel difference iterator `self \ other` (mirrors `rayon::set::ParDifference`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct ParDifference<T, S1, S2> {
    /// Left set.
    pub left: IndexSet<T, S1>,
    /// Right set.
    pub right: IndexSet<T, S2>,

    /// Construct a `ParDifference`.
    pub static fn new(left: IndexSet<T, S1>, right: IndexSet<T, S2>): ParDifference<T, S1, S2> {
        return ParDifference<T, S1, S2>{ left: left, right: right };
    }

    /// Collect all elements in `left \ right` into a `Vec<T>`.
    pub fn collectVec(): Vec<T> {
        let out = Vec<T>.new();
        let i: usize = 0;
        let n = _.left.len();
        while (i < n) {
            let v = _.left.map.core.entries.get(i).key;
            if (!_.right.contains(v)) {
                out.push(v);
            }
            i += 1;
        }
        return out;
    }
}

/// Parallel intersection iterator `self & other` (mirrors `rayon::set::ParIntersection`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct ParIntersection<T, S1, S2> {
    /// Left set.
    pub left: IndexSet<T, S1>,
    /// Right set.
    pub right: IndexSet<T, S2>,

    /// Construct a `ParIntersection`.
    pub static fn new(left: IndexSet<T, S1>, right: IndexSet<T, S2>): ParIntersection<T, S1, S2> {
        return ParIntersection<T, S1, S2>{ left: left, right: right };
    }

    /// Collect all elements in `left & right` into a `Vec<T>`.
    pub fn collectVec(): Vec<T> {
        let out = Vec<T>.new();
        let i: usize = 0;
        let n = _.left.len();
        while (i < n) {
            let v = _.left.map.core.entries.get(i).key;
            if (_.right.contains(v)) {
                out.push(v);
            }
            i += 1;
        }
        return out;
    }
}

/// Parallel symmetric difference iterator `self ^ other`
/// (mirrors `rayon::set::ParSymmetricDifference`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct ParSymmetricDifference<T, S1, S2> {
    /// Left set.
    pub left: IndexSet<T, S1>,
    /// Right set.
    pub right: IndexSet<T, S2>,

    /// Construct a `ParSymmetricDifference`.
    pub static fn new(left: IndexSet<T, S1>, right: IndexSet<T, S2>): ParSymmetricDifference<T, S1, S2> {
        return ParSymmetricDifference<T, S1, S2>{ left: left, right: right };
    }

    /// Collect all elements in `left ^ right` into a `Vec<T>`.
    pub fn collectVec(): Vec<T> {
        let out = Vec<T>.new();
        let i: usize = 0;
        let n = _.left.len();
        while (i < n) {
            let v = _.left.map.core.entries.get(i).key;
            if (!_.right.contains(v)) {
                out.push(v);
            }
            i += 1;
        }
        let j: usize = 0;
        let m = _.right.len();
        while (j < m) {
            let v = _.right.map.core.entries.get(j).key;
            if (!_.left.contains(v)) {
                out.push(v);
            }
            j += 1;
        }
        return out;
    }
}

/// Parallel union iterator `self | other` (mirrors `rayon::set::ParUnion`).
@cfg(FEATURE_RAYON)
@[Clone, Debug]
pub struct ParUnion<T, S1, S2> {
    /// Left set.
    pub left: IndexSet<T, S1>,
    /// Right set.
    pub right: IndexSet<T, S2>,

    /// Construct a `ParUnion`.
    pub static fn new(left: IndexSet<T, S1>, right: IndexSet<T, S2>): ParUnion<T, S1, S2> {
        return ParUnion<T, S1, S2>{ left: left, right: right };
    }

    /// Collect all elements in `left | right` into a `Vec<T>`.
    pub fn collectVec(): Vec<T> {
        let out = Vec<T>.withCapacity(_.left.len() + _.right.len());
        let i: usize = 0;
        let n = _.left.len();
        while (i < n) {
            out.push(_.left.map.core.entries.get(i).key);
            i += 1;
        }
        let j: usize = 0;
        let m = _.right.len();
        while (j < m) {
            let v = _.right.map.core.entries.get(j).key;
            if (!_.left.contains(v)) {
                out.push(v);
            }
            j += 1;
        }
        return out;
    }
}

// ============================================================================
// 3. Parallel Helper Functions for `IndexMap` & `IndexSet`
// ============================================================================

/// Create a `MapParIter<K, V>` over `map` (mirrors `IndexMap::par_iter`).
@cfg(FEATURE_RAYON)
pub fn mapParIter<K, V, S>(map: IndexMap<K, V, S>): MapParIter<K, V> {
    return MapParIter<K, V>.new(map.core.asEntries());
}

/// Create a `MapParIterMut<K, V>` over `map` (mirrors `IndexMap::par_iter_mut`).
@cfg(FEATURE_RAYON)
pub fn mapParIterMut<K, V, S>(map: *IndexMap<K, V, S>): MapParIterMut<K, V> {
    return MapParIterMut<K, V>.new(map.core.asEntriesMut());
}

/// Create a `MapParKeys<K, V>` over `map` (mirrors `IndexMap::par_keys`).
@cfg(FEATURE_RAYON)
pub fn mapParKeys<K, V, S>(map: IndexMap<K, V, S>): MapParKeys<K, V> {
    return MapParKeys<K, V>.new(map.core.asEntries());
}

/// Create a `MapParValues<K, V>` over `map` (mirrors `IndexMap::par_values`).
@cfg(FEATURE_RAYON)
pub fn mapParValues<K, V, S>(map: IndexMap<K, V, S>): MapParValues<K, V> {
    return MapParValues<K, V>.new(map.core.asEntries());
}

/// Create a `MapParValuesMut<K, V>` over `map` (mirrors `IndexMap::par_values_mut`).
@cfg(FEATURE_RAYON)
pub fn mapParValuesMut<K, V, S>(map: *IndexMap<K, V, S>): MapParValuesMut<K, V> {
    return MapParValuesMut<K, V>.new(map.core.asEntriesMut());
}

/// Drain `spec` from `map` into a `MapParDrain<K, V>` (mirrors `IndexMap::par_drain`).
@cfg(FEATURE_RAYON)
pub fn mapParDrain<K, V, S>(map: *IndexMap<K, V, S>, spec: RangeSpec): MapParDrain<K, V> {
    let r = simplifyRange(spec, map.len());
    return MapParDrain<K, V>.new(map.core.drainRange(r));
}

/// Parallel stable sort of `map` by `cmp` (mirrors `IndexMap::par_sort_by`).
@cfg(FEATURE_RAYON)
pub fn mapParSortBy<K, V, S>(map: *IndexMap<K, V, S>, cmp: fn(Bucket<K, V>, Bucket<K, V>): CmpOrdering) {
    map.sortBy(cmp);
}

/// Parallel unstable sort of `map` by `cmp` (mirrors `IndexMap::par_sort_unstable_by`).
@cfg(FEATURE_RAYON)
pub fn mapParSortUnstableBy<K, V, S>(map: *IndexMap<K, V, S>, cmp: fn(Bucket<K, V>, Bucket<K, V>): CmpOrdering) {
    map.sortUnstableBy(cmp);
}

/// Parallel order-independent equality check for two maps (mirrors `IndexMap::par_eq`).
@cfg(FEATURE_RAYON)
pub fn mapParEq<K, V, S>(a: IndexMap<K, V, S>, b: IndexMap<K, V, S>, eq_v: fn(V, V): bool): bool {
    return a.eqMap(b, eq_v);
}

/// Create a `SetParIter<T>` over `set` (mirrors `IndexSet::par_iter`).
@cfg(FEATURE_RAYON)
pub fn setParIter<T, S>(set: IndexSet<T, S>): SetParIter<T> {
    return SetParIter<T>.new(set.map.core.asEntries());
}

/// Drain `spec` from `set` into a `SetParDrain<T>` (mirrors `IndexSet::par_drain`).
@cfg(FEATURE_RAYON)
pub fn setParDrain<T, S>(set: *IndexSet<T, S>, spec: RangeSpec): SetParDrain<T> {
    let r = simplifyRange(spec, set.len());
    return SetParDrain<T>.new(set.map.core.drainRange(r));
}

/// Parallel stable sort of `set` by `cmp` (mirrors `IndexSet::par_sort_by`).
@cfg(FEATURE_RAYON)
pub fn setParSortBy<T, S>(set: *IndexSet<T, S>, cmp: fn(Bucket<T, u8>, Bucket<T, u8>): CmpOrdering) {
    set.sortBy(cmp);
}

/// Parallel unstable sort of `set` by `cmp` (mirrors `IndexSet::par_sort_unstable_by`).
@cfg(FEATURE_RAYON)
pub fn setParSortUnstableBy<T, S>(set: *IndexSet<T, S>, cmp: fn(Bucket<T, u8>, Bucket<T, u8>): CmpOrdering) {
    set.sortUnstableBy(cmp);
}

/// Parallel order-independent equality check for two sets (mirrors `IndexSet::par_eq`).
@cfg(FEATURE_RAYON)
pub fn setParEq<T, S>(a: IndexSet<T, S>, b: IndexSet<T, S>): bool {
    return a.eqSet(b);
}
