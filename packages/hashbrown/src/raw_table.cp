// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Generic SwissTable `Bucket<T>`, `RawTable<T>`, `RawIterRange<T>`, `RawIter<T>`,
// `RawIntoIter<T>`, `RawDrain<T>`, `RawExtractIf<T>`, `RawIterHashInner`, and
// `RawIterHash<T>` migrated 1:1 from hashbrown 0.14.5 (`src/raw/mod.rs`).

import { Global, TryReserveError } from "./macros.cp";
import {
    EMPTY,
    DELETED,
    GROUP_WIDTH,
    BitMask,
    BitMaskIter,
    ProbeSeq,
    h2,
    isFull,
    specialIsEmpty,
} from "./raw_bitmask.cp";
import { Group } from "./raw_group.cp";
import {
    TableLayout,
    Fallibility,
    InsertSlot,
    FindOrInsertResult,
    AllocationInfo,
    bucketMaskToCapacity,
    capacityToBuckets,
    isInSameGroup,
} from "./raw_layout.cp";
import { RawTableInner, ReserveOutcome, TableMetrics } from "./raw_inner.cp";

/// Compile-time feature flag: enables raw `RawTable<T>` and raw iterator APIs.
pub const FEATURE_RAW: bool = true;

// ============================================================================
// Bucket<T> (src/raw/mod.rs)
// ============================================================================

/// A reference to a hash table bucket containing a `T`.
///
/// Mirrors `hashbrown::raw::Bucket<T>`. Carries the bucket index within its
/// owning `RawTable<T>` along with its materialized value.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Bucket<T> {
    /// Bucket slot index in `0..buckets`.
    pub index: usize,
    /// Cached value snapshot at this bucket.
    pub value: T,

    /// Constructs a `Bucket<T>` handle for `index` and `value`.
    pub static fn new(index: usize, value: T): Bucket<T> {
        return Bucket<T> { index: index, value: value };
    }

    /// Returns the bucket index within the owning `RawTable`.
    pub fn bucketIndex(): usize {
        return _.index;
    }

    /// Returns a read of the bucket's stored value (`Bucket::read`).
    pub fn read(): T {
        return _.value;
    }

    /// Overwrites the cached value in this bucket handle (`Bucket::write`).
    pub fn write(*_, val: T) {
        _.value = val;
    }

    /// Replaces the value in this bucket handle and returns the previous value.
    pub fn replace(*_, val: T): T {
        let old = _.value;
        _.value = val;
        return old;
    }
}

/// Slot storage wrapper for `RawTable<T>`, pairing occupancy with value storage.
pub struct RawSlot<T> {
    /// Whether this slot currently holds an initialized `T`.
    pub occupied: bool,
    /// The stored element (valid iff `occupied == true`).
    pub value: T?,

    /// Creates an empty `RawSlot<T>`.
    pub static fn empty(): RawSlot<T> {
        return RawSlot<T> { occupied: false, value: null };
    }

    /// Creates an occupied `RawSlot<T>` holding `val`.
    pub static fn full(val: T): RawSlot<T> {
        return RawSlot<T> { occupied: true, value: val };
    }
}

// ============================================================================
// RawTable<T> (src/raw/mod.rs)
// ============================================================================

/// A raw SwissTable hash table with an explicit hashing / equality interface.
///
/// Mirrors `hashbrown::raw::RawTable<T, A = Global>`.
/// Stores SwissTable control bytes in `table: RawTableInner` and bucket payloads
/// in `slots: Vec<RawSlot<T> >`, providing O(1) amortized SWAR group probing,
/// automatic load-factor resizing (7/8 max load), in-place tombstone rehashing,
/// and full raw iterator support.
pub struct RawTable<T> {
    /// Non-generic SwissTable control-byte engine.
    pub table: RawTableInner,
    /// Parallel bucket payload storage (length == `table.buckets()`).
    pub slots: Vec<RawSlot<T> >,
    /// Allocator instance (default `Global`).
    pub alloc: Global,

    /// Creates a new empty `RawTable<T>` without allocating any buckets.
    ///
    /// Mirrors `RawTable::new`.
    pub static fn new(): RawTable<T> {
        return RawTable<T>.newIn(Global.default());
    }

    /// Creates a new empty `RawTable<T>` with the given allocator.
    ///
    /// Mirrors `RawTable::new_in`.
    pub static fn newIn(alloc: Global): RawTable<T> {
        let layout = TableLayout.new(16, 8);
        return RawTable<T> {
            table: RawTableInner.newEmpty(layout),
            slots: [],
            alloc: alloc,
        };
    }

    /// Creates a new `RawTable<T>` with enough capacity to hold at least `capacity`
    /// elements without reallocating.
    ///
    /// Mirrors `RawTable::with_capacity`.
    pub static fn withCapacity(cap: usize): RawTable<T> {
        return RawTable<T>.withCapacityIn(cap, Global.default());
    }

    /// Creates a new `RawTable<T>` with `cap` and explicit allocator `alloc`.
    ///
    /// Mirrors `RawTable::with_capacity_in`.
    pub static fn withCapacityIn(cap: usize, alloc: Global): RawTable<T> {
        let layout = TableLayout.new(16, 8);
        let inner = RawTableInner.withCapacity(cap, layout);
        let num_buckets = inner.buckets();
        let slots: Vec<RawSlot<T> > = [];
        let i: usize = 0;
        while (i < num_buckets) {
            slots.push(RawSlot<T>.empty());
            i = i + 1;
        }
        return RawTable<T> {
            table: inner,
            slots: slots,
            alloc: alloc,
        };
    }

    /// Attempts to create a new `RawTable<T>` with capacity for `cap` elements,
    /// returning `null` on overflow or allocation error.
    ///
    /// Mirrors `RawTable::try_with_capacity_in`.
    pub static fn tryWithCapacityIn(cap: usize, alloc: Global): RawTable<T>? {
        let layout = TableLayout.new(16, 8);
        if (inner := RawTableInner.fallibleWithCapacity(cap, layout, Fallibility.Fallible)) {
            let num_buckets = inner.buckets();
            let slots: Vec<RawSlot<T> > = [];
            let i: usize = 0;
            while (i < num_buckets) {
                slots.push(RawSlot<T>.empty());
                i = i + 1;
            }
            return RawTable<T> {
                table: inner,
                slots: slots,
                alloc: alloc,
            };
        }
        return null;
    }

    /// Returns a copy of the underlying allocator.
    pub fn allocator(): Global {
        return _.alloc;
    }

    /// Returns the number of elements the table can hold without reallocating.
    pub fn capacity(): usize {
        return _.table.capacity();
    }

    /// Returns the number of elements currently in the table.
    pub fn len(): usize {
        return _.table.len();
    }

    /// Returns `true` if the table contains no elements.
    pub fn isEmpty(): bool {
        return _.table.isEmpty();
    }

    /// Returns the number of buckets in the table.
    pub fn buckets(): usize {
        return _.table.buckets();
    }

    /// Returns `true` if bucket `index` is currently occupied.
    pub fn isBucketFull(index: usize): bool {
        return _.table.isBucketFull(index);
    }

    /// Returns the total byte size of the table's current allocation.
    pub fn allocationSize(): usize {
        return _.table.allocationSize();
    }

    /// Returns the `AllocationInfo` of the underlying table.
    pub fn allocationInfo(): AllocationInfo {
        return _.table.allocationInfo();
    }

    /// Returns diagnostic occupancy metrics for this table.
    pub fn metrics(): TableMetrics {
        return _.table.metrics();
    }

    /// Reads the element at bucket `index`, or `null` if empty.
    pub fn getAt(index: usize): T? {
        if (index >= _.slots.len || !_.table.isBucketFull(index)) {
            return null;
        }
        return _.slots[index].value;
    }

    /// Overwrites the element at an already-occupied bucket `index`, returning the old value.
    pub fn replaceAt(*_, index: usize, value: T): T? {
        if (index >= _.slots.len || !_.table.isBucketFull(index)) {
            return null;
        }
        let old = _.slots[index].value;
        _.slots[index] = RawSlot<T>.full(value);
        return old;
    }

    /// Searches for an element with `hash_val` satisfying predicate `eq`.
    /// Returns the matching bucket index, or `null` if not found.
    ///
    /// Mirrors `RawTable::find`.
    pub fn find(hash_val: u64, eq: fn (item: T) bool): usize? {
        if (_.table.isEmptySingleton()) {
            return null;
        }
        let tag = h2(hash_val);
        let seq = _.table.probeSeq(hash_val);
        let limit = _.table.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = _.table.loadGroup(seq.pos);
            let mask_iter = group.matchByte(tag).intoIter();
            while (mask_iter.hasNext()) {
                if (b := mask_iter.next()) {
                    let idx = (seq.pos + b) & _.table.bucket_mask;
                    if (_.table.ctrlByte(idx) == tag && _.slots[idx].occupied) {
                        if (v := _.slots[idx].value) {
                            if (eq(v)) {
                                return idx;
                            }
                        }
                    }
                }
            }
            if (group.matchEmpty().anyBitSet()) {
                return null;
            }
            seq.moveNext(_.table.bucket_mask);
            steps = steps + 1;
        }
        return null;
    }

    /// Searches for an element with `hash_val` matching `eq`, returning its value if present.
    ///
    /// Mirrors `RawTable::get`.
    pub fn get(hash_val: u64, eq: fn (item: T) bool): T? {
        if (idx := _.find(hash_val, eq)) {
            return _.slots[idx].value;
        }
        return null;
    }

    /// Searches for an element with `hash_val` matching `eq`; if found returns
    /// `FindOrInsertResult.ok(bucket_idx)`, otherwise ensures capacity and returns
    /// `FindOrInsertResult.err(InsertSlot)`.
    ///
    /// Mirrors `RawTable::find_or_find_insert_slot`.
    pub fn findOrFindInsertSlot(
        *_,
        hash_val: u64,
        eq: fn (item: T) bool,
        hasher: fn (item: T) u64,
    ): FindOrInsertResult {
        _.reserve(1, hasher);
        let tag = h2(hash_val);
        let seq = _.table.probeSeq(hash_val);
        let insert_slot_found: bool = false;
        let insert_slot_idx: usize = 0;
        let limit = _.table.buckets();
        let steps: usize = 0;

        while (steps <= limit) {
            let group = _.table.loadGroup(seq.pos);
            let mask_iter = group.matchByte(tag).intoIter();
            while (mask_iter.hasNext()) {
                if (b := mask_iter.next()) {
                    let idx = (seq.pos + b) & _.table.bucket_mask;
                    if (_.table.ctrlByte(idx) == tag && _.slots[idx].occupied) {
                        if (v := _.slots[idx].value) {
                            if (eq(v)) {
                                return FindOrInsertResult.ok(idx);
                            }
                        }
                    }
                }
            }

            if (!insert_slot_found) {
                if (empty_or_del := _.table.findInsertSlotInGroup(group, seq)) {
                    insert_slot_found = true;
                    insert_slot_idx = empty_or_del;
                }
            }

            if (group.matchEmpty().anyBitSet()) {
                return FindOrInsertResult.err(InsertSlot.new(insert_slot_idx));
            }
            seq.moveNext(_.table.bucket_mask);
            steps = steps + 1;
        }
        return FindOrInsertResult.err(InsertSlot.new(insert_slot_idx));
    }

    /// Inserts `value` at a previously located `slot` with `hash_val`, returning the
    /// bucket index.
    ///
    /// Mirrors `RawTable::insert_in_slot`.
    pub fn insertInSlot(*_, hash_val: u64, slot: InsertSlot, value: T): usize {
        _.table.prepareInsertSlot(slot.index, hash_val);
        _.slots[slot.index] = RawSlot<T>.full(value);
        return slot.index;
    }

    /// Inserts a new element into the table without checking for duplicates, growing
    /// or rehashing if necessary. Returns the inserted bucket index.
    ///
    /// Mirrors `RawTable::insert`.
    pub fn insert(*_, hash_val: u64, value: T, hasher: fn (item: T) u64): usize {
        _.reserve(1, hasher);
        let slot = _.table.findInsertSlot(hash_val);
        return _.insertInSlot(hash_val, slot, value);
    }

    /// Inserts an element assuming capacity has already been reserved (`insert_no_grow`).
    pub fn insertNoGrow(*_, hash_val: u64, value: T): usize {
        let slot = _.table.findInsertSlot(hash_val);
        return _.insertInSlot(hash_val, slot, value);
    }

    /// Removes the element at bucket `index` and returns its value, updating control bytes.
    ///
    /// Mirrors `RawTable::remove`.
    pub fn removeAt(*_, index: usize): T? {
        if (index >= _.slots.len || !_.table.isBucketFull(index)) {
            return null;
        }
        let val = _.slots[index].value;
        _.slots[index] = RawSlot<T>.empty();
        _.table.erase(index);
        return val;
    }

    /// Finds and removes an element with `hash_val` satisfying `eq`, returning it if found.
    ///
    /// Mirrors `RawTable::remove_entry`.
    pub fn removeEntry(*_, hash_val: u64, eq: fn (item: T) bool): T? {
        if (idx := _.find(hash_val, eq)) {
            return _.removeAt(idx);
        }
        return null;
    }

    /// Erases the element at bucket `index` without returning it.
    ///
    /// Mirrors `RawTable::erase`.
    pub fn erase(*_, index: usize) {
        let _removed = _.removeAt(index);
    }

    /// Removes all elements from the table while retaining its allocated capacity.
    ///
    /// Mirrors `RawTable::clear`.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            _.slots[i] = RawSlot<T>.empty();
            i = i + 1;
        }
        _.table.clearNoDrop();
    }

    /// Ensures that at least `additional` more elements can be inserted without
    /// reallocating. May perform an in-place rehash if enough tombstones exist.
    ///
    /// Mirrors `RawTable::reserve`.
    pub fn reserve(*_, additional: usize, hasher: fn (item: T) u64) {
        let _outcome = _.tryReserve(additional, hasher);
    }

    /// Fallible version of `reserve`, returning `ReserveOutcome`.
    ///
    /// Mirrors `RawTable::try_reserve`.
    pub fn tryReserve(*_, additional: usize, hasher: fn (item: T) u64): ReserveOutcome {
        if (_.table.canInsertWithoutRehash(additional)) {
            return ReserveOutcome.success();
        }
        if (_.table.shouldRehashInPlace(additional)) {
            _.rehashInPlace(hasher);
            return ReserveOutcome.success();
        }
        if (target := _.table.targetBucketsFor(additional)) {
            return _.resizeToBuckets(target, hasher);
        }
        return ReserveOutcome.failure(TryReserveError.capacityOverflow());
    }

    /// Rehashes all elements in place to clear tombstones without reallocating.
    ///
    /// Mirrors `RawTable::rehash_in_place`.
    pub fn rehashInPlace(*_, hasher: fn (item: T) u64) {
        if (_.table.isEmptySingleton()) {
            return;
        }
        let num_buckets = _.table.buckets();
        let saved: Vec<T> = [];
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (v := _.slots[i].value) {
                    saved.push(v);
                }
            }
            _.slots[i] = RawSlot<T>.empty();
            i = i + 1;
        }
        _.table.clearNoDrop();
        let j: usize = 0;
        while (j < saved.len) {
            let item = saved[j];
            let h = hasher(item);
            let slot = _.table.findInsertSlot(h);
            _.table.prepareInsertSlot(slot.index, h);
            _.slots[slot.index] = RawSlot<T>.full(item);
            j = j + 1;
        }
    }

    /// Resizes the table to `new_buckets` (a power of two, or 0 for empty singleton),
    /// rehashing all live elements using `hasher`.
    ///
    /// Mirrors `RawTable::resize`.
    pub fn resizeToBuckets(*_, new_buckets: usize, hasher: fn (item: T) u64): ReserveOutcome {
        let new_inner = RawTableInner.newWithBuckets(new_buckets, _.table.layout);
        let new_slots: Vec<RawSlot<T> > = [];
        let i: usize = 0;
        while (i < new_buckets) {
            new_slots.push(RawSlot<T>.empty());
            i = i + 1;
        }

        let old_buckets = _.table.buckets();
        let j: usize = 0;
        while (j < old_buckets) {
            if (_.table.isBucketFull(j) && _.slots[j].occupied) {
                if (item := _.slots[j].value) {
                    let h = hasher(item);
                    let slot = new_inner.findInsertSlot(h);
                    new_inner.prepareInsertSlot(slot.index, h);
                    new_slots[slot.index] = RawSlot<T>.full(item);
                }
            }
            j = j + 1;
        }

        _.table = new_inner;
        _.slots = new_slots;
        return ReserveOutcome.success();
    }

    /// Shrinks the capacity of the table with a lower bound of `min_size`.
    ///
    /// Mirrors `RawTable::shrink_to`.
    pub fn shrinkTo(*_, min_size: usize, hasher: fn (item: T) u64) {
        let min_cap = if (min_size > _.table.items) { min_size } else { _.table.items };
        if (min_cap == 0) {
            _.table = RawTableInner.newEmpty(_.table.layout);
            _.slots = [];
            return;
        }
        if (target := capacityToBuckets(min_cap)) {
            if (target < _.table.buckets()) {
                let _res = _.resizeToBuckets(target, hasher);
            }
        }
    }

    /// Retains only elements satisfying predicate `f`.
    pub fn retain(*_, f: fn (item: T) bool) {
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (v := _.slots[i].value) {
                    if (!f(v)) {
                        _.slots[i] = RawSlot<T>.empty();
                        _.table.erase(i);
                    }
                }
            }
            i = i + 1;
        }
    }

    /// Returns a `RawIter<T>` over all live elements in the table.
    ///
    /// Mirrors `RawTable::iter`.
    pub fn iter(): RawIter<T> {
        let items: Vec<T> = [];
        let indices: Vec<usize> = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (v := _.slots[i].value) {
                    items.push(v);
                    indices.push(i);
                }
            }
            i = i + 1;
        }
        return RawIter<T> {
            items: items,
            indices: indices,
            pos: 0,
        };
    }

    /// Returns a `RawIterHash<T>` iterating over all elements whose H2 tag matches `hash_val`.
    ///
    /// Mirrors `RawTable::iter_hash`.
    pub fn iterHash(hash_val: u64): RawIterHash<T> {
        let candidates = _.table.collectHashCandidates(hash_val);
        let items: Vec<T> = [];
        let indices: Vec<usize> = [];
        let i: usize = 0;
        while (i < candidates.len) {
            let idx = candidates[i];
            if (idx < _.slots.len && _.slots[idx].occupied) {
                if (v := _.slots[idx].value) {
                    items.push(v);
                    indices.push(idx);
                }
            }
            i = i + 1;
        }
        return RawIterHash<T> {
            items: items,
            indices: indices,
            pos: 0,
            hash_val: hash_val,
        };
    }

    /// Drains all elements out of the table while keeping its allocated capacity,
    /// returning a `RawDrain<T>` iterator over the removed items.
    ///
    /// Mirrors `RawTable::drain`.
    pub fn drain(*_): RawDrain<T> {
        let items: Vec<T> = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (v := _.slots[i].value) {
                    items.push(v);
                }
                _.slots[i] = RawSlot<T>.empty();
            }
            i = i + 1;
        }
        _.table.clearNoDrop();
        return RawDrain<T> {
            items: items,
            pos: 0,
        };
    }

    /// Consumes the table into a `RawIntoIter<T>` yielding all elements.
    ///
    /// Mirrors `RawTable::into_iter`.
    pub fn intoIter(*_): RawIntoIter<T> {
        let items: Vec<T> = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (v := _.slots[i].value) {
                    items.push(v);
                }
                _.slots[i] = RawSlot<T>.empty();
            }
            i = i + 1;
        }
        _.table = RawTableInner.newEmpty(_.table.layout);
        _.slots = [];
        return RawIntoIter<T> {
            items: items,
            pos: 0,
        };
    }

    /// Extracts all elements for which `pred` returns `true`, removing them from
    /// the table and returning a `RawExtractIf<T>` over the extracted elements.
    ///
    /// Mirrors `RawTable::extract_if`.
    pub fn extractIf(*_, pred: fn (item: T) bool): RawExtractIf<T> {
        let extracted: Vec<T> = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (item := _.slots[i].value) {
                    if (pred(item)) {
                        extracted.push(item);
                        _.slots[i] = RawSlot<T>.empty();
                        _.table.erase(i);
                    }
                }
            }
            i = i + 1;
        }
        return RawExtractIf<T> {
            items: extracted,
            pos: 0,
        };
    }

    /// Deep-clones the `RawTable<T>` (both control bytes and bucket slots).
    pub fn cloneTable(): RawTable<T> {
        let new_inner = _.table.cloneInner();
        let new_slots: Vec<RawSlot<T> > = [];
        let i: usize = 0;
        while (i < _.slots.len) {
            let s = _.slots[i];
            if (s.occupied) {
                if (v := s.value) {
                    new_slots.push(RawSlot<T>.full(v));
                } else {
                    new_slots.push(RawSlot<T>.empty());
                }
            } else {
                new_slots.push(RawSlot<T>.empty());
            }
            i = i + 1;
        }
        return RawTable<T> {
            table: new_inner,
            slots: new_slots,
            alloc: _.alloc,
        };
    }
}

// ============================================================================
// Raw Iterators: RawIterRange, RawIter, RawIntoIter, RawDrain, RawExtractIf,
// RawIterHashInner, RawIterHash (src/raw/mod.rs)
// ============================================================================

/// Iterator over a sub-range of buckets in a `RawTable`, used by both sequential
/// and parallel (`rayon`) iteration (`hashbrown::raw::RawIterRange`).
pub struct RawIterRange<T> {
    /// Snapshot of elements in this sub-range.
    pub items: Vec<T>,
    /// Start cursor (inclusive).
    pub start: usize,
    /// End cursor (exclusive).
    pub end: usize,

    /// Constructs a `RawIterRange<T>` covering `items[start..end]`.
    pub static fn new(items: Vec<T>, start: usize, end: usize): RawIterRange<T> {
        return RawIterRange<T> {
            items: items,
            start: start,
            end: end,
        };
    }

    /// Yields the next element in the range, or `null`.
    pub fn next(*_): T? {
        if (_.start >= _.end || _.start >= _.items.len) {
            return null;
        }
        let val = _.items[_.start];
        _.start = _.start + 1;
        return val;
    }

    /// Returns the remaining number of elements in this range.
    pub fn len(): usize {
        if (_.start >= _.end) {
            return 0;
        }
        return _.end - _.start;
    }

    /// Returns `true` if no elements remain.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Splits this range in half for parallel work-stealing, returning the right half
    /// or `null` if fewer than 2 elements remain.
    pub fn split(*_): RawIterRange<T>? {
        let remaining = _.len();
        if (remaining < 2) {
            return null;
        }
        let mid = _.start + (remaining / 2);
        let right_items: Vec<T> = [];
        let i = mid;
        while (i < _.end && i < _.items.len) {
            right_items.push(_.items[i]);
            i = i + 1;
        }
        let right_len = right_items.len;
        _.end = mid;
        return RawIterRange<T> {
            items: right_items,
            start: 0,
            end: right_len,
        };
    }
}

/// Iterator over all occupied buckets in a `RawTable<T>`, mirroring `hashbrown::raw::RawIter<T>`.
pub struct RawIter<T> {
    /// Live elements captured from the table.
    pub items: Vec<T>,
    /// Corresponding bucket indices.
    pub indices: Vec<usize>,
    /// Current cursor index.
    pub pos: usize,

    /// Advances the iterator and returns the next element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Advances the iterator and returns the next `Bucket<T>` (index + value), or `null`.
    pub fn nextBucket(*_): Bucket<T>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let b = Bucket<T>.new(_.indices[_.pos], _.items[_.pos]);
        _.pos = _.pos + 1;
        return b;
    }

    /// Returns the exact number of remaining elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if no elements remain.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Converts remaining elements into a splittable `RawIterRange<T>`.
    pub fn intoRange(): RawIterRange<T> {
        let copy: Vec<T> = [];
        let i = _.pos;
        while (i < _.items.len) {
            copy.push(_.items[i]);
            i = i + 1;
        }
        let n = copy.len;
        return RawIterRange<T>.new(copy, 0, n);
    }
}

/// Owning iterator that yields all elements from a consumed `RawTable<T>`.
///
/// Mirrors `hashbrown::raw::RawIntoIter<T, A>`.
pub struct RawIntoIter<T> {
    /// Owned elements to yield.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Yields the next element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the number of remaining elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// Draining iterator over a `RawTable<T>`, mirroring `hashbrown::raw::RawDrain<T, A>`.
pub struct RawDrain<T> {
    /// Drained elements.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Yields the next drained element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the number of remaining drained elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// Conditional extraction iterator over a `RawTable<T>`, mirroring
/// `hashbrown::raw::RawExtractIf<T, A>`.
pub struct RawExtractIf<T> {
    /// Elements extracted by the predicate.
    pub items: Vec<T>,
    /// Current cursor index.
    pub pos: usize,

    /// Yields the next extracted element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Returns the number of remaining extracted elements.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    /// Returns `true` if exhausted.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// Non-generic probe-state for hash-matched iteration (`hashbrown::raw::RawIterHashInner`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RawIterHashInner {
    /// Current probe sequence state.
    pub probe_seq: ProbeSeq,
    /// Current matching bitmask within the active group.
    pub current_group: BitMaskIter,
    /// Target 7-bit H2 tag being matched.
    pub tag: u8,
    /// Table bucket mask.
    pub bucket_mask: usize,
    /// Whether an `EMPTY` byte has already been seen (terminating probing).
    pub finished: bool,

    /// Initializes a `RawIterHashInner` for `hash_val` and `bucket_mask`.
    pub static fn new(hash_val: u64, bucket_mask: usize): RawIterHashInner {
        return RawIterHashInner {
            probe_seq: ProbeSeq.start(hash_val, bucket_mask),
            current_group: BitMask.empty().intoIter(),
            tag: h2(hash_val),
            bucket_mask: bucket_mask,
            finished: bucket_mask == 0,
        };
    }

    /// Returns `true` if probing has reached an `EMPTY` slot.
    pub fn isFinished(): bool {
        return _.finished;
    }
}

/// Iterator over all buckets in a `RawTable<T>` whose H2 tag matches a given hash.
///
/// Mirrors `hashbrown::raw::RawIterHash<T>`.
pub struct RawIterHash<T> {
    /// Matching candidate elements.
    pub items: Vec<T>,
    /// Corresponding bucket indices.
    pub indices: Vec<usize>,
    /// Current cursor index.
    pub pos: usize,
    /// The 64-bit hash value queried.
    pub hash_val: u64,

    /// Yields the next hash-matched element, or `null`.
    pub fn next(*_): T? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let val = _.items[_.pos];
        _.pos = _.pos + 1;
        return val;
    }

    /// Yields the next hash-matched `Bucket<T>`, or `null`.
    pub fn nextBucket(*_): Bucket<T>? {
        if (_.pos >= _.items.len) {
            return null;
        }
        let b = Bucket<T>.new(_.indices[_.pos], _.items[_.pos]);
        _.pos = _.pos + 1;
        return b;
    }

    /// Returns the number of remaining hash-matched candidates.
    pub fn len(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }
}

// ============================================================================
// RawTable Snapshot, Bulk Helpers & Concrete RawTableU64 (src/raw/mod.rs)
// ============================================================================

/// Diagnostic snapshot of a single occupied bucket in a `RawTable<T>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RawBucketSnapshot<T> {
    /// Bucket index in `0..buckets`.
    pub bucket_index: usize,
    /// Stored 7-bit H2 control tag (`0x00..=0x7F`).
    pub h2_tag: u8,
    /// Stored element value.
    pub value: T,

    /// Constructs a `RawBucketSnapshot<T>`.
    pub static fn new(bucket_index: usize, h2_tag: u8, value: T): RawBucketSnapshot<T> {
        return RawBucketSnapshot<T> {
            bucket_index: bucket_index,
            h2_tag: h2_tag,
            value: value,
        };
    }
}

/// Concrete zero-closure `RawTable<u64>` backed directly by `RawTableInner` and
/// `Vec<RawSlot<u64>>`, providing direct low-level SwissTable operations for
/// `u64` payloads (hashing/equality supplied per-call or via fast FNV/folded mix).
@cfg(FEATURE_RAW)
pub struct RawTableU64 {
    /// Non-generic SwissTable control-byte engine.
    pub table: RawTableInner,
    /// Parallel bucket payload storage.
    pub slots: Vec<RawSlot<u64> >,
    /// Allocator instance.
    pub alloc: Global,

    /// Creates a new empty `RawTableU64` without allocating.
    pub static fn new(): RawTableU64 {
        let layout = TableLayout.new(8, 8);
        return RawTableU64 {
            table: RawTableInner.newEmpty(layout),
            slots: [],
            alloc: Global.default(),
        };
    }

    /// Creates a new `RawTableU64` with capacity for at least `cap` elements.
    pub static fn withCapacity(cap: usize): RawTableU64 {
        let layout = TableLayout.new(8, 8);
        let inner = RawTableInner.withCapacity(cap, layout);
        let num_buckets = inner.buckets();
        let slots: Vec<RawSlot<u64> > = [];
        let i: usize = 0;
        while (i < num_buckets) {
            slots.push(RawSlot<u64>.empty());
            i = i + 1;
        }
        return RawTableU64 {
            table: inner,
            slots: slots,
            alloc: Global.default(),
        };
    }

    /// Returns the number of elements currently in the table.
    pub fn len(): usize { return _.table.len(); }
    /// Returns the effective capacity.
    pub fn capacity(): usize { return _.table.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.table.isEmpty(); }
    /// Returns total bucket count.
    pub fn buckets(): usize { return _.table.buckets(); }
    /// Returns total backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.table.allocationSize(); }
    /// Returns occupancy metrics.
    pub fn metrics(): TableMetrics { return _.table.metrics(); }

    /// Computes a fast 64-bit hash for a `u64` value (folded multiply mix).
    pub static fn hashU64Val(x: u64): u64 {
        let a = (x ^ 0x243F_6A88_85A3_08D3) as u128;
        let b = (6364136223846793005 as u64) as u128;
        let prod = a *% b;
        let lo = (prod & 0xFFFF_FFFF_FFFF_FFFF) as u64;
        let hi = ((prod >> 64) & 0xFFFF_FFFF_FFFF_FFFF) as u64;
        return lo ^ hi;
    }

    /// Searches for `target` with precomputed `hash_val`, returning its bucket index or `null`.
    pub fn findWithHash(hash_val: u64, target: u64): usize? {
        if (_.table.isEmptySingleton()) {
            return null;
        }
        let tag = h2(hash_val);
        let seq = _.table.probeSeq(hash_val);
        let limit = _.table.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = _.table.loadGroup(seq.pos);
            let mask_iter = group.matchByte(tag).intoIter();
            while (mask_iter.hasNext()) {
                if (b := mask_iter.next()) {
                    let idx = (seq.pos + b) & _.table.bucket_mask;
                    if (_.table.ctrlByte(idx) == tag && _.slots[idx].occupied) {
                        if (v := _.slots[idx].value) {
                            if (v == target) {
                                return idx;
                            }
                        }
                    }
                }
            }
            if (group.matchEmpty().anyBitSet()) {
                return null;
            }
            seq.moveNext(_.table.bucket_mask);
            steps = steps + 1;
        }
        return null;
    }

    /// Searches for `target` using the built-in hash, returning its bucket index or `null`.
    pub fn find(target: u64): usize? {
        let h = RawTableU64.hashU64Val(target);
        return _.findWithHash(h, target);
    }

    /// Returns `true` if `target` is present in the table.
    pub fn contains(target: u64): bool {
        if (idx := _.find(target)) {
            let _i = idx;
            return true;
        }
        return false;
    }

    /// Reads the value at bucket `index`, or `null`.
    pub fn getAt(index: usize): u64? {
        if (index >= _.slots.len || !_.table.isBucketFull(index)) {
            return null;
        }
        return _.slots[index].value;
    }

    /// Inserts `value` with `hash_val`, growing or rehashing if needed.
    pub fn insertWithHash(*_, hash_val: u64, value: u64): usize {
        _.reserve(1);
        let slot = _.table.findInsertSlot(hash_val);
        _.table.prepareInsertSlot(slot.index, hash_val);
        _.slots[slot.index] = RawSlot<u64>.full(value);
        return slot.index;
    }

    /// Inserts `value` if absent; returns `true` if newly inserted.
    pub fn insertUnique(*_, value: u64): bool {
        let h = RawTableU64.hashU64Val(value);
        if (idx := _.findWithHash(h, value)) {
            let _i = idx;
            return false;
        }
        let _pos = _.insertWithHash(h, value);
        return true;
    }

    /// Removes the element at bucket `index` and returns it, or `null`.
    pub fn removeAt(*_, index: usize): u64? {
        if (index >= _.slots.len || !_.table.isBucketFull(index)) {
            return null;
        }
        let val = _.slots[index].value;
        _.slots[index] = RawSlot<u64>.empty();
        _.table.erase(index);
        return val;
    }

    /// Finds and removes `target`, returning it if present.
    pub fn removeEntry(*_, target: u64): u64? {
        if (idx := _.find(target)) {
            return _.removeAt(idx);
        }
        return null;
    }

    /// Clears all elements while retaining capacity.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            _.slots[i] = RawSlot<u64>.empty();
            i = i + 1;
        }
        _.table.clearNoDrop();
    }

    /// Reserves capacity for at least `additional` more elements.
    pub fn reserve(*_, additional: usize) {
        let _res = _.tryReserve(additional);
    }

    /// Fallibly reserves capacity for at least `additional` more elements.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome {
        if (_.table.canInsertWithoutRehash(additional)) {
            return ReserveOutcome.success();
        }
        if (_.table.shouldRehashInPlace(additional)) {
            _.rehashInPlace();
            return ReserveOutcome.success();
        }
        if (target := _.table.targetBucketsFor(additional)) {
            return _.resizeToBuckets(target);
        }
        return ReserveOutcome.failure(TryReserveError.capacityOverflow());
    }

    /// Rehashes all elements in place to clear tombstones.
    pub fn rehashInPlace(*_) {
        if (_.table.isEmptySingleton()) {
            return;
        }
        let num_buckets = _.table.buckets();
        let saved: Vec<u64> = [];
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (v := _.slots[i].value) {
                    saved.push(v);
                }
            }
            _.slots[i] = RawSlot<u64>.empty();
            i = i + 1;
        }
        _.table.clearNoDrop();
        let j: usize = 0;
        while (j < saved.len) {
            let item = saved[j];
            let h = RawTableU64.hashU64Val(item);
            let slot = _.table.findInsertSlot(h);
            _.table.prepareInsertSlot(slot.index, h);
            _.slots[slot.index] = RawSlot<u64>.full(item);
            j = j + 1;
        }
    }

    /// Resizes the table to `new_buckets`.
    pub fn resizeToBuckets(*_, new_buckets: usize): ReserveOutcome {
        let new_inner = RawTableInner.newWithBuckets(new_buckets, _.table.layout);
        let new_slots: Vec<RawSlot<u64> > = [];
        let i: usize = 0;
        while (i < new_buckets) {
            new_slots.push(RawSlot<u64>.empty());
            i = i + 1;
        }
        let old_buckets = _.table.buckets();
        let j: usize = 0;
        while (j < old_buckets) {
            if (_.table.isBucketFull(j) && _.slots[j].occupied) {
                if (item := _.slots[j].value) {
                    let h = RawTableU64.hashU64Val(item);
                    let slot = new_inner.findInsertSlot(h);
                    new_inner.prepareInsertSlot(slot.index, h);
                    new_slots[slot.index] = RawSlot<u64>.full(item);
                }
            }
            j = j + 1;
        }
        _.table = new_inner;
        _.slots = new_slots;
        return ReserveOutcome.success();
    }

    /// Shrinks the table capacity with a lower bound of `min_size`.
    pub fn shrinkTo(*_, min_size: usize) {
        let min_cap = if (min_size > _.table.items) { min_size } else { _.table.items };
        if (min_cap == 0) {
            _.table = RawTableInner.newEmpty(_.table.layout);
            _.slots = [];
            return;
        }
        if (target := capacityToBuckets(min_cap)) {
            if (target < _.table.buckets()) {
                let _res = _.resizeToBuckets(target);
            }
        }
    }

    /// Captures a full list of `RawBucketSnapshot<u64>` for all occupied buckets.
    pub fn snapshot(): Vec<RawBucketSnapshot<u64> > {
        let out: Vec<RawBucketSnapshot<u64> > = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (v := _.slots[i].value) {
                    out.push(RawBucketSnapshot<u64>.new(i, _.table.ctrlByte(i), v));
                }
            }
            i = i + 1;
        }
        return out;
    }

    /// Collects all occupied bucket indices in ascending bucket order.
    pub fn fullBucketIndices(): Vec<usize> {
        let out: Vec<usize> = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i)) {
                out.push(i);
            }
            i = i + 1;
        }
        return out;
    }

    /// Deep-clones this `RawTableU64`.
    pub fn cloneTable(): RawTableU64 {
        let new_inner = _.table.cloneInner();
        let new_slots: Vec<RawSlot<u64> > = [];
        let i: usize = 0;
        while (i < _.slots.len) {
            let s = _.slots[i];
            if (s.occupied) {
                if (v := s.value) {
                    new_slots.push(RawSlot<u64>.full(v));
                } else {
                    new_slots.push(RawSlot<u64>.empty());
                }
            } else {
                new_slots.push(RawSlot<u64>.empty());
            }
            i = i + 1;
        }
        return RawTableU64 {
            table: new_inner,
            slots: new_slots,
            alloc: _.alloc,
        };
    }
}
