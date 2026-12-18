// @cap/agent-cron-scheduler — Pure-CP, zero-FFI multi-tenant AI Agent proactive
// heartbeat, 5-field POSIX Cron wakeup & anti-thundering-herd scheduling engine.
//
// Architecture:
//   1. Pure-CP Gregorian Calendar & 5-Field POSIX Cron Engine (`DateTimeParts`,
//      `CronExpr`, `parseCronExpr`, `nextCronFireEpochSec`, `nextCronFireEpochMs`):
//      - Howard Hinnant O(1) civil calendar arithmetic with exact leap-year,
//        month-length, day-of-week (0/7 = Sunday), and fixed timezone offset
//        (`tz_offset_minutes`) support.
//      - Full 5-field POSIX Cron syntax (`*`, `*/step`, `a-b`, `a-b/step`, `a,b,c`,
//        `a/step`) plus standard macros (`@hourly`, `@daily`, `@midnight`,
//        `@weekly`, `@monthly`, `@yearly`, `@annually`).
//      - Field-jumping search advancing up to 8 years (accurately handling Feb 29
//        leap-year schedules and century boundaries).
//   2. Deterministic Anti-Thundering-Herd Jitter (`computeDeterministicJitterMs`):
//      - Computes FNV-1a64 + SplitMix64 avalanche hash over
//        `(tenant_id, job_id, scheduled_epoch_ms)` into `[0, jitter_max_ms]`.
//      - Smoothly spreads thousands of tenants scheduled at identical top-of-hour
//        crons (e.g. `0 9 * * *`) to eliminate LLM API and CPU spikes.
//   3. Multi-Tenant Job Scheduler (`CronSchedulerHub`):
//      - Supports `Cron`, `Interval` (proactive heartbeat), and `OneShot` (delayed
//        reminder) jobs with per-tenant job capacity and concurrency slot limits.
//      - Lifecycle control: `registerCronJob`, `registerIntervalJob`,
//        `registerOneShotJob`, `pauseJob`, `resumeJob`, `deleteJob`, `triggerNow`.
//   4. Misfire Policies, Lease Re-entrancy Guard, Retry & DLQ Circuit Breaker
//      (`pollDueRuns`, `pollTenantDueRuns`, `completeRun`, `failRun`, `renewLease`,
//      `reclaimExpiredLeases`, `listDeadLetters`, `replayDeadLetter`,
//      `purgeDeadLetter`):
//      - Three misfire compensation policies: `Skip`, `CoalesceOne`, `FireAll`
//        (bounded by `max_misfire_burst` and `misfire_grace_ms`).
//      - Exclusive lease tokens prevent duplicate concurrent execution and stale
//        worker acks (`LeaseMismatch` / `LeaseExpired`); expired leases are
//        automatically reclaimed.
//      - Exponential backoff retries; exhausted retries transition to DLQ and
//        consecutive failures exceeding `circuit_breaker_threshold` trip
//        `JobStatus.CircuitOpen`.
//   5. RFC 8878 Zstd ("CRN1") Schedule Table Archive & Cold Restore
//      (`exportArchive`, `exportTenantArchive`, `importArchive`,
//      `inspectArchiveHeader`):
//      - 36-byte dual FNV-1a64 self-verifying `"CRN1"` frame compressed via
//        `cap:pack`.
//      - Single-bit tamper detection (`ChecksumMismatch`) and atomic staged
//        restore preserving jobs, next fire times, active leases, and DLQ.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const CRN_MAGIC: []const u8 = "CRN1";
pub const CRN_VERSION: u8 = 1;
pub const CRN_HEADER_SIZE: usize = 36;
pub const CRN_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_TENANTS: usize = 4_096;
pub const DEFAULT_MAX_JOBS_PER_TENANT: usize = 4_096;
pub const DEFAULT_TENANT_MAX_CONCURRENCY: u32 = 64;
pub const DEFAULT_JOB_MAX_CONCURRENCY: u32 = 1;
pub const DEFAULT_LEASE_TTL_MS: i64 = 60_000;
pub const DEFAULT_MISFIRE_GRACE_MS: i64 = 60_000;
pub const DEFAULT_MAX_MISFIRE_BURST: u32 = 16;
pub const DEFAULT_MAX_RETRIES: u32 = 3;
pub const DEFAULT_BASE_BACKOFF_MS: i64 = 1_000;
pub const DEFAULT_MAX_BACKOFF_MS: i64 = 60_000;
pub const DEFAULT_CIRCUIT_BREAKER_THRESHOLD: u32 = 3;
pub const DEFAULT_MAX_DLQ_PER_TENANT: usize = 4_096;
pub const MIN_TZ_OFFSET_MINUTES: i32 = -720;
pub const MAX_TZ_OFFSET_MINUTES: i32 = 840;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;
const MAX_CRON_SEARCH_YEARS: i32 = 8;
const MAX_MISFIRE_SCAN_STEPS: usize = 10_000;

pub err CronSchedulerError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyJobId,
    EmptyAgentId,
    EmptyCronExpr,
    EmptyRunId,
    EmptyDeadLetterId,
    InvalidCronExpr,
    InvalidCronField,
    InvalidCronRange,
    InvalidCronStep,
    CronNoMatch,
    InvalidInterval,
    InvalidFireAt,
    InvalidTimezoneOffset,
    InvalidLeaseTtl,
    InvalidConcurrencyLimit,
    TenantNotFound,
    TenantCapacityExceeded,
    JobAlreadyExists,
    JobNotFound,
    JobCapacityExceeded,
    JobAlreadyCompleted,
    JobCircuitOpen,
    JobNotActive,
    RunNotFound,
    LeaseMismatch,
    LeaseExpired,
    TenantConcurrencyExceeded,
    JobConcurrencyExceeded,
    DeadLetterNotFound,
    DlqCapacityExceeded,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
}

// ============================================================================
// 1. Public Enums, Configurations & Data Contracts
// ============================================================================

pub enum ScheduleKind {
    Cron,
    Interval,
    OneShot,

    pub fn toU8(): u8 {
        return switch (_) {
            .Cron => 0,
            .Interval => 1,
            .OneShot => 2,
        };
    }

    pub static fn fromU8(v: u8): ScheduleKind! {
        return switch (v) {
            0 => .Cron,
            1 => .Interval,
            2 => .OneShot,
            else => CronSchedulerError.InvalidArchive,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Cron => "cron",
            .Interval => "interval",
            .OneShot => "one_shot",
        };
    }
}

pub enum MisfirePolicy {
    Skip,
    CoalesceOne,
    FireAll,

    pub fn toU8(): u8 {
        return switch (_) {
            .Skip => 0,
            .CoalesceOne => 1,
            .FireAll => 2,
        };
    }

    pub static fn fromU8(v: u8): MisfirePolicy! {
        return switch (v) {
            0 => .Skip,
            1 => .CoalesceOne,
            2 => .FireAll,
            else => CronSchedulerError.InvalidArchive,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Skip => "skip",
            .CoalesceOne => "coalesce_one",
            .FireAll => "fire_all",
        };
    }
}

pub enum JobStatus {
    Active,
    Paused,
    CircuitOpen,
    Completed,

    pub fn toU8(): u8 {
        return switch (_) {
            .Active => 0,
            .Paused => 1,
            .CircuitOpen => 2,
            .Completed => 3,
        };
    }

    pub static fn fromU8(v: u8): JobStatus! {
        return switch (v) {
            0 => .Active,
            1 => .Paused,
            2 => .CircuitOpen,
            3 => .Completed,
            else => CronSchedulerError.InvalidArchive,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Active => "active",
            .Paused => "paused",
            .CircuitOpen => "circuit_open",
            .Completed => "completed",
        };
    }
}

pub enum DeadLetterReason {
    RetriesExhausted,
    LeaseTimeoutExhausted,
    CircuitBreakerTripped,

    pub fn toU8(): u8 {
        return switch (_) {
            .RetriesExhausted => 0,
            .LeaseTimeoutExhausted => 1,
            .CircuitBreakerTripped => 2,
        };
    }

    pub static fn fromU8(v: u8): DeadLetterReason! {
        return switch (v) {
            0 => .RetriesExhausted,
            1 => .LeaseTimeoutExhausted,
            2 => .CircuitBreakerTripped,
            else => CronSchedulerError.InvalidArchive,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .RetriesExhausted => "retries_exhausted",
            .LeaseTimeoutExhausted => "lease_timeout_exhausted",
            .CircuitBreakerTripped => "circuit_breaker_tripped",
        };
    }
}

pub struct CronSchedulerConfig {
    pub max_tenants: usize = DEFAULT_MAX_TENANTS,
    pub max_jobs_per_tenant: usize = DEFAULT_MAX_JOBS_PER_TENANT,
    pub default_tenant_max_concurrency: u32 = DEFAULT_TENANT_MAX_CONCURRENCY,
    pub default_lease_ttl_ms: i64 = DEFAULT_LEASE_TTL_MS,
    pub default_misfire_grace_ms: i64 = DEFAULT_MISFIRE_GRACE_MS,
    pub default_max_misfire_burst: u32 = DEFAULT_MAX_MISFIRE_BURST,
    pub default_max_retries: u32 = DEFAULT_MAX_RETRIES,
    pub default_base_backoff_ms: i64 = DEFAULT_BASE_BACKOFF_MS,
    pub default_max_backoff_ms: i64 = DEFAULT_MAX_BACKOFF_MS,
    pub default_circuit_breaker_threshold: u32 = DEFAULT_CIRCUIT_BREAKER_THRESHOLD,
    pub max_dlq_per_tenant: usize = DEFAULT_MAX_DLQ_PER_TENANT,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_tenants == 0 || _.max_jobs_per_tenant == 0) {
            return CronSchedulerError.InvalidConfig;
        }
        if (_.default_tenant_max_concurrency == 0) {
            return CronSchedulerError.InvalidConfig;
        }
        if (_.default_lease_ttl_ms <= 0 || _.default_misfire_grace_ms < 0) {
            return CronSchedulerError.InvalidConfig;
        }
        if (_.default_max_misfire_burst == 0) {
            return CronSchedulerError.InvalidConfig;
        }
        if (_.default_base_backoff_ms <= 0 || _.default_max_backoff_ms < _.default_base_backoff_ms) {
            return CronSchedulerError.InvalidConfig;
        }
        if (_.default_circuit_breaker_threshold == 0) {
            return CronSchedulerError.InvalidConfig;
        }
        if (_.max_dlq_per_tenant == 0 || _.max_archive_bytes < CRN_HEADER_SIZE) {
            return CronSchedulerError.InvalidConfig;
        }
        if (_.zstd_level < 1 || _.zstd_level > 22) {
            return CronSchedulerError.InvalidZstdLevel;
        }
    }
}

pub struct CronJobConfig {
    pub tenant_id: []const u8,
    pub job_id: []const u8,
    pub agent_id: []const u8,
    pub cron_expr: []const u8,
    pub payload: []const u8 = "",
    pub tz_offset_minutes: i32 = 0,
    pub jitter_max_ms: u32 = 0,
    pub misfire_policy: MisfirePolicy = .CoalesceOne,
    pub misfire_grace_ms: i64 = -1,
    pub max_misfire_burst: u32 = 0,
    pub lease_ttl_ms: i64 = 0,
    pub max_retries: i32 = -1,
    pub base_backoff_ms: i64 = 0,
    pub max_backoff_ms: i64 = 0,
    pub max_concurrent_runs: u32 = DEFAULT_JOB_MAX_CONCURRENCY,
    pub circuit_breaker_threshold: u32 = 0,
    pub now_ms: i64,
}

pub struct IntervalJobConfig {
    pub tenant_id: []const u8,
    pub job_id: []const u8,
    pub agent_id: []const u8,
    pub interval_ms: i64,
    pub payload: []const u8 = "",
    pub start_at_ms: i64 = 0,
    pub jitter_max_ms: u32 = 0,
    pub misfire_policy: MisfirePolicy = .CoalesceOne,
    pub misfire_grace_ms: i64 = -1,
    pub max_misfire_burst: u32 = 0,
    pub lease_ttl_ms: i64 = 0,
    pub max_retries: i32 = -1,
    pub base_backoff_ms: i64 = 0,
    pub max_backoff_ms: i64 = 0,
    pub max_concurrent_runs: u32 = DEFAULT_JOB_MAX_CONCURRENCY,
    pub circuit_breaker_threshold: u32 = 0,
    pub now_ms: i64,
}

pub struct OneShotJobConfig {
    pub tenant_id: []const u8,
    pub job_id: []const u8,
    pub agent_id: []const u8,
    pub fire_at_ms: i64,
    pub payload: []const u8 = "",
    pub jitter_max_ms: u32 = 0,
    pub misfire_policy: MisfirePolicy = .CoalesceOne,
    pub misfire_grace_ms: i64 = -1,
    pub lease_ttl_ms: i64 = 0,
    pub max_retries: i32 = -1,
    pub base_backoff_ms: i64 = 0,
    pub max_backoff_ms: i64 = 0,
    pub now_ms: i64,
}

pub struct DateTimeParts {
    pub year: i32,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
    pub dow: u8, // 0 = Sunday .. 6 = Saturday
}

pub struct CronExpr {
    pub minute_mask: u64,
    pub hour_mask: u32,
    pub dom_mask: u32,
    pub month_mask: u16,
    pub dow_mask: u8,
    pub dom_is_wildcard: bool,
    pub dow_is_wildcard: bool,

    pub fn matchesMinute(minute: u8): bool {
        if (minute >= 60) return false;
        return (_.minute_mask & (@as(u64, 1) << @intCast(minute))) != 0;
    }

    pub fn matchesHour(hour: u8): bool {
        if (hour >= 24) return false;
        return (_.hour_mask & (@as(u32, 1) << @intCast(hour))) != 0;
    }

    pub fn matchesDom(day: u8): bool {
        if (day < 1 || day > 31) return false;
        return (_.dom_mask & (@as(u32, 1) << @intCast(day))) != 0;
    }

    pub fn matchesMonth(month: u8): bool {
        if (month < 1 || month > 12) return false;
        return (_.month_mask & (@as(u16, 1) << @intCast(month))) != 0;
    }

    pub fn matchesDow(dow: u8): bool {
        const d: u8 = if (dow == 7) 0 else dow;
        if (d >= 7) return false;
        return (_.dow_mask & (@as(u8, 1) << @intCast(d))) != 0;
    }

    /// Standard Vixie/POSIX day matching: when both DOM and DOW are restricted,
    /// a calendar day matches if EITHER matches; otherwise both must match.
    pub fn matchesDay(day: u8, dow: u8): bool {
        const dom_ok = _.matchesDom(day);
        const dow_ok = _.matchesDow(dow);
        if (!_.dom_is_wildcard && !_.dow_is_wildcard) {
            return dom_ok || dow_ok;
        }
        return dom_ok && dow_ok;
    }

    pub fn matchesDateTime(dt: DateTimeParts): bool {
        if (!_.matchesMonth(dt.month)) return false;
        if (!_.matchesDay(dt.day, dt.dow)) return false;
        if (!_.matchesHour(dt.hour)) return false;
        return _.matchesMinute(dt.minute);
    }

    pub fn nextFireEpochSec(after_epoch_sec: i64, tz_offset_minutes: i32): i64! {
        return nextCronFireEpochSec(_, after_epoch_sec, tz_offset_minutes);
    }

    pub fn nextFireEpochMs(after_epoch_ms: i64, tz_offset_minutes: i32): i64! {
        return nextCronFireEpochMs(_, after_epoch_ms, tz_offset_minutes);
    }
}

pub struct DueRunLease {
    pub alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub job_id: []u8,
    pub agent_id: []u8,
    pub run_id: []u8,
    pub payload: []u8,
    pub lease_token: u64,
    pub scheduled_at_ms: i64,
    pub jitter_ms: i64,
    pub effective_fire_at_ms: i64,
    pub leased_at_ms: i64,
    pub lease_expires_at_ms: i64,
    pub attempt: u32,
    pub is_misfire_catchup: bool,
    pub is_manual_trigger: bool,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        _.alloc.free(_.tenant_id);
        _.alloc.free(_.job_id);
        _.alloc.free(_.agent_id);
        _.alloc.free(_.run_id);
        _.alloc.free(_.payload);
    }
}

pub struct DueRunBatch {
    pub alloc: std.mem.Allocator,
    pub items: []DueRunLease,
    freed: bool = false,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        _.alloc.free(_.items);
    }

    ~init() {
        _.deinit();
    }
}

pub struct JobSnapshot {
    pub alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub job_id: []u8,
    pub agent_id: []u8,
    pub cron_expr_text: []u8,
    pub payload: []u8,
    pub schedule_kind: ScheduleKind,
    pub status: JobStatus,
    pub misfire_policy: MisfirePolicy,
    pub tz_offset_minutes: i32,
    pub jitter_max_ms: u32,
    pub interval_ms: i64,
    pub next_scheduled_ms: i64,
    pub next_jitter_ms: i64,
    pub next_fire_at_ms: i64,
    pub retry_at_ms: i64,
    pub retry_attempt: u32,
    pub active_run_count: u32,
    pub consecutive_failures: u32,
    pub total_runs: u64,
    pub total_successes: u64,
    pub total_failures: u64,
    pub total_misfires_skipped: u64,
    pub pending_misfire_count: usize,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        _.alloc.free(_.tenant_id);
        _.alloc.free(_.job_id);
        _.alloc.free(_.agent_id);
        _.alloc.free(_.cron_expr_text);
        _.alloc.free(_.payload);
    }

    ~init() {
        _.deinit();
    }
}

pub struct DeadLetterItem {
    pub alloc: std.mem.Allocator,
    pub dlq_id: []u8,
    pub tenant_id: []u8,
    pub job_id: []u8,
    pub agent_id: []u8,
    pub last_run_id: []u8,
    pub payload: []u8,
    pub last_error: []u8,
    pub reason: DeadLetterReason,
    pub scheduled_at_ms: i64,
    pub failed_at_ms: i64,
    pub attempts: u32,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        _.alloc.free(_.dlq_id);
        _.alloc.free(_.tenant_id);
        _.alloc.free(_.job_id);
        _.alloc.free(_.agent_id);
        _.alloc.free(_.last_run_id);
        _.alloc.free(_.payload);
        _.alloc.free(_.last_error);
    }
}

pub struct DeadLetterList {
    pub alloc: std.mem.Allocator,
    pub items: []DeadLetterItem,
    freed: bool = false,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        _.alloc.free(_.items);
    }

    ~init() {
        _.deinit();
    }
}

pub struct TenantStats {
    pub job_count: usize,
    pub active_job_count: usize,
    pub paused_job_count: usize,
    pub circuit_open_job_count: usize,
    pub completed_job_count: usize,
    pub active_lease_count: usize,
    pub max_concurrency: u32,
    pub dlq_count: usize,
    pub total_runs: u64,
    pub total_successes: u64,
    pub total_failures: u64,
    pub total_misfires_skipped: u64,
}

pub struct HubStats {
    pub tenant_count: usize,
    pub job_count: usize,
    pub active_lease_count: usize,
    pub dlq_count: usize,
    pub total_runs: u64,
    pub total_successes: u64,
    pub total_failures: u64,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub tenant_count: u16,
    pub job_count: u16,
    pub raw_fnv1a64: u64,
    pub compressed_fnv1a64: u64,
}

pub struct RestoreReport {
    pub tenants_restored: usize,
    pub jobs_restored: usize,
    pub active_leases_restored: usize,
    pub dlq_restored: usize,
    pub raw_bytes: usize,
    pub compressed_bytes: usize,
}

// ============================================================================
// 2. Pure-CP Calendar & 5-Field POSIX Cron Parser / Engine
// ============================================================================

struct CivilDate {
    year: i32,
    month: u8,
    day: u8,
}

pub fn isLeapYear(year: i32): bool {
    if (@mod(year, 4) != 0) return false;
    if (@mod(year, 100) != 0) return true;
    return @mod(year, 400) == 0;
}

pub fn daysInMonth(year: i32, month: u8): u8 {
    return switch (month) {
        1, 3, 5, 7, 8, 10, 12 => 31,
        4, 6, 9, 11 => 30,
        2 => if (isLeapYear(year)) 29 else 28,
        else => 0,
    };
}

/// Howard Hinnant's O(1) Gregorian civil-date to days since 1970-01-01.
pub fn daysFromCivil(year: i32, month: u8, day: u8): i64 {
    let y: i64 = year as i64;
    const m: i64 = month as i64;
    const d: i64 = day as i64;
    if (m <= 2) {
        y -= 1;
    }
    const era: i64 = @divFloor(y, 400);
    const yoe: i64 = y - era * 400; // [0, 399]
    const mp: i64 = if (m > 2) m - 3 else m + 9; // [0, 11]
    const doy: i64 = @divFloor(153 * mp + 2, 5) + d - 1; // [0, 365]
    const doe: i64 = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy; // [0, 146096]
    return era * 146097 + doe - 719468;
}

/// Howard Hinnant's O(1) days since 1970-01-01 to Gregorian civil date.
fn civilFromDays(days_since_epoch: i64): CivilDate {
    const z: i64 = days_since_epoch + 719468;
    const era: i64 = @divFloor(z, 146097);
    const doe: i64 = z - era * 146097; // [0, 146096]
    const yoe: i64 = @divFloor(
        doe - @divFloor(doe, 1460) + @divFloor(doe, 36524) - @divFloor(doe, 146096),
        365,
    ); // [0, 399]
    const y: i64 = yoe + era * 400;
    const doy: i64 = doe - (365 * yoe + @divFloor(yoe, 4) - @divFloor(yoe, 100)); // [0, 365]
    const mp: i64 = @divFloor(5 * doy + 2, 153); // [0, 11]
    const d: i64 = doy - @divFloor(153 * mp + 2, 5) + 1; // [1, 31]
    const m: i64 = if (mp < 10) mp + 3 else mp - 9; // [1, 12]
    const final_y: i64 = if (m <= 2) y + 1 else y;
    return CivilDate {
        year: @intCast(final_y),
        month: @intCast(m),
        day: @intCast(d),
    };
}

/// 1970-01-01 was Thursday (4). Returns 0=Sunday .. 6=Saturday.
pub fn dayOfWeekFromDays(days_since_epoch: i64): u8 {
    return @intCast(@mod(days_since_epoch + 4, 7));
}

pub fn epochSecToDateTime(epoch_sec: i64, tz_offset_minutes: i32): DateTimeParts {
    const local_sec: i64 = epoch_sec + (tz_offset_minutes as i64) * 60;
    const days: i64 = @divFloor(local_sec, 86_400);
    const sec_of_day: i64 = local_sec - days * 86_400;
    const civ = civilFromDays(days);
    const hour: u8 = @intCast(@divFloor(sec_of_day, 3600));
    const rem: i64 = sec_of_day - (hour as i64) * 3600;
    const minute: u8 = @intCast(@divFloor(rem, 60));
    const second: u8 = @intCast(rem - (minute as i64) * 60);
    return DateTimeParts {
        year: civ.year,
        month: civ.month,
        day: civ.day,
        hour: hour,
        minute: minute,
        second: second,
        dow: dayOfWeekFromDays(days),
    };
}

pub fn dateTimeToEpochSec(
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    tz_offset_minutes: i32,
): i64 {
    const days = daysFromCivil(year, month, day);
    const local_sec: i64 = days * 86_400 +
        (hour as i64) * 3600 +
        (minute as i64) * 60 +
        (second as i64);
    return local_sec - (tz_offset_minutes as i64) * 60;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn parseUintStrict(s: []const u8): u32! {
    if (s.len == 0 || s.len > 6) return CronSchedulerError.InvalidCronField;
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' || c > '9') return CronSchedulerError.InvalidCronField;
        acc = acc * 10 + ((c - '0') as u32);
        i += 1;
    }
    return acc;
}

struct ParsedField {
    mask: u64,
    is_wildcard: bool,
}

fn parseCronField(
    field: []const u8,
    min_val: u32,
    max_val: u32,
    allow_sunday_7: bool,
): ParsedField! {
    if (field.len == 0) return CronSchedulerError.InvalidCronField;

    let mask: u64 = 0;
    let is_wild = false;
    let pos: usize = 0;
    let seg_count: usize = 0;

    while (pos <= field.len) {
        let comma: usize = pos;
        while (comma < field.len && field[comma] != ',') {
            comma += 1;
        }
        const seg = field[pos..comma];
        if (seg.len == 0) return CronSchedulerError.InvalidCronField;
        seg_count += 1;

        // Check for optional /step
        let slash_idx: usize = seg.len;
        let slash_count: usize = 0;
        let si: usize = 0;
        while (si < seg.len) {
            if (seg[si] == '/') {
                if (slash_count == 0) slash_idx = si;
                slash_count += 1;
            }
            si += 1;
        }
        if (slash_count > 1) return CronSchedulerError.InvalidCronStep;

        const base = seg[0..slash_idx];
        let step: u32 = 1;
        let has_step = false;
        if (slash_count == 1) {
            has_step = true;
            const step_str = seg[slash_idx + 1 ..];
            step = parseUintStrict(step_str) catch {
                return CronSchedulerError.InvalidCronStep;
            };
            if (step == 0 || step > (max_val - min_val + 1)) {
                return CronSchedulerError.InvalidCronStep;
            }
        }

        if (base.len == 0) return CronSchedulerError.InvalidCronField;

        let range_start: u32 = 0;
        let range_end: u32 = 0;

        if (base.len == 1 && base[0] == '*') {
            range_start = min_val;
            range_end = if (allow_sunday_7) 6 else max_val;
            if (!has_step && seg_count == 1 && comma == field.len) {
                is_wild = true;
            }
        } else {
            // Check for optional a-b range
            let dash_idx: usize = base.len;
            let dash_count: usize = 0;
            let di: usize = 0;
            while (di < base.len) {
                if (base[di] == '-') {
                    if (dash_count == 0) dash_idx = di;
                    dash_count += 1;
                }
                di += 1;
            }
            if (dash_count > 1) return CronSchedulerError.InvalidCronRange;

            if (dash_count == 1) {
                const a_str = base[0..dash_idx];
                const b_str = base[dash_idx + 1 ..];
                range_start = parseUintStrict(a_str) catch {
                    return CronSchedulerError.InvalidCronRange;
                };
                range_end = parseUintStrict(b_str) catch {
                    return CronSchedulerError.InvalidCronRange;
                };
                if (range_start < min_val || range_end > max_val || range_start > range_end) {
                    return CronSchedulerError.InvalidCronRange;
                }
            } else {
                const single = parseUintStrict(base)?;
                if (single < min_val || single > max_val) {
                    return CronSchedulerError.InvalidCronRange;
                }
                range_start = single;
                range_end = if (has_step) (if (allow_sunday_7) 6 else max_val) else single;
                if (range_start > range_end) {
                    if (allow_sunday_7 && single == 7 && has_step) {
                        range_start = 0;
                        range_end = 6;
                    } else {
                        return CronSchedulerError.InvalidCronRange;
                    }
                }
            }
        }

        let v: u32 = range_start;
        while (v <= range_end) {
            const bit: u32 = if (allow_sunday_7 && v == 7) 0 else v;
            mask |= (@as(u64, 1) << @intCast(bit));
            v += step;
        }

        if (comma == field.len) break;
        pos = comma + 1;
        if (pos == field.len) {
            // Trailing comma like "1,2," is invalid
            return CronSchedulerError.InvalidCronField;
        }
    }

    if (mask == 0) return CronSchedulerError.InvalidCronField;
    return ParsedField {
        mask: mask,
        is_wildcard: is_wild,
    };
}

/// Parses a standard 5-field POSIX Cron expression or preset macro
/// (`@hourly`, `@daily`, `@midnight`, `@weekly`, `@monthly`, `@yearly`, `@annually`).
pub fn parseCronExpr(raw_expr: []const u8): CronExpr! {
    const trimmed = trimAscii(raw_expr);
    if (trimmed.len == 0) return CronSchedulerError.EmptyCronExpr;

    // Resolve preset macros
    let effective = trimmed;
    if (trimmed[0] == '@') {
        if (std.mem.eql(u8, trimmed, "@hourly")) {
            effective = "0 * * * *";
        } else if (std.mem.eql(u8, trimmed, "@daily") || std.mem.eql(u8, trimmed, "@midnight")) {
            effective = "0 0 * * *";
        } else if (std.mem.eql(u8, trimmed, "@weekly")) {
            effective = "0 0 * * 0";
        } else if (std.mem.eql(u8, trimmed, "@monthly")) {
            effective = "0 0 1 * *";
        } else if (std.mem.eql(u8, trimmed, "@yearly") || std.mem.eql(u8, trimmed, "@annually")) {
            effective = "0 0 1 1 *";
        } else {
            return CronSchedulerError.InvalidCronExpr;
        }
    }

    // Split into exactly 5 whitespace-separated fields
    let fields: [5][]const u8 = [ "", "", "", "", "" ];
    let fcount: usize = 0;
    let i: usize = 0;
    while (i < effective.len) {
        while (i < effective.len && isAsciiSpace(effective[i])) {
            i += 1;
        }
        if (i >= effective.len) break;
        const start = i;
        while (i < effective.len && !isAsciiSpace(effective[i])) {
            i += 1;
        }
        if (fcount >= 5) return CronSchedulerError.InvalidCronExpr;
        fields[fcount] = effective[start..i];
        fcount += 1;
    }
    if (fcount != 5) return CronSchedulerError.InvalidCronExpr;

    const min_f = parseCronField(fields[0], 0, 59, false)?;
    const hour_f = parseCronField(fields[1], 0, 23, false)?;
    const dom_f = parseCronField(fields[2], 1, 31, false)?;
    const mon_f = parseCronField(fields[3], 1, 12, false)?;
    const dow_f = parseCronField(fields[4], 0, 7, true)?;

    return CronExpr {
        minute_mask: min_f.mask,
        hour_mask: @intCast(hour_f.mask),
        dom_mask: @intCast(dom_f.mask),
        month_mask: @intCast(mon_f.mask),
        dow_mask: @intCast(dow_f.mask),
        dom_is_wildcard: dom_f.is_wildcard,
        dow_is_wildcard: dow_f.is_wildcard,
    };
}

fn findNextBitU64(mask: u64, start_bit: u8, max_inclusive: u8): u8? {
    let v: u8 = start_bit;
    while (v <= max_inclusive) {
        if ((mask & (@as(u64, 1) << @intCast(v))) != 0) return v;
        v += 1;
    }
    return null;
}

/// Computes the next UTC epoch second strictly after `after_epoch_sec` that matches
/// `expr` in the fixed timezone offset `tz_offset_minutes` (UTC + offset).
pub fn nextCronFireEpochSec(
    expr: CronExpr,
    after_epoch_sec: i64,
    tz_offset_minutes: i32,
): i64! {
    if (tz_offset_minutes < MIN_TZ_OFFSET_MINUTES || tz_offset_minutes > MAX_TZ_OFFSET_MINUTES) {
        return CronSchedulerError.InvalidTimezoneOffset;
    }

    const tz_sec: i64 = (tz_offset_minutes as i64) * 60;
    const local_after: i64 = after_epoch_sec + tz_sec;
    // Advance to the next whole minute strictly after `after_epoch_sec`
    const next_min_local: i64 = (@divFloor(local_after, 60) + 1) * 60;

    let dt = epochSecToDateTime(next_min_local - tz_sec, tz_offset_minutes);
    const max_year: i32 = dt.year + MAX_CRON_SEARCH_YEARS;

    let year: i32 = dt.year;
    let month: u8 = dt.month;
    let day: u8 = dt.day;
    let hour: u8 = dt.hour;
    let minute: u8 = dt.minute;

    while (year <= max_year) {
        // 1. Match month
        if (next_m := findNextBitU64(expr.month_mask as u64, month, 12)) {
            if (next_m != month) {
                month = next_m;
                day = 1;
                hour = 0;
                minute = 0;
            }
        } else {
            year += 1;
            month = 1;
            day = 1;
            hour = 0;
            minute = 0;
            continue;
        }

        // 2. Match day (checking DOM/DOW semantics and actual month length)
        const dim = daysInMonth(year, month);
        if (day > dim) {
            month += 1;
            if (month > 12) {
                year += 1;
                month = 1;
            }
            day = 1;
            hour = 0;
            minute = 0;
            continue;
        }

        let found_day = false;
        let cur_day: u8 = day;
        while (cur_day <= dim) {
            const dow = dayOfWeekFromDays(daysFromCivil(year, month, cur_day));
            if (expr.matchesDay(cur_day, dow)) {
                if (cur_day != day) {
                    day = cur_day;
                    hour = 0;
                    minute = 0;
                }
                found_day = true;
                break;
            }
            cur_day += 1;
        }
        if (!found_day) {
            month += 1;
            if (month > 12) {
                year += 1;
                month = 1;
            }
            day = 1;
            hour = 0;
            minute = 0;
            continue;
        }

        // 3. Match hour
        if (next_h := findNextBitU64(expr.hour_mask as u64, hour, 23)) {
            if (next_h != hour) {
                hour = next_h;
                minute = 0;
            }
        } else {
            day += 1;
            hour = 0;
            minute = 0;
            continue;
        }

        // 4. Match minute
        if (next_min := findNextBitU64(expr.minute_mask, minute, 59)) {
            minute = next_min;
            return dateTimeToEpochSec(year, month, day, hour, minute, 0, tz_offset_minutes);
        } else {
            hour += 1;
            minute = 0;
            if (hour >= 24) {
                day += 1;
                hour = 0;
            }
            continue;
        }
    }

    return CronSchedulerError.CronNoMatch;
}

pub fn nextCronFireEpochMs(
    expr: CronExpr,
    after_epoch_ms: i64,
    tz_offset_minutes: i32,
): i64! {
    const after_sec = @divFloor(after_epoch_ms, 1000);
    const next_sec = nextCronFireEpochSec(expr, after_sec, tz_offset_minutes)?;
    return next_sec * 1000;
}

// ============================================================================
// 3. Deterministic Anti-Thundering-Herd Jitter & Hashing Helpers
// ============================================================================

fn fnv1a64Update(seed: u64, data: []const u8): u64 {
    let h = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h *%= FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64(data: []const u8): u64 {
    return fnv1a64Update(FNV_OFFSET_BASIS, data);
}

fn splitmix64Mix(x_in: u64): u64 {
    let z = x_in;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

/// Deterministically computes an anti-thundering-herd jitter offset in `[0, jitter_max_ms]`
/// from `(tenant_id, job_id, scheduled_epoch_ms)` using FNV-1a64 + SplitMix64 mixing.
pub fn computeDeterministicJitterMs(
    tenant_id: []const u8,
    job_id: []const u8,
    scheduled_epoch_ms: i64,
    jitter_max_ms: u32,
): i64 {
    if (jitter_max_ms == 0) return 0;

    let h = FNV_OFFSET_BASIS;
    h = fnv1a64Update(h, tenant_id);
    const sep: [1]u8 = [ 0x1f ];
    h = fnv1a64Update(h, &sep);
    h = fnv1a64Update(h, job_id);
    h = fnv1a64Update(h, &sep);

    let epoch_buf: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(i64, &epoch_buf, scheduled_epoch_ms, .little);
    h = fnv1a64Update(h, &epoch_buf);

    const mixed = splitmix64Mix(h);
    const span: u64 = (jitter_max_ms as u64) + 1;
    return @intCast(mixed % span);
}

fn computeRetryBackoffMs(base_ms: i64, max_ms: i64, attempt: u32): i64 {
    // attempt 1 -> base_ms, attempt 2 -> base_ms * 2, attempt 3 -> base_ms * 4, ...
    const shift: u6 = if (attempt <= 1) 0 else if (attempt - 1 > 30) 30 else @intCast(attempt - 1);
    const mult: i64 = @as(i64, 1) << shift;
    const raw = base_ms *| mult;
    if (raw > max_ms || raw < base_ms) return max_ms;
    return raw;
}

// ============================================================================
// 4. Internal State Structures & Binary Archive Serialization Helpers
// ============================================================================

struct ScheduledJob {
    job_id: []u8,
    agent_id: []u8,
    cron_expr_text: []u8,
    payload: []u8,
    schedule_kind: ScheduleKind,
    cron_expr: CronExpr,
    interval_ms: i64,
    one_shot_fire_at_ms: i64,
    tz_offset_minutes: i32,
    jitter_max_ms: u32,
    misfire_policy: MisfirePolicy,
    misfire_grace_ms: i64,
    max_misfire_burst: u32,
    lease_ttl_ms: i64,
    max_retries: u32,
    base_backoff_ms: i64,
    max_backoff_ms: i64,
    max_concurrent_runs: u32,
    circuit_breaker_threshold: u32,
    status: JobStatus,
    next_scheduled_ms: i64,
    next_jitter_ms: i64,
    next_fire_at_ms: i64,
    retry_at_ms: i64,
    retry_attempt: u32,
    retry_scheduled_ms: i64,
    pending_misfires: std.ArrayListUnmanaged(i64),
    consecutive_failures: u32,
    total_runs: u64,
    total_successes: u64,
    total_failures: u64,
    total_misfires_skipped: u64,
    last_run_at_ms: i64,
    last_success_at_ms: i64,
    last_failure_at_ms: i64,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.job_id);
        alloc.free(_.agent_id);
        alloc.free(_.cron_expr_text);
        alloc.free(_.payload);
        _.pending_misfires.deinit(alloc);
    }

    fn computeNextNominalAfter(after_ms: i64): i64! {
        return switch (_.schedule_kind) {
            .Cron => nextCronFireEpochMs(_.cron_expr, after_ms, _.tz_offset_minutes),
            .Interval => after_ms + _.interval_ms,
            .OneShot => 0,
        };
    }

    fn setNextSchedule(*_, tenant_id: []const u8, nominal_ms: i64) {
        _.next_scheduled_ms = nominal_ms;
        if (nominal_ms == 0) {
            _.next_jitter_ms = 0;
            _.next_fire_at_ms = 0;
            return;
        }
        _.next_jitter_ms = computeDeterministicJitterMs(
            tenant_id,
            _.job_id,
            nominal_ms,
            _.jitter_max_ms,
        );
        _.next_fire_at_ms = nominal_ms + _.next_jitter_ms;
    }
}

struct ActiveLease {
    run_id: []u8,
    job_id: []u8,
    agent_id: []u8,
    payload: []u8,
    lease_token: u64,
    scheduled_at_ms: i64,
    jitter_ms: i64,
    effective_fire_at_ms: i64,
    leased_at_ms: i64,
    lease_expires_at_ms: i64,
    attempt: u32,
    is_misfire_catchup: bool,
    is_manual_trigger: bool,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.run_id);
        alloc.free(_.job_id);
        alloc.free(_.agent_id);
        alloc.free(_.payload);
    }
}

struct DeadLetterEntry {
    dlq_id: []u8,
    job_id: []u8,
    agent_id: []u8,
    last_run_id: []u8,
    payload: []u8,
    last_error: []u8,
    reason: DeadLetterReason,
    scheduled_at_ms: i64,
    failed_at_ms: i64,
    attempts: u32,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.dlq_id);
        alloc.free(_.job_id);
        alloc.free(_.agent_id);
        alloc.free(_.last_run_id);
        alloc.free(_.payload);
        alloc.free(_.last_error);
    }
}

struct TenantSchedulerState {
    tenant_id: []u8,
    max_concurrency: u32,
    run_seq: u64,
    dlq_seq: u64,
    lease_token_seq: u64,
    jobs: std.ArrayListUnmanaged(ScheduledJob),
    active_leases: std.ArrayListUnmanaged(ActiveLease),
    dlq: std.ArrayListUnmanaged(DeadLetterEntry),

    static fn init(alloc: std.mem.Allocator, tenant_id: []const u8, max_concurrency: u32): TenantSchedulerState! {
        const owned_tid = alloc.dupe(u8, tenant_id) catch {
            return CronSchedulerError.OutOfMemory;
        };
        return TenantSchedulerState {
            tenant_id: owned_tid,
            max_concurrency: max_concurrency,
            run_seq: 0,
            dlq_seq: 0,
            lease_token_seq: 0,
            jobs: .empty,
            active_leases: .empty,
            dlq: .empty,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.jobs.items.len) {
            _.jobs.items[i].deinit(alloc);
            i += 1;
        }
        _.jobs.deinit(alloc);

        i = 0;
        while (i < _.active_leases.items.len) {
            _.active_leases.items[i].deinit(alloc);
            i += 1;
        }
        _.active_leases.deinit(alloc);

        i = 0;
        while (i < _.dlq.items.len) {
            _.dlq.items[i].deinit(alloc);
            i += 1;
        }
        _.dlq.deinit(alloc);

        alloc.free(_.tenant_id);
    }

    fn findJobIndex(job_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.jobs.items.len) {
            if (std.mem.eql(u8, _.jobs.items[i].job_id, job_id)) return i;
            i += 1;
        }
        return null;
    }

    fn countActiveLeasesForJob(job_id: []const u8): u32 {
        let cnt: u32 = 0;
        let i: usize = 0;
        while (i < _.active_leases.items.len) {
            if (std.mem.eql(u8, _.active_leases.items[i].job_id, job_id)) {
                cnt += 1;
            }
            i += 1;
        }
        return cnt;
    }

    fn findLeaseIndex(run_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.active_leases.items.len) {
            if (std.mem.eql(u8, _.active_leases.items[i].run_id, run_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findDlqIndex(dlq_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.dlq.items.len) {
            if (std.mem.eql(u8, _.dlq.items[i].dlq_id, dlq_id)) return i;
            i += 1;
        }
        return null;
    }
}

// Binary serialization helpers for `"CRN1"` archive

fn writeU8(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): void! {
    buf.append(alloc, v) catch {
        return CronSchedulerError.OutOfMemory;
    };
}

fn writeU16LE(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u16): void! {
    let tmp: [2]u8 = std.mem.zeroes([2]u8);
    std.mem.writeInt(u16, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch {
        return CronSchedulerError.OutOfMemory;
    };
}

fn writeU32LE(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch {
        return CronSchedulerError.OutOfMemory;
    };
}

fn writeI32LE(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i32): void! {
    let tmp: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(i32, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch {
        return CronSchedulerError.OutOfMemory;
    };
}

fn writeU64LE(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(u64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch {
        return CronSchedulerError.OutOfMemory;
    };
}

fn writeI64LE(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    let tmp: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(i64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch {
        return CronSchedulerError.OutOfMemory;
    };
}

fn writeStr(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    if (s.len > std.math.maxInt(u32)) return CronSchedulerError.InvalidArchive;
    writeU32LE(buf, alloc, @intCast(s.len))?;
    if (s.len > 0) {
        buf.appendSlice(alloc, s) catch {
            return CronSchedulerError.OutOfMemory;
        };
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn ensure(n: usize): void! {
        if (n > _.data.len || _.pos > _.data.len - n) {
            return CronSchedulerError.InvalidArchive;
        }
    }

    fn readU8(*_): u8! {
        _.ensure(1)?;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16LE(*_): u16! {
        _.ensure(2)?;
        const v = std.mem.readInt(u16, _.data[_.pos..][0..2], .little);
        _.pos += 2;
        return v;
    }

    fn readU32LE(*_): u32! {
        _.ensure(4)?;
        const v = std.mem.readInt(u32, _.data[_.pos..][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readI32LE(*_): i32! {
        _.ensure(4)?;
        const v = std.mem.readInt(i32, _.data[_.pos..][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64LE(*_): u64! {
        _.ensure(8)?;
        const v = std.mem.readInt(u64, _.data[_.pos..][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64LE(*_): i64! {
        _.ensure(8)?;
        const v = std.mem.readInt(i64, _.data[_.pos..][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readStrOwned(*_, alloc: std.mem.Allocator): []u8! {
        const len = (_.readU32LE()?) as usize;
        _.ensure(len)?;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return alloc.dupe(u8, slice) catch {
            return CronSchedulerError.OutOfMemory;
        };
    }
}

/// Inspects and validates a `"CRN1"` archive header and compressed payload checksum
/// without decompressing the body.
pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < CRN_HEADER_SIZE) return CronSchedulerError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], CRN_MAGIC)) return CronSchedulerError.InvalidArchive;

    const version = archive[4];
    if (version != CRN_VERSION) return CronSchedulerError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & CRN_FLAG_ZSTD) == 0) return CronSchedulerError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const comp_size = std.mem.readInt(u32, archive[12..16], .little);
    const tenant_count = std.mem.readInt(u16, archive[16..18], .little);
    const job_count = std.mem.readInt(u16, archive[18..20], .little);
    const raw_hash = std.mem.readInt(u64, archive[20..28], .little);
    const comp_hash = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != CRN_HEADER_SIZE + (comp_size as usize)) {
        return CronSchedulerError.InvalidArchive;
    }

    const comp_payload = archive[CRN_HEADER_SIZE..];
    if (fnv1a64(comp_payload) != comp_hash) {
        return CronSchedulerError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: comp_size,
        tenant_count: tenant_count,
        job_count: job_count,
        raw_fnv1a64: raw_hash,
        compressed_fnv1a64: comp_hash,
    };
}

// ============================================================================
// 5. Multi-Tenant Proactive Heartbeat & Cron Scheduler Hub
// ============================================================================

pub struct CronSchedulerHub {
    alloc: std.mem.Allocator,
    config: CronSchedulerConfig,
    tenants: std.ArrayListUnmanaged(TenantSchedulerState),
    freed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): CronSchedulerHub {
        return CronSchedulerHub {
            alloc: alloc,
            config: CronSchedulerConfig {},
            tenants: .empty,
            freed: false,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: CronSchedulerConfig): CronSchedulerHub! {
        config.validate()?;
        return CronSchedulerHub {
            alloc: alloc,
            config: config,
            tenants: .empty,
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit(_.alloc);
    }

    ~init() {
        _.deinit();
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) return i;
            i += 1;
        }
        return null;
    }

    fn getOrCreateTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return CronSchedulerError.TenantCapacityExceeded;
        }
        let st = TenantSchedulerState.init(_.alloc, tenant_id, _.config.default_tenant_max_concurrency)?;
        errdefer st.deinit(_.alloc);
        _.tenants.append(_.alloc, st) catch {
            return CronSchedulerError.OutOfMemory;
        };
        return _.tenants.items.len - 1;
    }

    /// Configures a per-tenant concurrent execution slot limit.
    pub fn setTenantConcurrencyLimit(*_, tenant_id: []const u8, max_concurrency: u32): void! {
        if (max_concurrency == 0) return CronSchedulerError.InvalidConcurrencyLimit;
        const t_idx = _.getOrCreateTenantIndex(tenant_id)?;
        _.tenants.items[t_idx].max_concurrency = max_concurrency;
    }

    // ------------------------------------------------------------------------
    // Job Registration & Lifecycle Management
    // ------------------------------------------------------------------------

    pub fn registerCronJob(*_, cfg: CronJobConfig): void! {
        if (cfg.tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (cfg.job_id.len == 0) return CronSchedulerError.EmptyJobId;
        if (cfg.agent_id.len == 0) return CronSchedulerError.EmptyAgentId;
        if (cfg.cron_expr.len == 0) return CronSchedulerError.EmptyCronExpr;
        if (cfg.tz_offset_minutes < MIN_TZ_OFFSET_MINUTES || cfg.tz_offset_minutes > MAX_TZ_OFFSET_MINUTES) {
            return CronSchedulerError.InvalidTimezoneOffset;
        }
        if (cfg.max_concurrent_runs == 0) return CronSchedulerError.InvalidConcurrencyLimit;

        const lease_ttl = if (cfg.lease_ttl_ms > 0) cfg.lease_ttl_ms else _.config.default_lease_ttl_ms;
        if (lease_ttl <= 0) return CronSchedulerError.InvalidLeaseTtl;

        const expr = parseCronExpr(cfg.cron_expr)?;
        const first_nominal = nextCronFireEpochMs(expr, cfg.now_ms, cfg.tz_offset_minutes)?;

        const t_idx = _.getOrCreateTenantIndex(cfg.tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        if (tenant.findJobIndex(cfg.job_id) != null) {
            return CronSchedulerError.JobAlreadyExists;
        }
        if (tenant.jobs.items.len >= _.config.max_jobs_per_tenant) {
            return CronSchedulerError.JobCapacityExceeded;
        }

        const owned_jid = _.alloc.dupe(u8, cfg.job_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_jid);
        const owned_aid = _.alloc.dupe(u8, cfg.agent_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_aid);
        const owned_expr = _.alloc.dupe(u8, trimAscii(cfg.cron_expr)) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_expr);
        const owned_payload = _.alloc.dupe(u8, cfg.payload) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_payload);

        const grace = if (cfg.misfire_grace_ms >= 0) cfg.misfire_grace_ms else _.config.default_misfire_grace_ms;
        const burst = if (cfg.max_misfire_burst > 0) cfg.max_misfire_burst else _.config.default_max_misfire_burst;
        const retries: u32 = if (cfg.max_retries >= 0) @intCast(cfg.max_retries) else _.config.default_max_retries;
        const base_bo = if (cfg.base_backoff_ms > 0) cfg.base_backoff_ms else _.config.default_base_backoff_ms;
        const max_bo = if (cfg.max_backoff_ms >= base_bo) cfg.max_backoff_ms else (if (_.config.default_max_backoff_ms >= base_bo) _.config.default_max_backoff_ms else base_bo);
        const cb_thr = if (cfg.circuit_breaker_threshold > 0) cfg.circuit_breaker_threshold else _.config.default_circuit_breaker_threshold;

        let job = ScheduledJob {
            job_id: owned_jid,
            agent_id: owned_aid,
            cron_expr_text: owned_expr,
            payload: owned_payload,
            schedule_kind: .Cron,
            cron_expr: expr,
            interval_ms: 0,
            one_shot_fire_at_ms: 0,
            tz_offset_minutes: cfg.tz_offset_minutes,
            jitter_max_ms: cfg.jitter_max_ms,
            misfire_policy: cfg.misfire_policy,
            misfire_grace_ms: grace,
            max_misfire_burst: burst,
            lease_ttl_ms: lease_ttl,
            max_retries: retries,
            base_backoff_ms: base_bo,
            max_backoff_ms: max_bo,
            max_concurrent_runs: cfg.max_concurrent_runs,
            circuit_breaker_threshold: cb_thr,
            status: .Active,
            next_scheduled_ms: 0,
            next_jitter_ms: 0,
            next_fire_at_ms: 0,
            retry_at_ms: 0,
            retry_attempt: 0,
            retry_scheduled_ms: 0,
            pending_misfires: .empty,
            consecutive_failures: 0,
            total_runs: 0,
            total_successes: 0,
            total_failures: 0,
            total_misfires_skipped: 0,
            last_run_at_ms: 0,
            last_success_at_ms: 0,
            last_failure_at_ms: 0,
            created_at_ms: cfg.now_ms,
            updated_at_ms: cfg.now_ms,
        };
        job.setNextSchedule(tenant.tenant_id, first_nominal);

        tenant.jobs.append(_.alloc, job) catch {
            return CronSchedulerError.OutOfMemory;
        };
    }

    pub fn registerIntervalJob(*_, cfg: IntervalJobConfig): void! {
        if (cfg.tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (cfg.job_id.len == 0) return CronSchedulerError.EmptyJobId;
        if (cfg.agent_id.len == 0) return CronSchedulerError.EmptyAgentId;
        if (cfg.interval_ms <= 0) return CronSchedulerError.InvalidInterval;
        if (cfg.max_concurrent_runs == 0) return CronSchedulerError.InvalidConcurrencyLimit;

        const lease_ttl = if (cfg.lease_ttl_ms > 0) cfg.lease_ttl_ms else _.config.default_lease_ttl_ms;
        if (lease_ttl <= 0) return CronSchedulerError.InvalidLeaseTtl;

        const t_idx = _.getOrCreateTenantIndex(cfg.tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        if (tenant.findJobIndex(cfg.job_id) != null) {
            return CronSchedulerError.JobAlreadyExists;
        }
        if (tenant.jobs.items.len >= _.config.max_jobs_per_tenant) {
            return CronSchedulerError.JobCapacityExceeded;
        }

        const owned_jid = _.alloc.dupe(u8, cfg.job_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_jid);
        const owned_aid = _.alloc.dupe(u8, cfg.agent_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_aid);
        const owned_expr = _.alloc.dupe(u8, "") catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_expr);
        const owned_payload = _.alloc.dupe(u8, cfg.payload) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_payload);

        const first_nominal = if (cfg.start_at_ms > 0) cfg.start_at_ms else cfg.now_ms + cfg.interval_ms;
        const grace = if (cfg.misfire_grace_ms >= 0) cfg.misfire_grace_ms else _.config.default_misfire_grace_ms;
        const burst = if (cfg.max_misfire_burst > 0) cfg.max_misfire_burst else _.config.default_max_misfire_burst;
        const retries: u32 = if (cfg.max_retries >= 0) @intCast(cfg.max_retries) else _.config.default_max_retries;
        const base_bo = if (cfg.base_backoff_ms > 0) cfg.base_backoff_ms else _.config.default_base_backoff_ms;
        const max_bo = if (cfg.max_backoff_ms >= base_bo) cfg.max_backoff_ms else (if (_.config.default_max_backoff_ms >= base_bo) _.config.default_max_backoff_ms else base_bo);
        const cb_thr = if (cfg.circuit_breaker_threshold > 0) cfg.circuit_breaker_threshold else _.config.default_circuit_breaker_threshold;

        let job = ScheduledJob {
            job_id: owned_jid,
            agent_id: owned_aid,
            cron_expr_text: owned_expr,
            payload: owned_payload,
            schedule_kind: .Interval,
            cron_expr: CronExpr {
                minute_mask: 0,
                hour_mask: 0,
                dom_mask: 0,
                month_mask: 0,
                dow_mask: 0,
                dom_is_wildcard: true,
                dow_is_wildcard: true,
            },
            interval_ms: cfg.interval_ms,
            one_shot_fire_at_ms: 0,
            tz_offset_minutes: 0,
            jitter_max_ms: cfg.jitter_max_ms,
            misfire_policy: cfg.misfire_policy,
            misfire_grace_ms: grace,
            max_misfire_burst: burst,
            lease_ttl_ms: lease_ttl,
            max_retries: retries,
            base_backoff_ms: base_bo,
            max_backoff_ms: max_bo,
            max_concurrent_runs: cfg.max_concurrent_runs,
            circuit_breaker_threshold: cb_thr,
            status: .Active,
            next_scheduled_ms: 0,
            next_jitter_ms: 0,
            next_fire_at_ms: 0,
            retry_at_ms: 0,
            retry_attempt: 0,
            retry_scheduled_ms: 0,
            pending_misfires: .empty,
            consecutive_failures: 0,
            total_runs: 0,
            total_successes: 0,
            total_failures: 0,
            total_misfires_skipped: 0,
            last_run_at_ms: 0,
            last_success_at_ms: 0,
            last_failure_at_ms: 0,
            created_at_ms: cfg.now_ms,
            updated_at_ms: cfg.now_ms,
        };
        job.setNextSchedule(tenant.tenant_id, first_nominal);

        tenant.jobs.append(_.alloc, job) catch {
            return CronSchedulerError.OutOfMemory;
        };
    }

    pub fn registerOneShotJob(*_, cfg: OneShotJobConfig): void! {
        if (cfg.tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (cfg.job_id.len == 0) return CronSchedulerError.EmptyJobId;
        if (cfg.agent_id.len == 0) return CronSchedulerError.EmptyAgentId;
        if (cfg.fire_at_ms <= 0) return CronSchedulerError.InvalidFireAt;

        const lease_ttl = if (cfg.lease_ttl_ms > 0) cfg.lease_ttl_ms else _.config.default_lease_ttl_ms;
        if (lease_ttl <= 0) return CronSchedulerError.InvalidLeaseTtl;

        const t_idx = _.getOrCreateTenantIndex(cfg.tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        if (tenant.findJobIndex(cfg.job_id) != null) {
            return CronSchedulerError.JobAlreadyExists;
        }
        if (tenant.jobs.items.len >= _.config.max_jobs_per_tenant) {
            return CronSchedulerError.JobCapacityExceeded;
        }

        const owned_jid = _.alloc.dupe(u8, cfg.job_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_jid);
        const owned_aid = _.alloc.dupe(u8, cfg.agent_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_aid);
        const owned_expr = _.alloc.dupe(u8, "") catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_expr);
        const owned_payload = _.alloc.dupe(u8, cfg.payload) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(owned_payload);

        const grace = if (cfg.misfire_grace_ms >= 0) cfg.misfire_grace_ms else _.config.default_misfire_grace_ms;
        const retries: u32 = if (cfg.max_retries >= 0) @intCast(cfg.max_retries) else _.config.default_max_retries;
        const base_bo = if (cfg.base_backoff_ms > 0) cfg.base_backoff_ms else _.config.default_base_backoff_ms;
        const max_bo = if (cfg.max_backoff_ms >= base_bo) cfg.max_backoff_ms else (if (_.config.default_max_backoff_ms >= base_bo) _.config.default_max_backoff_ms else base_bo);

        let job = ScheduledJob {
            job_id: owned_jid,
            agent_id: owned_aid,
            cron_expr_text: owned_expr,
            payload: owned_payload,
            schedule_kind: .OneShot,
            cron_expr: CronExpr {
                minute_mask: 0,
                hour_mask: 0,
                dom_mask: 0,
                month_mask: 0,
                dow_mask: 0,
                dom_is_wildcard: true,
                dow_is_wildcard: true,
            },
            interval_ms: 0,
            one_shot_fire_at_ms: cfg.fire_at_ms,
            tz_offset_minutes: 0,
            jitter_max_ms: cfg.jitter_max_ms,
            misfire_policy: cfg.misfire_policy,
            misfire_grace_ms: grace,
            max_misfire_burst: 1,
            lease_ttl_ms: lease_ttl,
            max_retries: retries,
            base_backoff_ms: base_bo,
            max_backoff_ms: max_bo,
            max_concurrent_runs: 1,
            circuit_breaker_threshold: 1,
            status: .Active,
            next_scheduled_ms: 0,
            next_jitter_ms: 0,
            next_fire_at_ms: 0,
            retry_at_ms: 0,
            retry_attempt: 0,
            retry_scheduled_ms: 0,
            pending_misfires: .empty,
            consecutive_failures: 0,
            total_runs: 0,
            total_successes: 0,
            total_failures: 0,
            total_misfires_skipped: 0,
            last_run_at_ms: 0,
            last_success_at_ms: 0,
            last_failure_at_ms: 0,
            created_at_ms: cfg.now_ms,
            updated_at_ms: cfg.now_ms,
        };
        job.setNextSchedule(tenant.tenant_id, cfg.fire_at_ms);

        tenant.jobs.append(_.alloc, job) catch {
            return CronSchedulerError.OutOfMemory;
        };
    }

    pub fn pauseJob(*_, tenant_id: []const u8, job_id: []const u8, now_ms: i64): void! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (job_id.len == 0) return CronSchedulerError.EmptyJobId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const j_idx = tenant.findJobIndex(job_id) orelse return CronSchedulerError.JobNotFound;
        let job = &tenant.jobs.items[j_idx];
        if (job.status == .Completed) return CronSchedulerError.JobAlreadyCompleted;
        job.status = .Paused;
        job.updated_at_ms = now_ms;
    }

    /// Resumes a `Paused` or `CircuitOpen` job, clearing consecutive failure counters
    /// and advancing the next fire time from `now_ms`.
    pub fn resumeJob(*_, tenant_id: []const u8, job_id: []const u8, now_ms: i64): void! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (job_id.len == 0) return CronSchedulerError.EmptyJobId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const j_idx = tenant.findJobIndex(job_id) orelse return CronSchedulerError.JobNotFound;
        let job = &tenant.jobs.items[j_idx];
        if (job.status == .Completed) return CronSchedulerError.JobAlreadyCompleted;

        job.status = .Active;
        job.consecutive_failures = 0;
        job.retry_at_ms = 0;
        job.retry_attempt = 0;
        job.pending_misfires.clearRetainingCapacity();

        if (job.schedule_kind == .Cron) {
            const next_nom = nextCronFireEpochMs(job.cron_expr, now_ms, job.tz_offset_minutes)?;
            job.setNextSchedule(tenant.tenant_id, next_nom);
        } else if (job.schedule_kind == .Interval) {
            job.setNextSchedule(tenant.tenant_id, now_ms + job.interval_ms);
        } else {
            if (job.next_scheduled_ms == 0) {
                job.setNextSchedule(tenant.tenant_id, job.one_shot_fire_at_ms);
            }
        }
        job.updated_at_ms = now_ms;
    }

    pub fn deleteJob(*_, tenant_id: []const u8, job_id: []const u8): void! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (job_id.len == 0) return CronSchedulerError.EmptyJobId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const j_idx = tenant.findJobIndex(job_id) orelse return CronSchedulerError.JobNotFound;

        // Remove any active leases belonging to this job
        let li: usize = 0;
        while (li < tenant.active_leases.items.len) {
            if (std.mem.eql(u8, tenant.active_leases.items[li].job_id, job_id)) {
                tenant.active_leases.items[li].deinit(_.alloc);
                * = tenant.active_leases.swapRemove(li);
            } else {
                li += 1;
            }
        }

        tenant.jobs.items[j_idx].deinit(_.alloc);
        * = tenant.jobs.swapRemove(j_idx);
    }

    // ------------------------------------------------------------------------
    // Lease Creation, Polling, Misfire Compensation & Manual Trigger
    // ------------------------------------------------------------------------

    fn createLeaseForJob(
        *_,
        out_alloc: std.mem.Allocator,
        tenant: *TenantSchedulerState,
        job: *ScheduledJob,
        scheduled_at_ms: i64,
        jitter_ms: i64,
        now_ms: i64,
        attempt: u32,
        is_misfire_catchup: bool,
        is_manual_trigger: bool,
    ): DueRunLease! {
        if (tenant.active_leases.items.len >= (tenant.max_concurrency as usize)) {
            return CronSchedulerError.TenantConcurrencyExceeded;
        }
        if (tenant.countActiveLeasesForJob(job.job_id) >= job.max_concurrent_runs) {
            return CronSchedulerError.JobConcurrencyExceeded;
        }

        tenant.run_seq += 1;
        tenant.lease_token_seq += 1;

        const run_id_internal = std.fmt.allocPrint(_.alloc, "run-{d}", .{tenant.run_seq}) catch {
            return CronSchedulerError.OutOfMemory;
        };
        errdefer _.alloc.free(run_id_internal);

        const jid_internal = _.alloc.dupe(u8, job.job_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(jid_internal);
        const aid_internal = _.alloc.dupe(u8, job.agent_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(aid_internal);
        const pay_internal = _.alloc.dupe(u8, job.payload) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(pay_internal);

        // Allocate caller-owned copy before mutating internal lists so OOM leaves state clean
        const out_tid = out_alloc.dupe(u8, tenant.tenant_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(out_tid);
        const out_jid = out_alloc.dupe(u8, job.job_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(out_jid);
        const out_aid = out_alloc.dupe(u8, job.agent_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(out_aid);
        const out_rid = out_alloc.dupe(u8, run_id_internal) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(out_rid);
        const out_pay = out_alloc.dupe(u8, job.payload) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(out_pay);

        const token = splitmix64Mix(fnv1a64(tenant.tenant_id) ^ (tenant.lease_token_seq *% 0x9e3779b97f4a7c15));
        const eff_fire = scheduled_at_ms + jitter_ms;
        const expires_at = now_ms + job.lease_ttl_ms;

        tenant.active_leases.append(_.alloc, ActiveLease {
            run_id: run_id_internal,
            job_id: jid_internal,
            agent_id: aid_internal,
            payload: pay_internal,
            lease_token: token,
            scheduled_at_ms: scheduled_at_ms,
            jitter_ms: jitter_ms,
            effective_fire_at_ms: eff_fire,
            leased_at_ms: now_ms,
            lease_expires_at_ms: expires_at,
            attempt: attempt,
            is_misfire_catchup: is_misfire_catchup,
            is_manual_trigger: is_manual_trigger,
        }) catch {
            return CronSchedulerError.OutOfMemory;
        };

        job.total_runs += 1;
        job.last_run_at_ms = now_ms;
        job.updated_at_ms = now_ms;

        return DueRunLease {
            alloc: out_alloc,
            tenant_id: out_tid,
            job_id: out_jid,
            agent_id: out_aid,
            run_id: out_rid,
            payload: out_pay,
            lease_token: token,
            scheduled_at_ms: scheduled_at_ms,
            jitter_ms: jitter_ms,
            effective_fire_at_ms: eff_fire,
            leased_at_ms: now_ms,
            lease_expires_at_ms: expires_at,
            attempt: attempt,
            is_misfire_catchup: is_misfire_catchup,
            is_manual_trigger: is_manual_trigger,
            freed: false,
        };
    }

    /// Manually triggers a job immediately, respecting tenant and job concurrency leases.
    pub fn triggerNow(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        job_id: []const u8,
        now_ms: i64,
    ): DueRunLease! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (job_id.len == 0) return CronSchedulerError.EmptyJobId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const j_idx = tenant.findJobIndex(job_id) orelse return CronSchedulerError.JobNotFound;
        let job = &tenant.jobs.items[j_idx];
        if (job.status == .Completed) return CronSchedulerError.JobAlreadyCompleted;
        if (job.status == .CircuitOpen) return CronSchedulerError.JobCircuitOpen;
        if (job.status != .Active) return CronSchedulerError.JobNotActive;

        return _.createLeaseForJob(
            out_alloc,
            tenant,
            job,
            now_ms,
            0,
            now_ms,
            1,
            false,
            true,
        );
    }

    fn pollTenantInternal(
        *_,
        out_alloc: std.mem.Allocator,
        tenant: *TenantSchedulerState,
        now_ms: i64,
        max_batch: usize,
        out_list: *std.ArrayListUnmanaged(DueRunLease),
    ): void! {
        let ji: usize = 0;
        while (ji < tenant.jobs.items.len && out_list.items.len < max_batch) {
            let job = &tenant.jobs.items[ji];
            ji += 1;

            if (job.status != .Active) continue;

            // 1. Check pending exponential backoff retry first
            if (job.retry_at_ms > 0 && job.retry_at_ms <= now_ms) {
                if (tenant.active_leases.items.len < (tenant.max_concurrency as usize) &&
                    tenant.countActiveLeasesForJob(job.job_id) < job.max_concurrent_runs)
                {
                    let lease = _.createLeaseForJob(
                        out_alloc,
                        tenant,
                        job,
                        job.retry_scheduled_ms,
                        0,
                        now_ms,
                        job.retry_attempt,
                        false,
                        false,
                    )?;
                    job.retry_at_ms = 0;
                    job.retry_attempt = 0;
                    job.retry_scheduled_ms = 0;
                    out_list.append(out_alloc, lease) catch {
                        lease.deinit();
                        return CronSchedulerError.OutOfMemory;
                    };
                    if (out_list.items.len >= max_batch) break;
                }
            }

            // 2. Drain any queued FireAll misfire catchups before scanning new schedule slots
            while (job.pending_misfires.items.len > 0 && out_list.items.len < max_batch) {
                if (tenant.active_leases.items.len >= (tenant.max_concurrency as usize) ||
                    tenant.countActiveLeasesForJob(job.job_id) >= job.max_concurrent_runs)
                {
                    break;
                }
                const missed_nom = job.pending_misfires.orderedRemove(0);
                const jit = computeDeterministicJitterMs(
                    tenant.tenant_id,
                    job.job_id,
                    missed_nom,
                    job.jitter_max_ms,
                );
                let lease = _.createLeaseForJob(
                    out_alloc,
                    tenant,
                    job,
                    missed_nom,
                    jit,
                    now_ms,
                    1,
                    true,
                    false,
                )?;
                out_list.append(out_alloc, lease) catch {
                    lease.deinit();
                    return CronSchedulerError.OutOfMemory;
                };
            }
            if (out_list.items.len >= max_batch) break;

            // 3. Evaluate primary schedule (`next_fire_at_ms`)
            if (job.next_scheduled_ms == 0 || job.next_fire_at_ms > now_ms) continue;

            // Fast path: on-time single fire (within misfire_grace_ms)
            if (now_ms - job.next_fire_at_ms <= job.misfire_grace_ms) {
                if (tenant.active_leases.items.len >= (tenant.max_concurrency as usize) ||
                    tenant.countActiveLeasesForJob(job.job_id) >= job.max_concurrent_runs)
                {
                    continue;
                }
                const fired_nom = job.next_scheduled_ms;
                const fired_jit = job.next_jitter_ms;
                let lease = _.createLeaseForJob(
                    out_alloc,
                    tenant,
                    job,
                    fired_nom,
                    fired_jit,
                    now_ms,
                    1,
                    false,
                    false,
                )?;

                // Advance job schedule
                if (job.schedule_kind == .OneShot) {
                    job.setNextSchedule(tenant.tenant_id, 0);
                    job.status = .Completed;
                } else {
                    const next_nom = job.computeNextNominalAfter(fired_nom)?;
                    job.setNextSchedule(tenant.tenant_id, next_nom);
                }

                out_list.append(out_alloc, lease) catch {
                    lease.deinit();
                    return CronSchedulerError.OutOfMemory;
                };
                continue;
            }

            // Misfire path: `now_ms - job.next_fire_at_ms > job.misfire_grace_ms`
            if (job.schedule_kind == .OneShot) {
                if (job.misfire_policy == .Skip) {
                    job.total_misfires_skipped += 1;
                    job.setNextSchedule(tenant.tenant_id, 0);
                    job.status = .Completed;
                    job.updated_at_ms = now_ms;
                } else {
                    if (tenant.active_leases.items.len >= (tenant.max_concurrency as usize) ||
                        tenant.countActiveLeasesForJob(job.job_id) >= job.max_concurrent_runs)
                    {
                        continue;
                    }
                    const fired_nom = job.next_scheduled_ms;
                    const fired_jit = job.next_jitter_ms;
                    let lease = _.createLeaseForJob(
                        out_alloc,
                        tenant,
                        job,
                        fired_nom,
                        fired_jit,
                        now_ms,
                        1,
                        true,
                        false,
                    )?;
                    job.setNextSchedule(tenant.tenant_id, 0);
                    job.status = .Completed;
                    out_list.append(out_alloc, lease) catch {
                        lease.deinit();
                        return CronSchedulerError.OutOfMemory;
                    };
                }
                continue;
            }

            // Recurring (Cron / Interval) misfire handling
            switch (job.misfire_policy) {
                .Skip => {
                    let cur_nom = job.next_scheduled_ms;
                    let cur_fire = job.next_fire_at_ms;
                    let steps: usize = 0;
                    while (cur_fire <= now_ms && (now_ms - cur_fire) > job.misfire_grace_ms && steps < MAX_MISFIRE_SCAN_STEPS) {
                        job.total_misfires_skipped += 1;
                        cur_nom = job.computeNextNominalAfter(cur_nom)?;
                        const cur_jit = computeDeterministicJitterMs(tenant.tenant_id, job.job_id, cur_nom, job.jitter_max_ms);
                        cur_fire = cur_nom + cur_jit;
                        steps += 1;
                    }
                    job.setNextSchedule(tenant.tenant_id, cur_nom);
                    job.updated_at_ms = now_ms;

                    // If the newly advanced slot happens to be within grace window and due now, fire it on-time
                    if (job.next_fire_at_ms <= now_ms &&
                        tenant.active_leases.items.len < (tenant.max_concurrency as usize) &&
                        tenant.countActiveLeasesForJob(job.job_id) < job.max_concurrent_runs)
                    {
                        const fired_nom = job.next_scheduled_ms;
                        const fired_jit = job.next_jitter_ms;
                        let lease = _.createLeaseForJob(
                            out_alloc,
                            tenant,
                            job,
                            fired_nom,
                            fired_jit,
                            now_ms,
                            1,
                            false,
                            false,
                        )?;
                        const next_nom = job.computeNextNominalAfter(fired_nom)?;
                        job.setNextSchedule(tenant.tenant_id, next_nom);
                        out_list.append(out_alloc, lease) catch {
                            lease.deinit();
                            return CronSchedulerError.OutOfMemory;
                        };
                    }
                },
                .CoalesceOne => {
                    if (tenant.active_leases.items.len >= (tenant.max_concurrency as usize) ||
                        tenant.countActiveLeasesForJob(job.job_id) >= job.max_concurrent_runs)
                    {
                        continue;
                    }
                    let last_due_nom = job.next_scheduled_ms;
                    let last_due_jit = job.next_jitter_ms;
                    let due_count: u64 = 1;

                    let next_nom = job.computeNextNominalAfter(last_due_nom)?;
                    let next_jit = computeDeterministicJitterMs(tenant.tenant_id, job.job_id, next_nom, job.jitter_max_ms);
                    let steps: usize = 0;
                    while (next_nom + next_jit <= now_ms && steps < MAX_MISFIRE_SCAN_STEPS) {
                        last_due_nom = next_nom;
                        last_due_jit = next_jit;
                        due_count += 1;
                        next_nom = job.computeNextNominalAfter(last_due_nom)?;
                        next_jit = computeDeterministicJitterMs(tenant.tenant_id, job.job_id, next_nom, job.jitter_max_ms);
                        steps += 1;
                    }

                    if (due_count > 1) {
                        job.total_misfires_skipped += (due_count - 1);
                    }
                    let lease = _.createLeaseForJob(
                        out_alloc,
                        tenant,
                        job,
                        last_due_nom,
                        last_due_jit,
                        now_ms,
                        1,
                        true,
                        false,
                    )?;
                    job.setNextSchedule(tenant.tenant_id, next_nom);
                    out_list.append(out_alloc, lease) catch {
                        lease.deinit();
                        return CronSchedulerError.OutOfMemory;
                    };
                },
                .FireAll => {
                    // Collect all due occurrences up to `max_misfire_burst`; excess are counted as skipped
                    let collected: std.ArrayListUnmanaged(i64) = .empty;
                    defer collected.deinit(_.alloc);

                    let cur_nom = job.next_scheduled_ms;
                    let cur_jit = job.next_jitter_ms;
                    let steps: usize = 0;
                    while (cur_nom + cur_jit <= now_ms && steps < MAX_MISFIRE_SCAN_STEPS) {
                        if (collected.items.len < (job.max_misfire_burst as usize)) {
                            collected.append(_.alloc, cur_nom) catch {
                                return CronSchedulerError.OutOfMemory;
                            };
                        } else {
                            job.total_misfires_skipped += 1;
                        }
                        cur_nom = job.computeNextNominalAfter(cur_nom)?;
                        cur_jit = computeDeterministicJitterMs(tenant.tenant_id, job.job_id, cur_nom, job.jitter_max_ms);
                        steps += 1;
                    }
                    job.setNextSchedule(tenant.tenant_id, cur_nom);
                    job.updated_at_ms = now_ms;

                    // Dispatch as many as concurrency & max_batch allow now; queue remainder in pending_misfires
                    let ci: usize = 0;
                    while (ci < collected.items.len) {
                        const nom = collected.items[ci];
                        const jit = computeDeterministicJitterMs(tenant.tenant_id, job.job_id, nom, job.jitter_max_ms);
                        if (out_list.items.len < max_batch &&
                            tenant.active_leases.items.len < (tenant.max_concurrency as usize) &&
                            tenant.countActiveLeasesForJob(job.job_id) < job.max_concurrent_runs)
                        {
                            let lease = _.createLeaseForJob(
                                out_alloc,
                                tenant,
                                job,
                                nom,
                                jit,
                                now_ms,
                                1,
                                true,
                                false,
                            )?;
                            out_list.append(out_alloc, lease) catch {
                                lease.deinit();
                                return CronSchedulerError.OutOfMemory;
                            };
                        } else {
                            if (job.pending_misfires.items.len < (job.max_misfire_burst as usize)) {
                                job.pending_misfires.append(_.alloc, nom) catch {
                                    return CronSchedulerError.OutOfMemory;
                                };
                            } else {
                                job.total_misfires_skipped += 1;
                            }
                        }
                        ci += 1;
                    }
                },
            }
        }
    }

    /// Polls all tenants for due runs up to `max_batch` leases.
    pub fn pollDueRuns(*_, out_alloc: std.mem.Allocator, now_ms: i64, max_batch: usize): DueRunBatch! {
        let out_list: std.ArrayListUnmanaged(DueRunLease) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < out_list.items.len) {
                out_list.items[i].deinit();
                i += 1;
            }
            out_list.deinit(out_alloc);
        }

        if (max_batch > 0) {
            let ti: usize = 0;
            while (ti < _.tenants.items.len && out_list.items.len < max_batch) {
                _.pollTenantInternal(out_alloc, &_.tenants.items[ti], now_ms, max_batch, &out_list)?;
                ti += 1;
            }
        }

        const owned = out_list.toOwnedSlice(out_alloc) catch {
            return CronSchedulerError.OutOfMemory;
        };
        return DueRunBatch {
            alloc: out_alloc,
            items: owned,
            freed: false,
        };
    }

    /// Polls a single tenant for due runs up to `max_batch` leases.
    pub fn pollTenantDueRuns(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        now_ms: i64,
        max_batch: usize,
    ): DueRunBatch! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;

        let out_list: std.ArrayListUnmanaged(DueRunLease) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < out_list.items.len) {
                out_list.items[i].deinit();
                i += 1;
            }
            out_list.deinit(out_alloc);
        }

        if (max_batch > 0) {
            _.pollTenantInternal(out_alloc, &_.tenants.items[t_idx], now_ms, max_batch, &out_list)?;
        }

        const owned = out_list.toOwnedSlice(out_alloc) catch {
            return CronSchedulerError.OutOfMemory;
        };
        return DueRunBatch {
            alloc: out_alloc,
            items: owned,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // Run Completion, Lease Renewal, Failure/Retry, Timeout Reclaim & DLQ
    // ------------------------------------------------------------------------

    pub fn renewLease(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        lease_token: u64,
        extend_ms: i64,
        now_ms: i64,
    ): i64! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (run_id.len == 0) return CronSchedulerError.EmptyRunId;
        if (extend_ms <= 0) return CronSchedulerError.InvalidLeaseTtl;

        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const l_idx = tenant.findLeaseIndex(run_id) orelse return CronSchedulerError.RunNotFound;
        let lease = &tenant.active_leases.items[l_idx];
        if (lease.lease_token != lease_token) return CronSchedulerError.LeaseMismatch;
        if (lease.lease_expires_at_ms <= now_ms) return CronSchedulerError.LeaseExpired;

        lease.lease_expires_at_ms = now_ms + extend_ms;
        return lease.lease_expires_at_ms;
    }

    pub fn completeRun(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        lease_token: u64,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (run_id.len == 0) return CronSchedulerError.EmptyRunId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const l_idx = tenant.findLeaseIndex(run_id) orelse return CronSchedulerError.RunNotFound;
        const lease = tenant.active_leases.items[l_idx];
        if (lease.lease_token != lease_token) return CronSchedulerError.LeaseMismatch;
        if (lease.lease_expires_at_ms <= now_ms) return CronSchedulerError.LeaseExpired;

        if (j_idx := tenant.findJobIndex(lease.job_id)) {
            let job = &tenant.jobs.items[j_idx];
            job.total_successes += 1;
            job.consecutive_failures = 0;
            job.last_success_at_ms = now_ms;
            job.updated_at_ms = now_ms;
        }

        tenant.active_leases.items[l_idx].deinit(_.alloc);
        * = tenant.active_leases.swapRemove(l_idx);
    }

    fn recordDeadLetter(
        *_,
        tenant: *TenantSchedulerState,
        lease: ActiveLease,
        reason: DeadLetterReason,
        error_msg: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant.dlq.items.len >= _.config.max_dlq_per_tenant) {
            return CronSchedulerError.DlqCapacityExceeded;
        }
        tenant.dlq_seq += 1;
        const dlq_id = std.fmt.allocPrint(_.alloc, "dlq-{d}", .{tenant.dlq_seq}) catch {
            return CronSchedulerError.OutOfMemory;
        };
        errdefer _.alloc.free(dlq_id);

        const jid = _.alloc.dupe(u8, lease.job_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(jid);
        const aid = _.alloc.dupe(u8, lease.agent_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(aid);
        const rid = _.alloc.dupe(u8, lease.run_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(rid);
        const pay = _.alloc.dupe(u8, lease.payload) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(pay);
        const err_s = _.alloc.dupe(u8, error_msg) catch { return CronSchedulerError.OutOfMemory; };
        errdefer _.alloc.free(err_s);

        tenant.dlq.append(_.alloc, DeadLetterEntry {
            dlq_id: dlq_id,
            job_id: jid,
            agent_id: aid,
            last_run_id: rid,
            payload: pay,
            last_error: err_s,
            reason: reason,
            scheduled_at_ms: lease.scheduled_at_ms,
            failed_at_ms: now_ms,
            attempts: lease.attempt,
        }) catch {
            return CronSchedulerError.OutOfMemory;
        };
    }

    fn handleRunFailureInternal(
        *_,
        tenant: *TenantSchedulerState,
        lease_idx: usize,
        error_msg: []const u8,
        is_timeout: bool,
        now_ms: i64,
    ): void! {
        const lease = tenant.active_leases.items[lease_idx];

        if (j_idx := tenant.findJobIndex(lease.job_id)) {
            let job = &tenant.jobs.items[j_idx];
            job.total_failures += 1;
            job.last_failure_at_ms = now_ms;
            job.updated_at_ms = now_ms;

            if (lease.attempt <= job.max_retries) {
                // Schedule exponential backoff retry
                const backoff = computeRetryBackoffMs(job.base_backoff_ms, job.max_backoff_ms, lease.attempt);
                job.retry_at_ms = now_ms + backoff;
                job.retry_attempt = lease.attempt + 1;
                job.retry_scheduled_ms = lease.scheduled_at_ms;
            } else {
                // Retries exhausted -> increment consecutive failures & record DLQ
                job.consecutive_failures += 1;
                job.retry_at_ms = 0;
                job.retry_attempt = 0;

                let reason: DeadLetterReason = if (is_timeout) .LeaseTimeoutExhausted else .RetriesExhausted;
                if (job.consecutive_failures >= job.circuit_breaker_threshold && job.status != .Completed) {
                    job.status = .CircuitOpen;
                    reason = .CircuitBreakerTripped;
                }
                _.recordDeadLetter(tenant, lease, reason, error_msg, now_ms)?;
            }
        } else {
            // Job was deleted while run was active; still record DLQ
            const reason: DeadLetterReason = if (is_timeout) .LeaseTimeoutExhausted else .RetriesExhausted;
            _.recordDeadLetter(tenant, lease, reason, error_msg, now_ms)?;
        }

        tenant.active_leases.items[lease_idx].deinit(_.alloc);
        * = tenant.active_leases.swapRemove(lease_idx);
    }

    pub fn failRun(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        lease_token: u64,
        error_msg: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (run_id.len == 0) return CronSchedulerError.EmptyRunId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const l_idx = tenant.findLeaseIndex(run_id) orelse return CronSchedulerError.RunNotFound;
        const lease = tenant.active_leases.items[l_idx];
        if (lease.lease_token != lease_token) return CronSchedulerError.LeaseMismatch;

        _.handleRunFailureInternal(tenant, l_idx, error_msg, false, now_ms)?;
    }

    /// Scans all tenants for active leases whose `lease_expires_at_ms <= now_ms`,
    /// reclaims their concurrency slots, and routes them through retry/DLQ/circuit-breaker.
    /// Returns the total number of reclaimed leases.
    pub fn reclaimExpiredLeases(*_, now_ms: i64): usize! {
        let reclaimed: usize = 0;
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            let tenant = &_.tenants.items[ti];
            let li: usize = 0;
            while (li < tenant.active_leases.items.len) {
                if (tenant.active_leases.items[li].lease_expires_at_ms <= now_ms) {
                    _.handleRunFailureInternal(tenant, li, "lease expired", true, now_ms)?;
                    reclaimed += 1;
                    // swapRemove shifted a new item into `li`; do not increment `li`
                } else {
                    li += 1;
                }
            }
            ti += 1;
        }
        return reclaimed;
    }

    pub fn listDeadLetters(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): DeadLetterList! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        const tenant = _.tenants.items[t_idx];

        let list: std.ArrayListUnmanaged(DeadLetterItem) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) {
                list.items[i].deinit();
                i += 1;
            }
            list.deinit(out_alloc);
        }

        let i: usize = 0;
        while (i < tenant.dlq.items.len) {
            const d = tenant.dlq.items[i];
            const dlq_id = out_alloc.dupe(u8, d.dlq_id) catch { return CronSchedulerError.OutOfMemory; };
            errdefer out_alloc.free(dlq_id);
            const tid = out_alloc.dupe(u8, tenant.tenant_id) catch { return CronSchedulerError.OutOfMemory; };
            errdefer out_alloc.free(tid);
            const jid = out_alloc.dupe(u8, d.job_id) catch { return CronSchedulerError.OutOfMemory; };
            errdefer out_alloc.free(jid);
            const aid = out_alloc.dupe(u8, d.agent_id) catch { return CronSchedulerError.OutOfMemory; };
            errdefer out_alloc.free(aid);
            const rid = out_alloc.dupe(u8, d.last_run_id) catch { return CronSchedulerError.OutOfMemory; };
            errdefer out_alloc.free(rid);
            const pay = out_alloc.dupe(u8, d.payload) catch { return CronSchedulerError.OutOfMemory; };
            errdefer out_alloc.free(pay);
            const err_s = out_alloc.dupe(u8, d.last_error) catch { return CronSchedulerError.OutOfMemory; };
            errdefer out_alloc.free(err_s);

            list.append(out_alloc, DeadLetterItem {
                alloc: out_alloc,
                dlq_id: dlq_id,
                tenant_id: tid,
                job_id: jid,
                agent_id: aid,
                last_run_id: rid,
                payload: pay,
                last_error: err_s,
                reason: d.reason,
                scheduled_at_ms: d.scheduled_at_ms,
                failed_at_ms: d.failed_at_ms,
                attempts: d.attempts,
                freed: false,
            }) catch {
                return CronSchedulerError.OutOfMemory;
            };
            i += 1;
        }

        const owned = list.toOwnedSlice(out_alloc) catch {
            return CronSchedulerError.OutOfMemory;
        };
        return DeadLetterList {
            alloc: out_alloc,
            items: owned,
            freed: false,
        };
    }

    /// Replays a dead-letter entry: resets a tripped circuit breaker back to `Active`
    /// (with `consecutive_failures = 0`), removes the DLQ item, and leases an immediate
    /// fresh run attempt.
    pub fn replayDeadLetter(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        dlq_id: []const u8,
        now_ms: i64,
    ): DueRunLease! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (dlq_id.len == 0) return CronSchedulerError.EmptyDeadLetterId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const d_idx = tenant.findDlqIndex(dlq_id) orelse return CronSchedulerError.DeadLetterNotFound;
        const entry = tenant.dlq.items[d_idx];

        const j_idx = tenant.findJobIndex(entry.job_id) orelse return CronSchedulerError.JobNotFound;
        let job = &tenant.jobs.items[j_idx];

        // Lease first so concurrency errors do not drop the DLQ record
        let lease = _.createLeaseForJob(
            out_alloc,
            tenant,
            job,
            entry.scheduled_at_ms,
            0,
            now_ms,
            1,
            false,
            true,
        )?;

        if (job.status == .CircuitOpen) {
            job.status = .Active;
            job.consecutive_failures = 0;
            if (job.schedule_kind == .Cron) {
                const next_nom = nextCronFireEpochMs(job.cron_expr, now_ms, job.tz_offset_minutes) catch job.next_scheduled_ms;
                job.setNextSchedule(tenant.tenant_id, next_nom);
            } else if (job.schedule_kind == .Interval) {
                job.setNextSchedule(tenant.tenant_id, now_ms + job.interval_ms);
            }
        } else {
            job.consecutive_failures = 0;
        }
        job.updated_at_ms = now_ms;

        tenant.dlq.items[d_idx].deinit(_.alloc);
        * = tenant.dlq.swapRemove(d_idx);

        return lease;
    }

    pub fn purgeDeadLetter(*_, tenant_id: []const u8, dlq_id: []const u8): void! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (dlq_id.len == 0) return CronSchedulerError.EmptyDeadLetterId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const d_idx = tenant.findDlqIndex(dlq_id) orelse return CronSchedulerError.DeadLetterNotFound;
        tenant.dlq.items[d_idx].deinit(_.alloc);
        * = tenant.dlq.swapRemove(d_idx);
    }

    // ------------------------------------------------------------------------
    // Introspection & Observability
    // ------------------------------------------------------------------------

    pub fn getJobSnapshot(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        job_id: []const u8,
    ): JobSnapshot! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        if (job_id.len == 0) return CronSchedulerError.EmptyJobId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        const tenant = _.tenants.items[t_idx];
        const j_idx = tenant.findJobIndex(job_id) orelse return CronSchedulerError.JobNotFound;
        const job = tenant.jobs.items[j_idx];

        const tid = out_alloc.dupe(u8, tenant.tenant_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(tid);
        const jid = out_alloc.dupe(u8, job.job_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(jid);
        const aid = out_alloc.dupe(u8, job.agent_id) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(aid);
        const expr_s = out_alloc.dupe(u8, job.cron_expr_text) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(expr_s);
        const pay = out_alloc.dupe(u8, job.payload) catch { return CronSchedulerError.OutOfMemory; };
        errdefer out_alloc.free(pay);

        return JobSnapshot {
            alloc: out_alloc,
            tenant_id: tid,
            job_id: jid,
            agent_id: aid,
            cron_expr_text: expr_s,
            payload: pay,
            schedule_kind: job.schedule_kind,
            status: job.status,
            misfire_policy: job.misfire_policy,
            tz_offset_minutes: job.tz_offset_minutes,
            jitter_max_ms: job.jitter_max_ms,
            interval_ms: job.interval_ms,
            next_scheduled_ms: job.next_scheduled_ms,
            next_jitter_ms: job.next_jitter_ms,
            next_fire_at_ms: job.next_fire_at_ms,
            retry_at_ms: job.retry_at_ms,
            retry_attempt: job.retry_attempt,
            active_run_count: tenant.countActiveLeasesForJob(job.job_id),
            consecutive_failures: job.consecutive_failures,
            total_runs: job.total_runs,
            total_successes: job.total_successes,
            total_failures: job.total_failures,
            total_misfires_skipped: job.total_misfires_skipped,
            pending_misfire_count: job.pending_misfires.items.len,
            freed: false,
        };
    }

    pub fn tenantStats(tenant_id: []const u8): TenantStats! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        const tenant = _.tenants.items[t_idx];

        let st = TenantStats {
            job_count: tenant.jobs.items.len,
            active_job_count: 0,
            paused_job_count: 0,
            circuit_open_job_count: 0,
            completed_job_count: 0,
            active_lease_count: tenant.active_leases.items.len,
            max_concurrency: tenant.max_concurrency,
            dlq_count: tenant.dlq.items.len,
            total_runs: 0,
            total_successes: 0,
            total_failures: 0,
            total_misfires_skipped: 0,
        };

        let i: usize = 0;
        while (i < tenant.jobs.items.len) {
            const j = tenant.jobs.items[i];
            switch (j.status) {
                .Active => { st.active_job_count += 1; },
                .Paused => { st.paused_job_count += 1; },
                .CircuitOpen => { st.circuit_open_job_count += 1; },
                .Completed => { st.completed_job_count += 1; },
            }
            st.total_runs += j.total_runs;
            st.total_successes += j.total_successes;
            st.total_failures += j.total_failures;
            st.total_misfires_skipped += j.total_misfires_skipped;
            i += 1;
        }
        return st;
    }

    pub fn stats(): HubStats {
        let st = HubStats {
            tenant_count: _.tenants.items.len,
            job_count: 0,
            active_lease_count: 0,
            dlq_count: 0,
            total_runs: 0,
            total_successes: 0,
            total_failures: 0,
        };
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const t = _.tenants.items[ti];
            st.job_count += t.jobs.items.len;
            st.active_lease_count += t.active_leases.items.len;
            st.dlq_count += t.dlq.items.len;
            let ji: usize = 0;
            while (ji < t.jobs.items.len) {
                st.total_runs += t.jobs.items[ji].total_runs;
                st.total_successes += t.jobs.items[ji].total_successes;
                st.total_failures += t.jobs.items[ji].total_failures;
                ji += 1;
            }
            ti += 1;
        }
        return st;
    }

    // ------------------------------------------------------------------------
    // 6. RFC 8878 Zstd ("CRN1") Schedule Table Archive & Cold Restore
    // ------------------------------------------------------------------------

    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: ([]const u8)?): []u8! {
        let raw: std.ArrayListUnmanaged(u8) = .empty;
        errdefer raw.deinit(out_alloc);

        let selected_count: usize = 0;
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const is_match = if (ft := filter_tenant) std.mem.eql(u8, _.tenants.items[ti].tenant_id, ft) else true;
            if (is_match) selected_count += 1;
            ti += 1;
        }
        if (selected_count > std.math.maxInt(u16)) return CronSchedulerError.InvalidArchive;
        writeU16LE(&raw, out_alloc, @intCast(selected_count))?;

        ti = 0;
        while (ti < _.tenants.items.len) {
            const t = _.tenants.items[ti];
            const is_match = if (ft := filter_tenant) std.mem.eql(u8, t.tenant_id, ft) else true;
            if (is_match) {
                writeStr(&raw, out_alloc, t.tenant_id)?;
                writeU32LE(&raw, out_alloc, t.max_concurrency)?;
                writeU64LE(&raw, out_alloc, t.run_seq)?;
                writeU64LE(&raw, out_alloc, t.dlq_seq)?;
                writeU64LE(&raw, out_alloc, t.lease_token_seq)?;

                // Jobs
                writeU32LE(&raw, out_alloc, @intCast(t.jobs.items.len))?;
                let ji: usize = 0;
                while (ji < t.jobs.items.len) {
                    const j = t.jobs.items[ji];
                    writeStr(&raw, out_alloc, j.job_id)?;
                    writeStr(&raw, out_alloc, j.agent_id)?;
                    writeStr(&raw, out_alloc, j.cron_expr_text)?;
                    writeStr(&raw, out_alloc, j.payload)?;
                    writeU8(&raw, out_alloc, j.schedule_kind.toU8())?;
                    writeU64LE(&raw, out_alloc, j.cron_expr.minute_mask)?;
                    writeU32LE(&raw, out_alloc, j.cron_expr.hour_mask)?;
                    writeU32LE(&raw, out_alloc, j.cron_expr.dom_mask)?;
                    writeU16LE(&raw, out_alloc, j.cron_expr.month_mask)?;
                    writeU8(&raw, out_alloc, j.cron_expr.dow_mask)?;
                    writeU8(&raw, out_alloc, if (j.cron_expr.dom_is_wildcard) 1 else 0)?;
                    writeU8(&raw, out_alloc, if (j.cron_expr.dow_is_wildcard) 1 else 0)?;
                    writeI64LE(&raw, out_alloc, j.interval_ms)?;
                    writeI64LE(&raw, out_alloc, j.one_shot_fire_at_ms)?;
                    writeI32LE(&raw, out_alloc, j.tz_offset_minutes)?;
                    writeU32LE(&raw, out_alloc, j.jitter_max_ms)?;
                    writeU8(&raw, out_alloc, j.misfire_policy.toU8())?;
                    writeI64LE(&raw, out_alloc, j.misfire_grace_ms)?;
                    writeU32LE(&raw, out_alloc, j.max_misfire_burst)?;
                    writeI64LE(&raw, out_alloc, j.lease_ttl_ms)?;
                    writeU32LE(&raw, out_alloc, j.max_retries)?;
                    writeI64LE(&raw, out_alloc, j.base_backoff_ms)?;
                    writeI64LE(&raw, out_alloc, j.max_backoff_ms)?;
                    writeU32LE(&raw, out_alloc, j.max_concurrent_runs)?;
                    writeU32LE(&raw, out_alloc, j.circuit_breaker_threshold)?;
                    writeU8(&raw, out_alloc, j.status.toU8())?;
                    writeI64LE(&raw, out_alloc, j.next_scheduled_ms)?;
                    writeI64LE(&raw, out_alloc, j.next_jitter_ms)?;
                    writeI64LE(&raw, out_alloc, j.next_fire_at_ms)?;
                    writeI64LE(&raw, out_alloc, j.retry_at_ms)?;
                    writeU32LE(&raw, out_alloc, j.retry_attempt)?;
                    writeI64LE(&raw, out_alloc, j.retry_scheduled_ms)?;

                    writeU32LE(&raw, out_alloc, @intCast(j.pending_misfires.items.len))?;
                    let mi: usize = 0;
                    while (mi < j.pending_misfires.items.len) {
                        writeI64LE(&raw, out_alloc, j.pending_misfires.items[mi])?;
                        mi += 1;
                    }

                    writeU32LE(&raw, out_alloc, j.consecutive_failures)?;
                    writeU64LE(&raw, out_alloc, j.total_runs)?;
                    writeU64LE(&raw, out_alloc, j.total_successes)?;
                    writeU64LE(&raw, out_alloc, j.total_failures)?;
                    writeU64LE(&raw, out_alloc, j.total_misfires_skipped)?;
                    writeI64LE(&raw, out_alloc, j.last_run_at_ms)?;
                    writeI64LE(&raw, out_alloc, j.last_success_at_ms)?;
                    writeI64LE(&raw, out_alloc, j.last_failure_at_ms)?;
                    writeI64LE(&raw, out_alloc, j.created_at_ms)?;
                    writeI64LE(&raw, out_alloc, j.updated_at_ms)?;
                    ji += 1;
                }

                // Active Leases
                writeU32LE(&raw, out_alloc, @intCast(t.active_leases.items.len))?;
                let li: usize = 0;
                while (li < t.active_leases.items.len) {
                    const l = t.active_leases.items[li];
                    writeStr(&raw, out_alloc, l.run_id)?;
                    writeStr(&raw, out_alloc, l.job_id)?;
                    writeStr(&raw, out_alloc, l.agent_id)?;
                    writeStr(&raw, out_alloc, l.payload)?;
                    writeU64LE(&raw, out_alloc, l.lease_token)?;
                    writeI64LE(&raw, out_alloc, l.scheduled_at_ms)?;
                    writeI64LE(&raw, out_alloc, l.jitter_ms)?;
                    writeI64LE(&raw, out_alloc, l.effective_fire_at_ms)?;
                    writeI64LE(&raw, out_alloc, l.leased_at_ms)?;
                    writeI64LE(&raw, out_alloc, l.lease_expires_at_ms)?;
                    writeU32LE(&raw, out_alloc, l.attempt)?;
                    writeU8(&raw, out_alloc, if (l.is_misfire_catchup) 1 else 0)?;
                    writeU8(&raw, out_alloc, if (l.is_manual_trigger) 1 else 0)?;
                    li += 1;
                }

                // DLQ
                writeU32LE(&raw, out_alloc, @intCast(t.dlq.items.len))?;
                let di: usize = 0;
                while (di < t.dlq.items.len) {
                    const d = t.dlq.items[di];
                    writeStr(&raw, out_alloc, d.dlq_id)?;
                    writeStr(&raw, out_alloc, d.job_id)?;
                    writeStr(&raw, out_alloc, d.agent_id)?;
                    writeStr(&raw, out_alloc, d.last_run_id)?;
                    writeStr(&raw, out_alloc, d.payload)?;
                    writeStr(&raw, out_alloc, d.last_error)?;
                    writeU8(&raw, out_alloc, d.reason.toU8())?;
                    writeI64LE(&raw, out_alloc, d.scheduled_at_ms)?;
                    writeI64LE(&raw, out_alloc, d.failed_at_ms)?;
                    writeU32LE(&raw, out_alloc, d.attempts)?;
                    di += 1;
                }
            }
            ti += 1;
        }

        return raw.toOwnedSlice(out_alloc) catch {
            return CronSchedulerError.OutOfMemory;
        };
    }

    fn buildArchiveFrame(
        out_alloc: std.mem.Allocator,
        raw: []const u8,
        tenant_count: u16,
        job_count: u16,
        zstd_level: i32,
    ): []u8! {
        if (zstd_level < 1 || zstd_level > 22) return CronSchedulerError.InvalidZstdLevel;
        if (raw.len > _.config.max_archive_bytes || raw.len > std.math.maxInt(u32)) {
            return CronSchedulerError.InvalidArchive;
        }

        const compressed = zstdCompressWithLevel(out_alloc, raw, zstd_level, true) catch {
            return CronSchedulerError.CompressionFailed;
        };
        defer out_alloc.free(compressed);

        if (compressed.len > std.math.maxInt(u32)) return CronSchedulerError.CompressionFailed;

        const raw_hash = fnv1a64(raw);
        const comp_hash = fnv1a64(compressed);

        let frame = out_alloc.alloc(u8, CRN_HEADER_SIZE + compressed.len) catch {
            return CronSchedulerError.OutOfMemory;
        };
        @memcpy(frame[0..4], CRN_MAGIC);
        frame[4] = CRN_VERSION;
        frame[5] = CRN_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], @intCast(raw.len), .little);
        std.mem.writeInt(u32, frame[12..16], @intCast(compressed.len), .little);
        std.mem.writeInt(u16, frame[16..18], tenant_count, .little);
        std.mem.writeInt(u16, frame[18..20], job_count, .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        if (compressed.len > 0) {
            @memcpy(frame[CRN_HEADER_SIZE..], compressed);
        }
        return frame;
    }

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(out_alloc, _.config.zstd_level);
    }

    pub fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): []u8! {
        const raw = _.encodeRawPayload(out_alloc, null)?;
        defer out_alloc.free(raw);
        const st = _.stats();
        const jobs_u16: u16 = if (st.job_count > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(st.job_count);
        return _.buildArchiveFrame(out_alloc, raw, @intCast(_.tenants.items.len), jobs_u16, zstd_level);
    }

    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportTenantArchiveWithLevel(out_alloc, tenant_id, _.config.zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        zstd_level: i32,
    ): []u8! {
        if (tenant_id.len == 0) return CronSchedulerError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return CronSchedulerError.TenantNotFound;
        const raw = _.encodeRawPayload(out_alloc, tenant_id)?;
        defer out_alloc.free(raw);
        const j_cnt = _.tenants.items[t_idx].jobs.items.len;
        const jobs_u16: u16 = if (j_cnt > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(j_cnt);
        return _.buildArchiveFrame(out_alloc, raw, 1, jobs_u16, zstd_level);
    }

    /// Atomically imports a `"CRN1"` Zstd archive into this hub. Matching tenants are
    /// replaced cleanly while other tenants remain untouched. Any corruption or tamper
    /// error leaves live hub state completely unmodified.
    pub fn importArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.config.max_archive_bytes) {
            return CronSchedulerError.InvalidArchive;
        }

        const comp_payload = archive[CRN_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch {
            return CronSchedulerError.DecompressionFailed;
        };
        defer _.alloc.free(raw);

        if (raw.len != (hdr.raw_size as usize)) {
            return CronSchedulerError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_fnv1a64) {
            return CronSchedulerError.ChecksumMismatch;
        }

        let staged_tenants: std.ArrayListUnmanaged(TenantSchedulerState) = .empty;
        errdefer {
            let si: usize = 0;
            while (si < staged_tenants.items.len) {
                staged_tenants.items[si].deinit(_.alloc);
                si += 1;
            }
            staged_tenants.deinit(_.alloc);
        }

        let report = RestoreReport {
            tenants_restored: 0,
            jobs_restored: 0,
            active_leases_restored: 0,
            dlq_restored: 0,
            raw_bytes: raw.len,
            compressed_bytes: comp_payload.len,
        };

        let r = BinReader { data: raw, pos: 0 };
        const t_count = (r.readU16LE()?) as usize;

        let ti: usize = 0;
        while (ti < t_count) {
            const tid = r.readStrOwned(_.alloc)?;
            defer _.alloc.free(tid);
            if (tid.len == 0) return CronSchedulerError.InvalidArchive;

            const max_conc = r.readU32LE()?;
            if (max_conc == 0) return CronSchedulerError.InvalidArchive;

            let t = TenantSchedulerState.init(_.alloc, tid, max_conc)?;
            errdefer t.deinit(_.alloc);
            t.run_seq = r.readU64LE()?;
            t.dlq_seq = r.readU64LE()?;
            t.lease_token_seq = r.readU64LE()?;

            // Jobs
            const j_count = (r.readU32LE()?) as usize;
            let ji: usize = 0;
            while (ji < j_count) {
                const jid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(jid);
                const aid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(aid);
                const expr_s = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(expr_s);
                const pay = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(pay);

                const skind = ScheduleKind.fromU8(r.readU8()?)?;
                const min_m = r.readU64LE()?;
                const hr_m = r.readU32LE()?;
                const dom_m = r.readU32LE()?;
                const mon_m = r.readU16LE()?;
                const dow_m = r.readU8()?;
                const dom_w = (r.readU8()?) != 0;
                const dow_w = (r.readU8()?) != 0;
                const iv_ms = r.readI64LE()?;
                const os_ms = r.readI64LE()?;
                const tz_off = r.readI32LE()?;
                const jit_max = r.readU32LE()?;
                const m_pol = MisfirePolicy.fromU8(r.readU8()?)?;
                const m_grace = r.readI64LE()?;
                const m_burst = r.readU32LE()?;
                const l_ttl = r.readI64LE()?;
                const max_ret = r.readU32LE()?;
                const base_bo = r.readI64LE()?;
                const max_bo = r.readI64LE()?;
                const max_cr = r.readU32LE()?;
                const cb_thr = r.readU32LE()?;
                const jstat = JobStatus.fromU8(r.readU8()?)?;
                const n_sched = r.readI64LE()?;
                const n_jit = r.readI64LE()?;
                const n_fire = r.readI64LE()?;
                const r_at = r.readI64LE()?;
                const r_att = r.readU32LE()?;
                const r_sched = r.readI64LE()?;

                let pm: std.ArrayListUnmanaged(i64) = .empty;
                errdefer pm.deinit(_.alloc);
                const pm_cnt = (r.readU32LE()?) as usize;
                let mi: usize = 0;
                while (mi < pm_cnt) {
                    const ts = r.readI64LE()?;
                    pm.append(_.alloc, ts) catch {
                        return CronSchedulerError.OutOfMemory;
                    };
                    mi += 1;
                }

                const cons_fail = r.readU32LE()?;
                const tot_runs = r.readU64LE()?;
                const tot_ok = r.readU64LE()?;
                const tot_fail = r.readU64LE()?;
                const tot_skip = r.readU64LE()?;
                const last_run = r.readI64LE()?;
                const last_ok = r.readI64LE()?;
                const last_fail = r.readI64LE()?;
                const created = r.readI64LE()?;
                const updated = r.readI64LE()?;

                t.jobs.append(_.alloc, ScheduledJob {
                    job_id: jid,
                    agent_id: aid,
                    cron_expr_text: expr_s,
                    payload: pay,
                    schedule_kind: skind,
                    cron_expr: CronExpr {
                        minute_mask: min_m,
                        hour_mask: hr_m,
                        dom_mask: dom_m,
                        month_mask: mon_m,
                        dow_mask: dow_m,
                        dom_is_wildcard: dom_w,
                        dow_is_wildcard: dow_w,
                    },
                    interval_ms: iv_ms,
                    one_shot_fire_at_ms: os_ms,
                    tz_offset_minutes: tz_off,
                    jitter_max_ms: jit_max,
                    misfire_policy: m_pol,
                    misfire_grace_ms: m_grace,
                    max_misfire_burst: m_burst,
                    lease_ttl_ms: l_ttl,
                    max_retries: max_ret,
                    base_backoff_ms: base_bo,
                    max_backoff_ms: max_bo,
                    max_concurrent_runs: max_cr,
                    circuit_breaker_threshold: cb_thr,
                    status: jstat,
                    next_scheduled_ms: n_sched,
                    next_jitter_ms: n_jit,
                    next_fire_at_ms: n_fire,
                    retry_at_ms: r_at,
                    retry_attempt: r_att,
                    retry_scheduled_ms: r_sched,
                    pending_misfires: pm,
                    consecutive_failures: cons_fail,
                    total_runs: tot_runs,
                    total_successes: tot_ok,
                    total_failures: tot_fail,
                    total_misfires_skipped: tot_skip,
                    last_run_at_ms: last_run,
                    last_success_at_ms: last_ok,
                    last_failure_at_ms: last_fail,
                    created_at_ms: created,
                    updated_at_ms: updated,
                }) catch {
                    return CronSchedulerError.OutOfMemory;
                };
                report.jobs_restored += 1;
                ji += 1;
            }

            // Active leases
            const l_count = (r.readU32LE()?) as usize;
            let li: usize = 0;
            while (li < l_count) {
                const rid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(rid);
                const jid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(jid);
                const aid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(aid);
                const pay = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(pay);
                const tok = r.readU64LE()?;
                const sched = r.readI64LE()?;
                const jit = r.readI64LE()?;
                const eff = r.readI64LE()?;
                const l_at = r.readI64LE()?;
                const l_exp = r.readI64LE()?;
                const att = r.readU32LE()?;
                const is_mc = (r.readU8()?) != 0;
                const is_mt = (r.readU8()?) != 0;

                t.active_leases.append(_.alloc, ActiveLease {
                    run_id: rid,
                    job_id: jid,
                    agent_id: aid,
                    payload: pay,
                    lease_token: tok,
                    scheduled_at_ms: sched,
                    jitter_ms: jit,
                    effective_fire_at_ms: eff,
                    leased_at_ms: l_at,
                    lease_expires_at_ms: l_exp,
                    attempt: att,
                    is_misfire_catchup: is_mc,
                    is_manual_trigger: is_mt,
                }) catch {
                    return CronSchedulerError.OutOfMemory;
                };
                report.active_leases_restored += 1;
                li += 1;
            }

            // DLQ
            const d_count = (r.readU32LE()?) as usize;
            let di: usize = 0;
            while (di < d_count) {
                const did = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(did);
                const jid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(jid);
                const aid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(aid);
                const rid = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(rid);
                const pay = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(pay);
                const err_s = r.readStrOwned(_.alloc)?;
                errdefer _.alloc.free(err_s);
                const rsn = DeadLetterReason.fromU8(r.readU8()?)?;
                const sched = r.readI64LE()?;
                const fail_at = r.readI64LE()?;
                const att = r.readU32LE()?;

                t.dlq.append(_.alloc, DeadLetterEntry {
                    dlq_id: did,
                    job_id: jid,
                    agent_id: aid,
                    last_run_id: rid,
                    payload: pay,
                    last_error: err_s,
                    reason: rsn,
                    scheduled_at_ms: sched,
                    failed_at_ms: fail_at,
                    attempts: att,
                }) catch {
                    return CronSchedulerError.OutOfMemory;
                };
                report.dlq_restored += 1;
                di += 1;
            }

            staged_tenants.append(_.alloc, t) catch {
                return CronSchedulerError.OutOfMemory;
            };
            report.tenants_restored += 1;
            ti += 1;
        }

        if (r.pos != raw.len) {
            return CronSchedulerError.InvalidArchive;
        }

        // Commit staged tenants into live hub
        let si: usize = 0;
        while (si < staged_tenants.items.len) {
            const incoming = staged_tenants.items[si];
            if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                _.tenants.items[existing_idx].deinit(_.alloc);
                _.tenants.items[existing_idx] = incoming;
            } else {
                if (_.tenants.items.len >= _.config.max_tenants) {
                    let rem = si;
                    while (rem < staged_tenants.items.len) {
                        staged_tenants.items[rem].deinit(_.alloc);
                        rem += 1;
                    }
                    staged_tenants.deinit(_.alloc);
                    return CronSchedulerError.TenantCapacityExceeded;
                }
                _.tenants.append(_.alloc, incoming) catch {
                    let rem = si;
                    while (rem < staged_tenants.items.len) {
                        staged_tenants.items[rem].deinit(_.alloc);
                        rem += 1;
                    }
                    staged_tenants.deinit(_.alloc);
                    return CronSchedulerError.OutOfMemory;
                };
            }
            si += 1;
        }
        staged_tenants.deinit(_.alloc);

        return report;
    }
}
