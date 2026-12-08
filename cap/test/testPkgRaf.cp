import { RafScheduler, FRAME_DURATION_MS } from "../../packages/raf/src/index.cp";
const std = @import("std");

let g_calls: usize = 0;
let g_last_ts: f64 = -1.0;

fn onFrame(ts: f64) {
    g_calls += 1;
    g_last_ts = ts;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try std.testing.expect(FRAME_DURATION_MS > 16.0 && FRAME_DURATION_MS < 17.0);

    let sched = RafScheduler.init();
    defer sched.deinit(alloc);

    const h1 = try sched.requestAnimationFrame(alloc, onFrame);
    const h2 = try sched.requestAnimationFrame(alloc, onFrame);
    const h3 = try sched.requestAnimationFrame(alloc, onFrame);
    try std.testing.expectEqual(@as(u64, 1), h1);
    try std.testing.expectEqual(@as(u64, 2), h2);
    try std.testing.expectEqual(@as(u64, 3), h3);
    try std.testing.expectEqual(@as(usize, 3), sched.pendingCount());

    // Cancel h2
    sched.cancelAnimationFrame(h2);

    const ran = try sched.flush(alloc);
    try std.testing.expectEqual(@as(usize, 2), ran);
    try std.testing.expectEqual(@as(usize, 2), g_calls);
    try std.testing.expect(g_last_ts >= 0.0);
    try std.testing.expectEqual(@as(usize, 0), sched.pendingCount());
}
