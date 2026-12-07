// Tests for joycon (npm/joycon@3.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    JoyCon,
    JoyConOptions,
    Loader,
    pathExistsSync,
} from "joycon";

fn customUpperLoader(alloc: std.mem.Allocator, filepath: []const u8): ![]u8 {
    * = filepath;
    return try alloc.dupe(u8, "CUSTOM_LOADED");
}

test("joycon: resolve and load upward config file", () => {
    const alloc = std.testing.allocator;
    // Create temp directory tree under /tmp/test_joycon_cp/a/b
    * = std.c.mkdir("/tmp/test_joycon_cp", 0o755);
    * = std.c.mkdir("/tmp/test_joycon_cp/a", 0o755);
    * = std.c.mkdir("/tmp/test_joycon_cp/a/b", 0o755);

    const flags = std.c.O{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true };
    const fd = std.c.open("/tmp/test_joycon_cp/my.config.json", flags, @as(std.c.mode_t, 0o644));
    expect(fd >= 0).toBe(true);
    const body = "{\"port\":8080}";
    * = std.c.write(fd, body.ptr, body.len);
    * = std.c.close(fd);

    expect(pathExistsSync("/tmp/test_joycon_cp/my.config.json")).toBe(true);

    let jc = JoyCon.init(alloc, JoyConOptions {});
    defer jc.deinit();

    const files: [2][]const u8 = ["missing.json", "my.config.json"];
    let res = try jc.loadSync(JoyConOptions {
        files: &files,
        cwd: "/tmp/test_joycon_cp/a/b",
        stop_dir: "/tmp",
    });
    defer res.deinit(alloc);

    expect(res.path != null).toBe(true);
    expect(std.mem.eql(u8, res.path.?, "/tmp/test_joycon_cp/my.config.json")).toBe(true);
    expect(res.data != null).toBe(true);
    expect(std.mem.eql(u8, res.data.?, "{\"port\":8080}")).toBe(true);

    // Custom loader test
    try jc.addLoader(Loader {
        name: "json-custom",
        ext: ".json",
        load_fn: &customUpperLoader,
    });
    jc.clearCache();
    let res2 = try jc.loadSync(JoyConOptions {
        files: &files,
        cwd: "/tmp/test_joycon_cp/a/b",
        stop_dir: "/tmp",
    });
    defer res2.deinit(alloc);
    expect(std.mem.eql(u8, res2.data.?, "CUSTOM_LOADED")).toBe(true);

    jc.removeLoader("json-custom");
    expect(jc.findLoader("foo.json") == null).toBe(true);
});

test("joycon: package.json packageKey extraction", () => {
    const alloc = std.testing.allocator;
    * = std.c.mkdir("/tmp/test_joycon_pkg", 0o755);
    const flags = std.c.O{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true };
    const fd = std.c.open("/tmp/test_joycon_pkg/package.json", flags, @as(std.c.mode_t, 0o644));
    expect(fd >= 0).toBe(true);
    const body = "{\"name\":\"demo\",\"myTool\":{\"enabled\":true}}";
    * = std.c.write(fd, body.ptr, body.len);
    * = std.c.close(fd);

    let jc = JoyCon.init(alloc, JoyConOptions { package_key: "myTool" });
    defer jc.deinit();

    const files: [1][]const u8 = ["package.json"];
    let res = try jc.loadSync(JoyConOptions {
        files: &files,
        cwd: "/tmp/test_joycon_pkg",
        stop_dir: "/tmp",
    });
    defer res.deinit(alloc);

    expect(res.path != null).toBe(true);
    expect(res.data != null).toBe(true);
    expect(std.mem.eql(u8, res.data.?, "{\"enabled\":true}")).toBe(true);
});
