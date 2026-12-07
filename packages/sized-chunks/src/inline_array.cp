// packages/sized-chunks/src/inline_array.cp
// A fixed capacity stack-allocated array sized to match some host type `T` (`InlineArray<A, T>`).
// Ported 1:1 from `sized-chunks/src/inline_array/mod.rs` and `iter.rs`.
const std = @import("std");
import { MAX_CAPACITY, SizedChunksError, SizeHint, Ordering, inlineArrayCapacity } from "./common.cp";

/// A fixed capacity array sized to fit inside the memory footprint of a host type `T`.
///
/// Mirrors Rust `sized_chunks::InlineArray<A, T>`:
/// - The capacity is computed as `(@sizeOf(T) - @sizeOf(usize)) / @sizeOf(A)` (clamped to `MAX_CAPACITY`),
///   matching `inline_array::capacity` in upstream `sized-chunks`.
/// - Useful for small-vector optimizations in enums where an inline array shares the space
///   of a larger tree/vector representation until it overflows.
pub struct InlineArray<A, T> {
    pub length: usize,
    pub cap: usize,
    pub data: [MAX_CAPACITY]A,

    /// Compute the compile-time/runtime element capacity that fits inside host type `T`.
    pub static fn hostCapacity(): usize {
        const raw = inlineArrayCapacity(
            @sizeOf(T),
            @sizeOf(usize),
            @sizeOf(A),
            @alignOf(A),
            @max(@alignOf(usize), @alignOf(T)),
        );
        if (raw > MAX_CAPACITY) {
            return MAX_CAPACITY;
        }
        return raw;
    }

    /// Construct a new empty `InlineArray<A, T>`.
    /// Returns `InvalidInlineLayout` if `@sizeOf(T) < @sizeOf(usize)`.
    pub static fn new(): !InlineArray<A, T> {
        if (@sizeOf(T) < @sizeOf(usize)) {
            return SizedChunksError.InvalidInlineLayout;
        }
        return InlineArray<A, T> {
            length: 0,
            cap: InlineArray<A, T>.hostCapacity(),
            data: undefined,
        };
    }

    /// Construct a new empty `InlineArray<A, T>` with an explicit capacity override (`cap <= MAX_CAPACITY`).
    pub static fn withCapacity(cap: usize): !InlineArray<A, T> {
        if (cap > MAX_CAPACITY) {
            return SizedChunksError.InvalidCapacity;
        }
        return InlineArray<A, T> {
            length: 0,
            cap: cap,
            data: undefined,
        };
    }

    /// Default constructor matching Rust `Default for InlineArray`.
    pub static fn default(): !InlineArray<A, T> {
        return InlineArray<A, T>.new();
    }

    /// Construct an `InlineArray<A, T>` from a slice of elements.
    pub static fn fromSlice(items: []const A): !InlineArray<A, T> {
        let arr = try InlineArray<A, T>.new();
        if (items.len > arr.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        let i: usize = 0;
        while (i < items.len) {
            arr.data[i] = items[i];
            i += 1;
        }
        arr.length = items.len;
        return arr;
    }

    /// Clone this `InlineArray<A, T>`.
    pub fn clone(): InlineArray<A, T> {
        let out = InlineArray<A, T> {
            length: _.length,
            cap: _.cap,
            data: undefined,
        };
        let i: usize = 0;
        while (i < _.length) {
            out.data[i] = _.data[i];
            i += 1;
        }
        return out;
    }

    /// Get the number of elements currently stored.
    pub fn len(): usize {
        return _.length;
    }

    /// Get the maximum capacity of this `InlineArray`.
    pub fn capacity(): usize {
        return _.cap;
    }

    /// Test if the array is empty.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Test if the array is at capacity.
    pub fn isFull(): bool {
        return _.length >= _.cap;
    }

    /// Return a read-only contiguous slice of active elements.
    pub fn asSlice(): []const A {
        return _.data[0.._.length];
    }

    /// Return a mutable contiguous slice of active elements.
    pub fn asMutSlice(*_): []A {
        return _.data[0.._.length];
    }

    /// Get a read-only pointer to the element at `index`, or `null` if out of bounds.
    pub fn get(*_, index: usize): (*const A)? {
        if (index >= _.length) return null;
        return &_.data[index];
    }

    /// Get a mutable pointer to the element at `index`, or `null` if out of bounds.
    pub fn getMut(*_, index: usize): (*A)? {
        if (index >= _.length) return null;
        return &_.data[index];
    }

    /// Get the element at `index` by value, or return `IndexOutOfBounds`.
    pub fn at(index: usize): !A {
        if (index >= _.length) return SizedChunksError.IndexOutOfBounds;
        return _.data[index];
    }

    /// Replace the value at `index` and return the previous value.
    pub fn set(*_, index: usize, value: A): !A {
        if (index >= _.length) return SizedChunksError.IndexOutOfBounds;
        const old = _.data[index];
        _.data[index] = value;
        return old;
    }

    /// Get a read-only pointer to the first element, or `null` if empty.
    pub fn first(*_): (*const A)? {
        if (_.length == 0) return null;
        return &_.data[0];
    }

    /// Get a read-only pointer to the last element, or `null` if empty.
    pub fn last(*_): (*const A)? {
        if (_.length == 0) return null;
        return &_.data[_.length - 1];
    }

    /// Push a value to the back of the array.
    /// Returns `CapacityExceeded` if the array is full.
    pub fn push(*_, value: A): !void {
        if (_.isFull()) {
            return SizedChunksError.CapacityExceeded;
        }
        _.data[_.length] = value;
        _.length += 1;
    }

    /// Pop a value from the back of the array, or return `null` if empty.
    pub fn pop(*_): A? {
        if (_.length == 0) return null;
        _.length -= 1;
        return _.data[_.length];
    }

    /// Insert a value at `index`, shifting elements at `[index..len)` one position right.
    pub fn insert(*_, index: usize, value: A): !void {
        if (_.isFull()) return SizedChunksError.CapacityExceeded;
        if (index > _.length) return SizedChunksError.IndexOutOfBounds;
        let i: usize = _.length;
        while (i > index) {
            _.data[i] = _.data[i - 1];
            i -= 1;
        }
        _.data[index] = value;
        _.length += 1;
    }

    /// Remove and return the value at `index`, or return `null` if `index >= len`.
    /// (Matches upstream `InlineArray::remove` returning `Option<A>`.)
    pub fn remove(*_, index: usize): A? {
        if (index >= _.length) return null;
        const value = _.data[index];
        let i: usize = index;
        while (i + 1 < _.length) {
            _.data[i] = _.data[i + 1];
            i += 1;
        }
        _.length -= 1;
        return value;
    }

    /// Split the array into two at `index`.
    /// Returns a new `InlineArray` containing `[index..len)`, leaving `[0..index)` in `self`.
    pub fn splitOff(*_, index: usize): !InlineArray<A, T> {
        if (index > _.length) return SizedChunksError.IndexOutOfBounds;
        const right_len = _.length - index;
        let out = InlineArray<A, T> {
            length: right_len,
            cap: _.cap,
            data: undefined,
        };
        let i: usize = 0;
        while (i < right_len) {
            out.data[i] = _.data[index + i];
            i += 1;
        }
        _.length = index;
        return out;
    }

    /// Discard all elements from the array.
    pub fn clear(*_) {
        _.length = 0;
    }

    /// Extend the array from a slice of elements.
    pub fn extendFromSlice(*_, items: []const A): !void {
        let i: usize = 0;
        while (i < items.len) {
            try _.push(items[i]);
            i += 1;
        }
    }

    /// Reverse the active elements in place.
    pub fn reverse(*_) {
        if (_.length <= 1) return;
        let i: usize = 0;
        let j: usize = _.length - 1;
        while (i < j) {
            const tmp = _.data[i];
            _.data[i] = _.data[j];
            _.data[j] = tmp;
            i += 1;
            j -= 1;
        }
    }

    /// Create a draining iterator over this `InlineArray<A, T>`.
    pub fn drain(*_): InlineArrayDrain<A, T> {
        return InlineArrayDrain<A, T> {
            array: _,
        };
    }

    /// Create a consuming iterator over a copy of this `InlineArray<A, T>`.
    pub fn intoIter(): InlineArrayIter<A, T> {
        return InlineArrayIter<A, T> {
            array: _.clone(),
            pos: 0,
        };
    }

    /// Compare two `InlineArray` instances for element-wise equality using `eq_fn`.
    pub fn eqlWith(other: *const InlineArray<A, T>, eq_fn: fn(A, A): bool): bool {
        if (_.length != other.length) return false;
        let i: usize = 0;
        while (i < _.length) {
            if (!eq_fn(_.data[i], other.data[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Compare two `InlineArray` instances lexicographically using `cmp_fn`.
    pub fn cmpWith(other: *const InlineArray<A, T>, cmp_fn: fn(A, A): Ordering): Ordering {
        const min_len: usize = if (_.length < other.length) _.length else other.length;
        let i: usize = 0;
        while (i < min_len) {
            const ord = cmp_fn(_.data[i], other.data[i]);
            if (ord != Ordering.Equal) return ord;
            i += 1;
        }
        if (_.length < other.length) return Ordering.Less;
        if (_.length > other.length) return Ordering.Greater;
        return Ordering.Equal;
    }
}

/// Consuming iterator over an `InlineArray<A, T>`.
pub struct InlineArrayIter<A, T> {
    pub array: InlineArray<A, T>,
    pub pos: usize,

    /// Yield the next element from the front, or `null` if exhausted.
    pub fn next(*_): A? {
        if (_.pos >= _.array.length) return null;
        const val = _.array.data[_.pos];
        _.pos += 1;
        return val;
    }

    /// Yield the next element from the back, or `null` if exhausted.
    pub fn nextBack(*_): A? {
        if (_.pos >= _.array.length) return null;
        _.array.length -= 1;
        return _.array.data[_.array.length];
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.array.length - _.pos;
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

/// Draining iterator over an `InlineArray<A, T>`.
pub struct InlineArrayDrain<A, T> {
    pub array: *InlineArray<A, T>,

    /// Remove and yield the next element from the front, or `null` if empty.
    pub fn next(*_): A? {
        return _.array.remove(0);
    }

    /// Remove and yield the next element from the back, or `null` if empty.
    pub fn nextBack(*_): A? {
        return _.array.pop();
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.array.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.array.len());
    }

    /// Discard any remaining elements from the underlying array.
    pub fn finish(*_) {
        _.array.clear();
    }
}
