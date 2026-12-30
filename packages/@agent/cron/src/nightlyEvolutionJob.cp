// Origin: Promoted from /data/dev/capchat/doc/CAPDUX_UNIVERSAL_AI_COPILOT_SPEC.md & scoped_memory.cp (MIT)
//
// @agent/cron/nightlyEvolutionJob — Pure-CP, Zero-FFI, Strict-RAII Local/Edge
// Nightly Automatic Evolution Scheduler Job.
//
// Integrates directly with `@agent/cron`'s 5-field POSIX Cron engine,
// deterministic anti-thundering-herd FNV-1a64/SplitMix64 jitter, and
// lease-guarded `CronSchedulerHub` to orchestrate off-peak memory compaction
// and dual-track (`PrivTrack` + opt-in redacted `PubEvalTrack`) evolution:
//   1. Quiet-hours schedule presets (`LocalDesktop`, `EdgeCapdux`, `ServerQuietHours`)
//      defaulting to `"0 3 * * *"` (03:00 AM local/edge time) + deterministic jitter.
//   2. Host resource & idle guardrail (`evaluateResourceGate`) deferring runs on
//      battery power, high CPU load, insufficient idle duration, or low memory.
//   3. 7-stage pipeline (`IdleGate`, `MemoryCompaction`, `PrivTrackDistill`,
//      `PubTrackSanitizeEval`, `ParetoCommit`, `DecayGc`, `AuditSummary`) with
//      zero-FFI pluggable phase callbacks (`NightlyPhaseCallback`).
//   4. Once-per-calendar-day (`YYYY-MM-DD`) idempotency lock preventing duplicate
//      same-night executions across process restarts.
//   5. Token & wall-time budget circuit breaker halting remaining work phases
//      gracefully while preserving completed phase checkpoints.
//   6. Bounded run-history ring buffer & structured JSON / Markdown digest reports.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";
import {
    MisfirePolicy,
    CronJobConfig,
    CronExpr,
    JobSnapshot,
    CronSchedulerHub,
    parseCronExpr,
    nextCronFireEpochMs,
    epochSecToDateTime,
    computeDeterministicJitterMs,
    MIN_TZ_OFFSET_MINUTES,
    MAX_TZ_OFFSET_MINUTES,
} from "./index.cp";

// ============================================================================
// 1. Default Constants & Error Definitions
// ============================================================================

pub const DEFAULT_NIGHTLY_CRON_EXPR: []const u8 = "0 3 * * *";
pub const DEFAULT_NIGHTLY_JOB_ID: []const u8 = "capdux-nightly-evolution";
pub const DEFAULT_NIGHTLY_AGENT_ID: []const u8 = "evolution-daemon";
pub const DEFAULT_NIGHTLY_TENANT_ID: []const u8 = "default";
pub const DEFAULT_NIGHTLY_USER_ID: []const u8 = "local";
pub const DEFAULT_NIGHTLY_JITTER_MS: u32 = 900_000; // 15 min
pub const DEFAULT_NIGHTLY_MAX_DURATION_MS: i64 = 1_800_000; // 30 min
pub const DEFAULT_NIGHTLY_MAX_CPU_LOAD_PCT: u8 = 45;
pub const DEFAULT_NIGHTLY_MAX_TOKEN_BUDGET: u64 = 120_000;
pub const DEFAULT_NIGHTLY_REQUIRE_IDLE_SEC: u32 = 600; // 10 min
pub const DEFAULT_NIGHTLY_MIN_MEM_MB: u32 = 512;
pub const DEFAULT_NIGHTLY_DEFER_RETRY_MS: i64 = 900_000; // 15 min
pub const DEFAULT_NIGHTLY_HOT_TTL_MS: i64 = 86_400_000; // 24 h
pub const DEFAULT_NIGHTLY_HISTORY_CAPACITY: usize = 32;
pub const NIGHTLY_PHASE_COUNT: usize = 7;

pub err NightlyEvolutionError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyUserId,
    EmptyJobId,
    EmptyCronExpr,
    InvalidCronExpr,
    InvalidTimezoneOffset,
    InvalidBudget,
    InvalidCpuThreshold,
    InvalidHistoryCapacity,
    AlreadyRegistered,
    NotRegistered,
    SchedulerFailed,
}

// ============================================================================
// 2. Public Enums, Resource Gate Types & Configuration Contracts
// ============================================================================

pub enum NightlyWindowMode {
    LocalDesktop,
    EdgeCapdux,
    ServerQuietHours,

    fn toU8(): u8 {
        return switch (_) {
            .LocalDesktop => 0,
            .EdgeCapdux => 1,
            .ServerQuietHours => 2,
        };
    }

    static fn fromU8(v: u8): NightlyEvolutionError!NightlyWindowMode {
        return switch (v) {
            0 => .LocalDesktop,
            1 => .EdgeCapdux,
            2 => .ServerQuietHours,
            else => NightlyEvolutionError.InvalidConfig,
        };
    }

    fn asStr(): []const u8 {
        return switch (_) {
            .LocalDesktop => "local_desktop",
            .EdgeCapdux => "edge_capdux",
            .ServerQuietHours => "server_quiet_hours",
        };
    }
}

pub enum NightlyPhaseKind {
    IdleGate,
    MemoryCompaction,
    PrivTrackDistill,
    PubTrackSanitizeEval,
    ParetoCommit,
    DecayGc,
    AuditSummary,

    fn toU8(): u8 {
        return switch (_) {
            .IdleGate => 0,
            .MemoryCompaction => 1,
            .PrivTrackDistill => 2,
            .PubTrackSanitizeEval => 3,
            .ParetoCommit => 4,
            .DecayGc => 5,
            .AuditSummary => 6,
        };
    }

    static fn fromU8(v: u8): NightlyEvolutionError!NightlyPhaseKind {
        return switch (v) {
            0 => .IdleGate,
            1 => .MemoryCompaction,
            2 => .PrivTrackDistill,
            3 => .PubTrackSanitizeEval,
            4 => .ParetoCommit,
            5 => .DecayGc,
            6 => .AuditSummary,
            else => NightlyEvolutionError.InvalidConfig,
        };
    }

    fn index(): usize {
        return _.toU8() as usize;
    }

    fn asStr(): []const u8 {
        return switch (_) {
            .IdleGate => "idle_gate",
            .MemoryCompaction => "memory_compaction",
            .PrivTrackDistill => "priv_track_distill",
            .PubTrackSanitizeEval => "pub_track_sanitize_eval",
            .ParetoCommit => "pareto_commit",
            .DecayGc => "decay_gc",
            .AuditSummary => "audit_summary",
        };
    }
}

pub enum NightlyPhaseStatus {
    Pending,
    Completed,
    Skipped,
    Deferred,
    BudgetStopped,
    Failed,

    fn asStr(): []const u8 {
        return switch (_) {
            .Pending => "pending",
            .Completed => "completed",
            .Skipped => "skipped",
            .Deferred => "deferred",
            .BudgetStopped => "budget_stopped",
            .Failed => "failed",
        };
    }
}

pub enum NightlyDeferReason {
    None,
    SkipOnBattery,
    HostBusy,
    NotIdle,
    LowMemory,
    AlreadyRanToday,

    fn asStr(): []const u8 {
        return switch (_) {
            .None => "none",
            .SkipOnBattery => "skip_on_battery",
            .HostBusy => "host_busy",
            .NotIdle => "not_idle",
            .LowMemory => "low_memory",
            .AlreadyRanToday => "already_ran_today",
        };
    }
}

pub enum NightlyRunOutcome {
    Completed,
    PartialBudgetStopped,
    Deferred,
    SkippedIdempotent,
    Failed,

    fn asStr(): []const u8 {
        return switch (_) {
            .Completed => "completed",
            .PartialBudgetStopped => "partial_budget_stopped",
            .Deferred => "deferred",
            .SkippedIdempotent => "skipped_idempotent",
            .Failed => "failed",
        };
    }
}

pub struct NightlyDeferDetail {
    reason: NightlyDeferReason = .None,
    retry_after_ms: i64 = 0,
}

pub enum ResourceGateDecision {
    Run,
    Defer: NightlyDeferDetail,

    fn isRun(): bool {
        return switch (_) {
            .Run => true,
            .Defer => false,
        };
    }

    fn isDefer(): bool {
        return !_.isRun();
    }

    fn deferReason(): NightlyDeferReason {
        return switch (_) {
            .Run => .None,
            .Defer d => d.reason,
        };
    }

    fn retryAfterMs(): i64 {
        return switch (_) {
            .Run => 0,
            .Defer d => d.retry_after_ms,
        };
    }
}

pub struct NightlyEvolutionConfig {
    tenant_id: []const u8 = DEFAULT_NIGHTLY_TENANT_ID,
    user_id: []const u8 = DEFAULT_NIGHTLY_USER_ID,
    job_id: []const u8 = DEFAULT_NIGHTLY_JOB_ID,
    agent_id: []const u8 = DEFAULT_NIGHTLY_AGENT_ID,
    window_mode: NightlyWindowMode = .LocalDesktop,
    cron_expr: []const u8 = DEFAULT_NIGHTLY_CRON_EXPR,
    tz_offset_minutes: i32 = 0,
    jitter_max_ms: u32 = DEFAULT_NIGHTLY_JITTER_MS,
    max_duration_ms: i64 = DEFAULT_NIGHTLY_MAX_DURATION_MS,
    max_cpu_load_pct: u8 = DEFAULT_NIGHTLY_MAX_CPU_LOAD_PCT,
    max_token_budget: u64 = DEFAULT_NIGHTLY_MAX_TOKEN_BUDGET,
    require_idle_sec: u32 = DEFAULT_NIGHTLY_REQUIRE_IDLE_SEC,
    skip_on_battery: bool = true,
    min_available_mem_mb: u32 = DEFAULT_NIGHTLY_MIN_MEM_MB,
    defer_retry_ms: i64 = DEFAULT_NIGHTLY_DEFER_RETRY_MS,
    enable_priv_track: bool = true,
    enable_pub_eval_track: bool = false,
    enable_memory_compaction: bool = true,
    enable_decay_gc: bool = true,
    hot_ttl_ms: i64 = DEFAULT_NIGHTLY_HOT_TTL_MS,
    history_capacity: usize = DEFAULT_NIGHTLY_HISTORY_CAPACITY,
    lease_ttl_ms: i64 = DEFAULT_NIGHTLY_MAX_DURATION_MS,

    static fn forMode(mode: NightlyWindowMode): NightlyEvolutionConfig {
        return switch (mode) {
            .LocalDesktop => NightlyEvolutionConfig {
                window_mode: .LocalDesktop,
                cron_expr: DEFAULT_NIGHTLY_CRON_EXPR,
                jitter_max_ms: 900_000,
                max_duration_ms: 1_800_000,
                max_cpu_load_pct: 45,
                max_token_budget: 120_000,
                require_idle_sec: 600,
                skip_on_battery: true,
                min_available_mem_mb: 512,
                defer_retry_ms: 900_000,
            },
            .EdgeCapdux => NightlyEvolutionConfig {
                window_mode: .EdgeCapdux,
                cron_expr: DEFAULT_NIGHTLY_CRON_EXPR,
                jitter_max_ms: 1_800_000,
                max_duration_ms: 1_200_000,
                max_cpu_load_pct: 35,
                max_token_budget: 60_000,
                require_idle_sec: 300,
                skip_on_battery: true,
                min_available_mem_mb: 256,
                defer_retry_ms: 600_000,
            },
            .ServerQuietHours => NightlyEvolutionConfig {
                window_mode: .ServerQuietHours,
                cron_expr: DEFAULT_NIGHTLY_CRON_EXPR,
                jitter_max_ms: 1_800_000,
                max_duration_ms: 3_600_000,
                max_cpu_load_pct: 70,
                max_token_budget: 500_000,
                require_idle_sec: 0,
                skip_on_battery: false,
                min_available_mem_mb: 1024,
                defer_retry_ms: 300_000,
            },
        };
    }

    fn validate(): NightlyEvolutionError!void {
        if (_.tenant_id.len == 0) return NightlyEvolutionError.EmptyTenantId;
        if (_.user_id.len == 0) return NightlyEvolutionError.EmptyUserId;
        if (_.job_id.len == 0) return NightlyEvolutionError.EmptyJobId;
        if (_.cron_expr.len == 0) return NightlyEvolutionError.EmptyCronExpr;
        if (_.tz_offset_minutes < MIN_TZ_OFFSET_MINUTES || _.tz_offset_minutes > MAX_TZ_OFFSET_MINUTES) {
            return NightlyEvolutionError.InvalidTimezoneOffset;
        }
        if (_.max_duration_ms <= 0 || _.defer_retry_ms <= 0 || _.lease_ttl_ms <= 0) {
            return NightlyEvolutionError.InvalidBudget;
        }
        if (_.max_cpu_load_pct == 0 || _.max_cpu_load_pct > 100) {
            return NightlyEvolutionError.InvalidCpuThreshold;
        }
        if (_.history_capacity == 0 || _.history_capacity > 4096) {
            return NightlyEvolutionError.InvalidHistoryCapacity;
        }
        * = parseCronExpr(_.cron_expr) catch return NightlyEvolutionError.InvalidCronExpr;
    }
}

pub struct NightlyHostProbe {
    idle_sec: u32 = 0,
    cpu_load_pct: u8 = 0,
    on_battery: bool = false,
    available_mem_mb: u32 = 4096,
    now_ms: i64 = 0,
}

/// Evaluates whether the local/edge host is currently eligible to run the nightly
/// evolution job or should defer with an explicit reason and retry backoff.
pub fn evaluateResourceGate(cfg: NightlyEvolutionConfig, probe: NightlyHostProbe): ResourceGateDecision {
    if (cfg.skip_on_battery && probe.on_battery) {
        return ResourceGateDecision.Defer(NightlyDeferDetail {
            reason: .SkipOnBattery,
            retry_after_ms: cfg.defer_retry_ms,
        });
    }
    if (probe.cpu_load_pct > cfg.max_cpu_load_pct) {
        return ResourceGateDecision.Defer(NightlyDeferDetail {
            reason: .HostBusy,
            retry_after_ms: cfg.defer_retry_ms,
        });
    }
    if (cfg.require_idle_sec > 0 && probe.idle_sec < cfg.require_idle_sec) {
        const deficit_sec: i64 = (cfg.require_idle_sec - probe.idle_sec) as i64;
        const needed_ms: i64 = deficit_sec * 1000;
        let retry_ms: i64 = needed_ms;
        if (retry_ms < 1000) retry_ms = 1000;
        if (retry_ms > cfg.defer_retry_ms) retry_ms = cfg.defer_retry_ms;
        return ResourceGateDecision.Defer(NightlyDeferDetail {
            reason: .NotIdle,
            retry_after_ms: retry_ms,
        });
    }
    if (cfg.min_available_mem_mb > 0 && probe.available_mem_mb < cfg.min_available_mem_mb) {
        return ResourceGateDecision.Defer(NightlyDeferDetail {
            reason: .LowMemory,
            retry_after_ms: cfg.defer_retry_ms,
        });
    }
    return .Run;
}

// ============================================================================
// 3. Calendar Day & Idempotency Key Helpers
// ============================================================================

fn writeTwoDigits(buf: []u8, offset: usize, val: u32) {
    const clamped = val % 100;
    buf[offset] = ('0' as u8) + ((clamped / 10) as u8);
    buf[offset + 1] = ('0' as u8) + ((clamped % 10) as u8);
}

fn writeFourDigits(buf: []u8, offset: usize, val: i32) {
    const non_neg: u32 = if (val < 0) 0 else (val as u32);
    buf[offset] = ('0' as u8) + (((non_neg / 1000) % 10) as u8);
    buf[offset + 1] = ('0' as u8) + (((non_neg / 100) % 10) as u8);
    buf[offset + 2] = ('0' as u8) + (((non_neg / 10) % 10) as u8);
    buf[offset + 3] = ('0' as u8) + ((non_neg % 10) as u8);
}

/// Formats the local calendar date (`YYYY-MM-DD`) for `epoch_ms` in `tz_offset_minutes`.
pub fn formatCalendarDayKey(epoch_ms: i64, tz_offset_minutes: i32, out_buf: *[10]u8): []const u8 {
    const epoch_sec = @divFloor(epoch_ms, 1000);
    const dt = epochSecToDateTime(epoch_sec, tz_offset_minutes);
    let slice: []u8 = out_buf[0..10];
    writeFourDigits(slice, 0, dt.year);
    slice[4] = '-';
    writeTwoDigits(slice, 5, dt.month as u32);
    slice[7] = '-';
    writeTwoDigits(slice, 8, dt.day as u32);
    return out_buf[0..10];
}

/// Builds a tenant/user/job scoped calendar-day idempotency key:
/// `<tenant_id>:<user_id>:<job_id>:YYYY-MM-DD`.
pub fn formatIdempotencyKey(
    alloc: std.mem.Allocator,
    tenant_id: []const u8,
    user_id: []const u8,
    job_id: []const u8,
    day_key: []const u8,
): NightlyEvolutionError!OwnedStr {
    let out = OwnedStr.init(alloc);
    out.appendSlice(tenant_id) catch return NightlyEvolutionError.OutOfMemory;
    out.appendByte(':') catch return NightlyEvolutionError.OutOfMemory;
    out.appendSlice(user_id) catch return NightlyEvolutionError.OutOfMemory;
    out.appendByte(':') catch return NightlyEvolutionError.OutOfMemory;
    out.appendSlice(job_id) catch return NightlyEvolutionError.OutOfMemory;
    out.appendByte(':') catch return NightlyEvolutionError.OutOfMemory;
    out.appendSlice(day_key) catch return NightlyEvolutionError.OutOfMemory;
    return out;
}

// ============================================================================
// 4. Zero-FFI Pluggable Phase Callback & Run/Report Data Contracts
// ============================================================================

pub struct NightlyPhaseInput {
    phase: NightlyPhaseKind,
    tenant_id: []const u8,
    user_id: []const u8,
    job_id: []const u8,
    day_key: []const u8,
    now_ms: i64,
    hot_ttl_ms: i64,
    remaining_tokens: u64,
    remaining_duration_ms: i64,
    enable_priv_track: bool,
    enable_pub_eval_track: bool,
    user_tag: usize = 0,
}

pub struct NightlyPhaseOutput {
    status: NightlyPhaseStatus = .Completed,
    tokens_spent: u64 = 0,
    duration_ms: i64 = 0,
    items_compacted: u64 = 0,
    priv_user_promotions: u64 = 0,
    priv_org_promotions: u64 = 0,
    pub_eval_candidates: u64 = 0,
    pub_pareto_promoted: u64 = 0,
    items_decayed: u64 = 0,
    note: []const u8 = "",
}

/// Zero-FFI pluggable phase handler signature (uses `user_tag: usize`, zero raw opaque ptrs).
pub type NightlyPhaseFn = fn (input: NightlyPhaseInput) NightlyPhaseOutput;

pub struct NightlyPhaseCallback {
    handler: NightlyPhaseFn? = null,
    user_tag: usize = 0,

    static fn empty(): NightlyPhaseCallback {
        return NightlyPhaseCallback {
            handler: null,
            user_tag: 0,
        };
    }

    static fn fromFn(handler: NightlyPhaseFn, user_tag: usize): NightlyPhaseCallback {
        return NightlyPhaseCallback {
            handler: handler,
            user_tag: user_tag,
        };
    }

    fn isSet(): bool {
        return _.handler != null;
    }

    fn invoke(input: NightlyPhaseInput): NightlyPhaseOutput {
        if (cb := _.handler) {
            let effective_input = input;
            effective_input.user_tag = _.user_tag;
            return cb(effective_input);
        }
        return NightlyPhaseOutput {
            status: .Completed,
        };
    }
}

pub struct NightlyPhaseResult {
    phase: NightlyPhaseKind = .IdleGate,
    status: NightlyPhaseStatus = .Pending,
    tokens_spent: u64 = 0,
    duration_ms: i64 = 0,
    items_compacted: u64 = 0,
    priv_user_promotions: u64 = 0,
    priv_org_promotions: u64 = 0,
    pub_eval_candidates: u64 = 0,
    pub_pareto_promoted: u64 = 0,
    items_decayed: u64 = 0,
}

fn makeInitialPhaseResults(): [NIGHTLY_PHASE_COUNT]NightlyPhaseResult {
    return [
        NightlyPhaseResult { phase: .IdleGate, status: .Pending },
        NightlyPhaseResult { phase: .MemoryCompaction, status: .Pending },
        NightlyPhaseResult { phase: .PrivTrackDistill, status: .Pending },
        NightlyPhaseResult { phase: .PubTrackSanitizeEval, status: .Pending },
        NightlyPhaseResult { phase: .ParetoCommit, status: .Pending },
        NightlyPhaseResult { phase: .DecayGc, status: .Pending },
        NightlyPhaseResult { phase: .AuditSummary, status: .Pending },
    ];
}

/// POD snapshot of a single nightly evolution execution, stored inside the
/// scheduler's bounded history ring buffer with zero per-record heap overhead.
pub struct NightlyRunRecord {
    run_seq: u64 = 0,
    day_key_buf: [10]u8 = [ '0', '0', '0', '0', '-', '0', '0', '-', '0', '0' ],
    started_at_ms: i64 = 0,
    finished_at_ms: i64 = 0,
    scheduled_at_ms: i64 = 0,
    jitter_ms: i64 = 0,
    outcome: NightlyRunOutcome = .Completed,
    defer_reason: NightlyDeferReason = .None,
    retry_after_ms: i64 = 0,
    deferred: bool = false,
    budget_stopped: bool = false,
    idempotent_skipped: bool = false,
    tokens_spent: u64 = 0,
    duration_ms: i64 = 0,
    items_compacted: u64 = 0,
    priv_promotions: u64 = 0,
    priv_user_promotions: u64 = 0,
    priv_org_promotions: u64 = 0,
    pub_evals: u64 = 0,
    pub_pareto_promoted: u64 = 0,
    items_decayed: u64 = 0,
    completed_phases: u8 = 0,
    phases: [NIGHTLY_PHASE_COUNT]NightlyPhaseResult = [
        NightlyPhaseResult { phase: .IdleGate, status: .Pending },
        NightlyPhaseResult { phase: .MemoryCompaction, status: .Pending },
        NightlyPhaseResult { phase: .PrivTrackDistill, status: .Pending },
        NightlyPhaseResult { phase: .PubTrackSanitizeEval, status: .Pending },
        NightlyPhaseResult { phase: .ParetoCommit, status: .Pending },
        NightlyPhaseResult { phase: .DecayGc, status: .Pending },
        NightlyPhaseResult { phase: .AuditSummary, status: .Pending },
    ],

    fn dayKey(): []const u8 {
        return _.day_key_buf[0..10];
    }

    fn phaseResult(kind: NightlyPhaseKind): NightlyPhaseResult {
        return _.phases[kind.index()];
    }

    fn phaseStatus(kind: NightlyPhaseKind): NightlyPhaseStatus {
        return _.phases[kind.index()].status;
    }
}

/// Full RAII report returned for a single nightly evolution execution, carrying
/// the `NightlyRunRecord`, scoped idempotency key, and rendered JSON/Markdown summaries.
pub struct NightlyEvolutionReport {
    record: NightlyRunRecord,
    idempotency_key: OwnedStr,
    summary_json: OwnedStr,
    summary_markdown: OwnedStr,
    freed: bool = false,

    fn dayKey(): []const u8 {
        return _.record.dayKey();
    }

    fn idempotencyKey(): []const u8 {
        return _.idempotency_key.asSlice();
    }

    fn json(): []const u8 {
        return _.summary_json.asSlice();
    }

    fn markdown(): []const u8 {
        return _.summary_markdown.asSlice();
    }

    fn phaseStatus(kind: NightlyPhaseKind): NightlyPhaseStatus {
        return _.record.phaseStatus(kind);
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.freed) return;
        _.freed = true;
        _.idempotency_key.deinit();
        _.summary_json.deinit();
        _.summary_markdown.deinit();
    }
}

// ============================================================================
// 5. JSON / Markdown Digest Renderers (Zero-FFI Strict-RAII)
// ============================================================================

fn appendJsonEscaped(out: *OwnedStr, raw: []const u8): NightlyEvolutionError!void {
    out.appendByte('"') catch return NightlyEvolutionError.OutOfMemory;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return NightlyEvolutionError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return NightlyEvolutionError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return NightlyEvolutionError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return NightlyEvolutionError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return NightlyEvolutionError.OutOfMemory;
        } else if (c < 0x20) {
            out.appendFmt("\\u{x:0>4}", .{ c }) catch return NightlyEvolutionError.OutOfMemory;
        } else {
            out.appendByte(c) catch return NightlyEvolutionError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return NightlyEvolutionError.OutOfMemory;
}

pub fn renderNightlyReportJson(
    alloc: std.mem.Allocator,
    rec: NightlyRunRecord,
    tenant_id: []const u8,
    user_id: []const u8,
    job_id: []const u8,
    idempotency_key: []const u8,
    mode: NightlyWindowMode,
): NightlyEvolutionError!OwnedStr {
    let out = OwnedStr.init(alloc);
    out.appendSlice("{\"job\":") catch return NightlyEvolutionError.OutOfMemory;
    appendJsonEscaped(*out, job_id)?;
    out.appendSlice(",\"tenant_id\":") catch return NightlyEvolutionError.OutOfMemory;
    appendJsonEscaped(*out, tenant_id)?;
    out.appendSlice(",\"user_id\":") catch return NightlyEvolutionError.OutOfMemory;
    appendJsonEscaped(*out, user_id)?;
    out.appendSlice(",\"window_mode\":") catch return NightlyEvolutionError.OutOfMemory;
    appendJsonEscaped(*out, mode.asStr())?;
    out.appendSlice(",\"day_key\":") catch return NightlyEvolutionError.OutOfMemory;
    appendJsonEscaped(*out, rec.dayKey())?;
    out.appendSlice(",\"idempotency_key\":") catch return NightlyEvolutionError.OutOfMemory;
    appendJsonEscaped(*out, idempotency_key)?;
    out.appendFmt(
        ",\"run_seq\":{d},\"outcome\":\"{s}\",\"defer_reason\":\"{s}\",\"retry_after_ms\":{d},\"deferred\":{},\"budget_stopped\":{},\"idempotent_skipped\":{},\"started_at_ms\":{d},\"finished_at_ms\":{d},\"scheduled_at_ms\":{d},\"jitter_ms\":{d},\"duration_ms\":{d},\"tokens_spent\":{d},\"items_compacted\":{d},\"priv_promotions\":{d},\"priv_user_promotions\":{d},\"priv_org_promotions\":{d},\"pub_evals\":{d},\"pub_pareto_promoted\":{d},\"items_decayed\":{d},\"completed_phases\":{d},\"phases\":[",
        .{
            rec.run_seq,
            rec.outcome.asStr(),
            rec.defer_reason.asStr(),
            rec.retry_after_ms,
            rec.deferred,
            rec.budget_stopped,
            rec.idempotent_skipped,
            rec.started_at_ms,
            rec.finished_at_ms,
            rec.scheduled_at_ms,
            rec.jitter_ms,
            rec.duration_ms,
            rec.tokens_spent,
            rec.items_compacted,
            rec.priv_promotions,
            rec.priv_user_promotions,
            rec.priv_org_promotions,
            rec.pub_evals,
            rec.pub_pareto_promoted,
            rec.items_decayed,
            rec.completed_phases,
        },
    ) catch return NightlyEvolutionError.OutOfMemory;

    let i: usize = 0;
    while (i < NIGHTLY_PHASE_COUNT) : (i += 1) {
        if (i > 0) {
            out.appendByte(',') catch return NightlyEvolutionError.OutOfMemory;
        }
        const p = rec.phases[i];
        out.appendFmt(
            "{{\"phase\":\"{s}\",\"status\":\"{s}\",\"tokens_spent\":{d},\"duration_ms\":{d},\"items_compacted\":{d},\"priv_user_promotions\":{d},\"priv_org_promotions\":{d},\"pub_eval_candidates\":{d},\"pub_pareto_promoted\":{d},\"items_decayed\":{d}}}",
            .{
                p.phase.asStr(),
                p.status.asStr(),
                p.tokens_spent,
                p.duration_ms,
                p.items_compacted,
                p.priv_user_promotions,
                p.priv_org_promotions,
                p.pub_eval_candidates,
                p.pub_pareto_promoted,
                p.items_decayed,
            },
        ) catch return NightlyEvolutionError.OutOfMemory;
    }

    out.appendSlice("]}") catch return NightlyEvolutionError.OutOfMemory;
    return out;
}

pub fn renderNightlyReportMarkdown(
    alloc: std.mem.Allocator,
    rec: NightlyRunRecord,
    tenant_id: []const u8,
    user_id: []const u8,
    job_id: []const u8,
    mode: NightlyWindowMode,
): NightlyEvolutionError!OwnedStr {
    let out = OwnedStr.init(alloc);
    out.appendFmt(
        "## Nightly Evolution Digest ({s})\n" ++
            "- **Job**: `{s}` (`{s}`)\n" ++
            "- **Scope**: tenant=`{s}`, user=`{s}`, run=`#{d}`\n" ++
            "- **Outcome**: `{s}` (deferred={}, budget_stopped={}, idempotent_skipped={})\n" ++
            "- **Metrics**: tokens={d}, duration_ms={d}, compacted={d}, priv_promotions={d} (usr={d}, org={d}), pub_evals={d} (promoted={d}), decayed={d}\n",
        .{
            rec.dayKey(),
            job_id,
            mode.asStr(),
            tenant_id,
            user_id,
            rec.run_seq,
            rec.outcome.asStr(),
            rec.deferred,
            rec.budget_stopped,
            rec.idempotent_skipped,
            rec.tokens_spent,
            rec.duration_ms,
            rec.items_compacted,
            rec.priv_promotions,
            rec.priv_user_promotions,
            rec.priv_org_promotions,
            rec.pub_evals,
            rec.pub_pareto_promoted,
            rec.items_decayed,
        },
    ) catch return NightlyEvolutionError.OutOfMemory;

    if (rec.deferred) {
        out.appendFmt(
            "- **Deferral**: reason=`{s}`, retry_after_ms={d}\n",
            .{ rec.defer_reason.asStr(), rec.retry_after_ms },
        ) catch return NightlyEvolutionError.OutOfMemory;
    }

    out.appendSlice("\n| Phase | Status | Tokens | Duration (ms) |\n| :--- | :--- | ---: | ---: |\n") catch {
        return NightlyEvolutionError.OutOfMemory;
    };
    let i: usize = 0;
    while (i < NIGHTLY_PHASE_COUNT) : (i += 1) {
        const p = rec.phases[i];
        out.appendFmt(
            "| `{s}` | `{s}` | {d} | {d} |\n",
            .{ p.phase.asStr(), p.status.asStr(), p.tokens_spent, p.duration_ms },
        ) catch return NightlyEvolutionError.OutOfMemory;
    }
    return out;
}

// ============================================================================
// 6. NightlyEvolutionScheduler (Direct @agent/cron Integration + Strict RAII)
// ============================================================================

pub struct NightlyEvolutionScheduler {
    alloc: std.mem.Allocator,
    hub: CronSchedulerHub,
    config: NightlyEvolutionConfig,
    tenant_id_buf: OwnedStr,
    user_id_buf: OwnedStr,
    job_id_buf: OwnedStr,
    agent_id_buf: OwnedStr,
    cron_expr_buf: OwnedStr,
    cron_expr: CronExpr,
    registered: bool = false,
    callbacks: [NIGHTLY_PHASE_COUNT]NightlyPhaseCallback = [
        NightlyPhaseCallback {},
        NightlyPhaseCallback {},
        NightlyPhaseCallback {},
        NightlyPhaseCallback {},
        NightlyPhaseCallback {},
        NightlyPhaseCallback {},
        NightlyPhaseCallback {},
    ],
    default_callback: NightlyPhaseCallback = NightlyPhaseCallback {},
    completed_days: ManagedStringMap<u64>,
    history: ManagedVec<NightlyRunRecord>,
    history_head: usize = 0,
    history_count: usize = 0,
    next_run_seq: u64 = 1,
    pending_retry: bool = false,
    pending_scheduled_at_ms: i64 = 0,
    pending_jitter_ms: i64 = 0,
    deferred_until_ms: i64 = 0,
    total_runs: u64 = 0,
    total_deferred: u64 = 0,
    total_budget_stops: u64 = 0,
    total_idempotent_skips: u64 = 0,
    freed: bool = false,

    static fn init(
        alloc: std.mem.Allocator,
        cfg: NightlyEvolutionConfig,
    ): NightlyEvolutionError!NightlyEvolutionScheduler {
        cfg.validate()?;
        const parsed = parseCronExpr(cfg.cron_expr) catch return NightlyEvolutionError.InvalidCronExpr;

        let tenant_buf = OwnedStr.fromSlice(alloc, cfg.tenant_id) catch return NightlyEvolutionError.OutOfMemory;
        let user_buf = OwnedStr.fromSlice(alloc, cfg.user_id) catch return NightlyEvolutionError.OutOfMemory;
        let job_buf = OwnedStr.fromSlice(alloc, cfg.job_id) catch return NightlyEvolutionError.OutOfMemory;
        let agent_buf = OwnedStr.fromSlice(alloc, cfg.agent_id) catch return NightlyEvolutionError.OutOfMemory;
        let cron_buf = OwnedStr.fromSlice(alloc, cfg.cron_expr) catch return NightlyEvolutionError.OutOfMemory;
        let hub = CronSchedulerHub.init(alloc);
        let completed = ManagedStringMap<u64>.init(alloc);
        let hist = ManagedVec<NightlyRunRecord>.init(alloc);

        return NightlyEvolutionScheduler {
            alloc: alloc,
            hub: move hub,
            config: cfg,
            tenant_id_buf: move tenant_buf,
            user_id_buf: move user_buf,
            job_id_buf: move job_buf,
            agent_id_buf: move agent_buf,
            cron_expr_buf: move cron_buf,
            cron_expr: parsed,
            completed_days: move completed,
            history: move hist,
        };
    }

    fn tenantId(): []const u8 {
        return _.tenant_id_buf.asSlice();
    }

    fn userId(): []const u8 {
        return _.user_id_buf.asSlice();
    }

    fn jobId(): []const u8 {
        return _.job_id_buf.asSlice();
    }

    fn agentId(): []const u8 {
        return _.agent_id_buf.asSlice();
    }

    fn cronExprText(): []const u8 {
        return _.cron_expr_buf.asSlice();
    }

    /// Registers the nightly evolution job inside the embedded `@agent/cron`
    /// `CronSchedulerHub` with `CoalesceOne` misfire policy and deterministic jitter.
    /// Returns the first effective scheduled fire epoch in milliseconds.
    fn registerSchedule(*_, now_ms: i64): NightlyEvolutionError!i64 {
        if (_.registered) return NightlyEvolutionError.AlreadyRegistered;
        _.hub.registerCronJob(CronJobConfig {
            tenant_id: _.tenantId(),
            job_id: _.jobId(),
            agent_id: _.agentId(),
            cron_expr: _.cronExprText(),
            payload: "capdux-nightly-evolution",
            tz_offset_minutes: _.config.tz_offset_minutes,
            jitter_max_ms: _.config.jitter_max_ms,
            misfire_policy: .CoalesceOne,
            lease_ttl_ms: _.config.lease_ttl_ms,
            max_concurrent_runs: 1,
            now_ms: now_ms,
        }) catch return NightlyEvolutionError.SchedulerFailed;
        _.registered = true;
        return _.nextFireAtMs(now_ms);
    }

    /// Computes the next un-jittered base cron fire timestamp (ms) strictly after `after_ms`.
    fn nextBaseFireAtMs(after_ms: i64): NightlyEvolutionError!i64 {
        return nextCronFireEpochMs(_.cron_expr, after_ms, _.config.tz_offset_minutes) catch {
            return NightlyEvolutionError.InvalidCronExpr;
        };
    }

    /// Computes the deterministic anti-thundering-herd jitter (ms) for `scheduled_epoch_ms`.
    fn computeJitterForMs(scheduled_epoch_ms: i64): i64 {
        return computeDeterministicJitterMs(
            _.tenantId(),
            _.jobId(),
            scheduled_epoch_ms,
            _.config.jitter_max_ms,
        );
    }

    /// Computes the next effective fire timestamp (base cron fire + deterministic jitter).
    fn nextFireAtMs(after_ms: i64): NightlyEvolutionError!i64 {
        const base_ms = _.nextBaseFireAtMs(after_ms)?;
        const jitter = _.computeJitterForMs(base_ms);
        return base_ms + jitter;
    }

    /// Returns a live snapshot of the registered job inside `@agent/cron`.
    fn getJobSnapshot(out_alloc: std.mem.Allocator): NightlyEvolutionError!JobSnapshot {
        if (!_.registered) return NightlyEvolutionError.NotRegistered;
        return _.hub.getJobSnapshot(out_alloc, _.tenantId(), _.jobId()) catch {
            return NightlyEvolutionError.SchedulerFailed;
        };
    }

    fn setPhaseCallback(*_, phase: NightlyPhaseKind, cb: NightlyPhaseCallback) {
        _.callbacks[phase.index()] = cb;
    }

    fn setPhaseHandler(*_, phase: NightlyPhaseKind, handler: NightlyPhaseFn, user_tag: usize) {
        _.callbacks[phase.index()] = NightlyPhaseCallback.fromFn(handler, user_tag);
    }

    fn setDefaultHandler(*_, handler: NightlyPhaseFn, user_tag: usize) {
        _.default_callback = NightlyPhaseCallback.fromFn(handler, user_tag);
    }

    fn resolveCallback(phase: NightlyPhaseKind): NightlyPhaseCallback {
        const specific = _.callbacks[phase.index()];
        if (specific.isSet()) return specific;
        return _.default_callback;
    }

    /// Checks whether the calendar day (`YYYY-MM-DD`) has already completed a nightly run.
    fn hasCompletedDayKey(day_key: []const u8): bool {
        let key_str = formatIdempotencyKey(_.alloc, _.tenantId(), _.userId(), _.jobId(), day_key) catch {
            return false;
        };
        defer key_str.deinit();
        return _.completed_days.contains(key_str.asSlice());
    }

    fn hasCompletedDay(epoch_ms: i64): bool {
        let day_buf: [10]u8 = [ '0'; 10 ];
        const day_key = formatCalendarDayKey(epoch_ms, _.config.tz_offset_minutes, *day_buf);
        return _.hasCompletedDayKey(day_key);
    }

    /// Restores a previously completed calendar day lock (e.g., reloaded from disk on restart)
    /// so duplicate same-night runs are prevented across process restarts.
    fn markDayCompleted(*_, day_key: []const u8, run_seq: u64): NightlyEvolutionError!void {
        let key_str = formatIdempotencyKey(_.alloc, _.tenantId(), _.userId(), _.jobId(), day_key)?;
        defer key_str.deinit();
        _.completed_days.put(key_str.asSlice(), run_seq) catch return NightlyEvolutionError.OutOfMemory;
    }

    /// Exports all recorded idempotency keys as a JSON array for persistence across restarts.
    fn exportCompletedDaysJson(out_alloc: std.mem.Allocator): NightlyEvolutionError!OwnedStr {
        let out = OwnedStr.init(out_alloc);
        out.appendByte('[') catch return NightlyEvolutionError.OutOfMemory;
        let first = true;
        let slot: usize = 0;
        const cap = _.completed_days.slotCount();
        while (slot < cap) : (slot += 1) {
            if (_.completed_days.isOccupied(slot)) {
                if (!first) {
                    out.appendByte(',') catch return NightlyEvolutionError.OutOfMemory;
                }
                first = false;
                appendJsonEscaped(*out, _.completed_days.keyAt(slot))?;
            }
        }
        out.appendByte(']') catch return NightlyEvolutionError.OutOfMemory;
        return out;
    }

    fn pushHistory(*_, rec: NightlyRunRecord): NightlyEvolutionError!void {
        const cap = _.config.history_capacity;
        if (_.history.length() < cap) {
            _.history.push(rec) catch return NightlyEvolutionError.OutOfMemory;
            _.history_count = _.history.length();
            return;
        }
        _.history.items[_.history_head] = rec;
        _.history_head = (_.history_head + 1) % cap;
        _.history_count = cap;
    }

    fn historyLen(): usize {
        return _.history_count;
    }

    /// Returns the `chronological_idx`-th run record from oldest (`0`) to newest (`historyLen() - 1`).
    fn historyAt(chronological_idx: usize): NightlyRunRecord? {
        if (chronological_idx >= _.history_count) return null;
        if (_.history.length() < _.config.history_capacity) {
            return _.history.items[chronological_idx];
        }
        const phys = (_.history_head + chronological_idx) % _.config.history_capacity;
        return _.history.items[phys];
    }

    fn latestRun(): NightlyRunRecord? {
        if (_.history_count == 0) return null;
        return _.historyAt(_.history_count - 1);
    }

    fn isPhaseEnabled(phase: NightlyPhaseKind): bool {
        return switch (phase) {
            .IdleGate => true,
            .MemoryCompaction => _.config.enable_memory_compaction,
            .PrivTrackDistill => _.config.enable_priv_track,
            .PubTrackSanitizeEval => _.config.enable_pub_eval_track,
            .ParetoCommit => _.config.enable_pub_eval_track,
            .DecayGc => _.config.enable_decay_gc,
            .AuditSummary => true,
        };
    }

    fn buildReport(rec: NightlyRunRecord, idemp_slice: []const u8): NightlyEvolutionError!NightlyEvolutionReport {
        let key_owned = OwnedStr.fromSlice(_.alloc, idemp_slice) catch return NightlyEvolutionError.OutOfMemory;
        let json_buf = renderNightlyReportJson(
            _.alloc,
            rec,
            _.tenantId(),
            _.userId(),
            _.jobId(),
            idemp_slice,
            _.config.window_mode,
        )?;
        let md_buf = renderNightlyReportMarkdown(
            _.alloc,
            rec,
            _.tenantId(),
            _.userId(),
            _.jobId(),
            _.config.window_mode,
        )?;
        return NightlyEvolutionReport {
            record: rec,
            idempotency_key: move key_owned,
            summary_json: move json_buf,
            summary_markdown: move md_buf,
        };
    }

    fn makePhaseInput(
        phase: NightlyPhaseKind,
        day_key: []const u8,
        now_ms: i64,
        tokens_used: u64,
        elapsed_ms: i64,
    ): NightlyPhaseInput {
        const rem_tokens: u64 = if (_.config.max_token_budget > tokens_used) (_.config.max_token_budget - tokens_used) else 0;
        const rem_dur: i64 = if (_.config.max_duration_ms > elapsed_ms) (_.config.max_duration_ms - elapsed_ms) else 0;
        return NightlyPhaseInput {
            phase: phase,
            tenant_id: _.tenantId(),
            user_id: _.userId(),
            job_id: _.jobId(),
            day_key: day_key,
            now_ms: now_ms,
            hot_ttl_ms: _.config.hot_ttl_ms,
            remaining_tokens: rem_tokens,
            remaining_duration_ms: rem_dur,
            enable_priv_track: _.config.enable_priv_track,
            enable_pub_eval_track: _.config.enable_pub_eval_track,
        };
    }

    fn executePipelineInternal(
        *_,
        probe: NightlyHostProbe,
        scheduled_at_ms: i64,
        jitter_ms: i64,
    ): NightlyEvolutionError!NightlyEvolutionReport {
        const run_seq = _.next_run_seq;
        _.next_run_seq += 1;

        let day_buf: [10]u8 = [ '0'; 10 ];
        const day_key = formatCalendarDayKey(probe.now_ms, _.config.tz_offset_minutes, *day_buf);
        let rec = NightlyRunRecord {
            run_seq: run_seq,
            day_key_buf: day_buf,
            started_at_ms: probe.now_ms,
            finished_at_ms: probe.now_ms,
            scheduled_at_ms: scheduled_at_ms,
            jitter_ms: jitter_ms,
            phases: makeInitialPhaseResults(),
        };
        let idemp_key = formatIdempotencyKey(_.alloc, _.tenantId(), _.userId(), _.jobId(), day_key)?;
        defer idemp_key.deinit();

        // 1. Once-per-day idempotency guard
        if (_.completed_days.contains(idemp_key.asSlice())) {
            rec.outcome = .SkippedIdempotent;
            rec.defer_reason = .AlreadyRanToday;
            rec.idempotent_skipped = true;
            let pi: usize = 0;
            while (pi < NIGHTLY_PHASE_COUNT) : (pi += 1) {
                rec.phases[pi].status = .Skipped;
            }
            _.total_idempotent_skips += 1;
            _.pending_retry = false;
            _.pushHistory(rec)?;
            return _.buildReport(rec, idemp_key.asSlice());
        }

        // 2. Phase 0: Idle & Resource Guardrail Gate
        const gate = evaluateResourceGate(_.config, probe);
        if (gate.isDefer()) {
            rec.outcome = .Deferred;
            rec.deferred = true;
            rec.defer_reason = gate.deferReason();
            rec.retry_after_ms = gate.retryAfterMs();
            rec.phases[NightlyPhaseKind.IdleGate.index()].status = .Deferred;
            let pi: usize = 1;
            while (pi < NIGHTLY_PHASE_COUNT) : (pi += 1) {
                rec.phases[pi].status = .Skipped;
            }
            _.total_deferred += 1;
            _.pending_retry = true;
            _.pending_scheduled_at_ms = scheduled_at_ms;
            _.pending_jitter_ms = jitter_ms;
            _.deferred_until_ms = probe.now_ms + rec.retry_after_ms;
            _.pushHistory(rec)?;
            return _.buildReport(rec, idemp_key.asSlice());
        }

        // IdleGate passed — invoke optional IdleGate callback if registered
        let elapsed_ms: i64 = 0;
        let tokens_used: u64 = 0;
        const idle_cb = _.callbacks[NightlyPhaseKind.IdleGate.index()];
        if (idle_cb.isSet()) {
            const idle_out = idle_cb.invoke(_.makePhaseInput(.IdleGate, day_key, probe.now_ms, 0, 0));
            const step_dur: i64 = if (idle_out.duration_ms > 0) idle_out.duration_ms else 0;
            elapsed_ms += step_dur;
            tokens_used += idle_out.tokens_spent;
            rec.phases[0] = NightlyPhaseResult {
                phase: .IdleGate,
                status: idle_out.status,
                tokens_spent: idle_out.tokens_spent,
                duration_ms: step_dur,
            };
            if (idle_out.status == .Deferred) {
                rec.outcome = .Deferred;
                rec.deferred = true;
                rec.defer_reason = .NotIdle;
                rec.retry_after_ms = _.config.defer_retry_ms;
                rec.tokens_spent = tokens_used;
                rec.duration_ms = elapsed_ms;
                rec.finished_at_ms = probe.now_ms + elapsed_ms;
                let pi: usize = 1;
                while (pi < NIGHTLY_PHASE_COUNT) : (pi += 1) {
                    rec.phases[pi].status = .Skipped;
                }
                _.total_deferred += 1;
                _.pending_retry = true;
                _.pending_scheduled_at_ms = scheduled_at_ms;
                _.pending_jitter_ms = jitter_ms;
                _.deferred_until_ms = probe.now_ms + rec.retry_after_ms;
                _.pushHistory(rec)?;
                return _.buildReport(rec, idemp_key.asSlice());
            }
            if (idle_out.status == .Completed) {
                rec.completed_phases += 1;
            }
        } else {
            rec.phases[0].status = .Completed;
            rec.completed_phases += 1;
        }

        // 3. Work Phases 1..5 with Token/Duration Circuit Breaker
        const work_phases: [5]NightlyPhaseKind = [
            .MemoryCompaction,
            .PrivTrackDistill,
            .PubTrackSanitizeEval,
            .ParetoCommit,
            .DecayGc,
        ];
        let budget_tripped = false;
        let failed = false;

        let wi: usize = 0;
        while (wi < 5) : (wi += 1) {
            const pkind = work_phases[wi];
            const pidx = pkind.index();

            if (!_.isPhaseEnabled(pkind)) {
                rec.phases[pidx].status = .Skipped;
                continue;
            }

            if (failed) {
                rec.phases[pidx].status = .Skipped;
                continue;
            }

            // Check token & wall-time circuit breaker before entering next phase
            if (budget_tripped ||
                (_.config.max_token_budget > 0 && tokens_used >= _.config.max_token_budget) ||
                elapsed_ms >= _.config.max_duration_ms)
            {
                budget_tripped = true;
                rec.phases[pidx].status = .BudgetStopped;
                continue;
            }

            const cb = _.resolveCallback(pkind);
            const out = cb.invoke(_.makePhaseInput(pkind, day_key, probe.now_ms + elapsed_ms, tokens_used, elapsed_ms));

            const step_dur: i64 = if (out.duration_ms > 0) out.duration_ms else 0;
            elapsed_ms += step_dur;
            tokens_used += out.tokens_spent;

            rec.phases[pidx] = NightlyPhaseResult {
                phase: pkind,
                status: out.status,
                tokens_spent: out.tokens_spent,
                duration_ms: step_dur,
                items_compacted: out.items_compacted,
                priv_user_promotions: out.priv_user_promotions,
                priv_org_promotions: out.priv_org_promotions,
                pub_eval_candidates: out.pub_eval_candidates,
                pub_pareto_promoted: out.pub_pareto_promoted,
                items_decayed: out.items_decayed,
            };

            rec.items_compacted += out.items_compacted;
            rec.priv_user_promotions += out.priv_user_promotions;
            rec.priv_org_promotions += out.priv_org_promotions;
            rec.priv_promotions += out.priv_user_promotions + out.priv_org_promotions;
            rec.pub_evals += out.pub_eval_candidates;
            rec.pub_pareto_promoted += out.pub_pareto_promoted;
            rec.items_decayed += out.items_decayed;

            if (out.status == .Completed) {
                rec.completed_phases += 1;
            } else if (out.status == .BudgetStopped) {
                budget_tripped = true;
            } else if (out.status == .Failed) {
                failed = true;
            }

            // Re-evaluate circuit breaker immediately after phase completes
            if (!budget_tripped &&
                ((_.config.max_token_budget > 0 && tokens_used >= _.config.max_token_budget) ||
                    elapsed_ms >= _.config.max_duration_ms))
            {
                budget_tripped = true;
            }
        }

        // 4. Phase 6: AuditSummary (always runs as a lightweight checkpoint summary)
        const audit_idx = NightlyPhaseKind.AuditSummary.index();
        const audit_cb = _.callbacks[audit_idx];
        if (audit_cb.isSet()) {
            const audit_out = audit_cb.invoke(_.makePhaseInput(.AuditSummary, day_key, probe.now_ms + elapsed_ms, tokens_used, elapsed_ms));
            const step_dur: i64 = if (audit_out.duration_ms > 0) audit_out.duration_ms else 0;
            elapsed_ms += step_dur;
            tokens_used += audit_out.tokens_spent;
            rec.phases[audit_idx] = NightlyPhaseResult {
                phase: .AuditSummary,
                status: audit_out.status,
                tokens_spent: audit_out.tokens_spent,
                duration_ms: step_dur,
            };
            if (audit_out.status == .Completed) {
                rec.completed_phases += 1;
            }
        } else {
            rec.phases[audit_idx].status = .Completed;
            rec.completed_phases += 1;
        }

        rec.tokens_spent = tokens_used;
        rec.duration_ms = elapsed_ms;
        rec.finished_at_ms = probe.now_ms + elapsed_ms;
        rec.budget_stopped = budget_tripped;

        if (failed) {
            rec.outcome = .Failed;
        } else if (budget_tripped) {
            rec.outcome = .PartialBudgetStopped;
            _.total_budget_stops += 1;
        } else {
            rec.outcome = .Completed;
        }

        _.total_runs += 1;
        _.pending_retry = false;
        _.deferred_until_ms = 0;

        // Commit once-per-day idempotency lock for completed or budget-capped runs
        // so the same night never re-spends budget across restarts.
        if (!failed) {
            _.completed_days.put(idemp_key.asSlice(), run_seq) catch return NightlyEvolutionError.OutOfMemory;
        }

        _.pushHistory(rec)?;
        return _.buildReport(rec, idemp_key.asSlice());
    }

    /// Polls the embedded `@agent/cron` scheduler (and any matured deferred retry)
    /// at `probe.now_ms`. Returns `null` if no nightly window is currently due.
    fn pollAndRun(*_, probe: NightlyHostProbe): NightlyEvolutionError!(NightlyEvolutionReport?) {
        if (!_.registered) return NightlyEvolutionError.NotRegistered;

        // 1. Check matured deferred retry first (same-night retry once host goes idle/AC)
        if (_.pending_retry) {
            if (probe.now_ms < _.deferred_until_ms) {
                return null;
            }
            const sched_ms = _.pending_scheduled_at_ms;
            const jit_ms = _.pending_jitter_ms;
            const rep = _.executePipelineInternal(probe, sched_ms, jit_ms)?;
            return rep;
        }

        // 2. Poll due cron lease from `@agent/cron`'s CronSchedulerHub
        let batch = _.hub.pollTenantDueRuns(_.alloc, _.tenantId(), probe.now_ms, 1) catch {
            return NightlyEvolutionError.SchedulerFailed;
        };
        defer batch.deinit();

        if (batch.len() == 0) {
            return null;
        }

        const lease = batch.items[0];
        const rep = _.executePipelineInternal(probe, lease.scheduled_at_ms, lease.jitter_ms)?;
        _.hub.completeRun(
            lease.tenant_id,
            lease.run_id,
            lease.lease_token,
            probe.now_ms + rep.record.duration_ms,
        ) catch {};
        return rep;
    }

    /// Triggers an immediate nightly evolution evaluation (respecting idempotency,
    /// resource guardrails, and budget circuit breakers).
    fn triggerNow(*_, probe: NightlyHostProbe): NightlyEvolutionError!NightlyEvolutionReport {
        if (_.registered) {
            let lease = _.hub.triggerNow(_.alloc, _.tenantId(), _.jobId(), probe.now_ms) catch {
                return NightlyEvolutionError.SchedulerFailed;
            };
            defer lease.deinit();
            const rep = _.executePipelineInternal(probe, lease.scheduled_at_ms, lease.jitter_ms)?;
            _.hub.completeRun(
                lease.tenant_id,
                lease.run_id,
                lease.lease_token,
                probe.now_ms + rep.record.duration_ms,
            ) catch {};
            return rep;
        }
        return _.executePipelineInternal(probe, probe.now_ms, 0);
    }

    /// Renders a structured JSON digest summarizing scheduler stats and the run history ring.
    fn renderDigestJson(out_alloc: std.mem.Allocator): NightlyEvolutionError!OwnedStr {
        let out = OwnedStr.init(out_alloc);
        out.appendSlice("{\"job\":") catch return NightlyEvolutionError.OutOfMemory;
        appendJsonEscaped(*out, _.jobId())?;
        out.appendSlice(",\"tenant_id\":") catch return NightlyEvolutionError.OutOfMemory;
        appendJsonEscaped(*out, _.tenantId())?;
        out.appendSlice(",\"user_id\":") catch return NightlyEvolutionError.OutOfMemory;
        appendJsonEscaped(*out, _.userId())?;
        out.appendSlice(",\"cron_expr\":") catch return NightlyEvolutionError.OutOfMemory;
        appendJsonEscaped(*out, _.cronExprText())?;
        out.appendSlice(",\"window_mode\":") catch return NightlyEvolutionError.OutOfMemory;
        appendJsonEscaped(*out, _.config.window_mode.asStr())?;
        out.appendFmt(
            ",\"registered\":{},\"total_runs\":{d},\"total_deferred\":{d},\"total_budget_stops\":{d},\"total_idempotent_skips\":{d},\"completed_days_count\":{d},\"history_capacity\":{d},\"history_len\":{d},\"runs\":[",
            .{
                _.registered,
                _.total_runs,
                _.total_deferred,
                _.total_budget_stops,
                _.total_idempotent_skips,
                _.completed_days.count(),
                _.config.history_capacity,
                _.history_count,
            },
        ) catch return NightlyEvolutionError.OutOfMemory;

        let i: usize = 0;
        while (i < _.history_count) : (i += 1) {
            if (i > 0) {
                out.appendByte(',') catch return NightlyEvolutionError.OutOfMemory;
            }
            if (rec := _.historyAt(i)) {
                out.appendFmt(
                    "{{\"run_seq\":{d},\"day_key\":\"{s}\",\"outcome\":\"{s}\",\"tokens_spent\":{d},\"duration_ms\":{d},\"items_compacted\":{d},\"priv_promotions\":{d},\"pub_evals\":{d},\"items_decayed\":{d},\"deferred\":{},\"budget_stopped\":{}}}",
                    .{
                        rec.run_seq,
                        rec.dayKey(),
                        rec.outcome.asStr(),
                        rec.tokens_spent,
                        rec.duration_ms,
                        rec.items_compacted,
                        rec.priv_promotions,
                        rec.pub_evals,
                        rec.items_decayed,
                        rec.deferred,
                        rec.budget_stopped,
                    },
                ) catch return NightlyEvolutionError.OutOfMemory;
            }
        }

        out.appendSlice("]}") catch return NightlyEvolutionError.OutOfMemory;
        return out;
    }

    /// Renders a human-readable Markdown digest across the scheduler's history ring buffer.
    fn renderDigestMarkdown(out_alloc: std.mem.Allocator): NightlyEvolutionError!OwnedStr {
        let out = OwnedStr.init(out_alloc);
        out.appendFmt(
            "# Nightly Evolution Scheduler Digest\n" ++
                "- **Job**: `{s}` | **Cron**: `{s}` | **Mode**: `{s}`\n" ++
                "- **Scope**: tenant=`{s}`, user=`{s}`\n" ++
                "- **Totals**: runs={d}, deferred={d}, budget_stops={d}, idempotent_skips={d}, locked_days={d}\n\n" ++
                "| Run | Day | Outcome | Tokens | Compacted | Priv | PubEval | Decayed |\n" ++
                "| ---: | :--- | :--- | ---: | ---: | ---: | ---: | ---: |\n",
            .{
                _.jobId(),
                _.cronExprText(),
                _.config.window_mode.asStr(),
                _.tenantId(),
                _.userId(),
                _.total_runs,
                _.total_deferred,
                _.total_budget_stops,
                _.total_idempotent_skips,
                _.completed_days.count(),
            },
        ) catch return NightlyEvolutionError.OutOfMemory;

        let i: usize = 0;
        while (i < _.history_count) : (i += 1) {
            if (rec := _.historyAt(i)) {
                out.appendFmt(
                    "| #{d} | `{s}` | `{s}` | {d} | {d} | {d} | {d} | {d} |\n",
                    .{
                        rec.run_seq,
                        rec.dayKey(),
                        rec.outcome.asStr(),
                        rec.tokens_spent,
                        rec.items_compacted,
                        rec.priv_promotions,
                        rec.pub_evals,
                        rec.items_decayed,
                    },
                ) catch return NightlyEvolutionError.OutOfMemory;
            }
        }
        return out;
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.freed) return;
        _.freed = true;
        _.hub.deinit();
        _.completed_days.deinit();
        _.history.deinit();
        _.tenant_id_buf.deinit();
        _.user_id_buf.deinit();
        _.job_id_buf.deinit();
        _.agent_id_buf.deinit();
        _.cron_expr_buf.deinit();
    }
}
