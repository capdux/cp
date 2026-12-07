// Tests for async-mutex (npm/async-mutex@0.5.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import {
    Semaphore,
    Mutex,
    TimeoutGuard,
    MutexError,
    E_TIMEOUT,
    E_CANCELED,
} from "async-mutex";

fn addTen(base: i64): i64 {
    return base + 10;
}

fn semMultiply(factor: i64, prev_val: i64): i64 {
    return factor * prev_val;
}

test("async-mutex: Mutex acquire, priority queue, release, idempotent releaseTicket, runExclusive", () => {
    const alloc = std.testing.allocator;
    let m = Mutex.init(alloc);
    defer m.deinit();

    expect(m.isLocked()).toBe(false);

    // First acquire succeeds immediately
    const t1 = try m.acquire(0);
    expect(m.isLocked()).toBe(true);
    expect(m.getTicket(t1).?.state == .acquired).toBe(true);

    // tryAcquire fails while locked
    const try_res = m.tryAcquire();
    expect(try_res == MutexError.AlreadyLocked).toBe(true);

    // Queue two waiters: low priority (1) then high priority (5)
    const t_low = try m.acquire(1);
    const t_high = try m.acquire(5);
    expect(m.getTicket(t_low).?.state == .pending).toBe(true);
    expect(m.getTicket(t_high).?.state == .pending).toBe(true);
    expect(m.pendingCount()).toBe(2);

    // Release t1 -> high priority waiter acquires first
    try m.releaseTicket(t1);
    // Second releaseTicket on t1 is idempotent (no-op)
    try m.releaseTicket(t1);
    expect(m.getTicket(t_high).?.state == .acquired).toBe(true);
    expect(m.getTicket(t_low).?.state == .pending).toBe(true);

    // Release high -> low acquires
    try m.releaseTicket(t_high);
    expect(m.getTicket(t_low).?.state == .acquired).toBe(true);

    // Release low -> unlocked
    try m.releaseTicket(t_low);
    expect(m.isLocked()).toBe(false);

    // runExclusive executes callback and releases automatically
    const out = try m.runExclusive(i64, i64, 32, addTen, 0);
    expect(out).toBe(42);
    expect(m.isLocked()).toBe(false);
});

test("async-mutex: Semaphore weighted acquire, getValue/setValue, waitForUnlock, cancel", () => {
    const alloc = std.testing.allocator;
    let sem = Semaphore.init(alloc, 3);
    defer sem.deinit();

    expect(sem.getValue()).toBe(3);
    const t1 = try sem.acquire(2, 0);
    expect(sem.getValue()).toBe(1);
    expect(sem.getTicket(t1).?.previous_value).toBe(3);

    // Weight 2 cannot acquire immediately (only 1 left)
    const t2 = try sem.acquire(2, 0);
    expect(sem.getTicket(t2).?.state == .pending).toBe(true);

    // waitForUnlock for weight 2 is pending
    const w1 = try sem.waitForUnlock(2, 0);
    expect(sem.getWaiter(w1).?.resolved).toBe(false);

    // Increase value via setValue(3) -> dispatches t2 and resolves waiter
    sem.setValue(3);
    expect(sem.getTicket(t2).?.state == .acquired).toBe(true);
    expect(sem.getValue()).toBe(1);

    // Queue another pending ticket and cancel it
    const t3 = try sem.acquire(2, 0);
    expect(sem.getTicket(t3).?.state == .pending).toBe(true);
    sem.cancel();
    expect(sem.getTicket(t3).?.state == .canceled).toBe(true);
    expect(strEq(sem.getTicket(t3).?.err_msg.?, E_CANCELED)).toBe(true);

    // Release t2 -> value becomes 3 -> w1 resolves and runExclusive works
    try sem.releaseTicket(t2);
    expect(sem.getWaiter(w1).?.resolved).toBe(true);
    const r = try sem.runExclusive(i64, i64, 4, semMultiply, 2, 0);
    expect(r).toBe(12);
    expect(sem.getValue()).toBe(3);
});

test("async-mutex: TimeoutGuard expires pending tickets and waiters", () => {
    const alloc = std.testing.allocator;
    let sem = Semaphore.init(alloc, 1);
    defer sem.deinit();
    let guard = TimeoutGuard.init(alloc);
    defer guard.deinit();

    const t1 = try sem.acquire(1, 0);
    const t2 = try guard.acquireWithTimeout(&sem, 1, 0, 100, 50, E_TIMEOUT);
    const w1 = try guard.waitForUnlockWithTimeout(&sem, 1, 0, 100, 50, E_TIMEOUT);

    expect(guard.pollTimeouts(&sem, 140)).toBe(0);
    expect(sem.getTicket(t2).?.state == .pending).toBe(true);

    expect(guard.pollTimeouts(&sem, 150)).toBe(2);
    expect(sem.getTicket(t2).?.state == .timed_out).toBe(true);
    expect(strEq(sem.getTicket(t2).?.err_msg.?, E_TIMEOUT)).toBe(true);
    expect(sem.getWaiter(w1).?.timed_out).toBe(true);

    try sem.releaseTicket(t1);
    expect(sem.isLocked()).toBe(false);
});
