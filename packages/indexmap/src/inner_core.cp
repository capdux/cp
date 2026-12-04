// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Core index-table and dense-entries engine (`Core<K, V>` and `ExtractCore<K, V>`)
// ported 1:1 from Rust `indexmap-2.14.2/src/inner.rs` and `src/inner/extract.rs`.

import { Vec } from "cap:collections";
import {
    Bucket,
    BinarySearchResult,
    CmpOrdering,
    FullEntry,
    HashValue,
    IndexRange,
    InsertFullResult,
    MAX_ENTRIES_CAPACITY,
    TryReserveError,
    nextTableCapacity,
} from "./util.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

/// Sentinel value in the open-addressing hash index table denoting an empty slot.
pub const INDEX_EMPTY: i64 = -1;
/// Sentinel value in the open-addressing hash index table denoting a deleted slot.
pub const INDEX_TOMBSTONE: i64 = -2;

/// Internal result of probing the open-addressing hash index table.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ProbeResult {
    /// `true` if a matching entry was found in the hash table.
    pub found: bool,
    /// Slot position in `indices` where the entry resides or should be inserted.
    pub table_slot: usize,
    /// Dense entry index in `entries` when `found == true`.
    pub entry_index: usize,
}

/// Core storage of `IndexMap` and `IndexSet`, mirroring `indexmap::inner::Core<K, V>`.
///
/// Maintains a dense `Vec<Bucket<K, V> >` for insertion-order iteration and O(1)
/// positional indexing alongside an open-addressing hash index table `indices`
/// mapping hash buckets to dense entry indices.
@[Clone, Debug]
pub struct Core<K, V> {
    /// Open-addressing hash table storing dense entry indices (`>= 0`),
    /// `INDEX_EMPTY` (`-1`), or `INDEX_TOMBSTONE` (`-2`).
    pub indices: Vec<i64>,
    /// Dense array of `(hash, key, value)` buckets in insertion/user order.
    pub entries: Vec<Bucket<K, V> >,
    /// Number of tombstone slots currently present in `indices`.
    pub tombstones: usize,

    /// Create an empty `Core<K, V>` with zero initial allocation.
    pub static fn new(): Core<K, V> {
        return Core<K, V>{
            indices: Vec<i64>.new(),
            entries: Vec<Bucket<K, V> >.new(),
            tombstones: 0,
        };
    }

    /// Create an empty `Core<K, V>` preallocated for at least `n` entries.
    pub static fn withCapacity(n: usize): Core<K, V> {
        if (n == 0) {
            return Core<K, V>.new();
        }
        let table_cap = nextTableCapacity(n);
        let indices = Vec<i64>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            indices.push(INDEX_EMPTY);
            i += 1;
        }
        return Core<K, V>{
            indices: indices,
            entries: Vec<Bucket<K, V> >.withCapacity(n),
            tombstones: 0,
        };
    }

    /// Return the number of stored entries.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `true` if the core contains no entries.
    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    /// Return the maximum number of entries that can be held without reallocating.
    pub fn capacity(): usize {
        let entry_cap = _.entries.capacity();
        let table_cap = _.indices.len;
        if (table_cap == 0) {
            return 0;
        }
        let max_load = (table_cap * 3) / 4;
        if (entry_cap < max_load) {
            return entry_cap;
        }
        return max_load;
    }

    /// Return the current hash table slot count.
    pub fn tableCapacity(): usize {
        return _.indices.len;
    }

    /// Return a read-only slice of the underlying dense `Bucket<K, V>` array.
    pub fn asEntries(): []const Bucket<K, V> {
        return _.entries.asSlice();
    }

    /// Return a mutable slice of the underlying dense `Bucket<K, V>` array.
    pub fn asEntriesMut(*_): []Bucket<K, V> {
        return _.entries.asMutSlice();
    }

    /// Consume and return the underlying dense `Vec<Bucket<K, V> >`.
    pub fn intoEntries(*_): Vec<Bucket<K, V> > {
        let out = Vec<Bucket<K, V> >.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            out.push(_.entries.get(i));
            i += 1;
        }
        _.clear();
        return out;
    }

    /// Return the bucket at `index`, or `null` if out of bounds.
    pub fn getBucket(index: usize): Bucket<K, V>? {
        if (index >= _.entries.len) {
            return null;
        }
        return _.entries.get(index);
    }

    /// Rebuild the open-addressing hash index table from scratch at `new_table_cap`
    /// (must be 0 or a power of two). Clears all tombstones.
    pub fn rehashToCapacity(*_, new_table_cap: usize) {
        _.indices.clear();
        _.tombstones = 0;
        if (new_table_cap == 0) {
            return;
        }
        let i: usize = 0;
        while (i < new_table_cap) {
            _.indices.push(INDEX_EMPTY);
            i += 1;
        }
        let mask: usize = new_table_cap - 1;
        let ei: usize = 0;
        let n = _.entries.len;
        while (ei < n) {
            let b = _.entries.get(ei);
            let slot: usize = b.hash.asUsize() & mask;
            while (_.indices.get(slot) != INDEX_EMPTY) {
                slot = (slot + 1) & mask;
            }
            _.indices.set(slot, ei as i64);
            ei += 1;
        }
    }

    /// Rebuild the hash table in-place preserving current table capacity (or growing if needed).
    ///
    /// Mirrors `Core::rebuild_hash_table`.
    pub fn rebuildHashTable(*_) {
        let n = _.entries.len;
        if (n == 0) {
            let i: usize = 0;
            while (i < _.indices.len) {
                _.indices.set(i, INDEX_EMPTY);
                i += 1;
            }
            _.tombstones = 0;
            return;
        }
        let needed = nextTableCapacity(n);
        let target_cap = if (_.indices.len >= needed) { _.indices.len } else { needed };
        _.rehashToCapacity(target_cap);
    }

    /// Ensure the hash table has room for at least `additional` more entries without
    /// exceeding the 0.75 load factor (accounting for tombstones).
    pub fn ensureCapacityForAdditional(*_, additional: usize) {
        let target_entries = _.entries.len + additional;
        if (target_entries == 0) {
            return;
        }
        let cur_cap = _.indices.len;
        let active_plus_tombs = _.entries.len + additional + _.tombstones;
        if (cur_cap == 0 || (active_plus_tombs * 4) >= (cur_cap * 3)) {
            let new_cap = nextTableCapacity(target_entries);
            if (new_cap < cur_cap && (target_entries * 4) < (cur_cap * 3)) {
                _.rehashToCapacity(cur_cap);
            } else {
                let grow_cap = if (new_cap > cur_cap) { new_cap } else { cur_cap * 2 };
                let final_cap = if (grow_cap < 8) { 8 as usize } else { grow_cap };
                _.rehashToCapacity(final_cap);
            }
        }
    }

    /// Reserve capacity for at least `additional` more entries.
    ///
    /// Mirrors `Core::reserve`.
    pub fn reserve(*_, additional: usize) {
        if (additional == 0) {
            return;
        }
        _.entries.reserve(additional);
        _.ensureCapacityForAdditional(additional);
    }

    /// Reserve exact capacity for `additional` more entries.
    ///
    /// Mirrors `Core::reserve_exact`.
    pub fn reserveExact(*_, additional: usize) {
        if (additional == 0) {
            return;
        }
        _.entries.reserve(additional);
        _.ensureCapacityForAdditional(additional);
    }

    /// Try to reserve capacity for at least `additional` more entries,
    /// returning `TryReserveError` on capacity overflow.
    ///
    /// Mirrors `Core::try_reserve`.
    pub fn tryReserve(*_, additional: usize): TryReserveError? {
        if (additional > MAX_ENTRIES_CAPACITY || _.entries.len > MAX_ENTRIES_CAPACITY - additional) {
            return TryReserveError.capacityOverflow();
        }
        _.reserve(additional);
        return null;
    }

    /// Try to reserve exact capacity for `additional` more entries.
    ///
    /// Mirrors `Core::try_reserve_exact`.
    pub fn tryReserveExact(*_, additional: usize): TryReserveError? {
        if (additional > MAX_ENTRIES_CAPACITY || _.entries.len > MAX_ENTRIES_CAPACITY - additional) {
            return TryReserveError.capacityOverflow();
        }
        _.reserveExact(additional);
        return null;
    }

    /// Shrink the capacity of the hash table and entries as much as possible,
    /// keeping at least `min_capacity`.
    ///
    /// Mirrors `Core::shrink_to`.
    pub fn shrinkTo(*_, min_capacity: usize) {
        let target = if (min_capacity > _.entries.len) { min_capacity } else { _.entries.len };
        let new_table_cap = nextTableCapacity(target);
        if (new_table_cap < _.indices.len) {
            _.rehashToCapacity(new_table_cap);
        }
    }

    /// Shrink the capacity of the core to fit its current length.
    pub fn shrinkToFit(*_) {
        _.shrinkTo(0);
    }

    /// Remove all entries while keeping allocated capacity.
    ///
    /// Mirrors `Core::clear`.
    pub fn clear(*_) {
        _.entries.clear();
        let i: usize = 0;
        while (i < _.indices.len) {
            _.indices.set(i, INDEX_EMPTY);
            i += 1;
        }
        _.tombstones = 0;
    }

    /// Shorten the core, keeping the first `len` elements and dropping the rest.
    ///
    /// Mirrors `Core::truncate`.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.entries.len) {
            _.eraseIndices(new_len, _.entries.len);
            _.entries.truncate(new_len);
        }
    }

    /// Probe the open-addressing table for `(hash, eq)` matching an entry key.
    ///
    /// Returns `ProbeResult` with either `found = true` and the matching slot/entry index,
    /// or `found = false` and the best insertion slot (reusing first tombstone if seen).
    pub fn probeByHash(hash: HashValue, key: K, eq: fn(K, K): bool): ProbeResult {
        let cap = _.indices.len;
        if (cap == 0) {
            return ProbeResult{ found: false, table_slot: 0, entry_index: 0 };
        }
        let mask: usize = cap - 1;
        let slot: usize = hash.asUsize() & mask;
        let first_tomb: i64 = -1;
        let step: usize = 0;
        while (step < cap) {
            let idx_val = _.indices.get(slot);
            if (idx_val == INDEX_EMPTY) {
                let target = if (first_tomb >= 0) { first_tomb as usize } else { slot };
                return ProbeResult{ found: false, table_slot: target, entry_index: 0 };
            }
            if (idx_val == INDEX_TOMBSTONE) {
                if (first_tomb < 0) {
                    first_tomb = slot as i64;
                }
            } else {
                let ei = idx_val as usize;
                let bucket = _.entries.get(ei);
                if (bucket.hash.raw == hash.raw && eq(bucket.key, key)) {
                    return ProbeResult{ found: true, table_slot: slot, entry_index: ei };
                }
            }
            slot = (slot + 1) & mask;
            step += 1;
        }
        let fallback = if (first_tomb >= 0) { first_tomb as usize } else { 0 as usize };
        return ProbeResult{ found: false, table_slot: fallback, entry_index: 0 };
    }

    /// Probe the open-addressing table using a custom key predicate `pred(bucket.key)`.
    pub fn probeWithPred(hash: HashValue, pred: fn(K): bool): ProbeResult {
        let cap = _.indices.len;
        if (cap == 0) {
            return ProbeResult{ found: false, table_slot: 0, entry_index: 0 };
        }
        let mask: usize = cap - 1;
        let slot: usize = hash.asUsize() & mask;
        let first_tomb: i64 = -1;
        let step: usize = 0;
        while (step < cap) {
            let idx_val = _.indices.get(slot);
            if (idx_val == INDEX_EMPTY) {
                let target = if (first_tomb >= 0) { first_tomb as usize } else { slot };
                return ProbeResult{ found: false, table_slot: target, entry_index: 0 };
            }
            if (idx_val == INDEX_TOMBSTONE) {
                if (first_tomb < 0) {
                    first_tomb = slot as i64;
                }
            } else {
                let ei = idx_val as usize;
                let bucket = _.entries.get(ei);
                if (bucket.hash.raw == hash.raw && pred(bucket.key)) {
                    return ProbeResult{ found: true, table_slot: slot, entry_index: ei };
                }
            }
            slot = (slot + 1) & mask;
            step += 1;
        }
        let fallback = if (first_tomb >= 0) { first_tomb as usize } else { 0 as usize };
        return ProbeResult{ found: false, table_slot: fallback, entry_index: 0 };
    }

    /// Find the dense index of an entry matching `(hash, key, eq)`.
    ///
    /// Mirrors `Core::get_index_of`.
    pub fn getIndexOf(hash: HashValue, key: K, eq: fn(K, K): bool): usize? {
        let res = _.probeByHash(hash, key, eq);
        if (res.found) {
            return res.entry_index;
        }
        return null;
    }

    /// Find the hash-table slot pointing to exact dense entry index `entry_index` with `hash`.
    pub fn findTableSlotForIndex(hash: HashValue, entry_index: usize): usize? {
        let cap = _.indices.len;
        if (cap == 0) {
            return null;
        }
        let mask: usize = cap - 1;
        let slot: usize = hash.asUsize() & mask;
        let target_i64 = entry_index as i64;
        let step: usize = 0;
        while (step < cap) {
            let idx_val = _.indices.get(slot);
            if (idx_val == INDEX_EMPTY) {
                return null;
            }
            if (idx_val == target_i64) {
                return slot;
            }
            slot = (slot + 1) & mask;
            step += 1;
        }
        return null;
    }

    /// Update the hash table entry pointing to `old_index` (with `hash`) so it points to `new_index`.
    ///
    /// Mirrors `Core::update_index`.
    pub fn updateIndex(*_, hash: HashValue, old_index: usize, new_index: usize) {
        if (slot := _.findTableSlotForIndex(hash, old_index)) {
            _.indices.set(slot, new_index as i64);
        }
    }

    /// Push a new unique entry directly at the end of `entries` and record it in `indices`.
    ///
    /// Mirrors `Core::push_entry` / `Core::insert_unique`.
    pub fn pushEntry(*_, hash: HashValue, key: K, value: V): usize {
        _.ensureCapacityForAdditional(1);
        let new_idx = _.entries.len;
        _.entries.push(Bucket<K, V>.new(hash, key, value));
        let cap = _.indices.len;
        let mask: usize = cap - 1;
        let slot: usize = hash.asUsize() & mask;
        while (true) {
            let cur = _.indices.get(slot);
            if (cur == INDEX_EMPTY) {
                _.indices.set(slot, new_idx as i64);
                break;
            }
            if (cur == INDEX_TOMBSTONE) {
                _.indices.set(slot, new_idx as i64);
                if (_.tombstones > 0) {
                    _.tombstones -= 1;
                }
                break;
            }
            slot = (slot + 1) & mask;
        }
        return new_idx;
    }

    /// Insert `(hash, key, value)`. If an equivalent key exists, update its value in place
    /// and return `(existing_index, old_value)`. Otherwise append and return `(new_index, null)`.
    ///
    /// Mirrors `Core::insert_full`.
    pub fn insertFull(*_, hash: HashValue, key: K, value: V, eq: fn(K, K): bool): InsertFullResult<V> {
        let probe = _.probeByHash(hash, key, eq);
        if (probe.found) {
            let b = _.entries.get(probe.entry_index);
            let old_val = b.value;
            _.entries.set(probe.entry_index, Bucket<K, V>.new(b.hash, b.key, value));
            return InsertFullResult<V>.new(probe.entry_index, old_val);
        }
        let new_idx = _.pushEntry(hash, key, value);
        return InsertFullResult<V>.new(new_idx, null);
    }

    /// Replace `(hash, key, value)`. If an equivalent key exists, replace BOTH key and value
    /// in place and return `(existing_index, old_key)`. Otherwise append and return `(new_index, null)`.
    ///
    /// Mirrors `Core::replace_full`.
    pub fn replaceFull(*_, hash: HashValue, key: K, value: V, eq: fn(K, K): bool): InsertFullResult<K> {
        let probe = _.probeByHash(hash, key, eq);
        if (probe.found) {
            let b = _.entries.get(probe.entry_index);
            let old_key = b.key;
            _.entries.set(probe.entry_index, Bucket<K, V>.new(hash, key, value));
            return InsertFullResult<K>.new(probe.entry_index, old_key);
        }
        let new_idx = _.pushEntry(hash, key, value);
        return InsertFullResult<K>.new(new_idx, null);
    }

    /// Increment all hash-table indices in `[start, end)` by 1.
    ///
    /// Mirrors `Core::increment_indices`.
    pub fn incrementIndices(*_, start: usize, end: usize) {
        let shifted_entries = end - start;
        if (shifted_entries > _.indices.len / 2) {
            let i: usize = 0;
            while (i < _.indices.len) {
                let v = _.indices.get(i);
                if (v >= 0) {
                    let vu = v as usize;
                    if (vu >= start && vu < end) {
                        _.indices.set(i, (vu + 1) as i64);
                    }
                }
                i += 1;
            }
        } else {
            let i = end;
            while (i > start) {
                i -= 1;
                let h = _.entries.get(i).hash;
                _.updateIndex(h, i, i + 1);
            }
        }
    }

    /// Decrement all hash-table indices in `[start, end)` by 1.
    ///
    /// Mirrors `Core::decrement_indices`.
    pub fn decrementIndices(*_, start: usize, end: usize) {
        let shifted_entries = end - start;
        if (shifted_entries > _.indices.len / 2) {
            let i: usize = 0;
            while (i < _.indices.len) {
                let v = _.indices.get(i);
                if (v >= 0) {
                    let vu = v as usize;
                    if (vu >= start && vu < end) {
                        _.indices.set(i, (vu - 1) as i64);
                    }
                }
                i += 1;
            }
        } else {
            let i = start;
            while (i < end) {
                let h = _.entries.get(i).hash;
                _.updateIndex(h, i, i - 1);
                i += 1;
            }
        }
    }

    /// Erase hash-table entries for dense indices in `[start, end)` and shift down
    /// all indices `>= end` by `(end - start)`.
    ///
    /// Mirrors `Core::erase_indices`.
    pub fn eraseIndices(*_, start: usize, end: usize) {
        if (start >= end) {
            return;
        }
        let erased = end - start;
        let total = _.entries.len;
        let half_cap = _.indices.len / 2;
        if (erased > half_cap || (total - end) > half_cap) {
            let i: usize = 0;
            while (i < _.indices.len) {
                let v = _.indices.get(i);
                if (v >= 0) {
                    let vu = v as usize;
                    if (vu >= start && vu < end) {
                        _.indices.set(i, INDEX_TOMBSTONE);
                        _.tombstones += 1;
                    } else if (vu >= end) {
                        _.indices.set(i, (vu - erased) as i64);
                    }
                }
                i += 1;
            }
        } else {
            let ei = start;
            while (ei < end) {
                let h = _.entries.get(ei).hash;
                if (slot := _.findTableSlotForIndex(h, ei)) {
                    _.indices.set(slot, INDEX_TOMBSTONE);
                    _.tombstones += 1;
                }
                ei += 1;
            }
            let si = end;
            while (si < total) {
                let h = _.entries.get(si).hash;
                _.updateIndex(h, si, si - erased);
                si += 1;
            }
        }
    }

    /// Insert a new unique entry at dense position `index`, shifting existing entries `[index..len)` right by 1.
    ///
    /// Mirrors `Core::shift_insert_unique`.
    pub fn shiftInsertUnique(*_, index: usize, hash: HashValue, key: K, value: V) {
        let end = _.entries.len;
        let insert_idx = if (index > end) { end } else { index };
        _.ensureCapacityForAdditional(1);
        _.incrementIndices(insert_idx, end);
        // Push placeholder at end then shift right
        _.entries.push(Bucket<K, V>.new(hash, key, value));
        let j = end;
        while (j > insert_idx) {
            _.entries.set(j, _.entries.get(j - 1));
            j -= 1;
        }
        _.entries.set(insert_idx, Bucket<K, V>.new(hash, key, value));
        // Insert index into hash table
        let cap = _.indices.len;
        let mask: usize = cap - 1;
        let slot: usize = hash.asUsize() & mask;
        while (true) {
            let cur = _.indices.get(slot);
            if (cur == INDEX_EMPTY) {
                _.indices.set(slot, insert_idx as i64);
                break;
            }
            if (cur == INDEX_TOMBSTONE) {
                _.indices.set(slot, insert_idx as i64);
                if (_.tombstones > 0) {
                    _.tombstones -= 1;
                }
                break;
            }
            slot = (slot + 1) & mask;
        }
    }

    /// Insert `(hash, key, value)` at `index` (moving existing key to `index` if already present).
    ///
    /// Mirrors `Core::shift_insert`.
    pub fn shiftInsert(*_, index: usize, hash: HashValue, key: K, value: V, eq: fn(K, K): bool): V? {
        let probe = _.probeByHash(hash, key, eq);
        if (probe.found) {
            let existing = probe.entry_index;
            let b = _.entries.get(existing);
            let old_val = b.value;
            _.entries.set(existing, Bucket<K, V>.new(b.hash, b.key, value));
            let target = if (index >= _.entries.len) { _.entries.len - 1 } else { index };
            _.moveIndex(existing, target);
            return old_val;
        }
        _.shiftInsertUnique(index, hash, key, value);
        return null;
    }

    /// Remove and return the last entry in O(1) time.
    ///
    /// Mirrors `Core::pop`.
    pub fn pop(*_): Bucket<K, V>? {
        let n = _.entries.len;
        if (n == 0) {
            return null;
        }
        let last_idx = n - 1;
        let last_bucket = _.entries.get(last_idx);
        if (slot := _.findTableSlotForIndex(last_bucket.hash, last_idx)) {
            _.indices.set(slot, INDEX_TOMBSTONE);
            _.tombstones += 1;
        }
        _.entries.pop();
        return last_bucket;
    }

    /// Complete an O(1) swap-remove at dense `index`, replacing it with the last entry.
    ///
    /// Mirrors `Core::swap_remove_finish`.
    pub fn swapRemoveFinish(*_, index: usize): Bucket<K, V> {
        let last_idx = _.entries.len - 1;
        let removed = _.entries.get(index);
        if (index != last_idx) {
            let last_bucket = _.entries.get(last_idx);
            _.entries.set(index, last_bucket);
            _.updateIndex(last_bucket.hash, last_idx, index);
        }
        _.entries.pop();
        return removed;
    }

    /// Remove the entry at dense `index` by swapping it with the last entry in O(1) time.
    ///
    /// Mirrors `Core::swap_remove_index`.
    pub fn swapRemoveIndex(*_, index: usize): Bucket<K, V>? {
        if (index >= _.entries.len) {
            return null;
        }
        let b = _.entries.get(index);
        if (slot := _.findTableSlotForIndex(b.hash, index)) {
            _.indices.set(slot, INDEX_TOMBSTONE);
            _.tombstones += 1;
        }
        return _.swapRemoveFinish(index);
    }

    /// Remove the entry matching `(hash, key, eq)` by swapping with the last entry.
    ///
    /// Mirrors `Core::swap_remove_full`.
    pub fn swapRemoveFull(*_, hash: HashValue, key: K, eq: fn(K, K): bool): FullEntry<K, V>? {
        let probe = _.probeByHash(hash, key, eq);
        if (!probe.found) {
            return null;
        }
        _.indices.set(probe.table_slot, INDEX_TOMBSTONE);
        _.tombstones += 1;
        let removed = _.swapRemoveFinish(probe.entry_index);
        return FullEntry<K, V>.new(probe.entry_index, removed.key, removed.value);
    }

    /// Complete an order-preserving shift-remove at dense `index`.
    ///
    /// Mirrors `Core::shift_remove_finish`.
    pub fn shiftRemoveFinish(*_, index: usize): Bucket<K, V> {
        let removed = _.entries.get(index);
        let n = _.entries.len;
        _.decrementIndices(index + 1, n);
        let i = index;
        while (i + 1 < n) {
            _.entries.set(i, _.entries.get(i + 1));
            i += 1;
        }
        _.entries.pop();
        return removed;
    }

    /// Remove the entry at dense `index` while preserving the relative order of all other entries.
    ///
    /// Mirrors `Core::shift_remove_index`.
    pub fn shiftRemoveIndex(*_, index: usize): Bucket<K, V>? {
        if (index >= _.entries.len) {
            return null;
        }
        let b = _.entries.get(index);
        if (slot := _.findTableSlotForIndex(b.hash, index)) {
            _.indices.set(slot, INDEX_TOMBSTONE);
            _.tombstones += 1;
        }
        return _.shiftRemoveFinish(index);
    }

    /// Remove the entry matching `(hash, key, eq)` while preserving order.
    ///
    /// Mirrors `Core::shift_remove_full`.
    pub fn shiftRemoveFull(*_, hash: HashValue, key: K, eq: fn(K, K): bool): FullEntry<K, V>? {
        let probe = _.probeByHash(hash, key, eq);
        if (!probe.found) {
            return null;
        }
        _.indices.set(probe.table_slot, INDEX_TOMBSTONE);
        _.tombstones += 1;
        let removed = _.shiftRemoveFinish(probe.entry_index);
        return FullEntry<K, V>.new(probe.entry_index, removed.key, removed.value);
    }

    /// Swap the positions of two entries at dense indices `a` and `b`.
    ///
    /// Mirrors `Core::swap_indices`.
    pub fn swapIndices(*_, a: usize, b: usize): bool {
        let n = _.entries.len;
        if (a >= n || b >= n) {
            return false;
        }
        if (a == b) {
            return true;
        }
        let ba = _.entries.get(a);
        let bb = _.entries.get(b);
        let slot_a = _.findTableSlotForIndex(ba.hash, a);
        let slot_b = _.findTableSlotForIndex(bb.hash, b);
        _.entries.set(a, bb);
        _.entries.set(b, ba);
        if (sa := slot_a) {
            _.indices.set(sa, b as i64);
        }
        if (sb := slot_b) {
            _.indices.set(sb, a as i64);
        }
        return true;
    }

    /// Move the entry at `from` to `to`, shifting all entries between them by one position.
    ///
    /// Mirrors `Core::move_index`.
    pub fn moveIndex(*_, from_idx: usize, to: usize): bool {
        let n = _.entries.len;
        if (from_idx >= n || to >= n) {
            return false;
        }
        if (from_idx == to) {
            return true;
        }
        let moved = _.entries.get(from_idx);
        let moved_slot = _.findTableSlotForIndex(moved.hash, from_idx);
        if (from_idx < to) {
            _.decrementIndices(from_idx + 1, to + 1);
            let i = from_idx;
            while (i < to) {
                _.entries.set(i, _.entries.get(i + 1));
                i += 1;
            }
        } else {
            _.incrementIndices(to, from_idx);
            let i = from_idx;
            while (i > to) {
                _.entries.set(i, _.entries.get(i - 1));
                i -= 1;
            }
        }
        _.entries.set(to, moved);
        if (ms := moved_slot) {
            _.indices.set(ms, to as i64);
        }
        return true;
    }

    /// Reverse the order of all entries in-place and rebuild the hash table.
    ///
    /// Mirrors `Core::reverse`.
    pub fn reverse(*_) {
        let n = _.entries.len;
        if (n <= 1) {
            return;
        }
        let lo: usize = 0;
        let hi: usize = n - 1;
        while (lo < hi) {
            let tmp = _.entries.get(lo);
            _.entries.set(lo, _.entries.get(hi));
            _.entries.set(hi, tmp);
            lo += 1;
            hi -= 1;
        }
        _.rebuildHashTable();
    }

    /// Retain only entries for which `keep(key, value)` returns `true`, preserving order.
    ///
    /// Mirrors `Core::retain_in_order`.
    pub fn retainInOrder(*_, keep: fn(K, V): bool) {
        let n = _.entries.len;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < n) {
            let b = _.entries.get(read_idx);
            if (keep(b.key, b.value)) {
                if (write_idx != read_idx) {
                    _.entries.set(write_idx, b);
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        if (write_idx < n) {
            _.entries.truncate(write_idx);
            _.rebuildHashTable();
        }
    }

    /// Split the core into two at the given index `at`, returning a new `Core<K, V>`
    /// containing `[at, len)`.
    ///
    /// Mirrors `Core::split_off`.
    pub fn splitOff(*_, at: usize): Core<K, V> {
        let n = _.entries.len;
        let split_idx = if (at > n) { n } else { at };
        let right_len = n - split_idx;
        let other = Core<K, V>.withCapacity(right_len);
        let i = split_idx;
        while (i < n) {
            let b = _.entries.get(i);
            other.pushEntry(b.hash, b.key, b.value);
            i += 1;
        }
        _.truncate(split_idx);
        return other;
    }

    /// Drain all entries in `[range.start, range.end)` and return them as a `Vec<Bucket<K, V> >`,
    /// preserving the order of the remaining entries.
    ///
    /// Mirrors `Core::drain`.
    pub fn drainRange(*_, range: IndexRange): Vec<Bucket<K, V> > {
        let n = _.entries.len;
        let start = if (range.start > n) { n } else { range.start };
        let end = if (range.end > n) { n } else { range.end };
        if (start >= end) {
            return Vec<Bucket<K, V> >.new();
        }
        let count = end - start;
        let drained = Vec<Bucket<K, V> >.withCapacity(count);
        let i = start;
        while (i < end) {
            drained.push(_.entries.get(i));
            i += 1;
        }
        _.eraseIndices(start, end);
        let dst = start;
        let src = end;
        while (src < n) {
            _.entries.set(dst, _.entries.get(src));
            dst += 1;
            src += 1;
        }
        _.entries.truncate(n - count);
        return drained;
    }

    /// Replace entries in `range` with `replacement` buckets, returning the removed buckets.
    /// Duplicate keys from `replacement` update existing positions cleanly.
    ///
    /// Mirrors `Core::splice`.
    pub fn spliceRange(*_, range: IndexRange, replacement: []const Bucket<K, V>, eq: fn(K, K): bool): Vec<Bucket<K, V> > {
        let removed = _.drainRange(range);
        let insert_pos = if (range.start > _.entries.len) { _.entries.len } else { range.start };
        let tail = _.splitOff(insert_pos);
        let i: usize = 0;
        while (i < replacement.len) {
            let rb = replacement[i];
            * = _.insertFull(rb.hash, rb.key, rb.value, eq);
            i += 1;
        }
        let ti: usize = 0;
        while (ti < tail.entries.len) {
            let tb = tail.entries.get(ti);
            let probe = _.probeByHash(tb.hash, tb.key, eq);
            if (!probe.found) {
                * = _.pushEntry(tb.hash, tb.key, tb.value);
            }
            ti += 1;
        }
        return removed;
    }

    /// Stable merge-sort of `entries` using `cmp(b1, b2)` followed by hash-table rebuild.
    pub fn sortBy(*_, cmp: fn(Bucket<K, V>, Bucket<K, V>): CmpOrdering) {
        let n = _.entries.len;
        if (n <= 1) {
            return;
        }
        // Bottom-up natural-style iterative merge sort (O(n log n), stable)
        let aux = Vec<Bucket<K, V> >.withCapacity(n);
        let init_i: usize = 0;
        while (init_i < n) {
            aux.push(_.entries.get(init_i));
            init_i += 1;
        }
        let width: usize = 1;
        while (width < n) {
            let left: usize = 0;
            while (left < n) {
                let mid = if (left + width < n) { left + width } else { n };
                let right = if (left + width * 2 < n) { left + width * 2 } else { n };
                let i = left;
                let j = mid;
                let k = left;
                while (i < mid && j < right) {
                    let ord = cmp(_.entries.get(i), _.entries.get(j));
                    if (ord == CmpOrdering.Greater) {
                        aux.set(k, _.entries.get(j));
                        j += 1;
                    } else {
                        aux.set(k, _.entries.get(i));
                        i += 1;
                    }
                    k += 1;
                }
                while (i < mid) {
                    aux.set(k, _.entries.get(i));
                    i += 1;
                    k += 1;
                }
                while (j < right) {
                    aux.set(k, _.entries.get(j));
                    j += 1;
                    k += 1;
                }
                let copy_i = left;
                while (copy_i < right) {
                    _.entries.set(copy_i, aux.get(copy_i));
                    copy_i += 1;
                }
                left = left + width * 2;
            }
            width = width * 2;
        }
        _.rebuildHashTable();
    }

    /// Unstable heap-sort of `entries` using `cmp(b1, b2)` (O(n log n) in-place, O(1) extra space)
    /// followed by hash-table rebuild.
    pub fn sortUnstableBy(*_, cmp: fn(Bucket<K, V>, Bucket<K, V>): CmpOrdering) {
        let n = _.entries.len;
        if (n <= 1) {
            return;
        }
        // Build max-heap
        let start = n / 2;
        while (start > 0) {
            start -= 1;
            _.siftDown(start, n, cmp);
        }
        // Extract elements
        let end = n;
        while (end > 1) {
            end -= 1;
            let tmp = _.entries.get(0);
            _.entries.set(0, _.entries.get(end));
            _.entries.set(end, tmp);
            _.siftDown(0, end, cmp);
        }
        _.rebuildHashTable();
    }

    /// Internal heap sift-down helper for `sortUnstableBy`.
    fn siftDown(*_, root_in: usize, end: usize, cmp: fn(Bucket<K, V>, Bucket<K, V>): CmpOrdering) {
        let root = root_in;
        while (root * 2 + 1 < end) {
            let child = root * 2 + 1;
            let swap_idx = root;
            if (cmp(_.entries.get(swap_idx), _.entries.get(child)) == CmpOrdering.Less) {
                swap_idx = child;
            }
            if (child + 1 < end && cmp(_.entries.get(swap_idx), _.entries.get(child + 1)) == CmpOrdering.Less) {
                swap_idx = child + 1;
            }
            if (swap_idx == root) {
                return;
            }
            let tmp = _.entries.get(root);
            _.entries.set(root, _.entries.get(swap_idx));
            _.entries.set(swap_idx, tmp);
            root = swap_idx;
        }
    }

    /// Binary search `entries` using `cmp(bucket)`.
    pub fn binarySearchBy(cmp: fn(Bucket<K, V>): CmpOrdering): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let ord = cmp(_.entries.get(mid));
            if (ord == CmpOrdering.Less) {
                lo = mid + 1;
            } else if (ord == CmpOrdering.Greater) {
                hi = mid;
            } else {
                return BinarySearchResult.ok(mid);
            }
        }
        return BinarySearchResult.err(lo);
    }

    /// Compute the partition point where `pred(bucket)` transitions from `true` to `false`.
    pub fn partitionPoint(pred: fn(Bucket<K, V>): bool): usize {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            if (pred(_.entries.get(mid))) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }
}

// ============================================================================
// `ExtractCore<K, V>` (mirroring `src/inner/extract.rs`)
// ============================================================================

/// Incremental extraction state over a `Core<K, V>` range, mirroring `inner::ExtractCore`.
///
/// Tracks the current cursor, exclusive end bound, and extracted count so that
/// `IndexMap::extract_if` and `IndexSet::extract_if` can lazily remove matching
/// elements in O(n) total work while keeping the hash table consistent on completion.
@[Clone, Debug]
pub struct ExtractCore<K, V> {
    /// Current read cursor within `[start, end)`.
    pub current: usize,
    /// Exclusive upper bound of the extraction range.
    pub end: usize,
    /// Number of entries already extracted from the range.
    pub extracted_count: usize,
    /// Original start index of the extraction range.
    pub start: usize,

    /// Create a new `ExtractCore` covering `range` clamped to `len`.
    pub static fn new(range: IndexRange, len: usize): ExtractCore<K, V> {
        let s = if (range.start > len) { len } else { range.start };
        let e = if (range.end > len) { len } else { range.end };
        let valid_e = if (e < s) { s } else { e };
        return ExtractCore<K, V>{
            current: s,
            end: valid_e,
            extracted_count: 0,
            start: s,
        };
    }

    /// Return the number of unvisited elements remaining in the extraction range.
    pub fn remaining(): usize {
        if (_.current >= _.end) {
            return 0;
        }
        return _.end - _.current;
    }

    /// Advance until an entry in `core` satisfies `pred(key, value)`, removing and
    /// returning its `Bucket<K, V>` (or `null` when the range is exhausted).
    ///
    /// Mirrors `ExtractCore::extract_if_next`.
    pub fn extractNext(*_, core: *Core<K, V>, pred: fn(K, V): bool): Bucket<K, V>? {
        while (_.current < _.end) {
            let b = core.entries.get(_.current);
            if (pred(b.key, b.value)) {
                let removed = core.shiftRemoveIndex(_.current);
                _.end -= 1;
                _.extracted_count += 1;
                return removed;
            }
            _.current += 1;
        }
        return null;
    }
}
