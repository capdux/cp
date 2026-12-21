// packages/oneshot/src/loombox.cp
// Owned heap box abstraction mirroring `oneshot/src/loombox.rs` (Box::new, leak, into_raw, from_raw).
// Provides explicit ownership transfer and raw-pointer conversion for heap-allocated channel cores.

const std = @import("std");

/// Heap-allocated owning box with explicit `intoRaw`, `fromRaw`, `leak`, and `deinit`.
/// Mirrors `oneshot::loombox::Box<T>`.
pub fn OwnedBox(comptime T: type): type {
    return struct {
        const Self = @This();

        ptr: (*T)?,
        alloc: std.mem.Allocator,

        /// Allocate a new `T` on the heap using `alloc` and initialize it with `value`.
        pub static fn init(alloc: std.mem.Allocator, value: T): !Self {
            let p = try unsafe { alloc.create(T) };
            p.* = value;
            return Self{
                .ptr = p,
                .alloc = alloc,
            };
        }

        /// Allocate a new `T` on the heap using the default page allocator.
        pub static fn initDefault(value: T): !Self {
            return Self.init(std.heap.page_allocator, value);
        }

        /// Borrow a read-only pointer to the boxed value, or null if already consumed.
        pub fn asPtr(): (*const T)? {
            if (p := _.ptr) {
                return p;
            }
            return null;
        }

        /// Borrow a mutable pointer to the boxed value, or null if already consumed.
        pub fn asMutPtr(*_): (*T)? {
            return _.ptr;
        }

        /// Return `true` if this box currently owns a live allocation.
        pub fn isOwned(): bool {
            return _.ptr != null;
        }

        /// Consume the box and intentionally leak its pointer (`Box::leak`).
        /// The caller becomes responsible for eventually freeing the pointer.
        pub fn leak(*_): *T {
            const p = _.ptr orelse @panic("OwnedBox.leak called on already-consumed box");
            _.ptr = null;
            return p;
        }

        /// Consume the box and return its raw pointer (`Box::into_raw`).
        pub fn intoRaw(*_): (*T)? {
            const p = _.ptr;
            _.ptr = null;
            return p;
        }

        /// Reconstruct an `OwnedBox(T)` from a raw pointer previously returned by `intoRaw`
        /// (`Box::from_raw`).
        pub static fn fromRaw(alloc: std.mem.Allocator, raw: *T): Self {
            return Self{
                .ptr = raw,
                .alloc = alloc,
            };
        }

        /// Move the inner value out of the box and immediately free the heap allocation.
        pub fn intoInner(*_): T {
            const p = _.ptr orelse @panic("OwnedBox.intoInner called on already-consumed box");
            _.ptr = null;
            const val = p.*;
            unsafe { _.alloc.destroy(p); }
            return val;
        }

        /// Replace the boxed value and return the previous value.
        pub fn replace(*_, new_val: T): T {
            const p = _.ptr orelse @panic("OwnedBox.replace called on already-consumed box");
            const old = p.*;
            p.* = new_val;
            return old;
        }

        /// Free the heap allocation if still owned. Safe to call multiple times.
        pub fn deinit(*_) {
            if (p := _.ptr) {
                _.ptr = null;
                unsafe { _.alloc.destroy(p); }
            }
        }
    };
}

/// Non-null typed pointer wrapper mirroring `core::ptr::NonNull<T>` usage in `oneshot`.
pub fn NonNullPtr(comptime T: type): type {
    return struct {
        const Self = @This();
        raw: *T,

        pub static fn init(ptr: *T): Self {
            return Self{ .raw = ptr };
        }

        pub fn asRef(): *const T {
            return _.raw;
        }

        pub fn asMut(): *T {
            return _.raw;
        }

        pub fn toOpaque(): *anyopaque {
            return unsafe { @ptrCast(_.raw) };
        }

        pub static fn fromOpaque(p: *anyopaque): Self {
            const typed: *T = unsafe { @ptrCast(@alignCast(p)) };
            return Self{ .raw = typed };
        }

        pub fn eql(other: Self): bool {
            return _.raw == other.raw;
        }
    };
}
