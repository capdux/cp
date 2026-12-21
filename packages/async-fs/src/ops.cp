// async-fs/src/ops.cp — Top-level async-fs operations (canonicalize, copy, read, write, links, walk)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import {
    stat as sysStat,
    lstat as sysLstat,
    mkdir as sysMkdir,
    mkdirAll as sysMkdirAll,
    rmdir as sysRmdir,
    rmdirRecursive as sysRmdirRecursive,
    unlink as sysUnlink,
    rename as sysRename,
    symlink as sysSymlink,
    readlink as sysReadlink,
    link as sysLink,
    chmod as sysChmod,
    exists as sysExists,
    getcwd as sysGetcwd,
    readFile as sysReadFile,
    writeFile as sysWriteFile,
} from "cap:sys";
import { AsyncFsError, Metadata, Permissions } from "./metadata.cp";
import { File } from "./file.cp";
import { DirEntry, ReadDir, readDir } from "./dir.cp";

/// Returns the canonical, absolute form of a path with all intermediate components normalized
/// and symbolic links resolved (`async_fs::canonicalize`).
pub fn canonicalize(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    if (path.len == 0) return AsyncFsError.InvalidInput;
    // Ensure target exists
    * = try sysStat(path);

    let abs_path: []u8 = undefined;
    if (path[0] == '/') {
        abs_path = try unsafe { alloc.dupe(u8, path) };
    } else {
        let cwd_buf: [4096]u8 = undefined;
        const cwd = try sysGetcwd(&cwd_buf);
        abs_path = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ cwd, path });
    }
    defer { unsafe { alloc.free(abs_path); } }

    // Resolve symlinks iteratively up to 40 hops (POSIX SYMLOOP_MAX)
    let current = try normalizeLexical(alloc, abs_path);
    errdefer { unsafe { alloc.free(current); } }

    let hops: usize = 0;
    while (hops < 40) {
        const st = try sysLstat(current);
        if (!Metadata.fromStat(st).isSymlink()) {
            return current;
        }
        let link_buf: [4096]u8 = undefined;
        const target = try sysReadlink(current, &link_buf);
        let next_raw: []u8 = undefined;
        if (target.len > 0 && target[0] == '/') {
            next_raw = try unsafe { alloc.dupe(u8, target) };
        } else {
            const parent_end = std.mem.lastIndexOfScalar(u8, current, '/') orelse 0;
            const parent = if (parent_end == 0) "/" else current[0..parent_end];
            next_raw = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ parent, target });
        }
        defer { unsafe { alloc.free(next_raw); } }
        const normalized = try normalizeLexical(alloc, next_raw);
        unsafe { alloc.free(current); }
        current = normalized;
        hops += 1;
    }
    return AsyncFsError.SymlinkLoop;
}

fn normalizeLexical(alloc: std.mem.Allocator, abs_path: []const u8): ![]u8 {
    let segs = ManagedVec<[]const u8>.init(alloc);

    let it = std.mem.splitScalar(u8, abs_path, '/');
    while (seg := it.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (segs.items.len > 0) {
                * = segs.pop();
            }
            continue;
        }
        try segs.push(seg);
    }
    if (segs.items.len == 0) return unsafe { alloc.dupe(u8, "/") };
    let out = OwnedBytes.init(alloc);
    for (seg of segs.items) {
        try out.appendByte('/');
        try out.appendSlice(seg);
    }
    return out.toOwnedSlice();
}

/// Copies the contents and permissions of `src` to `dst`, returning total bytes copied (`async_fs::copy`).
pub fn copy(src: []const u8, dst: []const u8): !u64 {
    let in_file = try File.open(src);
    defer in_file.close();
    const src_meta = try in_file.metadata();
    let out_file = try File.create(dst);
    defer out_file.close();

    let buf: [16384]u8 = undefined;
    let total: u64 = 0;
    while (true) {
        const n = try in_file.read(&buf);
        if (n == 0) break;
        try out_file.writeAll(buf[0..n]);
        total += @as(u64, @intCast(n));
    }
    out_file.setPermissions(src_meta.permissions()) catch {};
    return total;
}

/// Creates a new, empty directory at `path` (`async_fs::create_dir`).
pub fn createDir(path: []const u8): !void {
    return sysMkdir(path, 0o777);
}

/// Recursively creates a directory and all of its missing parent components (`async_fs::create_dir_all`).
pub fn createDirAll(path: []const u8): !void {
    return sysMkdirAll(path, 0o777);
}

/// Creates a new hard link `dst` pointing to `src` (`async_fs::hard_link`).
pub fn hardLink(src: []const u8, dst: []const u8): !void {
    return sysLink(src, dst);
}

/// Reads metadata for `path`, traversing symbolic links (`async_fs::metadata`).
pub fn metadata(path: []const u8): !Metadata {
    const st = try sysStat(path);
    return Metadata.fromStat(st);
}

/// Reads metadata for `path` without traversing symbolic links (`async_fs::symlink_metadata`).
pub fn symlinkMetadata(path: []const u8): !Metadata {
    const st = try sysLstat(path);
    return Metadata.fromStat(st);
}

/// Reads the entire contents of a file into a byte vector (`async_fs::read`).
pub fn read(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    return sysReadFile(alloc, path);
}

/// Reads the entire contents of a file into a UTF-8 validated string (`async_fs::read_to_string`).
pub fn readToString(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    const bytes = try sysReadFile(alloc, path);
    errdefer { unsafe { alloc.free(bytes); } }
    if (!std.unicode.utf8ValidateSlice(bytes)) {
        return AsyncFsError.InvalidUtf8;
    }
    return bytes;
}

/// Reads a symbolic link, returning the target path (`async_fs::read_link`).
pub fn readLink(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    let buf: [4096]u8 = undefined;
    const target = try sysReadlink(path, &buf);
    return unsafe { alloc.dupe(u8, target) };
}

/// Removes an existing, empty directory (`async_fs::remove_dir`).
pub fn removeDir(path: []const u8): !void {
    return sysRmdir(path);
}

/// Removes a directory and all of its contents recursively (`async_fs::remove_dir_all`).
pub fn removeDirAll(path: []const u8): !void {
    return sysRmdirRecursive(path);
}

/// Removes a file from the filesystem (`async_fs::remove_file`).
pub fn removeFile(path: []const u8): !void {
    return sysUnlink(path);
}

/// Renames a file or directory from `src` to `dst` (`async_fs::rename`).
pub fn rename(src: []const u8, dst: []const u8): !void {
    return sysRename(src, dst);
}

/// Changes the permissions found on a file or a directory (`async_fs::set_permissions`).
pub fn setPermissions(path: []const u8, perm: Permissions): !void {
    return sysChmod(path, perm.mode());
}

/// Writes `contents` as the entire contents of a file (`async_fs::write`).
pub fn write(path: []const u8, contents: []const u8): !void {
    return sysWriteFile(path, contents, 0o666);
}

/// Creates a new symbolic link `dst` pointing to `src` (`async_fs::unix::symlink`).
pub fn unixSymlink(src: []const u8, dst: []const u8): !void {
    return sysSymlink(src, dst);
}

/// Returns `true` if the path exists on the filesystem.
pub fn exists(path: []const u8): bool {
    return sysExists(path);
}

/// Recursively copies a directory tree from `src_dir` to `dst_dir`, returning total files copied.
pub fn copyDirAll(alloc: std.mem.Allocator, src_dir: []const u8, dst_dir: []const u8): !usize {
    try createDirAll(dst_dir);
    let rd = try readDir(alloc, src_dir);
    defer rd.close(alloc);

    let copied_files: usize = 0;
    while (entry_opt := try rd.next(alloc)) {
        let entry = entry_opt;
        defer entry.deinit(alloc);
        const target = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ dst_dir, entry.fileName() });
        defer { unsafe { alloc.free(target); } }
        if (entry.fileType().isDir()) {
            copied_files += try copyDirAll(alloc, entry.path(), target);
        } else if (entry.fileType().isSymlink()) {
            const link_tgt = try readLink(alloc, entry.path());
            defer { unsafe { alloc.free(link_tgt); } }
            try unixSymlink(link_tgt, target);
            copied_files += 1;
        } else {
            * = try copy(entry.path(), target);
            copied_files += 1;
        }
    }
    return copied_files;
}

/// Recursively collects all file and directory paths under `root_dir`.
pub fn walkDir(alloc: std.mem.Allocator, root_dir: []const u8): ![][]u8 {
    let results = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        for (p of results.items) unsafe { alloc.free(p); }
        results.deinit(alloc);
    }
    try walkDirRec(alloc, root_dir, &results);
    return results.toOwnedSlice(alloc);
}

fn walkDirRec(
    alloc: std.mem.Allocator,
    dir_path: []const u8,
    results: *std.ArrayListUnmanaged([]u8),
): !void {
    let rd = try readDir(alloc, dir_path);
    defer rd.close(alloc);
    while (entry_opt := try rd.next(alloc)) {
        let entry = entry_opt;
        defer entry.deinit(alloc);
        try results.append(alloc, try unsafe { alloc.dupe(u8, entry.path()) });
        if (entry.fileType().isDir()) {
            try walkDirRec(alloc, entry.path(), results);
        }
    }
}
