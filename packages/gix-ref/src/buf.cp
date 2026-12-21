// Self-contained heap buffers (`ByteBuf`, `RefList<T>`), Zig-0.17 filesystem helpers, and atomic lock files.
// Uses `std.Io.Dir` + `std.posix` directly for clean modular compilation under Zig 0.17.

const std = @import("std");
import { ObjectId } from "gix-hash";

fn getIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

/// Heap-backed growable byte buffer using `std.heap.page_allocator`.
pub struct ByteBuf {
    pub ptr: []u8 = "",
    pub len: usize = 0;
    pub cap: usize = 0;

    pub static fn new(): ByteBuf {
        let empty: [0]u8 = [];
        return ByteBuf { ptr: empty[0..0], len: 0, cap: 0 };
    }

    pub static fn fromSlice(bytes: []const u8): ByteBuf {
        let out = ByteBuf.new();
        out.pushSlice(bytes);
        return out;
    }

    pub fn deinit(*_) {
        if (_.cap > 0) {
            unsafe { std.heap.page_allocator.free(_.ptr); }
        }
        let empty: [0]u8 = [];
        _.ptr = empty[0..0];
        _.len = 0;
        _.cap = 0;
    }

    pub fn clone(): ByteBuf {
        return ByteBuf.fromSlice(_.asSlice());
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn asSlice(): []const u8 {
        if (_.len == 0) return "";
        return _.ptr[0.._.len];
    }

    pub fn asMutSlice(*_): []u8 {
        return _.ptr[0.._.len];
    }

    pub fn push(*_, b: u8) {
        if (_.len >= _.cap) {
            const new_cap: usize = if (_.cap == 0) 32 else _.cap * 2;
            let new_buf = unsafe { std.heap.page_allocator.alloc(u8, new_cap) } catch return;
            let i: usize = 0;
            while (i < _.len) {
                new_buf[i] = _.ptr[i];
                i += 1;
            }
            if (_.cap > 0) {
                unsafe { std.heap.page_allocator.free(_.ptr); }
            }
            _.ptr = new_buf;
            _.cap = new_cap;
        }
        _.ptr[_.len] = b;
        _.len += 1;
    }

    pub fn pushSlice(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.push(bytes[i]);
            i += 1;
        }
    }

    /// Append lowercase hex representation of `oid_in`.
    pub fn writeOidHex(*_, oid_in: ObjectId) {
        let tmp: [64]u8 = @splat(0);
        const hex = oid_in.hexToBuf(&tmp);
        _.pushSlice(hex);
    }
}

/// Generic growable heap-backed list using `std.heap.page_allocator`.
pub struct RefList<T> {
    pub ptr: []T = undefined;
    pub len: usize = 0;
    pub cap: usize = 0;

    pub static fn new(): RefList<T> {
        let empty: [0]T = [];
        return RefList<T> { ptr: empty[0..0], len: 0, cap: 0 };
    }

    pub fn deinit(*_) {
        if (_.cap > 0) {
            unsafe { std.heap.page_allocator.free(_.ptr); }
        }
        let empty: [0]T = [];
        _.ptr = empty[0..0];
        _.len = 0;
        _.cap = 0;
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn asSlice(): []const T {
        return _.ptr[0.._.len];
    }

    pub fn push(*_, item: T) {
        if (_.len >= _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            let new_buf = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            let i: usize = 0;
            while (i < _.len) {
                new_buf[i] = _.ptr[i];
                i += 1;
            }
            if (_.cap > 0) {
                unsafe { std.heap.page_allocator.free(_.ptr); }
            }
            _.ptr = new_buf;
            _.cap = new_cap;
        }
        _.ptr[_.len] = item;
        _.len += 1;
    }

    pub fn get(idx: usize): T? {
        if (idx >= _.len) return null;
        return _.ptr[idx];
    }

    pub fn getPtr(*_, idx: usize): (*T)? {
        if (idx >= _.len) return null;
        return &_.ptr[idx];
    }

    pub fn set(*_, idx: usize, val: T) {
        if (idx < _.len) {
            _.ptr[idx] = val;
        }
    }
}

/// Append a byte slice to a `ByteBuf`.
pub fn appendSlice(out: *ByteBuf, bytes: []const u8) {
    out.pushSlice(bytes);
}

/// Shared repository permissions policy (`core.sharedRepository`).
pub enum SharedPermissionsKind {
    Umask,
    Group,
    All,
}

pub struct SharedPermissions {
    pub kind: SharedPermissionsKind = SharedPermissionsKind.Umask;

    pub static fn umask(): SharedPermissions { return SharedPermissions { kind: SharedPermissionsKind.Umask }; }
    pub static fn group(): SharedPermissions { return SharedPermissions { kind: SharedPermissionsKind.Group }; }
    pub static fn all(): SharedPermissions { return SharedPermissions { kind: SharedPermissionsKind.All }; }
}

/// Return the parent directory of `path`, or `""` if none.
pub fn parentPath(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') {
        end -= 1;
    }
    const trimmed = path[0..end];
    if (slash := std.mem.lastIndexOfScalar(u8, trimmed, '/')) {
        if (slash == 0) return "/";
        return trimmed[0..slash];
    }
    return "";
}

/// Create `path` and all missing parent directories.
pub fn dirCreateAll(path: []const u8): bool {
    if (path.len == 0 || std.mem.eql(u8, path, ".")) return true;
    std.Io.Dir.createDirPath(.cwd(), getIo(), path) catch return false;
    return true;
}

/// Delete a file at `path`. Returns `true` if deleted or already absent; `false` on other error.
pub fn deleteFileIfExists(path: []const u8): bool {
    if (!isRegularFile(path)) return true;
    std.Io.Dir.deleteFile(.cwd(), getIo(), path) catch |e| {
        if (e == error.FileNotFound || e == error.NotDir) return true;
        return false;
    };
    return true;
}

/// Entry kind returned by `readDirEntries`.
pub enum DirEntryKind {
    File,
    Directory,
    Other,
}

/// A single directory entry with owned `name` and `full_path`.
pub struct DirEntryInfo {
    pub name: ByteBuf = ByteBuf.new(),
    pub full_path: ByteBuf = ByteBuf.new(),
    pub kind: DirEntryKind = DirEntryKind.Other;

    pub fn isDir(): bool { return _.kind == DirEntryKind.Directory; }
    pub fn isFile(): bool { return _.kind == DirEntryKind.File; }

    pub fn deinit(*_) {
        _.name.deinit();
        _.full_path.deinit();
    }
}

/// Read direct entries of `dir_path` into `out`. Returns `true` on success.
pub fn readDirEntries(dir_path: []const u8, out: *RefList<DirEntryInfo>): bool {
    const io = getIo();
    let dir = std.Io.Dir.openDir(.cwd(), io, dir_path, .{ .iterate = true }) catch return false;
    defer dir.close(io);

    let it = dir.iterate();
    while (entry := it.next(io) catch null) {
        const kind = switch (entry.kind) {
            .file => DirEntryKind.File,
            .directory => DirEntryKind.Directory,
            else => DirEntryKind.Other,
        };
        let full = ByteBuf.fromSlice(dir_path);
        if (full.len > 0 && full.asSlice()[full.len - 1] != '/') {
            full.push('/');
        }
        full.pushSlice(entry.name);

        out.push(DirEntryInfo {
            name: ByteBuf.fromSlice(entry.name),
            full_path: full,
            kind: kind,
        });
    }
    return true;
}

/// Recursively remove a directory tree (or file) if it exists.
pub fn removeDirTree(path: []const u8): bool {
    if (path.len == 0) return true;
    if (isDirectory(path)) {
        let entries = RefList<DirEntryInfo>.new();
        defer {
            let k: usize = 0;
            while (k < entries.len) {
                if (e := entries.getPtr(k)) e.deinit();
                k += 1;
            }
            entries.deinit();
        }
        if (readDirEntries(path, &entries)) {
            let i: usize = 0;
            while (i < entries.len) {
                const e = entries.getPtr(i).?;
                if (e.isDir()) {
                    * = removeDirTree(e.full_path.asSlice());
                } else {
                    * = deleteFileIfExists(e.full_path.asSlice());
                }
                i += 1;
            }
        }
        std.Io.Dir.deleteDir(.cwd(), getIo(), path) catch return false;
        return true;
    }
    return deleteFileIfExists(path);
}

/// Remove empty directories upward from `start_dir` until reaching `boundary_dir` (exclusive).
pub fn removeEmptyUpward(start_dir: []const u8, boundary_dir: []const u8) {
    let cur = start_dir;
    const io = getIo();
    while (cur.len > boundary_dir.len && std.mem.startsWith(u8, cur, boundary_dir)) {
        std.Io.Dir.deleteDir(.cwd(), io, cur) catch break;
        cur = parentPath(cur);
    }
}

/// Return `true` if `path` exists and is a regular file.
pub fn isRegularFile(path: []const u8): bool {
    const st = std.Io.Dir.statFile(.cwd(), getIo(), path, .{}) catch return false;
    return st.kind == .file;
}

/// Return `true` if `path` exists and is a directory.
pub fn isDirectory(path: []const u8): bool {
    const st = std.Io.Dir.statFile(.cwd(), getIo(), path, .{}) catch return false;
    return st.kind == .directory;
}

/// Return the mtime (nanoseconds) of `path`, or `null` on error.
pub fn fileMtimeNanos(path: []const u8): i128? {
    const st = std.Io.Dir.statFile(.cwd(), getIo(), path, .{}) catch return null;
    return st.mtime.nanoseconds;
}

/// Read an entire file at `path` into `out`.
pub fn readFileToBuf(path: []const u8, out: *ByteBuf): bool {
    const data = std.Io.Dir.readFileAlloc(
        .cwd(),
        getIo(),
        path,
        std.heap.page_allocator,
        @enumFromInt(64 * 1024 * 1024),
    ) catch return false;
    defer { unsafe { std.heap.page_allocator.free(data); } }
    out.clear();
    out.pushSlice(data);
    return true;
}

/// Write all bytes of `payload` to file descriptor `fd`.
pub fn writeAllFd(fd: std.posix.fd_t, payload: []const u8): bool {
    let written: usize = 0;
    while (written < payload.len) {
        const n = std.posix.write(fd, payload[written..payload.len]) catch return false;
        if (n == 0) return false;
        written += n;
    }
    return true;
}

/// Lock acquisition failure policy (mirrors `gix_lock::acquire::Fail`).
pub enum LockFailKind {
    Immediately,
    AfterDurationWithBackoff,
}

pub struct LockFail {
    pub kind: LockFailKind = LockFailKind.Immediately;
    pub timeout_ms: u64 = 0;

    pub static fn immediately(): LockFail {
        return LockFail { kind: LockFailKind.Immediately, timeout_ms: 0 };
    }

    pub static fn afterDurationMs(ms: u64): LockFail {
        return LockFail { kind: LockFailKind.AfterDurationWithBackoff, timeout_ms: ms };
    }
}

/// Closed lock marker holding `<resource>.lock` until committed via rename or rolled back.
pub struct RefLockMarker {
    pub lock_path: ByteBuf = ByteBuf.new(),
    pub resource_path: ByteBuf = ByteBuf.new(),
    pub boundary_dir: ByteBuf = ByteBuf.new(),
    pub has_boundary: bool = false;
    pub created_from_file: bool = false;
    pub active: bool = false;

    /// Acquire a lock marker on `at_path` without keeping an open file descriptor.
    pub static fn acquireToHoldResource(
        at_path: []const u8,
        boundary_dir: ([]const u8)?,
    ): RefLockMarker? {
        const pdir = parentPath(at_path);
        if (pdir.len > 0) {
            if (!dirCreateAll(pdir)) return null;
        }
        let lpath = ByteBuf.fromSlice(at_path);
        lpath.pushSlice(".lock");

        const io = getIo();
        const f = std.Io.Dir.createFile(.cwd(), io, lpath.asSlice(), .{ .exclusive = true }) catch {
            lpath.deinit();
            return null;
        };
        f.close(io);

        let bdir = ByteBuf.new();
        let has_b = false;
        if (b := boundary_dir) {
            bdir.pushSlice(b);
            has_b = true;
        }
        return RefLockMarker {
            lock_path: lpath,
            resource_path: ByteBuf.fromSlice(at_path),
            boundary_dir: bdir,
            has_boundary: has_b,
            created_from_file: false,
            active: true,
        };
    }

    pub fn resourcePath(): []const u8 { return _.resource_path.asSlice(); }
    pub fn lockPath(): []const u8 { return _.lock_path.asSlice(); }

    /// Atomically commit the lockfile over `resource_path` via `rename`.
    pub fn commit(*_): bool {
        if (!_.active || !_.created_from_file) return false;
        std.Io.Dir.rename(.cwd(), _.lock_path.asSlice(), .cwd(), _.resource_path.asSlice(), std.Io.Threaded.global_single_threaded.io()) catch return false;
        _.active = false;
        return true;
    }

    /// Roll back by deleting the `.lock` file and any empty parent directories up to `boundary_dir`.
    pub fn rollback(*_) {
        if (_.active) {
            * = deleteFileIfExists(_.lock_path.asSlice());
            if (_.has_boundary) {
                const pdir = parentPath(_.lock_path.asSlice());
                if (pdir.len > 0) {
                    removeEmptyUpward(pdir, _.boundary_dir.asSlice());
                }
            }
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.rollback();
        _.lock_path.deinit();
        _.resource_path.deinit();
        _.boundary_dir.deinit();
    }
}

/// Writable lock file holding `<resource>.lock` open until closed to `RefLockMarker` or committed.
pub struct RefLockFile {
    pub file: std.Io.File = undefined;
    pub lock_path: ByteBuf = ByteBuf.new(),
    pub resource_path: ByteBuf = ByteBuf.new(),
    pub boundary_dir: ByteBuf = ByteBuf.new(),
    pub has_boundary: bool = false;
    pub active: bool = false;

    /// Acquire an exclusive `.lock` file for updating `at_path`.
    pub static fn acquireToUpdateResource(
        at_path: []const u8,
        boundary_dir: ([]const u8)?,
    ): RefLockFile? {
        const pdir = parentPath(at_path);
        if (pdir.len > 0) {
            if (!dirCreateAll(pdir)) return null;
        }
        let lpath = ByteBuf.fromSlice(at_path);
        lpath.pushSlice(".lock");

        const io = getIo();
        const f = std.Io.Dir.createFile(.cwd(), io, lpath.asSlice(), .{ .exclusive = true }) catch {
            lpath.deinit();
            return null;
        };

        let bdir = ByteBuf.new();
        let has_b = false;
        if (b := boundary_dir) {
            bdir.pushSlice(b);
            has_b = true;
        }
        return RefLockFile {
            file: f,
            lock_path: lpath,
            resource_path: ByteBuf.fromSlice(at_path),
            boundary_dir: bdir,
            has_boundary: has_b,
            active: true,
        };
    }

    pub fn resourcePath(): []const u8 { return _.resource_path.asSlice(); }

    pub fn writeAll(*_, bytes: []const u8): bool {
        if (!_.active) return false;
        _.file.writeStreamingAll(getIo(), bytes) catch return false;
        return true;
    }

    /// Close the file handle and convert into a committable `RefLockMarker`.
    pub fn close(*_): RefLockMarker {
        if (_.active) {
            _.file.close(getIo());
            _.active = false;
        }
        const marker = RefLockMarker {
            lock_path: _.lock_path,
            resource_path: _.resource_path,
            boundary_dir: _.boundary_dir,
            has_boundary: _.has_boundary,
            created_from_file: true,
            active: true,
        };
        _.lock_path = ByteBuf.new();
        _.resource_path = ByteBuf.new();
        _.boundary_dir = ByteBuf.new();
        _.has_boundary = false;
        return marker;
    }

    /// Close and atomically commit via rename.
    pub fn commit(*_): bool {
        if (!_.active) return false;
        _.file.close(getIo());
        std.Io.Dir.rename(.cwd(), _.lock_path.asSlice(), .cwd(), _.resource_path.asSlice(), std.Io.Threaded.global_single_threaded.io()) catch {
            * = deleteFileIfExists(_.lock_path.asSlice());
            _.active = false;
            return false;
        };
        _.active = false;
        return true;
    }

    /// Close and remove the lockfile.
    pub fn rollback(*_) {
        if (_.active) {
            _.file.close(getIo());
            * = deleteFileIfExists(_.lock_path.asSlice());
            if (_.has_boundary) {
                const pdir = parentPath(_.lock_path.asSlice());
                if (pdir.len > 0) {
                    removeEmptyUpward(pdir, _.boundary_dir.asSlice());
                }
            }
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.rollback();
        _.lock_path.deinit();
        _.resource_path.deinit();
        _.boundary_dir.deinit();
    }
}
