// Tests for lodash.union (npm/lodash.union@4.6.0)
const std = @import("std");
import {
    LARGE_ARRAY_SIZE,
    JsVal,
    eq,
    isArrayLikeObject,
    isFlattenable,
    SetCache,
    setToArray,
    flatten,
    flattenDepth,
    unionValues,
    unionArrays,
    union2,
    union3,
    unionBy,
    unionWith,
    unionI64,
    unionU64,
    unionF64,
    unionStr,
    unionBytes,
} from "../../packages/lodash.union/src/index.cp";

fn floorIteratee(v: JsVal): JsVal {
    if (f := v.asFloat()) {
        return JsVal.fromNum(@floor(f));
    }
    return v;
}

fn absEqualComparator(a: JsVal, b: JsVal): bool {
    if (fa := a.asFloat()) {
        if (fb := b.asFloat()) {
            return @abs(fa) == @abs(fb);
        }
    }
    return eq(a, b);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // Basic union2: _.union([2], [1, 2]) => [2, 1]
    const a1: [1]JsVal = [JsVal.fromInt(2)];
    const a2: [2]JsVal = [JsVal.fromInt(1), JsVal.fromInt(2)];
    const r1 = try union2(alloc, a1[0..1], a2[0..2]);
    defer alloc.free(r1);
    try std.testing.expectEqual(@as(usize, 2), r1.len);
    try std.testing.expect(eq(r1[0], JsVal.fromInt(2)));
    try std.testing.expect(eq(r1[1], JsVal.fromInt(1)));

    // SameValueZero: NaN == NaN, -0 == +0, mixed types, union3
    const b1: [4]JsVal = [
        JsVal.fromNum(std.math.nan(f64)),
        JsVal.fromNum(-0.0),
        JsVal.fromStr("x"),
        JsVal.nullVal(),
    ];
    const b2: [4]JsVal = [
        JsVal.fromNum(std.math.nan(f64)),
        JsVal.fromNum(0.0),
        JsVal.fromStr("y"),
        JsVal.undef(),
    ];
    const b3: [2]JsVal = [JsVal.fromStr("x"), JsVal.fromBool(true)];
    const r2 = try union3(alloc, b1[0..4], b2[0..4], b3[0..2]);
    defer alloc.free(r2);
    try std.testing.expectEqual(@as(usize, 7), r2.len);
    try std.testing.expect(r2[0].isNaN());
    try std.testing.expect(eq(r2[1], JsVal.fromNum(0.0)));
    try std.testing.expect(eq(r2[2], JsVal.fromStr("x")));
    try std.testing.expect(r2[3].isNull());
    try std.testing.expect(eq(r2[4], JsVal.fromStr("y")));
    try std.testing.expect(r2[5].isUndefined());
    try std.testing.expect(eq(r2[6], JsVal.fromBool(true)));

    // unionValues ignores non-array-like objects (strict isArrayLikeObject flatten)
    const nested: [4]JsVal = [
        JsVal.fromArray(a1[0..1]),
        JsVal.fromInt(999),
        JsVal.fromStr("ignored"),
        JsVal.fromArguments(a2[0..2]),
    ];
    try std.testing.expect(isArrayLikeObject(nested[0]));
    try std.testing.expect(!isArrayLikeObject(nested[1]));
    try std.testing.expect(!isArrayLikeObject(nested[2]));
    try std.testing.expect(isArrayLikeObject(nested[3]));
    try std.testing.expect(isFlattenable(nested[0]));
    try std.testing.expect(isFlattenable(nested[3]));

    const r3 = try unionValues(alloc, nested[0..4]);
    defer alloc.free(r3);
    try std.testing.expectEqual(@as(usize, 2), r3.len);
    try std.testing.expect(eq(r3[0], JsVal.fromInt(2)));
    try std.testing.expect(eq(r3[1], JsVal.fromInt(1)));

    // flatten & flattenDepth
    const inner: [2]JsVal = [JsVal.fromInt(10), JsVal.fromInt(20)];
    const mid: [2]JsVal = [JsVal.fromInt(5), JsVal.fromArray(inner[0..2])];
    const outer: [2]JsVal = [JsVal.fromInt(1), JsVal.fromArray(mid[0..2])];
    const f1 = try flatten(alloc, outer[0..2]);
    defer alloc.free(f1);
    try std.testing.expectEqual(@as(usize, 3), f1.len);
    const f2 = try flattenDepth(alloc, outer[0..2], 2);
    defer alloc.free(f2);
    try std.testing.expectEqual(@as(usize, 4), f2.len);
    try std.testing.expect(eq(f2[3], JsVal.fromInt(20)));

    // unionBy & unionWith
    const ub1: [2]JsVal = [JsVal.fromNum(2.1), JsVal.fromNum(1.2)];
    const ub2: [2]JsVal = [JsVal.fromNum(2.9), JsVal.fromNum(3.4)];
    const upair: [2][]const JsVal = [ub1[0..2], ub2[0..2]];
    const rby = try unionBy(alloc, upair[0..2], &floorIteratee);
    defer alloc.free(rby);
    try std.testing.expectEqual(@as(usize, 3), rby.len);
    try std.testing.expect(eq(rby[0], JsVal.fromNum(2.1)));
    try std.testing.expect(eq(rby[1], JsVal.fromNum(1.2)));
    try std.testing.expect(eq(rby[2], JsVal.fromNum(3.4)));

    const w1: [2]JsVal = [JsVal.fromInt(-2), JsVal.fromInt(3)];
    const w2: [2]JsVal = [JsVal.fromInt(2), JsVal.fromInt(-4)];
    const wpair: [2][]const JsVal = [w1[0..2], w2[0..2]];
    const rwith = try unionWith(alloc, wpair[0..2], &absEqualComparator);
    defer alloc.free(rwith);
    try std.testing.expectEqual(@as(usize, 3), rwith.len);
    try std.testing.expect(eq(rwith[0], JsVal.fromInt(-2)));
    try std.testing.expect(eq(rwith[1], JsVal.fromInt(3)));
    try std.testing.expect(eq(rwith[2], JsVal.fromInt(-4)));

    // Large array (>= LARGE_ARRAY_SIZE = 200) switches to SetCache O(1) path
    let big1: [150]JsVal = undefined;
    let big2: [150]JsVal = undefined;
    for (i of 0..150) {
        big1[i] = JsVal.fromInt(@intCast(@mod(i, 40)));
        big2[i] = JsVal.fromInt(@intCast(@mod(i + 20, 50)));
    }
    try std.testing.expect(big1.len + big2.len >= LARGE_ARRAY_SIZE);
    const rbig = try union2(alloc, big1[0..150], big2[0..150]);
    defer alloc.free(rbig);
    try std.testing.expectEqual(@as(usize, 50), rbig.len);

    // SetCache + setToArray
    let sc = try SetCache.fromSlice(alloc, a2[0..2]);
    defer sc.deinit();
    try sc.add(JsVal.fromInt(2));
    try std.testing.expectEqual(@as(usize, 2), sc.size());
    const sc_arr = try setToArray(alloc, &sc);
    defer alloc.free(sc_arr);
    try std.testing.expectEqual(@as(usize, 2), sc_arr.len);

    // Typed fast paths: unionI64, unionU64, unionF64, unionStr, unionBytes
    const iv1: [3]i64 = [1, 2, 3];
    const iv2: [3]i64 = [2, 4, 1];
    const ipair: [2][]const i64 = [iv1[0..3], iv2[0..3]];
    const ri = try unionI64(alloc, ipair[0..2]);
    defer alloc.free(ri);
    const exp_i: [4]i64 = [1, 2, 3, 4];
    try std.testing.expectEqualSlices(i64, exp_i[0..4], ri);

    const uu1: [2]u64 = [10, 20];
    const uu2: [2]u64 = [20, 30];
    const up: [2][]const u64 = [uu1[0..2], uu2[0..2]];
    const ru = try unionU64(alloc, up[0..2]);
    defer alloc.free(ru);
    const exp_u: [3]u64 = [10, 20, 30];
    try std.testing.expectEqualSlices(u64, exp_u[0..3], ru);

    const ff1: [2]f64 = [-0.0, std.math.nan(f64)];
    const ff2: [2]f64 = [0.0, 1.5];
    const fp: [2][]const f64 = [ff1[0..2], ff2[0..2]];
    const rf = try unionF64(alloc, fp[0..2]);
    defer alloc.free(rf);
    try std.testing.expectEqual(@as(usize, 3), rf.len);
    try std.testing.expect(rf[0] == 0.0);
    try std.testing.expect(std.math.isNan(rf[1]));
    try std.testing.expect(rf[2] == 1.5);

    const s1: [2][]const u8 = ["a", "b"];
    const s2: [2][]const u8 = ["b", "c"];
    const sp: [2][]const []const u8 = [s1[0..2], s2[0..2]];
    const rs = try unionStr(alloc, sp[0..2]);
    defer alloc.free(rs);
    try std.testing.expectEqual(@as(usize, 3), rs.len);
    try std.testing.expectEqualStrings("a", rs[0]);
    try std.testing.expectEqualStrings("b", rs[1]);
    try std.testing.expectEqualStrings("c", rs[2]);

    const bp: [2][]const u8 = ["abac", "cdba"];
    const rb = try unionBytes(alloc, bp[0..2]);
    defer alloc.free(rb);
    try std.testing.expectEqualStrings("abcd", rb);
}
