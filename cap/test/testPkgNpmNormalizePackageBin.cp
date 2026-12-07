// cap/test/testPkgNpmNormalizePackageBin.cp — Tests for npm-normalize-package-bin package
const std = @import("std");
import { test, expect } from "cap:test";
import { normalize, sanitizeBinKey, sanitizeBinTarget } from "npm-normalize-package-bin";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("npm-normalize-package-bin: string bin with scoped and unscoped package name", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let p1 = try std.json.parseFromSlice(std.json.Value, alloc, "{\"name\":\"my-cli\",\"bin\":\"./bin/cli.js\"}", .{});
    try normalize(alloc, &p1.value.object);
    const b1 = p1.value.object.get("bin").?.object;
    expect(b1.count() == 1).toBe(true);
    expect(strEq(b1.get("my-cli").?.string, "bin/cli.js")).toBe(true);

    let p2 = try std.json.parseFromSlice(std.json.Value, alloc, "{\"name\":\"@scope/tool\",\"bin\":\"bin\\\\tool.js\"}", .{});
    try normalize(alloc, &p2.value.object);
    expect(strEq(p2.value.object.get("bin").?.object.get("tool").?.string, "bin/tool.js")).toBe(true);

    let p3 = try std.json.parseFromSlice(std.json.Value, alloc, "{\"bin\":\"./bin/cli.js\"}", .{});
    try normalize(alloc, &p3.value.object);
    expect(p3.value.object.get("bin") == null).toBe(true);
});

test("npm-normalize-package-bin: array bin normalization", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let p = try std.json.parseFromSlice(std.json.Value, alloc, "{\"name\":\"arr-pkg\",\"bin\":[\"./bin/a.js\",\"scripts/b.sh\"]}", .{});
    try normalize(alloc, &p.value.object);
    const b = p.value.object.get("bin").?.object;
    expect(b.count() == 2).toBe(true);
    expect(strEq(b.get("a.js").?.string, "bin/a.js")).toBe(true);
    expect(strEq(b.get("b.sh").?.string, "scripts/b.sh")).toBe(true);
});

test("npm-normalize-package-bin: object bin sanitization and path traversal defense", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let p = try std.json.parseFromSlice(std.json.Value, alloc, "{\"name\":\"obj-pkg\",\"bin\":{\"../../evil:cmd\\\\name\":\"../../bin/good.js\",\"bad-target\":\"../..\",\"non-string\":123,\"..\":\"bin/ok.js\"}}", .{});
    try normalize(alloc, &p.value.object);
    const b = p.value.object.get("bin").?.object;
    expect(b.count() == 1).toBe(true);
    expect(strEq(b.get("name").?.string, "bin/good.js")).toBe(true);
});

test("npm-normalize-package-bin: empty/invalid bin removed and helpers", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let p1 = try std.json.parseFromSlice(std.json.Value, alloc, "{\"name\":\"x\"}", .{});
    try normalize(alloc, &p1.value.object);
    expect(p1.value.object.get("bin") == null).toBe(true);

    let p2 = try std.json.parseFromSlice(std.json.Value, alloc, "{\"name\":\"x\",\"bin\":42}", .{});
    try normalize(alloc, &p2.value.object);
    expect(p2.value.object.get("bin") == null).toBe(true);

    const k = try sanitizeBinKey(alloc, "a:b\\c");
    expect(strEq(k, "c")).toBe(true);
    const t = try sanitizeBinTarget(alloc, "./dir\\sub/../file.js");
    expect(strEq(t, "dir/file.js")).toBe(true);
});
