// fslock/src/unix.cp — POSIX advisory file locking backend (`open`, `flock`, `write`, `truncate`, `fsync`, `pid`).
// Reuses `cap:sys` file descriptor flags and `fd-lock` advisory flock primitives.

import { FD, O_RDWR, O_CREAT, O_CLOEXEC } from "cap:sys";
import {
    LockError,
    FlockOperation,
    unixFlockOnce,
    unixFlockRetry,
    mapPosixErrno,
} from "fd-lock";
import { copyPathToStackBuf } from "./string.cp";

const std = @import("std");
const builtin = @import("builtin");

/// POSIX raw file descriptor type.
pub type FileDesc = i32;

/// POSIX process identifier type.
pub type Pid = i32;

/// Standard default file mode `0o644` (rw-r--r--) matching upstream `fslock::unix::open`.
pub const DEFAULT_OPEN_MODE: u32 = 0o644;

/// Invalid file descriptor sentinel.
pub const INVALID_FD: FileDesc = -1;

/// Unified error set for `fslock` operations across POSIX and Windows.
pub const FsLockError = error{
    InteriorNul,
    EmptyPath,
    PathTooLong,
    AlreadyLocked,
    NotLocked,
    WouldBlock,
    AccessDenied,
    NotFound,
    InvalidDescriptor,
    Interrupted,
    IoFailure,
    TruncateFailed,
    SeekFailed,
    FsyncFailed,
    WriteFailed,
    Unsupported,
    OutOfMemory,
};

/// Structured OS error wrapper mirroring upstream `fslock::Error` (supports raw OS error code).
pub struct OsError {
    code: i32 = 0,
    kind: FsLockError = FsLockError.IoFailure,

    pub static fn fromRawOsError(code: i32): OsError {
        return OsError {
            code: code,
            kind: mapErrnoToFsLockError(code),
        };
    }

    pub static fn fromKind(kind: FsLockError): OsError {
        return OsError {
            code: 0,
            kind: kind,
        };
    }

    pub fn rawOsError(): i32? {
        return if (_.code != 0) _.code else null;
    }

    pub fn isWouldBlock(): bool {
        return _.kind == FsLockError.WouldBlock;
    }

    pub fn isAccessDenied(): bool {
        return _.kind == FsLockError.AccessDenied;
    }

    pub fn isNotFound(): bool {
        return _.kind == FsLockError.NotFound;
    }

    pub fn message(): []const u8 {
        return switch (_.kind) {
            FsLockError.InteriorNul => "path contains interior NUL byte",
            FsLockError.EmptyPath => "lock file path is empty",
            FsLockError.PathTooLong => "lock file path exceeds maximum length",
            FsLockError.AlreadyLocked => "cannot lock if already owning a lock",
            FsLockError.NotLocked => "cannot unlock when not owning a lock",
            FsLockError.WouldBlock => "lock is currently held by another handle or process",
            FsLockError.AccessDenied => "permission denied opening or locking file",
            FsLockError.NotFound => "lock file parent directory not found",
            FsLockError.InvalidDescriptor => "invalid file descriptor",
            FsLockError.Interrupted => "operation interrupted by signal",
            FsLockError.TruncateFailed => "failed to truncate lock file",
            FsLockError.SeekFailed => "failed to seek lock file to start",
            FsLockError.FsyncFailed => "failed to fsync lock file",
            FsLockError.WriteFailed => "failed to write to lock file",
            FsLockError.Unsupported => "advisory file locking unsupported on this platform",
            FsLockError.OutOfMemory => "out of memory",
            FsLockError.IoFailure => "operating system I/O failure",
        };
    }
}

/// Map a POSIX errno integer to `FsLockError`.
pub fn mapErrnoToFsLockError(err_code: i32): FsLockError {
    const e: std.posix.E = @enumFromInt(err_code);
    return switch (e) {
        .AGAIN => FsLockError.WouldBlock,
        .ACCES, .PERM => FsLockError.AccessDenied,
        .NOENT, .NOTDIR => FsLockError.NotFound,
        .BADF, .INVAL => FsLockError.InvalidDescriptor,
        .INTR => FsLockError.Interrupted,
        .NOMEM => FsLockError.OutOfMemory,
        .NAMETOOLONG => FsLockError.PathTooLong,
        .OPNOTSUPP, .NOLCK => FsLockError.Unsupported,
        else => FsLockError.IoFailure,
    };
}

/// Map a `fd-lock` `LockError` into `FsLockError`.
pub fn mapFdLockError(err: LockError): FsLockError {
    return switch (err) {
        LockError.WouldBlock => FsLockError.WouldBlock,
        LockError.BadFileDescriptor => FsLockError.InvalidDescriptor,
        LockError.PermissionDenied => FsLockError.AccessDenied,
        LockError.Interrupted => FsLockError.Interrupted,
        LockError.Unsupported => FsLockError.Unsupported,
        else => FsLockError.IoFailure,
    };
}

/// Return the current process ID on POSIX targets.
pub fn pid(): Pid {
    if (builtin.os.tag == .windows || builtin.os.tag == .wasi) {
        return 0;
    }
    return @intCast(std.posix.system.getpid());
}

/// Open (or create) a file at `path` for advisory locking (`O_RDWR | O_CLOEXEC | O_CREAT`, mode `0o644`).
pub fn open(path: []const u8): FsLockError!FileDesc {
    if (builtin.os.tag == .windows || builtin.os.tag == .wasi) {
        return FsLockError.Unsupported;
    }
    let stack_buf: [4096]u8 = undefined;
    const zpath = copyPathToStackBuf(path, &stack_buf) catch |e| {
        return switch (e) {
            error.InteriorNul => FsLockError.InteriorNul,
            error.EmptyPath => FsLockError.EmptyPath,
            error.PathTooLong => FsLockError.PathTooLong,
            else => FsLockError.IoFailure,
        };
    };

    const flags_i32: i32 = O_RDWR | O_CLOEXEC | O_CREAT;
    const flags: u32 = @intCast(flags_i32);
    const rc = std.posix.system.open(zpath.ptr, @bitCast(flags), DEFAULT_OPEN_MODE);
    const e = std.posix.errno(rc);
    if (e != .SUCCESS) {
        return mapErrnoToFsLockError(@intFromEnum(e));
    }
    return @intCast(rc);
}

/// Open a file with explicit POSIX mode bits.
pub fn openWithMode(path: []const u8, mode: u32): FsLockError!FileDesc {
    if (builtin.os.tag == .windows || builtin.os.tag == .wasi) {
        return FsLockError.Unsupported;
    }
    let stack_buf: [4096]u8 = undefined;
    const zpath = copyPathToStackBuf(path, &stack_buf) catch |e| {
        return switch (e) {
            error.InteriorNul => FsLockError.InteriorNul,
            error.EmptyPath => FsLockError.EmptyPath,
            error.PathTooLong => FsLockError.PathTooLong,
            else => FsLockError.IoFailure,
        };
    };
    const flags_i32: i32 = O_RDWR | O_CLOEXEC | O_CREAT;
    const flags: u32 = @intCast(flags_i32);
    const rc = std.posix.system.open(zpath.ptr, @bitCast(flags), mode);
    const e = std.posix.errno(rc);
    if (e != .SUCCESS) {
        return mapErrnoToFsLockError(@intFromEnum(e));
    }
    return @intCast(rc);
}

/// Write all `bytes` to `fd`, retrying on `EINTR` / `EAGAIN`.
pub fn writeAll(fd: FileDesc, bytes: []const u8): FsLockError!void {
    if (fd < 0) return FsLockError.InvalidDescriptor;
    let offset: usize = 0;
    while (offset < bytes.len) {
        const rem = bytes[offset..];
        const rc = std.posix.system.write(fd, rem.ptr, rem.len);
        const e = std.posix.errno(rc);
        if (e != .SUCCESS) {
            if (e == .INTR || e == .AGAIN) continue;
            return FsLockError.WriteFailed;
        }
        const written: usize = @intCast(rc);
        if (written == 0) return FsLockError.WriteFailed;
        offset += written;
    }
}

/// Read up to `out.len` bytes from the beginning of `fd`.
pub fn readFromStart(fd: FileDesc, out: []u8): FsLockError!usize {
    if (fd < 0) return FsLockError.InvalidDescriptor;
    const seek_rc = std.posix.system.lseek(fd, 0, std.posix.SEEK.SET);
    if (std.posix.errno(seek_rc) != .SUCCESS) {
        return FsLockError.SeekFailed;
    }
    let total: usize = 0;
    while (total < out.len) {
        const rc = std.posix.system.read(fd, out[total..].ptr, out.len - total);
        const e = std.posix.errno(rc);
        if (e != .SUCCESS) {
            if (e == .INTR) continue;
            return FsLockError.IoFailure;
        }
        const n: usize = @intCast(rc);
        if (n == 0) break;
        total += n;
    }
    return total;
}

/// Flush file data and metadata to disk via `fsync`.
pub fn fsync(fd: FileDesc): FsLockError!void {
    if (fd < 0) return FsLockError.InvalidDescriptor;
    while (true) {
        const rc = std.posix.system.fsync(fd);
        const e = std.posix.errno(rc);
        if (e == .SUCCESS) return;
        if (e == .INTR) continue;
        return FsLockError.FsyncFailed;
    }
}

/// Seek `fd` back to offset 0 and truncate its length to 0 bytes.
pub fn truncate(fd: FileDesc): FsLockError!void {
    if (fd < 0) return FsLockError.InvalidDescriptor;
    const seek_rc = std.posix.system.lseek(fd, 0, std.posix.SEEK.SET);
    if (std.posix.errno(seek_rc) != .SUCCESS) {
        return FsLockError.SeekFailed;
    }
    while (true) {
        const rc = std.posix.system.ftruncate(fd, 0);
        const e = std.posix.errno(rc);
        if (e == .SUCCESS) return;
        if (e == .INTR) continue;
        return FsLockError.TruncateFailed;
    }
}

/// Acquire an exclusive advisory lock (`LOCK_EX`), blocking until available.
/// Delegates to `fd-lock` `unixFlockRetry`.
pub fn lock(fd: FileDesc): FsLockError!void {
    if (fd < 0) return FsLockError.InvalidDescriptor;
    unixFlockRetry(fd, FlockOperation.LockExclusive) catch |e| {
        return mapFdLockError(e);
    };
}

/// Acquire a shared advisory lock (`LOCK_SH`), blocking until available.
pub fn lockShared(fd: FileDesc): FsLockError!void {
    if (fd < 0) return FsLockError.InvalidDescriptor;
    unixFlockRetry(fd, FlockOperation.LockShared) catch |e| {
        return mapFdLockError(e);
    };
}

/// Attempt to acquire an exclusive advisory lock without blocking (`LOCK_EX | LOCK_NB`).
/// Returns `true` if lock was acquired, `false` if already held by another handle/process.
pub fn tryLock(fd: FileDesc): FsLockError!bool {
    if (fd < 0) return FsLockError.InvalidDescriptor;
    unixFlockOnce(fd, FlockOperation.NonBlockingLockExclusive) catch |e| {
        if (e == LockError.WouldBlock || e == LockError.Interrupted) {
            return false;
        }
        return mapFdLockError(e);
    };
    return true;
}

/// Attempt to acquire a shared advisory lock without blocking (`LOCK_SH | LOCK_NB`).
pub fn tryLockShared(fd: FileDesc): FsLockError!bool {
    if (fd < 0) return FsLockError.InvalidDescriptor;
    unixFlockOnce(fd, FlockOperation.NonBlockingLockShared) catch |e| {
        if (e == LockError.WouldBlock || e == LockError.Interrupted) {
            return false;
        }
        return mapFdLockError(e);
    };
    return true;
}

/// Release the advisory lock (`LOCK_UN`).
pub fn unlock(fd: FileDesc): FsLockError!void {
    if (fd < 0) return FsLockError.InvalidDescriptor;
    unixFlockRetry(fd, FlockOperation.Unlock) catch |e| {
        return mapFdLockError(e);
    };
}

/// Close the underlying file descriptor.
pub fn close(fd: FileDesc) {
    if (fd >= 0) {
        * = std.posix.system.close(fd);
    }
}

/// Wrap raw `FileDesc` into a `cap:sys` `FD`.
pub fn asCapFd(fd: FileDesc): FD {
    return FD.fromNative(fd);
}

/// Verify `mapPosixErrno` interop with `fd-lock`.
pub fn probePosixErrorCode(code: i32): FsLockError {
    const mapped = mapPosixErrno(code);
    return mapFdLockError(mapped);
}
