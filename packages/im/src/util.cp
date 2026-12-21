// packages/im/src/util.cp
// Common utilities, copy-on-write reference counting (`RefBox<T>`), memory pools,
// comparison/hashing primitives, range bounds, and `Side` enum for `im` 15.1.0.
// Ported from `im/src/util.rs`, `im/src/fakepool.rs`, and `im/src/sync.rs`.
const std = @import("std");
import { Ordering, RangeBounds, ResolvedRange, SizeHint } from "sized-chunks";
import { ImError, POOL_SIZE } from "./config.cp";

/// Left or right side indicator used in RRB-tree and B-tree traversal/mutation.
pub enum Side {
    Left,
    Right,

    /// Return the opposite side (`Left <-> Right`).
    pub fn flip(): Side {
        switch (_) {
            .Left => return Side.Right,
            .Right => return Side.Left,
        }
    }

    /// Equality test.
    pub fn eql(other: Side): bool {
        return _ == other;
    }
}

/// Endpoint bound for ordered range queries on `OrdMap` and `OrdSet`.
/// Mirrors `std::ops::Bound<K>`.
pub enum BoundKind {
    Unbounded,
    Included,
    Excluded,
}

/// Typed endpoint bound carrying an optional key payload.
pub struct Bound<K> {
    pub kind: BoundKind,
    pub key: K?,

    /// Unbounded endpoint (`..`).
    pub static fn unbounded(): Bound<K> {
        return Bound<K> {
            kind: BoundKind.Unbounded,
            key: null,
        };
    }

    /// Inclusive endpoint (`Included(k)`).
    pub static fn included(k: K): Bound<K> {
        return Bound<K> {
            kind: BoundKind.Included,
            key: k,
        };
    }

    /// Exclusive endpoint (`Excluded(k)`).
    pub static fn excluded(k: K): Bound<K> {
        return Bound<K> {
            kind: BoundKind.Excluded,
            key: k,
        };
    }

    /// Return true if this bound is unbounded.
    pub fn isUnbounded(): bool {
        return _.kind == BoundKind.Unbounded;
    }
}

/// Key range `[start, end]` for ordered range iteration on `OrdMap` and `OrdSet`.
pub struct KeyRange<K> {
    pub start: Bound<K>,
    pub end: Bound<K>,

    /// Full range matching all keys (`..`).
    pub static fn full(): KeyRange<K> {
        return KeyRange<K> {
            start: Bound<K>.unbounded(),
            end: Bound<K>.unbounded(),
        };
    }

    /// Half-open range `start..end`.
    pub static fn halfOpen(start: K, end: K): KeyRange<K> {
        return KeyRange<K> {
            start: Bound<K>.included(start),
            end: Bound<K>.excluded(end),
        };
    }

    /// Closed inclusive range `start..=end`.
    pub static fn inclusive(start: K, end: K): KeyRange<K> {
        return KeyRange<K> {
            start: Bound<K>.included(start),
            end: Bound<K>.included(end),
        };
    }

    /// Lower-bounded range `start..`.
    pub static fn from(start: K): KeyRange<K> {
        return KeyRange<K> {
            start: Bound<K>.included(start),
            end: Bound<K>.unbounded(),
        };
    }

    /// Upper-bounded exclusive range `..end`.
    pub static fn to(end: K): KeyRange<K> {
        return KeyRange<K> {
            start: Bound<K>.unbounded(),
            end: Bound<K>.excluded(end),
        };
    }

    /// Upper-bounded inclusive range `..=end`.
    pub static fn toInclusive(end: K): KeyRange<K> {
        return KeyRange<K> {
            start: Bound<K>.unbounded(),
            end: Bound<K>.included(end),
        };
    }

    /// Test whether `key` satisfies the lower bound using comparator `cmp_fn`.
    pub fn matchesStart(key: K, cmp_fn: fn(K, K): Ordering): bool {
        switch (_.start.kind) {
            .Unbounded => return true,
            .Included => {
                if (bound_key := _.start.key) {
                    const ord = cmp_fn(key, bound_key);
                    return ord == Ordering.Equal || ord == Ordering.Greater;
                }
                return true;
            },
            .Excluded => {
                if (bound_key := _.start.key) {
                    return cmp_fn(key, bound_key) == Ordering.Greater;
                }
                return true;
            },
        }
    }

    /// Test whether `key` satisfies the upper bound using comparator `cmp_fn`.
    pub fn matchesEnd(key: K, cmp_fn: fn(K, K): Ordering): bool {
        switch (_.end.kind) {
            .Unbounded => return true,
            .Included => {
                if (bound_key := _.end.key) {
                    const ord = cmp_fn(key, bound_key);
                    return ord == Ordering.Equal || ord == Ordering.Less;
                }
                return true;
            },
            .Excluded => {
                if (bound_key := _.end.key) {
                    return cmp_fn(key, bound_key) == Ordering.Less;
                }
                return true;
            },
        }
    }

    /// Test whether `key` falls inside this range.
    pub fn contains(key: K, cmp_fn: fn(K, K): Ordering): bool {
        return _.matchesStart(key, cmp_fn) && _.matchesEnd(key, cmp_fn);
    }
}

/// Resolve an index `RangeBounds` against a collection length `len`.
/// Mirrors `im::util::to_range`.
pub fn toRange(bounds: RangeBounds, len: usize): !ResolvedRange {
    const start = bounds.start ?? 0;
    let end = len;
    if (e := bounds.end) {
        if (bounds.inclusive_end) {
            if (e >= len) return ImError.InvalidRange;
            end = e + 1;
        } else {
            end = e;
        }
    }
    if (start > end || end > len) {
        return ImError.InvalidRange;
    }
    return ResolvedRange {
        start: start,
        end: end,
    };
}

/// Heap-allocated reference-counted cell enabling O(1) structural sharing
/// and copy-on-write (`makeMut`) for persistent tree nodes and chunks.
///
/// Mirrors `std::rc::Rc<T>` / `im::util::PoolRef<T>`.
pub struct RefInner<T> {
    pub strong: usize,
    pub value: T,
}

/// Reference-counted smart pointer handle over a heap-allocated `RefInner<T>`.
///
/// Cloning a `RefBox<T>` increments `strong` in O(1) without copying `T`.
/// Mutating via `makeMut` checks `strong == 1`: if uniquely owned, it returns
/// a direct mutable pointer in-place; if shared (`strong > 1`), it clones `T`
/// into a fresh allocation and decrements the shared count (copy-on-write).
pub struct RefBox<T> {
    pub inner: *RefInner<T>,

    /// Allocate a new reference-counted `T` with `strong = 1`.
    pub static fn new(allocator: std.mem.Allocator, value: T): !RefBox<T> {
        const proto: RefInner<T> = undefined;
        let cell = unsafe { allocator.create(@TypeOf(proto)) } catch return ImError.OutOfMemory;
        cell.* = RefInner<T> {
            strong: 1,
            value: value,
        };
        return RefBox<T> { inner: cell };
    }

    /// Increment the strong reference count in O(1) and return a shared handle.
    pub fn cloneRef(): RefBox<T> {
        _.inner.strong += 1;
        return RefBox<T> { inner: _.inner };
    }

    /// Return the current strong reference count.
    pub fn refCount(): usize {
        return _.inner.strong;
    }

    /// Return true if this handle is the sole owner (`strong == 1`).
    pub fn isUnique(): bool {
        return _.inner.strong == 1;
    }

    /// Pointer identity comparison (`Rc::ptr_eq`).
    pub fn ptrEq(other: RefBox<T>): bool {
        return _.inner == other.inner;
    }

    /// Return a read-only pointer to the inner value.
    pub fn get(): *const T {
        const ptr = _.inner;
        return &ptr.value;
    }

    /// Return a mutable pointer if uniquely owned, or `null` if shared.
    pub fn getMut(*_): (*T)? {
        if (_.inner.strong == 1) {
            return &_.inner.value;
        }
        return null;
    }

    /// Copy-on-write mutable access (`Rc::make_mut` with shallow struct copy).
    /// If `strong == 1`, returns `&_.inner.value` in-place.
    /// If `strong > 1`, allocates a fresh `RefInner<T>` with a copy of `value`,
    /// decrements the old count, and updates `_.inner`.
    pub fn makeMutShallow(*_, allocator: std.mem.Allocator): !*T {
        if (_.inner.strong > 1) {
            const proto: RefInner<T> = undefined;
            let copy_cell = unsafe { allocator.create(@TypeOf(proto)) } catch return ImError.OutOfMemory;
            copy_cell.* = RefInner<T> {
                strong: 1,
                value: _.inner.value,
            };
            _.inner.strong -= 1;
            _.inner = copy_cell;
        }
        return &_.inner.value;
    }

    /// Copy-on-write mutable access with a custom clone function for deep-owning types.
    pub fn makeMutWith(*_, allocator: std.mem.Allocator, clone_fn: fn(*const T, std.mem.Allocator): ImError!T): !*T {
        if (_.inner.strong > 1) {
            const cloned_val = try clone_fn(&_.inner.value, allocator);
            const proto: RefInner<T> = undefined;
            let copy_cell = unsafe { allocator.create(@TypeOf(proto)) } catch return ImError.OutOfMemory;
            copy_cell.* = RefInner<T> {
                strong: 1,
                value: cloned_val,
            };
            _.inner.strong -= 1;
            _.inner = copy_cell;
        }
        return &_.inner.value;
    }

    /// Decrement the strong reference count and free the allocation if it reaches 0.
    pub fn release(*_, allocator: std.mem.Allocator) {
        if (_.inner.strong <= 1) {
            unsafe { allocator.destroy(_.inner); }
        } else {
            _.inner.strong -= 1;
        }
    }

    /// Decrement the strong reference count, running `drop_fn` before freeing if it reaches 0.
    pub fn releaseWith(*_, allocator: std.mem.Allocator, drop_fn: fn(*T, std.mem.Allocator)) {
        if (_.inner.strong <= 1) {
            drop_fn(&_.inner.value, allocator);
            unsafe { allocator.destroy(_.inner); }
        } else {
            _.inner.strong -= 1;
        }
    }
}

/// Lightweight node/chunk memory pool mirroring `im::fakepool::Pool<A>` / `refpool::Pool<A>`.
pub struct Pool<T> {
    pub max_size: usize,
    pub free_list: std.ArrayListUnmanaged(*RefInner<T>),
    pub allocator: std.mem.Allocator,

    /// Create a new pool retaining up to `size` freed allocations.
    pub static fn new(size: usize): Pool<T> {
        return Pool<T> {
            max_size: size,
            free_list: .empty,
            allocator: std.heap.page_allocator,
        };
    }

    /// Create a new pool with an explicit allocator.
    pub static fn withAllocator(allocator: std.mem.Allocator, size: usize): Pool<T> {
        return Pool<T> {
            max_size: size,
            free_list: .empty,
            allocator: allocator,
        };
    }

    /// Create a default pool with `POOL_SIZE` (0).
    pub static fn default(): Pool<T> {
        return Pool<T>.new(POOL_SIZE);
    }

    /// Return the current number of cached allocations in the pool.
    pub fn getPoolSize(): usize {
        return _.free_list.items.len;
    }

    /// Return the maximum capacity of this pool.
    pub fn getMaxSize(): usize {
        return _.max_size;
    }

    /// Preallocate up to `max_size` empty slots in the pool.
    pub fn fill(*_): !void {
        const proto: RefInner<T> = undefined;
        while (_.free_list.items.len < _.max_size) {
            let cell = unsafe { _.allocator.create(@TypeOf(proto)) } catch return ImError.OutOfMemory;
            cell.strong = 0;
            _.free_list.append(_.allocator, cell) catch {
                unsafe { _.allocator.destroy(cell); }
                return ImError.OutOfMemory;
            };
        }
    }

    /// Acquire a `RefBox<T>` from the pool or allocate a fresh one.
    pub fn alloc(*_, value: T): !RefBox<T> {
        if (_.free_list.items.len > 0) {
            if (cell := _.free_list.pop()) {
                cell.* = RefInner<T> {
                    strong: 1,
                    value: value,
                };
                return RefBox<T> { inner: cell };
            }
        }
        return RefBox<T>.new(_.allocator, value);
    }

    /// Recycle or destroy a `RefInner<T>` whose refcount has dropped to 0.
    pub fn recycle(*_, cell: *RefInner<T>) {
        if (_.free_list.items.len < _.max_size) {
            cell.strong = 0;
            _.free_list.append(_.allocator, cell) catch {
                unsafe { _.allocator.destroy(cell); }
            };
        } else {
            unsafe { _.allocator.destroy(cell); }
        }
    }

    /// Release all cached allocations held by the pool.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.free_list.items.len) {
            unsafe { _.allocator.destroy(_.free_list.items[i]); }
            i += 1;
        }
        _.free_list.deinit(_.allocator);
    }
}

/// FNV-1a 64-bit streaming hasher used by default in `HashMap` and `HashSet`.
pub struct FnvHasher {
    pub state: u64,

    pub const OFFSET_BASIS: u64 = 0xcbf29ce484222325;
    pub const PRIME: u64 = 0x100000001b3;

    /// Construct a new FNV-1a hasher with the standard 64-bit offset basis.
    pub static fn new(): FnvHasher {
        return FnvHasher { state: FnvHasher.OFFSET_BASIS };
    }

    /// Construct a seeded FNV-1a hasher.
    pub static fn withSeed(seed: u64): FnvHasher {
        return FnvHasher { state: FnvHasher.OFFSET_BASIS ^ seed };
    }

    /// Mix a byte slice into the hash state.
    pub fn write(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.state ^= @as(u64, bytes[i]);
            _.state *%= FnvHasher.PRIME;
            i += 1;
        }
    }

    /// Mix a 64-bit integer into the hash state.
    pub fn writeU64(*_, v: u64) {
        let x = v;
        let i: usize = 0;
        while (i < 8) {
            _.state ^= (x & 0xff);
            _.state *%= FnvHasher.PRIME;
            x >>= 8;
            i += 1;
        }
    }

    /// Finalize with SplitMix64 avalanche for high-entropy HAMT bit distribution.
    pub fn finish(): u64 {
        let z = _.state;
        z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }
}

/// Generic type-parameterized key operations (hash, equality, ordering, slice search).
/// Parameterizing via a generic struct ensures `T` is a `comptime type` in Zig codegen.
pub struct KeyOps<T> {
    /// Compute a 64-bit hash for any integer, float, bool, enum, byte slice (`string`), or POD struct.
    pub static fn hash(key: T): u64 {
        const info = @typeInfo(T);
        switch (info) {
            .int => {
                let h = FnvHasher.new();
                h.write(std.mem.asBytes(&key));
                return h.finish();
            },
            .bool => {
                let h = FnvHasher.new();
                h.writeU64(if (key) 1 else 0);
                return h.finish();
            },
            .@"enum" => {
                let h = FnvHasher.new();
                h.writeU64(@as(u64, @intCast(@intFromEnum(key))));
                return h.finish();
            },
            .float => {
                let h = FnvHasher.new();
                if (T == f64) {
                    h.writeU64(@as(u64, @bitCast(key)));
                } else if (T == f32) {
                    h.writeU64(@as(u64, @as(u32, @bitCast(key))));
                } else {
                    h.write(std.mem.asBytes(&key));
                }
                return h.finish();
            },
            .pointer => |ptr_info| {
                if (ptr_info.size == .slice && ptr_info.child == u8) {
                    let h = FnvHasher.new();
                    h.write(key);
                    return h.finish();
                }
                let h = FnvHasher.new();
                h.write(std.mem.asBytes(&key));
                return h.finish();
            },
            else => {
                let h = FnvHasher.new();
                h.write(std.mem.asBytes(&key));
                return h.finish();
            },
        }
    }

    /// Structural equality for primitives, byte slices (`string`), arrays, optionals, and structs.
    pub static fn eql(a: T, b: T): bool {
        const info = @typeInfo(T);
        switch (info) {
            .int, .float, .bool, .@"enum" => return a == b,
            .pointer => |ptr_info| {
                if (ptr_info.size == .slice && ptr_info.child == u8) {
                    return std.mem.eql(u8, a, b);
                }
                return std.meta.eql(a, b);
            },
            else => return std.meta.eql(a, b),
        }
    }

    /// Three-way ordering comparator for integers, floats, bools, enums, and byte slices (`string`).
    pub static fn cmp(a: T, b: T): Ordering {
        const info = @typeInfo(T);
        switch (info) {
            .int, .float => {
                if (a < b) return Ordering.Less;
                if (a > b) return Ordering.Greater;
                return Ordering.Equal;
            },
            .bool => {
                if (!a && b) return Ordering.Less;
                if (a && !b) return Ordering.Greater;
                return Ordering.Equal;
            },
            .@"enum" => {
                const ia = @intFromEnum(a);
                const ib = @intFromEnum(b);
                if (ia < ib) return Ordering.Less;
                if (ia > ib) return Ordering.Greater;
                return Ordering.Equal;
            },
            .pointer => |ptr_info| {
                if (ptr_info.size == .slice && ptr_info.child == u8) {
                    const ord = std.mem.order(u8, a, b);
                    switch (ord) {
                        .lt => return Ordering.Less,
                        .eq => return Ordering.Equal,
                        .gt => return Ordering.Greater,
                    }
                }
                return Ordering.Equal;
            },
            else => return Ordering.Equal,
        }
    }

    /// Linear search in a sorted slice using comparator `cmp_fn`.
    pub static fn linearSearchBy(items: []const T, target: T, cmp_fn: fn(T, T): Ordering): SearchResult {
        let pos: usize = 0;
        while (pos < items.len) {
            switch (cmp_fn(items[pos], target)) {
                .Equal => return SearchResult.ok(pos),
                .Greater => return SearchResult.err(pos),
                .Less => {},
            }
            pos += 1;
        }
        return SearchResult.err(pos);
    }

    /// Binary search in a sorted slice using comparator `cmp_fn`.
    pub static fn binarySearchBy(items: []const T, target: T, cmp_fn: fn(T, T): Ordering): SearchResult {
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            switch (cmp_fn(items[mid], target)) {
                .Less => lo = mid + 1,
                .Greater => hi = mid,
                .Equal => return SearchResult.ok(mid),
            }
        }
        return SearchResult.err(lo);
    }
}

/// Generic 64-bit hash convenience wrapper delegating to `KeyOps`.
pub fn defaultHash<K>(key: K): u64 {
    return KeyOps<@TypeOf(key)>.hash(key);
}

/// Generic structural equality convenience wrapper delegating to `KeyOps`.
pub fn defaultEq<T>(a: T, b: T): bool {
    return KeyOps<@TypeOf(a)>.eql(a, b);
}

/// Generic three-way ordering convenience wrapper delegating to `KeyOps`.
pub fn defaultCmp<T>(a: T, b: T): Ordering {
    return KeyOps<@TypeOf(a)>.cmp(a, b);
}

/// Binary search result mirroring Rust `Result<usize, usize>`.
pub struct SearchResult {
    pub found: bool,
    pub index: usize,

    pub static fn ok(idx: usize): SearchResult {
        return SearchResult { found: true, index: idx };
    }

    pub static fn err(idx: usize): SearchResult {
        return SearchResult { found: false, index: idx };
    }
}

/// Key-value pair stored in `HashMap` and `OrdMap`.
pub struct KeyValue<K, V> {
    pub key: K,
    pub value: V,

    pub static fn new(key: K, value: V): KeyValue<K, V> {
        return KeyValue<K, V> { key: key, value: value };
    }
}

/// Mutable reference pair yielded by mutable map iterators.
pub struct KeyValueMut<K, V> {
    pub key: *const K,
    pub value: *V,
}

/// Read-only reference pair yielded by map iterators.
pub struct KeyValueRef<K, V> {
    pub key: *const K,
    pub value: *const V,
}

/// Swap two values in-place.
pub fn swapValues<T>(a: *T, b: *T) {
    const tmp = a.*;
    a.* = b.*;
    b.* = tmp;
}
