// Source: npm/simple-swizzle@0.2.4 (https://github.com/qix-/node-simple-swizzle, MIT) | Upstream LOC: 29 -> CP LOC: 34 (117.2%)
const std = @import("std");

pub fn SwizzleArg(comptime T: type): type { return union(enum) { scalar: T, arrayish: []const T }; }
pub fn isArrayish(comptime T: type, arg: SwizzleArg(T)): bool { return arg == .arrayish; }

pub fn swizzle(comptime T: type, allocator: std.mem.Allocator, args: []const SwizzleArg(T)): ![]T {
    let total: usize = 0;
    for (arg of args) total += switch (arg) { .arrayish => |items| items.len, .scalar => 1 };
    let out = try unsafe { allocator.alloc(T, total) };
    let idx: usize = 0;
    for (arg of args) {
        switch (arg) {
            .arrayish => |items| { @memcpy(out[idx .. idx + items.len], items); idx += items.len; },
            .scalar => |v| { out[idx] = v; idx += 1; },
        }
    }
    return out;
}

pub fn Wrapped(comptime T: type, comptime Ret: type): type {
    return struct {
        pub handler: *const fn ([]const T): Ret,
        pub fn call(allocator: std.mem.Allocator, args: []const SwizzleArg(T)): !Ret {
            let flat = try swizzle(T, allocator, args);
            defer { unsafe { allocator.free(flat); } }
            return _.handler(flat);
        }
    };
}

pub fn wrap(comptime T: type, comptime Ret: type, handler: *const fn ([]const T): Ret): Wrapped(T, Ret) {
    return Wrapped(T, Ret){ .handler = handler };
}
