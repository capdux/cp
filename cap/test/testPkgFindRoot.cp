// Tests for find-root (npm/find-root@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { findRoot, findRootWithCheck, defaultCheck, FindRootError } from "find-root";
import { mkdir, writeFileSync } from "cap:fs";

fn customMarkerCheck(dir: []const u8): bool {
    return std.mem.endsWith(u8, dir, "/marker-root");
}

test("find-root: finds nearest package.json walking up directories", () => {
    const alloc = std.testing.allocator;
    const base = "/tmp/cp_test_find_root_pkg";
    const sub = "/tmp/cp_test_find_root_pkg/a/b/c";
    mkdir("/tmp/cp_test_find_root_pkg");
    mkdir("/tmp/cp_test_find_root_pkg/a");
    mkdir("/tmp/cp_test_find_root_pkg/a/b");
    mkdir(sub);
    writeFileSync("/tmp/cp_test_find_root_pkg/package.json", "{\"name\":\"demo\"}\n");

    const found = try findRoot(alloc, sub);
    defer alloc.free(found);
    expect(std.mem.eql(u8, found, base)).toBe(true);
    expect(defaultCheck(base)).toBe(true);
    expect(defaultCheck(sub)).toBe(false);
});

test("find-root: custom predicate and NotFound error", () => {
    const alloc = std.testing.allocator;
    const found = try findRootWithCheck(alloc, "/a/marker-root/x/y/z", customMarkerCheck);
    defer alloc.free(found);
    expect(std.mem.eql(u8, found, "/a/marker-root")).toBe(true);

    const err_res = findRootWithCheck(alloc, "/no/such/marker/here", customMarkerCheck);
    expect(err_res == FindRootError.NotFound).toBe(true);
});
