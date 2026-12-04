// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Coalesce, Dedup, Unique, and Duplicates iterator adaptors
// (1:1 port from itertools-0.13.0/src/{adaptors/coalesce.rs, unique_impl.rs, duplicates_impl.rs}).

import {
    SizeHint,
    SliceIter,
    Iterator,
    FusedIterator,
    PairI64,
} from "./types.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. `CoalescePredicate`, `CountItem`, `DedupPredicate` (`adaptors/coalesce.rs`)
// ============================================================================

/// Outcome of attempting to merge two adjacent elements in `CoalesceBy`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CoalesceOutcome {
    /// True if the two elements were merged into `merged`.
    pub is_merged: bool,
    /// Merged element when `is_merged == true`.
    pub merged: i64,
    /// First element when `is_merged == false`.
    pub left: i64,
    /// Second element when `is_merged == false`.
    pub right: i64,

    /// Constructs `Ok(merged)`.
    pub static fn ok(v: i64): CoalesceOutcome {
        return CoalesceOutcome { is_merged: true, merged: v, left: 0, right: 0 };
    }

    /// Constructs `Err((left, right))`.
    pub static fn err(l: i64, r: i64): CoalesceOutcome {
        return CoalesceOutcome { is_merged: false, merged: 0, left: l, right: r };
    }
}

/// Pair of `(count, value)` yielded by `DedupWithCount` and `DedupByWithCount`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CountedItem {
    pub count: usize,
    pub value: i64,
}

/// Predicate trait used by `CoalesceBy` (`adaptors/coalesce.rs`).
pub trait CoalescePredicate {
    /// Attempts to combine `t` and `item`, returning `Ok(combined)` or `Err((t, item))`.
    fn coalesce_pair(*_, t: i64, item: i64): CoalesceOutcome;
}

/// Marker/helper trait distinguishing uncounted (`NoCount`) vs counted (`WithCount`) coalescing
/// (`adaptors/coalesce.rs`).
pub trait CountItem {
    /// Wraps an initial item into its counted representation.
    fn new_counted(item: i64): CountedItem;
}

/// Marker type for uncounted coalescing/deduplication (`adaptors/coalesce.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NoCount {
    pub _marker: u8,
}

impl CountItem for NoCount {
    fn new_counted(item: i64): CountedItem {
        return CountedItem { count: 1, value: item };
    }
}

/// Marker type for counted deduplication (`adaptors/coalesce.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct WithCount {
    pub _marker: u8,
}

impl CountItem for WithCount {
    fn new_counted(item: i64): CountedItem {
        return CountedItem { count: 1, value: item };
    }
}

/// Predicate trait determining whether two adjacent elements are duplicates (`adaptors/coalesce.rs`).
pub trait DedupPredicate {
    /// Returns true if `a` and `b` should be treated as equal duplicates.
    fn dedup_pair(*_, a: i64, b: i64): bool;
}

/// Default equality predicate for `Dedup` and `DedupWithCount` (`adaptors/coalesce.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DedupEq {
    pub _marker: u8,
}

impl DedupPredicate for DedupEq {
    fn dedup_pair(*_, a: i64, b: i64): bool {
        return a == b;
    }
}

/// Closure-backed `CoalescePredicate` (`adaptors/coalesce.rs`).
@[Copy, Clone, Debug]
pub struct CoalesceFn {
    pub f: fn(i64, i64): CoalesceOutcome,
}

impl CoalescePredicate for CoalesceFn {
    fn coalesce_pair(*_, t: i64, item: i64): CoalesceOutcome {
        return (_.f)(t, item);
    }
}

/// Closure-backed `DedupPredicate` (`adaptors/coalesce.rs`).
@[Copy, Clone, Debug]
pub struct DedupFn {
    pub pred: fn(i64, i64): bool,
}

impl DedupPredicate for DedupFn {
    fn dedup_pair(*_, a: i64, b: i64): bool {
        return (_.pred)(a, b);
    }
}

/// An iterator adaptor that merges adjacent elements according to a coalescing closure
/// (`adaptors/coalesce.rs`: `Coalesce` / `CoalesceBy`).
@[Copy, Clone, Debug]
pub struct Coalesce {
    pub iter: SliceIter,
    pub last: i64?,
    pub f: fn(i64, i64): CoalesceOutcome,

    /// Creates a new `Coalesce` adaptor over `iter`.
    pub static fn new(iter: SliceIter, f: fn(i64, i64): CoalesceOutcome): Coalesce {
        return Coalesce { iter: iter, last: null, f: f };
    }

    /// Advances the iterator, coalescing adjacent elements whenever `f` returns `is_merged == true`.
    pub fn next(*_): i64? {
        let last_val: i64 = 0;
        if (lv := _.last) {
            last_val = lv;
            _.last = null;
        } else {
            if (first := _.iter.next()) {
                last_val = first;
            } else {
                return null;
            }
        }
        while (next_val := _.iter.next()) {
            let outcome = (_.f)(last_val, next_val);
            if (outcome.is_merged) {
                last_val = outcome.merged;
            } else {
                _.last = outcome.right;
                return outcome.left;
            }
        }
        return last_val;
    }

    /// Returns `(min(1, lo), hi)` size hint.
    pub fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        let has_last: usize = if (_.last != null) 1 else 0;
        let lo: usize = if (sh.lower > 0 || has_last > 0) 1 else 0;
        let hi: usize? = null;
        if (u := sh.upper) {
            hi = u + has_last;
        }
        return SizeHint.new(lo, hi);
    }
}

impl Iterator for Coalesce {
    fn next(*_): i64? {
        let last_val: i64 = 0;
        if (lv := _.last) {
            last_val = lv;
            _.last = null;
        } else {
            if (first := _.iter.next()) {
                last_val = first;
            } else {
                return null;
            }
        }
        while (next_val := _.iter.next()) {
            let outcome = (_.f)(last_val, next_val);
            if (outcome.is_merged) {
                last_val = outcome.merged;
            } else {
                _.last = outcome.right;
                return outcome.left;
            }
        }
        return last_val;
    }

    fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        let has_last: usize = if (_.last != null) 1 else 0;
        let lo: usize = if (sh.lower > 0 || has_last > 0) 1 else 0;
        let hi: usize? = null;
        if (u := sh.upper) {
            hi = u + has_last;
        }
        return SizeHint.new(lo, hi);
    }
}

impl FusedIterator for Coalesce {
    fn is_fused(): bool {
        return true;
    }
}

/// An iterator adaptor that removes consecutive duplicate elements (`adaptors/coalesce.rs`: `Dedup`).
@[Copy, Clone, Debug]
pub struct Dedup {
    pub iter: SliceIter,
    pub last: i64?,

    /// Creates a new `Dedup` adaptor.
    pub static fn new(iter: SliceIter): Dedup {
        return Dedup { iter: iter, last: null };
    }

    /// Yields the next element that differs from the immediately preceding yielded element.
    pub fn next(*_): i64? {
        let curr: i64 = 0;
        if (lv := _.last) {
            curr = lv;
            _.last = null;
        } else {
            if (first := _.iter.next()) {
                curr = first;
            } else {
                return null;
            }
        }
        while (nxt := _.iter.next()) {
            if (nxt != curr) {
                _.last = nxt;
                return curr;
            }
        }
        return curr;
    }

    /// Returns `(min(1, lo), hi)`.
    pub fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        let has_last: usize = if (_.last != null) 1 else 0;
        let lo: usize = if (sh.lower > 0 || has_last > 0) 1 else 0;
        let hi: usize? = null;
        if (u := sh.upper) {
            hi = u + has_last;
        }
        return SizeHint.new(lo, hi);
    }
}

impl Iterator for Dedup {
    fn next(*_): i64? {
        let curr: i64 = 0;
        if (lv := _.last) {
            curr = lv;
            _.last = null;
        } else {
            if (first := _.iter.next()) {
                curr = first;
            } else {
                return null;
            }
        }
        while (nxt := _.iter.next()) {
            if (nxt != curr) {
                _.last = nxt;
                return curr;
            }
        }
        return curr;
    }

    fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        let has_last: usize = if (_.last != null) 1 else 0;
        let lo: usize = if (sh.lower > 0 || has_last > 0) 1 else 0;
        let hi: usize? = null;
        if (u := sh.upper) {
            hi = u + has_last;
        }
        return SizeHint.new(lo, hi);
    }
}

/// An iterator adaptor that removes consecutive duplicate elements according to `pred`
/// (`adaptors/coalesce.rs`: `DedupBy`).
@[Copy, Clone, Debug]
pub struct DedupBy {
    pub iter: SliceIter,
    pub last: i64?,
    pub pred: fn(i64, i64): bool,

    /// Creates a new `DedupBy` adaptor.
    pub static fn new(iter: SliceIter, pred: fn(i64, i64): bool): DedupBy {
        return DedupBy { iter: iter, last: null, pred: pred };
    }

    /// Yields the next representative element of a run.
    pub fn next(*_): i64? {
        let curr: i64 = 0;
        if (lv := _.last) {
            curr = lv;
            _.last = null;
        } else {
            if (first := _.iter.next()) {
                curr = first;
            } else {
                return null;
            }
        }
        while (nxt := _.iter.next()) {
            if (!(_.pred)(curr, nxt)) {
                _.last = nxt;
                return curr;
            }
        }
        return curr;
    }

    /// Returns size hint.
    pub fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        let has_last: usize = if (_.last != null) 1 else 0;
        let lo: usize = if (sh.lower > 0 || has_last > 0) 1 else 0;
        let hi: usize? = null;
        if (u := sh.upper) {
            hi = u + has_last;
        }
        return SizeHint.new(lo, hi);
    }
}

/// An iterator adaptor that removes consecutive duplicates and yields `(count, value)`
/// (`adaptors/coalesce.rs`: `DedupWithCount`).
@[Copy, Clone, Debug]
pub struct DedupWithCount {
    pub iter: SliceIter,
    pub last: i64?,

    /// Creates a new `DedupWithCount` adaptor.
    pub static fn new(iter: SliceIter): DedupWithCount {
        return DedupWithCount { iter: iter, last: null };
    }

    /// Yields the next `(run_length, representative_value)`.
    pub fn next(*_): CountedItem? {
        let curr: i64 = 0;
        if (lv := _.last) {
            curr = lv;
            _.last = null;
        } else {
            if (first := _.iter.next()) {
                curr = first;
            } else {
                return null;
            }
        }
        let cnt: usize = 1;
        while (nxt := _.iter.next()) {
            if (nxt == curr) {
                cnt = cnt + 1;
            } else {
                _.last = nxt;
                return CountedItem { count: cnt, value: curr };
            }
        }
        return CountedItem { count: cnt, value: curr };
    }
}

/// An iterator adaptor that removes consecutive duplicates according to `pred` and yields `(count, value)`
/// (`adaptors/coalesce.rs`: `DedupByWithCount`).
@[Copy, Clone, Debug]
pub struct DedupByWithCount {
    pub iter: SliceIter,
    pub last: i64?,
    pub pred: fn(i64, i64): bool,

    /// Creates a new `DedupByWithCount` adaptor.
    pub static fn new(iter: SliceIter, pred: fn(i64, i64): bool): DedupByWithCount {
        return DedupByWithCount { iter: iter, last: null, pred: pred };
    }

    /// Yields the next `(run_length, representative_value)`.
    pub fn next(*_): CountedItem? {
        let curr: i64 = 0;
        if (lv := _.last) {
            curr = lv;
            _.last = null;
        } else {
            if (first := _.iter.next()) {
                curr = first;
            } else {
                return null;
            }
        }
        let cnt: usize = 1;
        while (nxt := _.iter.next()) {
            if ((_.pred)(curr, nxt)) {
                cnt = cnt + 1;
            } else {
                _.last = nxt;
                return CountedItem { count: cnt, value: curr };
            }
        }
        return CountedItem { count: cnt, value: curr };
    }
}

// ============================================================================
// 2. `UniqueBy` & `Unique` (`unique_impl.rs`)
// ============================================================================

/// Fixed-capacity open-addressed set for zero-heap unique/duplicate tracking.
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct SeenKeySet {
    pub keys: [512]i64,
    pub count: usize,

    /// Creates an empty `SeenKeySet`.
    pub static fn new(): SeenKeySet {
        return SeenKeySet { keys: [0; 512], count: 0 };
    }

    /// Returns true if `k` is already in the set.
    pub fn contains(k: i64): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.keys[i] == k) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    /// Inserts `k` if absent. Returns true if `k` was newly inserted, false if already present.
    pub fn insert(*_, k: i64): bool {
        if (_.contains(k)) {
            return false;
        }
        if (_.count < 512) {
            _.keys[_.count] = k;
            _.count = _.count + 1;
        }
        return true;
    }
}

/// An iterator adaptor that filters out elements that have already been produced once
/// based on a key extraction function (`unique_impl.rs`).
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct UniqueBy {
    pub iter: SliceIter,
    pub used: SeenKeySet,
    pub key_fn: fn(i64): i64,

    /// Creates a new `UniqueBy` adaptor.
    pub static fn new(iter: SliceIter, key_fn: fn(i64): i64): UniqueBy {
        return UniqueBy {
            iter: iter,
            used: SeenKeySet.new(),
            key_fn: key_fn,
        };
    }

    /// Yields the next element whose key has not been seen before.
    pub fn next(*_): i64? {
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            if (_.used.insert(k)) {
                return v;
            }
        }
        return null;
    }

    /// Double-ended support: yields from the back if key is unseen.
    pub fn next_back(*_): i64? {
        while (v := _.iter.next_back()) {
            let k = (_.key_fn)(v);
            if (_.used.insert(k)) {
                return v;
            }
        }
        return null;
    }

    /// Returns `(min(1, lo), hi)` when set is empty, else `(0, hi)`.
    pub fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        let lo: usize = if (_.used.count == 0 && sh.lower > 0) 1 else 0;
        return SizeHint.new(lo, sh.upper);
    }
}

@cfg(FEATURE_USE_STD)
impl Iterator for UniqueBy {
    fn next(*_): i64? {
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            if (_.used.insert(k)) {
                return v;
            }
        }
        return null;
    }

    fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        let lo: usize = if (_.used.count == 0 && sh.lower > 0) 1 else 0;
        return SizeHint.new(lo, sh.upper);
    }
}

/// Identity key function for `Unique`.
pub fn identityKey(x: i64): i64 {
    return x;
}

/// An iterator adaptor that filters out duplicate elements (`unique_impl.rs`).
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct Unique {
    pub inner: UniqueBy,

    /// Creates a new `Unique` adaptor.
    pub static fn new(iter: SliceIter): Unique {
        return Unique { inner: UniqueBy.new(iter, identityKey) };
    }

    /// Yields the next unique element.
    pub fn next(*_): i64? {
        return _.inner.next();
    }

    /// Yields the next unique element from the back.
    pub fn next_back(*_): i64? {
        return _.inner.next_back();
    }

    /// Returns the size hint.
    pub fn size_hint(): SizeHint {
        return _.inner.size_hint();
    }
}

// ============================================================================
// 3. `KeyMethod`, `KeyXorValue`, `DuplicatesBy`, `Duplicates` (`duplicates_impl.rs`)
// ============================================================================

/// Trait abstracting key extraction for `DuplicatesBy` / `Duplicates` (`duplicates_impl.rs`).
pub trait KeyMethod {
    /// Extracts the deduplication key from a value.
    fn make_key(*_, value: i64): i64;
}

/// Trait representing an entry holding either just a key or a `(key, value)` pair
/// (`duplicates_impl.rs`).
pub trait KeyXorValue {
    /// Returns the key stored in this entry.
    fn key_of(): i64;
    /// Returns the value stored in this entry.
    fn value_of(): i64;
}

/// Concrete `KeyXorValue` storing a key-value pair.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct KeyValueEntry {
    pub key: i64,
    pub value: i64,
}

impl KeyXorValue for KeyValueEntry {
    fn key_of(): i64 {
        return _.key;
    }

    fn value_of(): i64 {
        return _.value;
    }
}

/// Identity `KeyMethod` used by `Duplicates`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct JustValueKey {
    pub _marker: u8,
}

impl KeyMethod for JustValueKey {
    fn make_key(*_, value: i64): i64 {
        return value;
    }
}

/// Closure-backed `KeyMethod` used by `DuplicatesBy`.
@[Copy, Clone, Debug]
pub struct ByFnKey {
    pub f: fn(i64): i64,
}

impl KeyMethod for ByFnKey {
    fn make_key(*_, value: i64): i64 {
        return (_.f)(value);
    }
}

/// Tracks seen-once vs already-emitted keys for `DuplicatesBy` (`duplicates_impl.rs`).
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct DuplicateTracker {
    pub keys: [512]i64,
    pub states: [512]u8,
    pub count: usize,

    /// Creates an empty tracker.
    pub static fn new(): DuplicateTracker {
        return DuplicateTracker {
            keys: [0; 512],
            states: [0; 512],
            count: 0,
        };
    }

    /// Records `key`. Returns `true` ONLY on the second occurrence (when it becomes a duplicate
    /// for the first time), and `false` on the first or third+ occurrences.
    pub fn observe(*_, key: i64): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.keys[i] == key) {
                if (_.states[i] == 1) {
                    _.states[i] = 2;
                    return true;
                }
                return false;
            }
            i = i + 1;
        }
        if (_.count < 512) {
            _.keys[_.count] = key;
            _.states[_.count] = 1;
            _.count = _.count + 1;
        }
        return false;
    }
}

/// An iterator adaptor that yields each element whose key appears more than once,
/// yielding each duplicate key exactly once (`duplicates_impl.rs`).
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct DuplicatesBy {
    pub iter: SliceIter,
    pub tracker: DuplicateTracker,
    pub key_fn: fn(i64): i64,

    /// Creates a new `DuplicatesBy` adaptor.
    pub static fn new(iter: SliceIter, key_fn: fn(i64): i64): DuplicatesBy {
        return DuplicatesBy {
            iter: iter,
            tracker: DuplicateTracker.new(),
            key_fn: key_fn,
        };
    }

    /// Yields the next duplicate element.
    pub fn next(*_): i64? {
        while (v := _.iter.next()) {
            let k = (_.key_fn)(v);
            if (_.tracker.observe(k)) {
                return v;
            }
        }
        return null;
    }

    /// Double-ended support.
    pub fn next_back(*_): i64? {
        while (v := _.iter.next_back()) {
            let k = (_.key_fn)(v);
            if (_.tracker.observe(k)) {
                return v;
            }
        }
        return null;
    }

    /// Returns `(0, hi / 2)`.
    pub fn size_hint(): SizeHint {
        let sh = _.iter.size_hint();
        let hi: usize? = null;
        if (u := sh.upper) {
            hi = u / 2;
        }
        return SizeHint.new(0, hi);
    }
}

/// An iterator adaptor that yields duplicate elements (each duplicate value yielded once)
/// (`duplicates_impl.rs`).
@cfg(FEATURE_USE_STD)
@[Copy, Clone, Debug]
pub struct Duplicates {
    pub inner: DuplicatesBy,

    /// Creates a new `Duplicates` adaptor.
    pub static fn new(iter: SliceIter): Duplicates {
        return Duplicates { inner: DuplicatesBy.new(iter, identityKey) };
    }

    /// Yields the next duplicate element.
    pub fn next(*_): i64? {
        return _.inner.next();
    }

    /// Yields the next duplicate element from the back.
    pub fn next_back(*_): i64? {
        return _.inner.next_back();
    }

    /// Returns the size hint.
    pub fn size_hint(): SizeHint {
        return _.inner.size_hint();
    }
}
