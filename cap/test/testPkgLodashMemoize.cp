// Tests for lodash.memoize (npm/lodash.memoize@4.1.2)
const std = @import("std");
import {
    JsVal,
    eq,
    Hash,
    ListCache,
    MapCache,
    CacheKind,
    MemoizedFn,
    Memoizer,
    memoize,
    memoizeWithCache,
} from "lodash.memoize";

let compute_calls: usize = 0;

fn doubleFirst(args: []const JsVal): !JsVal {
    compute_calls += 1;
    if (args.len == 0) return JsVal.undef();
    if (args[0].tag == .int_val) return JsVal.fromInt(args[0].int_data * 2);
    if (args[0].tag == .str_val) return args[0];
    return JsVal.undef();
}

fn sumTwo(args: []const JsVal): !JsVal {
    compute_calls += 1;
    const a: i64 = if (args.len > 0 && args[0].tag == .int_val) args[0].int_data else 0;
    const b: i64 = if (args.len > 1 && args[1].tag == .int_val) args[1].int_data else 0;
    return JsVal.fromInt(a + b);
}

fn pairKeyResolver(args: []const JsVal): JsVal {
    const a: i64 = if (args.len > 0 && args[0].tag == .int_val) args[0].int_data else 0;
    const b: i64 = if (args.len > 1 && args[1].tag == .int_val) args[1].int_data else 0;
    return JsVal.fromInt(a * 1000 + b);
}

fn squareI64(x: i64): i64 {
    return x * x;
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Default memoize caches by first argument (numbers, strings, NaN, -0/+0, objects)
    compute_calls = 0;
    let m = memoize(alloc, &doubleFirst, null);
    defer m.deinit();

    const r1 = try m.call1(JsVal.fromInt(21));
    const r2 = try m.call1(JsVal.fromInt(21));
    try std.testing.expect(eq(r1, JsVal.fromInt(42)));
    try std.testing.expect(eq(r2, JsVal.fromInt(42)));
    try std.testing.expectEqual(@as(usize, 1), compute_calls);
    try std.testing.expectEqual(@as(usize, 1), m.stats.hits);
    try std.testing.expectEqual(@as(usize, 1), m.stats.misses);

    // Caching `undefined` result must still be a cache hit!
    const und1 = try m.call0();
    const und2 = try m.call0();
    try std.testing.expect(und1.isUndefined() && und2.isUndefined());
    try std.testing.expectEqual(@as(usize, 2), compute_calls);

    // Direct .cache manipulation (prime, override, delete, clear)
    try m.cache.set(JsVal.fromInt(21), JsVal.fromInt(999));
    const r3 = try m.call1(JsVal.fromInt(21));
    try std.testing.expect(eq(r3, JsVal.fromInt(999)));
    try std.testing.expect(m.cache.delete(JsVal.fromInt(21)));
    try std.testing.expect(!m.cache.has(JsVal.fromInt(21)));

    // Non-keyable object IDs route to ListCache bucket in MapCache
    const o1 = try m.call1(JsVal.fromObj(101));
    const o2 = try m.call1(JsVal.fromObj(101));
    try std.testing.expect(o1.isUndefined() && o2.isUndefined());
    try std.testing.expectEqual(@as(usize, 3), compute_calls);

    // 2. Custom resolver for multi-argument memoization
    compute_calls = 0;
    let m_sum = memoize(alloc, &sumTwo, &pairKeyResolver);
    defer m_sum.deinit();

    try std.testing.expect(eq(try m_sum.call2(JsVal.fromInt(3), JsVal.fromInt(4)), JsVal.fromInt(7)));
    try std.testing.expect(eq(try m_sum.call2(JsVal.fromInt(3), JsVal.fromInt(4)), JsVal.fromInt(7)));
    try std.testing.expect(eq(try m_sum.call2(JsVal.fromInt(3), JsVal.fromInt(5)), JsVal.fromInt(8)));
    try std.testing.expectEqual(@as(usize, 2), compute_calls);

    // 3. Pluggable CacheKind (.list_cache)
    let m_list = memoizeWithCache(alloc, &doubleFirst, null, .list_cache);
    defer m_list.deinit();
    try std.testing.expect(eq(try m_list.call1(JsVal.fromStr("abc")), JsVal.fromStr("abc")));
    try std.testing.expectEqual(@as(usize, 1), m_list.cache.len());

    // 4. Typed Memoizer<i64, i64>
    let tm = Memoizer(i64, i64).init(alloc, &squareI64);
    defer tm.deinit();
    try std.testing.expectEqual(@as(i64, 49), try tm.call(7));
    try std.testing.expectEqual(@as(i64, 49), try tm.call(7));
    try std.testing.expectEqual(@as(usize, 1), tm.hits);
    try std.testing.expectEqual(@as(usize, 1), tm.misses);
}
