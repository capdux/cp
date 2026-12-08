// FileExt, AsyncFileExt, RAII FileLockGuard, and advisory LockTable for fs4.
const std = @import("std");
import { FsStats } from "./fs_stats.cp";
import { Fs4Error, TryLockError, TryLockResult } from "./try_lock_error.cp";
import {
    FileMeta,
    FlockOperation,
    flockFd,
    tryFlockFd,
    lockSharedFd,
    lockExclusiveFd,
    tryLockSharedFd,
    tryLockExclusiveFd,
    unlockFd,
    allocatedSizeFd,
    allocateFd,
    setLenFd,
    fstatxFd,
    openReadWriteFd,
    openReadOnlyFd,
    closeFd,
} from "./unix.cp";

/// Lock mode held by a `FileLockGuard`.
pub enum LockMode {
    shared,
    exclusive,
}

/// RAII file lock guard that releases its lock on `unlock()` or `deinit()`.
pub struct FileLockGuard {
    fd: i32,
    mode: LockMode,
    active: bool,

    pub static fn init(fd: i32, mode: LockMode): FileLockGuard {
        return FileLockGuard {
            fd: fd,
            mode: mode,
            active: true,
        };
    }

    /// Returns `true` if the lock has not yet been released.
    pub fn isActive(): bool {
        return _.active;
    }

    /// Returns the lock mode (`shared` or `exclusive`).
    pub fn lockMode(): LockMode {
        return _.mode;
    }

    /// Explicitly unlock and return any OS error.
    pub fn unlock(*_): !void {
        if (!_.active) {
            return;
        }
        _.active = false;
        try unlockFd(_.fd);
    }

    /// Best-effort unlock for use with `defer guard.deinit();`.
    pub fn deinit(*_) {
        if (_.active) {
            _.active = false;
            unlockFd(_.fd) catch {};
        }
    }
}

/// File handle implementing the full `fs4::FileExt` extension trait API.
pub struct Fs4File {
    fd: i32,
    owned: bool,

    /// Open an existing file read-only.
    pub static fn open(path: []const u8): !Fs4File {
        const fd = try openReadOnlyFd(path);
        return Fs4File { fd: fd, owned: true };
    }

    /// Create or truncate a file for reading and writing.
    pub static fn create(path: []const u8): !Fs4File {
        const fd = try openReadWriteFd(path, true, true);
        return Fs4File { fd: fd, owned: true };
    }

    /// Open (or create if missing) a file for reading and writing without truncating.
    pub static fn openReadWrite(path: []const u8): !Fs4File {
        const fd = try openReadWriteFd(path, true, false);
        return Fs4File { fd: fd, owned: true };
    }

    /// Borrow an existing raw file descriptor without taking ownership.
    pub static fn fromRawFd(fd: i32): Fs4File {
        return Fs4File { fd: fd, owned: false };
    }

    /// Return the underlying raw file descriptor.
    pub fn rawFd(): i32 {
        return _.fd;
    }

    /// Close the file if owned.
    pub fn close(*_) {
        if (_.owned && _.fd >= 0) {
            closeFd(_.fd);
            _.fd = -1;
            _.owned = false;
        }
    }

    /// Alias for `close()` for `defer file.deinit();`.
    pub fn deinit(*_) {
        _.close();
    }

    /// Returns the amount of physical space allocated for this file in bytes.
    pub fn allocatedSize(): !u64 {
        return try allocatedSizeFd(_.fd);
    }

    /// Ensures at least `len` bytes are allocated on disk for this file.
    pub fn allocate(len: u64): !void {
        try allocateFd(_.fd, len);
    }

    /// Truncates or extends the logical length of this file.
    pub fn setLen(len: u64): !void {
        try setLenFd(_.fd, len);
    }

    /// Returns file metadata (`size`, `blocks`, `blksize`, `ino`, `mode`).
    pub fn metadata(): !FileMeta {
        return try fstatxFd(_.fd);
    }

    /// Locks the file for shared (read) access, blocking until available.
    pub fn lockShared(): !void {
        try lockSharedFd(_.fd);
    }

    /// Locks the file for exclusive (write) access, blocking until available.
    pub fn lockExclusive(): !void {
        try lockExclusiveFd(_.fd);
    }

    /// Alias for `lockExclusive()` matching fs4 1.0+ `FileExt::lock`.
    pub fn lock(): !void {
        try lockExclusiveFd(_.fd);
    }

    /// Non-blocking shared lock attempt.
    pub fn tryLockShared(): TryLockResult {
        return tryLockSharedFd(_.fd);
    }

    /// Non-blocking exclusive lock attempt.
    pub fn tryLockExclusive(): TryLockResult {
        return tryLockExclusiveFd(_.fd);
    }

    /// Alias for `tryLockExclusive()` matching fs4 1.0+ `FileExt::try_lock`.
    pub fn tryLock(): TryLockResult {
        return tryLockExclusiveFd(_.fd);
    }

    /// Unlocks the file.
    pub fn unlock(): !void {
        try unlockFd(_.fd);
    }

    /// Acquire a blocking exclusive lock and return an RAII `FileLockGuard`.
    pub fn lockGuard(): !FileLockGuard {
        try _.lockExclusive();
        return FileLockGuard.init(_.fd, LockMode.exclusive);
    }

    /// Acquire a blocking shared lock and return an RAII `FileLockGuard`.
    pub fn lockSharedGuard(): !FileLockGuard {
        try _.lockShared();
        return FileLockGuard.init(_.fd, LockMode.shared);
    }

    /// Attempt to acquire a non-blocking exclusive lock and return an optional `FileLockGuard`.
    pub fn tryLockGuard(): !FileLockGuard? {
        const res = _.tryLockExclusive();
        if (res.isOk()) {
            return FileLockGuard.init(_.fd, LockMode.exclusive);
        }
        if (res.isWouldBlock()) {
            return null;
        }
        return Fs4Error.IoFailure;
    }

    /// Attempt to acquire a non-blocking shared lock and return an optional `FileLockGuard`.
    pub fn tryLockSharedGuard(): !FileLockGuard? {
        const res = _.tryLockShared();
        if (res.isOk()) {
            return FileLockGuard.init(_.fd, LockMode.shared);
        }
        if (res.isWouldBlock()) {
            return null;
        }
        return Fs4Error.IoFailure;
    }
}

/// Async-runtime adapter tag mirroring fs4 feature backends
/// (`std`, `tokio`, `async_std`, `smol`, `fs_err2`, `fs_err3`).
pub enum RuntimeBackend {
    sync_std,
    sync_fs_err2,
    sync_fs_err3,
    async_tokio,
    async_std,
    async_smol,
    async_fs_err2_tokio,
    async_fs_err3_tokio,
}

/// Unified async/sync extension wrapper mirroring `AsyncFileExt` / `DynAsyncFileExt`.
pub struct AsyncFileExt {
    file: Fs4File,
    backend: RuntimeBackend,

    pub static fn init(file: Fs4File, backend: RuntimeBackend): AsyncFileExt {
        return AsyncFileExt { file: file, backend: backend };
    }

    pub static fn tokio(file: Fs4File): AsyncFileExt {
        return AsyncFileExt.init(file, RuntimeBackend.async_tokio);
    }

    pub static fn smol(file: Fs4File): AsyncFileExt {
        return AsyncFileExt.init(file, RuntimeBackend.async_smol);
    }

    pub static fn asyncStd(file: Fs4File): AsyncFileExt {
        return AsyncFileExt.init(file, RuntimeBackend.async_std);
    }

    pub fn runtimeBackend(): RuntimeBackend {
        return _.backend;
    }

    pub fn allocatedSize(): !u64 {
        return try _.file.allocatedSize();
    }

    pub fn allocate(len: u64): !void {
        try _.file.allocate(len);
    }

    pub fn lockShared(): !void {
        try _.file.lockShared();
    }

    pub fn lockExclusive(): !void {
        try _.file.lockExclusive();
    }

    pub fn lock(): !void {
        try _.file.lock();
    }

    pub fn tryLockShared(): TryLockResult {
        return _.file.tryLockShared();
    }

    pub fn tryLockExclusive(): TryLockResult {
        return _.file.tryLockExclusive();
    }

    pub fn tryLock(): TryLockResult {
        return _.file.tryLock();
    }

    pub fn unlock(): !void {
        try _.file.unlock();
    }
}

/// Entry inside an in-memory `AdvisoryLockTable` for unit tests and virtual filesystems.
pub struct AdvisoryLockEntry {
    key_hash: u64,
    shared_count: u32,
    exclusive_owner: u64?,
}

/// In-memory advisory lock table implementing POSIX `flock` upgrade/downgrade semantics
/// (useful for deterministic concurrency tests and virtual/WASI environments).
pub struct AdvisoryLockTable {
    entries: std.ArrayListUnmanaged(AdvisoryLockEntry),

    pub static fn init(): AdvisoryLockTable {
        return AdvisoryLockTable {
            entries: std.ArrayListUnmanaged(AdvisoryLockEntry).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    static fn hashKey(path: []const u8): u64 {
        let h: u64 = 14695981039346656037;
        for (b of path) {
            h ^= @as(u64, b);
            h *%= 1099511628211;
        }
        return h;
    }

    fn findIndex(key_hash: u64): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key_hash == key_hash) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Attempt to acquire an exclusive lock for `owner_id` on `path`.
    pub fn tryLockExclusive(*_, alloc: std.mem.Allocator, path: []const u8, owner_id: u64): !TryLockResult {
        const kh = AdvisoryLockTable.hashKey(path);
        if (idx := _.findIndex(kh)) {
            let entry = &_.entries.items[idx];
            if (owner := entry.exclusive_owner) {
                if (owner == owner_id) {
                    return TryLockResult.ok();
                }
                return TryLockResult.fail(TryLockError.wouldBlock());
            }
            if (entry.shared_count > 0) {
                return TryLockResult.fail(TryLockError.wouldBlock());
            }
            entry.exclusive_owner = owner_id;
            return TryLockResult.ok();
        }
        try _.entries.append(alloc, AdvisoryLockEntry {
            key_hash: kh,
            shared_count: 0,
            exclusive_owner: owner_id,
        });
        return TryLockResult.ok();
    }

    /// Attempt to acquire a shared lock on `path`.
    pub fn tryLockShared(*_, alloc: std.mem.Allocator, path: []const u8, owner_id: u64): !TryLockResult {
        const kh = AdvisoryLockTable.hashKey(path);
        if (idx := _.findIndex(kh)) {
            let entry = &_.entries.items[idx];
            if (owner := entry.exclusive_owner) {
                if (owner == owner_id) {
                    // Downgrade exclusive -> shared
                    entry.exclusive_owner = null;
                    entry.shared_count += 1;
                    return TryLockResult.ok();
                }
                return TryLockResult.fail(TryLockError.wouldBlock());
            }
            entry.shared_count += 1;
            return TryLockResult.ok();
        }
        try _.entries.append(alloc, AdvisoryLockEntry {
            key_hash: kh,
            shared_count: 1,
            exclusive_owner: null,
        });
        return TryLockResult.ok();
    }

    /// Release a lock held by `owner_id` on `path`.
    pub fn unlock(*_, path: []const u8, owner_id: u64) {
        const kh = AdvisoryLockTable.hashKey(path);
        if (idx := _.findIndex(kh)) {
            let entry = &_.entries.items[idx];
            if (owner := entry.exclusive_owner) {
                if (owner == owner_id) {
                    entry.exclusive_owner = null;
                }
            } else if (entry.shared_count > 0) {
                entry.shared_count -= 1;
            }
        }
    }

    /// Returns `true` if `path` currently has any active shared or exclusive lock.
    pub fn isLocked(path: []const u8): bool {
        const kh = AdvisoryLockTable.hashKey(path);
        if (idx := _.findIndex(kh)) {
            const entry = _.entries.items[idx];
            return entry.exclusive_owner != null || entry.shared_count > 0;
        }
        return false;
    }
}
