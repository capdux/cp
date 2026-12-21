// Source: npm/node-gyp-build-optional-packages@5.2.2 (https://github.com/prebuild/node-gyp-build, MIT) | Upstream LOC: 331 -> CP LOC: 286 (86.4%)
import { exists } from "cap:fs";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct PlatformTuple {
    pub name: []const u8,
    pub platform: []const u8,
    pub architectures: [][]const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.architectures); }
    }
}

pub struct PrebuildTags {
    pub file: []const u8,
    pub runtime: ([]const u8)? = null,
    pub napi: bool = false,
    pub abi: ([]const u8)? = null,
    pub uv: ([]const u8)? = null,
    pub armv: ([]const u8)? = null,
    pub libc: ([]const u8)? = null,
    pub specificity: u32 = 0,
}

pub struct ResolveEnv {
    pub platform: []const u8 = "linux",
    pub arch: []const u8 = "x64",
    pub runtime: []const u8 = "node",
    pub abi: []const u8 = "127",
    pub uv: []const u8 = "1",
    pub armv: []const u8 = "",
    pub libc: []const u8 = "glibc",
    pub prebuildsOnly: bool = false,
}

pub fn parseTuple(allocator: std.mem.Allocator, name: []const u8): !PlatformTuple? {
    const dashPos = std.mem.indexOfScalar(u8, name, '-') orelse return null;
    const rest = name[dashPos + 1..];
    if (std.mem.indexOfScalar(u8, rest, '-') != null) return null;
    const plat = name[0..dashPos];
    if (plat.len == 0 || rest.len == 0) return null;

    let archs = std.ArrayList([]const u8).empty;
    errdefer archs.deinit(allocator);
    let it = std.mem.splitScalar(u8, rest, '+');
    while (part := it.next()) {
        if (part.len == 0) {
            archs.deinit(allocator);
            return null;
        }
        try archs.append(allocator, part);
    }
    if (archs.items.len == 0) {
        archs.deinit(allocator);
        return null;
    }
    return PlatformTuple {
        name: name,
        platform: plat,
        architectures: try archs.toOwnedSlice(allocator),
    };
}

pub fn matchTuple(tuple: *const PlatformTuple, platform: []const u8, arch: []const u8): bool {
    if (!std.mem.eql(u8, tuple.platform, platform)) return false;
    for (a of tuple.architectures) {
        if (std.mem.eql(u8, a, arch)) return true;
    }
    return false;
}

pub fn compareTuples(a: *const PlatformTuple, b: *const PlatformTuple): i32 {
    const al: i32 = @intCast(a.architectures.len);
    const bl: i32 = @intCast(b.architectures.len);
    return al - bl;
}

pub fn parseTags(file: []const u8): PrebuildTags? {
    if (!std.mem.endsWith(u8, file, ".node")) return null;
    const stem = file[0..file.len - 5];
    let tags = PrebuildTags { file: file };
    let it = std.mem.splitScalar(u8, stem, '.');
    while (tag := it.next()) {
        if (std.mem.eql(u8, tag, "node") || std.mem.eql(u8, tag, "electron") || std.mem.eql(u8, tag, "node-webkit")) {
            tags.runtime = tag;
            tags.specificity += 1;
        } else if (std.mem.eql(u8, tag, "napi")) {
            tags.napi = true;
            tags.specificity += 1;
        } else if (std.mem.startsWith(u8, tag, "abi")) {
            tags.abi = tag[3..];
            tags.specificity += 1;
        } else if (std.mem.startsWith(u8, tag, "uv")) {
            tags.uv = tag[2..];
            tags.specificity += 1;
        } else if (std.mem.startsWith(u8, tag, "armv")) {
            tags.armv = tag[4..];
            tags.specificity += 1;
        } else if (std.mem.eql(u8, tag, "glibc") || std.mem.eql(u8, tag, "musl")) {
            tags.libc = tag;
            tags.specificity += 1;
        }
    }
    return tags;
}

pub fn runtimeAgnostic(tags: *const PrebuildTags): bool {
    const rt = tags.runtime orelse return false;
    return std.mem.eql(u8, rt, "node") && tags.napi;
}

pub fn matchTags(tags: *const PrebuildTags, env: *const ResolveEnv): bool {
    const rtMatch = if (rt := tags.runtime) std.mem.eql(u8, rt, env.runtime) else false;
    if (!rtMatch && !runtimeAgnostic(tags)) return false;

    const abiMatch = if (a := tags.abi) std.mem.eql(u8, a, env.abi) else false;
    if (!abiMatch && !tags.napi) return false;

    if (u := tags.uv) {
        if (u.len > 0 && !std.mem.eql(u8, u, env.uv)) return false;
    }
    if (av := tags.armv) {
        if (av.len > 0 && !std.mem.eql(u8, av, env.armv)) return false;
    }
    if (lc := tags.libc) {
        if (lc.len > 0 && !std.mem.eql(u8, lc, env.libc)) return false;
    }
    return true;
}

pub fn compareTags(a: *const PrebuildTags, b: *const PrebuildTags, runtime: []const u8): i32 {
    const aRt = a.runtime orelse "";
    const bRt = b.runtime orelse "";
    if (!std.mem.eql(u8, aRt, bRt)) {
        return if (std.mem.eql(u8, aRt, runtime)) -1 else 1;
    }
    const aHasAbi = a.abi != null && a.abi.?.len > 0;
    const bHasAbi = b.abi != null && b.abi.?.len > 0;
    if (aHasAbi != bHasAbi) {
        return if (aHasAbi) -1 else 1;
    }
    if (a.specificity != b.specificity) {
        return if (a.specificity > b.specificity) -1 else 1;
    }
    return 0;
}

pub fn matchBuild(name: []const u8): bool {
    return std.mem.endsWith(u8, name, ".node");
}

pub fn optionalPackageName(allocator: std.mem.Allocator, packageName: []const u8, platform: []const u8, arch: []const u8): ![]u8 {
    if (packageName.len > 0 && packageName[0] == '@') {
        return try std.fmt.allocPrint(allocator, "{s}-{s}-{s}", .{ packageName, platform, arch });
    }
    return try std.fmt.allocPrint(allocator, "@{s}/{s}-{s}-{s}", .{ packageName, packageName, platform, arch });
}

fn listDirNames(allocator: std.mem.Allocator, dirPath: []const u8): ![][]u8 {
    let out = std.ArrayList([]u8).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }
    let cPath = try unsafe { allocator.alloc(u8, dirPath.len + 1) };
    defer { unsafe { allocator.free(cPath); } }
    @memcpy(cPath[0..dirPath.len], dirPath);
    cPath[dirPath.len] = 0;
    const dp = std.c.opendir(unsafe { @ptrCast(cPath.ptr) }) orelse return try out.toOwnedSlice(allocator);
    defer * = std.c.closedir(dp);
    while (entry := std.c.readdir(dp)) {
        const ptr: [*:0]const u8 = unsafe { @ptrCast(&entry.name) };
        const name = std.mem.span(ptr);
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
        try out.append(allocator, try unsafe { allocator.dupe(u8, name) });
    }
    return try out.toOwnedSlice(allocator);
}

fn freeStringList(allocator: std.mem.Allocator, list: [][]u8) {
    for (s of list) unsafe { allocator.free(s); }
    unsafe { allocator.free(list); }
}

pub fn resolveFile(allocator: std.mem.Allocator, prebuildsDir: []const u8, env: *const ResolveEnv): !([]u8)? {
    const names = try listDirNames(allocator, prebuildsDir);
    defer freeStringList(allocator, names);

    let best: PrebuildTags? = null;
    for (name of names) {
        const parsed = parseTags(name) orelse continue;
        if (!matchTags(&parsed, env)) continue;
        if (cur := best) {
            if (compareTags(&parsed, &cur, env.runtime) < 0) best = parsed;
        } else {
            best = parsed;
        }
    }
    if (winner := best) {
        return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ prebuildsDir, winner.file });
    }
    return null;
}

pub fn resolvePrebuilds(allocator: std.mem.Allocator, dir: []const u8, env: *const ResolveEnv): !([]u8)? {
    const pbRoot = try std.fmt.allocPrint(allocator, "{s}/prebuilds", .{dir});
    defer { unsafe { allocator.free(pbRoot); } }
    if (!exists(pbRoot)) return null;

    const entries = try listDirNames(allocator, pbRoot);
    defer freeStringList(allocator, entries);

    let bestIdx: usize? = null;
    let bestArchCount: usize = 9999;
    for (i of 0..entries.len) {
        const u = @as(usize, @intCast(i));
        let maybeTup = try parseTuple(allocator, entries[u]);
        if (maybeTup == null) continue;
        let tup = maybeTup.?;
        defer tup.deinit(allocator);
        if (!matchTuple(&tup, env.platform, env.arch)) continue;
        if (tup.architectures.len < bestArchCount) {
            bestArchCount = tup.architectures.len;
            bestIdx = u;
        }
    }
    const idx = bestIdx orelse return null;
    const subDir = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ pbRoot, entries[idx] });
    defer { unsafe { allocator.free(subDir); } }
    return try resolveFile(allocator, subDir, env);
}

pub fn resolve(allocator: std.mem.Allocator, dir: []const u8, env: *const ResolveEnv): !([]u8)? {
    if (!env.prebuildsOnly) {
        const relDir = try std.fmt.allocPrint(allocator, "{s}/build/Release", .{dir});
        defer { unsafe { allocator.free(relDir); } }
        const relFiles = try listDirNames(allocator, relDir);
        defer freeStringList(allocator, relFiles);
        for (f of relFiles) {
            if (matchBuild(f)) return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ relDir, f });
        }
        const dbgDir = try std.fmt.allocPrint(allocator, "{s}/build/Debug", .{dir});
        defer { unsafe { allocator.free(dbgDir); } }
        const dbgFiles = try listDirNames(allocator, dbgDir);
        defer freeStringList(allocator, dbgFiles);
        for (f of dbgFiles) {
            if (matchBuild(f)) return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ dbgDir, f });
        }
    }
    return try resolvePrebuilds(allocator, dir, env);
}

pub fn formatTargetInfo(allocator: std.mem.Allocator, env: *const ResolveEnv): ![]u8 {
    return try std.fmt.allocPrint(
        allocator,
        "platform={s} arch={s} runtime={s} abi={s} uv={s} libc={s}",
        .{ env.platform, env.arch, env.runtime, env.abi, env.uv, env.libc },
    );
}

pub fn envOverrideVarName(allocator: std.mem.Allocator, packageName: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (c of packageName) {
        if (c == '-') {
            try out.appendByte('_');
        } else {
            try out.appendByte(std.ascii.toUpper(c));
        }
    }
    try out.appendSlice("_PREBUILD");
    return try out.toOwnedSlice();
}

pub fn isElectronEnv(): bool {
    if (ptr := std.c.getenv("ELECTRON_RUN_AS_NODE")) {
        return std.mem.span(ptr).len > 0;
    }
    return false;
}

pub fn isMuslPlatform(platform: []const u8): bool {
    if (!std.mem.eql(u8, platform, "linux")) return false;
    return exists("/lib/ld-musl-x86_64.so.1") || exists("/lib/ld-musl-aarch64.so.1");
}
