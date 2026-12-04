// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Complete suite of `IndexSet` iterators (`SetIter`, `SetIntoIter`, `SetDrain`,
// `Difference`, `Intersection`, `SymmetricDifference`, `Union`, `SetSplice`,
// `SetExtractIf`) ported 1:1 from Rust `indexmap-2.14.2/src/set/iter.rs`.

import { Vec } from "cap:collections";
import { Bucket, IndexRange } from "./util.cp";
import { Core, ExtractCore } from "./inner_core.cp";
import { SizeHint } from "./map_iter.cp";
import { IndexMap } from "./map.cp";
import { SetSlice } from "./set_slice.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

// ============================================================================
// 1. `SetIter<T>` — mirroring `indexmap::set::Iter<'a, T>`
// ============================================================================

/// Double-ended iterator over the elements of an `IndexSet`.
@[Clone, Debug]
pub struct SetIter<T> {
    /// Underlying bucket slice.
    pub entries: []const Bucket<T, u8>,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `SetIter<T>` over `entries`.
    pub static fn new(entries: []const Bucket<T, u8>): SetIter<T> {
        return SetIter<T>{ entries: entries, front: 0, back: entries.len };
    }

    /// Return the remaining unvisited elements as a `SetSlice<T>`.
    pub fn asSlice(): SetSlice<T> {
        return SetSlice<T>.fromSlice(_.entries[_.front.._.back]);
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

    /// Yield the next element from the front.
    pub fn next(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.entries[_.front].key;
        _.front += 1;
        return v;
    }

    /// Yield the next element from the back.
    pub fn nextBack(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.entries[_.back].key;
    }

    /// Skip `n` elements from the front and return the next element.
    pub fn nth(*_, n: usize): T? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }

    /// Skip `n` elements from the back and return the next element from the back.
    pub fn nthBack(*_, n: usize): T? {
        if (n >= _.len()) {
            _.back = _.front;
            return null;
        }
        _.back -= n;
        return _.nextBack();
    }

    /// Return the last remaining element.
    pub fn last(*_): T? {
        return _.nextBack();
    }

    /// Count remaining elements and exhaust the iterator.
    pub fn count(*_): usize {
        let c = _.len();
        _.front = _.back;
        return c;
    }

    /// Collect all remaining elements into a `Vec<T>`.
    pub fn collectVec(*_): Vec<T> {
        let out = Vec<T>.withCapacity(_.len());
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

// ============================================================================
// 2. `SetIntoIter<T>` — mirroring `indexmap::set::IntoIter<T>`
// ============================================================================

/// Owning double-ended iterator over the elements of an `IndexSet`.
@[Clone, Debug]
pub struct SetIntoIter<T> {
    /// Owned bucket vector.
    pub entries: Vec<Bucket<T, u8> >,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `SetIntoIter<T>` from owned buckets.
    pub static fn new(entries: Vec<Bucket<T, u8> >): SetIntoIter<T> {
        let total = entries.len;
        return SetIntoIter<T>{ entries: entries, front: 0, back: total };
    }

    /// Return the remaining unvisited elements as a `SetSlice<T>`.
    pub fn asSlice(): SetSlice<T> {
        let s = _.entries.asSlice();
        return SetSlice<T>.fromSlice(s[_.front.._.back]);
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

    /// Yield the next element from the front.
    pub fn next(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.entries.get(_.front).key;
        _.front += 1;
        return v;
    }

    /// Yield the next element from the back.
    pub fn nextBack(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.entries.get(_.back).key;
    }

    /// Collect all remaining elements into a `Vec<T>`.
    pub fn collectVec(*_): Vec<T> {
        let out = Vec<T>.withCapacity(_.len());
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

// ============================================================================
// 3. `SetDrain<T>` — mirroring `indexmap::set::Drain<'a, T>`
// ============================================================================

/// Draining double-ended iterator over a removed range of an `IndexSet`.
@[Clone, Debug]
pub struct SetDrain<T> {
    /// Drained buckets.
    pub drained: Vec<Bucket<T, u8> >,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `SetDrain<T>` from drained buckets.
    pub static fn new(drained: Vec<Bucket<T, u8> >): SetDrain<T> {
        let total = drained.len;
        return SetDrain<T>{ drained: drained, front: 0, back: total };
    }

    /// Return the remaining drained elements as a `SetSlice<T>`.
    pub fn asSlice(): SetSlice<T> {
        let s = _.drained.asSlice();
        return SetSlice<T>.fromSlice(s[_.front.._.back]);
    }

    /// Return the exact number of remaining drained elements.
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

    /// Yield the next drained element from the front.
    pub fn next(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.drained.get(_.front).key;
        _.front += 1;
        return v;
    }

    /// Yield the next drained element from the back.
    pub fn nextBack(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.drained.get(_.back).key;
    }

    /// Collect all remaining drained elements into a `Vec<T>`.
    pub fn collectVec(*_): Vec<T> {
        let out = Vec<T>.withCapacity(_.len());
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

// ============================================================================
// 4. `Difference<T, S>` — mirroring `indexmap::set::Difference<'a, T, S>`
// ============================================================================

/// Lazy double-ended iterator producing elements in `self` that are NOT in `other`.
@[Clone, Debug]
pub struct Difference<T, S> {
    /// Iterator over the left set.
    pub iter: SetIter<T>,
    /// Right set tested for exclusion.
    pub other: IndexMap<T, u8, S>,

    /// Construct a `Difference` iterator.
    pub static fn new(entries: []const Bucket<T, u8>, other: IndexMap<T, u8, S>): Difference<T, S> {
        return Difference<T, S>{
            iter: SetIter<T>.new(entries),
            other: other,
        };
    }

    /// Return `SizeHint.bounded(0, iter.len())`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.bounded(0, _.iter.len());
    }

    /// Yield the next element in `self` that is absent from `other`.
    pub fn next(*_): T? {
        while (item := _.iter.next()) {
            if (!_.other.containsKey(item)) {
                return item;
            }
        }
        return null;
    }

    /// Yield the next element from the back in `self` that is absent from `other`.
    pub fn nextBack(*_): T? {
        while (item := _.iter.nextBack()) {
            if (!_.other.containsKey(item)) {
                return item;
            }
        }
        return null;
    }

    /// Collect all difference elements into a `Vec<T>`.
    pub fn collectVec(*_): Vec<T> {
        let out = Vec<T>.new();
        while (item := _.next()) {
            out.push(item);
        }
        return out;
    }
}

// ============================================================================
// 5. `Intersection<T, S>` — mirroring `indexmap::set::Intersection<'a, T, S>`
// ============================================================================

/// Lazy double-ended iterator producing elements present in BOTH `self` and `other`,
/// in the order of `self`.
@[Clone, Debug]
pub struct Intersection<T, S> {
    /// Iterator over the left set.
    pub iter: SetIter<T>,
    /// Right set tested for inclusion.
    pub other: IndexMap<T, u8, S>,

    /// Construct an `Intersection` iterator.
    pub static fn new(entries: []const Bucket<T, u8>, other: IndexMap<T, u8, S>): Intersection<T, S> {
        return Intersection<T, S>{
            iter: SetIter<T>.new(entries),
            other: other,
        };
    }

    /// Return `SizeHint.bounded(0, min(iter.len(), other.len()))`.
    pub fn sizeHint(): SizeHint {
        let a = _.iter.len();
        let b = _.other.len();
        let upper = if (a < b) { a } else { b };
        return SizeHint.bounded(0, upper);
    }

    /// Yield the next common element from the front.
    pub fn next(*_): T? {
        while (item := _.iter.next()) {
            if (_.other.containsKey(item)) {
                return item;
            }
        }
        return null;
    }

    /// Yield the next common element from the back.
    pub fn nextBack(*_): T? {
        while (item := _.iter.nextBack()) {
            if (_.other.containsKey(item)) {
                return item;
            }
        }
        return null;
    }

    /// Collect all intersection elements into a `Vec<T>`.
    pub fn collectVec(*_): Vec<T> {
        let out = Vec<T>.new();
        while (item := _.next()) {
            out.push(item);
        }
        return out;
    }
}

// ============================================================================
// 6. `SymmetricDifference<T, S1, S2>` — mirroring `SymmetricDifference<'a, T, S1, S2>`
// ============================================================================

/// Lazy double-ended iterator producing elements in `self` OR `other`, but not both
/// (elements from `self \ other` followed by `other \ self`).
@[Clone, Debug]
pub struct SymmetricDifference<T, S1, S2> {
    /// Difference `self \ other`.
    pub left_diff: Difference<T, S2>,
    /// Difference `other \ self`.
    pub right_diff: Difference<T, S1>,

    /// Construct a `SymmetricDifference` iterator.
    pub static fn new(
        left_entries: []const Bucket<T, u8>,
        right_map: IndexMap<T, u8, S2>,
        right_entries: []const Bucket<T, u8>,
        left_map: IndexMap<T, u8, S1>
    ): SymmetricDifference<T, S1, S2> {
        return SymmetricDifference<T, S1, S2>{
            left_diff: Difference<T, S2>.new(left_entries, right_map),
            right_diff: Difference<T, S1>.new(right_entries, left_map),
        };
    }

    /// Return `SizeHint.bounded(0, left_remaining + right_remaining)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.bounded(0, _.left_diff.iter.len() + _.right_diff.iter.len());
    }

    /// Yield the next element from `self \ other`, then `other \ self`.
    pub fn next(*_): T? {
        if (item := _.left_diff.next()) {
            return item;
        }
        return _.right_diff.next();
    }

    /// Yield the next element from the back (`other \ self` reversed, then `self \ other` reversed).
    pub fn nextBack(*_): T? {
        if (item := _.right_diff.nextBack()) {
            return item;
        }
        return _.left_diff.nextBack();
    }

    /// Collect all symmetric-difference elements into a `Vec<T>`.
    pub fn collectVec(*_): Vec<T> {
        let out = Vec<T>.new();
        while (item := _.next()) {
            out.push(item);
        }
        return out;
    }
}

// ============================================================================
// 7. `Union<T, S>` — mirroring `indexmap::set::Union<'a, T, S>`
// ============================================================================

/// Lazy double-ended iterator producing all elements in `self` followed by
/// elements in `other` that are not in `self`.
@[Clone, Debug]
pub struct Union<T, S> {
    /// All elements of `self`.
    pub left_iter: SetIter<T>,
    /// Elements of `other \ self`.
    pub right_diff: Difference<T, S>,

    /// Construct a `Union` iterator.
    pub static fn new(
        left_entries: []const Bucket<T, u8>,
        right_entries: []const Bucket<T, u8>,
        left_map: IndexMap<T, u8, S>
    ): Union<T, S> {
        return Union<T, S>{
            left_iter: SetIter<T>.new(left_entries),
            right_diff: Difference<T, S>.new(right_entries, left_map),
        };
    }

    /// Return `SizeHint.bounded(left_len, left_len + right_len)`.
    pub fn sizeHint(): SizeHint {
        let l = _.left_iter.len();
        let r = _.right_diff.iter.len();
        return SizeHint.bounded(l, l + r);
    }

    /// Yield the next element of the union from the front.
    pub fn next(*_): T? {
        if (item := _.left_iter.next()) {
            return item;
        }
        return _.right_diff.next();
    }

    /// Yield the next element of the union from the back.
    pub fn nextBack(*_): T? {
        if (item := _.right_diff.nextBack()) {
            return item;
        }
        return _.left_iter.nextBack();
    }

    /// Collect all union elements into a `Vec<T>`.
    pub fn collectVec(*_): Vec<T> {
        let out = Vec<T>.new();
        while (item := _.next()) {
            out.push(item);
        }
        return out;
    }
}

// ============================================================================
// 8. `SetSplice<T>` & `SetExtractIf<T>` — mirroring `set::Splice` / `set::ExtractIf`
// ============================================================================

/// Splicing iterator yielding removed elements from `IndexSet::splice`.
@[Clone, Debug]
pub struct SetSplice<T> {
    /// Removed buckets.
    pub removed: Vec<Bucket<T, u8> >,
    /// Front cursor.
    pub front: usize,
    /// Back cursor.
    pub back: usize,

    /// Construct a `SetSplice<T>` from removed buckets.
    pub static fn new(removed: Vec<Bucket<T, u8> >): SetSplice<T> {
        let total = removed.len;
        return SetSplice<T>{ removed: removed, front: 0, back: total };
    }

    /// Return the exact number of remaining removed elements.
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

    /// Yield the next removed element from the front.
    pub fn next(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        let v = _.removed.get(_.front).key;
        _.front += 1;
        return v;
    }

    /// Yield the next removed element from the back.
    pub fn nextBack(*_): T? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.removed.get(_.back).key;
    }

    /// Collect all remaining spliced-out elements into a `Vec<T>`.
    pub fn collectVec(*_): Vec<T> {
        let out = Vec<T>.withCapacity(_.len());
        while (v := _.next()) {
            out.push(v);
        }
        return out;
    }
}

/// Conditional extraction iterator returned by `IndexSet::extract_if`.
///
/// Mirrors `indexmap::set::ExtractIf<'a, T, F>`.
@[Clone, Debug]
pub struct SetExtractIf<T> {
    /// Underlying extraction cursor state.
    pub state: ExtractCore<T, u8>,

    /// Construct a `SetExtractIf<T>` over `range` within a core of length `len`.
    pub static fn new(range: IndexRange, len: usize): SetExtractIf<T> {
        return SetExtractIf<T>{
            state: ExtractCore<T, u8>.new(range, len),
        };
    }

    /// Return `SizeHint.bounded(0, remaining)`.
    pub fn sizeHint(): SizeHint {
        return SizeHint.bounded(0, _.state.remaining());
    }

    /// Advance until an element in `core` satisfies `pred(elem)`, removing and returning it.
    pub fn next(*_, core: *Core<T, u8>, pred: fn(T): bool): T? {
        while (_.state.current < _.state.end) {
            let b = core.entries.get(_.state.current);
            if (pred(b.key)) {
                if (removed := core.shiftRemoveIndex(_.state.current)) {
                    _.state.end -= 1;
                    _.state.extracted_count += 1;
                    return removed.key;
                }
                return null;
            }
            _.state.current += 1;
        }
        return null;
    }

    /// Extract all remaining matching elements from `core` into a `Vec<T>`.
    pub fn collectVec(*_, core: *Core<T, u8>, pred: fn(T): bool): Vec<T> {
        let out = Vec<T>.new();
        while (v := _.next(core, pred)) {
            out.push(v);
        }
        return out;
    }
}
