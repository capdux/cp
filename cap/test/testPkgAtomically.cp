const std = @import("std");
import {
    readFileSync,
    writeFileSync,
    ReadOptions,
    WriteOptions,
    Scheduler,
    TempManager,
    truncate,
    LIMIT_BASENAME_LENGTH,
    isExceptionCode,
    cleanupTempFile,
} from "../../packages/atomically/src/index.cp";

let g_sched_order: [4]u8 = [0, 0, 0, 0];
let g_sched_idx: usize = 0;

fn jobCallbackA(ctx: *anyopaque) {
    * = ctx;
    g_sched_order[g_sched_idx] = 'A';
    g_sched_idx += 1;
}

fn jobCallbackB(ctx: *anyopaque) {
    * = ctx;
    g_sched_order[g_sched_idx] = 'B';
    g_sched_idx += 1;
}

let g_tmp_seen: bool = false;
fn onTmpCreated(path: []const u8) {
    if (std.mem.indexOf(u8, path, ".tmp-") != null) {
        g_tmp_seen = true;
    }
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Atomic write & read roundtrip
    const target = "/tmp/test_atomically_cp_dir/hello.txt";
    try writeFileSync(alloc, target, "atomic-payload-v1", WriteOptions{ tmpCreated: onTmpCreated });
    try std.testing.expect(g_tmp_seen);
    try std.testing.expectEqualStrings("atomic-payload-v1", try readFileSync(target, ReadOptions{}));

    // Overwrite atomically
    try writeFileSync(alloc, target, "atomic-payload-v2", WriteOptions{});
    try std.testing.expectEqualStrings("atomic-payload-v2", try readFileSync(target, ReadOptions{}));
    cleanupTempFile(target);

    // 2. TempManager create, get, dispose, purgeSync
    let tm = TempManager.init(alloc);
    defer tm.deinit();
    const t1 = try tm.get("/tmp/sample.txt", true);
    defer alloc.free(t1);
    try std.testing.expect(std.mem.indexOf(u8, t1, ".tmp-") != null);
    tm.dispose(t1);

    // 3. Long filename truncation preserving extension + .tmp- suffix
    const long_name = "/tmp/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.json.tmp-1700000001abcdef";
    const truncated = try truncate(alloc, long_name);
    defer alloc.free(truncated);
    try std.testing.expect(truncated.len <= 5 + LIMIT_BASENAME_LENGTH);
    try std.testing.expect(std.mem.endsWith(u8, truncated, ".json.tmp-1700000001abcdef"));

    // 4. Per-path FIFO Scheduler
    let sched = Scheduler.init(alloc);
    defer sched.deinit();
    let dummy: u8 = 0;
    const ran_now = try sched.schedule("/tmp/a", jobCallbackA, &dummy);
    try std.testing.expect(ran_now);
    const ran_second = try sched.schedule("/tmp/a", jobCallbackB, &dummy);
    try std.testing.expect(!ran_second);
    try std.testing.expectEqual(@as(usize, 2), sched.pendingCount("/tmp/a"));
    sched.next("/tmp/a");
    try std.testing.expectEqual(@as(usize, 1), sched.pendingCount("/tmp/a"));
    sched.next("/tmp/a");
    try std.testing.expectEqual(@as(usize, 0), sched.pendingCount("/tmp/a"));
    try std.testing.expectEqual(@as(u8, 'A'), g_sched_order[0]);
    try std.testing.expectEqual(@as(u8, 'B'), g_sched_order[1]);

    // 5. Exception code classification
    try std.testing.expect(isExceptionCode("ENAMETOOLONG"));
    try std.testing.expect(isExceptionCode("EBUSY"));
    try std.testing.expect(!isExceptionCode("UNKNOWN"));
}
