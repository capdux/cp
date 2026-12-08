// Source: crates.io/fs4@1.1.1 (https://github.com/al8n/fs4, MIT OR Apache-2.0) | Upstream LOC: 1817 -> CP LOC: 1555 (85.6%)
// Cross-platform file locks, file allocation, and filesystem statistics (port of crates.io/fs4).

import { FsStats } from "./fs_stats.cp";
import { TryLockResult } from "./try_lock_error.cp";
import {
    statvfsPath,
    lockSharedFd,
    lockExclusiveFd,
    tryLockSharedFd,
    tryLockExclusiveFd,
    unlockFd,
    allocatedSizeFd,
    allocateFd,
    setLenFd,
    removeFilePath,
} from "./unix.cp";

export {
    IoErrorKind,
    Fs4Error,
    IoError,
    TryLockErrorTag,
    TryLockError,
    TryLockResult,
    errnoToKind,
    linuxErrnoToFs4Error,
    kindDescription,
    lockContendedError,
} from "./try_lock_error.cp";

export {
    FsStats,
    saturatingMulU64,
    statsFromBlocks,
} from "./fs_stats.cp";

export {
    LOCK_SH,
    LOCK_EX,
    LOCK_NB,
    LOCK_UN,
    FlockOperation,
    LinuxStatfs,
    FileMeta,
    flockFd,
    tryFlockFd,
    lockSharedFd,
    lockExclusiveFd,
    tryLockSharedFd,
    tryLockExclusiveFd,
    unlockFd,
    statvfsPath,
    fstatxFd,
    allocatedSizeFd,
    allocateFd,
    setLenFd,
    openReadWriteFd,
    openReadOnlyFd,
    closeFd,
    removeFilePath,
} from "./unix.cp";

export {
    LockMode,
    FileLockGuard,
    Fs4File,
    RuntimeBackend,
    AsyncFileExt,
    AdvisoryLockEntry,
    AdvisoryLockTable,
} from "./file_ext.cp";

export {
    LOCKFILE_FAIL_IMMEDIATELY,
    LOCKFILE_EXCLUSIVE_LOCK,
    WIN32_ERROR_LOCK_VIOLATION,
    WIN32_ERROR_SHARING_VIOLATION,
    WIN32_ERROR_IO_PENDING,
    WinFileAllocationInfo,
    WinFileStandardInfo,
    WinOverlapped,
    statsFromWin32DiskSpace,
    win32ErrorToTryLockError,
    win32LockFlags,
    ByteRangeLock,
    PathAwareFile,
} from "./windows_compat.cp";

// --- Top-level filesystem statistics functions (matching `fs4::*`) ---

/// Get the stats of the file system containing the provided path.
pub fn statvfs(path: []const u8): !FsStats {
    return try statvfsPath(path);
}

/// Get the number of free bytes in the file system containing the provided path.
pub fn freeSpace(path: []const u8): !u64 {
    const st = try statvfsPath(path);
    return st.freeSpace();
}

/// Get the available space in bytes to non-privileged users in the file system containing `path`.
pub fn availableSpace(path: []const u8): !u64 {
    const st = try statvfsPath(path);
    return st.availableSpace();
}

/// Get the total space in bytes in the file system containing the provided path.
pub fn totalSpace(path: []const u8): !u64 {
    const st = try statvfsPath(path);
    return st.totalSpace();
}

/// Get the filesystem's disk space allocation granularity in bytes (block/fragment size).
pub fn allocationGranularity(path: []const u8): !u64 {
    const st = try statvfsPath(path);
    return st.allocationGranularity();
}

// --- Top-level file lock & allocation convenience functions ---

/// Acquire a blocking exclusive lock on raw file descriptor `fd`.
pub fn lockFile(fd: i32): !void {
    try lockExclusiveFd(fd);
}

/// Acquire a blocking shared lock on raw file descriptor `fd`.
pub fn lockFileShared(fd: i32): !void {
    try lockSharedFd(fd);
}

/// Non-blocking exclusive lock attempt on raw file descriptor `fd`.
pub fn tryLockFile(fd: i32): TryLockResult {
    return tryLockExclusiveFd(fd);
}

/// Non-blocking shared lock attempt on raw file descriptor `fd`.
pub fn tryLockFileShared(fd: i32): TryLockResult {
    return tryLockSharedFd(fd);
}

/// Release any `flock(2)` lock held on raw file descriptor `fd`.
pub fn unlockFile(fd: i32): !void {
    try unlockFd(fd);
}

/// Return physical disk bytes allocated to raw file descriptor `fd`.
pub fn allocatedSizeFile(fd: i32): !u64 {
    return try allocatedSizeFd(fd);
}

/// Pre-allocate disk space so raw file descriptor `fd` has at least `len` bytes.
pub fn allocateFile(fd: i32, len: u64): !void {
    try allocateFd(fd, len);
}

/// Set logical length of raw file descriptor `fd`.
pub fn truncateFile(fd: i32, len: u64): !void {
    try setLenFd(fd, len);
}

/// Delete a file at `path`.
pub fn removeFile(path: []const u8): !void {
    try removeFilePath(path);
}
