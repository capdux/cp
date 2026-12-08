import {
    LockManager,
    LockOptions,
    UnlockOptions,
    CheckOptions,
    RetryOptions,
    LockError,
    MtimePrecision,
    normalizeLockOptions,
    computeRetryDelayMs,
    isLockStale,
    getMtimeMs,
    makePathZ,
    setPathUtimesMs,
} from "../../packages/proper-lockfile/src/index.cp";
const std = @import("std");

let g_compromised_hits: u32 = 0;

fn onCompromisedCb(e: LockError) {
    if (e == LockError.ECOMPROMISED) {
        g_compromised_hits += 1;
    }
}

fn mkdirPath(path: []const u8) {
    let b: [4096]u8 = undefined;
    const pz = makePathZ(&b, path) catch return;
    * = std.os.linux.mkdirat(std.os.linux.AT.FDCWD, pz, 0o755);
}

fn rmdirPath(path: []const u8) {
    let b: [4096]u8 = undefined;
    const pz = makePathZ(&b, path) catch return;
    * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, pz, std.os.linux.AT.REMOVEDIR);
}

fn unlinkPath(path: []const u8) {
    let b: [4096]u8 = undefined;
    const pz = makePathZ(&b, path) catch return;
    * = std.os.linux.unlinkat(std.os.linux.AT.FDCWD, pz, 0);
}

fn createTestFile(path: []const u8): !void {
    let b: [4096]u8 = undefined;
    const pz = try makePathZ(&b, path);
    const flags = std.os.linux.O{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true };
    const rc = std.os.linux.openat(std.os.linux.AT.FDCWD, pz, flags, 0o644);
    if (std.os.linux.errno(rc) != .SUCCESS) return error.IoError;
    const fd: i32 = @intCast(rc);
    * = std.os.linux.write(fd, "hello lock", 10);
    * = std.os.linux.close(fd);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    const base_dir = "/tmp/cp_test_proper_lockfile";
    const target_file = "/tmp/cp_test_proper_lockfile/target.txt";
    const lock_dir = "/tmp/cp_test_proper_lockfile/target.txt.lock";

    rmdirPath(lock_dir);
    unlinkPath(target_file);
    rmdirPath(base_dir);
    mkdirPath(base_dir);
    try createTestFile(target_file);
    defer {
        rmdirPath(lock_dir);
        unlinkPath(target_file);
        rmdirPath(base_dir);
    }

    // 1. Options normalization & backoff math
    const norm = normalizeLockOptions(LockOptions{ .stale = 500, .update = 99999 });
    try std.testing.expectEqual(@as(i64, 2000), norm.stale);
    try std.testing.expectEqual(@as(i64, 1000), norm.update);

    const d0 = computeRetryDelayMs(RetryOptions{ .min_timeout_ms = 100, .factor = 2.0 }, 0, 0);
    const d2 = computeRetryDelayMs(RetryOptions{ .min_timeout_ms = 100, .factor = 2.0 }, 2, 0);
    try std.testing.expectEqual(@as(u64, 100), d0);
    try std.testing.expectEqual(@as(u64, 400), d2);

    try std.testing.expectEqual(@as(i64, 2000), getMtimeMs(MtimePrecision.seconds, 1001));
    try std.testing.expectEqual(@as(i64, 1001), getMtimeMs(MtimePrecision.milliseconds, 1001));
    try std.testing.expect(isLockStale(1000, 15000, 10000));
    try std.testing.expect(!isLockStale(10000, 15000, 10000));

    // 2. Lock, check, double-lock rejection (ELOCKED), updateLock heartbeat, release & ERELEASED
    let mgr = LockManager.init(alloc);
    defer mgr.deinit();

    try std.testing.expect(!(try mgr.check(target_file, CheckOptions{})));

    let handle = try mgr.lock(target_file, LockOptions{ .stale = 5000 });
    defer handle.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1), mgr.activeLockCount());
    try std.testing.expect(try mgr.check(target_file, CheckOptions{}));

    // Double lock should fail with ELOCKED
    try std.testing.expectError(LockError.ELOCKED, mgr.lock(target_file, LockOptions{ .stale = 5000 }));

    // Sync lock with retries > 0 should fail with ESYNC
    try std.testing.expectError(
        LockError.ESYNC,
        mgr.lockSync(target_file, LockOptions{ .retries = RetryOptions{ .retries = 2 } }),
    );

    // Heartbeat updateLock succeeds
    try mgr.updateLock(target_file, true);

    // Release and verify ERELEASED on second release
    try handle.release();
    try std.testing.expectEqual(@as(usize, 0), mgr.activeLockCount());
    try std.testing.expect(!(try mgr.check(target_file, CheckOptions{})));
    try std.testing.expectError(LockError.ERELEASED, handle.release());

    // Unlocking unowned file returns ENOTACQUIRED
    try std.testing.expectError(LockError.ENOTACQUIRED, mgr.unlock(target_file, UnlockOptions{}));

    // 3. Stale lock recovery
    mkdirPath(lock_dir);
    try setPathUtimesMs(lock_dir, 1_000_000);
    try std.testing.expect(!(try mgr.check(target_file, CheckOptions{ .stale = 2000 })));

    let h2 = try mgr.lockSync(target_file, LockOptions{
        .stale = 2000,
        .on_compromised = onCompromisedCb,
    });
    defer h2.deinit(alloc);
    try std.testing.expect(try mgr.checkSync(target_file, CheckOptions{ .stale = 2000 }));

    // 4. Compromised detection when external actor deletes lockfile
    rmdirPath(lock_dir);
    try std.testing.expectError(LockError.ECOMPROMISED, mgr.updateLock(target_file, true));
    try std.testing.expectEqual(@as(u32, 1), g_compromised_hits);
    try std.testing.expectEqual(@as(usize, 0), mgr.activeLockCount());
}
