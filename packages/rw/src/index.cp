// Source: npm/rw@1.3.3 (https://github.com/mbostock/rw, BSD-3-Clause) | Upstream LOC: 155 -> CP LOC: 156 (100.6%)
const std = @import("std");
import { exists, isDirectory } from "cap:fs";

pub const BUFFER_SIZE: usize = 1 << 16;

pub enum Encoding {
    Raw,
    Utf8,
    Ascii,
    Latin1,
}

pub const ReadOptions = struct {
    encoding: Encoding = .Raw,
    flag: []const u8 = "r",
};

pub const WriteOptions = struct {
    encoding: Encoding = .Raw,
    flag: []const u8 = "w",
};

pub const RwError = error{
    FileNotFound,
    AccessDenied,
    IsDir,
    NameTooLong,
    IoError,
    OutOfMemory,
};

pub const ReadCallback = *const fn (?RwError, ?[]u8) void;
pub const WriteCallback = *const fn (?RwError) void;

pub struct Decoder {
    buf: std.ArrayList(u8),
    encoding: Encoding,

    pub static fn init(encoding: Encoding): Decoder {
        return Decoder{ buf: std.ArrayList(u8).empty, encoding: encoding };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, chunk: []const u8): RwError!void {
        _.buf.appendSlice(alloc, chunk) catch return RwError.OutOfMemory;
    }

    pub fn value(*_, alloc: std.mem.Allocator): RwError![]u8 {
        return _.buf.toOwnedSlice(alloc) catch return RwError.OutOfMemory;
    }
}

pub fn encode(alloc: std.mem.Allocator, data: []const u8, opts: WriteOptions): RwError![]u8 {
    * = opts;
    return unsafe { alloc.dupe(u8, data) } catch return RwError.OutOfMemory;
}

fn mapErrno(err_code: i32): RwError {
    if (err_code == @intFromEnum(std.c.E.NOENT)) return RwError.FileNotFound;
    if (err_code == @intFromEnum(std.c.E.ACCES) or err_code == @intFromEnum(std.c.E.PERM)) return RwError.AccessDenied;
    if (err_code == @intFromEnum(std.c.E.ISDIR)) return RwError.IsDir;
    if (err_code == @intFromEnum(std.c.E.NAMETOOLONG)) return RwError.NameTooLong;
    return RwError.IoError;
}

fn openFlagsForWrite(flag: []const u8): std.c.O {
    if (std.mem.eql(u8, flag, "a")) {
        return std.c.O{ .ACCMODE = .WRONLY, .CREAT = true, .APPEND = true };
    }
    if (std.mem.eql(u8, flag, "wx")) {
        return std.c.O{ .ACCMODE = .WRONLY, .CREAT = true, .EXCL = true };
    }
    return std.c.O{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true };
}

fn readFromFd(alloc: std.mem.Allocator, fd: i32, encoding: Encoding): RwError![]u8 {
    let decoder = Decoder.init(encoding);
    defer decoder.deinit(alloc);
    let chunk_buf: [BUFFER_SIZE]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &chunk_buf, chunk_buf.len);
        if (n < 0) {
            const err_code = std.c._errno().*;
            if (err_code == @intFromEnum(std.c.E.INTR)) continue;
            return mapErrno(err_code);
        }
        if (n == 0) break;
        const count: usize = @intCast(n);
        try decoder.push(alloc, chunk_buf[0..count]);
    }
    return decoder.value(alloc);
}

fn writeToFd(fd: i32, data: []const u8): RwError!void {
    let written: usize = 0;
    while (written < data.len) {
        const rem = data[written..];
        const n = std.c.write(fd, rem.ptr, rem.len);
        if (n < 0) {
            const err_code = std.c._errno().*;
            if (err_code == @intFromEnum(std.c.E.INTR)) continue;
            if (err_code == @intFromEnum(std.c.E.PIPE)) break; // ignore broken pipe, e.g. | head
            return mapErrno(err_code);
        }
        written += @as(usize, @intCast(n));
    }
}

pub fn readFileSync(alloc: std.mem.Allocator, filename: []const u8, opts: ReadOptions): RwError![]u8 {
    if (std.mem.eql(u8, filename, "/dev/stdin")) {
        return readFromFd(alloc, std.posix.STDIN_FILENO, opts.encoding);
    }
    if (exists(filename) and isDirectory(filename)) return RwError.IsDir;
    if (filename.len >= std.fs.max_path_bytes) return RwError.NameTooLong;
    let zbuf: [std.fs.max_path_bytes + 1]u8 = undefined;
    @memcpy(zbuf[0..filename.len], filename);
    zbuf[filename.len] = 0;
    const fd = std.c.open(zbuf[0..filename.len :0].ptr, std.c.O{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return mapErrno(std.c._errno().*);
    defer { * = std.c.close(fd); }
    return readFromFd(alloc, fd, opts.encoding);
}

pub fn writeFileSync(filename: []const u8, data: []const u8, opts: WriteOptions): RwError!void {
    if (std.mem.eql(u8, filename, "/dev/stdout")) return writeToFd(std.posix.STDOUT_FILENO, data);
    if (std.mem.eql(u8, filename, "/dev/stderr")) return writeToFd(std.posix.STDERR_FILENO, data);
    if (filename.len >= std.fs.max_path_bytes) return RwError.NameTooLong;
    let zbuf: [std.fs.max_path_bytes + 1]u8 = undefined;
    @memcpy(zbuf[0..filename.len], filename);
    zbuf[filename.len] = 0;
    const fd = std.c.open(zbuf[0..filename.len :0].ptr, openFlagsForWrite(opts.flag), @as(std.c.mode_t, 0o666));
    if (fd < 0) return mapErrno(std.c._errno().*);
    defer { * = std.c.close(fd); }
    return writeToFd(fd, data);
}

pub fn readFile(alloc: std.mem.Allocator, filename: []const u8, opts: ReadOptions, cb: ReadCallback?) {
    const data = readFileSync(alloc, filename, opts) catch |e| { if (f := cb) f(e, null); return; };
    if (f := cb) f(null, data) else unsafe { alloc.free(data); }
}

pub fn writeFile(filename: []const u8, data: []const u8, opts: WriteOptions, cb: WriteCallback?) {
    writeFileSync(filename, data, opts) catch |e| { if (f := cb) f(e); return; };
    if (f := cb) f(null);
}

pub fn resolveDashRead(path: []const u8): []const u8 { return if (std.mem.eql(u8, path, "-")) "/dev/stdin" else path; }
pub fn resolveDashWrite(path: []const u8): []const u8 { return if (std.mem.eql(u8, path, "-")) "/dev/stdout" else path; }
pub fn dashReadFileSync(alloc: std.mem.Allocator, path: []const u8, opts: ReadOptions): RwError![]u8 { return readFileSync(alloc, resolveDashRead(path), opts); }
pub fn dashWriteFileSync(path: []const u8, data: []const u8, opts: WriteOptions): RwError!void { return writeFileSync(resolveDashWrite(path), data, opts); }
pub fn dashReadFile(alloc: std.mem.Allocator, path: []const u8, opts: ReadOptions, cb: ReadCallback?) { readFile(alloc, resolveDashRead(path), opts, cb); }
pub fn dashWriteFile(path: []const u8, data: []const u8, opts: WriteOptions, cb: WriteCallback?) { writeFile(resolveDashWrite(path), data, opts, cb); }
