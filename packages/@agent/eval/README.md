# `@agent/eval`

Pure-CP, zero-FFI multi-tenant AI agent offline/online evaluation benchmark suite with exact unbiased `Pass@k` estimation, tool-call trajectory assertions, release regression gating, Markdown scorecard export, and RFC 8878 Zstd (`"EVL1"`) self-verifying archive/restore.

Designed for continuous quality guarding across **CapClaw**, **CapCode**, and **Harness** agent deployments.

## Features

- **Multi-Tenant Dataset & Assertion Rule Engine (`EvalSuiteHub`)**:
  - Strict `tenant_id` isolation for private suites and evaluation runs, paired with shared global read-only benchmark suites (`owner_tenant_id == ""`) accessible by all tenants without mutation.
  - Deterministic zero-FFI assertion rules: `ExactMatch`, `ContainsSubstring`, `NotContains`, `ToolSequenceMatch`, `MaxLatencyMs`, `MaxTokens`, and normalized weighted scoring (`0..10000 bps`).
- **Exact Unbiased `Pass@k` Estimator (`computePassAtK` / `EvalRunReport`)**:
  - Implements the standard Codex / HumanEval unbiased estimator `pass@k = 1 - C(n - c, k) / C(n, k)` using numerically stable log-space accumulation (zero factorial overflow).
  - Aggregates `pass@1`, `pass@k`, average weighted score (bps), P50/P95 latency, and average token cost per `(tenant_id, suite_id, model_id, prompt_version)`.
- **Release Regression Gate (`compareRuns` / `RegressionVerdict`)**:
  - Compares `baseline_run_id` against `candidate_run_id` with configurable thresholds (`max_pass_drop_bps`, `max_latency_increase_bps`, `max_cost_increase_bps`), producing `Pass` / `Warn` / `BlockRelease` verdicts and exact per-case `regressed_cases`.
- **Markdown Scorecard & RFC 8878 Zstd (`"EVL1"`) Archive**:
  - `exportMarkdownScorecard` renders CI/human-readable Markdown scorecards.
  - `exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader` serialize tenant suites, referenced global benchmarks, runs, and trials into a 36-byte `"EVL1"` dual FNV-1a checksum Zstd frame for cross-instance lossless restore.
- **Deterministic RAII**:
  - `~init()` / `deinit()` deterministic resource cleanup verified with `std.heap.DebugAllocator(.{})` (0 bytes leaked).
- **Zero-Allocation Evaluation Submodules (`textMetrics`, `abEval`, `evalGate`, `evalJudge`, `traceEval`)**:
  - `src/textMetrics.cp`: `exactMatchNormalized`, `tokenOverlapF1` (`TextF1Result`), `scoreToolTrajectory` (`TrajectoryScore`).
  - `src/abEval.cp`: `AgentAbEvaluator`, `computeWilsonInterval95` (`WilsonInterval`, `AbEvalGateConfig`, `AbComparisonReport`, `AbVerdictKind`).
  - `src/evalGate.cp`: `evaluateAgentGate`, `compareWithBaselineGate`, `renderEvalGateSummary` (`EvalGateThresholds`, `EvalCaseResult` / `EvalGateInput`, `EvalGateReport`).
  - `src/evalJudge.cp`: `resolvePairwiseSwap`, `PairwiseJudgeAggregator`, `RubricScorer` (`RubricDimSpec`, `RubricEvalResult`), `ArenaEloTable` (`EloModelEntry`, `EloRankEntry`).
  - `src/traceEval.cp`: `evaluateTraceContract`, `evaluateTraceBatch`, `TraceSuiteAccumulator`, `traceToolHash` (`TraceContract`, `TraceToolStep` / `TraceStep`, `TraceAssertionReport`, `TraceSuiteSummary`).

## Quick Start

```cp
const std = @import("std");
import {
    AssertionKind,
    AssertionRuleSpec,
    EvalCaseSpec,
    EvalRunSpec,
    EvalTrialInput,
    RegressionPolicy,
    EvalSuiteHub,
    exportMarkdownScorecard,
} from "@agent/eval";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer _ = gpa.deinit();
    const alloc = gpa.allocator();

    let hub = EvalSuiteHub.init(alloc);
    defer hub.deinit();

    * = hub.registerGlobalSuite("coding-bench-v1", "Coding Agent Benchmark", "Core tool & code tasks")?;
    * = hub.addCase("", "coding-bench-v1", EvalCaseSpec {
        case_id: "fix-bug-01",
        input_prompt: "Inspect repo, patch bug, run tests",
        pass_threshold_bps: 8000,
        assertions: &.{
            AssertionRuleSpec { kind: .ToolSequenceMatch, weight_bps: 5000, expected_tools: &.{ "read_file", "edit_file", "run_tests" } },
            AssertionRuleSpec { kind: .ContainsSubstring, weight_bps: 3000, expected_text: "PASS" },
            AssertionRuleSpec { kind: .NotContains, weight_bps: 2000, expected_text: "ERROR" },
        },
    })?;

    * = hub.startRun(EvalRunSpec {
        run_id: "run-v1",
        tenant_id: "tenant-acme",
        suite_id: "coding-bench-v1",
        model_id: "cap-coder-v2",
        prompt_version: "p-2026-12",
    })?;

    * = hub.recordTrial("tenant-acme", "run-v1", EvalTrialInput {
        case_id: "fix-bug-01",
        trial_index: 0,
        output_text: "All unit tests PASS",
        tool_calls: &.{ "read_file", "edit_file", "run_tests" },
        latency_ms: 420,
        prompt_tokens: 800,
        completion_tokens: 240,
    })?;

    let rep = hub.buildRunReport("tenant-acme", "run-v1", 1, alloc)?;
    defer rep.deinit(alloc);

    const md = exportMarkdownScorecard(&rep, alloc)?;
    defer alloc.free(md);
}
```
