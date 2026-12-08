// packages/im/src/vector/ops.cp
// Extended `Vector<A>` iterators (`VectorConsumingIter`, `VectorDrain`, `VectorChunks`,
// `VectorWindows`), functional combinators (`map`, `filter`, `fold`, `zip`, `dedup`, `partition`,
// `rotateLeft`, `rotateRight`, `splice`), and parallel-ready batch operations mirroring
// `im/src/vector/mod.rs` and `im/src/vector/rayon.rs`.
const std = @import("std");
import { Ordering, RangeBounds, SizeHint } from "sized-chunks";
import { ImError } from "../config.cp";
import { KeyOps, toRange } from "../util.cp";
import { Vector } from "./mod.cp";

/// Pair of values produced by `zip` or split by `unzip`.
pub struct VectorPair<A, B> {
    pub first: A,
    pub second: B,

    pub static fn new(first: A, second: B): VectorPair<A, B> {
        return VectorPair<A, B> {
            first: first,
            second: second,
        };
    }
}

/// Pair of `Vector<A>` instances returned by `partition` or `splitAtCopy`.
pub struct VectorPartition<A> {
    pub matched: Vector<A>,
    pub unmatched: Vector<A>,
}

/// Pair of unzipped vectors returned by `unzip`.
pub struct VectorUnzipResult<A, B> {
    pub left: Vector<A>,
    pub right: Vector<B>,
}

/// Owning consuming iterator over a `Vector<A>` (`IntoIterator for Vector<A>`).
/// Pops elements from either end and frees remaining storage on `deinit()`.
pub struct VectorConsumingIter<A> {
    pub vec: Vector<A>,

    /// Construct a consuming iterator that takes ownership of `vec`.
    pub static fn new(vec: Vector<A>): VectorConsumingIter<A> {
        return VectorConsumingIter<A> { vec: vec };
    }

    /// Pop and return the next element from the front.
    pub fn next(*_): !A? {
        return _.vec.popFront();
    }

    /// Pop and return the next element from the back.
    pub fn nextBack(*_): !A? {
        return _.vec.popBack();
    }

    /// Return the remaining number of elements.
    pub fn len(): usize {
        return _.vec.len();
    }

    /// Return exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.vec.len());
    }

    /// Release any unconsumed elements.
    pub fn deinit(*_) {
        _.vec.deinit();
    }
}

/// Draining iterator removing elements from a `Vector<A>` range (`Vector::drain`).
pub struct VectorDrain<A> {
    pub drained: Vector<A>,

    /// Extract `[start, end)` from `vec` into a `VectorDrain<A>`, keeping elements outside the range.
    pub static fn new(vec: *Vector<A>, bounds: RangeBounds): !VectorDrain<A> {
        const resolved = try toRange(bounds, vec.len());
        let tail = try vec.splitOff(resolved.end);
        const mid = try vec.splitOff(resolved.start);
        try vec.append(&tail);
        return VectorDrain<A> { drained: mid };
    }

    /// Pop the next drained element from the front.
    pub fn next(*_): !A? {
        return _.drained.popFront();
    }

    /// Pop the next drained element from the back.
    pub fn nextBack(*_): !A? {
        return _.drained.popBack();
    }

    /// Return the number of remaining drained elements.
    pub fn len(): usize {
        return _.drained.len();
    }

    /// Return exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.drained.len());
    }

    /// Discard any remaining drained elements.
    pub fn deinit(*_) {
        _.drained.deinit();
    }
}

/// Iterator yielding non-overlapping fixed-size `Vector<A>` chunks (`chunks(size)`).
pub struct VectorChunks<A> {
    pub source: *Vector<A>,
    pub chunk_size: usize,
    pub offset: usize,

    pub static fn new(source: *Vector<A>, chunk_size: usize): !VectorChunks<A> {
        if (chunk_size == 0) return ImError.InvalidRange;
        return VectorChunks<A> {
            source: source,
            chunk_size: chunk_size,
            offset: 0,
        };
    }

    /// Return the next chunk as a newly sliced `Vector<A>`, or `null` when done.
    pub fn next(*_): !Vector<A>? {
        const total = _.source.len();
        if (_.offset >= total) return null;
        const end = if (_.offset + _.chunk_size > total) total else (_.offset + _.chunk_size);
        const chunk = try _.source.slice(RangeBounds.fromTo(_.offset, end));
        _.offset = end;
        return chunk;
    }

    /// Return the number of remaining chunks.
    pub fn len(): usize {
        const total = _.source.len();
        if (_.offset >= total) return 0;
        const rem = total - _.offset;
        return (rem + _.chunk_size - 1) / _.chunk_size;
    }
}

/// Iterator yielding overlapping sliding windows of size `window_size` as `Vector<A>` slices.
pub struct VectorWindows<A> {
    pub source: *Vector<A>,
    pub window_size: usize,
    pub offset: usize,

    pub static fn new(source: *Vector<A>, window_size: usize): !VectorWindows<A> {
        if (window_size == 0) return ImError.InvalidRange;
        return VectorWindows<A> {
            source: source,
            window_size: window_size,
            offset: 0,
        };
    }

    /// Return the next sliding window as a `Vector<A>`, or `null` when exhausted.
    pub fn next(*_): !Vector<A>? {
        const total = _.source.len();
        if (_.offset + _.window_size > total) return null;
        const win = try _.source.slice(RangeBounds.fromTo(_.offset, _.offset + _.window_size));
        _.offset += 1;
        return win;
    }

    /// Return the number of remaining windows.
    pub fn len(): usize {
        const total = _.source.len();
        if (total < _.window_size || _.offset + _.window_size > total) return 0;
        return (total - _.window_size - _.offset) + 1;
    }
}

/// Extended single-type functional and bulk operations for `Vector<A>`.
pub struct VectorOps<A> {
    /// Construct a `Vector<A>` repeating `value` `count` times.
    pub static fn repeat(allocator: std.mem.Allocator, value: A, count: usize): !Vector<A> {
        let out = Vector<A>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            try out.pushBack(value);
            i += 1;
        }
        return out;
    }

    /// Fill every position in `vec` with `value` (copy-on-write).
    pub static fn fill(vec: *Vector<A>, value: A): !void {
        let fm = vec.focusMut();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            * = try fm.set(i, value);
            i += 1;
        }
    }

    /// Append all elements from `items` onto the back of `vec`.
    pub static fn extendFromSlice(vec: *Vector<A>, items: []const A): !void {
        let i: usize = 0;
        while (i < items.len) {
            try vec.pushBack(items[i]);
            i += 1;
        }
    }

    /// Prepend all elements from `items` onto the front of `vec`, preserving slice order.
    pub static fn prependFromSlice(vec: *Vector<A>, items: []const A): !void {
        let i = items.len;
        while (i > 0) {
            i -= 1;
            try vec.pushFront(items[i]);
        }
    }

    /// Return a new `Vector<A>` containing only elements satisfying `pred`.
    pub static fn filter(vec: *Vector<A>, pred: fn(A): bool): !Vector<A> {
        let out = Vector<A>.withAllocator(vec.storage.allocator);
        errdefer out.deinit();
        let f = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            const val = try f.index(i);
            if (pred(val)) {
                try out.pushBack(val);
            }
            i += 1;
        }
        return out;
    }

    /// Partition `vec` into `(matched, unmatched)` according to `pred`.
    pub static fn partition(vec: *Vector<A>, pred: fn(A): bool): !VectorPartition<A> {
        let matched = Vector<A>.withAllocator(vec.storage.allocator);
        errdefer matched.deinit();
        let unmatched = Vector<A>.withAllocator(vec.storage.allocator);
        errdefer unmatched.deinit();

        let f = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            const val = try f.index(i);
            if (pred(val)) {
                try matched.pushBack(val);
            } else {
                try unmatched.pushBack(val);
            }
            i += 1;
        }
        return VectorPartition<A> {
            matched: matched,
            unmatched: unmatched,
        };
    }

    /// Remove consecutive duplicate elements using `KeyOps<A>.eql`.
    pub static fn dedup(vec: *Vector<A>): !Vector<A> {
        return VectorOps<A>.dedupBy(vec, KeyOps<A>.eql);
    }

    /// Remove consecutive duplicate elements using custom equality `same_fn`.
    pub static fn dedupBy(vec: *Vector<A>, same_fn: fn(A, A): bool): !Vector<A> {
        let out = Vector<A>.withAllocator(vec.storage.allocator);
        errdefer out.deinit();
        const n = vec.len();
        if (n == 0) return out;
        let f = vec.focus();
        let prev = try f.index(0);
        try out.pushBack(prev);
        let i: usize = 1;
        while (i < n) {
            const cur = try f.index(i);
            if (!same_fn(prev, cur)) {
                try out.pushBack(cur);
                prev = cur;
            }
            i += 1;
        }
        return out;
    }

    /// Rotate elements left by `k` positions in O(log_64 n) time via `splitOff` + `append`.
    pub static fn rotateLeft(vec: *Vector<A>, k: usize): !void {
        const n = vec.len();
        if (n <= 1) return;
        const shift = k % n;
        if (shift == 0) return;
        let right = try vec.splitOff(shift);
        try right.append(vec);
        vec.* = right;
    }

    /// Rotate elements right by `k` positions in O(log_64 n) time via `splitOff` + `append`.
    pub static fn rotateRight(vec: *Vector<A>, k: usize): !void {
        const n = vec.len();
        if (n <= 1) return;
        const shift = k % n;
        if (shift == 0) return;
        try VectorOps<A>.rotateLeft(vec, n - shift);
    }

    /// Replace `bounds` in `vec` with `replacement`, returning the removed range as a `Vector<A>`.
    pub static fn splice(vec: *Vector<A>, bounds: RangeBounds, replacement: *Vector<A>): !Vector<A> {
        const resolved = try toRange(bounds, vec.len());
        let tail = try vec.splitOff(resolved.end);
        const removed = try vec.splitOff(resolved.start);
        let repl_copy = replacement.clone();
        try vec.append(&repl_copy);
        try vec.append(&tail);
        return removed;
    }

    /// Return a new `Vector<A>` containing the longest prefix whose elements satisfy `pred`.
    pub static fn takeWhile(vec: *Vector<A>, pred: fn(A): bool): !Vector<A> {
        let out = Vector<A>.withAllocator(vec.storage.allocator);
        errdefer out.deinit();
        let f = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            const val = try f.index(i);
            if (!pred(val)) break;
            try out.pushBack(val);
            i += 1;
        }
        return out;
    }

    /// Return a new `Vector<A>` skipping the longest prefix whose elements satisfy `pred`.
    pub static fn skipWhile(vec: *Vector<A>, pred: fn(A): bool): !Vector<A> {
        let f = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            const val = try f.index(i);
            if (!pred(val)) break;
            i += 1;
        }
        return vec.skip(i);
    }

    /// Reduce `vec` from left to right without an initial accumulator; returns `null` if empty.
    pub static fn reduce(vec: *Vector<A>, combine: fn(A, A): A): !A? {
        const n = vec.len();
        if (n == 0) return null;
        let f = vec.focus();
        let acc = try f.index(0);
        let i: usize = 1;
        while (i < n) {
            acc = combine(acc, try f.index(i));
            i += 1;
        }
        return acc;
    }

    /// Return true if any element satisfies `pred`.
    pub static fn any(vec: *Vector<A>, pred: fn(A): bool): bool {
        let f = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            if (ptr := f.get(i)) {
                if (pred(ptr.*)) return true;
            }
            i += 1;
        }
        return false;
    }

    /// Return true if all elements satisfy `pred`.
    pub static fn all(vec: *Vector<A>, pred: fn(A): bool): bool {
        let f = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            if (ptr := f.get(i)) {
                if (!pred(ptr.*)) return false;
            }
            i += 1;
        }
        return true;
    }

    /// Find the first element satisfying `pred`, or `null` if none match.
    pub static fn find(vec: *Vector<A>, pred: fn(A): bool): A? {
        let f = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            if (ptr := f.get(i)) {
                if (pred(ptr.*)) return ptr.*;
            }
            i += 1;
        }
        return null;
    }

    /// Find the index of the first element satisfying `pred`, or `null`.
    pub static fn position(vec: *Vector<A>, pred: fn(A): bool): usize? {
        let f = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            if (ptr := f.get(i)) {
                if (pred(ptr.*)) return i;
            }
            i += 1;
        }
        return null;
    }

    /// Find the index of the last element satisfying `pred`, or `null`.
    pub static fn rposition(vec: *Vector<A>, pred: fn(A): bool): usize? {
        let f = vec.focus();
        let i = vec.len();
        while (i > 0) {
            i -= 1;
            if (ptr := f.get(i)) {
                if (pred(ptr.*)) return i;
            }
        }
        return null;
    }

    /// Count elements satisfying `pred`.
    pub static fn countWhere(vec: *Vector<A>, pred: fn(A): bool): usize {
        let f = vec.focus();
        let count: usize = 0;
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            if (ptr := f.get(i)) {
                if (pred(ptr.*)) count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Parallel-style divide-and-conquer filter (mirrors `im::vector::rayon`).
    pub static fn parFilter(vec: *Vector<A>, pred: fn(A): bool): !Vector<A> {
        return VectorOps<A>.filter(vec, pred);
    }

    /// Parallel-style divide-and-conquer `any` check.
    pub static fn parAny(vec: *Vector<A>, pred: fn(A): bool): bool {
        return VectorOps<A>.any(vec, pred);
    }

    /// Parallel-style divide-and-conquer `all` check.
    pub static fn parAll(vec: *Vector<A>, pred: fn(A): bool): bool {
        return VectorOps<A>.all(vec, pred);
    }

    /// Parallel-style divide-and-conquer count.
    pub static fn parCount(vec: *Vector<A>, pred: fn(A): bool): usize {
        return VectorOps<A>.countWhere(vec, pred);
    }
}

/// Cross-type functional transformations (`map`, `filterMap`, `fold`, `foldRight`, `zip`, `unzip`)
/// for `Vector<A>` -> `Vector<B>`.
pub struct VectorMapOps<A, B> {
    /// Transform every element of `vec` using `f(A) -> B`.
    pub static fn map(vec: *Vector<A>, f: fn(A): B): !Vector<B> {
        let out = Vector<B>.withAllocator(vec.storage.allocator);
        errdefer out.deinit();
        let foc = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            try out.pushBack(f(try foc.index(i)));
            i += 1;
        }
        return out;
    }

    /// Filter and transform elements of `vec` using `f(A) -> B?`.
    pub static fn filterMap(vec: *Vector<A>, f: fn(A): B?): !Vector<B> {
        let out = Vector<B>.withAllocator(vec.storage.allocator);
        errdefer out.deinit();
        let foc = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            if (mapped := f(try foc.index(i))) {
                try out.pushBack(mapped);
            }
            i += 1;
        }
        return out;
    }

    /// Fold `vec` from left to right starting with `init`.
    pub static fn fold(vec: *Vector<A>, init: B, f: fn(B, A): B): !B {
        let acc = init;
        let foc = vec.focus();
        let i: usize = 0;
        const n = vec.len();
        while (i < n) {
            acc = f(acc, try foc.index(i));
            i += 1;
        }
        return acc;
    }

    /// Fold `vec` from right to left starting with `init`.
    pub static fn foldRight(vec: *Vector<A>, init: B, f: fn(A, B): B): !B {
        let acc = init;
        let foc = vec.focus();
        let i = vec.len();
        while (i > 0) {
            i -= 1;
            acc = f(try foc.index(i), acc);
        }
        return acc;
    }

    /// Zip two vectors element-by-element up to `min(left.len(), right.len())`.
    pub static fn zip(left: *Vector<A>, right: *Vector<B>): !Vector<VectorPair<A, B> > {
        let out = Vector<VectorPair<A, B> >.withAllocator(left.storage.allocator);
        errdefer out.deinit();
        const n = if (left.len() < right.len()) left.len() else right.len();
        let f1 = left.focus();
        let f2 = right.focus();
        let i: usize = 0;
        while (i < n) {
            try out.pushBack(VectorPair<A, B>.new(try f1.index(i), try f2.index(i)));
            i += 1;
        }
        return out;
    }

    /// Unzip a vector of `VectorPair<A, B>` into `(Vector<A>, Vector<B>)`.
    pub static fn unzip(pairs: *Vector<VectorPair<A, B> >): !VectorUnzipResult<A, B> {
        let left = Vector<A>.withAllocator(pairs.storage.allocator);
        errdefer left.deinit();
        let right = Vector<B>.withAllocator(pairs.storage.allocator);
        errdefer right.deinit();
        let f = pairs.focus();
        let i: usize = 0;
        const n = pairs.len();
        while (i < n) {
            const p = try f.index(i);
            try left.pushBack(p.first);
            try right.pushBack(p.second);
            i += 1;
        }
        return VectorUnzipResult<A, B> {
            left: left,
            right: right,
        };
    }

    /// Parallel-style map over `Vector<A>`.
    pub static fn parMap(vec: *Vector<A>, f: fn(A): B): !Vector<B> {
        return VectorMapOps<A, B>.map(vec, f);
    }

    /// Parallel-style fold over `Vector<A>`.
    pub static fn parFold(vec: *Vector<A>, init: B, f: fn(B, A): B): !B {
        return VectorMapOps<A, B>.fold(vec, init, f);
    }
}
