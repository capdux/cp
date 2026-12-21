// Source: npm/global-prefix@4.0.0 (https://github.com/jonschlinkert/global-prefix, MIT) | Upstream LOC: 85 -> CP LOC: 92 (108.2%)
const std = @import("std");
import { exists, readFileSync } from "cap:fs";
import { Ini } from "cap:ini";
import { which, WhichOptions } from "cap:which";

pub struct PrefixEnv {
    pub prefix: ([]const u8)? = null,
    pub home: ([]const u8)? = null,
    pub appdata: ([]const u8)? = null,
    pub destdir: ([]const u8)? = null,
    pub ostype: ([]const u8)? = null,
    pub platform: []const u8 = "linux",
    pub exec_path: []const u8 = "/usr/local/bin/node",
    pub npm_path: ([]const u8)? = null,

    pub static fn fromProcess(): PrefixEnv {
        return PrefixEnv {
            prefix: getEnv("PREFIX"),
            home: getEnv("HOME") ?? getEnv("USERPROFILE"),
            appdata: getEnv("APPDATA"),
            destdir: getEnv("DESTDIR"),
            ostype: getEnv("OSTYPE"),
        };
    }
}

fn getEnv(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    return if (s.len > 0) s else null;
}

pub fn parseNpmrcPrefix(alloc: std.mem.Allocator, content: []const u8): !([]u8)? {
    const doc = Ini.parse(content);
    const val = doc.getGlobal("prefix") ?? return null;
    const trimmed = std.mem.trim(u8, val, " \t\r\n\"'");
    return if (trimmed.len > 0) try unsafe { alloc.dupe(u8, trimmed) } else null;
}

pub fn tryConfigPath(alloc: std.mem.Allocator, config_path: []const u8): ([]u8)? {
    if (!exists(config_path)) return null;
    const content = readFileSync(config_path);
    return parseNpmrcPrefix(alloc, content) catch return null;
}

pub fn tryNpmPath(alloc: std.mem.Allocator): ([]u8)? {
    let buf: [4096]u8 = undefined;
    const found = which("npm", WhichOptions {}, &buf) ?? return null;
    return unsafe { alloc.dupe(u8, found) } catch null;
}

fn join2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    const parts: [2][]const u8 = [a, b];
    return try std.fs.path.join(alloc, &parts);
}

pub fn getPrefix(alloc: std.mem.Allocator, env: PrefixEnv): ![]u8 {
    if (p := env.prefix) { if (p.len > 0) return try unsafe { alloc.dupe(u8, p) }; }
    if (home := env.home) {
        if (home.len > 0) {
            const p: [2][]const u8 = [home, ".npmrc"];
            const rc = try std.fs.path.resolve(alloc, &p);
            defer { unsafe { alloc.free(rc); } }
            if (found := tryConfigPath(alloc, rc)) return found;
        }
    }
    let owned_npm: ([]u8)? = null;
    defer if (p := owned_npm) { unsafe { alloc.free(p); } }
    const npm: ([]const u8)? = env.npm_path ?? blk: { owned_npm = tryNpmPath(alloc); break :blk owned_npm; };
    if (npm_bin := npm) {
        const bp: [4][]const u8 = [npm_bin, "..", "..", "npmrc"];
        const builtin_rc = try std.fs.path.resolve(alloc, &bp);
        defer { unsafe { alloc.free(builtin_rc); } }
        if (p1 := tryConfigPath(alloc, builtin_rc)) {
            const gp: [3][]const u8 = [p1, "etc", "npmrc"];
            const global_rc = try std.fs.path.resolve(alloc, &gp);
            defer { unsafe { alloc.free(global_rc); } }
            if (p2 := tryConfigPath(alloc, global_rc)) { unsafe { alloc.free(p1); } return p2; }
            return p1;
        }
    }
    const is_win = std.mem.eql(u8, env.platform, "win32") ||
        (if (os := env.ostype) (std.mem.eql(u8, os, "msys") || std.mem.eql(u8, os, "cygwin")) else false);
    if (is_win) {
        if (appdata := env.appdata) { if (appdata.len > 0) return try join2(alloc, appdata, "npm"); }
        return try unsafe { alloc.dupe(u8, std.fs.path.dirname(env.exec_path) orelse env.exec_path) };
    }
    const d1 = std.fs.path.dirname(env.exec_path) orelse "/";
    const base = std.fs.path.dirname(d1) orelse "/";
    if (destdir := env.destdir) { if (destdir.len > 0) return try join2(alloc, destdir, base); }
    return try unsafe { alloc.dupe(u8, base) };
}
