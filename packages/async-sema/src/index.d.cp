// Type definitions for CP

export fn pow2AtLeast(n_in: usize): usize;
export fn getCapacity(cap: usize): usize;
export class Deque {
    buf: []u64,
    cap: usize,
    length: usize,
    front: usize,
    fn init(alloc: std.mem.Allocator, initial_cap: usize): !Deque;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn peekFront(): u64?;
    fn push(_: auto, alloc: std.mem.Allocator, item: u64): !usize;
    fn pop(_: auto): u64?;
    fn shift(_: auto): u64?;
    fn resizeTo(_: auto, alloc: std.mem.Allocator, new_cap: usize): !void;
}

export class SemaOptions {
    init_fn: InitTokenFn?,
    pause_fn: HookFn?,
    resume_fn: HookFn?,
    capacity: usize,
}

export class AcquireOutcome {
    acquired: bool,
    token: u64,
}

export class ReleaseOutcome {
    handed_to_waiter: bool,
    waiter_id: u64,
    token: u64,
}

export class Sema {
    alloc: std.mem.Allocator,
    nr_tokens: usize,
    free: Deque,
    waiting: Deque,
    no_tokens: bool,
    pause_fn: HookFn?,
    resume_fn: HookFn?,
    paused: bool,
    fn init(alloc: std.mem.Allocator, nr: usize, opts: SemaOptions): !Sema;
    fn deinit(_: auto);
    fn tryAcquire(_: auto): u64?;
    fn acquire(_: auto, waiter_id: u64): !AcquireOutcome;
    fn release(_: auto, token: u64): !ReleaseOutcome;
    fn drain(_: auto, out: []u64): usize;
    fn nrWaiting(): usize;
    fn nrFree(): usize;
    fn isPaused(): bool;
}

export class RateLimitOptions {
    time_unit_ms: u64,
    uniform_distribution: bool,
}

export class RateLimit {
    alloc: std.mem.Allocator,
    max_tokens: usize,
    delay_ms: u64,
    releases: Deque,
    fn init(alloc: std.mem.Allocator, rps: usize, opts: RateLimitOptions): !RateLimit;
    fn deinit(_: auto);
    fn purgeExpired(_: auto, now_ms: u64);
    fn availableAt(_: auto, now_ms: u64): usize;
    fn tryAcquireAt(_: auto, now_ms: u64): !bool;
    fn waitTimeMs(_: auto, now_ms: u64): u64;
}

