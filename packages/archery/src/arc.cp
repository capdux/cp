// packages/archery/src/arc.cp — Atomic reference-counted pointer kind (`ArcK`)
// 1:1 port of crates.io/archery@1.2.3 `src/shared_pointer/kind/arc/mod.rs`

import { ErasedPtr, PointerKindTag } from "./erased_ptr.cp";

const std = @import("std");

/// Heap-allocated control block for `ArcK`, using atomic strong and weak reference counts
/// (`std.atomic.Value(usize)`) for thread-safe sharing across threads.
pub struct ArcInner<T> {
    strong: std.atomic.Value(usize);
    weak: std.atomic.Value(usize);
    value: T;

    pub static fn create(alloc: std.mem.Allocator, val: T): !*ArcInner<T> {
        let node = try unsafe { alloc.create(@This()) };
        node.strong = std.atomic.Value(usize).init(1);
        node.weak = std.atomic.Value(usize).init(1);
        node.value = val;
        return node;
    }

    pub fn incStrong(*_) {
        * = _.strong.fetchAdd(1, .monotonic);
    }

    pub fn decStrong(*_): usize {
        return _.strong.fetchSub(1, .acq_rel) - 1;
    }

    pub fn incWeak(*_) {
        * = _.weak.fetchAdd(1, .monotonic);
    }

    pub fn decWeak(*_): usize {
        return _.weak.fetchSub(1, .acq_rel) - 1;
    }

    pub fn strongCount(): usize {
        return _.strong.load(.acquire);
    }

    pub fn weakCount(): usize {
        const w = _.weak.load(.acquire);
        return if (w > 0) w - 1 else 0;
    }

    pub fn isUnique(): bool {
        return _.strong.load(.acquire) == 1 && _.weak.load(.acquire) == 1;
    }
}

/// Typed atomic reference-counted handle (`alloc::sync::Arc<T>` equivalent).
pub struct ArcBox<T> {
    inner: *ArcInner<T>;
    alloc: std.mem.Allocator;

    pub static fn new(alloc: std.mem.Allocator, val: T): !ArcBox<T> {
        const node = try ArcInner<T>.create(alloc, val);
        return ArcBox<T>{ inner: node, alloc: alloc };
    }

    pub static fn fromErased(alloc: std.mem.Allocator, raw: ErasedPtr): ArcBox<T> {
        const ptr: *ArcInner<T> = unsafe { @ptrFromInt(raw.addr()) };
        return ArcBox<T>{ inner: ptr, alloc: alloc };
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

    pub fn weakCount(): usize {
        return _.inner.weakCount();
    }

    pub fn isUnique(): bool {
        return _.inner.isUnique();
    }

    /// Clones the handle by atomically incrementing the strong reference count.
    pub fn clone(): ArcBox<T> {
        _.inner.incStrong();
        return ArcBox<T>{ inner: _.inner, alloc: _.alloc };
    }

    /// Returns a mutable pointer to the inner value if this is the unique owner.
    pub fn getMut(*_): (*T)? {
        if (_.inner.isUnique()) {
            return &_.inner.value;
        }
        return null;
    }

    /// Copy-on-write mutable access: if shared (`strong > 1`), clones the inner value
    /// into a fresh `ArcInner<T>` allocation and atomically decrements the old count.
    pub fn makeMut(*_): !*T {
        if (_.inner.strongCount() > 1) {
            const copy_val = _.inner.value;
            const fresh = try ArcInner<T>.create(_.alloc, copy_val);
            const rem = _.inner.decStrong();
            if (rem == 0) {
                const wrem = _.inner.decWeak();
                if (wrem == 0) {
                    unsafe { _.alloc.destroy(_.inner); }
                }
            }
            _.inner = fresh;
        }
        return &_.inner.value;
    }

    /// Attempts to unwrap the inner `T` if `strongCount() == 1`, freeing the control block.
    /// Returns `null` if other strong references exist.
    pub fn tryUnwrap(*_): T? {
        if (_.inner.strong.cmpxchgStrong(1, 0, .acq_rel, .monotonic) != null) {
            return null;
        }
        const val = _.inner.value;
        const wrem = _.inner.decWeak();
        if (wrem == 0) {
            unsafe { _.alloc.destroy(_.inner); }
        }
        return val;
    }

    /// Atomically decrements the strong count and frees the control block when it reaches 0.
    pub fn deinit(*_) {
        const rem = _.inner.decStrong();
        if (rem == 0) {
            const wrem = _.inner.decWeak();
            if (wrem == 0) {
                unsafe { _.alloc.destroy(_.inner); }
            }
        }
    }
}

/// Type constructor tag for atomic `Arc` shared pointers (`archery::ArcK`).
pub struct ArcK {
    ptr: ErasedPtr = ErasedPtr.nullPtr();

    pub const KIND: PointerKindTag = PointerKindTag.Arc;
    pub const IS_THREAD_SAFE: bool = true;
    pub const SUPPORTS_WEAK: bool = true;

    pub static fn kindTag(): PointerKindTag {
        return PointerKindTag.Arc;
    }

    pub static fn debugName(): []const u8 {
        return "ArcK";
    }

    pub static fn fromRaw(raw: ErasedPtr): ArcK {
        return ArcK{ ptr: raw };
    }

    pub fn rawPtr(): ErasedPtr {
        return _.ptr;
    }

    pub fn isNull(): bool {
        return _.ptr.isNull();
    }
}

/// Typed low-level operations for `ArcK` on a concrete element type `T`.
pub struct ArcKindOps<T> {
    pub static fn allocNew(alloc: std.mem.Allocator, val: T): !ErasedPtr {
        const box = try ArcBox<T>.new(alloc, val);
        return box.intoErased();
    }

    pub static fn cloneRaw(alloc: std.mem.Allocator, raw: ErasedPtr): ErasedPtr {
        const box = ArcBox<T>.fromErased(alloc, raw);
        return box.clone().intoErased();
    }

    pub static fn asPtrRaw(alloc: std.mem.Allocator, raw: ErasedPtr): *const T {
        return ArcBox<T>.fromErased(alloc, raw).asPtr();
    }

    pub static fn derefRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T {
        return ArcBox<T>.fromErased(alloc, raw).deref();
    }

    pub static fn strongCountRaw(alloc: std.mem.Allocator, raw: ErasedPtr): usize {
        return ArcBox<T>.fromErased(alloc, raw).strongCount();
    }

    pub static fn getMutRaw(alloc: std.mem.Allocator, raw: ErasedPtr): (*T)? {
        let box = ArcBox<T>.fromErased(alloc, raw);
        return box.getMut();
    }

    pub static fn makeMutRaw(alloc: std.mem.Allocator, raw: *ErasedPtr): !*T {
        let box = ArcBox<T>.fromErased(alloc, raw.*);
        const p = try box.makeMut();
        raw.* = box.intoErased();
        return p;
    }

    pub static fn tryUnwrapRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T? {
        let box = ArcBox<T>.fromErased(alloc, raw);
        return box.tryUnwrap();
    }

    pub static fn dropRaw(alloc: std.mem.Allocator, raw: ErasedPtr) {
        let box = ArcBox<T>.fromErased(alloc, raw);
        box.deinit();
    }
}
