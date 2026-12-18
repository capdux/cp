// Tests for utila (npm/utila@0.5.0-dev.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonParser, JsonValue } from "cap:json";
import {
    repeat,
    pad,
    padInt,
    clamp,
    numberIsInt,
    valueIsInt,
    isBareObject,
    typeOf,
    clone,
    valueEquals,
    simpleClone,
    arrayEqual,
    pluck,
    pluckItem,
    pluckOneItem,
    pluckMultiple,
    injectInIndex,
    override,
    append,
    groupProps,
    GroupMatcher,
    GroupRule,
    ClassDescriptor,
    MixinMember,
    implement,
    mix,
    LiteEmitter,
    Emitter,
    PipingEmitter,
} from "utila";

fn hookInc(raw_ctx: (*anyopaque)?) {
    let counter: *usize = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    counter.* += 1;
}

fn eventSum(val: JsonValue, raw_ctx: (*anyopaque)?) {
    let total: *f64 = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    if (n := val.asNumber()) {
        total.* += n;
    }
}

fn anyCounter(val: JsonValue, ev_name: []const u8, raw_ctx: (*anyopaque)?) {
    * = val;
    * = ev_name;
    let count: *usize = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    count.* += 1;
}

test("utila: string, math, and common helpers", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    expect(std.mem.eql(u8, try repeat(alloc, "ab", 3), "ababab")).toBe(true);
    expect(std.mem.eql(u8, try pad(alloc, "7", 4, "0"), "0007")).toBe(true);
    expect(std.mem.eql(u8, try padInt(alloc, 42, 5, "0"), "00042")).toBe(true);
    expect(clamp(15.0, 0.0, 10.0)).toBe(10.0);
    expect(numberIsInt(4.0)).toBe(true);
    expect(numberIsInt(4.5)).toBe(false);
    expect(valueIsInt(JsonValue { tag: .Number, num_val: 7.0 })).toBe(true);
    expect(valueIsInt(JsonValue { tag: .String, str_val: "7" })).toBe(false);

    let p = JsonParser.init(alloc, "{\"a\":1,\"b\":[2,3]}");
    const obj = try p.parseValue();
    expect(isBareObject(obj)).toBe(true);
    expect(std.mem.eql(u8, typeOf(obj), "object")).toBe(true);
    const cloned = try clone(alloc, obj);
    expect(valueEquals(obj, cloned)).toBe(true);
});

test("utila: array pluck, inject, and equality", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const seed: [5]JsonValue = [
        JsonValue { tag: .Number, num_val: 1.0 },
        JsonValue { tag: .Number, num_val: 2.0 },
        JsonValue { tag: .Number, num_val: 2.0 },
        JsonValue { tag: .Number, num_val: 3.0 },
        JsonValue { tag: .Number, num_val: 4.0 },
    ];
    let list = try simpleClone(alloc, &seed);
    expect(arrayEqual(list.items, &seed)).toBe(true);

    pluckOneItem(&list, JsonValue { tag: .Number, num_val: 2.0 });
    expect(list.items.len).toBe(4);
    pluckItem(&list, JsonValue { tag: .Number, num_val: 2.0 });
    expect(list.items.len).toBe(3);

    try injectInIndex(alloc, &list, 1, JsonValue { tag: .Number, num_val: 99.0 });
    expect(list.items[1].asNumber().?).toBe(99.0);

    const drop_idx: [2]usize = [0, 2];
    try pluckMultiple(alloc, &list, &drop_idx);
    expect(list.items.len).toBe(2);
    expect(list.items[0].asNumber().?).toBe(99.0);
    expect(list.items[1].asNumber().?).toBe(4.0);
    pluck(&list, 0);
    expect(list.items.len).toBe(1);
});

test("utila: object override, append, and groupProps", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let p1 = JsonParser.init(alloc, "{\"a\":1,\"nested\":{\"x\":10,\"y\":20}}");
    const base = try p1.parseValue();
    let p2 = JsonParser.init(alloc, "{\"a\":9,\"extra\":5,\"nested\":{\"y\":99}}");
    const patch = try p2.parseValue();

    const ov = try override(alloc, base, patch);
    expect(ov.get("a").?.asNumber().?).toBe(9.0);
    expect(ov.get("extra") == null).toBe(true);
    expect(ov.get("nested").?.get("x").?.asNumber().?).toBe(10.0);
    expect(ov.get("nested").?.get("y").?.asNumber().?).toBe(99.0);

    const ap = try append(alloc, base, patch);
    expect(ap.get("extra").?.asNumber().?).toBe(5.0);

    const m_num: [1]GroupMatcher = [GroupMatcher { kind: .Exact, pattern: "a" }];
    const m_pre: [1]GroupMatcher = [GroupMatcher { kind: .Prefix, pattern: "ex" }];
    const rules: [2]GroupRule = [
        GroupRule { name: "primary", matchers: &m_num },
        GroupRule { name: "extras", matchers: &m_pre },
    ];
    const grouped = try groupProps(alloc, ap, &rules);
    expect(grouped.get("primary").?.get("a").?.asNumber().?).toBe(9.0);
    expect(grouped.get("extras").?.get("extra").?.asNumber().?).toBe(5.0);
    expect(grouped.get("rest").?.get("nested") != null).toBe(true);
});

test("utila: classic mixins and event emitters", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let mixin_a = ClassDescriptor.init(alloc, "MixinA");
    try mixin_a.addMember(MixinMember { name: "greet", tag: "fn" });
    try mixin_a.addMember(MixinMember { name: "__initMixinA", hook: hookInc });

    let cls = ClassDescriptor.init(alloc, "MyClass");
    const mixins: [1]*const ClassDescriptor = [&mixin_a];
    * = try implement(&cls, &mixins);
    expect(cls.hasMember("greet")).toBe(true);

    let cls2 = ClassDescriptor.init(alloc, "MixedClass");
    * = try mix(&cls2, &mixins);
    let init_count: usize = 0;
    cls2.initMixinsFor(&init_count);
    expect(init_count).toBe(1);

    let lite = LiteEmitter.init(alloc);
    let sum: f64 = 0.0;
    * = try lite.once("tick", eventSum, &sum);
    lite.emit("tick", JsonValue { tag: .Number, num_val: 5.0 });
    lite.emit("tick", JsonValue { tag: .Number, num_val: 5.0 });
    expect(sum).toBe(5.0);

    let em = Emitter.init(alloc);
    let any_cnt: usize = 0;
    * = try em.onAnyEvent(anyCounter, &any_cnt);
    * = try em.on("data", eventSum, &sum);
    em.emit("data", JsonValue { tag: .Number, num_val: 10.0 });
    try em.disableEmitter("data");
    em.emit("data", JsonValue { tag: .Number, num_val: 100.0 });
    try em.enableEmitter("data");
    em.emit("data", JsonValue { tag: .Number, num_val: 2.0 });
    expect(sum).toBe(17.0);
    expect(any_cnt).toBe(2);

    let src = PipingEmitter.init(alloc);
    let dst = PipingEmitter.init(alloc);
    * = try dst.on("msg", eventSum, &sum);
    * = try src.pipe(&dst);
    src.emit("msg", JsonValue { tag: .Number, num_val: 3.0 });
    expect(sum).toBe(20.0);
});
