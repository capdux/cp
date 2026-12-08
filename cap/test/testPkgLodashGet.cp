// Tests for lodash.get (npm/lodash.get@4.4.2)
const std = @import("std");
import {
    ValueKind,
    Value,
    eq,
    isArray,
    isObject,
    isObjectLike,
    isFunction,
    isSymbol,
    isKeyable,
    isPlainProp,
    isDeepProp,
    isKey,
    toString,
    stringToPath,
    freePath,
    PathCache,
    get,
    getByPath,
    getWithCache,
} from "../../packages/lodash.get/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // Build object = { 'a': [{ 'b': { 'c': 3, 'n': null, 'u': undefined } }], 'x.y': 42 }
    let root = Value.object();
    defer root.deinit(allocator);

    let obj_c = try Value.create(allocator, Value.object());
    try obj_c.setProp(allocator, "c", try Value.create(allocator, Value.fromInt(3)));
    try obj_c.setProp(allocator, "n", try Value.create(allocator, Value.nullVal()));
    try obj_c.setProp(allocator, "u", try Value.create(allocator, Value.undef()));

    let obj_b = try Value.create(allocator, Value.object());
    try obj_b.setProp(allocator, "b", obj_c);

    let arr_a = try Value.create(allocator, Value.array());
    try arr_a.push(allocator, obj_b);

    try root.setProp(allocator, "a", arr_a);
    try root.setProp(allocator, "x.y", try Value.create(allocator, Value.fromInt(42)));

    const fallback = Value.str("default");

    // 1. Standard lodash.get examples
    {
        const res = (try get(allocator, &root, "a[0].b.c", null)).?;
        try std.testing.expectEqual(@as(f64, 3.0), res.num_val);
    }

    // 2. Array path: ['a', '0', 'b', 'c']
    {
        const path: [4][]const u8 = ["a", "0", "b", "c"];
        const res = getByPath(&root, &path, null).?;
        try std.testing.expectEqual(@as(f64, 3.0), res.num_val);
    }

    // 3. Missing path returns defaultValue
    {
        const res = (try get(allocator, &root, "a.b.c", &fallback)).?;
        try std.testing.expectEqualStrings("default", res.str_val);
    }

    // 4. Resolved `null` does NOT trigger defaultValue; resolved `undefined` DOES trigger defaultValue
    {
        const res_null = (try get(allocator, &root, "a[0].b.n", &fallback)).?;
        try std.testing.expect(res_null.isNull());

        const res_undef = (try get(allocator, &root, "a[0].b.u", &fallback)).?;
        try std.testing.expectEqualStrings("default", res_undef.str_val);
    }

    // 5. Direct key containing dot ('x.y') takes precedence via `isKey`
    {
        const res = (try get(allocator, &root, "x.y", null)).?;
        try std.testing.expectEqual(@as(f64, 42.0), res.num_val);
    }

    // 6. Quoted bracket keys and escape sequences
    {
        const res = (try get(allocator, &root, "a['0'][\"b\"].c", null)).?;
        try std.testing.expectEqual(@as(f64, 3.0), res.num_val);
    }

    // 7. Memoized PathCache lookup (including `__proto__` via ListCache)
    {
        let cache = PathCache.init();
        defer cache.deinit(allocator);
        const r1 = (try getWithCache(allocator, &cache, &root, "a[0].b.c", null)).?;
        const r2 = (try getWithCache(allocator, &cache, &root, "a[0].b.c", null)).?;
        try std.testing.expectEqual(@as(f64, 3.0), r1.num_val);
        try std.testing.expectEqual(@as(f64, 3.0), r2.num_val);
        try std.testing.expectEqual(@as(usize, 1), cache.cache.size);

        const proto_res = try getWithCache(allocator, &cache, &root, "__proto__", &fallback);
        try std.testing.expectEqualStrings("default", proto_res.?.str_val);
    }

    // 8. stringToPath edge cases (leading dot, escaped quotes, empty segments)
    {
        const p1 = try stringToPath(allocator, ".a.b");
        defer freePath(allocator, p1);
        try std.testing.expectEqual(@as(usize, 3), p1.len);
        try std.testing.expectEqualStrings("", p1[0]);
        try std.testing.expectEqualStrings("a", p1[1]);
        try std.testing.expectEqualStrings("b", p1[2]);

        const p2 = try stringToPath(allocator, "a['b\\.c\\\\d'].e");
        defer freePath(allocator, p2);
        try std.testing.expectEqual(@as(usize, 3), p2.len);
        try std.testing.expectEqualStrings("a", p2[0]);
        try std.testing.expectEqualStrings("b.c\\d", p2[1]);
        try std.testing.expectEqualStrings("e", p2[2]);
    }

    // 9. Predicates & SameValueZero `eq` & `-0` toString
    try std.testing.expect(eq(Value.number(std.math.nan(f64)), Value.number(std.math.nan(f64))));
    try std.testing.expect(eq(Value.number(-0.0), Value.number(0.0)));
    try std.testing.expect(isArray(Value.array()));
    try std.testing.expect(isObject(Value.func("f")));
    try std.testing.expect(!isObjectLike(Value.func("f")));
    try std.testing.expect(isFunction(Value.func("f")));
    try std.testing.expect(isSymbol(Value.symbol("iter")));
    try std.testing.expect(!isKeyable("__proto__"));
    try std.testing.expect(isPlainProp("abc_123"));
    try std.testing.expect(isDeepProp("a.b"));
    try std.testing.expect(isKey("x.y", &root));

    {
        const neg_zero = try toString(allocator, Value.number(-0.0));
        defer allocator.free(neg_zero);
        try std.testing.expectEqualStrings("-0", neg_zero);
    }
}
