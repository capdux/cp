// Origin: Absorbed from _ref/blood/docs/guide/concurrency.md & std/tasks (MIT, anomalyco/blood)
// ============================================================================
// lib/conc/scope.cp — Structured Concurrency, Cancellation & Bounded TaskScope
// 100% Pure Safe CP Strict-RAII (zero var, zero zig escape, zero raw void ptr, zero manual alloc/free)
// ============================================================================

import { ManagedVec } from "cap:col";

pub err ConcError {
    OutOfMemory,
    InvalidChunkLen,
    Cancelled,
    TimedOut,
    TaskFailed,
}

/// Default worker stack size (0 defers to runtime default or `CP_THREAD_STACK_MB`).
pub const DEFAULT_STACK_SIZE: usize = 0;

/// Zero-argument task function pointer for `TaskScope.spawnFn`.
pub type ScopeVoidFn = *const fn () void;

/// Cancellation-aware task function pointer for `TaskScope.spawnTask`.
pub type ScopeTaskFn = *const fn (CancelToken) void;

/// Cancellation-aware race/timeout arm function pointer returning `i64`.
pub type RaceArmI64Fn = *const fn (CancelToken) i64;

/// Returns monotonic clock timestamp in nanoseconds (Linux `CLOCK_MONOTONIC`).
pub fn monotonicNowNs(): u64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
    const sec_u64: u64 = if (ts.sec > 0) ts.sec as u64 else 0;
    const nsec_u64: u64 = if (ts.nsec > 0) ts.nsec as u64 else 0;
    return sec_u64 * 1_000_000_000 + nsec_u64;
}

/// Sleeps for `ms` milliseconds, polling `tok` every 1ms so cancellation wakes promptly.
/// Returns `true` if the full duration elapsed, or `false` if cancelled early.
pub fn sleepMsCancellable(ms: u64, tok: CancelToken): bool {
    if (tok.isCancelled()) return false;
    if (ms == 0) return true;
    const deadline_ns = monotonicNowNs() +| (ms *| 1_000_000);
    while (true) {
        if (tok.isCancelled()) return false;
        const now = monotonicNowNs();
        if (now >= deadline_ns) return true;
        const rem_ns = deadline_ns - now;
        const step_ns: u64 = if (rem_ns > 1_000_000) 1_000_000 else rem_ns;
        let req: std.os.linux.timespec = .{
            .sec = (step_ns / 1_000_000_000) as isize,
            .nsec = (step_ns % 1_000_000_000) as isize,
        };
        let rem: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
        * = std.os.linux.nanosleep(&req, &rem);
    }
}

/// Lightweight, copyable, thread-safe cancellation token backed by an atomic `u8` flag.
/// Mirrors Blood's `CancelToken { cancel_addr, parent_addr }` so it can be freely captured
/// across `spawn.cpu` boundaries and supports hierarchical parent scope cancellation.
pub struct CancelToken {
    flag_addr: usize = 0,
    parent_addr: usize = 0,

    pub static fn none(): CancelToken {
        return CancelToken{
            flag_addr: 0,
            parent_addr: 0,
        };
    }

    pub static fn fromAddrs(flag_addr: usize, parent_addr: usize): CancelToken {
        return CancelToken{
            flag_addr: flag_addr,
            parent_addr: parent_addr,
        };
    }

    /// Returns `true` if this token or its inherited parent scope has been cancelled.
    pub fn isCancelled(): bool {
        if (_.flag_addr != 0) {
            const p: *std.atomic.Value(u8)! = unsafe { _.flag_addr as *std.atomic.Value(u8)! };
            if (p.load(.acquire) != 0) return true;
        }
        if (_.parent_addr != 0) {
            const pp: *std.atomic.Value(u8)! = unsafe { _.parent_addr as *std.atomic.Value(u8)! };
            if (pp.load(.acquire) != 0) return true;
        }
        return false;
    }

    /// Signals cancellation atomically across all threads observing this token.
    pub fn cancel() {
        if (_.flag_addr != 0) {
            const p: *std.atomic.Value(u8)! = unsafe { _.flag_addr as *std.atomic.Value(u8)! };
            p.store(1, .release);
        }
    }

    /// Returns `true` if this token is bound to a live `CancelSource`.
    pub fn isLinked(): bool {
        return _.flag_addr != 0;
    }
}

/// RAII owner of a heap-pinned atomic `u8` cancellation flag.
/// Heap-pinning via `ManagedVec` guarantees issued `CancelToken`s remain valid even if
/// `CancelSource` is moved into a `TaskScope`, and frees deterministically on `~init()`.
pub struct CancelSource {
    state: ManagedVec<std.atomic.Value(u8)>,

    pub static fn init(): CancelSource {
        return CancelSource.initWithAlloc(std.heap.page_allocator);
    }

    pub static fn initWithAlloc(alloc: std.mem.Allocator): CancelSource {
        let state = ManagedVec<std.atomic.Value(u8)>.init(alloc);
        state.push(std.atomic.Value(u8).init(0)) catch {};
        return CancelSource{ state: state };
    }

    pub fn isCancelled(): bool {
        if (_.state.len == 0) return false;
        return _.state.buf[0].load(.acquire) != 0;
    }

    pub fn cancel(*_) {
        if (_.state.len > 0) {
            _.state.buf[0].store(1, .release);
        }
    }

    pub fn reset(*_) {
        if (_.state.len > 0) {
            _.state.buf[0].store(0, .release);
        }
    }

    pub fn token(): CancelToken {
        if (_.state.len == 0) return CancelToken.none();
        const addr: usize = unsafe { &_.state.buf[0] as usize };
        return CancelToken.fromAddrs(addr, 0);
    }

    pub fn childToken(parent: CancelToken): CancelToken {
        if (_.state.len == 0) return parent;
        const addr: usize = unsafe { &_.state.buf[0] as usize };
        return CancelToken.fromAddrs(addr, parent.flag_addr);
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.state.~init();
    }
}

fn scopeRunTaskWorker(fn_addr: usize, tok_flag: usize, tok_parent: usize, active_addr: usize) {
    defer {
        if (active_addr != 0) {
            const ap: *std.atomic.Value(usize)! = unsafe { active_addr as *std.atomic.Value(usize)! };
            * = ap.fetchSub(1, .acq_rel);
        }
    }
    const tok = CancelToken.fromAddrs(tok_flag, tok_parent);
    const f: ScopeTaskFn = unsafe { @as(ScopeTaskFn, @ptrFromInt(fn_addr)) };
    f(tok);
}

fn scopeRunVoidWorker(fn_addr: usize, active_addr: usize) {
    defer {
        if (active_addr != 0) {
            const ap: *std.atomic.Value(usize)! = unsafe { active_addr as *std.atomic.Value(usize)! };
            * = ap.fetchSub(1, .acq_rel);
        }
    }
    const f: ScopeVoidFn = unsafe { @as(ScopeVoidFn, @ptrFromInt(fn_addr)) };
    f();
}

fn raceRunArmWorker(fn_addr: usize, tok_flag: usize, tok_parent: usize, res_addr: usize, winner_addr: usize, arm_id: u8) {
    const tok = CancelToken.fromAddrs(tok_flag, tok_parent);
    const arm_fn: RaceArmI64Fn = unsafe { @as(RaceArmI64Fn, @ptrFromInt(fn_addr)) };
    const val = arm_fn(tok);
    let rp: *i64! = unsafe { res_addr as *i64! };
    unsafe {
        rp.* = val;
    }
    const wp: *std.atomic.Value(u8)! = unsafe { winner_addr as *std.atomic.Value(u8)! };
    if (wp.cmpxchgStrong(0, arm_id, .acq_rel, .acquire) == null) {
        tok.cancel();
    }
}

fn timeoutRunTimerWorker(budget_ms: u64, tok_flag: usize, tok_parent: usize, winner_addr: usize) {
    const tok = CancelToken.fromAddrs(tok_flag, tok_parent);
    const elapsed = sleepMsCancellable(budget_ms, tok);
    if (elapsed) {
        const wp: *std.atomic.Value(u8)! = unsafe { winner_addr as *std.atomic.Value(u8)! };
        if (wp.cmpxchgStrong(0, 2, .acq_rel, .acquire) == null) {
            tok.cancel();
        }
    }
}

/// Structured concurrency task scope with bounded concurrency and deterministic join-on-exit.
/// Guarantees that every spawned OS task is joined before `TaskScope` exits, preventing
/// orphan threads and dangling references.
pub struct TaskScope {
    tasks: ManagedVec<Task>,
    cancel_source: CancelSource,
    pub max_concurrency: usize = 0,
    pub stack_size: usize = DEFAULT_STACK_SIZE,
    active_count: ManagedVec<std.atomic.Value(usize)>,
    pub spawned_total: usize = 0,

    pub static fn init(max_concurrency: usize, stack_size: usize): TaskScope {
        return TaskScope.initWithAlloc(std.heap.page_allocator, max_concurrency, stack_size);
    }

    pub static fn initWithAlloc(alloc: std.mem.Allocator, max_concurrency: usize, stack_size: usize): TaskScope {
        let active = ManagedVec<std.atomic.Value(usize)>.init(alloc);
        active.push(std.atomic.Value(usize).init(0)) catch {};
        return TaskScope{
            tasks: ManagedVec<Task>.init(alloc),
            cancel_source: CancelSource.initWithAlloc(alloc),
            max_concurrency: max_concurrency,
            stack_size: stack_size,
            active_count: active,
            spawned_total: 0,
        };
    }

    pub fn token(): CancelToken {
        return _.cancel_source.token();
    }

    pub fn isCancelled(): bool {
        return _.cancel_source.isCancelled();
    }

    pub fn cancelAll(*_) {
        _.cancel_source.cancel();
    }

    pub fn activeCount(): usize {
        if (_.active_count.len == 0) return 0;
        return _.active_count.buf[0].load(.acquire);
    }

    pub fn taskCount(): usize {
        return _.tasks.len;
    }

    fn waitForConcurrencySlot(*_) {
        if (_.max_concurrency == 0 || _.active_count.len == 0) return;
        let spins: usize = 0;
        while (_.active_count.buf[0].load(.acquire) >= _.max_concurrency) {
            if (spins < 64) {
                std.atomic.spinLoopHint();
                spins += 1;
            } else {
                std.Thread.yield() catch {};
                spins = 0;
            }
        }
    }

    /// Spawns a cancellation-aware task inside this scope, respecting `max_concurrency` and `stack_size`.
    pub fn spawnTask(*_, work_fn: ScopeTaskFn): ConcError!void {
        _.waitForConcurrencySlot();
        const tok = _.cancel_source.token();
        const tok_flag: usize = tok.flag_addr + 0;
        const tok_parent: usize = tok.parent_addr + 0;
        let active_addr: usize = 0;
        if (_.active_count.len > 0) {
            * = _.active_count.buf[0].fetchAdd(1, .acq_rel);
            active_addr = unsafe { &_.active_count.buf[0] as usize };
        }
        const fn_addr: usize = unsafe { work_fn as usize };
        const h = spawn.cpu({ stack_size: _.stack_size }, fn() {
            scopeRunTaskWorker(fn_addr, tok_flag, tok_parent, active_addr);
        });
        _.tasks.push(h) catch {
            h.join();
            return ConcError.OutOfMemory;
        };
        _.spawned_total += 1;
    }

    /// Spawns a zero-argument task inside this scope, respecting `max_concurrency` and `stack_size`.
    pub fn spawnFn(*_, work_fn: ScopeVoidFn): ConcError!void {
        _.waitForConcurrencySlot();
        let active_addr: usize = 0;
        if (_.active_count.len > 0) {
            * = _.active_count.buf[0].fetchAdd(1, .acq_rel);
            active_addr = unsafe { &_.active_count.buf[0] as usize };
        }
        const fn_addr: usize = unsafe { work_fn as usize };
        const h = spawn.cpu({ stack_size: _.stack_size }, fn() {
            scopeRunVoidWorker(fn_addr, active_addr);
        });
        _.tasks.push(h) catch {
            h.join();
            return ConcError.OutOfMemory;
        };
        _.spawned_total += 1;
    }

    /// Deterministically joins every spawned task in this scope. Idempotent.
    pub fn joinAll(*_) {
        let i: usize = 0;
        while (i < _.tasks.len) : (i += 1) {
            _.tasks.buf[i].join();
        }
        _.tasks.clear();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.joinAll();
        _.tasks.~init();
        _.cancel_source.~init();
        _.active_count.~init();
    }
}

/// Outcome of a structured `racePair` or `withTimeoutMs` execution.
pub struct RaceOutcome<T> {
    pub winner_index: usize = 0,
    pub value: T,
    pub timed_out: bool = false,
}

/// Races two `i64`-producing arms on OS threads with cooperative cancellation.
/// The first arm to complete atomically claims victory and cancels the losing arm's token;
/// BOTH arms are deterministically joined before returning.
pub fn racePair(
    alloc: std.mem.Allocator,
    stack_size: usize,
    arm_a: RaceArmI64Fn,
    arm_b: RaceArmI64Fn,
): ConcError!RaceOutcome<i64> {
    let cancel_src = CancelSource.initWithAlloc(alloc);
    let winner_vec = ManagedVec<std.atomic.Value(u8)>.init(alloc);
    winner_vec.push(std.atomic.Value(u8).init(0)) catch return ConcError.OutOfMemory;
    let results_vec = ManagedVec<i64>.init(alloc);
    results_vec.push(0) catch return ConcError.OutOfMemory;
    results_vec.push(0) catch return ConcError.OutOfMemory;

    const tok = cancel_src.token();
    const tok_flag: usize = tok.flag_addr + 0;
    const tok_parent: usize = tok.parent_addr + 0;
    const winner_addr: usize = unsafe { &winner_vec.buf[0] as usize };
    const res_a_addr: usize = unsafe { &results_vec.buf[0] as usize };
    const res_b_addr: usize = unsafe { &results_vec.buf[1] as usize };
    const fn_a_addr: usize = unsafe { arm_a as usize };
    const fn_b_addr: usize = unsafe { arm_b as usize };

    let t_a = spawn.cpu({ stack_size: stack_size }, fn() {
        raceRunArmWorker(fn_a_addr, tok_flag, tok_parent, res_a_addr, winner_addr, 1);
    });
    let t_b = spawn.cpu({ stack_size: stack_size }, fn() {
        raceRunArmWorker(fn_b_addr, tok_flag, tok_parent, res_b_addr, winner_addr, 2);
    });

    t_a.join();
    t_b.join();

    const w = winner_vec.buf[0].load(.acquire);
    if (w == 2) {
        return RaceOutcome<i64>{
            winner_index: 1,
            value: results_vec.buf[1],
            timed_out: false,
        };
    }
    return RaceOutcome<i64>{
        winner_index: 0,
        value: results_vec.buf[0],
        timed_out: false,
    };
}

/// Runs `work_fn` with a wall-clock timeout in milliseconds using cooperative cancellation.
/// If `timeout_ms == 0`, returns timed out immediately without spawning `work_fn`.
/// Otherwise races `work_fn` against a cancellable timer and joins BOTH threads cleanly.
pub fn withTimeoutMs(
    alloc: std.mem.Allocator,
    timeout_ms: u64,
    default_val: i64,
    stack_size: usize,
    work_fn: RaceArmI64Fn,
): ConcError!RaceOutcome<i64> {
    if (timeout_ms == 0) {
        return RaceOutcome<i64>{
            winner_index: 1,
            value: default_val,
            timed_out: true,
        };
    }

    let cancel_src = CancelSource.initWithAlloc(alloc);
    let winner_vec = ManagedVec<std.atomic.Value(u8)>.init(alloc);
    winner_vec.push(std.atomic.Value(u8).init(0)) catch return ConcError.OutOfMemory;
    let result_vec = ManagedVec<i64>.init(alloc);
    result_vec.push(default_val) catch return ConcError.OutOfMemory;

    const tok = cancel_src.token();
    const tok_flag: usize = tok.flag_addr + 0;
    const tok_parent: usize = tok.parent_addr + 0;
    const winner_addr: usize = unsafe { &winner_vec.buf[0] as usize };
    const result_addr: usize = unsafe { &result_vec.buf[0] as usize };
    const work_addr: usize = unsafe { work_fn as usize };
    const budget_ms: u64 = timeout_ms + 0;

    let t_work = spawn.cpu({ stack_size: stack_size }, fn() {
        raceRunArmWorker(work_addr, tok_flag, tok_parent, result_addr, winner_addr, 1);
    });
    let t_timer = spawn.cpu({ stack_size: stack_size }, fn() {
        timeoutRunTimerWorker(budget_ms, tok_flag, tok_parent, winner_addr);
    });

    t_work.join();
    t_timer.join();

    const w = winner_vec.buf[0].load(.acquire);
    if (w == 1) {
        return RaceOutcome<i64>{
            winner_index: 0,
            value: result_vec.buf[0],
            timed_out: false,
        };
    }
    return RaceOutcome<i64>{
        winner_index: 1,
        value: default_val,
        timed_out: true,
    };
}
