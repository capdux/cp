// Tests for queue (npm/queue@7.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { Queue, QueueOptions, Job, JobResult, QueueError } from "queue";

fn okJob1(ctx: usize): JobResult { * = ctx; return JobResult.ok(10); }
fn okJob2(ctx: usize): JobResult { * = ctx; return JobResult.ok(20); }
fn okJob3(ctx: usize): JobResult { * = ctx; return JobResult.ok(30); }
fn failJob(ctx: usize): JobResult { * = ctx; return JobResult.fail("boom"); }
fn deferredJob(ctx: usize): JobResult { * = ctx; return JobResult.pending(); }

test("queue: array operations push/unshift/pop/shift/splice/indexOf/reverse/slice", () => {
    const alloc = std.testing.allocator;
    let q = Queue.init(alloc, QueueOptions {});
    defer q.deinit();

    * = try q.push(Job { id: 1, run: okJob1 });
    * = try q.push(Job { id: 2, run: okJob2 });
    * = try q.unshift(Job { id: 0, run: okJob3 });
    expect(q.length()).toBe(3);
    expect(q.indexOf(2, 0)).toBe(2);
    expect(q.lastIndexOf(1, null)).toBe(1);

    q.reverse();
    const popped = q.pop();
    expect(popped != null).toBe(true);
    expect(popped.?.id).toBe(0);

    const shifted = q.shift();
    expect(shifted != null).toBe(true);
    expect(shifted.?.id).toBe(2);

    const extra: [2]Job = [Job { id: 10, run: okJob1 }, Job { id: 11, run: okJob2 }];
    try q.splice(0, 1, &extra);
    expect(q.length()).toBe(2);
    try q.slice(1, 2);
    expect(q.length()).toBe(1);
    expect(q.indexOf(11, 0)).toBe(0);
});

test("queue: results collection, autostart, and error termination", () => {
    const alloc = std.testing.allocator;
    let q = Queue.init(alloc, QueueOptions { collect_results: true, autostart: false });
    defer q.deinit();

    * = try q.push(Job { id: 1, run: okJob1 });
    * = try q.push(Job { id: 2, run: okJob2 });
    try q.start();
    expect(q.running).toBe(false);
    expect(q.results.items.len).toBe(2);
    expect(q.results.items[0].?).toBe(10);
    expect(q.results.items[1].?).toBe(20);

    * = try q.push(Job { id: 3, run: failJob });
    * = try q.push(Job { id: 4, run: okJob3 });
    try q.start();
    expect(q.last_error != null).toBe(true);
    expect(std.mem.eql(u8, q.last_error.?, "boom")).toBe(true);
    expect(q.length()).toBe(0);
});

test("queue: bounded concurrency, stop/start, and timeout handling", () => {
    const alloc = std.testing.allocator;
    let q = Queue.init(alloc, QueueOptions { concurrency: 2, timeout: 100, collect_results: true });
    defer q.deinit();

    * = try q.push(Job { id: 1, run: deferredJob });
    * = try q.push(Job { id: 2, run: deferredJob, timeout: 50 });
    * = try q.push(Job { id: 3, run: okJob3 });

    try q.start();
    expect(q.pending).toBe(2);
    expect(q.jobs.items.len).toBe(1);
    expect(q.start() == QueueError.AlreadyStarted).toBe(true);

    try q.advanceTime(60);
    expect(q.pending).toBe(1);
    expect(q.jobs.items.len).toBe(0);

    expect(try q.completeJob(1, JobResult.ok(99))).toBe(true);
    expect(q.pending).toBe(0);
    expect(q.running).toBe(false);
    expect(q.results.items[0].?).toBe(99);
    expect(q.results.items[1] == null).toBe(true);
    expect(q.results.items[2].?).toBe(30);
});
