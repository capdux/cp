// packages/sized-chunks/src/sparse_chunk.cp
// A fixed capacity bitmap-backed sparse array (`SparseChunk<A>`) and its iterators.
// Ported 1:1 from `sized-chunks/src/sparse_chunk/mod.rs` and `iter.rs`.
const std = @import("std");
import { DEFAULT_CAPACITY, MAX_CAPACITY, SizedChunksError, SizeHint } from "./common.cp";

/// Compact 128-bit occupancy bitmap backing `SparseChunk<A>` (supports capacities up to 128).
pub struct Bitmap {
    pub lo: u64,
    pub hi: u64,
    pub cap: usize,

    /// Construct an empty bitmap with capacity `cap` (`<= 128`).
    pub static fn new(cap: usize): Bitmap {
        return Bitmap {
            lo: 0,
            hi: 0,
            cap: cap,
        };
    }

    /// Clone this bitmap.
    pub fn clone(): Bitmap {
        return Bitmap {
            lo: _.lo,
            hi: _.hi,
            cap: _.cap,
        };
    }

    /// Return the number of set bits in the bitmap.
    pub fn len(): usize {
        return @as(usize, @intCast(@popCount(_.lo))) + @as(usize, @intCast(@popCount(_.hi)));
    }

    /// Return true if no bits are set.
    pub fn isEmpty(): bool {
        return _.lo == 0 && _.hi == 0;
    }

    /// Return true if all `cap` bits are set.
    pub fn isFull(): bool {
        return _.len() == _.cap;
    }

    /// Test whether bit `index` is set.
    pub fn get(index: usize): bool {
        if (index >= _.cap) return false;
        if (index < 64) {
            const shift = @as(u6, @intCast(index));
            return ((_.lo >> shift) & 1) != 0;
        }
        const shift = @as(u6, @intCast(index - 64));
        return ((_.hi >> shift) & 1) != 0;
    }

    /// Set bit `index` to `value` and return its previous state.
    pub fn set(*_, index: usize, value: bool): bool {
        const prev = _.get(index);
        if (index < 64) {
            const shift = @as(u6, @intCast(index));
            const mask: u64 = @as(u64, 1) << shift;
            if (value) {
                _.lo = _.lo | mask;
            } else {
                _.lo = _.lo & ~mask;
            }
        } else if (index < 128) {
            const shift = @as(u6, @intCast(index - 64));
            const mask: u64 = @as(u64, 1) << shift;
            if (value) {
                _.hi = _.hi | mask;
            } else {
                _.hi = _.hi & ~mask;
            }
        }
        return prev;
    }

    /// Return the lowest set bit index, or `null` if empty.
    pub fn firstIndex(): usize? {
        if (_.lo != 0) {
            return @as(usize, @intCast(@ctz(_.lo)));
        }
        if (_.hi != 0) {
            return 64 + @as(usize, @intCast(@ctz(_.hi)));
        }
        return null;
    }

    /// Return the highest set bit index, or `null` if empty.
    pub fn lastIndex(): usize? {
        if (_.hi != 0) {
            return 64 + (63 - @as(usize, @intCast(@clz(_.hi))));
        }
        if (_.lo != 0) {
            return 63 - @as(usize, @intCast(@clz(_.lo)));
        }
        return null;
    }

    /// Return the next set bit index strictly greater than `index`, or `null` if none.
    pub fn nextIndex(index: usize): usize? {
        const start = index + 1;
        if (start >= _.cap) return null;
        if (start < 64) {
            const shift = @as(u6, @intCast(start));
            const masked_lo = _.lo & (~@as(u64, 0) << shift);
            if (masked_lo != 0) {
                return @as(usize, @intCast(@ctz(masked_lo)));
            }
            if (_.hi != 0) {
                const idx = 64 + @as(usize, @intCast(@ctz(_.hi)));
                if (idx < _.cap) return idx;
            }
            return null;
        }
        const hi_shift = @as(u6, @intCast(start - 64));
        const masked_hi = _.hi & (~@as(u64, 0) << hi_shift);
        if (masked_hi != 0) {
            const idx = 64 + @as(usize, @intCast(@ctz(masked_hi)));
            if (idx < _.cap) return idx;
        }
        return null;
    }

    /// Return the highest set bit index strictly less than `index`, or `null` if none.
    pub fn prevIndex(index: usize): usize? {
        if (index == 0) return null;
        const limit = index - 1;
        if (limit >= 64) {
            const hi_pos = limit - 64;
            const hi_mask: u64 = if (hi_pos == 63) ~@as(u64, 0) else (@as(u64, 1) << @as(u6, @intCast(hi_pos + 1))) - 1;
            const masked_hi = _.hi & hi_mask;
            if (masked_hi != 0) {
                return 64 + (63 - @as(usize, @intCast(@clz(masked_hi))));
            }
            if (_.lo != 0) {
                return 63 - @as(usize, @intCast(@clz(_.lo)));
            }
            return null;
        }
        const lo_mask: u64 = if (limit == 63) ~@as(u64, 0) else (@as(u64, 1) << @as(u6, @intCast(limit + 1))) - 1;
        const masked_lo = _.lo & lo_mask;
        if (masked_lo != 0) {
            return 63 - @as(usize, @intCast(@clz(masked_lo)));
        }
        return null;
    }

    /// Clear all bits in the bitmap.
    pub fn clear(*_) {
        _.lo = 0;
        _.hi = 0;
    }

    /// Compare two bitmaps for equality.
    pub fn eql(other: Bitmap): bool {
        return _.lo == other.lo && _.hi == other.hi && _.cap == other.cap;
    }

    /// Create an iterator over all set bit indices in ascending order.
    pub fn iter(): BitmapIter {
        return BitmapIter {
            bits: _.clone(),
        };
    }
}

/// Double-ended exact-size iterator over the set bit indices of a `Bitmap`.
pub struct BitmapIter {
    pub bits: Bitmap,

    /// Yield the lowest remaining set bit index, or `null` if exhausted.
    pub fn next(*_): usize? {
        if (idx := _.bits.firstIndex()) {
            * = _.bits.set(idx, false);
            return idx;
        }
        return null;
    }

    /// Yield the highest remaining set bit index, or `null` if exhausted.
    pub fn nextBack(*_): usize? {
        if (idx := _.bits.lastIndex()) {
            * = _.bits.set(idx, false);
            return idx;
        }
        return null;
    }

    /// Return the exact number of remaining set bit indices.
    pub fn len(): usize {
        return _.bits.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.bits.len());
    }
}

/// A `(index, *const A)` entry yielded by `SparseChunkEntries<A>`.
pub struct SparseChunkEntry<A> {
    pub index: usize,
    pub value: *const A,
}

/// A fixed capacity sparse array.
///
/// An inline sparse array of up to `cap` items of type `A` (defaulting to `DEFAULT_CAPACITY` = 64,
/// configurable up to `MAX_CAPACITY` = 128). You can think of it as an array of `A?` where the
/// occupancy discriminant is kept in a compact `Bitmap` instead of adjacent to each value.
pub struct SparseChunk<A> {
    pub map: Bitmap,
    pub data: [MAX_CAPACITY]A,

    /// Construct a new empty sparse chunk with `DEFAULT_CAPACITY` (64).
    pub static fn new(): SparseChunk<A> {
        return SparseChunk<A> {
            map: Bitmap.new(DEFAULT_CAPACITY),
            data: undefined,
        };
    }

    /// Construct a new empty sparse chunk with explicit capacity `cap` (`1 <= cap <= MAX_CAPACITY`).
    pub static fn withCapacity(cap: usize): !SparseChunk<A> {
        if (cap == 0 || cap > MAX_CAPACITY) {
            return SizedChunksError.InvalidCapacity;
        }
        return SparseChunk<A> {
            map: Bitmap.new(cap),
            data: undefined,
        };
    }

    /// Default constructor matching Rust `Default for SparseChunk`.
    pub static fn default(): SparseChunk<A> {
        return SparseChunk<A>.new();
    }

    /// Construct a new sparse chunk with one item at `index`.
    pub static fn unit(index: usize, value: A): !SparseChunk<A> {
        let chunk = SparseChunk<A>.new();
        * = try chunk.insert(index, value);
        return chunk;
    }

    /// Construct a new sparse chunk with two items at `index1` and `index2`.
    pub static fn pair(index1: usize, value1: A, index2: usize, value2: A): !SparseChunk<A> {
        let chunk = SparseChunk<A>.new();
        * = try chunk.insert(index1, value1);
        * = try chunk.insert(index2, value2);
        return chunk;
    }

    /// Clone this sparse chunk, copying only occupied slots.
    pub fn clone(): SparseChunk<A> {
        let out = SparseChunk<A> {
            map: _.map.clone(),
            data: undefined,
        };
        let it = _.map.iter();
        while (idx := it.next()) {
            out.data[idx] = _.data[idx];
        }
        return out;
    }

    /// Get the number of occupied entries in the chunk.
    pub fn len(): usize {
        return _.map.len();
    }

    /// Get the maximum capacity of the chunk.
    pub fn capacity(): usize {
        return _.map.cap;
    }

    /// Test if the chunk is empty.
    pub fn isEmpty(): bool {
        return _.map.isEmpty();
    }

    /// Test if the chunk is at capacity.
    pub fn isFull(): bool {
        return _.map.isFull();
    }

    /// Insert a new value at `index`.
    /// Returns the previous value at `index`, if any, or `IndexOutOfBounds` if `index >= capacity`.
    pub fn insert(*_, index: usize, value: A): !A? {
        if (index >= _.map.cap) {
            return SizedChunksError.IndexOutOfBounds;
        }
        if (_.map.set(index, true)) {
            const old = _.data[index];
            _.data[index] = value;
            return old;
        }
        _.data[index] = value;
        return null;
    }

    /// Remove and return the value at `index`, or `null` if unoccupied.
    pub fn remove(*_, index: usize): !A? {
        if (index >= _.map.cap) {
            return SizedChunksError.IndexOutOfBounds;
        }
        if (_.map.set(index, false)) {
            return _.data[index];
        }
        return null;
    }

    /// Remove the first occupied value from the chunk and return it, or `null` if empty.
    pub fn pop(*_): A? {
        if (idx := _.firstIndex()) {
            * = _.map.set(idx, false);
            return _.data[idx];
        }
        return null;
    }

    /// Remove the last occupied value from the chunk and return it, or `null` if empty.
    pub fn popBack(*_): A? {
        if (idx := _.map.lastIndex()) {
            * = _.map.set(idx, false);
            return _.data[idx];
        }
        return null;
    }

    /// Get a read-only pointer to the value at `index`, or `null` if unoccupied or out of bounds.
    pub fn get(*_, index: usize): (*const A)? {
        if (index >= _.map.cap || !_.map.get(index)) {
            return null;
        }
        return &_.data[index];
    }

    /// Get a mutable pointer to the value at `index`, or `null` if unoccupied or out of bounds.
    pub fn getMut(*_, index: usize): (*A)? {
        if (index >= _.map.cap || !_.map.get(index)) {
            return null;
        }
        return &_.data[index];
    }

    /// Get the value at `index` by value, or return `IndexOutOfBounds` if unoccupied/out-of-bounds.
    pub fn at(index: usize): !A {
        if (index >= _.map.cap || !_.map.get(index)) {
            return SizedChunksError.IndexOutOfBounds;
        }
        return _.data[index];
    }

    /// Test whether `index` is currently occupied.
    pub fn containsIndex(index: usize): bool {
        return _.map.get(index);
    }

    /// Clear all entries in this sparse chunk.
    pub fn clear(*_) {
        _.map.clear();
    }

    /// Make an iterator over the occupied indices of this chunk.
    pub fn indices(): BitmapIter {
        return _.map.iter();
    }

    /// Find the first occupied index in this chunk, or `null` if empty.
    pub fn firstIndex(): usize? {
        return _.map.firstIndex();
    }

    /// Find the last occupied index in this chunk, or `null` if empty.
    pub fn lastIndex(): usize? {
        return _.map.lastIndex();
    }

    /// Make a read-only iterator over occupied values.
    pub fn iter(): SparseChunkIter<A> {
        return SparseChunkIter<A> {
            chunk: _,
            indices: _.map.iter(),
        };
    }

    /// Make a mutable iterator over occupied values.
    pub fn iterMut(*_): SparseChunkIterMut<A> {
        return SparseChunkIterMut<A> {
            chunk: _,
            indices: _.map.iter(),
        };
    }

    /// Make a draining iterator over occupied values (empties the chunk as it yields).
    pub fn drain(*_): SparseChunkDrain<A> {
        return SparseChunkDrain<A> {
            chunk: _,
        };
    }

    /// Make an iterator over `(index, *const A)` pairs for occupied entries.
    pub fn entries(*_): SparseChunkEntries<A> {
        return SparseChunkEntries<A> {
            chunk: _,
            indices: _.map.iter(),
        };
    }

    /// Make an iterator over `(*const A)?` for every slot `0..capacity`.
    pub fn optionIter(*_): SparseChunkOptionIter<A> {
        return SparseChunkOptionIter<A> {
            chunk: _,
            front: 0,
            back: _.map.cap,
        };
    }

    /// Make a mutable iterator over `(*A)?` for every slot `0..capacity`.
    pub fn optionIterMut(*_): SparseChunkOptionIterMut<A> {
        return SparseChunkOptionIterMut<A> {
            chunk: _,
            front: 0,
            back: _.map.cap,
        };
    }

    /// Make a draining iterator over `A?` for every slot `0..capacity`.
    pub fn optionDrain(*_): SparseChunkOptionDrain<A> {
        return SparseChunkOptionDrain<A> {
            chunk: _,
            front: 0,
            back: _.map.cap,
        };
    }

    /// Compare two sparse chunks for equality using `eq_fn`.
    pub fn eqlWith(other: *const SparseChunk<A>, eq_fn: fn(A, A): bool): bool {
        if (!_.map.eql(other.map)) return false;
        let it = _.map.iter();
        while (idx := it.next()) {
            if (!eq_fn(_.data[idx], other.data[idx])) return false;
        }
        return true;
    }
}

/// Borrowed read-only double-ended iterator over occupied values of a `SparseChunk<A>`.
pub struct SparseChunkIter<A> {
    pub chunk: *const SparseChunk<A>,
    pub indices: BitmapIter,

    /// Yield a read-only pointer to the next occupied value from the front.
    pub fn next(*_): (*const A)? {
        if (idx := _.indices.next()) {
            return &_.chunk.data[idx];
        }
        return null;
    }

    /// Yield a read-only pointer to the next occupied value from the back.
    pub fn nextBack(*_): (*const A)? {
        if (idx := _.indices.nextBack()) {
            return &_.chunk.data[idx];
        }
        return null;
    }

    /// Return the exact number of remaining occupied values.
    pub fn len(): usize {
        return _.indices.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return _.indices.sizeHint();
    }
}

/// Borrowed mutable double-ended iterator over occupied values of a `SparseChunk<A>`.
pub struct SparseChunkIterMut<A> {
    pub chunk: *SparseChunk<A>,
    pub indices: BitmapIter,

    /// Yield a mutable pointer to the next occupied value from the front.
    pub fn next(*_): (*A)? {
        if (idx := _.indices.next()) {
            return &_.chunk.data[idx];
        }
        return null;
    }

    /// Yield a mutable pointer to the next occupied value from the back.
    pub fn nextBack(*_): (*A)? {
        if (idx := _.indices.nextBack()) {
            return &_.chunk.data[idx];
        }
        return null;
    }

    /// Return the exact number of remaining occupied values.
    pub fn len(): usize {
        return _.indices.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return _.indices.sizeHint();
    }
}

/// Draining double-ended iterator over occupied values of a `SparseChunk<A>`.
pub struct SparseChunkDrain<A> {
    pub chunk: *SparseChunk<A>,

    /// Remove and yield the lowest-index occupied value, or `null` if empty.
    pub fn next(*_): A? {
        return _.chunk.pop();
    }

    /// Remove and yield the highest-index occupied value, or `null` if empty.
    pub fn nextBack(*_): A? {
        return _.chunk.popBack();
    }

    /// Return the exact number of remaining occupied values.
    pub fn len(): usize {
        return _.chunk.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.chunk.len());
    }
}

/// Double-ended iterator over `(index, *const A)` entries of a `SparseChunk<A>`.
pub struct SparseChunkEntries<A> {
    pub chunk: *const SparseChunk<A>,
    pub indices: BitmapIter,

    /// Yield the next `(index, *const A)` entry from the front.
    pub fn next(*_): SparseChunkEntry<A>? {
        if (idx := _.indices.next()) {
            return SparseChunkEntry<A> {
                index: idx,
                value: &_.chunk.data[idx],
            };
        }
        return null;
    }

    /// Yield the next `(index, *const A)` entry from the back.
    pub fn nextBack(*_): SparseChunkEntry<A>? {
        if (idx := _.indices.nextBack()) {
            return SparseChunkEntry<A> {
                index: idx,
                value: &_.chunk.data[idx],
            };
        }
        return null;
    }

    /// Return the exact number of remaining entries.
    pub fn len(): usize {
        return _.indices.len();
    }
}

/// Wrapper struct for optional slot yield from `SparseChunkOptionIter` (distinguishes end-of-iterator from empty slot).
pub struct OptionSlot<A> {
    pub value: (*const A)?,
}

/// Wrapper struct for mutable optional slot yield from `SparseChunkOptionIterMut`.
pub struct OptionSlotMut<A> {
    pub value: (*A)?,
}

/// Wrapper struct for owned optional slot yield from `SparseChunkOptionDrain`.
pub struct OptionSlotOwned<A> {
    pub value: A?,
}

/// Double-ended iterator yielding `OptionSlot<A>` (either pointer or `null`) for every slot `0..cap`.
pub struct SparseChunkOptionIter<A> {
    pub chunk: *const SparseChunk<A>,
    pub front: usize,
    pub back: usize,

    /// Yield the next slot from the front, or `null` when all slots have been visited.
    pub fn next(*_): OptionSlot<A>? {
        if (_.front >= _.back) return null;
        const idx = _.front;
        _.front += 1;
        if (!_.chunk.map.get(idx)) {
            return OptionSlot<A> { value: null };
        }
        return OptionSlot<A> { value: &_.chunk.data[idx] };
    }

    /// Yield the next slot from the back, or `null` when all slots have been visited.
    pub fn nextBack(*_): OptionSlot<A>? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        if (!_.chunk.map.get(_.back)) {
            return OptionSlot<A> { value: null };
        }
        return OptionSlot<A> { value: &_.chunk.data[_.back] };
    }

    /// Return the exact number of remaining slots.
    pub fn len(): usize {
        return _.back - _.front;
    }
}

/// Double-ended mutable iterator yielding `OptionSlotMut<A>` for every slot `0..cap`.
pub struct SparseChunkOptionIterMut<A> {
    pub chunk: *SparseChunk<A>,
    pub front: usize,
    pub back: usize,

    /// Yield the next mutable slot from the front, or `null` when exhausted.
    pub fn next(*_): OptionSlotMut<A>? {
        if (_.front >= _.back) return null;
        const idx = _.front;
        _.front += 1;
        return OptionSlotMut<A> { value: _.chunk.getMut(idx) };
    }

    /// Yield the next mutable slot from the back, or `null` when exhausted.
    pub fn nextBack(*_): OptionSlotMut<A>? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return OptionSlotMut<A> { value: _.chunk.getMut(_.back) };
    }

    /// Return the exact number of remaining slots.
    pub fn len(): usize {
        return _.back - _.front;
    }
}

/// Double-ended draining iterator yielding `OptionSlotOwned<A>` for every slot `0..cap`.
pub struct SparseChunkOptionDrain<A> {
    pub chunk: *SparseChunk<A>,
    pub front: usize,
    pub back: usize,

    /// Drain the next slot from the front, or `null` when exhausted.
    pub fn next(*_): OptionSlotOwned<A>? {
        if (_.front >= _.back) return null;
        const idx = _.front;
        _.front += 1;
        const removed = _.chunk.remove(idx) catch null;
        return OptionSlotOwned<A> { value: removed };
    }

    /// Drain the next slot from the back, or `null` when exhausted.
    pub fn nextBack(*_): OptionSlotOwned<A>? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        const removed = _.chunk.remove(_.back) catch null;
        return OptionSlotOwned<A> { value: removed };
    }

    /// Return the exact number of remaining slots.
    pub fn len(): usize {
        return _.back - _.front;
    }
}
