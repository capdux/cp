// Tests for common-ancestor-path (npm/common-ancestor-path@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { PathStyle } from "cap:paths";
import { commonAncestorPath, commonAncestorPathWithStyle } from "common-ancestor-path";

test("common-ancestor-path: POSIX paths", () => {
    const alloc = std.testing.allocator;

    const p1: [3][]const u8 = [ "/a/b/c/d", "/a/b/x/y/z", "/a/b/c/i/j/k" ];
    const r1 = (try commonAncestorPath(alloc, &p1)).?;
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "/a/b")).toBe(true);

    const p2: [2][]const u8 = [ "/a/b/c", "/a/b/c" ];
    const r2 = (try commonAncestorPath(alloc, &p2)).?;
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "/a/b/c")).toBe(true);

    const p3: [2][]const u8 = [ "/a/b/../c/d", "/a/c/e" ];
    const r3 = (try commonAncestorPath(alloc, &p3)).?;
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "/a/c")).toBe(true);

    const p4: [2][]const u8 = [ "/a/b", "relative/path" ];
    const r4 = try commonAncestorPath(alloc, &p4);
    expect(r4 == null).toBe(true);
});

test("common-ancestor-path: Windows paths", () => {
    const alloc = std.testing.allocator;

    const w1: [2][]const u8 = [ "C:\\a\\b\\c", "C:\\a\\b\\x" ];
    const r1 = (try commonAncestorPathWithStyle(alloc, &w1, .Windows)).?;
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "C:\\a\\b")).toBe(true);

    const w2: [2][]const u8 = [ "c:\\a\\b\\c", "d:\\d\\e\\f" ];
    const r2 = try commonAncestorPathWithStyle(alloc, &w2, .Windows);
    expect(r2 == null).toBe(true);
});
