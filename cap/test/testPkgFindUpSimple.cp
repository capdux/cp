// Tests for find-up-simple (npm/find-up-simple@1.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { mkdir, writeFileSync, remove, rmdir } from "cap:fs";
import { EntryType, FindUpOptions, toPath, findUp, findUpSync } from "find-up-simple";

test("find-up-simple: toPath strips file:// prefix", () => {
    expect(std.mem.eql(u8, toPath("file:///tmp/demo"), "/tmp/demo")).toBe(true);
    expect(std.mem.eql(u8, toPath("/tmp/demo"), "/tmp/demo")).toBe(true);
});

test("find-up-simple: finds file walking up parent directories", () => {
    const alloc = std.testing.allocator;
    const root_dir = "/tmp/cp_find_up_simple_t1";
    mkdir(root_dir);
    mkdir("/tmp/cp_find_up_simple_t1/a");
    mkdir("/tmp/cp_find_up_simple_t1/a/b");
    mkdir("/tmp/cp_find_up_simple_t1/a/b/c");
    writeFileSync("/tmp/cp_find_up_simple_t1/marker.json", "{}\n");
    defer {
        remove("/tmp/cp_find_up_simple_t1/marker.json");
        rmdir("/tmp/cp_find_up_simple_t1/a/b/c");
        rmdir("/tmp/cp_find_up_simple_t1/a/b");
        rmdir("/tmp/cp_find_up_simple_t1/a");
        rmdir(root_dir);
    }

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
    const root_dir = "/tmp/cp_find_up_simple_t2";
    mkdir(root_dir);
    mkdir("/tmp/cp_find_up_simple_t2/sub");
    mkdir("/tmp/cp_find_up_simple_t2/sub/nested");
    mkdir("/tmp/cp_find_up_simple_t2/sub/nested/leaf");
    mkdir("/tmp/cp_find_up_simple_t2/sub/target_dir");
    writeFileSync("/tmp/cp_find_up_simple_t2/outer.txt", "hi");
    defer {
        remove("/tmp/cp_find_up_simple_t2/outer.txt");
        rmdir("/tmp/cp_find_up_simple_t2/sub/target_dir");
        rmdir("/tmp/cp_find_up_simple_t2/sub/nested/leaf");
        rmdir("/tmp/cp_find_up_simple_t2/sub/nested");
        rmdir("/tmp/cp_find_up_simple_t2/sub");
        rmdir(root_dir);
    }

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
