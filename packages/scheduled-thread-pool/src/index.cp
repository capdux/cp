// Source: crates.io/scheduled-thread-pool@0.2.8 (https://github.com/sfackler/scheduled-thread-pool, MIT/Apache-2.0) | Upstream LOC: 525 -> CP LOC: 603 (114.9%)
// A thread pool to execute scheduled actions in parallel.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import mutexMod from "cap:sync/mutex";
const Mutex = mutexMod.Mutex;
import { Condition } from "cap:sync/condition";
import { Duration, WallClock } from "cap:time/clock";

export { NumThreadsStage, FinalStage } from "./builder.cp";
import { NumThreadsStage } from "./builder.cp";

pub error PoolError {
    ZeroThreads,
    PoolShutdown,
    ThreadSpawnFailed,
    OutOfMemory,
}

/// Options for pending scheduled executions when the pool is dropped.
pub enum OnPoolDropBehavior: u8 {
    CompletePendingScheduled = 0,
    DiscardPendingScheduled = 1,
}

pub const AnyCtx = (*anyopaque)?;
pub const OptDuration = Duration?;

/// Callback signature for one-shot, fixed-rate, and fixed-delay jobs.
pub const JobCallback = *const fn (AnyCtx) void;

/// Callback signature for dynamic-rate and dynamic-delay jobs.
pub const DynamicJobCallback = *const fn (AnyCtx) OptDuration;

/// Reference-counted atomic cancellation flag shared between `JobHandle` and `Job`.
pub struct CancelFlag {
    canceled: std.atomic.Value(bool);
    refs: std.atomic.Value(usize);
    allocator: std.mem.Allocator;

    pub static fn create(allocator: std.mem.Allocator, initial_refs: usize): (*CancelFlag)! {
        let ptr = try unsafe { allocator.create(CancelFlag) };
        ptr.* = .{
            .canceled = std.atomic.Value(bool).init(false),
            .refs = std.atomic.Value(usize).init(initial_refs),
            .allocator = allocator,
        };
        return ptr;
    }

    pub fn retain(*_) {
        * = _.refs.fetchAdd(1, .acq_rel);
    }

    pub fn release(*_) {
        if (_.refs.fetchSub(1, .acq_rel) == 1) {
            const alloc = _.allocator;
            unsafe { alloc.destroy(_); }
        }
    }

    pub fn cancel(*_) {
        _.canceled.store(true, .seq_cst);
    }

    pub fn isCanceled(): bool {
        return _.canceled.load(.seq_cst);
    }
}

/// A handle to a scheduled job.
pub struct JobHandle {
    flag: (*CancelFlag)? = null;

    pub static fn init(flag: *CancelFlag): JobHandle {
        return .{ .flag = flag };
    }

    pub fn cancel() {
        if (f := _.flag) f.cancel();
    }

    pub fn isCanceled(): bool {
        if (f := _.flag) return f.isCanceled();
        return true;
    }

    pub fn is_canceled(): bool {
        return _.isCanceled();
    }

    pub fn clone(): JobHandle {
        if (f := _.flag) {
            f.retain();
            return .{ .flag = f };
        }
        return .{ .flag = null };
    }

    pub fn deinit(*_) {
        if (f := _.flag) {
            f.release();
            _.flag = null;
        }
    }
}

enum JobKind: u8 {
    Once = 0,
    FixedRate = 1,
    DynamicRate = 2,
    FixedDelay = 3,
    DynamicDelay = 4,
}

struct Job {
    kind: JobKind;
    run_at_ns: i64;
    seq: u64;
    interval_ns: i64;
    cb: JobCallback?;
    dyn_cb: DynamicJobCallback?;
    ctx: (*anyopaque)?;
    canceled: *CancelFlag;

    fn isEarlierThan(other: Job): bool {
        if (_.run_at_ns != other.run_at_ns) return _.run_at_ns < other.run_at_ns;
        return _.seq < other.seq;
    }
}

/// Binary min-heap storing pending `Job` entries ordered by earliest `run_at_ns`.
struct JobMinHeap {
    items: std.ArrayList(Job) = .empty;

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn peek(): Job? {
        if (_.items.items.len == 0) return null;
        return _.items.items[0];
    }

    pub fn push(*_, allocator: std.mem.Allocator, job: Job): void! {
        try _.items.append(allocator, job);
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (!_.items.items[idx].isEarlierThan(_.items.items[parent])) break;
            const tmp = _.items.items[parent];
            _.items.items[parent] = _.items.items[idx];
            _.items.items[idx] = tmp;
            idx = parent;
        }
    }

    pub fn pop(*_): Job? {
        const n = _.items.items.len;
        if (n == 0) return null;
        const top = _.items.items[0];
        if (n == 1) {
            * = _.items.pop();
            return top;
        }
        _.items.items[0] = _.items.items[n - 1];
        * = _.items.pop();
        let idx: usize = 0;
        const new_len = _.items.items.len;
        while (true) {
            const left = idx * 2 + 1;
            const right = left + 1;
            let smallest = idx;
            if (left < new_len and _.items.items[left].isEarlierThan(_.items.items[smallest])) smallest = left;
            if (right < new_len and _.items.items[right].isEarlierThan(_.items.items[smallest])) smallest = right;
            if (smallest == idx) break;
            const tmp = _.items.items[idx];
            _.items.items[idx] = _.items.items[smallest];
            _.items.items[smallest] = tmp;
            idx = smallest;
        }
        return top;
    }

    pub fn clearAndRelease(*_, allocator: std.mem.Allocator) {
        for (job of _.items.items) {
            job.canceled.release();
        }
        _.items.deinit(allocator);
    }
}

struct SharedPool {
    allocator: std.mem.Allocator;
    mutex: Mutex = .{};
    cvar: Condition = .{};
    queue: JobMinHeap = .{};
    shutdown: bool = false;
    on_drop_behavior: OnPoolDropBehavior = OnPoolDropBehavior.CompletePendingScheduled;
    next_seq: u64 = 0;
    threads: std.ArrayList(std.Thread) = .empty;

    fn enqueue(*_, job_in: Job): bool {
        _.mutex.lock();
        defer _.mutex.unlock();

        if (_.shutdown) {
            job_in.canceled.release();
            return false;
        }

        const seq = _.next_seq;
        _.next_seq += 1;
        const job = Job {
            kind: job_in.kind,
            run_at_ns: job_in.run_at_ns,
            seq: seq,
            interval_ns: job_in.interval_ns,
            cb: job_in.cb,
            dyn_cb: job_in.dyn_cb,
            ctx: job_in.ctx,
            canceled: job_in.canceled,
        };

        let should_notify = true;
        if (top := _.queue.peek()) {
            should_notify = top.run_at_ns > job.run_at_ns;
        }

        _.queue.push(_.allocator, job) catch {
            job.canceled.release();
            return false;
        };

        if (should_notify) _.cvar.broadcast();
        return true;
    }

    fn getJob(*_): Job? {
        _.mutex.lock();
        defer _.mutex.unlock();

        while (true) {
            const now = WallClock.monotonicNs();
            if (top := _.queue.peek()) {
                if (_.shutdown and _.on_drop_behavior == OnPoolDropBehavior.DiscardPendingScheduled) {
                    return null;
                }
                if (top.run_at_ns <= now) return _.queue.pop();
                const wait_ns: u64 = @intCast(top.run_at_ns - now);
                _.cvar.timedWait(&_.mutex, wait_ns) catch {};
            } else {
                if (_.shutdown) return null;
                _.cvar.wait(&_.mutex);
            }
        }
    }

    fn runJob(*_, job: Job) {
        if (job.canceled.isCanceled()) {
            job.canceled.release();
            return;
        }
        switch (job.kind) {
            JobKind.Once => {
                if (cb := job.cb) cb(job.ctx);
                job.canceled.release();
            },
            JobKind.FixedRate => {
                if (cb := job.cb) cb(job.ctx);
                if (job.canceled.isCanceled()) {
                    job.canceled.release();
                    return;
                }
                * = _.enqueue(Job {
                    kind: job.kind,
                    run_at_ns: job.run_at_ns + job.interval_ns,
                    seq: 0,
                    interval_ns: job.interval_ns,
                    cb: job.cb,
                    dyn_cb: job.dyn_cb,
                    ctx: job.ctx,
                    canceled: job.canceled,
                });
            },
            JobKind.DynamicRate => {
                if (dyn_cb := job.dyn_cb) {
                    if (next_rate := dyn_cb(job.ctx)) {
                        if (!job.canceled.isCanceled()) {
                            * = _.enqueue(Job {
                                kind: job.kind,
                                run_at_ns: job.run_at_ns + next_rate.toNanos(),
                                seq: 0,
                                interval_ns: job.interval_ns,
                                cb: job.cb,
                                dyn_cb: job.dyn_cb,
                                ctx: job.ctx,
                                canceled: job.canceled,
                            });
                            return;
                        }
                    }
                }
                job.canceled.release();
            },
            JobKind.FixedDelay => {
                if (cb := job.cb) cb(job.ctx);
                if (job.canceled.isCanceled()) {
                    job.canceled.release();
                    return;
                }
                * = _.enqueue(Job {
                    kind: job.kind,
                    run_at_ns: WallClock.monotonicNs() + job.interval_ns,
                    seq: 0,
                    interval_ns: job.interval_ns,
                    cb: job.cb,
                    dyn_cb: job.dyn_cb,
                    ctx: job.ctx,
                    canceled: job.canceled,
                });
            },
            JobKind.DynamicDelay => {
                if (dyn_cb := job.dyn_cb) {
                    if (next_delay := dyn_cb(job.ctx)) {
                        if (!job.canceled.isCanceled()) {
                            * = _.enqueue(Job {
                                kind: job.kind,
                                run_at_ns: WallClock.monotonicNs() + next_delay.toNanos(),
                                seq: 0,
                                interval_ns: job.interval_ns,
                                cb: job.cb,
                                dyn_cb: job.dyn_cb,
                                ctx: job.ctx,
                                canceled: job.canceled,
                            });
                            return;
                        }
                    }
                }
                job.canceled.release();
            },
        }
    }
}

fn workerMain(shared: *SharedPool, thread_name: ([]u8)?) {
    if (name := thread_name) {
        defer { unsafe { shared.allocator.free(name); } }
        * = name;
    }
    while (job := shared.getJob()) {
        shared.runJob(job);
    }
}

fn formatThreadName(allocator: std.mem.Allocator, pattern: []const u8, index: usize): ([]u8)! {
    let idx_buf: [32]u8 = undefined;
    const idx_str = std.fmt.bufPrint(&idx_buf, "{d}", .{index}) catch "0";
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < pattern.len) {
        if (i + 1 < pattern.len and pattern[i] == '{' and pattern[i + 1] == '}') {
            try out.appendSlice(idx_str);
            i += 2;
        } else {
            try out.appendByte(pattern[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

/// A pool of threads which can run tasks immediately, after a delay, or periodically.
pub struct ScheduledThreadPool {
    shared: (*SharedPool)? = null;

    pub static fn builder(): NumThreadsStage {
        return NumThreadsStage.init();
    }

    pub static fn init(allocator: std.mem.Allocator, num_threads: usize): ScheduledThreadPool! {
        let stage = try builder().numThreads(num_threads);
        return stage.build(allocator);
    }

    pub static fn withName(allocator: std.mem.Allocator, pattern: []const u8, num_threads: usize): ScheduledThreadPool! {
        let stage = try builder().numThreads(num_threads);
        stage = stage.threadNamePattern(pattern);
        return stage.build(allocator);
    }

    pub static fn initFromConfig(
        allocator: std.mem.Allocator,
        num_threads: usize,
        thread_name_pattern: ([]const u8)?,
        on_drop_behavior: OnPoolDropBehavior,
    ): ScheduledThreadPool! {
        if (num_threads == 0) return PoolError.ZeroThreads;
        let pool_shared = try unsafe { allocator.create(SharedPool) };
        pool_shared.* = .{
            .allocator = allocator,
            .on_drop_behavior = on_drop_behavior,
        };

        for (i of 0..num_threads) {
            let name_opt: ([]u8)? = null;
            if (pat := thread_name_pattern) {
                name_opt = formatThreadName(allocator, pat, i) catch null;
            }
            const t = std.Thread.spawn(.{}, workerMain, .{ pool_shared, name_opt }) catch {
                if (nm := name_opt) unsafe { allocator.free(nm); }
                pool_shared.mutex.lock();
                pool_shared.shutdown = true;
                pool_shared.on_drop_behavior = OnPoolDropBehavior.DiscardPendingScheduled;
                pool_shared.cvar.broadcast();
                pool_shared.mutex.unlock();
                for (th of pool_shared.threads.items) th.join();
                pool_shared.threads.deinit(allocator);
                pool_shared.queue.clearAndRelease(allocator);
                unsafe { allocator.destroy(pool_shared); }
                return PoolError.ThreadSpawnFailed;
            };
            pool_shared.threads.append(allocator, t) catch {};
        }
        return .{ .shared = pool_shared };
    }

    fn scheduleInternal(
        kind: JobKind,
        delay_ns: i64,
        interval_ns: i64,
        cb: JobCallback?,
        dyn_cb: DynamicJobCallback?,
        ctx: (*anyopaque)?,
    ): JobHandle! {
        const shared = _.shared orelse return PoolError.PoolShutdown;
        const flag = try CancelFlag.create(shared.allocator, 2);
        const job = Job {
            kind: kind,
            run_at_ns: WallClock.monotonicNs() + delay_ns,
            seq: 0,
            interval_ns: interval_ns,
            cb: cb,
            dyn_cb: dyn_cb,
            ctx: ctx,
            canceled: flag,
        };
        if (!shared.enqueue(job)) {
            flag.release();
            return PoolError.PoolShutdown;
        }
        return JobHandle.init(flag);
    }

    pub fn execute(cb: JobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.scheduleInternal(JobKind.Once, 0, 0, cb, null, ctx);
    }

    pub fn executeAfter(delay: Duration, cb: JobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.scheduleInternal(JobKind.Once, delay.toNanos(), 0, cb, null, ctx);
    }

    pub fn execute_after(delay: Duration, cb: JobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.executeAfter(delay, cb, ctx);
    }

    pub fn executeAtFixedRate(initial_delay: Duration, rate: Duration, cb: JobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.scheduleInternal(JobKind.FixedRate, initial_delay.toNanos(), rate.toNanos(), cb, null, ctx);
    }

    pub fn execute_at_fixed_rate(initial_delay: Duration, rate: Duration, cb: JobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.executeAtFixedRate(initial_delay, rate, cb, ctx);
    }

    pub fn executeAtDynamicRate(initial_delay: Duration, cb: DynamicJobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.scheduleInternal(JobKind.DynamicRate, initial_delay.toNanos(), 0, null, cb, ctx);
    }

    pub fn execute_at_dynamic_rate(initial_delay: Duration, cb: DynamicJobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.executeAtDynamicRate(initial_delay, cb, ctx);
    }

    pub fn executeWithFixedDelay(initial_delay: Duration, delay: Duration, cb: JobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.scheduleInternal(JobKind.FixedDelay, initial_delay.toNanos(), delay.toNanos(), cb, null, ctx);
    }

    pub fn execute_with_fixed_delay(initial_delay: Duration, delay: Duration, cb: JobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.executeWithFixedDelay(initial_delay, delay, cb, ctx);
    }

    pub fn executeWithDynamicDelay(initial_delay: Duration, cb: DynamicJobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.scheduleInternal(JobKind.DynamicDelay, initial_delay.toNanos(), 0, null, cb, ctx);
    }

    pub fn execute_with_dynamic_delay(initial_delay: Duration, cb: DynamicJobCallback, ctx: (*anyopaque)?): JobHandle! {
        return _.executeWithDynamicDelay(initial_delay, cb, ctx);
    }

    pub fn pendingCount(): usize {
        const shared = _.shared orelse return 0;
        shared.mutex.lock();
        defer shared.mutex.unlock();
        return shared.queue.len();
    }

    pub fn threadCount(): usize {
        const shared = _.shared orelse return 0;
        return shared.threads.items.len;
    }

    pub fn isShutdown(): bool {
        const shared = _.shared orelse return true;
        shared.mutex.lock();
        defer shared.mutex.unlock();
        return shared.shutdown;
    }

    pub fn deinit(*_) {
        const shared = _.shared orelse return;
        _.shared = null;
        shared.mutex.lock();
        shared.shutdown = true;
        shared.cvar.broadcast();
        shared.mutex.unlock();
        for (th of shared.threads.items) th.join();
        const alloc = shared.allocator;
        shared.threads.deinit(alloc);
        shared.queue.clearAndRelease(alloc);
        unsafe { alloc.destroy(shared); }
    }
}
