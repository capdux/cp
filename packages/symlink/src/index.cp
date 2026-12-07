// Source: crates.io/symlink@0.1.0 (https://gitlab.com/chris-morgan/symlink, MIT/Apache-2.0) | Upstream LOC: 354 -> CP LOC: 349 (98.6%)
//
// Cross-platform symbolic link creation, inspection, and removal for CP.
// Ported from Rust `symlink` v0.1.0 (`src/lib.rs`, `src/windows/mod.rs`, `src/windows/c.rs`).
//
// Reuses `cap:sys` (`symlink`, `symlinkat`, `unlink`, `unlinkat`, `rmdir`,
// `readlink`, `readlinkat`, `lstat`, `stat`, `kindFromMode`, `FileKind`, `FD`)
// for zero-overhead native OS calls.

const std = @import("std");
const builtin = @import("builtin");
import {
    FD,
    FileKind,
    kindFromMode,
    symlink as sysSymlink,
    symlinkat as sysSymlinkAt,
    unlink as sysUnlink,
    unlinkat as sysUnlinkAt,
    rmdir as sysRmdir,
    readlink as sysReadlink,
    readlinkat as sysReadlinkAt,
    lstat as sysLstat,
    stat as sysStat,
    lstatat as sysLstatAt,
} from "cap:sys";
import {
    SymlinkType,
    SymlinkError,
    ReparseDataHeader,
    FILE_SHARE_READ,
    FILE_SHARE_WRITE,
    FILE_SHARE_DELETE,
    OPEN_EXISTING,
    FILE_ATTRIBUTE_DIRECTORY,
    FILE_ATTRIBUTE_REPARSE_POINT,
    FILE_FLAG_BACKUP_SEMANTICS,
    FILE_FLAG_OPEN_REPARSE_POINT,
    MAXIMUM_REPARSE_DATA_BUFFER_SIZE,
    FSCTL_GET_REPARSE_POINT,
    IO_REPARSE_TAG_SYMLINK,
    IO_REPARSE_TAG_MOUNT_POINT,
    SYMBOLIC_LINK_FLAG_DIRECTORY,
    SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE,
    decodeReparseDataHeader,
    classifyWindowsReparsePoint,
    toWindowsUtf16Z,
    windowsSymlinkFlags,
} from "./windows";

export {
    SymlinkType,
    SymlinkError,
    ReparseDataHeader,
    FILE_SHARE_READ,
    FILE_SHARE_WRITE,
    FILE_SHARE_DELETE,
    OPEN_EXISTING,
    FILE_ATTRIBUTE_DIRECTORY,
    FILE_ATTRIBUTE_REPARSE_POINT,
    FILE_FLAG_BACKUP_SEMANTICS,
    FILE_FLAG_OPEN_REPARSE_POINT,
    MAXIMUM_REPARSE_DATA_BUFFER_SIZE,
    FSCTL_GET_REPARSE_POINT,
    IO_REPARSE_TAG_SYMLINK,
    IO_REPARSE_TAG_MOUNT_POINT,
    SYMBOLIC_LINK_FLAG_DIRECTORY,
    SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE,
    decodeReparseDataHeader,
    classifyWindowsReparsePoint,
    toWindowsUtf16Z,
    windowsSymlinkFlags,
};

/// Create a symlink (auto-detecting file vs directory target).
///
/// On Windows, file and directory symlinks are created by distinct methods;
/// this checks whether `src` is a directory and creates the matching symlink.
/// On Unix platforms there is no distinction, so this delegates directly to
/// `cap:sys` `symlink(src, dst)`.
///
/// Prefer `symlinkFile` or `symlinkDir` when the target kind is already known.
pub fn symlinkAuto(src: []const u8, dst: []const u8): !void {
    if (builtin.os.tag == .windows) {
        const meta = try sysStat(src);
        if (kindFromMode(meta.mode) == .directory) {
            return symlinkDir(src, dst);
        }
        return symlinkFile(src, dst);
    }
    return sysSymlink(src, dst);
}

/// Create a symlink to a file (`src` -> `dst`).
///
/// On Unix this delegates directly to `cap:sys` `symlink(src, dst)`.
pub fn symlinkFile(src: []const u8, dst: []const u8): !void {
    return sysSymlink(src, dst);
}

/// Create a symlink to a directory (`src` -> `dst`).
///
/// On Unix this delegates directly to `cap:sys` `symlink(src, dst)`.
pub fn symlinkDir(src: []const u8, dst: []const u8): !void {
    return sysSymlink(src, dst);
}

/// Create a symlink relative to an open directory file descriptor `dir_fd`.
pub fn symlinkAt(src: []const u8, dir_fd: FD, dst: []const u8): !void {
    return sysSymlinkAt(src, dir_fd, dst);
}

/// Remove a file symlink.
///
/// On Unix and Windows, removing a file symlink calls `cap:sys` `unlink(path)`.
pub fn removeSymlinkFile(path: []const u8): !void {
    return sysUnlink(path);
}

/// Remove a directory symlink.
///
/// On Windows this corresponds to removing a directory (`rmdir`).
/// On Unix this corresponds to unlinking the symlink entry (`unlink`).
pub fn removeSymlinkDir(path: []const u8): !void {
    if (builtin.os.tag == .windows) {
        return sysRmdir(path);
    }
    return sysUnlink(path);
}

/// Remove a symlink, automatically determining whether it is a file or
/// directory symlink.
///
/// On Unix, unlinks the symlink directly via `cap:sys` `unlink(path)`.
/// On Windows, inspects `symlinkType(path)` and dispatches to `rmdir` or `unlink`,
/// returning `SymlinkError.NotASymlink` if `path` is not a symlink.
pub fn removeSymlinkAuto(path: []const u8): !void {
    if (builtin.os.tag == .windows) {
        const kind = try symlinkType(path);
        switch (kind) {
            .dir => return sysRmdir(path),
            .file => return sysUnlink(path),
            .not => return SymlinkError.NotASymlink,
        }
    }
    return sysUnlink(path);
}

/// Remove a symlink relative to an open directory file descriptor `dir_fd`.
pub fn removeSymlinkAt(dir_fd: FD, path: []const u8): !void {
    return sysUnlinkAt(dir_fd, path, 0);
}

/// Inspect `path` and classify whether it is a file symlink, directory symlink,
/// or not a symlink at all (`SymlinkType`).
///
/// On POSIX systems:
/// 1. Calls `lstat(path)` to check whether the entry itself is a `sym_link`.
/// 2. If it is a symlink, calls `stat(path)` to inspect the target: if the
///    target resolves to a directory, returns `.dir`, otherwise returns `.file`
///    (including dangling symlinks).
pub fn symlinkType(path: []const u8): !SymlinkType {
    const lmeta = try sysLstat(path);
    if (kindFromMode(lmeta.mode) != .sym_link) {
        return .not;
    }
    const target_meta = sysStat(path) catch {
        return .file;
    };
    if (kindFromMode(target_meta.mode) == .directory) {
        return .dir;
    }
    return .file;
}

/// Inspect `path` relative to `dir_fd` to check if it is a symbolic link.
pub fn isSymlinkAt(dir_fd: FD, path: []const u8): !bool {
    const lmeta = try sysLstatAt(dir_fd, path);
    return kindFromMode(lmeta.mode) == .sym_link;
}

/// Returns `true` if `path` exists and is a symbolic link, `false` otherwise.
pub fn isSymlink(path: []const u8): bool {
    const lmeta = sysLstat(path) catch return false;
    return kindFromMode(lmeta.mode) == .sym_link;
}

/// Read the target path stored inside the symbolic link at `path` into `buf`,
/// delegating directly to `cap:sys` `readlink`.
pub fn readSymlinkTarget(path: []const u8, buf: []u8): ![]const u8 {
    return sysReadlink(path, buf);
}

/// Read the target path of a symbolic link relative to `dir_fd` into `buf`,
/// delegating directly to `cap:sys` `readlinkat`.
pub fn readSymlinkTargetAt(dir_fd: FD, path: []const u8, buf: []u8): ![]const u8 {
    return sysReadlinkAt(dir_fd, path, buf);
}
