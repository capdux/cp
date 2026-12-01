// End-to-end test for cpc Plan-B JsVal syntax sugar (implicit literal boxing & v["k"]/v[i] indexing)
const std = @import("std");
import { test, expect_eq } from "cap:test";
import { JsVal, JsValTag } from "cap:js/value";

fn returnBoxedStr(): JsVal {
    return "boxed_ok";
}

fn returnBoxedNull(): JsVal {
    return null;
}

fn acceptBoxed(v: JsVal): i64 {
    return v.asInt();
}

pub fn main() {
    test("Plan-B JsVal implicit literal boxing (var, assign, return, call arg)", () => {
        const s: JsVal = "hello";
        const n: JsVal = 42;
        const f: JsVal = 3.5;
        const b: JsVal = true;
        let x: JsVal = null;

        expect_eq(std.mem.eql(u8, s.asStr(), "hello"), true);
        expect_eq(n.asInt(), 42);
        expect_eq(f.asNum() > 3.4 && f.asNum() < 3.6, true);
        expect_eq(b.asBool(), true);
        expect_eq(x.tag == JsValTag.Null, true);

        // Reassignment boxing
        x = "updated";
        expect_eq(std.mem.eql(u8, x.asStr(), "updated"), true);
        x = 99;
        expect_eq(x.asInt(), 99);
        x = null;
        expect_eq(x.tag == JsValTag.Null, true);

        // Return & call argument boxing
        const r1: JsVal = returnBoxedStr();
        const r2: JsVal = returnBoxedNull();
        expect_eq(std.mem.eql(u8, r1.asStr(), "boxed_ok"), true);
        expect_eq(r2.tag == JsValTag.Null, true);
        expect_eq(acceptBoxed(123), 123);
    });

    test("Plan-B JsVal v[\"key\"] and v[idx] indexing sugar & chained access", () => {
        let test_arena: std.heap.ArenaAllocator = std.heap.ArenaAllocator.init(std.heap.page_allocator);
        defer test_arena.deinit();
        const alloc: std.mem.Allocator = test_arena.allocator();

        let inner = JsVal.emptyObject();
        inner.set(alloc, "lang", "cp") catch unreachable;
        inner.set(alloc, "score", 100) catch unreachable;

        let root = JsVal.emptyObject();
        root.set(alloc, "meta", inner) catch unreachable;

        let arr = JsVal.emptyArray();
        arr.push(alloc, "first") catch unreachable;
        arr.push(alloc, 777) catch unreachable;
        root.set(alloc, "list", arr) catch unreachable;

        // Direct, dynamic JsVal key, and chained indexing sugar
        const meta: JsVal = root["meta"];
        const lang: JsVal = meta["lang"];
        const dyn_key: JsVal = "score";
        const score: JsVal = root["meta"][dyn_key];
        const dyn_idx: JsVal = 1;
        const first: JsVal = root["list"][0];
        const second: JsVal = root["list"][dyn_idx];
        const missing: JsVal = root["nonexistent"];

        expect_eq(std.mem.eql(u8, lang.asStr(), "cp"), true);
        expect_eq(score.asInt(), 100);
        expect_eq(std.mem.eql(u8, first.asStr(), "first"), true);
        expect_eq(second.asInt(), 777);
        expect_eq(missing.tag == JsValTag.Undefined, true);
    });
}
