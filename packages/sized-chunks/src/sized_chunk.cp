// packages/sized-chunks/src/sized_chunk.cp
// A fixed capacity smart contiguous array (`Chunk<A>`) and its iterators (`ChunkIter<A>`, `ChunkDrain<A>`).
// Ported 1:1 from `sized-chunks/src/sized_chunk/mod.rs` and `iter.rs`.
const std = @import("std");
import { DEFAULT_CAPACITY, MAX_CAPACITY, SizedChunksError, SizeHint, Ordering } from "./common.cp";

/// A fixed capacity smart array.
///
/// An inline array of items with a variable length and a fixed, preallocated capacity
/// (defaulting to `DEFAULT_CAPACITY` = 64, configurable up to `MAX_CAPACITY` = 128).
///
/// It is "smart" because it reorganises its contents based on usage:
/// - `pushBack` grows toward the right end like a `Vec`.
/// - `pushFront` grows from the right end leftward so repeated `pushFront` calls run in O(1).
/// - If a push hits a boundary while space exists at the opposite end, it shifts elements
///   to make room while keeping all items contiguous in memory so `asSlice()` / `asMutSlice()`
///   always return a single contiguous slice.
pub struct Chunk<A> {
    pub left: usize,
    pub right: usize,
    pub cap: usize,
    pub data: [MAX_CAPACITY]A,

    /// Construct a new empty chunk with `DEFAULT_CAPACITY` (64).
    pub static fn new(): Chunk<A> {
        return Chunk<A> {
            left: 0,
            right: 0,
            cap: DEFAULT_CAPACITY,
            data: undefined,
        };
    }

    /// Construct a new empty chunk with explicit capacity `cap` (`1 <= cap <= MAX_CAPACITY`).
    pub static fn withCapacity(cap: usize): !Chunk<A> {
        if (cap == 0 || cap > MAX_CAPACITY) {
            return SizedChunksError.InvalidCapacity;
        }
        return Chunk<A> {
            left: 0,
            right: 0,
            cap: cap,
            data: undefined,
        };
    }

    /// Default constructor matching Rust `Default for Chunk`.
    pub static fn default(): Chunk<A> {
        return Chunk<A>.new();
    }

    /// Construct a new chunk containing a single item.
    pub static fn unit(value: A): Chunk<A> {
        let chunk = Chunk<A>.new();
        chunk.data[0] = value;
        chunk.left = 0;
        chunk.right = 1;
        return chunk;
    }

    /// Construct a new chunk with explicit capacity containing a single item.
    pub static fn unitWithCapacity(cap: usize, value: A): !Chunk<A> {
        let chunk = try Chunk<A>.withCapacity(cap);
        chunk.data[0] = value;
        chunk.left = 0;
        chunk.right = 1;
        return chunk;
    }

    /// Construct a new chunk containing two items.
    pub static fn pair(left_val: A, right_val: A): Chunk<A> {
        let chunk = Chunk<A>.new();
        chunk.data[0] = left_val;
        chunk.data[1] = right_val;
        chunk.left = 0;
        chunk.right = 2;
        return chunk;
    }

    /// Construct a new chunk with explicit capacity containing two items.
    pub static fn pairWithCapacity(cap: usize, left_val: A, right_val: A): !Chunk<A> {
        if (cap < 2 || cap > MAX_CAPACITY) {
            return SizedChunksError.InvalidCapacity;
        }
        let chunk = try Chunk<A>.withCapacity(cap);
        chunk.data[0] = left_val;
        chunk.data[1] = right_val;
        chunk.left = 0;
        chunk.right = 2;
        return chunk;
    }

    /// Construct a new chunk by copying elements from a slice.
    pub static fn fromSlice(items: []const A): !Chunk<A> {
        const cap: usize = if (items.len > DEFAULT_CAPACITY) items.len else DEFAULT_CAPACITY;
        let chunk = try Chunk<A>.withCapacity(cap);
        let i: usize = 0;
        while (i < items.len) {
            chunk.data[i] = items[i];
            i += 1;
        }
        chunk.left = 0;
        chunk.right = items.len;
        return chunk;
    }

    /// Construct a new chunk and move every item from `other` into it.
    /// Leaves `other` empty.
    pub static fn drainFrom(other: *Chunk<A>): Chunk<A> {
        let out = Chunk<A> {
            left: other.left,
            right: other.right,
            cap: other.cap,
            data: undefined,
        };
        let i: usize = other.left;
        while (i < other.right) {
            out.data[i] = other.data[i];
            i += 1;
        }
        other.left = 0;
        other.right = 0;
        return out;
    }

    /// Construct a new chunk populated by taking up to `count` items from a slice,
    /// returning the new chunk.
    pub static fn collectFromSlice(src: []const A, count: usize): !Chunk<A> {
        let chunk = Chunk<A>.new();
        const limit: usize = if (count < src.len) count else src.len;
        if (limit > chunk.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        let i: usize = 0;
        while (i < limit) {
            chunk.data[i] = src[i];
            i += 1;
        }
        chunk.left = 0;
        chunk.right = limit;
        return chunk;
    }

    /// Construct a new chunk populated by draining `count` items from the front of `other`.
    pub static fn fromFront(other: *Chunk<A>, count: usize): !Chunk<A> {
        let chunk = try Chunk<A>.withCapacity(other.cap);
        try chunk.drainFromFront(other, count);
        return chunk;
    }

    /// Construct a new chunk populated by draining `count` items from the back of `other`.
    pub static fn fromBack(other: *Chunk<A>, count: usize): !Chunk<A> {
        let chunk = try Chunk<A>.withCapacity(other.cap);
        try chunk.drainFromBack(other, count);
        return chunk;
    }

    /// Clone this chunk (shallow copy of all active elements).
    pub fn clone(): Chunk<A> {
        let out = Chunk<A> {
            left: _.left,
            right: _.right,
            cap: _.cap,
            data: undefined,
        };
        let i: usize = _.left;
        while (i < _.right) {
            out.data[i] = _.data[i];
            i += 1;
        }
        return out;
    }

    /// Get the number of elements currently in the chunk.
    pub fn len(): usize {
        return _.right - _.left;
    }

    /// Get the maximum capacity of this chunk.
    pub fn capacity(): usize {
        return _.cap;
    }

    /// Test if the chunk is empty.
    pub fn isEmpty(): bool {
        return _.left == _.right;
    }

    /// Test if the chunk is at capacity.
    pub fn isFull(): bool {
        return _.len() == _.cap;
    }

    /// Return a read-only contiguous slice of all active elements.
    pub fn asSlice(): []const A {
        return _.data[_.left.._.right];
    }

    /// Return a mutable contiguous slice of all active elements.
    pub fn asMutSlice(*_): []A {
        return _.data[_.left.._.right];
    }

    /// Get a read-only pointer to the element at logical `index`, or `null` if out of bounds.
    pub fn get(*_, index: usize): (*const A)? {
        if (index >= _.len()) {
            return null;
        }
        return &_.data[_.left + index];
    }

    /// Get a mutable pointer to the element at logical `index`, or `null` if out of bounds.
    pub fn getMut(*_, index: usize): (*A)? {
        if (index >= _.len()) {
            return null;
        }
        return &_.data[_.left + index];
    }

    /// Get the element at logical `index` by value, or return `IndexOutOfBounds`.
    pub fn at(index: usize): !A {
        if (index >= _.len()) {
            return SizedChunksError.IndexOutOfBounds;
        }
        return _.data[_.left + index];
    }

    /// Get a read-only pointer to the first element, or `null` if empty.
    pub fn first(*_): (*const A)? {
        if (_.isEmpty()) return null;
        return &_.data[_.left];
    }

    /// Get a mutable pointer to the first element, or `null` if empty.
    pub fn firstMut(*_): (*A)? {
        if (_.isEmpty()) return null;
        return &_.data[_.left];
    }

    /// Get a read-only pointer to the last element, or `null` if empty.
    pub fn last(*_): (*const A)? {
        if (_.isEmpty()) return null;
        return &_.data[_.right - 1];
    }

    /// Get a mutable pointer to the last element, or `null` if empty.
    pub fn lastMut(*_): (*A)? {
        if (_.isEmpty()) return null;
        return &_.data[_.right - 1];
    }

    /// Internal helper: shift active elements in `[src_from, src_from + count)` to `dst_from`
    /// safely handling overlapping ranges.
    fn shiftRange(*_, src_from: usize, dst_from: usize, count: usize) {
        if (count == 0 || src_from == dst_from) return;
        if (dst_from < src_from) {
            let i: usize = 0;
            while (i < count) {
                _.data[dst_from + i] = _.data[src_from + i];
                i += 1;
            }
        } else {
            let i: usize = count;
            while (i > 0) {
                i -= 1;
                _.data[dst_from + i] = _.data[src_from + i];
            }
        }
    }

    /// Push a value to the front of the chunk.
    ///
    /// Runs in O(1) when space is available at the front, or O(n) if elements must be shifted right.
    /// Returns `CapacityExceeded` if the chunk is full.
    pub fn pushFront(*_, value: A): !void {
        if (_.isFull()) {
            return SizedChunksError.CapacityExceeded;
        }
        if (_.isEmpty()) {
            _.left = _.cap;
            _.right = _.cap;
        } else if (_.left == 0) {
            const count = _.len();
            const new_left = _.cap - count;
            _.shiftRange(0, new_left, count);
            _.left = new_left;
            _.right = _.cap;
        }
        _.left -= 1;
        _.data[_.left] = value;
    }

    /// Push a value to the back of the chunk.
    ///
    /// Runs in O(1) when space is available at the back, or O(n) if elements must be shifted left.
    /// Returns `CapacityExceeded` if the chunk is full.
    pub fn pushBack(*_, value: A): !void {
        if (_.isFull()) {
            return SizedChunksError.CapacityExceeded;
        }
        if (_.isEmpty()) {
            _.left = 0;
            _.right = 0;
        } else if (_.right == _.cap) {
            const count = _.len();
            _.shiftRange(_.left, 0, count);
            _.left = 0;
            _.right = count;
        }
        _.data[_.right] = value;
        _.right += 1;
    }

    /// Pop a value from the front of the chunk, or return `null` if empty.
    pub fn popFront(*_): A? {
        if (_.isEmpty()) {
            return null;
        }
        const val = _.data[_.left];
        _.left += 1;
        return val;
    }

    /// Pop a value from the back of the chunk, or return `null` if empty.
    pub fn popBack(*_): A? {
        if (_.isEmpty()) {
            return null;
        }
        _.right -= 1;
        return _.data[_.right];
    }

    /// Discard everything up to (but not including) `index`.
    pub fn dropLeft(*_, index: usize): !void {
        if (index > _.len()) {
            return SizedChunksError.IndexOutOfBounds;
        }
        _.left += index;
    }

    /// Discard everything from `index` onwards.
    pub fn dropRight(*_, index: usize): !void {
        if (index > _.len()) {
            return SizedChunksError.IndexOutOfBounds;
        }
        _.right = _.left + index;
    }

    /// Split the chunk into two at `index`.
    ///
    /// Returns a newly constructed chunk containing `[index, len)`, leaving `[0, index)` in `self`.
    pub fn splitOff(*_, index: usize): !Chunk<A> {
        if (index > _.len()) {
            return SizedChunksError.IndexOutOfBounds;
        }
        const right_len = _.len() - index;
        let out = try Chunk<A>.withCapacity(_.cap);
        let i: usize = 0;
        while (i < right_len) {
            out.data[i] = _.data[_.left + index + i];
            i += 1;
        }
        out.left = 0;
        out.right = right_len;
        _.right = _.left + index;
        return out;
    }

    /// Remove all items from `other` and push them onto the back of `self`.
    /// Returns `CapacityExceeded` if `self.len() + other.len() > self.cap`.
    pub fn append(*_, other: *Chunk<A>): !void {
        const self_len = _.len();
        const other_len = other.len();
        if (self_len + other_len > _.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        if (other_len == 0) {
            return;
        }
        if (_.right + other_len > _.cap) {
            _.shiftRange(_.left, 0, self_len);
            _.left = 0;
            _.right = self_len;
        }
        let i: usize = 0;
        while (i < other_len) {
            _.data[_.right + i] = other.data[other.left + i];
            i += 1;
        }
        _.right += other_len;
        other.left = 0;
        other.right = 0;
    }

    /// Remove `count` items from the front of `other` and push them onto the back of `self`.
    pub fn drainFromFront(*_, other: *Chunk<A>, count: usize): !void {
        const self_len = _.len();
        if (self_len + count > _.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        if (count > other.len()) {
            return SizedChunksError.InsufficientElements;
        }
        if (count == 0) return;
        if (_.right + count > _.cap) {
            _.shiftRange(_.left, 0, self_len);
            _.left = 0;
            _.right = self_len;
        }
        let i: usize = 0;
        while (i < count) {
            _.data[_.right + i] = other.data[other.left + i];
            i += 1;
        }
        _.right += count;
        other.left += count;
    }

    /// Remove `count` items from the back of `other` and push them onto the front of `self`.
    pub fn drainFromBack(*_, other: *Chunk<A>, count: usize): !void {
        const self_len = _.len();
        if (self_len + count > _.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        if (count > other.len()) {
            return SizedChunksError.InsufficientElements;
        }
        if (count == 0) return;
        if (_.left < count) {
            const new_left = _.cap - self_len;
            _.shiftRange(_.left, new_left, self_len);
            _.left = new_left;
            _.right = _.cap;
        }
        const other_start = other.right - count;
        const dst_start = _.left - count;
        let i: usize = 0;
        while (i < count) {
            _.data[dst_start + i] = other.data[other_start + i];
            i += 1;
        }
        _.left = dst_start;
        other.right = other_start;
    }

    /// Replace the value at `index` and return the previous value.
    pub fn set(*_, index: usize, value: A): !A {
        if (index >= _.len()) {
            return SizedChunksError.IndexOutOfBounds;
        }
        const pos = _.left + index;
        const old = _.data[pos];
        _.data[pos] = value;
        return old;
    }

    /// Insert a new value at `index`, shifting the shorter side when possible.
    pub fn insert(*_, index: usize, value: A): !void {
        if (_.isFull()) {
            return SizedChunksError.CapacityExceeded;
        }
        const cur_len = _.len();
        if (index > cur_len) {
            return SizedChunksError.IndexOutOfBounds;
        }
        if (index == 0) {
            try _.pushFront(value);
            return;
        }
        if (index == cur_len) {
            try _.pushBack(value);
            return;
        }

        const real_index = _.left + index;
        const left_size = index;
        const right_size = cur_len - index;
        if (_.right == _.cap || (_.left > 0 && left_size < right_size)) {
            _.shiftRange(_.left, _.left - 1, left_size);
            _.data[real_index - 1] = value;
            _.left -= 1;
        } else {
            _.shiftRange(real_index, real_index + 1, right_size);
            _.data[real_index] = value;
            _.right += 1;
        }
    }

    /// Insert a value in sorted order using a caller-supplied comparison function.
    /// `cmp_fn(a, b)` returns `Ordering.Less`, `Ordering.Equal`, or `Ordering.Greater`.
    pub fn insertOrdered(*_, value: A, cmp_fn: fn(A, A): Ordering): !void {
        if (_.isFull()) {
            return SizedChunksError.CapacityExceeded;
        }
        const pos = _.binarySearchPos(value, cmp_fn);
        try _.insert(pos, value);
    }

    /// Binary search for the insertion index of `value` in a sorted chunk.
    pub fn binarySearchPos(value: A, cmp_fn: fn(A, A): Ordering): usize {
        let low: usize = 0;
        let high: usize = _.len();
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ord = cmp_fn(_.data[_.left + mid], value);
            if (ord == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        return low;
    }

    /// Insert all elements from `items` at `index`.
    pub fn insertFromSlice(*_, index: usize, items: []const A): !void {
        const cur_len = _.len();
        if (index > cur_len) {
            return SizedChunksError.IndexOutOfBounds;
        }
        if (cur_len + items.len > _.cap) {
            return SizedChunksError.CapacityExceeded;
        }
        if (items.len == 0) return;

        // Shift everything left to 0 if needed to guarantee room on the right
        if (_.right + items.len > _.cap) {
            _.shiftRange(_.left, 0, cur_len);
            _.left = 0;
            _.right = cur_len;
        }

        const insert_pos = _.left + index;
        const tail_len = cur_len - index;
        _.shiftRange(insert_pos, insert_pos + items.len, tail_len);

        let i: usize = 0;
        while (i < items.len) {
            _.data[insert_pos + i] = items[i];
            i += 1;
        }
        _.right += items.len;
    }

    /// Remove and return the value at `index`, shifting the shorter side to close the gap.
    pub fn remove(*_, index: usize): !A {
        const cur_len = _.len();
        if (index >= cur_len) {
            return SizedChunksError.IndexOutOfBounds;
        }
        if (index == 0) {
            return _.popFront() ?? SizedChunksError.IndexOutOfBounds;
        }
        if (index == cur_len - 1) {
            return _.popBack() ?? SizedChunksError.IndexOutOfBounds;
        }

        const real_index = _.left + index;
        const value = _.data[real_index];
        const left_size = index;
        const right_size = cur_len - index - 1;
        if (left_size < right_size) {
            _.shiftRange(_.left, _.left + 1, left_size);
            _.left += 1;
        } else {
            _.shiftRange(real_index + 1, real_index, right_size);
            _.right -= 1;
        }
        return value;
    }

    /// Discard all elements in the chunk.
    pub fn clear(*_) {
        _.left = 0;
        _.right = 0;
    }

    /// Extend the back of the chunk from a slice.
    pub fn extendFromSlice(*_, items: []const A): !void {
        let i: usize = 0;
        while (i < items.len) {
            try _.pushBack(items[i]);
            i += 1;
        }
    }

    /// Reverse the active elements of the chunk in place.
    pub fn reverse(*_) {
        let s = _.asMutSlice();
        if (s.len <= 1) return;
        let i: usize = 0;
        let j: usize = s.len - 1;
        while (i < j) {
            const tmp = s[i];
            s[i] = s[j];
            s[j] = tmp;
            i += 1;
            j -= 1;
        }
    }

    /// Swap the elements at logical indices `a` and `b`.
    pub fn swap(*_, a: usize, b: usize): !void {
        const cur_len = _.len();
        if (a >= cur_len || b >= cur_len) return SizedChunksError.IndexOutOfBounds;
        if (a == b) return;
        const pa = _.left + a;
        const pb = _.left + b;
        const tmp = _.data[pa];
        _.data[pa] = _.data[pb];
        _.data[pb] = tmp;
    }

    /// Test whether any element in the chunk matches `target` according to `eq_fn`.
    pub fn containsWith(target: A, eq_fn: fn(A, A): bool): bool {
        let i: usize = _.left;
        while (i < _.right) {
            if (eq_fn(_.data[i], target)) return true;
            i += 1;
        }
        return false;
    }

    /// Find the first logical index matching `pred`, or `null` if none match.
    pub fn positionWith(pred: fn(A): bool): usize? {
        let i: usize = 0;
        const cur_len = _.len();
        while (i < cur_len) {
            if (pred(_.data[_.left + i])) return i;
            i += 1;
        }
        return null;
    }

    /// Find the last logical index matching `pred`, or `null` if none match.
    pub fn rpositionWith(pred: fn(A): bool): usize? {
        let i: usize = _.len();
        while (i > 0) {
            i -= 1;
            if (pred(_.data[_.left + i])) return i;
        }
        return null;
    }

    /// Retain only elements for which `pred(elem)` returns `true`, preserving order.
    pub fn retain(*_, pred: fn(A): bool) {
        let write_pos: usize = _.left;
        let read_pos: usize = _.left;
        while (read_pos < _.right) {
            const val = _.data[read_pos];
            if (pred(val)) {
                _.data[write_pos] = val;
                write_pos += 1;
            }
            read_pos += 1;
        }
        _.right = write_pos;
    }

    /// Create a consuming double-ended iterator over a copy of this chunk.
    pub fn intoIter(): ChunkIter<A> {
        return ChunkIter<A> {
            chunk: _.clone(),
        };
    }

    /// Create a draining double-ended iterator that removes elements from this chunk.
    pub fn drain(*_): ChunkDrain<A> {
        return ChunkDrain<A> {
            chunk: _,
        };
    }

    /// Create a borrowed read-only double-ended iterator over elements.
    pub fn iter(): ChunkSliceIter<A> {
        return ChunkSliceIter<A> {
            slice: _.asSlice(),
            front: 0,
            back: _.len(),
        };
    }

    /// Create a borrowed mutable double-ended iterator over elements.
    pub fn iterMut(*_): ChunkSliceIterMut<A> {
        return ChunkSliceIterMut<A> {
            slice: _.asMutSlice(),
            front: 0,
            back: _.len(),
        };
    }

    /// Compare two chunks for element-wise equality using a custom equality predicate.
    pub fn eqlWith(other: *const Chunk<A>, eq_fn: fn(A, A): bool): bool {
        const a = _.asSlice();
        const b = other.asSlice();
        if (a.len != b.len) return false;
        let i: usize = 0;
        while (i < a.len) {
            if (!eq_fn(a[i], b[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Compare two chunks lexicographically using a custom comparator.
    pub fn cmpWith(other: *const Chunk<A>, cmp_fn: fn(A, A): Ordering): Ordering {
        const a = _.asSlice();
        const b = other.asSlice();
        const min_len: usize = if (a.len < b.len) a.len else b.len;
        let i: usize = 0;
        while (i < min_len) {
            const ord = cmp_fn(a[i], b[i]);
            if (ord != Ordering.Equal) return ord;
            i += 1;
        }
        if (a.len < b.len) return Ordering.Less;
        if (a.len > b.len) return Ordering.Greater;
        return Ordering.Equal;
    }
}

/// A consuming double-ended iterator over the elements of a `Chunk<A>`.
pub struct ChunkIter<A> {
    pub chunk: Chunk<A>,

    /// Yield the next element from the front, or `null` if exhausted.
    pub fn next(*_): A? {
        return _.chunk.popFront();
    }

    /// Yield the next element from the back, or `null` if exhausted.
    pub fn nextBack(*_): A? {
        return _.chunk.popBack();
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.chunk.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.chunk.len());
    }
}

/// A draining double-ended iterator over the elements of a `Chunk<A>`.
pub struct ChunkDrain<A> {
    pub chunk: *Chunk<A>,

    /// Remove and yield the next element from the front, or `null` if exhausted.
    pub fn next(*_): A? {
        return _.chunk.popFront();
    }

    /// Remove and yield the next element from the back, or `null` if exhausted.
    pub fn nextBack(*_): A? {
        return _.chunk.popBack();
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.chunk.len();
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.chunk.len());
    }

    /// Finish draining by clearing any remaining elements from the underlying chunk.
    pub fn finish(*_) {
        _.chunk.clear();
    }
}

/// Borrowed read-only double-ended iterator over a `Chunk<A>`.
pub struct ChunkSliceIter<A> {
    pub slice: []const A,
    pub front: usize,
    pub back: usize,

    /// Yield a pointer to the next element from the front, or `null` if exhausted.
    pub fn next(*_): (*const A)? {
        if (_.front >= _.back) return null;
        const ptr = &_.slice[_.front];
        _.front += 1;
        return ptr;
    }

    /// Yield a pointer to the next element from the back, or `null` if exhausted.
    pub fn nextBack(*_): (*const A)? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return &_.slice[_.back];
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

/// Borrowed mutable double-ended iterator over a `Chunk<A>`.
pub struct ChunkSliceIterMut<A> {
    pub slice: []A,
    pub front: usize,
    pub back: usize,

    /// Yield a mutable pointer to the next element from the front, or `null` if exhausted.
    pub fn next(*_): (*A)? {
        if (_.front >= _.back) return null;
        const ptr = &_.slice[_.front];
        _.front += 1;
        return ptr;
    }

    /// Yield a mutable pointer to the next element from the back, or `null` if exhausted.
    pub fn nextBack(*_): (*A)? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return &_.slice[_.back];
    }

    /// Return the exact remaining number of elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return the exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}
