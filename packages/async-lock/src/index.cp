// Source: npm/async-lock@1.5.0 (git+https://github.com/rogierschouten/async-lock.git, MIT) | Upstream LOC: 323 -> CP LOC: 336 (104.0%)
const std = @import("std");

import { ManagedVec } from "cap:col";

pub const DEFAULT_TIMEOUT: u64 = 0;
pub const DEFAULT_MAX_OCCUPATION_TIME: u64 = 0;
pub const DEFAULT_MAX_EXECUTION_TIME: u64 = 0;
pub const DEFAULT_MAX_PENDING: usize = 1000;

pub const LockError = error{
    TooManyPending,
    TimedOut,
    MaxOccupationTimeExceeded,
    MaxExecutionTimeExceeded,
    DomainNotSupported,
    OutOfMemory,
};

pub const TaskKind = enum { ok, failed, deferred };
pub const TicketStatus = enum { queued, running, resolved, rejected };

pub struct TaskOutcome {
    kind: TaskKind = .ok,
    value: i64 = 0,
    err_msg: ([]const u8)? = null,
    pub static fn ok(v: i64): TaskOutcome { return TaskOutcome { kind: .ok, value: v }; }
    pub static fn fail(msg: []const u8): TaskOutcome { return TaskOutcome { kind: .failed, err_msg: msg }; }
    pub static fn pending(): TaskOutcome { return TaskOutcome { kind: .deferred }; }
}

pub const TaskFn = *const fn (ctx: usize) TaskOutcome;

pub struct AsyncLockOptions {
    timeout: u64 = DEFAULT_TIMEOUT,
    max_occupation_time: u64 = DEFAULT_MAX_OCCUPATION_TIME,
    max_execution_time: u64 = DEFAULT_MAX_EXECUTION_TIME,
    max_pending: usize = DEFAULT_MAX_PENDING,
    domain_reentrant: bool = false,
    has_domain_support: bool = true,
}

pub struct AcquireOptions {
    timeout: u64? = null,
    max_occupation_time: u64? = null,
    max_execution_time: u64? = null,
    max_pending: usize? = null,
    skip_queue: bool = false,
    domain_id: u64? = null,
}

pub struct Ticket {
    id: u64,
    key: []const u8,
    status: TicketStatus = .queued,
    value: i64 = 0,
    err_msg: ([]const u8)? = null,
    locked: bool = true,
    domain_id: u64? = null,
    task_fn: TaskFn,
    ctx: usize = 0,
    queue_deadline: u64? = null,
    occupation_deadline: u64? = null,
    execution_deadline: u64? = null,
    max_execution_time: u64 = 0,
}

struct KeyQueue {
    key: []u8,
    active_ticket: u64? = null,
    active_domain: u64? = null,
    waiting: std.ArrayListUnmanaged(u64) = .empty,
}

pub struct AcquireResult {
    ticket_id: u64,
    status: TicketStatus,
    value: i64 = 0,
    err_msg: ([]const u8)? = null,
}

pub struct AsyncLock {
    alloc: std.mem.Allocator,
    timeout: u64,
    max_occupation_time: u64,
    max_execution_time: u64,
    max_pending: usize,
    domain_reentrant: bool,
    now_ms: u64 = 0,
    next_ticket_id: u64 = 1,
    queues: std.ArrayListUnmanaged(KeyQueue) = .empty,
    tickets: std.ArrayListUnmanaged(Ticket) = .empty,

    pub static fn init(alloc: std.mem.Allocator, opts: AsyncLockOptions): LockError!AsyncLock {
        if (opts.domain_reentrant && !opts.has_domain_support) return LockError.DomainNotSupported;
        return AsyncLock {
            alloc: alloc,
            timeout: opts.timeout,
            max_occupation_time: opts.max_occupation_time,
            max_execution_time: opts.max_execution_time,
            max_pending: opts.max_pending,
            domain_reentrant: opts.domain_reentrant,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.queues.items.len) {
            unsafe { _.alloc.free(_.queues.items[i].key); }
            _.queues.items[i].waiting.deinit(_.alloc);
        }
        _.queues.deinit(_.alloc);
        _.tickets.deinit(_.alloc);
    }

    pub fn isBusy(key: ([]const u8)?): bool {
        if (k := key) return _.findQueueIndex(k) != null;
        return _.queues.items.len > 0;
    }

    pub fn pendingCount(key: []const u8): usize {
        const qidx = _.findQueueIndex(key) ?? return 0;
        return _.queues.items[qidx].waiting.items.len;
    }

    pub fn getTicket(ticket_id: u64): Ticket? {
        for (t of _.tickets.items) {
            if (t.id == ticket_id) return t;
        }
        return null;
    }

    fn findQueueIndex(key: []const u8): usize? {
        for (i of 0.._.queues.items.len) {
            if (std.mem.eql(u8, _.queues.items[i].key, key)) return i;
        }
        return null;
    }

    fn findTicketIndex(ticket_id: u64): usize? {
        for (i of 0.._.tickets.items.len) {
            if (_.tickets.items[i].id == ticket_id) return i;
        }
        return null;
    }

    fn isSameDomain(qidx: usize, domain_id: u64?): bool {
        if (!_.domain_reentrant || domain_id == null) return false;
        const active = _.queues.items[qidx].active_domain ?? return false;
        return active == domain_id.?;
    }

    pub fn acquire(*_, key: []const u8, task_fn: TaskFn, ctx: usize, opts: AcquireOptions): LockError!AcquireResult {
        const eff_max_pending = opts.max_pending ?? _.max_pending;
        const eff_timeout = opts.timeout ?? _.timeout;
        const eff_max_occ = opts.max_occupation_time ?? _.max_occupation_time;
        const eff_max_exec = opts.max_execution_time ?? _.max_execution_time;

        const tid = _.next_ticket_id;
        _.next_ticket_id += 1;
        const occ_dl: u64? = if (eff_max_occ > 0) _.now_ms + eff_max_occ else null;
        const qidx_opt = _.findQueueIndex(key);

        if (qidx_opt == null) {
            const key_copy = try unsafe { _.alloc.dupe(u8, key) };
            errdefer { unsafe { _.alloc.free(key_copy); } }
            try _.queues.append(_.alloc, KeyQueue { key: key_copy, active_ticket: tid });
            try _.tickets.append(_.alloc, Ticket {
                id: tid, key: key_copy, status: .running, locked: true,
                domain_id: opts.domain_id, task_fn: task_fn, ctx: ctx,
                occupation_deadline: occ_dl, max_execution_time: eff_max_exec,
            });
            try _.execTicket(tid, true);
            return _.resultForTicket(tid);
        }

        const qidx = qidx_opt.?;
        const key_ref = _.queues.items[qidx].key;
        if (_.isSameDomain(qidx, opts.domain_id)) {
            try _.tickets.append(_.alloc, Ticket {
                id: tid, key: key_ref, status: .running, locked: false,
                domain_id: opts.domain_id, task_fn: task_fn, ctx: ctx,
                occupation_deadline: occ_dl, max_execution_time: eff_max_exec,
            });
            try _.execTicket(tid, false);
            return _.resultForTicket(tid);
        }

        if (_.queues.items[qidx].waiting.items.len >= eff_max_pending) return LockError.TooManyPending;

        const q_dl: u64? = if (eff_timeout > 0) _.now_ms + eff_timeout else null;
        try _.tickets.append(_.alloc, Ticket {
            id: tid, key: key_ref, status: .queued, locked: true,
            domain_id: opts.domain_id, task_fn: task_fn, ctx: ctx,
            queue_deadline: q_dl, occupation_deadline: occ_dl, max_execution_time: eff_max_exec,
        });
        if (opts.skip_queue) try _.queues.items[qidx].waiting.insert(_.alloc, 0, tid);
        else try _.queues.items[qidx].waiting.append(_.alloc, tid);
        return _.resultForTicket(tid);
    }

    pub fn acquireBatch(*_, keys: []const []const u8, task_fn: TaskFn, ctx: usize, opts: AcquireOptions): LockError!AcquireResult {
        let unique = ManagedVec<[]const u8>.init(_.alloc);
        for (k of keys) {
            let dup = false;
            for (u of unique.items) {
                if (std.mem.eql(u8, u, k)) { dup = true; break; }
            }
            if (!dup) try unique.push(k);
        }
        if (unique.items.len == 0) {
            const outcome = @call(.auto, task_fn, .{ ctx });
            return AcquireResult {
                ticket_id: 0,
                status: if (outcome.kind == .failed) .rejected else .resolved,
                value: outcome.value,
                err_msg: outcome.err_msg,
            };
        }
        const eff_max_pending = opts.max_pending ?? _.max_pending;
        for (k of unique.items) {
            if (qidx := _.findQueueIndex(k)) {
                if (!_.isSameDomain(qidx, opts.domain_id) && _.queues.items[qidx].waiting.items.len >= eff_max_pending) {
                    return LockError.TooManyPending;
                }
            }
        }
        return try _.acquire(unique.items[0], task_fn, ctx, opts);
    }

    fn execTicket(*_, tid: u64, locked: bool): LockError!void {
        const tidx = _.findTicketIndex(tid) ?? return;
        if (_.tickets.items[tidx].status == .resolved || _.tickets.items[tidx].status == .rejected) {
            try _.doneTicket(tid, locked, TaskOutcome.ok(0));
            return;
        }
        _.tickets.items[tidx].status = .running;
        _.tickets.items[tidx].queue_deadline = null;
        if (_.tickets.items[tidx].max_execution_time > 0) {
            _.tickets.items[tidx].execution_deadline = _.now_ms + _.tickets.items[tidx].max_execution_time;
        }
        const key = _.tickets.items[tidx].key;
        if (_.domain_reentrant && locked) {
            if (qidx := _.findQueueIndex(key)) _.queues.items[qidx].active_domain = _.tickets.items[tidx].domain_id;
        }
        const outcome = @call(.auto, _.tickets.items[tidx].task_fn, .{ _.tickets.items[tidx].ctx });
        if (outcome.kind != .deferred) try _.doneTicket(tid, locked, outcome);
    }

    pub fn release(*_, ticket_id: u64, outcome: TaskOutcome): LockError!bool {
        const tidx = _.findTicketIndex(ticket_id) ?? return false;
        if (_.tickets.items[tidx].status != .running) return false;
        try _.doneTicket(ticket_id, _.tickets.items[tidx].locked, outcome);
        return true;
    }

    pub fn advanceTime(*_, delta_ms: u64): LockError!void {
        _.now_ms += delta_ms;
        let i: usize = 0;
        while (i < _.tickets.items.len) {
            const st = _.tickets.items[i].status;
            const tid = _.tickets.items[i].id;
            const locked = _.tickets.items[i].locked;
            if (st == .queued) {
                if (dl := _.tickets.items[i].queue_deadline) {
                    if (_.now_ms >= dl) {
                        _.tickets.items[i].status = .rejected;
                        _.tickets.items[i].err_msg = "async-lock timed out in queue";
                        _.tickets.items[i].queue_deadline = null;
                        i += 1;
                        continue;
                    }
                }
            }
            if (st == .queued || st == .running) {
                if (occ := _.tickets.items[i].occupation_deadline) {
                    if (_.now_ms >= occ) {
                        _.tickets.items[i].occupation_deadline = null;
                        try _.doneTicket(tid, false, TaskOutcome.fail("Maximum occupation time is exceeded"));
                        i += 1;
                        continue;
                    }
                }
            }
            if (st == .running) {
                if (ex := _.tickets.items[i].execution_deadline) {
                    if (_.now_ms >= ex) {
                        _.tickets.items[i].execution_deadline = null;
                        try _.doneTicket(tid, locked, TaskOutcome.fail("Maximum execution time is exceeded"));
                        i += 1;
                        continue;
                    }
                }
            }
            i += 1;
        }
    }

    fn doneTicket(*_, tid: u64, locked: bool, outcome: TaskOutcome): LockError!void {
        const tidx = _.findTicketIndex(tid) ?? return;
        const key = _.tickets.items[tidx].key;
        _.tickets.items[tidx].occupation_deadline = null;
        _.tickets.items[tidx].execution_deadline = null;
        if (_.tickets.items[tidx].status != .resolved && _.tickets.items[tidx].status != .rejected) {
            if (outcome.kind == .failed) {
                _.tickets.items[tidx].status = .rejected;
                _.tickets.items[tidx].err_msg = outcome.err_msg;
            } else {
                _.tickets.items[tidx].status = .resolved;
                _.tickets.items[tidx].value = outcome.value;
            }
        }
        if (!locked) return;
        const qidx = _.findQueueIndex(key) ?? return;
        _.queues.items[qidx].active_domain = null;
        _.queues.items[qidx].active_ticket = null;

        while (_.queues.items[qidx].waiting.items.len > 0) {
            const next_tid = _.queues.items[qidx].waiting.orderedRemove(0);
            if (ntidx := _.findTicketIndex(next_tid)) {
                if (_.tickets.items[ntidx].status == .rejected) continue;
            }
            _.queues.items[qidx].active_ticket = next_tid;
            try _.execTicket(next_tid, true);
            return;
        }
        if (_.queues.items[qidx].waiting.items.len == 0 && _.queues.items[qidx].active_ticket == null) {
            let removed = _.queues.orderedRemove(qidx);
            unsafe { _.alloc.free(removed.key); }
            removed.waiting.deinit(_.alloc);
        }
    }

    fn resultForTicket(tid: u64): AcquireResult {
        const t = _.getTicket(tid).?;
        return AcquireResult { ticket_id: t.id, status: t.status, value: t.value, err_msg: t.err_msg };
    }
}
