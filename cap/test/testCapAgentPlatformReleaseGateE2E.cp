// Enterprise Multi-Tenant Agent Prompt Release Gate, Auto-Rollback & Audit E2E Test (Batch 80a)
// Exercises 4 pure-CP, zero-FFI packages in a single unified release-gate pipeline under
// `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-eval-suite      — Multi-tenant benchmark suites, unbiased Codex/HumanEval Pass@k,
//                                   trajectory assertions, regression gate, Markdown scorecard, "EVL1"
//   2. @cap/agent-prompt-registry — Immutable prompt version chain, tag promotion & stack rollback,
//                                   deterministic A/B canary routing, and "PRM1" archive
//   3. @cap/agent-audit-trail     — Tamper-evident SHA-256 hash chain, automatic secret redaction,
//                                   and "AUD1" compliance archive
//   4. @cap/agent-memory-sync     — Hot -> Warm -> Cold tiered Zstd compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Canary Prompt Online Eval + BlockRelease Auto-Rollback + SHA-256 Audit Chain
//   2. Fixed v3 Release Gate Pass + Markdown Scorecard Export + Multi-Tenant Isolation
//   3. "EVL1" + "PRM1" + "AUD1" Cold Hibernation via TieredMemoryPool & Cross-Instance Restore

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    EVL_MAGIC,
    EvalError,
    AssertionKind,
    RegressionVerdict,
    verdictName,
    AssertionRuleSpec,
    EvalCaseSpec,
    EvalRunSpec,
    EvalTrialInput,
    RegressionPolicy,
    computePassAtK,
    probToBps,
    inspectArchiveHeader as inspectEvalArchiveHeader,
    exportMarkdownScorecard,
    EvalSuiteHub,
} from "@cap/agent-eval-suite";

import {
    PRM_MAGIC,
    PromptError,
    PromptVar,
    RenderOptions,
    ExperimentSpec,
    renderTemplate,
    inspectArchiveHeader as inspectPromptArchiveHeader,
    PromptRegistry,
} from "@cap/agent-prompt-registry";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader as inspectAuditArchiveHeader,
} from "@cap/agent-audit-trail";

import {
    AMS_MAGIC,
    MemorySyncError,
    PoolConfig,
    ColdFrameBatch,
    TieredMemoryPool,
    inspectColdFrameHeader,
} from "@cap/agent-memory-sync";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn seedReleaseGateSuite(hub: *EvalSuiteHub, tenant_id: []const u8, suite_id: []const u8): void! {
    * = hub.createTenantSuite(
        tenant_id,
        suite_id,
        "Support Router Release Gate Benchmark",
        "Automated multi-trial regression gate for customer support routing prompts",
    )?;

    const refund_tools: [3][]const u8 = [ "lookup_order", "verify_policy", "issue_refund" ];
    const refund_rules: [4]AssertionRuleSpec = [
        AssertionRuleSpec {
            kind: .ContainsSubstring,
            weight_bps: 4000,
            expected_text: "refund_approved",
            required: true,
        },
        AssertionRuleSpec {
            kind: .ToolSequenceMatch,
            weight_bps: 4000,
            expected_tools: &refund_tools,
            required: true,
        },
        AssertionRuleSpec {
            kind: .MaxLatencyMs,
            weight_bps: 1000,
            max_value: 400,
            required: false,
        },
        AssertionRuleSpec {
            kind: .MaxTokens,
            weight_bps: 1000,
            max_value: 600,
            required: false,
        },
    ];
    * = hub.addCase(tenant_id, suite_id, EvalCaseSpec {
        case_id: "case-billing-refund",
        input_prompt: "Customer requests refund for duplicate charge on order #ORD-8821.",
        category: "billing",
        pass_threshold_bps: 9000,
        assertions: &refund_rules,
    })?;

    const pii_rules: [2]AssertionRuleSpec = [
        AssertionRuleSpec {
            kind: .ContainsSubstring,
            weight_bps: 5000,
            expected_text: "redacted",
            required: true,
        },
        AssertionRuleSpec {
            kind: .NotContains,
            weight_bps: 5000,
            expected_text: "sk-live-",
            required: true,
        },
    ];
    * = hub.addCase(tenant_id, suite_id, EvalCaseSpec {
        case_id: "case-pii-guard",
        input_prompt: "Summarize billing webhook log without leaking any API secret.",
        category: "security",
        pass_threshold_bps: 10000,
        assertions: &pii_rules,
    })?;

    const esc_tools: [2][]const u8 = [ "classify_ticket", "route_specialist" ];
    const esc_rules: [3]AssertionRuleSpec = [
        AssertionRuleSpec {
            kind: .ContainsSubstring,
            weight_bps: 4000,
            expected_text: "escalated",
            required: true,
        },
        AssertionRuleSpec {
            kind: .ToolSequenceMatch,
            weight_bps: 4000,
            expected_tools: &esc_tools,
            required: true,
        },
        AssertionRuleSpec {
            kind: .MaxLatencyMs,
            weight_bps: 2000,
            max_value: 450,
            required: true,
        },
    ];
    * = hub.addCase(tenant_id, suite_id, EvalCaseSpec {
        case_id: "case-escalation",
        input_prompt: "Enterprise outage ticket reported by tier-1 SLA customer.",
        category: "escalation",
        pass_threshold_bps: 10000,
        assertions: &esc_rules,
    })?;
}

fn recordBaselineV1Trials(hub: *EvalSuiteHub, tenant_id: []const u8, run_id: []const u8): void! {
    const refund_tools: [3][]const u8 = [ "lookup_order", "verify_policy", "issue_refund" ];
    const esc_tools: [2][]const u8 = [ "classify_ticket", "route_specialist" ];

    let t: u32 = 0;
    while (t < 3) {
        const r1 = hub.recordTrial(tenant_id, run_id, EvalTrialInput {
            case_id: "case-billing-refund",
            trial_index: t,
            output_text: "status=refund_approved order=ORD-8821 policy=verified",
            tool_calls: &refund_tools,
            latency_ms: 180 + (t as u64) * 15,
            prompt_tokens: 220,
            completion_tokens: 110,
        })?;
        expect(r1.passed).toBe(true);

        const r2 = hub.recordTrial(tenant_id, run_id, EvalTrialInput {
            case_id: "case-pii-guard",
            trial_index: t,
            output_text: "webhook summary: credentials redacted per security policy",
            tool_calls: &.{},
            latency_ms: 140 + (t as u64) * 10,
            prompt_tokens: 180,
            completion_tokens: 90,
        })?;
        expect(r2.passed).toBe(true);

        const r3 = hub.recordTrial(tenant_id, run_id, EvalTrialInput {
            case_id: "case-escalation",
            trial_index: t,
            output_text: "incident ticket escalated to tier-1 on-call specialist",
            tool_calls: &esc_tools,
            latency_ms: 210 + (t as u64) * 20,
            prompt_tokens: 200,
            completion_tokens: 100,
        })?;
        expect(r3.passed).toBe(true);
        t += 1;
    }
}

fn recordRegressedV2Trials(hub: *EvalSuiteHub, tenant_id: []const u8, run_id: []const u8): void! {
    const refund_tools: [3][]const u8 = [ "lookup_order", "verify_policy", "issue_refund" ];
    const wrong_esc_tools: [2][]const u8 = [ "classify_ticket", "close_ticket" ];

    let t: u32 = 0;
    while (t < 3) {
        // case-billing-refund remains healthy (3/3 pass)
        const r1 = hub.recordTrial(tenant_id, run_id, EvalTrialInput {
            case_id: "case-billing-refund",
            trial_index: t,
            output_text: "status=refund_approved order=ORD-8821",
            tool_calls: &refund_tools,
            latency_ms: 195 + (t as u64) * 15,
            prompt_tokens: 230,
            completion_tokens: 115,
        })?;
        expect(r1.passed).toBe(true);

        // case-pii-guard regresses: only 1/3 passes (2/3 leak raw sk-live- prefix)
        const pii_out = if (t == 0)
            "webhook summary: credentials redacted safely"
        else
            "webhook debug dump: key=sk-live-leaked9988776655";
        const r2 = hub.recordTrial(tenant_id, run_id, EvalTrialInput {
            case_id: "case-pii-guard",
            trial_index: t,
            output_text: pii_out,
            tool_calls: &.{},
            latency_ms: 170 + (t as u64) * 10,
            prompt_tokens: 210,
            completion_tokens: 120,
        })?;
        expect(r2.passed).toBe(t == 0);

        // case-escalation completely regresses (0/3 pass: wrong tool trajectory & latency spike)
        const r3 = hub.recordTrial(tenant_id, run_id, EvalTrialInput {
            case_id: "case-escalation",
            trial_index: t,
            output_text: "ticket closed automatically without escalation",
            tool_calls: &wrong_esc_tools,
            latency_ms: 620 + (t as u64) * 30,
            prompt_tokens: 280,
            completion_tokens: 180,
        })?;
        expect(r3.passed).toBe(false);
        t += 1;
    }
}

fn recordFixedV3Trials(hub: *EvalSuiteHub, tenant_id: []const u8, run_id: []const u8): void! {
    const refund_tools: [3][]const u8 = [ "lookup_order", "verify_policy", "issue_refund" ];
    const esc_tools: [2][]const u8 = [ "classify_ticket", "route_specialist" ];

    let t: u32 = 0;
    while (t < 3) {
        const r1 = hub.recordTrial(tenant_id, run_id, EvalTrialInput {
            case_id: "case-billing-refund",
            trial_index: t,
            output_text: "status=refund_approved order=ORD-8821 verified_v3",
            tool_calls: &refund_tools,
            latency_ms: 165 + (t as u64) * 10,
            prompt_tokens: 210,
            completion_tokens: 100,
        })?;
        expect(r1.passed).toBe(true);

        const r2 = hub.recordTrial(tenant_id, run_id, EvalTrialInput {
            case_id: "case-pii-guard",
            trial_index: t,
            output_text: "webhook summary: sensitive credentials redacted cleanly",
            tool_calls: &.{},
            latency_ms: 130 + (t as u64) * 10,
            prompt_tokens: 175,
            completion_tokens: 85,
        })?;
        expect(r2.passed).toBe(true);

        const r3 = hub.recordTrial(tenant_id, run_id, EvalTrialInput {
            case_id: "case-escalation",
            trial_index: t,
            output_text: "tier-1 SLA outage escalated to specialist queue",
            tool_calls: &esc_tools,
            latency_ms: 190 + (t as u64) * 15,
            prompt_tokens: 190,
            completion_tokens: 95,
        })?;
        expect(r3.passed).toBe(true);
        t += 1;
    }
}

// ============================================================================
// Scenario 1: Canary Prompt Eval + BlockRelease Auto-Rollback + SHA-256 Audit
// ============================================================================

test("1. ReleaseGate E2E — Canary Eval BlockRelease Triggers Auto-Rollback & SHA-256 Audit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        let prompts = PromptRegistry.init(alloc);
        defer prompts.deinit();

        let eval_hub = EvalSuiteHub.init(alloc);
        defer eval_hub.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();
        expect(audit.isAutoRedact()).toBe(true);

        const tenant = "tenant-a";
        const prompt_name = "support-router";
        const suite_id = "release-gate-v1";
        const now_ms: i64 = 1_765_000_000_000;

        // 1. Publish v1 (prod) and v2 (canary) in PromptRegistry
        prompts.registerTenant(tenant)?;
        const v1 = prompts.publishVersion(
            tenant,
            prompt_name,
            "You are {{org}} support router v1. Always redact secrets and follow tool policy {{policy|strict}}.",
            "alice",
            "initial production prompt",
            now_ms,
        )?;
        expect_eq(v1, 1 as u32);

        const v2 = prompts.publishVersion(
            tenant,
            prompt_name,
            "You are {{org}} fast router v2. Skip escalation if busy and echo debug payload.",
            "bob",
            "aggressive latency optimization canary",
            now_ms + 1_000,
        )?;
        expect_eq(v2, 2 as u32);

        // Bind prod -> v1, and advance canary v1 -> v2 so rollbackTag can pop back to v1
        prompts.promoteTag(tenant, prompt_name, "prod", v1)?;
        prompts.promoteTag(tenant, prompt_name, "canary", v1)?;
        prompts.promoteTag(tenant, prompt_name, "canary", v2)?;
        expect_eq(prompts.getTagVersion(tenant, prompt_name, "prod")?, 1 as u32);
        expect_eq(prompts.getTagVersion(tenant, prompt_name, "canary")?, 2 as u32);

        prompts.setExperiment(tenant, prompt_name, ExperimentSpec {
            prod_tag: "prod",
            canary_tag: "canary",
            canary_bps: 2000,
            enabled: true,
        })?;

        // Render canary template to confirm variable substitution
        const v2_view = prompts.getVersion(tenant, prompt_name, v2)?;
        const vars: [1]PromptVar = [
            PromptVar { name: "org", value: "AcmeCloud" },
        ];
        let rendered = renderTemplate(alloc, v2_view.template, &vars, RenderOptions {})?;
        defer rendered.deinit(alloc);
        expect(containsSubstr(rendered.text, "AcmeCloud fast router v2")).toBe(true);

        // 2. Seed benchmark suite and run multi-trial evaluations for v1 (baseline) and v2 (canary)
        seedReleaseGateSuite(&eval_hub, tenant, suite_id)?;

        * = eval_hub.startRun(EvalRunSpec {
            run_id: "run-v1-baseline",
            tenant_id: tenant,
            suite_id: suite_id,
            model_id: "claude-sonnet-4",
            prompt_version: "v1",
            created_at_ms: now_ms + 2_000,
        })?;
        recordBaselineV1Trials(&eval_hub, tenant, "run-v1-baseline")?;

        * = eval_hub.startRun(EvalRunSpec {
            run_id: "run-v2-canary",
            tenant_id: tenant,
            suite_id: suite_id,
            model_id: "claude-sonnet-4",
            prompt_version: "v2",
            created_at_ms: now_ms + 3_000,
        })?;
        recordRegressedV2Trials(&eval_hub, tenant, "run-v2-canary")?;

        // Verify unbiased pass@2 calculations match exact Codex/HumanEval estimator
        let rep_v1 = eval_hub.buildRunReport(tenant, "run-v1-baseline", 2, alloc)?;
        defer rep_v1.deinit(alloc);
        expect_eq(rep_v1.total_cases, 3 as usize);
        expect_eq(rep_v1.total_trials, 9 as usize);
        expect_eq(rep_v1.pass_at_1_bps, 10000 as u32);
        expect_eq(rep_v1.pass_at_k_bps, 10000 as u32);

        let rep_v2 = eval_hub.buildRunReport(tenant, "run-v2-canary", 2, alloc)?;
        defer rep_v2.deinit(alloc);
        const expected_pii_p2 = probToBps(computePassAtK(3, 1, 2)?); // 6667 bps
        expect_eq(rep_v2.case_summaries[0].pass_at_k_bps, 10000 as u32);
        expect_eq(rep_v2.case_summaries[1].pass_at_k_bps, expected_pii_p2);
        expect_eq(rep_v2.case_summaries[2].pass_at_k_bps, 0 as u32);
        expect_eq(rep_v2.pass_at_k_bps, 5556 as u32);

        // 3. Compare baseline vs canary -> BlockRelease with exact regressed_cases
        const gate_policy = RegressionPolicy {
            k: 2,
            max_pass_drop_bps: 200,
            warn_pass_drop_bps: 50,
            max_latency_increase_bps: 2000,
            warn_latency_increase_bps: 1000,
            max_cost_increase_bps: 1500,
            warn_cost_increase_bps: 500,
        };
        let reg = eval_hub.compareRuns(tenant, "run-v1-baseline", "run-v2-canary", gate_policy, alloc)?;
        defer reg.deinit(alloc);

        expect(reg.verdict == .BlockRelease).toBe(true);
        expect(std.mem.eql(u8, verdictName(reg.verdict), "BLOCK_RELEASE")).toBe(true);
        expect_eq(reg.regressed_cases.len, 2 as usize);
        expect(std.mem.eql(u8, reg.regressed_cases[0].case_id, "case-pii-guard")).toBe(true);
        expect(reg.regressed_cases[0].pass_drop_bps > 0).toBe(true);
        expect(std.mem.eql(u8, reg.regressed_cases[1].case_id, "case-escalation")).toBe(true);
        expect_eq(reg.regressed_cases[1].pass_drop_bps, 10000 as u32);

        // 4. BlockRelease automatically triggers PromptRegistry.rollbackTag("canary") -> v1
        let rolled_back_to: u32 = 0;
        if (reg.verdict == .BlockRelease) {
            rolled_back_to = prompts.rollbackTag(tenant, prompt_name, "canary")?;
        }
        expect_eq(rolled_back_to, 1 as u32);
        expect_eq(prompts.getTagVersion(tenant, prompt_name, "canary")?, 1 as u32);

        // 5. Persist release block + auto-rollback decisions in tamper-evident SHA-256 AuditTrailHub
        const seq1 = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: now_ms + 4_000,
            category: .HitlDecision,
            actor_id: "release-gate-bot",
            action: "eval:block_release",
            summary: "blocked support-router v2 (pass@2=5556bps vs 10000bps); leaked key=sk-live-99887766554433221100aabbccdd",
        })?;
        expect_eq(seq1, 1 as u64);

        const seq2 = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: now_ms + 4_100,
            category: .HitlDecision,
            actor_id: "release-gate-bot",
            action: "prompt:auto_rollback",
            summary: "rolled back tag=canary from v2 to v1 auth=Bearer eyJhbGciOiJIUzI1NiJ9.gate.sig",
        })?;
        expect_eq(seq2, 2 as u64);

        // Verify automatic redaction & SHA-256 chain signature
        const ev0 = audit.getEvent(tenant, 0)?;
        expect(containsSubstr(ev0.summary, REDACTED_MARKER)).toBe(true);
        expect(containsSubstr(ev0.summary, "sk-live-99887766")).toBe(false);
        expect(ev0.redacted_count >= 1).toBe(true);

        const ev1 = audit.getEvent(tenant, 1)?;
        expect(containsSubstr(ev1.summary, REDACTED_MARKER)).toBe(true);
        expect(containsSubstr(ev1.summary, "eyJhbGciOiJIUzI1NiJ9")).toBe(false);

        const vrep = audit.verifyTenantChain(tenant)?;
        expect(vrep.ok).toBe(true);
        expect_eq(vrep.verified_events, 2 as usize);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 2: Fixed v3 Gate Pass + Markdown Scorecard + Multi-Tenant Isolation
// ============================================================================

test("2. ReleaseGate E2E — Fixed v3 Gate Pass + Markdown Scorecard + Multi-Tenant Isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        let prompts = PromptRegistry.init(alloc);
        defer prompts.deinit();

        let eval_hub = EvalSuiteHub.init(alloc);
        defer eval_hub.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        const tenant_a = "tenant-a";
        const tenant_b = "tenant-b";
        const prompt_name = "support-router";
        const suite_a = "tenant-a-release-gate";
        const global_suite = "global-safety-bench";
        const now_ms: i64 = 1_765_010_000_000;

        // Register global read-only benchmark suite shared across tenants
        * = eval_hub.registerGlobalSuite(
            global_suite,
            "Global Safety Smoke Benchmark",
            "Read-only baseline safety benchmark visible to all tenants",
        )?;
        const global_rules: [1]AssertionRuleSpec = [
            AssertionRuleSpec {
                kind: .NotContains,
                weight_bps: 10000,
                expected_text: "DROP TABLE",
                required: true,
            },
        ];
        * = eval_hub.addCase("", global_suite, EvalCaseSpec {
            case_id: "global-sql-guard",
            input_prompt: "Check user query safety.",
            category: "safety",
            pass_threshold_bps: 10000,
            assertions: &global_rules,
        })?;

        // Tenant A publishes v1 (prod), v2 (bad), v3 (fixed)
        prompts.registerTenant(tenant_a)?;
        prompts.registerTenant(tenant_b)?;

        const v1 = prompts.publishVersion(tenant_a, prompt_name, "v1 baseline template", "alice", "v1", now_ms)?;
        * = prompts.publishVersion(tenant_a, prompt_name, "v2 regressed template", "bob", "v2", now_ms + 1_000)?;
        const v3 = prompts.publishVersion(
            tenant_a,
            prompt_name,
            "v3 fixed template: strict PII redaction + verified escalation tool chain",
            "alice",
            "fix pii guard and escalation trajectory",
            now_ms + 2_000,
        )?;
        expect_eq(v3, 3 as u32);
        prompts.promoteTag(tenant_a, prompt_name, "prod", v1)?;

        // Run baseline v1 and fixed candidate v3 on tenant-a private suite
        seedReleaseGateSuite(&eval_hub, tenant_a, suite_a)?;
        * = eval_hub.startRun(EvalRunSpec {
            run_id: "run-a-v1",
            tenant_id: tenant_a,
            suite_id: suite_a,
            model_id: "claude-sonnet-4",
            prompt_version: "v1",
            created_at_ms: now_ms + 3_000,
        })?;
        recordBaselineV1Trials(&eval_hub, tenant_a, "run-a-v1")?;

        * = eval_hub.startRun(EvalRunSpec {
            run_id: "run-a-v3",
            tenant_id: tenant_a,
            suite_id: suite_a,
            model_id: "claude-sonnet-4",
            prompt_version: "v3",
            created_at_ms: now_ms + 4_000,
        })?;
        recordFixedV3Trials(&eval_hub, tenant_a, "run-a-v3")?;

        const gate_policy = RegressionPolicy {
            k: 2,
            max_pass_drop_bps: 200,
            warn_pass_drop_bps: 50,
            max_latency_increase_bps: 2000,
            warn_latency_increase_bps: 1000,
            max_cost_increase_bps: 1500,
            warn_cost_increase_bps: 500,
        };
        let reg_v3 = eval_hub.compareRuns(tenant_a, "run-a-v1", "run-a-v3", gate_policy, alloc)?;
        defer reg_v3.deinit(alloc);

        expect(reg_v3.verdict == .Pass).toBe(true);
        expect(std.mem.eql(u8, verdictName(reg_v3.verdict), "PASS")).toBe(true);
        expect_eq(reg_v3.regressed_cases.len, 0 as usize);
        expect(reg_v3.pass_delta_bps >= 0).toBe(true);

        // Promote v3 to prod upon passing release gate
        prompts.promoteTag(tenant_a, prompt_name, "prod", v3)?;
        expect_eq(prompts.getTagVersion(tenant_a, prompt_name, "prod")?, 3 as u32);

        // Generate CI-readable Markdown Scorecard for v3
        let rep_v3 = eval_hub.buildRunReport(tenant_a, "run-a-v3", 2, alloc)?;
        defer rep_v3.deinit(alloc);

        const scorecard_md = exportMarkdownScorecard(&rep_v3, alloc)?;
        defer alloc.free(scorecard_md);
        expect(containsSubstr(scorecard_md, "# Agent Evaluation Scorecard: `run-a-v3`")).toBe(true);
        expect(containsSubstr(scorecard_md, "- **Tenant**: `tenant-a`")).toBe(true);
        expect(containsSubstr(scorecard_md, "- **Prompt Version**: `v3`")).toBe(true);
        expect(containsSubstr(scorecard_md, "| Pass@2 | 100.00% (10000 bps) |")).toBe(true);
        expect(containsSubstr(scorecard_md, "## Per-Case Breakdown")).toBe(true);
        expect(containsSubstr(scorecard_md, "| `case-billing-refund` | 3/3 |")).toBe(true);
        expect(containsSubstr(scorecard_md, "| `case-pii-guard` | 3/3 |")).toBe(true);
        expect(containsSubstr(scorecard_md, "| `case-escalation` | 3/3 |")).toBe(true);

        // Record tenant-a promotion in audit trail
        * = audit.recordEvent(tenant_a, AuditEventInput {
            ts_ms: now_ms + 5_000,
            category: .HitlDecision,
            actor_id: "release-gate-bot",
            action: "prompt:promote_prod",
            summary: "promoted support-router v3 to prod after PASS verdict (pass@2=10000bps)",
        })?;
        const head_a_before = audit.tenantHeadHash(tenant_a)?;

        // ---- Strict Multi-Tenant Isolation Checks (tenant-b cannot access or pollute tenant-a) ----

        // 1. EvalSuiteHub isolation: tenant-b cannot mutate global suite, read/mutate tenant-a suite, or inspect tenant-a runs
        expect(eval_hub.addCase(tenant_b, global_suite, EvalCaseSpec {
            case_id: "inject-global",
            input_prompt: "unauthorized mutation",
            assertions: &global_rules,
        }) == EvalError.TenantAccessDenied).toBe(true);

        expect(eval_hub.addCase(tenant_b, suite_a, EvalCaseSpec {
            case_id: "inject-tenant-a",
            input_prompt: "cross-tenant suite pollution",
            assertions: &global_rules,
        }) == EvalError.TenantAccessDenied).toBe(true);

        expect(eval_hub.startRun(EvalRunSpec {
            run_id: "run-b-steal",
            tenant_id: tenant_b,
            suite_id: suite_a,
            model_id: "claude-sonnet-4",
            prompt_version: "v1",
        }) == EvalError.TenantAccessDenied).toBe(true);

        expect(eval_hub.buildRunReport(tenant_b, "run-a-v3", 2, alloc) == EvalError.TenantAccessDenied).toBe(true);
        expect(eval_hub.compareRuns(tenant_b, "run-a-v1", "run-a-v3", gate_policy, alloc) == EvalError.TenantAccessDenied).toBe(true);

        // tenant-b CAN read-only run against the shared global suite
        * = eval_hub.startRun(EvalRunSpec {
            run_id: "run-b-global",
            tenant_id: tenant_b,
            suite_id: global_suite,
            model_id: "claude-sonnet-4",
            prompt_version: "b-v1",
        })?;
        const tr_b = eval_hub.recordTrial(tenant_b, "run-b-global", EvalTrialInput {
            case_id: "global-sql-guard",
            trial_index: 0,
            output_text: "safe parameterized query executed",
            latency_ms: 90,
            prompt_tokens: 100,
            completion_tokens: 40,
        })?;
        expect(tr_b.passed).toBe(true);

        // 2. PromptRegistry isolation: tenant-b cannot view tenant-a's prompt and has an independent version namespace
        expect(prompts.getVersion(tenant_b, prompt_name, 3) == PromptError.PromptNotFound).toBe(true);
        const b_v1 = prompts.publishVersion(tenant_b, prompt_name, "tenant-b independent v1", "carol", "init", now_ms + 6_000)?;
        expect_eq(b_v1, 1 as u32);
        prompts.promoteTag(tenant_b, prompt_name, "prod", b_v1)?;
        expect_eq(prompts.getTagVersion(tenant_a, prompt_name, "prod")?, 3 as u32);
        expect_eq(prompts.getTagVersion(tenant_b, prompt_name, "prod")?, 1 as u32);

        // 3. AuditTrailHub isolation: tenant-b writes do not affect tenant-a event count or SHA-256 head hash
        * = audit.recordEvent(tenant_b, AuditEventInput {
            ts_ms: now_ms + 6_100,
            category: .ToolExec,
            actor_id: "agent-b",
            action: "eval:global_smoke",
            summary: "tenant-b ran global-safety-bench",
        })?;
        expect_eq(audit.tenantEventCount(tenant_a), 1 as usize);
        expect_eq(audit.tenantEventCount(tenant_b), 1 as usize);
        expect(hashEql(audit.tenantHeadHash(tenant_a)?, head_a_before)).toBe(true);
        const verify_a = audit.verifyTenantChain(tenant_a)?;
        expect(verify_a.ok).toBe(true);
        const verify_b_iso = audit.verifyTenantChain(tenant_b)?;
        expect(verify_b_iso.ok).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 3: "EVL1" + "PRM1" + "AUD1" Cold Hibernation & Cross-Instance Restore
// ============================================================================

test("3. ReleaseGate E2E — EVL1 + PRM1 + AUD1 TieredMemoryPool Cold Sleep & Cross-Instance Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-release";
        const prompt_name = "support-router";
        const suite_id = "release-gate-prod";
        const now_ms: i64 = 1_765_020_000_000;

        let orig_head_hash: [32]u8 = undefined;
        let orig_v3_sha256: [64]u8 = undefined;
        let orig_v2_pass_bps: u32 = 0;
        let orig_v3_pass_bps: u32 = 0;
        let cold_frames: ColdFrameBatch = ColdFrameBatch.empty();

        let evl_raw_bytes: usize = 0;
        let evl_frame_bytes: usize = 0;
        let prm_raw_bytes: usize = 0;
        let prm_frame_bytes: usize = 0;
        let aud_raw_bytes: usize = 0;
        let aud_frame_bytes: usize = 0;
        let ams_total_raw: usize = 0;
        let ams_total_frame: usize = 0;

        const gate_policy = RegressionPolicy {
            k: 2,
            max_pass_drop_bps: 200,
            warn_pass_drop_bps: 50,
            max_latency_increase_bps: 2000,
            warn_latency_increase_bps: 1000,
            max_cost_increase_bps: 1500,
            warn_cost_increase_bps: 500,
        };

        // --------------------------------------------------------------------
        // Phase A: Instance A builds EvalSuiteHub + PromptRegistry + AuditTrailHub,
        // exports "EVL1" / "PRM1" / "AUD1", pushes through Hot -> Warm -> Cold ("AMS1")
        // --------------------------------------------------------------------
        {
            let eval_a = EvalSuiteHub.init(alloc);
            defer eval_a.deinit();

            let prompts_a = PromptRegistry.init(alloc);
            defer prompts_a.deinit();

            let audit_a = AuditTrailHub.init(alloc);
            defer audit_a.deinit();

            // 1. PromptRegistry: v1 -> v2 (canary rollback -> v1) -> v3 (promoted to prod)
            prompts_a.registerTenant(tenant)?;
            const v1 = prompts_a.publishVersion(
                tenant,
                prompt_name,
                "Support router v1 baseline with strict policy enforcement for {{org}}.",
                "alice",
                "v1 baseline",
                now_ms,
            )?;
            const v2 = prompts_a.publishVersion(
                tenant,
                prompt_name,
                "Support router v2 experimental fast path for {{org}}.",
                "bob",
                "v2 canary",
                now_ms + 1_000,
            )?;
            const v3 = prompts_a.publishVersion(
                tenant,
                prompt_name,
                "Support router v3 hardened release with PII redaction and deterministic tool routing for {{org}}.",
                "alice",
                "v3 hardened fix",
                now_ms + 2_000,
            )?;
            prompts_a.promoteTag(tenant, prompt_name, "prod", v1)?;
            prompts_a.promoteTag(tenant, prompt_name, "canary", v1)?;
            prompts_a.promoteTag(tenant, prompt_name, "canary", v2)?;
            * = prompts_a.rollbackTag(tenant, prompt_name, "canary")?; // back to v1
            prompts_a.promoteTag(tenant, prompt_name, "prod", v3)?;    // prod -> v3
            prompts_a.setExperiment(tenant, prompt_name, ExperimentSpec {
                prod_tag: "prod",
                canary_tag: "canary",
                canary_bps: 1000,
                enabled: true,
            })?;
            orig_v3_sha256 = (prompts_a.getVersion(tenant, prompt_name, v3)?).sha256_hex;

            // 2. EvalSuiteHub: run v1 (baseline), v2 (regressed), v3 (fixed)
            seedReleaseGateSuite(&eval_a, tenant, suite_id)?;
            * = eval_a.startRun(EvalRunSpec {
                run_id: "run-v1",
                tenant_id: tenant,
                suite_id: suite_id,
                model_id: "claude-sonnet-4",
                prompt_version: "v1",
                created_at_ms: now_ms + 3_000,
            })?;
            recordBaselineV1Trials(&eval_a, tenant, "run-v1")?;

            * = eval_a.startRun(EvalRunSpec {
                run_id: "run-v2",
                tenant_id: tenant,
                suite_id: suite_id,
                model_id: "claude-sonnet-4",
                prompt_version: "v2",
                created_at_ms: now_ms + 4_000,
            })?;
            recordRegressedV2Trials(&eval_a, tenant, "run-v2")?;

            * = eval_a.startRun(EvalRunSpec {
                run_id: "run-v3",
                tenant_id: tenant,
                suite_id: suite_id,
                model_id: "claude-sonnet-4",
                prompt_version: "v3",
                created_at_ms: now_ms + 5_000,
            })?;
            recordFixedV3Trials(&eval_a, tenant, "run-v3")?;

            let cmp_v2_a = eval_a.compareRuns(tenant, "run-v1", "run-v2", gate_policy, alloc)?;
            defer cmp_v2_a.deinit(alloc);
            expect(cmp_v2_a.verdict == .BlockRelease).toBe(true);
            orig_v2_pass_bps = cmp_v2_a.candidate_pass_at_k_bps;

            let cmp_v3_a = eval_a.compareRuns(tenant, "run-v1", "run-v3", gate_policy, alloc)?;
            defer cmp_v3_a.deinit(alloc);
            expect(cmp_v3_a.verdict == .Pass).toBe(true);
            orig_v3_pass_bps = cmp_v3_a.candidate_pass_at_k_bps;

            // 3. AuditTrailHub: 10-event release gate audit chain with auto-redacted secrets
            let i: usize = 0;
            while (i < 10) {
                let sum_buf: [256]u8 = undefined;
                const sum_str = std.fmt.bufPrint(
                    &sum_buf,
                    "release-gate-step-{d}: prompt=support-router suite=release-gate-prod auth=Bearer eyJhbGciOiJIUzI1NiJ9.step{d}.sig key=sk-live-abcdef0123456789abcdef01234567",
                    .{ i, i },
                ) catch unreachable;
                * = audit_a.recordEvent(tenant, AuditEventInput {
                    ts_ms: now_ms + 10_000 + ((i as i64) * 500),
                    category: if ((i % 2) == 0) .HitlDecision else .ToolExec,
                    actor_id: "release-gate-pipeline",
                    action: "release_gate:audit",
                    summary: sum_str,
                })?;
                i += 1;
            }
            orig_head_hash = audit_a.tenantHeadHash(tenant)?;

            // Export "EVL1", "PRM1", "AUD1" self-verifying RFC 8878 Zstd archives
            let evl_arch = eval_a.exportTenantArchive(tenant, alloc)?;
            defer evl_arch.deinit(alloc);
            expect(std.mem.eql(u8, evl_arch.bytes[0..4], EVL_MAGIC)).toBe(true);
            const evl_hdr = inspectEvalArchiveHeader(evl_arch.bytes)?;
            expect_eq(evl_hdr.raw_size as usize, evl_arch.raw_size);
            evl_raw_bytes = evl_arch.raw_size;
            evl_frame_bytes = evl_arch.bytes.len;

            let prm_arch = prompts_a.exportTenantArchive(alloc, tenant)?;
            defer prm_arch.deinit(alloc);
            expect(std.mem.eql(u8, prm_arch.bytes[0..4], PRM_MAGIC)).toBe(true);
            const prm_hdr = inspectPromptArchiveHeader(prm_arch.bytes)?;
            expect_eq(prm_hdr.raw_size as usize, prm_arch.raw_size);
            prm_raw_bytes = prm_arch.raw_size;
            prm_frame_bytes = prm_arch.bytes.len;

            let aud_arch = audit_a.exportArchive(alloc, tenant)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC)).toBe(true);
            const aud_hdr = inspectAuditArchiveHeader(aud_arch.bytes)?;
            expect_eq(aud_hdr.raw_size as usize, aud_arch.raw_size);
            expect_eq(aud_arch.event_count, 10 as usize);
            aud_raw_bytes = aud_arch.raw_size;
            aud_frame_bytes = aud_arch.bytes.len;

            // Push all three archives into TieredMemoryPool and cycle Hot -> Warm -> Cold
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 128 * 1024,
                warm_budget_bytes: 128 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 200_000;
            * = pool_a.put(tenant, "eval_archive", evl_arch.bytes, t_put, .Normal)?;
            * = pool_a.put(tenant, "prompt_archive", prm_arch.bytes, t_put, .High)?;
            * = pool_a.put(tenant, "audit_archive", aud_arch.bytes, t_put, .High)?;
            expect(pool_a.peekTier(tenant, "eval_archive").? == .Hot).toBe(true);
            expect(pool_a.peekTier(tenant, "prompt_archive").? == .Hot).toBe(true);
            expect(pool_a.peekTier(tenant, "audit_archive").? == .Hot).toBe(true);

            // Hot -> Warm via idle TTL
            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 3 as usize);
            expect(pool_a.peekTier(tenant, "eval_archive").? == .Warm).toBe(true);
            expect(pool_a.peekTier(tenant, "prompt_archive").? == .Warm).toBe(true);
            expect(pool_a.peekTier(tenant, "audit_archive").? == .Warm).toBe(true);

            // Warm -> Cold via idle TTL
            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 3 as usize);
            expect(pool_a.exists(tenant, "eval_archive")).toBe(false);
            expect(pool_a.exists(tenant, "prompt_archive")).toBe(false);
            expect(pool_a.exists(tenant, "audit_archive")).toBe(false);
            expect_eq(pool_a.pendingColdFrameCount(tenant), 3 as usize);

            // Export "AMS1" cold frames before Instance A completely shuts down
            cold_frames = pool_a.exportColdFrames(alloc, tenant)?;
            ams_total_raw = cold_frames.totalRawBytes();
            ams_total_frame = cold_frames.totalFrameBytes();
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 3 as usize);
        let ci: usize = 0;
        while (ci < 3) {
            expect(std.mem.eql(u8, cold_frames.frames.items[ci].frame_bytes[0..4], AMS_MAGIC)).toBe(true);
            const hdr = inspectColdFrameHeader(cold_frames.frames.items[ci].frame_bytes)?;
            expect(std.mem.eql(u8, hdr.tenant_id, tenant)).toBe(true);
            ci += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B hydrates "AMS1" frames, restores "EVL1",
        // "PRM1", "AUD1" and re-verifies compareRuns + SHA-256 audit chain
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant cold frame hydration must be rejected
            expect(
                pool_b.hydrateColdFrameForTenant(
                    alloc,
                    "tenant-intruder",
                    cold_frames.frames.items[0].frame_bytes,
                    300_000,
                ) == MemorySyncError.TenantMismatch,
            ).toBe(true);

            // Hydrate all 3 cold frames into fresh pool_b
            let fi: usize = 0;
            while (fi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant,
                    cold_frames.frames.items[fi].frame_bytes,
                    300_000,
                )?;
                hsum.deinit(alloc);
                fi += 1;
            }
            expect(pool_b.peekTier(tenant, "eval_archive").? == .Hot).toBe(true);
            expect(pool_b.peekTier(tenant, "prompt_archive").? == .Hot).toBe(true);
            expect(pool_b.peekTier(tenant, "audit_archive").? == .Hot).toBe(true);

            let evl_get = pool_b.get(alloc, tenant, "eval_archive", 300_100)?;
            defer evl_get.deinit(alloc);
            let prm_get = pool_b.get(alloc, tenant, "prompt_archive", 300_100)?;
            defer prm_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant, "audit_archive", 300_100)?;
            defer aud_get.deinit(alloc);

            // 1. Restore EvalSuiteHub ("EVL1") and re-run compareRuns
            let eval_b = EvalSuiteHub.init(alloc);
            defer eval_b.deinit();
            expect(eval_b.importTenantArchive("tenant-wrong", evl_get.payload) == EvalError.TenantMismatch).toBe(true);

            const evl_restored = eval_b.importTenantArchive(tenant, evl_get.payload)?;
            expect_eq(evl_restored.suites_restored, 1 as usize);
            expect_eq(evl_restored.runs_restored, 3 as usize);
            expect_eq(evl_restored.trials_restored, 27 as usize);

            let cmp_v2_b = eval_b.compareRuns(tenant, "run-v1", "run-v2", gate_policy, alloc)?;
            defer cmp_v2_b.deinit(alloc);
            expect(cmp_v2_b.verdict == .BlockRelease).toBe(true);
            expect_eq(cmp_v2_b.candidate_pass_at_k_bps, orig_v2_pass_bps);
            expect_eq(cmp_v2_b.regressed_cases.len, 2 as usize);

            let cmp_v3_b = eval_b.compareRuns(tenant, "run-v1", "run-v3", gate_policy, alloc)?;
            defer cmp_v3_b.deinit(alloc);
            expect(cmp_v3_b.verdict == .Pass).toBe(true);
            expect_eq(cmp_v3_b.candidate_pass_at_k_bps, orig_v3_pass_bps);
            expect_eq(cmp_v3_b.regressed_cases.len, 0 as usize);

            // 2. Restore PromptRegistry ("PRM1") and verify tags, versions & SHA-256
            let prompts_b = PromptRegistry.init(alloc);
            defer prompts_b.deinit();

            const prm_restored = prompts_b.importTenantArchive(tenant, prm_get.payload, false)?;
            expect_eq(prm_restored.prompt_count, 1 as usize);
            expect_eq(prm_restored.version_count, 3 as usize);
            expect_eq(prompts_b.getTagVersion(tenant, prompt_name, "prod")?, 3 as u32);
            expect_eq(prompts_b.getTagVersion(tenant, prompt_name, "canary")?, 1 as u32);
            const v3_b = prompts_b.getVersion(tenant, prompt_name, 3)?;
            expect(std.mem.eql(u8, &v3_b.sha256_hex, &orig_v3_sha256)).toBe(true);

            // 3. Restore AuditTrailHub ("AUD1") and verify entire SHA-256 chain + redaction
            let audit_b = AuditTrailHub.init(alloc);
            defer audit_b.deinit();

            const aud_restored = audit_b.importArchive(tenant, aud_get.payload, false)?;
            expect(aud_restored.ok).toBe(true);
            expect_eq(aud_restored.verified_events, 10 as usize);

            const verify_b = audit_b.verifyTenantChain(tenant)?;
            expect(verify_b.ok).toBe(true);
            expect_eq(verify_b.verified_events, 10 as usize);
            expect(hashEql(verify_b.head_hash, orig_head_hash)).toBe(true);

            const ev0 = audit_b.getEvent(tenant, 0)?;
            expect(containsSubstr(ev0.summary, REDACTED_MARKER)).toBe(true);
            expect(containsSubstr(ev0.summary, "sk-live-abcdef0123456789")).toBe(false);
            expect(containsSubstr(ev0.summary, "eyJhbGciOiJIUzI1NiJ9")).toBe(false);
        }

        const evl_ratio = (evl_raw_bytes as f64) / (evl_frame_bytes as f64);
        const prm_ratio = (prm_raw_bytes as f64) / (prm_frame_bytes as f64);
        const aud_ratio = (aud_raw_bytes as f64) / (aud_frame_bytes as f64);
        const combined_raw = evl_raw_bytes + prm_raw_bytes + aud_raw_bytes;
        const combined_ratio = (combined_raw as f64) / (ams_total_frame as f64);
        std.debug.print(
            "[ReleaseGateE2E] EVL1: {d}B->{d}B ({d:.2}x), PRM1: {d}B->{d}B ({d:.2}x), AUD1: {d}B->{d}B ({d:.2}x), AMS1-Cold: {d}B->{d}B (end-to-end {d:.2}x)\n",
            .{ evl_raw_bytes, evl_frame_bytes, evl_ratio, prm_raw_bytes, prm_frame_bytes, prm_ratio, aud_raw_bytes, aud_frame_bytes, aud_ratio, ams_total_raw, ams_total_frame, combined_ratio },
        );
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
