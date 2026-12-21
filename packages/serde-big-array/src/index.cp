// Source: crates.io/serde-big-array@0.5.1 (https://github.com/est31/serde-big-array, MIT OR Apache-2.0) | Upstream LOC: 277 -> CP LOC: 311 (112.3%)
// Fixed-size big array `[N]T` serialization/deserialization & `Array(N, T)` wrapper.

const std = @import("std");
import { JSON, JsonValue, JsonTag } from "cap:json";

pub error BigArrayError {
    ExpectedArray,
    InvalidLength,
    InvalidElement,
    Overflow,
    OutOfMemory,
}

/// Tracks a partially initialized fixed-size array `[N]T` during deserialization
/// or default construction, mirroring Rust's `PartiallyInitialized<T, N>`.
pub fn PartiallyInitialized(comptime T: type, comptime N: usize): type {
    return struct {
        const Self = @This();
        buf: [N]T,
        initialized: usize,

        pub static fn init(): Self {
            return .{
                .buf = undefined,
                .initialized = 0,
            };
        }

        pub fn push(*_, val: T): void! {
            if (_.initialized >= N) {
                return BigArrayError.InvalidLength;
            }
            _.buf[_.initialized] = val;
            _.initialized += 1;
        }

        pub fn count(): usize {
            return _.initialized;
        }

        pub fn isComplete(): bool {
            return _.initialized == N;
        }

        pub fn assumeInit(): [N]T! {
            if (_.initialized != N) {
                return BigArrayError.InvalidLength;
            }
            return _.buf;
        }

        /// Releases any already-initialized heap-allocated elements if `T` exposes
        /// a `deinit(allocator)` method, preventing leaks on partial decode failure.
        pub fn rollback(*_, allocator: std.mem.Allocator) {
            if (@typeInfo(T) == .@"struct" and @hasDecl(T, "deinit")) {
                let i = _.initialized;
                while (i > 0) {
                    i -= 1;
                    _.buf[i].deinit(allocator);
                }
            }
            _.initialized = 0;
        }
    };
}

/// Serializes a single value `val: T` into an `ArrayList(u8)` JSON buffer.
pub fn writeJsonElement(comptime T: type, allocator: std.mem.Allocator, out: *std.ArrayList(u8), val: T): void! {
    if (@typeInfo(T) == .@"struct" and @hasDecl(T, "writeJsonTo")) {
        try val.writeJsonTo(allocator, out);
        return;
    }
    switch (@typeInfo(T)) {
        .bool => {
            try out.appendSlice(allocator, if (val) "true" else "false");
        },
        .int => {
            let num_buf: [64]u8 = undefined;
            const s = try std.fmt.bufPrint(&num_buf, "{d}", .{val});
            try out.appendSlice(allocator, s);
        },
        .float => {
            let num_buf: [64]u8 = undefined;
            const s = try std.fmt.bufPrint(&num_buf, "{d}", .{val});
            try out.appendSlice(allocator, s);
        },
        .array => |arr_info| {
            try out.append(allocator, '[');
            for (i of 0..arr_info.len) {
                if (i > 0) try out.append(allocator, ',');
                try writeJsonElement(arr_info.child, allocator, out, val[i]);
            }
            try out.append(allocator, ']');
        },
        .optional => |opt_info| {
            if (inner := val) {
                try writeJsonElement(opt_info.child, allocator, out, inner);
            } else {
                try out.appendSlice(allocator, "null");
            }
        },
        .pointer => |ptr_info| {
            if (ptr_info.size == .slice and ptr_info.child == u8) {
                try out.append(allocator, '"');
                for (c of val) {
                    if (c == '"' or c == '\\') {
                        try out.append(allocator, '\\');
                        try out.append(allocator, c);
                    } else if (c == '\n') {
                        try out.appendSlice(allocator, "\\n");
                    } else if (c == '\r') {
                        try out.appendSlice(allocator, "\\r");
                    } else if (c == '\t') {
                        try out.appendSlice(allocator, "\\t");
                    } else {
                        try out.append(allocator, c);
                    }
                }
                try out.append(allocator, '"');
            } else {
                return BigArrayError.InvalidElement;
            }
        },
        else => {
            const encoded = try JSON.stringify(allocator, val);
            defer { unsafe { allocator.free(encoded); } }
            try out.appendSlice(allocator, encoded);
        },
    }
}

/// Decodes a single `JsonValue` into type `T`.
pub fn decodeJsonElement(comptime T: type, allocator: std.mem.Allocator, jv: JsonValue): T! {
    if (@typeInfo(T) == .@"struct" and @hasDecl(T, "deserializeFromJsonValue")) {
        return T.deserializeFromJsonValue(allocator, jv);
    }
    switch (@typeInfo(T)) {
        .bool => {
            if (jv.tag == .Bool) return jv.bool_val;
            return BigArrayError.InvalidElement;
        },
        .int => {
            if (jv.tag == .Number and @floor(jv.num_val) == jv.num_val) {
                const iv: i64 = @intFromFloat(jv.num_val);
                return std.math.cast(T, iv) orelse return BigArrayError.Overflow;
            }
            return BigArrayError.InvalidElement;
        },
        .float => {
            if (jv.tag == .Number) return @floatCast(jv.num_val);
            return BigArrayError.InvalidElement;
        },
        .array => |arr_info| {
            return BigArray(arr_info.len, arr_info.child).deserializeFromJsonValue(allocator, jv);
        },
        .optional => |opt_info| {
            if (jv.tag == .Null) return @as(T, null);
            return try decodeJsonElement(opt_info.child, allocator, jv);
        },
        .pointer => |ptr_info| {
            if (ptr_info.size == .slice and ptr_info.child == u8) {
                if (jv.tag == .String) {
                    return try unsafe { allocator.dupe(u8, jv.str_val) };
                }
                return BigArrayError.InvalidElement;
            }
            return BigArrayError.InvalidElement;
        },
        else => return BigArrayError.InvalidElement,
    }
}

/// The big array serialization helper type for fixed-size `[N]T` arrays of any length `N`.
pub fn BigArray(comptime N: usize, comptime T: type): type {
    return struct {
        pub const length: usize = N;
        pub const Element = T;

        pub static fn expecting(): []const u8 {
            return std.fmt.comptimePrint("an array of length {d}", .{N});
        }

        pub static fn writeJsonTo(allocator: std.mem.Allocator, arr: *const [N]T, out: *std.ArrayList(u8)): void! {
            try out.append(allocator, '[');
            for (i of 0..N) {
                if (i > 0) try out.append(allocator, ',');
                try writeJsonElement(T, allocator, out, arr.*[i]);
            }
            try out.append(allocator, ']');
        }

        pub static fn serializeJson(allocator: std.mem.Allocator, arr: *const [N]T): []u8! {
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(allocator);
            try writeJsonTo(allocator, arr, &out);
            return out.toOwnedSlice(allocator);
        }

        pub static fn deserializeFromJsonValue(allocator: std.mem.Allocator, jv: JsonValue): [N]T! {
            if (jv.tag != .Array) {
                return BigArrayError.ExpectedArray;
            }
            if (jv.arr_val.len != N) {
                return BigArrayError.InvalidLength;
            }
            let partial = PartiallyInitialized(T, N).init();
            errdefer partial.rollback(allocator);
            for (i of 0..N) {
                const elem = try decodeJsonElement(T, allocator, jv.arr_val[i]);
                try partial.push(elem);
            }
            return try partial.assumeInit();
        }

        pub static fn deserializeJson(allocator: std.mem.Allocator, src: []const u8): [N]T! {
            let parsed = try JSON.parse(allocator, src);
            defer parsed.deinit(allocator);
            return deserializeFromJsonValue(allocator, parsed);
        }
    };
}

/// An array newtype wrapper usable for nested structures (`Array(N, T)`).
pub fn Array(comptime N: usize, comptime T: type): type {
    return struct {
        const Self = @This();
        pub const length: usize = N;
        pub const Element = T;

        items: [N]T,

        pub static fn init(items: [N]T): Self {
            return .{ .items = items };
        }

        pub static fn splat(val: T): Self {
            let buf: [N]T = undefined;
            for (i of 0..N) {
                buf[i] = val;
            }
            return .{ .items = buf };
        }

        pub static fn default(): Self {
            return .{ .items = std.mem.zeroes([N]T) };
        }

        pub static fn fromSlice(slice: []const T): Self! {
            if (slice.len != N) return BigArrayError.InvalidLength;
            let buf: [N]T = undefined;
            for (i of 0..N) {
                buf[i] = slice[i];
            }
            return .{ .items = buf };
        }

        pub fn len(): usize {
            * = _;
            return N;
        }

        pub fn asSlice(): []const T {
            return &_.items;
        }

        pub fn asSliceMut(*_): []T {
            return &_.items;
        }

        pub fn get(idx: usize): T {
            return _.items[idx];
        }

        pub fn set(*_, idx: usize, val: T) {
            _.items[idx] = val;
        }

        pub fn eql(other: Self): bool {
            return std.mem.eql(T, &_.items, &other.items);
        }

        pub fn writeJsonTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): void! {
            try BigArray(N, T).writeJsonTo(allocator, &_.items, out);
        }

        pub fn serializeJson(allocator: std.mem.Allocator): []u8! {
            return BigArray(N, T).serializeJson(allocator, &_.items);
        }

        pub static fn deserializeFromJsonValue(allocator: std.mem.Allocator, jv: JsonValue): Self! {
            const arr = try BigArray(N, T).deserializeFromJsonValue(allocator, jv);
            return .{ .items = arr };
        }

        pub static fn deserializeJson(allocator: std.mem.Allocator, src: []const u8): Self! {
            const arr = try BigArray(N, T).deserializeJson(allocator, src);
            return .{ .items = arr };
        }
    };
}

/// Convenience function to serialize any fixed-size `[N]T` array to JSON.
pub fn serializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, arr: *const [N]T): []u8! {
    return BigArray(N, T).serializeJson(allocator, arr);
}

/// Convenience function to deserialize a JSON array into a fixed-size `[N]T`.
pub fn deserializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, src: []const u8): [N]T! {
    return BigArray(N, T).deserializeJson(allocator, src);
}
