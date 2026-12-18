// Tests for fd-lock (crates.io/fd-lock@4.0.4)
const std = @import("std");
import { test, expect } from "cap:test";
import { FD } from "cap:sys";
import {
    RwLock as FdRwLock,
    FdLock,
    LockError,
    LockMode,
    LockStatus,
    LockBackend,
    FlockOperation,
    WinOverlapped,
    UnsupportedRwLock,
    activeBackend,
    mapWindowsError,
    mapPosixErrno,
    openLockFile,
    isFdUncontended,
    WIN_ERROR_LOCK_VIOLATION,
    WIN_LOCKFILE_EXCLUSIVE_LOCK,
    WIN_LOCKFILE_FAIL_IMMEDIATELY,
} from "fd-lock";

const TEST_LOCK_PATH: []const u8 = "/tmp/cp_test_fd_lock_404.lock";

test("fd-lock: RwLock shared read allows multiple readers, blocks exclusive writer", () => {
    let f1 = try openLockFile(TEST_LOCK_PATH, true);
    defer f1.deinit();
    let f2 = try openLockFile(TEST_LOCK_PATH, true);
    defer f2.deinit();

    let l1 = FdRwLock(FD).new(f1.asFd());
    let l2 = FdRwLock(FD).new(f2.asFd());

    // Acquire shared read lock on l1
    let r1 = try l1.tryRead();
    defer r1.deinit();
    expect(r1.isLocked()).toBe(true);
    expect(r1.deref().raw == f1.rawFd()).toBe(true);

    // Second shared reader on l2 succeeds concurrently
    let r2 = try l2.tryRead();
    expect(r2.isLocked()).toBe(true);
    try r2.unlock();
    expect(r2.isLocked()).toBe(false);

    // Exclusive writer on l2 must fail with WouldBlock while r1 is held
    let write_blocked = false;
    let w_attempt = l2.tryWrite() catch |e| {
        if (e == LockError.WouldBlock) write_blocked = true;
        null
    };
    expect(w_attempt == null).toBe(true);
    expect(write_blocked).toBe(true);

    // Release r1, then l2.tryWrite() succeeds
    try r1.unlock();
    let w2 = try l2.tryWrite();
    defer w2.deinit();
    expect(w2.isLocked()).toBe(true);
    expect(w2.derefMut().raw == f2.rawFd()).toBe(true);

    // While w2 holds exclusive lock, l1.tryRead() and l1.tryWrite() both fail with WouldBlock
    let read_blocked = false;
    let r_attempt = l1.tryRead() catch |e| {
        if (e == LockError.WouldBlock) read_blocked = true;
        null
    };
    expect(r_attempt == null).toBe(true);
    expect(read_blocked).toBe(true);

    expect(l1.probeExclusive() == .LockedByOther).toBe(true);
});

test("fd-lock: FdLock convert upgrade/downgrade and uncontended probe", () => {
    let f1 = try openLockFile(TEST_LOCK_PATH, true);
    defer f1.deinit();
    let f2 = try openLockFile(TEST_LOCK_PATH, true);
    defer f2.deinit();

    expect(isFdUncontended(f1.rawFd())).toBe(true);

    let g = try f1.read();
    defer g.deinit();
    expect(g.lockMode() == .Shared).toBe(true);

    // Upgrade to exclusive (non-blocking)
    try g.convert(.Exclusive, true);
    expect(g.lockMode() == .Exclusive).toBe(true);
    expect(isFdUncontended(f2.rawFd())).toBe(false);

    // Downgrade back to shared
    try g.convert(.Shared, true);
    expect(g.lockMode() == .Shared).toBe(true);

    // Explicit unlock + double-unlock returns AlreadyUnlocked
    try g.unlock();
    let already_unlocked = false;
    g.unlock() catch |e| {
        if (e == LockError.AlreadyUnlocked) already_unlocked = true;
    };
    expect(already_unlocked).toBe(true);
    expect(isFdUncontended(f2.rawFd())).toBe(true);
});

test("fd-lock: intoInner, invalid fd, backend metadata, Windows/Unsupported parity", () => {
    let raw_lock = FdRwLock(i32).init(-1);
    let bad_fd = false;
    * = raw_lock.tryRead() catch |e| {
        if (e == LockError.BadFileDescriptor) bad_fd = true;
        null
    };
    expect(bad_fd).toBe(true);
    expect(raw_lock.intoInner()).toBe(-1);

    expect(activeBackend() == .UnixFlock).toBe(true);
    expect(FlockOperation.NonBlockingLockExclusive.isNonBlocking()).toBe(true);
    expect(FlockOperation.NonBlockingLockExclusive.isExclusive()).toBe(true);
    expect(FlockOperation.NonBlockingLockExclusive.toWindowsFlags()).toBe(
        WIN_LOCKFILE_EXCLUSIVE_LOCK | WIN_LOCKFILE_FAIL_IMMEDIATELY
    );

    const ov = WinOverlapped.atOffset(0x0000_0002_0000_0010);
    expect(ov.byteOffset()).toBe(0x0000_0002_0000_0010);
    expect(mapWindowsError(WIN_ERROR_LOCK_VIOLATION) == LockError.WouldBlock).toBe(true);
    expect(mapPosixErrno(11) == LockError.WouldBlock).toBe(true);

    let unsup = UnsupportedRwLock(i32).init(42);
    let is_unsup = false;
    unsup.read() catch |e| {
        if (e == LockError.Unsupported) is_unsup = true;
    };
    expect(is_unsup).toBe(true);
    expect(unsup.intoInner()).toBe(42);
});
