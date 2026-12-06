// iters.cp — Iter, IntoIter, IntoIterSorted, Drain, DrainSorted, and PeekMut
// 1:1 port of iterator and guard structs from `crates.io/dary_heap@0.3.9/src/lib.rs`.

const std = @import("std");
import { SizeHint } from "./hole.cp";

/// An iterator over the elements of a `DaryHeap` in arbitrary (heap-array) order.
/// Created by `DaryHeap.iter()`.
pub fn Iter(comptime T: type): type {
    return struct {
        const Self = @This();

        slice: []const T,
        front: usize,
        back: usize,

        pub static fn init(slice: []const T): Self {
            return Self {
                slice: slice,
                front: 0,
                back: slice.len,
            };
        }

        pub static fn empty(): Self {
            const empty_slice: []const T = &.{};
            return Self {
                slice: empty_slice,
                front: 0,
                back: 0,
            };
        }

        /// Clone this iterator at its current cursor position.
        pub fn clone(): Self {
            return Self {
                slice: _.slice,
                front: _.front,
                back: _.back,
            };
        }

        /// Advance from the front and return the next element, or `null` if exhausted.
        pub fn next(*_): T? {
            if (_.front >= _.back) { return null; }
            const val = _.slice[_.front];
            _.front += 1;
            return val;
        }

        /// Advance from the back (DoubleEndedIterator) and return the last remaining element.
        pub fn nextBack(*_): T? {
            if (_.front >= _.back) { return null; }
            _.back -= 1;
            return _.slice[_.back];
        }

        /// Consume the iterator and return the last element, or `null` if empty.
        pub fn last(*_): T? {
            if (_.front >= _.back) { return null; }
            const val = _.slice[_.back - 1];
            _.front = _.back;
            return val;
        }

        /// Return the exact remaining length.
        pub fn len(): usize {
            return _.back - _.front;
        }

        /// Return true if no elements remain.
        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        /// Return exact `(remaining, remaining)` size hint.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.back - _.front);
        }

        /// Return the remaining unconsumed slice.
        pub fn asSlice(): []const T {
            return _.slice[_.front.._.back];
        }
    };
}

/// An owning iterator over the elements of a `DaryHeap` in arbitrary order.
/// Created by `DaryHeap.intoIter()`.
pub fn IntoIter(comptime T: type): type {
    return struct {
        const Self = @This();

        alloc: std.mem.Allocator,
        data: std.ArrayList(T),
        front: usize,
        back: usize,

        pub static fn init(alloc: std.mem.Allocator, data: std.ArrayList(T)): Self {
            const n = data.items.len;
            return Self {
                alloc: alloc,
                data: data,
                front: 0,
                back: n,
            };
        }

        pub static fn empty(alloc: std.mem.Allocator): Self {
            return Self {
                alloc: alloc,
                data: std.ArrayList(T).empty,
                front: 0,
                back: 0,
            };
        }

        pub fn deinit(*_) {
            _.data.deinit(_.alloc);
        }

        pub fn next(*_): T? {
            if (_.front >= _.back) { return null; }
            const val = _.data.items[_.front];
            _.front += 1;
            return val;
        }

        pub fn nextBack(*_): T? {
            if (_.front >= _.back) { return null; }
            _.back -= 1;
            return _.data.items[_.back];
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.back - _.front);
        }

        pub fn asSlice(): []const T {
            return _.data.items[_.front.._.back];
        }
    };
}

/// A draining iterator over the elements of a `DaryHeap` in arbitrary order.
/// Created by `DaryHeap.drain()`. Call `finish()` (e.g. via `defer d.finish()`)
/// to ensure the underlying heap is cleared even if not fully iterated.
pub fn Drain(comptime T: type): type {
    return struct {
        const Self = @This();

        data: *std.ArrayList(T),
        front: usize,
        back: usize,
        finished: bool,

        pub static fn init(data: *std.ArrayList(T)): Self {
            const n = data.items.len;
            return Self {
                data: data,
                front: 0,
                back: n,
                finished: false,
            };
        }

        pub fn next(*_): T? {
            if (_.finished || _.front >= _.back) { return null; }
            const val = _.data.items[_.front];
            _.front += 1;
            return val;
        }

        pub fn nextBack(*_): T? {
            if (_.finished || _.front >= _.back) { return null; }
            _.back -= 1;
            return _.data.items[_.back];
        }

        pub fn len(): usize {
            if (_.finished) { return 0; }
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.len() == 0;
        }

        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.len());
        }

        /// Clear the underlying heap buffer, matching Rust `Drop for Drain`.
        pub fn finish(*_) {
            if (!_.finished) {
                _.data.clearRetainingCapacity();
                _.front = 0;
                _.back = 0;
                _.finished = true;
            }
        }
    };
}

/// Structure wrapping a mutable reference to the greatest item on a `DaryHeap`.
/// Created by `DaryHeap.peekMut()`.
///
/// Mutate the top element via `getMut()` or `set(val)`, then call `refresh()`
/// or `finish()` (e.g. `defer pm.finish()`) to restore the heap invariant.
pub fn PeekMut(comptime HeapType: type, comptime T: type): type {
    return struct {
        const Self = @This();

        heap: *HeapType,
        sift: bool,

        pub static fn init(heap: *HeapType): Self {
            return Self {
                heap: heap,
                sift: false,
            };
        }

        /// Read the greatest element without marking the heap dirty.
        pub fn get(): T {
            return _.heap.data.items[0];
        }

        /// Obtain a mutable pointer to the greatest element, marking the heap for sifting.
        pub fn getMut(*_): *T {
            _.sift = true;
            return &_.heap.data.items[0];
        }

        /// Replace the greatest element in place and mark the heap for sifting.
        pub fn set(*_, val: T) {
            _.sift = true;
            _.heap.data.items[0] = val;
        }

        /// Sift the modified root into its proper position immediately.
        /// Returns `true` if the element moved down (a new root took its place), `false` otherwise.
        pub fn refresh(*_): bool {
            if (!_.sift) {
                return false;
            }
            const new_pos = _.heap.siftDown(0);
            _.sift = false;
            return new_pos != 0;
        }

        /// Remove and return the peeked value from the heap without sifting it first.
        pub fn pop(*_): T {
            _.sift = false;
            return _.heap.pop().?;
        }

        /// Restore the heap invariant if the element was mutated (mirrors Rust `Drop for PeekMut`).
        pub fn finish(*_) {
            if (_.sift) {
                * = _.heap.siftDown(0);
                _.sift = false;
            }
        }
    };
}

/// An owning iterator that yields all elements of a `DaryHeap` in descending (max-first) order.
/// Created by `DaryHeap.intoIterSorted()`.
pub fn IntoIterSorted(comptime HeapType: type, comptime T: type): type {
    return struct {
        const Self = @This();

        inner: HeapType,

        pub static fn init(heap: HeapType): Self {
            return Self { inner: heap };
        }

        pub fn deinit(*_) {
            _.inner.deinit();
        }

        pub fn next(*_): T? {
            return _.inner.pop();
        }

        pub fn len(): usize {
            return _.inner.len();
        }

        pub fn isEmpty(): bool {
            return _.inner.isEmpty();
        }

        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.inner.len());
        }
    };
}

/// A draining iterator that yields all elements of a `DaryHeap` in descending (max-first) order.
/// Created by `DaryHeap.drainSorted()`. Call `finish()` (e.g. `defer ds.finish()`)
/// to ensure any remaining elements are removed from the heap.
pub fn DrainSorted(comptime HeapType: type, comptime T: type): type {
    return struct {
        const Self = @This();

        inner: *HeapType,
        finished: bool,

        pub static fn init(heap: *HeapType): Self {
            return Self {
                inner: heap,
                finished: false,
            };
        }

        pub fn next(*_): T? {
            if (_.finished) { return null; }
            return _.inner.pop();
        }

        pub fn len(): usize {
            if (_.finished) { return 0; }
            return _.inner.len();
        }

        pub fn isEmpty(): bool {
            return _.len() == 0;
        }

        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.len());
        }

        /// Drain any remaining elements so the heap is empty (mirrors Rust `Drop for DrainSorted`).
        pub fn finish(*_) {
            if (!_.finished) {
                _.inner.clear();
                _.finished = true;
            }
        }
    };
}
