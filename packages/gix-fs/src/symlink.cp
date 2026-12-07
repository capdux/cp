// packages/gix-fs/src/symlink.cp — Symlink creation, removal, and relative-path validation (mirrors gix_fs::symlink)

const std = @import("std");
const builtin = @import("builtin");
import { Vec } from "cap:collections";
import { FsErrorKind, mapErrno, joinPath } from "./permissions.cp";

/// Create a symbolic link at `link` pointing to `original` (which need not exist).
pub fn symlinkCreate(alloc: std.mem.Allocator, original: string, link: string): FsErrorKind {
    if (builtin.os.tag == .windows) return FsErrorKind.Unsupported;
    const zorig = alloc.dupeZ(u8, original) catch return FsErrorKind.Other;
    defer alloc.free(zorig);
    const zlink = alloc.dupeZ(u8, link) catch return FsErrorKind.Other;
    defer alloc.free(zlink);
    const rc = std.posix.system.symlink(zorig.ptr, zlink.ptr);
    if (rc != 0) return mapErrno(std.posix.errno(rc));
    return FsErrorKind.None;
}

/// Create a symbolic link at `link` pointing to `original`.
/// On Unix, always creates immediately and returns `true` on success (`gix_fs::symlink::create_or_delay`).
pub fn symlinkCreateOrDelay(alloc: std.mem.Allocator, original: string, link: string): bool {
    return symlinkCreate(alloc, original, link) == FsErrorKind.None;
}

/// Remove a symbolic link at `path`.
pub fn symlinkRemove(alloc: std.mem.Allocator, path: string): FsErrorKind {
    const zpath = alloc.dupeZ(u8, path) catch return FsErrorKind.Other;
    defer alloc.free(zpath);
    const rc = std.posix.system.unlink(zpath.ptr);
    if (rc != 0) return mapErrno(std.posix.errno(rc));
    return FsErrorKind.None;
}

/// Return `true` if `path` exists as a symbolic link (via `lstat`, without following).
pub fn isSymlink(alloc: std.mem.Allocator, path: string): bool {
    const zpath = alloc.dupeZ(u8, path) catch return false;
    defer alloc.free(zpath);
    let st: std.posix.Stat = undefined;
    if (std.posix.system.lstat(zpath.ptr, &st) != 0) return false;
    return (st.mode & std.posix.S.IFMT) == std.posix.S.IFLNK;
}

/// Return `true` if `path` exists according to `lstat` (includes dangling symlinks).
pub fn lstatExists(alloc: std.mem.Allocator, path: string): bool {
    const zpath = alloc.dupeZ(u8, path) catch return false;
    defer alloc.free(zpath);
    let st: std.posix.Stat = undefined;
    return std.posix.system.lstat(zpath.ptr, &st) == 0;
}

/// Read the target of a symbolic link at `path`. Returns owned target string or `null`.
pub fn readLink(alloc: std.mem.Allocator, path: string): ([]const u8)? {
    let buf: [4096]u8 = undefined;
    const target = std.posix.readlink(path, &buf) catch return null;
    return alloc.dupe(u8, target) catch null;
}

/// Return `true` if `kind` indicates a collision when creating a symlink (`gix_fs::symlink::is_collision_error`).
pub fn isCollisionError(kind: FsErrorKind): bool {
    if (builtin.os.tag == .windows) {
        return kind == FsErrorKind.AlreadyExists or kind == FsErrorKind.PermissionDenied;
    }
    return kind == FsErrorKind.AlreadyExists or
        kind == FsErrorKind.IsADirectory or
        kind == FsErrorKind.SymlinkLoop;
}

/// Result of `validateRelativePath`.
pub struct ValidatedPathResult {
    pub path: string = "";
    pub err: FsErrorKind = FsErrorKind.None;
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub fn isOk(): bool { return _.err == FsErrorKind.None; }

    pub fn deinit(*_) {
        if (_.path.len > 0) {
            _.alloc.free(_.path);
            _.path = "";
        }
    }
}

/// Check whether `relative_path` stays lexically inside its root (no leading `/`, no escaping `..`).
fn staysWithinRoot(relative_path: string): bool {
    if (relative_path.len == 0) return true;
    if (relative_path[0] == '/' or relative_path[0] == '\\') return false;
    let depth: i64 = 0;
    let start: usize = 0;
    for (i of 0..relative_path.len + 1) {
        if (i == relative_path.len or relative_path[i] == '/') {
            const comp = relative_path[start..i];
            start = i + 1;
            if (comp.len == 0 or std.mem.eql(u8, comp, ".")) continue;
            if (std.mem.eql(u8, comp, "..")) {
                depth -= 1;
                if (depth < 0) return false;
            } else {
                depth += 1;
            }
        }
    }
    return true;
}

/// Append `relative_path` to `root`, rejecting rooted paths, escaping `..` components,
/// and any symlink in every appended component (`gix_fs::symlink::validate_relative_path`).
pub fn validateRelativePath(alloc: std.mem.Allocator, root: string, relative_path: string): ValidatedPathResult {
    if (!staysWithinRoot(relative_path)) {
        return ValidatedPathResult { err: FsErrorKind.Validation, alloc: alloc };
    }

    let cur = alloc.dupe(u8, root) catch return ValidatedPathResult { err: FsErrorKind.Other, alloc: alloc };
    defer alloc.free(cur);

    let start: usize = 0;
    for (i of 0..relative_path.len + 1) {
        if (i == relative_path.len or relative_path[i] == '/') {
            const comp = relative_path[start..i];
            start = i + 1;
            if (comp.len == 0) continue;

            const next = joinPath(alloc, cur, comp);
            alloc.free(cur);
            cur = next;

            const zcur = alloc.dupeZ(u8, cur) catch return ValidatedPathResult { err: FsErrorKind.Other, alloc: alloc };
            defer alloc.free(zcur);
            let st: std.posix.Stat = undefined;
            const rc = std.posix.system.lstat(zcur.ptr, &st);
            if (rc == 0) {
                if ((st.mode & std.posix.S.IFMT) == std.posix.S.IFLNK) {
                    return ValidatedPathResult { err: FsErrorKind.Validation, alloc: alloc };
                }
            } else {
                const kind = mapErrno(std.posix.errno(rc));
                if (kind != FsErrorKind.NotFound and kind != FsErrorKind.NotADirectory) {
                    return ValidatedPathResult { err: kind, alloc: alloc };
                }
            }
        }
    }

    const final_path = joinPath(alloc, root, relative_path);
    return ValidatedPathResult { path: final_path, err: FsErrorKind.None, alloc: alloc };
}
