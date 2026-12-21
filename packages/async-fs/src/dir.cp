// async-fs/src/dir.cp — DirBuilder, DirEntry, and ReadDir stream over getdents64
const std = @import("std");
import {
    FD,
    open as sysOpen,
    close as sysClose,
    mkdir as sysMkdir,
    mkdirAll as sysMkdirAll,
    lstat as sysLstat,
    O_RDONLY,
    O_DIRECTORY,
    O_CLOEXEC,
} from "cap:sys";
import { AsyncFsError, FileType, Metadata } from "./metadata.cp";

/// Builder for creating directories with custom mode and recursive creation (`async_fs::DirBuilder`).
pub struct DirBuilder {
    opt_recursive: bool,
    opt_mode: u32,

    pub static fn new(): DirBuilder {
        return DirBuilder {
            opt_recursive: false,
            opt_mode: 0o777,
        };
    }

    pub fn recursive(*_, rec: bool): *DirBuilder {
        _.opt_recursive = rec;
        return _;
    }

    /// Unix `DirBuilderExt::mode`: sets the permission bits for newly created directories.
    pub fn mode(*_, m: u32): *DirBuilder {
        _.opt_mode = m;
        return _;
    }

    pub fn isRecursive(): bool {
        return _.opt_recursive;
    }

    pub fn creationMode(): u32 {
        return _.opt_mode;
    }

    /// Create the specified directory (and parents if `recursive(true)`).
    pub fn create(path: []const u8): !void {
        if (_.opt_recursive) {
            return sysMkdirAll(path, _.opt_mode);
        }
        return sysMkdir(path, _.opt_mode);
    }
}

/// Entry returned by `ReadDir` mirroring `async_fs::DirEntry` + `unix::DirEntryExt`.
pub struct DirEntry {
    full_path: []u8,
    name_offset: usize,
    ino_val: u64,
    entry_type: FileType,

    pub fn path(): []const u8 {
        return _.full_path;
    }

    pub fn fileName(): []const u8 {
        return _.full_path[_.name_offset..];
    }

    pub fn ino(): u64 {
        return _.ino_val;
    }

    pub fn fileType(): FileType {
        return _.entry_type;
    }

    /// Query `lstat` metadata for this directory entry (does not follow symlinks).
    pub fn metadata(): !Metadata {
        const st = try sysLstat(_.full_path);
        return Metadata.fromStat(st);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.full_path.len > 0) {
            unsafe { alloc.free(_.full_path); }
            _.full_path = "";
        }
    }
}

/// Directory entry stream mirroring `async_fs::ReadDir` backed by Linux `getdents64`.
pub struct ReadDir {
    fd: FD,
    is_open: bool,
    dir_path: []u8,
    buf: [8192]u8,
    buf_pos: usize,
    buf_len: usize,

    pub static fn open(alloc: std.mem.Allocator, dir_path: []const u8): !ReadDir {
        const fd = try sysOpen(dir_path, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
        errdefer sysClose(fd);
        const dup_path = try unsafe { alloc.dupe(u8, dir_path) };
        return ReadDir {
            fd: fd,
            is_open: true,
            dir_path: dup_path,
            buf: undefined,
            buf_pos: 0,
            buf_len: 0,
        };
    }

    /// Yield the next `DirEntry`, skipping `.` and `..`, or return `null` when exhausted.
    pub fn next(*_, alloc: std.mem.Allocator): !DirEntry? {
        if (!_.is_open) return null;
        while (true) {
            if (_.buf_pos >= _.buf_len) {
                const rc = std.os.linux.getdents64(_.fd.raw, &_.buf, _.buf.len);
                const signed: isize = @bitCast(rc);
                if (signed < 0) return AsyncFsError.IoError;
                if (rc == 0) return null;
                _.buf_len = rc;
                _.buf_pos = 0;
            }
            const entry_slice = _.buf[_.buf_pos..];
            const d_ino = std.mem.readInt(u64, entry_slice[0..8], .little);
            const d_reclen = std.mem.readInt(u16, entry_slice[16..18], .little);
            const d_type = entry_slice[18];
            if (d_reclen == 0) return null;
            const name_start = _.buf_pos + 19;
            const entry_end = _.buf_pos + @as(usize, d_reclen);
            _.buf_pos = entry_end;

            let name_end = name_start;
            while (name_end < entry_end && _.buf[name_end] != 0) {
                name_end += 1;
            }
            const name = _.buf[name_start..name_end];
            if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) {
                continue;
            }

            const has_slash = _.dir_path.len > 0 && _.dir_path[_.dir_path.len - 1] == '/';
            const full = if (has_slash)
                try std.fmt.allocPrint(alloc, "{s}{s}", .{ _.dir_path, name })
            else
                try std.fmt.allocPrint(alloc, "{s}/{s}", .{ _.dir_path, name });
            const name_off = full.len - name.len;
            return DirEntry {
                full_path: full,
                name_offset: name_off,
                ino_val: d_ino,
                entry_type: FileType.fromDType(d_type),
            };
        }
    }

    /// Collect all remaining entries into an owned slice.
    pub fn collectAll(*_, alloc: std.mem.Allocator): ![]DirEntry {
        let list = std.ArrayListUnmanaged(DirEntry).empty;
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) {
                list.items[i].deinit(alloc);
                i += 1;
            }
            list.deinit(alloc);
        }
        while (entry := try _.next(alloc)) {
            try list.append(alloc, entry);
        }
        return list.toOwnedSlice(alloc);
    }

    pub fn close(*_, alloc: std.mem.Allocator) {
        if (_.is_open) {
            sysClose(_.fd);
            _.fd = FD.invalid;
            _.is_open = false;
        }
        if (_.dir_path.len > 0) {
            unsafe { alloc.free(_.dir_path); }
            _.dir_path = "";
        }
    }
}

/// Returns a stream of entries in a directory (`async_fs::read_dir`).
pub fn readDir(alloc: std.mem.Allocator, path: []const u8): !ReadDir {
    return ReadDir.open(alloc, path);
}
