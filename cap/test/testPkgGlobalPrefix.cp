// Tests for global-prefix (npm/global-prefix@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { PrefixEnv, parseNpmrcPrefix, tryConfigPath, getPrefix } from "global-prefix";

test("global-prefix: PREFIX env takes precedence", () => {
    const alloc = std.testing.allocator;
    const env = PrefixEnv {
        prefix: "/custom/prefix",
        home: "/nonexistent",
        exec_path: "/usr/local/bin/node",
    };
    const res = try getPrefix(alloc, env);
    defer alloc.free(res);
    expect(std.mem.eql(u8, res, "/custom/prefix")).toBe(true);
});

test("global-prefix: parseNpmrcPrefix parses ini prefix", () => {
    const alloc = std.testing.allocator;
    const p1 = (try parseNpmrcPrefix(alloc, "# comment\nprefix = /opt/npm-global\n")).?;
    defer alloc.free(p1);
    expect(std.mem.eql(u8, p1, "/opt/npm-global")).toBe(true);

    const p2 = try parseNpmrcPrefix(alloc, "registry=https://registry.npmjs.org/\n");
    expect(p2 == null).toBe(true);
});

test("global-prefix: unix fallback and DESTDIR", () => {
    const alloc = std.testing.allocator;
    const env1 = PrefixEnv {
        home: "/nonexistent_gp_home",
        npm_path: "/nonexistent_gp_npm/bin/npm",
        exec_path: "/usr/local/bin/node",
    };
    const r1 = try getPrefix(alloc, env1);
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "/usr/local")).toBe(true);

    const env2 = PrefixEnv {
        home: "/nonexistent_gp_home",
        npm_path: "/nonexistent_gp_npm/bin/npm",
        exec_path: "/usr/local/bin/node",
        destdir: "/staging",
    };
    const r2 = try getPrefix(alloc, env2);
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "/staging/usr/local")).toBe(true);
});

test("global-prefix: win32 / msys fallback", () => {
    const alloc = std.testing.allocator;
    const env1 = PrefixEnv {
        home: "/nonexistent_gp_home",
        npm_path: "/nonexistent_gp_npm/bin/npm",
        platform: "win32",
        appdata: "C:/Users/Alice/AppData/Roaming",
        exec_path: "C:/node/node.exe",
    };
    const r1 = try getPrefix(alloc, env1);
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "C:/Users/Alice/AppData/Roaming/npm")).toBe(true);

    const env2 = PrefixEnv {
        home: "/nonexistent_gp_home",
        npm_path: "/nonexistent_gp_npm/bin/npm",
        ostype: "msys",
        exec_path: "C:/node/node.exe",
    };
    const r2 = try getPrefix(alloc, env2);
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "C:/node")).toBe(true);
});

test("global-prefix: reads ~/.npmrc file", () => {
    const alloc = std.testing.allocator;
    let tmp = std.testing.tmpDir({});
    defer tmp.cleanup();
    try tmp.dir.writeFile({ sub_path: ".npmrc", data: "prefix=/tmp/my-npm-global\n" });
    const home_path = try tmp.dir.realpathAlloc(alloc, ".");
    defer alloc.free(home_path);

    const env = PrefixEnv {
        home: home_path,
        npm_path: "/nonexistent_gp_npm/bin/npm",
    };
    const res = try getPrefix(alloc, env);
    defer alloc.free(res);
    expect(std.mem.eql(u8, res, "/tmp/my-npm-global")).toBe(true);
});
