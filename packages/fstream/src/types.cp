import { exists, mkdir, remove, rmdir, isDirectory, statSize } from "cap:fs";
const std = @import("std");

pub enum EntryType {
    Directory,
    File,
    SymbolicLink,
    Link,
    BlockDevice,
    CharacterDevice,
    FIFO,
    Socket,
    Unsupported,
}

pub err FstreamError {
    NotReady,
    Aborted,
    AlreadyEnded,
    UnsupportedType,
    TypeMismatch,
    ClobberDenied,
    InvalidPath,
    MissingLinkpath,
    IoFailed,
}

pub fn typeName(t: EntryType): []const u8 {
    return switch (t) {
        EntryType.Directory => "Directory",
        EntryType.File => "File",
        EntryType.SymbolicLink => "SymbolicLink",
        EntryType.Link => "Link",
        EntryType.BlockDevice => "BlockDevice",
        EntryType.CharacterDevice => "CharacterDevice",
        EntryType.FIFO => "FIFO",
        EntryType.Socket => "Socket",
        EntryType.Unsupported => "Unsupported",
    };
}

pub fn getTypeFromName(name: []const u8): EntryType? {
    if (std.mem.eql(u8, name, "Directory")) return EntryType.Directory;
    if (std.mem.eql(u8, name, "File")) return EntryType.File;
    if (std.mem.eql(u8, name, "SymbolicLink")) return EntryType.SymbolicLink;
    if (std.mem.eql(u8, name, "Link")) return EntryType.Link;
    if (std.mem.eql(u8, name, "BlockDevice")) return EntryType.BlockDevice;
    if (std.mem.eql(u8, name, "CharacterDevice")) return EntryType.CharacterDevice;
    if (std.mem.eql(u8, name, "FIFO")) return EntryType.FIFO;
    if (std.mem.eql(u8, name, "Socket")) return EntryType.Socket;
    return null;
}

pub fn getTypeFromMode(mode: u32): EntryType {
    const kind = mode & 0o170000;
    if (kind == 0o040000) return EntryType.Directory;
    if (kind == 0o100000) return EntryType.File;
    if (kind == 0o120000) return EntryType.SymbolicLink;
    if (kind == 0o060000) return EntryType.BlockDevice;
    if (kind == 0o020000) return EntryType.CharacterDevice;
    if (kind == 0o010000) return EntryType.FIFO;
    if (kind == 0o140000) return EntryType.Socket;
    return EntryType.Unsupported;
}

pub fn getTypeFromFileKind(kind: std.fs.File.Kind): EntryType {
    return switch (kind) {
        std.fs.File.Kind.directory => EntryType.Directory,
        std.fs.File.Kind.file => EntryType.File,
        std.fs.File.Kind.sym_link => EntryType.SymbolicLink,
        std.fs.File.Kind.block_device => EntryType.BlockDevice,
        std.fs.File.Kind.character_device => EntryType.CharacterDevice,
        std.fs.File.Kind.named_pipe => EntryType.FIFO,
        std.fs.File.Kind.unix_domain_socket => EntryType.Socket,
        else => EntryType.Unsupported,
    };
}

pub struct DecoratedError {
    pub message: []const u8,
    pub code: []const u8,
    pub path: []const u8,
    pub fstream_type: EntryType,
    pub fstream_class: []const u8,
    pub linkpath: ([]const u8)? = null,
}

pub struct FstreamProps {
    pub path: []const u8,
    pub entry_type: EntryType? = null,
    pub mode: u32 = 0o644,
    pub dir_mode: u32 = 0o755,
    pub size: u64 = 0,
    pub linkpath: ([]const u8)? = null,
    pub follow: bool = false,
    pub clobber: bool = true,
    pub depth: usize = 0,
    pub max_depth: usize? = null,
    pub buffer_size: usize = 65536,
    pub start: u64 = 0,
    pub end: u64? = null,
}

/// Base abstract stream state (port of fstream/lib/abstract.js).
pub struct AbstractStream {
    pub path: []const u8,
    pub entry_type: EntryType = EntryType.Unsupported,
    pub class_name: []const u8 = "Abstract",
    pub linkpath: ([]const u8)? = null,
    pub ready: bool = false,
    pub aborted: bool = false,
    pub ended: bool = false,
    pub closed: bool = false,
    pub paused: bool = false,
    pub collected: bool = false,
    pub warn_count: usize = 0,
    pub error_count: usize = 0,
    pub last_error: DecoratedError? = null,

    pub static fn init(path: []const u8, entry_type: EntryType, class_name: []const u8): AbstractStream {
        return AbstractStream {
            path: path,
            entry_type: entry_type,
            class_name: class_name,
        };
    }

    pub fn abort(*_) {
        _.aborted = true;
    }

    pub fn pause(*_) {
        _.paused = true;
    }

    pub fn resumeStream(*_) {
        _.paused = false;
    }

    pub fn markReady(*_) {
        _.ready = true;
    }

    pub fn markEnded(*_) {
        _.ended = true;
    }

    pub fn markClosed(*_) {
        _.closed = true;
    }

    pub fn decorateError(message: []const u8, code: []const u8): DecoratedError {
        return DecoratedError {
            message: message,
            code: if (code.len > 0) code else "UNKNOWN",
            path: _.path,
            fstream_type: _.entry_type,
            fstream_class: _.class_name,
            linkpath: _.linkpath,
        };
    }

    pub fn warn(*_, message: []const u8, code: []const u8): DecoratedError {
        _.warn_count += 1;
        return _.decorateError(message, code);
    }

    pub fn recordError(*_, message: []const u8, code: []const u8): DecoratedError {
        _.error_count += 1;
        const decorated = _.decorateError(message, code);
        _.last_error = decorated;
        return decorated;
    }

    pub fn isActive(): bool {
        return !_.aborted && !_.closed;
    }
}

/// Owned snapshot of a filesystem entry emitted by DirReader / ProxyReader.
pub struct EntryRecord {
    pub path: []u8,
    pub rel_path: []u8,
    pub entry_type: EntryType,
    pub size: u64 = 0,
    pub mode: u32 = 0,
    pub depth: usize = 0,
    pub linkpath: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.rel_path); }
        if (lp := _.linkpath) unsafe { allocator.free(lp); }
    }

    pub fn clone(allocator: std.mem.Allocator): !EntryRecord {
        const p = try unsafe { allocator.dupe(u8, _.path) };
        errdefer { unsafe { allocator.free(p); } }
        const rp = try unsafe { allocator.dupe(u8, _.rel_path) };
        errdefer { unsafe { allocator.free(rp); } }
        let lp: ([]u8)? = null;
        if (src_lp := _.linkpath) {
            lp = try unsafe { allocator.dupe(u8, src_lp) };
        }
        return EntryRecord {
            path: p,
            rel_path: rp,
            entry_type: _.entry_type,
            size: _.size,
            mode: _.mode,
            depth: _.depth,
            linkpath: lp,
        };
    }
}

pub fn ensureParentDirs(path: []const u8): !void {
    if (parent := std.fs.path.dirname(path)) {
        if (parent.len > 0) {
            try makePathRecursive(parent);
        }
    }
}

pub fn makePathRecursive(path: []const u8): !void {
    if (path.len == 0 || exists(path)) return;
    if (parent := std.fs.path.dirname(path)) {
        if (parent.len > 0 && !std.mem.eql(u8, parent, path) && !exists(parent)) {
            try makePathRecursive(parent);
        }
    }
    if (!exists(path)) mkdir(path);
}

pub fn toCString(allocator: std.mem.Allocator, s: []const u8): ![:0]u8 {
    let buf = try unsafe { allocator.allocSentinel(u8, s.len, 0) };
    @memcpy(buf[0..s.len], s);
    return buf;
}

pub fn readLinkAlloc(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    const c_path = try toCString(allocator, path);
    defer { unsafe { allocator.free(c_path); } }
    let buf: [4096]u8 = undefined;
    const n = std.c.readlink(c_path.ptr, &buf, buf.len);
    if (n < 0) return error.IoFailed;
    return try unsafe { allocator.dupe(u8, buf[0..@intCast(n)]) };
}

pub fn createSymlinkPath(allocator: std.mem.Allocator, target: []const u8, link_path: []const u8): !void {
    const c_target = try toCString(allocator, target);
    defer { unsafe { allocator.free(c_target); } }
    const c_link = try toCString(allocator, link_path);
    defer { unsafe { allocator.free(c_link); } }
    if (std.c.symlink(c_target.ptr, c_link.ptr) != 0) return error.IoFailed;
}

pub fn createHardlinkPath(allocator: std.mem.Allocator, target: []const u8, link_path: []const u8): !void {
    const c_target = try toCString(allocator, target);
    defer { unsafe { allocator.free(c_target); } }
    const c_link = try toCString(allocator, link_path);
    defer { unsafe { allocator.free(c_link); } }
    if (std.c.link(c_target.ptr, c_link.ptr) != 0) return error.IoFailed;
}

pub fn listDirNames(allocator: std.mem.Allocator, dir_path: []const u8): ![][]u8 {
    let out = std.ArrayList([]u8).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }
    const c_path = try toCString(allocator, dir_path);
    defer { unsafe { allocator.free(c_path); } }
    const dp = std.c.opendir(c_path.ptr) orelse return try out.toOwnedSlice(allocator);
    defer * = std.c.closedir(dp);
    while (entry := std.c.readdir(dp)) {
        const ptr: [*:0]const u8 = unsafe { @ptrCast(&entry.name) };
        const name = std.mem.span(ptr);
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
        try out.append(allocator, try unsafe { allocator.dupe(u8, name) });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn deleteTreeRecursive(allocator: std.mem.Allocator, path: []const u8): !void {
    const et = statEntryType(path, false) catch return;
    if (et == EntryType.Directory) {
        const names = try listDirNames(allocator, path);
        defer {
            for (n of names) unsafe { allocator.free(n); }
            unsafe { allocator.free(names); }
        }
        for (name of names) {
            const child = try std.fs.path.join(allocator, &.{ path, name });
            defer { unsafe { allocator.free(child); } }
            try deleteTreeRecursive(allocator, child);
        }
        rmdir(path);
    } else {
        remove(path);
    }
}

pub fn statEntryType(path: []const u8, follow: bool): !EntryType {
    let c_buf: [4096]u8 = undefined;
    if (path.len >= c_buf.len) return error.InvalidPath;
    @memcpy(c_buf[0..path.len], path);
    c_buf[path.len] = 0;
    const c_ptr: [*:0]const u8 = unsafe { @ptrCast(&c_buf[0]) };

    let stx: std.os.linux.Statx = undefined;
    const flags: u32 = if (follow) 0 else std.os.linux.AT.SYMLINK_NOFOLLOW;
    const rc = std.os.linux.statx(std.os.linux.AT.FDCWD, c_ptr, flags, std.os.linux.STATX.BASIC_STATS, &stx);
    if (rc != 0) return error.IoFailed;
    return getTypeFromMode(@intCast(stx.mode));
}
