// Value type classification, JSON/JS type guards, and path/pointer utilities for jsonpath-plus.
// Mirrors upstream `src/utils.js`, `src/javascriptTypes.js`, and `src/structuredCloningTypes.js`.
const std = @import("std");

/// Canonical JS/JSON value type tags supported by JSONPath-Plus `@<type>()` selectors.
pub const ValueType = enum {
    scalar,
    boolean_val,
    string_val,
    undefined_val,
    integer_val,
    number_val,
    non_finite,
    object_val,
    array_val,
    null_val,
    other_val,

    pub fn name(): []const u8 {
        return switch (_) {
            .scalar => "scalar",
            .boolean_val => "boolean",
            .string_val => "string",
            .undefined_val => "undefined",
            .integer_val => "integer",
            .number_val => "number",
            .non_finite => "nonFinite",
            .object_val => "object",
            .array_val => "array",
            .null_val => "null",
            .other_val => "other",
        };
    }

    pub static fn fromName(s: []const u8): ValueType? {
        if (std.mem.eql(u8, s, "scalar")) return .scalar;
        if (std.mem.eql(u8, s, "boolean")) return .boolean_val;
        if (std.mem.eql(u8, s, "string")) return .string_val;
        if (std.mem.eql(u8, s, "undefined")) return .undefined_val;
        if (std.mem.eql(u8, s, "integer")) return .integer_val;
        if (std.mem.eql(u8, s, "number")) return .number_val;
        if (std.mem.eql(u8, s, "nonFinite")) return .non_finite;
        if (std.mem.eql(u8, s, "object")) return .object_val;
        if (std.mem.eql(u8, s, "array")) return .array_val;
        if (std.mem.eql(u8, s, "null")) return .null_val;
        if (std.mem.eql(u8, s, "other")) return .other_val;
        return null;
    }
};

/// Return the `Object.prototype.toString.call(v)` tag name for a `std.json.Value`
/// (mirrors `src/utils.js:toStringTag`).
pub fn toStringTag(jv: std.json.Value): []const u8 {
    return switch (jv) {
        .null => "Null",
        .bool => "Boolean",
        .integer, .float, .number_string => "Number",
        .string => "String",
        .array => "Array",
        .object => "Object",
    };
}

/// Return true if `jv` is a JSON scalar (null, boolean, number, or string).
pub fn isScalar(jv: std.json.Value): bool {
    return switch (jv) {
        .null, .bool, .integer, .float, .number_string, .string => true,
        .array, .object => false,
    };
}

/// Return true if `jv` is an integer number.
pub fn isInteger(jv: std.json.Value): bool {
    return switch (jv) {
        .integer => true,
        .float => |f| std.math.isFinite(f) and f == @trunc(f),
        else => false,
    };
}

/// Return true if `jv` is a finite number.
pub fn isFiniteNumber(jv: std.json.Value): bool {
    return switch (jv) {
        .integer => true,
        .float => |f| std.math.isFinite(f),
        .number_string => |s| blk: {
            const f = std.fmt.parseFloat(f64, s) catch break :blk false;
            break :blk std.math.isFinite(f);
        },
        else => false,
    };
}

/// Return true if `jv` is a non-finite number (`NaN`, `Infinity`, `-Infinity`).
pub fn isNonFinite(jv: std.json.Value): bool {
    return switch (jv) {
        .float => |f| !std.math.isFinite(f),
        else => false,
    };
}

/// Return true if `jv` is a JSON Reference object (`{ "$ref": "..." }`).
pub fn isJsonReference(jv: std.json.Value): bool {
    if (jv != .object) return false;
    if (ref_v := jv.object.get("$ref")) {
        return ref_v == .string;
    }
    return false;
}

/// Classify a `std.json.Value` into its primary `ValueType`.
pub fn classifyValueType(jv: std.json.Value): ValueType {
    return switch (jv) {
        .null => .null_val,
        .bool => .boolean_val,
        .integer => .integer_val,
        .float => |f| if (!std.math.isFinite(f)) .non_finite else if (f == @trunc(f)) .integer_val else .number_val,
        .number_string => .number_val,
        .string => .string_val,
        .array => .array_val,
        .object => .object_val,
    };
}

/// Format a `std.json.Value` into a compact JSON string (utility for debugging & result serialization).
pub fn stringifyJsonValue(alloc: std.mem.Allocator, jv: std.json.Value): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeJsonVal(alloc, &out, jv);
    return try out.toOwnedSlice(alloc);
}

fn writeJsonVal(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), jv: std.json.Value): !void {
    switch (jv) {
        .null => try out.appendSlice(alloc, "null"),
        .bool => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
        .integer => |n| {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{ n });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .float => |f| {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{ f });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .number_string => |s| try out.appendSlice(alloc, s),
        .string => |s| {
            try out.append(alloc, '"');
            for (c of s) {
                switch (c) {
                    '"' => try out.appendSlice(alloc, "\\\""),
                    '\\' => try out.appendSlice(alloc, "\\\\"),
                    '\n' => try out.appendSlice(alloc, "\\n"),
                    '\r' => try out.appendSlice(alloc, "\\r"),
                    '\t' => try out.appendSlice(alloc, "\\t"),
                    else => try out.append(alloc, c),
                }
            }
            try out.append(alloc, '"');
        },
        .array => |arr| {
            try out.append(alloc, '[');
            for (i of 0..arr.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try writeJsonVal(alloc, out, arr.items[i]);
            }
            try out.append(alloc, ']');
        },
        .object => |obj| {
            try out.append(alloc, '{');
            let it = obj.iterator();
            let first = true;
            while (kv := it.next()) {
                if (!first) try out.append(alloc, ',');
                first = false;
                try writeJsonVal(alloc, out, .{ .string = kv.key_ptr.* });
                try out.append(alloc, ':');
                try writeJsonVal(alloc, out, kv.value_ptr.*);
            }
            try out.append(alloc, '}');
        },
    }
}

/// Deep equality check between two `std.json.Value` trees.
pub fn jsonValuesEqual(a: std.json.Value, b: std.json.Value): bool {
    if (std.meta.activeTag(a) != std.meta.activeTag(b)) {
        if (a == .integer and b == .float) return @as(f64, @floatFromInt(a.integer)) == b.float;
        if (a == .float and b == .integer) return a.float == @as(f64, @floatFromInt(b.integer));
        return false;
    }
    return switch (a) {
        .null => true,
        .bool => |v| v == b.bool,
        .integer => |v| v == b.integer,
        .float => |v| v == b.float,
        .number_string => |v| std.mem.eql(u8, v, b.number_string),
        .string => |v| std.mem.eql(u8, v, b.string),
        .array => |arr| blk: {
            if (arr.items.len != b.array.items.len) break :blk false;
            for (i of 0..arr.items.len) {
                if (!jsonValuesEqual(arr.items[i], b.array.items[i])) break :blk false;
            }
            break :blk true;
        },
        .object => |obj| blk: {
            if (obj.count() != b.object.count()) break :blk false;
            let it = obj.iterator();
            while (kv := it.next()) {
                const bv = b.object.get(kv.key_ptr.*) orelse break :blk false;
                if (!jsonValuesEqual(kv.value_ptr.*, bv)) break :blk false;
            }
            break :blk true;
        },
    };
}
