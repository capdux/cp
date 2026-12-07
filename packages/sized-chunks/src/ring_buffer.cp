// packages/sized-chunks/src/ring_buffer.cp
// A fixed capacity ring buffer (`RingBuffer<A>`) and its iterators.
// Ported 1:1 from `sized-chunks/src/ring_buffer/mod.rs` and `iter.rs`.
const std = @import("std");
import { DEFAULT_CAPACITY, MAX_CAPACITY, SizedChunksError, SizeHint, Ordering, RangeBounds } from "./common.cp";
import { RawIndex, IndexIter } from "./ring_buffer_index.cp";
import { RingBufferSlice, RingBufferSliceMut } from "./ring_buffer_slice.cp";

/// A fixed capacity ring buffer.
///
/// An inline ring buffer of items with a variable length and a fixed, preallocated capacity
/// (defaulting to `DEFAULT_CAPACITY` = 64, configurable up to `MAX_CAPACITY` = 128).
///
/// Unlike `Chunk`, `RingBuffer` always pushes and pops from either end in strict O(1) time
/// without ever shifting elements on boundary wrap-around. Because its elements may wrap
/// around the end of the backing array, it does not dereference to a single contiguous slice;
/// instead use `slice()` / `sliceMut()` or `asSlices()`.
pub struct RingBuffer<A> {
    pub origin: RawIndex,
    pub length: usize,
    pub cap: usize,
    pub data: [MAX_CAPACITY]A,

    /// Construct a new empty ring buffer with `DEFAULT_CAPACITY` (64).
    pub static fn new(): RingBuffer<A> {
        return RingBuffer<A> {
            origin: RawIndex.zero(DEFAULT_CAPACITY),
            length: 0,
            cap: DEFAULT_CAPACITY,
            data: undefined,
        };
    }

    /// Construct a new empty ring buffer with explicit capacity `cap` (`1 <= cap <= MAX_CAPACITY`).
    pub static fn withCapacity(cap: usize): !RingBuffer<A> {
        if (cap == 0 || cap > MAX_CAPACITY) {
            return SizedChunksError.InvalidCapacity;
        }
        return RingBuffer<A> {
            origin: RawIndex.zero(cap),
            length: 0,
            cap: cap,
            data: undefined,
        };
    }

    /// Default constructor matching Rust `Default for RingBuffer`.
    pub static fn default(): RingBuffer<A> {
        return RingBuffer<A>.new();
    }

    /// Construct a new ring buffer with a single item.
    pub static fn unit(value: A): RingBuffer<A> {
        let rb = RingBuffer<A>.new();
        rb.data[0] = value;
        rb.length = 1;
        return rb;
    }

    /// Construct a new ring buffer with explicit capacity and a single item.
    pub static fn unitWithCapacity(cap: usize, value: A): !RingBuffer<A> {
        let rb = try RingBuffer<A>.withCapacity(cap);
        rb.data[0] = value;
        rb.length = 1;
        return rb;
    }

    /// Construct a new ring buffer with two items.
    pub static fn pair(value1: A, value2: A): RingBuffer<A> {
        let rb = RingBuffer<A>.new();
        rb.data[0] = value1;
        rb.data[1] = value2;
        rb.length = 2;
        return rb;
    }

    /// Construct a new ring buffer with explicit capacity and two items.
    pub static fn pairWithCapacity(cap: usize, value1: A, value2: A): !RingBuffer<A> {
        if (cap < 2 || cap > MAX_CAPACITY) {
            return SizedChunksError.InvalidCapacity;
        }
        let rb = try RingBuffer<A>.withCapacity(cap);
        rb.data[0] = value1;
        rb.data[1] = value2;
        rb.length = 2;
        return rb;
    }

    /// Construct a new ring buffer by copying elements from a slice.
    pub static fn fromSlice(items: []const A): !RingBuffer<A> {
        const cap: usize = if (items.len > DEFAULT_CAPACITY) items.len else DEFAULT_CAPACITY;
        let rb = try RingBuffer<A>.withCapacity(cap);
        let i: usize = 0;
        while (i < items.len) {
            rb.data[i] = items[i];
            i += 1;
        }
        rb.length = items.len;
        return rb;
    }

    /// Construct a new ring buffer and move every item from `other` into it.
    pub static fn drainFrom(other: *RingBuffer<A>): RingBuffer<A> {
        let out = other.clone();
        other.clear();
        return out;
    }

    /// Construct a new ring buffer populated by taking up to `count` items from `src`.
    pub static fn collectFromSlice(src: []const A, count: usize): !RingBuffer<A> {
        let rb = RingBuffer<A>.new();
        const limit: usize = if (count < src.len) count else src.len;
        if (limit > rb.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        let i: usize = 0;
        while (i < limit) {
            rb.data[i] = src[i];
            i += 1;
        }
        rb.length = limit;
        return rb;
    }

    /// Construct a new ring buffer populated by draining `count` items from the front of `other`.
    pub static fn fromFront(other: *RingBuffer<A>, count: usize): !RingBuffer<A> {
        let rb = try RingBuffer<A>.withCapacity(other.cap);
        try rb.drainFromFront(other, count);
        return rb;
    }

    /// Construct a new ring buffer populated by draining `count` items from the back of `other`.
    pub static fn fromBack(other: *RingBuffer<A>, count: usize): !RingBuffer<A> {
        let rb = try RingBuffer<A>.withCapacity(other.cap);
        try rb.drainFromBack(other, count);
        return rb;
    }

    /// Clone this ring buffer, copying all active elements in logical order.
    pub fn clone(): RingBuffer<A> {
        let out = RingBuffer<A> {
            origin: RawIndex.zero(_.cap),
            length: _.length,
            cap: _.cap,
            data: undefined,
        };
        let i: usize = 0;
        while (i < _.length) {
            const raw = _.origin.add(i).toUsize();
            out.data[i] = _.data[raw];
            i += 1;
        }
        return out;
    }

    /// Return the physical index corresponding to logical `index`.
    pub fn rawIndex(index: usize): RawIndex {
        return _.origin.add(index);
    }

    /// Return the physical index one past the last active element.
    pub fn endIndex(): RawIndex {
        return _.origin.add(_.length);
    }

    /// Get the number of elements currently in the ring buffer.
    pub fn len(): usize {
        return _.length;
    }

    /// Get the fixed capacity of this ring buffer.
    pub fn capacity(): usize {
        return _.cap;
    }

    /// Test if the ring buffer is empty.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Test if the ring buffer is at capacity.
    pub fn isFull(): bool {
        return _.length == _.cap;
    }

    /// Get a read-only pointer to the element at logical `index`, or `null` if out of bounds.
    pub fn get(*_, index: usize): (*const A)? {
        if (index >= _.length) return null;
        return &_.data[_.origin.add(index).toUsize()];
    }

    /// Get a mutable pointer to the element at logical `index`, or `null` if out of bounds.
    pub fn getMut(*_, index: usize): (*A)? {
        if (index >= _.length) return null;
        return &_.data[_.origin.add(index).toUsize()];
    }

    /// Get the element at logical `index` by value, or return `IndexOutOfBounds`.
    pub fn at(index: usize): !A {
        if (index >= _.length) return SizedChunksError.IndexOutOfBounds;
        return _.data[_.origin.add(index).toUsize()];
    }

    /// Replace the element at logical `index` and return the previous value.
    pub fn set(*_, index: usize, value: A): !A {
        if (index >= _.length) return SizedChunksError.IndexOutOfBounds;
        const pos = _.origin.add(index).toUsize();
        const old = _.data[pos];
        _.data[pos] = value;
        return old;
    }

    /// Get a read-only pointer to the first element, or `null` if empty.
    pub fn first(*_): (*const A)? {
        if (_.length == 0) return null;
        return &_.data[_.origin.toUsize()];
    }

    /// Get a mutable pointer to the first element, or `null` if empty.
    pub fn firstMut(*_): (*A)? {
        if (_.length == 0) return null;
        return &_.data[_.origin.toUsize()];
    }

    /// Get a read-only pointer to the last element, or `null` if empty.
    pub fn last(*_): (*const A)? {
        if (_.length == 0) return null;
        return &_.data[_.origin.add(_.length - 1).toUsize()];
    }

    /// Get a mutable pointer to the last element, or `null` if empty.
    pub fn lastMut(*_): (*A)? {
        if (_.length == 0) return null;
        return &_.data[_.origin.add(_.length - 1).toUsize()];
    }

    /// Push a value to the back of the ring buffer in O(1) time.
    /// Returns `CapacityExceeded` if full.
    pub fn pushBack(*_, value: A): !void {
        if (_.isFull()) return SizedChunksError.CapacityExceeded;
        const pos = _.origin.add(_.length).toUsize();
        _.data[pos] = value;
        _.length += 1;
    }

    /// Push a value to the front of the ring buffer in O(1) time.
    /// Returns `CapacityExceeded` if full.
    pub fn pushFront(*_, value: A): !void {
        if (_.isFull()) return SizedChunksError.CapacityExceeded;
        const new_origin = _.origin.decrement();
        _.data[new_origin.toUsize()] = value;
        _.length += 1;
    }

    /// Pop a value from the back of the ring buffer in O(1) time, or return `null` if empty.
    pub fn popBack(*_): A? {
        if (_.length == 0) return null;
        _.length -= 1;
        const pos = _.origin.add(_.length).toUsize();
        return _.data[pos];
    }

    /// Pop a value from the front of the ring buffer in O(1) time, or return `null` if empty.
    pub fn popFront(*_): A? {
        if (_.length == 0) return null;
        const old_origin = _.origin.inc();
        _.length -= 1;
        return _.data[old_origin.toUsize()];
    }

    /// Discard everything up to (but not including) `index`.
    pub fn dropLeft(*_, index: usize): !void {
        if (index > _.length) return SizedChunksError.IndexOutOfBounds;
        _.origin.addAssign(index);
        _.length -= index;
    }

    /// Discard everything from `index` onwards.
    pub fn dropRight(*_, index: usize): !void {
        if (index > _.length) return SizedChunksError.IndexOutOfBounds;
        _.length = index;
    }

    /// Split the ring buffer into two at `index`.
    /// Returns a new ring buffer containing `[index, len)`, leaving `[0, index)` in `self`.
    pub fn splitOff(*_, index: usize): !RingBuffer<A> {
        if (index > _.length) return SizedChunksError.IndexOutOfBounds;
        const right_len = _.length - index;
        let out = try RingBuffer<A>.withCapacity(_.cap);
        let i: usize = 0;
        while (i < right_len) {
            const pos = _.origin.add(index + i).toUsize();
            out.data[i] = _.data[pos];
            i += 1;
        }
        out.length = right_len;
        _.length = index;
        return out;
    }

    /// Remove all items from `other` and push them onto the back of `self`.
    pub fn append(*_, other: *RingBuffer<A>): !void {
        if (_.length + other.length > _.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        let i: usize = 0;
        while (i < other.length) {
            const val = other.data[other.origin.add(i).toUsize()];
            const dst = _.origin.add(_.length).toUsize();
            _.data[dst] = val;
            _.length += 1;
            i += 1;
        }
        other.clear();
    }

    /// Remove `count` items from the front of `other` and push them onto the back of `self`.
    pub fn drainFromFront(*_, other: *RingBuffer<A>, count: usize): !void {
        if (_.length + count > _.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        if (count > other.length) {
            return SizedChunksError.InsufficientElements;
        }
        let i: usize = 0;
        while (i < count) {
            if (v := other.popFront()) {
                try _.pushBack(v);
            }
            i += 1;
        }
    }

    /// Remove `count` items from the back of `other` and push them onto the front of `self`.
    pub fn drainFromBack(*_, other: *RingBuffer<A>, count: usize): !void {
        if (_.length + count > _.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        if (count > other.length) {
            return SizedChunksError.InsufficientElements;
        }
        let i: usize = 0;
        while (i < count) {
            if (v := other.popBack()) {
                try _.pushFront(v);
            }
            i += 1;
        }
    }

    /// Insert a new value at logical `index`, shifting the shorter side around the ring.
    pub fn insert(*_, index: usize, value: A): !void {
        if (_.isFull()) return SizedChunksError.CapacityExceeded;
        if (index > _.length) return SizedChunksError.IndexOutOfBounds;
        if (index == 0) {
            try _.pushFront(value);
            return;
        }
        if (index == _.length) {
            try _.pushBack(value);
            return;
        }

        const left_size = index;
        const right_size = _.length - index;
        if (left_size < right_size) {
            // Shift left side one slot backward (decrementing origin)
            * = _.origin.decrement();
            let i: usize = 0;
            while (i < left_size) {
                const dst = _.origin.add(i).toUsize();
                const src = _.origin.add(i + 1).toUsize();
                _.data[dst] = _.data[src];
                i += 1;
            }
            _.data[_.origin.add(index).toUsize()] = value;
            _.length += 1;
        } else {
            // Shift right side one slot forward
            let i: usize = _.length;
            while (i > index) {
                const dst = _.origin.add(i).toUsize();
                const src = _.origin.add(i - 1).toUsize();
                _.data[dst] = _.data[src];
                i -= 1;
            }
            _.data[_.origin.add(index).toUsize()] = value;
            _.length += 1;
        }
    }

    /// Insert a value in sorted order using a caller-supplied comparator.
    pub fn insertOrdered(*_, value: A, cmp_fn: fn(A, A): Ordering): !void {
        if (_.isFull()) return SizedChunksError.CapacityExceeded;
        const pos = _.binarySearchPos(value, cmp_fn);
        try _.insert(pos, value);
    }

    /// Binary search for the insertion index of `value` in a sorted ring buffer.
    pub fn binarySearchPos(value: A, cmp_fn: fn(A, A): Ordering): usize {
        let low: usize = 0;
        let high: usize = _.length;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const elem = _.data[_.origin.add(mid).toUsize()];
            const ord = cmp_fn(elem, value);
            if (ord == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        return low;
    }

    /// Insert all elements from `items` at logical `index`.
    pub fn insertFromSlice(*_, index: usize, items: []const A): !void {
        if (index > _.length) return SizedChunksError.IndexOutOfBounds;
        if (_.length + items.len > _.cap) return SizedChunksError.CapacityExceeded;
        if (items.len == 0) return;

        // Shift tail [index..length) forward by items.len
        let i: usize = _.length;
        while (i > index) {
            i -= 1;
            const src = _.origin.add(i).toUsize();
            const dst = _.origin.add(i + items.len).toUsize();
            _.data[dst] = _.data[src];
        }
        let k: usize = 0;
        while (k < items.len) {
            const dst = _.origin.add(index + k).toUsize();
            _.data[dst] = items[k];
            k += 1;
        }
        _.length += items.len;
    }

    /// Remove and return the value at logical `index`, shifting the shorter side to close the gap.
    pub fn remove(*_, index: usize): !A {
        if (index >= _.length) return SizedChunksError.IndexOutOfBounds;
        if (index == 0) {
            return _.popFront() ?? SizedChunksError.IndexOutOfBounds;
        }
        if (index == _.length - 1) {
            return _.popBack() ?? SizedChunksError.IndexOutOfBounds;
        }

        const value = _.data[_.origin.add(index).toUsize()];
        const left_size = index;
        const right_size = _.length - index - 1;
        if (left_size < right_size) {
            let i: usize = index;
            while (i > 0) {
                const dst = _.origin.add(i).toUsize();
                const src = _.origin.add(i - 1).toUsize();
                _.data[dst] = _.data[src];
                i -= 1;
            }
            * = _.origin.inc();
            _.length -= 1;
        } else {
            let i: usize = index;
            while (i + 1 < _.length) {
                const dst = _.origin.add(i).toUsize();
                const src = _.origin.add(i + 1).toUsize();
                _.data[dst] = _.data[src];
                i += 1;
            }
            _.length -= 1;
        }
        return value;
    }

    /// Discard all elements in the ring buffer.
    pub fn clear(*_) {
        _.origin = RawIndex.zero(_.cap);
        _.length = 0;
    }

    /// Swap the elements at logical indices `a` and `b`.
    pub fn swap(*_, a: usize, b: usize): !void {
        if (a >= _.length || b >= _.length) return SizedChunksError.IndexOutOfBounds;
        if (a == b) return;
        const pa = _.origin.add(a).toUsize();
        const pb = _.origin.add(b).toUsize();
        const tmp = _.data[pa];
        _.data[pa] = _.data[pb];
        _.data[pb] = tmp;
    }

    /// Reverse the elements of the ring buffer in place.
    pub fn reverse(*_) {
        if (_.length <= 1) return;
        let i: usize = 0;
        let j: usize = _.length - 1;
        while (i < j) {
            const pa = _.origin.add(i).toUsize();
            const pb = _.origin.add(j).toUsize();
            const tmp = _.data[pa];
            _.data[pa] = _.data[pb];
            _.data[pb] = tmp;
            i += 1;
            j -= 1;
        }
    }

    /// Extend the back of the ring buffer from a slice.
    pub fn extendFromSlice(*_, items: []const A): !void {
        let i: usize = 0;
        while (i < items.len) {
            try _.pushBack(items[i]);
            i += 1;
        }
    }

    /// Obtain a read-only `RingBufferSlice<A>` over the given range bounds.
    pub fn slice(bounds: RangeBounds): !RingBufferSlice<A> {
        const r = try bounds.resolve(_.length);
        return RingBufferSlice<A> {
            buffer: _.data[0.._.cap],
            origin: _.origin.add(r.start),
            length: r.len(),
        };
    }

    /// Obtain a mutable `RingBufferSliceMut<A>` over the given range bounds.
    pub fn sliceMut(*_, bounds: RangeBounds): !RingBufferSliceMut<A> {
        const r = try bounds.resolve(_.length);
        return RingBufferSliceMut<A> {
            buffer: _.data[0.._.cap],
            origin: _.origin.add(r.start),
            length: r.len(),
        };
    }

    /// Construct a read-only double-ended iterator over elements of this ring buffer.
    pub fn iter(): RingBufferIter<A> {
        return RingBufferIter<A> {
            buffer: _.data[0.._.cap],
            indices: IndexIter.new(_.length, _.origin.clone(), _.endIndex()),
        };
    }

    /// Construct a mutable double-ended iterator over elements of this ring buffer.
    pub fn iterMut(*_): RingBufferIterMut<A> {
        return RingBufferIterMut<A> {
            buffer: _.data[0.._.cap],
            indices: IndexIter.new(_.length, _.origin.clone(), _.endIndex()),
        };
    }

    /// Construct a consuming double-ended iterator over a copy of this ring buffer.
    pub fn intoIter(): RingBufferOwnedIter<A> {
        return RingBufferOwnedIter<A> {
            buffer: _.clone(),
        };
    }

    /// Construct a draining double-ended iterator over this ring buffer.
    pub fn drain(*_): RingBufferDrain<A> {
        return RingBufferDrain<A> {
            buffer: _,
        };
    }

    /// Compare two ring buffers for element-wise equality using a custom equality predicate.
    pub fn eqlWith(other: *const RingBuffer<A>, eq_fn: fn(A, A): bool): bool {
        if (_.length != other.length) return false;
        let i: usize = 0;
        while (i < _.length) {
            const a = _.data[_.origin.add(i).toUsize()];
            const b = other.data[other.origin.add(i).toUsize()];
            if (!eq_fn(a, b)) return false;
            i += 1;
        }
        return true;
    }

    /// Compare two ring buffers lexicographically using a custom comparator.
    pub fn cmpWith(other: *const RingBuffer<A>, cmp_fn: fn(A, A): Ordering): Ordering {
        const min_len: usize = if (_.length < other.length) _.length else other.length;
        let i: usize = 0;
        while (i < min_len) {
            const a = _.data[_.origin.add(i).toUsize()];
            const b = other.data[other.origin.add(i).toUsize()];
            const ord = cmp_fn(a, b);
            if (ord != Ordering.Equal) return ord;
            i += 1;
        }
        if (_.length < other.length) return Ordering.Less;
        if (_.length > other.length) return Ordering.Greater;
        return Ordering.Equal;
    }
}

/// Borrowed read-only double-ended iterator over a `RingBuffer<A>`.
pub struct RingBufferIter<A> {
    pub buffer: []const A,
    pub indices: IndexIter,

    /// Clone this iterator at its current position.
    pub fn clone(): RingBufferIter<A> {
        return RingBufferIter<A> {
            buffer: _.buffer,
            indices: _.indices.clone(),
        };
    }

    /// Yield a pointer to the next element from the front, or `null` if exhausted.
    pub fn next(*_): (*const A)? {
        if (idx := _.indices.next()) {
            return &_.buffer[idx.toUsize()];
        }
        return null;
    }

    /// Yield a pointer to the next element from the back, or `null` if exhausted.
    pub fn nextBack(*_): (*const A)? {
        if (idx := _.indices.nextBack()) {
            return &_.buffer[idx.toUsize()];
        }
        return null;
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.indices.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return _.indices.sizeHint();
    }
}

/// Borrowed mutable double-ended iterator over a `RingBuffer<A>`.
pub struct RingBufferIterMut<A> {
    pub buffer: []A,
    pub indices: IndexIter,

    /// Yield a mutable pointer to the next element from the front, or `null` if exhausted.
    pub fn next(*_): (*A)? {
        if (idx := _.indices.next()) {
            return &_.buffer[idx.toUsize()];
        }
        return null;
    }

    /// Yield a mutable pointer to the next element from the back, or `null` if exhausted.
    pub fn nextBack(*_): (*A)? {
        if (idx := _.indices.nextBack()) {
            return &_.buffer[idx.toUsize()];
        }
        return null;
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.indices.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return _.indices.sizeHint();
    }
}

/// Consuming double-ended iterator over a `RingBuffer<A>`.
pub struct RingBufferOwnedIter<A> {
    pub buffer: RingBuffer<A>,

    /// Yield the next element from the front, or `null` if exhausted.
    pub fn next(*_): A? {
        return _.buffer.popFront();
    }

    /// Yield the next element from the back, or `null` if exhausted.
    pub fn nextBack(*_): A? {
        return _.buffer.popBack();
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.buffer.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.buffer.len());
    }
}

/// Draining double-ended iterator over a `RingBuffer<A>`.
pub struct RingBufferDrain<A> {
    pub buffer: *RingBuffer<A>,

    /// Remove and yield the next element from the front, or `null` if exhausted.
    pub fn next(*_): A? {
        return _.buffer.popFront();
    }

    /// Remove and yield the next element from the back, or `null` if exhausted.
    pub fn nextBack(*_): A? {
        return _.buffer.popBack();
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.buffer.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.buffer.len());
    }

    /// Finish draining by clearing any remaining elements from the underlying ring buffer.
    pub fn finish(*_) {
        _.buffer.clear();
    }
}
