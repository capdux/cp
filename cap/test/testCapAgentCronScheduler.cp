// Comprehensive end-to-end test suite for @cap/agent-cron-scheduler
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. 5-field POSIX Cron parsing & exact calendar advancement (leap year Feb 29,
//      year rollover, timezone offsets, @daily/@hourly/@weekly/@monthly macros,
//      invalid expression rejection)
//   2. 100-tenant top-of-hour `0 9 * * *` deterministic anti-thundering-herd jitter
//      distribution verification (all within [0, jitter_max_ms], spread without hotspots)
//      & strict tenant isolation
//   3. Misfire compensation policies (`Skip` / `CoalesceOne` / `FireAll`), `OneShot`
//      auto-completion, and job lifecycle (`pauseJob` / `resumeJob` / `deleteJob`)
//   4. Lease re-entrancy guard, tenant concurrency cap, lease renewal & timeout reclaim
//      (`reclaimExpiredLeases`), exponential backoff retries -> DLQ -> circuit breaker
//      (`CircuitOpen`) & `replayDeadLetter` recovery
//   5. RFC 8878 Zstd ("CRN1") archive compression, single-bit tamper detection
//      (`ChecksumMismatch`), tenant-scoped export, cross-instance lossless restore
//      & real compression ratio output

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    CRN_MAGIC,
    CRN_HEADER_SIZE,
    CronSchedulerError,
    ScheduleKind,
    MisfirePolicy,
    JobStatus,
    DeadLetterReason,
    CronSchedulerConfig,
    CronJobConfig,
    IntervalJobConfig,
    OneShotJobConfig,
    CronSchedulerHub,
    parseCronExpr,
    nextCronFireEpochSec,
    dateTimeToEpochSec,
    epochSecToDateTime,
    computeDeterministicJitterMs,
    inspectArchiveHeader,
} from "@cap/agent-cron-scheduler";

// ============================================================================
// Scenario 1: 5-Field POSIX Cron Parsing & Exact Calendar Advancement
// ============================================================================

test("1. @cap/agent-cron-scheduler — 5-field POSIX Cron parsing, leap year Feb 29, year rollover, TZ offset & macros", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        // Leap year Feb 29: 0 0 29 2 *
        const leap_expr = parseCronExpr("0 0 29 2 *")?;
        const feb28_2024 = dateTimeToEpochSec(2024, 2, 28, 12, 0, 0, 0);
        const fire_2024 = nextCronFireEpochSec(leap_expr, feb28_2024, 0)?;
        const dt_2024 = epochSecToDateTime(fire_2024, 0);
        expect_eq(dt_2024.year, 2024);
        expect_eq(dt_2024.month, 2);
        expect_eq(dt_2024.day, 29);
        expect_eq(dt_2024.hour, 0);
        expect_eq(dt_2024.minute, 0);

        // Next Feb 29 after 2024-02-29 00:00:00 must jump 4 years to 2028-02-29
        const fire_2028 = nextCronFireEpochSec(leap_expr, fire_2024, 0)?;
        const dt_2028 = epochSecToDateTime(fire_2028, 0);
        expect_eq(dt_2028.year, 2028);
        expect_eq(dt_2028.month, 2);
        expect_eq(dt_2028.day, 29);
        expect_eq(dt_2028.hour, 0);
        expect_eq(dt_2028.minute, 0);

        // Year rollover: 0 0 1 1 * from 2026-12-31 23:59:30 UTC -> 2027-01-01 00:00:00 UTC
        const new_year_expr = parseCronExpr("0 0 1 1 *")?;
        const ny_before = dateTimeToEpochSec(2026, 12, 31, 23, 59, 30, 0);
        const ny_fire = nextCronFireEpochSec(new_year_expr, ny_before, 0)?;
        const dt_ny = epochSecToDateTime(ny_fire, 0);
        expect_eq(dt_ny.year, 2027);
        expect_eq(dt_ny.month, 1);
        expect_eq(dt_ny.day, 1);
        expect_eq(dt_ny.hour, 0);
        expect_eq(dt_ny.minute, 0);

        // Timezone offset: `0 9 * * *` in UTC+8 (+480m) fires at 01:00 UTC
        const morning_expr = parseCronExpr("0 9 * * *")?;
        const base_utc = dateTimeToEpochSec(2026, 6, 15, 0, 30, 0, 0);
        const utc8_fire = nextCronFireEpochSec(morning_expr, base_utc, 480)?;
        const dt_utc = epochSecToDateTime(utc8_fire, 0);
        const dt_local = epochSecToDateTime(utc8_fire, 480);
        expect_eq(dt_utc.hour, 1);
        expect_eq(dt_utc.minute, 0);
        expect_eq(dt_local.hour, 9);
        expect_eq(dt_local.minute, 0);

        // Step, range, list & Sunday=7: `*/15 8-10,14 * * 7`
        const complex_expr = parseCronExpr("*/15 8-10,14 * * 7")?;
        // 2026-06-15 is Monday; next Sunday is 2026-06-21
        const mon_utc = dateTimeToEpochSec(2026, 6, 15, 10, 0, 0, 0);
        const sun_fire = nextCronFireEpochSec(complex_expr, mon_utc, 0)?;
        const dt_sun = epochSecToDateTime(sun_fire, 0);
        expect_eq(dt_sun.year, 2026);
        expect_eq(dt_sun.month, 6);
        expect_eq(dt_sun.day, 21);
        expect_eq(dt_sun.dow, 0);
        expect_eq(dt_sun.hour, 8);
        expect_eq(dt_sun.minute, 0);

        const sun_fire2 = nextCronFireEpochSec(complex_expr, sun_fire, 0)?;
        const dt_sun2 = epochSecToDateTime(sun_fire2, 0);
        expect_eq(dt_sun2.hour, 8);
        expect_eq(dt_sun2.minute, 15);

        // Preset macros: @daily, @hourly, @weekly, @monthly
        const daily = parseCronExpr("@daily")?;
        const daily_fire = nextCronFireEpochSec(daily, dateTimeToEpochSec(2026, 3, 10, 14, 22, 0, 0), 0)?;
        const dt_daily = epochSecToDateTime(daily_fire, 0);
        expect_eq(dt_daily.day, 11);
        expect_eq(dt_daily.hour, 0);
        expect_eq(dt_daily.minute, 0);

        const hourly = parseCronExpr("@hourly")?;
        const hourly_fire = nextCronFireEpochSec(hourly, dateTimeToEpochSec(2026, 3, 10, 14, 22, 0, 0), 0)?;
        const dt_hourly = epochSecToDateTime(hourly_fire, 0);
        expect_eq(dt_hourly.hour, 15);
        expect_eq(dt_hourly.minute, 0);

        const monthly = parseCronExpr("@monthly")?;
        const monthly_fire = nextCronFireEpochSec(monthly, dateTimeToEpochSec(2026, 3, 10, 0, 0, 0, 0), 0)?;
        const dt_monthly = epochSecToDateTime(monthly_fire, 0);
        expect_eq(dt_monthly.month, 4);
        expect_eq(dt_monthly.day, 1);

        // Invalid expressions must be rejected cleanly
        expect(parseCronExpr("") == CronSchedulerError.EmptyCronExpr);
        expect(parseCronExpr("* * *") == CronSchedulerError.InvalidCronExpr);
        expect(parseCronExpr("* * * * * *") == CronSchedulerError.InvalidCronExpr);
        expect(parseCronExpr("60 * * * *") == CronSchedulerError.InvalidCronRange);
        expect(parseCronExpr("0 25 * * *") == CronSchedulerError.InvalidCronRange);
        expect(parseCronExpr("*/0 * * * *") == CronSchedulerError.InvalidCronStep);
        expect(parseCronExpr("5-2 * * * *") == CronSchedulerError.InvalidCronRange);
        expect(parseCronExpr("@unknown") == CronSchedulerError.InvalidCronExpr);

        // Impossible calendar date (Feb 31) returns CronNoMatch
        const feb31 = parseCronExpr("0 0 31 2 *")?;
        expect(nextCronFireEpochSec(feb31, feb28_2024, 0) == CronSchedulerError.CronNoMatch);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: 100-Tenant `0 9 * * *` Anti-Thundering-Herd Jitter & Isolation
// ============================================================================

test("2. @cap/agent-cron-scheduler — 100-tenant 0 9 * * * deterministic jitter spread & tenant isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CronSchedulerHub.init(alloc);
        defer hub.deinit();

        const base_ms: i64 = dateTimeToEpochSec(2026, 5, 1, 8, 0, 0, 0) * 1000;
        const nine_am_ms: i64 = dateTimeToEpochSec(2026, 5, 1, 9, 0, 0, 0) * 1000;
        const jitter_max: u32 = 60_000;

        let buckets: [10]usize = std.mem.zeroes([10]usize);
        let jitters: [100]i64 = std.mem.zeroes([100]i64);

        let i: usize = 0;
        while (i < 100) {
            const tid = std.fmt.allocPrint(alloc, "tenant-{d:0>3}", .{i}) catch unreachable;
            defer alloc.free(tid);

            hub.registerCronJob(CronJobConfig {
                tenant_id: tid,
                job_id: "morning-brief",
                agent_id: "agent-briefing",
                cron_expr: "0 9 * * *",
                payload: "{\"type\":\"daily_brief\"}",
                tz_offset_minutes: 0,
                jitter_max_ms: jitter_max,
                misfire_policy: .CoalesceOne,
                now_ms: base_ms,
            })?;

            let snap = hub.getJobSnapshot(alloc, tid, "morning-brief")?;
            defer snap.deinit();

            expect_eq(snap.next_scheduled_ms, nine_am_ms);
            expect(snap.next_jitter_ms >= 0);
            expect(snap.next_jitter_ms <= (jitter_max as i64));
            expect_eq(snap.next_fire_at_ms, nine_am_ms + snap.next_jitter_ms);

            // Determinism check: recomputing gives exact same jitter
            const j_check = computeDeterministicJitterMs(tid, "morning-brief", nine_am_ms, jitter_max);
            expect_eq(snap.next_jitter_ms, j_check);

            jitters[i] = snap.next_jitter_ms;
            let b: usize = @intCast(@divFloor(snap.next_jitter_ms, 6_000));
            if (b >= 10) b = 9;
            buckets[b] += 1;
            i += 1;
        }

        // Verify spread across 10 buckets (no hotspot concentration)
        let populated_buckets: usize = 0;
        let max_bucket: usize = 0;
        let bi: usize = 0;
        while (bi < 10) {
            if (buckets[bi] > 0) populated_buckets += 1;
            if (buckets[bi] > max_bucket) max_bucket = buckets[bi];
            bi += 1;
        }
        expect(populated_buckets >= 8);
        expect(max_bucket <= 30);

        // Verify uniqueness: at least 95 distinct jitter offsets among 100 tenants
        let distinct: usize = 0;
        let a: usize = 0;
        while (a < 100) {
            let dup = false;
            let b: usize = 0;
            while (b < a) {
                if (jitters[a] == jitters[b]) {
                    dup = true;
                    break;
                }
                b += 1;
            }
            if (!dup) distinct += 1;
            a += 1;
        }
        expect(distinct >= 95);

        // Tenant isolation: polling only tenant-000 at 09:01:00 fires at most 1 lease
        let single_batch = hub.pollTenantDueRuns(alloc, "tenant-000", nine_am_ms + 60_000, 100)?;
        defer single_batch.deinit();
        expect_eq(single_batch.len(), 1);
        expect(std.mem.eql(u8, single_batch.items[0].tenant_id, "tenant-000"));

        // Cross-tenant completion must fail with RunNotFound
        const cross_err = hub.completeRun(
            "tenant-001",
            single_batch.items[0].run_id,
            single_batch.items[0].lease_token,
            nine_am_ms + 61_000,
        );
        expect(cross_err == CronSchedulerError.RunNotFound);

        // Complete tenant-000 properly
        hub.completeRun(
            "tenant-000",
            single_batch.items[0].run_id,
            single_batch.items[0].lease_token,
            nine_am_ms + 61_000,
        )?;

        // Poll remaining 99 tenants: at 09:00:30 only a subset is due, at 09:01:00 all remaining fire
        let mid_batch = hub.pollDueRuns(alloc, nine_am_ms + 30_000, 200)?;
        defer mid_batch.deinit();
        expect(mid_batch.len() > 20 && mid_batch.len() < 80);

        let end_batch = hub.pollDueRuns(alloc, nine_am_ms + 60_000, 200)?;
        defer end_batch.deinit();
        expect_eq(mid_batch.len() + end_batch.len(), 99);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Misfire Policies (Skip / CoalesceOne / FireAll) & OneShot
// ============================================================================

test("3. @cap/agent-cron-scheduler — Misfire policies (Skip/CoalesceOne/FireAll), OneShot & lifecycle", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CronSchedulerHub.init(alloc);
        defer hub.deinit();

        const t0: i64 = 1_750_000_000_000;

        // Register 3 interval jobs with 10s interval and 2s misfire grace window
        hub.registerIntervalJob(IntervalJobConfig {
            tenant_id: "tenant-misfire",
            job_id: "job-skip",
            agent_id: "agent-a",
            interval_ms: 10_000,
            start_at_ms: t0 + 10_000,
            misfire_policy: .Skip,
            misfire_grace_ms: 2_000,
            now_ms: t0,
        })?;

        hub.registerIntervalJob(IntervalJobConfig {
            tenant_id: "tenant-misfire",
            job_id: "job-coalesce",
            agent_id: "agent-b",
            interval_ms: 10_000,
            start_at_ms: t0 + 10_000,
            misfire_policy: .CoalesceOne,
            misfire_grace_ms: 2_000,
            now_ms: t0,
        })?;

        hub.registerIntervalJob(IntervalJobConfig {
            tenant_id: "tenant-misfire",
            job_id: "job-fireall",
            agent_id: "agent-c",
            interval_ms: 10_000,
            start_at_ms: t0 + 10_000,
            misfire_policy: .FireAll,
            misfire_grace_ms: 2_000,
            max_misfire_burst: 3,
            max_concurrent_runs: 1,
            now_ms: t0,
        })?;

        // Jump clock to t0 + 55s: 5 missed slots (+10s, +20s, +30s, +40s, +50s)
        let batch1 = hub.pollTenantDueRuns(alloc, "tenant-misfire", t0 + 55_000, 16)?;
        defer batch1.deinit();

        // job-skip -> 0 fires; job-coalesce -> 1 fire; job-fireall -> 1 immediate + 2 queued
        expect_eq(batch1.len(), 2);

        let snap_skip = hub.getJobSnapshot(alloc, "tenant-misfire", "job-skip")?;
        defer snap_skip.deinit();
        expect_eq(snap_skip.total_runs, 0);
        expect_eq(snap_skip.total_misfires_skipped, 5);
        expect_eq(snap_skip.next_scheduled_ms, t0 + 60_000);

        let snap_coal = hub.getJobSnapshot(alloc, "tenant-misfire", "job-coalesce")?;
        defer snap_coal.deinit();
        expect_eq(snap_coal.total_runs, 1);
        expect_eq(snap_coal.total_misfires_skipped, 4);
        expect_eq(snap_coal.next_scheduled_ms, t0 + 60_000);

        let snap_all = hub.getJobSnapshot(alloc, "tenant-misfire", "job-fireall")?;
        defer snap_all.deinit();
        expect_eq(snap_all.total_runs, 1);
        expect_eq(snap_all.pending_misfire_count, 2);
        expect_eq(snap_all.total_misfires_skipped, 2);
        expect_eq(snap_all.next_scheduled_ms, t0 + 60_000);

        // Complete batch1 leases and drain the 2 remaining FireAll catchups
        let i: usize = 0;
        while (i < batch1.len()) {
            expect(batch1.items[i].is_misfire_catchup);
            hub.completeRun("tenant-misfire", batch1.items[i].run_id, batch1.items[i].lease_token, t0 + 55_500)?;
            i += 1;
        }

        let batch2 = hub.pollTenantDueRuns(alloc, "tenant-misfire", t0 + 56_000, 16)?;
        defer batch2.deinit();
        expect_eq(batch2.len(), 1);
        expect(std.mem.eql(u8, batch2.items[0].job_id, "job-fireall"));
        expect_eq(batch2.items[0].scheduled_at_ms, t0 + 20_000);
        hub.completeRun("tenant-misfire", batch2.items[0].run_id, batch2.items[0].lease_token, t0 + 56_100)?;

        let batch3 = hub.pollTenantDueRuns(alloc, "tenant-misfire", t0 + 56_500, 16)?;
        defer batch3.deinit();
        expect_eq(batch3.len(), 1);
        expect_eq(batch3.items[0].scheduled_at_ms, t0 + 30_000);
        hub.completeRun("tenant-misfire", batch3.items[0].run_id, batch3.items[0].lease_token, t0 + 56_600)?;

        // OneShot reminder auto-completes after firing once
        hub.registerOneShotJob(OneShotJobConfig {
            tenant_id: "tenant-oneshot",
            job_id: "remind-meeting",
            agent_id: "agent-calendar",
            fire_at_ms: t0 + 70_000,
            payload: "{\"msg\":\"Standup in 5m\"}",
            now_ms: t0,
        })?;

        let early = hub.pollTenantDueRuns(alloc, "tenant-oneshot", t0 + 69_999, 8)?;
        defer early.deinit();
        expect_eq(early.len(), 0);

        let due = hub.pollTenantDueRuns(alloc, "tenant-oneshot", t0 + 70_000, 8)?;
        defer due.deinit();
        expect_eq(due.len(), 1);
        hub.completeRun("tenant-oneshot", due.items[0].run_id, due.items[0].lease_token, t0 + 70_100)?;

        let snap_os = hub.getJobSnapshot(alloc, "tenant-oneshot", "remind-meeting")?;
        defer snap_os.deinit();
        expect(snap_os.status == .Completed);
        expect_eq(snap_os.total_successes, 1);

        const trig_err = hub.triggerNow(alloc, "tenant-oneshot", "remind-meeting", t0 + 71_000);
        expect(trig_err == CronSchedulerError.JobAlreadyCompleted);

        // Pause, resume, and delete lifecycle
        hub.pauseJob("tenant-misfire", "job-skip", t0 + 57_000)?;
        let snap_paused = hub.getJobSnapshot(alloc, "tenant-misfire", "job-skip")?;
        defer snap_paused.deinit();
        expect(snap_paused.status == .Paused);

        hub.resumeJob("tenant-misfire", "job-skip", t0 + 58_000)?;
        let snap_resumed = hub.getJobSnapshot(alloc, "tenant-misfire", "job-skip")?;
        defer snap_resumed.deinit();
        expect(snap_resumed.status == .Active);

        hub.deleteJob("tenant-misfire", "job-skip")?;
        expect(hub.getJobSnapshot(alloc, "tenant-misfire", "job-skip") == CronSchedulerError.JobNotFound);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Lease Re-entrancy, Concurrency Cap, Timeout Reclaim & DLQ Replay
// ============================================================================

test("4. @cap/agent-cron-scheduler — Lease guard, concurrency cap, reclaimExpiredLeases, retry/DLQ & replayDeadLetter", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CronSchedulerHub.init(alloc);
        defer hub.deinit();

        const t0: i64 = 1_760_000_000_000;

        // Cap tenant concurrency to 2 slots
        hub.setTenantConcurrencyLimit("tenant-ops", 2)?;

        hub.registerIntervalJob(IntervalJobConfig {
            tenant_id: "tenant-ops",
            job_id: "job-1",
            agent_id: "agent-worker",
            interval_ms: 30_000,
            start_at_ms: t0 + 10_000,
            lease_ttl_ms: 5_000,
            max_retries: 1,
            base_backoff_ms: 1_000,
            max_backoff_ms: 10_000,
            circuit_breaker_threshold: 2,
            now_ms: t0,
        })?;
        hub.registerIntervalJob(IntervalJobConfig {
            tenant_id: "tenant-ops",
            job_id: "job-2",
            agent_id: "agent-worker",
            interval_ms: 30_000,
            start_at_ms: t0 + 10_000,
            lease_ttl_ms: 5_000,
            now_ms: t0,
        })?;
        hub.registerIntervalJob(IntervalJobConfig {
            tenant_id: "tenant-ops",
            job_id: "job-3",
            agent_id: "agent-worker",
            interval_ms: 30_000,
            start_at_ms: t0 + 10_000,
            lease_ttl_ms: 5_000,
            now_ms: t0,
        })?;

        // Poll at t0 + 10s: 3 jobs are due, but tenant concurrency cap limits batch to 2
        let batch = hub.pollTenantDueRuns(alloc, "tenant-ops", t0 + 10_000, 10)?;
        defer batch.deinit();
        expect_eq(batch.len(), 2);

        // Lease re-entrancy guard: job-1 already leased, manual trigger must fail
        expect(hub.triggerNow(alloc, "tenant-ops", "job-1", t0 + 10_500) == CronSchedulerError.TenantConcurrencyExceeded);

        // Complete job-2 to free 1 tenant slot; job-1 still blocked by JobConcurrencyExceeded
        hub.completeRun("tenant-ops", batch.items[1].run_id, batch.items[1].lease_token, t0 + 10_500)?;
        expect(hub.triggerNow(alloc, "tenant-ops", "job-1", t0 + 10_600) == CronSchedulerError.JobConcurrencyExceeded);

        // Wrong lease token rejected
        expect(hub.completeRun("tenant-ops", batch.items[0].run_id, batch.items[0].lease_token ^ 1, t0 + 10_700) == CronSchedulerError.LeaseMismatch);

        // Renew lease for job-1 (+3s from t0+11s -> expires at t0+14s)
        const new_exp = hub.renewLease("tenant-ops", batch.items[0].run_id, batch.items[0].lease_token, 3_000, t0 + 11_000)?;
        expect_eq(new_exp, t0 + 14_000);

        // Let lease expire (t0 + 15s): stale worker ack rejected with LeaseExpired
        expect(hub.completeRun("tenant-ops", batch.items[0].run_id, batch.items[0].lease_token, t0 + 15_000) == CronSchedulerError.LeaseExpired);

        // Reclaim expired lease -> frees concurrency slot and schedules retry #2 at t0+16s
        const reclaimed = hub.reclaimExpiredLeases(t0 + 15_000)?;
        expect_eq(reclaimed, 1);

        // Poll at t0 + 16s: picks up job-1 retry (attempt 2) AND job-3 (was waiting for slot)
        let retry_batch = hub.pollTenantDueRuns(alloc, "tenant-ops", t0 + 16_000, 10)?;
        defer retry_batch.deinit();
        expect_eq(retry_batch.len(), 2);

        // Find job-1 retry lease (attempt 2) and fail it -> retries exhausted -> 1st DLQ entry
        let r1_idx: usize = if (std.mem.eql(u8, retry_batch.items[0].job_id, "job-1")) 0 else 1;
        let r3_idx: usize = 1 - r1_idx;
        expect_eq(retry_batch.items[r1_idx].attempt, 2);
        hub.completeRun("tenant-ops", retry_batch.items[r3_idx].run_id, retry_batch.items[r3_idx].lease_token, t0 + 16_100)?;
        hub.failRun("tenant-ops", retry_batch.items[r1_idx].run_id, retry_batch.items[r1_idx].lease_token, "upstream 503", t0 + 16_200)?;

        let snap_after_1 = hub.getJobSnapshot(alloc, "tenant-ops", "job-1")?;
        defer snap_after_1.deinit();
        expect(snap_after_1.status == .Active);
        expect_eq(snap_after_1.consecutive_failures, 1);

        // Trigger job-1 again and fail both attempt 1 and retry attempt 2 -> trips CircuitOpen!
        let trig2 = hub.triggerNow(alloc, "tenant-ops", "job-1", t0 + 17_000)?;
        defer trig2.deinit();
        hub.failRun("tenant-ops", trig2.run_id, trig2.lease_token, "llm rate limit", t0 + 17_100)?;

        let retry2_batch = hub.pollTenantDueRuns(alloc, "tenant-ops", t0 + 18_200, 10)?;
        defer retry2_batch.deinit();
        expect_eq(retry2_batch.len(), 1);
        expect_eq(retry2_batch.items[0].attempt, 2);
        hub.failRun("tenant-ops", retry2_batch.items[0].run_id, retry2_batch.items[0].lease_token, "llm rate limit final", t0 + 18_300)?;

        let snap_cb = hub.getJobSnapshot(alloc, "tenant-ops", "job-1")?;
        defer snap_cb.deinit();
        expect(snap_cb.status == .CircuitOpen);
        expect_eq(snap_cb.consecutive_failures, 2);

        // CircuitOpen blocks manual trigger until replayed or resumed
        expect(hub.triggerNow(alloc, "tenant-ops", "job-1", t0 + 19_000) == CronSchedulerError.JobCircuitOpen);

        // Verify DLQ entries and replay the second one to recover job-1
        let dlqs = hub.listDeadLetters(alloc, "tenant-ops")?;
        defer dlqs.deinit();
        expect_eq(dlqs.len(), 2);
        expect(dlqs.items[1].reason == .CircuitBreakerTripped);

        let replayed = hub.replayDeadLetter(alloc, "tenant-ops", dlqs.items[1].dlq_id, t0 + 20_000)?;
        defer replayed.deinit();
        expect(std.mem.eql(u8, replayed.job_id, "job-1"));
        hub.completeRun("tenant-ops", replayed.run_id, replayed.lease_token, t0 + 20_500)?;

        let snap_recovered = hub.getJobSnapshot(alloc, "tenant-ops", "job-1")?;
        defer snap_recovered.deinit();
        expect(snap_recovered.status == .Active);
        expect_eq(snap_recovered.consecutive_failures, 0);

        let dlqs_after = hub.listDeadLetters(alloc, "tenant-ops")?;
        defer dlqs_after.deinit();
        expect_eq(dlqs_after.len(), 1);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("CRN1") Archive, Tamper Detection & Cold Restore
// ============================================================================

test("5. @cap/agent-cron-scheduler — CRN1 Zstd archive, single-bit tamper detection & lossless restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CronSchedulerHub.init(alloc);
        defer hub.deinit();

        const t0: i64 = dateTimeToEpochSec(2026, 7, 1, 0, 0, 0, 0) * 1000;

        // Populate 10 tenants x 6 jobs (60 jobs) with rich payloads, leases & DLQ
        let ti: usize = 0;
        while (ti < 10) {
            const tid = std.fmt.allocPrint(alloc, "tenant-archive-{d:0>2}", .{ti}) catch unreachable;
            defer alloc.free(tid);

            let ji: usize = 0;
            while (ji < 4) {
                const jid = std.fmt.allocPrint(alloc, "cron-report-{d}", .{ji}) catch unreachable;
                defer alloc.free(jid);
                hub.registerCronJob(CronJobConfig {
                    tenant_id: tid,
                    job_id: jid,
                    agent_id: "agent-reporter-v2",
                    cron_expr: "0 9 * * 1-5",
                    payload: "{\"template\":\"daily_executive_digest\",\"channels\":[\"slack\",\"email\"],\"include_metrics\":true}",
                    tz_offset_minutes: 480,
                    jitter_max_ms: 45_000,
                    misfire_policy: .CoalesceOne,
                    max_retries: 0,
                    circuit_breaker_threshold: 5,
                    now_ms: t0,
                })?;
                ji += 1;
            }

            hub.registerIntervalJob(IntervalJobConfig {
                tenant_id: tid,
                job_id: "heartbeat-monitor",
                agent_id: "agent-watchdog",
                interval_ms: 30_000,
                payload: "{\"probe\":\"healthcheck\",\"timeout_ms\":3000}",
                jitter_max_ms: 5_000,
                max_retries: 0,
                now_ms: t0,
            })?;

            hub.registerOneShotJob(OneShotJobConfig {
                tenant_id: tid,
                job_id: "onboarding-followup",
                agent_id: "agent-cs",
                fire_at_ms: t0 + 86_400_000,
                payload: "{\"action\":\"send_followup_survey\"}",
                now_ms: t0,
            })?;

            // Create 1 DLQ entry on tenant-archive-00
            if (ti == 0) {
                let l = hub.triggerNow(alloc, tid, "cron-report-0", t0 + 1_000)?;
                defer l.deinit();
                hub.failRun(tid, l.run_id, l.lease_token, "simulated timeout", t0 + 2_000)?;
            }

            ti += 1;
        }

        // Export full CRN1 Zstd archive
        const archive = hub.exportArchive(alloc)?;
        defer alloc.free(archive);

        expect(archive.len > CRN_HEADER_SIZE);
        expect(std.mem.eql(u8, archive[0..4], CRN_MAGIC));

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.version, 1);
        expect_eq(hdr.tenant_count, 10);
        expect_eq(hdr.job_count, 60);
        expect(hdr.compressed_size < hdr.raw_size);

        const ratio_x100: u64 = (@as(u64, hdr.compressed_size) * 10000) / @as(u64, hdr.raw_size);
        std.debug.print(
            "\n[CRN1 Zstd Archive] raw={d}B compressed={d}B frame={d}B ratio={d}.{d:0>2}%\n",
            .{ hdr.raw_size, hdr.compressed_size, archive.len, ratio_x100 / 100, ratio_x100 % 100 },
        );

        // Single-bit tamper detection must return ChecksumMismatch
        let tampered = alloc.dupe(u8, archive) catch unreachable;
        defer alloc.free(tampered);
        tampered[CRN_HEADER_SIZE + 2] ^= 0x01;
        expect(inspectArchiveHeader(tampered) == CronSchedulerError.ChecksumMismatch);

        // Cold restore into a brand new CronSchedulerHub
        let restored = CronSchedulerHub.init(alloc);
        defer restored.deinit();

        expect(restored.importArchive(tampered) == CronSchedulerError.ChecksumMismatch);
        expect_eq(restored.stats().tenant_count, 0);

        const rep = restored.importArchive(archive)?;
        expect_eq(rep.tenants_restored, 10);
        expect_eq(rep.jobs_restored, 60);
        expect_eq(rep.dlq_restored, 1);

        // Verify exact state parity for job schedule, jitter & DLQ
        let orig_snap = hub.getJobSnapshot(alloc, "tenant-archive-00", "cron-report-0")?;
        defer orig_snap.deinit();
        let rest_snap = restored.getJobSnapshot(alloc, "tenant-archive-00", "cron-report-0")?;
        defer rest_snap.deinit();

        expect_eq(rest_snap.next_scheduled_ms, orig_snap.next_scheduled_ms);
        expect_eq(rest_snap.next_jitter_ms, orig_snap.next_jitter_ms);
        expect_eq(rest_snap.next_fire_at_ms, orig_snap.next_fire_at_ms);
        expect_eq(rest_snap.total_failures, orig_snap.total_failures);
        expect(std.mem.eql(u8, rest_snap.payload, orig_snap.payload));

        let rest_dlqs = restored.listDeadLetters(alloc, "tenant-archive-00")?;
        defer rest_dlqs.deinit();
        expect_eq(rest_dlqs.len(), 1);
        expect(std.mem.eql(u8, rest_dlqs.items[0].last_error, "simulated timeout"));

        // Tenant-scoped archive export & restore
        const tenant_arc = hub.exportTenantArchive(alloc, "tenant-archive-05")?;
        defer alloc.free(tenant_arc);
        const t_hdr = inspectArchiveHeader(tenant_arc)?;
        expect_eq(t_hdr.tenant_count, 1);
        expect_eq(t_hdr.job_count, 6);

        let single_hub = CronSchedulerHub.init(alloc);
        defer single_hub.deinit();
        const t_rep = single_hub.importArchive(tenant_arc)?;
        expect_eq(t_rep.tenants_restored, 1);
        expect_eq(t_rep.jobs_restored, 6);
    }

    expect(gpa.deinit() == .ok);
});
