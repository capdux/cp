// Type definitions for CP

import {  } from "cap:sync/mutex";
import { Condition } from "cap:sync/condition";
import { Duration, WallClock } from "cap:time/clock";
import { NumThreadsStage } from "./builder.cp";
export enum PoolError {
    ZeroThreads,
    PoolShutdown,
    ThreadSpawnFailed,
    OutOfMemory
}

export enum OnPoolDropBehavior {
    CompletePendingScheduled = 0,
    DiscardPendingScheduled = 1
}

export class CancelFlag {
    canceled: std.atomic.Value(bool),
    refs: std.atomic.Value(usize),
    allocator: std.mem.Allocator,
    fn create(allocator: std.mem.Allocator, initial_refs: usize): !&mut CancelFlag;
    fn retain(_: auto);
    fn release(_: auto);
    fn cancel(_: auto);
    fn isCanceled(): bool;
}

export class JobHandle {
    flag: (&mut CancelFlag)?,
    fn init(flag: &mut CancelFlag): JobHandle;
    fn cancel();
    fn isCanceled(): bool;
    fn is_canceled(): bool;
    fn clone(): JobHandle;
    fn deinit(_: auto);
}

export enum JobKind {
    Once = 0,
    FixedRate = 1,
    DynamicRate = 2,
    FixedDelay = 3,
    DynamicDelay = 4
}

export class Job {
    kind: JobKind,
    run_at_ns: i64,
    seq: u64,
    interval_ns: i64,
    cb: JobCallback?,
    dyn_cb: DynamicJobCallback?,
    ctx: (&mut anyopaque)?,
    canceled: &mut CancelFlag,
    fn isEarlierThan(other: Job): bool;
}

export class JobMinHeap {
    items: std.ArrayList(Job),
    fn len(): usize;
    fn peek(): Job?;
    fn push(_: auto, allocator: std.mem.Allocator, job: Job): !void;
    fn pop(_: auto): Job?;
    fn clearAndRelease(_: auto, allocator: std.mem.Allocator);
}

export class SharedPool {
    allocator: std.mem.Allocator,
    mutex: Mutex,
    cvar: Condition,
    queue: JobMinHeap,
    shutdown: bool,
    on_drop_behavior: OnPoolDropBehavior,
    next_seq: u64,
    threads: std.ArrayList(std.Thread),
    fn enqueue(_: auto, job_in: Job): bool;
    fn getJob(_: auto): Job?;
    fn runJob(_: auto, job: Job);
}

export fn workerMain(shared: &mut SharedPool, thread_name: ([]u8)?);
export fn formatThreadName(allocator: std.mem.Allocator, pattern: &[]u8, index: usize): ![]u8;
export class ScheduledThreadPool {
    shared: (&mut SharedPool)?,
    fn builder(): NumThreadsStage;
    fn init(allocator: std.mem.Allocator, num_threads: usize): !ScheduledThreadPool;
    fn withName(allocator: std.mem.Allocator, pattern: &[]u8, num_threads: usize): !ScheduledThreadPool;
    fn initFromConfig(allocator: std.mem.Allocator, num_threads: usize, thread_name_pattern: (&[]u8)?, on_drop_behavior: OnPoolDropBehavior): !ScheduledThreadPool;
    fn scheduleInternal(kind: JobKind, delay_ns: i64, interval_ns: i64, cb: JobCallback?, dyn_cb: DynamicJobCallback?, ctx: (&mut anyopaque)?): !JobHandle;
    fn execute(cb: JobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn executeAfter(delay: Duration, cb: JobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn execute_after(delay: Duration, cb: JobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn executeAtFixedRate(initial_delay: Duration, rate: Duration, cb: JobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn execute_at_fixed_rate(initial_delay: Duration, rate: Duration, cb: JobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn executeAtDynamicRate(initial_delay: Duration, cb: DynamicJobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn execute_at_dynamic_rate(initial_delay: Duration, cb: DynamicJobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn executeWithFixedDelay(initial_delay: Duration, delay: Duration, cb: JobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn execute_with_fixed_delay(initial_delay: Duration, delay: Duration, cb: JobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn executeWithDynamicDelay(initial_delay: Duration, cb: DynamicJobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn execute_with_dynamic_delay(initial_delay: Duration, cb: DynamicJobCallback, ctx: (&mut anyopaque)?): !JobHandle;
    fn pendingCount(): usize;
    fn threadCount(): usize;
    fn isShutdown(): bool;
    fn deinit(_: auto);
}

