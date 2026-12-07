// Tests for ignore-walk (npm/ignore-walk@9.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { mkdir, writeFileSync, remove, rmdir } from "cap:fs";
import { walkSync, walk, freeResults, Walker, WalkOptions } from "ignore-walk";

fn containsPath(list: []const []u8, target: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, target)) return true;
    }
    return false;
}

test("ignore-walk: hierarchical .gitignore and negation rules", () => {
    const alloc = std.testing.allocator;
    const base = "/tmp/cp_test_ignore_walk_1";
    mkdir(base);
    mkdir("/tmp/cp_test_ignore_walk_1/src");
    mkdir("/tmp/cp_test_ignore_walk_1/dist");
    mkdir("/tmp/cp_test_ignore_walk_1/empty_dir");

    writeFileSync("/tmp/cp_test_ignore_walk_1/.gitignore", "# comment\n*.log\ndist/\n!important.log\n");
    writeFileSync("/tmp/cp_test_ignore_walk_1/keep.txt", "ok");
    writeFileSync("/tmp/cp_test_ignore_walk_1/debug.log", "ignored");
    writeFileSync("/tmp/cp_test_ignore_walk_1/important.log", "re-included");
    writeFileSync("/tmp/cp_test_ignore_walk_1/dist/bundle.js", "ignored dir");
    writeFileSync("/tmp/cp_test_ignore_walk_1/src/.gitignore", "*.tmp\n");
    writeFileSync("/tmp/cp_test_ignore_walk_1/src/app.cp", "code");
    writeFileSync("/tmp/cp_test_ignore_walk_1/src/cache.tmp", "ignored nested");
    writeFileSync("/tmp/cp_test_ignore_walk_1/src/sub.log", "ignored by parent");

    defer {
        remove("/tmp/cp_test_ignore_walk_1/src/sub.log");
        remove("/tmp/cp_test_ignore_walk_1/src/cache.tmp");
        remove("/tmp/cp_test_ignore_walk_1/src/app.cp");
        remove("/tmp/cp_test_ignore_walk_1/src/.gitignore");
        remove("/tmp/cp_test_ignore_walk_1/dist/bundle.js");
        remove("/tmp/cp_test_ignore_walk_1/important.log");
        remove("/tmp/cp_test_ignore_walk_1/debug.log");
        remove("/tmp/cp_test_ignore_walk_1/keep.txt");
        remove("/tmp/cp_test_ignore_walk_1/.gitignore");
        rmdir("/tmp/cp_test_ignore_walk_1/empty_dir");
        rmdir("/tmp/cp_test_ignore_walk_1/dist");
        rmdir("/tmp/cp_test_ignore_walk_1/src");
        rmdir("/tmp/cp_test_ignore_walk_1");
    }

    const ig_files: [1][]const u8 = [".gitignore"];
    const files = try walkSync(alloc, WalkOptions {
        path: base,
        ignore_files: &ig_files,
        include_empty: false,
    });
    defer freeResults(alloc, files);

    expect(containsPath(files, "keep.txt")).toBe(true);
    expect(containsPath(files, "important.log")).toBe(true);
    expect(containsPath(files, "src/app.cp")).toBe(true);
    expect(containsPath(files, "debug.log")).toBe(false);
    expect(containsPath(files, "dist/bundle.js")).toBe(false);
    expect(containsPath(files, "src/cache.tmp")).toBe(false);
    expect(containsPath(files, "src/sub.log")).toBe(false);
    expect(containsPath(files, "empty_dir")).toBe(false);

    // With include_empty = true and Walker.init
    const walker = Walker.init(WalkOptions {
        path: base,
        ignore_files: &ig_files,
        include_empty: true,
    });
    const files_with_empty = try walker.start(alloc);
    defer freeResults(alloc, files_with_empty);
    expect(containsPath(files_with_empty, "empty_dir")).toBe(true);

    // walk() alias
    const files2 = try walk(alloc, WalkOptions {
        path: base,
        ignore_files: &ig_files,
    });
    defer freeResults(alloc, files2);
    expect(files2.len).toBe(files.len);
});
