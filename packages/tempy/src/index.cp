// Source: npm/tempy@3.2.0 (https://github.com/sindresorhus/tempy, MIT) | Upstream LOC: 116 -> CP LOC: 134 (115.5%)
const std = @import("std");
import { mkdir, exists, writeFileSync } from "cap:fs";
import { isAbsolutePosix, joinPosix } from "cap:path";
import { fillRandom } from "cap:crypto";
import { osTmpdir } from "os-tmpdir";

pub const TempyError = error {
    UnsafePathComponent,
    RelativeRootDirectory,
    MutuallyExclusiveOptions,
    OutOfMemory,
};

pub struct TempDirOptions {
    pub prefix: []const u8 = "",
    pub parent_directory: ([]const u8)? = null,
    pub root_directory: ([]const u8)? = null,
}

pub struct TempFileOptions {
    pub name: ([]const u8)? = null,
    pub extension: ([]const u8)? = null,
    pub parent_directory: ([]const u8)? = null,
    pub root_directory: ([]const u8)? = null,
}

pub fn assertSafePathComponent(component: []const u8): TempyError!void {
    const trimmed = std.mem.trim(u8, component, " \t\r\n");
    if (trimmed.len == 0 or std.mem.eql(u8, trimmed, ".") or std.mem.eql(u8, trimmed, "..")) {
        return TempyError.UnsafePathComponent;
    }
    for (c of component) {
        if (c == '/' or c == '\\' or c == 0) return TempyError.UnsafePathComponent;
    }
}

pub fn uniqueString(allocator: std.mem.Allocator): ![]u8 {
    let raw: [16]u8 = undefined;
    fillRandom(&raw);
    const hex = std.fmt.bytesToHex(raw, .lower);
    const out = try unsafe { allocator.alloc(u8, 32) };
    @memcpy(out, hex[0..32]);
    return out;
}

pub fn rootTemporaryDirectory(allocator: std.mem.Allocator): ![]u8 {
    return osTmpdir(allocator);
}

fn ensureDirRecursive(dir_path: []const u8) {
    if (dir_path.len == 0 or exists(dir_path)) return;
    let i: usize = 1;
    while (i < dir_path.len) {
        if (dir_path[i] == '/') {
            const sub = dir_path[0..i];
            if (sub.len > 0 and !exists(sub)) mkdir(sub);
        }
        i += 1;
    }
    if (!exists(dir_path)) mkdir(dir_path);
}

fn joinTwo(allocator: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    let buf = try unsafe { allocator.alloc(u8, a.len + b.len + 4) };
    defer { unsafe { allocator.free(buf); } }
    const parts: [2][]const u8 = [a, b];
    return unsafe { allocator.dupe(u8, joinPosix(&parts, buf)) };
}

fn resolveParentDirectory(allocator: std.mem.Allocator, parent_dir: []const u8, root_dir: ([]const u8)?): ![]u8 {
    try assertSafePathComponent(parent_dir);
    if (rd := root_dir) {
        const resolved = try joinTwo(allocator, rd, parent_dir);
        ensureDirRecursive(resolved);
        return resolved;
    }
    const tmp = try rootTemporaryDirectory(allocator);
    defer { unsafe { allocator.free(tmp); } }
    const resolved = try joinTwo(allocator, tmp, parent_dir);
    ensureDirRecursive(resolved);
    return resolved;
}

fn getPath(allocator: std.mem.Allocator, prefix: []const u8, parent_dir: ([]const u8)?, root_dir: ([]const u8)?): ![]u8 {
    if (prefix.len > 0) try assertSafePathComponent(prefix);
    if (rd := root_dir) {
        if (!isAbsolutePosix(rd)) return TempyError.RelativeRootDirectory;
        ensureDirRecursive(rd);
    }
    const parent = if (pd := parent_dir)
        try resolveParentDirectory(allocator, pd, root_dir)
    else if (rd := root_dir)
        try unsafe { allocator.dupe(u8, rd) }
    else
        try rootTemporaryDirectory(allocator);
    defer { unsafe { allocator.free(parent); } }

    const uid = try uniqueString(allocator);
    defer { unsafe { allocator.free(uid); } }
    const leaf = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, uid });
    defer { unsafe { allocator.free(leaf); } }
    return joinTwo(allocator, parent, leaf);
}

pub fn temporaryDirectory(allocator: std.mem.Allocator, opts: TempDirOptions): ![]u8 {
    const dir_path = try getPath(allocator, opts.prefix, opts.parent_directory, opts.root_directory);
    ensureDirRecursive(dir_path);
    return dir_path;
}

pub fn temporaryFile(allocator: std.mem.Allocator, opts: TempFileOptions): ![]u8 {
    if (nm := opts.name) {
        if (opts.extension != null) return TempyError.MutuallyExclusiveOptions;
        try assertSafePathComponent(nm);
        const dir_path = try temporaryDirectory(allocator, TempDirOptions { parent_directory: opts.parent_directory, root_directory: opts.root_directory });
        defer { unsafe { allocator.free(dir_path); } }
        return joinTwo(allocator, dir_path, nm);
    }
    if (ext := opts.extension) {
        try assertSafePathComponent(ext);
        const base = try getPath(allocator, "", opts.parent_directory, opts.root_directory);
        defer { unsafe { allocator.free(base); } }
        const stripped = if (ext.len > 0 and ext[0] == '.') ext[1..] else ext;
        return std.fmt.allocPrint(allocator, "{s}.{s}", .{ base, stripped });
    }
    return getPath(allocator, "", opts.parent_directory, opts.root_directory);
}

pub fn temporaryWriteSync(allocator: std.mem.Allocator, content: []const u8, opts: TempFileOptions): ![]u8 {
    const filename = try temporaryFile(allocator, opts);
    writeFileSync(filename, content);
    return filename;
}
