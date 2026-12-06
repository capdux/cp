// heap.cp — Generic D-ary max-heap (`DaryHeapWith` and `DaryHeap`)
// 1:1 port of `crates.io/dary_heap@0.3.9/src/lib.rs`.

const std = @import("std");
import {
    Ordering,
    SizeHint,
    TryReserveError,
    HeapValidationResult,
    log2Fast,
    parentIndex,
    firstChildIndex,
    lastChildIndex,
    heapHeight,
    defaultCompare,
    Hole,
} from "./hole.cp";
import {
    Iter,
    IntoIter,
    Drain,
    PeekMut,
    IntoIterSorted,
    DrainSorted,
} from "./iters.cp";

/// A priority queue implemented with a `D`-ary max-heap using a custom comparator `cmp`.
///
/// The greatest element according to `cmp` is always at index `0`.
/// For primitive ordered types or structs with `.cmp(other)`, see `DaryHeap(T, D)`.
pub fn DaryHeapWith(
    comptime T: type,
    comptime D: usize,
    comptime cmp: fn (a: T, b: T) Ordering,
): type {
    return struct {
        const Self = @This();
        const HoleType = Hole(T, D, cmp);

        pub const ARITY: usize = D;
        pub const PeekMutGuard = PeekMut(Self, T);
        pub const IterType = Iter(T);
        pub const IntoIterType = IntoIter(T);
        pub const IntoIterSortedType = IntoIterSorted(Self, T);
        pub const DrainType = Drain(T);
        pub const DrainSortedType = DrainSorted(Self, T);

        alloc: std.mem.Allocator,
        data: std.ArrayList(T),

        /// Creates an empty `DaryHeap` as a max-heap.
        pub static fn new(alloc: std.mem.Allocator): Self {
            return Self {
                alloc: alloc,
                data: std.ArrayList(T).empty,
            };
        }

        /// Alias for `new(alloc)`.
        pub static fn default(alloc: std.mem.Allocator): Self {
            return Self.new(alloc);
        }

        /// Creates an empty `DaryHeap` with at least the specified `cap`.
        pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): !Self {
            let mut_list = try std.ArrayList(T).initCapacity(alloc, cap);
            return Self {
                alloc: alloc,
                data: mut_list,
            };
        }

        /// Builds a `DaryHeap` in `O(n)` time from an existing slice of elements.
        pub static fn fromSlice(alloc: std.mem.Allocator, items: []const T): !Self {
            let mut_list = try std.ArrayList(T).initCapacity(alloc, items.len);
            try mut_list.appendSlice(alloc, items);
            let mut_heap = Self {
                alloc: alloc,
                data: mut_list,
            };
            mut_heap.rebuild();
            return mut_heap;
        }

        /// Takes ownership of an existing `std.ArrayList(T)` and heapifies it in `O(n)` time.
        pub static fn fromArrayList(alloc: std.mem.Allocator, list: std.ArrayList(T)): Self {
            let mut_heap = Self {
                alloc: alloc,
                data: list,
            };
            mut_heap.rebuild();
            return mut_heap;
        }

        /// Releases the underlying buffer memory.
        pub fn deinit(*_) {
            _.data.deinit(_.alloc);
        }

        /// Creates a deep clone of this heap using the same allocator.
        pub fn clone(): !Self {
            let mut_copy = try std.ArrayList(T).initCapacity(_.alloc, _.data.items.len);
            try mut_copy.appendSlice(_.alloc, _.data.items);
            return Self {
                alloc: _.alloc,
                data: mut_copy,
            };
        }

        /// Overwrites this heap's contents with a copy of `source`, reusing capacity.
        pub fn cloneFrom(*_, source: Self): !void {
            _.data.clearRetainingCapacity();
            try _.data.appendSlice(_.alloc, source.data.items);
        }

        /// Returns the compile-time arity `D` of this heap.
        pub fn arity(): usize {
            return D;
        }

        /// Returns the number of elements in the heap.
        pub fn len(): usize {
            return _.data.items.len;
        }

        /// Checks if the heap is empty.
        pub fn isEmpty(): bool {
            return _.data.items.len == 0;
        }

        /// Returns the number of elements the heap can hold without reallocating.
        pub fn capacity(): usize {
            return _.data.capacity;
        }

        /// Drops all items from the heap while keeping allocated capacity.
        pub fn clear(*_) {
            _.data.clearRetainingCapacity();
        }

        /// Returns the underlying elements as an immutable slice in arbitrary heap order.
        pub fn asSlice(): []const T {
            return _.data.items;
        }

        /// Returns the greatest item in the heap, or `null` if it is empty.
        pub fn peek(): T? {
            if (_.data.items.len == 0) { return null; }
            return _.data.items[0];
        }

        /// Returns a read-only pointer to the greatest item, or `null` if empty.
        pub fn peekPtr(): (*const T)? {
            if (_.data.items.len == 0) { return null; }
            return &_.data.items[0];
        }

        /// Returns a `PeekMut` guard to the greatest item in the heap, or `null` if empty.
        pub fn peekMut(*_): PeekMutGuard? {
            if (_.data.items.len == 0) { return null; }
            return PeekMutGuard.init(_);
        }

        /// Removes the greatest item from the heap and returns it, or `null` if empty.
        pub fn pop(*_): T? {
            if (_.data.items.len == 0) { return null; }
            const last_val = _.data.pop().?;
            if (_.data.items.len == 0) {
                return last_val;
            }
            const top = _.data.items[0];
            _.data.items[0] = last_val;
            _.siftDownToBottom(0);
            return top;
        }

        /// Removes and returns the greatest item if `predicate(top)` returns `true`.
        pub fn popIf(*_, predicate: fn (item: T) bool): T? {
            if (_.data.items.len == 0) { return null; }
            if (!predicate(_.data.items[0])) {
                return null;
            }
            return _.pop();
        }

        /// Pushes an item onto the heap in `O(log_D n)` time.
        pub fn push(*_, item: T): !void {
            const old_len = _.data.items.len;
            try _.data.append(_.alloc, item);
            * = _.siftUp(0, old_len);
        }

        /// Consumes the heap and returns a `std.ArrayList(T)` sorted in ascending order.
        /// Mirrors `DaryHeap::into_sorted_vec`.
        pub fn intoSortedVec(*_): std.ArrayList(T) {
            let mut_end = _.data.items.len;
            while (mut_end > 1) {
                mut_end -= 1;
                const tmp = _.data.items[0];
                _.data.items[0] = _.data.items[mut_end];
                _.data.items[mut_end] = tmp;
                * = _.siftDownRange(0, mut_end);
            }
            const result = _.data;
            _.data = std.ArrayList(T).empty;
            return result;
        }

        /// Returns a new `std.ArrayList(T)` sorted in ascending order without modifying this heap.
        pub fn toSortedVec(): !std.ArrayList(T) {
            let mut_cloned = try _.clone();
            return mut_cloned.intoSortedVec();
        }

        /// Consumes the heap and returns the underlying `std.ArrayList(T)` in arbitrary heap order.
        pub fn intoVec(*_): std.ArrayList(T) {
            const result = _.data;
            _.data = std.ArrayList(T).empty;
            return result;
        }

        /// Moves all elements of `other` into this heap, leaving `other` empty.
        pub fn append(*_, other: *Self): !void {
            if (_.len() < other.len()) {
                const tmp = _.data;
                _.data = other.data;
                other.data = tmp;
            }
            const start = _.len();
            try _.data.appendSlice(_.alloc, other.data.items);
            other.data.clearRetainingCapacity();
            _.rebuildTail(start);
        }

        /// Extends this heap with all elements from `items` and restores the heap invariant.
        pub fn extendSlice(*_, items: []const T): !void {
            const start = _.len();
            try _.data.appendSlice(_.alloc, items);
            _.rebuildTail(start);
        }

        /// Appends a single element (mirrors `Extend::extend_one`).
        pub fn extendOne(*_, item: T): !void {
            try _.push(item);
        }

        /// Reserves capacity for `additional` elements (mirrors `Extend::extend_reserve`).
        pub fn extendReserve(*_, additional: usize): !void {
            try _.reserve(additional);
        }

        /// Retains only the elements specified by `predicate`, preserving the heap invariant.
        pub fn retain(*_, predicate: fn (item: T) bool) {
            let mut_first_removed = _.data.items.len;
            let mut_write: usize = 0;
            let mut_read: usize = 0;
            const n = _.data.items.len;
            while (mut_read < n) {
                const val = _.data.items[mut_read];
                if (predicate(val)) {
                    if (mut_write != mut_read) {
                        _.data.items[mut_write] = val;
                    }
                    mut_write += 1;
                } else if (mut_first_removed == n) {
                    mut_first_removed = mut_read;
                }
                mut_read += 1;
            }
            _.data.items.len = mut_write;
            if (mut_first_removed < mut_write) {
                _.rebuildTail(mut_first_removed);
            }
        }

        /// Reserves capacity for at least `additional` more elements.
        pub fn reserve(*_, additional: usize): !void {
            try _.data.ensureTotalCapacity(_.alloc, _.data.items.len + additional);
        }

        /// Reserves exact capacity for `additional` more elements.
        pub fn reserveExact(*_, additional: usize): !void {
            try _.data.ensureTotalCapacityPrecise(_.alloc, _.data.items.len + additional);
        }

        /// Fallible version of `reserve`, returning `TryReserveError`.
        pub fn tryReserve(*_, additional: usize): TryReserveError {
            const sum = @addWithOverflow(_.data.items.len, additional);
            if (sum[1] != 0) {
                return TryReserveError.capacityOverflow(additional);
            }
            _.data.ensureTotalCapacity(_.alloc, sum[0]) catch {
                return TryReserveError.allocError(sum[0]);
            };
            return TryReserveError.ok();
        }

        /// Fallible version of `reserveExact`, returning `TryReserveError`.
        pub fn tryReserveExact(*_, additional: usize): TryReserveError {
            const sum = @addWithOverflow(_.data.items.len, additional);
            if (sum[1] != 0) {
                return TryReserveError.capacityOverflow(additional);
            }
            _.data.ensureTotalCapacityPrecise(_.alloc, sum[0]) catch {
                return TryReserveError.allocError(sum[0]);
            };
            return TryReserveError.ok();
        }

        /// Shrinks the capacity of the heap as much as possible.
        pub fn shrinkToFit(*_) {
            _.data.shrinkAndFree(_.alloc, _.data.items.len);
        }

        /// Shrinks the capacity of the heap with a lower bound of `min_capacity`.
        pub fn shrinkTo(*_, min_capacity: usize) {
            const target = if (min_capacity > _.data.items.len) min_capacity else _.data.items.len;
            if (target < _.data.capacity) {
                _.data.shrinkAndFree(_.alloc, target);
            }
        }

        /// Returns a borrowing iterator over all elements in arbitrary order.
        pub fn iter(): IterType {
            return IterType.init(_.data.items);
        }

        /// Consumes the heap and returns an owning iterator in arbitrary order.
        pub fn intoIter(*_): IntoIterType {
            const list = _.data;
            _.data = std.ArrayList(T).empty;
            return IntoIterType.init(_.alloc, list);
        }

        /// Consumes the heap and returns an owning iterator yielding elements in descending order.
        pub fn intoIterSorted(*_): IntoIterSortedType {
            const moved = Self {
                alloc: _.alloc,
                data: _.data,
            };
            _.data = std.ArrayList(T).empty;
            return IntoIterSortedType.init(moved);
        }

        /// Clears the heap, returning a draining iterator over all elements in arbitrary order.
        pub fn drain(*_): DrainType {
            return DrainType.init(&_.data);
        }

        /// Clears the heap, returning a draining iterator yielding elements in descending order.
        pub fn drainSorted(*_): DrainSortedType {
            return DrainSortedType.init(_);
        }

        /// Sifts the element at `pos_idx` upward until `start` or heap order is restored.
        /// Returns the final index of the element.
        pub fn siftUp(*_, start: usize, pos_idx: usize): usize {
            if (D == 0) { @panic("Arity should be greater than zero"); }
            let mut_hole = HoleType.init(_.data.items, pos_idx);
            while (mut_hole.pos() > start) {
                const parent = (mut_hole.pos() - 1) / D;
                if (HoleType.isLessOrEqual(mut_hole.element(), mut_hole.get(parent))) {
                    break;
                }
                mut_hole.moveTo(parent);
            }
            const final_pos = mut_hole.pos();
            mut_hole.fill();
            return final_pos;
        }

        /// Sifts the element at `pos_idx` downward within `0..end`.
        /// Returns the final index of the element.
        pub fn siftDownRange(*_, pos_idx: usize, end: usize): usize {
            if (D == 0) { @panic("Arity should be greater than zero"); }
            let mut_hole = HoleType.init(_.data.items, pos_idx);
            let mut_child = D * mut_hole.pos() + 1;
            const full_limit = end -| D;

            while (mut_child <= full_limit) {
                mut_child = mut_hole.maxSibling(mut_child);
                if (HoleType.isGreaterOrEqual(mut_hole.element(), mut_hole.get(mut_child))) {
                    const done_pos = mut_hole.pos();
                    mut_hole.fill();
                    return done_pos;
                }
                mut_hole.moveTo(mut_child);
                mut_child = D * mut_hole.pos() + 1;
            }

            mut_child = mut_hole.maxSiblingTo(mut_child, end);
            if (mut_child < end && HoleType.isLess(mut_hole.element(), mut_hole.get(mut_child))) {
                mut_hole.moveTo(mut_child);
            }

            const final_pos = mut_hole.pos();
            mut_hole.fill();
            return final_pos;
        }

        /// Sifts the element at `pos_idx` downward within the entire heap.
        pub fn siftDown(*_, pos_idx: usize): usize {
            return _.siftDownRange(pos_idx, _.data.items.len);
        }

        /// Moves the element at `pos_idx` all the way down along max-children, then sifts it up.
        /// Reduces comparisons when the root is replaced by a leaf (Floyd's heapify optimization).
        pub fn siftDownToBottom(*_, pos_idx: usize) {
            if (D == 0) { @panic("Arity should be greater than zero"); }
            const end = _.data.items.len;
            const start = pos_idx;
            let mut_hole = HoleType.init(_.data.items, pos_idx);
            let mut_child = D * mut_hole.pos() + 1;
            const full_limit = end -| D;

            while (mut_child <= full_limit) {
                mut_child = mut_hole.maxSibling(mut_child);
                mut_hole.moveTo(mut_child);
                mut_child = D * mut_hole.pos() + 1;
            }

            mut_child = mut_hole.maxSiblingTo(mut_child, end);
            if (mut_child < end) {
                mut_hole.moveTo(mut_child);
            }
            const leaf_pos = mut_hole.pos();
            mut_hole.fill();

            * = _.siftUp(start, leaf_pos);
        }

        /// Rebuilds the heap assuming `data[0..start]` already satisfies the heap invariant.
        /// Chooses dynamically between `rebuild()` and repeated `siftUp()` using upstream's heuristic.
        pub fn rebuildTail(*_, start: usize) {
            if (D == 0) { @panic("Arity should be greater than zero"); }
            const n = _.data.items.len;
            if (start >= n) { return; }

            const tail_len = n - start;
            let better_to_rebuild = false;
            if (start < tail_len) {
                better_to_rebuild = true;
            } else if (n <= 4096 / D) {
                better_to_rebuild = (D * n) < ((D - 1) * tail_len * log2Fast(start));
            } else {
                const factor: usize = 13 -| D;
                better_to_rebuild = (D * n) < ((D - 1) * tail_len * factor);
            }

            if (better_to_rebuild) {
                _.rebuild();
            } else {
                let mut_i = start;
                while (mut_i < n) {
                    * = _.siftUp(0, mut_i);
                    mut_i += 1;
                }
            }
        }

        /// Rebuilds the entire heap in `O(n)` time using bottom-up `siftDown`.
        pub fn rebuild(*_) {
            if (D == 0) { @panic("Arity should be greater than zero"); }
            const n = _.data.items.len;
            if (n < 2) { return; }
            let mut_idx = (n - 1) / D + 1;
            while (mut_idx > 0) {
                mut_idx -= 1;
                * = _.siftDown(mut_idx);
            }
        }

        /// Validates the max-heap invariant for every parent-child pair without panicking.
        pub fn validateState(): HeapValidationResult {
            const n = _.data.items.len;
            if (n < 2 || D == 0) {
                return HeapValidationResult.ok();
            }
            let mut_parent: usize = 0;
            while (mut_parent < n) {
                const first_child = firstChildIndex(mut_parent, D);
                if (first_child >= n) { break; }
                const last_child = lastChildIndex(mut_parent, D, n);
                let mut_c = first_child;
                while (mut_c < last_child) {
                    if (cmp(_.data.items[mut_parent], _.data.items[mut_c]) == Ordering.Less) {
                        return HeapValidationResult.violation(mut_parent, mut_c);
                    }
                    mut_c += 1;
                }
                mut_parent += 1;
            }
            return HeapValidationResult.ok();
        }

        /// Returns `true` if the heap satisfies the max-heap invariant.
        pub fn isValidState(): bool {
            return _.validateState().valid;
        }

        /// Panics if the heap invariant is violated (mirrors `DaryHeap::assert_valid_state`).
        pub fn assertValidState() {
            const res = _.validateState();
            if (!res.valid) {
                @panic("DaryHeap invariant violated: parent is smaller than child");
            }
        }

        /// Returns the number of tree levels currently occupied by this heap.
        pub fn height(): usize {
            return heapHeight(_.data.items.len, D);
        }

        /// Returns the parent index of `idx`, or `null` if `idx == 0`.
        pub fn parentOf(idx: usize): usize? {
            if (idx == 0 || idx >= _.data.items.len) { return null; }
            return parentIndex(idx, D);
        }

        /// Push `item` and immediately pop and return the greatest element in a single sift.
        /// Faster than `push` followed by `pop` because it avoids growing the buffer when `item`
        /// is already greater than or equal to the current root.
        pub fn pushPop(*_, item: T): T {
            if (_.data.items.len == 0) {
                return item;
            }
            if (cmp(item, _.data.items[0]) != Ordering.Less) {
                return item;
            }
            const top = _.data.items[0];
            _.data.items[0] = item;
            * = _.siftDown(0);
            return top;
        }

        /// Replace the greatest element with `item` and return the previous root, or `null` if empty.
        /// Equivalent to `pop` followed by `push` in a single `siftDown` pass (`O(log_D n)`).
        pub fn replaceTop(*_, item: T): T? {
            if (_.data.items.len == 0) {
                return null;
            }
            const top = _.data.items[0];
            _.data.items[0] = item;
            * = _.siftDown(0);
            return top;
        }

        /// Return the second-greatest element in the heap (the maximum direct child of the root),
        /// or `null` if the heap has fewer than 2 elements (`O(D)`).
        pub fn peekSecond(): T? {
            const n = _.data.items.len;
            if (n < 2) { return null; }
            const end = lastChildIndex(0, D, n);
            let mut_best = _.data.items[1];
            let mut_i: usize = 2;
            while (mut_i < end) {
                if (cmp(mut_best, _.data.items[mut_i]) == Ordering.Less) {
                    mut_best = _.data.items[mut_i];
                }
                mut_i += 1;
            }
            return mut_best;
        }

        /// Return the smallest element currently stored in the heap by scanning the leaf layer,
        /// or `null` if the heap is empty (`O(n)`).
        pub fn peekMin(): T? {
            const n = _.data.items.len;
            if (n == 0) { return null; }
            if (n == 1) { return _.data.items[0]; }
            const first_leaf = (n - 2) / D + 1;
            let mut_min = _.data.items[first_leaf];
            let mut_i = first_leaf + 1;
            while (mut_i < n) {
                if (cmp(_.data.items[mut_i], mut_min) == Ordering.Less) {
                    mut_min = _.data.items[mut_i];
                }
                mut_i += 1;
            }
            return mut_min;
        }

        /// Return `true` if the heap contains an element comparing equal to `needle` (`O(n)`).
        pub fn contains(needle: T): bool {
            let mut_i: usize = 0;
            while (mut_i < _.data.items.len) {
                if (cmp(_.data.items[mut_i], needle) == Ordering.Equal) {
                    return true;
                }
                mut_i += 1;
            }
            return false;
        }
    };
}

/// A priority queue implemented with a `D`-ary max-heap using natural ordering.
///
/// Mirrors `dary_heap::DaryHeap<T, D>`.
pub fn DaryHeap(comptime T: type, comptime D: usize): type {
    return DaryHeapWith(T, D, defaultCompare(T));
}
