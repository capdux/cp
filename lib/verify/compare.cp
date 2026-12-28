// Origin: Absorbed from _ref/blood/pkg/verify (MIT, anomalyco/blood)
// ============================================================================
// lib/verify/compare.cp — Differential Testing & Fail-First Mutation Gate
// (Pure Safe CP Strict-RAII)
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    ChoiceTape,
    PropConfig,
    ShrinkStats,
    ShrinkResult,
    deriveTrialSeed,
    encodeReplayToken,
    decodeReplayToken,
    getEnvReplayToken,
} from "../test_runner/property";
import { ProofKind, FailureKind } from "./model";

/// Outcome of differential testing (`fast_fn` vs `oracle_fn`) over `ChoiceTape` trials.
pub struct DiffReport {
    pub verdict: ProofKind = ProofKind.Sampled,
    pub failure: FailureKind = FailureKind.None,
    pub trials_passed: usize = 0,
    pub trials_rejected: usize = 0,
    pub failing_seed: u64 = 0,
    pub shrink_steps: usize = 0,
    pub original_draws: usize = 0,
    pub shrunk_draws: usize = 0,
    pub fast_i64: i64 = 0,
    pub oracle_i64: i64 = 0,
    pub replay_token: OwnedBytes,

    pub fn isMatched(): bool {
        return _.verdict == ProofKind.Sampled;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.replay_token.deinit();
    }
}

fn copyChoices(dst: *ManagedVec<u64>, src: []const u64) {
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return;
    }
}

fn removeRangeChoices(dst: *ManagedVec<u64>, src: []const u64, rm_start: usize, rm_end: usize) {
    dst.clearRetainingCapacity();
    if (rm_start > 0) {
        dst.appendSlice(src[0..rm_start]) catch return;
    }
    if (rm_end < src.len) {
        dst.appendSlice(src[rm_end..src.len]) catch return;
    }
}

fn evalDiffI64Replay(
    alloc: std.mem.Allocator,
    seed: u64,
    choices: []const u64,
    fast_fn: auto,
    oracle_fn: auto,
    out_used: *usize,
    out_fast: *i64,
    out_oracle: *i64,
): bool {
    let ta = ChoiceTape.fromChoices(alloc, seed, choices);
    const f_val: i64 = fast_fn(*ta);
    if (ta.isRejected()) return false;

    let tb = ChoiceTape.fromChoices(alloc, seed, ta.recordedChoices());
    const o_val: i64 = oracle_fn(*tb);
    if (tb.isRejected()) return false;

    if (f_val != o_val) {
        const ua = ta.drawCount();
        const ub = tb.drawCount();
        out_used.* = if (ua >= ub) ua else ub;
        out_fast.* = f_val;
        out_oracle.* = o_val;
        return true;
    }
    return false;
}

fn evalDiffBytesReplay(
    alloc: std.mem.Allocator,
    seed: u64,
    choices: []const u64,
    fast_fn: auto,
    oracle_fn: auto,
    out_used: *usize,
): bool {
    let ta = ChoiceTape.fromChoices(alloc, seed, choices);
    const f_bytes: OwnedBytes = fast_fn(*ta);
    if (ta.isRejected()) return false;

    let tb = ChoiceTape.fromChoices(alloc, seed, ta.recordedChoices());
    const o_bytes: OwnedBytes = oracle_fn(*tb);
    if (tb.isRejected()) return false;

    if (!std.mem.eql(u8, f_bytes.asSlice(), o_bytes.asSlice())) {
        const ua = ta.drawCount();
        const ub = tb.drawCount();
        out_used.* = if (ua >= ub) ua else ub;
        return true;
    }
    return false;
}

/// Runs differential testing comparing `fast_fn(*ChoiceTape): i64` against `oracle_fn(*ChoiceTape): i64`,
/// automatically shrinking any diverging input via ShortLex and emitting a `cp1_` replay token.
pub fn runDifferentialI64(
    alloc: std.mem.Allocator,
    cfg: PropConfig,
    fast_fn: auto,
    oracle_fn: auto,
): DiffReport {
    let active_replay: []const u8 = cfg.replay_token;
    if (active_replay.len == 0 && cfg.use_env_replay) {
        if (env_tok := getEnvReplayToken()) {
            active_replay = env_tok;
        }
    }

    if (active_replay.len > 0) {
        const dec_opt = decodeReplayToken(alloc, active_replay);
        if (decoded := dec_opt) {
            let used: usize = 0;
            let f_val: i64 = 0;
            let o_val: i64 = 0;
            let ta = ChoiceTape.fromChoices(alloc, decoded.seed, decoded.choices.asSlice());
            const fa: i64 = fast_fn(*ta);
            if (ta.isRejected()) {
                return DiffReport{
                    verdict: ProofKind.Unknown,
                    failure: FailureKind.None,
                    trials_rejected: 1,
                    failing_seed: decoded.seed,
                    original_draws: decoded.choices.length(),
                    shrunk_draws: ta.drawCount(),
                    replay_token: OwnedBytes.init(alloc),
                };
            }
            let tb = ChoiceTape.fromChoices(alloc, decoded.seed, ta.recordedChoices());
            const oa: i64 = oracle_fn(*tb);
            if (tb.isRejected()) {
                return DiffReport{
                    verdict: ProofKind.Unknown,
                    failure: FailureKind.None,
                    trials_rejected: 1,
                    failing_seed: decoded.seed,
                    original_draws: decoded.choices.length(),
                    shrunk_draws: tb.drawCount(),
                    replay_token: OwnedBytes.init(alloc),
                };
            }
            * = used;
            f_val = fa;
            o_val = oa;
            if (f_val != o_val) {
                let tok = encodeReplayToken(alloc, decoded.seed, ta.recordedChoices());
                return DiffReport{
                    verdict: ProofKind.Violated,
                    failure: FailureKind.DiffDiverge,
                    failing_seed: decoded.seed,
                    original_draws: decoded.choices.length(),
                    shrunk_draws: ta.drawCount(),
                    fast_i64: f_val,
                    oracle_i64: o_val,
                    replay_token: move tok,
                };
            }
            return DiffReport{
                verdict: ProofKind.Sampled,
                failure: FailureKind.None,
                trials_passed: 1,
                fast_i64: f_val,
                oracle_i64: o_val,
                replay_token: OwnedBytes.init(alloc),
            };
        } else {
            let bad = OwnedBytes.init(alloc);
            bad.appendSlice(active_replay) catch {};
            return DiffReport{
                verdict: ProofKind.Unknown,
                failure: FailureKind.Custom,
                replay_token: move bad,
            };
        }
    }

    if (cfg.trials == 0) {
        return DiffReport{
            verdict: ProofKind.Unknown,
            failure: FailureKind.None,
            replay_token: OwnedBytes.init(alloc),
        };
    }

    let passed: usize = 0;
    let rejected: usize = 0;
    let t: usize = 0;
    while (t < cfg.trials) : (t += 1) {
        const trial_seed = deriveTrialSeed(cfg.seed, t as u64);
        let ta = ChoiceTape.initWithLimit(alloc, trial_seed, cfg.max_draws);
        const f_val: i64 = fast_fn(*ta);
        if (ta.isRejected()) {
            rejected += 1;
            continue;
        }
        let tb = ChoiceTape.fromChoices(alloc, trial_seed, ta.recordedChoices());
        const o_val: i64 = oracle_fn(*tb);
        if (tb.isRejected()) {
            rejected += 1;
            continue;
        }
        if (f_val == o_val) {
            passed += 1;
            continue;
        }

        // Divergence found — shrink via ShortLex!
        const orig_slice = ta.recordedChoices();
        let best = ManagedVec<u64>.init(alloc);
        let cand = ManagedVec<u64>.init(alloc);
        best.appendSlice(orig_slice) catch {};

        let best_fast: i64 = f_val;
        let best_oracle: i64 = o_val;
        let replays: usize = 0;
        let shrinks: usize = 0;
        let improved = true;

        while (improved && replays < cfg.max_shrink_replays && best.length() > 0) {
            improved = false;

            // Suffix & chunk deletion.
            let chunk: usize = best.length() / 2;
            while (chunk > 0 && replays < cfg.max_shrink_replays && best.length() > 0) {
                let pos: usize = 0;
                while (pos < best.length() && replays < cfg.max_shrink_replays) {
                    const end_pos = if (pos + chunk <= best.length()) pos + chunk else best.length();
                    if (end_pos - pos < best.length()) {
                        removeRangeChoices(*cand, best.asSlice(), pos, end_pos);
                        let used: usize = 0;
                        let cf: i64 = 0;
                        let co: i64 = 0;
                        replays += 1;
                        if (evalDiffI64Replay(alloc, trial_seed, cand.asSlice(), fast_fn, oracle_fn, *used, *cf, *co)) {
                            const take = if (used <= cand.length()) used else cand.length();
                            copyChoices(*best, cand.asSlice()[0..take]);
                            best_fast = cf;
                            best_oracle = co;
                            shrinks += 1;
                            improved = true;
                            continue;
                        }
                    }
                    pos += chunk;
                }
                chunk /= 2;
            }

            // Single-element deletion.
            let del_i: usize = best.length();
            while (del_i > 0 && replays < cfg.max_shrink_replays) {
                del_i -= 1;
                removeRangeChoices(*cand, best.asSlice(), del_i, del_i + 1);
                let used: usize = 0;
                let cf: i64 = 0;
                let co: i64 = 0;
                replays += 1;
                if (evalDiffI64Replay(alloc, trial_seed, cand.asSlice(), fast_fn, oracle_fn, *used, *cf, *co)) {
                    const take = if (used <= cand.length()) used else cand.length();
                    copyChoices(*best, cand.asSlice()[0..take]);
                    best_fast = cf;
                    best_oracle = co;
                    shrinks += 1;
                    improved = true;
                }
            }

            // Zero & binary-search minimization.
            let ei: usize = 0;
            while (ei < best.length() && replays < cfg.max_shrink_replays) : (ei += 1) {
                const cur_v = best.asSlice()[ei];
                if (cur_v == 0) continue;

                copyChoices(*cand, best.asSlice());
                cand.asMutSlice()[ei] = 0;
                let uz: usize = 0;
                let zf: i64 = 0;
                let zo: i64 = 0;
                replays += 1;
                if (evalDiffI64Replay(alloc, trial_seed, cand.asSlice(), fast_fn, oracle_fn, *uz, *zf, *zo)) {
                    const take = if (uz <= cand.length()) uz else cand.length();
                    copyChoices(*best, cand.asSlice()[0..take]);
                    best_fast = zf;
                    best_oracle = zo;
                    shrinks += 1;
                    improved = true;
                    continue;
                }

                let lo: u64 = 0;
                let hi: u64 = cur_v;
                while (lo + 1 < hi && replays < cfg.max_shrink_replays) {
                    const mid: u64 = lo + (hi - lo) / 2;
                    copyChoices(*cand, best.asSlice());
                    cand.asMutSlice()[ei] = mid;
                    let um: usize = 0;
                    let mf: i64 = 0;
                    let mo: i64 = 0;
                    replays += 1;
                    if (evalDiffI64Replay(alloc, trial_seed, cand.asSlice(), fast_fn, oracle_fn, *um, *mf, *mo)) {
                        hi = mid;
                        const take = if (um <= cand.length()) um else cand.length();
                        copyChoices(*best, cand.asSlice()[0..take]);
                        best_fast = mf;
                        best_oracle = mo;
                        shrinks += 1;
                        improved = true;
                        if (ei >= best.length()) break;
                    } else {
                        lo = mid;
                    }
                }
            }
        }

        let tok = encodeReplayToken(alloc, trial_seed, best.asSlice());
        return DiffReport{
            verdict: ProofKind.Violated,
            failure: FailureKind.DiffDiverge,
            trials_passed: passed,
            trials_rejected: rejected,
            failing_seed: trial_seed,
            shrink_steps: shrinks,
            original_draws: orig_slice.len,
            shrunk_draws: best.length(),
            fast_i64: best_fast,
            oracle_i64: best_oracle,
            replay_token: move tok,
        };
    }

    const verdict = if (passed == 0 && rejected > 0) ProofKind.Unknown else ProofKind.Sampled;
    return DiffReport{
        verdict: verdict,
        failure: FailureKind.None,
        trials_passed: passed,
        trials_rejected: rejected,
        replay_token: OwnedBytes.init(alloc),
    };
}

/// Runs differential testing comparing `fast_fn(*ChoiceTape): OwnedBytes` against
/// `oracle_fn(*ChoiceTape): OwnedBytes`, shrinking any diverging input via ShortLex.
pub fn runDifferentialBytes(
    alloc: std.mem.Allocator,
    cfg: PropConfig,
    fast_fn: auto,
    oracle_fn: auto,
): DiffReport {
    let active_replay: []const u8 = cfg.replay_token;
    if (active_replay.len == 0 && cfg.use_env_replay) {
        if (env_tok := getEnvReplayToken()) {
            active_replay = env_tok;
        }
    }

    if (active_replay.len > 0) {
        const dec_opt = decodeReplayToken(alloc, active_replay);
        if (decoded := dec_opt) {
            let ta = ChoiceTape.fromChoices(alloc, decoded.seed, decoded.choices.asSlice());
            const f_bytes: OwnedBytes = fast_fn(*ta);
            if (ta.isRejected()) {
                return DiffReport{
                    verdict: ProofKind.Unknown,
                    failure: FailureKind.None,
                    trials_rejected: 1,
                    failing_seed: decoded.seed,
                    replay_token: OwnedBytes.init(alloc),
                };
            }
            let tb = ChoiceTape.fromChoices(alloc, decoded.seed, ta.recordedChoices());
            const o_bytes: OwnedBytes = oracle_fn(*tb);
            if (tb.isRejected()) {
                return DiffReport{
                    verdict: ProofKind.Unknown,
                    failure: FailureKind.None,
                    trials_rejected: 1,
                    failing_seed: decoded.seed,
                    replay_token: OwnedBytes.init(alloc),
                };
            }
            if (!std.mem.eql(u8, f_bytes.asSlice(), o_bytes.asSlice())) {
                let tok = encodeReplayToken(alloc, decoded.seed, ta.recordedChoices());
                return DiffReport{
                    verdict: ProofKind.Violated,
                    failure: FailureKind.DiffDiverge,
                    failing_seed: decoded.seed,
                    original_draws: decoded.choices.length(),
                    shrunk_draws: ta.drawCount(),
                    replay_token: move tok,
                };
            }
            return DiffReport{
                verdict: ProofKind.Sampled,
                failure: FailureKind.None,
                trials_passed: 1,
                replay_token: OwnedBytes.init(alloc),
            };
        } else {
            let bad = OwnedBytes.init(alloc);
            bad.appendSlice(active_replay) catch {};
            return DiffReport{
                verdict: ProofKind.Unknown,
                failure: FailureKind.Custom,
                replay_token: move bad,
            };
        }
    }

    if (cfg.trials == 0) {
        return DiffReport{
            verdict: ProofKind.Unknown,
            failure: FailureKind.None,
            replay_token: OwnedBytes.init(alloc),
        };
    }

    let passed: usize = 0;
    let rejected: usize = 0;
    let t: usize = 0;
    while (t < cfg.trials) : (t += 1) {
        const trial_seed = deriveTrialSeed(cfg.seed, t as u64);
        let ta = ChoiceTape.initWithLimit(alloc, trial_seed, cfg.max_draws);
        const f_bytes: OwnedBytes = fast_fn(*ta);
        if (ta.isRejected()) {
            rejected += 1;
            continue;
        }
        let tb = ChoiceTape.fromChoices(alloc, trial_seed, ta.recordedChoices());
        const o_bytes: OwnedBytes = oracle_fn(*tb);
        if (tb.isRejected()) {
            rejected += 1;
            continue;
        }
        if (std.mem.eql(u8, f_bytes.asSlice(), o_bytes.asSlice())) {
            passed += 1;
            continue;
        }

        const orig_slice = ta.recordedChoices();
        let best = ManagedVec<u64>.init(alloc);
        let cand = ManagedVec<u64>.init(alloc);
        best.appendSlice(orig_slice) catch {};

        let replays: usize = 0;
        let shrinks: usize = 0;
        let improved = true;

        while (improved && replays < cfg.max_shrink_replays && best.length() > 0) {
            improved = false;

            let chunk: usize = best.length() / 2;
            while (chunk > 0 && replays < cfg.max_shrink_replays && best.length() > 0) {
                let pos: usize = 0;
                while (pos < best.length() && replays < cfg.max_shrink_replays) {
                    const end_pos = if (pos + chunk <= best.length()) pos + chunk else best.length();
                    if (end_pos - pos < best.length()) {
                        removeRangeChoices(*cand, best.asSlice(), pos, end_pos);
                        let used: usize = 0;
                        replays += 1;
                        if (evalDiffBytesReplay(alloc, trial_seed, cand.asSlice(), fast_fn, oracle_fn, *used)) {
                            const take = if (used <= cand.length()) used else cand.length();
                            copyChoices(*best, cand.asSlice()[0..take]);
                            shrinks += 1;
                            improved = true;
                            continue;
                        }
                    }
                    pos += chunk;
                }
                chunk /= 2;
            }

            let del_i: usize = best.length();
            while (del_i > 0 && replays < cfg.max_shrink_replays) {
                del_i -= 1;
                removeRangeChoices(*cand, best.asSlice(), del_i, del_i + 1);
                let used: usize = 0;
                replays += 1;
                if (evalDiffBytesReplay(alloc, trial_seed, cand.asSlice(), fast_fn, oracle_fn, *used)) {
                    const take = if (used <= cand.length()) used else cand.length();
                    copyChoices(*best, cand.asSlice()[0..take]);
                    shrinks += 1;
                    improved = true;
                }
            }

            let ei: usize = 0;
            while (ei < best.length() && replays < cfg.max_shrink_replays) : (ei += 1) {
                const cur_v = best.asSlice()[ei];
                if (cur_v == 0) continue;

                copyChoices(*cand, best.asSlice());
                cand.asMutSlice()[ei] = 0;
                let uz: usize = 0;
                replays += 1;
                if (evalDiffBytesReplay(alloc, trial_seed, cand.asSlice(), fast_fn, oracle_fn, *uz)) {
                    const take = if (uz <= cand.length()) uz else cand.length();
                    copyChoices(*best, cand.asSlice()[0..take]);
                    shrinks += 1;
                    improved = true;
                    continue;
                }

                let lo: u64 = 0;
                let hi: u64 = cur_v;
                while (lo + 1 < hi && replays < cfg.max_shrink_replays) {
                    const mid: u64 = lo + (hi - lo) / 2;
                    copyChoices(*cand, best.asSlice());
                    cand.asMutSlice()[ei] = mid;
                    let um: usize = 0;
                    replays += 1;
                    if (evalDiffBytesReplay(alloc, trial_seed, cand.asSlice(), fast_fn, oracle_fn, *um)) {
                        hi = mid;
                        const take = if (um <= cand.length()) um else cand.length();
                        copyChoices(*best, cand.asSlice()[0..take]);
                        shrinks += 1;
                        improved = true;
                        if (ei >= best.length()) break;
                    } else {
                        lo = mid;
                    }
                }
            }
        }

        let tok = encodeReplayToken(alloc, trial_seed, best.asSlice());
        return DiffReport{
            verdict: ProofKind.Violated,
            failure: FailureKind.DiffDiverge,
            trials_passed: passed,
            trials_rejected: rejected,
            failing_seed: trial_seed,
            shrink_steps: shrinks,
            original_draws: orig_slice.len,
            shrunk_draws: best.length(),
            replay_token: move tok,
        };
    }

    const verdict = if (passed == 0 && rejected > 0) ProofKind.Unknown else ProofKind.Sampled;
    return DiffReport{
        verdict: verdict,
        failure: FailureKind.None,
        trials_passed: passed,
        trials_rejected: rejected,
        replay_token: OwnedBytes.init(alloc),
    };
}

// ----------------------------------------------------------------------------
// Fail-First Mutation Gate ("a check you have never seen fail proves nothing")
// ----------------------------------------------------------------------------

/// Verdict of a fail-first mutation gate check.
pub enum BreakVerdict: u8 {
    Caught = 0,
    Survived = 1,
}

/// Named mutation gate record.
pub struct BreakCheckResult {
    pub name: []const u8 = "",
    pub verdict: BreakVerdict = BreakVerdict.Survived,
    pub mutant_verdict: ProofKind = ProofKind.Unknown,
}

/// Fail-first mutation gate: returns `BreakVerdict.Caught` iff `mutant_verdict == ProofKind.Violated`.
/// Any non-violated outcome (`Proved`, `Bounded`, `Sampled`, `Unknown`) returns `BreakVerdict.Survived`.
pub fn assertBreaks(name: []const u8, mutant_verdict: ProofKind): BreakVerdict {
    * = name;
    return if (mutant_verdict == ProofKind.Violated) BreakVerdict.Caught else BreakVerdict.Survived;
}

/// Structured variant of `assertBreaks` retaining the mutant name and observed verdict.
pub fn checkBreaks(name: []const u8, mutant_verdict: ProofKind): BreakCheckResult {
    return BreakCheckResult{
        name: name,
        verdict: assertBreaks(name, mutant_verdict),
        mutant_verdict: mutant_verdict,
    };
}

/// Returns `true` iff `verdicts` is non-empty and every mutant was `BreakVerdict.Caught`.
pub fn allMutantsCaught(verdicts: []const BreakVerdict): bool {
    if (verdicts.len == 0) return false;
    let i: usize = 0;
    while (i < verdicts.len) : (i += 1) {
        if (verdicts[i] != BreakVerdict.Caught) return false;
    }
    return true;
}
