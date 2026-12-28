// Standalone end-to-end test for `cap:conc` (Blood Top 7 Asset #3:
// Structured Concurrency + Parallel CPU Workers + Deterministic Virtual-Clock Simulation).
// 100% Pure Safe CP Strict-RAII.

import { ManagedVec } from "cap:col";
import {
    ConcError,
    DEFAULT_STACK_SIZE,
    CancelToken,
    CancelSource,
    TaskScope,
    RaceOutcome,
    racePair,
    withTimeoutMs,
    monotonicNowNs,
    sleepMsCancellable,
    parForIndex,
    parForIndexWithAlloc,
    parForChunksI64,
    parForChunksI64WithAlloc,
    parMapI64,
    parMapI64WithAlloc,
    parReduceSumI64,
    parReduceSumI64WithAlloc,
    NS_PER_MS,
    NS_PER_SEC,
    SimEventKind,
    SimTimer,
    DeterministicClock,
    RaceWinner,
    RaceSimVerdict,
    DeterministicScheduler,
} from "cap:conc";

let g_scope_done: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let g_scope_cancelled_seen: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let g_peak_concurrent: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let g_live_concurrent: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let g_race_loser_cancelled: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let g_par_index_hits: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let g_par_index_sum: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);

fn assertTrue(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.AssertionFailed;
    }
}

fn scopeBoundedWorker(tok: CancelToken) {
    const cur = g_live_concurrent.fetchAdd(1, .acq_rel) + 1;
    // Track peak observed concurrency atomically
    while (true) {
        const prev = g_peak_concurrent.load(.acquire);
        if (cur <= prev) break;
        if (g_peak_concurrent.cmpxchgWeak(prev, cur, .acq_rel, .monotonic) == null) break;
    }
    * = sleepMsCancellable(8, tok);
    * = g_live_concurrent.fetchSub(1, .acq_rel);
    * = g_scope_done.fetchAdd(1, .acq_rel);
}

fn scopeCancelObserverWorker(tok: CancelToken) {
    let waited = sleepMsCancellable(500, tok);
    if (!waited || tok.isCancelled()) {
        * = g_scope_cancelled_seen.fetchAdd(1, .acq_rel);
    }
    * = g_scope_done.fetchAdd(1, .acq_rel);
}

fn scopeAutoJoinWorker() {
    let dummy = CancelToken.none();
    * = sleepMsCancellable(5, dummy);
    * = g_scope_done.fetchAdd(1, .acq_rel);
}

fn raceFastArm(tok: CancelToken): i64 {
    * = sleepMsCancellable(4, tok);
    return 42;
}

fn raceSlowArm(tok: CancelToken): i64 {
    const completed = sleepMsCancellable(400, tok);
    if (!completed || tok.isCancelled()) {
        * = g_race_loser_cancelled.fetchAdd(1, .acq_rel);
        return -1;
    }
    return 999;
}

fn timeoutFastWork(tok: CancelToken): i64 {
    * = sleepMsCancellable(2, tok);
    return 777;
}

fn timeoutSlowWork(tok: CancelToken): i64 {
    const completed = sleepMsCancellable(400, tok);
    if (!completed || tok.isCancelled()) {
        * = g_race_loser_cancelled.fetchAdd(1, .acq_rel);
        return -1;
    }
    return 888;
}

fn onParIndexChunk(chunk_idx: usize, start: usize, end: usize) {
    * = chunk_idx;
    let i: usize = start;
    let local_sum: usize = 0;
    while (i < end) : (i += 1) {
        local_sum += i;
    }
    * = g_par_index_hits.fetchAdd(end - start, .acq_rel);
    * = g_par_index_sum.fetchAdd(local_sum, .acq_rel);
}

fn mutateChunkI64(chunk_idx: usize, slice: []i64) {
    const tag: i64 = chunk_idx as i64;
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        slice[i] = slice[i] * 3 + tag;
    }
}

fn mapSquarePlusOne(v: i64): i64 {
    return v * v + 1;
}

fn testCancelSourceAndToken(alloc: std.mem.Allocator)! {
    let parent = CancelSource.initWithAlloc(alloc);
    let child = CancelSource.initWithAlloc(alloc);

    const p_tok = parent.token();
    const c_tok = child.childToken(p_tok);

    assertTrue(!parent.isCancelled(), "parent initially active")?;
    assertTrue(!p_tok.isCancelled(), "p_tok initially active")?;
    assertTrue(!c_tok.isCancelled(), "c_tok initially active")?;
    assertTrue(p_tok.isLinked(), "p_tok is linked")?;
    assertTrue(!CancelToken.none().isLinked(), "none token not linked")?;

    // Child cancel does not cancel parent
    child.cancel();
    assertTrue(child.isCancelled(), "child cancelled")?;
    assertTrue(c_tok.isCancelled(), "c_tok cancelled via child")?;
    assertTrue(!parent.isCancelled(), "parent unaffected by child cancel")?;

    // Reset child, then cancel parent -> propagates to c_tok
    child.reset();
    assertTrue(!c_tok.isCancelled(), "c_tok active after child reset")?;
    parent.cancel();
    assertTrue(parent.isCancelled(), "parent cancelled")?;
    assertTrue(p_tok.isCancelled(), "p_tok observes parent cancel")?;
    assertTrue(c_tok.isCancelled(), "c_tok inherits parent cancel")?;
    parent.reset();
    assertTrue(!c_tok.isCancelled(), "c_tok active after parent reset")?;
}

fn testTaskScopeBoundedAndAutoJoin(alloc: std.mem.Allocator)! {
    // 1. Bounded concurrency throttling (max_concurrency = 2, 6 tasks)
    g_scope_done.store(0, .release);
    g_live_concurrent.store(0, .release);
    g_peak_concurrent.store(0, .release);

    {
        let scope = TaskScope.initWithAlloc(alloc, 2, DEFAULT_STACK_SIZE);
        let i: usize = 0;
        while (i < 6) : (i += 1) {
            scope.spawnTask(scopeBoundedWorker)?;
        }
        scope.joinAll();
        assertTrue(scope.taskCount() == 0, "tasks cleared after joinAll")?;
        assertTrue(scope.activeCount() == 0, "activeCount 0 after joinAll")?;
        assertTrue(scope.spawned_total == 6, "spawned_total == 6")?;
    }
    assertTrue(g_scope_done.load(.acquire) == 6, "all 6 bounded tasks finished")?;
    assertTrue(g_peak_concurrent.load(.acquire) <= 2, "peak concurrency <= 2")?;

    // 2. Deterministic automatic join on scope exit (NO explicit joinAll call!)
    g_scope_done.store(0, .release);
    {
        let scope = TaskScope.initWithAlloc(alloc, 4, DEFAULT_STACK_SIZE);
        scope.spawnFn(scopeAutoJoinWorker)?;
        scope.spawnFn(scopeAutoJoinWorker)?;
        scope.spawnFn(scopeAutoJoinWorker)?;
        // Scope exits here -> ~init() deterministically joins all 3 tasks!
    }
    assertTrue(g_scope_done.load(.acquire) == 3, "auto-join on ~init joined all 3 tasks")?;

    // 3. Cooperative cancellation via cancelAll()
    g_scope_done.store(0, .release);
    g_scope_cancelled_seen.store(0, .release);
    {
        let scope = TaskScope.initWithAlloc(alloc, 4, DEFAULT_STACK_SIZE);
        scope.spawnTask(scopeCancelObserverWorker)?;
        scope.spawnTask(scopeCancelObserverWorker)?;
        let pause_tok = CancelToken.none();
        * = sleepMsCancellable(5, pause_tok);
        scope.cancelAll();
        assertTrue(scope.isCancelled(), "scope marked cancelled")?;
        scope.joinAll();
    }
    assertTrue(g_scope_done.load(.acquire) == 2, "both cancelled tasks exited")?;
    assertTrue(g_scope_cancelled_seen.load(.acquire) == 2, "both tasks observed cancellation")?;
}

fn testRaceAndTimeout(alloc: std.mem.Allocator)! {
    // 1. racePair: fast arm wins, slow arm observes cancellation and joins cleanly
    g_race_loser_cancelled.store(0, .release);
    const race_res = racePair(alloc, DEFAULT_STACK_SIZE, raceFastArm, raceSlowArm)?;
    assertTrue(!race_res.timed_out, "racePair did not time out")?;
    assertTrue(race_res.winner_index == 0, "fast arm A won race")?;
    assertTrue(race_res.value == 42, "race value == 42")?;
    assertTrue(g_race_loser_cancelled.load(.acquire) == 1, "slow arm B observed cancellation")?;

    // 2. withTimeoutMs(0): immediate timeout without running work
    const z_res = withTimeoutMs(alloc, 0, -99, DEFAULT_STACK_SIZE, timeoutFastWork)?;
    assertTrue(z_res.timed_out, "0ms timeout immediately timed out")?;
    assertTrue(z_res.value == -99, "0ms timeout returned default_val")?;

    // 3. withTimeoutMs(500): fast work finishes before timeout
    const ok_res = withTimeoutMs(alloc, 500, -1, DEFAULT_STACK_SIZE, timeoutFastWork)?;
    assertTrue(!ok_res.timed_out, "fast work completed before timeout")?;
    assertTrue(ok_res.winner_index == 0, "work arm won")?;
    assertTrue(ok_res.value == 777, "work value == 777")?;

    // 4. withTimeoutMs(20): slow work times out and observes cancellation
    g_race_loser_cancelled.store(0, .release);
    const to_res = withTimeoutMs(alloc, 20, -77, DEFAULT_STACK_SIZE, timeoutSlowWork)?;
    assertTrue(to_res.timed_out, "slow work timed out")?;
    assertTrue(to_res.winner_index == 1, "timer arm won")?;
    assertTrue(to_res.value == -77, "timeout returned default_val")?;
    assertTrue(g_race_loser_cancelled.load(.acquire) == 1, "timed-out work observed cancellation")?;
}

fn testParallelWorkers(alloc: std.mem.Allocator)! {
    // 1. Guard chunk_len == 0
    let zero_err = false;
    parForIndexWithAlloc(alloc, 100, 0, 4, DEFAULT_STACK_SIZE, onParIndexChunk) catch e => {
        if (e == ConcError.InvalidChunkLen) zero_err = true;
    };
    assertTrue(zero_err, "parForIndex rejects chunk_len == 0")?;

    // 2. parForIndex across 4 workers
    g_par_index_hits.store(0, .release);
    g_par_index_sum.store(0, .release);
    parForIndexWithAlloc(alloc, 1000, 37, 4, DEFAULT_STACK_SIZE, onParIndexChunk)?;
    assertTrue(g_par_index_hits.load(.acquire) == 1000, "parForIndex visited all 1000 indices")?;
    assertTrue(g_par_index_sum.load(.acquire) == 499500, "parForIndex exact index sum")?;

    // 3. parForChunksI64 across 4 workers on 2048 elements
    let data = ManagedVec<i64>.init(alloc);
    data.reserve(2048)?;
    let i: usize = 0;
    while (i < 2048) : (i += 1) {
        data.appendAssumeCapacity((i as i64) + 1);
    }

    let chunk_zero_err = false;
    parForChunksI64WithAlloc(alloc, data.asMutSlice(), 0, 4, DEFAULT_STACK_SIZE, mutateChunkI64) catch e => {
        if (e == ConcError.InvalidChunkLen) chunk_zero_err = true;
    };
    assertTrue(chunk_zero_err, "parForChunksI64 rejects chunk_len == 0")?;

    const chunk_len: usize = 64;
    parForChunksI64WithAlloc(alloc, data.asMutSlice(), chunk_len, 4, DEFAULT_STACK_SIZE, mutateChunkI64)?;
    let vi: usize = 0;
    while (vi < 2048) : (vi += 1) {
        const expected = ((vi as i64) + 1) * 3 + ((vi / chunk_len) as i64);
        assertTrue(data.buf[vi] == expected, "parForChunksI64 element mismatch")?;
    }

    // 4. parMapI64 order-preserving across 4 workers
    let src = ManagedVec<i64>.init(alloc);
    src.reserve(1500)?;
    let mi: usize = 0;
    while (mi < 1500) : (mi += 1) {
        src.appendAssumeCapacity((mi as i64) - 500);
    }
    let mapped = parMapI64WithAlloc(alloc, src.asSlice(), 53, 4, DEFAULT_STACK_SIZE, mapSquarePlusOne)?;
    assertTrue(mapped.length() == 1500, "parMapI64 output len == 1500")?;
    let mv: usize = 0;
    while (mv < 1500) : (mv += 1) {
        const x = (mv as i64) - 500;
        assertTrue(mapped.buf[mv] == x * x + 1, "parMapI64 order-preserving element mismatch")?;
    }

    // 5. parReduceSumI64 deterministic across worker counts 1, 2, 4, 8
    let nums = ManagedVec<i64>.init(alloc);
    nums.reserve(4096)?;
    let ri: usize = 0;
    while (ri < 4096) : (ri += 1) {
        nums.appendAssumeCapacity((ri as i64) + 1);
    }
    const expected_sum: i64 = (4096 * 4097) / 2;
    assertTrue(parReduceSumI64WithAlloc(alloc, nums.asSlice(), 1, DEFAULT_STACK_SIZE) == expected_sum, "sum 1 worker")?;
    assertTrue(parReduceSumI64WithAlloc(alloc, nums.asSlice(), 2, DEFAULT_STACK_SIZE) == expected_sum, "sum 2 workers")?;
    assertTrue(parReduceSumI64WithAlloc(alloc, nums.asSlice(), 4, DEFAULT_STACK_SIZE) == expected_sum, "sum 4 workers")?;
    // 6. Exercise default-allocator convenience wrappers too (prevent Zig lazy-eval blind spots)
    let def_src = CancelSource.init();
    def_src.cancel();
    assertTrue(def_src.isCancelled(), "default CancelSource works")?;
    let def_scope = TaskScope.init(2, DEFAULT_STACK_SIZE);
    def_scope.spawnFn(scopeAutoJoinWorker)?;
    def_scope.joinAll();
    parForIndex(64, 16, 2, DEFAULT_STACK_SIZE, onParIndexChunk)?;
    parForChunksI64(data.asMutSlice(), 64, 2, mutateChunkI64)?;
    let def_mapped = parMapI64(src.asSlice(), 64, 2, mapSquarePlusOne)?;
    assertTrue(def_mapped.length() == 1500, "default parMapI64 len")?;
    assertTrue(parReduceSumI64(nums.asSlice(), 2) == expected_sum, "default parReduceSumI64 sum")?;
    let def_sched = DeterministicScheduler.init();
    const def_v = def_sched.simulateRace(1 * NS_PER_SEC, 2 * NS_PER_SEC, 5 * NS_PER_SEC)?;
    assertTrue(def_v.winner == RaceWinner.ArmA && !def_v.timed_out, "default DeterministicScheduler works")?;
}

fn testDeterministicSimClock(alloc: std.mem.Allocator)! {
    const wall_start = monotonicNowNs();

    // 1. DeterministicClock basics
    let clk = DeterministicClock.init();
    assertTrue(clk.nowNs() == 0, "clock starts at 0")?;
    assertTrue(clk.advanceBy(500 * NS_PER_MS) == 500 * NS_PER_MS, "advanceBy 500ms")?;
    assertTrue(clk.nowMs() == 500, "nowMs == 500")?;
    assertTrue(clk.advanceTo(2 * NS_PER_SEC), "advanceTo 2s succeeds")?;
    assertTrue(!clk.advanceTo(1 * NS_PER_SEC), "advanceTo backwards returns false")?;
    assertTrue(clk.nowNs() == 2 * NS_PER_SEC, "clock stayed monotonic at 2s")?;
    clk.reset();
    assertTrue(clk.nowNs() == 0, "clock reset to 0")?;

    // 2. DeterministicScheduler: priority order, tie-breaking, cancellation, runUntil
    let sched = DeterministicScheduler.initWithAlloc(alloc);
    const t1 = sched.spawnVirtualTask(0)?;
    const t2 = sched.spawnVirtualTask(0)?;
    const t3 = sched.spawnVirtualTask(0)?;

    const ev_late = sched.scheduleAfter(t1, 10 * NS_PER_SEC, SimEventKind.Timeout, 100)?;
    const ev_tie_a = sched.scheduleAfter(t1, 2 * NS_PER_SEC, SimEventKind.Wake, 1)?;
    const ev_cancel = sched.scheduleAfter(t2, 1 * NS_PER_SEC, SimEventKind.Custom, 999)?;
    const ev_tie_b = sched.scheduleAfter(t3, 2 * NS_PER_SEC, SimEventKind.Wake, 2)?;
    const ev_early = sched.scheduleAfter(t3, 500 * NS_PER_MS, SimEventKind.Wake, 0)?;

    assertTrue(sched.pendingCount() == 5, "5 pending timers")?;
    assertTrue(sched.cancelTimer(ev_cancel), "cancelTimer returns true")?;
    assertTrue(!sched.cancelTimer(ev_cancel), "second cancelTimer returns false")?;
    assertTrue(sched.pendingCount() == 4, "4 active timers after cancel")?;

    // stepNext jumps straight to 500ms
    const first_opt = sched.stepNext();
    assertTrue(first_opt != null, "stepNext returned first event")?;
    const first = first_opt.?;
    assertTrue(first.id == ev_early && first.payload == 0, "earliest event fired first")?;
    assertTrue(sched.nowNs() == 500 * NS_PER_MS, "virtual clock jumped to 500ms")?;

    // runUntil 5s fires tie_a then tie_b in exact registration order (id_a < id_b)
    let batch = sched.runUntil(5 * NS_PER_SEC)?;
    assertTrue(batch.length() == 2, "2 events fired up to 5s")?;
    assertTrue(batch.buf[0].id == ev_tie_a && batch.buf[0].payload == 1, "tie broken by registration order (first)")?;
    assertTrue(batch.buf[1].id == ev_tie_b && batch.buf[1].payload == 2, "tie broken by registration order (second)")?;
    assertTrue(sched.nowNs() == 5 * NS_PER_SEC, "clock advanced to limit_ns=5s")?;

    // Remaining 10s timeout fires via stepNext
    const last_opt = sched.stepNext();
    assertTrue(last_opt != null, "last 10s timeout fired")?;
    assertTrue(last_opt.?.id == ev_late && last_opt.?.kind == SimEventKind.Timeout, "10s timeout matched")?;
    assertTrue(sched.nowNs() == 10 * NS_PER_SEC, "clock reached 10s")?;
    assertTrue(sched.stepNext() == null, "queue empty")?;

    // Task cancellation cancels owned pending timers
    const t_kill = sched.spawnVirtualTask(0)?;
    * = sched.scheduleAfter(t_kill, 3 * NS_PER_SEC, SimEventKind.Wake, 77)?;
    assertTrue(sched.cancelTask(t_kill), "cancelTask succeeded")?;
    assertTrue(sched.isTaskCancelled(t_kill), "task marked cancelled")?;
    assertTrue(sched.stepNext() == null, "cancelled task's timer skipped")?;

    // 3. Deterministic race + timeout simulation (including 10s timeouts & exact ties!)
    let sim = DeterministicScheduler.initWithAlloc(alloc);

    const v1 = sim.simulateRace(2 * NS_PER_SEC, 5 * NS_PER_SEC, 10 * NS_PER_SEC)?;
    assertTrue(v1.winner == RaceWinner.ArmA && v1.winner_index == 0 && !v1.timed_out, "ArmA wins 2s vs 5s vs 10s")?;
    assertTrue(v1.completed_at_ns == 2 * NS_PER_SEC && v1.cancelled_count == 2, "v1 timestamp & 2 cancelled")?;

    const v2 = sim.simulateRace(8 * NS_PER_SEC, 3 * NS_PER_SEC, 10 * NS_PER_SEC)?;
    assertTrue(v2.winner == RaceWinner.ArmB && v2.winner_index == 1 && !v2.timed_out, "ArmB wins 8s vs 3s vs 10s")?;
    assertTrue(v2.completed_at_ns == 5 * NS_PER_SEC && v2.cancelled_count == 2, "v2 virtual clock 2s+3s=5s")?;

    const v3 = sim.simulateRace(20 * NS_PER_SEC, 30 * NS_PER_SEC, 10 * NS_PER_SEC)?;
    assertTrue(v3.winner == RaceWinner.TimedOut && v3.winner_index == 2 && v3.timed_out, "10s timeout wins vs 20s/30s")?;
    assertTrue(v3.completed_at_ns == 15 * NS_PER_SEC && v3.cancelled_count == 2, "v3 virtual clock 5s+10s=15s")?;

    // Exact tie: 5s vs 5s vs 5s -> deterministically broken by registration order (ArmA)
    const v4 = sim.simulateRace(5 * NS_PER_SEC, 5 * NS_PER_SEC, 5 * NS_PER_SEC)?;
    assertTrue(v4.winner == RaceWinner.ArmA && v4.winner_index == 0 && !v4.timed_out, "tie broken deterministically to ArmA")?;
    assertTrue(v4.completed_at_ns == 20 * NS_PER_SEC && v4.cancelled_count == 2, "v4 virtual clock 20s")?;

    // Zero timeout: immediate timeout without advancing virtual clock
    const v5 = sim.simulateRace(1 * NS_PER_SEC, 1 * NS_PER_SEC, 0)?;
    assertTrue(v5.winner == RaceWinner.TimedOut && v5.timed_out && v5.completed_at_ns == 20 * NS_PER_SEC, "0ns timeout immediate")?;

    const wall_elapsed_ns = monotonicNowNs() - wall_start;
    assertTrue(wall_elapsed_ns < 50 * NS_PER_MS, "30s+ of virtual time simulated in <50ms wall time")?;
    std.debug.print("SimClock virtual=20s simulated in wall={d}us\n", .{wall_elapsed_ns / 1000});
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    testCancelSourceAndToken(alloc)?;
    testTaskScopeBoundedAndAutoJoin(alloc)?;
    testRaceAndTimeout(alloc)?;
    testParallelWorkers(alloc)?;
    testDeterministicSimClock(alloc)?;

    const leak_status = gpa.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator detected 0 memory leaks")?;

    std.debug.print("ALL cap:conc STRUCTURED CONCURRENCY & SIMCLOCK TESTS PASSED (0 leaks)\n", .{});
}
