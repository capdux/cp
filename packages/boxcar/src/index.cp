// Source: crates.io/boxcar@0.2.14 (https://github.com/ibraheemdev/boxcar, MIT) | Upstream LOC: 2297 -> CP LOC: 1867 (81.3%)
// A lock-free, concurrent, append-only vector with power-of-two bucketed storage.
const std = @import("std");
import * as loc_mod from "./location.cp";
import * as buckets_mod from "./buckets.cp";
import * as raw_mod from "./raw_vec.cp";
import * as loom_mod from "./loom.cp";
import * as ops_mod from "./ops.cp";

pub const AtomicUsize = loom_mod.AtomicUsize;
pub const AtomicBool = loom_mod.AtomicBool;
pub const AtomicPtr = loom_mod.AtomicPtr;
pub const spinLoopHint = loom_mod.spinLoopHint;

pub const VecStats = ops_mod.VecStats;
pub const RevIter = ops_mod.RevIter;
pub const BucketChunk = ops_mod.BucketChunk;
pub const BucketChunkIter = ops_mod.BucketChunkIter;
pub const collectStats = ops_mod.collectStats;
pub const contains = ops_mod.contains;
pub const positionOf = ops_mod.positionOf;
pub const findWhere = ops_mod.findWhere;
pub const fold = ops_mod.fold;
pub const forEach = ops_mod.forEach;
pub const binarySearch = ops_mod.binarySearch;
pub const pushBatch = ops_mod.pushBatch;

pub const SKIP_BUCKET = loc_mod.SKIP_BUCKET;
pub const SKIP = loc_mod.SKIP;
pub const USIZE_BITS = loc_mod.USIZE_BITS;
pub const DEFAULT_BUCKETS = loc_mod.DEFAULT_BUCKETS;
pub const bucketsForIndexBits = loc_mod.bucketsForIndexBits;
pub const bucketLen = loc_mod.bucketLen;
pub const entriesBeforeBucket = loc_mod.entriesBeforeBucket;
pub const maxCapacity = loc_mod.maxCapacity;
pub const maxIndex = loc_mod.maxIndex;
pub const BucketIndex = loc_mod.BucketIndex;
pub const Location = loc_mod.Location;
pub const Index = loc_mod.Index;

pub const AllocError = buckets_mod.AllocError;
pub const Buckets = buckets_mod.Buckets;
pub const BucketSlotRef = buckets_mod.BucketSlotRef;
pub const BucketSlotMut = buckets_mod.BucketSlotMut;
pub const BucketsIter = buckets_mod.BucketsIter;
pub const BucketsIterMut = buckets_mod.BucketsIterMut;

pub const Entry = raw_mod.Entry;
pub const IndexedRef = raw_mod.IndexedRef;
pub const IndexedMut = raw_mod.IndexedMut;
pub const RawVec = raw_mod.RawVec;
pub const RawIter = raw_mod.RawIter;
pub const RawIterMut = raw_mod.RawIterMut;

/// A lock-free, concurrent, append-only vector.
/// Elements are stored in power-of-two buckets (32, 64, 128, ...) so existing
/// element pointers remain valid forever across concurrent `push` operations.
pub fn Vec(comptime T: type) -> type {
    const RV = RawVec(T);
    const IterT = Iter(T);
    const IterMutT = IterMut(T);
    const ValuesT = ValuesIter(T);

    return struct {
        const Self = @This();
        raw: RV,

        /// Construct an empty `Vec(T)`.
        pub static fn init(alloc: std.mem.Allocator) -> Self {
            return Self {
                raw: RV.init(alloc),
            };
        }

        /// Alias for `init(alloc)` matching upstream `boxcar::Vec::new`.
        pub static fn new(alloc: std.mem.Allocator) -> Self {
            return Self.init(alloc);
        }

        /// Construct an empty `Vec(T)` preallocating buckets for at least `cap` elements.
        pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize) -> AllocError!Self {
            return Self {
                raw: try RV.withCapacity(alloc, cap),
            };
        }

        /// Snake-case alias matching upstream `boxcar::Vec::with_capacity`.
        pub static fn with_capacity(alloc: std.mem.Allocator, cap: usize) -> AllocError!Self {
            return Self.withCapacity(alloc, cap);
        }

        /// Construct a `Vec(T)` populated from an existing slice.
        pub static fn fromSlice(alloc: std.mem.Allocator, items: []const T) -> AllocError!Self {
            let v = try Self.withCapacity(alloc, items.len);
            errdefer v.deinit();
            for (item of items) {
                * = try v.push(item);
            }
            return v;
        }

        /// Construct a `Vec(T)` containing `n` copies of `elem` (matches `boxcar::vec![elem; n]`).
        pub static fn fromElem(alloc: std.mem.Allocator, elem: T, n: usize) -> AllocError!Self {
            let v = try Self.withCapacity(alloc, n);
            errdefer v.deinit();
            for (i of 0..n) {
                * = i;
                * = try v.push(elem);
            }
            return v;
        }

        /// Free all allocated buckets.
        pub fn deinit(*_) {
            _.raw.deinit();
        }

        /// Reserve capacity for at least `additional` more elements.
        pub fn reserve(*_, additional: usize) -> AllocError!void {
            try _.raw.reserve(additional);
        }

        /// Append `value` to the vector in a lock-free manner, returning its index.
        pub fn push(*_, value: T) -> AllocError!usize {
            return _.raw.push(value);
        }

        /// Append a value constructed by `f(ctx, index)` knowing its assigned index.
        pub fn pushWith(*_, ctx: anytype, comptime f: fn (@TypeOf(ctx), usize) -> T) -> AllocError!usize {
            return _.raw.pushWith(ctx, f);
        }

        /// Append all elements from `items` slice.
        pub fn extendFromSlice(*_, items: []const T) -> AllocError!void {
            try _.reserve(items.len);
            for (item of items) {
                * = try _.push(item);
            }
        }

        /// Returns the number of initialized elements in the vector.
        pub fn count() -> usize {
            return _.raw.count();
        }

        /// Alias for `count()`.
        pub fn len() -> usize {
            return _.raw.count();
        }

        /// Returns true if the vector contains no initialized elements.
        pub fn isEmpty() -> bool {
            return _.raw.isEmpty();
        }

        /// Snake-case alias matching upstream `Vec::is_empty`.
        pub fn is_empty() -> bool {
            return _.raw.isEmpty();
        }

        /// Returns the total allocated slot capacity across all allocated buckets.
        pub fn capacity() -> usize {
            return _.raw.capacity();
        }

        /// Returns a read-only pointer to the element at `index`, or `null` if uninitialized/OOB.
        pub fn get(index: usize) -> (*const T)? {
            return _.raw.get(index);
        }

        /// Returns a read-only pointer to the element at `index` without bounds/active checks.
        pub fn getUnchecked(index: usize) -> *const T {
            return _.raw.getUnchecked(index);
        }

        /// Returns a mutable pointer to the element at `index`, or `null` if uninitialized/OOB.
        pub fn getMut(*_, index: usize) -> (*T)? {
            return _.raw.getMut(index);
        }

        /// Returns a mutable pointer to the element at `index` without bounds/active checks.
        pub fn getUncheckedMut(*_, index: usize) -> *T {
            return _.raw.getUncheckedMut(index);
        }

        /// Indexing helper returning the value at `index`, panicking if not present.
        pub fn at(index: usize) -> T {
            if (p := _.get(index)) {
                return p.*;
            }
            @panic("boxcar.Vec.at: index out of bounds or uninitialized");
        }

        /// Returns a pointer to the first element (index 0), or `null`.
        pub fn first() -> (*const T)? {
            return _.get(0);
        }

        /// Returns a pointer to the element at `count() - 1`, or `null` if empty.
        pub fn last() -> (*const T)? {
            const c = _.count();
            if (c == 0) return null;
            return _.get(c - 1);
        }

        /// Clear all elements under exclusive access while retaining allocated buckets.
        pub fn clear(*_) {
            _.raw.clear();
        }

        /// Return an iterator over `(index, *const T)` pairs.
        pub fn iter(*_) -> IterT {
            return IterT.init(&_.raw);
        }

        /// Return a mutable iterator over `(index, *T)` pairs.
        pub fn iterMut(*_) -> IterMutT {
            return IterMutT.init(&_.raw);
        }

        /// Return an iterator yielding `*const T` values in index order.
        pub fn values(*_) -> ValuesT {
            return ValuesT.init(&_.raw);
        }

        /// Copy all active elements in index order into a newly allocated contiguous slice.
        pub fn toOwnedSlice(*_, alloc: std.mem.Allocator) -> AllocError![]T {
            const c = _.count();
            let out = unsafe { alloc.alloc(T, c) } catch return AllocError.OutOfMemory;
            let pos: usize = 0;
            let it = IterT.init(&_.raw);
            while (item := it.next()) {
                if (pos < out.len) {
                    out[pos] = item.value.*;
                    pos += 1;
                }
            }
            return out[0..pos];
        }

        /// Deep-clone this `Vec(T)` using `alloc`.
        pub fn clone(alloc: std.mem.Allocator) -> AllocError!Self {
            return Self {
                raw: try _.raw.clone(alloc),
            };
        }

        /// Return a reverse iterator over `(index, *const T)` pairs.
        pub fn revIter(*_) -> RevIter(T) {
            return RevIter(T).init(&_.raw);
        }

        /// Return an iterator over raw allocated bucket chunks.
        pub fn bucketChunks(*_) -> BucketChunkIter(T) {
            return BucketChunkIter(T).init(&_.raw);
        }

        /// Return diagnostic memory and load-factor statistics.
        pub fn stats() -> VecStats {
            return collectStats(T, &_.raw);
        }

        /// Check if the vector contains `needle`.
        pub fn containsValue(needle: T) -> bool {
            return contains(T, &_.raw, needle);
        }

        /// Return the first index containing `needle`, or `null`.
        pub fn position(needle: T) -> usize? {
            return positionOf(T, &_.raw, needle);
        }

        /// Return the element at `index`, or `fallback` if uninitialized or out of bounds.
        pub fn getOrDefault(index: usize, fallback: T) -> T {
            if (p := _.get(index)) {
                return p.*;
            }
            return fallback;
        }

        /// Count how many active elements satisfy `pred(ctx, ptr)`.
        pub fn countMatching(ctx: anytype, comptime pred: fn (@TypeOf(ctx), *const T) -> bool) -> usize {
            let n: usize = 0;
            let it = IterT.init(&_.raw);
            while (item := it.next()) {
                if (pred(ctx, item.value)) {
                    n += 1;
                }
            }
            return n;
        }

        /// Return true if any active element satisfies `pred(ctx, ptr)`.
        pub fn any(ctx: anytype, comptime pred: fn (@TypeOf(ctx), *const T) -> bool) -> bool {
            let it = IterT.init(&_.raw);
            while (item := it.next()) {
                if (pred(ctx, item.value)) {
                    return true;
                }
            }
            return false;
        }

        /// Return true if all active elements satisfy `pred(ctx, ptr)`.
        pub fn all(ctx: anytype, comptime pred: fn (@TypeOf(ctx), *const T) -> bool) -> bool {
            let it = IterT.init(&_.raw);
            while (item := it.next()) {
                if (!pred(ctx, item.value)) {
                    return false;
                }
            }
            return true;
        }

        /// Compare element-by-element against a contiguous slice `other`.
        pub fn eqlSlice(other: []const T) -> bool {
            if (_.count() != other.len) return false;
            let it = IterT.init(&_.raw);
            let pos: usize = 0;
            while (item := it.next()) {
                if (pos >= other.len) return false;
                if (item.index != pos) return false;
                if (!std.meta.eql(item.value.*, other[pos])) return false;
                pos += 1;
            }
            return pos == other.len;
        }
    };
}

/// Iterator over `(index, *const T)` entries of a `boxcar.Vec(T)`.
pub fn Iter(comptime T: type) -> type {
    const RI = RawIter(T);
    const Item = IndexedRef(T);
    return struct {
        const Self = @This();
        inner: RI,

        pub static fn init(raw: *const RawVec(T)) -> Self {
            return Self { inner: RI.init(raw) };
        }

        pub fn next(*_) -> Item? {
            return _.inner.next();
        }

        /// Count remaining elements by consuming the iterator.
        pub fn countRemaining(*_) -> usize {
            let n: usize = 0;
            while (_ := _.next()) {
                n += 1;
            }
            return n;
        }
    };
}

/// Mutable iterator over `(index, *T)` entries of a `boxcar.Vec(T)`.
pub fn IterMut(comptime T: type) -> type {
    const RI = RawIterMut(T);
    const Item = IndexedMut(T);
    return struct {
        const Self = @This();
        inner: RI,

        pub static fn init(raw: *RawVec(T)) -> Self {
            return Self { inner: RI.init(raw) };
        }

        pub fn next(*_) -> Item? {
            return _.inner.next();
        }
    };
}

/// Value-only iterator yielding `*const T` from a `boxcar.Vec(T)`.
pub fn ValuesIter(comptime T: type) -> type {
    const RI = RawIter(T);
    return struct {
        const Self = @This();
        inner: RI,

        pub static fn init(raw: *const RawVec(T)) -> Self {
            return Self { inner: RI.init(raw) };
        }

        pub fn next(*_) -> (*const T)? {
            if (item := _.inner.next()) {
                return item.value;
            }
            return null;
        }
    };
}

/// Snapshot-owning iterator that copies active elements into a flat buffer and yields `T`.
pub fn IntoIter(comptime T: type) -> type {
    return struct {
        const Self = @This();
        alloc: std.mem.Allocator,
        items: []T,
        pos: usize,

        pub static fn fromVec(alloc: std.mem.Allocator, vec: *Vec(T)) -> AllocError!Self {
            const slice = try vec.toOwnedSlice(alloc);
            vec.deinit();
            return Self {
                alloc: alloc,
                items: slice,
                pos: 0,
            };
        }

        pub fn next(*_) -> T? {
            if (_.pos >= _.items.len) return null;
            const v = _.items[_.pos];
            _.pos += 1;
            return v;
        }

        pub fn remaining() -> usize {
            return _.items.len - _.pos;
        }

        pub fn deinit(*_) {
            unsafe { _.alloc.free(_.items); }
            _.items = &.{};
            _.pos = 0;
        }
    };
}
