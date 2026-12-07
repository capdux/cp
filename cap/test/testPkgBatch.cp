// Tests for batch (npm/batch@0.6.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { Batch, ProgressEvent } from "batch";

struct JobCtx {
    value: i32,
    should_fail: bool = false,
}

fn runJob(ctx: *JobCtx): anyerror!i32 {
    if (ctx.should_fail) {
        return error.JobFailed;
    }
    return ctx.value * 2;
}

let g_progress_count: usize = 0;
let g_last_percent: u8 = 0;

fn recordProgress(ev: ProgressEvent(i32)) {
    g_progress_count += 1;
    g_last_percent = ev.percent;
}

test("batch: empty batch returns empty results", () => {
    const alloc = std.testing.allocator;
    let b = Batch(JobCtx, i32).init(alloc);
    defer b.deinit();

    let res = try b.end();
    defer res.deinit(alloc);

    expect(res.results.len).toBe(0);
    expect(res.errors.len).toBe(0);
    expect(res.hasErrors()).toBe(false);
});

test("batch: runs queued tasks with concurrency and progress tracking", () => {
    const alloc = std.testing.allocator;
    g_progress_count = 0;
    g_last_percent = 0;

    let c1 = JobCtx { value: 3 };
    let c2 = JobCtx { value: 5 };
    let c3 = JobCtx { value: 7 };
    let c4 = JobCtx { value: 9 };
    let c5 = JobCtx { value: 11 };

    let b = Batch(JobCtx, i32).init(alloc);
    defer b.deinit();
    * = b.concurrency(2).onProgress(&recordProgress);
    * = try b.push(&runJob, &c1);
    * = try b.push(&runJob, &c2);
    * = try b.push(&runJob, &c3);
    * = try b.push(&runJob, &c4);
    * = try b.push(&runJob, &c5);

    expect(b.len()).toBe(5);
    let res = try b.end();
    defer res.deinit(alloc);

    expect(res.completed).toBe(5);
    expect(res.failed).toBe(0);
    expect(res.waves).toBe(3);
    expect(res.results[0]).toBe(6);
    expect(res.results[1]).toBe(10);
    expect(res.results[2]).toBe(14);
    expect(res.results[3]).toBe(18);
    expect(res.results[4]).toBe(22);
    expect(g_progress_count).toBe(5);
    expect(g_last_percent).toBe(100);
});

test("batch: throws(true) fails fast and endOrErr returns error", () => {
    const alloc = std.testing.allocator;
    let c1 = JobCtx { value: 1 };
    let c2 = JobCtx { value: 2, should_fail: true };
    let c3 = JobCtx { value: 3 };

    let b = Batch(JobCtx, i32).init(alloc);
    defer b.deinit();
    * = b.concurrency(1).throws(true);
    * = try b.push(&runJob, &c1);
    * = try b.push(&runJob, &c2);
    * = try b.push(&runJob, &c3);

    let res = try b.end();
    defer res.deinit(alloc);
    expect(res.hasErrors()).toBe(true);
    expect(res.completed).toBe(1);
    expect(res.results[0]).toBe(2);
    expect(res.results[2] == null).toBe(true);

    const err_res = b.endOrErr() catch |e| {
        expect(e == error.JobFailed).toBe(true);
        return;
    };
    * = err_res;
    expect(false).toBe(true);
});

test("batch: throws(false) collects all errors and results", () => {
    const alloc = std.testing.allocator;
    let c1 = JobCtx { value: 4 };
    let c2 = JobCtx { value: 0, should_fail: true };
    let c3 = JobCtx { value: 8 };

    let b = Batch(JobCtx, i32).init(alloc);
    defer b.deinit();
    * = b.throws(false);
    * = try b.push(&runJob, &c1);
    * = try b.push(&runJob, &c2);
    * = try b.push(&runJob, &c3);

    let res = try b.endOrErr();
    defer res.deinit(alloc);
    expect(res.completed).toBe(3);
    expect(res.failed).toBe(1);
    expect(res.results[0]).toBe(8);
    expect(res.results[1] == null).toBe(true);
    expect(res.errors[1] != null).toBe(true);
    expect(res.results[2]).toBe(16);
});
