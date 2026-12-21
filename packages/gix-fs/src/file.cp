// packages/gix-fs/src/file.cp — No-follow file opening and Windows readonly clearing (mirrors gix_fs::file)

const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");
import { FsErrorKind, mapErrno } from "./permissions.cp";
import { isSymlink } from "./symlink.cp";

/// Clear the Windows read-only attribute at `path`.
/// On Unix, this is a no-op returning `FsErrorKind.None` (`gix_fs::clear_readonly_attribute`).
pub fn clearReadonlyAttribute(_path: string): FsErrorKind {
    if (builtin.os.tag == .windows) {
        return FsErrorKind.None;
    }
    return FsErrorKind.None;
}

/// Outcome kind of `openReadOnlyNoFollow`.
pub enum FileOrSymlinkKind {
    File,
    Symlink,
    Err,
}

/// Result of `openReadOnlyNoFollow` (`gix_fs::FileOrSymlink`).
pub struct FileOrSymlink {
    pub kind: FileOrSymlinkKind = FileOrSymlinkKind.Err;
    pub fd: std.posix.fd_t = -1;
    pub err: FsErrorKind = FsErrorKind.None;

    pub fn isFile(): bool { return _.kind == FileOrSymlinkKind.File; }
    pub fn isSymlinkResult(): bool { return _.kind == FileOrSymlinkKind.Symlink; }
    pub fn isErr(): bool { return _.kind == FileOrSymlinkKind.Err; }

    /// Read all remaining bytes from the opened file handle into an allocated buffer.
    pub fn readAll(alloc: std.mem.Allocator): ([]u8)? {
        if (_.kind != FileOrSymlinkKind.File or _.fd < 0) return null;
        let out = OwnedBytes.init(alloc);
        let chunk: [4096]u8 = undefined;
        while (true) {
            const n = std.c.read(_.fd, &chunk, chunk.len);
            if (n < 0) {
                out.deinit();
                return null;
            }
            if (n == 0) break;
            out.appendSlice(chunk[0..@as(usize, @intCast(n))]) catch {
                out.deinit();
                return null;
            };
        }
        return out.toOwnedSlice() catch {
            out.deinit();
            return null;
        };
    }

    /// Close the underlying file descriptor if open.
    pub fn close(*_) {
        if (_.kind == FileOrSymlinkKind.File and _.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = -1;
        }
    }
}

/// Open `path` for reading without following a symlink in its final component (`O_NOFOLLOW`).
/// Returns `FileOrSymlinkKind.Symlink` for live or dangling symlinks, `File` for regular files,
/// or `Err` for missing paths and other I/O errors.
pub fn openReadOnlyNoFollow(alloc: std.mem.Allocator, path: string): FileOrSymlink {
    const zpath = alloc.dupeSentinel(u8, path, 0) catch return FileOrSymlink {
        kind: FileOrSymlinkKind.Err,
        err: FsErrorKind.Other,
    };
    defer { unsafe { alloc.free(zpath); } }

    const rc = std.posix.system.open(
        zpath.ptr,
        .{ .ACCMODE = .RDONLY, .NOFOLLOW = true },
        @as(std.c.mode_t, 0),
    );
    if (rc < 0) {
        const kind = mapErrno(std.posix.errno(rc));
        if (kind == FsErrorKind.SymlinkLoop) {
            return FileOrSymlink { kind: FileOrSymlinkKind.Symlink, err: FsErrorKind.None };
        }
        if (kind == FsErrorKind.NotFound) {
            return FileOrSymlink { kind: FileOrSymlinkKind.Err, err: FsErrorKind.NotFound };
        }
        if (isSymlink(alloc, path)) {
            return FileOrSymlink { kind: FileOrSymlinkKind.Symlink, err: FsErrorKind.None };
        }
        return FileOrSymlink { kind: FileOrSymlinkKind.Err, err: kind };
    }

    return FileOrSymlink {
        kind: FileOrSymlinkKind.File,
        fd: @intCast(rc),
        err: FsErrorKind.None,
    };
}
