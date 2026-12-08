import { LocalWaker, Waker } from "../../packages/local-waker/src/index.cp";
const std = @import("std");

let g_wake_count: usize = 0;
let g_last_ctx: usize = 0;

fn testWakeA(ctx: usize) {
    g_wake_count += 1;
    g_last_ctx = ctx;
}

fn testWakeB(ctx: usize) {
    g_wake_count += 10;
    g_last_ctx = ctx;
}

fn main(): !void {
    let lw = LocalWaker.init();
    try std.testing.expect(!lw.isRegistered());
    try std.testing.expect(std.mem.eql(u8, lw.debugName(), "LocalWaker"));

    // Wake before register is a no-op
    lw.wake();
    try std.testing.expectEqual(@as(usize, 0), g_wake_count);
    try std.testing.expect(lw.take() == null);

    // Register first waker -> returns false
    const w1 = Waker.init(42, testWakeA);
    try std.testing.expect(!lw.register(w1));
    try std.testing.expect(lw.isRegistered());

    // Re-registering equivalent waker -> returns true
    const w1_dup = Waker.init(42, testWakeA);
    try std.testing.expect(lw.register(w1_dup));

    // Replacing with a different waker -> returns true and replaces
    const w2 = Waker.init(99, testWakeB);
    try std.testing.expect(lw.register(w2));

    // Wake fires w2 and clears registration
    lw.wake();
    try std.testing.expectEqual(@as(usize, 10), g_wake_count);
    try std.testing.expectEqual(@as(usize, 99), g_last_ctx);
    try std.testing.expect(!lw.isRegistered());

    // Second wake is a no-op
    lw.wake();
    try std.testing.expectEqual(@as(usize, 10), g_wake_count);

    // Register & take
    try std.testing.expect(!lw.register(w1));
    const taken = lw.take();
    try std.testing.expect(taken != null);
    try std.testing.expect(!lw.isRegistered());
    if (tw := taken) {
        tw.wakeByRef();
    }
    try std.testing.expectEqual(@as(usize, 11), g_wake_count);
    try std.testing.expectEqual(@as(usize, 42), g_last_ctx);

    // Noop waker
    const wn = Waker.noop();
    wn.wake();
    try std.testing.expectEqual(@as(usize, 11), g_wake_count);
}
