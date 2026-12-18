// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error EvalError { OutOfMemory, EmptyTenantId, EmptySuiteId, EmptyCaseId, EmptyRunId, EmptyModelId, EmptyPromptVersion, DuplicateSuite, DuplicateCase, DuplicateRun, SuiteNotFound, CaseNotFound, RunNotFound, TenantNotFound, TenantAccessDenied, InvalidAssertion, InvalidWeight, InvalidPassAtK, InvalidThreshold, SuiteMismatch, NoCasesInSuite, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, TenantMismatch }

export enum AssertionKind {
    ExactMatch = 0,
    ContainsSubstring = 1,
    NotContains = 2,
    ToolSequenceMatch = 3,
    MaxLatencyMs = 4,
    MaxTokens = 5
}

export enum RegressionVerdict {
    Pass = 0,
    Warn = 1,
    BlockRelease = 2
}

export fn verdictName(v: RegressionVerdict): &[]u8;
export class AssertionRuleSpec {
    kind: AssertionKind,
    weight_bps: u32,
    expected_text: &[]u8,
    expected_tools: &[]&[]u8,
    max_value: u64,
    required: bool,
}

export class EvalCaseSpec {
    case_id: &[]u8,
    input_prompt: &[]u8,
    category: &[]u8,
    pass_threshold_bps: u32,
    assertions: &[]AssertionRuleSpec,
}

export class EvalSuiteSpec {
    suite_id: &[]u8,
    owner_tenant_id: &[]u8,
    title: &[]u8,
    description: &[]u8,
}

export class EvalRunSpec {
    run_id: &[]u8,
    tenant_id: &[]u8,
    suite_id: &[]u8,
    model_id: &[]u8,
    prompt_version: &[]u8,
    created_at_ms: i64,
}

export class EvalTrialInput {
    case_id: &[]u8,
    trial_index: u32,
    output_text: &[]u8,
    tool_calls: &[]&[]u8,
    latency_ms: u64,
    prompt_tokens: u64,
    completion_tokens: u64,
}

export class TrialEvalResult {
    trial_index: u32,
    passed: bool,
    score_bps: u32,
    passed_assertions: u32,
    total_assertions: u32,
    latency_ms: u64,
    total_tokens: u64,
}

export class CaseEvalSummary {
    case_id: []u8,
    trials_n: u32,
    passed_c: u32,
    pass_at_1_bps: u32,
    pass_at_k_bps: u32,
    avg_score_bps: u32,
    avg_latency_ms: u64,
    avg_tokens: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EvalRunReport {
    run_id: []u8,
    tenant_id: []u8,
    suite_id: []u8,
    model_id: []u8,
    prompt_version: []u8,
    k: u32,
    total_cases: usize,
    total_trials: usize,
    pass_at_1: f64,
    pass_at_k: f64,
    pass_at_1_bps: u32,
    pass_at_k_bps: u32,
    avg_score_bps: u32,
    p50_latency_ms: u64,
    p95_latency_ms: u64,
    avg_tokens: f64,
    case_summaries: []CaseEvalSummary,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RegressionPolicy {
    k: u32,
    max_pass_drop_bps: u32,
    warn_pass_drop_bps: u32,
    max_latency_increase_bps: u32,
    warn_latency_increase_bps: u32,
    max_cost_increase_bps: u32,
    warn_cost_increase_bps: u32,
}

export class RegressedCase {
    case_id: []u8,
    baseline_pass_at_k_bps: u32,
    candidate_pass_at_k_bps: u32,
    pass_drop_bps: u32,
    baseline_score_bps: u32,
    candidate_score_bps: u32,
    score_drop_bps: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RegressionReport {
    baseline_run_id: []u8,
    candidate_run_id: []u8,
    verdict: RegressionVerdict,
    k: u32,
    baseline_pass_at_k_bps: u32,
    candidate_pass_at_k_bps: u32,
    pass_delta_bps: i32,
    baseline_p95_latency_ms: u64,
    candidate_p95_latency_ms: u64,
    latency_increase_bps: i32,
    baseline_avg_tokens: f64,
    candidate_avg_tokens: f64,
    cost_increase_bps: i32,
    regressed_cases: []RegressedCase,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EvalArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    raw_checksum: u64,
    frame_checksum: u64,
    zstd_level: i32,
    compressed_payload: &[]u8,
}

export class EvalArchive {
    bytes: []u8,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio: f64,
    raw_checksum: u64,
    frame_checksum: u64,
    suite_count: usize,
    run_count: usize,
    trial_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RestoreReport {
    suites_restored: usize,
    runs_restored: usize,
    trials_restored: usize,
    raw_size: usize,
    compressed_size: usize,
}

export class HubStats {
    global_suite_count: usize,
    private_suite_count: usize,
    total_case_count: usize,
    total_run_count: usize,
    total_trial_count: usize,
}

export fn computePassAtK(n: u32, c: u32, k: u32): !f64;
export fn probToBps(prob: f64): u32;
export class StoredAssertion {
    kind: AssertionKind,
    weight_bps: u32,
    expected_text: []u8,
    expected_tools: std.ArrayListUnmanaged([]u8),
    max_value: u64,
    required: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StoredEvalCase {
    case_id: []u8,
    input_prompt: []u8,
    category: []u8,
    pass_threshold_bps: u32,
    assertions: std.ArrayListUnmanaged(StoredAssertion),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StoredEvalSuite {
    suite_id: []u8,
    owner_tenant_id: []u8,
    title: []u8,
    description: []u8,
    cases: std.ArrayListUnmanaged(StoredEvalCase),
    case_index: std.StringHashMapUnmanaged(usize),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isGlobal(): bool;
}

export class StoredTrial {
    case_id: []u8,
    trial_index: u32,
    output_text: []u8,
    tool_calls: std.ArrayListUnmanaged([]u8),
    latency_ms: u64,
    prompt_tokens: u64,
    completion_tokens: u64,
    passed: bool,
    score_bps: u32,
    passed_assertions: u32,
    total_assertions: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StoredRun {
    run_id: []u8,
    tenant_id: []u8,
    suite_id: []u8,
    suite_key: []u8,
    model_id: []u8,
    prompt_version: []u8,
    created_at_ms: i64,
    trials: std.ArrayListUnmanaged(StoredTrial),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn validateZstdLevel(level: i32): !void;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn fnv1a64(data: &[]u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn freeStringList(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged([]u8));
export fn cloneStringList(alloc: std.mem.Allocator, items: &[]&[]u8): !std.ArrayListUnmanaged([]u8);
export fn makeScopedKey(alloc: std.mem.Allocator, tenant_id: &[]u8, id: &[]u8): ![]u8;
export fn writeU32LE(buf: []u8, offset: usize, v: u32);
export fn readU32LE(buf: &[]u8, offset: usize): u32;
export fn writeI32LE(buf: []u8, offset: usize, v: i32);
export fn readI32LE(buf: &[]u8, offset: usize): i32;
export fn writeU64LE(buf: []u8, offset: usize, v: u64);
export fn readU64LE(buf: &[]u8, offset: usize): u64;
export fn appendU8(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): !void;
export fn appendU32LE(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn appendU64LE(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn appendI64LE(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): !void;
export fn appendStr(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
}

export fn sortU64Ascending(values: []u64);
export fn computePercentileU64(sorted: &[]u64, pct_num: usize, pct_den: usize): u64;
export fn evalSingleAssertion(rule: &StoredAssertion, output_text: &[]u8, tool_calls: &[]&[]u8, latency_ms: u64, total_tokens: u64): bool;
export fn evaluateCaseAssertions(eval_case: &StoredEvalCase, input: EvalTrialInput): TrialEvalResult;
export fn assertionKindFromU8(raw: u8): !AssertionKind;
export fn inspectArchiveHeader(archive_bytes: &[]u8): !EvalArchiveHeader;
export fn appendBpsPercent(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, bps: u32): !void;
export fn exportMarkdownScorecard(report: &EvalRunReport, alloc: std.mem.Allocator): ![]u8;
export class EvalSuiteHub {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_archive_bytes: usize,
    suites: std.ArrayListUnmanaged(StoredEvalSuite),
    suite_index: std.StringHashMapUnmanaged(usize),
    runs: std.ArrayListUnmanaged(StoredRun),
    run_index: std.StringHashMapUnmanaged(usize),
    fn init(alloc: std.mem.Allocator): EvalSuiteHub;
    fn initWithOptions(alloc: std.mem.Allocator, zstd_level: i32, max_archive_bytes: usize): !EvalSuiteHub;
    fn __cp_deinit(_: &mut EvalSuiteHub);
    fn deinit(_: auto);
    fn releaseAll(_: auto);
    fn createSuite(_: auto, spec: EvalSuiteSpec): !usize;
    fn registerGlobalSuite(_: auto, suite_id: &[]u8, title: &[]u8, description: &[]u8): !usize;
    fn createTenantSuite(_: auto, tenant_id: &[]u8, suite_id: &[]u8, title: &[]u8, description: &[]u8): !usize;
    fn resolveWritableSuiteIdx(caller_tenant_id: &[]u8, suite_id: &[]u8): !usize;
    fn resolveReadableSuiteIdx(tenant_id: &[]u8, suite_id: &[]u8): !usize;
    fn addCase(_: auto, caller_tenant_id: &[]u8, suite_id: &[]u8, spec: EvalCaseSpec): !usize;
    fn startRun(_: auto, spec: EvalRunSpec): !usize;
    fn resolveRunIdx(tenant_id: &[]u8, run_id: &[]u8): !usize;
    fn recordTrial(_: auto, tenant_id: &[]u8, run_id: &[]u8, input: EvalTrialInput): !TrialEvalResult;
    fn buildRunReport(tenant_id: &[]u8, run_id: &[]u8, k: u32, out_alloc: std.mem.Allocator): !EvalRunReport;
    fn compareRuns(tenant_id: &[]u8, baseline_run_id: &[]u8, candidate_run_id: &[]u8, policy: RegressionPolicy, out_alloc: std.mem.Allocator): !RegressionReport;
    fn serializeSuite(out: &mut std.ArrayListUnmanaged(u8), suite: &StoredEvalSuite): !void;
    fn exportTenantArchive(tenant_id: &[]u8, out_alloc: std.mem.Allocator): !EvalArchive;
    fn decodeSuite(_: auto, reader: &mut BinReader): !StoredEvalSuite;
    fn importTenantArchive(_: auto, expected_tenant_id: &[]u8, archive_bytes: &[]u8): !RestoreReport;
    fn stats(): HubStats;
}

export fn exactMatchNormalized(pred: string, gold: string): bool;
export class TextF1Result {
    precision: f64,
    recall: f64,
    f1: f64,
}

export fn tokenOverlapF1(pred: string, gold: string, pred_hashes_s: &mut []u64, gold_hashes_s: &mut []u64): TextF1Result?;
export class TrajectoryScore {
    exact_order_match: bool,
    order_lcs_ratio: f64,
    set_precision: f64,
    set_recall: f64,
    set_f1: f64,
}

export fn scoreToolTrajectory(actual_tools: &[]u64, expected_tools: &[]u64, dp_prev_s: &mut []usize, dp_curr_s: &mut []usize): TrajectoryScore?;
export class WilsonInterval {
    lo: f64,
    hi: f64,
    fn compute95(passes: u64, total: u64): WilsonInterval;
}

export enum AbVerdictKind {
    inconclusive_low_samples,
    ship_candidate_b,
    keep_baseline_a,
    reject_cost_or_latency_regression,
    statistically_tied
}

export class AbEvalGateConfig {
    min_paired_samples: usize,
    min_score_lift_f64: f64,
    z_threshold_f64: f64,
    max_latency_regression_bps: u16,
    max_cost_regression_bps: u16,
    fn defaults(): AbEvalGateConfig;
    fn isValid(): bool;
}

export class AbArmStats {
    count: u64,
    passes: u64,
    mean_score: f64,
    variance_score: f64,
    wilson_lo_95: f64,
    wilson_hi_95: f64,
    mean_latency_ms: f64,
    mean_cost_micro_usd: f64,
}

export class AbComparisonReport {
    paired_samples: u64,
    b_wins: u64,
    a_wins: u64,
    ties: u64,
    score_delta_mean: f64,
    welch_t_stat: f64,
    latency_delta_bps: i64,
    cost_delta_bps: i64,
    arm_a: AbArmStats,
    arm_b: AbArmStats,
    verdict: AbVerdictKind,
}

export fn computeWilsonInterval95(passes: u64, total: u64): [2]f64;
export class AgentAbEvaluator {
    paired_samples: u64,
    b_wins: u64,
    a_wins: u64,
    ties: u64,
    passes_a: u64,
    score_mean_a: f64,
    score_m2_a: f64,
    latency_mean_a: f64,
    cost_mean_a: f64,
    passes_b: u64,
    score_mean_b: f64,
    score_m2_b: f64,
    latency_mean_b: f64,
    cost_mean_b: f64,
    fn init(): AgentAbEvaluator;
    fn reset(_: auto);
    fn record_pair(_: auto, score_a: f64, pass_a: bool, latency_a_ms: u64, cost_a_micro_usd: u64, score_b: f64, pass_b: bool, latency_b_ms: u64, cost_b_micro_usd: u64): bool;
    fn evaluate(cfg: AbEvalGateConfig): AbComparisonReport;
}

export class EvalGateThresholds {
    min_pass_rate: f64,
    max_p95_latency_ms: u64,
    max_avg_cost_micro_usd: u64,
    max_tool_error_rate: f64,
    max_pass_rate_drop: f64,
}

export class EvalCaseResult {
    case_id: u32,
    passed: bool,
    latency_ms: u64,
    cost_micro_usd: u64,
    tool_calls: u32,
    tool_errors: u32,
}

export enum EvalGateVerdict {
    Passed,
    PassRateBelowMin,
    LatencySlaViolated,
    CostSlaViolated,
    ToolErrorRateExceeded,
    BaselineRegression
}

export class EvalGateReport {
    verdict: EvalGateVerdict,
    total_cases: usize,
    passed_cases: usize,
    failed_cases: usize,
    pass_rate: f64,
    baseline_pass_rate: f64,
    pass_rate_delta: f64,
    has_baseline: bool,
    p50_latency_ms: u64,
    p95_latency_ms: u64,
    max_latency_ms: u64,
    total_cost_micro_usd: u64,
    avg_cost_micro_usd: u64,
    total_tool_calls: u64,
    total_tool_errors: u64,
    tool_error_rate: f64,
    fn isPassed(): bool;
}

export fn evaluateAgentGate(cases: &[]EvalCaseResult, thresholds: EvalGateThresholds, latency_scratch: &mut []u64): EvalGateReport?;
export fn compareWithBaselineGate(candidate_cases: &[]EvalCaseResult, baseline_cases: &[]EvalCaseResult, thresholds: EvalGateThresholds, latency_scratch: &mut []u64): EvalGateReport?;
export fn renderEvalGateSummary(report: EvalGateReport, out_buf: &mut []u8): usize?;
export enum RawJudgePick {
    pick_first,
    pick_second,
    pick_tie
}

export enum PairwiseOutcome {
    consistent_a_win,
    consistent_b_win,
    consistent_tie,
    position_bias_inconsistent
}

export enum InconsistentPolicy {
    treat_as_tie,
    downweight_tie,
    discard_sample
}

export class PairwiseVerdict {
    outcome: PairwiseOutcome,
    score_a: f64,
    score_b: f64,
    effective_weight: f64,
    first_slot_bias: bool,
    second_slot_bias: bool,
}

export class PairwiseSummary {
    total_pairs: u64,
    consistent_a_wins: u64,
    consistent_b_wins: u64,
    consistent_ties: u64,
    inconsistent_count: u64,
    first_slot_bias_count: u64,
    second_slot_bias_count: u64,
    position_bias_bps: u32,
}

export fn resolvePairwiseSwap(forward_ab: RawJudgePick, reverse_ba: RawJudgePick, policy: InconsistentPolicy): PairwiseVerdict;
export class PairwiseJudgeAggregator {
    policy: InconsistentPolicy,
    total_pairs: u64,
    consistent_a_wins: u64,
    consistent_b_wins: u64,
    consistent_ties: u64,
    inconsistent_count: u64,
    first_slot_bias_count: u64,
    second_slot_bias_count: u64,
    fn init(policy: InconsistentPolicy): PairwiseJudgeAggregator;
    fn recordSwap(_: auto, forward_ab: RawJudgePick, reverse_ba: RawJudgePick): PairwiseVerdict;
    fn summary(): PairwiseSummary;
    fn reset(_: auto);
}

export class RubricDimSpec {
    dim_id: u32,
    weight_bps: u32,
    min_score: f64,
    max_score: f64,
    has_hard_gate: bool,
    hard_gate_min_score: f64,
    fn isValid(): bool;
}

export enum RubricVerdictKind {
    pass,
    fail_threshold,
    fail_hard_gate,
    invalid_input
}

export class RubricEvalResult {
    verdict: RubricVerdictKind,
    weighted_score: f64,
    total_weight_bps: u64,
    failed_hard_gate_count: usize,
    first_failed_dim_id: u32,
    passed_all_hard_gates: bool,
}

export class RubricScorer {
    dims: [EVAL_JUDGE_MAX_RUBRIC_DIMS]RubricDimSpec,
    dim_count: usize,
    total_weight_bps: u64,
    pass_threshold: f64,
    fn init(pass_threshold: f64): RubricScorer?;
    fn addDimension(_: auto, spec: RubricDimSpec): bool;
    fn dimCount(): usize;
    fn totalWeightBps(): u64;
    fn evaluate(scores: &[]f64): RubricEvalResult;
}

export class EloModelEntry {
    model_id: u32,
    elo: f64,
    wins: u64,
    losses: u64,
    ties: u64,
    matches: u64,
    occupied: bool,
}

export class EloMatchUpdate {
    applied: bool,
    expected_a: f64,
    delta_a: f64,
    delta_b: f64,
    new_elo_a: f64,
    new_elo_b: f64,
}

export class EloRankEntry {
    rank: usize,
    model_id: u32,
    elo: f64,
    wins: u64,
    losses: u64,
    ties: u64,
    matches: u64,
}

export class ArenaEloTable {
    models: [EVAL_JUDGE_MAX_MODELS]EloModelEntry,
    model_count: usize,
    k_factor: f64,
    initial_elo: f64,
    fn init(k_factor: f64, initial_elo: f64): ArenaEloTable?;
    fn defaults(): ArenaEloTable;
    fn findSlot(model_id: u32): usize?;
    fn registerModel(_: auto, model_id: u32): bool;
    fn modelCount(): usize;
    fn getModel(model_id: u32): EloModelEntry?;
    fn expectedScore(elo_a: f64, elo_b: f64): f64;
    fn recordMatch(_: auto, model_a: u32, model_b: u32, score_a: f64, weight: f64): EloMatchUpdate;
    fn recordPairwiseVerdict(_: auto, model_a: u32, model_b: u32, verdict: PairwiseVerdict): EloMatchUpdate;
    fn leaderboard(out_ranks: &mut []EloRankEntry): usize;
}

export fn traceToolHash(bytes: &[]u8): u64;
export enum TraceMatchMode {
    exact_sequence,
    ordered_subsequence,
    unordered_subset,
    any_of
}

export enum TraceFailReason {
    none,
    forbidden_tool_invoked,
    step_budget_exceeded,
    latency_budget_exceeded,
    token_budget_exceeded,
    sequence_mismatch,
    missing_expected_tool,
    args_hash_mismatch,
    step_limit_overflow
}

export class TraceToolStep {
    tool_id_hash: u64,
    args_hash: u64,
    succeeded: bool,
    latency_ms: u32,
    tokens_used: u32,
}

export class TraceExpectedTool {
    tool_id_hash: u64,
    require_args_hash: bool,
    expected_args_hash: u64,
    require_success: bool,
}

export class TraceContract {
    mode: TraceMatchMode,
    expected: [32]TraceExpectedTool,
    expected_count: usize,
    forbidden_tools: [32]u64,
    forbidden_count: usize,
    max_steps: usize,
    max_total_latency_ms: u64,
    max_total_tokens: u64,
    fn init(mode: TraceMatchMode): TraceContract;
    fn addExpected(_: auto, tool_id_hash: u64): bool;
    fn addExpectedWithArgs(_: auto, tool_id_hash: u64, expected_args_hash: u64, require_success: bool): bool;
    fn addForbidden(_: auto, tool_id_hash: u64): bool;
    fn setBudgets(_: auto, max_steps: usize, max_total_latency_ms: u64, max_total_tokens: u64);
}

export class TraceAssertionReport {
    passed: bool,
    fail_reason: TraceFailReason,
    total_steps: usize,
    succeeded_steps: usize,
    failed_steps: usize,
    matched_expected: usize,
    expected_total: usize,
    total_latency_ms: u64,
    total_tokens: u64,
    offending_step_idx: usize,
    offending_tool_hash: u64,
}

export class TraceSuiteSummary {
    total_cases: usize,
    passed_cases: usize,
    failed_cases: usize,
    pass_rate_bps: u32,
    forbidden_failures: usize,
    budget_failures: usize,
    contract_failures: usize,
    total_latency_ms: u64,
    total_tokens: u64,
}

export fn evaluateTraceContract(contract: TraceContract, steps: &[]TraceToolStep): TraceAssertionReport;
export fn evaluateTraceBatch(contracts: &[]TraceContract, steps: &[]TraceToolStep, out_reports: &mut []TraceAssertionReport): usize?;
export class TraceSuiteAccumulator {
    total_cases: usize,
    passed_cases: usize,
    failed_cases: usize,
    forbidden_failures: usize,
    budget_failures: usize,
    contract_failures: usize,
    total_latency_ms: u64,
    total_tokens: u64,
    fn init(): TraceSuiteAccumulator;
    fn reset(_: auto);
    fn record(_: auto, report: TraceAssertionReport);
    fn passRateBps(): u32;
    fn meetsMinPassRate(min_pass_rate_bps: u32): bool;
    fn summary(): TraceSuiteSummary;
}


// Re-exported constants & aliases from ./evalGate.cp, ./evalJudge.cp, ./traceEval.cp
export const EvalGateInput = EvalCaseResult;
export const EVAL_JUDGE_DEFAULT_ELO: f64 = 1500.0;
export const EVAL_JUDGE_DEFAULT_K: f64 = 32.0;
export const TRACE_EVAL_MAX_EXPECTED: usize = 32;
export const TRACE_EVAL_MAX_FORBIDDEN: usize = 32;
export const TRACE_EVAL_MAX_STEPS: usize = 128;
export const TRACE_EVAL_BPS_DENOM: u32 = 10_000;
export const TraceStep = TraceToolStep;
