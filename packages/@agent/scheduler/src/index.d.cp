// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error SchedulerError { OutOfMemory, InvalidCronExpr, EmptyJobId, EmptyTenantId, JobAlreadyExists, JobNotFound, InvalidInterval, NoNextFire, CompressionFailed, DecompressionFailed, InvalidCheckpoint }

export class UtcDateTime {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    dow: u8,
}

export fn isLeapYear(year: i32): bool;
export fn daysInMonth(year: i32, month: u8): u8;
export fn daysFromCivil(year: i32, month: u8, day: u8): i64;
export fn utcToEpoch(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8): i64;
export fn epochToUtc(epoch_sec: i64): UtcDateTime;
export fn dowFromCivil(year: i32, month: u8, day: u8): u8;
export fn parseUnsigned(slice: &[]u8): !u32;
export fn parseCronField(field: &[]u8, min_val: u32, max_val: u32, allow_seven_as_zero: bool): !u64;
export class CronExpr {
    minutes: u64,
    hours: u32,
    dom: u32,
    month: u16,
    dow: u8,
    fn parse(expr: &[]u8): !CronExpr;
    fn matchesDay(day: u8, dow: u8): bool;
    fn matchesUtc(epoch_sec: i64): bool;
    fn nextFireAfter(epoch_sec: i64): !i64;
}

export fn computeJitterSec(tenant_id: &[]u8, job_id: &[]u8, run_count: u64, jitter_max_sec: u32): i64;
export enum JobKind {
    Cron = 0,
    Interval = 1,
    OneShot = 2
}

export class ScheduleJob {
    job_id: []u8,
    tenant_id: []u8,
    actor_key: []u8,
    kind: JobKind,
    cron_expr: CronExpr,
    interval_sec: i64,
    next_run_sec: i64,
    jitter_max_sec: u32,
    coalesce_missed: bool,
    paused: bool,
    payload: []u8,
    run_count: u64,
    last_run_sec: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DueTrigger {
    job_id: []u8,
    tenant_id: []u8,
    actor_key: []u8,
    kind: JobKind,
    scheduled_sec: i64,
    run_count: u64,
    payload: []u8,
}

export fn freeDueTriggers(alloc: std.mem.Allocator, triggers: []DueTrigger);
export fn dupeOrEmpty(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn writeU16Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u16): !void;
export fn writeU32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u32): !void;
export fn writeU64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u64): !void;
export fn writeI64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: i64): !void;
export fn readU16Le(src: &[]u8, pos: &mut usize): !u16;
export fn readU32Le(src: &[]u8, pos: &mut usize): !u32;
export fn readU64Le(src: &[]u8, pos: &mut usize): !u64;
export fn readI64Le(src: &[]u8, pos: &mut usize): !i64;
export fn readLenSlice(src: &[]u8, pos: &mut usize): !&[]u8;
export class AgentScheduler {
    alloc: std.mem.Allocator,
    jobs: std.ArrayListUnmanaged(ScheduleJob),
    zstd_level: i32,
    active: bool,
    fn init(alloc: std.mem.Allocator): AgentScheduler;
    fn __cp_deinit(_: &mut AgentScheduler);
    fn deinit(_: auto);
    fn jobCount(): usize;
    fn tenantJobCount(tenant_id: &[]u8): usize;
    fn findJobIndex(tenant_id: &[]u8, job_id: &[]u8): usize?;
    fn getJob(tenant_id: &[]u8, job_id: &[]u8): ScheduleJob?;
    fn insertJob(_: auto, tenant_id: &[]u8, job_id: &[]u8, actor_key: &[]u8, kind: JobKind, cron_expr: CronExpr, interval_sec: i64, next_run_sec: i64, jitter_max_sec: u32, coalesce_missed: bool, payload: &[]u8): !i64;
    fn addCronJob(_: auto, tenant_id: &[]u8, job_id: &[]u8, actor_key: &[]u8, cron_str: &[]u8, now_sec: i64, jitter_max_sec: u32, coalesce_missed: bool, payload: &[]u8): !i64;
    fn addIntervalJob(_: auto, tenant_id: &[]u8, job_id: &[]u8, actor_key: &[]u8, interval_sec: i64, now_sec: i64, jitter_max_sec: u32, coalesce_missed: bool, payload: &[]u8): !i64;
    fn addOneShotJob(_: auto, tenant_id: &[]u8, job_id: &[]u8, actor_key: &[]u8, run_at_sec: i64, jitter_max_sec: u32, payload: &[]u8): !i64;
    fn pauseJob(_: auto, tenant_id: &[]u8, job_id: &[]u8): !void;
    fn resumeJob(_: auto, tenant_id: &[]u8, job_id: &[]u8): !void;
    fn cancelJob(_: auto, tenant_id: &[]u8, job_id: &[]u8): bool;
    fn cancelTenantJobs(_: auto, tenant_id: &[]u8): usize;
    fn jobComesBefore(a_idx: usize, b_idx: usize): bool;
    fn pollDue(_: auto, alloc: std.mem.Allocator, now_sec: i64, max_batch: usize): ![]DueTrigger;
    fn rawCheckpointSize(): usize;
    fn exportCheckpoint(alloc: std.mem.Allocator): ![]u8;
    fn importCheckpoint(_: auto, compressed: &[]u8): !usize;
}

