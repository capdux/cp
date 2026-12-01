// Deep production test for cap:js/value (JsVal dynamic fallback runtime)
const std = @import("std");
import { test, expect_eq } from "cap:test";
import { JsVal, JsValTag, JsProp } from "cap:js/value";
import { JsVal as RootJsVal } from "cap:js";

pub fn main() {
    test("JsVal constructors, typeof, truthiness & strict equality", () => {
        const u = JsVal.undef();
        const n = JsVal.nullVal();
        const b = JsVal.boolean(true);
        const f = JsVal.num(42.5);
        const i = JsVal.int(100);
        const s = JsVal.str("hello");

        expect_eq(std.mem.eql(u8, u.typeOf(), "undefined"), true);
        expect_eq(std.mem.eql(u8, n.typeOf(), "object"), true);
        expect_eq(std.mem.eql(u8, b.typeOf(), "boolean"), true);
        expect_eq(std.mem.eql(u8, f.typeOf(), "number"), true);
        expect_eq(std.mem.eql(u8, s.typeOf(), "string"), true);

        expect_eq(u.isTruthy(), false);
        expect_eq(n.isTruthy(), false);
        expect_eq(u.isNullish(), true);
        expect_eq(n.isNullish(), true);
        expect_eq(JsVal.num(0.0).isTruthy(), false);
        expect_eq(JsVal.str("").isTruthy(), false);
        expect_eq(b.isTruthy(), true);
        expect_eq(f.isTruthy(), true);
        expect_eq(s.isTruthy(), true);

        expect_eq(i.asInt(), 100);
        expect_eq(JsVal.str("123").asInt(), 123);
        expect_eq(s.eq(RootJsVal.str("hello")), true);
        expect_eq(s.eq(JsVal.num(1.0)), false);
    });

    test("JsVal object/array mutation, get/at/has/add & JSON round-trip", () => {
        let test_arena: std.heap.ArenaAllocator = std.heap.ArenaAllocator.init(std.heap.page_allocator);
        defer test_arena.deinit();
        const alloc: std.mem.Allocator = test_arena.allocator();

        let obj = JsVal.emptyObject();
        obj.set(alloc, "name", JsVal.str("cp")) catch unreachable;
        obj.set(alloc, "ver", JsVal.int(2)) catch unreachable;
        obj.set(alloc, "ver", JsVal.int(3)) catch unreachable;

        expect_eq(obj.has("name"), true);
        expect_eq(obj.has("missing"), false);
        expect_eq(std.mem.eql(u8, obj.get("name").asStr(), "cp"), true);
        expect_eq(obj.get("ver").asInt(), 3);
        expect_eq(obj.get("missing").tag == JsValTag.Undefined, true);

        let arr = JsVal.emptyArray();
        arr.push(alloc, JsVal.int(10)) catch unreachable;
        arr.push(alloc, JsVal.str("twenty")) catch unreachable;
        expect_eq(arr.len(), 2);
        expect_eq(arr.at(0).asInt(), 10);
        expect_eq(std.mem.eql(u8, arr.at(1).asStr(), "twenty"), true);
        expect_eq(arr.at(9).tag == JsValTag.Undefined, true);

        // JS `+` operator semantics
        const sum_num: JsVal = JsVal.int(10).add(alloc, JsVal.int(5)) catch unreachable;
        expect_eq(sum_num.asInt(), 15);
        const sum_str: JsVal = JsVal.str("v").add(alloc, JsVal.int(3)) catch unreachable;
        expect_eq(std.mem.eql(u8, sum_str.asStr(), "v3"), true);

        // JSON round-trip
        obj.set(alloc, "items", arr) catch unreachable;
        const json_str: []u8 = obj.toJson(alloc) catch unreachable;
        const parsed: JsVal = JsVal.fromJson(alloc, json_str) catch unreachable;
        expect_eq(std.mem.eql(u8, parsed.get("name").asStr(), "cp"), true);
        expect_eq(parsed.get("ver").asInt(), 3);
        expect_eq(parsed.get("items").at(0).asInt(), 10);
        expect_eq(std.mem.eql(u8, parsed.get("items").at(1).asStr(), "twenty"), true);
    });
}
