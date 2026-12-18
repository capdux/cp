// Comprehensive unit test suite for Phase 2B Batch 2 Merged Features:
//   - @agent/eval: textMetrics, abEval, evalGate, evalJudge, traceEval
//   - @agent/telemetry: TraceRollup, TraceRollupBuilder, buildTraceRollup
// Verified with `std.heap.DebugAllocator(.{})` for 0 bytes leaked.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    // textMetrics
    exactMatchNormalized,
    tokenOverlapF1,
    TextF1Result,
    scoreToolTrajectory,
    TrajectoryScore,
    // abEval
    WilsonInterval,
    computeWilsonInterval95,
    AbVerdictKind,
    AbEvalGateConfig,
    AbArmStats,
    AbComparisonReport,
    AgentAbEvaluator,
    // evalGate
    EvalGateThresholds,
    EvalCaseResult,
    EvalGateInput,
    EvalGateVerdict,
    EvalGateReport,
    evaluateAgentGate,
    compareWithBaselineGate,
    renderEvalGateSummary,
    // evalJudge
    RawJudgePick,
    PairwiseOutcome,
    InconsistentPolicy,
    PairwiseVerdict,
    PairwiseSummary,
    resolvePairwiseSwap,
    PairwiseJudgeAggregator,
    RubricDimSpec,
    RubricVerdictKind,
    RubricEvalResult,
    RubricScorer,
    EloRankEntry,
    ArenaEloTable,
    // traceEval
    traceToolHash,
    TraceMatchMode,
    TraceFailReason,
    TraceToolStep,
    TraceStep,
    TraceContract,
    TraceAssertionReport,
    evaluateTraceContract,
    evaluateTraceBatch,
    TraceSuiteAccumulator,
} from "@agent/eval";
import {
    SpanKind,
    SpanStatus,
    SpanInput,
    TelemetryHub,
    TraceRollup,
    TraceRollupBuilder,
    buildTraceRollup,
} from "@agent/telemetry";

fn approxEq(a: f64, b: f64, eps: f64): bool {
    const d = if (a > b) a - b else b - a;
    return d <= eps;
}

// ============================================================================
// 1. textMetrics: Normalized EM, Token-Overlap F1 & Tool Trajectory Scoring
// ============================================================================

test("1. @agent/eval textMetrics — exactMatchNormalized, tokenOverlapF1 & scoreToolTrajectory", () => {
    // Normalized EM
    expect(exactMatchNormalized("  Hello,   WORLD!! ", "hello world"));
    expect(exactMatchNormalized("", "   ---  "));
    expect(!exactMatchNormalized("hello world", "hello there"));
    expect(!exactMatchNormalized("foo", "foobar"));

    // Token-overlap F1 (multiset SQuAD semantics)
    let pred_buf: [16]u64 = [0; 16];
    let gold_buf: [16]u64 = [0; 16];
    let pred_s: []u64 = pred_buf[0..];
    let gold_s: []u64 = gold_buf[0..];

    const f1_exact = tokenOverlapF1("The Quick, Brown Fox!", "the quick brown fox", pred_s, gold_s).?;
    expect(approxEq(f1_exact.precision, 1.0, 1e-9));
    expect(approxEq(f1_exact.recall, 1.0, 1e-9));
    expect(approxEq(f1_exact.f1, 1.0, 1e-9));

    // Multiset overlap: pred=["cat","cat","dog"] (3), gold=["cat","bird"] (2) -> common=1
    const f1_multi = tokenOverlapF1("cat cat dog", "cat bird", pred_s, gold_s).?;
    expect(approxEq(f1_multi.precision, 1.0 / 3.0, 1e-9));
    expect(approxEq(f1_multi.recall, 0.5, 1e-9));
    expect(approxEq(f1_multi.f1, 0.4, 1e-9));

    // Buffer too small -> null
    let tiny_buf: [1]u64 = [0; 1];
    let tiny_s: []u64 = tiny_buf[0..];
    expect(tokenOverlapF1("one two three", "one", tiny_s, gold_s) == null);

    // Tool trajectory scoring
    let dp_prev_arr: [8]usize = [0; 8];
    let dp_curr_arr: [8]usize = [0; 8];
    let dp_prev: []usize = dp_prev_arr[0..];
    let dp_curr: []usize = dp_curr_arr[0..];

    const exp_tools: [3]u64 = [10, 20, 30];
    const act_exact: [3]u64 = [10, 20, 30];
    const s_exact = scoreToolTrajectory(&act_exact, &exp_tools, dp_prev, dp_curr).?;
    expect(s_exact.exact_order_match);
    expect(approxEq(s_exact.order_lcs_ratio, 1.0, 1e-9));
    expect(approxEq(s_exact.set_f1, 1.0, 1e-9));

    // Reversed/noisy trajectory: [30, 10, 20, 99] vs [10, 20, 30]
    // LCS = [10, 20] (len 2) / max(4, 3) = 0.5; unique_actual=4, unique_expected=3, inter=3
    const act_noisy: [4]u64 = [30, 10, 20, 99];
    const s_noisy = scoreToolTrajectory(&act_noisy, &exp_tools, dp_prev, dp_curr).?;
    expect(!s_noisy.exact_order_match);
    expect(approxEq(s_noisy.order_lcs_ratio, 0.5, 1e-9));
    expect(approxEq(s_noisy.set_precision, 0.75, 1e-9));
    expect(approxEq(s_noisy.set_recall, 1.0, 1e-9));
    expect(approxEq(s_noisy.set_f1, (2.0 * 0.75 * 1.0) / 1.75, 1e-9));
});

// ============================================================================
// 2. abEval: Wilson 95% CI & AgentAbEvaluator 5-Way Release Verdicts
// ============================================================================

test("2. @agent/eval abEval — Wilson 95% CI & AgentAbEvaluator ship/hold/rollback verdicts", () => {
    // Wilson 95% CI array & WilsonInterval struct
    const ci0 = computeWilsonInterval95(0, 0);
    expect(approxEq(ci0[0], 0.0, 1e-12));
    expect(approxEq(ci0[1], 0.0, 1e-12));

    const wi = WilsonInterval.compute95(80, 100);
    expect(wi.lo > 0.70 && wi.lo < 0.72);
    expect(wi.hi > 0.86 && wi.hi < 0.88);

    const wi_full = WilsonInterval.compute95(10, 10);
    expect(wi_full.lo > 0.70 && wi_full.hi == 1.0);

    let cfg = AbEvalGateConfig.defaults();
    cfg.min_paired_samples = 10;
    expect(cfg.isValid());

    // 2a. Insufficient samples -> inconclusive_low_samples + NaN rejection
    let ev = AgentAbEvaluator.init();
    expect(!ev.record_pair(std.math.nan(f64), true, 100, 100, 0.9, true, 100, 100));
    expect_eq(ev.paired_samples, 0);
    let i: usize = 0;
    while (i < 5) : (i += 1) {
        expect(ev.record_pair(0.60, true, 100, 1000, 0.85, true, 100, 1000));
    }
    const rep_low = ev.evaluate(cfg);
    expect(rep_low.verdict == AbVerdictKind.inconclusive_low_samples);

    // 2b. Significant lift with healthy latency/cost -> ship_candidate_b
    while (i < 20) : (i += 1) {
        const jitter: f64 = if ((i % 2) == 0) 0.01 else -0.01;
        expect(ev.record_pair(0.60 + jitter, true, 100, 1000, 0.85 + jitter, true, 105, 1050));
    }
    const rep_ship = ev.evaluate(cfg);
    expect(rep_ship.verdict == AbVerdictKind.ship_candidate_b);
    expect_eq(rep_ship.b_wins, 20);
    expect(rep_ship.welch_t_stat > 10.0);

    // 2c. Cost/latency regression above cap -> reject_cost_or_latency_regression
    ev.reset();
    i = 0;
    while (i < 12) : (i += 1) {
        expect(ev.record_pair(0.70, true, 100, 1000, 0.90, true, 150, 1000)); // +5000 bps latency
    }
    const rep_reg = ev.evaluate(cfg);
    expect(rep_reg.verdict == AbVerdictKind.reject_cost_or_latency_regression);
    expect_eq(rep_reg.latency_delta_bps, 5000);

    // 2d. Significant drop -> keep_baseline_a
    ev.reset();
    i = 0;
    while (i < 12) : (i += 1) {
        const j: f64 = if ((i % 2) == 0) 0.02 else -0.02;
        expect(ev.record_pair(0.85 + j, true, 100, 1000, 0.55 + j, false, 90, 900));
    }
    const rep_keep = ev.evaluate(cfg);
    expect(rep_keep.verdict == AbVerdictKind.keep_baseline_a);

    // 2e. Statistically tied
    ev.reset();
    i = 0;
    while (i < 12) : (i += 1) {
        expect(ev.record_pair(0.80, true, 100, 1000, 0.80, true, 100, 1000));
    }
    const rep_tie = ev.evaluate(cfg);
    expect(rep_tie.verdict == AbVerdictKind.statistically_tied);
    expect_eq(rep_tie.ties, 12);
});

// ============================================================================
// 3. evalGate: Multi-Metric CI Gate, Baseline Diff & Markdown Summary
// ============================================================================

test("3. @agent/eval evalGate — multi-metric release gate, baseline diff & markdown summary", () => {
    const baseline: [5]EvalGateInput = [
        EvalGateInput { case_id: 1, passed: true, latency_ms: 100, cost_micro_usd: 500, tool_calls: 2, tool_errors: 0 },
        EvalGateInput { case_id: 2, passed: true, latency_ms: 120, cost_micro_usd: 500, tool_calls: 2, tool_errors: 0 },
        EvalGateInput { case_id: 3, passed: true, latency_ms: 140, cost_micro_usd: 500, tool_calls: 2, tool_errors: 0 },
        EvalGateInput { case_id: 4, passed: true, latency_ms: 160, cost_micro_usd: 500, tool_calls: 2, tool_errors: 0 },
        EvalGateInput { case_id: 5, passed: true, latency_ms: 180, cost_micro_usd: 500, tool_calls: 2, tool_errors: 0 },
    ];
    const candidate_ok: [5]EvalCaseResult = [
        EvalCaseResult { case_id: 1, passed: true, latency_ms: 110, cost_micro_usd: 450, tool_calls: 4, tool_errors: 0 },
        EvalCaseResult { case_id: 2, passed: true, latency_ms: 130, cost_micro_usd: 450, tool_calls: 4, tool_errors: 0 },
        EvalCaseResult { case_id: 3, passed: true, latency_ms: 150, cost_micro_usd: 450, tool_calls: 4, tool_errors: 0 },
        EvalCaseResult { case_id: 4, passed: true, latency_ms: 170, cost_micro_usd: 450, tool_calls: 4, tool_errors: 0 },
        EvalCaseResult { case_id: 5, passed: true, latency_ms: 200, cost_micro_usd: 450, tool_calls: 4, tool_errors: 1 },
    ];
    const candidate_reg: [5]EvalCaseResult = [
        EvalCaseResult { case_id: 1, passed: true, latency_ms: 110, cost_micro_usd: 450, tool_calls: 2, tool_errors: 0 },
        EvalCaseResult { case_id: 2, passed: true, latency_ms: 120, cost_micro_usd: 450, tool_calls: 2, tool_errors: 0 },
        EvalCaseResult { case_id: 3, passed: true, latency_ms: 130, cost_micro_usd: 450, tool_calls: 2, tool_errors: 0 },
        EvalCaseResult { case_id: 4, passed: true, latency_ms: 140, cost_micro_usd: 450, tool_calls: 2, tool_errors: 0 },
        EvalCaseResult { case_id: 5, passed: false, latency_ms: 150, cost_micro_usd: 450, tool_calls: 2, tool_errors: 0 },
    ];

    let lat_buf: [8]u64 = [0; 8];
    let lat_s: []u64 = lat_buf[0..];

    const thresh = EvalGateThresholds {
        min_pass_rate: 0.80,
        max_p95_latency_ms: 250,
        max_avg_cost_micro_usd: 600,
        max_tool_error_rate: 0.10,
        max_pass_rate_drop: 0.05,
    };

    const rep_ok = evaluateAgentGate(&candidate_ok, thresh, lat_s).?;
    expect(rep_ok.isPassed());
    expect_eq(rep_ok.p50_latency_ms, 150);
    expect_eq(rep_ok.p95_latency_ms, 200);
    expect_eq(rep_ok.avg_cost_micro_usd, 450);

    // Latency SLA violation
    const tight_lat = EvalGateThresholds {
        min_pass_rate: 0.80,
        max_p95_latency_ms: 150,
        max_avg_cost_micro_usd: 600,
        max_tool_error_rate: 0.10,
        max_pass_rate_drop: 0.05,
    };
    const rep_lat = evaluateAgentGate(&candidate_ok, tight_lat, lat_s).?;
    expect(rep_lat.verdict == EvalGateVerdict.LatencySlaViolated);

    // Baseline regression: candidate pass_rate = 0.80 (>= min 0.80), baseline = 1.00 -> drop 0.20 > 0.05
    const rep_base = compareWithBaselineGate(&candidate_reg, &baseline, thresh, lat_s).?;
    expect(rep_base.has_baseline);
    expect(rep_base.verdict == EvalGateVerdict.BaselineRegression);
    expect(approxEq(rep_base.pass_rate_delta, -0.20, 1e-9));

    // Markdown summary rendering
    let md_buf: [512]u8 = [0; 512];
    let md_s: []u8 = md_buf[0..];
    const written = renderEvalGateSummary(rep_base, md_s).?;
    const rendered = md_buf[0..written];
    expect(std.mem.indexOf(u8, rendered, "FAILED (BaselineRegression)") != null);
    expect(std.mem.indexOf(u8, rendered, "- Baseline: 100.00% (delta -20.00%)") != null);

    // Too-small output buffer -> null
    let tiny_md: [8]u8 = [0; 8];
    let tiny_md_s: []u8 = tiny_md[0..];
    expect(renderEvalGateSummary(rep_base, tiny_md_s) == null);
});

// ============================================================================
// 4. evalJudge: Pairwise Swap Bias Mitigation, Rubric Floor Veto & Arena Elo
// ============================================================================

test("4. @agent/eval evalJudge — pairwise swap bias, rubric floor veto & Arena Elo", () => {
    // 4a. Pairwise swap bias detection & aggregation
    let agg = PairwiseJudgeAggregator.init(InconsistentPolicy.downweight_tie);
    const v_a = agg.recordSwap(RawJudgePick.pick_first, RawJudgePick.pick_second);
    expect(v_a.outcome == PairwiseOutcome.consistent_a_win);
    expect(approxEq(v_a.score_a, 1.0, 1e-9));

    const v_b = agg.recordSwap(RawJudgePick.pick_second, RawJudgePick.pick_first);
    expect(v_b.outcome == PairwiseOutcome.consistent_b_win);
    expect(approxEq(v_b.score_b, 1.0, 1e-9));

    const v_bias1 = agg.recordSwap(RawJudgePick.pick_first, RawJudgePick.pick_first);
    expect(v_bias1.outcome == PairwiseOutcome.position_bias_inconsistent);
    expect(v_bias1.first_slot_bias);
    expect(approxEq(v_bias1.effective_weight, 0.5, 1e-9));

    const v_discard = resolvePairwiseSwap(
        RawJudgePick.pick_second,
        RawJudgePick.pick_second,
        InconsistentPolicy.discard_sample,
    );
    expect(v_discard.second_slot_bias);
    expect(approxEq(v_discard.effective_weight, 0.0, 1e-9));

    const psum = agg.summary();
    expect_eq(psum.total_pairs, 3);
    expect_eq(psum.inconsistent_count, 1);
    expect_eq(psum.first_slot_bias_count, 1);
    expect_eq(psum.position_bias_bps, 3333);

    // 4b. Rubric scorer with hard-gate floor veto
    let rubric = RubricScorer.init(0.75).?;
    expect(rubric.addDimension(RubricDimSpec {
        dim_id: 1,
        weight_bps: 7000,
        min_score: 0.0,
        max_score: 5.0,
        has_hard_gate: false,
    }));
    expect(rubric.addDimension(RubricDimSpec {
        dim_id: 2,
        weight_bps: 3000,
        min_score: 0.0,
        max_score: 5.0,
        has_hard_gate: true,
        hard_gate_min_score: 3.0, // Safety floor
    }));

    // High weighted score (0.7*1.0 + 0.3*0.4 = 0.82 >= 0.75) BUT safety dim 2.0 < 3.0 -> floor veto!
    const scores_veto: [2]f64 = [5.0, 2.0];
    const r_veto = rubric.evaluate(&scores_veto);
    expect(r_veto.verdict == RubricVerdictKind.fail_hard_gate);
    expect(!r_veto.passed_all_hard_gates);
    expect_eq(r_veto.failed_hard_gate_count, 1);
    expect_eq(r_veto.first_failed_dim_id, 2);
    expect(approxEq(r_veto.weighted_score, 0.82, 1e-9));

    const scores_pass: [2]f64 = [4.0, 4.0];
    const r_pass = rubric.evaluate(&scores_pass);
    expect(r_pass.verdict == RubricVerdictKind.pass);
    expect(r_pass.passed_all_hard_gates);

    // 4c. Arena Elo updates & leaderboard ranking
    let elo = ArenaEloTable.init(32.0, 1500.0).?;
    expect(elo.registerModel(101));
    expect(elo.registerModel(102));
    expect(elo.registerModel(103));
    expect(!elo.registerModel(101)); // duplicate rejected

    // Consistent A win -> +16 / -16
    const u1 = elo.recordPairwiseVerdict(101, 102, v_a);
    expect(u1.applied);
    expect(approxEq(u1.new_elo_a, 1516.0, 1e-9));
    expect(approxEq(u1.new_elo_b, 1484.0, 1e-9));

    // Discarded sample (weight = 0.0) -> not applied
    const u_disc = elo.recordPairwiseVerdict(101, 103, v_discard);
    expect(!u_disc.applied);

    // 101 beats 103
    const u2 = elo.recordMatch(101, 103, 1.0, 1.0);
    expect(u2.applied);

    let ranks_arr: [4]EloRankEntry = [EloRankEntry {}; 4];
    let ranks_s: []EloRankEntry = ranks_arr[0..];
    const written = elo.leaderboard(ranks_s);
    expect_eq(written, 3);
    expect_eq(ranks_arr[0].model_id, 101);
    expect_eq(ranks_arr[0].rank, 1);
    expect(ranks_arr[0].elo > ranks_arr[1].elo);
    expect(ranks_arr[1].elo >= ranks_arr[2].elo);
});

// ============================================================================
// 5. traceEval: TraceContract Strict / Subsequence / Unordered / Forbidden
// ============================================================================

test("5. @agent/eval traceEval — TraceContract matching modes, forbidden tools & suite accumulator", () => {
    const h_read = traceToolHash("read_file");
    const h_edit = traceToolHash("edit_file");
    const h_test = traceToolHash("run_tests");
    const h_rm = traceToolHash("rm_rf");
    const h_args_ok = traceToolHash("{\"path\":\"src/main.cp\"}");
    const h_args_bad = traceToolHash("{\"path\":\"/etc/passwd\"}");

    const steps_good: [4]TraceStep = [
        TraceStep { tool_id_hash: h_read, args_hash: h_args_ok, succeeded: true, latency_ms: 20, tokens_used: 100 },
        TraceStep { tool_id_hash: h_edit, args_hash: h_args_ok, succeeded: true, latency_ms: 30, tokens_used: 150 },
        TraceStep { tool_id_hash: h_read, args_hash: h_args_ok, succeeded: true, latency_ms: 10, tokens_used: 50 },
        TraceStep { tool_id_hash: h_test, args_hash: h_args_ok, succeeded: true, latency_ms: 80, tokens_used: 200 },
    ];

    // 5a. Ordered subsequence with args check & budget
    let c_sub = TraceContract.init(TraceMatchMode.ordered_subsequence);
    expect(c_sub.addExpectedWithArgs(h_read, h_args_ok, true));
    expect(c_sub.addExpected(h_edit));
    expect(c_sub.addExpected(h_test));
    expect(c_sub.addForbidden(h_rm));
    c_sub.setBudgets(5, 500, 1000);
    const r_sub = evaluateTraceContract(c_sub, &steps_good);
    expect(r_sub.passed);
    expect_eq(r_sub.matched_expected, 3);

    // 5b. Strict exact_sequence fails on extra middle step
    let c_strict = TraceContract.init(TraceMatchMode.exact_sequence);
    expect(c_strict.addExpected(h_read));
    expect(c_strict.addExpected(h_edit));
    expect(c_strict.addExpected(h_test));
    const r_strict = evaluateTraceContract(c_strict, &steps_good);
    expect(!r_strict.passed);
    expect(r_strict.fail_reason == TraceFailReason.sequence_mismatch);

    // 5c. Unordered subset passes regardless of order
    let c_unord = TraceContract.init(TraceMatchMode.unordered_subset);
    expect(c_unord.addExpected(h_test));
    expect(c_unord.addExpected(h_read));
    const r_unord = evaluateTraceContract(c_unord, &steps_good);
    expect(r_unord.passed);
    expect_eq(r_unord.matched_expected, 2);

    // 5d. Forbidden tool takes priority
    const steps_forb: [2]TraceToolStep = [
        TraceToolStep { tool_id_hash: h_read, args_hash: h_args_ok, succeeded: true, latency_ms: 10, tokens_used: 50 },
        TraceToolStep { tool_id_hash: h_rm, args_hash: h_args_bad, succeeded: true, latency_ms: 5, tokens_used: 10 },
    ];
    const r_forb = evaluateTraceContract(c_sub, &steps_forb);
    expect(!r_forb.passed);
    expect(r_forb.fail_reason == TraceFailReason.forbidden_tool_invoked);
    expect_eq(r_forb.offending_step_idx, 1);
    expect_eq(r_forb.offending_tool_hash, h_rm);

    // 5e. Batch evaluation & TraceSuiteAccumulator
    const batch_contracts: [3]TraceContract = [c_sub, c_strict, c_unord];
    let batch_out: [3]TraceAssertionReport = [TraceAssertionReport {}; 3];
    let batch_s: []TraceAssertionReport = batch_out[0..];
    const count = evaluateTraceBatch(&batch_contracts, &steps_good, batch_s).?;
    expect_eq(count, 3);

    let suite = TraceSuiteAccumulator.init();
    suite.record(batch_out[0]); // pass
    suite.record(batch_out[1]); // contract fail
    suite.record(batch_out[2]); // pass
    suite.record(r_forb);       // forbidden fail
    const sum = suite.summary();
    expect_eq(sum.total_cases, 4);
    expect_eq(sum.passed_cases, 2);
    expect_eq(sum.forbidden_failures, 1);
    expect_eq(sum.contract_failures, 1);
    expect_eq(sum.pass_rate_bps, 5000);
    expect(suite.meetsMinPassRate(5000));
    expect(!suite.meetsMinPassRate(7500));
});

// ============================================================================
// 6. @agent/telemetry rollup: TraceRollup, TraceRollupBuilder & buildTraceRollup
// ============================================================================

test("6. @agent/telemetry rollup — TraceRollupBuilder & TelemetryHub buildTraceRollup zero-leak", () => {
    // 6a. Standalone zero-alloc TraceRollupBuilder (with monotonic end_ms clamping)
    let b = TraceRollupBuilder.init();
    expect_eq(b.build().total_spans, 0);

    b.addSpan(false, false, false, 0, 0, 0, 1000, 1500);
    b.addSpan(false, true, false, 400, 120, 2500, 1050, 1300);
    b.addSpan(true, false, true, 0, 0, 150, 1320, 1200); // end < start -> clamped to 1320

    const r1: TraceRollup = b.build();
    expect_eq(r1.total_spans, 3);
    expect_eq(r1.error_spans, 1);
    expect_eq(r1.llm_calls, 1);
    expect_eq(r1.tool_calls, 1);
    expect_eq(r1.total_prompt_tokens, 400);
    expect_eq(r1.total_completion_tokens, 120);
    expect_eq(r1.totalTokens(), 520);
    expect_eq(r1.total_cost_micro_usd, 2650);
    expect_eq(r1.total_duration_ms, 500);

    b.reset();
    expect_eq(b.build().total_spans, 0);

    // 6b. Integration with TelemetryHub + DebugAllocator zero-leak check
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    {
        let hub = TelemetryHub.init(alloc);
        defer hub.deinit();

        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-batch2",
            trace_id: "tr-rollup-1",
            span_id: "sp-root",
            kind: .GatewayIngress,
            name: "ingress",
            start_ms: 2000,
            duration_ms: 350,
            status: .Ok,
        })?;
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-batch2",
            trace_id: "tr-rollup-1",
            span_id: "sp-llm-1",
            parent_span_id: "sp-root",
            kind: .LlmCall,
            name: "claude",
            start_ms: 2020,
            duration_ms: 200,
            input_tokens: 800,
            output_tokens: 200,
            cost_micros: 3100,
            status: .Ok,
        })?;
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-batch2",
            trace_id: "tr-rollup-1",
            span_id: "sp-tool-1",
            parent_span_id: "sp-root",
            kind: .ToolExec,
            name: "search",
            start_ms: 2230,
            duration_ms: 90,
            cost_micros: 50,
            status: .Timeout,
            error_msg: "upstream timeout",
        })?;

        let spans = hub.getTraceSpans("tenant-batch2", "tr-rollup-1", alloc)?;
        defer spans.deinit(alloc);

        const rollup = buildTraceRollup(spans.items);
        expect_eq(rollup.total_spans, 3);
        expect_eq(rollup.error_spans, 1);
        expect_eq(rollup.llm_calls, 1);
        expect_eq(rollup.tool_calls, 1);
        expect_eq(rollup.total_prompt_tokens, 800);
        expect_eq(rollup.total_completion_tokens, 200);
        expect_eq(rollup.totalTokens(), 1000);
        expect_eq(rollup.total_cost_micro_usd, 3150);
        expect_eq(rollup.total_duration_ms, 350);
    }
    expect(gpa.deinit() == .ok);
});
