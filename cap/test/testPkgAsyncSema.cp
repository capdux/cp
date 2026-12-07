// Tests for async-sema (npm/async-sema@3.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    pow2AtLeast,
    getCapacity,
    Deque,
    Sema,
    SemaOptions,
    RateLimit,
    RateLimitOptions,
} from "async-sema";

let g_pause_count: usize = 0;
let g_resume_count: usize = 0;

fn onPause() {
    g_pause_count += 1;
}

fn onResume() {
    g_resume_count += 1;
}

fn customToken(idx: usize): u64 {
    return 100 + @as(u64, @intCast(idx));
}

test("async-sema: pow2AtLeast, getCapacity, and Deque ring-buffer wrap/resize", () => {
    const alloc = std.testing.allocator;
    expect(pow2AtLeast(1)).toBe(usize(1));
    expect(pow2AtLeast(17)).toBe(usize(32));
    expect(getCapacity(4)).toBe(usize(16));
    expect(getCapacity(20)).toBe(usize(32));

    let dq = try Deque.init(alloc, 4);
    defer dq.deinit(alloc);
    for (i of 0..25) {
        * = try dq.push(alloc, @as(u64, @intCast(i + 1)));
    }
    expect(dq.len()).toBe(usize(25));
    expect(dq.shift().?).toBe(u64(1));
    expect(dq.pop().?).toBe(u64(25));
    expect(dq.len()).toBe(usize(23));
});

test("async-sema: Sema acquire, waiter handoff, pause/resume hooks, and drain", () => {
    const alloc = std.testing.allocator;
    g_pause_count = 0;
    g_resume_count = 0;

    // Mismatched pause/resume must fail
    let mismatch_err = false;
    * = Sema.init(alloc, 2, SemaOptions { pause_fn: &onPause }) catch {
        mismatch_err = true;
    };
    expect(mismatch_err).toBe(true);

    let s = try Sema.init(alloc, 2, SemaOptions {
        init_fn: &customToken,
        pause_fn: &onPause,
        resume_fn: &onResume,
        capacity: 4,
    });
    defer s.deinit();

    const a1 = try s.acquire(10);
    expect(a1.acquired).toBe(true);
    const a2 = try s.acquire(11);
    expect(a2.acquired).toBe(true);
    expect(s.nrFree()).toBe(usize(0));

    // Third acquire queues waiter and triggers pause_fn once
    const a3 = try s.acquire(42);
    expect(a3.acquired).toBe(false);
    expect(s.nrWaiting()).toBe(usize(1));
    expect(s.isPaused()).toBe(true);
    expect(g_pause_count).toBe(usize(1));

    // Release hands token directly to queued waiter 42
    const r1 = try s.release(a1.token);
    expect(r1.handed_to_waiter).toBe(true);
    expect(r1.waiter_id).toBe(u64(42));
    expect(r1.token).toBe(a1.token);
    expect(s.nrWaiting()).toBe(usize(0));

    // Next release has no waiters -> resumes and pushes back to free pool
    const r2 = try s.release(a2.token);
    expect(r2.handed_to_waiter).toBe(false);
    expect(s.isPaused()).toBe(false);
    expect(g_resume_count).toBe(usize(1));

    * = try s.release(r1.token);
    let drained: [4]u64 = undefined;
    expect(s.drain(drained[0..4])).toBe(usize(2));
    expect(s.nrFree()).toBe(usize(0));
});

test("async-sema: RateLimit burst and uniformDistribution modes", () => {
    const alloc = std.testing.allocator;

    // Burst mode: 2 req / 1000ms
    let burst = try RateLimit.init(alloc, 2, RateLimitOptions {
        time_unit_ms: 1000,
        uniform_distribution: false,
    });
    defer burst.deinit();

    expect(try burst.tryAcquireAt(100)).toBe(true);
    expect(try burst.tryAcquireAt(200)).toBe(true);
    expect(try burst.tryAcquireAt(300)).toBe(false);
    expect(burst.waitTimeMs(300)).toBe(u64(800));
    expect(burst.availableAt(1100)).toBe(usize(1));
    expect(try burst.tryAcquireAt(1100)).toBe(true);

    // Uniform distribution: 4 req / 1000ms -> 1 slot every 250ms
    let unif = try RateLimit.init(alloc, 4, RateLimitOptions {
        time_unit_ms: 1000,
        uniform_distribution: true,
    });
    defer unif.deinit();

    expect(try unif.tryAcquireAt(0)).toBe(true);
    expect(try unif.tryAcquireAt(100)).toBe(false);
    expect(unif.waitTimeMs(100)).toBe(u64(150));
    expect(try unif.tryAcquireAt(250)).toBe(true);
});
