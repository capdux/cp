// Source: crates.io/fslock@0.2.1 (https://github.com/brunoczim/fslock, MIT) | Upstream LOC: 1603 -> CP LOC: 1384 (86.3%)
// Cross-platform advisory file locking (`LockFile`: open, lock, lockWithPid, tryLock, tryLockWithPid, unlock, ownsLock).

import {
    FileDesc,
    Pid,
    FsLockError,
    OsError,
    INVALID_FD,
    DEFAULT_OPEN_MODE,
    open as sysOpen,
    openWithMode as sysOpenWithMode,
    lock as sysLock,
    lockShared as sysLockShared,
    tryLock as sysTryLock,
    tryLockShared as sysTryLockShared,
    unlock as sysUnlock,
    truncate as sysTruncate,
    writeAll as sysWriteAll,
    readFromStart as sysReadFromStart,
    fsync as sysFsync,
    close as sysClose,
    pid as sysPid,
    asCapFd,
    mapErrnoToFsLockError,
    mapFdLockError,
    probePosixErrorCode,
} from "./unix.cp";
import {
    OsStr,
    OsString,
    EitherOsStr,
    EitherOsStrKind,
    OsStringError,
    validatePathNoInteriorNul,
    makeOsStr,
    copyPathToStackBuf,
} from "./string.cp";
import {
    BUF_SIZE,
    Adapter,
    Writer,
} from "./fmt.cp";
import {
    WinOverlapped,
    WinOpenParams,
    WinLockParams,
    WinWideString,
    WIN_GENERIC_READ,
    WIN_GENERIC_WRITE,
    WIN_FILE_SHARE_READ,
    WIN_FILE_SHARE_WRITE,
    WIN_FILE_SHARE_DELETE,
    WIN_OPEN_ALWAYS,
    WIN_FILE_ATTRIBUTE_NORMAL,
    WIN_LOCKFILE_FAIL_IMMEDIATELY,
    WIN_LOCKFILE_EXCLUSIVE_LOCK,
    WIN_ERROR_LOCK_VIOLATION,
    WIN_ERROR_IO_PENDING,
    mapWin32Error,
    isWin32WouldBlock,
    isWindowsTarget,
} from "./windows.cp";

const std = @import("std");

export {
    FileDesc,
    Pid,
    FsLockError,
    OsError,
    INVALID_FD,
    DEFAULT_OPEN_MODE,
    OsStr,
    OsString,
    EitherOsStr,
    EitherOsStrKind,
    OsStringError,
    validatePathNoInteriorNul,
    makeOsStr,
    copyPathToStackBuf,
    BUF_SIZE,
    Adapter,
    Writer,
    WinOverlapped,
    WinOpenParams,
    WinLockParams,
    WinWideString,
    WIN_GENERIC_READ,
    WIN_GENERIC_WRITE,
    WIN_FILE_SHARE_READ,
    WIN_FILE_SHARE_WRITE,
    WIN_FILE_SHARE_DELETE,
    WIN_OPEN_ALWAYS,
    WIN_FILE_ATTRIBUTE_NORMAL,
    WIN_LOCKFILE_FAIL_IMMEDIATELY,
    WIN_LOCKFILE_EXCLUSIVE_LOCK,
    WIN_ERROR_LOCK_VIOLATION,
    WIN_ERROR_IO_PENDING,
    mapWin32Error,
    isWin32WouldBlock,
    isWindowsTarget,
    asCapFd,
    mapErrnoToFsLockError,
    mapFdLockError,
    probePosixErrorCode,
};

/// A handle to a file that is lockable via OS advisory file locks.
/// Does not delete the file when closed. Locks are per-handle on all platforms.
/// Call `deinit()` (via `defer lock.deinit()`) to automatically unlock and close the handle.
pub struct LockFile {
    locked: bool = false,
    desc: FileDesc = INVALID_FD,
    closed: bool = false,

    /// Open (or create) a file at `path` for advisory locking.
    /// Rejects paths containing interior NUL bytes; a single trailing NUL is permitted.
    pub static fn open(path: []const u8): FsLockError!LockFile {
        const fd = try sysOpen(path);
        return LockFile {
            locked: false,
            desc: fd,
            closed: false,
        };
    }

    /// Open a lock file from an `OsStr`.
    pub static fn openOsStr(path: OsStr): FsLockError!LockFile {
        return try LockFile.open(path.asBytes());
    }

    /// Open a lock file with explicit POSIX file permissions mode (e.g. `0o600`).
    pub static fn openWithMode(path: []const u8, mode: u32): FsLockError!LockFile {
        const fd = try sysOpenWithMode(path, mode);
        return LockFile {
            locked: false,
            desc: fd,
            closed: false,
        };
    }

    /// Return the underlying raw OS file descriptor.
    pub fn rawFd(): FileDesc {
        return _.desc;
    }

    /// Return whether this handle is still open.
    pub fn isOpen(): bool {
        return !_.closed && _.desc >= 0;
    }

    /// Return whether this file handle currently owns the advisory lock.
    pub fn ownsLock(): bool {
        return _.locked;
    }

    /// Acquire an exclusive advisory lock, blocking while another handle owns the lock.
    /// Returns `FsLockError.AlreadyLocked` if this handle already owns the lock.
    pub fn lock(*_): FsLockError!void {
        if (_.closed || _.desc < 0) return FsLockError.InvalidDescriptor;
        if (_.locked) return FsLockError.AlreadyLocked;
        try sysLock(_.desc);
        _.locked = true;
    }

    /// Acquire a shared (reader) advisory lock, blocking until available.
    pub fn lockShared(*_): FsLockError!void {
        if (_.closed || _.desc < 0) return FsLockError.InvalidDescriptor;
        if (_.locked) return FsLockError.AlreadyLocked;
        try sysLockShared(_.desc);
        _.locked = true;
    }

    /// Acquire an exclusive advisory lock and write this process's PID into the file.
    /// The PID content is truncated on `unlock()`.
    pub fn lockWithPid(*_): FsLockError!void {
        try _.lock();
        _.writeCurrentPid() catch |e| {
            _.unlock() catch {};
            return e;
        };
    }

    /// Attempt to acquire an exclusive advisory lock without blocking.
    /// Returns `true` if acquired, `false` if already held by another handle/process.
    pub fn tryLock(*_): FsLockError!bool {
        if (_.closed || _.desc < 0) return FsLockError.InvalidDescriptor;
        if (_.locked) return FsLockError.AlreadyLocked;
        const acquired = try sysTryLock(_.desc);
        if (acquired) {
            _.locked = true;
        }
        return acquired;
    }

    /// Attempt to acquire a shared advisory lock without blocking.
    pub fn tryLockShared(*_): FsLockError!bool {
        if (_.closed || _.desc < 0) return FsLockError.InvalidDescriptor;
        if (_.locked) return FsLockError.AlreadyLocked;
        const acquired = try sysTryLockShared(_.desc);
        if (acquired) {
            _.locked = true;
        }
        return acquired;
    }

    /// Non-blocking variant of `lockWithPid`: tries to acquire the lock and, if acquired,
    /// truncates the file and writes the current process's PID followed by a newline.
    pub fn tryLockWithPid(*_): FsLockError!bool {
        const acquired = try _.tryLock();
        if (!acquired) return false;
        _.writeCurrentPid() catch |e| {
            _.unlock() catch {};
            return e;
        };
        return true;
    }

    /// Truncate the file and write the current process PID line (`"<pid>\n"`).
    pub fn writeCurrentPid(*_): FsLockError!void {
        if (_.closed || _.desc < 0) return FsLockError.InvalidDescriptor;
        try sysTruncate(_.desc);
        const w = Writer.init(_.desc);
        try w.writePidLine(@as(i64, sysPid()));
    }

    /// Read and parse the PID currently stored in the lock file (if any).
    pub fn readPid(): FsLockError!Pid? {
        if (_.closed || _.desc < 0) return FsLockError.InvalidDescriptor;
        let buf: [64]u8 = undefined;
        const n = try sysReadFromStart(_.desc, &buf);
        const trimmed = std.mem.trim(u8, buf[0..n], " \t\r\n");
        if (trimmed.len == 0) return null;
        return std.fmt.parseInt(Pid, trimmed, 10) catch null;
    }

    /// Write arbitrary custom bytes to the lock file (truncating previous content and fsyncing).
    pub fn writeContent(*_, content: []const u8): FsLockError!void {
        if (_.closed || _.desc < 0) return FsLockError.InvalidDescriptor;
        if (!_.locked) return FsLockError.NotLocked;
        try sysTruncate(_.desc);
        try sysWriteAll(_.desc, content);
        try sysFsync(_.desc);
    }

    /// Read raw content currently stored in the lock file into `out`.
    pub fn readContent(out: []u8): FsLockError![]const u8 {
        if (_.closed || _.desc < 0) return FsLockError.InvalidDescriptor;
        const n = try sysReadFromStart(_.desc, out);
        return out[0..n];
    }

    /// Release the advisory lock and truncate the lock file.
    /// Returns `FsLockError.NotLocked` if this handle does not currently own the lock.
    pub fn unlock(*_): FsLockError!void {
        if (_.closed || _.desc < 0) return FsLockError.InvalidDescriptor;
        if (!_.locked) return FsLockError.NotLocked;
        _.locked = false;
        try sysUnlock(_.desc);
        try sysTruncate(_.desc);
    }

    /// Automatically unlock (if still locked) and close the underlying OS file descriptor.
    /// Mirrors Rust `impl Drop for LockFile`.
    pub fn deinit(*_) {
        if (_.closed) return;
        if (_.locked) {
            _.unlock() catch {};
        }
        if (_.desc >= 0) {
            sysClose(_.desc);
            _.desc = INVALID_FD;
        }
        _.closed = true;
    }

    /// Alias for `deinit()`.
    pub fn close(*_) {
        _.deinit();
    }
}

/// Return the current process ID (`fslock::sys::pid`).
pub fn currentPid(): Pid {
    return sysPid();
}

/// Scoped RAII helper that acquires a `LockFile` and releases it on `deinit()`.
pub struct ScopedLock {
    file: LockFile,

    /// Open `path` and immediately acquire an exclusive blocking lock.
    pub static fn acquire(path: []const u8): FsLockError!ScopedLock {
        let f = try LockFile.open(path);
        f.lock() catch |e| {
            f.deinit();
            return e;
        };
        return ScopedLock { file: f };
    }

    /// Open `path` and immediately acquire an exclusive lock with PID recorded.
    pub static fn acquireWithPid(path: []const u8): FsLockError!ScopedLock {
        let f = try LockFile.open(path);
        f.lockWithPid() catch |e| {
            f.deinit();
            return e;
        };
        return ScopedLock { file: f };
    }

    /// Open `path` and attempt a non-blocking exclusive lock; returns `null` if contended.
    pub static fn tryAcquire(path: []const u8): FsLockError!ScopedLock? {
        let f = try LockFile.open(path);
        const ok = f.tryLock() catch |e| {
            f.deinit();
            return e;
        };
        if (!ok) {
            f.deinit();
            return null;
        }
        return ScopedLock { file: f };
    }

    pub fn ownsLock(): bool {
        return _.file.ownsLock();
    }

    pub fn deinit(*_) {
        _.file.deinit();
    }
}
