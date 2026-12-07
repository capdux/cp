// Tests for lodash.defaults (npm/lodash.defaults@4.2.0)
const std = @import("std");
import {
    JsVal,
    JsObject,
    ObjKind,
    eq,
    isObject,
    isObjectLike,
    isFunction,
    isLength,
    isArrayLike,
    isIndex,
    isPrototype,
    keysIn,
    freeKeyList,
    assignInDefaults,
    defaults,
    defaultsWithProto,
    defaultsOne,
    defaultsStringMap,
    defaultsI64Map,
    defaultsOptSlice,
} from "lodash.defaults";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Classic lodash example: _.defaults({ 'a': 1 }, { 'b': 2 }, { 'a': 3 }) => { 'a': 1, 'b': 2 }
    let target = JsObject.init(alloc);
    defer target.deinit();
    try target.setOwn("a", JsVal.fromInt(1));

    let src1 = JsObject.init(alloc);
    defer src1.deinit();
    try src1.setOwn("b", JsVal.fromInt(2));

    let src2 = JsObject.init(alloc);
    defer src2.deinit();
    try src2.setOwn("a", JsVal.fromInt(3));
    try src2.setOwn("b", JsVal.fromInt(99));
    try src2.setOwn("c", JsVal.fromStr("ok"));

    const sources: [2](*const JsObject)? = [ &src1, &src2 ];
    * = try defaults(alloc, &target, &sources);

    try std.testing.expect(eq(target.get("a"), JsVal.fromInt(1)));
    try std.testing.expect(eq(target.get("b"), JsVal.fromInt(2)));
    try std.testing.expect(eq(target.get("c"), JsVal.fromStr("ok")));

    // 2. Undefined own property gets overwritten, null does NOT get overwritten
    let obj2 = JsObject.init(alloc);
    defer obj2.deinit();
    try obj2.setOwn("u", JsVal.undef());
    try obj2.setOwn("n", JsVal.nullVal());

    let src_u = JsObject.init(alloc);
    defer src_u.deinit();
    try src_u.setOwn("u", JsVal.fromInt(42));
    try src_u.setOwn("n", JsVal.fromInt(7));

    * = try defaultsOne(alloc, &obj2, &src_u);
    try std.testing.expect(eq(obj2.get("u"), JsVal.fromInt(42)));
    try std.testing.expect(obj2.get("n").isNull());

    // 3. Inherited source properties (prototype chain) + Object.prototype override rule
    let obj_proto = JsObject.initObjectProto(alloc);
    defer obj_proto.deinit();
    try obj_proto.setOwn("toString", JsVal.fromFunc(1));

    let dst = JsObject.init(alloc);
    defer dst.deinit();
    dst.setProto(&obj_proto);

    let parent_src = JsObject.init(alloc);
    defer parent_src.deinit();
    try parent_src.setOwn("inherited", JsVal.fromBool(true));

    let child_src = JsObject.init(alloc);
    defer child_src.deinit();
    child_src.setProto(&parent_src);
    try child_src.setOwn("toString", JsVal.fromStr("custom"));

    const s_arr: [1](*const JsObject)? = [&child_src];
    * = try defaultsWithProto(alloc, &dst, &s_arr, &obj_proto);
    try std.testing.expect(eq(dst.get("inherited"), JsVal.fromBool(true)));
    try std.testing.expect(eq(dst.get("toString"), JsVal.fromStr("custom")));

    // 4. Predicates & keysIn
    try std.testing.expect(isLength(JsVal.fromInt(0)));
    try std.testing.expect(!isLength(JsVal.fromInt(-1)));
    try std.testing.expect(isIndex("0", 5));
    try std.testing.expect(!isIndex("01", 5));
    try std.testing.expect(!isIndex("5", 5));
    try std.testing.expect(isPrototype(&obj_proto));

    const ks = try keysIn(alloc, &child_src);
    defer freeKeyList(alloc, ks);
    try std.testing.expect(ks.len == 2);

    // 5. Typed fast paths
    let m1: std.StringHashMapUnmanaged(i64) = .{};
    defer m1.deinit(alloc);
    try m1.put(alloc, "a", 10);
    let m2: std.StringHashMapUnmanaged(i64) = .{};
    defer m2.deinit(alloc);
    try m2.put(alloc, "a", 20);
    try m2.put(alloc, "b", 30);
    const m_srcs: [1]*const std.StringHashMapUnmanaged(i64) = [&m2];
    try defaultsI64Map(alloc, &m1, &m_srcs);
    try std.testing.expectEqual(@as(i64, 10), m1.get("a").?);
    try std.testing.expectEqual(@as(i64, 30), m1.get("b").?);

    let s_target: [3]i32? = [ 1, null, null ];
    const s_src: [3]i32? = [ 9, 2, null ];
    defaultsOptSlice(i32, &s_target, &s_src);
    try std.testing.expectEqual(@as(i32, 1), s_target[0].?);
    try std.testing.expectEqual(@as(i32, 2), s_target[1].?);
    try std.testing.expect(s_target[2] == null);
}
