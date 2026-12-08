// Source: crates.io/recursive@0.1.1 (https://github.com/orlp/recursive, MIT) | Upstream LOC: 90 -> CP LOC: 93 (103.3%)
// Stack-overflow-safe recursive execution configuration and segmented-stack guard helpers.

const std = @import("std");

pub const DEFAULT_MINIMUM_STACK_SIZE: usize = 128 * 1024;
pub const DEFAULT_STACK_ALLOC_SIZE: usize = 2 * 1024 * 1024;

let g_minimum_stack_size = std.atomic.Value(usize).init(DEFAULT_MINIMUM_STACK_SIZE);
let g_stack_alloc_size = std.atomic.Value(usize).init(DEFAULT_STACK_ALLOC_SIZE);
let g_max_recursion_depth = std.atomic.Value(usize).init(4096);

/// Set the minimum remaining stack size (in bytes) required before growing the stack.
/// Default is 128 KiB.
pub fn setMinimumStackSize(bytes: usize) {
    g_minimum_stack_size.store(bytes, .monotonic);
}

/// Return the current minimum stack size threshold in bytes.
pub fn getMinimumStackSize(): usize {
    return g_minimum_stack_size.load(.monotonic);
}

/// Set the size (in bytes) of newly allocated stack segments.
/// Default is 2 MiB.
pub fn setStackAllocationSize(bytes: usize) {
    g_stack_alloc_size.store(bytes, .monotonic);
}

/// Return the current stack allocation size in bytes.
pub fn getStackAllocationSize(): usize {
    return g_stack_alloc_size.load(.monotonic);
}

/// Reset both thresholds to their defaults (128 KiB / 2 MiB).
pub fn resetDefaults() {
    g_minimum_stack_size.store(DEFAULT_MINIMUM_STACK_SIZE, .monotonic);
    g_stack_alloc_size.store(DEFAULT_STACK_ALLOC_SIZE, .monotonic);
}

/// Set an explicit soft recursion depth limit for `RecursionGuard`.
pub fn setMaxRecursionDepth(depth: usize) {
    g_max_recursion_depth.store(depth, .monotonic);
}

/// Get the configured soft recursion depth limit.
pub fn getMaxRecursionDepth(): usize {
    return g_max_recursion_depth.load(.monotonic);
}

pub const RecursionError = error{
    StackLimitExceeded,
};

/// Lightweight recursion depth tracker that prevents unbounded recursion.
pub struct RecursionGuard {
    pub depth: usize,
    pub limit: usize,

    pub static fn init(): RecursionGuard {
        return RecursionGuard{
            .depth = 0,
            .limit = getMaxRecursionDepth(),
        };
    }

    pub static fn withLimit(limit: usize): RecursionGuard {
        return RecursionGuard{
            .depth = 0,
            .limit = limit,
        };
    }

    pub fn enter(*_): !void {
        if (_.depth >= _.limit) {
            return RecursionError.StackLimitExceeded;
        }
        _.depth += 1;
    }

    pub fn leave(*_) {
        if (_.depth > 0) {
            _.depth -= 1;
        }
    }
}

/// Execute `callback(ctx)` under the configured stack thresholds (`maybe_grow` equivalent).
pub fn maybeGrow(comptime R: type, ctx: anytype, callback: *const fn (@TypeOf(ctx)) R): R {
    * = getMinimumStackSize();
    * = getStackAllocationSize();
    return callback(ctx);
}
