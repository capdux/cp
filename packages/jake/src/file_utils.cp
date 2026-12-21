import { exists, isDirectory as fsIsDir, readFileSync, writeFileSync } from "cap:fs";
import { mkdirAll, rmdirRecursive, unlink, open, close, fstat } from "cap:sys";
import { readdirR as filelistReaddirR } from "../../filelist/src/index.cp";
import { JakeError } from "./logger.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub fn isAbsolute(p: []const u8): bool {
    if (p.len == 0) return false;
    if (p[0] == '/') return true;
    if (p.len >= 3 && ((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z')) && p[1] == ':' && (p[2] == '\\' || p[2] == '/')) {
        return true;
    }
    return false;
}

pub fn absolutize(allocator: std.mem.Allocator, p: []const u8, cwd: []const u8): ![]u8 {
    if (isAbsolute(p)) return try normalizePath(allocator, p);
    const joined = try joinPath(allocator, cwd, p);
    defer { unsafe { allocator.free(joined); } }
    return try normalizePath(allocator, joined);
}

pub fn joinPath(allocator: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    if (a.len == 0) return try unsafe { allocator.dupe(u8, b) };
    if (b.len == 0) return try unsafe { allocator.dupe(u8, a) };
    if (isAbsolute(b)) return try unsafe { allocator.dupe(u8, b) };
    const a_trim = if (a[a.len - 1] == '/') a[0 .. a.len - 1] else a;
    const b_trim = if (b[0] == '/') b[1..] else b;
    return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ a_trim, b_trim });
}

pub fn normalizePath(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    if (raw.len == 0) return try unsafe { allocator.dupe(u8, ".") };
    const abs = raw[0] == '/';
    let segs = ManagedVec<[]const u8>.init(allocator);

    let it = std.mem.splitScalar(u8, raw, '/');
    while (seg := it.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (segs.items.len > 0 && !std.mem.eql(u8, segs.items[segs.items.len - 1], "..")) {
                * = segs.pop();
            } else if (!abs) {
                try segs.push("..");
            }
        } else {
            try segs.push(seg);
        }
    }

    let out = OwnedBytes.init(allocator);
    if (abs) try out.appendByte('/');
    for (i of 0..segs.items.len) {
        const idx = @as(usize, @intCast(i));
        if (idx > 0) try out.appendByte('/');
        try out.appendSlice(segs.items[idx]);
    }
    if (out.items.len == 0) try out.appendByte('.');
    return try out.toOwnedSlice();
}

pub fn dirname(p: []const u8): []const u8 {
    if (p.len == 0) return ".";
    let end = p.len;
    while (end > 1 && p[end - 1] == '/') end -= 1;
    let i = end;
    while (i > 0) {
        i -= 1;
        if (p[i] == '/') {
            if (i == 0) return "/";
            return p[0..i];
        }
    }
    return ".";
}

pub fn basename(p: []const u8): []const u8 {
    if (p.len == 0) return "";
    let end = p.len;
    while (end > 1 && p[end - 1] == '/') end -= 1;
    let i = end;
    while (i > 0) {
        i -= 1;
        if (p[i] == '/') return p[i + 1 .. end];
    }
    return p[0..end];
}

pub fn extname(p: []const u8): []const u8 {
    const base = basename(p);
    let i = base.len;
    while (i > 0) {
        i -= 1;
        if (base[i] == '.') {
            if (i == 0) return "";
            return base[i..];
        }
    }
    return "";
}

pub fn fileExists(p: []const u8): bool {
    return exists(p);
}

pub fn isDirectoryPath(p: []const u8): bool {
    return fsIsDir(p);
}

/// Recursively create directory `dir_path` (equivalent to `jake.mkdirP`).
pub fn mkdirP(dir_path: []const u8): !void {
    if (dir_path.len == 0) return;
    try mkdirAll(dir_path, 0o755);
}

/// Recursively delete a file or directory (equivalent to `jake.rmRf`).
pub fn rmRf(target: []const u8): !void {
    if (target.len == 0 || !fileExists(target)) return;
    if (isDirectoryPath(target)) {
        try rmdirRecursive(target);
    } else {
        try unlink(target);
    }
}

/// Copy a single file from `from_path` to `to_path`, creating parent dirs if needed.
pub fn copyFile(from_path: []const u8, to_path: []const u8): !void {
    const parent = dirname(to_path);
    if (parent.len > 0 && !std.mem.eql(u8, parent, ".")) {
        try mkdirP(parent);
    }
    const content = try readFileSync(std.heap.page_allocator, from_path);
    defer { unsafe { std.heap.page_allocator.free(content); } }
    try writeFileSync(to_path, content);
}

/// Recursively copy file or directory `from_path` into `to_path` (equivalent to `jake.cpR`).
pub fn cpR(allocator: std.mem.Allocator, from_path: []const u8, to_path: []const u8): !void {
    if (!fileExists(from_path)) return JakeError.FileNotFound;
    if (!isDirectoryPath(from_path)) {
        if (fileExists(to_path) && isDirectoryPath(to_path)) {
            const dest = try joinPath(allocator, to_path, basename(from_path));
            defer { unsafe { allocator.free(dest); } }
            try copyFile(from_path, dest);
        } else {
            try copyFile(from_path, to_path);
        }
        return;
    }
    try mkdirP(to_path);
    const all = try filelistReaddirR(allocator, from_path);
    defer {
        for (p of all) unsafe { allocator.free(p); }
        unsafe { allocator.free(all); }
    }
    for (p of all) {
        if (std.mem.eql(u8, p, from_path)) continue;
        let rel = p;
        if (std.mem.startsWith(u8, rel, from_path)) {
            rel = rel[from_path.len..];
            if (rel.len > 0 && rel[0] == '/') rel = rel[1..];
        }
        const dest = try joinPath(allocator, to_path, rel);
        defer { unsafe { allocator.free(dest); } }
        if (isDirectoryPath(p)) {
            try mkdirP(dest);
        } else {
            try copyFile(p, dest);
        }
    }
}

/// Return file modification time in nanoseconds, or `null` if file does not exist.
pub fn fileMtimeNs(p: []const u8): i128? {
    const fd = open(p, 0, 0) catch return null;
    defer close(fd);
    const st = fstat(fd) catch return null;
    return @as(i128, st.mtime) * 1000000000 + @as(i128, st.mtime_ns);
}

/// Recursively list all file paths under `root_dir`.
pub fn readdirR(allocator: std.mem.Allocator, root_dir: []const u8): ![][]u8 {
    return try filelistReaddirR(allocator, root_dir);
}
