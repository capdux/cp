// Source: crates.io/alloca@0.4.0 (https://github.com/playXE/alloca-rs, MIT) | Upstream LOC: 96 -> CP LOC: 95 (99.0%)
// Scoped stack-allocated scratch memory (`withAlloca`, `withAllocaZeroed`, `alloca`).

const std = @import("std");

pub const MAX_INLINE_STACK_BYTES: usize = 8192;

pub const AllocaError = error{
    SizeTooLarge,
    OutOfMemory,
};

/// Allocate `size` bytes on the stack (for `size <= 8192`) or fallback allocator,
/// invoke `callback(ctx, memory)` with the uninitialized slice, and return its result.
pub fn withAlloca(
    comptime R: type,
    size: usize,
    ctx: anytype,
    callback: *const fn (@TypeOf(ctx), []u8) R,
): R {
    if (size <= 64) {
        let buf: [64]u8 = undefined;
        return callback(ctx, buf[0..size]);
    }
    if (size <= 512) {
        let buf: [512]u8 = undefined;
        return callback(ctx, buf[0..size]);
    }
    if (size <= 2048) {
        let buf: [2048]u8 = undefined;
        return callback(ctx, buf[0..size]);
    }
    if (size <= MAX_INLINE_STACK_BYTES) {
        let buf: [MAX_INLINE_STACK_BYTES]u8 = undefined;
        return callback(ctx, buf[0..size]);
    }
    const heap = unsafe { std.heap.page_allocator.alloc(u8, size) } catch @panic("alloca OOM");
    defer { unsafe { std.heap.page_allocator.free(heap); } }
    return callback(ctx, heap);
}

/// Same as `withAlloca`, except the memory slice is zero-initialized before calling `callback`.
pub fn withAllocaZeroed(
    comptime R: type,
    size: usize,
    ctx: anytype,
    callback: *const fn (@TypeOf(ctx), []u8) R,
): R {
    if (size <= 64) {
        let buf: [64]u8 = undefined;
        @memset(buf[0..size], 0);
        return callback(ctx, buf[0..size]);
    }
    if (size <= 512) {
        let buf: [512]u8 = undefined;
        @memset(buf[0..size], 0);
        return callback(ctx, buf[0..size]);
    }
    if (size <= 2048) {
        let buf: [2048]u8 = undefined;
        @memset(buf[0..size], 0);
        return callback(ctx, buf[0..size]);
    }
    if (size <= MAX_INLINE_STACK_BYTES) {
        let buf: [MAX_INLINE_STACK_BYTES]u8 = undefined;
        @memset(buf[0..size], 0);
        return callback(ctx, buf[0..size]);
    }
    const heap = unsafe { std.heap.page_allocator.alloc(u8, size) } catch @panic("alloca OOM");
    defer { unsafe { std.heap.page_allocator.free(heap); } }
    @memset(heap, 0);
    return callback(ctx, heap);
}

/// Allocate an uninitialized slot for a single value of type `T` on the stack and pass `*T` to `callback`.
pub fn alloca(
    comptime T: type,
    comptime R: type,
    ctx: anytype,
    callback: *const fn (@TypeOf(ctx), *T) R,
): R {
    let slot: T = undefined;
    return callback(ctx, &slot);
}

/// Allocate a zeroed slot for `T` on the stack and pass `*T` to `callback`.
pub fn allocaZeroed(
    comptime T: type,
    comptime R: type,
    ctx: anytype,
    callback: *const fn (@TypeOf(ctx), *T) R,
): R {
    let slot: T = std.mem.zeroes(T);
    return callback(ctx, &slot);
}
