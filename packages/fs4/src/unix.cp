// Unix/Linux backend for fs4: flock, statfs/statvfs, statx, fallocate, ftruncate.
const std = @import("std");
import { FsStats, statsFromBlocks } from "./fs_stats.cp";
import {
    Fs4Error,
    IoError,
    TryLockError,
    TryLockResult,
    linuxErrnoToFs4Error,
} from "./try_lock_error.cp";

/// POSIX `flock(2)` operation constants.
pub const LOCK_SH: i32 = 1;
pub const LOCK_EX: i32 = 2;
pub const LOCK_NB: i32 = 4;
pub const LOCK_UN: i32 = 8;

/// Typed `flock(2)` operations matching `rustix::fs::FlockOperation`.
pub enum FlockOperation {
    lock_shared,
    lock_exclusive,
    non_blocking_lock_shared,
    non_blocking_lock_exclusive,
    unlock,

    pub fn toFlags(): i32 {
        if (_ == FlockOperation.lock_shared) { return LOCK_SH; }
        if (_ == FlockOperation.lock_exclusive) { return LOCK_EX; }
        if (_ == FlockOperation.non_blocking_lock_shared) { return LOCK_SH | LOCK_NB; }
        if (_ == FlockOperation.non_blocking_lock_exclusive) { return LOCK_EX | LOCK_NB; }
        return LOCK_UN;
    }

    pub fn isNonBlocking(): bool {
        return _ == FlockOperation.non_blocking_lock_shared
            || _ == FlockOperation.non_blocking_lock_exclusive;
    }

    pub fn isExclusive(): bool {
        return _ == FlockOperation.lock_exclusive
            || _ == FlockOperation.non_blocking_lock_exclusive;
    }
}

/// Raw Linux `struct statfs` layout on 64-bit Linux (x86_64 / aarch64).
pub const LinuxStatfs = extern struct {
    f_type: i64,
    f_bsize: i64,
    f_blocks: u64,
    f_bfree: u64,
    f_bavail: u64,
    f_files: u64,
    f_ffree: u64,
    f_fsid: [2]i32,
    f_namelen: i64,
    f_frsize: i64,
    f_flags: i64,
    f_spare: [4]i64,
};

/// File metadata snapshot retrieved via Linux `statx(2)`.
pub struct FileMeta {
    size: u64,
    blocks: u64,
    blksize: u32,
    mode: u16,
    ino: u64,
    nlink: u32,

    /// Logical file size in bytes.
    pub fn len(): u64 {
        return _.size;
    }

    /// Number of 512-byte disk blocks allocated to the file.
    pub fn blockCount(): u64 {
        return _.blocks;
    }

    /// Allocated disk size in bytes (`blocks * 512`, saturating).
    pub fn allocatedBytes(): u64 {
        return _.blocks *| 512;
    }
}

/// Copy a path slice into a stack NUL-terminated buffer (`[4096]u8`).
fn copyPathZ(path: []const u8, buf: *[4096]u8): ![:0]const u8 {
    if (path.len >= 4095) {
        return Fs4Error.NameTooLong;
    }
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    return buf[0..path.len :0];
}

/// Execute a blocking `flock(2)` on raw file descriptor `fd`, retrying on `EINTR`.
pub fn flockFd(fd: i32, op: FlockOperation): !void {
    const flags = op.toFlags();
    while (true) {
        const rc = std.os.linux.flock(fd, flags);
        const e = std.os.linux.errno(rc);
        if (e == .SUCCESS) {
            return;
        }
        if (e == .INTR) {
            continue;
        }
        return linuxErrnoToFs4Error(e);
    }
}

/// Execute a non-blocking `flock(2)` on raw file descriptor `fd`, returning `TryLockResult`.
pub fn tryFlockFd(fd: i32, op: FlockOperation): TryLockResult {
    const flags = op.toFlags() | LOCK_NB;
    while (true) {
        const rc = std.os.linux.flock(fd, flags);
        const e = std.os.linux.errno(rc);
        if (e == .SUCCESS) {
            return TryLockResult.ok();
        }
        if (e == .INTR) {
            continue;
        }
        const raw_code: i32 = @intCast(@intFromEnum(e));
        return TryLockResult.fail(TryLockError.fromRawOsError(raw_code));
    }
}

/// Acquire a blocking shared (read) lock on `fd`.
pub fn lockSharedFd(fd: i32): !void {
    try flockFd(fd, FlockOperation.lock_shared);
}

/// Acquire a blocking exclusive (write) lock on `fd`.
pub fn lockExclusiveFd(fd: i32): !void {
    try flockFd(fd, FlockOperation.lock_exclusive);
}

/// Attempt to acquire a non-blocking shared lock on `fd`.
pub fn tryLockSharedFd(fd: i32): TryLockResult {
    return tryFlockFd(fd, FlockOperation.non_blocking_lock_shared);
}

/// Attempt to acquire a non-blocking exclusive lock on `fd`.
pub fn tryLockExclusiveFd(fd: i32): TryLockResult {
    return tryFlockFd(fd, FlockOperation.non_blocking_lock_exclusive);
}

/// Release any `flock(2)` lock held on `fd`.
pub fn unlockFd(fd: i32): !void {
    try flockFd(fd, FlockOperation.unlock);
}

/// Query filesystem statistics for `path` via Linux `statfs(2)` (equivalent to `statvfs`).
pub fn statvfsPath(path: []const u8): !FsStats {
    let zbuf: [4096]u8 = undefined;
    const zpath = try copyPathZ(path, &zbuf);
    let st: LinuxStatfs = std.mem.zeroes(LinuxStatfs);
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.syscall2(
            .statfs,
            @intFromPtr(zpath.ptr),
            @intFromPtr(&st),
        );
    }
    const e = std.os.linux.errno(rc);
    if (e != .SUCCESS) {
        return linuxErrnoToFs4Error(e);
    }
    const unit_raw: i64 = if (st.f_frsize > 0) st.f_frsize else st.f_bsize;
    const frsize: u64 = if (unit_raw > 0) @intCast(unit_raw) else 4096;
    return statsFromBlocks(frsize, st.f_blocks, st.f_bfree, st.f_bavail);
}

/// Query file metadata on an open file descriptor via Linux `statx(2)`.
pub fn fstatxFd(fd: i32): !FileMeta {
    let stx: std.os.linux.Statx = std.mem.zeroes(std.os.linux.Statx);
    let empty_buf: [1]u8 = [0];
    const rc = std.os.linux.statx(
        fd,
        empty_buf[0..0 :0].ptr,
        std.os.linux.AT.EMPTY_PATH,
        std.os.linux.STATX.BASIC_STATS,
        &stx,
    );
    const e = std.os.linux.errno(rc);
    if (e != .SUCCESS) {
        return linuxErrnoToFs4Error(e);
    }
    return FileMeta {
        size: stx.size,
        blocks: stx.blocks,
        blksize: stx.blksize,
        mode: stx.mode,
        ino: stx.ino,
        nlink: stx.nlink,
    };
}

/// Returns the allocated disk size in bytes for `fd` (`blocks * 512`), matching upstream `allocated_size`.
pub fn allocatedSizeFd(fd: i32): !u64 {
    const meta = try fstatxFd(fd);
    return meta.allocatedBytes();
}

/// Set the logical length of `fd` via `ftruncate(2)`.
pub fn setLenFd(fd: i32, len: u64): !void {
    const rc = std.os.linux.ftruncate(fd, @intCast(len));
    const e = std.os.linux.errno(rc);
    if (e != .SUCCESS) {
        return linuxErrnoToFs4Error(e);
    }
}

/// Pre-allocate disk space so `fd` has at least `len` bytes allocated.
/// Matches upstream `fs4::unix::sync_impl::allocate`:
/// - Short-circuits if already allocated >= `len` (extending logical EOF if needed).
/// - Uses Linux `fallocate(2)` with automatic fallback to `ftruncate(2)` when the
///   underlying filesystem does not support `fallocate` (`EOPNOTSUPP` / `ENOSYS`).
pub fn allocateFd(fd: i32, len: u64): !void {
    const meta = try fstatxFd(fd);
    if (meta.allocatedBytes() >= len) {
        if (meta.len() < len) {
            try setLenFd(fd, len);
        }
        return;
    }
    const rc = std.os.linux.fallocate(fd, 0, 0, @intCast(len));
    const e = std.os.linux.errno(rc);
    if (e == .SUCCESS) {
        return;
    }
    if (e == .OPNOTSUPP || e == .NOSYS) {
        if (len > meta.len()) {
            try setLenFd(fd, len);
        }
        return;
    }
    return linuxErrnoToFs4Error(e);
}

/// Open a file with read/write/create flags, returning the raw POSIX fd.
pub fn openReadWriteFd(path: []const u8, create: bool, truncate: bool): !i32 {
    let zbuf: [4096]u8 = undefined;
    const zpath = try copyPathZ(path, &zbuf);
    let flags: std.os.linux.O = .{
        .ACCMODE = .RDWR,
        .CREAT = create,
        .TRUNC = truncate,
        .CLOEXEC = true,
    };
    const rc = std.os.linux.open(zpath.ptr, flags, 0o644);
    const e = std.os.linux.errno(rc);
    if (e != .SUCCESS) {
        return linuxErrnoToFs4Error(e);
    }
    return @intCast(rc);
}

/// Open a file read-only, returning the raw POSIX fd.
pub fn openReadOnlyFd(path: []const u8): !i32 {
    let zbuf: [4096]u8 = undefined;
    const zpath = try copyPathZ(path, &zbuf);
    const flags: std.os.linux.O = .{
        .ACCMODE = .RDONLY,
        .CLOEXEC = true,
    };
    const rc = std.os.linux.open(zpath.ptr, flags, 0);
    const e = std.os.linux.errno(rc);
    if (e != .SUCCESS) {
        return linuxErrnoToFs4Error(e);
    }
    return @intCast(rc);
}

/// Close a raw POSIX file descriptor.
pub fn closeFd(fd: i32) {
    if (fd >= 0) {
        * = std.os.linux.close(fd);
    }
}

/// Remove a file at `path` via `unlinkat(2)`.
pub fn removeFilePath(path: []const u8): !void {
    let zbuf: [4096]u8 = undefined;
    const zpath = try copyPathZ(path, &zbuf);
    const rc = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, zpath.ptr, 0);
    const e = std.os.linux.errno(rc);
    if (e != .SUCCESS) {
        return linuxErrnoToFs4Error(e);
    }
}
