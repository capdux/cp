const std = @import("std");
import {
    MergeArena,
    JsProp,
    JsTag,
    JsValue,
    Stack,
    mergeWith,
    mergeWithMany,
    merge,
    mergeImmutable,
    concatArraysCustomizer,
    replaceArraysCustomizer,
    sumNumbersCustomizer,
    preserveDestinationCustomizer,
    safeGet,
    keysIn,
    isPlainObject,
    isIterateeCall,
} from "../../packages/lodash.mergewith/src/index.cp";

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let arena = MergeArena.init(alloc);
    defer arena.deinit();
    const a = arena.allocator();

    // 1. Canonical lodash.mergeWith example: concat arrays via customizer
    const arr_a1_items: []const *JsValue = [try arena.intVal(1)];
    const arr_b1_items: []const *JsValue = [try arena.intVal(2)];
    const obj1_props: []const JsProp = [
        JsProp.named("a", try arena.array(arr_a1_items)),
        JsProp.named("b", try arena.array(arr_b1_items)),
    ];
    const obj1 = try arena.object(obj1_props);

    const arr_a2_items: []const *JsValue = [try arena.intVal(3)];
    const arr_b2_items: []const *JsValue = [try arena.intVal(4)];
    const obj2_props: []const JsProp = [
        JsProp.named("a", try arena.array(arr_a2_items)),
        JsProp.named("b", try arena.array(arr_b2_items)),
    ];
    const obj2 = try arena.object(obj2_props);

    let * = try mergeWith(a, obj1, obj2, concatArraysCustomizer);
    const merged_a = obj1.object_val.get("a").?;
    try std.testing.expectEqual(@as(usize, 2), merged_a.array_val.len());
    try std.testing.expectEqual(@as(i64, 1), merged_a.array_val.get(0).?.int_val);
    try std.testing.expectEqual(@as(i64, 3), merged_a.array_val.get(1).?.int_val);
    const merged_b = obj1.object_val.get("b").?;
    try std.testing.expectEqual(@as(i64, 2), merged_b.array_val.get(0).?.int_val);
    try std.testing.expectEqual(@as(i64, 4), merged_b.array_val.get(1).?.int_val);

    // 2. Deep recursive object merge + undefined preservation (undefined in source does NOT overwrite existing)
    const nested1_props: []const JsProp = [
        JsProp.named("x", try arena.intVal(10)),
        JsProp.named("y", try arena.intVal(20)),
    ];
    const d1_props: []const JsProp = [JsProp.named("nested", try arena.object(nested1_props))];
    const d1 = try arena.object(d1_props);

    const nested2_props: []const JsProp = [
        JsProp.named("x", try arena.undef()),
        JsProp.named("y", try arena.intVal(99)),
        JsProp.named("z", try arena.intVal(30)),
    ];
    const d2_props: []const JsProp = [JsProp.named("nested", try arena.object(nested2_props))];
    const d2 = try arena.object(d2_props);

    let * = try merge(a, d1, d2);
    const dn = d1.object_val.get("nested").?;
    try std.testing.expectEqual(@as(i64, 10), dn.object_val.get("x").?.int_val);
    try std.testing.expectEqual(@as(i64, 99), dn.object_val.get("y").?.int_val);
    try std.testing.expectEqual(@as(i64, 30), dn.object_val.get("z").?.int_val);

    // 3. Prototype pollution guard: __proto__ and function constructor are blocked by safeGet / baseAssignValue
    const poison_inner_props: []const JsProp = [JsProp.named("polluted", try arena.boolean(true))];
    const poison_props: []const JsProp = [
        JsProp.named("__proto__", try arena.object(poison_inner_props)),
        JsProp.named("safe", try arena.str("ok")),
    ];
    const poison = try arena.object(poison_props);
    const target_props: []const JsProp = [];
    const target = try arena.object(target_props);
    let * = try merge(a, target, poison);
    try std.testing.expect(safeGet(target, "__proto__") == null);
    try std.testing.expectEqualStrings("ok", target.object_val.get("safe").?.str_val);

    // 4. Circular reference handling via Stack
    const cyc_props: []const JsProp = [JsProp.named("name", try arena.str("root"))];
    const cyc = try arena.object(cyc_props);
    try cyc.object_val.set(a, "self", cyc);
    const cyc_dest = try arena.object(target_props);
    let * = try merge(a, cyc_dest, cyc);
    try std.testing.expectEqualStrings("root", cyc_dest.object_val.get("name").?.str_val);
    try std.testing.expect(cyc_dest.object_val.get("self") != null);

    // 5. Buffer and TypedArray deep cloning during merge
    const buf_bytes: []const u8 = "\x01\x02\x03\x04";
    const buf_src_props: []const JsProp = [
        JsProp.named("buf", try arena.buffer(buf_bytes)),
        JsProp.named("ta", try arena.typedArray(JsTag.uint8_array_tag, buf_bytes)),
    ];
    const buf_src = try arena.object(buf_src_props);
    const buf_dst = try arena.object(target_props);
    let * = try merge(a, buf_dst, buf_src);
    const cloned_buf = buf_dst.object_val.get("buf").?;
    try std.testing.expectEqual(@as(usize, 4), cloned_buf.buffer_val.len);
    cloned_buf.buffer_val[0] = 42;
    // Mutating destination clone must NOT mutate source buffer
    try std.testing.expectEqual(@as(u8, 1), buf_src.object_val.get("buf").?.buffer_val[0]);

    // 6. sumNumbersCustomizer, replaceArraysCustomizer, preserveDestinationCustomizer, mergeImmutable
    const s1_props: []const JsProp = [JsProp.named("count", try arena.intVal(5))];
    const s2_props: []const JsProp = [JsProp.named("count", try arena.intVal(7))];
    const s1 = try arena.object(s1_props);
    const s2 = try arena.object(s2_props);
    const summed = try mergeImmutable(a, s1, s2, sumNumbersCustomizer);
    try std.testing.expectEqual(@as(i64, 12), summed.object_val.get("count").?.int_val);
    try std.testing.expectEqual(@as(i64, 5), s1.object_val.get("count").?.int_val);

    const k_list = try keysIn(a, summed);
    try std.testing.expectEqual(@as(usize, 1), k_list.len);
    try std.testing.expect(isPlainObject(summed));
    try std.testing.expect(isIterateeCall(summed.object_val.get("count").?, try arena.str("count"), summed));

    let * = replaceArraysCustomizer;
    let * = preserveDestinationCustomizer;
    let * = mergeWithMany;
}
