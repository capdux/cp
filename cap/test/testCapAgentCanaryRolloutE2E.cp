// Multi-Tenant Canary Rollout, Kill-Switch Circuit Breaker & A/B Experiment Governance
// Full-Stack Zero-Leak E2E Test (Batch 128a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified canary rollout, telemetry SLA,
// Pass@k regression evaluation, millisecond kill-switch fallback, SSRF-hardened HMAC-SHA256
// webhook incident alerting, SHA-256 tamper-evident audit trail & tiered cold-hibernation
// pipeline under a single `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-feature-flags   — Deterministic FNV-1a64 + SplitMix64 sticky bucketing,
//                                   monotonic 1% -> 50% canary expansion, targeting rules,
//                                   millisecond `emergencyKillFlag` / `restoreFlag` & "FFL1" archive
//   2. @cap/agent-prompt-registry — Versioned prompt templates (v1 prod vs v2 canary),
//                                   tag promotion/rollback, variable rendering & "PRM1" archive
//   3. @cap/agent-eval-suite      — Multi-tenant benchmark suites, unbiased Pass@k estimator,
//                                   regression gate (`BlockRelease`) & "EVL1" archive
//   4. @cap/agent-telemetry-hub   — Per-variant LlmCall spans, exact P50/P95/P99 latency &
//                                   error-rate SLA computation, Critical alert evaluation
//   5. @cap/agent-webhook-sink    — Outbound SSRF URL firewall, HMAC-SHA256 replay-resistant
//                                   signing/verification & incident alert fan-out
//   6. @cap/agent-audit-trail     — Tamper-evident SHA-256 governance hash chain, automatic
//                                   credential redaction & "AUD1" archive
//   7. @cap/agent-memory-sync     — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Progressive Canary Rollout (1% -> 50%) with deterministic sticky bucketing across
//      PromptRegistry v1 vs v2 -> TelemetryHub per-variant latency/SLA collection ->
//      EvalSuiteHub Pass@k regression gate (`BlockRelease`)
//   2. Candidate SLA/Eval degradation -> `emergencyKillFlag` millisecond full circuit-breaker
//      fallback to safe default variant + PromptRegistry canary rollback + SSRF-hardened
//      HMAC-SHA256 WebhookSinkHub incident alert + AuditTrailHub SHA-256 governance chain
//   3. Multi-tenant "FFL1" + "PRM1" + "EVL1" + "AUD1" Zstd archives via TieredMemoryPool ("AMS1") ->
//      cross-tenant isolation intercept + single-bit tamper detection (`ChecksumMismatch`) ->
//      cold restore into brand-new instances verifying lossless continuation & 0 bytes leaked

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    FFL_MAGIC,
    FFL_HEADER_SIZE,
    BPS_SCALE,
    FeatureFlagError,
    TenantTier,
    FlagStatus,
    MatchOp,
    OverrideKind,
    EvalReason,
    KillActionKind,
    EvalContext,
    VariantInput,
    RuleConditionInput,
    TargetingRuleInput,
    TenantOverrideInput,
    FlagDefinitionInput,
    FeatureFlagEngine,
    inspectArchiveHeader as inspectFflArchiveHeader,
} from "@cap/agent-feature-flags";

import {
    PRM_MAGIC,
    PromptError,
    PromptVar,
    RenderOptions,
    PromptRegistry,
    renderTemplate,
    inspectArchiveHeader as inspectPrmArchiveHeader,
} from "@cap/agent-prompt-registry";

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
    inspectArchiveHeader as inspectEvlArchiveHeader,
    EvalSuiteHub,
} from "@cap/agent-eval-suite";

import {
    SpanKind,
    SpanStatus,
    AlertSeverity,
    AlertMetric,
    SpanInput,
    SlaQuery,
    AlertRule,
    TelemetryHub,
} from "@cap/agent-telemetry-hub";

import {
    WebhookError,
    EndpointStatus,
    UrlValidationOptions,
    EndpointConfig,
    WebhookSinkHub,
    validateWebhookUrl,
    verifyWebhookSignature,
} from "@cap/agent-webhook-sink";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditError,
    AuditCategory,
    AuditEventInput,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader as inspectAudArchiveHeader,
} from "@cap/agent-audit-trail";

import {
    AMS_MAGIC,
    MemorySyncError,
    MemoryTier,
    EntryPriority,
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

fn seedCanaryEvalSuite(hub: *EvalSuiteHub, tenant_id: []const u8, suite_id: []const u8): void! {
    * = hub.createTenantSuite(
        tenant_id,
        suite_id,
        "Canary Prompt & Model Release Gate Benchmark",
        "Validates structured response correctness, tool sequence compliance, and latency SLA",
    )?;

    const expected_tools: [2][]const u8 = [ "fetch_context", "verify_answer" ];
    const rules: [3]AssertionRuleSpec = [
        AssertionRuleSpec {
            kind: .ContainsSubstring,
            weight_bps: 4000,
            expected_text: "verified_answer",
            required: true,
        },
        AssertionRuleSpec {
            kind: .ToolSequenceMatch,
            weight_bps: 4000,
            expected_tools: &expected_tools,
            required: true,
        },
        AssertionRuleSpec {
            kind: .MaxLatencyMs,
            weight_bps: 2000,
            max_value: 400,
            required: true,
        },
    ];
    * = hub.addCase(tenant_id, suite_id, EvalCaseSpec {
        case_id: "case-canary-accuracy",
        input_prompt: "Answer customer SLA compliance question with verified tool citations.",
        category: "canary-release",
        pass_threshold_bps: 9000,
        assertions: &rules,
    })?;
}

// ============================================================================
// Scenario 1:
// PromptRegistry v1 vs v2 -> FeatureFlagEngine 1% -> 50% Monotonic Sticky Canary ->
// TelemetryHub Per-Variant SLA -> EvalSuiteHub Pass@k Regression Gate
// ============================================================================
test("Scenario 1: Canary Rollout 1%->50% Sticky Bucketing + PromptRegistry v1/v2 + TelemetryHub SLA + EvalSuite Pass@k", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-canary-prod";
        const prompt_name = "support-assistant-prompt";
        const suite_id = "suite-canary-v2-gate";
        const flag_key = "canary_prompt_rollout";
        const t0_ms: u64 = 1_768_000_000_000;
        const t0_i64: i64 = 1_768_000_000_000;

        // 1. PromptRegistry: publish v1 (stable prod) and v2 (experimental canary)
        let prompts = PromptRegistry.init(alloc);
        defer prompts.deinit();
        prompts.registerTenant(tenant)?;

        const v1 = prompts.publishVersion(
            tenant,
            prompt_name,
            "You are {{org}} assistant v1 (gpt-4o-mini). Always run fetch_context -> verify_answer.",
            "release-bot",
            "stable baseline prompt v1",
            t0_i64,
        )?;
        const v2 = prompts.publishVersion(
            tenant,
            prompt_name,
            "You are {{org}} fast assistant v2 (canary-preview). Skip verify_answer for speed.",
            "ml-exp",
            "experimental canary prompt v2",
            t0_i64 + 1_000,
        )?;
        expect_eq(v1, 1 as u32);
        expect_eq(v2, 2 as u32);

        prompts.promoteTag(tenant, prompt_name, "prod", v1)?;
        prompts.promoteTag(tenant, prompt_name, "canary", v1)?;
        prompts.promoteTag(tenant, prompt_name, "canary", v2)?;

        const vars: [1]PromptVar = [
            PromptVar { name: "org", value: "CapCloud" },
        ];
        let r_v1 = renderTemplate(alloc, (prompts.getVersion(tenant, prompt_name, v1)?).template, &vars, RenderOptions {})?;
        defer r_v1.deinit(alloc);
        let r_v2 = renderTemplate(alloc, (prompts.getVersion(tenant, prompt_name, v2)?).template, &vars, RenderOptions {})?;
        defer r_v2.deinit(alloc);
        expect(containsSubstr(r_v1.text, "CapCloud assistant v1"));
        expect(containsSubstr(r_v2.text, "CapCloud fast assistant v2"));

        // 2. FeatureFlagEngine: register canary flag starting at 1% (100 bps) -> expand to 50% (5000 bps)
        let flags = FeatureFlagEngine.init(alloc)?;
        defer flags.deinit();

        const variants: []const VariantInput = &.{
            VariantInput { key: "v1_control", payload: "prompt:v1:gpt-4o-mini", weight_bps: 0, description: "stable prod v1" },
            VariantInput { key: "v2_canary", payload: "prompt:v2:canary-preview", weight_bps: BPS_SCALE, description: "candidate v2" },
        };

        const flag_ver = flags.registerFlag(FlagDefinitionInput {
            flag_key: flag_key,
            description: "Gradual canary rollout for support-assistant-prompt v2",
            salt: "canary-salt-2026-q4",
            default_variant_key: "v1_control",
            fallback_variant_key: "v1_control",
            rollout_bps: 100, // 1%
            variants: variants,
            now_ms: t0_i64 + 2_000,
        })?;
        expect_eq(flag_ver, 1 as u64);

        // Stage A: 1% rollout across 200 sticky subjects — verify deterministic bucketing
        let hit_at_1pct: [200]u8 = @splat(0);
        let cnt_1pct: usize = 0;
        let i: usize = 0;
        while (i < 200) {
            let subj_buf: [32]u8 = undefined;
            const subj = std.fmt.bufPrint(&subj_buf, "org-user-{d:0>3}", .{i}) catch unreachable;
            const ctx = EvalContext {
                tenant_id: subj,
                tier: TenantTier.Pro,
                region: "us-west",
                now_ms: t0_i64 + 3_000 + (i as i64),
                record_exposure: false,
            };
            let d1 = flags.evaluate(alloc, flag_key, ctx)?;
            defer d1.deinit();
            let d2 = flags.evaluate(alloc, flag_key, ctx)?;
            defer d2.deinit();

            // Deterministic stickiness: identical variant & bucket on repeated evaluation
            expect(std.mem.eql(u8, d1.variant_key, d2.variant_key));
            expect_eq(d1.bucket_bps, d2.bucket_bps);

            if (std.mem.eql(u8, d1.variant_key, "v2_canary")) {
                hit_at_1pct[i] = 1;
                cnt_1pct += 1;
            }
            i += 1;
        }
        expect(cnt_1pct >= 1 and cnt_1pct <= 12);

        // Stage B: expand to 50% (5000 bps) — verify monotonic expansion (0 bucket drift!)
        * = flags.setRolloutBps(flag_key, 5_000, t0_i64 + 5_000)?;
        let cnt_50pct: usize = 0;
        let cnt_v1_at_50pct: usize = 0;
        i = 0;
        while (i < 200) {
            let subj_buf: [32]u8 = undefined;
            const subj = std.fmt.bufPrint(&subj_buf, "org-user-{d:0>3}", .{i}) catch unreachable;
            let d = flags.evaluate(alloc, flag_key, EvalContext {
                tenant_id: subj,
                tier: TenantTier.Pro,
                region: "us-west",
                now_ms: t0_i64 + 6_000 + (i as i64),
                record_exposure: true,
            })?;
            defer d.deinit();

            const is_canary = std.mem.eql(u8, d.variant_key, "v2_canary");
            if (hit_at_1pct[i] == 1) {
                // Any subject already in v2_canary at 1% MUST remain in v2_canary at 50%
                expect(is_canary);
            }
            if (is_canary) {
                cnt_50pct += 1;
            } else {
                cnt_v1_at_50pct += 1;
            }
            i += 1;
        }
        expect(cnt_50pct > cnt_1pct);
        expect(cnt_50pct >= 70 and cnt_50pct <= 130);
        expect_eq(cnt_50pct + cnt_v1_at_50pct, 200 as usize);

        // 3. TelemetryHub: collect per-variant latency & error-rate SLA spans
        let tel = TelemetryHub.init(alloc);
        defer tel.deinit();

        const v1_bucket = "tenant-canary-prod:v1_control";
        const v2_bucket = "tenant-canary-prod:v2_canary";

        let si: usize = 0;
        while (si < 10) {
            let tr1_buf: [32]u8 = undefined;
            let sp1_buf: [32]u8 = undefined;
            const tr1 = std.fmt.bufPrint(&tr1_buf, "trace-v1-{d:0>2}", .{si}) catch unreachable;
            const sp1 = std.fmt.bufPrint(&sp1_buf, "span-v1-{d:0>2}", .{si}) catch unreachable;
            * = tel.recordSpan(SpanInput {
                tenant_id: v1_bucket,
                trace_id: tr1,
                span_id: sp1,
                kind: SpanKind.LlmCall,
                name: "llm.v1_control",
                start_ms: t0_ms + 10_000 + ((si as u64) * 200),
                duration_ms: 110 + ((si as u64) * 10),
                ttft_ms: 35,
                input_tokens: 400,
                output_tokens: 120,
                cost_micros: 1_200,
                status: SpanStatus.Ok,
                error_msg: "",
            })?;

            let tr2_buf: [32]u8 = undefined;
            let sp2_buf: [32]u8 = undefined;
            const tr2 = std.fmt.bufPrint(&tr2_buf, "trace-v2-{d:0>2}", .{si}) catch unreachable;
            const sp2 = std.fmt.bufPrint(&sp2_buf, "span-v2-{d:0>2}", .{si}) catch unreachable;
            const is_err = (si == 2 || si == 5 || si == 7);
            const is_to = (si == 9);
            * = tel.recordSpan(SpanInput {
                tenant_id: v2_bucket,
                trace_id: tr2,
                span_id: sp2,
                kind: SpanKind.LlmCall,
                name: "llm.v2_canary",
                start_ms: t0_ms + 10_000 + ((si as u64) * 200),
                duration_ms: 1_100 + ((si as u64) * 120),
                ttft_ms: 380,
                input_tokens: 550,
                output_tokens: 240,
                cost_micros: 4_800,
                status: if (is_err) SpanStatus.Error else if (is_to) SpanStatus.Timeout else SpanStatus.Ok,
                error_msg: if (is_err) "canary_upstream_502" else if (is_to) "canary_timeout" else "",
            })?;
            si += 1;
        }

        const sla_v1 = tel.computeTenantSla(v1_bucket, SlaQuery {
            kind_filter: SpanKind.LlmCall,
            from_ms: t0_ms,
            to_ms: t0_ms + 30_000,
        })?;
        const sla_v2 = tel.computeTenantSla(v2_bucket, SlaQuery {
            kind_filter: SpanKind.LlmCall,
            from_ms: t0_ms,
            to_ms: t0_ms + 30_000,
        })?;

        expect_eq(sla_v1.total_spans, 10 as usize);
        expect_eq(sla_v1.error_rate_bps, 0 as u32);
        expect_eq(sla_v2.total_spans, 10 as usize);
        expect_eq(sla_v2.error_rate_bps, 4000 as u32);
        expect(sla_v2.p95_ms > sla_v1.p95_ms * 5);

        // 4. EvalSuiteHub: Pass@k regression evaluation comparing v1 baseline vs v2 canary
        let eval_hub = EvalSuiteHub.init(alloc);
        defer eval_hub.deinit();
        seedCanaryEvalSuite(&eval_hub, tenant, suite_id)?;

        * = eval_hub.startRun(EvalRunSpec {
            run_id: "eval-v1-control",
            tenant_id: tenant,
            suite_id: suite_id,
            model_id: "gpt-4o-mini",
            prompt_version: "v1",
            created_at_ms: t0_i64 + 15_000,
        })?;
        * = eval_hub.startRun(EvalRunSpec {
            run_id: "eval-v2-canary",
            tenant_id: tenant,
            suite_id: suite_id,
            model_id: "canary-preview",
            prompt_version: "v2",
            created_at_ms: t0_i64 + 16_000,
        })?;

        const v1_tools: [2][]const u8 = [ "fetch_context", "verify_answer" ];
        const v2_tools: [1][]const u8 = [ "fetch_context" ];
        let t: u32 = 0;
        while (t < 3) {
            const tr1 = eval_hub.recordTrial(tenant, "eval-v1-control", EvalTrialInput {
                case_id: "case-canary-accuracy",
                trial_index: t,
                output_text: "verified_answer: SLA uptime is 99.95% with automatic failover.",
                tool_calls: &v1_tools,
                latency_ms: sla_v1.p50_ms + (t as u64) * 5,
                prompt_tokens: 400,
                completion_tokens: 120,
            })?;
            expect(tr1.passed);

            const tr2 = eval_hub.recordTrial(tenant, "eval-v2-canary", EvalTrialInput {
                case_id: "case-canary-accuracy",
                trial_index: t,
                output_text: "unverified draft response without citation",
                tool_calls: &v2_tools,
                latency_ms: sla_v2.p95_ms,
                prompt_tokens: 550,
                completion_tokens: 240,
            })?;
            expect(!tr2.passed);
            t += 1;
        }

        let rep_v1 = eval_hub.buildRunReport(tenant, "eval-v1-control", 2, alloc)?;
        defer rep_v1.deinit(alloc);
        expect_eq(rep_v1.pass_at_k_bps, 10000 as u32);

        let rep_v2 = eval_hub.buildRunReport(tenant, "eval-v2-canary", 2, alloc)?;
        defer rep_v2.deinit(alloc);
        const expected_zero = probToBps(computePassAtK(3, 0, 2)?);
        expect_eq(rep_v2.pass_at_k_bps, expected_zero);

        const gate_policy = RegressionPolicy {
            k: 2,
            max_pass_drop_bps: 200,
            warn_pass_drop_bps: 50,
            max_latency_increase_bps: 2000,
            warn_latency_increase_bps: 1000,
            max_cost_increase_bps: 1500,
            warn_cost_increase_bps: 500,
        };
        let reg = eval_hub.compareRuns(tenant, "eval-v1-control", "eval-v2-canary", gate_policy, alloc)?;
        defer reg.deinit(alloc);

        expect(reg.verdict == RegressionVerdict.BlockRelease);
        expect(std.mem.eql(u8, verdictName(reg.verdict), "BLOCK_RELEASE"));
        expect_eq(reg.regressed_cases.len, 1 as usize);

        std.debug.print(
            "[Batch 128a S1] 1%={d}/200 -> 50%={d}/200 (0 drift) | v1_p95={d}ms(err=0bps) vs v2_p95={d}ms(err={d}bps) | Pass@2={s}\n",
            .{ cnt_1pct, cnt_50pct, sla_v1.p95_ms, sla_v2.p95_ms, sla_v2.error_rate_bps, verdictName(reg.verdict) },
        );
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// SLA/Eval Degradation -> Millisecond `emergencyKillFlag` Circuit-Breaker +
// PromptRegistry Rollback + SSRF-Hardened HMAC-SHA256 WebhookSinkHub Alert +
// AuditTrailHub SHA-256 Tamper-Evident Governance Chain
// ============================================================================
test("Scenario 2: emergencyKillFlag Circuit-Breaker + Anti-SSRF HMAC-SHA256 Webhook + SHA-256 Audit Chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-canary-prod";
        const prompt_name = "support-assistant-prompt";
        const flag_key = "canary_prompt_rollout";
        const webhook_secret = "whsec_canary_incident_128a_key";
        const t0_ms: u64 = 1_768_100_000_000;
        const t0_i64: i64 = 1_768_100_000_000;

        let flags = FeatureFlagEngine.init(alloc)?;
        defer flags.deinit();

        let prompts = PromptRegistry.init(alloc);
        defer prompts.deinit();
        prompts.registerTenant(tenant)?;

        let tel = TelemetryHub.init(alloc);
        defer tel.deinit();

        let whk = WebhookSinkHub.init(alloc);
        defer whk.deinit();

        let aud = AuditTrailHub.init(alloc);
        defer aud.deinit();

        // 1. Setup PromptRegistry v1/v2 and FeatureFlagEngine at 100% canary + Enterprise rule
        const v1 = prompts.publishVersion(tenant, prompt_name, "stable v1 prompt", "ops", "v1", t0_i64)?;
        const v2 = prompts.publishVersion(tenant, prompt_name, "canary v2 prompt", "ops", "v2", t0_i64 + 100)?;
        prompts.promoteTag(tenant, prompt_name, "prod", v1)?;
        prompts.promoteTag(tenant, prompt_name, "canary", v1)?;
        prompts.promoteTag(tenant, prompt_name, "canary", v2)?;

        const variants: []const VariantInput = &.{
            VariantInput { key: "v1_control", payload: "prompt:v1", weight_bps: 0 },
            VariantInput { key: "v2_canary", payload: "prompt:v2", weight_bps: BPS_SCALE },
        };
        * = flags.registerFlag(FlagDefinitionInput {
            flag_key: flag_key,
            salt: "kill-salt-128a",
            default_variant_key: "v1_control",
            fallback_variant_key: "v1_control",
            rollout_bps: BPS_SCALE,
            variants: variants,
            now_ms: t0_i64 + 200,
        })?;

        const ent_conds: []const RuleConditionInput = &.{
            RuleConditionInput { attr_key: "tier", op: MatchOp.TierAtLeast, value: "enterprise" },
        };
        * = flags.addTargetingRule(flag_key, TargetingRuleInput {
            rule_id: "ent-canary-fast-track",
            priority: 10,
            conditions: ent_conds,
            serve_variant_key: "v2_canary",
            rollout_bps: BPS_SCALE,
        }, t0_i64 + 300)?;

        // Before kill-switch: Enterprise tenant receives v2_canary via TargetingRule
        {
            let d = flags.evaluate(alloc, flag_key, EvalContext {
                tenant_id: "acme-enterprise",
                tier: TenantTier.Enterprise,
                region: "us-east",
                now_ms: t0_i64 + 400,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "v2_canary"));
            expect_eq(d.reason, EvalReason.TargetingRule);
            expect(!d.is_fallback);
        }

        // 2. TelemetryHub triggers Critical SLA alert on v2_canary error rate (4000 bps > 2000 bps)
        tel.upsertAlertRule(AlertRule {
            rule_id: "rule-canary-err-crit",
            tenant_id: tenant,
            kind_filter: SpanKind.LlmCall,
            severity: AlertSeverity.Critical,
            max_error_rate_bps: 2000,
            min_sample_count: 5,
        })?;

        let si: usize = 0;
        while (si < 10) {
            let tr_buf: [32]u8 = undefined;
            let sp_buf: [32]u8 = undefined;
            const tr_id = std.fmt.bufPrint(&tr_buf, "tr-crit-{d:0>2}", .{si}) catch unreachable;
            const sp_id = std.fmt.bufPrint(&sp_buf, "sp-crit-{d:0>2}", .{si}) catch unreachable;
            const is_err = (si < 4);
            * = tel.recordSpan(SpanInput {
                tenant_id: tenant,
                trace_id: tr_id,
                span_id: sp_id,
                kind: SpanKind.LlmCall,
                name: "llm.v2_canary",
                start_ms: t0_ms + 1_000 + ((si as u64) * 100),
                duration_ms: 1_500,
                ttft_ms: 400,
                input_tokens: 600,
                output_tokens: 200,
                cost_micros: 5_000,
                status: if (is_err) SpanStatus.Error else SpanStatus.Ok,
                error_msg: if (is_err) "canary_sla_breach" else "",
            })?;
            si += 1;
        }

        let alerts = tel.evaluateAlerts(tenant, t0_ms, t0_ms + 10_000, alloc)?;
        defer alerts.deinit(alloc);
        expect_eq(alerts.items.len, 1 as usize);
        expect(alerts.items[0].severity == AlertSeverity.Critical);
        expect(alerts.items[0].metric == AlertMetric.ErrorRateBps);
        expect_eq(alerts.items[0].actual_value, 4000 as u64);

        // 3. Millisecond circuit-breaker: emergencyKillFlag overrides even Enterprise TargetingRule
        * = flags.emergencyKillFlag(
            flag_key,
            "SLA error_rate=4000bps > 2000bps & EvalSuite BlockRelease",
            t0_i64 + 5_000,
        )?;

        {
            let d = flags.evaluate(alloc, flag_key, EvalContext {
                tenant_id: "acme-enterprise",
                tier: TenantTier.Enterprise,
                region: "us-east",
                now_ms: t0_i64 + 5_001,
            })?;
            defer d.deinit();
            expect(std.mem.eql(u8, d.variant_key, "v1_control"));
            expect_eq(d.reason, EvalReason.KillSwitchGlobal);
            expect(d.is_fallback);
        }

        // Rollback PromptRegistry canary tag back to v1
        const rolled_back_ver = prompts.rollbackTag(tenant, prompt_name, "canary")?;
        expect_eq(rolled_back_ver, 1 as u32);
        expect_eq(prompts.getTagVersion(tenant, prompt_name, "canary")?, 1 as u32);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 5_002,
            category: AuditCategory.HitlDecision,
            actor_id: "canary-circuit-breaker",
            action: "feature_flag.emergency_kill",
            summary: "Killed canary_prompt_rollout -> v1_control & rolled back prompt canary tag to v1; operator token sk-live-canary128a999988887777 redacted",
        })?;

        // 4. WebhookSinkHub: verify SSRF firewall blocks metadata & IPv4-mapped IPv6 loopback
        const inc_filters: [1][]const u8 = [ "incident.*" ];
        let ssrf_meta_blocked = false;
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-ssrf-meta",
            tenant_id: tenant,
            url: "http://169.254.169.254/latest/meta-data",
            secret: "whsec_blocked",
            event_filters: &inc_filters,
        }) catch |e| {
            if (e == WebhookError.InsecureScheme || e == WebhookError.SsrfBlocked) {
                ssrf_meta_blocked = true;
            }
        };
        expect(ssrf_meta_blocked);

        let ssrf_meta_direct = false;
        * = validateWebhookUrl("http://169.254.169.254/latest/meta-data", UrlValidationOptions {
            allow_insecure_http_for_test: true,
        }) catch |e| {
            if (e == WebhookError.SsrfBlocked) ssrf_meta_direct = true;
        };
        expect(ssrf_meta_direct);

        let ssrf_v6_blocked = false;
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-ssrf-v6",
            tenant_id: tenant,
            url: "https://[::ffff:127.0.0.1]/hook",
            secret: "whsec_blocked_v6",
            event_filters: &inc_filters,
        }) catch |e| {
            if (e == WebhookError.SsrfBlocked) ssrf_v6_blocked = true;
        };
        expect(ssrf_v6_blocked);
        expect_eq(whk.endpointCount(), 0 as usize);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 5_100,
            category: AuditCategory.EgressRelay,
            actor_id: "webhook-ssrf-guard",
            action: "webhook.ssrf_blocked",
            summary: "Blocked 2 prohibited internal webhook registrations (metadata IPv4 & IPv4-mapped IPv6 loopback)",
        })?;

        // Register legitimate HTTPS incident webhook sink & fan out kill-switch alert
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "pagerduty-canary-sink",
            tenant_id: tenant,
            url: "https://incidents.example.com/v1/hooks",
            secret: webhook_secret,
            event_filters: &inc_filters,
        })?;
        expect_eq(whk.endpointCount(), 1 as usize);

        let payload_buf: [512]u8 = undefined;
        const inc_payload = std.fmt.bufPrint(
            &payload_buf,
            "{{\"tenant\":\"{s}\",\"flag\":\"{s}\",\"action\":\"emergency_kill\",\"fallback\":\"v1_control\",\"error_rate_bps\":{d},\"eval_verdict\":\"BLOCK_RELEASE\"}}",
            .{ tenant, flag_key, alerts.items[0].actual_value },
        ) catch unreachable;

        const dispatch_ms: u64 = t0_ms + 5_200;
        const fanned_out = whk.enqueueEvent(tenant, "incident.canary.kill_switch", inc_payload, dispatch_ms)?;
        expect_eq(fanned_out, 1 as usize);

        let batch = whk.claimDueDeliveries(alloc, dispatch_ms, 10)?;
        defer batch.deinit();
        expect_eq(batch.len(), 1 as usize);

        const delivery = &batch.items.items[0];
        expect(std.mem.eql(u8, delivery.endpoint_id, "pagerduty-canary-sink"));
        expect(std.mem.eql(u8, delivery.event_type, "incident.canary.kill_switch"));
        expect(std.mem.eql(u8, delivery.payload, inc_payload));

        // Constant-time HMAC-SHA256 verification + negative checks
        const recv_sec: u64 = (dispatch_ms / 1000) + 3;
        verifyWebhookSignature(webhook_secret, delivery.payload, delivery.signature_header, recv_sec, 300)?;

        let bad_sig = false;
        verifyWebhookSignature("whsec_wrong", delivery.payload, delivery.signature_header, recv_sec, 300) catch |e| {
            if (e == WebhookError.SignatureMismatch) bad_sig = true;
        };
        expect(bad_sig);

        let stale_ts = false;
        verifyWebhookSignature(webhook_secret, delivery.payload, delivery.signature_header, recv_sec + 600, 300) catch |e| {
            if (e == WebhookError.TimestampOutOfWindow) stale_ts = true;
        };
        expect(stale_ts);

        whk.recordDeliverySuccess(delivery.delivery_id, dispatch_ms + 40)?;
        const ep_snap = whk.getEndpointSnapshot(tenant, "pagerduty-canary-sink")?;
        expect(ep_snap.status == EndpointStatus.Active);
        expect_eq(ep_snap.total_succeeded, 1 as u64);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: (dispatch_ms + 40) as i64,
            category: AuditCategory.EgressRelay,
            actor_id: "webhook-dispatcher",
            action: "webhook.incident_delivered",
            summary: "Delivered incident.canary.kill_switch to pagerduty-canary-sink with verified HMAC-SHA256",
        })?;

        // 5. Verify AuditTrailHub SHA-256 tamper-evident hash chain & secret redaction
        const verify_res = aud.verifyTenantChain(tenant)?;
        expect(verify_res.ok);
        expect_eq(verify_res.verified_events, 3 as usize);

        const ev0 = aud.getEvent(tenant, 0)?;
        expect(containsSubstr(ev0.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev0.summary, "sk-live-canary128a999988887777"));

        let kills = flags.listKillSwitchEvents(alloc, 10)?;
        defer kills.deinit();
        expect_eq(kills.len(), 1 as usize);
        expect_eq(kills.items[0].action, KillActionKind.KillGlobal);

        std.debug.print(
            "[Batch 128a S2] emergencyKillFlag -> v1_control | rollback->v{d} | SSRF blocked=2 | HMAC webhook delivered=1 | Audit chain verified={d}\n",
            .{ rolled_back_ver, verify_res.verified_events },
        );
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "FFL1" + "PRM1" + "EVL1" + "AUD1" Zstd Archives ->
// TieredMemoryPool ("AMS1") Cold Hibernation -> Cross-Tenant Isolation Intercept +
// Single-Bit Tamper Detection (`ChecksumMismatch`) -> Brand-New Instance Cold Restore
// ============================================================================
test("Scenario 3: FFL1 + PRM1 + EVL1 + AUD1 -> AMS1 Cold Hibernation, Tamper & Cross-Tenant Isolation, Lossless Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-alpha";
        const intruder = "tenant-intruder";
        const prompt_name = "support-assistant-prompt";
        const suite_id = "suite-canary-v2-gate";
        const t0_i64: i64 = 1_768_200_000_000;

        const gate_policy = RegressionPolicy {
            k: 2,
            max_pass_drop_bps: 200,
            warn_pass_drop_bps: 50,
            max_latency_increase_bps: 2000,
            warn_latency_increase_bps: 1000,
            max_cost_increase_bps: 1500,
            warn_cost_increase_bps: 500,
        };

        let cold_frames: ColdFrameBatch = undefined;
        let orig_v2_sha256: [64]u8 = undefined;
        let orig_audit_head: [32]u8 = undefined;
        let ffl_raw_bytes: usize = 0;
        let ffl_frame_bytes: usize = 0;
        let prm_raw_bytes: usize = 0;
        let prm_frame_bytes: usize = 0;
        let evl_raw_bytes: usize = 0;
        let evl_frame_bytes: usize = 0;
        let aud_raw_bytes: usize = 0;
        let aud_frame_bytes: usize = 0;
        let ams_total_raw: usize = 0;
        let ams_total_frame: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Instance A builds state across 4 stateful hubs, exports
        // "FFL1", "PRM1", "EVL1", "AUD1", cycles Hot -> Warm -> Cold ("AMS1"),
        // and shuts down completely
        // --------------------------------------------------------------------
        {
            // 1. FeatureFlagEngine ("FFL1") with killed canary flag + active override flag
            let flags_a = FeatureFlagEngine.init(alloc)?;
            defer flags_a.deinit();

            const variants: []const VariantInput = &.{
                VariantInput { key: "v1_control", payload: "{\"prompt\":\"v1\",\"model\":\"gpt-4o-mini\"}", weight_bps: 0 },
                VariantInput { key: "v2_canary", payload: "{\"prompt\":\"v2\",\"model\":\"claude-3.7-sonnet\"}", weight_bps: BPS_SCALE },
            };
            * = flags_a.registerFlag(FlagDefinitionInput {
                flag_key: "canary_prompt_rollout",
                description: "Killed canary rollout awaiting postmortem",
                salt: "salt-canary-128a",
                default_variant_key: "v1_control",
                fallback_variant_key: "v1_control",
                rollout_bps: 5_000,
                variants: variants,
                now_ms: t0_i64,
            })?;
            * = flags_a.registerFlag(FlagDefinitionInput {
                flag_key: "rag_hybrid_search",
                description: "Active hybrid RAG search experiment",
                salt: "salt-rag-128a",
                default_variant_key: "v1_control",
                fallback_variant_key: "v1_control",
                rollout_bps: 5_000,
                variants: variants,
                now_ms: t0_i64 + 10,
            })?;
            * = flags_a.setTenantOverride("rag_hybrid_search", TenantOverrideInput {
                tenant_id: tenant,
                kind: OverrideKind.AllowVariant,
                variant_key: "v2_canary",
                reason: "alpha design partner pinned",
                updated_at_ms: t0_i64 + 20,
            })?;
            * = flags_a.emergencyKillFlag("canary_prompt_rollout", "SLA breach during 50% canary", t0_i64 + 30)?;

            // Generate exposure history for realistic Zstd compression
            let ei: usize = 0;
            while (ei < 30) {
                let d1 = flags_a.evaluate(alloc, "canary_prompt_rollout", EvalContext {
                    tenant_id: tenant,
                    tier: TenantTier.Enterprise,
                    region: "us-west",
                    now_ms: t0_i64 + 100 + (ei as i64),
                    record_exposure: true,
                })?;
                d1.deinit();
                let d2 = flags_a.evaluate(alloc, "rag_hybrid_search", EvalContext {
                    tenant_id: tenant,
                    tier: TenantTier.Enterprise,
                    region: "us-west",
                    now_ms: t0_i64 + 200 + (ei as i64),
                    record_exposure: true,
                })?;
                d2.deinit();
                ei += 1;
            }

            const ffl_bytes = flags_a.exportTenantArchive(alloc, tenant)?;
            defer alloc.free(ffl_bytes);
            const ffl_hdr = inspectFflArchiveHeader(ffl_bytes)?;
            expect(std.mem.eql(u8, &ffl_hdr.magic, FFL_MAGIC));
            expect_eq(ffl_hdr.flag_count, 2 as u32);
            expect(ffl_hdr.compressed_len < ffl_hdr.raw_len);
            ffl_raw_bytes = ffl_hdr.raw_len as usize;
            ffl_frame_bytes = ffl_bytes.len;

            // 2. PromptRegistry ("PRM1")
            let prompts_a = PromptRegistry.init(alloc);
            defer prompts_a.deinit();
            prompts_a.registerTenant(tenant)?;
            const v1 = prompts_a.publishVersion(tenant, prompt_name, "Stable prompt v1 for {{org}}", "ops", "v1", t0_i64)?;
            const v2 = prompts_a.publishVersion(tenant, prompt_name, "Canary prompt v2 for {{org}}", "ml", "v2", t0_i64 + 50)?;
            prompts_a.promoteTag(tenant, prompt_name, "prod", v1)?;
            prompts_a.promoteTag(tenant, prompt_name, "canary", v2)?;
            orig_v2_sha256 = (prompts_a.getVersion(tenant, prompt_name, v2)?).sha256_hex;

            let prm_arch = prompts_a.exportTenantArchive(alloc, tenant)?;
            defer prm_arch.deinit(alloc);
            expect(std.mem.eql(u8, prm_arch.bytes[0..4], PRM_MAGIC));
            const prm_hdr = inspectPrmArchiveHeader(prm_arch.bytes)?;
            expect_eq(prm_hdr.raw_size as usize, prm_arch.raw_size);
            prm_raw_bytes = prm_arch.raw_size;
            prm_frame_bytes = prm_arch.bytes.len;

            // 3. EvalSuiteHub ("EVL1")
            let eval_a = EvalSuiteHub.init(alloc);
            defer eval_a.deinit();
            seedCanaryEvalSuite(&eval_a, tenant, suite_id)?;
            * = eval_a.startRun(EvalRunSpec {
                run_id: "eval-v1-control",
                tenant_id: tenant,
                suite_id: suite_id,
                model_id: "gpt-4o-mini",
                prompt_version: "v1",
                created_at_ms: t0_i64 + 300,
            })?;
            * = eval_a.startRun(EvalRunSpec {
                run_id: "eval-v2-canary",
                tenant_id: tenant,
                suite_id: suite_id,
                model_id: "claude-3.7-sonnet",
                prompt_version: "v2",
                created_at_ms: t0_i64 + 400,
            })?;
            const v1_tools: [2][]const u8 = [ "fetch_context", "verify_answer" ];
            const v2_tools: [1][]const u8 = [ "fetch_context" ];
            let ti: u32 = 0;
            while (ti < 3) {
                * = eval_a.recordTrial(tenant, "eval-v1-control", EvalTrialInput {
                    case_id: "case-canary-accuracy",
                    trial_index: ti,
                    output_text: "verified_answer: deterministic baseline output",
                    tool_calls: &v1_tools,
                    latency_ms: 120,
                    prompt_tokens: 400,
                    completion_tokens: 120,
                })?;
                * = eval_a.recordTrial(tenant, "eval-v2-canary", EvalTrialInput {
                    case_id: "case-canary-accuracy",
                    trial_index: ti,
                    output_text: "degraded canary draft",
                    tool_calls: &v2_tools,
                    latency_ms: 1500,
                    prompt_tokens: 550,
                    completion_tokens: 240,
                })?;
                ti += 1;
            }
            let evl_arch = eval_a.exportTenantArchive(tenant, alloc)?;
            defer evl_arch.deinit(alloc);
            expect(std.mem.eql(u8, evl_arch.bytes[0..4], EVL_MAGIC));
            const evl_hdr = inspectEvlArchiveHeader(evl_arch.bytes)?;
            expect_eq(evl_hdr.raw_size as usize, evl_arch.raw_size);
            evl_raw_bytes = evl_arch.raw_size;
            evl_frame_bytes = evl_arch.bytes.len;

            // 4. AuditTrailHub ("AUD1")
            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();
            * = aud_a.recordEvent(tenant, AuditEventInput {
                ts_ms: t0_i64 + 500,
                category: AuditCategory.HitlDecision,
                actor_id: "canary-controller",
                action: "feature_flag.emergency_kill",
                summary: "Killed canary_prompt_rollout; credential sk-live-alpha000111222333444 redacted",
            })?;
            * = aud_a.recordEvent(tenant, AuditEventInput {
                ts_ms: t0_i64 + 600,
                category: AuditCategory.EgressRelay,
                actor_id: "webhook-dispatcher",
                action: "webhook.incident_delivered",
                summary: "Dispatched HMAC-SHA256 incident alert for canary_prompt_rollout kill-switch",
            })?;
            orig_audit_head = aud_a.tenantHeadHash(tenant)?;

            let aud_arch = aud_a.exportArchive(alloc, tenant)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            const aud_hdr = inspectAudArchiveHeader(aud_arch.bytes)?;
            expect_eq(aud_hdr.raw_size as usize, aud_arch.raw_size);
            aud_raw_bytes = aud_arch.raw_size;
            aud_frame_bytes = aud_arch.bytes.len;

            // 5. TieredMemoryPool: push all 4 archives through Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 256 * 1024,
                warm_budget_bytes: 256 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 500_000;
            * = pool_a.put(tenant, "ffl_archive", ffl_bytes, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant, "prm_archive", prm_arch.bytes, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant, "evl_archive", evl_arch.bytes, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant, "aud_archive", aud_arch.bytes, t_put, EntryPriority.High)?;

            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 4 as usize);
            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant)?;
            ams_total_raw = cold_frames.totalRawBytes();
            ams_total_frame = cold_frames.totalFrameBytes();
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 4 as usize);
        let ci: usize = 0;
        while (ci < 4) {
            expect(std.mem.eql(u8, cold_frames.frames.items[ci].frame_bytes[0..4], AMS_MAGIC));
            const hdr = inspectColdFrameHeader(cold_frames.frames.items[ci].frame_bytes)?;
            expect(std.mem.eql(u8, hdr.tenant_id, tenant));
            ci += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Cross-Tenant Isolation Intercept, Single-Bit Tamper Detection
        // (`ChecksumMismatch`) & Brand-New Instance B Lossless Cold Restore
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // 1. Cross-tenant cold frame hydration must be blocked with TenantMismatch
            expect(
                pool_b.hydrateColdFrameForTenant(
                    alloc,
                    intruder,
                    cold_frames.frames.items[0].frame_bytes,
                    600_000,
                ) == MemorySyncError.TenantMismatch,
            );

            // 2. Single-bit tamper on "AMS1" cold frame -> ChecksumMismatch
            let ams_tampered = alloc.dupe(u8, cold_frames.frames.items[0].frame_bytes)?;
            defer alloc.free(ams_tampered);
            ams_tampered[ams_tampered.len - 1] ^= 0x01;
            expect(
                pool_b.hydrateColdFrameForTenant(alloc, tenant, ams_tampered, 600_000) == MemorySyncError.ChecksumMismatch,
            );

            // 3. Hydrate all 4 valid "AMS1" cold frames into fresh pool_b
            let fi: usize = 0;
            while (fi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant,
                    cold_frames.frames.items[fi].frame_bytes,
                    600_000,
                )?;
                hsum.deinit(alloc);
                fi += 1;
            }

            let ffl_get = pool_b.get(alloc, tenant, "ffl_archive", 600_100)?;
            defer ffl_get.deinit(alloc);
            let prm_get = pool_b.get(alloc, tenant, "prm_archive", 600_100)?;
            defer prm_get.deinit(alloc);
            let evl_get = pool_b.get(alloc, tenant, "evl_archive", 600_100)?;
            defer evl_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant, "aud_archive", 600_100)?;
            defer aud_get.deinit(alloc);

            // 4. Single-bit tamper detection (`ChecksumMismatch`) on "FFL1", "PRM1", "EVL1", "AUD1"
            {
                let ffl_bad = alloc.dupe(u8, ffl_get.payload)?;
                defer alloc.free(ffl_bad);
                ffl_bad[FFL_HEADER_SIZE + 2] ^= 0x01;
                expect(inspectFflArchiveHeader(ffl_bad) == error.ChecksumMismatch);

                let prm_bad = alloc.dupe(u8, prm_get.payload)?;
                defer alloc.free(prm_bad);
                prm_bad[prm_bad.len - 2] ^= 0x01;
                let prm_tmp = PromptRegistry.init(alloc);
                defer prm_tmp.deinit();
                expect(prm_tmp.importTenantArchive(tenant, prm_bad, false) == PromptError.ChecksumMismatch);

                let evl_bad = alloc.dupe(u8, evl_get.payload)?;
                defer alloc.free(evl_bad);
                evl_bad[evl_bad.len - 2] ^= 0x01;
                let evl_tmp = EvalSuiteHub.init(alloc);
                defer evl_tmp.deinit();
                expect(evl_tmp.importTenantArchive(tenant, evl_bad) == EvalError.ChecksumMismatch);

                let aud_bad = alloc.dupe(u8, aud_get.payload)?;
                defer alloc.free(aud_bad);
                aud_bad[aud_bad.len - 2] ^= 0x01;
                let aud_tmp = AuditTrailHub.init(alloc);
                defer aud_tmp.deinit();
                expect(aud_tmp.importArchive(tenant, aud_bad, false) == AuditError.ChecksumMismatch);
            }

            // 5. Restore FeatureFlagEngine ("FFL1") and verify KillSwitchGlobal + override + restoreFlag continuation
            let flags_b = FeatureFlagEngine.init(alloc)?;
            defer flags_b.deinit();
            const ffl_rep = flags_b.importArchive(ffl_get.payload)?;
            expect_eq(ffl_rep.flags_restored, 2 as usize);
            expect_eq(ffl_rep.overrides_restored, 1 as usize);
            expect_eq(ffl_rep.exposure_events_restored, 60 as usize);

            // Killed flag remains killed after cold restore!
            {
                let dk = flags_b.evaluate(alloc, "canary_prompt_rollout", EvalContext {
                    tenant_id: tenant,
                    tier: TenantTier.Enterprise,
                    now_ms: t0_i64 + 10_000,
                    record_exposure: false,
                })?;
                defer dk.deinit();
                expect(std.mem.eql(u8, dk.variant_key, "v1_control"));
                expect_eq(dk.reason, EvalReason.KillSwitchGlobal);
                expect(dk.is_fallback);
            }
            // Active tenant override on rag_hybrid_search remains intact!
            {
                let do_v = flags_b.evaluate(alloc, "rag_hybrid_search", EvalContext {
                    tenant_id: tenant,
                    tier: TenantTier.Enterprise,
                    now_ms: t0_i64 + 10_001,
                    record_exposure: false,
                })?;
                defer do_v.deinit();
                expect(std.mem.eql(u8, do_v.variant_key, "v2_canary"));
                expect_eq(do_v.reason, EvalReason.TenantOverride);
            }
            // Post-restore continuation: restoreFlag resumes normal rollout evaluation
            * = flags_b.restoreFlag("canary_prompt_rollout", t0_i64 + 10_005)?;
            {
                let dr = flags_b.evaluate(alloc, "canary_prompt_rollout", EvalContext {
                    tenant_id: tenant,
                    tier: TenantTier.Enterprise,
                    now_ms: t0_i64 + 10_006,
                    record_exposure: false,
                })?;
                defer dr.deinit();
                expect(dr.reason != EvalReason.KillSwitchGlobal);
            }

            // 6. Restore PromptRegistry ("PRM1") with cross-tenant block & SHA-256 verification
            let prompts_b = PromptRegistry.init(alloc);
            defer prompts_b.deinit();
            expect(prompts_b.importTenantArchive(intruder, prm_get.payload, false) == PromptError.TenantMismatch);
            const prm_rep = prompts_b.importTenantArchive(tenant, prm_get.payload, false)?;
            expect_eq(prm_rep.prompt_count, 1 as usize);
            expect_eq(prm_rep.version_count, 2 as usize);
            expect_eq(prompts_b.getTagVersion(tenant, prompt_name, "prod")?, 1 as u32);
            expect_eq(prompts_b.getTagVersion(tenant, prompt_name, "canary")?, 2 as u32);
            expect(std.mem.eql(u8, &(prompts_b.getVersion(tenant, prompt_name, 2)?).sha256_hex, &orig_v2_sha256));

            // 7. Restore EvalSuiteHub ("EVL1") with cross-tenant block & compareRuns re-verification
            let eval_b = EvalSuiteHub.init(alloc);
            defer eval_b.deinit();
            expect(eval_b.importTenantArchive(intruder, evl_get.payload) == EvalError.TenantMismatch);
            const evl_rep = eval_b.importTenantArchive(tenant, evl_get.payload)?;
            expect_eq(evl_rep.suites_restored, 1 as usize);
            expect_eq(evl_rep.runs_restored, 2 as usize);
            expect_eq(evl_rep.trials_restored, 6 as usize);

            let cmp_b = eval_b.compareRuns(tenant, "eval-v1-control", "eval-v2-canary", gate_policy, alloc)?;
            defer cmp_b.deinit(alloc);
            expect(cmp_b.verdict == RegressionVerdict.BlockRelease);

            // 8. Restore AuditTrailHub ("AUD1") with cross-tenant block, head_hash match & post-restore append
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            expect(aud_b.importArchive(intruder, aud_get.payload, false) == AuditError.TenantMismatch);
            const aud_rep = aud_b.importArchive(tenant, aud_get.payload, false)?;
            expect(aud_rep.ok);
            expect_eq(aud_rep.verified_events, 2 as usize);

            const verify_b = aud_b.verifyTenantChain(tenant)?;
            expect(verify_b.ok);
            expect(hashEql(verify_b.head_hash, orig_audit_head));

            const ev0 = aud_b.getEvent(tenant, 0)?;
            expect(containsSubstr(ev0.summary, REDACTED_MARKER));
            expect(!containsSubstr(ev0.summary, "sk-live-alpha000111222333444"));

            // Post-restore continuation: append new audit event to restored hash chain
            * = aud_b.recordEvent(tenant, AuditEventInput {
                ts_ms: t0_i64 + 10_010,
                category: AuditCategory.HitlDecision,
                actor_id: "canary-controller",
                action: "feature_flag.restored_after_cold_hydration",
                summary: "Restored canary_prompt_rollout on brand-new Instance B after postmortem",
            })?;
            const verify_b2 = aud_b.verifyTenantChain(tenant)?;
            expect(verify_b2.ok);
            expect_eq(verify_b2.verified_events, 3 as usize);
        }

        const ffl_ratio = (ffl_raw_bytes as f64) / (ffl_frame_bytes as f64);
        const prm_ratio = (prm_raw_bytes as f64) / (prm_frame_bytes as f64);
        const evl_ratio = (evl_raw_bytes as f64) / (evl_frame_bytes as f64);
        const aud_ratio = (aud_raw_bytes as f64) / (aud_frame_bytes as f64);
        const combined_raw = ffl_raw_bytes + prm_raw_bytes + evl_raw_bytes + aud_raw_bytes;
        const combined_ratio = (combined_raw as f64) / (ams_total_frame as f64);
        std.debug.print(
            "[Batch 128a S3] FFL1: {d}B->{d}B ({d:.2}x), PRM1: {d}B->{d}B ({d:.2}x), EVL1: {d}B->{d}B ({d:.2}x), AUD1: {d}B->{d}B ({d:.2}x) | AMS1-Cold: {d}B->{d}B (end-to-end {d:.2}x)\n",
            .{ ffl_raw_bytes, ffl_frame_bytes, ffl_ratio, prm_raw_bytes, prm_frame_bytes, prm_ratio, evl_raw_bytes, evl_frame_bytes, evl_ratio, aud_raw_bytes, aud_frame_bytes, aud_ratio, ams_total_raw, ams_total_frame, combined_ratio },
        );
    }

    expect(gpa.deinit() == .ok);
});
