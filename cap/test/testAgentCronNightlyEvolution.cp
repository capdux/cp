// End-to-End Verification Suite for @agent/cron Nightly Automatic Evolution Scheduler
// Standalone `fn main()!` with `std.heap.DebugAllocator(.{})` 0-leak verification.
//
// Scenarios covered:
//   1. Default 03:00 AM (`0 3 * * *`) cron registration, deterministic jitter & next-fire calculation
//   2. Host resource/idle/battery/memory gate deferral (`SkipOnBattery`, `HostBusy`, `NotIdle`, `LowMemory`)
//      and automatic same-night retry after deferral backoff elapses
//   3. Full 6-phase nightly evolution pipeline (7 stages w/ IdleGate) with pluggable zero-FFI callbacks
//   4. Once-per-calendar-day (`YYYY-MM-DD`) idempotency guard (including cross-restart lock restoration)
//   5. Token & wall-time budget circuit breaker preserving completed phase checkpoints
//   6. Bounded run-history ring buffer wrap-around & structured JSON/Markdown audit digests

const std = @import("std");
import {
    DEFAULT_NIGHTLY_CRON_EXPR,
    NightlyWindowMode,
    NightlyPhaseKind,
    NightlyPhaseStatus,
    NightlyDeferReason,
    NightlyRunOutcome,
    NightlyEvolutionConfig,
    NightlyHostProbe,
    NightlyPhaseInput,
    NightlyPhaseOutput,
    NightlyEvolutionScheduler,
    evaluateResourceGate,
    formatCalendarDayKey,
    dateTimeToEpochSec,
    epochSecToDateTime,
} from "@agent/cron";

fn fail(msg: []const u8) {
    std.debug.print("ASSERTION FAILED: {s}\n", .{msg});
    std.process.exit(1);
}

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) fail(msg);
}

fn assertEqU64(actual: u64, expected: u64, msg: []const u8) {
    if (actual != expected) {
        std.debug.print("ASSERTION FAILED ({s}): actual={d}, expected={d}\n", .{ msg, actual, expected });
        std.process.exit(1);
    }
}

fn assertEqI64(actual: i64, expected: i64, msg: []const u8) {
    if (actual != expected) {
        std.debug.print("ASSERTION FAILED ({s}): actual={d}, expected={d}\n", .{ msg, actual, expected });
        std.process.exit(1);
    }
}

fn assertEqStr(actual: []const u8, expected: []const u8, msg: []const u8) {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERTION FAILED ({s}): actual=\"{s}\", expected=\"{s}\"\n", .{ msg, actual, expected });
        std.process.exit(1);
    }
}

fn assertContains(haystack: []const u8, needle: []const u8, msg: []const u8) {
    if (std.mem.indexOf(u8, haystack, needle) == null) {
        std.debug.print("ASSERTION FAILED ({s}): needle \"{s}\" not found\n", .{ msg, needle });
        std.process.exit(1);
    }
}

// ============================================================================
// Pluggable Zero-FFI Phase Callbacks for Deterministic Testing
// ============================================================================

fn fullPipelineHandler(input: NightlyPhaseInput): NightlyPhaseOutput {
    return switch (input.phase) {
        .MemoryCompaction => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 1_200,
            duration_ms: 450,
            items_compacted: 28,
        },
        .PrivTrackDistill => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 6_500,
            duration_ms: 1_200,
            priv_user_promotions: 3,
            priv_org_promotions: 2,
        },
        .PubTrackSanitizeEval => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 4_800,
            duration_ms: 950,
            pub_eval_candidates: 4,
        },
        .ParetoCommit => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 2_100,
            duration_ms: 600,
            pub_pareto_promoted: 2,
        },
        .DecayGc => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 300,
            duration_ms: 200,
            items_decayed: 17,
        },
        .AuditSummary => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 0,
            duration_ms: 50,
        },
        .IdleGate => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 0,
            duration_ms: 10,
        },
    };
}

fn tokenHeavyHandler(input: NightlyPhaseInput): NightlyPhaseOutput {
    return switch (input.phase) {
        .MemoryCompaction => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 4_000,
            duration_ms: 500,
            items_compacted: 12,
        },
        .PrivTrackDistill => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 7_500, // cumulative 11,500 >= 10,000 budget -> trips breaker before PubTrack
            duration_ms: 1_000,
            priv_user_promotions: 2,
            priv_org_promotions: 1,
        },
        .PubTrackSanitizeEval => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 5_000,
            duration_ms: 800,
            pub_eval_candidates: 5,
        },
        .ParetoCommit => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 2_000,
            duration_ms: 400,
            pub_pareto_promoted: 1,
        },
        .DecayGc => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 500,
            duration_ms: 200,
            items_decayed: 9,
        },
        else => NightlyPhaseOutput { status: .Completed },
    };
}

fn timeHeavyHandler(input: NightlyPhaseInput): NightlyPhaseOutput {
    return switch (input.phase) {
        .MemoryCompaction => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 100,
            duration_ms: 600, // cumulative 600 >= 500ms budget -> trips breaker before PrivTrackDistill
            items_compacted: 5,
        },
        .PrivTrackDistill => NightlyPhaseOutput {
            status: .Completed,
            tokens_spent: 100,
            duration_ms: 200,
            priv_user_promotions: 1,
        },
        else => NightlyPhaseOutput { status: .Completed },
    };
}

// ============================================================================
// Scenario 1: Default 03:00 AM Cron Registration & Next-Fire Calculation
// ============================================================================

fn testDefaultCronAndNextFire(alloc: std.mem.Allocator)! {
    let cfg = NightlyEvolutionConfig.forMode(.LocalDesktop);
    cfg.tenant_id = "acme-eda";
    cfg.user_id = "alice";
    cfg.tz_offset_minutes = 480; // UTC+8
    assertEqStr(cfg.cron_expr, DEFAULT_NIGHTLY_CRON_EXPR, "default cron expr must be 0 3 * * *");

    let sched = NightlyEvolutionScheduler.init(alloc, cfg)?;
    defer sched.deinit();

    // Register at 2026-12-30 22:15:00 UTC+8 -> base next fire must be 2026-12-31 03:00:00 UTC+8
    const reg_sec = dateTimeToEpochSec(2026, 12, 30, 22, 15, 0, 480);
    const reg_ms = reg_sec * 1000;
    const first_fire_ms = sched.registerSchedule(reg_ms)?;

    const base_fire_ms = sched.nextBaseFireAtMs(reg_ms)?;
    const base_dt = epochSecToDateTime(@divFloor(base_fire_ms, 1000), 480);
    assertEqI64(base_dt.year as i64, 2026, "next fire year");
    assertEqU64(base_dt.month as u64, 12, "next fire month");
    assertEqU64(base_dt.day as u64, 31, "next fire day");
    assertEqU64(base_dt.hour as u64, 3, "next fire hour 03:00");
    assertEqU64(base_dt.minute as u64, 0, "next fire minute 00");

    const expected_jitter = sched.computeJitterForMs(base_fire_ms);
    assertTrue(expected_jitter >= 0 && expected_jitter <= (cfg.jitter_max_ms as i64), "jitter in bounds");
    assertEqI64(first_fire_ms, base_fire_ms + expected_jitter, "effective fire equals base + deterministic jitter");

    // Verify underlying @agent/cron JobSnapshot reflects registration
    let snap = sched.getJobSnapshot(alloc)?;
    defer snap.deinit();
    assertEqStr(snap.job_id, "capdux-nightly-evolution", "snapshot job_id");
    assertEqI64(snap.next_scheduled_ms, base_fire_ms, "snapshot base next_scheduled_ms");
    assertEqI64(snap.next_jitter_ms, expected_jitter, "snapshot next_jitter_ms");
    assertEqI64(snap.next_fire_at_ms, first_fire_ms, "snapshot effective next_fire_at_ms");

    // Calendar day formatting check in UTC+8
    let day_buf: [10]u8 = [ '0'; 10 ];
    const day_str = formatCalendarDayKey(first_fire_ms, 480, *day_buf);
    assertEqStr(day_str, "2026-12-31", "calendar day key matches local date");
}

// ============================================================================
// Scenario 2: Resource / Idle / Battery / Memory Gate Deferral & Same-Night Retry
// ============================================================================

fn testResourceGatesAndDeferralRetry(alloc: std.mem.Allocator)! {
    let cfg = NightlyEvolutionConfig.forMode(.LocalDesktop);
    cfg.tenant_id = "edge-org";
    cfg.user_id = "bob";
    cfg.jitter_max_ms = 0; // deterministic exact 03:00:00 UTC fire
    cfg.defer_retry_ms = 600_000; // 10 min retry

    // Direct evaluateResourceGate matrix
    const d_bat = evaluateResourceGate(cfg, NightlyHostProbe {
        idle_sec: 1200,
        cpu_load_pct: 10,
        on_battery: true,
        available_mem_mb: 4096,
        now_ms: 1000,
    });
    assertTrue(d_bat.isDefer(), "battery must defer");
    assertTrue(d_bat.deferReason() == .SkipOnBattery, "defer reason SkipOnBattery");
    assertEqI64(d_bat.retryAfterMs(), 600_000, "battery retry backoff");

    const d_cpu = evaluateResourceGate(cfg, NightlyHostProbe {
        idle_sec: 1200,
        cpu_load_pct: 82,
        on_battery: false,
        available_mem_mb: 4096,
        now_ms: 1000,
    });
    assertTrue(d_cpu.isDefer(), "busy CPU must defer");
    assertTrue(d_cpu.deferReason() == .HostBusy, "defer reason HostBusy");

    const d_idle = evaluateResourceGate(cfg, NightlyHostProbe {
        idle_sec: 120, // < 600s required -> deficit 480s = 480,000ms
        cpu_load_pct: 15,
        on_battery: false,
        available_mem_mb: 4096,
        now_ms: 1000,
    });
    assertTrue(d_idle.isDefer(), "not idle must defer");
    assertTrue(d_idle.deferReason() == .NotIdle, "defer reason NotIdle");
    assertEqI64(d_idle.retryAfterMs(), 480_000, "adaptive idle deficit retry_after_ms");

    const d_mem = evaluateResourceGate(cfg, NightlyHostProbe {
        idle_sec: 1200,
        cpu_load_pct: 15,
        on_battery: false,
        available_mem_mb: 128, // < 512MB
        now_ms: 1000,
    });
    assertTrue(d_mem.isDefer(), "low mem must defer");
    assertTrue(d_mem.deferReason() == .LowMemory, "defer reason LowMemory");

    const d_ok = evaluateResourceGate(cfg, NightlyHostProbe {
        idle_sec: 900,
        cpu_load_pct: 20,
        on_battery: false,
        available_mem_mb: 2048,
        now_ms: 1000,
    });
    assertTrue(d_ok.isRun(), "healthy idle AC host must run");

    // End-to-end pollAndRun: battery defers at 03:00, no-op at 03:05, retries & completes at 03:10
    let sched = NightlyEvolutionScheduler.init(alloc, cfg)?;
    defer sched.deinit();
    sched.setDefaultHandler(fullPipelineHandler, 1);

    const reg_ms = dateTimeToEpochSec(2026, 12, 30, 1, 0, 0, 0) * 1000;
    const fire_ms = sched.registerSchedule(reg_ms)?;

    // Before 03:00 -> null
    const early = sched.pollAndRun(NightlyHostProbe {
        idle_sec: 1000,
        cpu_load_pct: 10,
        on_battery: false,
        available_mem_mb: 2048,
        now_ms: fire_ms - 1000,
    })?;
    assertTrue(early == null, "poll before fire time must return null");

    // At 03:00 on battery -> Deferred
    if (rep_opt := sched.pollAndRun(NightlyHostProbe {
        idle_sec: 1000,
        cpu_load_pct: 10,
        on_battery: true,
        available_mem_mb: 2048,
        now_ms: fire_ms,
    })?) {
        let rep = move rep_opt;
        defer rep.deinit();
        assertTrue(rep.record.deferred, "must record deferred=true");
        assertTrue(rep.record.outcome == .Deferred, "outcome must be Deferred");
        assertTrue(rep.record.defer_reason == .SkipOnBattery, "reason SkipOnBattery");
        assertTrue(rep.phaseStatus(.IdleGate) == .Deferred, "IdleGate marked Deferred");
        assertTrue(!sched.hasCompletedDay(fire_ms), "deferred run must NOT lock calendar day");
    } else {
        fail("expected deferred report at fire_ms");
    }

    // 5 minutes later (within 10-min retry window) -> null
    const too_soon = sched.pollAndRun(NightlyHostProbe {
        idle_sec: 1000,
        cpu_load_pct: 10,
        on_battery: false,
        available_mem_mb: 2048,
        now_ms: fire_ms + 300_000,
    })?;
    assertTrue(too_soon == null, "retry before backoff expires must return null");

    // 10 minutes later on AC power -> retries and completes same night!
    if (rep_opt2 := sched.pollAndRun(NightlyHostProbe {
        idle_sec: 1000,
        cpu_load_pct: 12,
        on_battery: false,
        available_mem_mb: 2048,
        now_ms: fire_ms + 600_000,
    })?) {
        let rep2 = move rep_opt2;
        defer rep2.deinit();
        assertTrue(!rep2.record.deferred, "retried run must succeed");
        assertTrue(rep2.record.outcome == .Completed, "retried outcome Completed");
        assertTrue(sched.hasCompletedDay(fire_ms), "completed retry must lock calendar day");
    } else {
        fail("expected retried report after backoff");
    }
}

// ============================================================================
// Scenario 3: Full 6-Phase Nightly Pipeline & Once-Per-Day Idempotency Guard
// ============================================================================

fn testFullPipelineAndIdempotency(alloc: std.mem.Allocator)! {
    let cfg = NightlyEvolutionConfig.forMode(.ServerQuietHours);
    cfg.tenant_id = "corp-bim";
    cfg.user_id = "chief-eng";
    cfg.enable_pub_eval_track = true; // opt-in redacted PubEvalTrack + ParetoCommit
    cfg.jitter_max_ms = 0;

    let sched = NightlyEvolutionScheduler.init(alloc, cfg)?;
    defer sched.deinit();
    sched.setPhaseHandler(.MemoryCompaction, fullPipelineHandler, 101);
    sched.setPhaseHandler(.PrivTrackDistill, fullPipelineHandler, 102);
    sched.setPhaseHandler(.PubTrackSanitizeEval, fullPipelineHandler, 103);
    sched.setPhaseHandler(.ParetoCommit, fullPipelineHandler, 104);
    sched.setPhaseHandler(.DecayGc, fullPipelineHandler, 105);
    sched.setPhaseHandler(.AuditSummary, fullPipelineHandler, 106);

    const day1_ms = dateTimeToEpochSec(2026, 12, 30, 3, 0, 0, 0) * 1000;
    * = sched.registerSchedule(day1_ms - 60_000)?;

    let rep1 = sched.triggerNow(NightlyHostProbe {
        idle_sec: 0,
        cpu_load_pct: 25,
        on_battery: false,
        available_mem_mb: 8192,
        now_ms: day1_ms,
    })?;
    defer rep1.deinit();

    assertTrue(rep1.record.outcome == .Completed, "full pipeline Completed");
    assertEqU64(rep1.record.completed_phases as u64, 7, "all 7 stages completed");
    assertEqU64(rep1.record.tokens_spent, 14_900, "exact sum of phase tokens");
    assertEqU64(rep1.record.items_compacted, 28, "items_compacted");
    assertEqU64(rep1.record.priv_promotions, 5, "priv_promotions = 3 usr + 2 org");
    assertEqU64(rep1.record.priv_user_promotions, 3, "priv_user_promotions");
    assertEqU64(rep1.record.priv_org_promotions, 2, "priv_org_promotions");
    assertEqU64(rep1.record.pub_evals, 4, "pub_evals");
    assertEqU64(rep1.record.pub_pareto_promoted, 2, "pub_pareto_promoted");
    assertEqU64(rep1.record.items_decayed, 17, "items_decayed");
    assertEqStr(rep1.dayKey(), "2026-12-30", "day1 key");
    assertEqStr(rep1.idempotencyKey(), "corp-bim:chief-eng:capdux-nightly-evolution:2026-12-30", "idempotency key");
    assertContains(rep1.json(), "\"outcome\":\"completed\"", "report json contains outcome");
    assertContains(rep1.markdown(), "## Nightly Evolution Digest (2026-12-30)", "report markdown header");

    // Duplicate same-night trigger must be blocked by once-per-day idempotency lock
    let rep_dup = sched.triggerNow(NightlyHostProbe {
        idle_sec: 0,
        cpu_load_pct: 10,
        on_battery: false,
        available_mem_mb: 8192,
        now_ms: day1_ms + 3_600_000, // 04:00 AM same day
    })?;
    defer rep_dup.deinit();

    assertTrue(rep_dup.record.outcome == .SkippedIdempotent, "same-day duplicate skipped");
    assertTrue(rep_dup.record.idempotent_skipped, "idempotent_skipped=true");
    assertTrue(rep_dup.record.defer_reason == .AlreadyRanToday, "AlreadyRanToday reason");
    assertEqU64(rep_dup.record.tokens_spent, 0, "skipped run spends 0 tokens");

    // Simulate process restart: new scheduler instance restores day1 lock via markDayCompleted
    let locks_json = sched.exportCompletedDaysJson(alloc)?;
    defer locks_json.deinit();
    assertContains(locks_json.asSlice(), "2026-12-30", "exported lock json includes 2026-12-30");

    let restarted = NightlyEvolutionScheduler.init(alloc, cfg)?;
    defer restarted.deinit();
    restarted.setDefaultHandler(fullPipelineHandler, 200);
    restarted.markDayCompleted("2026-12-30", 1)?;

    let rep_after_restart = restarted.triggerNow(NightlyHostProbe {
        idle_sec: 0,
        cpu_load_pct: 10,
        on_battery: false,
        available_mem_mb: 8192,
        now_ms: day1_ms + 7_200_000,
    })?;
    defer rep_after_restart.deinit();
    assertTrue(rep_after_restart.record.idempotent_skipped, "restored lock blocks duplicate after restart");

    // Next calendar day (2026-12-31) runs cleanly
    const day2_ms = dateTimeToEpochSec(2026, 12, 31, 3, 0, 0, 0) * 1000;
    let rep_day2 = restarted.triggerNow(NightlyHostProbe {
        idle_sec: 0,
        cpu_load_pct: 15,
        on_battery: false,
        available_mem_mb: 8192,
        now_ms: day2_ms,
    })?;
    defer rep_day2.deinit();
    assertTrue(rep_day2.record.outcome == .Completed, "next day executes cleanly");
    assertEqStr(rep_day2.dayKey(), "2026-12-31", "day2 key");
}

// ============================================================================
// Scenario 4: Token & Wall-Time Budget Circuit Breaker (Partial Checkpoints)
// ============================================================================

fn testBudgetCircuitBreakers(alloc: std.mem.Allocator)! {
    // 4A. Token budget breaker (10,000 tokens): Compaction (4k) + PrivTrack (7.5k) complete;
    // PubTrackSanitizeEval, ParetoCommit & DecayGc halt as BudgetStopped; AuditSummary checkpoints!
    let cfg_tok = NightlyEvolutionConfig.forMode(.EdgeCapdux);
    cfg_tok.max_token_budget = 10_000;
    cfg_tok.enable_pub_eval_track = true;

    let sched_tok = NightlyEvolutionScheduler.init(alloc, cfg_tok)?;
    defer sched_tok.deinit();
    sched_tok.setDefaultHandler(tokenHeavyHandler, 300);

    const ts = dateTimeToEpochSec(2026, 12, 30, 3, 5, 0, 0) * 1000;
    let rep_tok = sched_tok.triggerNow(NightlyHostProbe {
        idle_sec: 600,
        cpu_load_pct: 15,
        on_battery: false,
        available_mem_mb: 1024,
        now_ms: ts,
    })?;
    defer rep_tok.deinit();

    assertTrue(rep_tok.record.budget_stopped, "token breaker must set budget_stopped=true");
    assertTrue(rep_tok.record.outcome == .PartialBudgetStopped, "outcome PartialBudgetStopped");
    assertTrue(rep_tok.phaseStatus(.MemoryCompaction) == .Completed, "MemoryCompaction checkpoint preserved");
    assertTrue(rep_tok.phaseStatus(.PrivTrackDistill) == .Completed, "PrivTrackDistill checkpoint preserved");
    assertTrue(rep_tok.phaseStatus(.PubTrackSanitizeEval) == .BudgetStopped, "PubTrackSanitizeEval stopped");
    assertTrue(rep_tok.phaseStatus(.ParetoCommit) == .BudgetStopped, "ParetoCommit stopped");
    assertTrue(rep_tok.phaseStatus(.DecayGc) == .BudgetStopped, "DecayGc stopped");
    assertTrue(rep_tok.phaseStatus(.AuditSummary) == .Completed, "AuditSummary checkpoint still runs");
    assertEqU64(rep_tok.record.items_compacted, 12, "preserved compacted count");
    assertEqU64(rep_tok.record.priv_promotions, 3, "preserved priv promotions");
    assertEqU64(rep_tok.record.pub_evals, 0, "halted pub_evals must be 0");
    assertEqU64(rep_tok.record.items_decayed, 0, "halted decay must be 0");

    // 4B. Wall-time duration breaker (500ms): Compaction takes 600ms -> halts PrivTrack & DecayGc
    let cfg_time = NightlyEvolutionConfig.forMode(.EdgeCapdux);
    cfg_time.max_duration_ms = 500;
    cfg_time.enable_pub_eval_track = false;

    let sched_time = NightlyEvolutionScheduler.init(alloc, cfg_time)?;
    defer sched_time.deinit();
    sched_time.setDefaultHandler(timeHeavyHandler, 301);

    let rep_time = sched_time.triggerNow(NightlyHostProbe {
        idle_sec: 600,
        cpu_load_pct: 10,
        on_battery: false,
        available_mem_mb: 1024,
        now_ms: ts,
    })?;
    defer rep_time.deinit();

    assertTrue(rep_time.record.budget_stopped, "time breaker sets budget_stopped=true");
    assertTrue(rep_time.phaseStatus(.MemoryCompaction) == .Completed, "Compaction finished");
    assertTrue(rep_time.phaseStatus(.PrivTrackDistill) == .BudgetStopped, "PrivTrack halted by duration");
    assertTrue(rep_time.phaseStatus(.PubTrackSanitizeEval) == .Skipped, "disabled pub track stays Skipped");
    assertTrue(rep_time.phaseStatus(.DecayGc) == .BudgetStopped, "DecayGc halted by duration");
}

// ============================================================================
// Scenario 5: Bounded History Ring Buffer & JSON/Markdown Audit Digests
// ============================================================================

fn testHistoryRingAndDigests(alloc: std.mem.Allocator)! {
    let cfg = NightlyEvolutionConfig.forMode(.ServerQuietHours);
    cfg.tenant_id = "ring-tenant";
    cfg.user_id = "ops";
    cfg.history_capacity = 3;
    cfg.enable_pub_eval_track = true;

    let sched = NightlyEvolutionScheduler.init(alloc, cfg)?;
    defer sched.deinit();
    sched.setDefaultHandler(fullPipelineHandler, 400);

    // Execute across 5 consecutive days -> ring capacity 3 keeps days 3, 4, 5 chronologically
    let day_offset: i64 = 0;
    while (day_offset < 5) : (day_offset += 1) {
        const day_num: u8 = (10 + day_offset) as u8;
        const ts = dateTimeToEpochSec(2026, 12, day_num, 3, 0, 0, 0) * 1000;
        let rep = sched.triggerNow(NightlyHostProbe {
            idle_sec: 0,
            cpu_load_pct: 15,
            on_battery: false,
            available_mem_mb: 4096,
            now_ms: ts,
        })?;
        rep.deinit();
    }

    assertEqU64(sched.historyLen() as u64, 3, "ring buffer capped at capacity 3");
    if (r0 := sched.historyAt(0)) {
        assertEqStr(r0.dayKey(), "2026-12-12", "oldest retained entry is day 3");
        assertEqU64(r0.run_seq, 3, "oldest retained run_seq=3");
    } else {
        fail("historyAt(0) missing");
    }
    if (r2 := sched.latestRun()) {
        assertEqStr(r2.dayKey(), "2026-12-14", "newest entry is day 5");
        assertEqU64(r2.run_seq, 5, "newest run_seq=5");
    } else {
        fail("latestRun missing");
    }

    let digest_json = sched.renderDigestJson(alloc)?;
    defer digest_json.deinit();
    assertContains(digest_json.asSlice(), "\"total_runs\":5", "digest json total_runs");
    assertContains(digest_json.asSlice(), "\"history_len\":3", "digest json history_len");
    assertContains(digest_json.asSlice(), "2026-12-14", "digest json includes latest day");

    let digest_md = sched.renderDigestMarkdown(alloc)?;
    defer digest_md.deinit();
    assertContains(digest_md.asSlice(), "# Nightly Evolution Scheduler Digest", "digest markdown title");
    assertContains(digest_md.asSlice(), "| #5 | `2026-12-14` | `completed` |", "digest markdown row 5");
}

fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    testDefaultCronAndNextFire(alloc)?;
    testResourceGatesAndDeferralRetry(alloc)?;
    testFullPipelineAndIdempotency(alloc)?;
    testBudgetCircuitBreakers(alloc)?;
    testHistoryRingAndDigests(alloc)?;

    const leak_status = gpa.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator detected memory leak!");

    std.debug.print("PASS: testAgentCronNightlyEvolution (5/5 scenarios, 0 leaks)\n", .{});
}
