// Tests for lodash.flatten (npm/lodash.flatten@4.4.0)
const std = @import("std");
import {
    MAX_SAFE_INTEGER,
    FlatVal,
    ArrayLikeObj,
    isArray,
    isArguments,
    isArrayLike,
    isArrayLikeObject,
    isFunction,
    isLength,
    isObject,
    isObjectLike,
    isFlattenable,
    flatten,
    flattenDepth,
    flattenDeep,
    baseFlatten,
    flattenSlices,
} from "../../packages/lodash.flatten/src/index.cp";

fn onlyArrays(v: FlatVal): bool {
    return isArray(v);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Single-level flatten: [1, [2, [3, [4]], 5]] -> [1, 2, [3, [4]], 5]
    const n4: [1]FlatVal = [FlatVal.int(4)];
    const n34: [2]FlatVal = [FlatVal.int(3), FlatVal.array(&n4)];
    const n2345: [3]FlatVal = [FlatVal.int(2), FlatVal.array(&n34), FlatVal.int(5)];
    const input: [2]FlatVal = [FlatVal.int(1), FlatVal.array(&n2345)];

    const f1 = try flatten(alloc, &input);
    defer alloc.free(f1);
    try std.testing.expectEqual(@as(usize, 4), f1.len);
    try std.testing.expect(f1[0].eql(FlatVal.int(1)));
    try std.testing.expect(f1[1].eql(FlatVal.int(2)));
    try std.testing.expect(isArray(f1[2]));
    try std.testing.expect(f1[3].eql(FlatVal.int(5)));

    // 2. Depth & deep flattening
    const f2 = try flattenDepth(alloc, &input, 2);
    defer alloc.free(f2);
    try std.testing.expectEqual(@as(usize, 5), f2.len);
    try std.testing.expect(f2[2].eql(FlatVal.int(3)));
    try std.testing.expect(isArray(f2[3]));

    const fdeep = try flattenDeep(alloc, &input);
    defer alloc.free(fdeep);
    try std.testing.expectEqual(@as(usize, 5), fdeep.len);
    try std.testing.expect(fdeep[3].eql(FlatVal.int(4)));
    try std.testing.expect(fdeep[4].eql(FlatVal.int(5)));

    // 3. arguments and Symbol.isConcatSpreadable flattening + strict mode
    const arg_items: [2]FlatVal = [FlatVal.str("a"), FlatVal.str("b")];
    const spread_items: [2]FlatVal = [FlatVal.int(10), FlatVal.int(20)];
    const mixed: [3]FlatVal = [FlatVal.arguments(&arg_items), FlatVal.spreadable(&spread_items), FlatVal.nil()];
    const fmixed = try flatten(alloc, &mixed);
    defer alloc.free(fmixed);
    try std.testing.expectEqual(@as(usize, 5), fmixed.len);
    try std.testing.expect(fmixed[0].eql(FlatVal.str("a")));
    try std.testing.expect(fmixed[2].eql(FlatVal.int(10)));
    try std.testing.expect(fmixed[4].eql(FlatVal.nil()));

    const strict_arrs = try baseFlatten(alloc, &mixed, 1, &onlyArrays, true);
    defer alloc.free(strict_arrs);
    try std.testing.expectEqual(@as(usize, 0), strict_arrs.len);

    // 4. Predicates
    try std.testing.expect(isLength(FlatVal.number(3.0)));
    try std.testing.expect(isLength(FlatVal.number(MAX_SAFE_INTEGER)));
    try std.testing.expect(!isLength(FlatVal.number(-1.0)));
    try std.testing.expect(!isLength(FlatVal.number(1.5)));
    try std.testing.expect(!isLength(FlatVal.str("3")));
    try std.testing.expect(isArrayLike(FlatVal.str("abc")));
    try std.testing.expect(!isArrayLikeObject(FlatVal.str("abc")));
    try std.testing.expect(isArrayLikeObject(FlatVal.array(&n4)));
    try std.testing.expect(isFunction(FlatVal.func("noop")));
    try std.testing.expect(isFunction(FlatVal.genFunc("gen")));
    try std.testing.expect(!isArrayLike(FlatVal.func("noop")));
    try std.testing.expect(isObject(FlatVal.func("noop")));
    try std.testing.expect(!isObjectLike(FlatVal.func("noop")));
    try std.testing.expect(isArguments(FlatVal.arguments(&arg_items)));
    try std.testing.expect(isFlattenable(FlatVal.spreadable(&spread_items)));
    try std.testing.expect(!isFlattenable(FlatVal.object(ArrayLikeObj{})));

    // 5. Typed slice fast path
    const s1: [2]i32 = [1, 2];
    const s2: [3]i32 = [3, 4, 5];
    const slices: [2][]const i32 = [&s1, &s2];
    const flat_ints = try flattenSlices(i32, alloc, &slices);
    defer alloc.free(flat_ints);
    try std.testing.expectEqual(@as(usize, 5), flat_ints.len);
    try std.testing.expectEqual(@as(i32, 1), flat_ints[0]);
    try std.testing.expectEqual(@as(i32, 5), flat_ints[4]);
}
