// packages/v-frame/src/plane/aligned.cp
// SIMD-friendly aligned contiguous buffer (64-byte aligned on native targets, 8-byte on non-WASI wasm32).
const std = @import("std");
const builtin = @import("builtin");

/// Minimum data alignment in bytes to aid SIMD vectorization.
pub const DATA_ALIGNMENT: usize = if (builtin.cpu.arch == .wasm32 and builtin.os.tag != .wasi) 8 else 64;

/// Effective alignment in bytes for element type `T`: `max(DATA_ALIGNMENT, @alignOf(T))`.
pub fn effectiveAlignment(comptime T: type): usize {
    const t_align = @alignOf(T);
    return if (t_align > DATA_ALIGNMENT) t_align else DATA_ALIGNMENT;
}

/// Contiguous, SIMD-aligned heap buffer owning `len` elements of type `T`.
pub fn AlignedData(comptime T: type): type {
    const ALIGN_BYTES: usize = effectiveAlignment(T);

    return struct {
        const Self = @This();
        const ZIG_ALIGN = std.mem.Alignment.fromByteUnits(ALIGN_BYTES);
        buf: []align(ALIGN_BYTES) T,
        alloc: std.mem.Allocator,

        /// Allocate `count` zero-initialized elements with `ALIGN_BYTES` alignment.
        pub static fn new(alloc: std.mem.Allocator, count: usize): !Self {
            if (count == 0) {
                return Self{ .buf = &.{}, .alloc = alloc };
            }
            const mem = alloc.alignedAlloc(T, ZIG_ALIGN, count)?;
            @memset(mem, 0);
            return Self{ .buf = mem, .alloc = alloc };
        }

        /// Allocate `count` uninitialized elements with `ALIGN_BYTES` alignment.
        pub static fn newUninit(alloc: std.mem.Allocator, count: usize): !Self {
            if (count == 0) {
                return Self{ .buf = &.{}, .alloc = alloc };
            }
            const mem = alloc.alignedAlloc(T, ZIG_ALIGN, count)?;
            return Self{ .buf = mem, .alloc = alloc };
        }

        /// Allocate `count` elements filled with `fill_val`.
        pub static fn newFilled(alloc: std.mem.Allocator, count: usize, fill_val: T): !Self {
            let ad = Self.newUninit(alloc, count)?;
            if (count > 0) {
                @memset(ad.buf, fill_val);
            }
            return ad;
        }

        /// Release the aligned allocation.
        pub fn deinit(*_) {
            if (_.buf.len > 0) {
                unsafe { _.alloc.free(_.buf); }
                _.buf = &.{};
            }
        }

        /// Deep-clone into a new aligned allocation using the same allocator.
        pub fn clone(): !Self {
            let copy = Self.newUninit(_.alloc, _.buf.len)?;
            if (_.buf.len > 0) {
                @memcpy(copy.buf, _.buf);
            }
            return copy;
        }

        pub fn len(): usize {
            return _.buf.len;
        }

        pub fn isEmpty(): bool {
            return _.buf.len == 0;
        }

        pub fn byteLen(): usize {
            return _.buf.len * @sizeOf(T);
        }

        pub fn alignment(): usize {
            return ALIGN_BYTES;
        }

        /// Verify at runtime that the backing pointer satisfies `ALIGN_BYTES` alignment.
        pub fn isProperlyAligned(): bool {
            if (_.buf.len == 0) return true;
            const addr = unsafe { @intFromPtr(_.buf.ptr) };
            return (addr % ALIGN_BYTES) == 0;
        }

        pub fn slice(): []const T {
            return _.buf;
        }

        pub fn sliceMut(*_): []T {
            return _.buf;
        }

        pub fn get(idx: usize): T? {
            if (idx >= _.buf.len) return null;
            return _.buf[idx];
        }

        pub fn getMut(*_, idx: usize): (*T)? {
            if (idx >= _.buf.len) return null;
            return &_.buf[idx];
        }

        pub fn set(*_, idx: usize, val: T): bool {
            if (idx >= _.buf.len) return false;
            _.buf[idx] = val;
            return true;
        }

        pub fn eql(other: Self): bool {
            if (_.buf.len != other.buf.len) return false;
            return std.mem.eql(T, _.buf, other.buf);
        }
    };
}
