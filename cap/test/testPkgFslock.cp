// cap/test/testPkgFslock.cp — Comprehensive tests for fslock package
import { test, expect } from "cap:test";
import {
    LockFile,
    ScopedLock,
    FsLockError,
    OsStr,
    OsString,
    EitherOsStr,
    OsStringError,
    WinOverlapped,
    WinLockParams,
    WinWideString,
    WIN_ERROR_LOCK_VIOLATION,
    mapWin32Error,
    validatePathNoInteriorNul,
    makeOsStr,
    currentPid,
} from "fslock";

const std = @import("std");

test("fslock: open, lock, tryLock contention, unlock, ownsLock", () => {
    const path = "/tmp/cp_test_fslock_basic.lock";
    let f1 = try LockFile.open(path);
    defer f1.deinit();

    expect(f1.isOpen()).toBe(true);
    expect(f1.ownsLock()).toBe(false);

    try f1.lock();
    expect(f1.ownsLock()).toBe(true);

    // Second independent handle to the same file cannot acquire non-blocking lock
    let f2 = try LockFile.open(path);
    defer f2.deinit();
    const got2 = try f2.tryLock();
    expect(got2).toBe(false);
    expect(f2.ownsLock()).toBe(false);

    // Unlocking f1 allows f2 to acquire
    try f1.unlock();
    expect(f1.ownsLock()).toBe(false);

    const got2_after = try f2.tryLock();
    expect(got2_after).toBe(true);
    expect(f2.ownsLock()).toBe(true);
    try f2.unlock();
    expect(f2.ownsLock()).toBe(false);
});

test("fslock: lockWithPid, readPid, and tryLockWithPid", () => {
    const path = "/tmp/cp_test_fslock_pid.lock";
    let f = try LockFile.open(path);
    defer f.deinit();

    try f.lockWithPid();
    expect(f.ownsLock()).toBe(true);
    const pid_opt = try f.readPid();
    expect(pid_opt != null).toBe(true);
    expect(pid_opt.? == currentPid()).toBe(true);

    try f.unlock();
    // Unlock truncates the file
    const pid_after = try f.readPid();
    expect(pid_after == null).toBe(true);

    const ok = try f.tryLockWithPid();
    expect(ok).toBe(true);
    const pid2 = try f.readPid();
    expect(pid2.? == currentPid()).toBe(true);
    try f.unlock();
});

test("fslock: ScopedLock RAII and OsStr/OsString/WinWideString helpers", () => {
    const alloc = std.testing.allocator;
    const path = "/tmp/cp_test_fslock_scoped.lock";
    {
        let guard = try ScopedLock.acquireWithPid(path);
        defer guard.deinit();
        expect(guard.ownsLock()).toBe(true);

        const contended = try ScopedLock.tryAcquire(path);
        expect(contended == null).toBe(true);
    }

    // After ScopedLock drops, lock is released
    let guard2 = try ScopedLock.tryAcquire(path);
    expect(guard2 != null).toBe(true);
    guard2.?.deinit();

    // Path validation & OsString
    expect(validatePathNoInteriorNul("valid.lock") == OsStringError.None).toBe(true);
    expect(validatePathNoInteriorNul("bad\x00path") == OsStringError.InteriorNul).toBe(true);
    expect(validatePathNoInteriorNul("") == OsStringError.EmptyPath).toBe(true);

    let e1 = try makeOsStr(alloc, "hello.lock\x00");
    defer e1.deinit();
    expect(e1.isBorrowed()).toBe(true);
    expect(std.mem.eql(u8, e1.asBytes(), "hello.lock")).toBe(true);

    let e2 = try makeOsStr(alloc, "world.lock");
    defer e2.deinit();
    expect(e2.isOwned()).toBe(true);
    expect(std.mem.eql(u8, e2.asBytes(), "world.lock")).toBe(true);

    // Windows helpers
    let wide = try WinWideString.fromUtf8(alloc, "C:\\temp\\test.lock");
    defer wide.deinit();
    let dec_buf: [64]u8 = undefined;
    const decoded = try wide.decodeUtf8(&dec_buf);
    expect(std.mem.eql(u8, decoded, "C:\\temp\\test.lock")).toBe(true);
    expect(mapWin32Error(WIN_ERROR_LOCK_VIOLATION) == FsLockError.WouldBlock).toBe(true);
    const ov = WinOverlapped.atOffset(4096);
    expect(ov.byteOffset() == 4096).toBe(true);
    expect(WinLockParams.nonBlockingExclusive().isExclusive()).toBe(true);
    expect(WinLockParams.nonBlockingExclusive().isNonBlocking()).toBe(true);
});
