// packages/sized-chunks/src/refpool.cp
// Memory pool integration (`Pool<T>`, `ChunkPool`, `RingBufferPool`, `SparseChunkPool`)
// mirroring `sized_chunk/refpool.rs`, `ring_buffer/refpool.rs`, and `sparse_chunk/refpool.rs`.
const std = @import("std");
import { DEFAULT_CAPACITY, MAX_CAPACITY, SizedChunksError } from "./common.cp";
import { Chunk } from "./sized_chunk.cp";
import { RingBuffer } from "./ring_buffer.cp";
import { SparseChunk } from "./sparse_chunk.cp";

/// Generic reusable object pool storing freed heap-allocated instances for fast recycling.
/// Mirrors `refpool::Pool<T>` used by `sized-chunks`'s `refpool` feature.
pub struct ObjectPool<T> {
    pub free_list: std.ArrayListUnmanaged(*T),
    pub max_size: usize,
    pub allocator: std.mem.Allocator,

    /// Construct a new object pool with a maximum retained capacity of `max_size`.
    pub static fn new(allocator: std.mem.Allocator, max_size: usize): ObjectPool<T> {
        return ObjectPool<T> {
            free_list: .empty,
            max_size: max_size,
            allocator: allocator,
        };
    }

    /// Release all pooled allocations and the internal free list.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.free_list.items.len) {
            unsafe { _.allocator.destroy(_.free_list.items[i]); }
            i += 1;
        }
        _.free_list.deinit(_.allocator);
    }

    /// Return the current number of cached instances in the pool.
    pub fn getPoolSize(): usize {
        return _.free_list.items.len;
    }

    /// Return the maximum number of cached instances this pool will retain.
    pub fn getMaxSize(): usize {
        return _.max_size;
    }

    /// Test if the pool has reached its maximum retained count.
    pub fn isFull(): bool {
        return _.free_list.items.len >= _.max_size;
    }

    /// Acquire a pointer from the pool, or allocate a fresh one using `allocator`.
    pub fn acquireRaw(*_): !*T {
        if (_.free_list.items.len > 0) {
            if (item := _.free_list.pop()) {
                return item;
            }
        }
        return unsafe { _.allocator.create(T) };
    }

    /// Return a pointer to the pool (destroying it if the pool is already full).
    pub fn releaseRaw(*_, ptr: *T) {
        if (_.free_list.items.len < _.max_size) {
            _.free_list.append(_.allocator, ptr) catch {
                unsafe { _.allocator.destroy(ptr); }
            };
        } else {
            unsafe { _.allocator.destroy(ptr); }
        }
    }

    /// Pre-allocate `count` instances into the pool up to `max_size`.
    pub fn fill(*_, count: usize): !void {
        let i: usize = 0;
        while (i < count && _.free_list.items.len < _.max_size) {
            const ptr = try unsafe { _.allocator.create(T) };
            errdefer { unsafe { _.allocator.destroy(ptr); } }
            try _.free_list.append(_.allocator, ptr);
            i += 1;
        }
    }

    /// Discard all cached instances in the pool.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.free_list.items.len) {
            unsafe { _.allocator.destroy(_.free_list.items[i]); }
            i += 1;
        }
        _.free_list.clearRetainingCapacity();
    }
}

/// Pool helper for `Chunk<A>` implementing `defaultChunk`, `cloneChunk`, and `recycle`.
/// Mirrors `PoolDefault` and `PoolClone` for `Chunk<A, N>` in `sized_chunk/refpool.rs`.
pub struct ChunkPool<A> {
    pub free_list: std.ArrayListUnmanaged(*Chunk<A>),
    pub max_size: usize,
    pub allocator: std.mem.Allocator,

    /// Create a new `ChunkPool<A>` retaining up to `max_size` chunks.
    pub static fn new(allocator: std.mem.Allocator, max_size: usize): ChunkPool<A> {
        return ChunkPool<A> {
            free_list: .empty,
            max_size: max_size,
            allocator: allocator,
        };
    }

    /// Release all pooled chunks.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.free_list.items.len) {
            unsafe { _.allocator.destroy(_.free_list.items[i]); }
            i += 1;
        }
        _.free_list.deinit(_.allocator);
    }

    fn acquireSlot(*_): !*Chunk<A> {
        if (_.free_list.items.len > 0) {
            if (item := _.free_list.pop()) {
                return item;
            }
        }
        const proto = Chunk<A>.new();
        return unsafe { _.allocator.create(@TypeOf(proto)) };
    }

    /// Acquire an initialized empty `Chunk<A>` with `DEFAULT_CAPACITY`.
    pub fn defaultChunk(*_): !*Chunk<A> {
        let ptr = try _.acquireSlot();
        ptr.left = 0;
        ptr.right = 0;
        ptr.cap = DEFAULT_CAPACITY;
        return ptr;
    }

    /// Acquire an initialized empty `Chunk<A>` with custom capacity `cap`.
    pub fn defaultChunkWithCapacity(*_, cap: usize): !*Chunk<A> {
        if (cap == 0 || cap > MAX_CAPACITY) {
            return SizedChunksError.InvalidCapacity;
        }
        let ptr = try _.acquireSlot();
        ptr.left = 0;
        ptr.right = 0;
        ptr.cap = cap;
        return ptr;
    }

    /// Acquire a pooled `Chunk<A>` initialized as a clone of `source`.
    pub fn cloneChunk(*_, source: *const Chunk<A>): !*Chunk<A> {
        let ptr = try _.acquireSlot();
        ptr.left = source.left;
        ptr.right = source.right;
        ptr.cap = source.cap;
        let i: usize = source.left;
        while (i < source.right) {
            ptr.data[i] = source.data[i];
            i += 1;
        }
        return ptr;
    }

    /// Clear and return a `Chunk<A>` back to the pool.
    pub fn recycle(*_, chunk: *Chunk<A>) {
        chunk.clear();
        if (_.free_list.items.len < _.max_size) {
            _.free_list.append(_.allocator, chunk) catch {
                unsafe { _.allocator.destroy(chunk); }
            };
        } else {
            unsafe { _.allocator.destroy(chunk); }
        }
    }

    /// Number of currently pooled chunks.
    pub fn len(): usize {
        return _.free_list.items.len;
    }
}

/// Pool helper for `RingBuffer<A>` mirroring `PoolDefault` and `PoolClone` in `ring_buffer/refpool.rs`.
pub struct RingBufferPool<A> {
    pub free_list: std.ArrayListUnmanaged(*RingBuffer<A>),
    pub max_size: usize,
    pub allocator: std.mem.Allocator,

    /// Create a new `RingBufferPool<A>` retaining up to `max_size` ring buffers.
    pub static fn new(allocator: std.mem.Allocator, max_size: usize): RingBufferPool<A> {
        return RingBufferPool<A> {
            free_list: .empty,
            max_size: max_size,
            allocator: allocator,
        };
    }

    /// Release all pooled ring buffers.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.free_list.items.len) {
            unsafe { _.allocator.destroy(_.free_list.items[i]); }
            i += 1;
        }
        _.free_list.deinit(_.allocator);
    }

    fn acquireSlot(*_): !*RingBuffer<A> {
        if (_.free_list.items.len > 0) {
            if (item := _.free_list.pop()) {
                return item;
            }
        }
        const proto = RingBuffer<A>.new();
        return unsafe { _.allocator.create(@TypeOf(proto)) };
    }

    /// Acquire an initialized empty `RingBuffer<A>` with `DEFAULT_CAPACITY`.
    pub fn defaultRingBuffer(*_): !*RingBuffer<A> {
        let ptr = try _.acquireSlot();
        ptr.* = RingBuffer<A>.new();
        return ptr;
    }

    /// Acquire an initialized empty `RingBuffer<A>` with custom capacity `cap`.
    pub fn defaultRingBufferWithCapacity(*_, cap: usize): !*RingBuffer<A> {
        const rb = try RingBuffer<A>.withCapacity(cap);
        let ptr = try _.acquireSlot();
        ptr.* = rb;
        return ptr;
    }

    /// Acquire a pooled `RingBuffer<A>` initialized as a clone of `source`.
    pub fn cloneRingBuffer(*_, source: *const RingBuffer<A>): !*RingBuffer<A> {
        let ptr = try _.acquireSlot();
        ptr.* = source.clone();
        return ptr;
    }

    /// Clear and return a `RingBuffer<A>` back to the pool.
    pub fn recycle(*_, rb: *RingBuffer<A>) {
        rb.clear();
        if (_.free_list.items.len < _.max_size) {
            _.free_list.append(_.allocator, rb) catch {
                unsafe { _.allocator.destroy(rb); }
            };
        } else {
            unsafe { _.allocator.destroy(rb); }
        }
    }

    /// Number of currently pooled ring buffers.
    pub fn len(): usize {
        return _.free_list.items.len;
    }
}

/// Pool helper for `SparseChunk<A>` mirroring `PoolDefault` and `PoolClone` in `sparse_chunk/refpool.rs`.
pub struct SparseChunkPool<A> {
    pub free_list: std.ArrayListUnmanaged(*SparseChunk<A>),
    pub max_size: usize,
    pub allocator: std.mem.Allocator,

    /// Create a new `SparseChunkPool<A>` retaining up to `max_size` sparse chunks.
    pub static fn new(allocator: std.mem.Allocator, max_size: usize): SparseChunkPool<A> {
        return SparseChunkPool<A> {
            free_list: .empty,
            max_size: max_size,
            allocator: allocator,
        };
    }

    /// Release all pooled sparse chunks.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.free_list.items.len) {
            unsafe { _.allocator.destroy(_.free_list.items[i]); }
            i += 1;
        }
        _.free_list.deinit(_.allocator);
    }

    fn acquireSlot(*_): !*SparseChunk<A> {
        if (_.free_list.items.len > 0) {
            if (item := _.free_list.pop()) {
                return item;
            }
        }
        const proto = SparseChunk<A>.new();
        return unsafe { _.allocator.create(@TypeOf(proto)) };
    }

    /// Acquire an initialized empty `SparseChunk<A>` with `DEFAULT_CAPACITY`.
    pub fn defaultSparseChunk(*_): !*SparseChunk<A> {
        let ptr = try _.acquireSlot();
        ptr.* = SparseChunk<A>.new();
        return ptr;
    }

    /// Acquire an initialized empty `SparseChunk<A>` with custom capacity `cap`.
    pub fn defaultSparseChunkWithCapacity(*_, cap: usize): !*SparseChunk<A> {
        const sc = try SparseChunk<A>.withCapacity(cap);
        let ptr = try _.acquireSlot();
        ptr.* = sc;
        return ptr;
    }

    /// Acquire a pooled `SparseChunk<A>` initialized as a clone of `source`.
    pub fn cloneSparseChunk(*_, source: *const SparseChunk<A>): !*SparseChunk<A> {
        let ptr = try _.acquireSlot();
        ptr.* = source.clone();
        return ptr;
    }

    /// Clear and return a `SparseChunk<A>` back to the pool.
    pub fn recycle(*_, sc: *SparseChunk<A>) {
        sc.clear();
        if (_.free_list.items.len < _.max_size) {
            _.free_list.append(_.allocator, sc) catch {
                unsafe { _.allocator.destroy(sc); }
            };
        } else {
            unsafe { _.allocator.destroy(sc); }
        }
    }

    /// Number of currently pooled sparse chunks.
    pub fn len(): usize {
        return _.free_list.items.len;
    }
}
