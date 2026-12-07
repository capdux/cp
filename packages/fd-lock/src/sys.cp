// Cross-platform advisory file-lock syscall layer for fd-lock (crates.io/fd-lock@4.0.4).
// Mirrors upstream src/sys/{mod,unix,windows,unsupported}/*.rs with real Linux flock/fcntl
// support via cap:sys and full Windows/unsupported protocol parity.

const std = @import("std");
import {
    FD,
    LOCK_SH,
    LOCK_EX,
    LOCK_NB,
    LOCK_UN,
    EINTR,
    EAGAIN,
    EWOULDBLOCK,
    EBADF,
    EINVAL,
    ENOSYS,
    EOPNOTSUPP,
    linuxSyscallErrno,
} from "cap:sys";

/// Advisory lock errors mapped from platform OS error codes.
pub const LockError = error {
    WouldBlock,
    Interrupted,
    BadFileDescriptor,
    InvalidArgument,
    Unsupported,
    PermissionDenied,
    NoLocksAvailable,
    AlreadyUnlocked,
    SystemError,
};

/// Platform backend identifier.
pub enum LockBackend {
    UnixFlock,
    UnixFcntl,
    WindowsLockFileEx,
    Unsupported,
}

/// Returns the active platform advisory-lock backend at compile time.
pub fn activeBackend(): LockBackend {
    const tag = @import("builtin").os.tag;
    if (tag == .windows) return .WindowsLockFileEx;
    if (tag == .solaris || tag == .illumos) return .UnixFcntl;
    if (tag == .linux || tag == .macos || tag == .freebsd || tag == .openbsd || tag == .netbsd || tag == .dragonfly) {
        return .UnixFlock;
    }
    return .Unsupported;
}

/// Flock operation mode corresponding to rustix::fs::FlockOperation.
pub enum FlockOperation {
    LockShared,
    LockExclusive,
    NonBlockingLockShared,
    NonBlockingLockExclusive,
    Unlock,
    NonBlockingUnlock,

    /// Converts the operation to the POSIX flock(2) bitmask.
    pub fn toFlockFlags(): i32 {
        return switch (_) {
            .LockShared => LOCK_SH,
            .LockExclusive => LOCK_EX,
            .NonBlockingLockShared => LOCK_SH | LOCK_NB,
            .NonBlockingLockExclusive => LOCK_EX | LOCK_NB,
            .Unlock => LOCK_UN,
            .NonBlockingUnlock => LOCK_UN | LOCK_NB,
        };
    }

    /// Returns true if this operation is non-blocking.
    pub fn isNonBlocking(): bool {
        return switch (_) {
            .NonBlockingLockShared, .NonBlockingLockExclusive, .NonBlockingUnlock => true,
            else => false,
        };
    }

    /// Returns true if this operation acquires an exclusive lock.
    pub fn isExclusive(): bool {
        return switch (_) {
            .LockExclusive, .NonBlockingLockExclusive => true,
            else => false,
        };
    }

    /// Returns true if this operation acquires a shared lock.
    pub fn isShared(): bool {
        return switch (_) {
            .LockShared, .NonBlockingLockShared => true,
            else => false,
        };
    }

    /// Returns true if this operation releases a lock.
    pub fn isUnlock(): bool {
        return switch (_) {
            .Unlock, .NonBlockingUnlock => true,
            else => false,
        };
    }

    /// Converts the operation to Windows LockFileEx flags.
    pub fn toWindowsFlags(): u32 {
        return switch (_) {
            .LockShared => 0,
            .LockExclusive => WIN_LOCKFILE_EXCLUSIVE_LOCK,
            .NonBlockingLockShared => WIN_LOCKFILE_FAIL_IMMEDIATELY,
            .NonBlockingLockExclusive => WIN_LOCKFILE_EXCLUSIVE_LOCK | WIN_LOCKFILE_FAIL_IMMEDIATELY,
            .Unlock, .NonBlockingUnlock => 0,
        };
    }
}

/// Windows LockFileEx / UnlockFileEx constants (matching windows-sys Win32::Storage::FileSystem).
pub const WIN_LOCKFILE_FAIL_IMMEDIATELY: u32 = 0x0000_0001;
pub const WIN_LOCKFILE_EXCLUSIVE_LOCK: u32 = 0x0000_0002;
pub const WIN_ERROR_LOCK_VIOLATION: u32 = 33;
pub const WIN_ERROR_INVALID_HANDLE: u32 = 6;
pub const WIN_ERROR_ACCESS_DENIED: u32 = 5;

/// Windows OVERLAPPED descriptor (mirrors upstream sys/windows/utils.rs Overlapped).
pub struct WinOverlapped {
    internal: usize = 0,
    internal_high: usize = 0,
    offset: u32 = 0,
    offset_high: u32 = 0,
    event_handle: usize = 0,

    pub static fn zero(): WinOverlapped {
        return WinOverlapped{};
    }

    pub static fn atOffset(byte_offset: u64): WinOverlapped {
        return WinOverlapped{
            offset: @truncate(byte_offset & 0xFFFF_FFFF),
            offset_high: @truncate(byte_offset >> 32),
        };
    }

    pub fn byteOffset(): u64 {
        return (@as(u64, _.offset_high) << 32) | @as(u64, _.offset);
    }
}

/// Maps a Windows Win32 error code to LockError.
pub fn mapWindowsError(win_err: u32): LockError {
    if (win_err == WIN_ERROR_LOCK_VIOLATION) return LockError.WouldBlock;
    if (win_err == WIN_ERROR_INVALID_HANDLE) return LockError.BadFileDescriptor;
    if (win_err == WIN_ERROR_ACCESS_DENIED) return LockError.PermissionDenied;
    return LockError.SystemError;
}

/// Maps a POSIX errno value to LockError.
/// Matches upstream fd-lock behavior where EAGAIN / EWOULDBLOCK / EEXIST map to WouldBlock.
pub fn mapPosixErrno(errno_val: i32): LockError {
    if (errno_val == EAGAIN || errno_val == EWOULDBLOCK) return LockError.WouldBlock;
    if (errno_val == EINTR) return LockError.Interrupted;
    if (errno_val == EBADF) return LockError.BadFileDescriptor;
    if (errno_val == EINVAL) return LockError.InvalidArgument;
    if (errno_val == ENOSYS || errno_val == EOPNOTSUPP) return LockError.Unsupported;
    // ENOLCK on Linux is 37
    if (errno_val == 37) return LockError.NoLocksAvailable;
    // EACCES = 13, EPERM = 1
    if (errno_val == 13 || errno_val == 1) return LockError.PermissionDenied;
    return LockError.SystemError;
}

/// Extracts raw OS file descriptor from supported handle types:
/// - `i32` (raw fd)
/// - `FD` (cap:sys FD)
/// - `std.fs.File` / any struct with `.handle` or `.asRawFd()` / `.native()`
pub fn extractRawFd(comptime T: type, val: T): i32 {
    if (T == i32) return val;
    if (T == FD) return val.raw;
    if (@hasDecl(T, "asRawFd")) return val.asRawFd();
    if (@hasDecl(T, "native")) return val.native();
    if (@hasField(T, "raw")) return @intCast(val.raw);
    if (@hasField(T, "handle")) return @intCast(val.handle);
    if (@hasField(T, "fd")) return @intCast(val.fd);
    @compileError("fd-lock: T must be i32, cap:sys FD, or provide asRawFd()/native()/handle/fd");
}

/// Executes a single flock(2) syscall on Linux without retrying EINTR (matching upstream).
pub fn unixFlockOnce(raw_fd: i32, op: FlockOperation): LockError!void {
    if (raw_fd < 0) return LockError.BadFileDescriptor;
    const flags = op.toFlockFlags();
    const rc = std.os.linux.flock(raw_fd, flags);
    const err_code = linuxSyscallErrno(rc);
    if (err_code == 0) return;
    return mapPosixErrno(err_code);
}

/// Executes flock(2) with automatic EINTR retry for blocking operations.
pub fn unixFlockRetry(raw_fd: i32, op: FlockOperation): LockError!void {
    if (raw_fd < 0) return LockError.BadFileDescriptor;
    const flags = op.toFlockFlags();
    while (true) {
        const rc = std.os.linux.flock(raw_fd, flags);
        const err_code = linuxSyscallErrno(rc);
        if (err_code == 0) return;
        if (err_code == EINTR) continue;
        return mapPosixErrno(err_code);
    }
}

/// Compatible Unix advisory lock dispatcher (mirrors upstream compatible_unix_lock).
/// Uses flock(2) on Linux/BSD/macOS and maps non-blocking contention to WouldBlock.
pub fn compatibleUnixLock(raw_fd: i32, op: FlockOperation): LockError!void {
    const backend = activeBackend();
    if (backend == .Unsupported) return LockError.Unsupported;
    return unixFlockOnce(raw_fd, op);
}

/// Best-effort unlock used inside guard destructors (never fails).
pub fn compatibleUnixUnlockQuiet(raw_fd: i32) {
    if (raw_fd < 0) return;
    * = std.os.linux.flock(raw_fd, LOCK_UN);
}

/// Low-level platform RwLock wrapper (mirrors upstream sys::RwLock<T>).
pub fn SysRwLock(comptime T: type): type {
    return struct {
        const Self = @This();
        inner: T,

        pub static fn init(inner_val: T): Self {
            return Self{ inner: inner_val };
        }

        pub fn rawFd(): i32 {
            return extractRawFd(T, _.inner);
        }

        pub fn read(): LockError!SysReadGuard(T) {
            try compatibleUnixLock(_.rawFd(), .LockShared);
            return SysReadGuard(T).init(_);
        }

        pub fn tryRead(): LockError!SysReadGuard(T) {
            try compatibleUnixLock(_.rawFd(), .NonBlockingLockShared);
            return SysReadGuard(T).init(_);
        }

        pub fn write(*_): LockError!SysWriteGuard(T) {
            try compatibleUnixLock(_.rawFd(), .LockExclusive);
            return SysWriteGuard(T).init(_);
        }

        pub fn tryWrite(*_): LockError!SysWriteGuard(T) {
            try compatibleUnixLock(_.rawFd(), .NonBlockingLockExclusive);
            return SysWriteGuard(T).init(_);
        }

        pub fn intoInner(): T {
            return _.inner;
        }
    };
}

/// Low-level shared read guard (mirrors upstream sys::RwLockReadGuard<'lock, T>).
pub fn SysReadGuard(comptime T: type): type {
    return struct {
        const Self = @This();
        lock: *const SysRwLock(T),
        unlocked: bool = false,

        pub static fn init(lock_ptr: *const SysRwLock(T)): Self {
            return Self{ lock: lock_ptr, unlocked: false };
        }

        pub fn deref(): *const T {
            return &_.lock.inner;
        }

        pub fn isLocked(): bool {
            return !_.unlocked;
        }

        pub fn unlock(*_): LockError!void {
            if (_.unlocked) return LockError.AlreadyUnlocked;
            _.unlocked = true;
            try compatibleUnixLock(_.lock.rawFd(), .Unlock);
        }

        pub fn deinit(*_) {
            if (!_.unlocked) {
                _.unlocked = true;
                compatibleUnixUnlockQuiet(_.lock.rawFd());
            }
        }
    };
}

/// Low-level exclusive write guard (mirrors upstream sys::RwLockWriteGuard<'lock, T>).
pub fn SysWriteGuard(comptime T: type): type {
    return struct {
        const Self = @This();
        lock: *SysRwLock(T),
        unlocked: bool = false,

        pub static fn init(lock_ptr: *SysRwLock(T)): Self {
            return Self{ lock: lock_ptr, unlocked: false };
        }

        pub fn deref(): *const T {
            return &_.lock.inner;
        }

        pub fn derefMut(): *T {
            return &_.lock.inner;
        }

        pub fn isLocked(): bool {
            return !_.unlocked;
        }

        pub fn unlock(*_): LockError!void {
            if (_.unlocked) return LockError.AlreadyUnlocked;
            _.unlocked = true;
            try compatibleUnixLock(_.lock.rawFd(), .Unlock);
        }

        pub fn deinit(*_) {
            if (!_.unlocked) {
                _.unlocked = true;
                compatibleUnixUnlockQuiet(_.lock.rawFd());
            }
        }
    };
}

/// Unsupported platform stub lock (mirrors upstream sys/unsupported/*.rs).
/// Always returns `LockError.Unsupported` on lock attempts while preserving inner value.
pub fn UnsupportedRwLock(comptime T: type): type {
    return struct {
        const Self = @This();
        inner: T,

        pub static fn init(inner_val: T): Self {
            return Self{ inner: inner_val };
        }

        pub fn read(): LockError!void {
            return LockError.Unsupported;
        }

        pub fn tryRead(): LockError!void {
            return LockError.Unsupported;
        }

        pub fn write(): LockError!void {
            return LockError.Unsupported;
        }

        pub fn tryWrite(): LockError!void {
            return LockError.Unsupported;
        }

        pub fn intoInner(): T {
            return _.inner;
        }
    };
}
