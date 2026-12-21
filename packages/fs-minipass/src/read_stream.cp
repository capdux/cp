// ReadStream and ReadStreamSync implementation for fs-minipass
const std = @import("std");

pub const DEFAULT_READ_SIZE: usize = 16 * 1024 * 1024;

pub err FsStreamError {
    FileNotFound,
    AccessDenied,
    AlreadyExists,
    InvalidFlags,
    InvalidPath,
    WriteAfterEnd,
    ReadableOnly,
    IoError,
    OutOfMemory,
}

pub fn toPathZ(buf: *[4096]u8, path: []const u8): FsStreamError![*:0]const u8 {
    if (path.len == 0 or path.len >= 4096) {
        return FsStreamError.InvalidPath;
    }
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    unsafe {
        return @ptrCast(buf);
    }
}

pub fn mapLinuxErrno(e: std.os.linux.E): FsStreamError {
    if (e == .NOENT) return FsStreamError.FileNotFound;
    if (e == .ACCES or e == .PERM) return FsStreamError.AccessDenied;
    if (e == .EXIST) return FsStreamError.AlreadyExists;
    return FsStreamError.IoError;
}

pub struct ReadStreamOptions {
    pub fd: i32? = null,
    pub read_size: usize = DEFAULT_READ_SIZE,
    pub size: usize? = null,
    pub auto_close: bool = true,
    pub on_open: (*const fn (i32))? = null,
    pub on_data: (*const fn ([]const u8))? = null,
    pub on_end: (*const fn ())? = null,
    pub on_close: (*const fn ())? = null,
    pub on_error: (*const fn (FsStreamError))? = null,
}

pub struct ReadStream {
    pub alloc: std.mem.Allocator,
    pub path: []u8,
    pub readable: bool,
    pub writable: bool,
    pub fd: i32?,
    pub read_size: usize,
    pub size: usize?,
    pub remain: usize?,
    pub auto_close: bool,
    pub reading: bool,
    pub ended: bool,
    pub closed: bool,
    pub errored: bool,
    pub buffer: std.ArrayListUnmanaged(u8),
    pub read_offset: usize,
    pub on_open: (*const fn (i32))?,
    pub on_data: (*const fn ([]const u8))?,
    pub on_end: (*const fn ())?,
    pub on_close: (*const fn ())?,
    pub on_error: (*const fn (FsStreamError))?,

    pub static fn init(alloc: std.mem.Allocator, path: []const u8, opts: ReadStreamOptions): FsStreamError!ReadStream {
        const path_copy = unsafe { alloc.dupe(u8, path) } catch return FsStreamError.OutOfMemory;
        let rs = ReadStream{
            .alloc = alloc,
            .path = path_copy,
            .readable = true,
            .writable = false,
            .fd = opts.fd,
            .read_size = if (opts.read_size > 0) opts.read_size else DEFAULT_READ_SIZE,
            .size = opts.size,
            .remain = opts.size,
            .auto_close = opts.auto_close,
            .reading = false,
            .ended = false,
            .closed = false,
            .errored = false,
            .buffer = std.ArrayListUnmanaged(u8).empty,
            .read_offset = 0,
            .on_open = opts.on_open,
            .on_data = opts.on_data,
            .on_end = opts.on_end,
            .on_close = opts.on_close,
            .on_error = opts.on_error,
        };
        if (rs.fd == null) {
            rs.open() catch e => {
                rs.deinit();
                return e;
            };
        }
        return rs;
    }

    pub fn deinit(*_) {
        _.close();
        _.buffer.deinit(_.alloc);
        unsafe { _.alloc.free(_.path); }
    }

    pub fn getFd(): i32? { return _.fd; }
    pub fn getPath(): []const u8 { return _.path; }
    pub fn write(*_, _: []const u8): FsStreamError!bool { return FsStreamError.ReadableOnly; }
    pub fn end(*_): FsStreamError!void { return FsStreamError.ReadableOnly; }

    fn emitError(*_, e: FsStreamError) {
        if (_.errored) return;
        _.errored = true;
        _.reading = true;
        _.close();
        if (cb := _.on_error) { cb(e); }
    }

    fn open(*_): FsStreamError!void {
        let pbuf: [4096]u8 = undefined;
        const path_z = try toPathZ(&pbuf, _.path);
        const flags = std.os.linux.O{ .ACCMODE = .RDONLY };
        const rc = std.os.linux.openat(std.os.linux.AT.FDCWD, path_z, flags, 0);
        const e = std.os.linux.errno(rc);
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
    }

    fn nextReadLen(): usize {
        if (rem := _.remain) {
            return if (rem < _.read_size) rem else _.read_size;
        }
        return _.read_size;
    }

    pub fn close(*_) {
        if (_.auto_close) {
            if (raw_fd := _.fd) {
                _.fd = null;
                * = std.os.linux.close(raw_fd);
                if (!_.closed) {
                    _.closed = true;
                    if (cb := _.on_close) {
                        cb();
                    }
                }
            }
        }
    }

    pub fn pumpOnce(*_): FsStreamError!usize {
        if (_.ended or _.errored) return 0;
        const raw_fd = _.fd orelse return 0;
        const want = _.nextReadLen();
        if (want == 0) {
            _.finishRead();
            return 0;
        }
        const chunk_cap = if (want > 65536) 65536 else want;
        const tmp = unsafe { _.alloc.alloc(u8, chunk_cap) } catch return FsStreamError.OutOfMemory;
        defer { unsafe { _.alloc.free(tmp); } }

        const rc = std.os.linux.read(raw_fd, tmp.ptr, tmp.len);
        const e = std.os.linux.errno(rc);
        if (e != .SUCCESS) {
            const err_val = mapLinuxErrno(e);
            _.emitError(err_val);
            return err_val;
        }
        const br: usize = @intCast(rc);
        if (br > 0) {
            if (rem := _.remain) {
                _.remain = if (br >= rem) 0 else rem - br;
            }
            const slice = tmp[0..br];
            _.buffer.appendSlice(_.alloc, slice) catch return FsStreamError.OutOfMemory;
            if (cb := _.on_data) {
                cb(slice);
            }
        }
        let rem_done = false;
        if (rem := _.remain) {
            rem_done = rem == 0;
        }
        if (br == 0 or rem_done) {
            _.finishRead();
        }
        return br;
    }

    fn finishRead(*_) {
        if (_.ended) return;
        _.ended = true;
        _.close();
        if (cb := _.on_end) {
            cb();
        }
    }

    pub fn pumpAll(*_): FsStreamError!void {
        if (_.reading) return;
        _.reading = true;
        defer _.reading = false;
        while (!_.ended and !_.errored) {
            const br = try _.pumpOnce();
            if (br == 0) break;
        }
    }

    pub fn read(*_, alloc: std.mem.Allocator, max_bytes: usize?): FsStreamError![]u8 {
        if (_.read_offset >= _.buffer.items.len and !_.ended) {
            * = try _.pumpOnce();
        }
        const avail = _.buffer.items.len - _.read_offset;
        if (avail == 0) {
            return unsafe { alloc.alloc(u8, 0) } catch return FsStreamError.OutOfMemory;
        }
        let take = avail;
        if (mb := max_bytes) {
            if (mb < take) take = mb;
        }
        const out = unsafe { alloc.dupe(u8, _.buffer.items[_.read_offset .. _.read_offset + take]) } catch return FsStreamError.OutOfMemory;
        _.read_offset += take;
        return out;
    }

    pub fn readAll(*_, alloc: std.mem.Allocator): FsStreamError![]u8 {
        try _.pumpAll();
        const slice = _.buffer.items[_.read_offset..];
        const out = unsafe { alloc.dupe(u8, slice) } catch return FsStreamError.OutOfMemory;
        _.read_offset = _.buffer.items.len;
        return out;
    }
}

pub struct ReadStreamSync {
    pub inner: ReadStream,

    pub static fn init(alloc: std.mem.Allocator, path: []const u8, opts: ReadStreamOptions): FsStreamError!ReadStreamSync {
        let rs = try ReadStream.init(alloc, path, opts);
        rs.pumpAll() catch e => {
            rs.deinit();
            return e;
        };
        return ReadStreamSync{ .inner = rs };
    }

    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn readAll(*_, alloc: std.mem.Allocator): FsStreamError![]u8 { return _.inner.readAll(alloc); }
    pub fn isEnded(): bool { return _.inner.ended; }
    pub fn isClosed(): bool { return _.inner.closed; }
}
