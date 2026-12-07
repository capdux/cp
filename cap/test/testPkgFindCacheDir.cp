// Tests for find-cache-dir (npm/find-cache-dir@6.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { exists } from "cap:fs";
import { FindCacheDirOptions, findCacheDirectory, isWritable } from "find-cache-dir";

test("find-cache-dir: respects CACHE_DIR env override and ignores boolean strings", () => {
    let out: [1024]u8 = undefined;
    const res = findCacheDirectory(FindCacheDirOptions {
        name: "my-tool",
        cache_dir_env: "/tmp/cp_fcd_env_test",
        create: false,
    }, out[0..1024]);
    expect(res != null).toBe(true);
    expect(std.mem.eql(u8, res.?, "/tmp/cp_fcd_env_test/my-tool")).toBe(true);

    // Boolean-like CACHE_DIR values ("true", "false", "1", "0") must be ignored
    const res_ignored = findCacheDirectory(FindCacheDirOptions {
        name: "my-tool",
        cwd: "/tmp/nonexistent_fcd_dir_xyz",
        cache_dir_env: "true",
    }, out[0..1024]);
    expect(res_ignored == null).toBe(true);
});

test("find-cache-dir: locates nearest package.json and creates node_modules/.cache/<name>", () => {
    const base = "/tmp/cp_fcd_proj_test";
    const sub = "/tmp/cp_fcd_proj_test/packages/app/src";
    std.fs.cwd().makePath(sub) catch {};
    defer std.fs.cwd().deleteTree(base) catch {};

    const pkg_file = try std.fs.cwd().createFile("/tmp/cp_fcd_proj_test/package.json", .{});
    pkg_file.close();

    let out: [1024]u8 = undefined;
    const res = findCacheDirectory(FindCacheDirOptions {
        name: "babel-loader",
        cwd: sub,
        create: true,
        cache_dir_env: "0",
    }, out[0..1024]);
    expect(res != null).toBe(true);
    expect(std.mem.eql(u8, res.?, "/tmp/cp_fcd_proj_test/node_modules/.cache/babel-loader")).toBe(true);
    expect(exists("/tmp/cp_fcd_proj_test/node_modules/.cache/babel-loader")).toBe(true);
    expect(isWritable("/tmp/cp_fcd_proj_test/node_modules/.cache/babel-loader")).toBe(true);
});

test("find-cache-dir: supports files common path prefix resolution", () => {
    const base = "/tmp/cp_fcd_files_test";
    std.fs.cwd().makePath("/tmp/cp_fcd_files_test/a/b") catch {};
    std.fs.cwd().makePath("/tmp/cp_fcd_files_test/a/c") catch {};
    defer std.fs.cwd().deleteTree(base) catch {};

    const pkg_file = try std.fs.cwd().createFile("/tmp/cp_fcd_files_test/package.json", .{});
    pkg_file.close();

    const files: [2][]const u8 = ["a/b/foo.js", "a/c/bar.js"];
    let out: [1024]u8 = undefined;
    const res = findCacheDirectory(FindCacheDirOptions {
        name: "eslint",
        cwd: base,
        files: files[0..2],
        create: false,
        cache_dir_env: "",
    }, out[0..1024]);
    expect(res != null).toBe(true);
    expect(std.mem.eql(u8, res.?, "/tmp/cp_fcd_files_test/node_modules/.cache/eslint")).toBe(true);
});
