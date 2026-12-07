const std = @import("std");
import {
    CloneArena,
    JsBuilder,
    JsProp,
    JsMapEntry,
    JsTag,
    JsValue,
    cloneDeep,
    clone,
    getValue,
    isDeepEqualSimple,
    ptrKey,
} from "../../packages/lodash.clonedeep/src/index.cp";

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let arena = CloneArena.init(alloc);
    defer arena.deinit();
    let b = JsBuilder.init(&arena);

    // 1. Primitives & Date & RegExp (preserving lastIndex)
    const num = try b.intVal(42);
    const num_c = try cloneDeep(&arena, num);
    try std.testing.expect(num != num_c);
    try std.testing.expect(isDeepEqualSimple(num, num_c));

    const dt = try b.date(1700000000000.0);
    const dt_c = try cloneDeep(&arena, dt);
    try std.testing.expect(dt != dt_c);
    try std.testing.expect(isDeepEqualSimple(dt, dt_c));

    const re = try b.regexp("abc+", "gi", 7);
    const re_c = try cloneDeep(&arena, re);
    try std.testing.expect(re != re_c);
    try std.testing.expect(isDeepEqualSimple(re, re_c));

    // 2. Buffer, ArrayBuffer, DataView, TypedArray (independent deep copies)
    const buf = try b.buffer("hello");
    let buf_c = try cloneDeep(&arena, buf);
    try std.testing.expect(buf != buf_c);
    try std.testing.expect(isDeepEqualSimple(buf, buf_c));
    buf_c.buffer_val[0] = 'H';
    try std.testing.expectEqualStrings("hello", buf.buffer_val);
    try std.testing.expectEqualStrings("Hello", buf_c.buffer_val);

    const ta = try b.typedArray(.uint8_tag, "1234");
    const ta_c = try cloneDeep(&arena, ta);
    try std.testing.expect(ta != ta_c);
    try std.testing.expect(isDeepEqualSimple(ta, ta_c));

    // 3. Nested object + array + symbol property
    const v1 = try b.intVal(1);
    const v2 = try b.intVal(2);
    const arr_items: []const *const JsValue = [v1, v2];
    const arr = try b.array(arr_items);

    const sym_v = try b.str("secret");
    const props: []const JsProp = [
        JsProp.named("nums", arr),
        JsProp.sym(99, sym_v),
        JsProp.hidden("skip", v1),
    ];
    const obj = try b.object(props);
    const obj_c = try cloneDeep(&arena, obj);
    try std.testing.expect(obj != obj_c);

    // Enumerable named & symbol copied; non-enumerable skipped
    const nums_c = getValue(obj_c, "nums").?;
    try std.testing.expect(nums_c != arr);
    try std.testing.expect(isDeepEqualSimple(arr, nums_c));
    try std.testing.expect(obj_c.object_val.findSymbol(99) != null);
    try std.testing.expect(getValue(obj_c, "skip") == null);

    // Shallow clone shares nested array pointer
    const obj_shallow = try clone(&arena, obj);
    const nums_s = getValue(obj_shallow, "nums").?;
    try std.testing.expect(ptrKey(nums_s) == ptrKey(arr));

    // 4. Map & Set deep clone
    const k1 = try b.str("k1");
    const m_entries: []const JsMapEntry = [JsMapEntry { key: k1, val: arr }];
    const m = try b.map(m_entries);
    const m_c = try cloneDeep(&arena, m);
    try std.testing.expect(m != m_c);
    try std.testing.expectEqual(@as(usize, 1), m_c.map_val.len);
    try std.testing.expect(m_c.map_val[0].val != arr);

    const s_items: []const *const JsValue = [k1, v1];
    const s = try b.set(s_items);
    const s_c = try cloneDeep(&arena, s);
    try std.testing.expect(s != s_c);
    try std.testing.expectEqual(@as(usize, 2), s_c.set_val.len);

    // 5. Cyclic object graph
    let cyc_props = try arena.allocPropSlice(1);
    let cyc = try arena.allocValue(JsValue.fromObject(
        .{ id: 1, ctor_id: 0, is_plain: true, is_proto: false, props: cyc_props },
    ));
    cyc_props[0] = JsProp.named("self", cyc);
    const cyc_c = try cloneDeep(&arena, cyc);
    try std.testing.expect(cyc_c != cyc);
    const cyc_self = getValue(cyc_c, "self").?;
    try std.testing.expect(ptrKey(cyc_self) == ptrKey(cyc_c));
}
