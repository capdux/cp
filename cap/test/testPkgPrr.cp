// Tests for prr (npm/prr@1.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonParser, JsonValue } from "cap:json";
import { DescriptorOptions, PropertyStore, parseFlags, makeOptionsStr, prr, prrOpts, prrMany } from "prr";

test("prr: flag parsing, single property, options struct, and batch object", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const flags = parseFlags("cew");
    expect(flags.configurable).toBe(true);
    expect(flags.enumerable).toBe(true);
    expect(flags.writable).toBe(true);

    const only_e = makeOptionsStr(JsonValue { tag: .String, str_val: "hello" }, "e");
    expect(only_e.enumerable).toBe(true);
    expect(only_e.configurable).toBe(false);
    expect(only_e.writable).toBe(false);

    let store = PropertyStore.init(alloc);
    defer store.deinit();

    * = try prr(&store, "foo", JsonValue { tag: .String, str_val: "bar" }, "cw");
    const foo = store.get("foo").?;
    expect(std.mem.eql(u8, foo.value.asString().?, "bar")).toBe(true);
    expect(foo.configurable).toBe(true);
    expect(foo.writable).toBe(true);
    expect(foo.enumerable).toBe(false);

    * = try prrOpts(&store, "foo", JsonValue { tag: .Number, num_val: 42.0 }, DescriptorOptions { enumerable: true });
    const foo2 = store.get("foo").?;
    expect(foo2.value.asNumber().?).toBe(42.0);
    expect(foo2.enumerable).toBe(true);
    expect(foo2.writable).toBe(false);

    let parser = JsonParser.init(alloc, "{\"x\":1,\"y\":2}");
    const batch = try parser.parseValue();
    * = try prrMany(&store, batch, "ce");
    expect(store.get("x").?.value.asNumber().?).toBe(1.0);
    expect(store.get("x").?.configurable).toBe(true);
    expect(store.get("y").?.enumerable).toBe(true);
});
