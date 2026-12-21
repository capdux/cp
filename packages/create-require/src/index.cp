// Source: npm/create-require@1.1.1 (https://github.com/nuxt-contrib/create-require, MIT) | Upstream LOC: 49 -> CP LOC: 58 (118.4%)
// Normalized createRequire context builder reusing built-in cap:path and cap:fs.

const std = @import("std");
import { joinPosix } from "cap:path";
import { exists, isDirectory } from "cap:fs";

pub struct RequireContext {
    pub filename: []u8;
    pub dirname: []u8;
    pub paths: std.ArrayList([]u8);

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.filename); }
        unsafe { allocator.free(_.dirname); }
        for (p of _.paths.items) unsafe { allocator.free(p); }
        _.paths.deinit(allocator);
    }
}

pub fn isDir(target_path: []const u8): bool {
    return target_path.len > 0 && exists(target_path) && isDirectory(target_path);
}

fn joinAlloc(allocator: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    let buf: [4096]u8 = undefined;
    const parts: [2][]const u8 = [a, b];
    return unsafe { allocator.dupe(u8, joinPosix(&parts, &buf)) };
}

pub fn nodeModulePaths(allocator: std.mem.Allocator, from_dir: []const u8): !std.ArrayList([]u8) {
    let list = std.ArrayList([]u8).empty;
    errdefer {
        for (p of list.items) unsafe { allocator.free(p); }
        list.deinit(allocator);
    }
    let cur = from_dir;
    while (cur.len > 0) {
        try list.append(allocator, try joinAlloc(allocator, cur, "node_modules"));
        const parent = std.fs.path.dirname(cur) orelse "";
        if (std.mem.eql(u8, parent, cur) || parent.len == 0) break;
        cur = parent;
    }
    return list;
}

pub fn createRequire(allocator: std.mem.Allocator, filename: ([]const u8)?): !RequireContext {
    let raw: []const u8 = ".";
    if (f := filename) {
        if (f.len > 0) raw = f;
    }
    const resolved = if (isDir(raw)) try joinAlloc(allocator, raw, "index.js") else try unsafe { allocator.dupe(u8, raw) };
    errdefer { unsafe { allocator.free(resolved); } }
    const dir_owned = try unsafe { allocator.dupe(u8, std.fs.path.dirname(resolved) orelse ".") };
    errdefer { unsafe { allocator.free(dir_owned); } }
    const paths = try nodeModulePaths(allocator, dir_owned);
    return RequireContext{ filename: resolved, dirname: dir_owned, paths: paths };
}
