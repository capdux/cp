// packages/sized-chunks/src/ring_buffer_slice.cp
// Slice views (`RingBufferSlice<A>`, `RingBufferSliceMut<A>`) into a `RingBuffer<A>`.
// Ported 1:1 from `sized-chunks/src/ring_buffer/slice.rs`.
const std = @import("std");
import { SizedChunksError, SizeHint, Ordering, RangeBounds } from "./common.cp";
import { RawIndex, IndexIter } from "./ring_buffer_index.cp";

/// Pair of read-only slices returned by `RingBufferSlice.splitAt()`.
pub struct SplitSlicePair<A> {
    pub left: RingBufferSlice<A>,
    pub right: RingBufferSlice<A>,
}

/// Pair of mutable slices returned by `RingBufferSliceMut.splitAtMut()`.
pub struct SplitSliceMutPair<A> {
    pub left: RingBufferSliceMut<A>,
    pub right: RingBufferSliceMut<A>,
}

/// Pair of contiguous backing slices `(head, tail)` representing a wrapped ring buffer view.
pub struct ContiguousParts<A> {
    pub first: []const A,
    pub second: []const A,
}

/// Pair of mutable contiguous backing slices `(head, tail)` representing a wrapped ring buffer view.
pub struct ContiguousPartsMut<A> {
    pub first: []A,
    pub second: []A,
}

/// Result of `RingBufferSlice.splitFirst()`.
pub struct SplitFirstResult<A> {
    pub head: *const A,
    pub tail: RingBufferSlice<A>,
}

/// Result of `RingBufferSlice.splitLast()`.
pub struct SplitLastResult<A> {
    pub last: *const A,
    pub init: RingBufferSlice<A>,
}

/// Result of `RingBufferSliceMut.splitFirstMut()`.
pub struct SplitFirstMutResult<A> {
    pub head: *A,
    pub tail: RingBufferSliceMut<A>,
}

/// Result of `RingBufferSliceMut.splitLastMut()`.
pub struct SplitLastMutResult<A> {
    pub last: *A,
    pub init: RingBufferSliceMut<A>,
}

/// A read-only slice view into a `RingBuffer<A>`.
///
/// Mirrors Rust `sized_chunks::ring_buffer::Slice<'a, A, N>`.
pub struct RingBufferSlice<A> {
    pub buffer: []const A,
    pub origin: RawIndex,
    pub length: usize,

    /// Clone this slice view.
    pub fn clone(): RingBufferSlice<A> {
        return RingBufferSlice<A> {
            buffer: _.buffer,
            origin: _.origin.clone(),
            length: _.length,
        };
    }

    /// Return the number of elements in the slice.
    pub fn len(): usize {
        return _.length;
    }

    /// Return true if the slice contains no elements.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Return a read-only pointer to the first element, or `null` if empty.
    pub fn first(*_): (*const A)? {
        if (_.length == 0) return null;
        return &_.buffer[_.origin.toUsize()];
    }

    /// Return a read-only pointer to the last element, or `null` if empty.
    pub fn last(*_): (*const A)? {
        if (_.length == 0) return null;
        return &_.buffer[_.origin.add(_.length - 1).toUsize()];
    }

    /// Return a read-only pointer to the element at `index`, or `null` if out of bounds.
    pub fn get(*_, index: usize): (*const A)? {
        if (index >= _.length) return null;
        return &_.buffer[_.origin.add(index).toUsize()];
    }

    /// Return the element at `index` by value, or `IndexOutOfBounds`.
    pub fn at(index: usize): !A {
        if (index >= _.length) return SizedChunksError.IndexOutOfBounds;
        return _.buffer[_.origin.add(index).toUsize()];
    }

    /// Return the first element and the remaining slice, or `null` if empty.
    pub fn splitFirst(*_): SplitFirstResult<A>? {
        if (_.length == 0) return null;
        return SplitFirstResult<A> {
            head: &_.buffer[_.origin.toUsize()],
            tail: RingBufferSlice<A> {
                buffer: _.buffer,
                origin: _.origin.add(1),
                length: _.length - 1,
            },
        };
    }

    /// Return the last element and all preceding elements, or `null` if empty.
    pub fn splitLast(*_): SplitLastResult<A>? {
        if (_.length == 0) return null;
        return SplitLastResult<A> {
            last: &_.buffer[_.origin.add(_.length - 1).toUsize()],
            init: RingBufferSlice<A> {
                buffer: _.buffer,
                origin: _.origin.clone(),
                length: _.length - 1,
            },
        };
    }

    /// Divide one slice into two at `mid`, returning `[0..mid)` and `[mid..len)`.
    pub fn splitAt(mid: usize): !SplitSlicePair<A> {
        if (mid > _.length) return SizedChunksError.IndexOutOfBounds;
        return SplitSlicePair<A> {
            left: RingBufferSlice<A> {
                buffer: _.buffer,
                origin: _.origin.clone(),
                length: mid,
            },
            right: RingBufferSlice<A> {
                buffer: _.buffer,
                origin: _.origin.add(mid),
                length: _.length - mid,
            },
        };
    }

    /// Return a sub-slice view for the given range bounds.
    pub fn slice(bounds: RangeBounds): !RingBufferSlice<A> {
        const r = try bounds.resolve(_.length);
        return RingBufferSlice<A> {
            buffer: _.buffer,
            origin: _.origin.add(r.start),
            length: r.len(),
        };
    }

    /// Expose the slice as at most two contiguous slices `(first, second)`.
    pub fn asSlices(): ContiguousParts<A> {
        const start = _.origin.toUsize();
        const cap = _.buffer.len;
        if (start + _.length <= cap) {
            return ContiguousParts<A> {
                first: _.buffer[start..(start + _.length)],
                second: _.buffer[0..0],
            };
        }
        const first_len = cap - start;
        const second_len = _.length - first_len;
        return ContiguousParts<A> {
            first: _.buffer[start..cap],
            second: _.buffer[0..second_len],
        };
    }

    /// Copy all elements of this ring buffer slice into `dst` (which must have `dst.len == self.len()`).
    pub fn copyToSlice(dst: []A): !void {
        if (dst.len != _.length) return SizedChunksError.InvalidRange;
        let i: usize = 0;
        while (i < _.length) {
            dst[i] = _.buffer[_.origin.add(i).toUsize()];
            i += 1;
        }
    }

    /// Return a read-only double-ended iterator over elements in this slice.
    pub fn iter(): RingBufferSliceIter<A> {
        return RingBufferSliceIter<A> {
            buffer: _.buffer,
            indices: IndexIter.new(_.length, _.origin.clone(), _.origin.add(_.length)),
        };
    }

    /// Compare two slices for element-wise equality using `eq_fn`.
    pub fn eqlWith(other: RingBufferSlice<A>, eq_fn: fn(A, A): bool): bool {
        if (_.length != other.length) return false;
        let i: usize = 0;
        while (i < _.length) {
            const a = _.buffer[_.origin.add(i).toUsize()];
            const b = other.buffer[other.origin.add(i).toUsize()];
            if (!eq_fn(a, b)) return false;
            i += 1;
        }
        return true;
    }

    /// Compare two slices lexicographically using `cmp_fn`.
    pub fn cmpWith(other: RingBufferSlice<A>, cmp_fn: fn(A, A): Ordering): Ordering {
        const min_len: usize = if (_.length < other.length) _.length else other.length;
        let i: usize = 0;
        while (i < min_len) {
            const a = _.buffer[_.origin.add(i).toUsize()];
            const b = other.buffer[other.origin.add(i).toUsize()];
            const ord = cmp_fn(a, b);
            if (ord != Ordering.Equal) return ord;
            i += 1;
        }
        if (_.length < other.length) return Ordering.Less;
        if (_.length > other.length) return Ordering.Greater;
        return Ordering.Equal;
    }
}

/// A mutable slice view into a `RingBuffer<A>`.
///
/// Mirrors Rust `sized_chunks::ring_buffer::SliceMut<'a, A, N>`.
pub struct RingBufferSliceMut<A> {
    pub buffer: []A,
    pub origin: RawIndex,
    pub length: usize,

    /// Downgrade this mutable slice view to a read-only `RingBufferSlice<A>`.
    pub fn asReadOnly(): RingBufferSlice<A> {
        return RingBufferSlice<A> {
            buffer: _.buffer,
            origin: _.origin.clone(),
            length: _.length,
        };
    }

    /// Return the number of elements in the slice.
    pub fn len(): usize {
        return _.length;
    }

    /// Return true if the slice contains no elements.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Return a read-only pointer to the first element, or `null` if empty.
    pub fn first(*_): (*const A)? {
        if (_.length == 0) return null;
        return &_.buffer[_.origin.toUsize()];
    }

    /// Return a mutable pointer to the first element, or `null` if empty.
    pub fn firstMut(*_): (*A)? {
        if (_.length == 0) return null;
        return &_.buffer[_.origin.toUsize()];
    }

    /// Return a read-only pointer to the last element, or `null` if empty.
    pub fn last(*_): (*const A)? {
        if (_.length == 0) return null;
        return &_.buffer[_.origin.add(_.length - 1).toUsize()];
    }

    /// Return a mutable pointer to the last element, or `null` if empty.
    pub fn lastMut(*_): (*A)? {
        if (_.length == 0) return null;
        return &_.buffer[_.origin.add(_.length - 1).toUsize()];
    }

    /// Return a read-only pointer to the element at `index`, or `null` if out of bounds.
    pub fn get(*_, index: usize): (*const A)? {
        if (index >= _.length) return null;
        return &_.buffer[_.origin.add(index).toUsize()];
    }

    /// Return a mutable pointer to the element at `index`, or `null` if out of bounds.
    pub fn getMut(*_, index: usize): (*A)? {
        if (index >= _.length) return null;
        return &_.buffer[_.origin.add(index).toUsize()];
    }

    /// Replace the value at `index` and return the previous value.
    pub fn set(*_, index: usize, value: A): !A {
        if (index >= _.length) return SizedChunksError.IndexOutOfBounds;
        const pos = _.origin.add(index).toUsize();
        const old = _.buffer[pos];
        _.buffer[pos] = value;
        return old;
    }

    /// Split into a mutable pointer to the first element and the remaining mutable slice.
    pub fn splitFirstMut(*_): SplitFirstMutResult<A>? {
        if (_.length == 0) return null;
        return SplitFirstMutResult<A> {
            head: &_.buffer[_.origin.toUsize()],
            tail: RingBufferSliceMut<A> {
                buffer: _.buffer,
                origin: _.origin.add(1),
                length: _.length - 1,
            },
        };
    }

    /// Split into a mutable pointer to the last element and all preceding elements.
    pub fn splitLastMut(*_): SplitLastMutResult<A>? {
        if (_.length == 0) return null;
        return SplitLastMutResult<A> {
            last: &_.buffer[_.origin.add(_.length - 1).toUsize()],
            init: RingBufferSliceMut<A> {
                buffer: _.buffer,
                origin: _.origin.clone(),
                length: _.length - 1,
            },
        };
    }

    /// Divide one mutable slice into two at `mid`.
    pub fn splitAtMut(*_, mid: usize): !SplitSliceMutPair<A> {
        if (mid > _.length) return SizedChunksError.IndexOutOfBounds;
        return SplitSliceMutPair<A> {
            left: RingBufferSliceMut<A> {
                buffer: _.buffer,
                origin: _.origin.clone(),
                length: mid,
            },
            right: RingBufferSliceMut<A> {
                buffer: _.buffer,
                origin: _.origin.add(mid),
                length: _.length - mid,
            },
        };
    }

    /// Return a mutable sub-slice view for the given range bounds.
    pub fn sliceMut(*_, bounds: RangeBounds): !RingBufferSliceMut<A> {
        const r = try bounds.resolve(_.length);
        return RingBufferSliceMut<A> {
            buffer: _.buffer,
            origin: _.origin.add(r.start),
            length: r.len(),
        };
    }

    /// Expose the mutable slice as at most two contiguous mutable slices `(first, second)`.
    pub fn asMutSlices(*_): ContiguousPartsMut<A> {
        const start = _.origin.toUsize();
        const cap = _.buffer.len;
        if (start + _.length <= cap) {
            return ContiguousPartsMut<A> {
                first: _.buffer[start..(start + _.length)],
                second: _.buffer[0..0],
            };
        }
        const first_len = cap - start;
        const second_len = _.length - first_len;
        return ContiguousPartsMut<A> {
            first: _.buffer[start..cap],
            second: _.buffer[0..second_len],
        };
    }

    /// Swap two elements in this slice at logical indices `a` and `b`.
    pub fn swap(*_, a: usize, b: usize): !void {
        if (a >= _.length || b >= _.length) return SizedChunksError.IndexOutOfBounds;
        if (a == b) return;
        const pa = _.origin.add(a).toUsize();
        const pb = _.origin.add(b).toUsize();
        const tmp = _.buffer[pa];
        _.buffer[pa] = _.buffer[pb];
        _.buffer[pb] = tmp;
    }

    /// Reverse the order of elements in this slice in place.
    pub fn reverse(*_) {
        if (_.length <= 1) return;
        let i: usize = 0;
        let j: usize = _.length - 1;
        while (i < j) {
            const pa = _.origin.add(i).toUsize();
            const pb = _.origin.add(j).toUsize();
            const tmp = _.buffer[pa];
            _.buffer[pa] = _.buffer[pb];
            _.buffer[pb] = tmp;
            i += 1;
            j -= 1;
        }
    }

    /// Rotate elements left by `mid` positions in place.
    pub fn rotateLeft(*_, mid: usize): !void {
        if (mid > _.length) return SizedChunksError.IndexOutOfBounds;
        if (mid == 0 || mid == _.length) return;
        _.reverseSubrange(0, mid);
        _.reverseSubrange(mid, _.length);
        _.reverseSubrange(0, _.length);
    }

    /// Rotate elements right by `k` positions in place.
    pub fn rotateRight(*_, k: usize): !void {
        if (k > _.length) return SizedChunksError.IndexOutOfBounds;
        if (k == 0 || k == _.length) return;
        try _.rotateLeft(_.length - k);
    }

    fn reverseSubrange(*_, start: usize, end: usize) {
        if (end <= start + 1) return;
        let i = start;
        let j = end - 1;
        while (i < j) {
            const pa = _.origin.add(i).toUsize();
            const pb = _.origin.add(j).toUsize();
            const tmp = _.buffer[pa];
            _.buffer[pa] = _.buffer[pb];
            _.buffer[pb] = tmp;
            i += 1;
            j -= 1;
        }
    }

    /// Copy elements from `src` into this mutable slice (lengths must match).
    pub fn copyFromSlice(*_, src: []const A): !void {
        if (src.len != _.length) return SizedChunksError.InvalidRange;
        let i: usize = 0;
        while (i < _.length) {
            _.buffer[_.origin.add(i).toUsize()] = src[i];
            i += 1;
        }
    }

    /// Return a mutable double-ended iterator over elements in this slice.
    pub fn iterMut(*_): RingBufferSliceIterMut<A> {
        return RingBufferSliceIterMut<A> {
            buffer: _.buffer,
            indices: IndexIter.new(_.length, _.origin.clone(), _.origin.add(_.length)),
        };
    }
}

/// Borrowed read-only double-ended iterator over a `RingBufferSlice<A>`.
pub struct RingBufferSliceIter<A> {
    pub buffer: []const A,
    pub indices: IndexIter,

    /// Yield a read-only pointer to the next element from the front.
    pub fn next(*_): (*const A)? {
        if (idx := _.indices.next()) {
            return &_.buffer[idx.toUsize()];
        }
        return null;
    }

    /// Yield a read-only pointer to the next element from the back.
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

/// Borrowed mutable double-ended iterator over a `RingBufferSliceMut<A>`.
pub struct RingBufferSliceIterMut<A> {
    pub buffer: []A,
    pub indices: IndexIter,

    /// Yield a mutable pointer to the next element from the front.
    pub fn next(*_): (*A)? {
        if (idx := _.indices.next()) {
            return &_.buffer[idx.toUsize()];
        }
        return null;
    }

    /// Yield a mutable pointer to the next element from the back.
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
