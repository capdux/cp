// Type definitions for CP

export class TaskOutcome {
    kind: TaskKind,
    value: i64,
    err_msg: (&[]u8)?,
    fn ok(v: i64): TaskOutcome;
    fn fail(msg: &[]u8): TaskOutcome;
    fn pending(): TaskOutcome;
}

export class AsyncLockOptions {
    timeout: u64,
    max_occupation_time: u64,
    max_execution_time: u64,
    max_pending: usize,
    domain_reentrant: bool,
    has_domain_support: bool,
}

export class AcquireOptions {
    timeout: u64?,
    max_occupation_time: u64?,
    max_execution_time: u64?,
    max_pending: usize?,
    skip_queue: bool,
    domain_id: u64?,
}

export class Ticket {
    id: u64,
    key: &[]u8,
    status: TicketStatus,
    value: i64,
    err_msg: (&[]u8)?,
    locked: bool,
    domain_id: u64?,
    task_fn: TaskFn,
    ctx: usize,
    queue_deadline: u64?,
    occupation_deadline: u64?,
    execution_deadline: u64?,
    max_execution_time: u64,
}

export class KeyQueue {
    key: []u8,
    active_ticket: u64?,
    active_domain: u64?,
    waiting: std.ArrayListUnmanaged(u64),
}

export class AcquireResult {
    ticket_id: u64,
    status: TicketStatus,
    value: i64,
    err_msg: (&[]u8)?,
}

export class AsyncLock {
    alloc: std.mem.Allocator,
    timeout: u64,
    max_occupation_time: u64,
    max_execution_time: u64,
    max_pending: usize,
    domain_reentrant: bool,
    now_ms: u64,
    next_ticket_id: u64,
    queues: std.ArrayListUnmanaged(KeyQueue),
    tickets: std.ArrayListUnmanaged(Ticket),
    fn init(alloc: std.mem.Allocator, opts: AsyncLockOptions): AsyncLock ! LockError;
    fn deinit(_: auto);
    fn isBusy(key: (&[]u8)?): bool;
    fn pendingCount(key: &[]u8): usize;
    fn getTicket(ticket_id: u64): Ticket?;
    fn findQueueIndex(key: &[]u8): usize?;
    fn findTicketIndex(ticket_id: u64): usize?;
    fn isSameDomain(qidx: usize, domain_id: u64?): bool;
    fn acquire(_: auto, key: &[]u8, task_fn: TaskFn, ctx: usize, opts: AcquireOptions): AcquireResult ! LockError;
    fn acquireBatch(_: auto, keys: &[]&[]u8, task_fn: TaskFn, ctx: usize, opts: AcquireOptions): AcquireResult ! LockError;
    fn execTicket(_: auto, tid: u64, locked: bool): void ! LockError;
    fn release(_: auto, ticket_id: u64, outcome: TaskOutcome): bool ! LockError;
    fn advanceTime(_: auto, delta_ms: u64): void ! LockError;
    fn doneTicket(_: auto, tid: u64, locked: bool, outcome: TaskOutcome): void ! LockError;
    fn resultForTicket(tid: u64): AcquireResult;
}

