import {
    FsStats,
    TryLockError,
    IoError,
    IoErrorKind,
    lockContendedError,
    statvfs,
    freeSpace,
    availableSpace,
    totalSpace,
    allocationGranularity,
    Fs4File,
    AsyncFileExt,
    AdvisoryLockTable,
    PathAwareFile,
    ByteRangeLock,
    LockMode,
    WinOverlapped,
    statsFromWin32DiskSpace,
    win32ErrorToTryLockError,
    WIN32_ERROR_LOCK_VIOLATION,
    removeFile,
} from "../../packages/fs4/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Real OS statvfs on /tmp
    const stats = try statvfs("/tmp");
    try std.testing.expect(stats.totalSpace() > 0);
    try std.testing.expect(stats.allocationGranularity() > 0);
    try std.testing.expect(stats.freeSpace() <= stats.totalSpace());
    try std.testing.expect(stats.availableSpace() <= stats.freeSpace());

    const fs_free = try freeSpace("/tmp");
    const fs_avail = try availableSpace("/tmp");
    const fs_total = try totalSpace("/tmp");
    const fs_gran = try allocationGranularity("/tmp");
    try std.testing.expect(fs_total > 0);
    try std.testing.expect(fs_gran > 0);
    try std.testing.expect(fs_avail <= fs_free);

    // FsStats methods
    const s2 = stats.clone();
    try std.testing.expect(stats.eql(s2));
    try std.testing.expectEqual(stats.hash(), s2.hash());
    const dbg = try stats.formatDebug(alloc);
    defer alloc.free(dbg);
    try std.testing.expect(std.mem.indexOf(u8, dbg, "FsStats") != null);

    // 2. TryLockError conversions (matching upstream fs4 1.0 tests)
    const wb_io = lockContendedError();
    try std.testing.expect(wb_io.isWouldBlock());
    const tle_wb = TryLockError.fromIoError(wb_io);
    try std.testing.expect(tle_wb.isWouldBlock());
    try std.testing.expect(!tle_wb.isIoError());
    try std.testing.expect(tle_wb.intoIoError().isWouldBlock());
    try std.testing.expect(std.mem.indexOf(u8, tle_wb.display(), "would block") != null);

    const perm_io = IoError.fromKind(IoErrorKind.permission_denied);
    const tle_perm = TryLockError.fromIoError(perm_io);
    try std.testing.expect(!tle_perm.isWouldBlock());
    try std.testing.expect(tle_perm.isIoError());
    try std.testing.expectEqual(IoErrorKind.permission_denied, tle_perm.intoIoError().kind);

    // 3. Real OS file locking (exclusive, shared, non-blocking contention, downgrade, unlock)
    const test_path = "/tmp/cp_test_fs4_lock_file.tmp";
    let f1 = try Fs4File.create(test_path);
    defer {
        f1.deinit();
        removeFile(test_path) catch {};
    }
    let f2 = try Fs4File.openReadWrite(test_path);
    defer f2.deinit();

    // Exclusive lock on f1 blocks tryLock on f2
    try f1.lock();
    const r_ex = f2.tryLock();
    try std.testing.expect(!r_ex.isOk());
    try std.testing.expect(r_ex.isWouldBlock());

    // Downgrade f1 to shared lock -> f2 can also acquire shared lock
    try f1.lockShared();
    const r_sh = f2.tryLockShared();
    try std.testing.expect(r_sh.isOk());

    // While both hold shared locks, f2 cannot upgrade to exclusive
    const r_up = f2.tryLock();
    try std.testing.expect(r_up.isWouldBlock());

    try f1.unlock();
    try f2.unlock();

    // RAII FileLockGuard
    {
        let guard = try f1.lockGuard();
        defer guard.deinit();
        try std.testing.expect(guard.isActive());
        try std.testing.expect(f2.tryLock().isWouldBlock());
    }
    // After guard deinit, f2 can acquire exclusive lock
    try std.testing.expect(f2.tryLock().isOk());
    try f2.unlock();

    // 4. Real OS allocate & allocatedSize
    try f1.allocate(8192);
    const alloc_sz = try f1.allocatedSize();
    try std.testing.expect(alloc_sz >= 8192);
    const meta = try f1.metadata();
    try std.testing.expect(meta.len() >= 8192);

    // 5. AsyncFileExt & PathAwareFile wrappers
    const af = AsyncFileExt.tokio(Fs4File.fromRawFd(f1.rawFd()));
    try af.lockShared();
    try af.unlock();

    let pf = try PathAwareFile.openReadWrite(test_path);
    defer pf.deinit();
    try std.testing.expect(std.mem.eql(u8, pf.pathSlice(), test_path));
    const perr = try pf.formatOpError(alloc, "lock", wb_io);
    defer alloc.free(perr);
    try std.testing.expect(std.mem.indexOf(u8, perr, test_path) != null);

    // 6. AdvisoryLockTable & Windows compat helpers
    let tbl = AdvisoryLockTable.init();
    defer tbl.deinit(alloc);
    const t1 = try tbl.tryLockExclusive(alloc, "/a", 1);
    try std.testing.expect(t1.isOk());
    const t2 = try tbl.tryLockExclusive(alloc, "/a", 2);
    try std.testing.expect(t2.isWouldBlock());
    tbl.unlock("/a", 1);
    try std.testing.expect(!tbl.isLocked("/a"));

    const win_stats = statsFromWin32DiskSpace(1024, 4096, 2048, 8, 512);
    try std.testing.expectEqual(@as(u64, 4096), win_stats.allocationGranularity());
    try std.testing.expect(win32ErrorToTryLockError(WIN32_ERROR_LOCK_VIOLATION).isWouldBlock());
    const ov = WinOverlapped.atOffset(0x0000_0001_0000_0020);
    try std.testing.expectEqual(@as(u64, 0x0000_0001_0000_0020), ov.fullOffset());
    const br1 = ByteRangeLock.range(0, 100, LockMode.exclusive);
    const br2 = ByteRangeLock.range(50, 100, LockMode.shared);
    try std.testing.expect(br1.conflictsWith(br2));
}
