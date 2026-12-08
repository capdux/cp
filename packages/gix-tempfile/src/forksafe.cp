// packages/gix-tempfile/src/forksafe.cp — Fork-safe temporary file wrapper, atomic creation, and persistence

const std = @import("std");
const builtin = @import("builtin");

pub const INVALID_FD: c_int = -1;
pub const DEFAULT_TEMPFILE_MODE: u32 = 0o600;
pub const TEMPFILE_PREFIX: []const u8 = ".tmp";
pub const MAX_RANDOM_ATTEMPTS: usize = 128;

let EMPTY_MUT_BUF: [0]u8 = [];
pub fn emptyMutBytes(): []u8 {
    return EMPTY_MUT_BUF[0..0];
}

/// Error set for temporary file creation, I/O, and persistence.
pub const TempfileError = error {
    AlreadyExists,
    NotFound,
    PermissionDenied,
    InvalidPath,
    CrossDevice,
    IsDirectory,
    HandleUnavailable,
    AlreadyClosed,
    IoError,
    OutOfMemory,
};

/// Shared repository permission policy (mirrors `gix_fs::SharedPermissions`).
pub enum SharedPermissionsKind { Umask, Group, Everybody, Explicit }

pub struct SharedPermissions {
    pub kind: SharedPermissionsKind = SharedPermissionsKind.Umask;
    pub explicit_mode: u32 = 0;

    pub static fn umask(): SharedPermissions { return SharedPermissions { kind: SharedPermissionsKind.Umask }; }
    pub static fn group(): SharedPermissions { return SharedPermissions { kind: SharedPermissionsKind.Group }; }
    pub static fn everybody(): SharedPermissions { return SharedPermissions { kind: SharedPermissionsKind.Everybody }; }
    pub static fn explicit(mode: u32): SharedPermissions {
        return SharedPermissions { kind: SharedPermissionsKind.Explicit, explicit_mode: mode };
    }
}

/// Retry configuration for race-proof recursive directory creation.
pub struct Retries {
    pub to_create_entire_directory_tree: usize = 10;
    pub to_create_entire_directory_tree_with_existing_intermediate_dir: usize = 10;

    pub static fn default(): Retries { return Retries {}; }
}

/// Allocate a NUL-terminated copy of `s` using `alloc` (Zig 0.17 compatible).
pub fn allocZ(alloc: std.mem.Allocator, s: []const u8): ![*:0]u8 {
    let buf = alloc.alloc(u8, s.len + 1) catch return TempfileError.OutOfMemory;
    if (s.len > 0) @memcpy(buf[0..s.len], s);
    buf[s.len] = 0;
    return unsafe { @ptrCast(buf.ptr) };
}

pub fn freeZ(alloc: std.mem.Allocator, z: [*:0]u8, orig_len: usize) {
    const raw: [*]u8 = unsafe { @ptrCast(z) };
    alloc.free(unsafe { raw[0..(orig_len + 1)] });
}

/// Return parent directory slice of a POSIX path, or `null` if none.
pub fn parentPath(p: []const u8): ([]const u8)? {
    let end = p.len;
    while (end > 1 and p[end - 1] == '/') end -= 1;
    let i = end;
    while (i > 0) {
        i -= 1;
        if (p[i] == '/') {
            if (i == 0) return "/";
            return p[0..i];
        }
    }
    return null;
}

/// Join `dir` and `leaf` with a single `/`.
pub fn joinPath(alloc: std.mem.Allocator, dir: []const u8, leaf: []const u8): ![]u8 {
    if (dir.len == 0) return alloc.dupe(u8, leaf) catch return TempfileError.OutOfMemory;
    const has_sep = dir[dir.len - 1] == '/';
    const total = dir.len + (if (has_sep) @as(usize, 0) else @as(usize, 1)) + leaf.len;
    let out = alloc.alloc(u8, total) catch return TempfileError.OutOfMemory;
    @memcpy(out[0..dir.len], dir);
    let pos = dir.len;
    if (!has_sep) {
        out[pos] = '/';
        pos += 1;
    }
    @memcpy(out[pos..(pos + leaf.len)], leaf);
    return out;
}

/// Recursively create directories (best-effort race-resistant via `retries`).
pub fn createDirAll(alloc: std.mem.Allocator, dir_path: []const u8, retries: Retries): !void {
    if (dir_path.len == 0 or std.mem.eql(u8, dir_path, "/")) return;
    let attempt: usize = 0;
    const max_attempts = if (retries.to_create_entire_directory_tree > 0) retries.to_create_entire_directory_tree else 1;
    while (attempt < max_attempts) {
        attempt += 1;
        let idx: usize = 1;
        let ok = true;
        while (idx <= dir_path.len) {
            if (idx == dir_path.len or dir_path[idx] == '/') {
                const sub = dir_path[0..idx];
                if (sub.len > 0) {
                    const z = try allocZ(alloc, sub);
                    const rc = std.c.mkdir(z, 0o755);
                    freeZ(alloc, z, sub.len);
                    if (rc != 0) {
                        const err_no = std.c._errno().*;
                        if (err_no != @intFromEnum(std.c.E.EXIST)) {
                            ok = false;
                            break;
                        }
                    }
                }
            }
            idx += 1;
        }
        if (ok) return;
    }
    return TempfileError.IoError;
}

/// Remove empty parent directories upward from `dir_to_delete` stopping before `boundary`.
pub fn removeEmptyUpwardUntil(alloc: std.mem.Allocator, dir_to_delete: []const u8, boundary: []const u8) {
    let cur = dir_to_delete;
    while (cur.len > boundary.len) {
        if (std.mem.eql(u8, cur, boundary)) break;
        const z = allocZ(alloc, cur) catch break;
        const rc = std.c.rmdir(z);
        freeZ(alloc, z, cur.len);
        if (rc != 0) break;
        cur = parentPath(cur) orelse break;
    }
}

/// Controls how `gix-tempfile` handles the parent directory of a new tempfile.
pub enum ContainingDirectoryKind { Exists, CreateAllRaceProof }

pub struct ContainingDirectory {
    pub kind: ContainingDirectoryKind = ContainingDirectoryKind.Exists;
    pub retries: Retries = Retries.default();
    pub shared_repository_permissions: SharedPermissions = SharedPermissions.umask();

    pub static fn exists(): ContainingDirectory {
        return ContainingDirectory { kind: ContainingDirectoryKind.Exists };
    }

    pub static fn createAllRaceProof(retries: Retries, shared_perms: SharedPermissions): ContainingDirectory {
        return ContainingDirectory {
            kind: ContainingDirectoryKind.CreateAllRaceProof,
            retries: retries,
            shared_repository_permissions: shared_perms,
        };
    }

    pub fn resolve(alloc: std.mem.Allocator, dir_path: []const u8): !void {
        if (_.kind == ContainingDirectoryKind.Exists or dir_path.len == 0) return;
        try createDirAll(alloc, dir_path, _.retries);
    }
}

/// Strategy for cleaning up the tempfile and optionally empty parent directories.
pub enum AutoRemoveKind { Tempfile, TempfileAndEmptyParentDirectoriesUntil }

pub struct AutoRemove {
    pub kind: AutoRemoveKind = AutoRemoveKind.Tempfile;
    pub boundary_directory: ([]u8)? = null;

    pub static fn tempfile(): AutoRemove {
        return AutoRemove { kind: AutoRemoveKind.Tempfile, boundary_directory: null };
    }

    pub static fn tempfileAndEmptyParentsUntil(alloc: std.mem.Allocator, boundary: []const u8): !AutoRemove {
        const duped = alloc.dupe(u8, boundary) catch return TempfileError.OutOfMemory;
        return AutoRemove {
            kind: AutoRemoveKind.TempfileAndEmptyParentDirectoriesUntil,
            boundary_directory: duped,
        };
    }

    pub fn executeBestEffort(alloc: std.mem.Allocator, dir_to_delete: []const u8) {
        if (_.kind != AutoRemoveKind.TempfileAndEmptyParentDirectoriesUntil) return;
        if (boundary := _.boundary_directory) {
            removeEmptyUpwardUntil(alloc, dir_to_delete, boundary);
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (boundary := _.boundary_directory) {
            alloc.free(boundary);
            _.boundary_directory = null;
        }
    }
}

pub enum HandleMode { Writable, Closed }
pub enum SeekFrom { Start, Current, End }

/// Return the current OS process identifier for fork-safe ownership tracking.
pub fn currentProcessId(): u32 {
    if (builtin.os.tag == .linux) {
        return @intCast(std.os.linux.getpid());
    }
    return @intCast(std.c.getpid());
}

/// Map C `errno` to `TempfileError`.
pub fn mapErrno(err_no: c_int): TempfileError {
    if (err_no == @intFromEnum(std.c.E.EXIST)) return TempfileError.AlreadyExists;
    if (err_no == @intFromEnum(std.c.E.NOENT) or err_no == @intFromEnum(std.c.E.NOTDIR)) return TempfileError.NotFound;
    if (err_no == @intFromEnum(std.c.E.ACCES) or err_no == @intFromEnum(std.c.E.PERM)) return TempfileError.PermissionDenied;
    if (err_no == @intFromEnum(std.c.E.ISDIR)) return TempfileError.IsDirectory;
    if (err_no == @intFromEnum(std.c.E.XDEV)) return TempfileError.CrossDevice;
    return TempfileError.IoError;
}

/// Rename `src_path` to `dst_path` atomically using `std.c.rename`.
pub fn cRename(alloc: std.mem.Allocator, src_path: []const u8, dst_path: []const u8): !void {
    const zs = try allocZ(alloc, src_path);
    defer freeZ(alloc, zs, src_path.len);
    const zd = try allocZ(alloc, dst_path);
    defer freeZ(alloc, zd, dst_path.len);
    if (std.c.rename(zs, zd) != 0) {
        return mapErrno(std.c._errno().*);
    }
}

/// Unlink a file path via `std.c.unlink` (best-effort).
pub fn cUnlink(alloc: std.mem.Allocator, path: []const u8) {
    const z = allocZ(alloc, path) catch return;
    defer freeZ(alloc, z, path.len);
    * = std.c.unlink(z);
}

/// Shared low-level fd I/O helpers used by both `NamedTempFile` and `WritableHandle`.
pub fn fdWrite(fd: c_int, buf: []const u8): !usize {
    if (fd < 0) return TempfileError.AlreadyClosed;
    const rc = std.c.write(fd, buf.ptr, buf.len);
    if (rc < 0) return mapErrno(std.c._errno().*);
    return @intCast(rc);
}

pub fn fdWriteAll(fd: c_int, buf: []const u8): !void {
    let offset: usize = 0;
    while (offset < buf.len) {
        const n = try fdWrite(fd, buf[offset..]);
        if (n == 0) return TempfileError.IoError;
        offset += n;
    }
}

pub fn fdRead(fd: c_int, buf: []u8): !usize {
    if (fd < 0) return TempfileError.AlreadyClosed;
    const rc = std.c.read(fd, buf.ptr, buf.len);
    if (rc < 0) return mapErrno(std.c._errno().*);
    return @intCast(rc);
}

pub fn fdFlush(fd: c_int): !void {
    if (fd < 0) return TempfileError.AlreadyClosed;
    if (std.c.fsync(fd) != 0) return mapErrno(std.c._errno().*);
}

pub fn fdSeek(fd: c_int, origin: SeekFrom, offset: i64): !u64 {
    if (fd < 0) return TempfileError.AlreadyClosed;
    const whence: c_int = switch (origin) {
        .Start => std.c.SEEK.SET,
        .Current => std.c.SEEK.CUR,
        .End => std.c.SEEK.END,
    };
    const rc = std.c.lseek(fd, @intCast(offset), whence);
    if (rc < 0) return mapErrno(std.c._errno().*);
    return @intCast(rc);
}

/// An owned temporary path that deletes itself on `deinit()` unless persisted or disabled.
pub struct TempPath {
    pub path: []u8;
    pub alloc: std.mem.Allocator;
    pub disable_cleanup: bool = false;

    pub fn asPath(): []const u8 { return _.path; }

    pub fn persist(*_, dest_path: []const u8): !void {
        try cRename(_.alloc, _.path, dest_path);
        _.disable_cleanup = true;
    }

    pub fn deinit(*_) {
        if (!_.disable_cleanup and _.path.len > 0) cUnlink(_.alloc, _.path);
        if (_.path.len > 0) {
            _.alloc.free(_.path);
            _.path = emptyMutBytes();
        }
    }
}

/// An open named temporary file with an owned path and POSIX file descriptor.
pub struct NamedTempFile {
    pub fd: c_int;
    pub path: []u8;
    pub alloc: std.mem.Allocator;
    pub disable_cleanup: bool = false;

    pub fn asPath(): []const u8 { return _.path; }
    pub fn write(*_, buf: []const u8): !usize { return fdWrite(_.fd, buf); }
    pub fn writeAll(*_, buf: []const u8): !void { return fdWriteAll(_.fd, buf); }
    pub fn read(*_, buf: []u8): !usize { return fdRead(_.fd, buf); }
    pub fn flush(*_): !void { return fdFlush(_.fd); }
    pub fn seek(*_, origin: SeekFrom, offset: i64): !u64 { return fdSeek(_.fd, origin, offset); }

    pub fn intoTempPath(*_): TempPath {
        if (_.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = INVALID_FD;
        }
        const p = _.path;
        const dc = _.disable_cleanup;
        _.path = emptyMutBytes();
        _.disable_cleanup = true;
        return TempPath { path: p, alloc: _.alloc, disable_cleanup: dc };
    }

    pub fn persist(*_, dest_path: []const u8): !c_int {
        try cRename(_.alloc, _.path, dest_path);
        _.disable_cleanup = true;
        const out_fd = _.fd;
        _.fd = INVALID_FD;
        if (_.path.len > 0) {
            _.alloc.free(_.path);
            _.path = emptyMutBytes();
        }
        return out_fd;
    }

    pub fn deinit(*_) {
        if (_.fd >= 0) { * = std.c.close(_.fd); _.fd = INVALID_FD; }
        if (!_.disable_cleanup and _.path.len > 0) cUnlink(_.alloc, _.path);
        if (_.path.len > 0) { _.alloc.free(_.path); _.path = emptyMutBytes(); }
    }
}

/// Internal fork-safe registered tempfile entry stored in the global registry.
pub struct ForksafeTempfile {
    pub fd: c_int;
    pub path: []u8;
    pub zpath: [*:0]u8;
    pub alloc: std.mem.Allocator;
    pub cleanup: AutoRemove;
    pub mode: HandleMode;
    pub owning_process_id: u32;

    pub static fn init(
        alloc: std.mem.Allocator,
        fd: c_int,
        path: []u8,
        zpath: [*:0]u8,
        cleanup: AutoRemove,
        mode: HandleMode,
    ): ForksafeTempfile {
        let actual_fd = fd;
        if (mode == HandleMode.Closed and actual_fd >= 0) {
            * = std.c.close(actual_fd);
            actual_fd = INVALID_FD;
        }
        return ForksafeTempfile {
            fd: actual_fd,
            path: path,
            zpath: zpath,
            alloc: alloc,
            cleanup: cleanup,
            mode: mode,
            owning_process_id: currentProcessId(),
        };
    }

    pub fn closeFd(*_) {
        if (_.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = INVALID_FD;
        }
        _.mode = HandleMode.Closed;
    }

    pub fn persist(*_, dest_path: []const u8): !(c_int?) {
        try cRename(_.alloc, _.path, dest_path);
        const maybe_fd: c_int? = if (_.fd >= 0) _.fd else null;
        _.fd = INVALID_FD;
        if (_.path.len > 0) {
            freeZ(_.alloc, _.zpath, _.path.len);
            _.alloc.free(_.path);
            _.path = emptyMutBytes();
        }
        _.cleanup.deinit(_.alloc);
        return maybe_fd;
    }

    pub fn intoNamedTempFile(*_): NamedTempFile? {
        if (_.mode != HandleMode.Writable) return null;
        if (_.path.len > 0) freeZ(_.alloc, _.zpath, _.path.len);
        const ntf = NamedTempFile { fd: _.fd, path: _.path, alloc: _.alloc, disable_cleanup: false };
        _.fd = INVALID_FD;
        _.path = emptyMutBytes();
        _.cleanup.deinit(_.alloc);
        return ntf;
    }

    pub fn intoTempPath(*_): TempPath {
        if (_.fd >= 0) { * = std.c.close(_.fd); _.fd = INVALID_FD; }
        if (_.path.len > 0) freeZ(_.alloc, _.zpath, _.path.len);
        const tp = TempPath { path: _.path, alloc: _.alloc, disable_cleanup: false };
        _.path = emptyMutBytes();
        _.cleanup.deinit(_.alloc);
        return tp;
    }

    pub fn dropImpl(*_) {
        if (_.fd >= 0) { * = std.c.close(_.fd); _.fd = INVALID_FD; }
        if (_.path.len > 0) {
            * = std.c.unlink(_.zpath);
            if (p := parentPath(_.path)) { if (p.len > 0) _.cleanup.executeBestEffort(_.alloc, p); }
            freeZ(_.alloc, _.zpath, _.path.len);
            _.alloc.free(_.path);
            _.path = emptyMutBytes();
        }
        _.cleanup.deinit(_.alloc);
    }

    /// Async-signal-safe drop: flush/close fd and unlink pre-allocated NUL-terminated path without freeing memory.
    pub fn dropWithoutDeallocation(*_) {
        if (_.fd >= 0) { * = std.c.fsync(_.fd); * = std.c.close(_.fd); _.fd = INVALID_FD; }
        if (_.path.len > 0) { * = std.c.unlink(_.zpath); _.path = emptyMutBytes(); }
    }
}

/// Create a new file exclusively at the exact path `zpath`.
pub fn createExclusiveAtZ(zpath: [*:0]const u8, perm_mode: u32): !c_int {
    const flags: std.c.O = .{ .ACCMODE = .RDWR, .CREAT = true, .EXCL = true };
    const fd = std.c.open(zpath, flags, @as(std.c.mode_t, @intCast(perm_mode)));
    if (fd < 0) return mapErrno(std.c._errno().*);
    return fd;
}

let RAND_COUNTER: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

pub struct CreatedRandom {
    pub fd: c_int;
    pub path: []u8;
    pub zpath: [*:0]u8;
}

/// Create a new file with a non-clashing random suffix inside `dir_path`.
pub fn createRandomIn(
    alloc: std.mem.Allocator,
    dir_path: []const u8,
    perm_mode: u32,
): !CreatedRandom {
    const alphabet = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    let seed: u64 = RAND_COUNTER.fetchAdd(1, .monotonic) *% 0x9E3779B97F4A7C15;
    seed ^= @as(u64, currentProcessId()) *% 0xBF58476D1CE4E5B9;

    for (_attempt of 0..MAX_RANDOM_ATTEMPTS) {
        let name_buf: [16]u8 = undefined;
        name_buf[0] = '.';
        name_buf[1] = 't';
        name_buf[2] = 'm';
        name_buf[3] = 'p';
        for (j of 4..16) {
            seed +%= 0x9E3779B97F4A7C15;
            let z = seed;
            z = (z ^ (z >> 30)) *% 0xBF58476D1CE4E5B9;
            z = (z ^ (z >> 27)) *% 0x94D049BB133111EB;
            z = z ^ (z >> 31);
            name_buf[j] = alphabet[@as(usize, @intCast(z % alphabet.len))];
        }
        const candidate = try joinPath(alloc, dir_path, name_buf[0..16]);
        const zcand = allocZ(alloc, candidate) catch {
            alloc.free(candidate);
            return TempfileError.OutOfMemory;
        };
        const fd = createExclusiveAtZ(zcand, perm_mode) catch (e) {
            freeZ(alloc, zcand, candidate.len);
            alloc.free(candidate);
            if (e == TempfileError.AlreadyExists) continue;
            return e;
        };
        return CreatedRandom { fd: fd, path: candidate, zpath: zcand };
    }
    return TempfileError.AlreadyExists;
}
