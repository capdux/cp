// Source: npm/lodash.flatten@4.4.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 349 -> CP LOC: 328 (94.0%)
const std = @import("std");

/// Maximum safe integer in ECMAScript (`Number.MAX_SAFE_INTEGER`).
pub const MAX_SAFE_INTEGER: f64 = 9007199254740991.0;

/// `Object.prototype.toString` tags mirrored from lodash.flatten.
pub const ARGS_TAG: []const u8 = "[object Arguments]";
pub const FUNC_TAG: []const u8 = "[object Function]";
pub const GEN_TAG: []const u8 = "[object GeneratorFunction]";

pub const FlattenError = error{ OutOfMemory };

/// Represents an array-like JS object (`arguments`, custom array-like, or spreadable container).
pub struct ArrayLikeObj {
    pub items: []const FlatVal = &.{},
    pub has_callee: bool = false,
    pub callee_enumerable: bool = false,
    pub tag: []const u8 = "[object Object]",
    pub spreadable: bool = false,
    pub custom_length: f64? = null,

    pub fn length(): f64 {
        if (cl := _.custom_length) return cl;
        return @floatFromInt(_.items.len);
    }
}

/// Dynamic JS value model supporting all lodash.flatten type predicates and flattening semantics.
pub const FlatVal = union(enum) {
    undefined_val: void,
    null_val: void,
    bool_val: bool,
    num_val: f64,
    str_val: []const u8,
    array_val: []const FlatVal,
    arguments_val: ArrayLikeObj,
    object_val: ArrayLikeObj,
    func_val: []const u8,
    gen_func_val: []const u8,

    pub static fn undef(): FlatVal {
        return .undefined_val;
    }

    pub static fn nil(): FlatVal {
        return .null_val;
    }

    pub static fn boolean(v: bool): FlatVal {
        return .{ .bool_val = v };
    }

    pub static fn number(v: f64): FlatVal {
        return .{ .num_val = v };
    }

    pub static fn int(v: i64): FlatVal {
        return .{ .num_val = @floatFromInt(v) };
    }

    pub static fn str(s: []const u8): FlatVal {
        return .{ .str_val = s };
    }

    pub static fn array(items: []const FlatVal): FlatVal {
        return .{ .array_val = items };
    }

    pub static fn arguments(items: []const FlatVal): FlatVal {
        return .{ .arguments_val = ArrayLikeObj{
            .items = items,
            .has_callee = true,
            .callee_enumerable = false,
            .tag = ARGS_TAG,
            .spreadable = false,
        } };
    }

    pub static fn object(obj: ArrayLikeObj): FlatVal {
        return .{ .object_val = obj };
    }

    pub static fn spreadable(items: []const FlatVal): FlatVal {
        return .{ .object_val = ArrayLikeObj{
            .items = items,
            .spreadable = true,
        } };
    }

    pub static fn func(name: []const u8): FlatVal {
        return .{ .func_val = name };
    }

    pub static fn genFunc(name: []const u8): FlatVal {
        return .{ .gen_func_val = name };
    }

    pub fn eql(other: FlatVal): bool {
        if (std.meta.activeTag(_) != std.meta.activeTag(other)) return false;
        return switch (_) {
            .undefined_val, .null_val => true,
            .bool_val => |v| v == other.bool_val,
            .num_val => |v| (std.math.isNan(v) && std.math.isNan(other.num_val)) || v == other.num_val,
            .str_val => |s| std.mem.eql(u8, s, other.str_val),
            .func_val => |s| std.mem.eql(u8, s, other.func_val),
            .gen_func_val => |s| std.mem.eql(u8, s, other.gen_func_val),
            .array_val => |a| sliceEql(a, other.array_val),
            .arguments_val => |a| sliceEql(a.items, other.arguments_val.items),
            .object_val => |a| a.spreadable == other.object_val.spreadable && sliceEql(a.items, other.object_val.items),
        };
    }
};

fn sliceEql(a: []const FlatVal, b: []const FlatVal): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (!a[i].eql(b[i])) return false;
    }
    return true;
}

/// Predicate function pointer type for `baseFlatten`.
pub const FlattenPredicate = *const fn (value: FlatVal) bool;

/// Resolves the `Object.prototype.toString` tag of `value`.
pub fn objectToString(value: FlatVal): []const u8 {
    return switch (value) {
        .undefined_val => "[object Undefined]",
        .null_val => "[object Null]",
        .bool_val => "[object Boolean]",
        .num_val => "[object Number]",
        .str_val => "[object String]",
        .array_val => "[object Array]",
        .arguments_val => |a| a.tag,
        .object_val => |o| o.tag,
        .func_val => FUNC_TAG,
        .gen_func_val => GEN_TAG,
    };
}

/// Checks if `value` is a valid array-like length (`0 <= value <= MAX_SAFE_INTEGER`, integer).
pub fn isLength(value: FlatVal): bool {
    return switch (value) {
        .num_val => |n| {
            if (std.math.isNan(n) || std.math.isInf(n)) return false;
            return n > -1.0 && @rem(n, 1.0) == 0.0 && n <= MAX_SAFE_INTEGER;
        },
        else => false,
    };
}

/// Checks if `value` is the ECMAScript language type of `Object` (arrays, objects, functions).
pub fn isObject(value: FlatVal): bool {
    return switch (value) {
        .array_val, .arguments_val, .object_val, .func_val, .gen_func_val => true,
        else => false,
    };
}

/// Checks if `value` is object-like (not null/undefined and typeof is "object").
pub fn isObjectLike(value: FlatVal): bool {
    return switch (value) {
        .array_val, .arguments_val, .object_val => true,
        else => false,
    };
}

/// Checks if `value` is classified as a `Function` or `GeneratorFunction` object.
pub fn isFunction(value: FlatVal): bool {
    if (!isObject(value)) return false;
    const tag = objectToString(value);
    return std.mem.eql(u8, tag, FUNC_TAG) || std.mem.eql(u8, tag, GEN_TAG);
}

/// Checks if `value` is classified as an `Array` object.
pub fn isArray(value: FlatVal): bool {
    return switch (value) {
        .array_val => true,
        else => false,
    };
}

/// Extracts the numeric length of an array-like value, if present.
fn getLengthVal(value: FlatVal): FlatVal {
    return switch (value) {
        .str_val => |s| FlatVal.number(@floatFromInt(s.len)),
        .array_val => |a| FlatVal.number(@floatFromInt(a.len)),
        .arguments_val => |a| FlatVal.number(a.length()),
        .object_val => |o| FlatVal.number(o.length()),
        else => FlatVal.undef(),
    };
}

/// Checks if `value` is array-like (not null/undefined, valid length, not a function).
pub fn isArrayLike(value: FlatVal): bool {
    return switch (value) {
        .undefined_val, .null_val => false,
        else => isLength(getLengthVal(value)) && !isFunction(value),
    };
}

/// Like `isArrayLike` except that it also checks if `value` is object-like.
pub fn isArrayLikeObject(value: FlatVal): bool {
    return isObjectLike(value) && isArrayLike(value);
}

/// Checks if `value` is likely an `arguments` object.
pub fn isArguments(value: FlatVal): bool {
    if (!isArrayLikeObject(value)) return false;
    return switch (value) {
        .arguments_val => |a| a.has_callee && (!a.callee_enumerable || std.mem.eql(u8, a.tag, ARGS_TAG)),
        .object_val => |o| o.has_callee && (!o.callee_enumerable || std.mem.eql(u8, o.tag, ARGS_TAG)),
        else => false,
    };
}

/// Checks if `value` has `Symbol.isConcatSpreadable` set.
pub fn isConcatSpreadable(value: FlatVal): bool {
    return switch (value) {
        .object_val => |o| o.spreadable,
        .arguments_val => |a| a.spreadable,
        else => false,
    };
}

/// Checks if `value` is a flattenable `arguments` object, array, or concat-spreadable value.
pub fn isFlattenable(value: FlatVal): bool {
    return isArray(value) || isArguments(value) || isConcatSpreadable(value);
}

/// Extracts the element slice from a flattenable `FlatVal`.
fn extractItems(value: FlatVal): []const FlatVal {
    return switch (value) {
        .array_val => |a| a,
        .arguments_val => |a| a.items,
        .object_val => |o| o.items,
        else => &.{},
    };
}

/// Appends the elements of `values` to `array`.
pub fn arrayPush(alloc: std.mem.Allocator, array: *std.ArrayListUnmanaged(FlatVal), values: []const FlatVal): FlattenError!void {
    array.ensureUnusedCapacity(alloc, values.len) catch return FlattenError.OutOfMemory;
    for (v of values) {
        array.appendAssumeCapacity(v);
    }
}

/// Internal recursive helper for `baseFlatten`.
fn baseFlattenInto(
    alloc: std.mem.Allocator,
    array: []const FlatVal,
    depth: usize,
    predicate: *const fn (value: FlatVal) bool,
    is_strict: bool,
    result: *std.ArrayListUnmanaged(FlatVal),
): FlattenError!void {
    for (value of array) {
        if (depth > 0 && predicate(value)) {
            const inner = extractItems(value);
            if (depth > 1) {
                try baseFlattenInto(alloc, inner, depth - 1, predicate, is_strict, result);
            } else {
                try arrayPush(alloc, result, inner);
            }
        } else if (!is_strict) {
            result.append(alloc, value) catch return FlattenError.OutOfMemory;
        }
    }
}

/// The base implementation of `flatten` with support for restricting flattening depth and predicate.
pub fn baseFlatten(
    alloc: std.mem.Allocator,
    array: []const FlatVal,
    depth: usize,
    predicate: (*const fn (value: FlatVal) bool)?,
    is_strict: bool,
): FlattenError![]FlatVal {
    let result: std.ArrayListUnmanaged(FlatVal) = .empty;
    errdefer result.deinit(alloc);
    const pred = predicate ?? &isFlattenable;
    try baseFlattenInto(alloc, array, depth, pred, is_strict, &result);
    return result.toOwnedSlice(alloc) catch return FlattenError.OutOfMemory;
}

/// Flattens `array` a single level deep.
pub fn flatten(alloc: std.mem.Allocator, array: []const FlatVal): FlattenError![]FlatVal {
    if (array.len == 0) {
        return unsafe { alloc.alloc(FlatVal, 0) } catch return FlattenError.OutOfMemory;
    }
    return baseFlatten(alloc, array, 1, null, false);
}

/// Recursively flattens `array` up to `depth` times.
pub fn flattenDepth(alloc: std.mem.Allocator, array: []const FlatVal, depth: usize): FlattenError![]FlatVal {
    if (array.len == 0) {
        return unsafe { alloc.alloc(FlatVal, 0) } catch return FlattenError.OutOfMemory;
    }
    return baseFlatten(alloc, array, depth, null, false);
}

/// Recursively flattens `array` completely.
pub fn flattenDeep(alloc: std.mem.Allocator, array: []const FlatVal): FlattenError![]FlatVal {
    if (array.len == 0) {
        return unsafe { alloc.alloc(FlatVal, 0) } catch return FlattenError.OutOfMemory;
    }
    return baseFlatten(alloc, array, std.math.maxInt(usize), null, false);
}

/// Typed zero-boxing fast path: appends all elements of `values` into `list`.
pub fn arrayPushTyped(comptime T: type, alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(T), values: []const T): FlattenError!void {
    list.appendSlice(alloc, values) catch return FlattenError.OutOfMemory;
}

/// Typed zero-boxing fast path: flattens a slice of slices `[]const []const T` one level deep.
pub fn flattenSlices(comptime T: type, alloc: std.mem.Allocator, slices: []const []const T): FlattenError![]T {
    let total: usize = 0;
    for (s of slices) total += s.len;
    let out = unsafe { alloc.alloc(T, total) } catch return FlattenError.OutOfMemory;
    let offset: usize = 0;
    for (s of slices) {
        @memcpy(out[offset .. offset + s.len], s);
        offset += s.len;
    }
    return out;
}
