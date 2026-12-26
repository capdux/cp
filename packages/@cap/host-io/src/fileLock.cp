// Origin: _ref/orca/native/journal-file-lock/ (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/host-io/fileLock — Pure Safe Strict-RAII CP Cross-Process Advisory File Lock (`flock`)
// and Atomic Lock-Protected File Writer / Reader (`openat` + `flock` + `fsync` + `renameat`).
// 100% Pure Safe CP (0 FFI, 0 unsafe, 0 var, 0 zig{}, 0 raw allocs, 0 unmanaged containers).

const std = @import("std");
import { OwnedBytes, OwnedStr } from "cap:col";

// ============================================================================
// 1. Constants, Errors & Lock Mode Enum
// ============================================================================

pub const LOCK_SH: i32 = 1;
pub const LOCK_EX: i32 = 2;
pub const LOCK_NB: i32 = 4;
pub const LOCK_UN: i32 = 8;

pub const MAX_LOCK_PATH_BYTES: usize = 4095;
pub const DEFAULT_LOCK_MODE_BITS: u32 = 0o644;
pub const DEFAULT_LOCK_POLL_MS: u32 = 5;

pub err FileLockError {
    OutOfMemory,
    InvalidPath,
    OpenFailed,
    WouldBlock,
    Timeout,
    LockFailed,
    ReadFailed,
    WriteFailed,
    SyncFailed,
    RenameFailed,
}

pub enum LockMode: u8 {
    Shared = 0,
    Exclusive = 1,

    pub fn flockOp(): i32 {
        return switch (_) {
            LockMode.Shared => LOCK_SH,
            LockMode.Exclusive => LOCK_EX,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            LockMode.Shared => "shared",
            LockMode.Exclusive => "exclusive",
        };
    }
}

// ============================================================================
// 2. Internal Monotonic Counter & Safe Linux Syscall Helpers
// ============================================================================

let g_atomic_tmp_seq: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

fn validatePath(path: []const u8): void ! FileLockError {
    if (path.len == 0 || path.len > MAX_LOCK_PATH_BYTES) {
        return FileLockError.InvalidPath;
    }
    if (std.mem.indexOfScalar(u8, path, 0) != null) {
        return FileLockError.InvalidPath;
    }
}

fn fillPathBufZ(path: []const u8, dst: []u8): void ! FileLockError {
    validatePath(path)?;
    if (path.len >= dst.len) {
        return FileLockError.InvalidPath;
    }
    @memcpy(dst[0..path.len], path);
    dst[path.len] = 0;
}

fn monotonicNowNs(): u64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    const rc = std.os.linux.clock_gettime(.MONOTONIC, &ts);
    if (std.os.linux.errno(rc) != .SUCCESS) {
        return 0;
    }
    const sec_u64: u64 = if (ts.sec > 0) @intCast(ts.sec) else 0;
    const nsec_u64: u64 = if (ts.nsec > 0) @intCast(ts.nsec) else 0;
    return sec_u64 * 1_000_000_000 + nsec_u64;
}

fn sleepNs(ns: u64) {
    if (ns == 0) return;
    let req: std.os.linux.timespec = .{
        .sec = @intCast(ns / 1_000_000_000),
        .nsec = @intCast(ns % 1_000_000_000),
    };
    let rem: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    while (true) {
        const rc = std.os.linux.nanosleep(&req, &rem);
        if (std.os.linux.errno(rc) == .INTR) {
            req = rem;
            continue;
        }
        break;
    }
}

fn closeFdBestEffort(fd: i32) {
    if (fd < 0) return;
    * = std.os.linux.close(fd);
}

fn openLockFileFd(lock_path: []const u8): i32 ! FileLockError {
    let path_buf: [4096]u8 = undefined;
    fillPathBufZ(lock_path, path_buf[0..])?;
    const path_z: [*:0]const u8 = path_buf[0 .. lock_path.len :0].ptr;
    const flags: std.os.linux.O = .{
        .ACCMODE = .RDWR,
        .CREAT = true,
        .CLOEXEC = true,
    };
    while (true) {
        const rc = std.os.linux.openat(std.os.linux.AT.FDCWD, path_z, flags, DEFAULT_LOCK_MODE_BITS);
        const err_code = std.os.linux.errno(rc);
        if (err_code == .SUCCESS) {
            return @intCast(rc);
        }
        if (err_code == .INTR) continue;
        return FileLockError.OpenFailed;
    }
}

fn flockFd(fd: i32, operation: i32): void ! FileLockError {
    while (true) {
        const rc = std.os.linux.flock(fd, operation);
        const err_code = std.os.linux.errno(rc);
        if (err_code == .SUCCESS) return;
        if (err_code == .INTR) continue;
        if (err_code == .AGAIN) return FileLockError.WouldBlock;
        return FileLockError.LockFailed;
    }
}

fn unlockFdBestEffort(fd: i32) {
    if (fd < 0) return;
    let tries: u8 = 0;
    while (tries < 4) : (tries += 1) {
        const rc = std.os.linux.flock(fd, LOCK_UN);
        if (std.os.linux.errno(rc) != .INTR) break;
    }
}

fn fsyncFd(fd: i32): void ! FileLockError {
    while (true) {
        const rc = std.os.linux.fsync(fd);
        const err_code = std.os.linux.errno(rc);
        if (err_code == .SUCCESS) return;
        if (err_code == .INTR) continue;
        return FileLockError.SyncFailed;
    }
}

fn writeAllFd(fd: i32, content: []const u8): void ! FileLockError {
    let offset: usize = 0;
    while (offset < content.len) {
        const rem = content[offset..];
        const rc = std.os.linux.write(fd, rem.ptr, rem.len);
        const err_code = std.os.linux.errno(rc);
        if (err_code == .INTR) continue;
        if (err_code != .SUCCESS || rc == 0) {
            return FileLockError.WriteFailed;
        }
        offset += rc;
    }
}

fn unlinkPathBestEffort(path: []const u8) {
    let path_buf: [4096]u8 = undefined;
    fillPathBufZ(path, path_buf[0..]) catch return;
    const path_z: [*:0]const u8 = path_buf[0 .. path.len :0].ptr;
    * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, path_z, 0);
}

fn syncParentDirBestEffort(target_path: []const u8) {
    let dir_slice: []const u8 = ".";
    if (slash_idx := std.mem.lastIndexOfScalar(u8, target_path, '/')) {
        if (slash_idx == 0) {
            dir_slice = "/";
        } else {
            dir_slice = target_path[0..slash_idx];
        }
    }
    let dir_buf: [4096]u8 = undefined;
    fillPathBufZ(dir_slice, dir_buf[0..]) catch return;
    const dir_z: [*:0]const u8 = dir_buf[0 .. dir_slice.len :0].ptr;
    const flags: std.os.linux.O = .{
        .ACCMODE = .RDONLY,
        .DIRECTORY = true,
        .CLOEXEC = true,
    };
    let dir_fd: i32 = -1;
    while (true) {
        const rc = std.os.linux.openat(std.os.linux.AT.FDCWD, dir_z, flags, 0);
        const err_code = std.os.linux.errno(rc);
        if (err_code == .SUCCESS) {
            dir_fd = @intCast(rc);
            break;
        }
        if (err_code == .INTR) continue;
        return;
    }
    defer closeFdBestEffort(dir_fd);
    while (true) {
        const rc = std.os.linux.fsync(dir_fd);
        if (std.os.linux.errno(rc) != .INTR) break;
    }
}

fn buildSiblingLockPath(alloc: std.mem.Allocator, target_path: []const u8): OwnedStr ! FileLockError {
    validatePath(target_path)?;
    let out = OwnedStr.init(alloc);
    out.appendSlice(target_path) catch return FileLockError.OutOfMemory;
    out.appendSlice(".lock") catch return FileLockError.OutOfMemory;
    validatePath(out.asSlice())?;
    return out;
}

fn buildUniqueTmpPath(alloc: std.mem.Allocator, target_path: []const u8): OwnedStr ! FileLockError {
    validatePath(target_path)?;
    const pid = std.os.linux.getpid();
    const seq = g_atomic_tmp_seq.fetchAdd(1, .monotonic);
    let out = OwnedStr.init(alloc);
    out.appendSlice(target_path) catch return FileLockError.OutOfMemory;
    out.appendFmt(".tmp.{d}.{d}", .{ pid, seq }) catch return FileLockError.OutOfMemory;
    validatePath(out.asSlice())?;
    return out;
}

// ============================================================================
// 3. RAII Cross-Process Advisory File Lock (`AdvisoryFileLock`)
// ============================================================================

/// Cross-process POSIX/Linux `flock(2)` advisory lock with deterministic RAII unlock & close.
pub struct AdvisoryFileLock {
    fd: i32 = -1,
    mode: LockMode = LockMode.Exclusive,
    locked: bool = false,
    path: OwnedStr,

    /// Acquires an advisory lock on `lock_path` (blocking until available).
    pub static fn acquire(alloc: std.mem.Allocator, lock_path: []const u8, mode: LockMode): AdvisoryFileLock ! FileLockError {
        const fd = openLockFileFd(lock_path)?;
        flockFd(fd, mode.flockOp()) catch e => {
            closeFdBestEffort(fd);
            return e;
        };
        let owned_path = OwnedStr.fromSlice(alloc, lock_path) catch {
            unlockFdBestEffort(fd);
            closeFdBestEffort(fd);
            return FileLockError.OutOfMemory;
        };
        return AdvisoryFileLock{
            fd: fd,
            mode: mode,
            locked: true,
            path: move owned_path,
        };
    }

    /// Attempts to acquire an advisory lock on `lock_path` without blocking (`LOCK_NB`).
    /// Returns `FileLockError.WouldBlock` immediately if held incompatibly by another fd/process.
    pub static fn tryAcquire(alloc: std.mem.Allocator, lock_path: []const u8, mode: LockMode): AdvisoryFileLock ! FileLockError {
        const fd = openLockFileFd(lock_path)?;
        flockFd(fd, mode.flockOp() | LOCK_NB) catch e => {
            closeFdBestEffort(fd);
            return e;
        };
        let owned_path = OwnedStr.fromSlice(alloc, lock_path) catch {
            unlockFdBestEffort(fd);
            closeFdBestEffort(fd);
            return FileLockError.OutOfMemory;
        };
        return AdvisoryFileLock{
            fd: fd,
            mode: mode,
            locked: true,
            path: move owned_path,
        };
    }

    /// Acquires an advisory lock with bounded non-blocking retries up to `timeout_ms`.
    /// Returns `FileLockError.Timeout` when the deadline elapses while lock remains contended.
    pub static fn acquireWithTimeoutMs(
        alloc: std.mem.Allocator,
        lock_path: []const u8,
        mode: LockMode,
        timeout_ms: u32,
        poll_ms: u32,
    ): AdvisoryFileLock ! FileLockError {
        validatePath(lock_path)?;
        const start_ns = monotonicNowNs();
        const timeout_ns: u64 = (timeout_ms as u64) * 1_000_000;
        const deadline_ns = start_ns +| timeout_ns;
        const eff_poll_ms: u32 = if (poll_ms == 0) 1 else poll_ms;
        const poll_ns: u64 = (eff_poll_ms as u64) * 1_000_000;

        while (true) {
            const acquired = AdvisoryFileLock.tryAcquire(alloc, lock_path, mode) catch e => {
                if (e != FileLockError.WouldBlock) {
                    return e;
                }
                const now_ns = monotonicNowNs();
                if (now_ns >= deadline_ns) {
                    return FileLockError.Timeout;
                }
                const rem_ns = deadline_ns - now_ns;
                const step_ns = if (rem_ns < poll_ns) rem_ns else poll_ns;
                sleepNs(step_ns);
                continue;
            };
            return acquired;
        }
    }

    /// Idempotently unlocks `flock(fd, LOCK_UN)` and closes `fd`.
    /// Called automatically by `~init()` when the lock guard leaves scope.
    pub fn unlock(*_) {
        if (_.fd >= 0) {
            if (_.locked) {
                unlockFdBestEffort(_.fd);
                _.locked = false;
            }
            closeFdBestEffort(_.fd);
            _.fd = -1;
        } else {
            _.locked = false;
        }
    }

    pub fn isLocked(): bool {
        return _.locked && _.fd >= 0;
    }

    pub fn lockPath(): []const u8 {
        return _.path.asSlice();
    }

    pub fn lockMode(): LockMode {
        return _.mode;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.unlock();
        _.path.~init();
    }
}

// ============================================================================
// 4. Atomic Lock-Protected File Writer & Shared-Lock File Reader
// ============================================================================

/// Atomically writes `content` to `target_path` while holding an exclusive advisory lock on
/// `<target_path>.lock`. Writes to a unique sibling temp file (`<target_path>.tmp.<pid>.<seq>`),
/// flushes via `fsync`, closes the temp descriptor, and atomically replaces `target_path` via
/// `renameat` (never `unlink`-then-write). On any failure before rename completes, cleans up the
/// temp file and automatically releases the lock via RAII.
pub fn atomicWriteUnderLock(
    alloc: std.mem.Allocator,
    target_path: []const u8,
    content: []const u8,
    mode_bits: u32,
    timeout_ms: u32,
): void ! FileLockError {
    validatePath(target_path)?;
    const lock_path = buildSiblingLockPath(alloc, target_path)?;
    let lock = AdvisoryFileLock.acquireWithTimeoutMs(
        alloc,
        lock_path.asSlice(),
        LockMode.Exclusive,
        timeout_ms,
        DEFAULT_LOCK_POLL_MS,
    )?;
    * = lock.isLocked();

    const eff_mode: u32 = if (mode_bits == 0) DEFAULT_LOCK_MODE_BITS else mode_bits;
    const open_flags: std.os.linux.O = .{
        .ACCMODE = .WRONLY,
        .CREAT = true,
        .EXCL = true,
        .CLOEXEC = true,
    };

    let tmp_path = OwnedStr.init(alloc);
    let tmp_buf: [4096]u8 = undefined;
    let tmp_fd: i32 = -1;
    let attempts: u8 = 0;

    while (attempts < 16) : (attempts += 1) {
        let candidate = buildUniqueTmpPath(alloc, target_path)?;
        fillPathBufZ(candidate.asSlice(), tmp_buf[0..])?;
        const tmp_z: [*:0]const u8 = tmp_buf[0 .. candidate.length() :0].ptr;
        const rc = std.os.linux.openat(std.os.linux.AT.FDCWD, tmp_z, open_flags, eff_mode);
        const err_code = std.os.linux.errno(rc);
        if (err_code == .SUCCESS) {
            tmp_fd = @intCast(rc);
            tmp_path = move candidate;
            break;
        }
        if (err_code == .INTR || err_code == .EXIST) {
            continue;
        }
        return FileLockError.OpenFailed;
    }
    if (tmp_fd < 0) {
        return FileLockError.OpenFailed;
    }

    let renamed: bool = false;
    defer {
        if (tmp_fd >= 0) {
            closeFdBestEffort(tmp_fd);
            tmp_fd = -1;
        }
        if (renamed == false) {
            unlinkPathBestEffort(tmp_path.asSlice());
        }
    }

    writeAllFd(tmp_fd, content)?;
    fsyncFd(tmp_fd)?;

    const close_rc = std.os.linux.close(tmp_fd);
    tmp_fd = -1;
    if (std.os.linux.errno(close_rc) != .SUCCESS) {
        return FileLockError.SyncFailed;
    }

    let target_buf: [4096]u8 = undefined;
    fillPathBufZ(target_path, target_buf[0..])?;
    const target_z: [*:0]const u8 = target_buf[0 .. target_path.len :0].ptr;
    const tmp_z: [*:0]const u8 = tmp_buf[0 .. tmp_path.length() :0].ptr;

    const ren_rc = std.os.linux.renameat(
        std.os.linux.AT.FDCWD,
        tmp_z,
        std.os.linux.AT.FDCWD,
        target_z,
    );
    if (std.os.linux.errno(ren_rc) != .SUCCESS) {
        return FileLockError.RenameFailed;
    }
    renamed = true;

    syncParentDirBestEffort(target_path);
}

/// Acquires a shared advisory lock on `<target_path>.lock` and reads `target_path` up to
/// `max_bytes` into an RAII `OwnedBytes` buffer. Releases the lock automatically on return.
pub fn readFileUnderSharedLock(
    alloc: std.mem.Allocator,
    target_path: []const u8,
    max_bytes: usize,
    timeout_ms: u32,
): OwnedBytes ! FileLockError {
    validatePath(target_path)?;
    const lock_path = buildSiblingLockPath(alloc, target_path)?;
    let lock = AdvisoryFileLock.acquireWithTimeoutMs(
        alloc,
        lock_path.asSlice(),
        LockMode.Shared,
        timeout_ms,
        DEFAULT_LOCK_POLL_MS,
    )?;
    * = lock.isLocked();

    let target_buf: [4096]u8 = undefined;
    fillPathBufZ(target_path, target_buf[0..])?;
    const target_z: [*:0]const u8 = target_buf[0 .. target_path.len :0].ptr;
    const open_flags: std.os.linux.O = .{
        .ACCMODE = .RDONLY,
        .CLOEXEC = true,
    };

    let fd: i32 = -1;
    while (true) {
        const rc = std.os.linux.openat(std.os.linux.AT.FDCWD, target_z, open_flags, 0);
        const err_code = std.os.linux.errno(rc);
        if (err_code == .SUCCESS) {
            fd = @intCast(rc);
            break;
        }
        if (err_code == .INTR) continue;
        return FileLockError.OpenFailed;
    }
    defer closeFdBestEffort(fd);

    let out = OwnedBytes.init(alloc);
    let chunk: [8192]u8 = undefined;

    while (true) {
        if (out.length() >= max_bytes) {
            // Probe 1 byte to detect whether the file strictly exceeds `max_bytes`.
            const probe_rc = std.os.linux.read(fd, &chunk, 1);
            const probe_err = std.os.linux.errno(probe_rc);
            if (probe_err == .INTR) continue;
            if (probe_err != .SUCCESS) return FileLockError.ReadFailed;
            if (probe_rc == 0) break;
            return FileLockError.ReadFailed;
        }

        const remaining = max_bytes - out.length();
        const want: usize = if (remaining < chunk.len) remaining else chunk.len;
        const rc = std.os.linux.read(fd, &chunk, want);
        const err_code = std.os.linux.errno(rc);
        if (err_code == .INTR) continue;
        if (err_code != .SUCCESS) return FileLockError.ReadFailed;
        if (rc == 0) break;

        out.appendSlice(chunk[0..rc]) catch return FileLockError.OutOfMemory;
    }

    return out;
}
