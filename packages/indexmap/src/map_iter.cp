// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Complete suite of `IndexMap` iterators (`MapIter`, `MapIterMut`, `MapIterMut2`,
// `MapIntoIter`, `MapDrain`, `MapKeys`, `MapIntoKeys`, `MapValues`, `MapValuesMut`,
// `MapIntoValues`, `MapSplice`, `MapExtractIf`) ported 1:1 from Rust
// `indexmap-2.14.2/src/map/iter.rs`.

import { Vec } from "cap:collections";
import {
    Bucket,
    IndexRange,
    KeyValuePair,
} from "./util.cp";
import { Core, ExtractCore } from "./inner_core.cp";
import { MapSlice, MapSliceMut } from "./map_slice.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

/// Size-hint pair `(lower, upper?)` mirroring Rust `Iterator::size_hint`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeHint {
    /// Minimum number of elements remaining.
    pub lower: usize,
    /// Optional exact upper bound on remaining elements.
    pub upper: usize?,

    /// Construct an exact `SizeHint(n, Some(n))`.
    pub static fn exact(n: usize): SizeHint {
        return SizeHint{ lower: n, upper: n };
    }

    /// Construct a bounded `SizeHint(lower, Some(upper))`.
    pub static fn bounded(lower: usize, upper: usize): SizeHint {
        return SizeHint{ lower: lower, upper: upper };
    }
}

// ============================================================================
// 1. `MapIter<K, V>` — mirroring `indexmap::map::Iter<'a, K, V>`
// ============================================================================

/// Double-ended iterator over the `(K, V)` entries of an `IndexMap`.
@[Clone, Debug]
pub struct MapIter<K, V> {
    /// Underlying bucket slice.
    pub entries: []const Bucket<K, V>,
    /// Front cursor (inclusive).
    pub front: usize,
    /// Back cursor (exclusive).
    pub back: usize,

    /// Construct a `MapIter` over `entries`.
    pub static fn new(entries: []const Bucket<K, V>): MapIter<K, V> {
        return MapIter<K, V>{ entries: entries, front: 0, back: entries.len };
    }

    /// Return the remaining unvisited sub-slice as a `MapSlice<K, V>`.
    pub fn asSlice(): MapSlice<K, V> {
        return MapSlice<K, V>.fromSlice(_.entries[_.front.._.back]);
    }

    /// Return the exact number of remaining elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if the iterator has no remaining elements.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Advance from the front and return the next `(K, V)` pair, or `null`.
    pub fn next(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        let b = _.entries[_.front];
        _.front += 1;
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Advance from the back and return the last `(K, V)` pair, or `null`.
    pub fn nextBack(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        let b = _.entries[_.back];
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Skip `n` elements from the front and return the `(n + 1)`-th element.
    pub fn nth(*_, n: usize): KeyValuePair<K, V>? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }

    /// Skip `n` elements from the back and return the `(n + 1)`-th element from the back.
    pub fn nthBack(*_, n: usize): KeyValuePair<K, V>? {
        if (n >= _.len()) {
            _.back = _.front;
            return null;
        }
        _.back -= n;
        return _.nextBack();
    }

    /// Consume the iterator and return the last remaining element.
    pub fn last(*_): KeyValuePair<K, V>? {
        return _.nextBack();
    }

    /// Return the number of remaining elements and exhaust the iterator.
    pub fn count(*_): usize {
        let c = _.len();
        _.front = _.back;
        return c;
    }

    /// Collect all remaining `(K, V)` pairs into a `Vec`.
    pub fn collectVec(*_): Vec<KeyValuePair<K, V> > {
        let out = Vec<KeyValuePair<K, V> >.withCapacity(_.len());
        while (item := _.next()) {
            out.push(item);
        }
        return out;
    }
}

// ============================================================================
// 2. `MapIterMut<K, V>` — mirroring `indexmap::map::IterMut<'a, K, V>`
// ============================================================================

/// Mutable double-ended iterator over an `IndexMap` yielding `(K, *V)` access.
@[Clone, Debug]
pub struct MapIterMut<K, V> {
    /// Underlying mutable bucket slice.
    pub entries: []Bucket<K, V>,
    /// Front cursor (inclusive).
    pub front: usize,
    /// Back cursor (exclusive).
    pub back: usize,

    /// Construct a `MapIterMut` over `entries`.
    pub static fn new(entries: []Bucket<K, V>): MapIterMut<K, V> {
        return MapIterMut<K, V>{ entries: entries, front: 0, back: entries.len };
    }

    /// Return the remaining unvisited elements as a read-only `MapSlice<K, V>`.
    pub fn asSlice(): MapSlice<K, V> {
        return MapSlice<K, V>.fromSlice(_.entries[_.front.._.back]);
    }

    /// Return the remaining unvisited elements as a mutable `MapSliceMut<K, V>`.
    pub fn asMutSlice(*_): MapSliceMut<K, V> {
        return MapSliceMut<K, V>.fromSliceMut(_.entries[_.front.._.back]);
    }

    /// Return the exact number of remaining elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Advance from the front and return the next `Bucket<K, V>` index (or `null`).
    pub fn nextBucket(*_): Bucket<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        let b = _.entries[_.front];
        _.front += 1;
        return b;
    }

    /// Apply a mutator `f(key, *value)` to every remaining entry in forward order.
    pub fn forEachMut(*_, f: fn(K, *V)) {
        while (_.front < _.back) {
            let k = _.entries[_.front].key;
            f(k, *_.entries[_.front].value);
            _.front += 1;
        }
    }

    /// Apply a mutator `f(key, *value)` to every remaining entry in reverse order.
    pub fn forEachMutRev(*_, f: fn(K, *V)) {
        while (_.front < _.back) {
            _.back -= 1;
            let k = _.entries[_.back].key;
            f(k, *_.entries[_.back].value);
        }
    }
}

// ============================================================================
// 3. `MapIterMut2<K, V>` — mirroring `indexmap::map::IterMut2<'a, K, V>`
// ============================================================================

/// Mutable double-ended iterator yielding mutable access to BOTH keys and values.
///
/// Created by `MutableKeys::iter_mut2`. Mirrors `indexmap::map::IterMut2<'a, K, V>`.
@[Clone, Debug]
pub struct MapIterMut2<K, V> {
    /// Underlying mutable bucket slice.
    pub entries: []Bucket<K, V>,
    /// Front cursor (inclusive).
    pub front: usize,
    /// Back cursor (exclusive).
    pub back: usize,

    /// Construct a `MapIterMut2` over `entries`.
    pub static fn new(entries: []Bucket<K, V>): MapIterMut2<K, V> {
        return MapIterMut2<K, V>{ entries: entries, front: 0, back: entries.len };
    }

    /// Return the exact number of remaining elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Apply `f(*key, *value)` to every remaining entry in forward order.
    pub fn forEachMut2(*_, f: fn(*K, *V)) {
        while (_.front < _.back) {
            f(*_.entries[_.front].key, *_.entries[_.front].value);
            _.front += 1;
        }
    }

    /// Apply `f(*key, *value)` to every remaining entry in reverse order.
    pub fn forEachMut2Rev(*_, f: fn(*K, *V)) {
        while (_.front < _.back) {
            _.back -= 1;
            f(*_.entries[_.back].key, *_.entries[_.back].value);
        }
    }
}

// ============================================================================
// 4. `MapIntoIter<K, V>` — mirroring `indexmap::map::IntoIter<K, V>`
// ============================================================================

/// Owning double-ended iterator over the `(K, V)` entries of an `IndexMap`.
@[Clone, Debug]
pub struct MapIntoIter<K, V> {
    /// Owned dense bucket vector.
    pub entries: Vec<Bucket<K, V> >,
    /// Front cursor (inclusive).
    pub front: usize,
    /// Back cursor (exclusive).
    pub back: usize,

    /// Construct a `MapIntoIter` from owned buckets.
    pub static fn new(entries: Vec<Bucket<K, V> >): MapIntoIter<K, V> {
        let total = entries.len;
        return MapIntoIter<K, V>{ entries: entries, front: 0, back: total };
    }

    /// Return the remaining unvisited elements as a `MapSlice<K, V>`.
    pub fn asSlice(): MapSlice<K, V> {
        let s = _.entries.asSlice();
        return MapSlice<K, V>.fromSlice(s[_.front.._.back]);
    }

    /// Return the exact number of remaining elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Advance from the front and return the next `(K, V)`.
    pub fn next(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        let b = _.entries.get(_.front);
        _.front += 1;
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Advance from the back and return the last `(K, V)`.
    pub fn nextBack(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        let b = _.entries.get(_.back);
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Skip `n` from front and return next element.
    pub fn nth(*_, n: usize): KeyValuePair<K, V>? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }

    /// Skip `n` from back and return next element from back.
    pub fn nthBack(*_, n: usize): KeyValuePair<K, V>? {
        if (n >= _.len()) {
            _.back = _.front;
            return null;
        }
        _.back -= n;
        return _.nextBack();
    }

    /// Return the last remaining element.
    pub fn last(*_): KeyValuePair<K, V>? {
        return _.nextBack();
    }

    /// Collect all remaining `(K, V)` pairs into a `Vec`.
    pub fn collectVec(*_): Vec<KeyValuePair<K, V> > {
        let out = Vec<KeyValuePair<K, V> >.withCapacity(_.len());
        while (item := _.next()) {
            out.push(item);
        }
        return out;
    }
}

// ============================================================================
// 5. `MapDrain<K, V>` — mirroring `indexmap::map::Drain<'a, K, V>`
// ============================================================================

/// Draining double-ended iterator over a removed range of an `IndexMap`.
@[Clone, Debug]
pub struct MapDrain<K, V> {
    /// Drained buckets removed from the map.
    pub drained: Vec<Bucket<K, V> >,
    /// Front cursor (inclusive).
    pub front: usize,
    /// Back cursor (exclusive).
    pub back: usize,

    /// Construct a `MapDrain` from a drained bucket vector.
    pub static fn new(drained: Vec<Bucket<K, V> >): MapDrain<K, V> {
        let total = drained.len;
        return MapDrain<K, V>{ drained: drained, front: 0, back: total };
    }

    /// Return the remaining unconsumed drained entries as a `MapSlice<K, V>`.
    pub fn asSlice(): MapSlice<K, V> {
        let s = _.drained.asSlice();
        return MapSlice<K, V>.fromSlice(s[_.front.._.back]);
    }

    /// Return the exact number of remaining elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Advance from the front and yield the next drained `(K, V)`.
    pub fn next(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        let b = _.drained.get(_.front);
        _.front += 1;
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Advance from the back and yield the last drained `(K, V)`.
    pub fn nextBack(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        let b = _.drained.get(_.back);
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Collect all remaining drained pairs into a `Vec`.
    pub fn collectVec(*_): Vec<KeyValuePair<K, V> > {
        let out = Vec<KeyValuePair<K, V> >.withCapacity(_.len());
        while (item := _.next()) {
            out.push(item);
        }
        return out;
    }
}

// ============================================================================
// 6. `MapKeys<K, V>` & `MapIntoKeys<K, V>` — mirroring `Keys` / `IntoKeys`
// ============================================================================

/// Double-ended iterator over the keys of an `IndexMap`.
@[Clone, Debug]
pub struct MapKeys<K, V> {
    /// Underlying bucket slice.
    pub entries: []const Bucket<K, V>,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `MapKeys` iterator over `entries`.
    pub static fn new(entries: []const Bucket<K, V>): MapKeys<K, V> {
        return MapKeys<K, V>{ entries: entries, front: 0, back: entries.len };
    }

    /// Return the exact number of remaining keys.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Advance from the front and return the next key.
    pub fn next(*_): K? {
        if (_.front >= _.back) {
            return null;
        }
        let k = _.entries[_.front].key;
        _.front += 1;
        return k;
    }

    /// Advance from the back and return the last key.
    pub fn nextBack(*_): K? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.entries[_.back].key;
    }

    /// Skip `n` keys from the front and return the next key.
    pub fn nth(*_, n: usize): K? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }

    /// Skip `n` keys from the back and return the next key from the back.
    pub fn nthBack(*_, n: usize): K? {
        if (n >= _.len()) {
            _.back = _.front;
            return null;
        }
        _.back -= n;
        return _.nextBack();
    }

    /// Return the last remaining key.
    pub fn last(*_): K? {
        return _.nextBack();
    }

    /// Collect all remaining keys into a `Vec<K>`.
    pub fn collectVec(*_): Vec<K> {
        let out = Vec<K>.withCapacity(_.len());
        while (k := _.next()) {
            out.push(k);
        }
        return out;
    }
}

/// Owning double-ended iterator over the keys of an `IndexMap`.
@[Clone, Debug]
pub struct MapIntoKeys<K, V> {
    /// Owned bucket vector.
    pub entries: Vec<Bucket<K, V> >,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `MapIntoKeys` iterator from owned buckets.
    pub static fn new(entries: Vec<Bucket<K, V> >): MapIntoKeys<K, V> {
        let total = entries.len;
        return MapIntoKeys<K, V>{ entries: entries, front: 0, back: total };
    }

    /// Return the exact number of remaining keys.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Yield the next key from the front.
    pub fn next(*_): K? {
        if (_.front >= _.back) {
            return null;
        }
        let k = _.entries.get(_.front).key;
        _.front += 1;
        return k;
    }

    /// Yield the next key from the back.
    pub fn nextBack(*_): K? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.entries.get(_.back).key;
    }

    /// Collect all remaining keys into a `Vec<K>`.
    pub fn collectVec(*_): Vec<K> {
        let out = Vec<K>.withCapacity(_.len());
        while (k := _.next()) {
            out.push(k);
        }
        return out;
    }
}

// ============================================================================
// 7. `MapValues<K, V>`, `MapValuesMut<K, V>`, `MapIntoValues<K, V>`
// ============================================================================

/// Double-ended iterator over the values of an `IndexMap`.
@[Clone, Debug]
pub struct MapValues<K, V> {
    /// Underlying bucket slice.
    pub entries: []const Bucket<K, V>,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `MapValues` iterator over `entries`.
    pub static fn new(entries: []const Bucket<K, V>): MapValues<K, V> {
        return MapValues<K, V>{ entries: entries, front: 0, back: entries.len };
    }

    /// Return the exact number of remaining values.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Yield the next value from the front.
    pub fn next(*_): V? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.entries[_.front].value;
        _.front += 1;
        return v;
    }

    /// Yield the next value from the back.
    pub fn nextBack(*_): V? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.entries[_.back].value;
    }

    /// Skip `n` values from the front and return the next value.
    pub fn nth(*_, n: usize): V? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }

    /// Skip `n` values from the back and return the next value from the back.
    pub fn nthBack(*_, n: usize): V? {
        if (n >= _.len()) {
            _.back = _.front;
            return null;
        }
        _.back -= n;
        return _.nextBack();
    }

    /// Return the last remaining value.
    pub fn last(*_): V? {
        return _.nextBack();
    }

    /// Collect all remaining values into a `Vec<V>`.
    pub fn collectVec(*_): Vec<V> {
        let out = Vec<V>.withCapacity(_.len());
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

/// Mutable double-ended iterator over the values of an `IndexMap`.
@[Clone, Debug]
pub struct MapValuesMut<K, V> {
    /// Underlying mutable bucket slice.
    pub entries: []Bucket<K, V>,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `MapValuesMut` iterator over `entries`.
    pub static fn new(entries: []Bucket<K, V>): MapValuesMut<K, V> {
        return MapValuesMut<K, V>{ entries: entries, front: 0, back: entries.len };
    }

    /// Return the exact number of remaining values.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Apply a mutator `f(*value)` to every remaining value in forward order.
    pub fn forEachMut(*_, f: fn(*V)) {
        while (_.front < _.back) {
            f(*_.entries[_.front].value);
            _.front += 1;
        }
    }

    /// Apply a mutator `f(*value)` to every remaining value in reverse order.
    pub fn forEachMutRev(*_, f: fn(*V)) {
        while (_.front < _.back) {
            _.back -= 1;
            f(*_.entries[_.back].value);
        }
    }
}

/// Owning double-ended iterator over the values of an `IndexMap`.
@[Clone, Debug]
pub struct MapIntoValues<K, V> {
    /// Owned bucket vector.
    pub entries: Vec<Bucket<K, V> >,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `MapIntoValues` iterator from owned buckets.
    pub static fn new(entries: Vec<Bucket<K, V> >): MapIntoValues<K, V> {
        let total = entries.len;
        return MapIntoValues<K, V>{ entries: entries, front: 0, back: total };
    }

    /// Return the exact number of remaining values.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Yield the next value from the front.
    pub fn next(*_): V? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.entries.get(_.front).value;
        _.front += 1;
        return v;
    }

    /// Yield the next value from the back.
    pub fn nextBack(*_): V? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.entries.get(_.back).value;
    }

    /// Collect all remaining values into a `Vec<V>`.
    pub fn collectVec(*_): Vec<V> {
        let out = Vec<V>.withCapacity(_.len());
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

// ============================================================================
// 8. `MapSplice<K, V>` & `MapExtractIf<K, V>` — mirroring `Splice` / `ExtractIf`
// ============================================================================

/// Splicing iterator yielding the removed `(K, V)` pairs from `IndexMap::splice`.
@[Clone, Debug]
pub struct MapSplice<K, V> {
    /// Removed buckets yielded to the caller.
    pub removed: Vec<Bucket<K, V> >,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `MapSplice` from the removed bucket vector.
    pub static fn new(removed: Vec<Bucket<K, V> >): MapSplice<K, V> {
        let total = removed.len;
        return MapSplice<K, V>{ removed: removed, front: 0, back: total };
    }

    /// Return the exact number of remaining removed entries.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Return `SizeHint.exact(len)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }

    /// Yield the next removed `(K, V)` pair from the front.
    pub fn next(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        let b = _.removed.get(_.front);
        _.front += 1;
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Yield the next removed `(K, V)` pair from the back.
    pub fn nextBack(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        let b = _.removed.get(_.back);
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Collect all remaining spliced-out entries into a `Vec`.
    pub fn collectVec(*_): Vec<KeyValuePair<K, V> > {
        let out = Vec<KeyValuePair<K, V> >.withCapacity(_.len());
        while (item := _.next()) {
            out.push(item);
        }
        return out;
    }
}

/// Conditional extraction iterator returned by `IndexMap::extract_if`.
///
/// Mirrors `indexmap::map::ExtractIf<'a, K, V, F>`.
@[Clone, Debug]
pub struct MapExtractIf<K, V> {
    /// Underlying extraction cursor state.
    pub state: ExtractCore<K, V>,

    /// Construct a `MapExtractIf` over `range` within a core of length `len`.
    pub static fn new(range: IndexRange, len: usize): MapExtractIf<K, V> {
        return MapExtractIf<K, V>{
            state: ExtractCore<K, V>.new(range, len),
        };
    }

    /// Return the upper bound of remaining candidates (`SizeHint.bounded(0, remaining)`).
    pub fn sizeHint(): SizeHint {
        return SizeHint.bounded(0, _.state.remaining());
    }

    /// Advance until an entry in `core` matches `pred(key, value)`, removing and returning it.
    pub fn next(*_, core: *Core<K, V>, pred: fn(K, V): bool): KeyValuePair<K, V>? {
        if (b := _.state.extractNext(core, pred)) {
            return KeyValuePair<K, V>.new(b.key, b.value);
        }
        return null;
    }

    /// Extract all remaining matching entries from `core` into a `Vec<KeyValuePair<K, V> >`.
    pub fn collectVec(*_, core: *Core<K, V>, pred: fn(K, V): bool): Vec<KeyValuePair<K, V> > {
        let out = Vec<KeyValuePair<K, V> >.new();
        while (item := _.next(core, pred)) {
            out.push(item);
        }
        return out;
    }
}
