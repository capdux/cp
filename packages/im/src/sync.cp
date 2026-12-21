// packages/im/src/sync.cp
// Atomic reference-counted smart pointer (`ArcBox<T>`), thread-safe object pool (`AtomicPool<T>`),
// and lightweight spin-lock wrapper (`SpinLock<T>`) mirroring `im/src/sync.rs`.
const std = @import("std");
import { ImError, POOL_SIZE } from "./config.cp";

/// Heap-allocated atomically reference-counted cell for thread-safe copy-on-write sharing.
pub struct ArcInner<T> {
    pub strong: std.atomic.Value(usize),
    pub value: T,
}

/// Thread-safe atomically reference-counted smart pointer mirroring `std::sync::Arc<T>` / `im::sync::Lock`.
pub struct ArcBox<T> {
    pub inner: *ArcInner<T>,

    /// Allocate a new `ArcBox<T>` with atomic `strong = 1`.
    pub static fn new(allocator: std.mem.Allocator, value: T): !ArcBox<T> {
        const proto: ArcInner<T> = undefined;
        let cell = unsafe { allocator.create(@TypeOf(proto)) } catch return ImError.OutOfMemory;
        cell.* = ArcInner<T> {
            strong: std.atomic.Value(usize).init(1),
            value: value,
        };
        return ArcBox<T> { inner: cell };
    }

    /// Increment the atomic reference count with relaxed ordering and return a shared handle.
    pub fn cloneRef(): ArcBox<T> {
        * = _.inner.strong.fetchAdd(1, .monotonic);
        return ArcBox<T> { inner: _.inner };
    }

    /// Return the current atomic strong reference count.
    pub fn refCount(): usize {
        return _.inner.strong.load(.acquire);
    }

    /// Return true if this handle is currently the sole owner (`strong == 1`).
    pub fn isUnique(): bool {
        return _.inner.strong.load(.acquire) == 1;
    }

    /// Pointer identity check (`Arc::ptr_eq`).
    pub fn ptrEq(other: ArcBox<T>): bool {
        return _.inner == other.inner;
    }

    /// Return a read-only pointer to the inner value.
    pub fn get(): *const T {
        const ptr = _.inner;
        return &ptr.value;
    }

    /// Return a mutable pointer if uniquely owned, or `null` if shared.
    pub fn getMut(*_): (*T)? {
        if (_.inner.strong.load(.acquire) == 1) {
            return &_.inner.value;
        }
        return null;
    }

    /// Copy-on-write mutable access (`Arc::make_mut` with shallow struct copy).
    pub fn makeMutShallow(*_, allocator: std.mem.Allocator): !*T {
        if (_.inner.strong.load(.acquire) > 1) {
            const proto: ArcInner<T> = undefined;
            let copy_cell = unsafe { allocator.create(@TypeOf(proto)) } catch return ImError.OutOfMemory;
            copy_cell.* = ArcInner<T> {
                strong: std.atomic.Value(usize).init(1),
                value: _.inner.value,
            };
            const prev = _.inner.strong.fetchSub(1, .acq_rel);
            if (prev <= 1) {
                unsafe { allocator.destroy(_.inner); }
            }
            _.inner = copy_cell;
        }
        return &_.inner.value;
    }

    /// Copy-on-write mutable access with a custom clone function.
    pub fn makeMutWith(*_, allocator: std.mem.Allocator, clone_fn: fn(*const T, std.mem.Allocator): ImError!T): !*T {
        if (_.inner.strong.load(.acquire) > 1) {
            const cloned_val = try clone_fn(&_.inner.value, allocator);
            const proto: ArcInner<T> = undefined;
            let copy_cell = unsafe { allocator.create(@TypeOf(proto)) } catch return ImError.OutOfMemory;
            copy_cell.* = ArcInner<T> {
                strong: std.atomic.Value(usize).init(1),
                value: cloned_val,
            };
            const prev = _.inner.strong.fetchSub(1, .acq_rel);
            if (prev <= 1) {
                unsafe { allocator.destroy(_.inner); }
            }
            _.inner = copy_cell;
        }
        return &_.inner.value;
    }

    /// Atomically decrement the reference count and free if it reaches 0.
    pub fn release(*_, allocator: std.mem.Allocator) {
        const prev = _.inner.strong.fetchSub(1, .acq_rel);
        if (prev <= 1) {
            unsafe { allocator.destroy(_.inner); }
        }
    }

    /// Atomically decrement the reference count, invoking `drop_fn` before freeing if 0.
    pub fn releaseWith(*_, allocator: std.mem.Allocator, drop_fn: fn(*T, std.mem.Allocator)) {
        const prev = _.inner.strong.fetchSub(1, .acq_rel);
        if (prev <= 1) {
            drop_fn(&_.inner.value, allocator);
            unsafe { allocator.destroy(_.inner); }
        }
    }
}

/// Lightweight atomic spin-lock protecting a value `T` (`im::sync::Lock<A>`).
pub struct SyncLock<T> {
    pub locked: std.atomic.Value(bool),
    pub value: T,

    /// Construct a new unlocked `SyncLock<T>`.
    pub static fn new(value: T): SyncLock<T> {
        return SyncLock<T> {
            locked: std.atomic.Value(bool).init(false),
            value: value,
        };
    }

    /// Acquire the spin-lock and return a mutable pointer to the protected value.
    pub fn lock(*_): *T {
        while (_.locked.cmpxchgWeak(false, true, .acquire, .monotonic) != null) {
            std.atomic.spinLoopHint();
        }
        return &_.value;
    }

    /// Try to acquire the spin-lock without blocking; returns `null` if contended.
    pub fn tryLock(*_): (*T)? {
        if (_.locked.cmpxchgStrong(false, true, .acquire, .monotonic) == null) {
            return &_.value;
        }
        return null;
    }

    /// Release the spin-lock.
    pub fn unlock(*_) {
        _.locked.store(false, .release);
    }

    /// Check whether the lock is currently held.
    pub fn isLocked(): bool {
        return _.locked.load(.acquire);
    }
}

/// Thread-safe reusable allocation pool backed by a `SyncLock`.
pub struct AtomicPool<T> {
    pub max_size: usize,
    pub free_list: std.ArrayListUnmanaged(*ArcInner<T>),
    pub lock_flag: std.atomic.Value(bool),
    pub allocator: std.mem.Allocator,

    /// Construct a new `AtomicPool<T>` retaining up to `size` freed allocations.
    pub static fn new(size: usize): AtomicPool<T> {
        return AtomicPool<T> {
            max_size: size,
            free_list: .empty,
            lock_flag: std.atomic.Value(bool).init(false),
            allocator: std.heap.page_allocator,
        };
    }

    /// Construct a new `AtomicPool<T>` with an explicit allocator.
    pub static fn withAllocator(allocator: std.mem.Allocator, size: usize): AtomicPool<T> {
        return AtomicPool<T> {
            max_size: size,
            free_list: .empty,
            lock_flag: std.atomic.Value(bool).init(false),
            allocator: allocator,
        };
    }

    /// Default pool with `POOL_SIZE`.
    pub static fn default(): AtomicPool<T> {
        return AtomicPool<T>.new(POOL_SIZE);
    }

    fn acquireLock(*_) {
        while (_.lock_flag.cmpxchgWeak(false, true, .acquire, .monotonic) != null) {
            std.atomic.spinLoopHint();
        }
    }

    fn releaseLock(*_) {
        _.lock_flag.store(false, .release);
    }

    /// Return the current number of cached allocations in the pool.
    pub fn getPoolSize(*_): usize {
        _.acquireLock();
        const n = _.free_list.items.len;
        _.releaseLock();
        return n;
    }

    /// Acquire an `ArcBox<T>` from the pool or allocate a fresh one.
    pub fn alloc(*_, value: T): !ArcBox<T> {
        _.acquireLock();
        if (_.free_list.items.len > 0) {
            if (cell := _.free_list.pop()) {
                _.releaseLock();
                cell.* = ArcInner<T> {
                    strong: std.atomic.Value(usize).init(1),
                    value: value,
                };
                return ArcBox<T> { inner: cell };
            }
        }
        _.releaseLock();
        return ArcBox<T>.new(_.allocator, value);
    }

    /// Recycle a freed `ArcInner<T>` back into the pool or destroy it if full.
    pub fn recycle(*_, cell: *ArcInner<T>) {
        _.acquireLock();
        if (_.free_list.items.len < _.max_size) {
            _.free_list.append(_.allocator, cell) catch {
                _.releaseLock();
                unsafe { _.allocator.destroy(cell); }
                return;
            };
            _.releaseLock();
        } else {
            _.releaseLock();
            unsafe { _.allocator.destroy(cell); }
        }
    }

    /// Release all cached allocations held by the pool.
    pub fn deinit(*_) {
        _.acquireLock();
        let i: usize = 0;
        while (i < _.free_list.items.len) {
            unsafe { _.allocator.destroy(_.free_list.items[i]); }
            i += 1;
        }
        _.free_list.deinit(_.allocator);
        _.releaseLock();
    }
}
