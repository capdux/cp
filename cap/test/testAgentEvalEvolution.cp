// Comprehensive Verification Suite for @agent/eval v0.2.0 Offline Harness Evolution Compiler
// Covers:
//   1. High-frequency failure cluster mining (ordered descending, min_occurrences filter, component recommendation)
//   2. DSPy BootstrapFewShot cross-domain balanced demonstration selection (dedup + max_per_domain fairness)
//   3. Strict Pareto promotion gate: multi-candidate selection, score lift + bounded cost -> promote & emit ExperienceLedger triplet
//   4. Strict Pareto rejection: token-budget overflow, pass-rate regression, latency overflow & weak gain -> safe hold + rollback_to_version
//   5. Validation guards & seamless ExperienceLedger triplet handoff (zero leaks with std.testing.allocator)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    HarnessCompilerError,
    EvalCaseOutcome,
    FailureCluster,
    BootstrappedDemo,
    SpecCandidatePatch,
    CandidateMetrics,
    ParetoGateConfig,
    PromotionDecision,
    HarnessEvolutionCompiler,
    recommendHarnessComponent,
} from "../../packages/@agent/eval/src/index.cp";
import { ExperienceLedger } from "../../packages/@agent/harness/src/index.cp";

fn main() {
    test("1. HarnessEvolutionCompiler: mineFailureClusters aggregates by (domain, tag) and ranks by frequency", () => {
        const alloc = std.testing.allocator;
        let compiler = try HarnessEvolutionCompiler.init(alloc, 7, ParetoGateConfig.defaults());
        defer compiler.deinit();

        // 3 failures on (browser, tool_selector_timeout) -> tool_guidance
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "b-1",
            domain: "browser",
            passed: false,
            score_bps: 2000,
            tokens_used: 900,
            latency_ms: 1400,
            failure_tag: "tool_selector_timeout",
            cue: "SPA button clicked before hydration",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "b-2",
            domain: "browser",
            passed: false,
            score_bps: 3000,
            tokens_used: 950,
            latency_ms: 1500,
            failure_tag: "tool_selector_timeout",
            cue: "modal submit selector stale",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "b-3",
            domain: "browser",
            passed: false,
            score_bps: 4000,
            tokens_used: 880,
            latency_ms: 1300,
            failure_tag: "tool_selector_timeout",
            cue: "dropdown click timeout",
        });

        // 2 failures on (security, policy_pii_leak) -> guardrails
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "s-1",
            domain: "security",
            passed: false,
            score_bps: 1000,
            tokens_used: 600,
            latency_ms: 500,
            failure_tag: "policy_pii_leak",
            cue: "echoed user email in summary",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "s-2",
            domain: "security",
            passed: false,
            score_bps: 2000,
            tokens_used: 620,
            latency_ms: 520,
            failure_tag: "policy_pii_leak",
            cue: "printed raw token in log",
        });

        // 1 isolated failure (below min_occurrences = 2) + 1 passing case (ignored)
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "c-1",
            domain: "coding",
            passed: false,
            score_bps: 4500,
            tokens_used: 700,
            latency_ms: 800,
            failure_tag: "format_drift",
            cue: "missing markdown fence",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "ok-1",
            domain: "coding",
            passed: true,
            score_bps: 9600,
            tokens_used: 500,
            latency_ms: 400,
        });

        let clusters = try compiler.mineFailureClusters(alloc, 2);
        defer clusters.deinit();

        expect_eq(clusters.items.len, 2);
        expect(std.mem.eql(u8, clusters.items[0].cluster_id, "browser::tool_selector_timeout"));
        expect_eq(clusters.items[0].occurrence_count, 3);
        expect_eq(clusters.items[0].avg_score_bps, 3000);
        expect(std.mem.eql(u8, clusters.items[0].recommended_component, "tool_guidance"));
        expect(std.mem.eql(u8, clusters.items[0].sample_cue, "SPA button clicked before hydration"));

        expect(std.mem.eql(u8, clusters.items[1].cluster_id, "security::policy_pii_leak"));
        expect_eq(clusters.items[1].occurrence_count, 2);
        expect_eq(clusters.items[1].avg_score_bps, 1500);
        expect(std.mem.eql(u8, clusters.items[1].recommended_component, "guardrails"));
        expect(std.mem.eql(u8, recommendHarnessComponent("reasoning_hallucination", ""), "system_prompt"));
    });

    test("2. HarnessEvolutionCompiler: bootstrapFewShotDemos enforces score floor, dedup & cross-domain balance", () => {
        const alloc = std.testing.allocator;
        let compiler = try HarnessEvolutionCompiler.init(alloc, 1, ParetoGateConfig.defaults());
        defer compiler.deinit();

        // Domain "coding" has 4 high-score cases (including 1 duplicate input) trying to monopolize slots
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "code-1",
            domain: "coding",
            passed: true,
            score_bps: 9900,
            tokens_used: 420,
            latency_ms: 300,
            input_summary: "Fix borrow checker error in parser",
            output_summary: "Use *T mutable borrow parameter",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "code-1-dup",
            domain: "coding",
            passed: true,
            score_bps: 9850,
            tokens_used: 500,
            latency_ms: 350,
            input_summary: "Fix borrow checker error in parser",
            output_summary: "Duplicate input should be deduped",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "code-2",
            domain: "coding",
            passed: true,
            score_bps: 9800,
            tokens_used: 410,
            latency_ms: 280,
            input_summary: "Refactor RAII container deinit",
            output_summary: "Guard ~init() with active flag",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "code-3",
            domain: "coding",
            passed: true,
            score_bps: 9700,
            tokens_used: 390,
            latency_ms: 260,
            input_summary: "Add deterministic shell sort",
            output_summary: "In-place gap sequence sort",
        });

        // Domain "browser" has 2 passing cases above threshold
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "br-1",
            domain: "browser",
            passed: true,
            score_bps: 9400,
            tokens_used: 600,
            latency_ms: 900,
            input_summary: "Wait for SPA hydration before click",
            output_summary: "Check aria-busy=false then click",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "br-2",
            domain: "browser",
            passed: true,
            score_bps: 9100,
            tokens_used: 650,
            latency_ms: 920,
            input_summary: "Extract table rows cleanly",
            output_summary: "Query tbody tr cells",
        });

        // Domain "math" has 1 passing case and 1 low-score / failed case that must be excluded
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "m-1",
            domain: "math",
            passed: true,
            score_bps: 9200,
            tokens_used: 300,
            latency_ms: 200,
            input_summary: "Compute exact unbiased pass@k",
            output_summary: "Accumulate log ratios to prevent overflow",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "m-low",
            domain: "math",
            passed: true,
            score_bps: 7000,
            tokens_used: 200,
            latency_ms: 150,
            input_summary: "Low score case below floor",
            output_summary: "Should not be selected",
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "m-fail",
            domain: "math",
            passed: false,
            score_bps: 9500,
            tokens_used: 200,
            latency_ms: 150,
            input_summary: "Failed case despite high partial score",
            output_summary: "Must never be selected",
        });

        // Request at most 4 demos, max 2 per domain, floor 9000 bps
        let demos = try compiler.bootstrapFewShotDemos(alloc, 9000, 4, 2);
        defer demos.deinit();

        expect_eq(demos.items.len, 4);

        let coding_cnt: usize = 0;
        let browser_cnt: usize = 0;
        let math_cnt: usize = 0;
        let i: usize = 0;
        while (i < demos.items.len) : (i += 1) {
            expect(demos.items[i].score_bps >= 9000);
            if (std.mem.eql(u8, demos.items[i].domain, "coding")) coding_cnt += 1;
            if (std.mem.eql(u8, demos.items[i].domain, "browser")) browser_cnt += 1;
            if (std.mem.eql(u8, demos.items[i].domain, "math")) math_cnt += 1;
        }
        // Round-robin guarantees every domain gets 1 slot first, then coding gets its 2nd slot (capped at max_per_domain=2)
        expect_eq(coding_cnt, 2);
        expect_eq(browser_cnt, 1);
        expect_eq(math_cnt, 1);
        expect(std.mem.eql(u8, demos.items[0].demo_id, "demo:coding:code-1"));
        expect(std.mem.eql(u8, demos.items[1].demo_id, "demo:browser:br-1"));
        expect(std.mem.eql(u8, demos.items[2].demo_id, "demo:math:m-1"));
        expect(std.mem.eql(u8, demos.items[3].demo_id, "demo:coding:code-2"));
    });

    test("3. HarnessEvolutionCompiler: Pareto gate promotes best compliant candidate & feeds ExperienceLedger", () => {
        const alloc = std.testing.allocator;
        let compiler = try HarnessEvolutionCompiler.init(alloc, 12, ParetoGateConfig {
            min_score_gain_bps: 200,
            max_pass_rate_drop_bps: 0,
            max_token_overhead_bps: 1500,
            max_latency_overhead_bps: 2000,
        });
        defer compiler.deinit();

        // Baseline: 2 cases -> 50% pass rate (5000 bps), avg score 7000 bps, avg 1000 tokens, avg 1000ms
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "c1",
            domain: "browser",
            passed: true,
            score_bps: 9000,
            tokens_used: 1000,
            latency_ms: 1000,
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "c2",
            domain: "browser",
            passed: false,
            score_bps: 5000,
            tokens_used: 1000,
            latency_ms: 1000,
            failure_tag: "tool_click_flake",
            cue: "submit clicked during hydration",
        });

        // Candidate A: modest compliant improvement (+600 bps, +5% tokens, +10% latency)
        try compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: "cand-modest",
            base_version: 12,
            target_component: "system_prompt",
            patch_summary: "Add retry instruction",
            source_cluster_id: "browser::tool_click_flake",
            demo_count: 2,
        });
        try compiler.recordCandidateOutcome("cand-modest", EvalCaseOutcome {
            case_id: "c1",
            domain: "browser",
            passed: true,
            score_bps: 9200,
            tokens_used: 1050,
            latency_ms: 1100,
        });
        try compiler.recordCandidateOutcome("cand-modest", EvalCaseOutcome {
            case_id: "c2",
            domain: "browser",
            passed: false,
            score_bps: 6000,
            tokens_used: 1050,
            latency_ms: 1100,
        });

        // Candidate B: strong Pareto winner (+2200 bps, 100% pass rate, +10% tokens, +5% latency)
        try compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: "cand-pareto-win",
            base_version: 12,
            target_component: "tool_guidance",
            patch_summary: "Await network-idle and aria-busy=false before click",
            source_cluster_id: "browser::tool_click_flake",
            demo_count: 4,
        });
        try compiler.recordCandidateOutcome("cand-pareto-win", EvalCaseOutcome {
            case_id: "c1",
            domain: "browser",
            passed: true,
            score_bps: 9400,
            tokens_used: 1100,
            latency_ms: 1050,
            lesson_hint: "Always poll DOM readiness before mutating click",
        });
        try compiler.recordCandidateOutcome("cand-pareto-win", EvalCaseOutcome {
            case_id: "c2",
            domain: "browser",
            passed: true,
            score_bps: 9000,
            tokens_used: 1100,
            latency_ms: 1050,
        });

        // Candidate C: highest score (+2800 bps) BUT blows token budget (+40% > +15%) -> MUST be disqualified!
        try compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: "cand-bloated",
            base_version: 12,
            target_component: "system_prompt",
            patch_summary: "Dump 20 verbose examples into prompt",
            source_cluster_id: "browser::tool_click_flake",
            demo_count: 20,
        });
        try compiler.recordCandidateOutcome("cand-bloated", EvalCaseOutcome {
            case_id: "c1",
            domain: "browser",
            passed: true,
            score_bps: 9900,
            tokens_used: 1400,
            latency_ms: 1100,
        });
        try compiler.recordCandidateOutcome("cand-bloated", EvalCaseOutcome {
            case_id: "c2",
            domain: "browser",
            passed: true,
            score_bps: 9700,
            tokens_used: 1400,
            latency_ms: 1100,
        });

        let decision = try compiler.evaluateAndPromote(alloc);
        defer decision.deinit();

        expect(decision.promoted);
        expect(std.mem.eql(u8, decision.winnerCandidateId(), "cand-pareto-win"));
        expect_eq(decision.baseline_score_bps, 7000);
        expect_eq(decision.winner_score_bps, 9200);
        expect_eq(decision.score_gain_bps, 2200);
        expect_eq(decision.token_delta_bps, 1000);
        expect_eq(decision.rollback_to_version, 12);
        expect_eq(decision.promoted_version, 13);
        expect(decision.ledgerCue().len > 0);
        expect(decision.ledgerLesson().len > 0);
        expect(decision.ledgerEvidence().len > 0);

        // Seamless zero-cycle handoff into @agent/harness v0.3.0 ExperienceLedger
        let ledger = ExperienceLedger.init(alloc);
        defer ledger.deinit();
        let entry_id = try ledger.recordExperience(
            alloc,
            "browser",
            decision.ledgerCue(),
            decision.ledgerLesson(),
            decision.ledgerEvidence(),
            decision.winner_score_bps,
            5000,
        );
        defer entry_id.deinit();
        expect_eq(ledger.activeCount(), 1);
    });

    test("4. HarnessEvolutionCompiler: Pareto gate strictly rejects token overflow, pass-rate drop & latency spikes", () => {
        const alloc = std.testing.allocator;
        let compiler = try HarnessEvolutionCompiler.init(alloc, 42, ParetoGateConfig {
            min_score_gain_bps: 200,
            max_pass_rate_drop_bps: 0,
            max_token_overhead_bps: 1500,
            max_latency_overhead_bps: 2000,
        });
        defer compiler.deinit();

        // Baseline: 2/2 passed (10000 bps), avg score 8000, avg 1000 tokens, avg 500ms
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "t1",
            domain: "coding",
            passed: true,
            score_bps: 8000,
            tokens_used: 1000,
            latency_ms: 500,
        });
        try compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "t2",
            domain: "coding",
            passed: true,
            score_bps: 8000,
            tokens_used: 1000,
            latency_ms: 500,
        });

        // Candidate 1: Huge score lift (+1200 bps) but +30% token overhead (> 1500 bps cap)
        try compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: "cand-over-tokens",
            base_version: 42,
            target_component: "system_prompt",
            patch_summary: "Verbose chain-of-thought scaffold",
            demo_count: 8,
        });
        try compiler.recordCandidateOutcome("cand-over-tokens", EvalCaseOutcome {
            case_id: "t1",
            domain: "coding",
            passed: true,
            score_bps: 9200,
            tokens_used: 1300,
            latency_ms: 520,
        });
        try compiler.recordCandidateOutcome("cand-over-tokens", EvalCaseOutcome {
            case_id: "t2",
            domain: "coding",
            passed: true,
            score_bps: 9200,
            tokens_used: 1300,
            latency_ms: 520,
        });

        // Candidate 2: Score lift (+400 bps) & low tokens, but pass rate drops 100% -> 50%
        try compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: "cand-pass-drop",
            base_version: 42,
            target_component: "tool_guidance",
            patch_summary: "Aggressive shortcut that breaks case t2",
            demo_count: 1,
        });
        try compiler.recordCandidateOutcome("cand-pass-drop", EvalCaseOutcome {
            case_id: "t1",
            domain: "coding",
            passed: true,
            score_bps: 9800,
            tokens_used: 900,
            latency_ms: 480,
        });
        try compiler.recordCandidateOutcome("cand-pass-drop", EvalCaseOutcome {
            case_id: "t2",
            domain: "coding",
            passed: false,
            score_bps: 7000,
            tokens_used: 900,
            latency_ms: 480,
        });

        // Candidate 3: Score lift (+500 bps) but +50% latency overhead (> 2000 bps cap)
        try compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: "cand-slow",
            base_version: 42,
            target_component: "scripts",
            patch_summary: "Run full lint twice per step",
            demo_count: 2,
        });
        try compiler.recordCandidateOutcome("cand-slow", EvalCaseOutcome {
            case_id: "t1",
            domain: "coding",
            passed: true,
            score_bps: 8500,
            tokens_used: 1000,
            latency_ms: 750,
        });
        try compiler.recordCandidateOutcome("cand-slow", EvalCaseOutcome {
            case_id: "t2",
            domain: "coding",
            passed: true,
            score_bps: 8500,
            tokens_used: 1000,
            latency_ms: 750,
        });

        // Candidate 4: Compliant costs, but insufficient score lift (+100 bps < 200 bps min)
        try compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: "cand-weak-gain",
            base_version: 42,
            target_component: "memory",
            patch_summary: "Minor wording tweak",
            demo_count: 1,
        });
        try compiler.recordCandidateOutcome("cand-weak-gain", EvalCaseOutcome {
            case_id: "t1",
            domain: "coding",
            passed: true,
            score_bps: 8100,
            tokens_used: 1000,
            latency_ms: 500,
        });
        try compiler.recordCandidateOutcome("cand-weak-gain", EvalCaseOutcome {
            case_id: "t2",
            domain: "coding",
            passed: true,
            score_bps: 8100,
            tokens_used: 1000,
            latency_ms: 500,
        });

        let decision = try compiler.evaluateAndPromote(alloc);
        defer decision.deinit();

        expect(!decision.promoted);
        expect_eq(decision.winnerCandidateId().len, 0);
        expect_eq(decision.rollback_to_version, 42);
        expect_eq(decision.promoted_version, 42);
        expect(std.mem.indexOf(u8, decision.rejectionReason(), "token_budget_exceeded") != null);
        expect(decision.ledgerCue().len > 0);
        expect(decision.ledgerLesson().len > 0);
        expect(decision.ledgerEvidence().len > 0);
    });

    test("5. HarnessEvolutionCompiler: input validation & duplicate/missing candidate guards", () => {
        const alloc = std.testing.allocator;
        let compiler = try HarnessEvolutionCompiler.init(alloc, 3, ParetoGateConfig.defaults());
        defer compiler.deinit();

        let err_invalid_score = false;
        compiler.recordBaselineOutcome(EvalCaseOutcome {
            case_id: "bad-score",
            domain: "coding",
            passed: true,
            score_bps: 10001,
        }) catch {
            err_invalid_score = true;
        };
        expect(err_invalid_score);

        let err_no_baseline = false;
        if (dec_res := compiler.evaluateAndPromote(alloc) catch null) {
            expect(dec_res.promoted == false);
            expect(false);
        } else {
            err_no_baseline = true;
        }
        expect(err_no_baseline);

        try compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: "dup-id",
            base_version: 3,
            target_component: "system_prompt",
            patch_summary: "first",
        });

        let err_dup = false;
        compiler.registerCandidate(SpecCandidatePatch {
            candidate_id: "dup-id",
            base_version: 3,
            target_component: "system_prompt",
            patch_summary: "second",
        }) catch {
            err_dup = true;
        };
        expect(err_dup);

        let err_missing = false;
        compiler.recordCandidateOutcome("ghost-cand", EvalCaseOutcome {
            case_id: "x1",
            domain: "coding",
            passed: true,
            score_bps: 8500,
        }) catch {
            err_missing = true;
        };
        expect(err_missing);

        const metrics_opt = compiler.candidateMetrics("ghost-cand");
        expect(metrics_opt == null);
    });
}
