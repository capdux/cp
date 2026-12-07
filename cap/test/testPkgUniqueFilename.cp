// Tests for unique-filename (npm/unique-filename@6.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { uniqueFilename, uniqueTempFile } from "unique-filename";

test("unique-filename: deterministic with prefix and uniq", () => {
    const alloc = std.testing.allocator;
    const f1 = try uniqueFilename(alloc, "/tmp", "my-test", "/etc/passwd");
    defer alloc.free(f1);
    const f2 = try uniqueFilename(alloc, "/tmp", "my-test", "/etc/passwd");
    defer alloc.free(f2);
    expect(std.mem.eql(u8, f1, f2)).toBe(true);
    expect(std.mem.startsWith(u8, f1, "/tmp/my-test-")).toBe(true);
    expect(f1.len == "/tmp/my-test-".len + 8).toBe(true);
});

test("unique-filename: without prefix", () => {
    const alloc = std.testing.allocator;
    const f = try uniqueTempFile(alloc, "/var/cache");
    defer alloc.free(f);
    expect(std.mem.startsWith(u8, f, "/var/cache/")).toBe(true);
    expect(f.len == "/var/cache/".len + 8).toBe(true);
});
