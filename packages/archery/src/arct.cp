// packages/archery/src/arct.cp — Triomphe-style atomic reference-counted pointer kind (`ArcTK`)
// 1:1 port of crates.io/archery@1.2.3 `src/shared_pointer/kind/arct/mod.rs`

import { ErasedPtr, PointerKindTag } from "./erased_ptr.cp";

const std = @import("std");

/// Heap-allocated control block for `ArcTK` (equivalent to `triomphe::Arc`),
/// omitting the weak reference counter for smaller allocations and faster drops.
pub struct ArcTInner<T> {
    count: std.atomic.Value(usize);
    value: T;

    pub static fn create(alloc: std.mem.Allocator, val: T): !*ArcTInner<T> {
        let node = try unsafe { alloc.create(@This()) };
        node.count = std.atomic.Value(usize).init(1);
        node.value = val;
        return node;
    }

    pub fn incCount(*_) {
        * = _.count.fetchAdd(1, .monotonic);
    }

    pub fn decCount(*_): usize {
        return _.count.fetchSub(1, .acq_rel) - 1;
    }

    pub fn strongCount(): usize {
        return _.count.load(.acquire);
    }

    pub fn isUnique(): bool {
        return _.count.load(.acquire) == 1;
    }
}

/// Typed `triomphe::Arc<T>`-style handle with no weak pointer overhead.
pub struct ArcTBox<T> {
    inner: *ArcTInner<T>;
    alloc: std.mem.Allocator;

    pub static fn new(alloc: std.mem.Allocator, val: T): !ArcTBox<T> {
        const node = try ArcTInner<T>.create(alloc, val);
        return ArcTBox<T>{ inner: node, alloc: alloc };
    }

    pub static fn fromErased(alloc: std.mem.Allocator, raw: ErasedPtr): ArcTBox<T> {
        const ptr: *ArcTInner<T> = unsafe { @ptrFromInt(raw.addr()) };
        return ArcTBox<T>{ inner: ptr, alloc: alloc };
    }

    pub fn intoErased(): ErasedPtr {
        return ErasedPtr.fromAddr(unsafe { @intFromPtr(_.inner) });
    }

    pub fn asPtr(): *const T {
        const node = _.inner;
        return &node.value;
    }

    pub fn asMutPtr(): *T {
        const node = _.inner;
        return &node.value;
    }

    pub fn deref(): T {
        return _.inner.value;
    }

    pub fn strongCount(): usize {
        return _.inner.strongCount();
    }

    pub fn isUnique(): bool {
        return _.inner.isUnique();
    }

    /// Clones the handle by atomically incrementing the strong count.
    pub fn clone(): ArcTBox<T> {
        _.inner.incCount();
        return ArcTBox<T>{ inner: _.inner, alloc: _.alloc };
    }

    /// Returns a mutable pointer to the inner value if this is the sole owner.
    pub fn getMut(*_): (*T)? {
        if (_.inner.isUnique()) {
            return &_.inner.value;
        }
        return null;
    }

    /// Copy-on-write mutable access: clones into a new `ArcTInner<T>` when `count > 1`.
    pub fn makeMut(*_): !*T {
        if (_.inner.strongCount() > 1) {
            const copy_val = _.inner.value;
            const fresh = try ArcTInner<T>.create(_.alloc, copy_val);
            const rem = _.inner.decCount();
            if (rem == 0) {
                unsafe { _.alloc.destroy(_.inner); }
            }
            _.inner = fresh;
        }
        return &_.inner.value;
    }

    /// Attempts to unwrap the inner `T` if `strongCount() == 1`, freeing the allocation.
    pub fn tryUnwrap(*_): T? {
        if (_.inner.count.cmpxchgStrong(1, 0, .acq_rel, .monotonic) != null) {
            return null;
        }
        const val = _.inner.value;
        unsafe { _.alloc.destroy(_.inner); }
        return val;
    }

    /// Atomically decrements the reference count and frees the allocation when it reaches 0.
    pub fn deinit(*_) {
        const rem = _.inner.decCount();
        if (rem == 0) {
            unsafe { _.alloc.destroy(_.inner); }
        }
    }
}

/// Type constructor tag for `triomphe::Arc` shared pointers (`archery::ArcTK`).
pub struct ArcTK {
    ptr: ErasedPtr = ErasedPtr.nullPtr();

    pub const KIND: PointerKindTag = PointerKindTag.ArcT;
    pub const IS_THREAD_SAFE: bool = true;
    pub const SUPPORTS_WEAK: bool = false;

    pub static fn kindTag(): PointerKindTag {
        return PointerKindTag.ArcT;
    }

    pub static fn debugName(): []const u8 {
        return "ArcTK";
    }

    pub static fn fromRaw(raw: ErasedPtr): ArcTK {
        return ArcTK{ ptr: raw };
    }

    pub fn rawPtr(): ErasedPtr {
        return _.ptr;
    }

    pub fn isNull(): bool {
        return _.ptr.isNull();
    }
}

/// Typed low-level operations for `ArcTK` on a concrete element type `T`.
pub struct ArcTKindOps<T> {
    pub static fn allocNew(alloc: std.mem.Allocator, val: T): !ErasedPtr {
        const box = try ArcTBox<T>.new(alloc, val);
        return box.intoErased();
    }

    pub static fn cloneRaw(alloc: std.mem.Allocator, raw: ErasedPtr): ErasedPtr {
        const box = ArcTBox<T>.fromErased(alloc, raw);
        return box.clone().intoErased();
    }

    pub static fn asPtrRaw(alloc: std.mem.Allocator, raw: ErasedPtr): *const T {
        return ArcTBox<T>.fromErased(alloc, raw).asPtr();
    }

    pub static fn derefRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T {
        return ArcTBox<T>.fromErased(alloc, raw).deref();
    }

    pub static fn strongCountRaw(alloc: std.mem.Allocator, raw: ErasedPtr): usize {
        return ArcTBox<T>.fromErased(alloc, raw).strongCount();
    }

    pub static fn getMutRaw(alloc: std.mem.Allocator, raw: ErasedPtr): (*T)? {
        let box = ArcTBox<T>.fromErased(alloc, raw);
        return box.getMut();
    }

    pub static fn makeMutRaw(alloc: std.mem.Allocator, raw: *ErasedPtr): !*T {
        let box = ArcTBox<T>.fromErased(alloc, raw.*);
        const p = try box.makeMut();
        raw.* = box.intoErased();
        return p;
    }

    pub static fn tryUnwrapRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T? {
        let box = ArcTBox<T>.fromErased(alloc, raw);
        return box.tryUnwrap();
    }

    pub static fn dropRaw(alloc: std.mem.Allocator, raw: ErasedPtr) {
        let box = ArcTBox<T>.fromErased(alloc, raw);
        box.deinit();
    }
}
