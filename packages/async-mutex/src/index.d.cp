// Type definitions for CP

export class AcquireTicket {
    id: u64,
    weight: i64,
    priority: i64,
    previous_value: i64,
    state: TicketState,
    err_msg: (&[]u8)?,
}

export class UnlockWaiter {
    id: u64,
    weight: i64,
    priority: i64,
    resolved: bool,
    timed_out: bool,
    err_msg: (&[]u8)?,
}

export class Semaphore {
    alloc: std.mem.Allocator,
    value: i64,
    cancel_error: &[]u8,
    next_id: u64,
    queue: std.ArrayListUnmanaged(u64),
    tickets: std.ArrayListUnmanaged(AcquireTicket),
    waiters: std.ArrayListUnmanaged(UnlockWaiter),
    fn init(alloc: std.mem.Allocator, initial_value: i64): Semaphore;
    fn initWithCancelError(alloc: std.mem.Allocator, initial_value: i64, cancel_err: &[]u8): Semaphore;
    fn deinit(_: auto);
    fn findTicketIdx(ticket_id: u64): usize?;
    fn findWaiterIdx(waiter_id: u64): usize?;
    fn queueInsertPos(priority: i64): usize;
    fn couldLockImmediately(weight: i64, priority: i64): bool;
    fn dispatchTicket(_: auto, ticket_id: u64);
    fn drainUnlockWaiters(_: auto);
    fn dispatchQueue(_: auto);
    fn acquire(_: auto, weight: i64, priority: i64): !u64;
    fn tryAcquire(_: auto, weight: i64): !u64;
    fn release(_: auto, weight: i64): !void;
    fn releaseTicket(_: auto, ticket_id: u64): !void;
    fn isLocked(): bool;
    fn getValue(): i64;
    fn pendingCount(): usize;
    fn setValue(_: auto, new_val: i64);
    fn waitForUnlock(_: auto, weight: i64, priority: i64): !u64;
    fn cancel(_: auto);
    fn getTicket(ticket_id: u64): AcquireTicket?;
    fn getWaiter(waiter_id: u64): UnlockWaiter?;
    fn runExclusive(_: auto, comptime R: type, comptime Ctx: type, ctx: Ctx, callback: &(Ctx, i64) => R, weight: i64, priority: i64): !R;
}

export class Mutex {
    sem: Semaphore,
    fn init(alloc: std.mem.Allocator): Mutex;
    fn initWithCancelError(alloc: std.mem.Allocator, cancel_err: &[]u8): Mutex;
    fn deinit(_: auto);
    fn acquire(_: auto, priority: i64): !u64;
    fn tryAcquire(_: auto): !u64;
    fn release(_: auto);
    fn releaseTicket(_: auto, ticket_id: u64): !void;
    fn isLocked(): bool;
    fn waitForUnlock(_: auto, priority: i64): !u64;
    fn cancel(_: auto);
    fn getTicket(ticket_id: u64): AcquireTicket?;
    fn getWaiter(waiter_id: u64): UnlockWaiter?;
    fn pendingCount(): usize;
    fn runExclusive(_: auto, comptime R: type, comptime Ctx: type, ctx: Ctx, callback: &(Ctx) => R, priority: i64): !R;
}

export class DeadlineEntry {
    id: u64,
    is_waiter: bool,
    deadline_ms: u64,
    err_msg: &[]u8,
}

export class TimeoutGuard {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(DeadlineEntry),
    fn init(alloc: std.mem.Allocator): TimeoutGuard;
    fn deinit(_: auto);
    fn acquireWithTimeout(_: auto, sem: &mut Semaphore, weight: i64, priority: i64, now_ms: u64, timeout_ms: u64, timeout_err: &[]u8): !u64;
    fn waitForUnlockWithTimeout(_: auto, sem: &mut Semaphore, weight: i64, priority: i64, now_ms: u64, timeout_ms: u64, timeout_err: &[]u8): !u64;
    fn pollTimeouts(_: auto, sem: &mut Semaphore, now_ms: u64): usize;
}

