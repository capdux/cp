// @agent/eval/harnessCompiler — Offline Automated Harness Evolution Compiler
// Implements DSPy MIPRO / BootstrapFewShot-inspired offline prompt & harness
// optimization with a strict Pareto promotion gate and ExperienceLedger triplet
// synthesis (`ledger_cue`, `ledger_lesson`, `ledger_evidence`).
//
// Designed for seamless, zero-circular-dependency integration with `@agent/harness`
// v0.3.0 (`HarnessSpec` 8-component taxonomy & `ExperienceLedger`).
// 100% Pure-CP, Zero-FFI, Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

pub const HARNESS_COMPILER_BPS_SCALE: u16 = 10000;

pub err HarnessCompilerError {
    OutOfMemory,
    EmptyCaseId,
    EmptyDomain,
    EmptyCandidateId,
    EmptyTargetComponent,
    DuplicateCandidate,
    CandidateNotFound,
    InvalidScore,
    InvalidGateConfig,
    NoBaselineOutcomes,
}

// ============================================================================
// 1. Public Data Structures (Aligned with @agent/harness v0.3.0, Zero Cyclic Deps)
// ============================================================================

/// Outcome of evaluating a single offline benchmark case on baseline or candidate harness.
pub struct EvalCaseOutcome {
    pub case_id: []const u8 = "",
    pub domain: []const u8 = "",
    pub passed: bool = false,
    pub score_bps: u16 = 0,
    pub tokens_used: u64 = 0,
    pub latency_ms: u64 = 0,
    pub failure_tag: []const u8 = "",
    pub cue: []const u8 = "",
    pub input_summary: []const u8 = "",
    pub output_summary: []const u8 = "",
    pub lesson_hint: []const u8 = "",
}

/// Aggregated failure mode cluster mined from baseline evaluation outcomes.
/// Slice fields borrow from the owning `HarnessEvolutionCompiler` storage so
/// callers only need `clusters.deinit()` with zero per-element leak risk.
pub struct FailureCluster {
    pub cluster_id: []const u8 = "",
    pub domain: []const u8 = "",
    pub failure_tag: []const u8 = "",
    pub occurrence_count: u32 = 0,
    pub avg_score_bps: u16 = 0,
    pub sample_cue: []const u8 = "",
    pub recommended_component: []const u8 = "system_prompt",
}

/// High-scoring positive trajectory selected for DSPy BootstrapFewShot prompting.
/// Slice fields borrow from the owning `HarnessEvolutionCompiler` storage.
pub struct BootstrappedDemo {
    pub demo_id: []const u8 = "",
    pub domain: []const u8 = "",
    pub input_summary: []const u8 = "",
    pub output_summary: []const u8 = "",
    pub score_bps: u16 = 0,
    pub tokens_used: u64 = 0,
}

/// Candidate `HarnessSpec` patch registered for offline A/B regression evaluation.
pub struct SpecCandidatePatch {
    pub candidate_id: []const u8 = "",
    pub base_version: u64 = 0,
    pub target_component: []const u8 = "",
    pub patch_summary: []const u8 = "",
    pub source_cluster_id: []const u8 = "",
    pub demo_count: u32 = 0,
}

/// Aggregated offline evaluation metrics for baseline or a candidate patch.
pub struct CandidateMetrics {
    pub total_cases: u32 = 0,
    pub passed_cases: u32 = 0,
    pub pass_rate_bps: u16 = 0,
    pub avg_score_bps: u16 = 0,
    pub avg_tokens: u64 = 0,
    pub avg_latency_ms: u64 = 0,
}

/// Strict Pareto promotion thresholds controlling score lift, pass-rate safety,
/// token overhead budget, and latency overhead budget (all in basis points).
pub struct ParetoGateConfig {
    pub min_score_gain_bps: u16 = 200,
    pub max_pass_rate_drop_bps: u16 = 0,
    pub max_token_overhead_bps: u16 = 1500,
    pub max_latency_overhead_bps: u16 = 2000,

    pub static fn defaults(): ParetoGateConfig {
        return ParetoGateConfig{};
    }

    pub fn isValid(): bool {
        return _.min_score_gain_bps <= HARNESS_COMPILER_BPS_SCALE &&
            _.max_pass_rate_drop_bps <= HARNESS_COMPILER_BPS_SCALE;
    }
}

/// Owned Pareto promotion verdict carrying ready-to-persist `ExperienceLedger`
/// `(ledger_cue, ledger_lesson, ledger_evidence)` triplet and rollback target.
pub struct PromotionDecision {
    pub promoted: bool = false,
    pub winner_candidate_id: OwnedBytes,
    pub baseline_score_bps: u16 = 0,
    pub winner_score_bps: u16 = 0,
    pub score_gain_bps: i32 = 0,
    pub token_delta_bps: i32 = 0,
    pub latency_delta_bps: i32 = 0,
    pub baseline_pass_rate_bps: u16 = 0,
    pub winner_pass_rate_bps: u16 = 0,
    pub rejection_reason: OwnedBytes,
    pub rollback_to_version: u64 = 0,
    pub promoted_version: u64 = 0,
    pub ledger_cue: OwnedBytes,
    pub ledger_lesson: OwnedBytes,
    pub ledger_evidence: OwnedBytes,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.winner_candidate_id.deinit();
            _.rejection_reason.deinit();
            _.ledger_cue.deinit();
            _.ledger_lesson.deinit();
            _.ledger_evidence.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn winnerCandidateId(): []const u8 {
        return _.winner_candidate_id.asSlice();
    }

    pub fn rejectionReason(): []const u8 {
        return _.rejection_reason.asSlice();
    }

    pub fn ledgerCue(): []const u8 {
        return _.ledger_cue.asSlice();
    }

    pub fn ledgerLesson(): []const u8 {
        return _.ledger_lesson.asSlice();
    }

    pub fn ledgerEvidence(): []const u8 {
        return _.ledger_evidence.asSlice();
    }
}

// ============================================================================
// 2. Internal Owned Storage & Pure Helpers
// ============================================================================

fn dupStr(alloc: std.mem.Allocator, src: []const u8): OwnedBytes! {
    return OwnedBytes.fromSlice(alloc, src) catch return HarnessCompilerError.OutOfMemory;
}

fn toAsciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn containsAsciiIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) : (j += 1) {
            if (toAsciiLower(haystack[i + j]) != toAsciiLower(needle[j])) {
                matched = false;
                break;
            }
        }
        if (matched) return true;
    }
    return false;
}

fn classifyComponentFromText(text: []const u8): ([]const u8)? {
    if (text.len == 0) return null;
    if (containsAsciiIgnoreCase(text, "guard") ||
        containsAsciiIgnoreCase(text, "safety") ||
        containsAsciiIgnoreCase(text, "policy") ||
        containsAsciiIgnoreCase(text, "injection") ||
        containsAsciiIgnoreCase(text, "pii") ||
        containsAsciiIgnoreCase(text, "permission") ||
        containsAsciiIgnoreCase(text, "sandbox") ||
        containsAsciiIgnoreCase(text, "unsafe") ||
        containsAsciiIgnoreCase(text, "deny"))
    {
        return "guardrails";
    }
    if (containsAsciiIgnoreCase(text, "tool") ||
        containsAsciiIgnoreCase(text, "schema") ||
        containsAsciiIgnoreCase(text, "arg") ||
        containsAsciiIgnoreCase(text, "param") ||
        containsAsciiIgnoreCase(text, "call") ||
        containsAsciiIgnoreCase(text, "browser") ||
        containsAsciiIgnoreCase(text, "click") ||
        containsAsciiIgnoreCase(text, "selector") ||
        containsAsciiIgnoreCase(text, "api"))
    {
        return "tool_guidance";
    }
    if (containsAsciiIgnoreCase(text, "memory") ||
        containsAsciiIgnoreCase(text, "context") ||
        containsAsciiIgnoreCase(text, "recall") ||
        containsAsciiIgnoreCase(text, "forgot") ||
        containsAsciiIgnoreCase(text, "stale") ||
        containsAsciiIgnoreCase(text, "history"))
    {
        return "memory";
    }
    if (containsAsciiIgnoreCase(text, "subagent") ||
        containsAsciiIgnoreCase(text, "delegate") ||
        containsAsciiIgnoreCase(text, "handoff") ||
        containsAsciiIgnoreCase(text, "team"))
    {
        return "subagents";
    }
    if (containsAsciiIgnoreCase(text, "script") ||
        containsAsciiIgnoreCase(text, "compile") ||
        containsAsciiIgnoreCase(text, "build") ||
        containsAsciiIgnoreCase(text, "lint"))
    {
        return "scripts";
    }
    if (containsAsciiIgnoreCase(text, "skill") ||
        containsAsciiIgnoreCase(text, "workflow"))
    {
        return "skills";
    }
    if (containsAsciiIgnoreCase(text, "plugin") ||
        containsAsciiIgnoreCase(text, "hook"))
    {
        return "plugins";
    }
    return null;
}

/// Maps a failure tag and contextual cue onto `@agent/harness` v0.3.0's 8-component labels.
pub fn recommendHarnessComponent(failure_tag: []const u8, cue: []const u8): []const u8 {
    if (comp := classifyComponentFromText(failure_tag)) {
        return comp;
    }
    if (comp2 := classifyComponentFromText(cue)) {
        return comp2;
    }
    return "system_prompt";
}

fn computeRelativeDeltaBps(base_val: u64, cand_val: u64): i32 {
    if (base_val == 0) {
        if (cand_val == 0) return 0;
        return 100000;
    }
    const diff: i128 = (cand_val as i128) - (base_val as i128);
    const base_i: i128 = base_val as i128;
    const scaled = diff * 10000;
    const rounded: i128 = if (scaled >= 0)
        @divTrunc(scaled + @divTrunc(base_i, 2), base_i)
    else
        @divTrunc(scaled - @divTrunc(base_i, 2), base_i);

    if (rounded > 1_000_000_000) return 1_000_000_000;
    if (rounded < -1_000_000_000) return -1_000_000_000;
    return rounded as i32;
}

fn lexLessThan(a: []const u8, b: []const u8): bool {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] != b[i]) return a[i] < b[i];
    }
    return a.len < b.len;
}

struct StoredOutcome {
    case_id: OwnedBytes,
    domain: OwnedBytes,
    passed: bool,
    score_bps: u16,
    tokens_used: u64,
    latency_ms: u64,
    failure_tag: OwnedBytes,
    cue: OwnedBytes,
    input_summary: OwnedBytes,
    output_summary: OwnedBytes,
    lesson_hint: OwnedBytes,
    cluster_id: OwnedBytes,
    demo_id: OwnedBytes,

    fn deinit(*_) {
        _.case_id.deinit();
        _.domain.deinit();
        _.failure_tag.deinit();
        _.cue.deinit();
        _.input_summary.deinit();
        _.output_summary.deinit();
        _.lesson_hint.deinit();
        _.cluster_id.deinit();
        _.demo_id.deinit();
    }
}

fn createStoredOutcome(alloc: std.mem.Allocator, outcome: EvalCaseOutcome): StoredOutcome! {
    if (outcome.case_id.len == 0) return HarnessCompilerError.EmptyCaseId;
    if (outcome.domain.len == 0) return HarnessCompilerError.EmptyDomain;
    if (outcome.score_bps > HARNESS_COMPILER_BPS_SCALE) return HarnessCompilerError.InvalidScore;

    let case_id = dupStr(alloc, outcome.case_id)?;
    errdefer case_id.deinit();

    let domain = dupStr(alloc, outcome.domain)?;
    errdefer domain.deinit();

    const effective_tag = if (outcome.failure_tag.len > 0) outcome.failure_tag else "unclassified";
    let failure_tag = dupStr(alloc, if (outcome.passed) outcome.failure_tag else effective_tag)?;
    errdefer failure_tag.deinit();

    let cue = dupStr(alloc, outcome.cue)?;
    errdefer cue.deinit();

    let input_summary = dupStr(alloc, outcome.input_summary)?;
    errdefer input_summary.deinit();

    let output_summary = dupStr(alloc, outcome.output_summary)?;
    errdefer output_summary.deinit();

    let lesson_hint = dupStr(alloc, outcome.lesson_hint)?;
    errdefer lesson_hint.deinit();

    let cluster_id = OwnedBytes.init(alloc);
    errdefer cluster_id.deinit();
    cluster_id.appendFmt("{s}::{s}", .{ outcome.domain, effective_tag }) catch return HarnessCompilerError.OutOfMemory;

    let demo_id = OwnedBytes.init(alloc);
    errdefer demo_id.deinit();
    demo_id.appendFmt("demo:{s}:{s}", .{ outcome.domain, outcome.case_id }) catch return HarnessCompilerError.OutOfMemory;

    return StoredOutcome {
        case_id: case_id,
        domain: domain,
        passed: outcome.passed,
        score_bps: outcome.score_bps,
        tokens_used: outcome.tokens_used,
        latency_ms: outcome.latency_ms,
        failure_tag: failure_tag,
        cue: cue,
        input_summary: input_summary,
        output_summary: output_summary,
        lesson_hint: lesson_hint,
        cluster_id: cluster_id,
        demo_id: demo_id,
    };
}

fn deinitOutcomeVec(vec: *ManagedVec<StoredOutcome>) {
    let i: usize = 0;
    while (i < vec.items.len) : (i += 1) {
        vec.items[i].deinit();
    }
    vec.deinit();
}

struct StoredCandidate {
    candidate_id: OwnedBytes,
    base_version: u64,
    target_component: OwnedBytes,
    patch_summary: OwnedBytes,
    source_cluster_id: OwnedBytes,
    demo_count: u32,
    outcomes: ManagedVec<StoredOutcome>,

    fn deinit(*_) {
        _.candidate_id.deinit();
        _.target_component.deinit();
        _.patch_summary.deinit();
        _.source_cluster_id.deinit();
        deinitOutcomeVec(&_.outcomes);
    }
}

struct ClusterAcc {
    cluster_id: []const u8,
    domain: []const u8,
    failure_tag: []const u8,
    occurrence_count: u32,
    score_sum: u64,
    sample_cue: []const u8,
    recommended_component: []const u8,
}

struct DomainBucket {
    domain: []const u8,
    indices: ManagedVec<usize>,
    cursor: usize = 0,
    picked: usize = 0,
}

fn computeMetricsFromOutcomes(items: []const StoredOutcome): CandidateMetrics {
    if (items.len == 0) {
        return CandidateMetrics{};
    }
    let passed_cases: u32 = 0;
    let score_sum: u64 = 0;
    let token_sum: u64 = 0;
    let latency_sum: u64 = 0;

    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (items[i].passed) {
            passed_cases += 1;
        }
        score_sum += items[i].score_bps as u64;
        token_sum += items[i].tokens_used;
        latency_sum += items[i].latency_ms;
    }

    const total_u64 = items.len as u64;
    const pass_rate_u64 = ((passed_cases as u64) * (HARNESS_COMPILER_BPS_SCALE as u64) + (total_u64 / 2)) / total_u64;
    const avg_score_u64 = (score_sum + (total_u64 / 2)) / total_u64;
    const avg_tokens = (token_sum + (total_u64 / 2)) / total_u64;
    const avg_latency_ms = (latency_sum + (total_u64 / 2)) / total_u64;

    return CandidateMetrics {
        total_cases: items.len as u32,
        passed_cases: passed_cases,
        pass_rate_bps: (if (pass_rate_u64 > HARNESS_COMPILER_BPS_SCALE) HARNESS_COMPILER_BPS_SCALE else pass_rate_u64 as u16),
        avg_score_bps: (if (avg_score_u64 > HARNESS_COMPILER_BPS_SCALE) HARNESS_COMPILER_BPS_SCALE else avg_score_u64 as u16),
        avg_tokens: avg_tokens,
        avg_latency_ms: avg_latency_ms,
    };
}

fn clusterRanksBefore(a: FailureCluster, b: FailureCluster): bool {
    if (a.occurrence_count != b.occurrence_count) {
        return a.occurrence_count > b.occurrence_count;
    }
    if (a.avg_score_bps != b.avg_score_bps) {
        return a.avg_score_bps < b.avg_score_bps;
    }
    return lexLessThan(a.cluster_id, b.cluster_id);
}

fn sortClusters(items: []FailureCluster) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && clusterRanksBefore(key, items[j - 1])) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn demoIdxRanksBefore(outcomes: []const StoredOutcome, idx_a: usize, idx_b: usize): bool {
    const a = &outcomes[idx_a];
    const b = &outcomes[idx_b];
    if (a.score_bps != b.score_bps) {
        return a.score_bps > b.score_bps;
    }
    if (a.tokens_used != b.tokens_used) {
        return a.tokens_used < b.tokens_used;
    }
    if (a.latency_ms != b.latency_ms) {
        return a.latency_ms < b.latency_ms;
    }
    return idx_a < idx_b;
}

fn sortDemoIndices(outcomes: []const StoredOutcome, indices: []usize) {
    let i: usize = 1;
    while (i < indices.len) : (i += 1) {
        const key = indices[i];
        let j: usize = i;
        while (j > 0 && demoIdxRanksBefore(outcomes, key, indices[j - 1])) {
            indices[j] = indices[j - 1];
            j -= 1;
        }
        indices[j] = key;
    }
}

struct CandidateEvalSummary {
    cand_idx: usize,
    metrics: CandidateMetrics,
    score_gain_bps: i32,
    pass_rate_drop_bps: i32,
    token_delta_bps: i32,
    latency_delta_bps: i32,
    eligible: bool,
    fail_code: u8, // 0=ok, 1=no_outcomes, 2=pass_rate_drop, 3=token_budget, 4=latency_budget, 5=score_gain
}

fn isBetterEligible(a: CandidateEvalSummary, b: CandidateEvalSummary): bool {
    if (a.score_gain_bps != b.score_gain_bps) {
        return a.score_gain_bps > b.score_gain_bps;
    }
    if (a.metrics.pass_rate_bps != b.metrics.pass_rate_bps) {
        return a.metrics.pass_rate_bps > b.metrics.pass_rate_bps;
    }
    if (a.token_delta_bps != b.token_delta_bps) {
        return a.token_delta_bps < b.token_delta_bps;
    }
    if (a.latency_delta_bps != b.latency_delta_bps) {
        return a.latency_delta_bps < b.latency_delta_bps;
    }
    return a.cand_idx < b.cand_idx;
}

fn formatRejectionReason(
    out: *OwnedBytes,
    cand_id: []const u8,
    summary: CandidateEvalSummary,
    gate: ParetoGateConfig,
): void! {
    if (summary.fail_code == 1) {
        out.appendFmt("candidate '{s}' has no evaluation outcomes", .{cand_id}) catch return HarnessCompilerError.OutOfMemory;
        return;
    }
    if (summary.fail_code == 2) {
        out.appendFmt(
            "pass_rate_regression on '{s}': dropped {d} bps (max allowed {d} bps)",
            .{ cand_id, summary.pass_rate_drop_bps, gate.max_pass_rate_drop_bps },
        ) catch return HarnessCompilerError.OutOfMemory;
        return;
    }
    if (summary.fail_code == 3) {
        out.appendFmt(
            "token_budget_exceeded on '{s}': delta {d} bps (max allowed {d} bps)",
            .{ cand_id, summary.token_delta_bps, gate.max_token_overhead_bps },
        ) catch return HarnessCompilerError.OutOfMemory;
        return;
    }
    if (summary.fail_code == 4) {
        out.appendFmt(
            "latency_budget_exceeded on '{s}': delta {d} bps (max allowed {d} bps)",
            .{ cand_id, summary.latency_delta_bps, gate.max_latency_overhead_bps },
        ) catch return HarnessCompilerError.OutOfMemory;
        return;
    }
    out.appendFmt(
        "insufficient_score_gain on '{s}': gain {d} bps (min required {d} bps)",
        .{ cand_id, summary.score_gain_bps, gate.min_score_gain_bps },
    ) catch return HarnessCompilerError.OutOfMemory;
}

// ============================================================================
// 3. HarnessEvolutionCompiler
// ============================================================================

/// Offline DSPy MIPRO / BootstrapFewShot-inspired harness compiler that mines
/// baseline failure clusters, selects domain-balanced high-score demonstrations,
/// evaluates candidate `HarnessSpec` patches, and enforces a strict Pareto gate.
pub struct HarnessEvolutionCompiler {
    alloc: std.mem.Allocator,
    base_spec_version: u64,
    gate_cfg: ParetoGateConfig,
    baseline_outcomes: ManagedVec<StoredOutcome>,
    candidates: ManagedVec<StoredCandidate>,
    candidate_index: ManagedStringMap<usize>,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        base_spec_version: u64,
        gate_cfg: ParetoGateConfig,
    ): HarnessEvolutionCompiler! {
        if (!gate_cfg.isValid()) {
            return HarnessCompilerError.InvalidGateConfig;
        }
        return HarnessEvolutionCompiler {
            alloc: alloc,
            base_spec_version: base_spec_version,
            gate_cfg: gate_cfg,
            baseline_outcomes: ManagedVec<StoredOutcome>.init(alloc),
            candidates: ManagedVec<StoredCandidate>.init(alloc),
            candidate_index: ManagedStringMap<usize>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            deinitOutcomeVec(&_.baseline_outcomes);
            let i: usize = 0;
            while (i < _.candidates.items.len) : (i += 1) {
                _.candidates.items[i].deinit();
            }
            _.candidates.deinit();
            _.candidate_index.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn baseSpecVersion(): u64 {
        return _.base_spec_version;
    }

    pub fn baselineCount(): usize {
        return _.baseline_outcomes.items.len;
    }

    pub fn candidateCount(): usize {
        return _.candidates.items.len;
    }

    pub fn baselineMetrics(): CandidateMetrics {
        return computeMetricsFromOutcomes(_.baseline_outcomes.asSlice());
    }

    pub fn candidateMetrics(candidate_id: []const u8): CandidateMetrics? {
        if (idx := _.candidate_index.get(candidate_id)) {
            return computeMetricsFromOutcomes(_.candidates.items[idx].outcomes.asSlice());
        }
        return null;
    }

    /// Records a baseline evaluation case outcome used for failure mining,
    /// few-shot demonstration bootstrapping, and Pareto gate baseline comparison.
    pub fn recordBaselineOutcome(*_, outcome: EvalCaseOutcome): void! {
        let stored = createStoredOutcome(_.alloc, outcome)?;
        errdefer stored.deinit();
        _.baseline_outcomes.push(stored) catch return HarnessCompilerError.OutOfMemory;
    }

    /// Mines recurring failure patterns clustered by `(domain, failure_tag)` with
    /// occurrence count `>= min_occurrences`, ordered descending by frequency.
    pub fn mineFailureClusters(
        alloc: std.mem.Allocator,
        min_occurrences: u32,
    ): ManagedVec<FailureCluster>! {
        const threshold: u32 = if (min_occurrences == 0) 1 else min_occurrences;

        let accs = ManagedVec<ClusterAcc>.init(alloc);
        defer accs.deinit();
        let cluster_map = ManagedStringMap<usize>.init(alloc);
        defer cluster_map.deinit();

        let i: usize = 0;
        while (i < _.baseline_outcomes.items.len) : (i += 1) {
            const item = &_.baseline_outcomes.items[i];
            if (item.passed) continue;

            const cid = item.cluster_id.asSlice();
            if (existing_idx := cluster_map.get(cid)) {
                let acc = &accs.items[existing_idx];
                acc.occurrence_count += 1;
                acc.score_sum += item.score_bps as u64;
                if (acc.sample_cue.len == 0 && item.cue.asSlice().len > 0) {
                    acc.sample_cue = item.cue.asSlice();
                }
            } else {
                const new_idx = accs.items.len;
                const tag = item.failure_tag.asSlice();
                const cue = item.cue.asSlice();
                accs.push(ClusterAcc {
                    cluster_id: cid,
                    domain: item.domain.asSlice(),
                    failure_tag: tag,
                    occurrence_count: 1,
                    score_sum: item.score_bps as u64,
                    sample_cue: cue,
                    recommended_component: recommendHarnessComponent(tag, cue),
                }) catch return HarnessCompilerError.OutOfMemory;
                cluster_map.put(cid, new_idx) catch return HarnessCompilerError.OutOfMemory;
            }
        }

        let result = ManagedVec<FailureCluster>.init(alloc);
        errdefer result.deinit();

        let k: usize = 0;
        while (k < accs.items.len) : (k += 1) {
            const acc = &accs.items[k];
            if (acc.occurrence_count < threshold) continue;
            const cnt_u64 = acc.occurrence_count as u64;
            const avg = ((acc.score_sum + (cnt_u64 / 2)) / cnt_u64) as u16;
            result.push(FailureCluster {
                cluster_id: acc.cluster_id,
                domain: acc.domain,
                failure_tag: acc.failure_tag,
                occurrence_count: acc.occurrence_count,
                avg_score_bps: avg,
                sample_cue: acc.sample_cue,
                recommended_component: acc.recommended_component,
            }) catch return HarnessCompilerError.OutOfMemory;
        }

        sortClusters(result.asMutSlice());
        return result;
    }

    /// Selects high-scoring passing baseline trajectories using DSPy BootstrapFewShot
    /// filtering with `(domain, input_summary)` deduplication and cross-domain
    /// round-robin balancing (`max_per_domain`) so no single domain monopolizes slots.
    pub fn bootstrapFewShotDemos(
        alloc: std.mem.Allocator,
        min_score_bps: u16,
        max_demos: usize,
        max_per_domain: usize,
    ): ManagedVec<BootstrappedDemo>! {
        let out = ManagedVec<BootstrappedDemo>.init(alloc);
        errdefer out.deinit();

        if (max_demos == 0 || max_per_domain == 0 || _.baseline_outcomes.items.len == 0) {
            return out;
        }

        let eligible = ManagedVec<usize>.init(alloc);
        defer eligible.deinit();

        let i: usize = 0;
        while (i < _.baseline_outcomes.items.len) : (i += 1) {
            const item = &_.baseline_outcomes.items[i];
            if (item.passed && item.score_bps >= min_score_bps) {
                eligible.push(i) catch return HarnessCompilerError.OutOfMemory;
            }
        }

        if (eligible.items.len == 0) {
            return out;
        }

        sortDemoIndices(_.baseline_outcomes.asSlice(), eligible.asMutSlice());

        let dedup_seen = ManagedStringMap<u8>.init(alloc);
        defer dedup_seen.deinit();
        let dedup_key = OwnedBytes.init(alloc);
        defer dedup_key.deinit();

        let domain_map = ManagedStringMap<usize>.init(alloc);
        defer domain_map.deinit();
        let buckets = ManagedVec<DomainBucket>.init(alloc);
        defer {
            let b: usize = 0;
            while (b < buckets.items.len) : (b += 1) {
                buckets.items[b].indices.deinit();
            }
            buckets.deinit();
        }

        let e: usize = 0;
        while (e < eligible.items.len) : (e += 1) {
            const idx = eligible.items[e];
            const item = &_.baseline_outcomes.items[idx];
            const dom = item.domain.asSlice();
            const inp = item.input_summary.asSlice();
            const key_body = if (inp.len > 0) inp else item.case_id.asSlice();

            dedup_key.clearRetainingCapacity();
            dedup_key.appendSlice(dom) catch return HarnessCompilerError.OutOfMemory;
            dedup_key.appendByte(0x1F) catch return HarnessCompilerError.OutOfMemory;
            dedup_key.appendSlice(key_body) catch return HarnessCompilerError.OutOfMemory;

            if (dedup_seen.contains(dedup_key.asSlice())) {
                continue;
            }
            dedup_seen.put(dedup_key.asSlice(), 1) catch return HarnessCompilerError.OutOfMemory;

            if (bucket_idx := domain_map.get(dom)) {
                buckets.items[bucket_idx].indices.push(idx) catch return HarnessCompilerError.OutOfMemory;
            } else {
                const new_bucket_idx = buckets.items.len;
                let idx_vec = ManagedVec<usize>.init(alloc);
                errdefer idx_vec.deinit();
                idx_vec.push(idx) catch return HarnessCompilerError.OutOfMemory;
                buckets.push(DomainBucket {
                    domain: dom,
                    indices: idx_vec,
                    cursor: 0,
                    picked: 0,
                }) catch return HarnessCompilerError.OutOfMemory;
                domain_map.put(dom, new_bucket_idx) catch return HarnessCompilerError.OutOfMemory;
            }
        }

        // Round-robin across domain buckets so every domain gets fair representation
        // up to `max_per_domain` before any domain takes an extra slot.
        while (out.items.len < max_demos) {
            let progressed = false;
            let b: usize = 0;
            while (b < buckets.items.len) : (b += 1) {
                if (out.items.len >= max_demos) break;
                let bucket = &buckets.items[b];
                if (bucket.picked >= max_per_domain) continue;
                if (bucket.cursor >= bucket.indices.items.len) continue;

                const idx = bucket.indices.items[bucket.cursor];
                const item = &_.baseline_outcomes.items[idx];
                out.push(BootstrappedDemo {
                    demo_id: item.demo_id.asSlice(),
                    domain: item.domain.asSlice(),
                    input_summary: item.input_summary.asSlice(),
                    output_summary: item.output_summary.asSlice(),
                    score_bps: item.score_bps,
                    tokens_used: item.tokens_used,
                }) catch return HarnessCompilerError.OutOfMemory;
                bucket.cursor += 1;
                bucket.picked += 1;
                progressed = true;
            }
            if (!progressed) break;
        }

        return out;
    }

    /// Registers a candidate `HarnessSpec` patch for offline A/B regression evaluation.
    pub fn registerCandidate(*_, patch: SpecCandidatePatch): void! {
        if (patch.candidate_id.len == 0) return HarnessCompilerError.EmptyCandidateId;
        if (patch.target_component.len == 0) return HarnessCompilerError.EmptyTargetComponent;
        if (_.candidate_index.contains(patch.candidate_id)) {
            return HarnessCompilerError.DuplicateCandidate;
        }

        let cand_id = dupStr(_.alloc, patch.candidate_id)?;
        errdefer cand_id.deinit();

        let target_comp = dupStr(_.alloc, patch.target_component)?;
        errdefer target_comp.deinit();

        let summary = dupStr(_.alloc, patch.patch_summary)?;
        errdefer summary.deinit();

        let source_cid = dupStr(_.alloc, patch.source_cluster_id)?;
        errdefer source_cid.deinit();

        const effective_base = if (patch.base_version == 0) _.base_spec_version else patch.base_version;
        const idx = _.candidates.items.len;

        _.candidates.push(StoredCandidate {
            candidate_id: cand_id,
            base_version: effective_base,
            target_component: target_comp,
            patch_summary: summary,
            source_cluster_id: source_cid,
            demo_count: patch.demo_count,
            outcomes: ManagedVec<StoredOutcome>.init(_.alloc),
        }) catch return HarnessCompilerError.OutOfMemory;

        _.candidate_index.put(patch.candidate_id, idx) catch {
            // Roll back the pushed candidate cleanly on map OOM.
            _.candidates.items[idx].deinit();
            * = _.candidates.pop();
            return HarnessCompilerError.OutOfMemory;
        };
    }

    /// Appends an offline evaluation outcome for a previously registered candidate.
    pub fn recordCandidateOutcome(*_, candidate_id: []const u8, outcome: EvalCaseOutcome): void! {
        const idx = _.candidate_index.get(candidate_id) orelse return HarnessCompilerError.CandidateNotFound;
        let stored = createStoredOutcome(_.alloc, outcome)?;
        errdefer stored.deinit();
        _.candidates.items[idx].outcomes.push(stored) catch return HarnessCompilerError.OutOfMemory;
    }

    fn findBaselineCueForCluster(cluster_id: []const u8): []const u8 {
        if (cluster_id.len == 0) return "";
        let i: usize = 0;
        while (i < _.baseline_outcomes.items.len) : (i += 1) {
            const item = &_.baseline_outcomes.items[i];
            if (!item.passed && std.mem.eql(u8, item.cluster_id.asSlice(), cluster_id)) {
                if (item.cue.asSlice().len > 0) return item.cue.asSlice();
            }
        }
        return "";
    }

    fn findCandidateLessonHint(cand: *const StoredCandidate): []const u8 {
        let i: usize = 0;
        while (i < cand.outcomes.items.len) : (i += 1) {
            const hint = cand.outcomes.items[i].lesson_hint.asSlice();
            if (hint.len > 0) return hint;
        }
        return "";
    }

    /// Evaluates all registered candidates against the strict Pareto promotion gate:
    ///   1. Score gain strictly positive and `>= min_score_gain_bps`
    ///   2. Pass rate drop `<= max_pass_rate_drop_bps`
    ///   3. Token overhead `<= max_token_overhead_bps`
    ///   4. Latency overhead `<= max_latency_overhead_bps`
    /// Selects the highest-scoring Pareto-eligible candidate (breaking ties by pass rate,
    /// then lower token overhead, then lower latency overhead), or safely rejects promotion
    /// while preserving `rollback_to_version` and emitting an ExperienceLedger triplet.
    pub fn evaluateAndPromote(alloc: std.mem.Allocator): PromotionDecision! {
        if (_.baseline_outcomes.items.len == 0) {
            return HarnessCompilerError.NoBaselineOutcomes;
        }

        const base = computeMetricsFromOutcomes(_.baseline_outcomes.asSlice());

        let best_eligible: CandidateEvalSummary? = null;
        let best_rejected: CandidateEvalSummary? = null;

        let i: usize = 0;
        while (i < _.candidates.items.len) : (i += 1) {
            const cand = &_.candidates.items[i];
            const m = computeMetricsFromOutcomes(cand.outcomes.asSlice());

            if (m.total_cases == 0) {
                const s_empty = CandidateEvalSummary {
                    cand_idx: i,
                    metrics: m,
                    score_gain_bps: 0,
                    pass_rate_drop_bps: 0,
                    token_delta_bps: 0,
                    latency_delta_bps: 0,
                    eligible: false,
                    fail_code: 1,
                };
                if (best_rejected == null) {
                    best_rejected = s_empty;
                }
                continue;
            }

            const score_gain_bps: i32 = (m.avg_score_bps as i32) - (base.avg_score_bps as i32);
            const pass_rate_drop_bps: i32 = (base.pass_rate_bps as i32) - (m.pass_rate_bps as i32);
            const token_delta_bps = computeRelativeDeltaBps(base.avg_tokens, m.avg_tokens);
            const latency_delta_bps = computeRelativeDeltaBps(base.avg_latency_ms, m.avg_latency_ms);

            let fail_code: u8 = 0;
            if (pass_rate_drop_bps > (_.gate_cfg.max_pass_rate_drop_bps as i32)) {
                fail_code = 2;
            } else if (token_delta_bps > (_.gate_cfg.max_token_overhead_bps as i32)) {
                fail_code = 3;
            } else if (latency_delta_bps > (_.gate_cfg.max_latency_overhead_bps as i32)) {
                fail_code = 4;
            } else if (score_gain_bps < (_.gate_cfg.min_score_gain_bps as i32) || score_gain_bps <= 0) {
                fail_code = 5;
            }

            const summary = CandidateEvalSummary {
                cand_idx: i,
                metrics: m,
                score_gain_bps: score_gain_bps,
                pass_rate_drop_bps: pass_rate_drop_bps,
                token_delta_bps: token_delta_bps,
                latency_delta_bps: latency_delta_bps,
                eligible: fail_code == 0,
                fail_code: fail_code,
            };

            if (summary.eligible) {
                if (cur := best_eligible) {
                    if (isBetterEligible(summary, cur)) {
                        best_eligible = summary;
                    }
                } else {
                    best_eligible = summary;
                }
            } else {
                if (cur_rej := best_rejected) {
                    if (cur_rej.fail_code == 1 || summary.score_gain_bps > cur_rej.score_gain_bps) {
                        best_rejected = summary;
                    }
                } else {
                    best_rejected = summary;
                }
            }
        }

        let winner_id = OwnedBytes.init(alloc);
        errdefer winner_id.deinit();
        let rejection_reason = OwnedBytes.init(alloc);
        errdefer rejection_reason.deinit();
        let ledger_cue = OwnedBytes.init(alloc);
        errdefer ledger_cue.deinit();
        let ledger_lesson = OwnedBytes.init(alloc);
        errdefer ledger_lesson.deinit();
        let ledger_evidence = OwnedBytes.init(alloc);
        errdefer ledger_evidence.deinit();

        if (win := best_eligible) {
            const cand = &_.candidates.items[win.cand_idx];
            winner_id.appendSlice(cand.candidate_id.asSlice()) catch return HarnessCompilerError.OutOfMemory;

            const sample_cue = _.findBaselineCueForCluster(cand.source_cluster_id.asSlice());
            if (cand.source_cluster_id.asSlice().len > 0 && sample_cue.len > 0) {
                ledger_cue.appendFmt(
                    "cluster:{s} ({s}) -> {s}",
                    .{ cand.source_cluster_id.asSlice(), sample_cue, cand.target_component.asSlice() },
                ) catch return HarnessCompilerError.OutOfMemory;
            } else if (cand.source_cluster_id.asSlice().len > 0) {
                ledger_cue.appendFmt(
                    "cluster:{s} -> {s}",
                    .{ cand.source_cluster_id.asSlice(), cand.target_component.asSlice() },
                ) catch return HarnessCompilerError.OutOfMemory;
            } else {
                ledger_cue.appendFmt(
                    "harness_evolution:{s}:{s}",
                    .{ cand.target_component.asSlice(), cand.candidate_id.asSlice() },
                ) catch return HarnessCompilerError.OutOfMemory;
            }

            const hint = _.findCandidateLessonHint(cand);
            const summary_text = if (cand.patch_summary.asSlice().len > 0)
                cand.patch_summary.asSlice()
            else
                cand.candidate_id.asSlice();
            if (hint.len > 0) {
                ledger_lesson.appendFmt(
                    "Apply {s} patch: {s}; hint: {s} (demos={d})",
                    .{ cand.target_component.asSlice(), summary_text, hint, cand.demo_count },
                ) catch return HarnessCompilerError.OutOfMemory;
            } else {
                ledger_lesson.appendFmt(
                    "Apply {s} patch: {s} (demos={d})",
                    .{ cand.target_component.asSlice(), summary_text, cand.demo_count },
                ) catch return HarnessCompilerError.OutOfMemory;
            }

            const next_ver = _.base_spec_version + 1;
            ledger_evidence.appendFmt(
                "Pareto-promoted {s} v{d}->v{d}: score {d}->{d} (+{d}bps), pass_rate {d}->{d}bps, tokens {d}bps, latency {d}bps over {d} cases",
                .{
                    cand.candidate_id.asSlice(),
                    _.base_spec_version,
                    next_ver,
                    base.avg_score_bps,
                    win.metrics.avg_score_bps,
                    win.score_gain_bps,
                    base.pass_rate_bps,
                    win.metrics.pass_rate_bps,
                    win.token_delta_bps,
                    win.latency_delta_bps,
                    win.metrics.total_cases,
                },
            ) catch return HarnessCompilerError.OutOfMemory;

            return PromotionDecision {
                promoted: true,
                winner_candidate_id: winner_id,
                baseline_score_bps: base.avg_score_bps,
                winner_score_bps: win.metrics.avg_score_bps,
                score_gain_bps: win.score_gain_bps,
                token_delta_bps: win.token_delta_bps,
                latency_delta_bps: win.latency_delta_bps,
                baseline_pass_rate_bps: base.pass_rate_bps,
                winner_pass_rate_bps: win.metrics.pass_rate_bps,
                rejection_reason: rejection_reason,
                rollback_to_version: _.base_spec_version,
                promoted_version: next_ver,
                ledger_cue: ledger_cue,
                ledger_lesson: ledger_lesson,
                ledger_evidence: ledger_evidence,
                active: true,
            };
        }

        // No candidate satisfied the strict Pareto gate: safely reject and keep rollback_to_version.
        let rej_score_bps: u16 = base.avg_score_bps;
        let rej_score_gain: i32 = 0;
        let rej_token_delta: i32 = 0;
        let rej_latency_delta: i32 = 0;
        let rej_pass_rate: u16 = base.pass_rate_bps;

        if (rej := best_rejected) {
            const cand = &_.candidates.items[rej.cand_idx];
            rej_score_bps = rej.metrics.avg_score_bps;
            rej_score_gain = rej.score_gain_bps;
            rej_token_delta = rej.token_delta_bps;
            rej_latency_delta = rej.latency_delta_bps;
            rej_pass_rate = rej.metrics.pass_rate_bps;

            formatRejectionReason(&rejection_reason, cand.candidate_id.asSlice(), rej, _.gate_cfg)?;

            ledger_cue.appendFmt(
                "rejected_evolution:{s}:{s}",
                .{ cand.target_component.asSlice(), cand.candidate_id.asSlice() },
            ) catch return HarnessCompilerError.OutOfMemory;

            ledger_lesson.appendFmt(
                "Hold spec v{d}; avoid {s} regression ({s})",
                .{ _.base_spec_version, cand.target_component.asSlice(), rejection_reason.asSlice() },
            ) catch return HarnessCompilerError.OutOfMemory;

            ledger_evidence.appendFmt(
                "Pareto gate rejected {d} candidate(s); best '{s}' scored {d} vs baseline {d} (gain {d}bps, pass_rate {d}->{d}bps, tokens {d}bps, latency {d}bps)",
                .{
                    _.candidates.items.len,
                    cand.candidate_id.asSlice(),
                    rej.metrics.avg_score_bps,
                    base.avg_score_bps,
                    rej.score_gain_bps,
                    base.pass_rate_bps,
                    rej.metrics.pass_rate_bps,
                    rej.token_delta_bps,
                    rej.latency_delta_bps,
                },
            ) catch return HarnessCompilerError.OutOfMemory;
        } else {
            rejection_reason.appendSlice("no candidates registered for Pareto evaluation") catch return HarnessCompilerError.OutOfMemory;
            ledger_cue.appendFmt("rejected_evolution:v{d}:none", .{_.base_spec_version}) catch return HarnessCompilerError.OutOfMemory;
            ledger_lesson.appendFmt("Hold spec v{d}; register candidate patches before promotion", .{_.base_spec_version}) catch return HarnessCompilerError.OutOfMemory;
            ledger_evidence.appendFmt(
                "Baseline v{d} evaluated on {d} cases (score {d}bps, pass_rate {d}bps) with 0 candidates",
                .{ _.base_spec_version, base.total_cases, base.avg_score_bps, base.pass_rate_bps },
            ) catch return HarnessCompilerError.OutOfMemory;
        }

        return PromotionDecision {
            promoted: false,
            winner_candidate_id: winner_id,
            baseline_score_bps: base.avg_score_bps,
            winner_score_bps: rej_score_bps,
            score_gain_bps: rej_score_gain,
            token_delta_bps: rej_token_delta,
            latency_delta_bps: rej_latency_delta,
            baseline_pass_rate_bps: base.pass_rate_bps,
            winner_pass_rate_bps: rej_pass_rate,
            rejection_reason: rejection_reason,
            rollback_to_version: _.base_spec_version,
            promoted_version: _.base_spec_version,
            ledger_cue: ledger_cue,
            ledger_lesson: ledger_lesson,
            ledger_evidence: ledger_evidence,
            active: true,
        };
    }
}
