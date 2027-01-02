// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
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
    expected_tools: ManagedVec<[]u8>,
    max_value: u64,
    required: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StoredEvalCase {
    case_id: []u8,
    input_prompt: []u8,
    category: []u8,
    pass_threshold_bps: u32,
    assertions: ManagedVec<StoredAssertion>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StoredEvalSuite {
    suite_id: []u8,
    owner_tenant_id: []u8,
    title: []u8,
    description: []u8,
    cases: ManagedVec<StoredEvalCase>,
    case_index: ManagedStringMap<usize>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isGlobal(): bool;
}

export class StoredTrial {
    case_id: []u8,
    trial_index: u32,
    output_text: []u8,
    tool_calls: ManagedVec<[]u8>,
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
    trials: ManagedVec<StoredTrial>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn validateZstdLevel(level: i32): !void;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn fnv1a64(data: &[]u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn freeStringList(alloc: std.mem.Allocator, list: &mut ManagedVec<[]u8>);
export fn cloneStringList(alloc: std.mem.Allocator, items: &[]&[]u8): !ManagedVec<[]u8>;
export fn makeScopedKey(alloc: std.mem.Allocator, tenant_id: &[]u8, id: &[]u8): ![]u8;
export fn writeU32LE(buf: []u8, offset: usize, v: u32);
export fn readU32LE(buf: &[]u8, offset: usize): u32;
export fn writeI32LE(buf: []u8, offset: usize, v: i32);
export fn readI32LE(buf: &[]u8, offset: usize): i32;
export fn writeU64LE(buf: []u8, offset: usize, v: u64);
export fn readU64LE(buf: &[]u8, offset: usize): u64;
export fn appendU8(out: &mut OwnedBytes, v: u8): !void;
export fn appendU32LE(out: &mut OwnedBytes, v: u32): !void;
export fn appendU64LE(out: &mut OwnedBytes, v: u64): !void;
export fn appendI64LE(out: &mut OwnedBytes, v: i64): !void;
export fn appendStr(out: &mut OwnedBytes, s: &[]u8): !void;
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
export fn appendBpsPercent(out: &mut OwnedBytes, bps: u32): !void;
export fn exportMarkdownScorecard(report: &EvalRunReport, alloc: std.mem.Allocator): ![]u8;
export class EvalSuiteHub {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_archive_bytes: usize,
    suites: ManagedVec<StoredEvalSuite>,
    suite_index: ManagedStringMap<usize>,
    runs: ManagedVec<StoredRun>,
    run_index: ManagedStringMap<usize>,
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
    fn serializeSuite(out: &mut OwnedBytes, suite: &StoredEvalSuite): !void;
    fn exportTenantArchive(tenant_id: &[]u8, out_alloc: std.mem.Allocator): !EvalArchive;
    fn decodeSuite(_: auto, reader: &mut BinReader): !StoredEvalSuite;
    fn importTenantArchive(_: auto, expected_tenant_id: &[]u8, archive_bytes: &[]u8): !RestoreReport;
    fn stats(): HubStats;
}

export { exactMatchNormalized, tokenOverlapF1, TextF1Result, scoreToolTrajectory, TrajectoryScore } from "./textMetrics.cp";
export { WilsonInterval, computeWilsonInterval95, AbVerdictKind, AbEvalGateConfig, AbArmStats, AbComparisonReport, AgentAbEvaluator } from "./abEval.cp";
export { EvalGateThresholds, EvalCaseResult, EvalGateInput, EvalGateVerdict, EvalGateReport, evaluateAgentGate, compareWithBaselineGate, renderEvalGateSummary } from "./evalGate.cp";
export { EVAL_JUDGE_MAX_RUBRIC_DIMS, EVAL_JUDGE_MAX_MODELS, EVAL_JUDGE_DEFAULT_ELO, EVAL_JUDGE_DEFAULT_K, RawJudgePick, PairwiseOutcome, InconsistentPolicy, PairwiseVerdict, PairwiseSummary, resolvePairwiseSwap, PairwiseJudgeAggregator, RubricDimSpec, RubricVerdictKind, RubricEvalResult, RubricScorer, EloModelEntry, EloMatchUpdate, EloRankEntry, ArenaEloTable } from "./evalJudge.cp";
export { TRACE_EVAL_MAX_EXPECTED, TRACE_EVAL_MAX_FORBIDDEN, TRACE_EVAL_MAX_STEPS, TRACE_EVAL_BPS_DENOM, traceToolHash, TraceMatchMode, TraceFailReason, TraceToolStep, TraceStep, TraceExpectedTool, TraceContract, TraceAssertionReport, TraceSuiteSummary, evaluateTraceContract, evaluateTraceBatch, TraceSuiteAccumulator } from "./traceEval.cp";
export * from "./harnessCompiler.cp";
export * from "./dualTrackEvolution.cp";
