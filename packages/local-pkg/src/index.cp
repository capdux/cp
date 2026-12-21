// Source: npm/local-pkg@2.0.0 (https://github.com/antfu-collective/local-pkg, MIT) | Upstream LOC: 175 -> CP LOC: 209 (119.4%)
const std = @import("std");
import { exists, isDirectory } from "cap:fs";
import { JsonValue } from "cap:json";
import { loadJsonFileSync, LoadJsonOptions } from "load-json-file";

pub enum Platform { auto, posix, win32 }

pub struct PackageResolvingOptions {
    pub paths: []const []const u8 = &.{},
    pub platform: Platform = .auto,
}

pub struct PackageInfo {
    pub name: []u8,
    pub version: ([]u8)?,
    pub rootPath: []u8,
    pub packageJsonPath: []u8,
    pub packageJson: JsonValue,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        if (v := _.version) unsafe { alloc.free(v); }
        unsafe { alloc.free(_.rootPath); }
        unsafe { alloc.free(_.packageJsonPath); }
        _.packageJson.deinit(alloc);
    }
}

fn parentDir(p: []const u8): ([]const u8)? {
    const d = std.fs.path.dirname(p) orelse return null;
    if (std.mem.eql(u8, d, p)) return null;
    return d;
}

fn join2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ([]u8)! {
    const parts: [2][]const u8 = .{ a, b };
    return std.fs.path.join(alloc, parts[0..]);
}

fn join3(alloc: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): ([]u8)! {
    const parts: [3][]const u8 = .{ a, b, c };
    return std.fs.path.join(alloc, parts[0..]);
}

fn extractPkgName(spec: []const u8): []const u8 {
    if (spec.len == 0) return spec;
    if (spec[0] == '@') {
        if (first := std.mem.indexOfScalar(u8, spec, '/')) {
            const rest = spec[first + 1 ..];
            if (second := std.mem.indexOfScalar(u8, rest, '/')) return spec[0 .. first + 1 + second];
        }
        return spec;
    }
    if (slash := std.mem.indexOfScalar(u8, spec, '/')) return spec[0..slash];
    return spec;
}

fn normalizePlatform(p: []u8, platform: Platform): []u8 {
    if (platform == .win32) {
        for (i of 0..p.len) {
            if (p[i] == '/') p[i] = '\\';
        }
    }
    return p;
}

pub fn findUpSync(alloc: std.mem.Allocator, name: []const u8, cwd: []const u8, stopAt: ([]const u8)?): (([]u8)?)! {
    if (std.fs.path.isAbsolute(name)) {
        if (exists(name)) return try unsafe { alloc.dupe(u8, name) };
        return null;
    }
    let dir: []const u8 = if (cwd.len == 0) "." else cwd;
    while (true) {
        const cand = try join2(alloc, dir, name);
        if (exists(cand) && !isDirectory(cand)) return cand;
        unsafe { alloc.free(cand); }
        if (stop := stopAt) { if (std.mem.eql(u8, dir, stop)) break; }
        dir = parentDir(dir) orelse break;
    }
    return null;
}

pub fn searchPackageJSON(alloc: std.mem.Allocator, startPath: []const u8): (([]u8)?)! {
    let dir: []const u8 = startPath;
    while (true) {
        dir = parentDir(dir) orelse return null;
        const pj = try join2(alloc, dir, "package.json");
        if (exists(pj) && !isDirectory(pj)) return pj;
        unsafe { alloc.free(pj); }
    }
}

fn tryResolveInDir(alloc: std.mem.Allocator, dir: []const u8, name: []const u8): (([]u8)?)! {
    const exts: [5][]const u8 = .{ "", ".mjs", ".cjs", ".js", ".json" };
    const nmPkg = try join3(alloc, dir, "node_modules", name);
    defer { unsafe { alloc.free(nmPkg); } }

    if (exists(nmPkg) && isDirectory(nmPkg)) {
        const pjPath = try join2(alloc, nmPkg, "package.json");
        if (exists(pjPath) && !isDirectory(pjPath)) {
            let parsed = loadJsonFileSync(alloc, pjPath, LoadJsonOptions{}) catch null;
            if (parsed != null) {
                defer parsed.?.deinit(alloc);
                const ef = parsed.?.get("main") orelse parsed.?.get("module");
                if (field := ef) {
                    if (rel := field.asString()) {
                        const resolved = try join2(alloc, nmPkg, rel);
                        if (exists(resolved)) { unsafe { alloc.free(pjPath); } return resolved; }
                        unsafe { alloc.free(resolved); }
                    }
                }
            }
            const idxJs = try join2(alloc, nmPkg, "index.js");
            if (exists(idxJs)) { unsafe { alloc.free(pjPath); } return idxJs; }
            unsafe { alloc.free(idxJs); }
            return pjPath;
        }
        unsafe { alloc.free(pjPath); }
    }
    for (ext of exts) {
        const cand = try std.fmt.allocPrint(alloc, "{s}{s}", .{ nmPkg, ext });
        if (exists(cand) && !isDirectory(cand)) return cand;
        unsafe { alloc.free(cand); }
    }
    return null;
}

pub fn resolveModule(alloc: std.mem.Allocator, name: []const u8, options: PackageResolvingOptions): (([]u8)?)! {
    if (name.len == 0) return null;
    const def: [1][]const u8 = .{"."};
    const roots = if (options.paths.len > 0) options.paths else def[0..];
    for (root of roots) {
        let dir: []const u8 = root;
        while (true) {
            if (found := try tryResolveInDir(alloc, dir, name)) {
                return normalizePlatform(found, options.platform);
            }
            dir = parentDir(dir) orelse break;
        }
    }
    return null;
}

pub fn getPackageJsonPath(alloc: std.mem.Allocator, name: []const u8, options: PackageResolvingOptions): (([]u8)?)! {
    const pkgName = extractPkgName(name);
    const def: [1][]const u8 = .{"."};
    const roots = if (options.paths.len > 0) options.paths else def[0..];
    for (root of roots) {
        let dir: []const u8 = root;
        while (true) {
            const parts: [4][]const u8 = .{ dir, "node_modules", pkgName, "package.json" };
            const nmPj = try std.fs.path.join(alloc, parts[0..]);
            if (exists(nmPj) && !isDirectory(nmPj)) return nmPj;
            unsafe { alloc.free(nmPj); }
            dir = parentDir(dir) orelse break;
        }
    }
    if (entry := try resolveModule(alloc, name, options)) {
        defer { unsafe { alloc.free(entry); } }
        return searchPackageJSON(alloc, entry);
    }
    return null;
}

pub fn isPackageExists(alloc: std.mem.Allocator, name: []const u8, options: PackageResolvingOptions): bool {
    const found = getPackageJsonPath(alloc, name, options) catch return false;
    if (p := found) { unsafe { alloc.free(p); } return true; }
    return false;
}

pub fn getPackageInfoSync(alloc: std.mem.Allocator, name: []const u8, options: PackageResolvingOptions): (PackageInfo?)! {
    const pjPath = (try getPackageJsonPath(alloc, name, options)) orelse return null;
    errdefer { unsafe { alloc.free(pjPath); } }
    let pj = try loadJsonFileSync(alloc, pjPath, LoadJsonOptions{});
    errdefer pj.deinit(alloc);
    const ver: ([]u8)? = if (v := pj.get("version")) (if (vs := v.asString()) try unsafe { alloc.dupe(u8, vs) } else null) else null;
    errdefer if (v := ver) unsafe { alloc.free(v); }
    const rootPath = try unsafe { alloc.dupe(u8, std.fs.path.dirname(pjPath) orelse ".") };
    errdefer { unsafe { alloc.free(rootPath); } }
    const nameCopy = try unsafe { alloc.dupe(u8, name) };
    return PackageInfo { name: nameCopy, version: ver, rootPath: rootPath, packageJsonPath: pjPath, packageJson: pj };
}

pub fn getPackageInfo(alloc: std.mem.Allocator, name: []const u8, options: PackageResolvingOptions): (PackageInfo?)! {
    return getPackageInfoSync(alloc, name, options);
}

pub fn loadPackageJSONSync(alloc: std.mem.Allocator, cwd: []const u8): (JsonValue?)! {
    const pjPath = (try findUpSync(alloc, "package.json", cwd, null)) orelse return null;
    defer { unsafe { alloc.free(pjPath); } }
    return try loadJsonFileSync(alloc, pjPath, LoadJsonOptions{});
}

pub fn loadPackageJSON(alloc: std.mem.Allocator, cwd: []const u8): (JsonValue?)! {
    return loadPackageJSONSync(alloc, cwd);
}

pub fn isPackageListedSync(alloc: std.mem.Allocator, name: []const u8, cwd: []const u8): bool! {
    let pj = (try loadPackageJSONSync(alloc, cwd)) orelse return false;
    defer pj.deinit(alloc);
    if (deps := pj.get("dependencies")) { if (deps.get(name) != null) return true; }
    if (dev := pj.get("devDependencies")) { if (dev.get(name) != null) return true; }
    return false;
}

pub fn isPackageListed(alloc: std.mem.Allocator, name: []const u8, cwd: []const u8): bool! {
    return isPackageListedSync(alloc, name, cwd);
}
