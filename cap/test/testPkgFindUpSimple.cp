// Tests for find-up-simple (npm/find-up-simple@1.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { EntryType, FindUpOptions, toPath, findUp, findUpSync } from "find-up-simple";

test("find-up-simple: toPath strips file:// prefix", () => {
    expect(std.mem.eql(u8, toPath("file:///tmp/demo"), "/tmp/demo")).toBe(true);
    expect(std.mem.eql(u8, toPath("/tmp/demo"), "/tmp/demo")).toBe(true);
});

test("find-up-simple: finds file walking up parent directories", () => {
    const alloc = std.testing.allocator;
    let tmp = std.testing.tmpDir({});
    defer tmp.cleanup();
    try tmp.dir.writeFile({ sub_path: "marker.json", data: "{}\n" });
    try tmp.dir.makePath("a/b/c");

    const root_dir = try tmp.dir.realpathAlloc(alloc, ".");
    defer alloc.free(root_dir);
    const dp: [2][]const u8 = [root_dir, "a/b/c"];
    const deep_dir = try std.fs.path.join(alloc, &dp);
    defer alloc.free(deep_dir);

    const found = (try findUpSync(alloc, "marker.json", FindUpOptions { cwd: deep_dir, stop_at: root_dir })).?;
    defer alloc.free(found);
    const ep: [2][]const u8 = [root_dir, "marker.json"];
    const expected = try std.fs.path.join(alloc, &ep);
    defer alloc.free(expected);
    expect(std.mem.eql(u8, found, expected)).toBe(true);
});

test("find-up-simple: respects stopAt boundary and directory entry_type", () => {
    const alloc = std.testing.allocator;
    let tmp = std.testing.tmpDir({});
    defer tmp.cleanup();
    try tmp.dir.writeFile({ sub_path: "outer.txt", data: "hi" });
    try tmp.dir.makePath("sub/nested/leaf");
    try tmp.dir.makePath("sub/target_dir");

    const root_dir = try tmp.dir.realpathAlloc(alloc, ".");
    defer alloc.free(root_dir);
    const sp: [2][]const u8 = [root_dir, "sub"];
    const sub_dir = try std.fs.path.join(alloc, &sp);
    defer alloc.free(sub_dir);
    const lp: [2][]const u8 = [root_dir, "sub/nested/leaf"];
    const leaf_dir = try std.fs.path.join(alloc, &lp);
    defer alloc.free(leaf_dir);

    const stopped = try findUp(alloc, "outer.txt", FindUpOptions { cwd: leaf_dir, stop_at: sub_dir });
    expect(stopped == null).toBe(true);

    const found_dir = (try findUpSync(alloc, "target_dir", FindUpOptions {
        cwd: leaf_dir,
        entry_type: EntryType.directory,
        stop_at: root_dir,
    })).?;
    defer alloc.free(found_dir);
    const edp: [2][]const u8 = [root_dir, "sub/target_dir"];
    const expected_dir = try std.fs.path.join(alloc, &edp);
    defer alloc.free(expected_dir);
    expect(std.mem.eql(u8, found_dir, expected_dir)).toBe(true);
});
