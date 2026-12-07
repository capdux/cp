// Tests for global-modules (npm/global-modules@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { PrefixEnv } from "global-prefix";
import {
    isWinPlatform,
    resolveModulesFromPrefix,
    getGlobalModules,
    getPath,
} from "global-modules";

test("global-modules: unix prefix resolves to lib/node_modules", () => {
    const alloc = std.testing.allocator;
    const env = PrefixEnv { prefix: "/usr/local", platform: "linux" };
    const p = try getGlobalModules(alloc, env);
    defer alloc.free(p);
    expect(std.mem.eql(u8, p, "/usr/local/lib/node_modules")).toBe(true);
});

test("global-modules: win32 and msys/cygwin resolve to node_modules", () => {
    const alloc = std.testing.allocator;
    const win_env = PrefixEnv { prefix: "/c/Users/dev/AppData/Roaming/npm", platform: "win32" };
    expect(isWinPlatform(win_env)).toBe(true);
    const p1 = try getGlobalModules(alloc, win_env);
    defer alloc.free(p1);
    expect(std.mem.eql(u8, p1, "/c/Users/dev/AppData/Roaming/npm/node_modules")).toBe(true);

    const msys_env = PrefixEnv { prefix: "/opt/npm", platform: "linux", ostype: "msys" };
    expect(isWinPlatform(msys_env)).toBe(true);
    const p2 = try resolveModulesFromPrefix(alloc, "/opt/npm", msys_env);
    defer alloc.free(p2);
    expect(std.mem.eql(u8, p2, "/opt/npm/node_modules")).toBe(true);

    const cyg_env = PrefixEnv { prefix: "/opt/npm", platform: "linux", ostype: "cygwin" };
    expect(isWinPlatform(cyg_env)).toBe(true);
});

test("global-modules: getPath from process environment returns non-empty path", () => {
    const alloc = std.testing.allocator;
    const p = try getPath(alloc);
    defer alloc.free(p);
    expect(p.len > 0).toBe(true);
    expect(std.mem.endsWith(u8, p, "node_modules")).toBe(true);
});
