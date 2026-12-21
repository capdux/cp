// Error types, SystemInfo, low-level /proc POSIX I/O, and parsing primitives.
// Port of crates.io/procfs@0.18.0 (lib.rs & procfs_core helpers).

const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");
import { isSpace, isDigit, hexVal } from "cap:ascii";
import { startsWithBytes, findByteInBytes } from "cap:bin";

pub error ProcError {
    PermissionDenied,
    NotFound,
    Incomplete,
    IoError,
    ParseError,
    InvalidFormat,
    NotSupported,
    OutOfMemory,
    InternalError,
}

/// System-level constants used when interpreting kernel tick counts and page counts.
pub struct SystemInfo {
    boot_time_secs: u64,
    ticks_per_second: u64,
    page_size: u64,
    is_little_endian: bool,

    pub static fn withValues(boot_secs: u64, tps: u64, pg_size: u64, little_endian: bool): SystemInfo {
        return SystemInfo { boot_time_secs: boot_secs, ticks_per_second: tps, page_size: pg_size, is_little_endian: little_endian };
    }

    pub static fn current(boot_secs: u64): SystemInfo {
        return SystemInfo { boot_time_secs: boot_secs, ticks_per_second: ticksPerSecond(), page_size: pageSize(), is_little_endian: isLittleEndian() };
    }
}

pub fn isLittleEndian(): bool { return builtin.cpu.arch.endian() == .little; }
pub fn pageSize(): u64 { return @intCast(std.heap.pageSize()); }
pub fn ticksPerSecond(): u64 { return 100; }
pub fn currentPid(): i32 { return if (builtin.os.tag == .windows) 0 else @intCast(std.c.getpid()); }

pub fn mapErrno(err_code: c_int): ProcError {
    if (err_code == @intFromEnum(std.c.E.NOENT) || err_code == @intFromEnum(std.c.E.SRCH)) return ProcError.NotFound;
    if (err_code == @intFromEnum(std.c.E.ACCES) || err_code == @intFromEnum(std.c.E.PERM)) return ProcError.PermissionDenied;
    return ProcError.IoError;
}

/// Opens a `/proc` file read-only with `O_CLOEXEC`, returning its raw fd.
pub fn openProcReadonlyFd(path: []const u8): !c_int {
    if (builtin.os.tag == .windows) return ProcError.NotSupported;
    if (path.len == 0 || path.len >= 512) return ProcError.InvalidFormat;
    let zbuf: [513]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const fd = std.c.open(zbuf[0..path.len :0].ptr, std.c.O { .ACCMODE = .RDONLY, .CLOEXEC = true }, @as(std.c.mode_t, 0));
    if (fd < 0) return mapErrno(std.c._errno().*);
    return fd;
}

pub fn procFileExists(path: []const u8): bool {
    const fd = openProcReadonlyFd(path) catch return false;
    * = std.c.close(fd);
    return true;
}

/// Reads up to `max_bytes` from a file path into an owned byte slice.
pub fn readProcFile(alloc: std.mem.Allocator, path: []const u8, max_bytes: usize): ![]u8 {
    const fd = try openProcReadonlyFd(path);
    defer * = std.c.close(fd);
    let out = OwnedBytes.init(alloc);
    let chunk: [4096]u8 = undefined;
    while (out.items.len < max_bytes) {
        const remaining = max_bytes - out.items.len;
        const to_read = if (remaining < chunk.len) remaining else chunk.len;
        const n = std.c.read(fd, &chunk, to_read);
        if (n < 0) return mapErrno(std.c._errno().*);
        if (n == 0) break;
        const got: usize = @intCast(n);
        try out.appendSlice(chunk[0..got]);
    }
    return try out.toOwnedSlice();
}

/// Writes `data` to a `/proc` control file path.
pub fn writeProcFile(path: []const u8, data: []const u8): !void {
    if (builtin.os.tag == .windows) return ProcError.NotSupported;
    if (path.len == 0 || path.len >= 512) return ProcError.InvalidFormat;
    let zbuf: [513]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const fd = std.c.open(zbuf[0..path.len :0].ptr, std.c.O { .ACCMODE = .WRONLY, .CLOEXEC = true }, @as(std.c.mode_t, 0));
    if (fd < 0) return mapErrno(std.c._errno().*);
    defer * = std.c.close(fd);
    let written: usize = 0;
    while (written < data.len) {
        const n = std.c.write(fd, data[written..data.len].ptr, data.len - written);
        if (n < 0) return mapErrno(std.c._errno().*);
        written += @as(usize, @intCast(n));
    }
}

/// Dereferences a symbolic link under `/proc`.
pub fn readProcLink(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    if (builtin.os.tag != .linux) return ProcError.NotSupported;
    if (path.len == 0 || path.len >= 512) return ProcError.InvalidFormat;
    let zbuf: [513]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    let link_buf: [4096]u8 = undefined;
    const rc = std.os.linux.readlinkat(std.os.linux.AT.FDCWD, zbuf[0..path.len :0].ptr, &link_buf, link_buf.len);
    const err = std.os.linux.errno(rc);
    if (err != .SUCCESS) {
        if (err == .NOENT || err == .SRCH) return ProcError.NotFound;
        if (err == .ACCES || err == .PERM) return ProcError.PermissionDenied;
        return ProcError.IoError;
    }
    return try unsafe { alloc.dupe(u8, link_buf[0..rc]) };
}

pub fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isSpace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

pub fn stripPrefix(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (!startsWithBytes(s, prefix)) return null;
    return s[prefix.len..s.len];
}

pub fn parseDecU64(s: []const u8): !u64 {
    const t = trimAscii(s);
    if (t.len == 0) return ProcError.ParseError;
    return std.fmt.parseInt(u64, t, 10) catch return ProcError.ParseError;
}

pub fn parseDecI64(s: []const u8): !i64 {
    const t = trimAscii(s);
    if (t.len == 0) return ProcError.ParseError;
    return std.fmt.parseInt(i64, t, 10) catch return ProcError.ParseError;
}

pub fn parseDecU32(s: []const u8): !u32 {
    const t = trimAscii(s);
    if (t.len == 0) return ProcError.ParseError;
    return std.fmt.parseInt(u32, t, 10) catch return ProcError.ParseError;
}

pub fn parseDecI32(s: []const u8): !i32 {
    const t = trimAscii(s);
    if (t.len == 0) return ProcError.ParseError;
    return std.fmt.parseInt(i32, t, 10) catch return ProcError.ParseError;
}

pub fn parseDecU16(s: []const u8): !u16 {
    const t = trimAscii(s);
    if (t.len == 0) return ProcError.ParseError;
    return std.fmt.parseInt(u16, t, 10) catch return ProcError.ParseError;
}

pub fn parseDecI16(s: []const u8): !i16 {
    const t = trimAscii(s);
    if (t.len == 0) return ProcError.ParseError;
    return std.fmt.parseInt(i16, t, 10) catch return ProcError.ParseError;
}

pub fn parseHexU64(s: []const u8): !u64 {
    let t = trimAscii(s);
    if (startsWithBytes(t, "0x") || startsWithBytes(t, "0X")) t = t[2..t.len];
    if (t.len == 0) return ProcError.ParseError;
    return std.fmt.parseInt(u64, t, 16) catch return ProcError.ParseError;
}

pub fn parseHexU32(s: []const u8): !u32 {
    const v = try parseHexU64(s);
    if (v > 0xFFFF_FFFF) return ProcError.ParseError;
    return @intCast(v);
}

pub fn parseHexU16(s: []const u8): !u16 {
    const v = try parseHexU64(s);
    if (v > 0xFFFF) return ProcError.ParseError;
    return @intCast(v);
}

pub fn parseHexU8(s: []const u8): !u8 {
    const v = try parseHexU64(s);
    if (v > 0xFF) return ProcError.ParseError;
    return @intCast(v);
}

pub fn parseFloat64(s: []const u8): !f64 {
    const t = trimAscii(s);
    if (t.len == 0) return ProcError.ParseError;
    return std.fmt.parseFloat(f64, t) catch return ProcError.ParseError;
}

pub fn parseFloat32(s: []const u8): !f32 {
    const t = trimAscii(s);
    if (t.len == 0) return ProcError.ParseError;
    return std.fmt.parseFloat(f32, t) catch return ProcError.ParseError;
}

pub fn readProcString(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    const raw = try readProcFile(alloc, path, 65536);
    defer { unsafe { alloc.free(raw); } }
    return try unsafe { alloc.dupe(u8, trimAscii(raw)) };
}

pub fn readProcU64(alloc: std.mem.Allocator, path: []const u8): !u64 {
    const raw = try readProcFile(alloc, path, 256);
    defer { unsafe { alloc.free(raw); } }
    return try parseDecU64(raw);
}

pub fn readProcI32(alloc: std.mem.Allocator, path: []const u8): !i32 {
    const raw = try readProcFile(alloc, path, 256);
    defer { unsafe { alloc.free(raw); } }
    return try parseDecI32(raw);
}

pub fn readProcU32(alloc: std.mem.Allocator, path: []const u8): !u32 {
    const raw = try readProcFile(alloc, path, 256);
    defer { unsafe { alloc.free(raw); } }
    return try parseDecU32(raw);
}

pub fn readProcU16(alloc: std.mem.Allocator, path: []const u8): !u16 {
    const raw = try readProcFile(alloc, path, 256);
    defer { unsafe { alloc.free(raw); } }
    return try parseDecU16(raw);
}

pub fn readProcI16(alloc: std.mem.Allocator, path: []const u8): !i16 {
    const raw = try readProcFile(alloc, path, 256);
    defer { unsafe { alloc.free(raw); } }
    return try parseDecI16(raw);
}

pub fn hexToBytes(alloc: std.mem.Allocator, hex: []const u8): ![]u8 {
    const s = trimAscii(hex);
    if ((s.len % 2) != 0) return ProcError.ParseError;
    let out = try unsafe { alloc.alloc(u8, s.len / 2) };
    errdefer { unsafe { alloc.free(out); } }
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        const hi = hexVal(s[i * 2]) ?? return ProcError.ParseError;
        const lo = hexVal(s[i * 2 + 1]) ?? return ProcError.ParseError;
        out[i] = (hi << 4) | lo;
    }
    return out;
}

pub fn nextToken(s: []const u8, cursor: *usize): ([]const u8)? {
    let i = cursor.*;
    while (i < s.len && isSpace(s[i])) : (i += 1) {}
    if (i >= s.len) { cursor.* = i; return null; }
    const start = i;
    while (i < s.len && !isSpace(s[i])) : (i += 1) {}
    cursor.* = i;
    return s[start..i];
}

pub fn nextLine(s: []const u8, cursor: *usize): ([]const u8)? {
    const start = cursor.*;
    if (start >= s.len) return null;
    if (nl := findByteInBytes(s, '\n', start)) {
        cursor.* = nl + 1;
        return s[start..(if (nl > start && s[nl - 1] == '\r') nl - 1 else nl)];
    }
    cursor.* = s.len;
    return s[start..(if (s.len > start && s[s.len - 1] == '\r') s.len - 1 else s.len)];
}

pub fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    for (i of 0..s.len) { if (!isDigit(s[i])) return false; }
    return true;
}
