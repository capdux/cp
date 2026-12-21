// Source: npm/global-dirs@4.0.0 (https://github.com/sindresorhus/global-dirs, MIT) | Upstream LOC: 121 -> CP LOC: 137 (113.2%)
const std = @import("std");
import { Ini } from "cap:ini";
import { eqIgnoreCase, endsWith } from "cap:ascii";
import { indexOfBytes } from "cap:bin";
import { exists, readFileSync } from "cap:fs";

pub struct GlobalDirsEnv {
    pub npm_config_prefix: ([]const u8)? = null,
    pub prefix: ([]const u8)? = null,
    pub home: ([]const u8)? = null,
    pub appdata: ([]const u8)? = null,
    pub localappdata: ([]const u8)? = null,
    pub platform: []const u8 = "linux",
    pub exec_path: []const u8 = "/usr/local/bin/node",
    pub static fn fromProcess(): GlobalDirsEnv {
        return GlobalDirsEnv { npm_config_prefix: getEnv("npm_config_prefix") ?? getEnv("NPM_CONFIG_PREFIX"), prefix: getEnv("PREFIX"), home: getEnv("HOME") ?? getEnv("USERPROFILE"), appdata: getEnv("APPDATA"), localappdata: getEnv("LOCALAPPDATA") };
    }
}

pub struct DirSet {
    pub prefix: []u8, pub packages: []u8, pub binaries: []u8,
    pub fn deinit(*_, alloc: std.mem.Allocator) { unsafe { alloc.free(_.prefix); } unsafe { alloc.free(_.packages); } unsafe { alloc.free(_.binaries); } }
}
pub struct GlobalDirs {
    pub npm: DirSet, pub yarn: DirSet,
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.npm.deinit(alloc); _.yarn.deinit(alloc); }
}

fn getEnv(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    return if (s.len > 0) s else null;
}
fn join2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    const parts: [2][]const u8 = [a, b];
    return try std.fs.path.join(alloc, &parts);
}
fn pathExists(p: []const u8): bool {
    return exists(p);
}

pub fn readRc(alloc: std.mem.Allocator, file_path: []const u8): ([]u8)? {
    if (!exists(file_path)) return null;
    const content = readFileSync(file_path);
    const val = Ini.parse(content).getGlobal("prefix") ?? return null;
    const trimmed = std.mem.trim(u8, val, " \t\r\n\"'");
    return if (trimmed.len > 0) (unsafe { alloc.dupe(u8, trimmed) } catch null) else null;
}

pub fn getGlobalNpmrc(alloc: std.mem.Allocator, env: GlobalDirsEnv): !([]u8)? {
    if (eqIgnoreCase(env.platform, "win32")) {
        if (appdata := env.appdata) { if (appdata.len > 0) return try join2(alloc, appdata, "npm/etc/npmrc"); }
    }
    if (idx := indexOfBytes(env.exec_path, "/Cellar/node", 0)) {
        return try join2(alloc, env.exec_path[0..idx], "lib/node_modules/npm/npmrc");
    }
    if (endsWith(env.exec_path, "/bin/node")) {
        const d1 = std.fs.path.dirname(env.exec_path) orelse "/";
        return try join2(alloc, std.fs.path.dirname(d1) orelse "/", "etc/npmrc");
    }
    return null;
}

pub fn getDefaultNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv): ![]u8 {
    if (eqIgnoreCase(env.platform, "win32")) {
        if (appdata := env.appdata) { if (appdata.len > 0) return try join2(alloc, appdata, "npm"); }
        return try unsafe { alloc.dupe(u8, std.fs.path.dirname(env.exec_path) orelse env.exec_path) };
    }
    const d1 = std.fs.path.dirname(env.exec_path) orelse "/";
    return try unsafe { alloc.dupe(u8, std.fs.path.dirname(d1) orelse "/") };
}

pub fn getNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv): ![]u8 {
    if (ep := env.npm_config_prefix) { if (ep.len > 0) return try unsafe { alloc.dupe(u8, ep) }; }
    if (home := env.home) {
        if (home.len > 0) {
            const rc = try join2(alloc, home, ".npmrc");
            defer { unsafe { alloc.free(rc); } }
            if (hp := readRc(alloc, rc)) return hp;
        }
    }
    if (p := env.prefix) { if (p.len > 0) return try unsafe { alloc.dupe(u8, p) }; }
    if (grc := try getGlobalNpmrc(alloc, env)) {
        defer { unsafe { alloc.free(grc); } }
        if (gp := readRc(alloc, grc)) return gp;
    }
    return try getDefaultNpmPrefix(alloc, env);
}

pub fn getYarnWindowsDirectory(alloc: std.mem.Allocator, env: GlobalDirsEnv): !([]u8)? {
    if (eqIgnoreCase(env.platform, "win32")) {
        if (local := env.localappdata) {
            if (local.len > 0) {
                const dir = try join2(alloc, local, "Yarn");
                if (pathExists(dir)) return dir;
                unsafe { alloc.free(dir); }
            }
        }
    }
    return null;
}

pub fn getYarnPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv, npm_prefix: []const u8): ![]u8 {
    if (p := env.prefix) { if (p.len > 0) return try unsafe { alloc.dupe(u8, p) }; }
    if (wp := try getYarnWindowsDirectory(alloc, env)) return wp;
    if (home := env.home) {
        if (home.len > 0) {
            const cfg = try join2(alloc, home, ".config/yarn");
            if (pathExists(cfg)) return cfg;
            unsafe { alloc.free(cfg); }
            const hdir = try join2(alloc, home, ".yarn-config");
            if (pathExists(hdir)) return hdir;
            unsafe { alloc.free(hdir); }
        }
    }
    return try unsafe { alloc.dupe(u8, npm_prefix) };
}

pub fn resolveGlobalDirs(alloc: std.mem.Allocator, env: GlobalDirsEnv): !GlobalDirs {
    const is_win = eqIgnoreCase(env.platform, "win32");
    const npm_prefix = try getNpmPrefix(alloc, env);
    errdefer { unsafe { alloc.free(npm_prefix); } }
    const npm_packages = try join2(alloc, npm_prefix, if (is_win) "node_modules" else "lib/node_modules");
    errdefer { unsafe { alloc.free(npm_packages); } }
    const npm_binaries = if (is_win) try unsafe { alloc.dupe(u8, npm_prefix) } else try join2(alloc, npm_prefix, "bin");
    errdefer { unsafe { alloc.free(npm_binaries); } }
    const yarn_prefix = try getYarnPrefix(alloc, env, npm_prefix);
    errdefer { unsafe { alloc.free(yarn_prefix); } }
    const yarn_win = try getYarnWindowsDirectory(alloc, env);
    const has_yarn_win = yarn_win != null;
    if (yw := yarn_win) { unsafe { alloc.free(yw); } }
    const yarn_packages = try join2(alloc, yarn_prefix, if (has_yarn_win) "Data/global/node_modules" else "global/node_modules");
    errdefer { unsafe { alloc.free(yarn_packages); } }
    const yarn_binaries = try join2(alloc, yarn_packages, ".bin");
    return GlobalDirs { npm: DirSet { prefix: npm_prefix, packages: npm_packages, binaries: npm_binaries }, yarn: DirSet { prefix: yarn_prefix, packages: yarn_packages, binaries: yarn_binaries } };
}
