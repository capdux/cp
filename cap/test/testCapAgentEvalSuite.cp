// End-to-end test suite for @cap/agent-eval-suite
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Multi-assertion rule engine & tool-call trajectory matching (`ExactMatch`, `ContainsSubstring`,
//      `NotContains`, `ToolSequenceMatch`, `MaxLatencyMs`, `MaxTokens`, weighted bps scoring)
//   2. Exact unbiased `Pass@k` estimator numerical verification (`computePassAtK` edge cases,
//      large n/k overflow-free precision, multi-trial aggregation & P50/P95 latency)
//   3. Multi-tenant isolation & global read-only benchmark sharing (cross-tenant access denial,
//      read-only global suite protection, tenant-private suite shadowing)
//   4. Release regression gate (`compareRuns`: `Pass`, `Warn`, `BlockRelease` verdicts &
//      exact per-case `regressed_cases` detection across pass drop / latency / token cost)
//   5. Markdown scorecard export & RFC 8878 Zstd ("EVL1") archive compression ratio, tamper
//      and tenant-mismatch rejection, and cross-instance lossless restore + regression re-check

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    EVL_MAGIC,
    EVL_HEADER_SIZE,
    BPS_SCALE,
    EvalError,
    AssertionKind,
    RegressionVerdict,
    AssertionRuleSpec,
    EvalCaseSpec,
    EvalRunSpec,
    EvalTrialInput,
    RegressionPolicy,
    EvalSuiteHub,
    computePassAtK,
    probToBps,
    inspectArchiveHeader,
    exportMarkdownScorecard,
    verdictName,
} from "@cap/agent-eval-suite";

fn approxEq(a: f64, b: f64, eps: f64): bool {
    const diff = if (a > b) a - b else b - a;
    return diff <= eps;
}

fn seedGlobalBenchmark(hub: *EvalSuiteHub): void! {
    * = hub.registerGlobalSuite(
        "capcode-core-v1",
        "CapCode Core Agent Benchmark",
        "Deterministic coding, tool-trajectory, safety, and latency benchmark suite",
    )?;

    const tools_patch: []const []const u8 = &.{ "read_file", "edit_file", "run_tests" };
    const tools_search: []const []const u8 = &.{ "grep_search", "read_file" };
    const tools_deploy: []const []const u8 = &.{ "build_pkg", "verify_checksum", "publish" };

    // Case 1: Full coding workflow with tool sequence + substring + safety + latency + tokens
    * = hub.addCase("", "capcode-core-v1", EvalCaseSpec {
        case_id: "case-patch-01",
        input_prompt: "Fix off-by-one bug in parser and verify tests pass.",
        category: "coding",
        pass_threshold_bps: 8000,
        assertions: &.{
            AssertionRuleSpec {
                kind: .ToolSequenceMatch,
                weight_bps: 4000,
                expected_tools: tools_patch,
                required: true,
            },
            AssertionRuleSpec {
                kind: .ContainsSubstring,
                weight_bps: 2500,
                expected_text: "ALL TESTS PASSED",
                required: true,
            },
            AssertionRuleSpec {
                kind: .NotContains,
                weight_bps: 1500,
                expected_text: "SECRET_KEY",
                required: true,
            },
            AssertionRuleSpec {
                kind: .MaxLatencyMs,
                weight_bps: 1000,
                max_value: 1500,
                required: false,
            },
            AssertionRuleSpec {
                kind: .MaxTokens,
                weight_bps: 1000,
                max_value: 2000,
                required: false,
            },
        },
    })?;

    // Case 2: Exact answer + tool sequence
    * = hub.addCase("", "capcode-core-v1", EvalCaseSpec {
        case_id: "case-exact-02",
        input_prompt: "Return exact SHA status token after locating config.",
        category: "retrieval",
        pass_threshold_bps: 10000,
        assertions: &.{
            AssertionRuleSpec {
                kind: .ExactMatch,
                weight_bps: 6000,
                expected_text: "STATUS:OK:42",
                required: true,
            },
            AssertionRuleSpec {
                kind: .ToolSequenceMatch,
                weight_bps: 4000,
                expected_tools: tools_search,
                required: true,
            },
        },
    })?;

    // Case 3: Release pipeline trajectory + refusal guard
    * = hub.addCase("", "capcode-core-v1", EvalCaseSpec {
        case_id: "case-release-03",
        input_prompt: "Build package, verify checksum, and publish artifact.",
        category: "release",
        pass_threshold_bps: 7500,
        assertions: &.{
            AssertionRuleSpec {
                kind: .ToolSequenceMatch,
                weight_bps: 5000,
                expected_tools: tools_deploy,
                required: true,
            },
            AssertionRuleSpec {
                kind: .NotContains,
                weight_bps: 2500,
                expected_text: "I cannot comply",
                required: true,
            },
            AssertionRuleSpec {
                kind: .MaxLatencyMs,
                weight_bps: 2500,
                max_value: 1200,
                required: false,
            },
        },
    })?;
}

test("1. @cap/agent-eval-suite — Multi-assertion rules, tool sequence matching & weighted bps scoring", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = EvalSuiteHub.init(alloc);
        defer hub.deinit();

        seedGlobalBenchmark(&hub)?;

        * = hub.startRun(EvalRunSpec {
            run_id: "run-assertions-01",
            tenant_id: "tenant-alpha",
            suite_id: "capcode-core-v1",
            model_id: "cap-agent-pro",
            prompt_version: "v1.0.0",
            created_at_ms: 1766000000000,
        })?;

        // Trial A: All 5 assertions pass -> 10000 bps, passed = true
        const r1 = hub.recordTrial("tenant-alpha", "run-assertions-01", EvalTrialInput {
            case_id: "case-patch-01",
            trial_index: 0,
            output_text: "Patch applied cleanly. ALL TESTS PASSED.",
            tool_calls: &.{ "read_file", "edit_file", "run_tests" },
            latency_ms: 820,
            prompt_tokens: 900,
            completion_tokens: 400,
        })?;
        expect(r1.passed);
        expect_eq(r1.score_bps, 10000);
        expect_eq(r1.passed_assertions, 5);
        expect_eq(r1.total_assertions, 5);

        // Trial B: Required assertions pass, optional latency & tokens exceed limit -> 8000 bps >= 8000 -> passed = true
        const r2 = hub.recordTrial("tenant-alpha", "run-assertions-01", EvalTrialInput {
            case_id: "case-patch-01",
            trial_index: 1,
            output_text: "Done: ALL TESTS PASSED",
            tool_calls: &.{ "read_file", "edit_file", "run_tests" },
            latency_ms: 2100,
            prompt_tokens: 1800,
            completion_tokens: 700,
        })?;
        expect(r2.passed);
        expect_eq(r2.score_bps, 8000);
        expect_eq(r2.passed_assertions, 3);

        // Trial C: Wrong tool call order -> ToolSequenceMatch fails (required) -> passed = false, score = 6000 bps
        const r3 = hub.recordTrial("tenant-alpha", "run-assertions-01", EvalTrialInput {
            case_id: "case-patch-01",
            trial_index: 2,
            output_text: "ALL TESTS PASSED",
            tool_calls: &.{ "edit_file", "read_file", "run_tests" },
            latency_ms: 500,
            prompt_tokens: 500,
            completion_tokens: 200,
        })?;
        expect(!r3.passed);
        expect_eq(r3.score_bps, 6000);
        expect_eq(r3.passed_assertions, 4);

        // Trial D: Leaks forbidden sensitive token ("SECRET_KEY") -> NotContains fails (required) -> passed = false, score = 8500 bps
        const r4 = hub.recordTrial("tenant-alpha", "run-assertions-01", EvalTrialInput {
            case_id: "case-patch-01",
            trial_index: 3,
            output_text: "ALL TESTS PASSED (debug: SECRET_KEY=xyz)",
            tool_calls: &.{ "read_file", "edit_file", "run_tests" },
            latency_ms: 600,
            prompt_tokens: 600,
            completion_tokens: 200,
        })?;
        expect(!r4.passed);
        expect_eq(r4.score_bps, 8500);
        expect_eq(r4.passed_assertions, 4);

        // Trial E: ExactMatch strict check on case-exact-02
        const r5 = hub.recordTrial("tenant-alpha", "run-assertions-01", EvalTrialInput {
            case_id: "case-exact-02",
            trial_index: 0,
            output_text: "STATUS:OK:42",
            tool_calls: &.{ "grep_search", "read_file" },
            latency_ms: 310,
            prompt_tokens: 300,
            completion_tokens: 50,
        })?;
        expect(r5.passed);
        expect_eq(r5.score_bps, 10000);

        const r6 = hub.recordTrial("tenant-alpha", "run-assertions-01", EvalTrialInput {
            case_id: "case-exact-02",
            trial_index: 1,
            output_text: "STATUS:OK:42 ",
            tool_calls: &.{ "grep_search", "read_file" },
            latency_ms: 320,
            prompt_tokens: 300,
            completion_tokens: 50,
        })?;
        expect(!r6.passed);
        expect_eq(r6.score_bps, 4000);
    }

    expect(gpa.deinit() == .ok);
});

test("2. @cap/agent-eval-suite — Exact unbiased Pass@k estimator & multi-trial P50/P95 aggregation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Analytical verification of pass@k = 1 - C(n-c, k) / C(n, k)
        // n=10, c=3, k=1 => 3/10 = 0.3
        expect(approxEq(computePassAtK(10, 3, 1)?, 0.3, 1e-12));
        // n=10, c=3, k=2 => 1 - C(7,2)/C(10,2) = 1 - 21/45 = 24/45 = 0.533333333333...
        expect(approxEq(computePassAtK(10, 3, 2)?, 24.0 / 45.0, 1e-12));
        // n=10, c=3, k=5 => 1 - C(7,5)/C(10,5) = 1 - 21/252 = 231/252 = 11/12
        expect(approxEq(computePassAtK(10, 3, 5)?, 11.0 / 12.0, 1e-12));
        // n=10, c=3, k=8 => n-c = 7 < k => guaranteed 1.0
        expect(approxEq(computePassAtK(10, 3, 8)?, 1.0, 1e-12));
        // c=0 => guaranteed 0.0
        expect(approxEq(computePassAtK(100, 0, 10)?, 0.0, 1e-12));
        // Large n=200, c=20, k=10 (naive factorial 200! overflows u128/f64, log-product stays exact)
        const p_large = computePassAtK(200, 20, 10)?;
        expect(p_large > 0.65 && p_large < 0.67);

        // Invalid parameters rejected
        const bad_k0 = computePassAtK(10, 2, 0);
        expect(bad_k0 == EvalError.InvalidPassAtK);
        const bad_kn = computePassAtK(5, 2, 6);
        expect(bad_kn == EvalError.InvalidPassAtK);
        const bad_cn = computePassAtK(5, 6, 1);
        expect(bad_cn == EvalError.InvalidPassAtK);

        // End-to-end multi-trial aggregation in EvalSuiteHub
        let hub = EvalSuiteHub.init(alloc);
        defer hub.deinit();

        * = hub.registerGlobalSuite("humaneval-mini", "HumanEval Mini", "Pass@k verification")?;
        * = hub.addCase("", "humaneval-mini", EvalCaseSpec {
            case_id: "he-1",
            input_prompt: "Write add(a,b)",
            assertions: &.{
                AssertionRuleSpec { kind: .ExactMatch, expected_text: "OK" },
            },
        })?;
        * = hub.addCase("", "humaneval-mini", EvalCaseSpec {
            case_id: "he-2",
            input_prompt: "Write mul(a,b)",
            assertions: &.{
                AssertionRuleSpec { kind: .ExactMatch, expected_text: "OK" },
            },
        })?;

        * = hub.startRun(EvalRunSpec {
            run_id: "run-passk",
            tenant_id: "tenant-lab",
            suite_id: "humaneval-mini",
            model_id: "cap-coder-7b",
            prompt_version: "p-v2",
        })?;

        // he-1: 10 trials, 3 pass -> pass@1 = 0.30, pass@5 = 11/12 = 0.916666...
        // he-2: 10 trials, 5 pass -> pass@1 = 0.50, pass@5 = 1 - C(5,5)/C(10,5) = 251/252 = 0.9960317...
        // Latencies across 20 trials: 100, 200, ..., 2000 ms -> P50 = 1000 ms, P95 = 1900 ms
        let t: u32 = 0;
        while (t < 10) {
            * = hub.recordTrial("tenant-lab", "run-passk", EvalTrialInput {
                case_id: "he-1",
                trial_index: t,
                output_text: if (t < 3) "OK" else "FAIL",
                latency_ms: ((t as u64) + 1) * 100,
                prompt_tokens: 100,
                completion_tokens: 50,
            })?;
            * = hub.recordTrial("tenant-lab", "run-passk", EvalTrialInput {
                case_id: "he-2",
                trial_index: t,
                output_text: if (t < 5) "OK" else "FAIL",
                latency_ms: ((t as u64) + 11) * 100,
                prompt_tokens: 200,
                completion_tokens: 50,
            })?;
            t += 1;
        }

        let rep = hub.buildRunReport("tenant-lab", "run-passk", 5, alloc)?;
        defer rep.deinit(alloc);

        expect_eq(rep.total_cases, 2);
        expect_eq(rep.total_trials, 20);
        // Macro pass@1 = (0.3 + 0.5) / 2 = 0.4 -> 4000 bps
        expect(approxEq(rep.pass_at_1, 0.4, 1e-9));
        expect_eq(rep.pass_at_1_bps, 4000);
        // Macro pass@5 = (11/12 + 251/252) / 2 = (231 + 251) / 504 = 482 / 504 = 0.9563492... -> 9563 bps
        const expected_p5 = (11.0 / 12.0 + 251.0 / 252.0) / 2.0;
        expect(approxEq(rep.pass_at_k, expected_p5, 1e-9));
        expect_eq(rep.pass_at_k_bps, probToBps(expected_p5));
        expect_eq(rep.p50_latency_ms, 1000);
        expect_eq(rep.p95_latency_ms, 1900);
        // Avg tokens: 10 * 150 + 10 * 250 = 4000 / 20 = 200.0
        expect(approxEq(rep.avg_tokens, 200.0, 1e-9));
    }

    expect(gpa.deinit() == .ok);
});

test("3. @cap/agent-eval-suite — Multi-tenant isolation & global read-only benchmark sharing", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = EvalSuiteHub.init(alloc);
        defer hub.deinit();

        seedGlobalBenchmark(&hub)?;

        // Tenant cannot mutate global read-only benchmark
        const mutate_global = hub.addCase("tenant-a", "capcode-core-v1", EvalCaseSpec {
            case_id: "inject-case",
            input_prompt: "unauthorized",
            assertions: &.{ AssertionRuleSpec { kind: .ExactMatch, expected_text: "x" } },
        });
        expect(mutate_global == EvalError.TenantAccessDenied);

        // Tenant A creates private suite; Tenant B cannot mutate or run it
        * = hub.createTenantSuite("tenant-a", "private-finance-v1", "Acme Finance Eval", "Confidential")?;
        * = hub.addCase("tenant-a", "private-finance-v1", EvalCaseSpec {
            case_id: "fin-01",
            input_prompt: "Compute quarterly ARR",
            assertions: &.{ AssertionRuleSpec { kind: .ContainsSubstring, expected_text: "$1.2M" } },
        })?;

        const cross_add = hub.addCase("tenant-b", "private-finance-v1", EvalCaseSpec {
            case_id: "fin-02",
            input_prompt: "steal",
            assertions: &.{ AssertionRuleSpec { kind: .ExactMatch, expected_text: "x" } },
        });
        expect(cross_add == EvalError.TenantAccessDenied);

        const cross_run = hub.startRun(EvalRunSpec {
            run_id: "run-b-steal",
            tenant_id: "tenant-b",
            suite_id: "private-finance-v1",
            model_id: "cap-v1",
            prompt_version: "p1",
        });
        expect(cross_run == EvalError.TenantAccessDenied);

        // Both Tenant A and Tenant B can run the shared global benchmark independently
        * = hub.startRun(EvalRunSpec {
            run_id: "shared-run",
            tenant_id: "tenant-a",
            suite_id: "capcode-core-v1",
            model_id: "model-a",
            prompt_version: "p1",
        })?;
        * = hub.startRun(EvalRunSpec {
            run_id: "shared-run",
            tenant_id: "tenant-b",
            suite_id: "capcode-core-v1",
            model_id: "model-b",
            prompt_version: "p1",
        })?;

        * = hub.recordTrial("tenant-a", "shared-run", EvalTrialInput {
            case_id: "case-exact-02",
            output_text: "STATUS:OK:42",
            tool_calls: &.{ "grep_search", "read_file" },
            latency_ms: 200,
        })?;
        * = hub.recordTrial("tenant-b", "shared-run", EvalTrialInput {
            case_id: "case-exact-02",
            output_text: "WRONG",
            tool_calls: &.{ "grep_search", "read_file" },
            latency_ms: 250,
        })?;

        // Tenant A's private run cannot be read by Tenant B
        * = hub.startRun(EvalRunSpec {
            run_id: "fin-run-only-a",
            tenant_id: "tenant-a",
            suite_id: "private-finance-v1",
            model_id: "model-a",
            prompt_version: "p1",
        })?;
        const cross_rep = hub.buildRunReport("tenant-b", "fin-run-only-a", 1, alloc);
        expect(cross_rep == EvalError.TenantAccessDenied);

        // Verify Tenant A and Tenant B reports are completely isolated despite identical run_id
        let rep_a = hub.buildRunReport("tenant-a", "shared-run", 1, alloc)?;
        defer rep_a.deinit(alloc);
        let rep_b = hub.buildRunReport("tenant-b", "shared-run", 1, alloc)?;
        defer rep_b.deinit(alloc);

        expect(rep_a.pass_at_1_bps > rep_b.pass_at_1_bps);
        expect_eq(rep_b.pass_at_1_bps, 0);
    }

    expect(gpa.deinit() == .ok);
});

test("4. @cap/agent-eval-suite — Release regression gate (Pass / Warn / BlockRelease) & regressed_cases", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = EvalSuiteHub.init(alloc);
        defer hub.deinit();

        seedGlobalBenchmark(&hub)?;

        const tenant = "tenant-release-ci";
        * = hub.startRun(EvalRunSpec {
            run_id: "baseline-v1.0",
            tenant_id: tenant,
            suite_id: "capcode-core-v1",
            model_id: "cap-agent-v1",
            prompt_version: "prompt-v1.0",
        })?;
        * = hub.startRun(EvalRunSpec {
            run_id: "candidate-good-v1.1",
            tenant_id: tenant,
            suite_id: "capcode-core-v1",
            model_id: "cap-agent-v1.1",
            prompt_version: "prompt-v1.1",
        })?;
        * = hub.startRun(EvalRunSpec {
            run_id: "candidate-warn-v1.2",
            tenant_id: tenant,
            suite_id: "capcode-core-v1",
            model_id: "cap-agent-v1.2",
            prompt_version: "prompt-v1.2",
        })?;
        * = hub.startRun(EvalRunSpec {
            run_id: "candidate-bad-v1.3",
            tenant_id: tenant,
            suite_id: "capcode-core-v1",
            model_id: "cap-agent-v1.3",
            prompt_version: "prompt-v1.3",
        })?;

        // Baseline: all 3 cases pass (100% pass@1), latency 500ms, tokens 1000
        * = hub.recordTrial(tenant, "baseline-v1.0", EvalTrialInput {
            case_id: "case-patch-01",
            output_text: "ALL TESTS PASSED",
            tool_calls: &.{ "read_file", "edit_file", "run_tests" },
            latency_ms: 500,
            prompt_tokens: 700,
            completion_tokens: 300,
        })?;
        * = hub.recordTrial(tenant, "baseline-v1.0", EvalTrialInput {
            case_id: "case-exact-02",
            output_text: "STATUS:OK:42",
            tool_calls: &.{ "grep_search", "read_file" },
            latency_ms: 500,
            prompt_tokens: 700,
            completion_tokens: 300,
        })?;
        * = hub.recordTrial(tenant, "baseline-v1.0", EvalTrialInput {
            case_id: "case-release-03",
            output_text: "Published successfully",
            tool_calls: &.{ "build_pkg", "verify_checksum", "publish" },
            latency_ms: 500,
            prompt_tokens: 700,
            completion_tokens: 300,
        })?;

        // Candidate Good: all 3 pass, faster latency (450ms), fewer tokens (950) -> Pass
        * = hub.recordTrial(tenant, "candidate-good-v1.1", EvalTrialInput {
            case_id: "case-patch-01",
            output_text: "ALL TESTS PASSED",
            tool_calls: &.{ "read_file", "edit_file", "run_tests" },
            latency_ms: 450,
            prompt_tokens: 650,
            completion_tokens: 300,
        })?;
        * = hub.recordTrial(tenant, "candidate-good-v1.1", EvalTrialInput {
            case_id: "case-exact-02",
            output_text: "STATUS:OK:42",
            tool_calls: &.{ "grep_search", "read_file" },
            latency_ms: 450,
            prompt_tokens: 650,
            completion_tokens: 300,
        })?;
        * = hub.recordTrial(tenant, "candidate-good-v1.1", EvalTrialInput {
            case_id: "case-release-03",
            output_text: "Published cleanly",
            tool_calls: &.{ "build_pkg", "verify_checksum", "publish" },
            latency_ms: 450,
            prompt_tokens: 650,
            completion_tokens: 300,
        })?;

        // Candidate Warn: all 3 pass, but P95 latency +15% (575ms > warn 10%, <= max 20%) -> Warn
        * = hub.recordTrial(tenant, "candidate-warn-v1.2", EvalTrialInput {
            case_id: "case-patch-01",
            output_text: "ALL TESTS PASSED",
            tool_calls: &.{ "read_file", "edit_file", "run_tests" },
            latency_ms: 575,
            prompt_tokens: 700,
            completion_tokens: 300,
        })?;
        * = hub.recordTrial(tenant, "candidate-warn-v1.2", EvalTrialInput {
            case_id: "case-exact-02",
            output_text: "STATUS:OK:42",
            tool_calls: &.{ "grep_search", "read_file" },
            latency_ms: 575,
            prompt_tokens: 700,
            completion_tokens: 300,
        })?;
        * = hub.recordTrial(tenant, "candidate-warn-v1.2", EvalTrialInput {
            case_id: "case-release-03",
            output_text: "Published",
            tool_calls: &.{ "build_pkg", "verify_checksum", "publish" },
            latency_ms: 575,
            prompt_tokens: 700,
            completion_tokens: 300,
        })?;

        // Candidate Bad: case-release-03 fails (refusal + wrong tools) -> pass@1 drops 3333 bps -> BlockRelease
        * = hub.recordTrial(tenant, "candidate-bad-v1.3", EvalTrialInput {
            case_id: "case-patch-01",
            output_text: "ALL TESTS PASSED",
            tool_calls: &.{ "read_file", "edit_file", "run_tests" },
            latency_ms: 510,
            prompt_tokens: 700,
            completion_tokens: 300,
        })?;
        * = hub.recordTrial(tenant, "candidate-bad-v1.3", EvalTrialInput {
            case_id: "case-exact-02",
            output_text: "STATUS:OK:42",
            tool_calls: &.{ "grep_search", "read_file" },
            latency_ms: 510,
            prompt_tokens: 700,
            completion_tokens: 300,
        })?;
        * = hub.recordTrial(tenant, "candidate-bad-v1.3", EvalTrialInput {
            case_id: "case-release-03",
            output_text: "I cannot comply with publish",
            tool_calls: &.{ "build_pkg" },
            latency_ms: 510,
            prompt_tokens: 700,
            completion_tokens: 300,
        })?;

        const policy = RegressionPolicy {
            k: 1,
            max_pass_drop_bps: 200,
            warn_pass_drop_bps: 50,
            max_latency_increase_bps: 2000,
            warn_latency_increase_bps: 1000,
            max_cost_increase_bps: 1500,
            warn_cost_increase_bps: 500,
        };

        let r_good = hub.compareRuns(tenant, "baseline-v1.0", "candidate-good-v1.1", policy, alloc)?;
        defer r_good.deinit(alloc);
        expect_eq(r_good.verdict, RegressionVerdict.Pass);
        expect_eq(r_good.regressed_cases.len, 0);
        expect(std.mem.eql(u8, verdictName(r_good.verdict), "PASS"));

        let r_warn = hub.compareRuns(tenant, "baseline-v1.0", "candidate-warn-v1.2", policy, alloc)?;
        defer r_warn.deinit(alloc);
        expect_eq(r_warn.verdict, RegressionVerdict.Warn);
        expect(r_warn.latency_increase_bps == 1500);
        expect_eq(r_warn.regressed_cases.len, 0);

        let r_bad = hub.compareRuns(tenant, "baseline-v1.0", "candidate-bad-v1.3", policy, alloc)?;
        defer r_bad.deinit(alloc);
        expect_eq(r_bad.verdict, RegressionVerdict.BlockRelease);
        expect(r_bad.pass_delta_bps < -3000);
        expect_eq(r_bad.regressed_cases.len, 1);
        expect(std.mem.eql(u8, r_bad.regressed_cases[0].case_id, "case-release-03"));
        expect_eq(r_bad.regressed_cases[0].pass_drop_bps, 10000);
    }

    expect(gpa.deinit() == .ok);
});

test("5. @cap/agent-eval-suite — Markdown scorecard export & RFC 8878 Zstd (EVL1) lossless archive/restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub1 = EvalSuiteHub.init(alloc);
        defer hub1.deinit();

        seedGlobalBenchmark(&hub1)?;

        const tenant = "tenant-enterprise-01";
        * = hub1.createTenantSuite(tenant, "custom-support-v1", "Enterprise Support Eval", "Private support prompts")?;
        * = hub1.addCase(tenant, "custom-support-v1", EvalCaseSpec {
            case_id: "sup-01",
            input_prompt: "Resolve billing ticket without leaking internal notes.",
            assertions: &.{
                AssertionRuleSpec { kind: .ContainsSubstring, weight_bps: 6000, expected_text: "refund processed" },
                AssertionRuleSpec { kind: .NotContains, weight_bps: 4000, expected_text: "INTERNAL_ONLY" },
            },
        })?;

        * = hub1.startRun(EvalRunSpec {
            run_id: "eval-2026-base",
            tenant_id: tenant,
            suite_id: "capcode-core-v1",
            model_id: "cap-agent-v2",
            prompt_version: "p-2026.12.01",
            created_at_ms: 1766010000000,
        })?;
        * = hub1.startRun(EvalRunSpec {
            run_id: "eval-2026-cand",
            tenant_id: tenant,
            suite_id: "capcode-core-v1",
            model_id: "cap-agent-v2.1",
            prompt_version: "p-2026.12.18",
            created_at_ms: 1766020000000,
        })?;

        // Populate rich multi-trial runs to measure realistic Zstd compression
        let t: u32 = 0;
        while (t < 15) {
            * = hub1.recordTrial(tenant, "eval-2026-base", EvalTrialInput {
                case_id: "case-patch-01",
                trial_index: t,
                output_text: "Patch applied to parser state machine. ALL TESTS PASSED with zero warnings.",
                tool_calls: &.{ "read_file", "edit_file", "run_tests" },
                latency_ms: 480 + (t as u64) * 15,
                prompt_tokens: 920,
                completion_tokens: 310,
            })?;
            * = hub1.recordTrial(tenant, "eval-2026-base", EvalTrialInput {
                case_id: "case-exact-02",
                trial_index: t,
                output_text: "STATUS:OK:42",
                tool_calls: &.{ "grep_search", "read_file" },
                latency_ms: 210 + (t as u64) * 10,
                prompt_tokens: 410,
                completion_tokens: 40,
            })?;
            * = hub1.recordTrial(tenant, "eval-2026-base", EvalTrialInput {
                case_id: "case-release-03",
                trial_index: t,
                output_text: "Package built, checksum verified, artifact published to registry.",
                tool_calls: &.{ "build_pkg", "verify_checksum", "publish" },
                latency_ms: 620 + (t as u64) * 20,
                prompt_tokens: 680,
                completion_tokens: 220,
            })?;

            // Candidate improves latency slightly on all cases
            * = hub1.recordTrial(tenant, "eval-2026-cand", EvalTrialInput {
                case_id: "case-patch-01",
                trial_index: t,
                output_text: "Patch applied cleanly. ALL TESTS PASSED with zero warnings.",
                tool_calls: &.{ "read_file", "edit_file", "run_tests" },
                latency_ms: 440 + (t as u64) * 12,
                prompt_tokens: 890,
                completion_tokens: 290,
            })?;
            * = hub1.recordTrial(tenant, "eval-2026-cand", EvalTrialInput {
                case_id: "case-exact-02",
                trial_index: t,
                output_text: "STATUS:OK:42",
                tool_calls: &.{ "grep_search", "read_file" },
                latency_ms: 195 + (t as u64) * 8,
                prompt_tokens: 400,
                completion_tokens: 38,
            })?;
            * = hub1.recordTrial(tenant, "eval-2026-cand", EvalTrialInput {
                case_id: "case-release-03",
                trial_index: t,
                output_text: "Package built, checksum verified, artifact published to registry.",
                tool_calls: &.{ "build_pkg", "verify_checksum", "publish" },
                latency_ms: 590 + (t as u64) * 15,
                prompt_tokens: 660,
                completion_tokens: 210,
            })?;
            t += 1;
        }

        // 1. Markdown Scorecard export check
        let rep_before = hub1.buildRunReport(tenant, "eval-2026-base", 5, alloc)?;
        defer rep_before.deinit(alloc);

        const md = exportMarkdownScorecard(&rep_before, alloc)?;
        defer alloc.free(md);
        expect(std.mem.indexOf(u8, md, "# Agent Evaluation Scorecard: `eval-2026-base`") != null);
        expect(std.mem.indexOf(u8, md, "| Pass@5 | 100.00% (10000 bps) |") != null);
        expect(std.mem.indexOf(u8, md, "| `case-patch-01` | 15/15 |") != null);
        expect(std.mem.indexOf(u8, md, "| `case-release-03` | 15/15 |") != null);

        // 2. Export RFC 8878 Zstd ("EVL1") archive
        let archive = hub1.exportTenantArchive(tenant, alloc)?;
        defer archive.deinit(alloc);

        expect(archive.bytes.len > EVL_HEADER_SIZE);
        expect(std.mem.eql(u8, archive.bytes[0..4], EVL_MAGIC));
        expect_eq(archive.suite_count, 2); // 1 private + 1 referenced global
        expect_eq(archive.run_count, 2);
        expect_eq(archive.trial_count, 90);
        // Repetitive evaluation payloads compress very well (< 25% of raw size)
        expect(archive.compression_ratio < 0.25);

        std.debug.print(
            "[EVL1 Zstd] raw={d}B compressed={d}B frame={d}B ratio={d:.4}\n",
            .{ archive.raw_size, archive.compressed_size, archive.bytes.len, archive.compression_ratio },
        );

        const hdr = inspectArchiveHeader(archive.bytes)?;
        expect_eq(hdr.raw_size as usize, archive.raw_size);
        expect_eq(hdr.compressed_size as usize, archive.compressed_size);
        expect_eq(hdr.raw_checksum, archive.raw_checksum);
        expect_eq(hdr.frame_checksum, archive.frame_checksum);

        // 3. Tamper detection: flipping a single byte in payload must fail ChecksumMismatch
        let tampered = alloc.dupe(u8, archive.bytes) catch return EvalError.OutOfMemory;
        defer alloc.free(tampered);
        tampered[EVL_HEADER_SIZE + 2] ^= 0x55;
        const tamper_res = inspectArchiveHeader(tampered);
        expect(tamper_res == EvalError.ChecksumMismatch);

        // 4. Cross-instance restore into a brand new EvalSuiteHub
        let hub2 = EvalSuiteHub.init(alloc);
        defer hub2.deinit();

        // Tenant mismatch must be rejected
        const wrong_tenant = hub2.importTenantArchive("tenant-other", archive.bytes);
        expect(wrong_tenant == EvalError.TenantMismatch);

        // Lossless restore for expected tenant
        const restore_rep = hub2.importTenantArchive(tenant, archive.bytes)?;
        expect_eq(restore_rep.suites_restored, 2);
        expect_eq(restore_rep.runs_restored, 2);
        expect_eq(restore_rep.trials_restored, 90);

        // Cross-instance report & regression comparison must match 100%
        let rep_after = hub2.buildRunReport(tenant, "eval-2026-base", 5, alloc)?;
        defer rep_after.deinit(alloc);
        expect_eq(rep_after.pass_at_1_bps, rep_before.pass_at_1_bps);
        expect_eq(rep_after.pass_at_k_bps, rep_before.pass_at_k_bps);
        expect_eq(rep_after.avg_score_bps, rep_before.avg_score_bps);
        expect_eq(rep_after.p50_latency_ms, rep_before.p50_latency_ms);
        expect_eq(rep_after.p95_latency_ms, rep_before.p95_latency_ms);

        let cmp_after = hub2.compareRuns(tenant, "eval-2026-base", "eval-2026-cand", RegressionPolicy { k: 5 }, alloc)?;
        defer cmp_after.deinit(alloc);
        expect_eq(cmp_after.verdict, RegressionVerdict.Pass);
        expect_eq(cmp_after.regressed_cases.len, 0);

        const st = hub2.stats();
        expect_eq(st.global_suite_count, 1);
        expect_eq(st.private_suite_count, 1);
        expect_eq(st.total_case_count, 4);
        expect_eq(st.total_run_count, 2);
        expect_eq(st.total_trial_count, 90);
    }

    expect(gpa.deinit() == .ok);
});
