// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Core non-generic SwissTable control-byte engine (`RawTableInner`) migrated 1:1
// from hashbrown 0.14.5 (`src/raw/mod.rs`).

import { MemLayout, TryReserveError, Global, Allocator } from "./macros.cp";
import {
    EMPTY,
    DELETED,
    GROUP_WIDTH,
    Tag,
    BitMask,
    BitMaskIter,
    ProbeSeq,
    h1,
    h2,
    isFull,
    specialIsEmpty,
} from "./raw_bitmask.cp";
import { Group, repeatByte } from "./raw_group.cp";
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

/// Compile-time feature flag: enables raw SwissTable inner engine APIs.
pub const FEATURE_RAW: bool = true;

/// Result of preparing a single bucket insertion (`prepareInsertSlot`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PreparedInsert {
    /// Target bucket index where the new item should be written.
    pub index: usize,
    /// Previous control byte at `index` (`EMPTY` or `DELETED`).
    pub old_ctrl: u8,
}

/// Result of a fallible reserve/resize operation on `RawTableInner`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReserveOutcome {
    /// `true` if the operation succeeded.
    pub ok: bool,
    /// Error details when `ok == false`.
    pub err: TryReserveError,

    /// Constructs a successful `ReserveOutcome`.
    pub static fn success(): ReserveOutcome {
        return ReserveOutcome {
            ok: true,
            err: TryReserveError.capacityOverflow(),
        };
    }

    /// Constructs a failed `ReserveOutcome` with `err_val`.
    pub static fn failure(err_val: TryReserveError): ReserveOutcome {
        return ReserveOutcome {
            ok: false,
            err: err_val,
        };
    }
}

/// Diagnostic snapshot of a `RawTableInner`'s occupancy and load metrics.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TableMetrics {
    /// Total number of buckets (0 for empty singleton, otherwise a power of two).
    pub buckets: usize,
    /// Number of currently occupied (full) buckets.
    pub items: usize,
    /// Number of remaining insertions before growth/rehash is required.
    pub growth_left: usize,
    /// Number of deleted (tombstone) control bytes currently in the table.
    pub deleted_count: usize,
    /// Number of empty control bytes currently in the table.
    pub empty_count: usize,
    /// Effective maximum capacity at current bucket count.
    pub capacity: usize,
}

/// Non-generic SwissTable control-byte core, mirroring `hashbrown::raw::RawTableInner`.
///
/// Manages:
/// - The control byte array `ctrl` of length `buckets + GROUP_WIDTH` (where the last
///   `GROUP_WIDTH` bytes mirror `ctrl[0..GROUP_WIDTH]` so unaligned group loads at the
///   end of the table wrap seamlessly without branches).
/// - `bucket_mask`: `buckets - 1` (0 for an empty singleton table).
/// - `growth_left`: number of `EMPTY` slots that can still be filled before a rehash
///   or resize is triggered.
/// - `items`: exact count of full entries in the table.
pub struct RawTableInner {
    /// Control byte array of length `buckets + GROUP_WIDTH` (or `GROUP_WIDTH` when empty).
    pub ctrl: Vec<u8>,
    /// Mask to get an index from a hash value (`buckets - 1`, or 0 when empty).
    pub bucket_mask: usize,
    /// Number of elements that can be inserted before we need to grow or rehash.
    pub growth_left: usize,
    /// Number of elements currently in the table.
    pub items: usize,
    /// Element layout metadata for memory accounting.
    pub layout: TableLayout,

    /// Creates a new empty `RawTableInner` without allocating bucket storage.
    ///
    /// Mirrors `RawTableInner::NEW`.
    pub static fn newEmpty(layout: TableLayout): RawTableInner {
        let ctrl: Vec<u8> = [];
        let i: usize = 0;
        while (i < GROUP_WIDTH) {
            ctrl.push(EMPTY);
            i = i + 1;
        }
        return RawTableInner {
            ctrl: ctrl,
            bucket_mask: 0,
            growth_left: 0,
            items: 0,
            layout: layout,
        };
    }

    /// Creates a new `RawTableInner` with exact power-of-two `num_buckets` allocated
    /// and all control bytes initialized to `EMPTY`.
    ///
    /// Mirrors `RawTableInner::new_uninitialized`.
    pub static fn newWithBuckets(num_buckets: usize, layout: TableLayout): RawTableInner {
        if (num_buckets == 0) {
            return RawTableInner.newEmpty(layout);
        }
        let num_ctrl = num_buckets + GROUP_WIDTH;
        let ctrl: Vec<u8> = [];
        let i: usize = 0;
        while (i < num_ctrl) {
            ctrl.push(EMPTY);
            i = i + 1;
        }
        let mask = num_buckets - 1;
        return RawTableInner {
            ctrl: ctrl,
            bucket_mask: mask,
            growth_left: bucketMaskToCapacity(mask),
            items: 0,
            layout: layout,
        };
    }

    /// Attempts to allocate a new `RawTableInner` with capacity for at least `cap` elements.
    ///
    /// Mirrors `RawTableInner::fallible_with_capacity`.
    pub static fn fallibleWithCapacity(
        cap: usize,
        layout: TableLayout,
        fallibility: Fallibility,
    ): RawTableInner? {
        if (cap == 0) {
            return RawTableInner.newEmpty(layout);
        }
        if (num_buckets := capacityToBuckets(cap)) {
            if (calc := layout.calculateLayoutFor(num_buckets)) {
                let _c = calc;
                return RawTableInner.newWithBuckets(num_buckets, layout);
            }
            return null;
        }
        let _f = fallibility;
        return null;
    }

    /// Allocates a new `RawTableInner` with capacity for at least `cap` elements.
    ///
    /// Mirrors `RawTableInner::with_capacity`.
    pub static fn withCapacity(cap: usize, layout: TableLayout): RawTableInner {
        if (res := RawTableInner.fallibleWithCapacity(cap, layout, Fallibility.Infallible)) {
            return res;
        }
        return RawTableInner.newEmpty(layout);
    }

    /// Returns `true` if this table is the unallocated empty singleton.
    pub fn isEmptySingleton(): bool {
        return _.bucket_mask == 0;
    }

    /// Returns the number of buckets in the table (0 if empty singleton, else `bucket_mask + 1`).
    pub fn buckets(): usize {
        if (_.bucket_mask == 0) {
            return 0;
        }
        return _.bucket_mask + 1;
    }

    /// Returns the total number of control bytes (`buckets + GROUP_WIDTH`).
    pub fn numCtrlBytes(): usize {
        return _.buckets() + GROUP_WIDTH;
    }

    /// Returns the effective capacity of the table (max items before rehash/resize).
    pub fn capacity(): usize {
        if (_.bucket_mask == 0) {
            return 0;
        }
        return bucketMaskToCapacity(_.bucket_mask);
    }

    /// Returns the number of elements currently stored in the table.
    pub fn len(): usize {
        return _.items;
    }

    /// Returns `true` if the table contains no elements.
    pub fn isEmpty(): bool {
        return _.items == 0;
    }

    /// Returns the number of insertions remaining before rehash/growth.
    pub fn growthLeft(): usize {
        return _.growth_left;
    }

    /// Reads the control byte at `index`.
    pub fn ctrlByte(index: usize): u8 {
        if (index < _.ctrl.len) {
            return _.ctrl[index];
        }
        return EMPTY;
    }

    /// Reads the control byte at `index` wrapped as a `Tag`.
    pub fn ctrlTag(index: usize): Tag {
        return Tag.fromByte(_.ctrlByte(index));
    }

    /// Returns `true` if bucket `index` is currently occupied (full).
    pub fn isBucketFull(index: usize): bool {
        return isFull(_.ctrlByte(index));
    }

    /// Sets the control byte at `index` and mirrors it into the trailing wrap-around
    /// group if `index < GROUP_WIDTH` (or wraps modulo `buckets` for tiny tables).
    ///
    /// Mirrors `RawTableInner::set_ctrl`.
    pub fn setCtrl(*_, index: usize, ctrl_val: u8) {
        if (_.bucket_mask == 0) {
            return;
        }
        let num_buckets = _.bucket_mask + 1;
        // Write primary control byte
        _.ctrl[index] = ctrl_val;
        // Mirror first GROUP_WIDTH bytes at the end of the control array so
        // unaligned Group loads starting near `num_buckets - 1` see wrapped bytes.
        let index2 = ((index -% GROUP_WIDTH) & _.bucket_mask) + GROUP_WIDTH;
        if (index2 < _.ctrl.len) {
            _.ctrl[index2] = ctrl_val;
        }
        if (index < GROUP_WIDTH && (num_buckets + index) < _.ctrl.len) {
            _.ctrl[num_buckets + index] = ctrl_val;
        }
    }

    /// Sets a control byte from a 7-bit H2 hash tag.
    pub fn setCtrlH2(*_, index: usize, hash_val: u64) {
        _.setCtrl(index, h2(hash_val));
    }

    /// Replaces the control byte at `index` with `h2(hash_val)` and returns the previous byte.
    ///
    /// Mirrors `RawTableInner::replace_ctrl_hash`.
    pub fn replaceCtrlHash(*_, index: usize, hash_val: u64): u8 {
        let prev = _.ctrlByte(index);
        _.setCtrl(index, h2(hash_val));
        return prev;
    }

    /// Loads a `Group` of 8 control bytes starting at `pos`.
    pub fn loadGroup(pos: usize): Group {
        let word: u64 = 0;
        let i: usize = 0;
        while (i < GROUP_WIDTH) {
            let idx = pos + i;
            let b: u8 = if (idx < _.ctrl.len) { _.ctrl[idx] } else { EMPTY };
            word = word | ((b as u64) << ((i * 8) as u64));
            i = i + 1;
        }
        return Group { word: word };
    }

    /// Stores a `Group` of 8 control bytes starting at `pos`.
    pub fn storeGroup(*_, pos: usize, group: Group) {
        let i: usize = 0;
        while (i < GROUP_WIDTH) {
            let idx = pos + i;
            if (idx < _.ctrl.len) {
                _.ctrl[idx] = group.lane(i);
            }
            i = i + 1;
        }
    }

    /// Starts a quadratic triangular `ProbeSeq` for `hash_val`.
    pub fn probeSeq(hash_val: u64): ProbeSeq {
        return ProbeSeq.start(hash_val, _.bucket_mask);
    }

    /// Searches for the first `EMPTY` or `DELETED` slot in the group starting at `probe_seq.pos`.
    ///
    /// Mirrors `RawTableInner::find_insert_slot_in_group`.
    pub fn findInsertSlotInGroup(group: Group, probe_seq: ProbeSeq): usize? {
        if (b := group.matchEmptyOrDeleted().lowestSetBit()) {
            return (probe_seq.pos + b) & _.bucket_mask;
        }
        return null;
    }

    /// Finds an empty or deleted slot for inserting an element with `hash_val`,
    /// assuming the element is not already in the table and at least one empty slot exists.
    ///
    /// Mirrors `RawTableInner::find_insert_slot`.
    pub fn findInsertSlot(hash_val: u64): InsertSlot {
        if (_.bucket_mask == 0) {
            return InsertSlot.new(0);
        }
        let seq = _.probeSeq(hash_val);
        let limit = _.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = _.loadGroup(seq.pos);
            if (slot := _.findInsertSlotInGroup(group, seq)) {
                return InsertSlot.new(slot);
            }
            seq.moveNext(_.bucket_mask);
            steps = steps + 1;
        }
        return InsertSlot.new(0);
    }

    /// Records the insertion of an item at `slot` with `hash_val`:
    /// writes `h2(hash_val)` into `ctrl[slot]`, decrements `growth_left` if the
    /// previous slot was `EMPTY`, and increments `items`.
    ///
    /// Mirrors `RawTableInner::record_item_insert_at`.
    pub fn recordItemInsertAt(*_, index: usize, old_ctrl: u8, hash_val: u64) {
        if (specialIsEmpty(old_ctrl) && _.growth_left > 0) {
            _.growth_left = _.growth_left - 1;
        }
        _.setCtrl(index, h2(hash_val));
        _.items = _.items + 1;
    }

    /// Prepares an insertion at `slot` with `hash_val`, updating control bytes and counters.
    ///
    /// Mirrors `RawTableInner::prepare_insert_slot`.
    pub fn prepareInsertSlot(*_, index: usize, hash_val: u64): PreparedInsert {
        let old_ctrl = _.ctrlByte(index);
        _.recordItemInsertAt(index, old_ctrl, hash_val);
        return PreparedInsert {
            index: index,
            old_ctrl: old_ctrl,
        };
    }

    /// Erases the control byte at `index` and decrements `items`.
    ///
    /// If the surrounding window of `GROUP_WIDTH` slots already contains an `EMPTY`
    /// byte in both directions, writes `EMPTY` (and restores `growth_left`);
    /// otherwise writes `DELETED` (tombstone) to preserve probe chains.
    ///
    /// Mirrors `RawTableInner::erase`.
    pub fn erase(*_, index: usize) {
        if (_.bucket_mask == 0 || !_.isBucketFull(index)) {
            return;
        }
        let index_before = (index -% GROUP_WIDTH) & _.bucket_mask;
        let empty_before = _.loadGroup(index_before).matchEmpty();
        let empty_after = _.loadGroup(index).matchEmpty();

        // If the distance between the nearest EMPTY before and after is < GROUP_WIDTH,
        // no probe sequence can span across `index`, so we can safely mark it EMPTY.
        let ctrl_val: u8 = if (empty_before.leadingZeros() + empty_after.trailingZeros() >= GROUP_WIDTH) {
            DELETED
        } else {
            _.growth_left = _.growth_left + 1;
            EMPTY
        };
        _.setCtrl(index, ctrl_val);
        if (_.items > 0) {
            _.items = _.items - 1;
        }
    }

    /// Clears all control bytes back to `EMPTY` and resets `items = 0` and `growth_left = capacity()`,
    /// without deallocating the backing control array.
    ///
    /// Mirrors `RawTableInner::clear_no_drop`.
    pub fn clearNoDrop(*_) {
        if (_.isEmptySingleton()) {
            return;
        }
        let i: usize = 0;
        while (i < _.ctrl.len) {
            _.ctrl[i] = EMPTY;
            i = i + 1;
        }
        _.items = 0;
        _.growth_left = bucketMaskToCapacity(_.bucket_mask);
    }

    /// Converts all `EMPTY`/`DELETED` control bytes to `EMPTY` and all `FULL` control
    /// bytes to `DELETED` in preparation for an in-place rehash.
    ///
    /// Mirrors `RawTableInner::prepare_rehash_in_place`.
    pub fn prepareRehashInPlace(*_) {
        if (_.isEmptySingleton()) {
            return;
        }
        let num_buckets = _.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            let group = _.loadGroup(i);
            let converted = group.convertSpecialToEmptyAndFullToDeleted();
            _.storeGroup(i, converted);
            i = i + GROUP_WIDTH;
        }
        // Mirror the first GROUP_WIDTH control bytes to the trailing group.
        let j: usize = 0;
        while (j < GROUP_WIDTH && (num_buckets + j) < _.ctrl.len) {
            _.ctrl[num_buckets + j] = _.ctrl[j];
            j = j + 1;
        }
    }

    /// Recomputes `growth_left` after an in-place rehash or bulk mutation.
    pub fn resetGrowthLeft(*_) {
        let cap = _.capacity();
        if (cap >= _.items) {
            _.growth_left = cap - _.items;
        } else {
            _.growth_left = 0;
        }
    }

    /// Checks whether `additional` more elements can be inserted without reallocating
    /// or rehashing (`additional <= growth_left`).
    pub fn canInsertWithoutRehash(additional: usize): bool {
        return additional <= _.growth_left;
    }

    /// Checks whether an in-place rehash (clearing tombstones without growing) is
    /// preferable to allocating a larger table, matching hashbrown's heuristic:
    /// `items <= capacity / 2` and `buckets >= GROUP_WIDTH * 2`.
    pub fn shouldRehashInPlace(additional: usize): bool {
        let cap = _.capacity();
        if (_.items + additional > cap) {
            return false;
        }
        return _.items <= (cap / 2) && _.buckets() >= (GROUP_WIDTH * 2);
    }

    /// Computes the target bucket count required to accommodate `items + additional`
    /// elements while maintaining SwissTable load factor invariants.
    pub fn targetBucketsFor(additional: usize): usize? {
        let max_usize: usize = 0xFFFF_FFFF_FFFF_FFFF;
        if (additional > max_usize - _.items) {
            return null;
        }
        let new_items = _.items + additional;
        let full_cap = _.capacity();
        let required: usize = full_cap;
        if (new_items > full_cap) {
            let doubled: usize = if (full_cap == 0) { 4 } else { full_cap * 2 };
            required = if (new_items > doubled) { new_items } else { doubled };
        }
        return capacityToBuckets(required);
    }

    /// Computes allocation metadata (`AllocationInfo`) for the current table.
    ///
    /// Mirrors `RawTableInner::allocation_info`.
    pub fn allocationInfo(): AllocationInfo {
        if (_.isEmptySingleton()) {
            return AllocationInfo {
                size: 0,
                alignment: _.layout.ctrl_align,
                ctrl_offset: 0,
                buckets: 0,
            };
        }
        let num_buckets = _.buckets();
        if (c := _.layout.calculateLayoutFor(num_buckets)) {
            return AllocationInfo {
                size: c.layout.size,
                alignment: c.layout.alignment,
                ctrl_offset: c.ctrl_offset,
                buckets: num_buckets,
            };
        }
        return AllocationInfo {
            size: 0,
            alignment: _.layout.ctrl_align,
            ctrl_offset: 0,
            buckets: num_buckets,
        };
    }

    /// Returns the total number of bytes currently allocated for this table.
    ///
    /// Mirrors `RawTableInner::allocation_size`.
    pub fn allocationSize(): usize {
        return _.allocationInfo().size;
    }

    /// Collects full diagnostic metrics (occupied, deleted, empty counts) by scanning
    /// the control array once.
    pub fn metrics(): TableMetrics {
        let num_buckets = _.buckets();
        let deleted_count: usize = 0;
        let empty_count: usize = 0;
        let i: usize = 0;
        while (i < num_buckets) {
            let b = _.ctrlByte(i);
            if (b == DELETED) {
                deleted_count = deleted_count + 1;
            } else if (b == EMPTY) {
                empty_count = empty_count + 1;
            }
            i = i + 1;
        }
        return TableMetrics {
            buckets: num_buckets,
            items: _.items,
            growth_left: _.growth_left,
            deleted_count: deleted_count,
            empty_count: empty_count,
            capacity: _.capacity(),
        };
    }

    /// Creates a deep clone of this `RawTableInner`'s control array and metadata.
    pub fn cloneInner(): RawTableInner {
        let new_ctrl: Vec<u8> = [];
        let i: usize = 0;
        while (i < _.ctrl.len) {
            new_ctrl.push(_.ctrl[i]);
            i = i + 1;
        }
        return RawTableInner {
            ctrl: new_ctrl,
            bucket_mask: _.bucket_mask,
            growth_left: _.growth_left,
            items: _.items,
            layout: _.layout,
        };
    }

    /// Finds the next full bucket index at or after `start_idx`, or `null` if none remain.
    pub fn nextFullBucket(start_idx: usize): usize? {
        let num_buckets = _.buckets();
        let i = start_idx;
        while (i < num_buckets) {
            if (_.isBucketFull(i)) {
                return i;
            }
            i = i + 1;
        }
        return null;
    }

    /// Collects all candidate bucket indices whose H2 tag matches `h2(hash_val)` along
    /// the quadratic probe sequence until an `EMPTY` byte is encountered.
    pub fn collectHashCandidates(hash_val: u64): Vec<usize> {
        let out: Vec<usize> = [];
        if (_.isEmptySingleton()) {
            return out;
        }
        let tag = h2(hash_val);
        let seq = _.probeSeq(hash_val);
        let limit = _.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = _.loadGroup(seq.pos);
            let iter = group.matchByte(tag).intoIter();
            while (iter.hasNext()) {
                if (b := iter.next()) {
                    let idx = (seq.pos + b) & _.bucket_mask;
                    if (_.ctrlByte(idx) == tag) {
                        out.push(idx);
                    }
                }
            }
            if (group.matchEmpty().anyBitSet()) {
                return out;
            }
            seq.moveNext(_.bucket_mask);
            steps = steps + 1;
        }
        return out;
    }
}
