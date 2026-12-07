// Source: crates.io/array-init@2.1.0 (https://github.com/Manishearth/array-init/, MIT OR Apache-2.0) | Upstream LOC: 348 -> CP LOC: 352 (101.1%)

//! The `array-init` package allows you to initialize fixed-size arrays
//! with an initializer function or stateful context that will be called
//! once for each element until the array is filled.
//!
//! This way you do not need to default-fill an array before running
//! initializers. Care is taken not to leak memory if initialization fails
//! midway: when element type `T` defines a `deinit` cleanup method, all
//! previously initialized elements are cleaned up automatically on error.
//!
//! # Examples
//!
//! ```cp
//! import { arrayInit, fromIter, fromIterReversed, tryArrayInit, mapArrayInit } from "array-init";
//!
//! fn square(i: usize) -> u32 {
//!     return @as(u32, @intCast(i * i));
//! }
//! const squares = arrayInit(u32, 10, square);
//! ```

const std = @import("std");

/// Initialization direction mirroring upstream `try_array_init_impl<..., D>`.
pub enum InitDirection {
    /// Fill indices `0, 1, ..., N - 1`.
    Forward,
    /// Fill indices `N - 1, N - 2, ..., 0`.
    Backward,
}

/// Comptime predicate returning `true` when `T` exposes a parameterless `deinit`
/// method (the CP equivalent of Rust's `core::mem::needs_drop::<T>()`).
pub fn needsDrop(comptime T: type) -> bool {
    const info = @typeInfo(T);
    return switch (info) {
        .@"struct", .@"union", .@"enum" => @hasDecl(T, "deinit"),
        else => false,
    };
}

/// RAII cleanup guard for partially initialized array slices.
///
/// Mirrors upstream `UnsafeDropSliceGuard<Item>`. When `disarm()` is not called
/// before scope exit (for example because an initializer returned an error),
/// `drop()` invokes `deinit()` on every element in `[start_index .. start_index + initialized_count)`.
pub fn DropSliceGuard(comptime Item: type, comptime N: usize) -> type {
    return struct {
        array_ptr: *[N]Item,
        start_index: usize,
        initialized_count: usize,
        active: bool,

        const Self = @This();

        /// Creates a new active guard covering zero initialized elements.
        pub static fn init(array_ptr: *[N]Item, dir: InitDirection) -> Self {
            const start: usize = if (dir == InitDirection.Backward) N else 0;
            return Self {
                array_ptr: array_ptr,
                start_index: start,
                initialized_count: 0,
                active: true,
            };
        }

        /// Records that one additional element has been initialized.
        pub fn recordOne(*_, dir: InitDirection) {
            if (dir == InitDirection.Backward) {
                _.start_index -= 1;
            }
            _.initialized_count += 1;
        }

        /// Disarms the guard once all `N` elements are initialized and ownership
        /// transfers to the caller (mirrors `mem::forget(panic_guard)`).
        pub fn disarm(*_) {
            _.active = false;
        }

        /// Runs `deinit()` on every initialized element if the guard is still active.
        pub fn drop(*_) {
            if (!_.active) {
                return;
            }
            if (comptime needsDrop(Item)) {
                let idx: usize = 0;
                while (idx < _.initialized_count) : (idx += 1) {
                    _.array_ptr[_.start_index + idx].deinit();
                }
            }
            _.active = false;
        }
    };
}

/// Initialize an array given an initializer function `fn(usize) -> T`.
///
/// The initializer is given the index `0 .. N - 1` of each element and is
/// always called in ascending index order.
pub fn arrayInit(comptime T: type, comptime N: usize, initializer: anytype) -> [N]T {
    let arr: [N]T = undefined;
    let i: usize = 0;
    while (i < N) : (i += 1) {
        arr[i] = initializer(i);
    }
    return arr;
}

/// Rust-style snake_case alias for `arrayInit`.
pub fn array_init(comptime T: type, comptime N: usize, initializer: anytype) -> [N]T {
    return arrayInit(T, N, initializer);
}

/// Initialize an array given a stateful context pointer and initializer
/// function `fn(ctx, usize) -> T`.
///
/// Mirrors Rust closures that mutate captured state (such as Fibonacci
/// generators). Elements are guaranteed to be initialized from `0` to `N - 1`.
pub fn arrayInitWithCtx(comptime T: type, comptime N: usize, ctx: anytype, initializer: anytype) -> [N]T {
    let arr: [N]T = undefined;
    let i: usize = 0;
    while (i < N) : (i += 1) {
        arr[i] = initializer(ctx, i);
    }
    return arr;
}

/// Initialize an array given an iterator whose `.next()` returns `?T`.
///
/// Iterates until the array is full or the iterator is exhausted. Returns
/// `null` if the iterator is exhausted before all `N` elements are filled.
/// Once the array is full, extra elements from the iterator are not consumed.
pub fn fromIter(comptime T: type, comptime N: usize, iter_ptr: anytype) -> ([N]T)? {
    return fromIterImpl(T, N, InitDirection.Forward, iter_ptr);
}

/// Rust-style snake_case alias for `fromIter`.
pub fn from_iter(comptime T: type, comptime N: usize, iter_ptr: anytype) -> ([N]T)? {
    return fromIter(T, N, iter_ptr);
}

/// Initialize an array in reverse given an iterator whose `.next()` returns `?T`.
///
/// Fills from index `N - 1` down to `0`. Returns `null` if the iterator is
/// exhausted before all `N` elements are filled.
pub fn fromIterReversed(comptime T: type, comptime N: usize, iter_ptr: anytype) -> ([N]T)? {
    return fromIterImpl(T, N, InitDirection.Backward, iter_ptr);
}

/// Rust-style snake_case alias for `fromIterReversed`.
pub fn from_iter_reversed(comptime T: type, comptime N: usize, iter_ptr: anytype) -> ([N]T)? {
    return fromIterReversed(T, N, iter_ptr);
}

/// Internal directional iterator initializer with automatic partial cleanup.
fn fromIterImpl(
    comptime T: type,
    comptime N: usize,
    comptime dir: InitDirection,
    iter_ptr: anytype,
) -> ([N]T)? {
    let arr: [N]T = undefined;
    if (comptime !needsDrop(T)) {
        let i: usize = 0;
        while (i < N) : (i += 1) {
            const val = iter_ptr.next() orelse return null;
            const slot: usize = if (dir == InitDirection.Backward) (N - 1 - i) else i;
            arr[slot] = val;
        }
        return arr;
    }

    let guard = DropSliceGuard(T, N).init(&arr, dir);
    defer guard.drop();

    let i: usize = 0;
    while (i < N) : (i += 1) {
        const val = iter_ptr.next() orelse return null;
        const slot: usize = if (dir == InitDirection.Backward) (N - 1 - i) else i;
        arr[slot] = val;
        guard.recordOne(dir);
    }

    guard.disarm();
    return arr;
}

/// Initialize an array given a fallible initializer function `fn(usize) -> !T`.
///
/// The initializer is given the index (between `0` and `N - 1` inclusive) and
/// returns an error union. If any call fails, previously initialized elements
/// with a `deinit()` method are cleaned up before returning the error.
pub fn tryArrayInit(comptime T: type, comptime N: usize, initializer: anytype) -> ![N]T {
    return tryArrayInitImpl(T, N, InitDirection.Forward, initializer);
}

/// Rust-style snake_case alias for `tryArrayInit`.
pub fn try_array_init(comptime T: type, comptime N: usize, initializer: anytype) -> ![N]T {
    return tryArrayInit(T, N, initializer);
}

/// Initialize an array given a stateful context and fallible initializer
/// `fn(ctx, usize) -> !T`.
pub fn tryArrayInitWithCtx(
    comptime T: type,
    comptime N: usize,
    ctx: anytype,
    initializer: anytype,
) -> ![N]T {
    return tryArrayInitCtxImpl(T, N, InitDirection.Forward, ctx, initializer);
}

/// Internal directional fallible initializer without context.
fn tryArrayInitImpl(
    comptime T: type,
    comptime N: usize,
    comptime dir: InitDirection,
    initializer: anytype,
) -> ![N]T {
    let arr: [N]T = undefined;
    if (comptime !needsDrop(T)) {
        let i: usize = 0;
        while (i < N) : (i += 1) {
            const val = try initializer(i);
            const slot: usize = if (dir == InitDirection.Backward) (N - 1 - i) else i;
            arr[slot] = val;
        }
        return arr;
    }

    let guard = DropSliceGuard(T, N).init(&arr, dir);
    defer guard.drop();

    let i: usize = 0;
    while (i < N) : (i += 1) {
        const val = try initializer(i);
        const slot: usize = if (dir == InitDirection.Backward) (N - 1 - i) else i;
        arr[slot] = val;
        guard.recordOne(dir);
    }

    guard.disarm();
    return arr;
}

/// Internal directional fallible initializer with stateful context.
fn tryArrayInitCtxImpl(
    comptime T: type,
    comptime N: usize,
    comptime dir: InitDirection,
    ctx: anytype,
    initializer: anytype,
) -> ![N]T {
    let arr: [N]T = undefined;
    if (comptime !needsDrop(T)) {
        let i: usize = 0;
        while (i < N) : (i += 1) {
            const val = try initializer(ctx, i);
            const slot: usize = if (dir == InitDirection.Backward) (N - 1 - i) else i;
            arr[slot] = val;
        }
        return arr;
    }

    let guard = DropSliceGuard(T, N).init(&arr, dir);
    defer guard.drop();

    let i: usize = 0;
    while (i < N) : (i += 1) {
        const val = try initializer(ctx, i);
        const slot: usize = if (dir == InitDirection.Backward) (N - 1 - i) else i;
        arr[slot] = val;
        guard.recordOne(dir);
    }

    guard.disarm();
    return arr;
}

/// Initialize an array given a source array and a mapping function `fn(*const U) -> T`.
///
/// The size of the source array is the same as the size of the returned array.
/// Elements are mapped in order from index `0` to `N - 1`.
pub fn mapArrayInit(
    comptime T: type,
    comptime U: type,
    comptime N: usize,
    source: *const [N]U,
    mapper: anytype,
) -> [N]T {
    let arr: [N]T = undefined;
    let i: usize = 0;
    while (i < N) : (i += 1) {
        arr[i] = mapper(&source[i]);
    }
    return arr;
}

/// Rust-style snake_case alias for `mapArrayInit`.
pub fn map_array_init(
    comptime T: type,
    comptime U: type,
    comptime N: usize,
    source: *const [N]U,
    mapper: anytype,
) -> [N]T {
    return mapArrayInit(T, U, N, source, mapper);
}

/// Initialize an array by mapping each element of `source` with a stateful context.
pub fn mapArrayInitWithCtx(
    comptime T: type,
    comptime U: type,
    comptime N: usize,
    source: *const [N]U,
    ctx: anytype,
    mapper: anytype,
) -> [N]T {
    let arr: [N]T = undefined;
    let i: usize = 0;
    while (i < N) : (i += 1) {
        arr[i] = mapper(ctx, &source[i]);
    }
    return arr;
}

/// Convenience slice iterator adapter for use with `fromIter` and `fromIterReversed`.
pub fn SliceIter(comptime T: type) -> type {
    return struct {
        items: []const T,
        pos: usize,

        const Self = @This();

        /// Wraps a slice as an iterator yielding each element in order.
        pub static fn init(items: []const T) -> Self {
            return Self { items: items, pos: 0 };
        }

        /// Returns the next element, or `null` when exhausted.
        pub fn next(*_) -> T? {
            if (_.pos >= _.items.len) {
                return null;
            }
            const item = _.items[_.pos];
            _.pos += 1;
            return item;
        }
    };
}
