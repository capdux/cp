// Source: npm/is-installed-globally@1.0.1 (https://github.com/sindresorhus/is-installed-globally, MIT) | Upstream LOC: 42 -> CP LOC: 44 (104.8%)
const std = @import("std");
import { startsWith } from "cap:ascii";
import { isPathInside } from "../../is-path-inside/src/index.cp";
pub struct GlobalPackageDirs { pub npm_packages: []const u8, pub yarn_packages: []const u8 }
fn isSep(b: u8): bool { return b == '/' || b == '\\'; }
fn realpathOrSelf(alloc: std.mem.Allocator, dir: []const u8): ![]u8 {
    const io = std.Io.Threaded.global_single_threaded.io();
    if (rp := std.Io.Dir.cwd().realPathFileAlloc(io, dir, alloc) catch null) { defer unsafe { alloc.free(rp); } return try unsafe { alloc.dupe(u8, rp) }; }
    return try unsafe { alloc.dupe(u8, dir) };
}
pub fn isInsideDir(alloc: std.mem.Allocator, real_dir: []const u8, parent: []const u8): bool {
    const io = std.Io.Threaded.global_single_threaded.io();
    const real_parent = std.Io.Dir.cwd().realPathFileAlloc(io, parent, alloc) catch return false;
    defer { unsafe { alloc.free(real_parent); } }
    return isPathInside(real_dir, real_parent);
}
fn relFrom(root: []const u8, target: []const u8): ([]const u8)? {
    if (root.len == 0 || !startsWith(target, root)) return null;
    let rest = target[root.len..];
    while (rest.len > 0 && isSep(rest[0])) rest = rest[1..];
    return if (rest.len > 0) rest else null;
}
fn matchVer(s: []const u8): usize? {
    if (s.len < 6 || (s[0] != 'v' && s[0] != 'V')) return null;
    let i: usize = 1;
    for (p of 0..3) {
        const st = i;
        while (i < s.len && s[i] >= '0' && s[i] <= '9') i += 1;
        if (i == st || (p < 2 && (i >= s.len || s[i] != '.'))) return null;
        if (p < 2) i += 1;
    }
    return i;
}
pub fn isNvmGlobalPath(real_dir: []const u8, nvm_dir: ([]const u8)?, nvm_home: ([]const u8)?): bool {
    if (nd := nvm_dir) { if (rel := relFrom(nd, real_dir)) { if (rel.len > 14 && std.ascii.eqlIgnoreCase(rel[0..8], "versions") && isSep(rel[8]) && std.ascii.eqlIgnoreCase(rel[9..13], "node") && isSep(rel[13])) { if (end := matchVer(rel[14..])) { const r = rel[14 + end ..]; if (r.len >= 18 && isSep(r[0]) && std.ascii.eqlIgnoreCase(r[1..4], "lib") && isSep(r[4]) && std.ascii.eqlIgnoreCase(r[5..17], "node_modules") && isSep(r[17])) return true; } } } }
    if (nh := nvm_home) { if (rel := relFrom(nh, real_dir)) { if (end := matchVer(rel)) { const r = rel[end..]; if (r.len >= 14 && isSep(r[0]) && std.ascii.eqlIgnoreCase(r[1..13], "node_modules") && isSep(r[13])) return true; } } }
    return false;
}
pub fn isInstalledGloballyForDir(alloc: std.mem.Allocator, dir: []const u8, dirs: GlobalPackageDirs, nvm_dir: ([]const u8)?, nvm_home: ([]const u8)?): bool {
    const real_dir = realpathOrSelf(alloc, dir) catch return false;
    defer { unsafe { alloc.free(real_dir); } }
    return isInsideDir(alloc, real_dir, dirs.yarn_packages) || isInsideDir(alloc, real_dir, dirs.npm_packages) || isNvmGlobalPath(real_dir, nvm_dir, nvm_home);
}
