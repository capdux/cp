// Source: npm/find-up-simple@1.0.1 (https://github.com/sindresorhus/find-up-simple, MIT) | Upstream LOC: 62 -> CP LOC: 73 (117.7%)
const std = @import("std");
import { startsWith, strEq } from "cap:ascii";
import { exists, isDirectory } from "cap:fs";

pub enum EntryType { file, directory }

pub struct FindUpOptions {
    pub cwd: ([]const u8)? = null,
    pub entry_type: EntryType = .file,
    pub stop_at: ([]const u8)? = null,
}

pub fn toPath(url_or_path: []const u8): []const u8 {
    if (startsWith(url_or_path, "file://")) return url_or_path[7..];
    return url_or_path;
}

fn pathRoot(directory: []const u8): []const u8 {
    if (directory.len >= 3 && directory[1] == ':' && (directory[2] == '/' || directory[2] == '\\')) {
        return directory[0..3];
    }
    return "/";
}

fn matchesEntry(file_path: []const u8, entry_type: EntryType): bool {
    if (!exists(file_path)) return false;
    return switch (entry_type) {
        .file => !isDirectory(file_path),
        .directory => isDirectory(file_path),
    };
}

pub fn findUpSync(alloc: std.mem.Allocator, name: []const u8, opts: FindUpOptions): !([]u8)? {
    let directory: []u8 = undefined;
    if (c := opts.cwd) {
        const p1: [1][]const u8 = [toPath(c)];
        directory = try std.fs.path.resolve(alloc, &p1);
    } else {
        let cwd_buf: [4096]u8 = undefined;
        if (std.c.getcwd(&cwd_buf, cwd_buf.len) == null) return null;
        directory = try unsafe { alloc.dupe(u8, std.mem.sliceTo(&cwd_buf, 0)) };
    }
    defer { unsafe { alloc.free(directory); } }

    const root = pathRoot(directory);
    const stop_raw = if (s := opts.stop_at) toPath(s) else root;
    const sp: [2][]const u8 = [directory, stop_raw];
    const stop_at = try std.fs.path.resolve(alloc, &sp);
    defer { unsafe { alloc.free(stop_at); } }

    const is_abs = std.fs.path.isAbsolute(name);
    while (directory.len > 0) {
        let candidate: []u8 = undefined;
        if (is_abs) {
            candidate = try unsafe { alloc.dupe(u8, name) };
        } else {
            const jp: [2][]const u8 = [directory, name];
            candidate = try std.fs.path.join(alloc, &jp);
        }
        if (matchesEntry(candidate, opts.entry_type)) return candidate;
        unsafe { alloc.free(candidate); }

        if (strEq(directory, stop_at) || strEq(directory, root)) break;
        const parent = std.fs.path.dirname(directory) orelse break;
        if (strEq(parent, directory)) break;
        const next_dir = try unsafe { alloc.dupe(u8, parent) };
        unsafe { alloc.free(directory); }
        directory = next_dir;
    }
    return null;
}

pub fn findUp(alloc: std.mem.Allocator, name: []const u8, opts: FindUpOptions): !([]u8)? {
    return try findUpSync(alloc, name, opts);
}
