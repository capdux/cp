// Source: npm/queue@7.0.0 (git+https://github.com/jessetane/queue.git, MIT) | Upstream LOC: 206 -> CP LOC: 236 (114.6%)
const std = @import("std");

pub const QueueError = error{ AlreadyStarted, OutOfMemory };
pub const EventKind = enum { start, success, err, timeout, end };
pub const JobResultKind = enum { ok, failed, deferred };

pub struct QueueEvent {
    kind: EventKind,
    job_id: u64 = 0,
    result: i64 = 0,
    err_msg: ([]const u8)? = null,
}

pub struct JobResult {
    kind: JobResultKind = .ok,
    value: i64 = 0,
    err_msg: ([]const u8)? = null,
    pub static fn ok(v: i64): JobResult { return JobResult { kind: .ok, value: v }; }
    pub static fn fail(msg: []const u8): JobResult { return JobResult { kind: .failed, err_msg: msg }; }
    pub static fn pending(): JobResult { return JobResult { kind: .deferred }; }
}

pub const JobFn = *const fn (ctx: usize) JobResult;

pub struct Job {
    id: u64,
    run: JobFn,
    ctx: usize = 0,
    timeout: u64? = null,
}

pub struct QueueOptions {
    concurrency: usize = std.math.maxInt(usize),
    timeout: u64 = 0,
    autostart: bool = false,
    collect_results: bool = false,
}

struct ActiveJob {
    job_id: u64,
    session: u64,
    result_index: usize?,
    deadline_ms: u64?,
}

pub struct Queue {
    alloc: std.mem.Allocator,
    concurrency: usize,
    timeout: u64,
    autostart: bool,
    collect_results: bool,
    pending: usize = 0,
    session: u64 = 0,
    running: bool = false,
    now_ms: u64 = 0,
    last_error: ([]const u8)? = null,
    jobs: std.ArrayListUnmanaged(Job) = .empty,
    active: std.ArrayListUnmanaged(ActiveJob) = .empty,
    results: std.ArrayListUnmanaged(i64?) = .empty,
    events: std.ArrayListUnmanaged(QueueEvent) = .empty,

    pub static fn init(alloc: std.mem.Allocator, opts: QueueOptions): Queue {
        return Queue {
            alloc: alloc,
            concurrency: if (opts.concurrency == 0) 1 else opts.concurrency,
            timeout: opts.timeout,
            autostart: opts.autostart,
            collect_results: opts.collect_results,
        };
    }

    pub fn deinit(*_) {
        _.jobs.deinit(_.alloc);
        _.active.deinit(_.alloc);
        _.results.deinit(_.alloc);
        _.events.deinit(_.alloc);
    }

    pub fn length(): usize { return _.pending + _.jobs.items.len; }
    pub fn pop(*_): Job? { return if (_.jobs.items.len == 0) null else _.jobs.pop(); }
    pub fn shift(*_): Job? { return if (_.jobs.items.len == 0) null else _.jobs.orderedRemove(0); }

    pub fn indexOf(job_id: u64, from_index: usize): isize {
        if (from_index >= _.jobs.items.len) return -1;
        for (i of from_index.._.jobs.items.len) {
            if (_.jobs.items[i].id == job_id) return @intCast(i);
        }
        return -1;
    }

    pub fn lastIndexOf(job_id: u64, from_index: usize?): isize {
        if (_.jobs.items.len == 0) return -1;
        let idx: usize = if (from_index != null) @min(from_index.?, _.jobs.items.len - 1) else _.jobs.items.len - 1;
        while (true) {
            if (_.jobs.items[idx].id == job_id) return @intCast(idx);
            if (idx == 0) break;
            idx -= 1;
        }
        return -1;
    }

    pub fn slice(*_, start_idx: usize, end_idx: usize?): !void {
        const s = @min(start_idx, _.jobs.items.len);
        const e = if (end_idx != null) @min(end_idx.?, _.jobs.items.len) else _.jobs.items.len;
        if (s >= e) { _.jobs.clearRetainingCapacity(); return; }
        const count = e - s;
        for (i of 0..count) _.jobs.items[i] = _.jobs.items[s + i];
        _.jobs.shrinkRetainingCapacity(count);
    }

    pub fn reverse(*_) { std.mem.reverse(Job, _.jobs.items); }

    pub fn push(*_, job: Job): !usize {
        try _.jobs.append(_.alloc, job);
        const len = _.jobs.items.len;
        if (_.autostart) try _.startInternal();
        return len;
    }

    pub fn unshift(*_, job: Job): !usize {
        try _.jobs.insert(_.alloc, 0, job);
        const len = _.jobs.items.len;
        if (_.autostart) try _.startInternal();
        return len;
    }

    pub fn splice(*_, start_idx: usize, delete_count: usize, items: []const Job): !void {
        const s = @min(start_idx, _.jobs.items.len);
        const del = @min(delete_count, _.jobs.items.len - s);
        for (d of 0..del) { * = d; * = _.jobs.orderedRemove(s); }
        for (i of 0..items.len) try _.jobs.insert(_.alloc, s + i, items[i]);
        if (_.autostart) try _.startInternal();
    }

    pub fn start(*_): QueueError!void {
        if (_.running) return QueueError.AlreadyStarted;
        _.startInternal() catch return QueueError.OutOfMemory;
    }

    pub fn stop(*_) { _.running = false; }

    pub fn clearTimers(*_) {
        for (i of 0.._.active.items.len) _.active.items[i].deadline_ms = null;
    }

    pub fn end(*_, err_msg: ([]const u8)?): !void {
        _.clearTimers();
        _.jobs.clearRetainingCapacity();
        _.active.clearRetainingCapacity();
        _.pending = 0;
        try _.done(err_msg);
    }

    pub fn done(*_, err_msg: ([]const u8)?): !void {
        _.session += 1;
        _.running = false;
        _.last_error = err_msg;
        try _.events.append(_.alloc, QueueEvent { kind: .end, err_msg: err_msg });
    }

    fn startInternal(*_): !void {
        _.running = true;
        while (_.running && _.pending < _.concurrency && _.jobs.items.len > 0) {
            const job = _.jobs.orderedRemove(0);
            const cur_session = _.session;
            const job_timeout = job.timeout ?? _.timeout;
            let res_idx: usize? = null;
            if (_.collect_results) {
                res_idx = _.results.items.len;
                try _.results.append(_.alloc, null);
            }
            const deadline: u64? = if (job_timeout > 0) _.now_ms + job_timeout else null;
            _.pending += 1;
            try _.active.append(_.alloc, ActiveJob {
                job_id: job.id, session: cur_session, result_index: res_idx, deadline_ms: deadline,
            });
            try _.events.append(_.alloc, QueueEvent { kind: .start, job_id: job.id });
            const outcome = job.run(job.ctx);
            if (outcome.kind != .deferred) try _.finishJob(job.id, cur_session, outcome, false);
        }
        if (_.running && _.pending == 0 && _.jobs.items.len == 0) try _.done(null);
    }

    pub fn completeJob(*_, job_id: u64, outcome: JobResult): !bool {
        for (a of _.active.items) {
            if (a.job_id == job_id) {
                try _.finishJob(job_id, a.session, outcome, false);
                return true;
            }
        }
        return false;
    }

    pub fn advanceTime(*_, delta_ms: u64): !void {
        _.now_ms += delta_ms;
        let i: usize = 0;
        while (i < _.active.items.len) {
            const a = _.active.items[i];
            if (dl := a.deadline_ms) {
                if (_.now_ms >= dl) {
                    try _.events.append(_.alloc, QueueEvent { kind: .timeout, job_id: a.job_id });
                    try _.finishJob(a.job_id, a.session, JobResult.ok(0), true);
                    continue;
                }
            }
            i += 1;
        }
    }

    fn finishJob(*_, job_id: u64, cur_session: u64, outcome: JobResult, did_timeout: bool): !void {
        if (_.session != cur_session) return;
        let active_idx: usize? = null;
        for (i of 0.._.active.items.len) {
            if (_.active.items[i].job_id == job_id) { active_idx = i; break; }
        }
        const idx = active_idx ?? return;
        const rec = _.active.orderedRemove(idx);
        if (_.pending > 0) _.pending -= 1;
        if (outcome.kind == .failed) {
            try _.events.append(_.alloc, QueueEvent { kind: .err, job_id: job_id, err_msg: outcome.err_msg });
            try _.end(outcome.err_msg);
            return;
        }
        if (!did_timeout) {
            if (ri := rec.result_index) {
                if (_.collect_results && ri < _.results.items.len) _.results.items[ri] = outcome.value;
            }
            try _.events.append(_.alloc, QueueEvent { kind: .success, job_id: job_id, result: outcome.value });
        }
        if (_.session == cur_session) {
            if (_.pending == 0 && _.jobs.items.len == 0) try _.done(null);
            else if (_.running) try _.startInternal();
        }
    }
}
