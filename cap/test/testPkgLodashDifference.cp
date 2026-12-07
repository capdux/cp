// Tests for lodash.difference (npm/lodash.difference@4.5.0)
const std = @import("std");
import {
    LARGE_ARRAY_SIZE,
    JsVal,
    eq,
    isArrayLikeObject,
    SetCache,
    difference,
    differenceValues,
    differenceMany,
    differenceBy,
    differenceWith,
    differenceI64,
    differenceU64,
    differenceF64,
    differenceStr,
    differenceBytes,
} from "../../packages/lodash.difference/src/index.cp";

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

    // Basic difference: _.difference([2, 1], [2, 3]) => [1]
    const a1: [2]JsVal = [JsVal.fromInt(2), JsVal.fromInt(1)];
    const ex1: [2]JsVal = [JsVal.fromInt(2), JsVal.fromInt(3)];
    const r1 = try difference(alloc, a1[0..2], ex1[0..2]);
    defer alloc.free(r1);
    try std.testing.expectEqual(@as(usize, 1), r1.len);
    try std.testing.expect(eq(r1[0], JsVal.fromInt(1)));

    // SameValueZero: NaN == NaN, -0 == +0
    const a2: [5]JsVal = [
        JsVal.fromNum(std.math.nan(f64)),
        JsVal.fromNum(-0.0),
        JsVal.fromStr("keep"),
        JsVal.fromStr("drop"),
        JsVal.nullVal(),
    ];
    const ex2: [3]JsVal = [
        JsVal.fromNum(std.math.nan(f64)),
        JsVal.fromNum(0.0),
        JsVal.fromStr("drop"),
    ];
    const r2 = try difference(alloc, a2[0..5], ex2[0..3]);
    defer alloc.free(r2);
    try std.testing.expectEqual(@as(usize, 2), r2.len);
    try std.testing.expect(eq(r2[0], JsVal.fromStr("keep")));
    try std.testing.expect(r2[1].isNull());

    // differenceValues: non-array-like first arg returns [], non-array-like exclusions ignored
    const non_arr = try differenceValues(alloc, JsVal.fromInt(42), a1[0..2]);
    defer alloc.free(non_arr);
    try std.testing.expectEqual(@as(usize, 0), non_arr.len);

    const ex_mixed: [3]JsVal = [
        JsVal.fromArray(ex1[0..2]),
        JsVal.fromInt(1),
        JsVal.fromStr("not-array-like-obj"),
    ];
    try std.testing.expect(isArrayLikeObject(ex_mixed[0]));
    try std.testing.expect(!isArrayLikeObject(ex_mixed[1]));
    try std.testing.expect(!isArrayLikeObject(ex_mixed[2]));
    const r3 = try differenceValues(alloc, JsVal.fromArray(a1[0..2]), ex_mixed[0..3]);
    defer alloc.free(r3);
    try std.testing.expectEqual(@as(usize, 1), r3.len);
    try std.testing.expect(eq(r3[0], JsVal.fromInt(1)));

    // differenceMany: exclude multiple slices
    const base_arr: [5]JsVal = [
        JsVal.fromInt(1),
        JsVal.fromInt(2),
        JsVal.fromInt(3),
        JsVal.fromInt(4),
        JsVal.fromInt(5),
    ];
    const m1: [2]JsVal = [JsVal.fromInt(2), JsVal.fromInt(4)];
    const m2: [1]JsVal = [JsVal.fromInt(1)];
    const m_all: [2][]const JsVal = [m1[0..2], m2[0..1]];
    const rm = try differenceMany(alloc, base_arr[0..5], m_all[0..2]);
    defer alloc.free(rm);
    try std.testing.expectEqual(@as(usize, 2), rm.len);
    try std.testing.expect(eq(rm[0], JsVal.fromInt(3)));
    try std.testing.expect(eq(rm[1], JsVal.fromInt(5)));

    // differenceBy & differenceWith
    const f_src: [2]JsVal = [JsVal.fromNum(2.1), JsVal.fromNum(1.2)];
    const f_ex: [2]JsVal = [JsVal.fromNum(2.9), JsVal.fromNum(3.4)];
    const rby = try differenceBy(alloc, f_src[0..2], f_ex[0..2], &floorIteratee);
    defer alloc.free(rby);
    try std.testing.expectEqual(@as(usize, 1), rby.len);
    try std.testing.expect(eq(rby[0], JsVal.fromNum(1.2)));

    const w_src: [3]JsVal = [JsVal.fromInt(-2), JsVal.fromInt(3), JsVal.fromInt(-5)];
    const w_ex: [2]JsVal = [JsVal.fromInt(2), JsVal.fromInt(5)];
    const rwith = try differenceWith(alloc, w_src[0..3], w_ex[0..2], &absEqualComparator);
    defer alloc.free(rwith);
    try std.testing.expectEqual(@as(usize, 1), rwith.len);
    try std.testing.expect(eq(rwith[0], JsVal.fromInt(3)));

    // Large exclusion array (>= LARGE_ARRAY_SIZE = 200) switches to SetCache O(1) path
    let big_src: [250]JsVal = undefined;
    let big_ex: [220]JsVal = undefined;
    for (i of 0..250) {
        big_src[i] = JsVal.fromInt(@intCast(i));
    }
    for (i of 0..220) {
        big_ex[i] = JsVal.fromInt(@intCast(i));
    }
    try std.testing.expect(big_ex.len >= LARGE_ARRAY_SIZE);
    const rbig = try difference(alloc, big_src[0..250], big_ex[0..220]);
    defer alloc.free(rbig);
    try std.testing.expectEqual(@as(usize, 30), rbig.len);
    try std.testing.expect(eq(rbig[0], JsVal.fromInt(220)));
    try std.testing.expect(eq(rbig[29], JsVal.fromInt(249)));

    // SetCache sanity
    let sc = try SetCache.fromSlice(alloc, ex1[0..2]);
    defer sc.deinit();
    try std.testing.expect(sc.has(JsVal.fromInt(2)));
    try std.testing.expect(!sc.has(JsVal.fromInt(99)));

    // Typed fast paths: differenceI64, differenceU64, differenceF64, differenceStr, differenceBytes
    const di_src: [5]i64 = [1, 2, 3, 4, 5];
    const di_ex: [2]i64 = [2, 4];
    const di_exp: [3]i64 = [1, 3, 5];
    const ri = try differenceI64(alloc, di_src[0..5], di_ex[0..2]);
    defer alloc.free(ri);
    try std.testing.expectEqualSlices(i64, di_exp[0..3], ri);

    const du_src: [4]u64 = [10, 20, 30, 40];
    const du_ex: [2]u64 = [20, 40];
    const du_exp: [2]u64 = [10, 30];
    const ru = try differenceU64(alloc, du_src[0..4], du_ex[0..2]);
    defer alloc.free(ru);
    try std.testing.expectEqualSlices(u64, du_exp[0..2], ru);

    const df_src: [4]f64 = [-0.0, std.math.nan(f64), 1.5, 2.5];
    const df_ex: [2]f64 = [0.0, std.math.nan(f64)];
    const rf = try differenceF64(alloc, df_src[0..4], df_ex[0..2]);
    defer alloc.free(rf);
    try std.testing.expectEqual(@as(usize, 2), rf.len);
    try std.testing.expect(rf[0] == 1.5);
    try std.testing.expect(rf[1] == 2.5);

    const s_src: [4][]const u8 = ["a", "b", "c", "d"];
    const s_ex: [2][]const u8 = ["b", "d"];
    const rs = try differenceStr(alloc, s_src[0..4], s_ex[0..2]);
    defer alloc.free(rs);
    try std.testing.expectEqual(@as(usize, 2), rs.len);
    try std.testing.expectEqualStrings("a", rs[0]);
    try std.testing.expectEqualStrings("c", rs[1]);

    const rb = try differenceBytes(alloc, "abcdef", "bdf");
    defer alloc.free(rb);
    try std.testing.expectEqualStrings("ace", rb);
}
