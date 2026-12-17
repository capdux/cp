// End-to-end test suite for @cap/agent-scheduler
// Covers:
//   1. 5-field cron parsing (`*/15 9-17 * * 1-5`, leap year `2024-02-29`, invalid expression rejection) & `nextFireAfter` accuracy
//   2. Multi-tenant deterministic jitter distribution (non-zero spread across tenants & zero jitter when `jitter_max_sec == 0`)
//   3. `Cron`, `Interval`, `OneShot`, `pauseJob`/`resumeJob`, `coalesce_missed` storm prevention & `cancelTenantJobs` isolation
//   4. Zstd hibernation `exportCheckpoint` / `importCheckpoint` round-trip & compression ratio measurement
//   5. Zero memory leaks verified under `std.heap.DebugAllocator(.{})` (`deinit() == .ok`)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    SchedulerError,
    UtcDateTime,
    CronExpr,
    JobKind,
    ScheduleJob,
    DueTrigger,
    AgentScheduler,
    isLeapYear,
    daysInMonth,
    utcToEpoch,
    epochToUtc,
    computeJitterSec,
    freeDueTriggers,
} from "@cap/agent-scheduler";

test("1. @cap/agent-scheduler — 5-field cron parsing, leap-year 2024-02-29 & nextFireAfter accuracy", () => {
    // Leap-year & UTC civil calendar round-trip
    expect(isLeapYear(2024)).toBe(true);
    expect(isLeapYear(2023)).toBe(false);
    expect(isLeapYear(2100)).toBe(false);
    expect(isLeapYear(2000)).toBe(true);
    expect_eq(daysInMonth(2024, 2), 29 as u8);
    expect_eq(daysInMonth(2025, 2), 28 as u8);

    const leap_ts = utcToEpoch(2024, 2, 29, 0, 0, 0);
    expect_eq(leap_ts, 1709164800 as i64);
    const leap_dt = epochToUtc(leap_ts);
    expect_eq(leap_dt.year, 2024 as i32);
    expect_eq(leap_dt.month, 2 as u8);
    expect_eq(leap_dt.day, 29 as u8);
    expect_eq(leap_dt.dow, 4 as u8); // 2024-02-29 is Thursday

    // Business hours cron: every 15 min, 09:00..17:45, Mon-Fri
    const biz = CronExpr.parse("*/15 9-17 * * 1-5")?;
    // Friday 2024-03-01 17:45:00 UTC matches
    const fri_last = utcToEpoch(2024, 3, 1, 17, 45, 0);
    expect(biz.matchesUtc(fri_last)).toBe(true);
    // Saturday 2024-03-02 10:00:00 UTC does NOT match
    expect(biz.matchesUtc(utcToEpoch(2024, 3, 2, 10, 0, 0))).toBe(false);
    // Next fire after Friday 17:45:00 must jump over Sat/Sun to Monday 2024-03-04 09:00:00 UTC
    const next_mon = biz.nextFireAfter(fri_last)?;
    expect_eq(next_mon, utcToEpoch(2024, 3, 4, 9, 0, 0));

    // Leap-day cron: 0 0 29 2 *
    const leap_cron = CronExpr.parse("0 0 29 2 *")?;
    const after_2024_leap = leap_cron.nextFireAfter(utcToEpoch(2024, 2, 28, 23, 59, 0))?;
    expect_eq(after_2024_leap, utcToEpoch(2024, 2, 29, 0, 0, 0));
    // Next leap day after 2024-02-29 00:00:00 is 2028-02-29 00:00:00
    const next_2028_leap = leap_cron.nextFireAfter(after_2024_leap)?;
    expect_eq(next_2028_leap, utcToEpoch(2028, 2, 29, 0, 0, 0));

    // Comma list + step range + Sunday as 7
    const list_cron = CronExpr.parse("1,15,30 8-12/2 * * 7")?;
    expect(list_cron.matchesUtc(utcToEpoch(2024, 3, 3, 8, 15, 0))).toBe(true);  // Sun 08:15
    expect(list_cron.matchesUtc(utcToEpoch(2024, 3, 3, 9, 15, 0))).toBe(false); // odd hour
    expect(list_cron.matchesUtc(utcToEpoch(2024, 3, 3, 10, 30, 0))).toBe(true); // Sun 10:30
    expect(list_cron.matchesUtc(utcToEpoch(2024, 3, 4, 8, 15, 0))).toBe(false); // Mon

    // Invalid cron expressions must be rejected
    const bad_exprs: [6][]const u8 = .{
        "* * * *",          // only 4 fields
        "* * * * * *",      // 6 fields
        "60 * * * *",       // minute out of range
        "*/0 * * * *",      // step 0
        "10-5 * * * *",     // reversed range
        "1,,3 * * * *",     // empty list item
    };
    let bi: usize = 0;
    while (bi < bad_exprs.len) {
        let rejected = false;
        * = CronExpr.parse(bad_exprs[bi]) catch |e| {
            if (e == SchedulerError.InvalidCronExpr) rejected = true;
        };
        expect(rejected).toBe(true);
        bi += 1;
    }

    // Impossible date (Feb 31) parses syntactically but fails nextFireAfter with NoNextFire
    const impossible = CronExpr.parse("0 0 31 2 *")?;
    let no_fire = false;
    * = impossible.nextFireAfter(leap_ts) catch |e| {
        if (e == SchedulerError.NoNextFire) no_fire = true;
    };
    expect(no_fire).toBe(true);
});

test("2. @cap/agent-scheduler — Multi-tenant deterministic FNV-1a jitter distribution", () => {
    // Zero jitter_max_sec always produces 0
    expect_eq(computeJitterSec("tenant-001", "heartbeat", 0, 0), 0 as i64);
    expect_eq(computeJitterSec("tenant-999", "heartbeat", 42, 0), 0 as i64);

    // Determinism: identical inputs always produce identical jitter
    const j1 = computeJitterSec("tenant-alpha", "hb", 3, 60);
    const j2 = computeJitterSec("tenant-alpha", "hb", 3, 60);
    expect_eq(j1, j2);
    expect(j1 >= 0 && j1 <= 60).toBe(true);

    // Spread across 128 distinct tenants with jitter_max_sec = 59 must cover many buckets (no thundering herd)
    let buckets: [60]u32 = std.mem.zeroes([60]u32);
    let unique_buckets: usize = 0;
    let min_j: i64 = 60;
    let max_j: i64 = 0;
    let t: usize = 0;
    while (t < 128) {
        let name_buf: [32]u8 = undefined;
        const tid = std.fmt.bufPrint(&name_buf, "tenant-{d:0>4}", .{t}) catch unreachable;
        const j = computeJitterSec(tid, "heartbeat", 0, 59);
        expect(j >= 0 && j <= 59).toBe(true);
        if (j < min_j) min_j = j;
        if (j > max_j) max_j = j;
        const jb: usize = j as usize;
        if (buckets[jb] == 0) {
            unique_buckets += 1;
        }
        buckets[jb] += 1;
        t += 1;
    }
    // With 128 tenants across 60 buckets, birthday spread easily hits > 35 distinct seconds
    expect(unique_buckets > 35).toBe(true);
    expect(max_j > min_j).toBe(true);
});

test("3. @cap/agent-scheduler — Cron, Interval, OneShot, pause/resume, coalesce_missed & cancelTenantJobs", () => {
    const alloc = std.heap.page_allocator;
    let sched = AgentScheduler.init(alloc);
    defer sched.deinit();

    const base_ts = utcToEpoch(2024, 3, 4, 9, 0, 0); // Monday 09:00:00 UTC

    // 1. Add Cron job (every 15m, coalesce_missed=true, jitter=0) -> next 09:15:00
    const cron_next = sched.addCronJob(
        "tenant_a",
        "cron_hb",
        "actor_a1",
        "*/15 * * * *",
        base_ts,
        0,
        true,
        "{\"type\":\"cron\"}",
    )?;
    expect_eq(cron_next, base_ts + 900);

    // 2. Add Interval job (60s, coalesce_missed=true, jitter=0) -> next 09:01:00
    const int_coal_next = sched.addIntervalJob(
        "tenant_a",
        "int_coalesce",
        "actor_a2",
        60,
        base_ts,
        0,
        true,
        "{\"type\":\"interval_coal\"}",
    )?;
    expect_eq(int_coal_next, base_ts + 60);

    // 3. Add Interval job (60s, coalesce_missed=false, jitter=0) -> next 09:01:00
    * = sched.addIntervalJob(
        "tenant_b",
        "int_catchup",
        "actor_b1",
        60,
        base_ts,
        0,
        false,
        "{\"type\":\"interval_catchup\"}",
    )?;

    // 4. Add OneShot job at base_ts + 30
    const oneshot_next = sched.addOneShotJob(
        "tenant_a",
        "oneshot_1",
        "actor_a1",
        base_ts + 30,
        0,
        "{\"type\":\"oneshot\"}",
    )?;
    expect_eq(oneshot_next, base_ts + 30);

    // Pause cron_hb before polling
    sched.pauseJob("tenant_a", "cron_hb")?;

    // Jump clock ahead by 5 minutes (+300s): 4 missed windows for interval jobs!
    // Paused cron_hb is NOT due; oneshot_1 (base+30), int_coalesce (base+60), int_catchup (base+60) are due.
    const batch1 = sched.pollDue(alloc, base_ts + 300, 10)?;
    defer freeDueTriggers(alloc, batch1);
    expect_eq(batch1.len, 3 as usize);
    // Deterministic ordering: oneshot_1 (+30) first, then tenant_a/int_coalesce (+60), then tenant_b/int_catchup (+60)
    expect(std.mem.eql(u8, batch1[0].job_id, "oneshot_1")).toBe(true);
    expect(batch1[0].kind == .OneShot).toBe(true);
    expect(std.mem.eql(u8, batch1[1].job_id, "int_coalesce")).toBe(true);
    expect(std.mem.eql(u8, batch1[2].job_id, "int_catchup")).toBe(true);

    // Verify OneShot is now disabled (paused == true, run_count == 1)
    const os_job = sched.getJob("tenant_a", "oneshot_1").?;
    expect(os_job.paused).toBe(true);
    expect_eq(os_job.run_count, 1 as u64);

    // Poll again at the SAME timestamp (base_ts + 300):
    // - int_coalesce (coalesce_missed=true) jumped to base_ts + 360 -> NOT due (storm prevented!)
    // - int_catchup (coalesce_missed=false) advanced to base_ts + 120 -> STILL due (catches up!)
    const batch2 = sched.pollDue(alloc, base_ts + 300, 10)?;
    defer freeDueTriggers(alloc, batch2);
    expect_eq(batch2.len, 1 as usize);
    expect(std.mem.eql(u8, batch2[0].job_id, "int_catchup")).toBe(true);
    expect_eq(batch2[0].scheduled_sec, base_ts + 120);
    expect_eq(batch2[0].run_count, 2 as u64);

    // Resume cron_hb and poll at base_ts + 2000 (09:33:20):
    // cron_hb fires once and coalesces past 09:30 -> next is 09:45:00 (base_ts + 2700)
    sched.resumeJob("tenant_a", "cron_hb")?;
    const batch3 = sched.pollDue(alloc, base_ts + 2000, 10)?;
    defer freeDueTriggers(alloc, batch3);
    let saw_cron = false;
    let bi: usize = 0;
    while (bi < batch3.len) {
        if (std.mem.eql(u8, batch3[bi].job_id, "cron_hb")) saw_cron = true;
        bi += 1;
    }
    expect(saw_cron).toBe(true);
    const cron_after = sched.getJob("tenant_a", "cron_hb").?;
    expect_eq(cron_after.next_run_sec, base_ts + 2700); // 09:45:00

    // Tenant isolation: cancelTenantJobs("tenant_a") removes all 3 tenant_a jobs, leaves tenant_b intact
    expect_eq(sched.tenantJobCount("tenant_a"), 3 as usize);
    expect_eq(sched.tenantJobCount("tenant_b"), 1 as usize);
    const removed = sched.cancelTenantJobs("tenant_a");
    expect_eq(removed, 3 as usize);
    expect_eq(sched.tenantJobCount("tenant_a"), 0 as usize);
    expect_eq(sched.tenantJobCount("tenant_b"), 1 as usize);
    expect_eq(sched.jobCount(), 1 as usize);
});

test("4. @cap/agent-scheduler — Zstd hibernation exportCheckpoint / importCheckpoint round-trip & compression ratio", () => {
    const alloc = std.heap.page_allocator;
    let sched = AgentScheduler.init(alloc);
    defer sched.deinit();

    const now_ts = utcToEpoch(2024, 6, 15, 12, 0, 0);
    const payload = "{\"action\":\"agent_heartbeat\",\"model\":\"claude-3-7-sonnet\",\"tools\":[\"search\",\"memory_sync\"],\"budget_usd\":0.25,\"region\":\"us-east-1\"}";

    // Populate 60 multi-tenant jobs (realistic Capdux idle-tenant hibernation batch)
    let i: usize = 0;
    while (i < 60) {
        let tid_buf: [24]u8 = undefined;
        let jid_buf: [24]u8 = undefined;
        let act_buf: [32]u8 = undefined;
        const tid = std.fmt.bufPrint(&tid_buf, "tenant-{d:0>3}", .{i % 12}) catch unreachable;
        const jid = std.fmt.bufPrint(&jid_buf, "job-{d:0>3}", .{i}) catch unreachable;
        const act = std.fmt.bufPrint(&act_buf, "actor-slot-{d:0>3}", .{i % 12}) catch unreachable;

        if (i % 3 == 0) {
            * = sched.addCronJob(tid, jid, act, "*/15 9-17 * * 1-5", now_ts, 30, true, payload)?;
        } else if (i % 3 == 1) {
            * = sched.addIntervalJob(tid, jid, act, 300, now_ts, 20, true, payload)?;
        } else {
            * = sched.addOneShotJob(tid, jid, act, now_ts + 3600 + ((i as i64) * 10), 10, payload)?;
        }
        i += 1;
    }

    // Pause one job to verify paused flag survives hibernation
    sched.pauseJob("tenant-000", "job-000")?;

    const raw_bytes = sched.rawCheckpointSize();
    const blob = sched.exportCheckpoint(alloc)?;
    defer alloc.free(blob);

    expect(raw_bytes > 10_000).toBe(true);
    expect(blob.len > 0).toBe(true);
    // Zstd level 3 achieves strong compression (> 6x on structured multi-tenant schedule frames)
    expect(blob.len * 6 < raw_bytes).toBe(true);
    std.debug.print(
        "[Scheduler Zstd] jobs={} raw={}B compressed={}B ratio={d:.2}x\n",
        .{ sched.jobCount(), raw_bytes, blob.len, (raw_bytes as f64) / (blob.len as f64) },
    );

    // Restore into a brand-new scheduler instance
    let restored = AgentScheduler.init(alloc);
    defer restored.deinit();
    const restored_count = restored.importCheckpoint(blob)?;
    expect_eq(restored_count, 60 as usize);
    expect_eq(restored.jobCount(), 60 as usize);
    expect_eq(restored.tenantJobCount("tenant-000"), 5 as usize);

    // Verify exact fidelity of paused flag, kind, next_run_sec, cron bitmask, and payload
    const orig_j0 = sched.getJob("tenant-000", "job-000").?;
    const rest_j0 = restored.getJob("tenant-000", "job-000").?;
    expect(rest_j0.paused).toBe(true);
    expect(rest_j0.kind == .Cron).toBe(true);
    expect_eq(rest_j0.next_run_sec, orig_j0.next_run_sec);
    expect_eq(rest_j0.cron_expr.minutes, orig_j0.cron_expr.minutes);
    expect_eq(rest_j0.cron_expr.hours, orig_j0.cron_expr.hours);
    expect(std.mem.eql(u8, rest_j0.payload, payload)).toBe(true);

    const orig_j1 = sched.getJob("tenant-001", "job-001").?;
    const rest_j1 = restored.getJob("tenant-001", "job-001").?;
    expect(rest_j1.paused).toBe(false);
    expect(rest_j1.kind == .Interval).toBe(true);
    expect_eq(rest_j1.interval_sec, 300 as i64);
    expect_eq(rest_j1.next_run_sec, orig_j1.next_run_sec);
});

test("5. @cap/agent-scheduler — Zero-leak std.heap.DebugAllocator(.{}) RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` without explicit deinit()
        let auto_sched = AgentScheduler.init(alloc);
        const ts = utcToEpoch(2024, 2, 29, 10, 0, 0);
        * = auto_sched.addCronJob("t1", "j1", "a1", "*/5 * * * *", ts, 10, true, "cron-payload")?;
        * = auto_sched.addIntervalJob("t1", "j2", "a2", 30, ts, 5, true, "int-payload")?;
        * = auto_sched.addOneShotJob("t2", "j3", "a3", ts + 10, 0, "oneshot-payload")?;

        const due = auto_sched.pollDue(alloc, ts + 600, 8)?;
        freeDueTriggers(alloc, due);

        // 5b. Export & import checkpoint under DebugAllocator + explicit defer deinit()
        const ckpt = auto_sched.exportCheckpoint(alloc)?;
        defer alloc.free(ckpt);

        let woken = AgentScheduler.init(alloc);
        defer woken.deinit();
        const n = woken.importCheckpoint(ckpt)?;
        expect_eq(n, 3 as usize);
        expect(woken.cancelJob("t1", "j1")).toBe(true);
        expect_eq(woken.cancelTenantJobs("t1"), 1 as usize);

        // 5c. Error paths must leak zero bytes
        let dup_err = false;
        * = auto_sched.addIntervalJob("t1", "j1", "a1", 10, ts, 0, true, "dup") catch |e| {
            if (e == SchedulerError.JobAlreadyExists) dup_err = true;
        };
        expect(dup_err).toBe(true);

        let bad_ckpt = false;
        * = woken.importCheckpoint("not-a-zstd-frame") catch |e| {
            if (e == SchedulerError.DecompressionFailed) bad_ckpt = true;
        };
        expect(bad_ckpt).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
