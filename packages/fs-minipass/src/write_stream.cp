// WriteStream and WriteStreamSync implementation for fs-minipass
import { strEq } from "cap:ascii";
import { FsStreamError, toPathZ, mapLinuxErrno } from "./read_stream.cp";
const std = @import("std");

pub struct WriteStreamOptions {
    pub fd: i32? = null,
    pub mode: u32 = 0o666,
    pub start: u64? = null,
    pub auto_close: bool = true,
    pub flags: ([]const u8)? = null,
    pub on_open: (*const fn (i32))? = null,
    pub on_drain: (*const fn ())? = null,
    pub on_finish: (*const fn ())? = null,
    pub on_close: (*const fn ())? = null,
    pub on_error: (*const fn (FsStreamError))? = null,
}

pub fn parseOpenFlags(flag_str: []const u8): FsStreamError!std.os.linux.O {
    if (strEq(flag_str, "r")) return std.os.linux.O{ .ACCMODE = .RDONLY };
    if (strEq(flag_str, "r+")) return std.os.linux.O{ .ACCMODE = .RDWR };
    if (strEq(flag_str, "w")) return std.os.linux.O{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true };
    if (strEq(flag_str, "w+")) return std.os.linux.O{ .ACCMODE = .RDWR, .CREAT = true, .TRUNC = true };
    if (strEq(flag_str, "wx")) return std.os.linux.O{ .ACCMODE = .WRONLY, .CREAT = true, .EXCL = true };
    if (strEq(flag_str, "wx+")) return std.os.linux.O{ .ACCMODE = .RDWR, .CREAT = true, .EXCL = true };
    if (strEq(flag_str, "a")) return std.os.linux.O{ .ACCMODE = .WRONLY, .CREAT = true, .APPEND = true };
    if (strEq(flag_str, "a+")) return std.os.linux.O{ .ACCMODE = .RDWR, .CREAT = true, .APPEND = true };
    if (strEq(flag_str, "ax")) return std.os.linux.O{ .ACCMODE = .WRONLY, .CREAT = true, .APPEND = true, .EXCL = true };
    return FsStreamError.InvalidFlags;
}

pub struct WriteStream {
    pub alloc: std.mem.Allocator,
    pub path: []u8,
    pub readable: bool,
    pub writable: bool,
    pub fd: i32?,
    pub mode: u32,
    pub pos: u64?,
    pub auto_close: bool,
    pub default_flag: bool,
    pub flags: []const u8,
    pub writing: bool,
    pub ended: bool,
    pub finished: bool,
    pub closed: bool,
    pub errored: bool,
    pub need_drain: bool,
    pub bytes_written: usize,
    pub queue: std.ArrayListUnmanaged([]u8),
    pub on_open: (*const fn (i32))?,
    pub on_drain: (*const fn ())?,
    pub on_finish: (*const fn ())?,
    pub on_close: (*const fn ())?,
    pub on_error: (*const fn (FsStreamError))?,

    pub static fn init(alloc: std.mem.Allocator, path: []const u8, opts: WriteStreamOptions): FsStreamError!WriteStream {
        const path_copy = unsafe { alloc.dupe(u8, path) } catch return FsStreamError.OutOfMemory;
        const is_default = opts.flags == null;
        const default_flag_str: []const u8 = if (opts.start != null) "r+" else "w";
        const effective_flags = opts.flags orelse default_flag_str;

        let ws = WriteStream{
            .alloc = alloc,
            .path = path_copy,
            .readable = false,
            .writable = true,
            .fd = opts.fd,
            .mode = opts.mode,
            .pos = opts.start,
            .auto_close = opts.auto_close,
            .default_flag = is_default,
            .flags = effective_flags,
            .writing = false,
            .ended = false,
            .finished = false,
            .closed = false,
            .errored = false,
            .need_drain = false,
            .bytes_written = 0,
            .queue = std.ArrayListUnmanaged([]u8).empty,
            .on_open = opts.on_open,
            .on_drain = opts.on_drain,
            .on_finish = opts.on_finish,
            .on_close = opts.on_close,
            .on_error = opts.on_error,
        };
        if (ws.fd == null) {
            ws.open() catch e => {
                ws.deinit();
                return e;
            };
        }
        return ws;
    }

    pub fn deinit(*_) {
        _.close();
        for (chunk of _.queue.items) {
            unsafe { _.alloc.free(chunk); }
        }
        _.queue.deinit(_.alloc);
        unsafe { _.alloc.free(_.path); }
    }

    pub fn getFd(): i32? { return _.fd; }
    pub fn getPath(): []const u8 { return _.path; }

    fn emitError(*_, e: FsStreamError) {
        if (_.errored) return;
        _.errored = true;
        _.writing = true;
        _.close();
        if (cb := _.on_error) { cb(e); }
    }

    fn open(*_): FsStreamError!void {
        let pbuf: [4096]u8 = undefined;
        const path_z = try toPathZ(&pbuf, _.path);
        const o_flags = try parseOpenFlags(_.flags);
        const rc = std.os.linux.openat(std.os.linux.AT.FDCWD, path_z, o_flags, @as(std.os.linux.mode_t, @intCast(_.mode)));
        const e = std.os.linux.errno(rc);
        if (e == .NOENT and _.default_flag and strEq(_.flags, "r+")) {
            _.flags = "w";
            return _.open();
        }
        if (e != .SUCCESS) {
            const err_val = mapLinuxErrno(e);
            _.emitError(err_val);
            return err_val;
        }
        const raw_fd: i32 = @intCast(rc);
        _.fd = raw_fd;
        if (cb := _.on_open) {
            cb(raw_fd);
        }
        if (!_.writing and _.queue.items.len > 0) {
            try _.flush();
        }
    }

    pub fn write(*_, data: []const u8): FsStreamError!bool {
        if (_.ended) {
            _.emitError(FsStreamError.WriteAfterEnd);
            return FsStreamError.WriteAfterEnd;
        }
        if (_.fd == null or _.writing or _.queue.items.len > 0) {
            const copy = unsafe { _.alloc.dupe(u8, data) } catch return FsStreamError.OutOfMemory;
            _.queue.append(_.alloc, copy) catch {
                unsafe { _.alloc.free(copy); }
                return FsStreamError.OutOfMemory;
            };
            _.need_drain = true;
            return false;
        }
        _.writing = true;
        try _.writeRaw(data);
        return true;
    }

    fn writeRaw(*_, data: []const u8): FsStreamError!void {
        const raw_fd = _.fd orelse return FsStreamError.IoError;
        let written: usize = 0;
        while (written < data.len) {
            const rem = data[written..];
            let rc: usize = 0;
            if (p := _.pos) {
                rc = std.os.linux.pwrite(raw_fd, rem.ptr, rem.len, @intCast(p + written));
            } else {
                rc = std.os.linux.write(raw_fd, rem.ptr, rem.len);
            }
            const e = std.os.linux.errno(rc);
            if (e != .SUCCESS) {
                const err_val = mapLinuxErrno(e);
                _.emitError(err_val);
                return err_val;
            }
            const bw: usize = @intCast(rc);
            written += bw;
        }
        _.onWriteDone(written);
    }

    fn onWriteDone(*_, bw: usize) {
        _.bytes_written += bw;
        if (p := _.pos) {
            _.pos = p + bw;
        }
        if (_.queue.items.len > 0) {
            _.flush() catch {};
        } else {
            _.writing = false;
            if (_.ended and !_.finished) {
                _.finished = true;
                _.close();
                if (cb := _.on_finish) { cb(); }
            } else if (_.need_drain) {
                _.need_drain = false;
                if (cb := _.on_drain) { cb(); }
            }
        }
    }

    pub fn flush(*_): FsStreamError!void {
        if (_.queue.items.len == 0) {
            if (_.ended) { _.onWriteDone(0); }
            return;
        }
        while (_.queue.items.len > 0) {
            const chunk = _.queue.orderedRemove(0);
            defer { unsafe { _.alloc.free(chunk); } }
            _.writing = true;
            try _.writeRaw(chunk);
        }
    }

    pub fn end(*_, data: ([]const u8)?): FsStreamError!void {
        if (chunk := data) { * = try _.write(chunk); }
        _.ended = true;
        if (!_.writing and _.queue.items.len == 0 and _.fd != null) { _.onWriteDone(0); }
    }

    pub fn close(*_) {
        if (_.auto_close) {
            if (raw_fd := _.fd) {
                _.fd = null;
                * = std.os.linux.close(raw_fd);
                if (!_.closed) {
                    _.closed = true;
                    if (cb := _.on_close) { cb(); }
                }
            }
        }
    }
}

pub type WriteStreamSync = WriteStream;
