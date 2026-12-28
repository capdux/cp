// Origin: Absorbed from _ref/blood/pkg/verify (MIT, anomalyco/blood)
// ============================================================================
// cap/test/testVerifyAndProp.cp — Standalone Zero-Leak Verification Suite
// Covers:
//   1. cap:test Property Testing + ChoiceTape + ShortLex Shrinking + cp1_ Replay
//   2. cap:verify Finite-State BFS Model Explorer (Proved / InvariantViolated / Deadlock) + Mutation Gate
//   3. cap:verify Wing-Gong Linearizability (Valid / Stale Read / Malformed / Indeterminate)
//   4. cap:verify Differential Testing (I64 & Bytes) + Shrinking + cp1_ Replay
//   5. cap:verify Antithesis ReachTracker & Groce SwarmMask
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    expect_eq,
    ChoiceTape,
    PropConfig,
    PropVerdict,
    encodeReplayToken,
    decodeReplayToken,
    shrinkChoices,
    runProperty,
    checkProperty,
} from "cap:test";
import {
    ProofKind,
    FailureKind,
    StopReason,
    ExploreConfig,
    exploreStateSpace,
    HistoryCall,
    LinearStepOut,
    checkLinearizable,
    runDifferentialI64,
    runDifferentialBytes,
    BreakVerdict,
    assertBreaks,
    allMutantsCaught,
    ReachKind,
    ReachTracker,
    SwarmMask,
} from "cap:verify";

// ----------------------------------------------------------------------------
// Helper callbacks for Property Tests
// ----------------------------------------------------------------------------

fn propAddCommutative(tape: *ChoiceTape): bool {
    const a = tape.intSpan(-1000, 1000);
    const b = tape.intSpan(-1000, 1000);
    return (a + b) == (b + a);
}

fn propBytesAndAscii(tape: *ChoiceTape): bool {
    const raw = tape.drawBytes(12);
    const txt = tape.drawAscii(12);
    const fl = tape.drawBool();
    const u = tape.uintSpan(10, 50);
    * = fl;
    if (u < 10 || u > 50) return false;
    if (raw.length() > 12 || txt.length() > 12) return false;
    for (ch of txt.asSlice()) {
        if (ch < 32 || ch > 126) return false;
    }
    return true;
}

/// Intentional bug: fails whenever drawn value x >= 17 (with distractor draws before/after).
fn propFailingThreshold(tape: *ChoiceTape): bool {
    const distractor_a = tape.uintSpan(0, 1000);
    const x = tape.uintSpan(0, 500);
    const distractor_b = tape.uintSpan(0, 1000);
    * = distractor_a;
    * = distractor_b;
    return x < 17;
}

fn propAlwaysRejected(tape: *ChoiceTape): bool {
    const x = tape.uintSpan(0, 10);
    if (!tape.assume(x > 100)) return true;
    return true;
}

/// Direct `shrinkChoices` predicate: fails iff slice contains any element >= 10.
fn directShrinkPred(choices: []const u64): bool {
    for (v of choices) {
        if (v >= 10) return true;
    }
    return false;
}

// ----------------------------------------------------------------------------
// Helper callbacks for BFS Model Exploration
// ----------------------------------------------------------------------------

// Actions: 0 = INC (+1), 1 = DEC (-1)
fn safeCounterActions(state: i64, out: *ManagedVec<u32>) {
    if (state < 4) {
        out.push(0) catch {};
    }
    if (state > 0) {
        out.push(1) catch {};
    }
}

fn safeCounterStep(state: i64, action: u32): i64? {
    if (action == 0 && state < 4) return state + 1;
    if (action == 1 && state > 0) return state - 1;
    return null;
}

fn safeCounterInv(state: i64): bool {
    return state >= 0 && state <= 4;
}

// Buggy counter: INC can reach 5, violating invariant `state <= 3` (shortest trace: [0, 0, 0, 0]).
fn buggyCounterActions(state: i64, out: *ManagedVec<u32>) {
    if (state < 5) {
        out.push(0) catch {};
    }
    if (state > 0) {
        out.push(1) catch {};
    }
}

fn buggyCounterStep(state: i64, action: u32): i64? {
    if (action == 0 && state < 5) return state + 1;
    if (action == 1 && state > 0) return state - 1;
    return null;
}

fn strictCounterInv(state: i64): bool {
    return state >= 0 && state <= 3;
}

// Deadlock model: state 0 -> 1 -> 2 (state 2 has no outgoing actions -> Deadlock!).
fn deadlockActions(state: i64, out: *ManagedVec<u32>) {
    if (state < 2) {
        out.push(7) catch {};
    }
}

fn deadlockStep(state: i64, action: u32): i64? {
    if (action == 7 && state < 2) return state + 1;
    return null;
}

fn alwaysTrueInv(state: i64): bool {
    * = state;
    return true;
}

// ----------------------------------------------------------------------------
// Helper callback for Wing-Gong Linearizability (Atomic Register / Counter)
// op_kind: 0 = READ, 1 = WRITE(arg), 2 = ADD(arg)
// ----------------------------------------------------------------------------

fn registerStep(state: i64, op_kind: u32, arg: i64): LinearStepOut {
    if (op_kind == 0) {
        return LinearStepOut{ valid: true, next_state: state, result: state };
    }
    if (op_kind == 1) {
        return LinearStepOut{ valid: true, next_state: arg, result: 0 };
    }
    if (op_kind == 2) {
        const next = state + arg;
        return LinearStepOut{ valid: true, next_state: next, result: next };
    }
    return LinearStepOut{ valid: false, next_state: state, result: 0 };
}

// ----------------------------------------------------------------------------
// Helper callbacks for Differential Testing
// ----------------------------------------------------------------------------

fn fastClampI64(tape: *ChoiceTape): i64 {
    const x = tape.intSpan(0, 200);
    // Intentional bug: forgets to clamp when x >= 50 (returns x + 1 instead of 50)
    if (x >= 50) return 51;
    return x;
}

fn oracleClampI64(tape: *ChoiceTape): i64 {
    const x = tape.intSpan(0, 200);
    if (x >= 50) return 50;
    return x;
}

fn fastMatchI64(tape: *ChoiceTape): i64 {
    const a = tape.intSpan(-50, 50);
    const b = tape.intSpan(-50, 50);
    return a * 2 + b;
}

fn oracleMatchI64(tape: *ChoiceTape): i64 {
    const a = tape.intSpan(-50, 50);
    const b = tape.intSpan(-50, 50);
    return a + a + b;
}

fn fastUpperBytes(tape: *ChoiceTape): OwnedBytes {
    let raw = tape.drawAscii(8);
    let out = OwnedBytes.init(tape.alloc);
    for (ch of raw.asSlice()) {
        // Intentional bug: corrupts 'z' into '!'
        if (ch == 'z') {
            out.appendByte('!') catch {};
        } else if (ch >= 'a' && ch <= 'z') {
            out.appendByte(ch - 32) catch {};
        } else {
            out.appendByte(ch) catch {};
        }
    }
    return out;
}

fn oracleUpperBytes(tape: *ChoiceTape): OwnedBytes {
    let raw = tape.drawAscii(8);
    let out = OwnedBytes.init(tape.alloc);
    for (ch of raw.asSlice()) {
        if (ch >= 'a' && ch <= 'z') {
            out.appendByte(ch - 32) catch {};
        } else {
            out.appendByte(ch) catch {};
        }
    }
    return out;
}

// ----------------------------------------------------------------------------
// Standalone Test Sections (each verified with DebugAllocator 0-leak)
// ----------------------------------------------------------------------------

fn testPropertyAndShrinking(alloc: std.mem.Allocator)! {
    // 1a. Passing properties (intSpan, uintSpan, drawBytes, drawAscii, drawBool)
    const ok1 = checkProperty(alloc, PropConfig{ seed: 42, trials: 100, use_env_replay: false }, propAddCommutative);
    expect_eq(ok1, true);

    const ok2 = checkProperty(alloc, PropConfig{ seed: 99, trials: 60, use_env_replay: false }, propBytesAndAscii);
    expect_eq(ok2, true);

    // 1b. Rejection & NoTrials verdicts
    const rej = runProperty(alloc, PropConfig{ seed: 7, trials: 20, use_env_replay: false }, propAlwaysRejected);
    expect_eq(rej.verdict, PropVerdict.AllRejected);
    expect_eq(rej.trials_rejected, 20 as usize);

    const none = runProperty(alloc, PropConfig{ seed: 7, trials: 0, use_env_replay: false }, propAddCommutative);
    expect_eq(none.verdict, PropVerdict.NoTrials);

    // 1c. Failing property -> ShortLex shrinks to minimal counterexample [0, 17, 0] + cp1_ replay!
    const fail_rep = runProperty(
        alloc,
        PropConfig{ seed: 12345, trials: 100, max_shrink_replays: 512, use_env_replay: false },
        propFailingThreshold,
    );
    expect_eq(fail_rep.verdict, PropVerdict.Failed);
    expect_eq(fail_rep.shrink_steps > 0, true);
    expect_eq(fail_rep.replay_token.length() > 20, true);
    expect_eq(std.mem.eql(u8, fail_rep.replay_token.asSlice()[0..4], "cp1_"), true);

    const dec_opt = decodeReplayToken(alloc, fail_rep.replay_token.asSlice());
    expect_eq(dec_opt != null, true);
    if (decoded := dec_opt) {
        expect_eq(decoded.seed, fail_rep.failing_seed);
        expect_eq(decoded.choices.length(), 3 as usize);
        // ShortLex minimizes distractor_a -> 0, x -> 17, distractor_b -> 0!
        expect_eq(decoded.choices.asSlice()[0], 0 as u64);
        expect_eq(decoded.choices.asSlice()[1], 17 as u64);
        expect_eq(decoded.choices.asSlice()[2], 0 as u64);
    }

    // Replaying exact `cp1_` token reproduces exact failure in 1 shot!
    const replay_rep = runProperty(
        alloc,
        PropConfig{
            seed: 999999,
            trials: 1,
            replay_token: fail_rep.replay_token.asSlice(),
            use_env_replay: false,
        },
        propFailingThreshold,
    );
    expect_eq(replay_rep.verdict, PropVerdict.Failed);
    expect_eq(replay_rep.failing_seed, fail_rep.failing_seed);

    // 1d. Direct `shrinkChoices` reduces [5, 99, 42, 7, 13] -> [10]
    const raw_choices: [5]u64 = [5, 99, 42, 7, 13];
    const shrunk = shrinkChoices(alloc, raw_choices[0..5], 256, directShrinkPred);
    expect_eq(shrunk.choices.length(), 1 as usize);
    expect_eq(shrunk.choices.asSlice()[0], 10 as u64);

    // 1e. Replay token encode/decode round-trip & malformed rejection
    const sample_c: [2]u64 = [0xdeadbeef, 42];
    const tok = encodeReplayToken(alloc, 0x0123456789abcdef, sample_c[0..2]);
    const rt = decodeReplayToken(alloc, tok.asSlice());
    expect_eq(rt != null, true);
    if (d := rt) {
        expect_eq(d.seed, 0x0123456789abcdef as u64);
        expect_eq(d.choices.length(), 2 as usize);
        expect_eq(d.choices.asSlice()[0], 0xdeadbeef as u64);
        expect_eq(d.choices.asSlice()[1], 42 as u64);
    }
    const bad = decodeReplayToken(alloc, "bt1_not_valid");
    expect_eq(bad == null, true);
}

fn testModelExplorerAndMutationGate(alloc: std.mem.Allocator)! {
    // 2a. Safe bounded counter: 5 reachable states (0..4), 8 directed edges -> Proved!
    const safe_res = exploreStateSpace(
        alloc,
        ExploreConfig{ max_states: 100, max_depth: 20, check_deadlock: true },
        0,
        safeCounterActions,
        safeCounterStep,
        safeCounterInv,
    );
    expect_eq(safe_res.verdict, ProofKind.Proved);
    expect_eq(safe_res.failure, FailureKind.None);
    expect_eq(safe_res.states_visited, 5 as usize);
    expect_eq(safe_res.edges_explored, 8 as usize);
    expect_eq(safe_res.max_depth_reached, 4 as usize);

    // 2b. Buggy counter violating `state <= 3`: shortest BFS witness is [0, 0, 0, 0] (length 4 -> state 4)
    const bug_res = exploreStateSpace(
        alloc,
        ExploreConfig{ max_states: 100, max_depth: 20, check_deadlock: true },
        0,
        buggyCounterActions,
        buggyCounterStep,
        strictCounterInv,
    );
    expect_eq(bug_res.verdict, ProofKind.Violated);
    expect_eq(bug_res.failure, FailureKind.InvariantViolated);
    expect_eq(bug_res.witness_state, 4 as i64);
    expect_eq(bug_res.witness_actions.length(), 4 as usize);
    expect_eq(bug_res.witness_actions.asSlice()[0], 0 as u32);
    expect_eq(bug_res.witness_actions.asSlice()[3], 0 as u32);

    // 2c. Deadlock detection: 0 -> 1 -> 2 (deadlock at state 2, witness [7, 7])
    const dl_res = exploreStateSpace(
        alloc,
        ExploreConfig{ max_states: 100, max_depth: 20, check_deadlock: true },
        0,
        deadlockActions,
        deadlockStep,
        alwaysTrueInv,
    );
    expect_eq(dl_res.verdict, ProofKind.Violated);
    expect_eq(dl_res.failure, FailureKind.Deadlock);
    expect_eq(dl_res.witness_state, 2 as i64);
    expect_eq(dl_res.witness_actions.length(), 2 as usize);
    expect_eq(dl_res.witness_actions.asSlice()[0], 7 as u32);
    expect_eq(dl_res.witness_actions.asSlice()[1], 7 as u32);

    // 2d. Bounded stop when max_depth is capped below state space diameter
    const bnd_res = exploreStateSpace(
        alloc,
        ExploreConfig{ max_states: 100, max_depth: 2, check_deadlock: true },
        0,
        safeCounterActions,
        safeCounterStep,
        safeCounterInv,
    );
    expect_eq(bnd_res.verdict, ProofKind.Bounded);
    expect_eq(bnd_res.stop_reason, StopReason.MaxDepth);

    // 2e. Mutation Gate: broken mutants MUST be Caught; Proved model is Survived
    const m1 = assertBreaks("counter_overflow_mutant", bug_res.verdict);
    const m2 = assertBreaks("deadlock_mutant", dl_res.verdict);
    const m_surv = assertBreaks("safe_baseline", safe_res.verdict);
    expect_eq(m1, BreakVerdict.Caught);
    expect_eq(m2, BreakVerdict.Caught);
    expect_eq(m_surv, BreakVerdict.Survived);
    const caught_pair: [2]BreakVerdict = [m1, m2];
    expect_eq(allMutantsCaught(caught_pair[0..2]), true);
}

fn testLinearizability(alloc: std.mem.Allocator)! {
    // 3a. Valid concurrent atomic register/counter history:
    //   c1: WRITE(10) [0..20]
    //   c2: ADD(5) -> 15 [5..25]
    //   c3: READ -> 15 [26..30]
    const valid_calls: [3]HistoryCall = [
        HistoryCall{ id: 1, client_id: 1, op_kind: 1, arg: 10, result: 0, invoke_t: 0, return_t: 20, is_indeterminate: false },
        HistoryCall{ id: 2, client_id: 2, op_kind: 2, arg: 5, result: 15, invoke_t: 5, return_t: 25, is_indeterminate: false },
        HistoryCall{ id: 3, client_id: 3, op_kind: 0, arg: 0, result: 15, invoke_t: 26, return_t: 30, is_indeterminate: false },
    ];
    const lin_ok = checkLinearizable(alloc, valid_calls[0..3], 0, registerStep, 10000);
    expect_eq(lin_ok.verdict, ProofKind.Proved);
    expect_eq(lin_ok.failure, FailureKind.None);
    expect_eq(lin_ok.witness_order.length(), 3 as usize);
    expect_eq(lin_ok.witness_order.asSlice()[0], 1 as u32);
    expect_eq(lin_ok.witness_order.asSlice()[1], 2 as u32);
    expect_eq(lin_ok.witness_order.asSlice()[2], 3 as u32);

    // 3b. Real-time violating stale read:
    //   c1: WRITE(42) [0..10]
    //   c2: READ -> 0 [20..30] (invoked strictly AFTER write returned!)
    const stale_calls: [2]HistoryCall = [
        HistoryCall{ id: 10, client_id: 1, op_kind: 1, arg: 42, result: 0, invoke_t: 0, return_t: 10, is_indeterminate: false },
        HistoryCall{ id: 11, client_id: 2, op_kind: 0, arg: 0, result: 0, invoke_t: 20, return_t: 30, is_indeterminate: false },
    ];
    const lin_stale = checkLinearizable(alloc, stale_calls[0..2], 0, registerStep, 10000);
    expect_eq(lin_stale.verdict, ProofKind.Violated);
    expect_eq(lin_stale.failure, FailureKind.Linearizability);

    // 3c. Malformed history (return_t < invoke_t) -> HistoryMalformed
    const malformed_calls: [1]HistoryCall = [
        HistoryCall{ id: 20, client_id: 1, op_kind: 0, arg: 0, result: 0, invoke_t: 50, return_t: 10, is_indeterminate: false },
    ];
    const lin_mal = checkLinearizable(alloc, malformed_calls[0..1], 0, registerStep, 10000);
    expect_eq(lin_mal.verdict, ProofKind.Violated);
    expect_eq(lin_mal.failure, FailureKind.HistoryMalformed);

    // 3d. Indeterminate (:info) call that SUCCEEDS when linearized (explains read 99)
    const indet_applied: [2]HistoryCall = [
        HistoryCall{ id: 30, client_id: 1, op_kind: 1, arg: 99, result: 0, invoke_t: 0, return_t: 0, is_indeterminate: true },
        HistoryCall{ id: 31, client_id: 2, op_kind: 0, arg: 0, result: 99, invoke_t: 10, return_t: 20, is_indeterminate: false },
    ];
    const lin_ind_a = checkLinearizable(alloc, indet_applied[0..2], 0, registerStep, 10000);
    expect_eq(lin_ind_a.verdict, ProofKind.Proved);
    expect_eq(lin_ind_a.witness_order.length(), 2 as usize);
    expect_eq(lin_ind_a.witness_order.asSlice()[0], 30 as u32);
    expect_eq(lin_ind_a.witness_order.asSlice()[1], 31 as u32);

    // 3e. Indeterminate (:info) call that SUCCEEDS when dropped (crashed before taking effect; read sees 0)
    const indet_dropped: [2]HistoryCall = [
        HistoryCall{ id: 40, client_id: 1, op_kind: 1, arg: 99, result: 0, invoke_t: 0, return_t: 0, is_indeterminate: true },
        HistoryCall{ id: 41, client_id: 2, op_kind: 0, arg: 0, result: 0, invoke_t: 10, return_t: 20, is_indeterminate: false },
    ];
    const lin_ind_d = checkLinearizable(alloc, indet_dropped[0..2], 0, registerStep, 10000);
    expect_eq(lin_ind_d.verdict, ProofKind.Proved);
    expect_eq(lin_ind_d.witness_order.length(), 1 as usize);
    expect_eq(lin_ind_d.witness_order.asSlice()[0], 41 as u32);
}

fn testDifferentialTesting(alloc: std.mem.Allocator)! {
    // 4a. Matching fast vs oracle -> Sampled
    const match_rep = runDifferentialI64(
        alloc,
        PropConfig{ seed: 77, trials: 50, use_env_replay: false },
        fastMatchI64,
        oracleMatchI64,
    );
    expect_eq(match_rep.verdict, ProofKind.Sampled);
    expect_eq(match_rep.trials_passed, 50 as usize);

    // 4b. Diverging fastClamp vs oracleClamp -> Violated + DiffDiverge + shrunk to x == 50!
    const diff_rep = runDifferentialI64(
        alloc,
        PropConfig{ seed: 314, trials: 100, max_shrink_replays: 256, use_env_replay: false },
        fastClampI64,
        oracleClampI64,
    );
    expect_eq(diff_rep.verdict, ProofKind.Violated);
    expect_eq(diff_rep.failure, FailureKind.DiffDiverge);
    expect_eq(diff_rep.fast_i64, 51 as i64);
    expect_eq(diff_rep.oracle_i64, 50 as i64);
    expect_eq(std.mem.eql(u8, diff_rep.replay_token.asSlice()[0..4], "cp1_"), true);

    const dec_diff = decodeReplayToken(alloc, diff_rep.replay_token.asSlice());
    expect_eq(dec_diff != null, true);
    if (d := dec_diff) {
        expect_eq(d.choices.length(), 1 as usize);
        expect_eq(d.choices.asSlice()[0], 50 as u64);
    }

    // 4c. Differential bytes catching 'z' corruption and shrinking to single-byte "z"!
    const diff_b = runDifferentialBytes(
        alloc,
        PropConfig{ seed: 2026, trials: 300, max_shrink_replays: 512, use_env_replay: false },
        fastUpperBytes,
        oracleUpperBytes,
    );
    expect_eq(diff_b.verdict, ProofKind.Violated);
    expect_eq(diff_b.failure, FailureKind.DiffDiverge);
    // Minimal failing ASCII input is length 1 containing 'z' (choice value 'z' - 32 = 90) -> 2 choices [1, 90]
    expect_eq(diff_b.shrunk_draws, 2 as usize);
}

fn testReachTrackerAndSwarmMask(alloc: std.mem.Allocator)! {
    // 5a. ReachTracker: expect, always, sometimes, reachable, unreachable, maximize, minimize
    let rt = ReachTracker.init(alloc);
    rt.expect(ReachKind.Always, "balance_nonneg");
    rt.expect(ReachKind.Sometimes, "hit_high_water");
    rt.expect(ReachKind.Reachable, "eviction_path");
    rt.expect(ReachKind.Unreachable, "impossible_branch");

    // Before hits: Always/Sometimes/Reachable fail (3 failed), Unreachable passes!
    expect_eq(rt.failedCount(), 3 as usize);
    expect_eq(rt.checkAll(), false);

    * = rt.always("balance_nonneg", true);
    * = rt.always("balance_nonneg", true);
    * = rt.sometimes("hit_high_water", false);
    * = rt.sometimes("hit_high_water", true);
    rt.reachable("eviction_path");
    rt.maximize("queue_depth", 3);
    rt.maximize("queue_depth", 19);
    rt.maximize("queue_depth", 7);
    rt.minimize("latency_us", 120);
    rt.minimize("latency_us", 14);
    rt.minimize("latency_us", 55);

    expect_eq(rt.checkAll(), true);
    expect_eq(rt.failedCount(), 0 as usize);

    const max_w = rt.watermark("queue_depth");
    expect_eq(max_w != null, true);
    if (w := max_w) {
        expect_eq(w.best, 19 as i64);
        expect_eq(w.last, 7 as i64);
        expect_eq(w.hits, 3 as u64);
    }

    const min_w = rt.watermark("latency_us");
    expect_eq(min_w != null, true);
    if (w := min_w) {
        expect_eq(w.best, 14 as i64);
        expect_eq(w.last, 55 as i64);
    }

    // Triggering Unreachable must immediately cause checkAll() == false
    rt.@"unreachable"("impossible_branch");
    expect_eq(rt.checkAll(), false);
    expect_eq(rt.failedCount(), 1 as usize);

    // 5b. SwarmMask: all, fromBits, fromSeed, enabled, activeCount, pickEnabled
    const m_all = SwarmMask.all(8);
    expect_eq(m_all.activeCount(), 8 as usize);
    expect_eq(m_all.enabled(0), true);
    expect_eq(m_all.enabled(7), true);
    expect_eq(m_all.enabled(8), false);

    const m_bits = SwarmMask.fromBits(0b101010, 6);
    expect_eq(m_bits.activeCount(), 3 as usize);
    expect_eq(m_bits.enabled(0), false);
    expect_eq(m_bits.enabled(1), true);
    expect_eq(m_bits.enabled(3), true);
    expect_eq(m_bits.enabled(5), true);

    const m_seed = SwarmMask.fromSeed(42, 12);
    expect_eq(m_seed.activeCount() >= 1, true);
    expect_eq(m_seed.activeCount() <= 12, true);

    let tape = ChoiceTape.init(alloc, 777);
    const picked = m_bits.pickEnabled(*tape);
    expect_eq(picked != null, true);
    if (idx := picked) {
        expect_eq(m_bits.enabled(idx), true);
    }
}

fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    {
        const alloc = gpa.allocator();
        testPropertyAndShrinking(alloc)?;
        testModelExplorerAndMutationGate(alloc)?;
        testLinearizability(alloc)?;
        testDifferentialTesting(alloc)?;
        testReachTrackerAndSwarmMask(alloc)?;
    }
    const leak_status = gpa.deinit();
    expect_eq(leak_status == .ok, true);
    std.debug.print("ALL VERIFY & PROPERTY TESTS PASSED (0 LEAKS)\n", .{});
}
