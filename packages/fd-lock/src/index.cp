// Source: crates.io/fd-lock@4.0.4 (https://github.com/yoshuawuyts/fd-lock, MIT OR Apache-2.0) | Upstream LOC: 742 -> CP LOC: 759 (102.3%)
// Advisory reader-writer locks for files and file descriptors.
//
// Advisory locks require participating processes/descriptors to opt in via
// flock/LockFileEx rather than enforcing mandatory kernel isolation.

const std = @import("std");
import { FD, O_RDONLY, O_RDWR, O_CREAT, O_CLOEXEC } from "cap:sys";
import {
    LockError,
    LockBackend,
    FlockOperation,
    WinOverlapped,
    WIN_LOCKFILE_FAIL_IMMEDIATELY,
    WIN_LOCKFILE_EXCLUSIVE_LOCK,
    WIN_ERROR_LOCK_VIOLATION,
    WIN_ERROR_INVALID_HANDLE,
    WIN_ERROR_ACCESS_DENIED,
    activeBackend,
    mapWindowsError,
    mapPosixErrno,
    extractRawFd,
    unixFlockOnce,
    unixFlockRetry,
    compatibleUnixLock,
    compatibleUnixUnlockQuiet,
    SysRwLock,
    SysReadGuard,
    SysWriteGuard,
    UnsupportedRwLock,
} from "./sys";

export {
    LockError,
    LockBackend,
    FlockOperation,
    WinOverlapped,
    WIN_LOCKFILE_FAIL_IMMEDIATELY,
    WIN_LOCKFILE_EXCLUSIVE_LOCK,
    WIN_ERROR_LOCK_VIOLATION,
    WIN_ERROR_INVALID_HANDLE,
    WIN_ERROR_ACCESS_DENIED,
    activeBackend,
    mapWindowsError,
    mapPosixErrno,
    extractRawFd,
    unixFlockOnce,
    unixFlockRetry,
    compatibleUnixLock,
    compatibleUnixUnlockQuiet,
    SysRwLock,
    SysReadGuard,
    SysWriteGuard,
    UnsupportedRwLock,
};

/// High-level lock acquisition mode.
pub enum LockMode {
    Shared,
    Exclusive,

    pub fn toBlockingOp(): FlockOperation {
        return switch (_) {
            .Shared => .LockShared,
            .Exclusive => .LockExclusive,
        };
    }

    pub fn toNonBlockingOp(): FlockOperation {
        return switch (_) {
            .Shared => .NonBlockingLockShared,
            .Exclusive => .NonBlockingLockExclusive,
        };
    }
}

/// Snapshot of a non-blocking lock probe result.
pub enum LockStatus {
    Unlocked,
    LockedByOther,
    InvalidDescriptor,
    Unsupported,
}

/// Advisory reader-writer lock for any file or descriptor handle `T`.
///
/// Mirrors `fd_lock::RwLock<T>`:
/// - Multiple readers may hold shared locks concurrently (`read` / `tryRead`).
/// - At most one writer may hold an exclusive lock (`write` / `tryWrite`).
/// - Returned RAII guards release the advisory lock on `deinit()` or explicit `unlock()`.
pub fn RwLock(comptime T: type): type {
    return struct {
        const Self = @This();
        lock: SysRwLock(T),

        /// Creates a new advisory `RwLock` wrapping `inner_val`.
        pub static fn init(inner_val: T): Self {
            return Self{
                lock: SysRwLock(T).init(inner_val),
            };
        }

        /// Alias for `init` matching Rust `RwLock::new`.
        pub static fn new(inner_val: T): Self {
            return Self.init(inner_val);
        }

        /// Returns the underlying raw OS file descriptor.
        pub fn rawFd(): i32 {
            return _.lock.rawFd();
        }

        /// Locks with shared read access, blocking until acquired.
        pub fn read(*_): LockError!RwLockReadGuard(T) {
            const g = try _.lock.read();
            return RwLockReadGuard(T).init(g);
        }

        /// Attempts to acquire shared read access without blocking.
        /// Returns `LockError.WouldBlock` if an exclusive lock is already held.
        pub fn tryRead(*_): LockError!RwLockReadGuard(T) {
            const g = try _.lock.tryRead();
            return RwLockReadGuard(T).init(g);
        }

        /// Locks with exclusive write access, blocking until acquired.
        pub fn write(*_): LockError!RwLockWriteGuard(T) {
            const g = try _.lock.write();
            return RwLockWriteGuard(T).init(g);
        }

        /// Attempts to acquire exclusive write access without blocking.
        /// Returns `LockError.WouldBlock` if any shared or exclusive lock is already held.
        pub fn tryWrite(*_): LockError!RwLockWriteGuard(T) {
            const g = try _.lock.tryWrite();
            return RwLockWriteGuard(T).init(g);
        }

        /// Consumes this `RwLock`, returning the wrapped value.
        pub fn intoInner(): T {
            return _.lock.intoInner();
        }

        /// Probes whether an exclusive lock can be acquired immediately,
        /// releasing it right away if acquired.
        pub fn probeExclusive(): LockStatus {
            const fd = _.lock.rawFd();
            if (fd < 0) return .InvalidDescriptor;
            compatibleUnixLock(fd, .NonBlockingLockExclusive) catch |e| {
                if (e == LockError.WouldBlock) return .LockedByOther;
                if (e == LockError.Unsupported) return .Unsupported;
                return .InvalidDescriptor;
            };
            compatibleUnixUnlockQuiet(fd);
            return .Unlocked;
        }
    };
}

/// RAII guard releasing shared read access when `deinit()` or `unlock()` is called.
pub fn RwLockReadGuard(comptime T: type): type {
    return struct {
        const Self = @This();
        inner_lock: SysReadGuard(T),

        pub static fn init(raw: SysReadGuard(T)): Self {
            return Self{ inner_lock: raw };
        }

        /// Returns a read-only pointer to the protected inner handle.
        pub fn deref(): *const T {
            return SysReadGuard(T).deref(&_.inner_lock);
        }

        /// Returns true if the guard still holds the advisory lock.
        pub fn isLocked(): bool {
            return _.inner_lock.isLocked();
        }

        /// Explicitly releases the advisory lock, returning any OS error.
        pub fn unlock(*_): LockError!void {
            try _.inner_lock.unlock();
        }

        /// Releases the advisory lock if still held (safe to call in `defer`).
        pub fn deinit(*_) {
            SysReadGuard(T).deinit(&_.inner_lock);
        }
    };
}

/// RAII guard releasing exclusive write access when `deinit()` or `unlock()` is called.
pub fn RwLockWriteGuard(comptime T: type): type {
    return struct {
        const Self = @This();
        inner_lock: SysWriteGuard(T),

        pub static fn init(raw: SysWriteGuard(T)): Self {
            return Self{ inner_lock: raw };
        }

        /// Returns a read-only pointer to the protected inner handle.
        pub fn deref(): *const T {
            return SysWriteGuard(T).deref(&_.inner_lock);
        }

        /// Returns a mutable pointer to the protected inner handle.
        pub fn derefMut(): *T {
            return SysWriteGuard(T).derefMut(&_.inner_lock);
        }

        /// Returns true if the guard still holds the advisory lock.
        pub fn isLocked(): bool {
            return _.inner_lock.isLocked();
        }

        /// Explicitly releases the advisory lock, returning any OS error.
        pub fn unlock(*_): LockError!void {
            try _.inner_lock.unlock();
        }

        /// Releases the advisory lock if still held (safe to call in `defer`).
        pub fn deinit(*_) {
            SysWriteGuard(T).deinit(&_.inner_lock);
        }
    };
}

/// Non-generic convenience wrapper around `cap:sys` `FD` for quick advisory locking.
pub struct FdLock {
    fd: FD,
    owns_fd: bool = false,

    /// Wraps an existing `cap:sys` `FD` without taking close ownership.
    pub static fn fromFd(handle: FD): FdLock {
        return FdLock{ fd: handle, owns_fd: false };
    }

    /// Wraps a raw POSIX file descriptor without taking close ownership.
    pub static fn fromRawFd(raw_fd: i32): FdLock {
        return FdLock{ fd: FD.fromNative(raw_fd), owns_fd: false };
    }

    /// Wraps an existing `FD` and closes it on `deinit()`.
    pub static fn fromOwnedFd(handle: FD): FdLock {
        return FdLock{ fd: handle, owns_fd: true };
    }

    /// Returns the underlying `FD`.
    pub fn asFd(): FD {
        return _.fd;
    }

    /// Returns the raw integer file descriptor.
    pub fn rawFd(): i32 {
        return _.fd.raw;
    }

    /// Acquires a blocking lock in the requested `mode`.
    pub fn lock(mode: LockMode): LockError!FdLockGuard {
        try compatibleUnixLock(_.fd.raw, mode.toBlockingOp());
        return FdLockGuard{ fd: _.fd, mode: mode, active: true };
    }

    /// Attempts to acquire a non-blocking lock in the requested `mode`.
    pub fn tryLock(mode: LockMode): LockError!FdLockGuard {
        try compatibleUnixLock(_.fd.raw, mode.toNonBlockingOp());
        return FdLockGuard{ fd: _.fd, mode: mode, active: true };
    }

    /// Acquires a blocking shared read lock.
    pub fn read(): LockError!FdLockGuard {
        return _.lock(.Shared);
    }

    /// Attempts to acquire a non-blocking shared read lock.
    pub fn tryRead(): LockError!FdLockGuard {
        return _.tryLock(.Shared);
    }

    /// Acquires a blocking exclusive write lock.
    pub fn write(): LockError!FdLockGuard {
        return _.lock(.Exclusive);
    }

    /// Attempts to acquire a non-blocking exclusive write lock.
    pub fn tryWrite(): LockError!FdLockGuard {
        return _.tryLock(.Exclusive);
    }

    /// Explicitly unlocks the descriptor (even if not locked via a guard).
    pub fn unlockRaw(): LockError!void {
        try compatibleUnixLock(_.fd.raw, .Unlock);
    }

    /// Consumes ownership of the inner `FD` without closing it.
    pub fn intoFd(*_): FD {
        _.owns_fd = false;
        return _.fd;
    }

    /// Closes the underlying descriptor if owned.
    pub fn deinit(*_) {
        if (_.owns_fd && _.fd.isValid()) {
            _.fd.close();
            _.fd = FD.invalid;
            _.owns_fd = false;
        }
    }
}

/// RAII guard for `FdLock`.
pub struct FdLockGuard {
    fd: FD,
    mode: LockMode,
    active: bool = true,

    /// Returns the lock mode held by this guard.
    pub fn lockMode(): LockMode {
        return _.mode;
    }

    /// Returns true if the advisory lock is currently held.
    pub fn isLocked(): bool {
        return _.active;
    }

    /// Returns the locked `FD`.
    pub fn asFd(): FD {
        return _.fd;
    }

    /// Upgrades or downgrades the held lock to `new_mode` atomically via flock(2).
    pub fn convert(*_, new_mode: LockMode, non_blocking: bool): LockError!void {
        if (!_.active) return LockError.AlreadyUnlocked;
        const op = if (non_blocking) new_mode.toNonBlockingOp() else new_mode.toBlockingOp();
        try compatibleUnixLock(_.fd.raw, op);
        _.mode = new_mode;
    }

    /// Explicitly releases the advisory lock.
    pub fn unlock(*_): LockError!void {
        if (!_.active) return LockError.AlreadyUnlocked;
        _.active = false;
        try compatibleUnixLock(_.fd.raw, .Unlock);
    }

    /// Releases the advisory lock if still active (safe for `defer`).
    pub fn deinit(*_) {
        if (_.active) {
            _.active = false;
            compatibleUnixUnlockQuiet(_.fd.raw);
        }
    }
}

/// Opens a file at `path` and returns an owning `FdLock`.
/// If `writable` is true, opens with `O_RDWR | O_CREAT | O_CLOEXEC` (mode 0o644);
/// otherwise opens with `O_RDONLY | O_CLOEXEC`.
pub fn openLockFile(path: []const u8, writable: bool): LockError!FdLock {
    if (path.len == 0 || path.len >= 4096) return LockError.InvalidArgument;
    let path_buf: [4096]u8 = undefined;
    @memcpy(path_buf[0..path.len], path);
    path_buf[path.len] = 0;
    const path_z: [*:0]const u8 = unsafe { @ptrCast(&path_buf) };
    let flags: std.os.linux.O = std.os.linux.O{
        .CLOEXEC = true,
    };
    if (writable) {
        flags.ACCMODE = .RDWR;
        flags.CREAT = true;
    } else {
        flags.ACCMODE = .RDONLY;
    }
    const mode: std.os.linux.mode_t = if (writable) 0o644 else 0;
    const rc = std.os.linux.open(path_z, flags, mode);
    const err_code = @import("cap:sys").linuxSyscallErrno(rc);
    if (err_code != 0) {
        return mapPosixErrno(err_code);
    }
    return FdLock.fromOwnedFd(FD.fromNative(@intCast(rc)));
}

/// Convenience helper: runs a one-shot exclusive flock on raw_fd, calls `unlock`,
/// and returns whether the descriptor was uncontended.
pub fn isFdUncontended(raw_fd: i32): bool {
    if (raw_fd < 0) return false;
    compatibleUnixLock(raw_fd, .NonBlockingLockExclusive) catch return false;
    compatibleUnixUnlockQuiet(raw_fd);
    return true;
}
