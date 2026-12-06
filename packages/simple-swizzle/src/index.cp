// Source: npm/simple-swizzle@0.2.4 (https://github.com/qix-/node-simple-swizzle, MIT) | Upstream LOC: 29 -> CP LOC: 140 (482.8%)

const std = @import("std");

/// Scalar value carried inside a swizzled argument list.
pub const SwizzleValue = union(enum) {
    int: i64,
    float: f64,
    boolean: bool,
    str: []const u8,
    null_val: void,

    /// Compares two `SwizzleValue` instances for equality.
    pub fn eql(other: SwizzleValue): bool {
        return switch (_) {
            .int => |a| switch (other) {
                .int => |b| a == b,
                else => false,
            },
            .float => |a| switch (other) {
                .float => |b| a == b,
                else => false,
            },
            .boolean => |a| switch (other) {
                .boolean => |b| a == b,
                else => false,
            },
            .str => |a| switch (other) {
                .str => |b| std.mem.eql(u8, a, b),
                else => false,
            },
            .null_val => switch (other) {
                .null_val => true,
                else => false,
            },
        };
    }
};

/// An argument passed to `swizzle`: either a single scalar value or an array-like
/// slice of scalar values (1:1 mirror of `is-arrayish` discrimination in `simple-swizzle`).
pub const SwizzleArg = union(enum) {
    scalar: SwizzleValue,
    arrayish: []const SwizzleValue,

    /// Convenience constructor for an integer scalar argument.
    pub static fn fromInt(v: i64): SwizzleArg {
        return SwizzleArg{ .scalar = SwizzleValue{ .int = v } };
    }

    /// Convenience constructor for a floating-point scalar argument.
    pub static fn fromFloat(v: f64): SwizzleArg {
        return SwizzleArg{ .scalar = SwizzleValue{ .float = v } };
    }

    /// Convenience constructor for a boolean scalar argument.
    pub static fn fromBool(v: bool): SwizzleArg {
        return SwizzleArg{ .scalar = SwizzleValue{ .boolean = v } };
    }

    /// Convenience constructor for a string scalar argument.
    pub static fn fromStr(v: []const u8): SwizzleArg {
        return SwizzleArg{ .scalar = SwizzleValue{ .str = v } };
    }

    /// Convenience constructor for a null scalar argument.
    pub static fn fromNull(): SwizzleArg {
        return SwizzleArg{ .scalar = SwizzleValue{ .null_val = {} } };
    }

    /// Convenience constructor for an array-like argument.
    pub static fn fromSlice(items: []const SwizzleValue): SwizzleArg {
        return SwizzleArg{ .arrayish = items };
    }
};

/// Returns `true` if `arg` is array-like (mirror of `is-arrayish` check in `simple-swizzle`).
pub fn isArrayish(arg: SwizzleArg): bool {
    return switch (arg) {
        .arrayish => true,
        .scalar => false,
    };
}

/// Flattens a slice of `SwizzleArg` one level deep, expanding any array-like argument
/// into the output slice while keeping scalar arguments intact.
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn swizzle(allocator: std.mem.Allocator, args: []const SwizzleArg): ![]SwizzleValue {
    let total_len: usize = 0;
    for (arg of args) {
        switch (arg) {
            .arrayish => |items| {
                total_len += items.len;
            },
            .scalar => {
                total_len += 1;
            },
        }
    }

    let results = try allocator.alloc(SwizzleValue, total_len);
    let idx: usize = 0;
    for (arg of args) {
        if (isArrayish(arg)) {
            const items = arg.arrayish;
            for (item of items) {
                results[idx] = item;
                idx += 1;
            }
        } else {
            results[idx] = arg.scalar;
            idx += 1;
        }
    }
    return results;
}

/// Generic wrapper returned by `wrap` (1:1 mirror of `swizzle.wrap(fn)`).
/// Invoking `.call(allocator, args)` swizzles `args`, passes the flattened slice
/// to the wrapped function, and frees the temporary swizzled buffer automatically.
pub fn Wrapped(comptime Ret: type): type {
    return struct {
        pub handler: *const fn ([]const SwizzleValue): Ret,

        /// Swizzles `args` and invokes the wrapped function with the flattened slice.
        pub fn call(allocator: std.mem.Allocator, args: []const SwizzleArg): !Ret {
            let swizzled = try swizzle(allocator, args);
            defer allocator.free(swizzled);
            return _.handler(swizzled);
        }
    };
}

/// Wraps a function that accepts a flat `[]const SwizzleValue` so it can be called
/// with arbitrary mixed scalar/arrayish `[]const SwizzleArg` inputs (1:1 mirror of `swizzle.wrap`).
pub fn wrap(comptime Ret: type, handler: *const fn ([]const SwizzleValue): Ret): Wrapped(Ret) {
    return Wrapped(Ret){
        .handler = handler,
    };
}
