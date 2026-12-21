// Worktree lock file management (<git_dir>/locked).
// Mirrors crates.io/gix-worktree/src/lock.rs.

const std = @import("std");
import { exists, readFileSync, writeFileSync, remove as fsRemove, isDirectory, mkdir } from "cap:fs";

/// Create directory and any missing parent directories.
pub fn mkdirAll(path: []const u8) {
    if (path.len == 0 || exists(path)) return;
    let buf: [4096]u8 = undefined;
    if (path.len >= buf.len) return;
    @memcpy(buf[0..path.len], path);
    let i: usize = 1;
    while (i < path.len) {
        if (buf[i] == '/') {
            const sub = buf[0..i];
            if (!exists(sub)) mkdir(sub);
        }
        i += 1;
    }
    if (!exists(path)) mkdir(path);
}

/// Errors returned by worktree lock operations.
pub const LockError = error {
    LockNotRegularFile,
    GitDirMissing,
    IoError,
    OutOfMemory,
};

/// Check whether `path` is a symbolic link using POSIX `readlink`.
pub fn isSymlinkPath(path: []const u8): bool {
    let zbuf: [4096]u8 = undefined;
    let link_buf: [4096]u8 = undefined;
    if (path.len >= zbuf.len) return false;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const rc = unsafe {
        const zpath: [*:0]const u8 = @ptrCast(&zbuf);
        std.c.readlink(zpath, &link_buf, link_buf.len)
    };
    return rc >= 0;
}

/// Set or clear the lock of a linked worktree in its existing private `git_dir`.
///
/// `reason != null` creates or updates `<git_dir>/locked`, preserving its bytes and appending
/// a trailing `\n` if needed, like Git. An empty slice locks without an explanation.
/// `reason == null` removes the lock file; an already absent lock is considered unlocked.
/// Rejects a symbolic link or directory at the `locked` path when locking.
pub fn setLock(alloc: std.mem.Allocator, git_dir: []const u8, reason: ([]const u8)?): !void {
    if (!exists(git_dir) || !isDirectory(git_dir)) {
        return error.GitDirMissing;
    }
    const lock_path = try std.fmt.allocPrint(alloc, "{s}/locked", .{git_dir});
    defer { unsafe { alloc.free(lock_path); } }

    if (r := reason) {
        if (isSymlinkPath(lock_path) || (exists(lock_path) && isDirectory(lock_path))) {
            return error.LockNotRegularFile;
        }
        if (r.len > 0 && r[r.len - 1] == '\n') {
            writeFileSync(lock_path, r);
        } else {
            const with_nl = try std.fmt.allocPrint(alloc, "{s}\n", .{r});
            defer { unsafe { alloc.free(with_nl); } }
            writeFileSync(lock_path, with_nl);
        }
    } else {
        if (exists(lock_path) || isSymlinkPath(lock_path)) {
            fsRemove(lock_path);
        }
    }
}

/// Return true if `<git_dir>/locked` exists as a regular file.
pub fn isLocked(alloc: std.mem.Allocator, git_dir: []const u8): !bool {
    const lock_path = try std.fmt.allocPrint(alloc, "{s}/locked", .{git_dir});
    defer { unsafe { alloc.free(lock_path); } }
    return exists(lock_path) && !isDirectory(lock_path) && !isSymlinkPath(lock_path);
}

/// Read the trimmed lock reason from `<git_dir>/locked`, or `null` if unlocked.
pub fn lockReason(alloc: std.mem.Allocator, git_dir: []const u8): !([]u8)? {
    const lock_path = try std.fmt.allocPrint(alloc, "{s}/locked", .{git_dir});
    defer { unsafe { alloc.free(lock_path); } }
    if (!exists(lock_path) || isDirectory(lock_path) || isSymlinkPath(lock_path)) {
        return null;
    }
    const raw = readFileSync(lock_path);
    let end = raw.len;
    while (end > 0 && (raw[end - 1] == '\n' || raw[end - 1] == '\r')) {
        end -= 1;
    }
    return try unsafe { alloc.dupe(u8, raw[0..end]) };
}
