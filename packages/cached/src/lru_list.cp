// Indexed cyclic doubly-linked LRU list with O(1) push, pop, moveToFront, remove, and drain
// Migrated from crates.io/cached@4.2.0 (src/lru_list.rs)

import { BuildError, CacheVec, INVALID_SLOT_INDEX } from "./traits.cp";

const std = @import("std");

// ============================================================================
// Sentinel Constants
// ============================================================================

/// Cell #0 is the sentinel for the cyclic free-slot list.
pub const LRU_FREE_SENTINEL: usize = 0;

/// Cell #1 is the sentinel for the cyclic occupied-slot list (head = MRU, tail = LRU).
pub const LRU_OCCUPIED_SENTINEL: usize = 1;

// ============================================================================
// ListEntry<T>
// ============================================================================

/// Single node inside `LRUList<T>`.
pub struct ListEntry<T> {
    pub value: T?,
    pub next: usize,
    pub prev: usize,
    pub occupied: bool,

    pub static fn sentinel(idx: usize): ListEntry<T> {
        return ListEntry<T> {
            value: null,
            next: idx,
            prev: idx,
            occupied: false,
        };
    }

    pub static fn vacant(): ListEntry<T> {
        return ListEntry<T> {
            value: null,
            next: LRU_FREE_SENTINEL,
            prev: LRU_FREE_SENTINEL,
            occupied: false,
        };
    }
}

// ============================================================================
// LRUList<T> / LruList<T>
// ============================================================================

/// Arena-backed cyclic doubly-linked list providing O(1) MRU/LRU operations with stable slot indices.
///
/// Cell #0 links all free slots in a cycle; Cell #1 links all occupied slots in a cycle where
/// `OCCUPIED.next` is the most recently used (front) and `OCCUPIED.prev` is the least recently
/// used (back). Slot indices remain stable across removals of other slots.
pub struct LRUList<T> {
    pub entries: CacheVec<ListEntry<T> >,
    pub occupied_len: usize,

    pub static fn new(): LRUList<T> {
        return LRUList<T>.withCapacity(8);
    }

    pub static fn withCapacity(capacity: usize): LRUList<T> {
        const alloc_cap: usize = if (capacity > 0) (capacity + 2) else 4;
        let vec = CacheVec<ListEntry<T> >.withCapacity(alloc_cap);
        * = vec.push(ListEntry<T>.sentinel(LRU_FREE_SENTINEL));
        * = vec.push(ListEntry<T>.sentinel(LRU_OCCUPIED_SENTINEL));
        return LRUList<T> {
            entries: vec,
            occupied_len: 0,
        };
    }

    pub static fn tryWithCapacity(capacity: usize): LRUList<T> ! BuildError {
        if (capacity > (1 << 40)) {
            return BuildError.CapacityOverflow;
        }
        const alloc_cap: usize = capacity + 2;
        let vec = CacheVec<ListEntry<T> >.withCapacity(alloc_cap);
        if (vec.cap < alloc_cap) {
            vec.deinit();
            return BuildError.AllocationFailed;
        }
        * = vec.push(ListEntry<T>.sentinel(LRU_FREE_SENTINEL));
        * = vec.push(ListEntry<T>.sentinel(LRU_OCCUPIED_SENTINEL));
        return LRUList<T> {
            entries: vec,
            occupied_len: 0,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
        _.occupied_len = 0;
    }

    fn ensureInitialized(*_): bool {
        if (_.entries.len >= 2) {
            return true;
        }
        if (!_.entries.reserve(2)) {
            return false;
        }
        * = _.entries.push(ListEntry<T>.sentinel(LRU_FREE_SENTINEL));
        * = _.entries.push(ListEntry<T>.sentinel(LRU_OCCUPIED_SENTINEL));
        _.occupied_len = 0;
        return true;
    }

    pub fn reserve(*_, additional: usize): bool {
        if (!_.ensureInitialized()) {
            return false;
        }
        return _.entries.reserve(additional);
    }

    pub fn len(): usize {
        return _.occupied_len;
    }

    pub fn isEmpty(): bool {
        return _.occupied_len == 0;
    }

    pub fn slotCapacity(): usize {
        if (_.entries.cap <= 2) {
            return 0;
        }
        return _.entries.cap - 2;
    }

    pub fn allocatedSlots(): usize {
        if (_.entries.len <= 2) {
            return 0;
        }
        return _.entries.len - 2;
    }

    pub fn freeSlotCount(): usize {
        const total = _.allocatedSlots();
        if (total <= _.occupied_len) {
            return 0;
        }
        return total - _.occupied_len;
    }

    pub fn isValidSlot(index: usize): bool {
        if (index < 2 || index >= _.entries.len) {
            return false;
        }
        return _.entries.ptr[index].occupied;
    }

    /// Unlinks `index` from whichever cyclic list it currently belongs to.
    pub fn unlink(*_, index: usize) {
        const prev_idx = _.entries.ptr[index].prev;
        const next_idx = _.entries.ptr[index].next;
        _.entries.ptr[prev_idx].next = next_idx;
        _.entries.ptr[next_idx].prev = prev_idx;
    }

    /// Inserts `index` immediately after `prev_idx` in its cyclic list.
    pub fn linkAfter(*_, index: usize, prev_idx: usize) {
        const next_idx = _.entries.ptr[prev_idx].next;
        _.entries.ptr[index].prev = prev_idx;
        _.entries.ptr[index].next = next_idx;
        _.entries.ptr[prev_idx].next = index;
        _.entries.ptr[next_idx].prev = index;
    }

    /// Inserts `index` immediately before `next_idx` in its cyclic list.
    pub fn linkBefore(*_, index: usize, next_idx: usize) {
        const prev_idx = _.entries.ptr[next_idx].prev;
        _.linkAfter(index, prev_idx);
    }

    /// Moves an occupied slot to the front (MRU position) in O(1).
    pub fn moveToFront(*_, index: usize) {
        if (!_.isValidSlot(index)) {
            return;
        }
        if (_.entries.ptr[LRU_OCCUPIED_SENTINEL].next == index) {
            return;
        }
        _.unlink(index);
        _.linkAfter(index, LRU_OCCUPIED_SENTINEL);
    }

    /// Moves an occupied slot to the back (LRU position) in O(1).
    pub fn moveToBack(*_, index: usize) {
        if (!_.isValidSlot(index)) {
            return;
        }
        if (_.entries.ptr[LRU_OCCUPIED_SENTINEL].prev == index) {
            return;
        }
        _.unlink(index);
        _.linkBefore(index, LRU_OCCUPIED_SENTINEL);
    }

    /// Allocates a free slot (reusing freed slots first) and links it at the front (MRU).
    /// Returns the stable slot index, or `INVALID_SLOT_INDEX` on OOM.
    pub fn pushFront(*_, value: T): usize {
        if (!_.ensureInitialized()) {
            return INVALID_SLOT_INDEX;
        }
        let idx: usize = 0;
        if (_.entries.ptr[LRU_FREE_SENTINEL].next == LRU_FREE_SENTINEL) {
            idx = _.entries.len;
            if (!_.entries.push(ListEntry<T>.vacant())) {
                return INVALID_SLOT_INDEX;
            }
            _.linkAfter(idx, LRU_FREE_SENTINEL);
        } else {
            idx = _.entries.ptr[LRU_FREE_SENTINEL].next;
        }
        _.unlink(idx);
        _.entries.ptr[idx].value = value;
        _.entries.ptr[idx].occupied = true;
        _.linkAfter(idx, LRU_OCCUPIED_SENTINEL);
        _.occupied_len += 1;
        return idx;
    }

    /// Allocates a free slot and links it at the back (LRU).
    pub fn pushBack(*_, value: T): usize {
        if (!_.ensureInitialized()) {
            return INVALID_SLOT_INDEX;
        }
        let idx: usize = 0;
        if (_.entries.ptr[LRU_FREE_SENTINEL].next == LRU_FREE_SENTINEL) {
            idx = _.entries.len;
            if (!_.entries.push(ListEntry<T>.vacant())) {
                return INVALID_SLOT_INDEX;
            }
            _.linkAfter(idx, LRU_FREE_SENTINEL);
        } else {
            idx = _.entries.ptr[LRU_FREE_SENTINEL].next;
        }
        _.unlink(idx);
        _.entries.ptr[idx].value = value;
        _.entries.ptr[idx].occupied = true;
        _.linkBefore(idx, LRU_OCCUPIED_SENTINEL);
        _.occupied_len += 1;
        return idx;
    }

    /// Removes the occupied slot at `index`, recycles the slot to the free list, and returns its value.
    pub fn remove(*_, index: usize): T? {
        if (!_.isValidSlot(index)) {
            return null;
        }
        _.unlink(index);
        const val = _.entries.ptr[index].value;
        _.entries.ptr[index].value = null;
        _.entries.ptr[index].occupied = false;
        _.linkAfter(index, LRU_FREE_SENTINEL);
        _.occupied_len -= 1;
        return val;
    }

    /// Returns the slot index of the MRU (front) entry, or `null` if empty.
    pub fn frontIndex(): usize? {
        if (_.occupied_len == 0 || _.entries.len < 2) {
            return null;
        }
        const idx = _.entries.ptr[LRU_OCCUPIED_SENTINEL].next;
        if (idx == LRU_OCCUPIED_SENTINEL) {
            return null;
        }
        return idx;
    }

    /// Returns the slot index of the LRU (back) entry, or `null` if empty.
    pub fn backIndex(): usize? {
        if (_.occupied_len == 0 || _.entries.len < 2) {
            return null;
        }
        const idx = _.entries.ptr[LRU_OCCUPIED_SENTINEL].prev;
        if (idx == LRU_OCCUPIED_SENTINEL) {
            return null;
        }
        return idx;
    }

    /// Returns the raw back slot index (matches upstream `LRUList::back`).
    pub fn back(): usize {
        if (_.entries.len < 2) {
            return LRU_OCCUPIED_SENTINEL;
        }
        return _.entries.ptr[LRU_OCCUPIED_SENTINEL].prev;
    }

    /// Returns the raw front slot index.
    pub fn front(): usize {
        if (_.entries.len < 2) {
            return LRU_OCCUPIED_SENTINEL;
        }
        return _.entries.ptr[LRU_OCCUPIED_SENTINEL].next;
    }

    /// Peeks at the MRU (front) value without modifying order.
    pub fn peekFront(): T? {
        if (idx := _.frontIndex()) {
            return _.entries.ptr[idx].value;
        }
        return null;
    }

    /// Peeks at the LRU (back) value without modifying order.
    pub fn peekBack(): T? {
        if (idx := _.backIndex()) {
            return _.entries.ptr[idx].value;
        }
        return null;
    }

    /// Pops and returns the MRU (front) value.
    pub fn popFront(*_): T? {
        if (idx := _.frontIndex()) {
            return _.remove(idx);
        }
        return null;
    }

    /// Pops and returns the LRU (back) value.
    pub fn popBack(*_): T? {
        if (idx := _.backIndex()) {
            return _.remove(idx);
        }
        return null;
    }

    /// Reads the value stored at `index`.
    pub fn get(index: usize): T? {
        if (!_.isValidSlot(index)) {
            return null;
        }
        return _.entries.ptr[index].value;
    }

    /// Replaces the value stored at `index`, returning the previous value.
    pub fn set(*_, index: usize, value: T): T? {
        if (!_.isValidSlot(index)) {
            return null;
        }
        const prev = _.entries.ptr[index].value;
        _.entries.ptr[index].value = value;
        return prev;
    }

    /// Returns the next occupied slot after `index` (towards LRU), or `null` at end.
    pub fn nextOccupied(index: usize): usize? {
        if (_.entries.len < 2 || index >= _.entries.len) {
            return null;
        }
        const nxt = _.entries.ptr[index].next;
        if (nxt == LRU_OCCUPIED_SENTINEL) {
            return null;
        }
        return nxt;
    }

    /// Returns the previous occupied slot before `index` (towards MRU), or `null` at start.
    pub fn prevOccupied(index: usize): usize? {
        if (_.entries.len < 2 || index >= _.entries.len) {
            return null;
        }
        const prv = _.entries.ptr[index].prev;
        if (prv == LRU_OCCUPIED_SENTINEL) {
            return null;
        }
        return prv;
    }

    /// Clears all entries and resets both sentinel cycles while retaining backing capacity.
    pub fn clear(*_) {
        if (_.entries.cap >= 2) {
            _.entries.ptr[LRU_FREE_SENTINEL] = ListEntry<T>.sentinel(LRU_FREE_SENTINEL);
            _.entries.ptr[LRU_OCCUPIED_SENTINEL] = ListEntry<T>.sentinel(LRU_OCCUPIED_SENTINEL);
            _.entries.len = 2;
        } else {
            _.entries.len = 0;
        }
        _.occupied_len = 0;
    }

    /// Drains all occupied values into `out` in MRU -> LRU order and clears the list.
    pub fn drainInto(*_, out: *CacheVec<T>) {
        if (_.entries.len < 2 || _.occupied_len == 0) {
            _.clear();
            return;
        }
        let idx = _.entries.ptr[LRU_OCCUPIED_SENTINEL].next;
        while (idx != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.entries.ptr[idx].next;
            if (val := _.entries.ptr[idx].value) {
                * = out.push(val);
            }
            _.entries.ptr[idx].value = null;
            _.entries.ptr[idx].occupied = false;
            idx = nxt;
        }
        _.clear();
    }

    /// Collects all occupied slot indices in MRU -> LRU order into `out`.
    pub fn collectIndices(out: *CacheVec<usize>) {
        if (_.entries.len < 2 || _.occupied_len == 0) {
            return;
        }
        let idx = _.entries.ptr[LRU_OCCUPIED_SENTINEL].next;
        while (idx != LRU_OCCUPIED_SENTINEL) {
            * = out.push(idx);
            idx = _.entries.ptr[idx].next;
        }
    }

    /// Collects all occupied slot indices in LRU -> MRU order into `out`.
    pub fn collectIndicesReverse(out: *CacheVec<usize>) {
        if (_.entries.len < 2 || _.occupied_len == 0) {
            return;
        }
        let idx = _.entries.ptr[LRU_OCCUPIED_SENTINEL].prev;
        while (idx != LRU_OCCUPIED_SENTINEL) {
            * = out.push(idx);
            idx = _.entries.ptr[idx].prev;
        }
    }

    /// Collects all occupied values in MRU -> LRU order into `out`.
    pub fn collectValues(out: *CacheVec<T>) {
        if (_.entries.len < 2 || _.occupied_len == 0) {
            return;
        }
        let idx = _.entries.ptr[LRU_OCCUPIED_SENTINEL].next;
        while (idx != LRU_OCCUPIED_SENTINEL) {
            if (val := _.entries.ptr[idx].value) {
                * = out.push(val);
            }
            idx = _.entries.ptr[idx].next;
        }
    }

    /// Returns a forward MRU -> LRU index iterator cursor.
    pub fn indexIter(): LRUListIndexIterator {
        return LRUListIndexIterator {
            current: LRU_OCCUPIED_SENTINEL,
            remaining: _.occupied_len,
        };
    }

    /// Returns a reverse LRU -> MRU index iterator cursor.
    pub fn revIndexIter(): LRUListRevIndexIterator {
        return LRUListRevIndexIterator {
            current: LRU_OCCUPIED_SENTINEL,
            remaining: _.occupied_len,
        };
    }

    /// Verifies structural integrity of both occupied and free cyclic doubly-linked lists.
    pub fn validateInvariants(): bool {
        if (_.entries.len == 0) {
            return _.occupied_len == 0;
        }
        if (_.entries.len < 2) {
            return false;
        }
        // Walk occupied cycle forward and verify backlinks and count.
        let count: usize = 0;
        let cur = _.entries.ptr[LRU_OCCUPIED_SENTINEL].next;
        let prev = LRU_OCCUPIED_SENTINEL;
        while (cur != LRU_OCCUPIED_SENTINEL) {
            if (cur < 2 || cur >= _.entries.len) {
                return false;
            }
            if (!_.entries.ptr[cur].occupied) {
                return false;
            }
            if (_.entries.ptr[cur].prev != prev) {
                return false;
            }
            count += 1;
            if (count > _.entries.len) {
                return false;
            }
            prev = cur;
            cur = _.entries.ptr[cur].next;
        }
        if (_.entries.ptr[LRU_OCCUPIED_SENTINEL].prev != prev) {
            return false;
        }
        if (count != _.occupied_len) {
            return false;
        }
        // Walk free cycle forward and verify backlinks and non-occupied flags.
        let free_count: usize = 0;
        let fcur = _.entries.ptr[LRU_FREE_SENTINEL].next;
        let fprev = LRU_FREE_SENTINEL;
        while (fcur != LRU_FREE_SENTINEL) {
            if (fcur < 2 || fcur >= _.entries.len) {
                return false;
            }
            if (_.entries.ptr[fcur].occupied) {
                return false;
            }
            if (_.entries.ptr[fcur].prev != fprev) {
                return false;
            }
            free_count += 1;
            if (free_count > _.entries.len) {
                return false;
            }
            fprev = fcur;
            fcur = _.entries.ptr[fcur].next;
        }
        if (_.entries.ptr[LRU_FREE_SENTINEL].prev != fprev) {
            return false;
        }
        return (count + free_count) == (_.entries.len - 2);
    }
}

/// Alias matching camelCase naming convention.
pub const LruList = LRUList;

// ============================================================================
// Index Iterators
// ============================================================================

/// Forward MRU -> LRU slot index iterator for `LRUList`.
pub struct LRUListIndexIterator {
    pub current: usize,
    pub remaining: usize,

    pub fn next<T>(*_, list: *const LRUList<T>): usize? {
        if (_.remaining == 0 || list.entries.len < 2) {
            return null;
        }
        const nxt = list.entries.ptr[_.current].next;
        if (nxt == LRU_OCCUPIED_SENTINEL) {
            _.remaining = 0;
            return null;
        }
        _.current = nxt;
        _.remaining -= 1;
        return nxt;
    }

    pub fn len(): usize {
        return _.remaining;
    }

    pub fn isDone(): bool {
        return _.remaining == 0;
    }
}

/// Reverse LRU -> MRU slot index iterator for `LRUList`.
pub struct LRUListRevIndexIterator {
    pub current: usize,
    pub remaining: usize,

    pub fn next<T>(*_, list: *const LRUList<T>): usize? {
        if (_.remaining == 0 || list.entries.len < 2) {
            return null;
        }
        const prv = list.entries.ptr[_.current].prev;
        if (prv == LRU_OCCUPIED_SENTINEL) {
            _.remaining = 0;
            return null;
        }
        _.current = prv;
        _.remaining -= 1;
        return prv;
    }

    pub fn len(): usize {
        return _.remaining;
    }

    pub fn isDone(): bool {
        return _.remaining == 0;
    }
}
