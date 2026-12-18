// Multi-Region Data-Residency Compliant LLM Model Routing & Cascading Fallback
// Full-Stack Zero-Leak E2E Test (Batch 132a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified GDPR/multi-region LLM routing,
// feature-flag strategy governance, dual-dimension rate-shielding, micro-USD prepaid
// billing, OTLP/JSON telemetry, SHA-256 compliance audit trail & Zstd tiered cold-hibernation
// pipeline under a single `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-model-router  — Multi-region DataResidency (EU/US/CN/APAC/Local), capability
//                                 bitmask filtering (`CAP_TOOL_CALL | CAP_JSON_SCHEMA`), Pareto
//                                 vs CheapestQualified ranking, ordered fallback chain, EMA
//                                 latency tracking, 3-state circuit breaker & "MRT1" Zstd archive
//   2. @cap/agent-feature-flags — Deterministic sticky strategy rollout (`BalancedPareto` vs
//                                 `CheapestQualified`) with tenant targeting rules
//   3. @cap/agent-rate-shield   — Dual-dimension RPM/TPM pre-reserve, BYOK/shared key routing,
//                                 post-call reconcile & "RSH1" Zstd archive
//   4. @cap/agent-billing-ledger— 64-bit integer micro-USD prepaid ledger, `holdEstimate` /
//                                 `settleHold` anti-overselling & "BLG1" Zstd archive
//   5. @cap/agent-telemetry-hub — LlmCall span recording & OTLP/JSON (`resourceSpans`) export
//   6. @cap/agent-audit-trail   — Tamper-evident SHA-256 compliance hash chain & "AUD1" archive
//   7. @cap/agent-memory-sync   — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. FeatureFlagEngine strategy rollout (`BalancedPareto` vs `CheapestQualified`) ->
//      ModelRouter.routeAndPlanFallback (`CAP_TOOL_CALL | CAP_JSON_SCHEMA` + `EU` GDPR residency)
//      -> BillingLedgerHub.holdEstimate + RateShieldHub.acquire -> recordOutcome EMA update +
//      TelemetryHub OTLP/JSON export + settleHold exact micro-USD settlement
//   2. Primary EU model consecutive failures -> `CircuitOpen` -> automatic cascading failover to
//      secondary EU model (verifying US models remain strictly excluded with ResidencyViolation
//      even during outage, and all compliant EU models tripped returns `NoQualifiedModel` with
//      zero OOB) + AuditTrailHub SHA-256 tamper-evident compliance audit chain
//   3. Multi-tenant "MRT1" + "RSH1" + "BLG1" + "AUD1" Zstd archives via TieredMemoryPool ("AMS1")
//      -> cross-tenant isolation intercept (`TenantMismatch`) + single-bit tamper detection
//      (`ChecksumMismatch`) -> cold restore into brand-new instances verifying 100% lossless
//      model health/residency/rate-limit/ledger/audit continuation & 0 bytes leaked

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    MRT_MAGIC,
    MRT_HEADER_SIZE,
    CAP_TOOL_CALL,
    CAP_VISION,
    CAP_REASONING,
    CAP_JSON_SCHEMA,
    CAP_PROMPT_CACHE,
    CAP_STREAMING,
    REGION_MASK_US,
    REGION_MASK_EU,
    REGION_MASK_ALL,
    ModelRouterError,
    DataResidency,
    ModelHealth,
    RoutingStrategy,
    ExclusionReason,
    ModelRouterConfig,
    ModelProfileInput,
    TenantPolicyInput,
    RouteRequest,
    OutcomeInput,
    ModelRouter,
    inspectArchiveHeader as inspectMrtArchiveHeader,
} from "@cap/agent-model-router";

import {
    BPS_SCALE as FFL_BPS_SCALE,
    TenantTier as FflTenantTier,
    MatchOp,
    EvalContext,
    VariantInput,
    RuleConditionInput,
    TargetingRuleInput,
    FlagDefinitionInput,
    FeatureFlagEngine,
} from "@cap/agent-feature-flags";

import {
    RSH_MAGIC,
    PROVIDER_ANTHROPIC,
    PROVIDER_OPENAI,
    KeyTier,
    RateLimitHeaders,
    KeyPoolConfig,
    TenantLimitConfig,
    AcquireRequest,
    RateShieldHub,
    inspectArchiveHeader as inspectRshArchiveHeader,
} from "@cap/agent-rate-shield";

import {
    BLG_MAGIC,
    BLG_HEADER_SIZE,
    MICRO_USD_PER_USD,
    BPS_BASE as BLG_BPS_BASE,
    BillingError,
    AlertKind,
    ModelPriceInput,
    TokenUsageInput,
    TenantAccountConfig,
    BillingLedgerHub,
    inspectArchiveHeader as inspectBlgArchiveHeader,
} from "@cap/agent-billing-ledger";

import {
    SpanKind,
    SpanStatus,
    SpanInput,
    TelemetryHub,
} from "@cap/agent-telemetry-hub";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditArchive,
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

fn parseStrategyPayload(payload: []const u8): RoutingStrategy {
    if (std.mem.eql(u8, payload, "cheapest_qualified")) {
        return RoutingStrategy.CheapestQualified;
    }
    return RoutingStrategy.BalancedPareto;
}

fn seedComplianceModelCatalog(router: *ModelRouter, now_ms: i64): void! {
    // 1. Primary EU high-quality model (Anthropic Frankfurt EU)
    router.registerModel(ModelProfileInput {
        model_id: "claude-sonnet-4-eu",
        provider: PROVIDER_ANTHROPIC,
        display_name: "Claude Sonnet 4 (EU Frankfurt)",
        capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA | CAP_REASONING | CAP_PROMPT_CACHE | CAP_STREAMING,
        max_context_tokens: 200_000,
        max_output_tokens: 16_384,
        input_price_micro_usd_per_m: 3_000_000,
        output_price_micro_usd_per_m: 15_000_000,
        cached_input_price_micro_usd_per_m: 300_000,
        quality_score: 9_800,
        residency: DataResidency.EU,
        initial_latency_ms: 260,
        enabled: true,
        now_ms: now_ms,
    })?;

    // 2. Secondary EU cost-efficient model (OpenAI EU Sweden)
    router.registerModel(ModelProfileInput {
        model_id: "gpt-4o-mini-eu",
        provider: PROVIDER_OPENAI,
        display_name: "GPT-4o Mini (EU Sweden)",
        capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA | CAP_PROMPT_CACHE | CAP_STREAMING,
        max_context_tokens: 128_000,
        max_output_tokens: 16_384,
        input_price_micro_usd_per_m: 400_000,
        output_price_micro_usd_per_m: 1_600_000,
        cached_input_price_micro_usd_per_m: 200_000,
        quality_score: 7_200,
        residency: DataResidency.EU,
        initial_latency_ms: 480,
        enabled: true,
        now_ms: now_ms,
    })?;

    // 3. EU legacy model WITHOUT CAP_JSON_SCHEMA (must be excluded by capability mask)
    router.registerModel(ModelProfileInput {
        model_id: "eu-legacy-text",
        provider: PROVIDER_OPENAI,
        display_name: "EU Legacy Text (No JSON Schema)",
        capabilities: CAP_TOOL_CALL | CAP_STREAMING,
        max_context_tokens: 64_000,
        max_output_tokens: 4_096,
        input_price_micro_usd_per_m: 100_000,
        output_price_micro_usd_per_m: 200_000,
        cached_input_price_micro_usd_per_m: 50_000,
        quality_score: 7_000,
        residency: DataResidency.EU,
        initial_latency_ms: 150,
        enabled: true,
        now_ms: now_ms,
    })?;

    // 4. US flagship model — strictly forbidden for EU GDPR tenants even during EU outage!
    router.registerModel(ModelProfileInput {
        model_id: "claude-sonnet-4-us",
        provider: PROVIDER_ANTHROPIC,
        display_name: "Claude Sonnet 4 (US East)",
        capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA | CAP_REASONING | CAP_VISION | CAP_PROMPT_CACHE,
        max_context_tokens: 200_000,
        max_output_tokens: 16_384,
        input_price_micro_usd_per_m: 2_500_000,
        output_price_micro_usd_per_m: 12_000_000,
        cached_input_price_micro_usd_per_m: 250_000,
        quality_score: 9_800,
        residency: DataResidency.US,
        initial_latency_ms: 210,
        enabled: true,
        now_ms: now_ms,
    })?;

    // 5. US ultra-cheap model — also forbidden for EU GDPR tenants
    router.registerModel(ModelProfileInput {
        model_id: "gpt-4o-mini-us",
        provider: PROVIDER_OPENAI,
        display_name: "GPT-4o Mini (US West)",
        capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA | CAP_PROMPT_CACHE,
        max_context_tokens: 128_000,
        max_output_tokens: 16_384,
        input_price_micro_usd_per_m: 150_000,
        output_price_micro_usd_per_m: 600_000,
        cached_input_price_micro_usd_per_m: 75_000,
        quality_score: 8_300,
        residency: DataResidency.US,
        initial_latency_ms: 180,
        enabled: true,
        now_ms: now_ms,
    })?;
}

fn seedBillingPrices(billing: *BillingLedgerHub, now_ms: u64): void! {
    billing.upsertModelPrice(ModelPriceInput {
        model_id: "claude-sonnet-4-eu",
        input_per_1m_micro_usd: 3_000_000,
        cached_input_per_1m_micro_usd: 300_000,
        output_per_1m_micro_usd: 15_000_000,
        reasoning_per_1m_micro_usd: 15_000_000,
        effective_from_ms: now_ms,
    })?;
    billing.upsertModelPrice(ModelPriceInput {
        model_id: "gpt-4o-mini-eu",
        input_per_1m_micro_usd: 400_000,
        cached_input_per_1m_micro_usd: 200_000,
        output_per_1m_micro_usd: 1_600_000,
        reasoning_per_1m_micro_usd: 0,
        effective_from_ms: now_ms,
    })?;
    billing.upsertModelPrice(ModelPriceInput {
        model_id: "claude-sonnet-4-us",
        input_per_1m_micro_usd: 2_500_000,
        cached_input_per_1m_micro_usd: 250_000,
        output_per_1m_micro_usd: 12_000_000,
        reasoning_per_1m_micro_usd: 12_000_000,
        effective_from_ms: now_ms,
    })?;
}

// ============================================================================
// Scenario 1:
// FeatureFlagEngine Strategy Rollout (`BalancedPareto` vs `CheapestQualified`) ->
// ModelRouter.routeAndPlanFallback (`CAP_TOOL_CALL | CAP_JSON_SCHEMA` + `EU` GDPR) ->
// BillingLedgerHub.holdEstimate + RateShieldHub.acquire -> recordOutcome EMA +
// TelemetryHub OTLP/JSON Export + settleHold Exact Micro-USD Settlement
// ============================================================================
test("Scenario 1: FeatureFlag Strategy Rollout -> EU GDPR ModelRouter -> BillingHold + RateShield -> EMA + OTLP/JSON + Settle", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_eu_ent = "tenant-eu-gdpr-ent";
        const tenant_eu_opt = "tenant-eu-gdpr-opt";
        const flag_key = "llm_routing_strategy_rollout";
        const trace_id = "trace-mrt-132a-eu-001";
        const t0_ms: u64 = 1_772_000_000_000;
        const t0_i64: i64 = 1_772_000_000_000;

        // 1. FeatureFlagEngine: grayscale rollout selecting `BalancedPareto` vs `CheapestQualified`
        //    - Enterprise tier targeted to `balanced_pareto`
        //    - Free/Pro cost-optimized EU tenants routed to `cheapest_qualified` via 100% rollout
        let flags = FeatureFlagEngine.init(alloc)?;
        defer flags.deinit();

        const strategy_variants: []const VariantInput = &.{
            VariantInput {
                key: "balanced_pareto",
                payload: "balanced_pareto",
                weight_bps: 0,
                description: "Pareto quality/latency/cost balanced strategy",
            },
            VariantInput {
                key: "cheapest_qualified",
                payload: "cheapest_qualified",
                weight_bps: FFL_BPS_SCALE,
                description: "Lowest cost among EU GDPR & capability qualified models",
            },
        };
        const ent_conditions: []const RuleConditionInput = &.{
            RuleConditionInput {
                attr_key: "tier",
                op: MatchOp.Equals,
                value: "enterprise",
            },
        };

        * = flags.registerFlag(FlagDefinitionInput {
            flag_key: flag_key,
            description: "Multi-tenant LLM routing strategy grayscale rollout",
            salt: "mrt-strategy-salt-2026",
            default_variant_key: "balanced_pareto",
            fallback_variant_key: "balanced_pareto",
            rollout_bps: FFL_BPS_SCALE,
            variants: strategy_variants,
            now_ms: t0_i64,
        })?;
        * = flags.addTargetingRule(flag_key, TargetingRuleInput {
            rule_id: "rule-ent-pareto",
            priority: 10,
            serve_variant_key: "balanced_pareto",
            rollout_bps: FFL_BPS_SCALE,
            conditions: ent_conditions,
        }, t0_i64 + 10)?;

        let dec_ent = flags.evaluate(alloc, flag_key, EvalContext {
            tenant_id: tenant_eu_ent,
            tier: FflTenantTier.Enterprise,
            region: "eu-central",
            now_ms: t0_i64 + 100,
            record_exposure: true,
        })?;
        defer dec_ent.deinit();
        expect(std.mem.eql(u8, dec_ent.variant_key, "balanced_pareto"));
        const strat_ent = parseStrategyPayload(dec_ent.payload);
        expect(strat_ent == RoutingStrategy.BalancedPareto);

        let dec_opt = flags.evaluate(alloc, flag_key, EvalContext {
            tenant_id: tenant_eu_opt,
            tier: FflTenantTier.Pro,
            region: "eu-central",
            now_ms: t0_i64 + 120,
            record_exposure: true,
        })?;
        defer dec_opt.deinit();
        expect(std.mem.eql(u8, dec_opt.variant_key, "cheapest_qualified"));
        const strat_opt = parseStrategyPayload(dec_opt.payload);
        expect(strat_opt == RoutingStrategy.CheapestQualified);

        // 2. ModelRouter: register 5 multi-region models & enforce EU GDPR residency policies
        let router = ModelRouter.init(alloc)?;
        defer router.deinit();
        seedComplianceModelCatalog(&router, t0_i64)?;

        router.upsertTenantPolicy(TenantPolicyInput {
            tenant_id: tenant_eu_ent,
            allowed_residency_mask: REGION_MASK_EU,
            default_strategy: RoutingStrategy.BalancedPareto,
            default_max_cost_micro_usd: 2_000_000,
            allow_degraded_fallback: true,
            now_ms: t0_i64 + 200,
        })?;
        router.upsertTenantPolicy(TenantPolicyInput {
            tenant_id: tenant_eu_opt,
            allowed_residency_mask: REGION_MASK_EU,
            default_strategy: RoutingStrategy.CheapestQualified,
            default_max_cost_micro_usd: 2_000_000,
            allow_degraded_fallback: true,
            now_ms: t0_i64 + 210,
        })?;

        // Route for Enterprise EU tenant (`BalancedPareto` + `CAP_TOOL_CALL | CAP_JSON_SCHEMA`)
        let plan_ent = router.routeAndPlanFallback(alloc, RouteRequest {
            tenant_id: tenant_eu_ent,
            strategy: strat_ent,
            required_capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA,
            estimated_input_tokens: 100_000,
            estimated_output_tokens: 10_000,
            estimated_cached_tokens: 50_000,
            max_cost_micro_usd: 1_000_000,
            max_fallback_count: 3,
            now_ms: t0_i64 + 300,
        })?;
        defer plan_ent.deinit();

        expect(plan_ent.strategy_used == RoutingStrategy.BalancedPareto);
        expect_eq(plan_ent.candidates.len, 2 as usize);
        expect_eq(plan_ent.fallbackCount(), 1 as usize);
        expect_eq(plan_ent.excluded.len, 3 as usize); // 2 US models + 1 EU legacy model missing JSON_SCHEMA

        // Verify all selected candidates are strictly EU
        let ci: usize = 0;
        while (ci < plan_ent.candidates.len) {
            expect(plan_ent.candidates[ci].residency == DataResidency.EU);
            ci += 1;
        }
        // BalancedPareto picks `claude-sonnet-4-eu` as primary and `gpt-4o-mini-eu` as fallback
        expect(std.mem.eql(u8, plan_ent.primary().model_id, "claude-sonnet-4-eu"));
        expect(std.mem.eql(u8, plan_ent.candidates[1].model_id, "gpt-4o-mini-eu"));

        // Verify exclusion audit reasons: 2 ResidencyViolation (US) + 1 MissingCapabilities (eu-legacy-text)
        let res_blocks: usize = 0;
        let cap_blocks: usize = 0;
        let ei: usize = 0;
        while (ei < plan_ent.excluded.len) {
            if (plan_ent.excluded[ei].reason == ExclusionReason.ResidencyViolation) {
                expect(plan_ent.excluded[ei].residency == DataResidency.US);
                res_blocks += 1;
            } else if (plan_ent.excluded[ei].reason == ExclusionReason.MissingCapability) {
                expect(std.mem.eql(u8, plan_ent.excluded[ei].model_id, "eu-legacy-text"));
                cap_blocks += 1;
            }
            ei += 1;
        }
        expect_eq(res_blocks, 2 as usize);
        expect_eq(cap_blocks, 1 as usize);

        // Route for Pro Cost-Optimized EU tenant (`CheapestQualified`) -> picks `gpt-4o-mini-eu` primary!
        let plan_opt = router.routeAndPlanFallback(alloc, RouteRequest {
            tenant_id: tenant_eu_opt,
            strategy: strat_opt,
            required_capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA,
            estimated_input_tokens: 100_000,
            estimated_output_tokens: 10_000,
            estimated_cached_tokens: 50_000,
            max_cost_micro_usd: 1_000_000,
            max_fallback_count: 3,
            now_ms: t0_i64 + 310,
        })?;
        defer plan_opt.deinit();
        expect(plan_opt.strategy_used == RoutingStrategy.CheapestQualified);
        expect(std.mem.eql(u8, plan_opt.primary().model_id, "gpt-4o-mini-eu"));
        expect(std.mem.eql(u8, plan_opt.candidates[1].model_id, "claude-sonnet-4-eu"));
        expect(plan_opt.primary().estimated_cost_micro_usd < plan_ent.primary().estimated_cost_micro_usd);

        // 3. BillingLedgerHub.holdEstimate + RateShieldHub.acquire for the routed Enterprise EU model
        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();
        seedBillingPrices(&billing, t0_ms)?;
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant_eu_ent,
            initial_balance_micro_usd: 5 * MICRO_USD_PER_USD, // $5.00
            credit_limit_micro_usd: 1 * MICRO_USD_PER_USD,
            rate_bps: BLG_BPS_BASE, // 10,000 = 100% list price
            low_balance_threshold_micro_usd: 500_000,
            created_at_ms: t0_ms,
        })?;

        let shield = RateShieldHub.init(alloc);
        defer shield.deinit();
        shield.registerKey(KeyPoolConfig {
            key_id: "anth-eu-byok-1",
            provider: PROVIDER_ANTHROPIC,
            owner_tenant_id: tenant_eu_ent,
            weight: 100,
            rpm_limit: 120,
            tpm_limit: 2_000_000,
            initial_concurrency: 12,
            min_concurrency: 2,
            max_concurrency: 64,
        }, t0_ms)?;
        shield.registerTenantLimit(TenantLimitConfig {
            tenant_id: tenant_eu_ent,
            provider: PROVIDER_ANTHROPIC,
            rpm_limit: 120,
            tpm_limit: 1_500_000,
            allow_shared_fallback: true,
        }, t0_ms)?;

        const primary_model = plan_ent.primary().model_id;
        const primary_provider = plan_ent.primary().provider;
        const est_hold_micro: i64 = (plan_ent.primary().estimated_cost_micro_usd + 100_000) as i64;

        const hold_rec = billing.holdEstimate(
            tenant_eu_ent,
            "hold-eu-route-001",
            "idem-hold-eu-route-001",
            "eu-compliance-agent",
            primary_model,
            est_hold_micro,
            t0_ms + 350,
            60_000,
        )?;
        expect(!hold_rec.idempotent_replay);
        expect_eq(hold_rec.held_after_micro_usd, est_hold_micro);

        const grant = shield.acquire(AcquireRequest {
            tenant_id: tenant_eu_ent,
            provider: primary_provider,
            estimated_tokens: 120_000,
            now_ms: t0_ms + 360,
            prefer_byok: true,
        })?;
        expect(grant.key_tier == KeyTier.Byok);
        expect(std.mem.eql(u8, grant.key_id, "anth-eu-byok-1"));

        // 4. Execution completes -> exact micro-USD settleHold + RateShield reconcile + ModelRouter EMA + TelemetryHub OTLP/JSON
        //    Exact cost on claude-sonnet-4-eu ($3/1M uncached in, $0.30/1M cached in, $15/1M out):
        //      uncached input: 50,000 *  3,000,000 / 1M = 150,000 u$
        //      cached input:   50,000 *    300,000 / 1M =  15,000 u$
        //      output:         10,000 * 15,000,000 / 1M = 150,000 u$
        //      total = 315,000 u$ (matches ModelRouter.estimateRequestCostMicroUsd 100%!)
        expect_eq(plan_ent.primary().estimated_cost_micro_usd, 315_000 as u64);
        const settle_rec = billing.settleHold(
            tenant_eu_ent,
            "hold-eu-route-001",
            "idem-settle-eu-route-001",
            TokenUsageInput {
                model_id: primary_model,
                agent_id: "eu-compliance-agent",
                input_tokens: 50_000,
                cached_input_tokens: 50_000,
                output_tokens: 10_000,
                reasoning_tokens: 0,
                tool_name: "",
                tool_calls: 0,
                tool_payload_kb: 0,
            },
            t0_ms + 980,
            "EU GDPR compliant LLM route settlement",
        )?;
        expect(!settle_rec.idempotent_replay);
        expect_eq(settle_rec.actual_cost_micro_usd, 315_000);
        expect_eq(settle_rec.released_excess_micro_usd, 100_000);
        expect_eq(settle_rec.held_after_micro_usd, 0);
        expect_eq(settle_rec.balance_after_micro_usd, (5 * MICRO_USD_PER_USD) - 315_000);
        expect(settle_rec.alert == AlertKind.None);

        const rsh_rec = shield.reconcile(
            grant.lease_id,
            110_000,
            200,
            620,
            RateLimitHeaders {},
            t0_ms + 985,
        )?;
        expect_eq(rsh_rec.tokens_refunded, 10_000 as u64);

        // Update ModelRouter EMA latency (initial=260ms, sample=620ms, alpha=2500bps -> 260*0.75 + 620*0.25 = 350ms)
        const outcome = router.recordOutcome(OutcomeInput {
            tenant_id: tenant_eu_ent,
            model_id: primary_model,
            success: true,
            latency_ms: 620,
            actual_cost_micro_usd: settle_rec.actual_cost_micro_usd as u64,
            now_ms: t0_i64 + 990,
        })?;
        expect(outcome.previous_health == ModelHealth.Healthy);
        expect(outcome.current_health == ModelHealth.Healthy);
        expect_eq(outcome.ema_latency_ms, 350 as u32);
        expect(!outcome.tripped_circuit);

        // Record span in TelemetryHub & verify OTLP/JSON export
        let tel = TelemetryHub.init(alloc);
        defer tel.deinit();
        * = tel.recordSpan(SpanInput {
            tenant_id: tenant_eu_ent,
            trace_id: trace_id,
            span_id: "span-mrt-eu-primary-1",
            kind: SpanKind.LlmCall,
            name: "model_router.eu.claude-sonnet-4-eu.balanced_pareto",
            start_ms: t0_ms + 360,
            duration_ms: 620,
            input_tokens: 150_000,
            output_tokens: 10_000,
            status: SpanStatus.Ok,
        })?;

        const otlp_json = tel.exportTraceOtlpJson(tenant_eu_ent, trace_id, alloc)?;
        defer alloc.free(otlp_json);
        expect(containsSubstr(otlp_json, "\"resourceSpans\""));
        expect(containsSubstr(otlp_json, trace_id));
        expect(containsSubstr(otlp_json, "claude-sonnet-4-eu"));
        expect(containsSubstr(otlp_json, "balanced_pareto"));

        // Verify router tenant stats reflect exact cost & residency blocks
        let tstats = router.getTenantStats(alloc, tenant_eu_ent)?;
        defer tstats.deinit();
        expect_eq(tstats.route_requests, 1 as u64);
        expect_eq(tstats.residency_blocks, 2 as u64);
        expect_eq(tstats.outcomes_recorded, 1 as u64);
        expect_eq(tstats.total_actual_cost_micro_usd, 315_000 as u64);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Primary EU Model Consecutive Failures -> `CircuitOpen` -> Automatic Cascading
// Failover to Secondary EU Model (US Models Strictly Excluded Even During Outage)
// -> All EU Models Tripped Returns `NoQualifiedModel` Zero-OOB -> AuditTrailHub
// SHA-256 Tamper-Evident Compliance Audit Trail
// ============================================================================
test("Scenario 2: Primary EU CircuitOpen -> Automatic EU Cascading Failover -> NoQualifiedModel + SHA-256 Compliance Audit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_eu = "tenant-eu-bank-gdpr";
        const t0_i64: i64 = 1_772_100_000_000;

        let router = ModelRouter.initWithConfig(alloc, ModelRouterConfig {
            degraded_failure_threshold: 1,
            circuit_failure_threshold: 3,
            circuit_cooldown_ms: 60_000,
        })?;
        defer router.deinit();
        seedComplianceModelCatalog(&router, t0_i64)?;

        router.upsertTenantPolicy(TenantPolicyInput {
            tenant_id: tenant_eu,
            allowed_residency_mask: REGION_MASK_EU,
            default_strategy: RoutingStrategy.BalancedPareto,
            allow_degraded_fallback: true,
            now_ms: t0_i64 + 100,
        })?;

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        // 1. Baseline plan selects `claude-sonnet-4-eu` primary, `gpt-4o-mini-eu` fallback
        {
            let p0 = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: tenant_eu,
                required_capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA,
                estimated_input_tokens: 20_000,
                estimated_output_tokens: 2_000,
                now_ms: t0_i64 + 200,
            })?;
            defer p0.deinit();
            expect(std.mem.eql(u8, p0.primary().model_id, "claude-sonnet-4-eu"));
            expect(std.mem.eql(u8, p0.candidates[1].model_id, "gpt-4o-mini-eu"));
        }

        // 2. Primary EU model (`claude-sonnet-4-eu`) suffers 3 consecutive 503 upstream failures -> CircuitOpen!
        const f1 = router.recordOutcome(OutcomeInput {
            tenant_id: tenant_eu,
            model_id: "claude-sonnet-4-eu",
            success: false,
            latency_ms: 4_500,
            now_ms: t0_i64 + 1_000,
        })?;
        expect(f1.current_health == ModelHealth.Degraded);
        expect(!f1.tripped_circuit);

        const f2 = router.recordOutcome(OutcomeInput {
            tenant_id: tenant_eu,
            model_id: "claude-sonnet-4-eu",
            success: false,
            latency_ms: 5_000,
            now_ms: t0_i64 + 2_000,
        })?;
        expect(f2.current_health == ModelHealth.Degraded);
        expect(!f2.tripped_circuit);

        const f3 = router.recordOutcome(OutcomeInput {
            tenant_id: tenant_eu,
            model_id: "claude-sonnet-4-eu",
            success: false,
            latency_ms: 5_500,
            now_ms: t0_i64 + 3_000,
        })?;
        expect(f3.previous_health == ModelHealth.Degraded);
        expect(f3.current_health == ModelHealth.CircuitOpen);
        expect(f3.tripped_circuit);
        expect_eq(f3.consecutive_failures, 3 as u32);

        // Audit the circuit-open event (also exercising automatic credential redaction)
        * = audit.recordEvent(tenant_eu, AuditEventInput {
            ts_ms: t0_i64 + 3_010,
            category: AuditCategory.EgressRelay,
            actor_id: "model-router-engine",
            action: "model.circuit_opened",
            summary: "Primary EU model claude-sonnet-4-eu tripped CircuitOpen after 3 consecutive failures (api_key=sk-ant-eu-secret-998877665544332211)",
        })?;

        // 3. Next route automatically cascades to secondary EU model (`gpt-4o-mini-eu`),
        //    while non-EU US models (`claude-sonnet-4-us`, `gpt-4o-mini-us`) remain STRICTLY excluded!
        {
            let p_failover = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: tenant_eu,
                required_capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA,
                estimated_input_tokens: 20_000,
                estimated_output_tokens: 2_000,
                now_ms: t0_i64 + 4_000,
            })?;
            defer p_failover.deinit();

            expect_eq(p_failover.candidates.len, 1 as usize);
            expect(std.mem.eql(u8, p_failover.primary().model_id, "gpt-4o-mini-eu"));
            expect(p_failover.primary().residency == DataResidency.EU);
            expect(p_failover.primary().health == ModelHealth.Healthy);

            // Confirm `claude-sonnet-4-eu` excluded for CircuitOpen AND both US models excluded for ResidencyViolation
            let found_circuit_open = false;
            let us_residency_blocks: usize = 0;
            let xi: usize = 0;
            while (xi < p_failover.excluded.len) {
                const ex = &p_failover.excluded[xi];
                if (std.mem.eql(u8, ex.model_id, "claude-sonnet-4-eu")) {
                    expect(ex.reason == ExclusionReason.CircuitOpen);
                    found_circuit_open = true;
                } else if (ex.residency == DataResidency.US) {
                    expect(ex.reason == ExclusionReason.ResidencyViolation);
                    us_residency_blocks += 1;
                }
                xi += 1;
            }
            expect(found_circuit_open);
            expect_eq(us_residency_blocks, 2 as usize);
        }

        * = audit.recordEvent(tenant_eu, AuditEventInput {
            ts_ms: t0_i64 + 4_010,
            category: AuditCategory.EgressRelay,
            actor_id: "model-router-engine",
            action: "model.cascading_failover",
            summary: "Cascaded EU tenant to secondary compliant model gpt-4o-mini-eu; 2 US models remained ResidencyViolation blocked",
        })?;

        // 4. Secondary EU model also trips CircuitOpen -> ALL compliant EU models unavailable!
        //    Must return `ModelRouterError.NoQualifiedModel` with zero OOB and NEVER leak to US models.
        router.tripModelCircuit("gpt-4o-mini-eu", t0_i64 + 5_000)?;

        let no_qualified_caught = false;
        * = router.routeAndPlanFallback(alloc, RouteRequest {
            tenant_id: tenant_eu,
            required_capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA,
            estimated_input_tokens: 20_000,
            estimated_output_tokens: 2_000,
            now_ms: t0_i64 + 5_100,
        }) catch |e| {
            if (e == ModelRouterError.NoQualifiedModel) no_qualified_caught = true;
        };
        expect(no_qualified_caught);

        const metrics = router.getMetrics();
        expect_eq(metrics.circuit_open_models, 2 as usize);
        expect_eq(metrics.total_route_failures, 1 as u64);
        expect_eq(metrics.total_circuit_trips, 2 as u64);

        * = audit.recordEvent(tenant_eu, AuditEventInput {
            ts_ms: t0_i64 + 5_110,
            category: AuditCategory.EgressRelay,
            actor_id: "model-router-engine",
            action: "model.all_eu_circuits_open",
            summary: "Returned NoQualifiedModel fail-closed to uphold EU GDPR residency invariant (0 cross-border leaks)",
        })?;

        // Verify SHA-256 tamper-evident compliance audit chain & secret redaction
        const ver = audit.verifyTenantChain(tenant_eu)?;
        expect(ver.ok);
        expect_eq(ver.verified_events, 3 as usize);

        const ev0 = audit.getEvent(tenant_eu, 0)?;
        const ev1 = audit.getEvent(tenant_eu, 1)?;
        const ev2 = audit.getEvent(tenant_eu, 2)?;
        expect(std.mem.eql(u8, ev0.action, "model.circuit_opened"));
        expect(std.mem.eql(u8, ev1.action, "model.cascading_failover"));
        expect(std.mem.eql(u8, ev2.action, "model.all_eu_circuits_open"));
        expect(containsSubstr(ev0.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev0.summary, "sk-ant-eu-secret-998877665544332211"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "MRT1" + "RSH1" + "BLG1" + "AUD1" Zstd Archives -> TieredMemoryPool
// ("AMS1") Cold Frames -> Cross-Tenant Isolation Intercept (`TenantMismatch`) +
// Single-Bit Tamper Detection (`ChecksumMismatch`) -> Cold Restore into Brand-New
// Instances Verifying 100% Lossless Continuation & 0 Bytes Leaked
// ============================================================================
test("Scenario 3: Multi-Tenant MRT1+RSH1+BLG1+AUD1 Zstd -> AMS1 Cold Frames -> Tenant Isolation + Tamper + Lossless Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_eu = "tenant-eu-hib-alpha";
        const tenant_us = "tenant-us-hib-beta";
        const t0_ms: u64 = 1_772_200_000_000;
        const t0_i64: i64 = 1_772_200_000_000;

        let cold_frames: ColdFrameBatch = undefined;
        let pre_mrt_raw_len: usize = 0;
        let pre_mrt_comp_len: usize = 0;
        let pre_eu_ema_ms: u32 = 0;
        let pre_blg_balance_eu: i64 = 0;
        let pre_blg_head_eu: u64 = 0;
        let pre_aud_head_eu: [32]u8 = undefined;
        let pre_aud_events_eu: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Populate live ModelRouter, RateShieldHub, BillingLedgerHub,
        //          AuditTrailHub -> export MRT1/RSH1/BLG1/AUD1 -> AMS1 cold frames
        // --------------------------------------------------------------------
        {
            let router_a = ModelRouter.init(alloc)?;
            defer router_a.deinit();
            seedComplianceModelCatalog(&router_a, t0_i64)?;

            router_a.upsertTenantPolicy(TenantPolicyInput {
                tenant_id: tenant_eu,
                allowed_residency_mask: REGION_MASK_EU,
                default_strategy: RoutingStrategy.BalancedPareto,
                default_max_cost_micro_usd: 1_500_000,
                allow_degraded_fallback: true,
                now_ms: t0_i64 + 100,
            })?;
            router_a.upsertTenantPolicy(TenantPolicyInput {
                tenant_id: tenant_us,
                allowed_residency_mask: REGION_MASK_US,
                default_strategy: RoutingStrategy.CheapestQualified,
                default_max_cost_micro_usd: 2_000_000,
                allow_degraded_fallback: true,
                now_ms: t0_i64 + 110,
            })?;

            // Exercise routing, EMA updates & trip one model circuit to verify health state persistence
            {
                let p_eu = router_a.routeAndPlanFallback(alloc, RouteRequest {
                    tenant_id: tenant_eu,
                    required_capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA,
                    estimated_input_tokens: 50_000,
                    estimated_output_tokens: 5_000,
                    now_ms: t0_i64 + 200,
                })?;
                defer p_eu.deinit();
                expect(std.mem.eql(u8, p_eu.primary().model_id, "claude-sonnet-4-eu"));
            }
            const o1 = router_a.recordOutcome(OutcomeInput {
                tenant_id: tenant_eu,
                model_id: "claude-sonnet-4-eu",
                success: true,
                latency_ms: 580,
                actual_cost_micro_usd: 225_000,
                now_ms: t0_i64 + 300,
            })?;
            pre_eu_ema_ms = o1.ema_latency_ms;
            expect(pre_eu_ema_ms > 260);

            // Trip `gpt-4o-mini-us` so restored router preserves CircuitOpen state
            router_a.tripModelCircuit("gpt-4o-mini-us", t0_i64 + 350)?;

            // Populate RateShieldHub
            let rsh_a = RateShieldHub.init(alloc);
            defer rsh_a.deinit();
            rsh_a.registerKey(KeyPoolConfig {
                key_id: "anth-eu-hib-1",
                provider: PROVIDER_ANTHROPIC,
                owner_tenant_id: tenant_eu,
                weight: 100,
                rpm_limit: 120,
                tpm_limit: 1_000_000,
                initial_concurrency: 10,
                min_concurrency: 2,
                max_concurrency: 32,
            }, t0_ms)?;
            rsh_a.registerTenantLimit(TenantLimitConfig {
                tenant_id: tenant_eu,
                provider: PROVIDER_ANTHROPIC,
                rpm_limit: 120,
                tpm_limit: 1_000_000,
                allow_shared_fallback: true,
            }, t0_ms)?;
            const rg = rsh_a.acquire(AcquireRequest {
                tenant_id: tenant_eu,
                provider: PROVIDER_ANTHROPIC,
                estimated_tokens: 25_000,
                now_ms: t0_ms + 400,
                prefer_byok: true,
            })?;
            * = rsh_a.reconcile(rg.lease_id, 20_000, 200, 580, RateLimitHeaders {}, t0_ms + 980)?;

            // Populate BillingLedgerHub
            let blg_a = BillingLedgerHub.init(alloc);
            defer blg_a.deinit();
            seedBillingPrices(&blg_a, t0_ms)?;
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_eu,
                initial_balance_micro_usd: 10 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 1 * MICRO_USD_PER_USD,
                rate_bps: BLG_BPS_BASE,
                low_balance_threshold_micro_usd: 500_000,
                created_at_ms: t0_ms,
            })?;
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_us,
                initial_balance_micro_usd: 8 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 0,
                rate_bps: BLG_BPS_BASE,
                low_balance_threshold_micro_usd: 500_000,
                created_at_ms: t0_ms,
            })?;

            let bi: usize = 0;
            while (bi < 6) {
                let kbuf: [48]u8 = undefined;
                const idem = std.fmt.bufPrint(&kbuf, "idem-mrt-hib-eu-{d:0>2}", .{bi}) catch unreachable;
                * = blg_a.recordUsage(
                    tenant_eu,
                    idem,
                    TokenUsageInput {
                        model_id: "claude-sonnet-4-eu",
                        agent_id: "eu-compliance-agent",
                        input_tokens: 50_000,
                        cached_input_tokens: 20_000,
                        output_tokens: 5_000,
                    },
                    t0_ms + 1_000 + ((bi as u64) * 500),
                    "EU model router hibernation turn",
                )?;
                bi += 1;
            }
            const blg_snap_a = blg_a.getTenantSnapshot(tenant_eu)?;
            pre_blg_balance_eu = blg_snap_a.balance_micro_usd;
            pre_blg_head_eu = blg_snap_a.chain_head_hash;

            // Populate AuditTrailHub
            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();
            let ai: usize = 0;
            while (ai < 5) {
                let sbuf: [160]u8 = undefined;
                const summary = std.fmt.bufPrint(
                    &sbuf,
                    "EU GDPR routing compliance checkpoint #{d} verified for {s}",
                    .{ ai, tenant_eu },
                ) catch unreachable;
                * = aud_a.recordEvent(tenant_eu, AuditEventInput {
                    ts_ms: t0_i64 + 1_000 + ((ai as i64) * 100),
                    category: AuditCategory.EgressRelay,
                    actor_id: "model-router-engine",
                    action: "routing.compliance_checkpoint",
                    summary: summary,
                })?;
                ai += 1;
            }
            const aud_ver_a = aud_a.verifyTenantChain(tenant_eu)?;
            expect(aud_ver_a.ok);
            pre_aud_head_eu = aud_ver_a.head_hash;
            pre_aud_events_eu = aud_ver_a.verified_events;

            // Export all 4 Zstd archives: "MRT1", "RSH1", "BLG1", "AUD1"
            const mrt_archive = router_a.exportArchive(alloc)?;
            defer alloc.free(mrt_archive);
            expect(std.mem.eql(u8, mrt_archive[0..4], MRT_MAGIC));
            const mrt_hdr = inspectMrtArchiveHeader(mrt_archive)?;
            pre_mrt_raw_len = mrt_hdr.raw_len as usize;
            pre_mrt_comp_len = mrt_hdr.compressed_len as usize;
            expect_eq(mrt_hdr.model_count, 5 as u16);
            expect_eq(mrt_hdr.tenant_count, 2 as u32);
            expect(mrt_hdr.compressed_len < mrt_hdr.raw_len);

            const rsh_archive = rsh_a.exportArchive(alloc)?;
            defer alloc.free(rsh_archive);
            expect(std.mem.eql(u8, rsh_archive[0..4], RSH_MAGIC));
            * = inspectRshArchiveHeader(rsh_archive)?;

            const blg_archive = blg_a.exportArchive(alloc)?;
            defer alloc.free(blg_archive);
            expect(std.mem.eql(u8, blg_archive[0..4], BLG_MAGIC));
            * = inspectBlgArchiveHeader(blg_archive)?;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_eu)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // Store all 4 archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 3_000_000;
            * = pool_a.put(tenant_eu, "mrt_archive", mrt_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_eu, "rsh_archive", rsh_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_eu, "blg_archive", blg_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_eu, "aud_archive", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant_eu, "mrt_archive").? == MemoryTier.Hot);
            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 4 as usize);

            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant_eu), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_eu)?;
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 4 as usize);
        let fi: usize = 0;
        while (fi < cold_frames.len()) {
            const fb = cold_frames.frames.items[fi].frame_bytes;
            expect(std.mem.eql(u8, fb[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(fb)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant_eu));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B enforces cross-tenant isolation, catches
        //          single-bit tampering (ChecksumMismatch) & restores 100% lossless
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // 1. Cross-tenant isolation intercept: `tenant_us` MUST NOT hydrate `tenant_eu` cold frames
            let cross_rejected = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_us,
                cold_frames.frames.items[0].frame_bytes,
                3_100_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_rejected = true;
            };
            expect(cross_rejected);

            // 2. Hydrate all 4 cold frames for authorized `tenant_eu`
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_eu,
                    cold_frames.frames.items[hi].frame_bytes,
                    3_100_000 + ((hi as i64) * 10),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let mrt_get = pool_b.get(alloc, tenant_eu, "mrt_archive", 3_100_100)?;
            defer mrt_get.deinit(alloc);
            let rsh_get = pool_b.get(alloc, tenant_eu, "rsh_archive", 3_100_110)?;
            defer rsh_get.deinit(alloc);
            let blg_get = pool_b.get(alloc, tenant_eu, "blg_archive", 3_100_120)?;
            defer blg_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_eu, "aud_archive", 3_100_130)?;
            defer aud_get.deinit(alloc);

            // 3. Single-bit tamper detection on hydrated "MRT1" archive -> ModelRouterError.ChecksumMismatch
            let tampered_mrt = alloc.dupe(u8, mrt_get.payload) catch return error.OutOfMemory;
            defer alloc.free(tampered_mrt);
            expect(tampered_mrt.len > MRT_HEADER_SIZE);
            tampered_mrt[MRT_HEADER_SIZE] ^= 0x01;

            let mrt_tamper_caught = false;
            * = inspectMrtArchiveHeader(tampered_mrt) catch |e| {
                if (e == ModelRouterError.ChecksumMismatch) mrt_tamper_caught = true;
            };
            expect(mrt_tamper_caught);

            // Also verify single-bit tamper detection on hydrated "BLG1" archive -> BillingError.ChecksumMismatch
            let tampered_blg = alloc.dupe(u8, blg_get.payload) catch return error.OutOfMemory;
            defer alloc.free(tampered_blg);
            expect(tampered_blg.len > BLG_HEADER_SIZE);
            tampered_blg[BLG_HEADER_SIZE] ^= 0x01;

            let blg_tamper_caught = false;
            * = inspectBlgArchiveHeader(tampered_blg) catch |e| {
                if (e == BillingError.ChecksumMismatch) blg_tamper_caught = true;
            };
            expect(blg_tamper_caught);

            // 4. Lossless restore of "MRT1" into brand-new ModelRouter & verify health/EMA/residency/routing
            let router_b = ModelRouter.init(alloc)?;
            defer router_b.deinit();
            const mrt_rep = router_b.importArchive(mrt_get.payload)?;
            expect_eq(mrt_rep.models_imported, 5 as usize);
            expect_eq(mrt_rep.tenants_imported, 2 as usize);

            let eu_prof = router_b.getModelProfile(alloc, "claude-sonnet-4-eu")?;
            defer eu_prof.deinit();
            expect_eq(eu_prof.ema_latency_ms, pre_eu_ema_ms);
            expect(eu_prof.health == ModelHealth.Healthy);

            let us_mini_prof = router_b.getModelProfile(alloc, "gpt-4o-mini-us")?;
            defer us_mini_prof.deinit();
            expect(us_mini_prof.health == ModelHealth.CircuitOpen);

            let eu_pol = router_b.getTenantPolicy(alloc, tenant_eu)?;
            defer eu_pol.deinit();
            expect_eq(eu_pol.allowed_residency_mask, REGION_MASK_EU);

            // Seamlessly continue routing on restored router_b
            {
                let p_post = router_b.routeAndPlanFallback(alloc, RouteRequest {
                    tenant_id: tenant_eu,
                    required_capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA,
                    estimated_input_tokens: 40_000,
                    estimated_output_tokens: 4_000,
                    now_ms: t0_i64 + 10_000,
                })?;
                defer p_post.deinit();
                expect(std.mem.eql(u8, p_post.primary().model_id, "claude-sonnet-4-eu"));
                expect(p_post.primary().residency == DataResidency.EU);
            }

            // 5. Lossless restore of "RSH1", "BLG1", "AUD1" into fresh hubs and verify continuation
            let rsh_b = RateShieldHub.init(alloc);
            defer rsh_b.deinit();
            const rsh_rep = rsh_b.importArchive(rsh_get.payload)?;
            expect_eq(rsh_rep.keys_restored, 1 as usize);
            expect_eq(rsh_rep.tenant_limits_restored, 1 as usize);
            const rg_post = rsh_b.acquire(AcquireRequest {
                tenant_id: tenant_eu,
                provider: PROVIDER_ANTHROPIC,
                estimated_tokens: 15_000,
                now_ms: t0_ms + 10_000,
                prefer_byok: true,
            })?;
            expect(rg_post.key_tier == KeyTier.Byok);
            * = rsh_b.reconcile(rg_post.lease_id, 12_000, 200, 410, RateLimitHeaders {}, t0_ms + 10_410)?;

            let blg_b = BillingLedgerHub.init(alloc);
            defer blg_b.deinit();
            const blg_rep = blg_b.importArchive(blg_get.payload)?;
            expect_eq(blg_rep.tenants_restored, 2 as usize);
            const blg_snap_b = blg_b.getTenantSnapshot(tenant_eu)?;
            expect_eq(blg_snap_b.balance_micro_usd, pre_blg_balance_eu);
            expect_eq(blg_snap_b.chain_head_hash, pre_blg_head_eu);
            const chain_b = blg_b.verifyTenantLedgerChain(tenant_eu)?;
            expect(chain_b.valid);
            expect(chain_b.balance_invariant_ok);

            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            const aud_ver_b = aud_b.importArchive(tenant_eu, aud_get.payload, true)?;
            expect(aud_ver_b.ok);
            expect_eq(aud_ver_b.verified_events, pre_aud_events_eu);
            expect(hashEql(aud_ver_b.head_hash, pre_aud_head_eu));

            expect(pre_mrt_comp_len < pre_mrt_raw_len);
        }
    }

    expect(gpa.deinit() == .ok);
});
