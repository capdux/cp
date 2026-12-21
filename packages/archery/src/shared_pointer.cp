// packages/archery/src/shared_pointer.cp — Parameterized `SharedPointer<T, P>`
// 1:1 port of crates.io/archery@1.2.3 `src/shared_pointer/mod.rs`

import { ErasedPtr, PointerKindTag } from "./erased_ptr.cp";
import { RcBox, RcK, RcKindOps } from "./rc.cp";
import { ArcBox, ArcK, ArcKindOps } from "./arc.cp";
import { ArcTBox, ArcTK, ArcTKindOps } from "./arct.cp";

const std = @import("std");

/// Result of `SharedPointer.tryUnwrap()`: either `Ok(value)` when unique, or `Err(ptr)` otherwise.
pub struct TryUnwrapResult<T, P> {
    ok: bool;
    value: T = undefined;
    err_ptr: SharedPointer<T, P> = undefined;

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Pointer to shared data with reference-counting parameterized by pointer kind `P`
/// (`RcK`, `ArcK`, or `ArcTK`).
///
/// Mirrors Rust's `archery::SharedPointer<T, P>`: allows writing data structures once
/// and selecting non-atomic (`RcK`), atomic (`ArcK`), or weakless atomic (`ArcTK`)
/// reference counting at instantiation time.
pub struct SharedPointer<T, P> {
    raw: ErasedPtr;
    alloc: std.mem.Allocator;

    /// Allocates a new `SharedPointer<T, P>` containing `val`.
    pub static fn new(alloc: std.mem.Allocator, val: T): !SharedPointer<T, P> {
        const raw = switch (P.KIND) {
            .Rc => try RcKindOps<T>.allocNew(alloc, val),
            .Arc => try ArcKindOps<T>.allocNew(alloc, val),
            .ArcT => try ArcTKindOps<T>.allocNew(alloc, val),
        };
        return SharedPointer<T, P>{ raw: raw, alloc: alloc };
    }

    /// Creates a `SharedPointer<T, P>` from a heap-allocated `*T`, taking ownership
    /// and freeing the source box pointer.
    pub static fn fromBox(alloc: std.mem.Allocator, boxed: *T): !SharedPointer<T, P> {
        const val = boxed.*;
        unsafe { alloc.destroy(boxed); }
        return SharedPointer<T, P>.new(alloc, val);
    }

    /// Creates a `SharedPointer<T, P>` initialized with `std.mem.zeroes(T)`.
    pub static fn default(alloc: std.mem.Allocator): !SharedPointer<T, P> {
        return SharedPointer<T, P>.new(alloc, std.mem.zeroes(T));
    }

    /// Returns the pointer kind tag (`Rc`, `Arc`, or `ArcT`).
    pub fn kindTag(): PointerKindTag {
        return P.KIND;
    }

    /// Returns whether the underlying pointer kind is thread-safe (`ArcK` / `ArcTK`).
    pub fn isThreadSafe(): bool {
        return P.IS_THREAD_SAFE;
    }

    /// Returns the raw const pointer `*const T` to the stored value.
    pub fn asPtr(): *const T {
        return switch (P.KIND) {
            .Rc => RcBox<T>.fromErased(_.alloc, _.raw).asPtr(),
            .Arc => ArcBox<T>.fromErased(_.alloc, _.raw).asPtr(),
            .ArcT => ArcTBox<T>.fromErased(_.alloc, _.raw).asPtr(),
        };
    }

    /// Dereferences and returns the stored value by copy (`Deref` / `Borrow` / `AsRef`).
    pub fn deref(): T {
        return _.asPtr().*;
    }

    /// Alias for `asPtr()`, matching Rust `Borrow::borrow` / `AsRef::as_ref`.
    pub fn borrow(): *const T {
        return _.asPtr();
    }

    /// Alias for `asPtr()`.
    pub fn asRef(): *const T {
        return _.asPtr();
    }

    /// Returns the number of strong pointers to this allocation.
    pub fn strongCount(): usize {
        if (_.raw.isNull()) return 0;
        return switch (P.KIND) {
            .Rc => RcBox<T>.fromErased(_.alloc, _.raw).strongCount(),
            .Arc => ArcBox<T>.fromErased(_.alloc, _.raw).strongCount(),
            .ArcT => ArcTBox<T>.fromErased(_.alloc, _.raw).strongCount(),
        };
    }

    /// Returns true if this is the sole strong reference to the allocation.
    pub fn isUnique(): bool {
        return _.strongCount() == 1;
    }

    /// Clones the `SharedPointer`, incrementing the strong reference count.
    pub fn clone(): SharedPointer<T, P> {
        const next_raw = switch (P.KIND) {
            .Rc => RcBox<T>.fromErased(_.alloc, _.raw).clone().intoErased(),
            .Arc => ArcBox<T>.fromErased(_.alloc, _.raw).clone().intoErased(),
            .ArcT => ArcTBox<T>.fromErased(_.alloc, _.raw).clone().intoErased(),
        };
        return SharedPointer<T, P>{ raw: next_raw, alloc: _.alloc };
    }

    /// Returns a mutable pointer `*T` if there are no other strong (or weak) references.
    pub fn getMut(*_): (*T)? {
        if (_.raw.isNull()) return null;
        return switch (P.KIND) {
            .Rc => blk: {
                let b = RcBox<T>.fromErased(_.alloc, _.raw);
                break :blk b.getMut();
            },
            .Arc => blk: {
                let b = ArcBox<T>.fromErased(_.alloc, _.raw);
                break :blk b.getMut();
            },
            .ArcT => blk: {
                let b = ArcTBox<T>.fromErased(_.alloc, _.raw);
                break :blk b.getMut();
            },
        };
    }

    /// Copy-on-write mutable access (`SharedPointer::make_mut`).
    /// If other references exist, clones `T` into a new allocation and detaches.
    pub fn makeMut(*_): !*T {
        return switch (P.KIND) {
            .Rc => blk: {
                let b = RcBox<T>.fromErased(_.alloc, _.raw);
                const p = try b.makeMut();
                _.raw = b.intoErased();
                break :blk p;
            },
            .Arc => blk: {
                let b = ArcBox<T>.fromErased(_.alloc, _.raw);
                const p = try b.makeMut();
                _.raw = b.intoErased();
                break :blk p;
            },
            .ArcT => blk: {
                let b = ArcTBox<T>.fromErased(_.alloc, _.raw);
                const p = try b.makeMut();
                _.raw = b.intoErased();
                break :blk p;
            },
        };
    }

    /// Attempts to extract the inner `T` if this is the unique strong reference.
    /// On success, consumes this pointer (sets `raw` to null) and frees the control block.
    /// On failure, returns `TryUnwrapResult` with `ok = false` and `err_ptr = self`.
    pub fn tryUnwrap(*_): TryUnwrapResult<T, P> {
        const unwrapped: T? = switch (P.KIND) {
            .Rc => blk: {
                let b = RcBox<T>.fromErased(_.alloc, _.raw);
                break :blk b.tryUnwrap();
            },
            .Arc => blk: {
                let b = ArcBox<T>.fromErased(_.alloc, _.raw);
                break :blk b.tryUnwrap();
            },
            .ArcT => blk: {
                let b = ArcTBox<T>.fromErased(_.alloc, _.raw);
                break :blk b.tryUnwrap();
            },
        };
        if (val := unwrapped) {
            _.raw = ErasedPtr.nullPtr();
            return TryUnwrapResult<T, P>{ ok: true, value: val };
        }
        return TryUnwrapResult<T, P>{ ok: false, err_ptr: _.* };
    }

    /// Returns true if two `SharedPointer`s point to the exact same underlying payload address.
    pub fn ptrEq(other: SharedPointer<T, P>): bool {
        return unsafe { @intFromPtr(_.asPtr()) } == unsafe { @intFromPtr(other.asPtr()) };
    }

    /// Value equality comparison (`PartialEq`).
    pub fn eq(other: SharedPointer<T, P>): bool {
        return std.meta.eql(_.deref(), other.deref());
    }

    /// Value inequality comparison.
    pub fn ne(other: SharedPointer<T, P>): bool {
        return !_.eq(other);
    }

    /// Formats the payload pointer address as hexadecimal (`fmt::Pointer`).
    pub fn formatPointer(out: []u8): []const u8 {
        const a: usize = unsafe { @intFromPtr(_.asPtr()) };
        return std.fmt.bufPrint(out, "0x{x}", .{a}) catch out[0..0];
    }

    /// Drops this strong reference, freeing the allocation when the count reaches 0.
    pub fn deinit(*_) {
        if (_.raw.isNull()) return;
        const old = _.raw.take();
        switch (P.KIND) {
            .Rc => {
                let b = RcBox<T>.fromErased(_.alloc, old);
                b.deinit();
            },
            .Arc => {
                let b = ArcBox<T>.fromErased(_.alloc, old);
                b.deinit();
            },
            .ArcT => {
                let b = ArcTBox<T>.fromErased(_.alloc, old);
                b.deinit();
            },
        }
    }
}

/// Cross-kind operations (`SharedPointer::ptr_eq<PO>`, `PartialEq<SharedPointer<T, PO>>`).
pub struct CrossKind<T, P, PO> {
    pub static fn ptrEq(a: SharedPointer<T, P>, b: SharedPointer<T, PO>): bool {
        return unsafe { @intFromPtr(a.asPtr()) } == unsafe { @intFromPtr(b.asPtr()) };
    }

    pub static fn eq(a: SharedPointer<T, P>, b: SharedPointer<T, PO>): bool {
        return std.meta.eql(a.deref(), b.deref());
    }
}
