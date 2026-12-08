// Windows API compatibility types, constants, and fs-err path-contextualized wrappers
// mirroring upstream `src/windows.rs`, `src/windows/sync_impl.rs`, and `src/file_ext/*`.
const std = @import("std");
import { FsStats, saturatingMulU64 } from "./fs_stats.cp";
import { Fs4Error, IoError, IoErrorKind, TryLockError, TryLockResult } from "./try_lock_error.cp";
import { Fs4File, FileLockGuard, LockMode } from "./file_ext.cp";

/// Win32 `LockFileEx` flags (matching `windows_sys::Win32::Storage::FileSystem`).
pub const LOCKFILE_FAIL_IMMEDIATELY: u32 = 0x0000_0001;
pub const LOCKFILE_EXCLUSIVE_LOCK: u32 = 0x0000_0002;

/// Win32 `ERROR_LOCK_VIOLATION` and `ERROR_IO_PENDING` codes.
pub const WIN32_ERROR_LOCK_VIOLATION: u32 = 33;
pub const WIN32_ERROR_SHARING_VIOLATION: u32 = 32;
pub const WIN32_ERROR_IO_PENDING: u32 = 997;

/// Win32 `FILE_ALLOCATION_INFO` struct layout used by `SetFileInformationByHandle`.
pub const WinFileAllocationInfo = extern struct {
    allocation_size: i64,
};

/// Win32 `FILE_STANDARD_INFO` struct layout used by `GetFileInformationByHandleEx`.
pub const WinFileStandardInfo = extern struct {
    allocation_size: i64,
    end_of_file: i64,
    number_of_links: u32,
    delete_pending: u8,
    directory: u8,
    _pad: u16,

    pub fn allocatedBytes(): u64 {
        return if (_.allocation_size > 0) @intCast(_.allocation_size) else 0;
    }

    pub fn logicalSize(): u64 {
        return if (_.end_of_file > 0) @intCast(_.end_of_file) else 0;
    }
};

/// Win32 `OVERLAPPED` structure layout for byte-range locking (`LockFileEx` / `UnlockFileEx`).
pub const WinOverlapped = extern struct {
    internal: usize,
    internal_high: usize,
    offset: u32,
    offset_high: u32,
    h_event: usize,

    pub static fn zero(): WinOverlapped {
        return WinOverlapped {
            internal: 0,
            internal_high: 0,
            offset: 0,
            offset_high: 0,
            h_event: 0,
        };
    }

    pub static fn atOffset(byte_offset: u64): WinOverlapped {
        return WinOverlapped {
            internal: 0,
            internal_high: 0,
            offset: @truncate(byte_offset),
            offset_high: @truncate(byte_offset >> 32),
            h_event: 0,
        };
    }

    pub fn fullOffset(): u64 {
        return (@as(u64, _.offset_high) << 32) | @as(u64, _.offset);
    }
};

/// Compute `FsStats` from Win32 `GetDiskFreeSpaceExW` + `GetDiskFreeSpaceW` outputs
/// (mirrors `fs4::windows::statvfs`).
pub fn statsFromWin32DiskSpace(
    free_bytes_available: u64,
    total_number_of_bytes: u64,
    total_number_of_free_bytes: u64,
    sectors_per_cluster: u32,
    bytes_per_sector: u32,
): FsStats {
    const granularity = saturatingMulU64(@as(u64, sectors_per_cluster), @as(u64, bytes_per_sector));
    return FsStats.init(
        total_number_of_free_bytes,
        free_bytes_available,
        total_number_of_bytes,
        granularity,
    );
}

/// Map a Win32 lock error code to `TryLockError` (matching `fs4::windows::try_lock_error`).
pub fn win32ErrorToTryLockError(win_err: u32): TryLockError {
    if (win_err == WIN32_ERROR_LOCK_VIOLATION || win_err == WIN32_ERROR_SHARING_VIOLATION) {
        return TryLockError.wouldBlock();
    }
    return TryLockError.fromIoError(IoError.fromRawOsError(@intCast(win_err)));
}

/// Compute `LockFileEx` flags for shared/exclusive and blocking/non-blocking modes.
pub fn win32LockFlags(exclusive: bool, non_blocking: bool): u32 {
    let flags: u32 = 0;
    if (exclusive) {
        flags |= LOCKFILE_EXCLUSIVE_LOCK;
    }
    if (non_blocking) {
        flags |= LOCKFILE_FAIL_IMMEDIATELY;
    }
    return flags;
}

/// Byte-range lock request descriptor (for range-lock simulation and cross-platform API parity).
pub struct ByteRangeLock {
    offset: u64,
    length: u64,
    mode: LockMode,

    pub static fn wholeFile(mode: LockMode): ByteRangeLock {
        return ByteRangeLock {
            offset: 0,
            length: std.math.maxInt(u64),
            mode: mode,
        };
    }

    pub static fn range(offset: u64, length: u64, mode: LockMode): ByteRangeLock {
        return ByteRangeLock {
            offset: offset,
            length: length,
            mode: mode,
        };
    }

    /// Returns `true` if two byte ranges overlap.
    pub fn overlaps(other: ByteRangeLock): bool {
        if (_.length == 0 || other.length == 0) {
            return false;
        }
        const a_end = _.offset +| _.length;
        const b_end = other.offset +| other.length;
        return _.offset < b_end && other.offset < a_end;
    }

    /// Returns `true` if `other` conflicts with this lock (overlapping and at least one exclusive).
    pub fn conflictsWith(other: ByteRangeLock): bool {
        if (!_.overlaps(other)) {
            return false;
        }
        return _.mode == LockMode.exclusive || other.mode == LockMode.exclusive;
    }
}

/// Path-contextualized file handle mirroring `fs_err2::File` / `fs_err3::File` integration in fs4.
/// Preserves the path alongside the underlying `Fs4File` for richer diagnostic messages.
pub struct PathAwareFile {
    inner: Fs4File,
    path_buf: [512]u8,
    path_len: usize,

    static fn make(inner: Fs4File, path: []const u8): PathAwareFile {
        let buf: [512]u8 = std.mem.zeroes([512]u8);
        const n = if (path.len < 512) path.len else 512;
        @memcpy(buf[0..n], path[0..n]);
        return PathAwareFile {
            inner: inner,
            path_buf: buf,
            path_len: n,
        };
    }

    pub static fn open(path: []const u8): !PathAwareFile {
        const f = try Fs4File.open(path);
        return PathAwareFile.make(f, path);
    }

    pub static fn create(path: []const u8): !PathAwareFile {
        const f = try Fs4File.create(path);
        return PathAwareFile.make(f, path);
    }

    pub static fn openReadWrite(path: []const u8): !PathAwareFile {
        const f = try Fs4File.openReadWrite(path);
        return PathAwareFile.make(f, path);
    }

    pub fn pathSlice(*_): []const u8 {
        return _.path_buf[0.._.path_len];
    }

    pub fn rawFd(): i32 {
        return _.inner.rawFd();
    }

    pub fn close(*_) {
        _.inner.close();
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn allocatedSize(): !u64 {
        return try _.inner.allocatedSize();
    }

    pub fn allocate(len: u64): !void {
        try _.inner.allocate(len);
    }

    pub fn setLen(len: u64): !void {
        try _.inner.setLen(len);
    }

    pub fn lock(): !void {
        try _.inner.lock();
    }

    pub fn lockExclusive(): !void {
        try _.inner.lockExclusive();
    }

    pub fn lockShared(): !void {
        try _.inner.lockShared();
    }

    pub fn tryLock(): TryLockResult {
        return _.inner.tryLock();
    }

    pub fn tryLockExclusive(): TryLockResult {
        return _.inner.tryLockExclusive();
    }

    pub fn tryLockShared(): TryLockResult {
        return _.inner.tryLockShared();
    }

    pub fn unlock(): !void {
        try _.inner.unlock();
    }

    pub fn lockGuard(): !FileLockGuard {
        return try _.inner.lockGuard();
    }

    pub fn lockSharedGuard(): !FileLockGuard {
        return try _.inner.lockSharedGuard();
    }

    /// Format a path-contextualized error message (matching `fs-err` diagnostics).
    pub fn formatOpError(*_, alloc: std.mem.Allocator, op: []const u8, err: IoError): ![]u8 {
        return try std.fmt.allocPrint(
            alloc,
            "failed to {s} file `{s}`: {s}",
            .{ op, _.pathSlice(), err.message() },
        );
    }
}
