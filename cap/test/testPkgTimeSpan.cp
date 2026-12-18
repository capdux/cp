// Tests for time-span (npm/time-span@5.1.0)
import { test, expect } from "cap:test";
import { HwTimer } from "cap:bench";
import { TimeSpan, timeSpan } from "time-span";

test("time-span: monotonic elapsed measurement is non-negative and consistent", () => {
    const end = timeSpan();
    let sum: u64 = 0;
    for (i of 0..10000) {
        sum += @as(u64, @intCast(i));
    }
    expect(sum > 0).toBe(true);

    const ns = end.nanoseconds();
    const ms = end.milliseconds();
    const sec = end.seconds();
    const rnd = end.rounded();

    expect(ns >= 0).toBe(true);
    expect(ms >= 0.0).toBe(true);
    expect(sec >= 0.0).toBe(true);
    expect(rnd >= 0).toBe(true);
});

test("time-span: fromStartNs produces accurate ms, rounded, and seconds", () => {
    const now = HwTimer.nowNs();
    const span = TimeSpan.fromStartNs(now - 1_500_000_000); // 1.5s ago
    const ms = span.milliseconds();
    const sec = span.seconds();
    const rnd = span.rounded();

    expect(ms >= 1500.0 && ms < 2500.0).toBe(true);
    expect(sec >= 1.5 && sec < 2.5).toBe(true);
    expect(rnd >= 1500 && rnd < 2500).toBe(true);
});
