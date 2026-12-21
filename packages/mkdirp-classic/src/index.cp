// Source: npm/mkdirp-classic@0.5.3 (https://github.com/mafintosh/mkdirp-classic, MIT) | Upstream LOC: 98 -> CP LOC: 101 (103.1%)
const std = @import("std");
import { PosixPath, isAbsolutePosix, resolvePosix } from "cap:path";
import { exists, isDirectory } from "cap:fs";

pub const DEFAULT_MODE: u32 = 0o777;

pub const Options = struct {
    mode: u32? = null,
};

pub const MkdirpError = error{
    AccessDenied,
    NotDir,
    FileNotFound,
    NameTooLong,
    ReadOnlyFileSystem,
    OutOfMemory,
    Unexpected,
};

pub const Callback = *const fn (?MkdirpError, ?[]u8) void;

fn mapErrno(err_code: i32): MkdirpError {
    if (err_code == @intFromEnum(std.c.E.ACCES) or err_code == @intFromEnum(std.c.E.PERM)) return MkdirpError.AccessDenied;
    if (err_code == @intFromEnum(std.c.E.NOTDIR) or err_code == @intFromEnum(std.c.E.EXIST)) return MkdirpError.NotDir;
    if (err_code == @intFromEnum(std.c.E.NOENT)) return MkdirpError.FileNotFound;
    if (err_code == @intFromEnum(std.c.E.NAMETOOLONG)) return MkdirpError.NameTooLong;
    if (err_code == @intFromEnum(std.c.E.ROFS)) return MkdirpError.ReadOnlyFileSystem;
    return MkdirpError.Unexpected;
}

fn resolvePath(alloc: std.mem.Allocator, p: []const u8): MkdirpError![]u8 {
    let out_buf: [std.fs.max_path_bytes]u8 = undefined;
    if (isAbsolutePosix(p)) {
        const parts: [1][]const u8 = .{p};
        const res = resolvePosix(&parts, &out_buf);
        return unsafe { alloc.dupe(u8, res) } catch return MkdirpError.OutOfMemory;
    }
    let cwd_buf: [std.fs.max_path_bytes]u8 = undefined;
    * = std.c.getcwd(&cwd_buf, cwd_buf.len) orelse return MkdirpError.Unexpected;
    const cwd = std.mem.sliceTo(&cwd_buf, 0);
    const parts: [2][]const u8 = .{ cwd, p };
    const res = resolvePosix(&parts, &out_buf);
    return unsafe { alloc.dupe(u8, res) } catch return MkdirpError.OutOfMemory;
}

fn syncInternal(alloc: std.mem.Allocator, p: []const u8, mode: u32, made_in: ([]u8)?): MkdirpError!([]u8)? {
    let made = made_in;
    const resolved = try resolvePath(alloc, p);
    defer { unsafe { alloc.free(resolved); } }

    if (resolved.len >= std.fs.max_path_bytes) return MkdirpError.NameTooLong;
    let zbuf: [std.fs.max_path_bytes + 1]u8 = undefined;
    @memcpy(zbuf[0..resolved.len], resolved);
    zbuf[resolved.len] = 0;
    const zptr: [*:0]const u8 = zbuf[0..resolved.len :0].ptr;

    if (std.c.mkdir(zptr, @intCast(mode)) == 0) {
        if (made == null) {
            made = unsafe { alloc.dupe(u8, resolved) } catch return MkdirpError.OutOfMemory;
        }
        return made;
    }

    const err_code = std.c._errno().*;
    if (err_code == @intFromEnum(std.c.E.NOENT)) {
        const parent = PosixPath.dirname(resolved);
        if (std.mem.eql(u8, parent, resolved)) return MkdirpError.FileNotFound;
        made = syncInternal(alloc, parent, mode, made) catch |e| return e;
        return syncInternal(alloc, resolved, mode, made) catch |e| return e;
    }

    if (exists(resolved) and isDirectory(resolved)) return made;
    return mapErrno(err_code);
}

/// Synchronously creates directory `p` and any missing parent directories.
/// Returns the first created directory path (caller owns), or `null` if it already existed.
pub fn sync(alloc: std.mem.Allocator, p: []const u8, opts: Options): MkdirpError!([]u8)? {
    const mode = opts.mode ?? DEFAULT_MODE;
    return syncInternal(alloc, p, mode, null);
}

/// Callback-style wrapper matching `mkdirP(p, opts, cb)` in npm `mkdirp-classic`.
pub fn mkdirP(alloc: std.mem.Allocator, p: []const u8, opts: Options, cb: Callback?) {
    const made = sync(alloc, p, opts) catch |e| {
        if (f := cb) f(e, null);
        return;
    };
    if (f := cb) {
        f(null, made);
    } else if (m := made) {
        unsafe { alloc.free(m); }
    }
}

pub fn mkdirp(alloc: std.mem.Allocator, p: []const u8, opts: Options, cb: Callback?) {
    mkdirP(alloc, p, opts, cb);
}
