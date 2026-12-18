// Source: npm/async-mutex@0.5.0 (https://github.com/DirtyHairy/async-mutex, MIT) | Upstream LOC: 336 -> CP LOC: 338 (100.6%)
const std = @import("std");

pub const E_TIMEOUT: []const u8 = "timeout while waiting for mutex to become available";
pub const E_ALREADY_LOCKED: []const u8 = "mutex already locked";
pub const E_CANCELED: []const u8 = "request for lock canceled";

pub const MutexError = error{ InvalidWeight, AlreadyLocked, Canceled, Timeout, UnknownTicket };
pub const TicketState = enum { pending, acquired, released, canceled, timed_out };

pub struct AcquireTicket {
    id: u64,
    weight: i64,
    priority: i64,
    previous_value: i64 = 0,
    state: TicketState = .pending,
    err_msg: ([]const u8)? = null,
}

pub struct UnlockWaiter {
    id: u64,
    weight: i64,
    priority: i64,
    resolved: bool = false,
    timed_out: bool = false,
    err_msg: ([]const u8)? = null,
}

/// Weighted, priority-ordered Semaphore state machine (1:1 port of async-mutex Semaphore).
pub struct Semaphore {
    alloc: std.mem.Allocator,
    value: i64,
    cancel_error: []const u8,
    next_id: u64 = 1,
    queue: std.ArrayListUnmanaged(u64) = .empty,
    tickets: std.ArrayListUnmanaged(AcquireTicket) = .empty,
    waiters: std.ArrayListUnmanaged(UnlockWaiter) = .empty,

    pub static fn init(alloc: std.mem.Allocator, initial_value: i64): Semaphore {
        return Semaphore { alloc: alloc, value: initial_value, cancel_error: E_CANCELED };
    }

    pub static fn initWithCancelError(alloc: std.mem.Allocator, initial_value: i64, cancel_err: []const u8): Semaphore {
        return Semaphore { alloc: alloc, value: initial_value, cancel_error: cancel_err };
    }

    pub fn deinit(*_) {
        _.queue.deinit(_.alloc);
        _.tickets.deinit(_.alloc);
        _.waiters.deinit(_.alloc);
    }

    fn findTicketIdx(ticket_id: u64): usize? {
        for (i of 0.._.tickets.items.len) {
            if (_.tickets.items[i].id == ticket_id) return i;
        }
        return null;
    }

    fn findWaiterIdx(waiter_id: u64): usize? {
        for (i of 0.._.waiters.items.len) {
            if (_.waiters.items[i].id == waiter_id) return i;
        }
        return null;
    }

    fn queueInsertPos(priority: i64): usize {
        let idx: usize = _.queue.items.len;
        while (idx > 0) {
            idx -= 1;
            if (t_idx := _.findTicketIdx(_.queue.items[idx])) {
                if (priority <= _.tickets.items[t_idx].priority) return idx + 1;
            }
        }
        return 0;
    }

    fn couldLockImmediately(weight: i64, priority: i64): bool {
        if (weight > _.value) return false;
        if (_.queue.items.len == 0) return true;
        if (head_idx := _.findTicketIdx(_.queue.items[0])) {
            return _.tickets.items[head_idx].priority < priority;
        }
        return true;
    }

    fn dispatchTicket(*_, ticket_id: u64) {
        if (t_idx := _.findTicketIdx(ticket_id)) {
            if (_.tickets.items[t_idx].state != .pending) return;
            const prev = _.value;
            _.value -= _.tickets.items[t_idx].weight;
            _.tickets.items[t_idx].previous_value = prev;
            _.tickets.items[t_idx].state = .acquired;
        }
    }

    fn drainUnlockWaiters(*_) {
        if (_.value <= 0) return;
        const has_queued = _.queue.items.len > 0;
        let queued_priority: i64 = 0;
        if (has_queued) {
            if (head_idx := _.findTicketIdx(_.queue.items[0])) {
                queued_priority = _.tickets.items[head_idx].priority;
            }
        }
        for (i of 0.._.waiters.items.len) {
            if (_.waiters.items[i].resolved || _.waiters.items[i].timed_out) continue;
            if (_.waiters.items[i].weight > _.value) continue;
            if (!has_queued || _.waiters.items[i].priority > queued_priority) {
                _.waiters.items[i].resolved = true;
            }
        }
    }

    fn dispatchQueue(*_) {
        _.drainUnlockWaiters();
        while (_.queue.items.len > 0) {
            const head_id = _.queue.items[0];
            const head_idx = _.findTicketIdx(head_id) orelse {
                * = _.queue.orderedRemove(0);
                continue;
            };
            if (_.tickets.items[head_idx].state != .pending) {
                * = _.queue.orderedRemove(0);
                continue;
            }
            if (_.tickets.items[head_idx].weight > _.value) break;
            * = _.queue.orderedRemove(0);
            _.dispatchTicket(head_id);
            _.drainUnlockWaiters();
        }
    }

    /// Acquires `weight` permits with `priority` (higher priority runs earlier).
    pub fn acquire(*_, weight: i64, priority: i64): !u64 {
        if (weight <= 0) return MutexError.InvalidWeight;
        const id = _.next_id;
        _.next_id += 1;
        try _.tickets.append(_.alloc, AcquireTicket { id: id, weight: weight, priority: priority });
        const insert_pos = _.queueInsertPos(priority);
        if (insert_pos == 0 && weight <= _.value) {
            _.dispatchTicket(id);
        } else {
            try _.queue.insert(_.alloc, insert_pos, id);
        }
        return id;
    }

    /// Immediately acquires `weight` permits or fails with `MutexError.AlreadyLocked`.
    pub fn tryAcquire(*_, weight: i64): !u64 {
        if (weight <= 0) return MutexError.InvalidWeight;
        if (!_.couldLockImmediately(weight, 0)) return MutexError.AlreadyLocked;
        return try _.acquire(weight, 0);
    }

    /// Releases `weight` permits and dispatches queued waiters.
    pub fn release(*_, weight: i64): !void {
        if (weight <= 0) return MutexError.InvalidWeight;
        _.value += weight;
        _.dispatchQueue();
    }

    /// Idempotent per-ticket releaser (mirrors `_newReleaser`).
    pub fn releaseTicket(*_, ticket_id: u64): !void {
        const t_idx = _.findTicketIdx(ticket_id) orelse return MutexError.UnknownTicket;
        if (_.tickets.items[t_idx].state != .acquired) return;
        const w = _.tickets.items[t_idx].weight;
        _.tickets.items[t_idx].state = .released;
        try _.release(w);
    }

    pub fn isLocked(): bool { return _.value <= 0; }
    pub fn getValue(): i64 { return _.value; }
    pub fn pendingCount(): usize { return _.queue.items.len; }

    pub fn setValue(*_, new_val: i64) {
        _.value = new_val;
        _.dispatchQueue();
    }

    pub fn waitForUnlock(*_, weight: i64, priority: i64): !u64 {
        if (weight <= 0) return MutexError.InvalidWeight;
        const id = _.next_id;
        _.next_id += 1;
        try _.waiters.append(_.alloc, UnlockWaiter {
            id: id,
            weight: weight,
            priority: priority,
            resolved: _.couldLockImmediately(weight, priority),
        });
        return id;
    }

    pub fn cancel(*_) {
        for (tid of _.queue.items) {
            if (t_idx := _.findTicketIdx(tid)) {
                if (_.tickets.items[t_idx].state == .pending) {
                    _.tickets.items[t_idx].state = .canceled;
                    _.tickets.items[t_idx].err_msg = _.cancel_error;
                }
            }
        }
        _.queue.clearRetainingCapacity();
    }

    pub fn getTicket(ticket_id: u64): AcquireTicket? {
        if (t_idx := _.findTicketIdx(ticket_id)) return _.tickets.items[t_idx];
        return null;
    }

    pub fn getWaiter(waiter_id: u64): UnlockWaiter? {
        if (w_idx := _.findWaiterIdx(waiter_id)) return _.waiters.items[w_idx];
        return null;
    }

    pub fn runExclusive(*_, comptime R: type, comptime Ctx: type, ctx: Ctx, callback: *const fn (Ctx, i64) R, weight: i64, priority: i64): !R {
        if (weight <= 0) return MutexError.InvalidWeight;
        if (!_.couldLockImmediately(weight, priority)) return MutexError.AlreadyLocked;
        const tid = try _.acquire(weight, priority);
        defer _.releaseTicket(tid) catch {};
        const prev = _.getTicket(tid).?.previous_value;
        return callback(ctx, prev);
    }
}

/// Exclusive binary Mutex built on top of `Semaphore(1)` (1:1 port of async-mutex Mutex).
pub struct Mutex {
    sem: Semaphore,

    pub static fn init(alloc: std.mem.Allocator): Mutex {
        return Mutex { sem: Semaphore.init(alloc, 1) };
    }

    pub static fn initWithCancelError(alloc: std.mem.Allocator, cancel_err: []const u8): Mutex {
        return Mutex { sem: Semaphore.initWithCancelError(alloc, 1, cancel_err) };
    }

    pub fn deinit(*_) { _.sem.deinit(); }
    pub fn acquire(*_, priority: i64): !u64 { return try _.sem.acquire(1, priority); }
    pub fn tryAcquire(*_): !u64 { return try _.sem.tryAcquire(1); }
    pub fn release(*_) { if (_.sem.isLocked()) _.sem.release(1) catch {}; }
    pub fn releaseTicket(*_, ticket_id: u64): !void { try _.sem.releaseTicket(ticket_id); }
    pub fn isLocked(): bool { return _.sem.isLocked(); }
    pub fn waitForUnlock(*_, priority: i64): !u64 { return try _.sem.waitForUnlock(1, priority); }
    pub fn cancel(*_) { _.sem.cancel(); }
    pub fn getTicket(ticket_id: u64): AcquireTicket? { return _.sem.getTicket(ticket_id); }
    pub fn getWaiter(waiter_id: u64): UnlockWaiter? { return _.sem.getWaiter(waiter_id); }
    pub fn pendingCount(): usize { return _.sem.pendingCount(); }

    pub fn runExclusive(*_, comptime R: type, comptime Ctx: type, ctx: Ctx, callback: *const fn (Ctx) R, priority: i64): !R {
        if (!_.sem.couldLockImmediately(1, priority)) return MutexError.AlreadyLocked;
        const tid = try _.sem.acquire(1, priority);
        defer _.sem.releaseTicket(tid) catch {};
        return callback(ctx);
    }
}

pub struct DeadlineEntry {
    id: u64,
    is_waiter: bool,
    deadline_ms: u64,
    err_msg: []const u8,
}

/// Deadline tracker implementing `withTimeout` semantics over a `Semaphore` or `Mutex`.
pub struct TimeoutGuard {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(DeadlineEntry) = .empty,

    pub static fn init(alloc: std.mem.Allocator): TimeoutGuard {
        return TimeoutGuard { alloc: alloc };
    }

    pub fn deinit(*_) { _.entries.deinit(_.alloc); }

    pub fn acquireWithTimeout(*_, sem: *Semaphore, weight: i64, priority: i64, now_ms: u64, timeout_ms: u64, timeout_err: []const u8): !u64 {
        const tid = try sem.acquire(weight, priority);
        if (t := sem.getTicket(tid)) {
            if (t.state == .pending) {
                try _.entries.append(_.alloc, DeadlineEntry {
                    id: tid,
                    is_waiter: false,
                    deadline_ms: now_ms + timeout_ms,
                    err_msg: timeout_err,
                });
            }
        }
        return tid;
    }

    pub fn waitForUnlockWithTimeout(*_, sem: *Semaphore, weight: i64, priority: i64, now_ms: u64, timeout_ms: u64, timeout_err: []const u8): !u64 {
        const wid = try sem.waitForUnlock(weight, priority);
        if (w := sem.getWaiter(wid)) {
            if (!w.resolved) {
                try _.entries.append(_.alloc, DeadlineEntry {
                    id: wid,
                    is_waiter: true,
                    deadline_ms: now_ms + timeout_ms,
                    err_msg: timeout_err,
                });
            }
        }
        return wid;
    }

    /// Expires any pending tickets or unlock waiters whose deadline <= `now_ms`.
    pub fn pollTimeouts(*_, sem: *Semaphore, now_ms: u64): usize {
        let expired: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (now_ms >= e.deadline_ms) {
                if (e.is_waiter) {
                    if (w_idx := sem.findWaiterIdx(e.id)) {
                        if (!sem.waiters.items[w_idx].resolved && !sem.waiters.items[w_idx].timed_out) {
                            sem.waiters.items[w_idx].timed_out = true;
                            sem.waiters.items[w_idx].err_msg = e.err_msg;
                            expired += 1;
                        }
                    }
                } else {
                    if (t_idx := sem.findTicketIdx(e.id)) {
                        if (sem.tickets.items[t_idx].state == .pending) {
                            sem.tickets.items[t_idx].state = .timed_out;
                            sem.tickets.items[t_idx].err_msg = e.err_msg;
                            expired += 1;
                        }
                    }
                }
                * = _.entries.orderedRemove(i);
            } else {
                i += 1;
            }
        }
        sem.dispatchQueue();
        return expired;
    }
}
