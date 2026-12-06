// Unit tests for packages/json-stringify-safe (1:1 port of npm json-stringify-safe@5.0.1)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    JsonKind,
    JsonNode,
    Replacement,
    StringifyOptions,
    stringify,
    stringifyCompact,
    stringifyPretty,
} from "../../packages/json-stringify-safe/src/index.cp";

fn customCycleNumber(
    alloc: std.mem.Allocator,
    _: *const JsonNode,
    key: []const u8,
    _: *const JsonNode,
    _: []const *const JsonNode,
    _: []const []const u8,
): std.mem.Allocator.Error!Replacement {
    if (std.mem.eql(u8, key, "a")) {
        return Replacement.ownedRawJson(try alloc.dupe(u8, "1"));
    }
    return Replacement.ownedRawJson(try alloc.dupe(u8, "2"));
}

fn bangStringReplacer(
    alloc: std.mem.Allocator,
    _: (*const JsonNode)?,
    _: []const u8,
    value: *const JsonNode,
    cycle_str: ([]const u8)?,
): std.mem.Allocator.Error!Replacement {
    if (cs := cycle_str) {
        return Replacement.ownedString(try std.fmt.allocPrint(alloc, "{s}!", .{cs}));
    }
    if (value.kind == JsonKind.String) {
        return Replacement.ownedString(try std.fmt.allocPrint(alloc, "{s}!", .{value.str_val}));
    }
    return Replacement.keep();
}

test("1. json-stringify-safe — root circular object and intermediary cycle", () => {
    const alloc = std.heap.page_allocator;

    const obj = JsonNode.createObject(alloc)?;
    defer obj.destroyShallow(alloc);
    const alice = JsonNode.createString(alloc, "Alice")?;
    defer alice.destroyShallow(alloc);

    obj.set(alloc, "name", alice)?;
    obj.set(alloc, "self", obj)?;

    const json1 = stringifyCompact(alloc, obj)?;
    defer alloc.free(json1);
    expect(std.mem.eql(u8, json1, "{\"name\":\"Alice\",\"self\":\"[Circular ~]\"}")).toBe(true);

    // Intermediary object pointing back to root
    const identity = JsonNode.createObject(alloc)?;
    defer identity.destroyShallow(alloc);
    identity.set(alloc, "self", obj)?;
    obj.set(alloc, "self", identity)?;

    const json2 = stringifyCompact(alloc, obj)?;
    defer alloc.free(json2);
    expect(std.mem.eql(u8, json2, "{\"name\":\"Alice\",\"self\":{\"self\":\"[Circular ~]\"}}")).toBe(true);
});

test("2. json-stringify-safe — deeper circular objects & circular objects inside arrays", () => {
    const alloc = std.heap.page_allocator;

    const root = JsonNode.createObject(alloc)?;
    defer root.destroyShallow(alloc);
    const alice = JsonNode.createString(alloc, "Alice")?;
    defer alice.destroyShallow(alloc);
    const bob_name = JsonNode.createString(alloc, "Bob")?;
    defer bob_name.destroyShallow(alloc);
    const eve_name = JsonNode.createString(alloc, "Eve")?;
    defer eve_name.destroyShallow(alloc);

    const bob = JsonNode.createObject(alloc)?;
    defer bob.destroyShallow(alloc);
    bob.set(alloc, "name", bob_name)?;
    bob.set(alloc, "self", bob)?;

    const eve = JsonNode.createObject(alloc)?;
    defer eve.destroyShallow(alloc);
    eve.set(alloc, "name", eve_name)?;
    eve.set(alloc, "self", eve)?;

    const children = JsonNode.createArray(alloc)?;
    defer children.destroyShallow(alloc);
    children.push(alloc, bob)?;
    children.push(alloc, eve)?;

    root.set(alloc, "name", alice)?;
    root.set(alloc, "children", children)?;

    const json = stringifyCompact(alloc, root)?;
    defer alloc.free(json);
    expect(std.mem.eql(
        u8,
        json,
        "{\"name\":\"Alice\",\"children\":[{\"name\":\"Bob\",\"self\":\"[Circular ~.children.0]\"},{\"name\":\"Eve\",\"self\":\"[Circular ~.children.1]\"}]}",
    )).toBe(true);
});

test("3. json-stringify-safe — circular arrays & repeated non-circular shared objects", () => {
    const alloc = std.heap.page_allocator;

    // Circular array
    const arr = JsonNode.createArray(alloc)?;
    defer arr.destroyShallow(alloc);
    arr.push(alloc, arr)?;
    arr.push(alloc, arr)?;

    const arr_json = stringifyCompact(alloc, arr)?;
    defer alloc.free(arr_json);
    expect(std.mem.eql(u8, arr_json, "[\"[Circular ~]\",\"[Circular ~]\"]")).toBe(true);

    // Repeated non-circular object (must NOT be flagged as circular!)
    const shared = JsonNode.createObject(alloc)?;
    defer shared.destroyShallow(alloc);
    const name = JsonNode.createString(alloc, "Alice")?;
    defer name.destroyShallow(alloc);
    shared.set(alloc, "name", name)?;

    const container = JsonNode.createObject(alloc)?;
    defer container.destroyShallow(alloc);
    container.set(alloc, "alice1", shared)?;
    container.set(alloc, "alice2", shared)?;

    const dag_json = stringifyCompact(alloc, container)?;
    defer alloc.free(dag_json);
    expect(std.mem.eql(u8, dag_json, "{\"alice1\":{\"name\":\"Alice\"},\"alice2\":{\"name\":\"Alice\"}}")).toBe(true);
});

test("4. json-stringify-safe — custom cycleReplacer, replacer-after-cycle, and pretty spaces", () => {
    const alloc = std.heap.page_allocator;

    const obj = JsonNode.createObject(alloc)?;
    defer obj.destroyShallow(alloc);
    obj.set(alloc, "a", obj)?;
    obj.set(alloc, "b", obj)?;

    const decycled = stringify(alloc, obj, StringifyOptions{
        .cycle_replacer = customCycleNumber,
    })?;
    defer alloc.free(decycled);
    expect(std.mem.eql(u8, decycled, "{\"a\":1,\"b\":2}")).toBe(true);

    // Replacer runs AFTER circular description (upstream behavior)
    const obj2 = JsonNode.createObject(alloc)?;
    defer obj2.destroyShallow(alloc);
    const alice = JsonNode.createString(alloc, "Alice")?;
    defer alice.destroyShallow(alloc);
    obj2.set(alloc, "name", alice)?;
    obj2.set(alloc, "self", obj2)?;

    const replaced = stringify(alloc, obj2, StringifyOptions{
        .replacer = bangStringReplacer,
    })?;
    defer alloc.free(replaced);
    expect(std.mem.eql(u8, replaced, "{\"name\":\"Alice!\",\"self\":\"[Circular ~]!\"}")).toBe(true);

    const pretty = stringifyPretty(alloc, obj2, 2)?;
    defer alloc.free(pretty);
    expect(std.mem.eql(u8, pretty, "{\n  \"name\": \"Alice\",\n  \"self\": \"[Circular ~]\"\n}")).toBe(true);
});
