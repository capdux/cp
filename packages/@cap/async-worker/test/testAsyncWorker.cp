// packages/@cap/async-worker/test/testAsyncWorker.cp
// Comprehensive executable test for `@cap/async-worker` with DebugAllocator 0-byte leak verification.

const std = @import("std");
import { OwnedStr } from "cap:col";
import { exists, mkdir, rmdir } from "cap:fs";
import {
    JobStatus,
    JobError,
    JobSpec,
    JobRecord,
    JobStore,
    AsyncWorkerPool,
    isSafeJobId,
    generateJobId,
    toStatusJson,
    parseStatusJson,
    nowEpochMs,
    sleepMs,
} from "../src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{ msg });
        std.process.exit(1);
    }
}

fn waitUntilTerminal(pool: *AsyncWorkerPool, alloc: std.mem.Allocator, job_id: []const u8, max_wait_ms: u32): JobRecord! {
    let elapsed: u32 = 0;
    while (elapsed < max_wait_ms) {
        let rec = pool.pollJob(alloc, job_id)?;
        if (rec.isTerminal()) {
            return rec;
        }
        rec.deinit();
        sleepMs(25);
        elapsed += 25;
    }
    return pool.pollJob(alloc, job_id);
}

fn runAllTests(alloc: std.mem.Allocator)! {
    // 1. Safe Job ID validation & unique generation
    assertTrue(isSafeJobId("job_123-abc"), "valid job id should pass");
    assertTrue(!isSafeJobId("../etc"), "path traversal must be rejected");
    assertTrue(!isSafeJobId("ab"), "too short job id must be rejected");
    assertTrue(!isSafeJobId("bad id!"), "spaces/punctuation must be rejected");

    let gen1 = generateJobId(alloc, "pano/render", 1)?;
    defer gen1.deinit();
    let gen2 = generateJobId(alloc, "pano/render", 2)?;
    defer gen2.deinit();
    assertTrue(isSafeJobId(gen1.asSlice()), "generated job id 1 must be safe");
    assertTrue(!std.mem.eql(u8, gen1.asSlice(), gen2.asSlice()), "generated ids must be unique");

    // 2. JSON Status serialization & parsing round-trip (with escaping + nested result)
    {
        let rec = JobRecord.init(alloc, "job_roundtrip_1", "generate-pano")?;
        defer rec.deinit();
        rec.status = JobStatus.Succeeded;
        rec.pid = 4242;
        rec.exit_code = 0;
        rec.progress = 100;
        rec.setStage("finalized")?;
        rec.setError("line1\n\"quoted\"\\ok")?;
        rec.setResultJson("{\"image_url\":\"assets/out.jpg\",\"bytes\":1024}")?;
        rec.created_at_ms = 1700000000000;
        rec.updated_at_ms = 1700000001234;
        rec.finished_at_ms = 1700000001234;
        rec.timeout_sec = 90;
        rec.ttl_sec = 600;

        let json = toStatusJson(alloc, rec)?;
        defer json.deinit();
        let parsed = parseStatusJson(alloc, json.asSlice())?;
        defer parsed.deinit();

        assertTrue(std.mem.eql(u8, parsed.job_id.asSlice(), "job_roundtrip_1"), "roundtrip job_id");
        assertTrue(std.mem.eql(u8, parsed.op.asSlice(), "generate-pano"), "roundtrip op");
        assertTrue(parsed.status == JobStatus.Succeeded, "roundtrip status");
        assertTrue(parsed.pid == 4242, "roundtrip pid");
        assertTrue(parsed.progress == 100, "roundtrip progress");
        assertTrue(std.mem.eql(u8, parsed.stage.asSlice(), "finalized"), "roundtrip stage");
        assertTrue(std.mem.eql(u8, parsed.error_msg.asSlice(), "line1\n\"quoted\"\\ok"), "roundtrip escaped error");
        assertTrue(std.mem.indexOf(u8, parsed.result_json.asSlice(), "assets/out.jpg") != null, "roundtrip result json");
        assertTrue(parsed.timeout_sec == 90 && parsed.ttl_sec == 600, "roundtrip timeout & ttl");
    }

    // Create isolated temporary workspace for real detached execution tests
    let ws = OwnedStr.init(alloc);
    defer ws.deinit();
    ws.appendFmt("/tmp/cap_async_worker_test_{d}", .{ nowEpochMs() })?;
    if (!exists(ws.asSlice())) {
        mkdir(ws.asSlice());
    }
    defer {
        if (exists(ws.asSlice())) {
            rmdir(ws.asSlice());
        }
    }

    let pool = AsyncWorkerPool.init(alloc, ws.asSlice(), 2, 60)?;
    defer pool.deinit();

    // 3. Real detached command execution & polling to Succeeded (`/bin/sh -c 'echo ok'`)
    {
        let spec = JobSpec.init(alloc, "echo-ok", "/bin/sh")?;
        defer spec.deinit();
        spec.setJobId("job_echo_ok")?;
        spec.addArg("-c")?;
        spec.addArg("echo ok")?;
        spec.setPayloadJson("{\"hello\":\"world\"}")?;
        spec.setTtlSec(1);

        let jid = pool.spawnDetached(spec)?;
        defer jid.deinit();
        assertTrue(std.mem.eql(u8, jid.asSlice(), "job_echo_ok"), "explicit job_id preserved");

        let done = waitUntilTerminal(*pool, alloc, jid.asSlice(), 5000)?;
        defer done.deinit();
        assertTrue(done.status == JobStatus.Succeeded, "echo ok must succeed");
        assertTrue(done.exit_code == 0, "echo ok exit code 0");
        assertTrue(done.progress == 100, "echo ok progress 100");
        assertTrue(std.mem.indexOf(u8, done.stdout_log.asSlice(), "ok") != null, "stdout captured 'ok'");
    }

    // 4. Failure handling (non-zero exit code + stderr capture)
    {
        let spec = JobSpec.init(alloc, "fail-cmd", "/bin/sh")?;
        defer spec.deinit();
        spec.setJobId("job_fail_7")?;
        spec.addArg("-c")?;
        spec.addArg("echo boom >&2; exit 7")?;
        spec.setTtlSec(1);

        let jid = pool.spawnDetached(spec)?;
        defer jid.deinit();

        let done = waitUntilTerminal(*pool, alloc, jid.asSlice(), 5000)?;
        defer done.deinit();
        assertTrue(done.status == JobStatus.Failed, "non-zero command must fail");
        assertTrue(done.exit_code == 7, "exit code must be 7");
        assertTrue(std.mem.indexOf(u8, done.stderr_log.asSlice(), "boom") != null, "stderr captured 'boom'");
    }

    // 5. Timeout handling (timeout_sec = 1 on sleep 5)
    {
        let spec = JobSpec.init(alloc, "slow-timeout", "/bin/sh")?;
        defer spec.deinit();
        spec.setJobId("job_timeout_1")?;
        spec.addArg("-c")?;
        spec.addArg("sleep 5")?;
        spec.setTimeoutSec(1);
        spec.setTtlSec(1);

        let jid = pool.spawnDetached(spec)?;
        defer jid.deinit();

        let done = waitUntilTerminal(*pool, alloc, jid.asSlice(), 6000)?;
        defer done.deinit();
        assertTrue(done.status == JobStatus.TimedOut, "slow job must time out");
        assertTrue(done.exit_code == 124 || done.exit_code == 137, "timeout exit code 124/137");
    }

    // 6. Cancellation & Max-Concurrency guard + progress reporting
    {
        let spec1 = JobSpec.init(alloc, "long-a", "/bin/sh")?;
        defer spec1.deinit();
        spec1.setJobId("job_cancel_a")?;
        spec1.addArg("-c")?;
        spec1.addArg("sleep 10")?;
        spec1.setTtlSec(1);

        let spec2 = JobSpec.init(alloc, "long-b", "/bin/sh")?;
        defer spec2.deinit();
        spec2.setJobId("job_cancel_b")?;
        spec2.addArg("-c")?;
        spec2.addArg("sleep 10")?;
        spec2.setTtlSec(1);

        let spec3 = JobSpec.init(alloc, "long-c", "/bin/sh")?;
        defer spec3.deinit();
        spec3.setJobId("job_overflow_c")?;
        spec3.addArg("-c")?;
        spec3.addArg("echo never")?;

        let j1 = pool.spawnDetached(spec1)?;
        defer j1.deinit();
        let j2 = pool.spawnDetached(spec2)?;
        defer j2.deinit();

        // Concurrency limit is 2 -> 3rd spawn must fail with ConcurrencyLimitReached
        let hit_limit = false;
        let overflow_res = pool.spawnDetached(spec3) catch |e| blk: {
            if (e == JobError.ConcurrencyLimitReached) {
                hit_limit = true;
            }
            break :blk OwnedStr.init(alloc);
        };
        overflow_res.deinit();
        assertTrue(hit_limit, "3rd concurrent job must hit ConcurrencyLimitReached");

        // Update progress on active job
        pool.updateProgress(j1.asSlice(), 42, "rendering")?;
        let mid = pool.pollJob(alloc, j1.asSlice())?;
        defer mid.deinit();
        assertTrue(mid.status == JobStatus.Running, "active job still running");

        // Cancel both long-running jobs
        const c1 = pool.cancelJob(j1.asSlice())?;
        const c2 = pool.cancelJob(j2.asSlice())?;
        assertTrue(c1 && c2, "both active jobs cancelled");

        // Cancelling an already-cancelled job returns false
        const c1_again = pool.cancelJob(j1.asSlice())?;
        assertTrue(!c1_again, "cancelling terminal job returns false");

        let p1 = pool.pollJob(alloc, j1.asSlice())?;
        defer p1.deinit();
        assertTrue(p1.status == JobStatus.Cancelled, "polled job reports Cancelled");
    }

    // 7. Pruning completed jobs (advance future timestamp beyond TTL -> evicts all 5 jobs & deletes files)
    const before_prune = pool.totalCount();
    assertTrue(before_prune == 5, "should have 5 tracked jobs before prune");
    const future_ms = nowEpochMs() + 10_000;
    const pruned = pool.pruneCompleted(future_ms);
    assertTrue(pruned == 5, "all 5 expired terminal jobs must be pruned");
    assertTrue(pool.totalCount() == 0, "store empty after prune");
}

pub fn main()! {
    let dba: std.heap.DebugAllocator(.{}) = .init;
    const alloc = dba.allocator();

    runAllTests(alloc)?;

    const leak_status = dba.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator detected memory leak!");
    std.debug.print("PASS @cap/async-worker: all 7 test groups passed (0-byte leaks)\n", .{});
}
