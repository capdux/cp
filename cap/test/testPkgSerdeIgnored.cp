// Tests for serde-ignored (crates.io/serde_ignored@0.1.14)
const std = @import("std");
import { test, expect } from "cap:test";
import { JSON } from "cap:json";
import {
    Path,
    PathKind,
    IgnoredCollector,
    CaptureKey,
    Deserializer,
    DeserializeError,
    deserializeJsonCollecting,
    deserializeCollecting,
    auditObjectKeys,
    isStrictMatch,
} from "serde-ignored";

struct DepSpec {
    version: []const u8,
    optional: bool = false,
}

struct ItemSpec {
    id: i32,
    label: []const u8 = "",
}

struct Manifest {
    name: []const u8,
    port: u16 = 8080,
    dep: DepSpec,
    items: []ItemSpec,
}

test("serde-ignored: Path Display formatting and JSON Pointer parity", () => {
    const alloc = std.testing.allocator;
    const root = Path.root();
    const s_root = try root.formatAlloc(alloc);
    defer alloc.free(s_root);
    expect(std.mem.eql(u8, s_root, ".")).toBe(true);
    expect(root.depth()).toBe(0);

    const p_deps = Path.map(&root, "dependencies");
    const p_serde = Path.map(&p_deps, "serde");
    const p_typo = Path.map(&p_serde, "typo1");
    const s_typo = try p_typo.formatAlloc(alloc);
    defer alloc.free(s_typo);
    expect(std.mem.eql(u8, s_typo, "dependencies.serde.typo1")).toBe(true);
    expect(p_typo.depth()).toBe(3);

    const ptr = try p_typo.toJsonPointerAlloc(alloc);
    defer alloc.free(ptr);
    expect(std.mem.eql(u8, ptr, "/dependencies/serde/typo1")).toBe(true);

    const p_items = Path.map(&root, "items");
    const p_idx = Path.seq(&p_items, 2);
    const p_some = Path.some(&p_idx);
    const s_some = try p_some.formatAlloc(alloc);
    defer alloc.free(s_some);
    expect(std.mem.eql(u8, s_some, "items.2.?")).toBe(true);
});

test("serde-ignored: CaptureKey supports all primitive key types", () => {
    let ck = CaptureKey.init();
    ck.captureStr("hello");
    expect(std.mem.eql(u8, ck.asStr(), "hello")).toBe(true);
    ck.captureBool(true);
    expect(std.mem.eql(u8, ck.asStr(), "true")).toBe(true);
    ck.captureI64(-42);
    expect(std.mem.eql(u8, ck.asStr(), "-42")).toBe(true);
    ck.captureU64(9001);
    expect(std.mem.eql(u8, ck.asStr(), "9001")).toBe(true);
    ck.captureChar('A');
    expect(std.mem.eql(u8, ck.asStr(), "A")).toBe(true);
    ck.captureUnknown();
    expect(std.mem.eql(u8, ck.asStr(), "?")).toBe(true);
});

test("serde-ignored: deserializeJsonCollecting tracks nested unknown keys across objects and arrays", () => {
    const alloc = std.testing.allocator;
    const json_src =
        \\{
        \\  "name": "my-app",
        \\  "unknown_top": 123,
        \\  "dep": {
        \\    "version": "1.0.0",
        \\    "typo_flag": true
        \\  },
        \\  "items": [
        \\    { "id": 1, "label": "ok" },
        \\    { "id": 2, "extra_in_seq": "ignored" }
        \\  ]
        \\}
    ;

    let collector = IgnoredCollector.init(alloc);
    defer collector.deinit();

    const m = try deserializeJsonCollecting(Manifest, json_src, alloc, &collector);
    defer {
        alloc.free(m.name);
        alloc.free(m.dep.version);
        for (it of m.items) {
            if (it.label.len > 0) alloc.free(it.label);
        }
        alloc.free(m.items);
    }

    expect(std.mem.eql(u8, m.name, "my-app")).toBe(true);
    expect(m.port).toBe(8080);
    expect(std.mem.eql(u8, m.dep.version, "1.0.0")).toBe(true);
    expect(m.items.len).toBe(2);
    expect(m.items[1].id).toBe(2);

    expect(collector.count()).toBe(3);
    expect(collector.contains("unknown_top")).toBe(true);
    expect(collector.contains("dep.typo_flag")).toBe(true);
    expect(collector.contains("items.1.extra_in_seq")).toBe(true);
});

test("serde-ignored: isStrictMatch and auditObjectKeys", () => {
    const alloc = std.testing.allocator;
    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();

    const clean_doc = try JSON.parse(arena.allocator(), "{\"id\": 7, \"label\": \"clean\"}");
    expect(try isStrictMatch(ItemSpec, clean_doc, alloc)).toBe(true);

    const dirty_doc = try JSON.parse(arena.allocator(), "{\"id\": 7, \"bogus\": 99}");
    expect(try isStrictMatch(ItemSpec, dirty_doc, alloc)).toBe(false);

    let collector = IgnoredCollector.init(alloc);
    defer collector.deinit();
    const allowed: [2][]const u8 = ["id", "label"];
    const n_ignored = try auditObjectKeys(dirty_doc, &allowed, &collector);
    expect(n_ignored).toBe(1);
    expect(collector.contains("bogus")).toBe(true);
});
