// Real POSIX/Linux filesystem I/O helpers for packing and unpacking TAR archives on disk.
const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");
import { sanitizeArchivePath, validateLinkTarget } from "./fs.cp";
import { Archive } from "./archive.cp";
import { Builder } from "./builder.cp";
import { joinDestPath, DirMtimeQueue } from "./disk_unpack.cp";

fn isLinuxErr(rc: usize): bool {
    const s: isize = @bitCast(rc);
    return s < 0 and s >= -4095;
}

fn linuxErrno(rc: usize): i32 {
    const s: isize = @bitCast(rc);
    return @intCast(-s);
}

fn toNullTerminated(path: []const u8, buf: *[4096]u8): ![:0]const u8 {
    if (path.len >= buf.len) return error.PathTooLong;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    return buf[0..path.len :0];
}

/// Creates a directory and all missing parent directories (ignoring `EEXIST`).
pub fn mkdirAll(path: []const u8, mode: u32): !void {
    if (comptime builtin.os.tag != .linux) return error.IoError;
    if (path.len == 0) return;

    let buf: [4096]u8 = undefined;
    let i: usize = 1;
    while (i <= path.len) {
        if (i == path.len or path[i] == '/') {
            const sub = path[0..i];
            if (sub.len > 0) {
                const z = toNullTerminated(sub, &buf)?;
                const rc = std.os.linux.mkdirat(std.os.linux.AT.FDCWD, z.ptr, mode);
                if (isLinuxErr(rc)) {
                    const eno = linuxErrno(rc);
                    if (eno != 17) return error.IoError; // 17 = EEXIST
                }
            }
        }
        i += 1;
    }
}

/// Writes `content` to `path` on disk, creating or truncating the file with POSIX `mode`.
pub fn writeFileBytes(path: []const u8, content: []const u8, mode: u32): !void {
    if (comptime builtin.os.tag != .linux) return error.IoError;
    let buf: [4096]u8 = undefined;
    const z = toNullTerminated(path, &buf)?;

    let flags: std.os.linux.O = std.mem.zeroes(std.os.linux.O);
    flags.ACCMODE = .WRONLY;
    flags.CREAT = true;
    flags.TRUNC = true;
    flags.CLOEXEC = true;

    const fd_rc = std.os.linux.openat(std.os.linux.AT.FDCWD, z.ptr, flags, mode);
    if (isLinuxErr(fd_rc)) return error.IoError;
    const fd: i32 = @intCast(@as(isize, @bitCast(fd_rc)));
    defer {
        * = std.os.linux.close(fd);
    }

    let written: usize = 0;
    while (written < content.len) {
        const w_rc = std.os.linux.write(fd, content.ptr + written, content.len - written);
        if (isLinuxErr(w_rc)) return error.IoError;
        if (w_rc == 0) return error.IoError;
        written += w_rc;
    }
}

/// Reads an entire regular file from `path` into an allocated byte buffer.
pub fn readFileBytes(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    if (comptime builtin.os.tag != .linux) return error.IoError;
    let buf: [4096]u8 = undefined;
    const z = toNullTerminated(path, &buf)?;

    let flags: std.os.linux.O = std.mem.zeroes(std.os.linux.O);
    flags.ACCMODE = .RDONLY;
    flags.CLOEXEC = true;

    const fd_rc = std.os.linux.openat(std.os.linux.AT.FDCWD, z.ptr, flags, 0);
    if (isLinuxErr(fd_rc)) return error.IoError;
    const fd: i32 = @intCast(@as(isize, @bitCast(fd_rc)));
    defer {
        * = std.os.linux.close(fd);
    }

    let out = OwnedBytes.init(allocator);
    let chunk: [4096]u8 = undefined;
    while (true) {
        const n_rc = std.os.linux.read(fd, &chunk, chunk.len);
        if (isLinuxErr(n_rc)) return error.IoError;
        if (n_rc == 0) break;
        out.appendSlice(chunk[0..n_rc])?;
    }
    return out.toOwnedSlice();
}

/// Appends an on-disk file at `disk_path` into `builder` under archive entry name `archive_path`.
pub fn appendDiskFile(
    builder: *Builder,
    disk_path: []const u8,
    archive_path: []const u8,
): !void {
    const data = readFileBytes(builder.allocator, disk_path)?;
    defer { unsafe { builder.allocator.free(data); } }
    return builder.appendFile(archive_path, data);
}

/// Safely unpacks all regular files and directories of `archive` into `dest_dir` on disk,
/// enforcing full path-traversal and symlink-escape validation.
pub fn unpackArchiveToDir(
    allocator: std.mem.Allocator,
    archive: *const Archive,
    dest_dir: []const u8,
): !usize {
    mkdirAll(dest_dir, 0o755)?;
    let dir_mtimes = DirMtimeQueue.init(allocator);
    defer dir_mtimes.deinit();

    let it = archive.entries();
    defer it.deinit();
    let extracted: usize = 0;

    while (entry_opt := it.next()?) {
        let entry = entry_opt;
        defer entry.deinit();

        const clean = sanitizeArchivePath(allocator, entry.path())?;
        defer { unsafe { allocator.free(clean); } }
        if (clean.len == 0) continue;

        const full_path = joinDestPath(allocator, dest_dir, clean)?;
        defer { unsafe { allocator.free(full_path); } }

        const et = entry.entryType();
        if (et.isDir()) {
            mkdirAll(full_path, 0o755)?;
            dir_mtimes.push(full_path, entry.mtime())?;
            extracted += 1;
        } else if (et.isFile() or et.isContiguous()) {
            if (slash := std.mem.lastIndexOfScalar(u8, full_path, '/')) {
                mkdirAll(full_path[0..slash], 0o755)?;
            }
            const perm: u32 = if (archive.options.preserve_permissions)
                (entry.header().mode() catch 0o644) & 0o0777
            else
                0o644;
            writeFileBytes(full_path, entry.data(), perm)?;
            extracted += 1;
        } else if (et.isSymlink() or et.isHardLink()) {
            const target = entry.linkName() orelse return error.InvalidHeader;
            validateLinkTarget(clean, target, archive.options.allow_external_symlinks)?;
            extracted += 1;
        }
    }

    return extracted;
}
