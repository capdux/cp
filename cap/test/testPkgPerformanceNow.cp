// Tests for performance-now (npm/performance-now@2.1.0)
const std = @import("std");
import { PerfClock } from "cap:perf";
import { now, nowNs, nowWithClock } from "performance-now";

pub fn main(): !void {
    const t1 = now();
    const n1 = nowNs();
    try std.testing.expect(t1 >= 0.0);

    // Monotonicity check
    const t2 = now();
    const n2 = nowNs();
    try std.testing.expect(t2 >= t1);
    try std.testing.expect(n2 >= n1);

    // Deterministic virtual clock check
    let clk = PerfClock.virtual(1_000_000_000);
    const origin = clk.nowNs();
    try std.testing.expectEqual(@as(f64, 0.0), nowWithClock(&clk, origin));

    clk.advance(2_500_000); // +2.5 ms
    const elapsed = nowWithClock(&clk, origin);
    try std.testing.expect(elapsed >= 2.499 and elapsed <= 2.501);

    clk.advance(500_000); // +0.5 ms -> total 3.0 ms
    const elapsed2 = nowWithClock(&clk, origin);
    try std.testing.expect(elapsed2 >= 2.999 and elapsed2 <= 3.001);
}
