// Tests for scheduled-thread-pool (crates.io/scheduled-thread-pool@0.2.8)
const std = @import("std");
import { test, expect } from "cap:test";
import { Duration } from "cap:time/clock";
import {
    ScheduledThreadPool,
    OnPoolDropBehavior,
    JobHandle,
} from "scheduled-thread-pool";

fn incrementCounter(ctx: (*anyopaque)?) {
    unsafe {
        const counter: *std.atomic.Value(usize) = @ptrCast(@alignCast(ctx.?));
        * = counter.fetchAdd(1, .seq_cst);
    }
}

fn dynamicCounter(ctx: (*anyopaque)?): Duration? {
    unsafe {
        const counter: *std.atomic.Value(usize) = @ptrCast(@alignCast(ctx.?));
        const prev = counter.fetchAdd(1, .seq_cst);
        if (prev < 2) {
            return Duration.fromMillis(5);
        }
    }
    return null;
}

test("scheduled-thread-pool: immediate execute and execute_after", () => {
    const allocator = std.testing.allocator;
    let counter = std.atomic.Value(usize).init(0);

    {
        let pool = try ScheduledThreadPool.init(allocator, 2);
        defer pool.deinit();
        expect(pool.threadCount() == 2);
        expect(!pool.isShutdown());

        let h1 = try pool.execute(incrementCounter, &counter);
        defer h1.deinit();
        let h2 = try pool.execute_after(Duration.fromMillis(10), incrementCounter, &counter);
        defer h2.deinit();
    }

    // CompletePendingScheduled (default) guarantees both jobs completed before deinit returned
    expect(counter.load(.seq_cst) == 2);
});

test("scheduled-thread-pool: JobHandle cancel and DiscardPendingScheduled", () => {
    const allocator = std.testing.allocator;
    let counter = std.atomic.Value(usize).init(0);

    {
        let stage = try ScheduledThreadPool.builder().numThreads(1);
        stage = stage.threadNamePattern("worker-{}");
        stage = stage.onDropBehavior(OnPoolDropBehavior.DiscardPendingScheduled);
        let pool = try stage.build(allocator);
        defer pool.deinit();

        let h1 = try pool.execute_after(Duration.fromMillis(200), incrementCounter, &counter);
        h1.cancel();
        expect(h1.isCanceled());
        h1.deinit();

        let h2 = try pool.execute_after(Duration.fromSeconds(10), incrementCounter, &counter);
        defer h2.deinit();
    }

    expect(counter.load(.seq_cst) == 0);
});

test("scheduled-thread-pool: fixed rate, fixed delay, and dynamic rate", () => {
    const allocator = std.testing.allocator;
    let fixed_counter = std.atomic.Value(usize).init(0);
    let delay_counter = std.atomic.Value(usize).init(0);
    let dyn_counter = std.atomic.Value(usize).init(0);

    {
        let pool = try ScheduledThreadPool.withName(allocator, "sched-{}", 2);
        defer pool.deinit();

        let hr = try pool.execute_at_fixed_rate(
            Duration.fromMillis(2),
            Duration.fromMillis(5),
            incrementCounter,
            &fixed_counter,
        );
        defer hr.deinit();

        let hd = try pool.execute_with_fixed_delay(
            Duration.fromMillis(2),
            Duration.fromMillis(5),
            incrementCounter,
            &delay_counter,
        );
        defer hd.deinit();

        let hdyn = try pool.executeAtDynamicRate(
            Duration.fromMillis(2),
            dynamicCounter,
            &dyn_counter,
        );
        defer hdyn.deinit();

        // Wait until dynamic job reaches 3 runs and periodic jobs run at least twice
        let spins: usize = 0;
        while (spins < 200) {
            if (dyn_counter.load(.seq_cst) >= 3 and fixed_counter.load(.seq_cst) >= 2 and delay_counter.load(.seq_cst) >= 2) {
                break;
            }
            const ts: std.c.timespec = .{ .sec = 0, .nsec = 5 * std.time.ns_per_ms };
            * = std.c.nanosleep(&ts, null);
            spins += 1;
        }
        hr.cancel();
        hd.cancel();
    }

    expect(fixed_counter.load(.seq_cst) >= 2);
    expect(delay_counter.load(.seq_cst) >= 2);
    expect(dyn_counter.load(.seq_cst) == 3);
    expect(std.meta.isError(ScheduledThreadPool.init(allocator, 0)));
});
