// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Rayon-compatible parallel iterator traits and `raw::rayon` + `hash_table::rayon`
// parallel iterators (`RawParIter`, `RawIntoParIter`, `RawParDrain`, `ParIterProducer`,
// `ParDrainProducer`, `TableParIter`, `TableParIterMut`, `TableIntoParIter`,
// `TableParDrain`) migrated 1:1 from hashbrown 0.14.5
// (`src/external_trait_impls/rayon/{helpers.rs, raw.rs, table.rs}`).

import { RawTable, RawIterRange } from "./raw_table.cp";
import { HashTable } from "./table.cp";

/// Compile-time feature flag: enables `rayon` parallel iterator adapters.
pub const FEATURE_RAYON: bool = true;

// ============================================================================
// Rayon Helper Primitives (src/external_trait_impls/rayon/helpers.rs)
// ============================================================================

/// Minimum bucket range length below which parallel splitting stops.
pub const PAR_SPLIT_THRESHOLD: usize = 32;

/// Represents a split result produced by bisecting a parallel range into left and right halves.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SplitBounds {
    /// Start index of left sub-range (inclusive).
    pub left_start: usize,
    /// End index of left sub-range (exclusive) and start of right sub-range.
    pub mid: usize,
    /// End index of right sub-range (exclusive).
    pub right_end: usize,
    /// `true` if a non-trivial split was performed.
    pub did_split: bool,

    /// Computes a balanced midpoint split for `[start, end)`.
    pub static fn bisect(start: usize, end: usize): SplitBounds {
        if (end <= start + 1) {
            return SplitBounds {
                left_start: start,
                mid: end,
                right_end: end,
                did_split: false,
            };
        }
        let mid = start + ((end - start) / 2);
        return SplitBounds {
            left_start: start,
            mid: mid,
            right_end: end,
            did_split: true,
        };
    }

    /// Returns the length of the left half.
    pub fn leftLen(): usize {
        if (_.mid <= _.left_start) {
            return 0;
        }
        return _.mid - _.left_start;
    }

    /// Returns the length of the right half.
    pub fn rightLen(): usize {
        if (_.right_end <= _.mid) {
            return 0;
        }
        return _.right_end - _.mid;
    }
}

/// Core parallel iterator contract mirroring `rayon::iter::ParallelIterator`
/// for `hashbrown`'s parallel collection adapters.
pub trait ParallelIterator<T> {
    /// Returns the number of items remaining in this parallel iterator.
    fn parLen(): usize;

    /// Returns `true` if the parallel iterator yields zero items.
    fn parIsEmpty(): bool;

    /// Executes `op` on every element yielded by this parallel iterator.
    fn forEach(op: fn (item: T));

    /// Counts the total number of elements yielded by this parallel iterator.
    fn count(): usize;

    /// Tests whether any element matches `pred`.
    fn any(pred: fn (item: T) bool): bool;

    /// Tests whether all elements match `pred`.
    fn all(pred: fn (item: T) bool): bool;
}

/// Executes a parallel divide-and-conquer count over a slice range `[start, end)`
/// bounded by `total_len`, mirroring `rayon::iter::plumbing::bridge_unindexed`.
pub fn bridgeUnindexedCount(total_len: usize, start: usize, end: usize): usize {
    let b = SplitBounds.bisect(start, end);
    if (!b.did_split || (end - start) <= PAR_SPLIT_THRESHOLD) {
        if (end <= start || start >= total_len) {
            return 0;
        }
        let clamped_end = if (end > total_len) { total_len } else { end };
        return clamped_end - start;
    }
    let left = bridgeUnindexedCount(total_len, b.left_start, b.mid);
    let right = bridgeUnindexedCount(total_len, b.mid, b.right_end);
    return left + right;
}

// ============================================================================
// RawTable Parallel Producers & Iterators (src/external_trait_impls/rayon/raw.rs)
// ============================================================================

/// Unindexed producer over a `RawIterRange<T>`, mirroring
/// `hashbrown::external_trait_impls::rayon::raw::ParIterProducer`.
@cfg(FEATURE_RAYON)
pub struct ParIterProducer<T> {
    /// Underlying splittable bucket range.
    pub range: RawIterRange<T>,

    /// Creates a `ParIterProducer<T>` from `range`.
    pub static fn new(range: RawIterRange<T>): ParIterProducer<T> {
        return ParIterProducer<T> { range: range };
    }

    /// Splits this producer in half for work-stealing, returning the right half or `null`.
    pub fn split(*_): ParIterProducer<T>? {
        if (right := _.range.split()) {
            return ParIterProducer<T> { range: right };
        }
        return null;
    }

    /// Folds all elements in this producer into an `i64` accumulator via `folder`.
    pub fn foldI64(*_, init: i64, folder: fn (acc: i64, item: T) i64): i64 {
        let acc = init;
        while (true) {
            if (item := _.range.next()) {
                acc = folder(acc, item);
            } else {
                break;
            }
        }
        return acc;
    }

    /// Returns the number of elements in this producer.
    pub fn len(): usize {
        return _.range.len();
    }
}

/// Unindexed draining producer over a `RawIterRange<T>`, mirroring
/// `hashbrown::external_trait_impls::rayon::raw::ParDrainProducer`.
@cfg(FEATURE_RAYON)
pub struct ParDrainProducer<T> {
    /// Underlying splittable drained range.
    pub range: RawIterRange<T>,

    /// Creates a `ParDrainProducer<T>` from `range`.
    pub static fn new(range: RawIterRange<T>): ParDrainProducer<T> {
        return ParDrainProducer<T> { range: range };
    }

    /// Splits this draining producer in half, returning the right half or `null`.
    pub fn split(*_): ParDrainProducer<T>? {
        if (right := _.range.split()) {
            return ParDrainProducer<T> { range: right };
        }
        return null;
    }

    /// Drains and applies `op` to every element in this producer.
    pub fn forEach(*_, op: fn (item: T)) {
        while (true) {
            if (item := _.range.next()) {
                op(item);
            } else {
                break;
            }
        }
    }

    /// Returns the number of remaining drained elements.
    pub fn len(): usize {
        return _.range.len();
    }
}

/// Parallel iterator over shared references to elements of a `RawTable<T>`.
///
/// Mirrors `hashbrown::raw::rayon::RawParIter`.
@cfg(FEATURE_RAYON)
pub struct RawParIter<T> {
    /// Underlying splittable range of live elements.
    pub range: RawIterRange<T>,

    /// Constructs a `RawParIter<T>` from a `RawTable<T>` (`RawTable::par_iter`).
    pub static fn fromTable(table: RawTable<T>): RawParIter<T> {
        let it = table.iter();
        return RawParIter<T> { range: it.intoRange() };
    }

    /// Constructs a `RawParIter<T>` from an existing `RawIterRange<T>`.
    pub static fn fromRange(range: RawIterRange<T>): RawParIter<T> {
        return RawParIter<T> { range: range };
    }

    /// Returns the number of elements in this parallel iterator.
    pub fn parLen(): usize {
        return _.range.len();
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.range.isEmpty();
    }

    /// Converts into a `ParIterProducer<T>`.
    pub fn intoProducer(): ParIterProducer<T> {
        return ParIterProducer<T>.new(_.range);
    }

    /// Splits into two `RawParIter<T>` halves for parallel processing.
    pub fn split(*_): RawParIter<T>? {
        if (right := _.range.split()) {
            return RawParIter<T> { range: right };
        }
        return null;
    }

    /// Applies `op` to every element.
    pub fn forEach(op: fn (item: T)) {
        let i = _.range.start;
        while (i < _.range.end && i < _.range.items.len) {
            op(_.range.items[i]);
            i = i + 1;
        }
    }

    /// Counts matching elements satisfying `pred`.
    pub fn countMatching(pred: fn (item: T) bool): usize {
        let c: usize = 0;
        let i = _.range.start;
        while (i < _.range.end && i < _.range.items.len) {
            if (pred(_.range.items[i])) {
                c = c + 1;
            }
            i = i + 1;
        }
        return c;
    }

    /// Tests whether any element satisfies `pred`.
    pub fn any(pred: fn (item: T) bool): bool {
        let i = _.range.start;
        while (i < _.range.end && i < _.range.items.len) {
            if (pred(_.range.items[i])) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    /// Tests whether all elements satisfy `pred`.
    pub fn all(pred: fn (item: T) bool): bool {
        let i = _.range.start;
        while (i < _.range.end && i < _.range.items.len) {
            if (!pred(_.range.items[i])) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }

    /// Finds the first element satisfying `pred`, or `null`.
    pub fn findAny(pred: fn (item: T) bool): T? {
        let i = _.range.start;
        while (i < _.range.end && i < _.range.items.len) {
            let item = _.range.items[i];
            if (pred(item)) {
                return item;
            }
            i = i + 1;
        }
        return null;
    }

    /// Filters elements by `pred` and collects them into a `Vec<T>`.
    pub fn filterCollect(pred: fn (item: T) bool): Vec<T> {
        let out: Vec<T> = [];
        let i = _.range.start;
        while (i < _.range.end && i < _.range.items.len) {
            let item = _.range.items[i];
            if (pred(item)) {
                out.push(item);
            }
            i = i + 1;
        }
        return out;
    }

    /// Collects all elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        let out: Vec<T> = [];
        let i = _.range.start;
        while (i < _.range.end && i < _.range.items.len) {
            out.push(_.range.items[i]);
            i = i + 1;
        }
        return out;
    }
}

/// Parallel owning iterator over elements of a consumed `RawTable<T>`.
///
/// Mirrors `hashbrown::raw::rayon::RawIntoParIter`.
@cfg(FEATURE_RAYON)
pub struct RawIntoParIter<T> {
    /// Owned elements.
    pub items: Vec<T>,

    /// Constructs a `RawIntoParIter<T>` by consuming `table`.
    pub static fn fromTable(table: *RawTable<T>): RawIntoParIter<T> {
        let it = table.intoIter();
        return RawIntoParIter<T> { items: it.items };
    }

    /// Returns the number of owned elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.items.len == 0;
    }

    /// Executes `op` on each owned element.
    pub fn forEach(op: fn (item: T)) {
        let i: usize = 0;
        while (i < _.items.len) {
            op(_.items[i]);
            i = i + 1;
        }
    }

    /// Tests whether any element matches `pred`.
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

    /// Tests whether all elements match `pred`.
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

    /// Collects all owned elements into a `Vec<T>`.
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

/// Parallel draining iterator over a `RawTable<T>`.
///
/// Mirrors `hashbrown::raw::rayon::RawParDrain`.
@cfg(FEATURE_RAYON)
pub struct RawParDrain<T> {
    /// Drained elements.
    pub items: Vec<T>,

    /// Constructs a `RawParDrain<T>` by draining `table`.
    pub static fn fromTable(table: *RawTable<T>): RawParDrain<T> {
        let dr = table.drain();
        return RawParDrain<T> { items: dr.items };
    }

    /// Returns the number of drained elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.items.len == 0;
    }

    /// Executes `op` on each drained element.
    pub fn forEach(op: fn (item: T)) {
        let i: usize = 0;
        while (i < _.items.len) {
            op(_.items[i]);
            i = i + 1;
        }
    }

    /// Converts into a splittable `ParDrainProducer<T>`.
    pub fn intoProducer(): ParDrainProducer<T> {
        let n = _.items.len;
        let copy: Vec<T> = [];
        let i: usize = 0;
        while (i < n) {
            copy.push(_.items[i]);
            i = i + 1;
        }
        return ParDrainProducer<T>.new(RawIterRange<T>.new(copy, 0, n));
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

// ============================================================================
// HashTable Parallel Iterators (src/external_trait_impls/rayon/table.rs)
// ============================================================================

/// Parallel iterator over shared references to elements of a `HashTable<T>`.
///
/// Mirrors `hashbrown::hash_table::rayon::ParIter`.
@cfg(FEATURE_RAYON)
pub struct TableParIter<T> {
    /// Backing `RawParIter<T>`.
    pub inner: RawParIter<T>,

    /// Constructs a `TableParIter<T>` from `table` (`HashTable::par_iter`).
    pub static fn fromTable(table: HashTable<T>): TableParIter<T> {
        return TableParIter<T> { inner: RawParIter<T>.fromTable(table.raw) };
    }

    /// Returns the number of elements.
    pub fn parLen(): usize {
        return _.inner.parLen();
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.inner.parIsEmpty();
    }

    /// Applies `op` to every element.
    pub fn forEach(op: fn (item: T)) {
        _.inner.forEach(op);
    }

    /// Tests whether any element matches `pred`.
    pub fn any(pred: fn (item: T) bool): bool {
        return _.inner.any(pred);
    }

    /// Tests whether all elements match `pred`.
    pub fn all(pred: fn (item: T) bool): bool {
        return _.inner.all(pred);
    }

    /// Counts matching elements.
    pub fn countMatching(pred: fn (item: T) bool): usize {
        return _.inner.countMatching(pred);
    }

    /// Collects all elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        return _.inner.collect();
    }
}

/// Parallel mutable iterator over elements of a `HashTable<T>`.
///
/// Mirrors `hashbrown::hash_table::rayon::ParIterMut`.
@cfg(FEATURE_RAYON)
pub struct TableParIterMut<T> {
    /// Snapshot of elements.
    pub items: Vec<T>,
    /// Corresponding bucket indices.
    pub indices: Vec<usize>,

    /// Constructs a `TableParIterMut<T>` from `table` (`HashTable::par_iter_mut`).
    pub static fn fromTable(table: HashTable<T>): TableParIterMut<T> {
        let it = table.iterMut();
        return TableParIterMut<T> {
            items: it.items,
            indices: it.indices,
        };
    }

    /// Returns the number of elements.
    pub fn parLen(): usize {
        return _.items.len;
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.items.len == 0;
    }

    /// Transforms every element in place using `f`.
    pub fn forEachMut(*_, f: fn (item: T) T) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i] = f(_.items[i]);
            i = i + 1;
        }
    }

    /// Writes modified elements back into `table`.
    pub fn commitTo(table: *HashTable<T>) {
        let i: usize = 0;
        while (i < _.items.len && i < _.indices.len) {
            let _prev = table.raw.replaceAt(_.indices[i], _.items[i]);
            i = i + 1;
        }
    }
}

/// Parallel owning iterator over elements of a consumed `HashTable<T>`.
///
/// Mirrors `hashbrown::hash_table::rayon::IntoParIter`.
@cfg(FEATURE_RAYON)
pub struct TableIntoParIter<T> {
    /// Backing `RawIntoParIter<T>`.
    pub inner: RawIntoParIter<T>,

    /// Constructs a `TableIntoParIter<T>` by consuming `table`.
    pub static fn fromTable(table: *HashTable<T>): TableIntoParIter<T> {
        return TableIntoParIter<T> {
            inner: RawIntoParIter<T>.fromTable(&table.raw),
        };
    }

    /// Returns the number of owned elements.
    pub fn parLen(): usize {
        return _.inner.parLen();
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.inner.parIsEmpty();
    }

    /// Executes `op` on each owned element.
    pub fn forEach(op: fn (item: T)) {
        _.inner.forEach(op);
    }

    /// Collects all owned elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        return _.inner.collect();
    }
}

/// Parallel draining iterator over a `HashTable<T>`.
///
/// Mirrors `hashbrown::hash_table::rayon::ParDrain`.
@cfg(FEATURE_RAYON)
pub struct TableParDrain<T> {
    /// Backing `RawParDrain<T>`.
    pub inner: RawParDrain<T>,

    /// Constructs a `TableParDrain<T>` by draining `table`.
    pub static fn fromTable(table: *HashTable<T>): TableParDrain<T> {
        return TableParDrain<T> {
            inner: RawParDrain<T>.fromTable(&table.raw),
        };
    }

    /// Returns the number of drained elements.
    pub fn parLen(): usize {
        return _.inner.parLen();
    }

    /// Returns `true` if empty.
    pub fn parIsEmpty(): bool {
        return _.inner.parIsEmpty();
    }

    /// Executes `op` on each drained element.
    pub fn forEach(op: fn (item: T)) {
        _.inner.forEach(op);
    }

    /// Collects all drained elements into a `Vec<T>`.
    pub fn collect(): Vec<T> {
        return _.inner.collect();
    }
}
