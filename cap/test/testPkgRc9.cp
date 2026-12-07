// Tests for rc9 (npm rc9@3.1.0 1:1 port)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    RcObject,
    RcValue,
    RCOptions,
    defaults,
    withDefaults,
    deinitObject,
    deinitValue,
    destr,
    defu,
    flatten,
    unflatten,
    parse,
    serialize,
    userConfigDir,
} from "../../packages/rc9/src/index.cp";

test("1. rc9 — parse nested, flat, arrays & prototype pollution guard", () => {
    const alloc = std.testing.allocator;
    const raw =
        "db.host=localhost\n" ++
        "db.port=5432\n" ++
        "debug=true\n" ++
        "tags[]=alpha\n" ++
        "tags[]=beta\n" ++
        "__proto__.polluted=true\n" ++
        "constructor.bad=1\n";

    let cfg = try parse(alloc, raw, RCOptions{});
    defer deinitObject(alloc, &cfg);

    expect(cfg.contains("__proto__")).toBe(false);
    expect(cfg.contains("constructor")).toBe(false);
    expect(cfg.get("debug").?.bool).toBe(true);

    const db = &cfg.getPtr("db").?.object;
    expect(std.mem.eql(u8, db.get("host").?.string, "localhost")).toBe(true);
    expect(db.get("port").?.integer).toBe(5432);

    const tags = &cfg.getPtr("tags").?.array;
    expect(tags.items.len).toBe(2);
    expect(std.mem.eql(u8, tags.items[0].string, "alpha")).toBe(true);
    expect(std.mem.eql(u8, tags.items[1].string, "beta")).toBe(true);
});

test("2. rc9 — flatten, unflatten & serialize roundtrip", () => {
    const alloc = std.testing.allocator;
    let obj = try parse(alloc, "a.b.c=42\na.flag=false\nname=hello\n", RCOptions{});
    defer deinitObject(alloc, &obj);

    const serialized = try serialize(alloc, &obj);
    defer alloc.free(serialized);
    expect(std.mem.indexOf(u8, serialized, "a.b.c=42") != null).toBe(true);
    expect(std.mem.indexOf(u8, serialized, "a.flag=false") != null).toBe(true);
    expect(std.mem.indexOf(u8, serialized, "name=\"hello\"") != null).toBe(true);

    let flat_map = try flatten(alloc, &obj);
    defer deinitObject(alloc, &flat_map);
    expect(flat_map.contains("a.b.c")).toBe(true);

    let unflat_map = try unflatten(alloc, &flat_map);
    defer deinitObject(alloc, &unflat_map);
    expect(unflat_map.contains("a")).toBe(true);
});

test("3. rc9 — defu merge, destr & defaults", () => {
    const alloc = std.testing.allocator;
    const d = withDefaults(defaults);
    expect(std.mem.eql(u8, d.name, ".conf")).toBe(true);
    expect(d.flat).toBe(false);

    let src = try parse(alloc, "db.host=prod.internal\n", RCOptions{});
    defer deinitObject(alloc, &src);
    let base = try parse(alloc, "db.host=localhost\ndb.port=5432\n", RCOptions{});
    defer deinitObject(alloc, &base);

    let merged = try defu(alloc, &src, &base);
    defer deinitObject(alloc, &merged);

    const db = &merged.getPtr("db").?.object;
    expect(std.mem.eql(u8, db.get("host").?.string, "prod.internal")).toBe(true);
    expect(db.get("port").?.integer).toBe(5432);

    let v = try destr(alloc, "true");
    defer deinitValue(alloc, &v);
    expect(v.bool).toBe(true);

    const cfg_dir = try userConfigDir(alloc);
    defer alloc.free(cfg_dir);
    expect(cfg_dir.len > 0).toBe(true);
});
