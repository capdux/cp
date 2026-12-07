// Tests for wildcard (npm/wildcard@2.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { WildcardMatcher, WildcardEntry, wildcard } from "wildcard";

test("wildcard: string matching & token extraction", () => {
    const alloc = std.testing.allocator;

    const p1 = (try wildcard(alloc, "*", "test", null)).?;
    defer alloc.free(p1);
    expect(p1.len).toBe(1);

    const p2 = (try wildcard(alloc, "foo.*", "foo.bar", null)).?;
    defer alloc.free(p2);
    expect(p2.len).toBe(2);
    expect(std.mem.eql(u8, p2[0], "foo")).toBe(true);
    expect(std.mem.eql(u8, p2[1], "bar")).toBe(true);

    const p3 = (try wildcard(alloc, "foo.*", "foo", null)).?;
    defer alloc.free(p3);
    expect(p3.len).toBe(1);

    expect((try wildcard(alloc, "foo.*", "bar", null)) == null).toBe(true);
    expect((try wildcard(alloc, "a.*.c", "a.b", null)) == null).toBe(true);
    expect((try wildcard(alloc, "a", "a.b.c", null)) == null).toBe(true);

    const p4 = (try wildcard(alloc, "a.*foo.c", "a.barfoo.c", null)).?;
    defer alloc.free(p4);
    expect(p4.len).toBe(3);

    const p5 = (try wildcard(alloc, "foo:*", "foo:bar", ":")).?;
    defer alloc.free(p5);
    expect(p5.len).toBe(2);
});

test("wildcard: array and entry matching", () => {
    const alloc = std.testing.allocator;
    const items: [4][]const u8 = ["a.b.c", "a.b", "a", "a.b.d"];

    let m1 = try WildcardMatcher.init(alloc, "a.*", null);
    defer m1.deinit();
    const r1 = try m1.matchArray(alloc, &items);
    defer alloc.free(r1);
    expect(r1.len).toBe(4);

    let m2 = try WildcardMatcher.init(alloc, "a.b.*", null);
    defer m2.deinit();
    const r2 = try m2.matchArray(alloc, &items);
    defer alloc.free(r2);
    expect(r2.len).toBe(3);

    let m3 = try WildcardMatcher.init(alloc, "a.*.c", null);
    defer m3.deinit();
    const entries: [3]WildcardEntry = [
        WildcardEntry { key: "a.b.c", value: "1" },
        WildcardEntry { key: "a.b", value: "2" },
        WildcardEntry { key: "a.x.c", value: "3" },
    ];
    const re = try m3.matchEntries(alloc, &entries);
    defer alloc.free(re);
    expect(re.len).toBe(2);
    expect(std.mem.eql(u8, re[0].value, "1")).toBe(true);
    expect(std.mem.eql(u8, re[1].value, "3")).toBe(true);
});
