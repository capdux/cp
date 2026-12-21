// packages/archery/src/rc.cp — Non-atomic reference-counted pointer kind (`RcK`)
// 1:1 port of crates.io/archery@1.2.3 `src/shared_pointer/kind/rc/mod.rs`

import { ErasedPtr, PointerKindTag } from "./erased_ptr.cp";

const std = @import("std");

/// Heap-allocated control block for `RcK`, storing non-atomic strong and weak counts
/// alongside the payload `T`.
pub struct RcInner<T> {
    strong: usize;
    weak: usize;
    value: T;

    pub static fn create(alloc: std.mem.Allocator, val: T): !*RcInner<T> {
        let node = try unsafe { alloc.create(@This()) };
        node.strong = 1;
        node.weak = 1;
        node.value = val;
        return node;
    }

    pub fn incStrong(*_) {
        _.strong += 1;
    }

    pub fn decStrong(*_): usize {
        _.strong -= 1;
        return _.strong;
    }

    pub fn incWeak(*_) {
        _.weak += 1;
    }

    pub fn decWeak(*_): usize {
        _.weak -= 1;
        return _.weak;
    }

    pub fn strongCount(): usize {
        return _.strong;
    }

    pub fn weakCount(): usize {
        return if (_.weak > 0) _.weak - 1 else 0;
    }

    pub fn isUnique(): bool {
        return _.strong == 1 && _.weak == 1;
    }
}

/// Typed non-atomic reference-counted handle (`alloc::rc::Rc<T>` equivalent).
pub struct RcBox<T> {
    inner: *RcInner<T>;
    alloc: std.mem.Allocator;

    pub static fn new(alloc: std.mem.Allocator, val: T): !RcBox<T> {
        const node = try RcInner<T>.create(alloc, val);
        return RcBox<T>{ inner: node, alloc: alloc };
    }

    pub static fn fromErased(alloc: std.mem.Allocator, raw: ErasedPtr): RcBox<T> {
        const ptr: *RcInner<T> = unsafe { @ptrFromInt(raw.addr()) };
        return RcBox<T>{ inner: ptr, alloc: alloc };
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

    /// Clones the handle by incrementing the non-atomic strong reference count.
    pub fn clone(): RcBox<T> {
        _.inner.incStrong();
        return RcBox<T>{ inner: _.inner, alloc: _.alloc };
    }

    /// Returns a mutable pointer to the inner value if this is the unique owner.
    pub fn getMut(*_): (*T)? {
        if (_.inner.isUnique()) {
            return &_.inner.value;
        }
        return null;
    }

    /// Copy-on-write mutable access: if shared (`strong > 1`), clones the inner value
    /// into a fresh `RcInner<T>` allocation and decrements the old reference count.
    pub fn makeMut(*_): !*T {
        if (_.inner.strong > 1) {
            const copy_val = _.inner.value;
            const fresh = try RcInner<T>.create(_.alloc, copy_val);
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
    /// Returns `null` if other strong references exist (without decrementing count).
    pub fn tryUnwrap(*_): T? {
        if (_.inner.strong != 1) return null;
        const val = _.inner.value;
        _.inner.strong = 0;
        const wrem = _.inner.decWeak();
        if (wrem == 0) {
            unsafe { _.alloc.destroy(_.inner); }
        }
        return val;
    }

    /// Decrements the strong reference count and frees the control block when it reaches 0.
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

/// Type constructor tag for non-atomic `Rc` shared pointers (`archery::RcK`).
pub struct RcK {
    ptr: ErasedPtr = ErasedPtr.nullPtr();

    pub const KIND: PointerKindTag = PointerKindTag.Rc;
    pub const IS_THREAD_SAFE: bool = false;
    pub const SUPPORTS_WEAK: bool = true;

    pub static fn kindTag(): PointerKindTag {
        return PointerKindTag.Rc;
    }

    pub static fn debugName(): []const u8 {
        return "RcK";
    }

    pub static fn fromRaw(raw: ErasedPtr): RcK {
        return RcK{ ptr: raw };
    }

    pub fn rawPtr(): ErasedPtr {
        return _.ptr;
    }

    pub fn isNull(): bool {
        return _.ptr.isNull();
    }
}

/// Typed low-level operations for `RcK` on a concrete element type `T`.
pub struct RcKindOps<T> {
    pub static fn allocNew(alloc: std.mem.Allocator, val: T): !ErasedPtr {
        const box = try RcBox<T>.new(alloc, val);
        return box.intoErased();
    }

    pub static fn cloneRaw(alloc: std.mem.Allocator, raw: ErasedPtr): ErasedPtr {
        const box = RcBox<T>.fromErased(alloc, raw);
        return box.clone().intoErased();
    }

    pub static fn asPtrRaw(alloc: std.mem.Allocator, raw: ErasedPtr): *const T {
        return RcBox<T>.fromErased(alloc, raw).asPtr();
    }

    pub static fn derefRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T {
        return RcBox<T>.fromErased(alloc, raw).deref();
    }

    pub static fn strongCountRaw(alloc: std.mem.Allocator, raw: ErasedPtr): usize {
        return RcBox<T>.fromErased(alloc, raw).strongCount();
    }

    pub static fn getMutRaw(alloc: std.mem.Allocator, raw: ErasedPtr): (*T)? {
        let box = RcBox<T>.fromErased(alloc, raw);
        return box.getMut();
    }

    pub static fn makeMutRaw(alloc: std.mem.Allocator, raw: *ErasedPtr): !*T {
        let box = RcBox<T>.fromErased(alloc, raw.*);
        const p = try box.makeMut();
        raw.* = box.intoErased();
        return p;
    }

    pub static fn tryUnwrapRaw(alloc: std.mem.Allocator, raw: ErasedPtr): T? {
        let box = RcBox<T>.fromErased(alloc, raw);
        return box.tryUnwrap();
    }

    pub static fn dropRaw(alloc: std.mem.Allocator, raw: ErasedPtr) {
        let box = RcBox<T>.fromErased(alloc, raw);
        box.deinit();
    }
}
