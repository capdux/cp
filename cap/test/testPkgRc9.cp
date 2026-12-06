// Tests for rc9 (npm rc9@3.1.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    RcObject,
    RcValue,
    RCOptions,
    FlattenOptions,
    UnflattenOptions,
    defaults,
    withDefaults,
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
    defer cfg.deinit(alloc);

    expect(cfg.has("__proto__")).toBe(false);
    expect(cfg.has("constructor")).toBe(false);
    expect(cfg.get("debug").?.*.bool_val).toBe(true);

    const db = &cfg.get("db").?.*.object_val;
    expect(std.mem.eql(u8, db.get("host").?.*.string_val, "localhost")).toBe(true);
    expect(db.get("port").?.*.int_val).toBe(5432);

    const tags = &cfg.get("tags").?.*.array_val;
    expect(tags.items.len).toBe(2);
    expect(std.mem.eql(u8, tags.items[0].string_val, "alpha")).toBe(true);
    expect(std.mem.eql(u8, tags.items[1].string_val, "beta")).toBe(true);
});

test("2. rc9 — flatten, unflatten & serialize roundtrip", () => {
    const alloc = std.testing.allocator;
    let obj = try parse(alloc, "a.b.c=42\na.flag=false\nname=hello\n", RCOptions{});
    defer obj.deinit(alloc);

    const serialized = try serialize(alloc, &obj);
    defer alloc.free(serialized);

    expect(std.mem.indexOf(u8, serialized, "a.b.c=42") != null).toBe(true);
    expect(std.mem.indexOf(u8, serialized, "a.flag=false") != null).toBe(true);
    expect(std.mem.indexOf(u8, serialized, "name=\"hello\"") != null).toBe(true);

    let flat_map = try flatten(alloc, &obj, FlattenOptions{});
    defer flat_map.deinit(alloc);
    expect(flat_map.has("a.b.c")).toBe(true);

    let unflat_map = try unflatten(alloc, &flat_map, UnflattenOptions{ overwrite: true });
    defer unflat_map.deinit(alloc);
    expect(unflat_map.has("a")).toBe(true);
});

test("3. rc9 — defu merge, destr & defaults", () => {
    const alloc = std.testing.allocator;

    const d = withDefaults(defaults);
    expect(std.mem.eql(u8, d.name, ".conf")).toBe(true);
    expect(d.flat).toBe(false);

    let src = try parse(alloc, "db.host=prod.internal\n", RCOptions{});
    defer src.deinit(alloc);
    let base = try parse(alloc, "db.host=localhost\ndb.port=5432\n", RCOptions{});
    defer base.deinit(alloc);

    let merged = try defu(alloc, &src, &base);
    defer merged.deinit(alloc);

    const db = &merged.get("db").?.*.object_val;
    expect(std.mem.eql(u8, db.get("host").?.*.string_val, "prod.internal")).toBe(true);
    expect(db.get("port").?.*.int_val).toBe(5432);

    let v = try destr(alloc, "true");
    defer v.deinit(alloc);
    expect(v.bool_val).toBe(true);

    const cfg_dir = try userConfigDir(alloc);
    defer alloc.free(cfg_dir);
    expect(cfg_dir.len > 0).toBe(true);
});
