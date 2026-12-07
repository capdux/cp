// Tests for xdg-basedir (npm/xdg-basedir@5.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    XdgEnv,
    xdgData,
    xdgConfig,
    xdgState,
    xdgCache,
    xdgRuntime,
    xdgDataDirectories,
    xdgConfigDirectories,
    freeDirectories,
} from "xdg-basedir";

test("xdg-basedir: defaults from HOME", () => {
    const alloc = std.testing.allocator;
    const env = XdgEnv { home: "/home/alice" };

    const data = (try xdgData(alloc, env)).?;
    defer alloc.free(data);
    expect(std.mem.eql(u8, data, "/home/alice/.local/share")).toBe(true);

    const cfg = (try xdgConfig(alloc, env)).?;
    defer alloc.free(cfg);
    expect(std.mem.eql(u8, cfg, "/home/alice/.config")).toBe(true);

    const st = (try xdgState(alloc, env)).?;
    defer alloc.free(st);
    expect(std.mem.eql(u8, st, "/home/alice/.local/state")).toBe(true);

    const cache = (try xdgCache(alloc, env)).?;
    defer alloc.free(cache);
    expect(std.mem.eql(u8, cache, "/home/alice/.cache")).toBe(true);

    const rt = try xdgRuntime(alloc, env);
    expect(rt == null).toBe(true);

    const data_dirs = try xdgDataDirectories(alloc, env);
    defer freeDirectories(alloc, data_dirs);
    expect(data_dirs.len == 3).toBe(true);
    expect(std.mem.eql(u8, data_dirs[0], "/home/alice/.local/share")).toBe(true);
    expect(std.mem.eql(u8, data_dirs[1], "/usr/local/share/")).toBe(true);
    expect(std.mem.eql(u8, data_dirs[2], "/usr/share/")).toBe(true);
});

test("xdg-basedir: explicit XDG_* env overrides", () => {
    const alloc = std.testing.allocator;
    const env = XdgEnv {
        home: "/home/alice",
        xdg_config_home: "/custom/cfg",
        xdg_runtime_dir: "/run/user/1000",
        xdg_config_dirs: "/opt/xdg:/etc/xdg",
    };

    const rt = (try xdgRuntime(alloc, env)).?;
    defer alloc.free(rt);
    expect(std.mem.eql(u8, rt, "/run/user/1000")).toBe(true);

    const cfg_dirs = try xdgConfigDirectories(alloc, env);
    defer freeDirectories(alloc, cfg_dirs);
    expect(cfg_dirs.len == 3).toBe(true);
    expect(std.mem.eql(u8, cfg_dirs[0], "/custom/cfg")).toBe(true);
    expect(std.mem.eql(u8, cfg_dirs[1], "/opt/xdg")).toBe(true);
    expect(std.mem.eql(u8, cfg_dirs[2], "/etc/xdg")).toBe(true);
});
