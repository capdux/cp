// Tests for async-lock (npm/async-lock@1.5.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    AsyncLock, AsyncLockOptions, AcquireOptions,
    TaskOutcome, LockError, TicketStatus
} from "async-lock";

fn immediateTask(ctx: usize): TaskOutcome { return TaskOutcome.ok(@intCast(ctx)); }
fn deferredTask(ctx: usize): TaskOutcome { * = ctx; return TaskOutcome.pending(); }
fn failingTask(ctx: usize): TaskOutcome { * = ctx; return TaskOutcome.fail("task error"); }

test("async-lock: basic mutual exclusion, queuing, skipQueue, and isBusy", () => {
    const alloc = std.testing.allocator;
    let lock = try AsyncLock.init(alloc, AsyncLockOptions {});
    defer lock.deinit();

    expect(lock.isBusy(null)).toBe(false);
    expect(lock.isBusy("res1")).toBe(false);

    const r1 = try lock.acquire("res1", deferredTask, 1, AcquireOptions {});
    expect(r1.status == .running).toBe(true);
    expect(lock.isBusy("res1")).toBe(true);
    expect(lock.isBusy(null)).toBe(true);

    const r2 = try lock.acquire("res1", immediateTask, 20, AcquireOptions {});
    expect(r2.status == .queued).toBe(true);
    expect(lock.pendingCount("res1")).toBe(1);

    const r3 = try lock.acquire("res1", immediateTask, 30, AcquireOptions { skip_queue: true });
    expect(r3.status == .queued).toBe(true);
    expect(lock.pendingCount("res1")).toBe(2);

    expect(try lock.release(r1.ticket_id, TaskOutcome.ok(10))).toBe(true);
    expect(lock.isBusy("res1")).toBe(false);
    expect(lock.getTicket(r2.ticket_id).?.value).toBe(20);
    expect(lock.getTicket(r3.ticket_id).?.value).toBe(30);
});

test("async-lock: maxPending, timeout, and maxExecutionTime", () => {
    const alloc = std.testing.allocator;
    let lock = try AsyncLock.init(alloc, AsyncLockOptions {
        max_pending: 1,
        timeout: 50,
        max_execution_time: 100,
    });
    defer lock.deinit();

    const r1 = try lock.acquire("k", deferredTask, 0, AcquireOptions {});
    const r2 = try lock.acquire("k", immediateTask, 2, AcquireOptions {});
    expect(lock.acquire("k", immediateTask, 3, AcquireOptions {}) == LockError.TooManyPending).toBe(true);

    try lock.advanceTime(60);
    expect(lock.getTicket(r2.ticket_id).?.status == .rejected).toBe(true);
    expect(lock.getTicket(r1.ticket_id).?.status == .running).toBe(true);

    try lock.advanceTime(50);
    expect(lock.getTicket(r1.ticket_id).?.status == .rejected).toBe(true);
    expect(lock.isBusy("k")).toBe(false);
});

test("async-lock: domainReentrant and acquireBatch", () => {
    const alloc = std.testing.allocator;
    expect(AsyncLock.init(alloc, AsyncLockOptions {
        domain_reentrant: true,
        has_domain_support: false,
    }) == LockError.DomainNotSupported).toBe(true);

    let lock = try AsyncLock.init(alloc, AsyncLockOptions { domain_reentrant: true });
    defer lock.deinit();

    const r1 = try lock.acquire("dkey", deferredTask, 0, AcquireOptions { domain_id: 42 });
    expect(r1.status == .running).toBe(true);

    // Same domain reenters immediately without blocking
    const r2 = try lock.acquire("dkey", immediateTask, 77, AcquireOptions { domain_id: 42 });
    expect(r2.status == .resolved).toBe(true);
    expect(r2.value).toBe(77);

    // Different domain queues
    const r3 = try lock.acquire("dkey", immediateTask, 88, AcquireOptions { domain_id: 99 });
    expect(r3.status == .queued).toBe(true);

    expect(try lock.release(r1.ticket_id, TaskOutcome.ok(1))).toBe(true);
    expect(lock.getTicket(r3.ticket_id).?.value).toBe(88);

    const batch_keys: [3][]const u8 = ["a", "b", "a"];
    const rb = try lock.acquireBatch(&batch_keys, immediateTask, 55, AcquireOptions {});
    expect(rb.status == .resolved).toBe(true);
    expect(rb.value).toBe(55);

    const rf = try lock.acquire("errkey", failingTask, 0, AcquireOptions {});
    expect(rf.status == .rejected).toBe(true);
});
