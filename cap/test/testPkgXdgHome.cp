// Tests for xdg-home (crates.io/xdg-home@1.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    HomeEnv,
    homeDir,
    homeDirWithEnv,
    unixHomeDir,
    freeHomeDir,
} from "xdg-home";

test("xdg-home: homeDir returns current user home", () => {
    const alloc = std.testing.allocator;
    const home = (try homeDir(alloc)).?;
    defer alloc.free(home);
    expect(home.len > 0).toBe(true);
    expect(home[0] == '/').toBe(true);
});

test("xdg-home: unixHomeDir via getpwuid_r returns non-empty path", () => {
    const alloc = std.testing.allocator;
    const home = (try unixHomeDir(alloc)).?;
    defer alloc.free(home);
    expect(home.len > 0).toBe(true);
    expect(home[0] == '/').toBe(true);
});

test("xdg-home: homeDirWithEnv prefers HOME override", () => {
    const alloc = std.testing.allocator;
    const env = HomeEnv { home: "/custom/alice" };
    const home = (try homeDirWithEnv(alloc, env, false)).?;
    defer alloc.free(home);
    expect(std.mem.eql(u8, home, "/custom/alice")).toBe(true);
});

test("xdg-home: homeDirWithEnv falls back to OS when HOME is unset", () => {
    const alloc = std.testing.allocator;
    const empty_env = HomeEnv {};
    const none = try homeDirWithEnv(alloc, empty_env, false);
    expect(none == null).toBe(true);

    const os_home = try homeDirWithEnv(alloc, empty_env, true);
    defer freeHomeDir(alloc, os_home);
    expect(os_home != null).toBe(true);
    expect(os_home.?.len > 0).toBe(true);
});
