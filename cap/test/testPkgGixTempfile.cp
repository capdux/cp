import {
    TempfileError,
    ContainingDirectory,
    AutoRemove,
    SeekFrom,
    WritableHandle,
    ClosedHandle,
    SignalMode,
    SharedPermissions,
    Retries,
    createDirAll,
    new,
    writableAt,
    markAt,
    activeTempfileCount,
    cleanupTempfiles,
    setup,
    currentSignalMode,
    resetSignalState,
} from "../../packages/gix-tempfile/src/index.cp";
const std = @import("std");

fn pathExists(alloc: std.mem.Allocator, p: []const u8): bool {
    let buf = alloc.alloc(u8, p.len + 1) catch return false;
    defer alloc.free(buf);
    @memcpy(buf[0..p.len], p);
    buf[p.len] = 0;
    const z: [*:0]const u8 = unsafe { @ptrCast(buf.ptr) };
    const fd = std.c.open(z, .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return false;
    * = std.c.close(fd);
    return true;
}

fn unlinkPath(p: [*:0]const u8) {
    * = std.c.unlink(p);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    const base_dir = "/tmp/cp_test_gix_tempfile_suite";
    try createDirAll(alloc, base_dir, Retries.default());
    defer * = std.c.rmdir("/tmp/cp_test_gix_tempfile_suite");

    // 1. Signal mode setup (Mode.None keeps OS signal handlers untouched in test)
    resetSignalState();
    setup(SignalMode.None);
    try std.testing.expectEqual(SignalMode.None, currentSignalMode());

    // 2. Random tempfile creation, write, seek, read, and auto-cleanup on deinit
    {
        let tf = try new(alloc, base_dir, ContainingDirectory.exists(), AutoRemove.tempfile());
        try std.testing.expect(tf.isAlive());
        try std.testing.expectEqual(@as(usize, 1), activeTempfileCount());

        const p = try tf.pathCopy(alloc);
        defer alloc.free(p);
        try std.testing.expect(pathExists(alloc, p));

        try tf.writeAll("hello gix-tempfile");
        try tf.flush();
        const pos = try tf.seek(SeekFrom.Start, 0);
        try std.testing.expectEqual(@as(u64, 0), pos);

        let rbuf: [32]u8 = undefined;
        const n = try tf.read(rbuf[0..32]);
        try std.testing.expectEqualStrings("hello gix-tempfile", rbuf[0..n]);

        tf.deinit();
        try std.testing.expect(!tf.isAlive());
        try std.testing.expect(!pathExists(alloc, p));
        try std.testing.expectEqual(@as(usize, 0), activeTempfileCount());
    }

    // 3. writableAt -> write -> persist atomically to destination
    {
        const lock_path = "/tmp/cp_test_gix_tempfile_suite/config.lock";
        const dest_path = "/tmp/cp_test_gix_tempfile_suite/config";
        unlinkPath("/tmp/cp_test_gix_tempfile_suite/config.lock");
        unlinkPath("/tmp/cp_test_gix_tempfile_suite/config");
        defer unlinkPath("/tmp/cp_test_gix_tempfile_suite/config");

        let tf = try writableAt(alloc, lock_path, ContainingDirectory.exists(), AutoRemove.tempfile());
        try tf.writeAll("new = value\n");
        let outcome = tf.persist(dest_path);
        try std.testing.expect(outcome.isOk());
        outcome.closeFd();

        try std.testing.expect(!pathExists(alloc, lock_path));
        try std.testing.expect(pathExists(alloc, dest_path));
        try std.testing.expectEqual(@as(usize, 0), activeTempfileCount());
    }

    // 4. writableAt -> close -> ClosedHandle -> persist
    {
        const src_path = "/tmp/cp_test_gix_tempfile_suite/closed.tmp";
        const dst_path = "/tmp/cp_test_gix_tempfile_suite/closed.final";
        unlinkPath("/tmp/cp_test_gix_tempfile_suite/closed.tmp");
        unlinkPath("/tmp/cp_test_gix_tempfile_suite/closed.final");
        defer unlinkPath("/tmp/cp_test_gix_tempfile_suite/closed.final");

        let tf = try writableAt(alloc, src_path, ContainingDirectory.exists(), AutoRemove.tempfile());
        try tf.writeAll("closed payload");
        let closed = try tf.close();
        try std.testing.expect(closed.isAlive());
        const out = closed.persist(dst_path);
        try std.testing.expect(out.isOk());
        try std.testing.expect(!pathExists(alloc, src_path));
        try std.testing.expect(pathExists(alloc, dst_path));
    }

    // 5. markAt + CreateAllRaceProof + TempfileAndEmptyParentDirectoriesUntil
    {
        const nested_file = "/tmp/cp_test_gix_tempfile_suite/a/b/marker.lock";
        const dir_cfg = ContainingDirectory.createAllRaceProof(Retries.default(), SharedPermissions.umask());
        const cleanup_cfg = try AutoRemove.tempfileAndEmptyParentsUntil(alloc, base_dir);

        let marker = try markAt(alloc, nested_file, dir_cfg, cleanup_cfg);
        try std.testing.expect(pathExists(alloc, nested_file));
        marker.deinit();
        try std.testing.expect(!pathExists(alloc, nested_file));
        try std.testing.expect(!pathExists(alloc, "/tmp/cp_test_gix_tempfile_suite/a/b"));
        try std.testing.expect(!pathExists(alloc, "/tmp/cp_test_gix_tempfile_suite/a"));
    }

    // 6. Registry cleanupTempfiles removes leaked active tempfiles
    {
        let tf1 = try new(alloc, base_dir, ContainingDirectory.exists(), AutoRemove.tempfile());
        const p1 = try tf1.pathCopy(alloc);
        defer alloc.free(p1);
        try std.testing.expect(pathExists(alloc, p1));
        cleanupTempfiles();
        try std.testing.expect(!pathExists(alloc, p1));
        try std.testing.expectEqual(@as(usize, 0), activeTempfileCount());
        tf1.deinit();
    }
}
