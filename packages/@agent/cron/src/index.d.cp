// Type definitions for CP

import { OwnedBytes, ManagedVec } from "cap:col";
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error CronSchedulerError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyJobId, EmptyAgentId, EmptyCronExpr, EmptyRunId, EmptyDeadLetterId, InvalidCronExpr, InvalidCronField, InvalidCronRange, InvalidCronStep, CronNoMatch, InvalidInterval, InvalidFireAt, InvalidTimezoneOffset, InvalidLeaseTtl, InvalidConcurrencyLimit, TenantNotFound, TenantCapacityExceeded, JobAlreadyExists, JobNotFound, JobCapacityExceeded, JobAlreadyCompleted, JobCircuitOpen, JobNotActive, RunNotFound, LeaseMismatch, LeaseExpired, TenantConcurrencyExceeded, JobConcurrencyExceeded, DeadLetterNotFound, DlqCapacityExceeded, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch }

export enum ScheduleKind {
    Cron,
    Interval,
    OneShot
}

export enum MisfirePolicy {
    Skip,
    CoalesceOne,
    FireAll
}

export enum JobStatus {
    Active,
    Paused,
    CircuitOpen,
    Completed
}

export enum DeadLetterReason {
    RetriesExhausted,
    LeaseTimeoutExhausted,
    CircuitBreakerTripped
}

export class CronSchedulerConfig {
    max_tenants: usize,
    max_jobs_per_tenant: usize,
    default_tenant_max_concurrency: u32,
    default_lease_ttl_ms: i64,
    default_misfire_grace_ms: i64,
    default_max_misfire_burst: u32,
    default_max_retries: u32,
    default_base_backoff_ms: i64,
    default_max_backoff_ms: i64,
    default_circuit_breaker_threshold: u32,
    max_dlq_per_tenant: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class CronJobConfig {
    tenant_id: &[]u8,
    job_id: &[]u8,
    agent_id: &[]u8,
    cron_expr: &[]u8,
    payload: &[]u8,
    tz_offset_minutes: i32,
    jitter_max_ms: u32,
    misfire_policy: MisfirePolicy,
    misfire_grace_ms: i64,
    max_misfire_burst: u32,
    lease_ttl_ms: i64,
    max_retries: i32,
    base_backoff_ms: i64,
    max_backoff_ms: i64,
    max_concurrent_runs: u32,
    circuit_breaker_threshold: u32,
    now_ms: i64,
}

export class IntervalJobConfig {
    tenant_id: &[]u8,
    job_id: &[]u8,
    agent_id: &[]u8,
    interval_ms: i64,
    payload: &[]u8,
    start_at_ms: i64,
    jitter_max_ms: u32,
    misfire_policy: MisfirePolicy,
    misfire_grace_ms: i64,
    max_misfire_burst: u32,
    lease_ttl_ms: i64,
    max_retries: i32,
    base_backoff_ms: i64,
    max_backoff_ms: i64,
    max_concurrent_runs: u32,
    circuit_breaker_threshold: u32,
    now_ms: i64,
}

export class OneShotJobConfig {
    tenant_id: &[]u8,
    job_id: &[]u8,
    agent_id: &[]u8,
    fire_at_ms: i64,
    payload: &[]u8,
    jitter_max_ms: u32,
    misfire_policy: MisfirePolicy,
    misfire_grace_ms: i64,
    lease_ttl_ms: i64,
    max_retries: i32,
    base_backoff_ms: i64,
    max_backoff_ms: i64,
    now_ms: i64,
}

export class DateTimeParts {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    dow: u8,
}

export class CronExpr {
    minute_mask: u64,
    hour_mask: u32,
    dom_mask: u32,
    month_mask: u16,
    dow_mask: u8,
    dom_is_wildcard: bool,
    dow_is_wildcard: bool,
    fn matchesMinute(minute: u8): bool;
    fn matchesHour(hour: u8): bool;
    fn matchesDom(day: u8): bool;
    fn matchesMonth(month: u8): bool;
    fn matchesDow(dow: u8): bool;
    fn matchesDay(day: u8, dow: u8): bool;
    fn matchesDateTime(dt: DateTimeParts): bool;
    fn nextFireEpochSec(after_epoch_sec: i64, tz_offset_minutes: i32): !i64;
    fn nextFireEpochMs(after_epoch_ms: i64, tz_offset_minutes: i32): !i64;
}

export class DueRunLease {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    job_id: []u8,
    agent_id: []u8,
    run_id: []u8,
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
    freed: bool,
    fn deinit(_: auto);
}

export class DueRunBatch {
    alloc: std.mem.Allocator,
    items: []DueRunLease,
    freed: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut DueRunBatch);
}

export class JobSnapshot {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    job_id: []u8,
    agent_id: []u8,
    cron_expr_text: []u8,
    payload: []u8,
    schedule_kind: ScheduleKind,
    status: JobStatus,
    misfire_policy: MisfirePolicy,
    tz_offset_minutes: i32,
    jitter_max_ms: u32,
    interval_ms: i64,
    next_scheduled_ms: i64,
    next_jitter_ms: i64,
    next_fire_at_ms: i64,
    retry_at_ms: i64,
    retry_attempt: u32,
    active_run_count: u32,
    consecutive_failures: u32,
    total_runs: u64,
    total_successes: u64,
    total_failures: u64,
    total_misfires_skipped: u64,
    pending_misfire_count: usize,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut JobSnapshot);
}

export class DeadLetterItem {
    alloc: std.mem.Allocator,
    dlq_id: []u8,
    tenant_id: []u8,
    job_id: []u8,
    agent_id: []u8,
    last_run_id: []u8,
    payload: []u8,
    last_error: []u8,
    reason: DeadLetterReason,
    scheduled_at_ms: i64,
    failed_at_ms: i64,
    attempts: u32,
    freed: bool,
    fn deinit(_: auto);
}

export class DeadLetterList {
    alloc: std.mem.Allocator,
    items: []DeadLetterItem,
    freed: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut DeadLetterList);
}

export class TenantStats {
    job_count: usize,
    active_job_count: usize,
    paused_job_count: usize,
    circuit_open_job_count: usize,
    completed_job_count: usize,
    active_lease_count: usize,
    max_concurrency: u32,
    dlq_count: usize,
    total_runs: u64,
    total_successes: u64,
    total_failures: u64,
    total_misfires_skipped: u64,
}

export class HubStats {
    tenant_count: usize,
    job_count: usize,
    active_lease_count: usize,
    dlq_count: usize,
    total_runs: u64,
    total_successes: u64,
    total_failures: u64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    tenant_count: u16,
    job_count: u16,
    raw_fnv1a64: u64,
    compressed_fnv1a64: u64,
}

export class RestoreReport {
    tenants_restored: usize,
    jobs_restored: usize,
    active_leases_restored: usize,
    dlq_restored: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

export class CivilDate {
    year: i32,
    month: u8,
    day: u8,
}

export fn isLeapYear(year: i32): bool;
export fn daysInMonth(year: i32, month: u8): u8;
export fn daysFromCivil(year: i32, month: u8, day: u8): i64;
export fn civilFromDays(days_since_epoch: i64): CivilDate;
export fn dayOfWeekFromDays(days_since_epoch: i64): u8;
export fn epochSecToDateTime(epoch_sec: i64, tz_offset_minutes: i32): DateTimeParts;
export fn dateTimeToEpochSec(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8, tz_offset_minutes: i32): i64;
export fn trimAscii(s: &[]u8): &[]u8;
export fn isAsciiSpace(c: u8): bool;
export fn parseUintStrict(s: &[]u8): !u32;
export class ParsedField {
    mask: u64,
    is_wildcard: bool,
}

export fn parseCronField(field: &[]u8, min_val: u32, max_val: u32, allow_sunday_7: bool): !ParsedField;
export fn parseCronExpr(raw_expr: &[]u8): !CronExpr;
export fn findNextBitU64(mask: u64, start_bit: u8, max_inclusive: u8): u8?;
export fn nextCronFireEpochSec(expr: CronExpr, after_epoch_sec: i64, tz_offset_minutes: i32): !i64;
export fn nextCronFireEpochMs(expr: CronExpr, after_epoch_ms: i64, tz_offset_minutes: i32): !i64;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn fnv1a64(data: &[]u8): u64;
export fn splitmix64Mix(x_in: u64): u64;
export fn computeDeterministicJitterMs(tenant_id: &[]u8, job_id: &[]u8, scheduled_epoch_ms: i64, jitter_max_ms: u32): i64;
export fn computeRetryBackoffMs(base_ms: i64, max_ms: i64, attempt: u32): i64;
export class ScheduledJob {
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
    pending_misfires: ManagedVec<i64>,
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn computeNextNominalAfter(after_ms: i64): !i64;
    fn setNextSchedule(_: auto, tenant_id: &[]u8, nominal_ms: i64);
}

export class ActiveLease {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DeadLetterEntry {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantSchedulerState {
    tenant_id: []u8,
    max_concurrency: u32,
    run_seq: u64,
    dlq_seq: u64,
    lease_token_seq: u64,
    jobs: ManagedVec<ScheduledJob>,
    active_leases: ManagedVec<ActiveLease>,
    dlq: ManagedVec<DeadLetterEntry>,
    fn init(alloc: std.mem.Allocator, tenant_id: &[]u8, max_concurrency: u32): !TenantSchedulerState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findJobIndex(job_id: &[]u8): usize?;
    fn countActiveLeasesForJob(job_id: &[]u8): u32;
    fn findLeaseIndex(run_id: &[]u8): usize?;
    fn findDlqIndex(dlq_id: &[]u8): usize?;
}

export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn freeSlice(alloc: std.mem.Allocator, s: []u8);
export fn writeU8(buf: &mut OwnedBytes, v: u8): !void;
export fn writeU16LE(buf: &mut OwnedBytes, v: u16): !void;
export fn writeU32LE(buf: &mut OwnedBytes, v: u32): !void;
export fn writeI32LE(buf: &mut OwnedBytes, v: i32): !void;
export fn writeU64LE(buf: &mut OwnedBytes, v: u64): !void;
export fn writeI64LE(buf: &mut OwnedBytes, v: i64): !void;
export fn writeStr(buf: &mut OwnedBytes, s: &[]u8): !void;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn ensure(n: usize): !void;
    fn readU8(_: auto): !u8;
    fn readU16LE(_: auto): !u16;
    fn readU32LE(_: auto): !u32;
    fn readI32LE(_: auto): !i32;
    fn readU64LE(_: auto): !u64;
    fn readI64LE(_: auto): !i64;
    fn readStrOwned(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class CronSchedulerHub {
    alloc: std.mem.Allocator,
    config: CronSchedulerConfig,
    tenants: ManagedVec<TenantSchedulerState>,
    freed: bool,
    fn init(alloc: std.mem.Allocator): CronSchedulerHub;
    fn initWithConfig(alloc: std.mem.Allocator, config: CronSchedulerConfig): !CronSchedulerHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut CronSchedulerHub);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn getOrCreateTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn setTenantConcurrencyLimit(_: auto, tenant_id: &[]u8, max_concurrency: u32): !void;
    fn registerCronJob(_: auto, cfg: CronJobConfig): !void;
    fn registerIntervalJob(_: auto, cfg: IntervalJobConfig): !void;
    fn registerOneShotJob(_: auto, cfg: OneShotJobConfig): !void;
    fn pauseJob(_: auto, tenant_id: &[]u8, job_id: &[]u8, now_ms: i64): !void;
    fn resumeJob(_: auto, tenant_id: &[]u8, job_id: &[]u8, now_ms: i64): !void;
    fn deleteJob(_: auto, tenant_id: &[]u8, job_id: &[]u8): !void;
    fn createLeaseForJob(_: auto, out_alloc: std.mem.Allocator, tenant: &mut TenantSchedulerState, job: &mut ScheduledJob, scheduled_at_ms: i64, jitter_ms: i64, now_ms: i64, attempt: u32, is_misfire_catchup: bool, is_manual_trigger: bool): !DueRunLease;
    fn triggerNow(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, job_id: &[]u8, now_ms: i64): !DueRunLease;
    fn pollTenantInternal(_: auto, out_alloc: std.mem.Allocator, tenant: &mut TenantSchedulerState, now_ms: i64, max_batch: usize, out_list: &mut ManagedVec<DueRunLease>): !void;
    fn pollDueRuns(_: auto, out_alloc: std.mem.Allocator, now_ms: i64, max_batch: usize): !DueRunBatch;
    fn pollTenantDueRuns(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, now_ms: i64, max_batch: usize): !DueRunBatch;
    fn renewLease(_: auto, tenant_id: &[]u8, run_id: &[]u8, lease_token: u64, extend_ms: i64, now_ms: i64): !i64;
    fn completeRun(_: auto, tenant_id: &[]u8, run_id: &[]u8, lease_token: u64, now_ms: i64): !void;
    fn recordDeadLetter(_: auto, tenant: &mut TenantSchedulerState, lease: ActiveLease, reason: DeadLetterReason, error_msg: &[]u8, now_ms: i64): !void;
    fn handleRunFailureInternal(_: auto, tenant: &mut TenantSchedulerState, lease_idx: usize, error_msg: &[]u8, is_timeout: bool, now_ms: i64): !void;
    fn failRun(_: auto, tenant_id: &[]u8, run_id: &[]u8, lease_token: u64, error_msg: &[]u8, now_ms: i64): !void;
    fn reclaimExpiredLeases(_: auto, now_ms: i64): !usize;
    fn listDeadLetters(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !DeadLetterList;
    fn replayDeadLetter(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, dlq_id: &[]u8, now_ms: i64): !DueRunLease;
    fn purgeDeadLetter(_: auto, tenant_id: &[]u8, dlq_id: &[]u8): !void;
    fn getJobSnapshot(out_alloc: std.mem.Allocator, tenant_id: &[]u8, job_id: &[]u8): !JobSnapshot;
    fn tenantStats(tenant_id: &[]u8): !TenantStats;
    fn stats(): HubStats;
    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: (&[]u8)?): !OwnedBytes;
    fn buildArchiveFrame(out_alloc: std.mem.Allocator, raw: &[]u8, tenant_count: u16, job_count: u16, zstd_level: i32): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: &[]u8, zstd_level: i32): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !RestoreReport;
}

export { DEFAULT_NIGHTLY_CRON_EXPR, DEFAULT_NIGHTLY_JOB_ID, DEFAULT_NIGHTLY_AGENT_ID, DEFAULT_NIGHTLY_TENANT_ID, DEFAULT_NIGHTLY_USER_ID, DEFAULT_NIGHTLY_JITTER_MS, DEFAULT_NIGHTLY_MAX_DURATION_MS, DEFAULT_NIGHTLY_MAX_CPU_LOAD_PCT, DEFAULT_NIGHTLY_MAX_TOKEN_BUDGET, DEFAULT_NIGHTLY_REQUIRE_IDLE_SEC, DEFAULT_NIGHTLY_MIN_MEM_MB, DEFAULT_NIGHTLY_DEFER_RETRY_MS, DEFAULT_NIGHTLY_HOT_TTL_MS, DEFAULT_NIGHTLY_HISTORY_CAPACITY, NIGHTLY_PHASE_COUNT, NightlyEvolutionError, NightlyWindowMode, NightlyPhaseKind, NightlyPhaseStatus, NightlyDeferReason, NightlyRunOutcome, NightlyDeferDetail, ResourceGateDecision, NightlyEvolutionConfig, NightlyHostProbe, evaluateResourceGate, formatCalendarDayKey, formatIdempotencyKey, NightlyPhaseInput, NightlyPhaseOutput, NightlyPhaseFn, NightlyPhaseCallback, NightlyPhaseResult, NightlyRunRecord, NightlyEvolutionReport, renderNightlyReportJson, renderNightlyReportMarkdown, NightlyEvolutionScheduler } from "./nightlyEvolutionJob.cp";
