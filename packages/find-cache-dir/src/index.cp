// Source: npm/find-cache-dir@6.0.0 (https://github.com/sindresorhus/find-cache-dir, MIT) | Upstream LOC: 66 -> CP LOC: 79 (119.7%)
const std = @import("std");
import { joinPosix, resolvePosix, longestCommonPathPosix } from "cap:path";
import { exists, mkdir } from "cap:fs";

pub struct FindCacheDirOptions {
    name: []const u8,
    cwd: ([]const u8)? = null,
    files: ([]const []const u8)? = null,
    create: bool = false,
    cache_dir_env: ([]const u8)? = null,
}

fn isIgnoredEnvVal(val: []const u8): bool {
    return val.len == 0 || std.mem.eql(u8, val, "true") || std.mem.eql(u8, val, "false")
        || std.mem.eql(u8, val, "1") || std.mem.eql(u8, val, "0");
}

pub fn isWritable(path: []const u8): bool {
    if (path.len == 0 or path.len >= 1024) return false;
    let buf: [1025]u8 = undefined;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    return unsafe { std.c.access(@ptrCast(&buf), 2) == 0 };
}

fn makePathAll(path: []const u8) {
    if (path.len == 0 or exists(path)) return;
    if (parent := std.fs.path.dirname(path)) {
        if (parent.len > 0 and !std.mem.eql(u8, parent, path)) {
            makePathAll(parent);
        }
    }
    mkdir(path);
}

fn getEnvSlice(name: [*:0]const u8): ([]const u8)? {
    if (p := std.c.getenv(name)) {
        return std.mem.span(p);
    }
    return null;
}

fn getCwdSlice(buf: []u8): ([]const u8)? {
    if (std.c.getcwd(buf.ptr, buf.len) != null) {
        return std.mem.sliceTo(buf, 0);
    }
    return null;
}

fn useDirectory(dir: []const u8, create_dir: bool): []const u8 {
    if (create_dir) { makePathAll(dir); }
    return dir;
}

fn findPkgDir(start: []const u8, out: []u8): ([]const u8)? {
    let cur = start;
    while (cur.len > 0) {
        let probe_buf: [1024]u8 = undefined;
        const parts: [2][]const u8 = [cur, "package.json"];
        if (exists(joinPosix(parts[0..2], probe_buf[0..1024]))) {
            if (cur.len > out.len) return null;
            @memcpy(out[0..cur.len], cur);
            return out[0..cur.len];
        }
        const parent = std.fs.path.dirname(cur) ?? break;
        if (std.mem.eql(u8, parent, cur)) break;
        cur = parent;
    }
    return null;
}

fn getNodeModuleDirectory(directory: []const u8, buf: []u8): ([]const u8)? {
    const parts: [2][]const u8 = [directory, "node_modules"];
    const nm = joinPosix(parts[0..2], buf);
    if (!isWritable(nm) && (exists(nm) || !isWritable(directory))) return null;
    return nm;
}

pub fn findCacheDirectory(opts: FindCacheDirOptions, out: []u8): ([]const u8)? {
    const env_val = opts.cache_dir_env ?? getEnvSlice("CACHE_DIR");
    if (cd := env_val) {
        if (!isIgnoredEnvVal(cd)) {
            const parts: [2][]const u8 = [cd, opts.name];
            return useDirectory(joinPosix(parts[0..2], out), opts.create);
        }
    }
    let cwd_buf: [1024]u8 = undefined;
    let directory = opts.cwd ?? (getCwdSlice(cwd_buf[0..1024]) ?? return null);
    let resolved_storage: [16][1024]u8 = undefined;
    let resolved_slices: [16][]const u8 = undefined;
    if (flist := opts.files) {
        const count = @min(flist.len, 16);
        for (i of 0..count) {
            const pair: [2][]const u8 = [directory, flist[i]];
            resolved_slices[i] = resolvePosix(pair[0..2], resolved_storage[i][0..1024]);
        }
        if (count > 0) { directory = longestCommonPathPosix(resolved_slices[0..count]); }
    }
    let pkg_buf: [1024]u8 = undefined;
    const pkg_dir = findPkgDir(directory, pkg_buf[0..1024]) ?? return null;
    let nm_buf: [1024]u8 = undefined;
    if (getNodeModuleDirectory(pkg_dir, nm_buf[0..1024]) == null) return null;
    const cache_parts: [4][]const u8 = [pkg_dir, "node_modules", ".cache", opts.name];
    return useDirectory(joinPosix(cache_parts[0..4], out), opts.create);
}
