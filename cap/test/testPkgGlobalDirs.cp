// Tests for global-dirs (npm/global-dirs@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { mkdir, writeFileSync, remove, rmdir } from "cap:fs";
import { GlobalDirsEnv, readRc, getGlobalNpmrc, resolveGlobalDirs } from "global-dirs";

test("global-dirs: npm_config_prefix takes highest priority", () => {
    const alloc = std.testing.allocator;
    const env = GlobalDirsEnv {
        npm_config_prefix: "/opt/custom-npm",
        prefix: "/opt/other",
        home: "/nonexistent_gd",
        exec_path: "/usr/local/bin/node",
    };
    let dirs = try resolveGlobalDirs(alloc, env);
    defer dirs.deinit(alloc);
    expect(std.mem.eql(u8, dirs.npm.prefix, "/opt/custom-npm")).toBe(true);
    expect(std.mem.eql(u8, dirs.npm.packages, "/opt/custom-npm/lib/node_modules")).toBe(true);
    expect(std.mem.eql(u8, dirs.npm.binaries, "/opt/custom-npm/bin")).toBe(true);
    expect(std.mem.eql(u8, dirs.yarn.prefix, "/opt/other")).toBe(true);
    expect(std.mem.eql(u8, dirs.yarn.packages, "/opt/other/global/node_modules")).toBe(true);
    expect(std.mem.eql(u8, dirs.yarn.binaries, "/opt/other/global/node_modules/.bin")).toBe(true);
});

test("global-dirs: homebrew and unix exec_path global npmrc", () => {
    const alloc = std.testing.allocator;
    const env_brew = GlobalDirsEnv { exec_path: "/opt/homebrew/Cellar/node/20.0.0/bin/node" };
    const brew_rc = (try getGlobalNpmrc(alloc, env_brew)).?;
    defer alloc.free(brew_rc);
    expect(std.mem.eql(u8, brew_rc, "/opt/homebrew/lib/node_modules/npm/npmrc")).toBe(true);

    const env_unix = GlobalDirsEnv { exec_path: "/usr/local/bin/node" };
    const unix_rc = (try getGlobalNpmrc(alloc, env_unix)).?;
    defer alloc.free(unix_rc);
    expect(std.mem.eql(u8, unix_rc, "/usr/local/etc/npmrc")).toBe(true);
});

test("global-dirs: windows paths layout", () => {
    const alloc = std.testing.allocator;
    const env = GlobalDirsEnv {
        home: "/nonexistent_gd",
        platform: "win32",
        appdata: "C:/Users/Dev/AppData/Roaming",
        exec_path: "C:/nodejs/node.exe",
    };
    let dirs = try resolveGlobalDirs(alloc, env);
    defer dirs.deinit(alloc);
    expect(std.mem.eql(u8, dirs.npm.prefix, "C:/Users/Dev/AppData/Roaming/npm")).toBe(true);
    expect(std.mem.eql(u8, dirs.npm.packages, "C:/Users/Dev/AppData/Roaming/npm/node_modules")).toBe(true);
    expect(std.mem.eql(u8, dirs.npm.binaries, "C:/Users/Dev/AppData/Roaming/npm")).toBe(true);
});

test("global-dirs: reads ~/.npmrc and ~/.config/yarn", () => {
    const alloc = std.testing.allocator;
    const home = "/tmp/cp_test_global_dirs_75b";
    mkdir(home);
    mkdir("/tmp/cp_test_global_dirs_75b/.config");
    mkdir("/tmp/cp_test_global_dirs_75b/.config/yarn");
    writeFileSync("/tmp/cp_test_global_dirs_75b/.npmrc", "prefix=/tmp/rc-npm\n");
    defer {
        remove("/tmp/cp_test_global_dirs_75b/.npmrc");
        rmdir("/tmp/cp_test_global_dirs_75b/.config/yarn");
        rmdir("/tmp/cp_test_global_dirs_75b/.config");
        rmdir(home);
    }

    const env = GlobalDirsEnv { home: home, exec_path: "/usr/local/bin/node" };
    let dirs = try resolveGlobalDirs(alloc, env);
    defer dirs.deinit(alloc);
    expect(std.mem.eql(u8, dirs.npm.prefix, "/tmp/rc-npm")).toBe(true);
    const yp: [2][]const u8 = [home, ".config/yarn"];
    const expected_yarn = try std.fs.path.join(alloc, &yp);
    defer alloc.free(expected_yarn);
    expect(std.mem.eql(u8, dirs.yarn.prefix, expected_yarn)).toBe(true);
});
