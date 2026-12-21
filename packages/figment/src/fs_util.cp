// Direct POSIX/libc file & directory helpers for Figment (`Data` and `Jail`),
// compatible with Zig 0.17 without relying on deprecated `std.posix` wrappers.

const std = @import("std");

import { OwnedBytes } from "cap:col";

let g_tempdir_counter: u64 = 1;

fn toNullTerminated(path: []const u8, buf: *[4096]u8): ([*:0]const u8)? {
    if (path.len >= 4096) return null;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    return unsafe { @ptrCast(buf) };
}

/// Returns `true` if `path` exists as a directory.
pub fn fsIsDir(path: []const u8): bool {
    let buf: [4096]u8 = undefined;
    const pz = toNullTerminated(path, *buf) orelse return false;
    const d = std.c.opendir(pz);
    if (d != null) {
        * = std.c.closedir(d.?);
        return true;
    }
    return false;
}

/// Returns `true` if `path` exists (file or directory).
pub fn fsExists(path: []const u8): bool {
    if (fsIsDir(path)) return true;
    let buf: [4096]u8 = undefined;
    const pz = toNullTerminated(path, *buf) orelse return false;
    const fd = std.c.open(pz, .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd >= 0) {
        * = std.c.close(fd);
        return true;
    }
    return false;
}

/// Creates a directory (and any missing parent directories) at `path`.
pub fn fsMakeDirAll(path: []const u8) {
    if (path.len == 0 || path.len >= 4096) return;
    let buf: [4096]u8 = undefined;
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        buf[i] = path[i];
        if (path[i] == '/' && i > 0) {
            buf[i] = 0;
            const pz: [*:0]const u8 = unsafe { @ptrCast(&buf) };
            * = std.c.mkdir(pz, @as(std.c.mode_t, 0o755));
            buf[i] = '/';
        }
    }
    buf[path.len] = 0;
    const full_z: [*:0]const u8 = unsafe { @ptrCast(&buf) };
    * = std.c.mkdir(full_z, @as(std.c.mode_t, 0o755));
}

/// Writes `content` to `path` (creating or truncating the file).
pub fn fsWriteFile(path: []const u8, content: []const u8): bool {
    let buf: [4096]u8 = undefined;
    const pz = toNullTerminated(path, *buf) orelse return false;
    const fd = std.c.open(
        pz,
        .{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true },
        @as(std.c.mode_t, 0o644),
    );
    if (fd < 0) return false;
    defer * = std.c.close(fd);

    let written: usize = 0;
    while (written < content.len) {
        const rc = std.c.write(fd, content[written..content.len].ptr, content.len - written);
        if (rc <= 0) return false;
        written += rc as usize;
    }
    return true;
}

/// Reads the entire file at `path` into an allocated byte slice, or returns `null` if unreadable.
pub fn fsReadFileAlloc(alloc: std.mem.Allocator, path: []const u8): ([]u8)?! {
    let buf: [4096]u8 = undefined;
    const pz = toNullTerminated(path, *buf) orelse return null;
    const fd = std.c.open(pz, .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return null;
    defer * = std.c.close(fd);

    let out = OwnedBytes.init(alloc);

    let chunk: [4096]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &chunk, chunk.len);
        if (n < 0) {
            out.deinit();
            return null;
        }
        if (n == 0) break;
        out.appendSlice(chunk[0..(n as usize)])?;
    }
    return out.toOwnedSlice()?;
}

/// Removes a regular file at `path`.
pub fn fsRemoveFile(path: []const u8) {
    let buf: [4096]u8 = undefined;
    const pz = toNullTerminated(path, *buf) orelse return;
    * = std.c.unlink(pz);
}

/// Removes an empty directory at `path`.
pub fn fsRemoveDir(path: []const u8) {
    let buf: [4096]u8 = undefined;
    const pz = toNullTerminated(path, *buf) orelse return;
    * = std.c.rmdir(pz);
}

/// Recursively removes a directory and its contents.
pub fn fsRemoveTree(alloc: std.mem.Allocator, path: []const u8) {
    let buf: [4096]u8 = undefined;
    const pz = toNullTerminated(path, *buf) orelse return;
    const d = std.c.opendir(pz);
    if (d == null) {
        fsRemoveFile(path);
        return;
    }
    while (entry := std.c.readdir(d.?)) {
        const name_ptr: [*:0]const u8 = unsafe { @ptrCast(&entry.name) };
        const name = std.mem.span(name_ptr);
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
        const child = std.fmt.allocPrint(alloc, "{s}/{s}", .{ path, name }) catch continue;
        defer { unsafe { alloc.free(child); } }
        if (fsIsDir(child)) {
            fsRemoveTree(alloc, child);
        } else {
            fsRemoveFile(child);
        }
    }
    * = std.c.closedir(d.?);
    fsRemoveDir(path);
}

/// Creates a unique temporary directory under `/tmp/figment_jail_<pid>_<seq>`.
pub fn fsCreateTempDir(alloc: std.mem.Allocator): ([]u8)! {
    const seq: u64 = @atomicRmw(u64, &g_tempdir_counter, .Add, 1, .acq_rel);
    const pid = std.os.linux.getpid();
    const dir_path = std.fmt.allocPrint(alloc, "/tmp/figment_jail_{d}_{d}", .{ pid, seq })?;
    fsMakeDirAll(dir_path);
    return dir_path;
}
