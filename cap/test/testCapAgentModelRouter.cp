// Comprehensive end-to-end test suite for @cap/agent-model-router
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Four routing strategies (`CheapestQualified`, `LowestLatency`, `QualityFirst`,
//      `BalancedPareto`), capability bitmask & context/output window filtering, and cached-token pricing
//   2. Strict data residency compliance (`EU` GDPR & `Local` air-gapped never cross regions even on
//      failover), `max_cost_micro_usd` budget enforcement (`NoQualifiedModel`), and tenant allow/blocklists
//   3. Dynamic health feedback (`recordOutcome` EMA latency, `Healthy -> Degraded -> CircuitOpen`
//      auto-failover, cooldown half-open probe, `resetModelHealth`) & ordered cascading fallback chains
//   4. Router metrics (`RouterMetrics`, `TenantRoutingStatsView`), live pricing/enablement governance,
//      and Markdown operations report (`renderMarkdownReport`)
//   5. RFC 8878 Zstd ("MRT1") cold archive, single-bit tamper detection (`ChecksumMismatch`),
//      full & single-tenant privacy-isolated export, cross-instance lossless restore & real compression ratio

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    MRT_MAGIC,
    MRT_HEADER_SIZE,
    CAP_NONE,
    CAP_TOOL_CALL,
    CAP_VISION,
    CAP_REASONING,
    CAP_JSON_SCHEMA,
    CAP_PROMPT_CACHE,
    CAP_STREAMING,
    REGION_MASK_US,
    REGION_MASK_EU,
    REGION_MASK_CN,
    REGION_MASK_LOCAL,
    REGION_MASK_ALL,
    ModelRouterError,
    DataResidency,
    ModelHealth,
    RoutingStrategy,
    ExclusionReason,
    ParetoWeights,
    ModelRouterConfig,
    ModelProfileInput,
    TenantPolicyInput,
    RouteRequest,
    OutcomeInput,
    ModelRouter,
    estimateRequestCostMicroUsd,
    computeEmaLatencyMs,
    formatCapabilityMask,
    formatResidencyMask,
    inspectArchiveHeader,
} from "@cap/agent-model-router";

fn seedMultiRegionCatalog(router: *ModelRouter): void! {
    // 1. Flagship high-quality US reasoning + vision model (expensive, moderate latency)
    router.registerModel(ModelProfileInput {
        model_id: "claude-3-7-sonnet",
        provider: "anthropic",
        display_name: "Claude 3.7 Sonnet",
        capabilities: CAP_TOOL_CALL | CAP_VISION | CAP_REASONING | CAP_JSON_SCHEMA | CAP_PROMPT_CACHE | CAP_STREAMING,
        max_context_tokens: 200_000,
        max_output_tokens: 16_384,
        input_price_micro_usd_per_m: 3_000_000,
        output_price_micro_usd_per_m: 15_000_000,
        cached_input_price_micro_usd_per_m: 300_000,
        quality_score: 9_600,
        residency: .US,
        initial_latency_ms: 900,
        now_ms: 1_700_000_000_000,
    })?;

    // 2. Ultra-fast & cheap US model (no reasoning)
    router.registerModel(ModelProfileInput {
        model_id: "gpt-4o-mini",
        provider: "openai",
        display_name: "GPT-4o Mini",
        capabilities: CAP_TOOL_CALL | CAP_VISION | CAP_JSON_SCHEMA | CAP_PROMPT_CACHE | CAP_STREAMING,
        max_context_tokens: 128_000,
        max_output_tokens: 16_384,
        input_price_micro_usd_per_m: 150_000,
        output_price_micro_usd_per_m: 600_000,
        cached_input_price_micro_usd_per_m: 75_000,
        quality_score: 7_800,
        residency: .US,
        initial_latency_ms: 280,
        now_ms: 1_700_000_000_000,
    })?;

    // 3. Balanced high-context Gemini model (US)
    router.registerModel(ModelProfileInput {
        model_id: "gemini-2.5-flash",
        provider: "google",
        display_name: "Gemini 2.5 Flash",
        capabilities: CAP_TOOL_CALL | CAP_VISION | CAP_REASONING | CAP_JSON_SCHEMA | CAP_PROMPT_CACHE | CAP_STREAMING,
        max_context_tokens: 1_000_000,
        max_output_tokens: 65_536,
        input_price_micro_usd_per_m: 300_000,
        output_price_micro_usd_per_m: 1_200_000,
        cached_input_price_micro_usd_per_m: 75_000,
        quality_score: 8_900,
        residency: .US,
        initial_latency_ms: 350,
        now_ms: 1_700_000_000_000,
    })?;

    // 4. DeepSeek Reasoner (CN)
    router.registerModel(ModelProfileInput {
        model_id: "deepseek-r1",
        provider: "deepseek",
        display_name: "DeepSeek R1",
        capabilities: CAP_TOOL_CALL | CAP_REASONING | CAP_JSON_SCHEMA | CAP_PROMPT_CACHE | CAP_STREAMING,
        max_context_tokens: 64_000,
        max_output_tokens: 8_192,
        input_price_micro_usd_per_m: 550_000,
        output_price_micro_usd_per_m: 2_190_000,
        cached_input_price_micro_usd_per_m: 140_000,
        quality_score: 9_300,
        residency: .CN,
        initial_latency_ms: 1_200,
        now_ms: 1_700_000_000_000,
    })?;

    // 5. EU GDPR-compliant models
    router.registerModel(ModelProfileInput {
        model_id: "mistral-large-eu",
        provider: "mistral",
        display_name: "Mistral Large EU",
        capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA | CAP_STREAMING,
        max_context_tokens: 128_000,
        max_output_tokens: 8_192,
        input_price_micro_usd_per_m: 2_000_000,
        output_price_micro_usd_per_m: 6_000_000,
        cached_input_price_micro_usd_per_m: 500_000,
        quality_score: 8_600,
        residency: .EU,
        initial_latency_ms: 480,
        now_ms: 1_700_000_000_000,
    })?;

    router.registerModel(ModelProfileInput {
        model_id: "claude-3-7-sonnet-eu",
        provider: "anthropic-eu",
        display_name: "Claude 3.7 Sonnet (EU Frankfurt)",
        capabilities: CAP_TOOL_CALL | CAP_VISION | CAP_REASONING | CAP_JSON_SCHEMA | CAP_PROMPT_CACHE | CAP_STREAMING,
        max_context_tokens: 200_000,
        max_output_tokens: 16_384,
        input_price_micro_usd_per_m: 3_300_000,
        output_price_micro_usd_per_m: 16_500_000,
        cached_input_price_micro_usd_per_m: 330_000,
        quality_score: 9_600,
        residency: .EU,
        initial_latency_ms: 820,
        now_ms: 1_700_000_000_000,
    })?;

    // 6. Local air-gapped Ollama/vLLM model (zero marginal token cost)
    router.registerModel(ModelProfileInput {
        model_id: "llama-3.3-70b-local",
        provider: "ollama",
        display_name: "Llama 3.3 70B Local",
        capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA | CAP_STREAMING,
        max_context_tokens: 32_768,
        max_output_tokens: 4_096,
        input_price_micro_usd_per_m: 0,
        output_price_micro_usd_per_m: 0,
        cached_input_price_micro_usd_per_m: 0,
        quality_score: 7_400,
        residency: .Local,
        initial_latency_ms: 650,
        now_ms: 1_700_000_000_000,
    })?;
}

// ============================================================================
// Scenario 1: Four Routing Strategies, Capability Bitmasks & Context Window
// ============================================================================

test("1. @cap/agent-model-router — 4 routing strategies, capability/context filtering & Pareto scoring", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Verify pure cost calculation with cached prompt tokens
        // 10k input (8k cached @ 300k/M + 2k uncached @ 3M/M) + 1k output @ 15M/M
        // = 2,400 + 6,000 + 15,000 = 23,400 micro-USD
        const cost = estimateRequestCostMicroUsd(10_000, 1_000, 8_000, 3_000_000, 15_000_000, 300_000);
        expect_eq(cost, @as(u64, 23_400));

        // Verify capability & residency formatters
        const cap_str = formatCapabilityMask(alloc, CAP_TOOL_CALL | CAP_REASONING)?;
        defer alloc.free(cap_str);
        expect(std.mem.eql(u8, cap_str, "tool_call|reasoning"));

        const reg_str = formatResidencyMask(alloc, REGION_MASK_EU | REGION_MASK_LOCAL)?;
        defer alloc.free(reg_str);
        expect(std.mem.eql(u8, reg_str, "EU|Local"));

        let router = ModelRouter.init(alloc)?;
        defer router.deinit();
        seedMultiRegionCatalog(&router)?;
        expect_eq(router.modelCount(), @as(usize, 7));

        // Global tenant allowing all regions
        router.upsertTenantPolicy(TenantPolicyInput {
            tenant_id: "tenant-global",
            allowed_residency_mask: REGION_MASK_ALL,
            default_strategy: .BalancedPareto,
            now_ms: 1_700_000_000_000,
        })?;

        // 1a. CheapestQualified (requiring CAP_TOOL_CALL): local Llama ($0) wins
        {
            let plan = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-global",
                strategy: .CheapestQualified,
                required_capabilities: CAP_TOOL_CALL,
                estimated_input_tokens: 4_000,
                estimated_output_tokens: 1_000,
                max_fallback_count: 3,
            })?;
            defer plan.deinit();

            expect(std.mem.eql(u8, plan.primary().model_id, "llama-3.3-70b-local"));
            expect_eq(plan.primary().estimated_cost_micro_usd, @as(u64, 0));
            expect_eq(plan.candidates.len, @as(usize, 4));
            expect(std.mem.eql(u8, plan.candidates[1].model_id, "gpt-4o-mini"));
            expect(std.mem.eql(u8, plan.candidates[2].model_id, "gemini-2.5-flash"));
        }

        // 1b. LowestLatency (requiring CAP_VISION): gpt-4o-mini (280ms) -> gemini-2.5-flash (350ms)
        {
            let plan = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-global",
                strategy: .LowestLatency,
                required_capabilities: CAP_TOOL_CALL | CAP_VISION,
                estimated_input_tokens: 2_000,
                estimated_output_tokens: 500,
                max_fallback_count: 2,
            })?;
            defer plan.deinit();

            expect(std.mem.eql(u8, plan.primary().model_id, "gpt-4o-mini"));
            expect_eq(plan.primary().ema_latency_ms, @as(u32, 280));
            expect(std.mem.eql(u8, plan.candidates[1].model_id, "gemini-2.5-flash"));
            // 3 non-vision models (deepseek-r1, mistral-large-eu, llama-3.3-70b-local) excluded
            expect_eq(plan.excluded.len, @as(usize, 3));
            let missing_cap_count: usize = 0;
            let k: usize = 0;
            while (k < plan.excluded.len) {
                if (plan.excluded[k].reason == .MissingCapability) missing_cap_count += 1;
                k += 1;
            }
            expect_eq(missing_cap_count, @as(usize, 3));
        }

        // 1c. QualityFirst within max_cost_micro_usd budget (10k in + 2k out):
        //     claude-3-7-sonnet costs 30k + 30k = 60,000 micro-USD (exceeds 15,000 budget)
        //     deepseek-r1 costs 5.5k + 4.38k = 9,880 micro-USD (quality 9300) -> WINS!
        {
            let plan = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-global",
                strategy: .QualityFirst,
                required_capabilities: CAP_TOOL_CALL | CAP_REASONING,
                estimated_input_tokens: 10_000,
                estimated_output_tokens: 2_000,
                max_cost_micro_usd: 15_000,
                max_fallback_count: 2,
            })?;
            defer plan.deinit();

            expect(std.mem.eql(u8, plan.primary().model_id, "deepseek-r1"));
            expect_eq(plan.primary().quality_score, @as(u32, 9_300));
            expect(std.mem.eql(u8, plan.candidates[1].model_id, "gemini-2.5-flash"));
        }

        // 1d. BalancedPareto with 300k context window: only gemini-2.5-flash (1M ctx) qualifies!
        {
            let plan = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-global",
                strategy: .BalancedPareto,
                required_capabilities: CAP_TOOL_CALL | CAP_REASONING,
                estimated_input_tokens: 280_000,
                estimated_output_tokens: 20_000,
                max_fallback_count: 2,
            })?;
            defer plan.deinit();

            expect_eq(plan.candidates.len, @as(usize, 1));
            expect(std.mem.eql(u8, plan.primary().model_id, "gemini-2.5-flash"));
            expect(plan.excluded.len >= 6);
        }

        // 1e. BalancedPareto across reasoning models (gemini-2.5-flash dominates Pareto balance)
        {
            let primary = router.routePrimary(alloc, RouteRequest {
                tenant_id: "tenant-global",
                strategy: .BalancedPareto,
                required_capabilities: CAP_TOOL_CALL | CAP_REASONING,
                estimated_input_tokens: 5_000,
                estimated_output_tokens: 1_000,
            })?;
            defer primary.deinit();

            expect(std.mem.eql(u8, primary.model_id, "gemini-2.5-flash"));
            expect(primary.pareto_score >= 9_000);
        }
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Strict Data Residency Compliance, Budgets & Tenant Allow/Blocklists
// ============================================================================

test("2. @cap/agent-model-router — strict EU/Local data residency boundary, budgets & tenant allow/blocklists", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let router = ModelRouter.init(alloc)?;
        defer router.deinit();
        seedMultiRegionCatalog(&router)?;

        // EU GDPR tenant: ONLY EU residency allowed
        router.upsertTenantPolicy(TenantPolicyInput {
            tenant_id: "tenant-eu-bank",
            allowed_residency_mask: REGION_MASK_EU,
            default_strategy: .CheapestQualified,
            now_ms: 1_700_000_000_000,
        })?;

        // Air-gapped Local tenant: ONLY Local residency allowed
        router.upsertTenantPolicy(TenantPolicyInput {
            tenant_id: "tenant-local-gov",
            allowed_residency_mask: REGION_MASK_LOCAL,
            default_strategy: .BalancedPareto,
            now_ms: 1_700_000_000_000,
        })?;

        // 2a. EU tenant routes ONLY to EU models (mistral-large-eu -> claude-3-7-sonnet-eu)
        {
            let plan = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-eu-bank",
                required_capabilities: CAP_TOOL_CALL,
                estimated_input_tokens: 2_000,
                estimated_output_tokens: 500,
                max_fallback_count: 5,
            })?;
            defer plan.deinit();

            expect_eq(plan.candidates.len, @as(usize, 2));
            expect(plan.candidates[0].residency == .EU);
            expect(plan.candidates[1].residency == .EU);
            expect(std.mem.eql(u8, plan.candidates[0].model_id, "mistral-large-eu"));
            expect(std.mem.eql(u8, plan.candidates[1].model_id, "claude-3-7-sonnet-eu"));
            // All 5 non-EU models must be excluded with ResidencyViolation
            expect_eq(plan.excluded.len, @as(usize, 5));
            let k: usize = 0;
            while (k < plan.excluded.len) {
                expect(plan.excluded[k].reason == .ResidencyViolation);
                k += 1;
            }
        }

        // 2b. Even if BOTH EU models trip circuits, EU tenant MUST NOT fail over to US/CN/Local!
        router.tripModelCircuit("mistral-large-eu", 1_700_000_001_000)?;
        router.tripModelCircuit("claude-3-7-sonnet-eu", 1_700_000_001_000)?;

        const eu_fail = router.routeAndPlanFallback(alloc, RouteRequest {
            tenant_id: "tenant-eu-bank",
            required_capabilities: CAP_TOOL_CALL,
            now_ms: 1_700_000_002_000,
        });
        expect(eu_fail == error.NoQualifiedModel);

        // 2c. Local air-gapped tenant asking for CAP_VISION (not supported by local Llama)
        //     MUST NOT cross over to US/EU vision models -> NoQualifiedModel!
        const local_vision_fail = router.routeAndPlanFallback(alloc, RouteRequest {
            tenant_id: "tenant-local-gov",
            required_capabilities: CAP_VISION,
            now_ms: 1_700_000_002_000,
        });
        expect(local_vision_fail == error.NoQualifiedModel);

        // Local tenant without CAP_VISION routes cleanly to llama-3.3-70b-local
        {
            let local_plan = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-local-gov",
                required_capabilities: CAP_TOOL_CALL,
                now_ms: 1_700_000_002_000,
            })?;
            defer local_plan.deinit();
            expect_eq(local_plan.candidates.len, @as(usize, 1));
            expect(local_plan.primary().residency == .Local);
            expect(std.mem.eql(u8, local_plan.primary().model_id, "llama-3.3-70b-local"));
        }

        // 2d. Tenant allowlist, blocklist, provider blocklist & strict budget guard
        router.resetModelHealth("mistral-large-eu", 1_700_000_003_000)?;
        router.resetModelHealth("claude-3-7-sonnet-eu", 1_700_000_003_000)?;

        router.upsertTenantPolicy(TenantPolicyInput {
            tenant_id: "tenant-strict-us",
            allowed_residency_mask: REGION_MASK_US,
            default_strategy: .QualityFirst,
            default_max_cost_micro_usd: 5_000,
            allowed_models: &.{ "gpt-4o-mini", "gemini-2.5-flash", "claude-3-7-sonnet" },
            blocked_models: &.{ "gemini-2.5-flash" },
            blocked_providers: &.{ "anthropic" },
            now_ms: 1_700_000_003_000,
        })?;

        {
            let strict_plan = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-strict-us",
                required_capabilities: CAP_TOOL_CALL,
                estimated_input_tokens: 2_000,
                estimated_output_tokens: 500,
            })?;
            defer strict_plan.deinit();

            expect_eq(strict_plan.candidates.len, @as(usize, 1));
            expect(std.mem.eql(u8, strict_plan.primary().model_id, "gpt-4o-mini"));
        }

        // Tight budget (100 micro-USD) blocks even gpt-4o-mini (600 micro-USD for 2k/500) -> NoQualifiedModel
        const budget_fail = router.routeAndPlanFallback(alloc, RouteRequest {
            tenant_id: "tenant-strict-us",
            required_capabilities: CAP_TOOL_CALL,
            estimated_input_tokens: 2_000,
            estimated_output_tokens: 500,
            max_cost_micro_usd: 100,
        });
        expect(budget_fail == error.NoQualifiedModel);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Dynamic Health Feedback, EMA Latency, Circuit Breaker & Failover
// ============================================================================

test("3. @cap/agent-model-router — EMA latency feedback, 3-strike circuit breaker, auto-failover & recovery", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Verify pure EMA math: prev=400, sample=800, alpha=2500 (25%) -> 500
        expect_eq(computeEmaLatencyMs(400, 800, 2_500), @as(u32, 500));

        let router = ModelRouter.initWithConfig(alloc, ModelRouterConfig {
            degraded_failure_threshold: 1,
            circuit_failure_threshold: 3,
            circuit_cooldown_ms: 30_000,
            ema_alpha_bps: 2_500,
        })?;
        defer router.deinit();
        seedMultiRegionCatalog(&router)?;

        router.upsertTenantPolicy(TenantPolicyInput {
            tenant_id: "tenant-prod",
            allowed_residency_mask: REGION_MASK_US,
            default_strategy: .LowestLatency,
            now_ms: 1_700_000_000_000,
        })?;

        // Initially gpt-4o-mini (280ms) -> gemini-2.5-flash (350ms) -> claude-3-7-sonnet (900ms)
        {
            let p0 = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-prod",
                required_capabilities: CAP_TOOL_CALL,
                max_fallback_count: 3,
                now_ms: 1_700_000_000_000,
            })?;
            defer p0.deinit();
            expect_eq(p0.candidates.len, @as(usize, 3));
            expect(std.mem.eql(u8, p0.candidates[0].model_id, "gpt-4o-mini"));
            expect(std.mem.eql(u8, p0.candidates[1].model_id, "gemini-2.5-flash"));
            expect(std.mem.eql(u8, p0.candidates[2].model_id, "claude-3-7-sonnet"));
        }

        // Record a slow latency spike on gpt-4o-mini (1st failure -> Degraded)
        const r1 = router.recordOutcome(OutcomeInput {
            tenant_id: "tenant-prod",
            model_id: "gpt-4o-mini",
            success: false,
            latency_ms: 1_200,
            actual_cost_micro_usd: 0,
            now_ms: 1_700_000_001_000,
        })?;
        expect(r1.previous_health == .Healthy);
        expect(r1.current_health == .Degraded);
        expect(!r1.tripped_circuit);
        expect_eq(r1.consecutive_failures, @as(u32, 1));
        expect(r1.ema_latency_ms > 280);

        // Because gpt-4o-mini is now Degraded, Healthy gemini-2.5-flash becomes primary,
        // claude-3-7-sonnet is secondary, and Degraded gpt-4o-mini drops to last fallback!
        {
            let p1 = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-prod",
                required_capabilities: CAP_TOOL_CALL,
                max_fallback_count: 3,
                now_ms: 1_700_000_002_000,
            })?;
            defer p1.deinit();
            expect(std.mem.eql(u8, p1.candidates[0].model_id, "gemini-2.5-flash"));
            expect(std.mem.eql(u8, p1.candidates[1].model_id, "claude-3-7-sonnet"));
            expect(std.mem.eql(u8, p1.candidates[2].model_id, "gpt-4o-mini"));
            expect(p1.candidates[2].health == .Degraded);
        }

        // Two more failures on gpt-4o-mini trip the 3-strike circuit breaker (CircuitOpen)
        * = router.recordOutcome(OutcomeInput {
            tenant_id: "tenant-prod",
            model_id: "gpt-4o-mini",
            success: false,
            latency_ms: 1_500,
            now_ms: 1_700_000_003_000,
        })?;
        const r3 = router.recordOutcome(OutcomeInput {
            tenant_id: "tenant-prod",
            model_id: "gpt-4o-mini",
            success: false,
            latency_ms: 1_800,
            now_ms: 1_700_000_004_000,
        })?;
        expect(r3.current_health == .CircuitOpen);
        expect(r3.tripped_circuit);
        expect_eq(r3.consecutive_failures, @as(u32, 3));

        // During cooldown (now_ms = +10s < 30s), gpt-4o-mini is completely excluded (CircuitOpen)
        {
            let p2 = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-prod",
                required_capabilities: CAP_TOOL_CALL,
                max_fallback_count: 3,
                now_ms: 1_700_000_014_000,
            })?;
            defer p2.deinit();
            expect_eq(p2.candidates.len, @as(usize, 2));
            expect(std.mem.eql(u8, p2.candidates[0].model_id, "gemini-2.5-flash"));
            expect(std.mem.eql(u8, p2.candidates[1].model_id, "claude-3-7-sonnet"));
        }

        // After cooldown elapses (+35s >= 30s), gpt-4o-mini re-enters as half-open Degraded fallback
        {
            let p3 = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-prod",
                required_capabilities: CAP_TOOL_CALL,
                max_fallback_count: 3,
                now_ms: 1_700_000_039_000,
            })?;
            defer p3.deinit();
            expect_eq(p3.candidates.len, @as(usize, 3));
            expect(std.mem.eql(u8, p3.candidates[2].model_id, "gpt-4o-mini"));
            expect(p3.candidates[2].health == .Degraded);
        }

        // Manual resetModelHealth + fast successful outcome restores Healthy status
        router.resetModelHealth("gpt-4o-mini", 1_700_000_040_000)?;
        const r_ok = router.recordOutcome(OutcomeInput {
            tenant_id: "tenant-prod",
            model_id: "gpt-4o-mini",
            success: true,
            latency_ms: 200,
            actual_cost_micro_usd: 1_200,
            now_ms: 1_700_000_041_000,
        })?;
        expect(r_ok.current_health == .Healthy);
        expect_eq(r_ok.consecutive_failures, @as(u32, 0));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Metrics, Live Catalog Governance & Markdown Operations Report
// ============================================================================

test("4. @cap/agent-model-router — metrics rollup, live pricing/enablement & Markdown operations report", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let router = ModelRouter.init(alloc)?;
        defer router.deinit();
        seedMultiRegionCatalog(&router)?;

        router.upsertTenantPolicy(TenantPolicyInput {
            tenant_id: "tenant-ops",
            allowed_residency_mask: REGION_MASK_US | REGION_MASK_EU,
            default_strategy: .BalancedPareto,
            now_ms: 1_700_000_000_000,
        })?;

        // Live governance: disable claude-3-7-sonnet and reprice gemini-2.5-flash
        router.setModelEnabled("claude-3-7-sonnet", false, 1_700_000_001_000)?;
        router.updateModelPricing("gemini-2.5-flash", 250_000, 1_000_000, 60_000, 1_700_000_001_000)?;

        {
            let plan = router.routeAndPlanFallback(alloc, RouteRequest {
                tenant_id: "tenant-ops",
                required_capabilities: CAP_TOOL_CALL,
                now_ms: 1_700_000_002_000,
            })?;
            defer plan.deinit();
            expect(plan.candidates.len >= 3);
        }

        * = router.recordOutcome(OutcomeInput {
            tenant_id: "tenant-ops",
            model_id: "gemini-2.5-flash",
            success: true,
            latency_ms: 310,
            actual_cost_micro_usd: 4_500,
            now_ms: 1_700_000_003_000,
        })?;

        const metrics = router.getMetrics();
        expect_eq(metrics.model_count, @as(usize, 7));
        expect_eq(metrics.disabled_models, @as(usize, 1));
        expect_eq(metrics.healthy_models, @as(usize, 6));
        expect_eq(metrics.tenant_count, @as(usize, 1));
        expect_eq(metrics.total_route_requests, @as(u64, 1));
        expect_eq(metrics.total_outcomes_recorded, @as(u64, 1));
        expect_eq(metrics.total_actual_cost_micro_usd, @as(u64, 4_500));

        let tstats = router.getTenantStats(alloc, "tenant-ops")?;
        defer tstats.deinit();
        expect_eq(tstats.route_requests, @as(u64, 1));
        expect_eq(tstats.residency_blocks, @as(u64, 2)); // CN + Local blocked
        expect_eq(tstats.total_actual_cost_micro_usd, @as(u64, 4_500));

        // Verify listModels & getModelProfile
        let all_models = router.listModels(alloc)?;
        defer all_models.deinit();
        expect_eq(all_models.len(), @as(usize, 7));

        let md = router.renderMarkdownReport(alloc, "Capdux Production Model Router")?;
        defer alloc.free(md);

        expect(std.mem.indexOf(u8, md, "# Capdux Production Model Router") != null);
        expect(std.mem.indexOf(u8, md, "## Global Summary") != null);
        expect(std.mem.indexOf(u8, md, "## Model Catalog") != null);
        expect(std.mem.indexOf(u8, md, "## Tenant Compliance Policies") != null);
        expect(std.mem.indexOf(u8, md, "`gemini-2.5-flash`") != null);
        expect(std.mem.indexOf(u8, md, "`tenant-ops`") != null);
        expect(std.mem.indexOf(u8, md, "Disabled") != null);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("MRT1") Cold Archive, Tamper Detection & Restore
// ============================================================================

test("5. @cap/agent-model-router — MRT1 Zstd archive, single-bit tamper detection, single-tenant isolation & lossless restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let src = ModelRouter.init(alloc)?;
        defer src.deinit();
        seedMultiRegionCatalog(&src)?;

        // Register 12 additional regional & enterprise models + 20 tenants to measure real Zstd compression
        let idx: usize = 0;
        while (idx < 12) {
            const mid = std.fmt.allocPrint(alloc, "enterprise-agent-model-v{d}", .{ idx })?;
            defer alloc.free(mid);
            const disp = std.fmt.allocPrint(alloc, "Enterprise Fine-Tuned Agent Model Variant {d}", .{ idx })?;
            defer alloc.free(disp);
            src.registerModel(ModelProfileInput {
                model_id: mid,
                provider: if (idx % 2 == 0) "openai-enterprise" else "anthropic-enterprise",
                display_name: disp,
                capabilities: CAP_TOOL_CALL | CAP_JSON_SCHEMA | CAP_PROMPT_CACHE | CAP_STREAMING,
                max_context_tokens: 128_000,
                max_output_tokens: 8_192,
                input_price_micro_usd_per_m: 1_000_000 + @as(u64, idx) * 50_000,
                output_price_micro_usd_per_m: 4_000_000 + @as(u64, idx) * 100_000,
                cached_input_price_micro_usd_per_m: 200_000,
                quality_score: 8_000 + @as(u32, @intCast(idx)) * 50,
                residency: if (idx % 3 == 0) .EU else .US,
                initial_latency_ms: 400 + @as(u32, @intCast(idx)) * 20,
                now_ms: 1_700_000_000_000,
            })?;
            idx += 1;
        }

        let ti: usize = 0;
        while (ti < 20) {
            const tid = std.fmt.allocPrint(alloc, "tenant-org-{d:0>3}", .{ ti })?;
            defer alloc.free(tid);
            src.upsertTenantPolicy(TenantPolicyInput {
                tenant_id: tid,
                allowed_residency_mask: if (ti % 2 == 0) REGION_MASK_EU else REGION_MASK_US,
                default_strategy: if (ti % 2 == 0) .BalancedPareto else .CheapestQualified,
                default_max_cost_micro_usd: 25_000,
                blocked_providers: &.{ "deepseek" },
                now_ms: 1_700_000_000_000,
            })?;
            ti += 1;
        }

        // Mutate live EMA & health state before archiving
        * = src.recordOutcome(OutcomeInput {
            tenant_id: "tenant-org-000",
            model_id: "mistral-large-eu",
            success: true,
            latency_ms: 360,
            actual_cost_micro_usd: 9_800,
            now_ms: 1_700_000_005_000,
        })?;
        src.tripModelCircuit("deepseek-r1", 1_700_000_006_000)?;

        // 5a. Full archive export + header inspection
        const full_archive = src.exportArchive(alloc)?;
        defer alloc.free(full_archive);

        const hdr = inspectArchiveHeader(full_archive)?;
        expect_eq(hdr.version, @as(u8, 1));
        expect_eq(hdr.model_count, @as(u16, 19));
        expect_eq(hdr.tenant_count, @as(u32, 20));
        expect(hdr.compressed_len < hdr.raw_len);

        const ratio_bps = hdr.compressionRatioBps();
        std.debug.print(
            "\n[MRT1 Archive] raw={d}B compressed={d}B total_frame={d}B ratio={d}.{d:0>2}% (models={d}, tenants={d})\n",
            .{ hdr.raw_len, hdr.compressed_len, full_archive.len, ratio_bps / 100, ratio_bps % 100, hdr.model_count, hdr.tenant_count },
        );

        // 5b. Single-bit tamper detection must fail with ChecksumMismatch (0 bytes leaked)
        let tampered = alloc.dupe(u8, full_archive)?;
        defer alloc.free(tampered);
        tampered[MRT_HEADER_SIZE + 5] ^= 0x01;
        expect(inspectArchiveHeader(tampered) == error.ChecksumMismatch);

        let tamper_dst = ModelRouter.init(alloc)?;
        defer tamper_dst.deinit();
        expect(tamper_dst.importArchive(tampered) == error.ChecksumMismatch);
        expect_eq(tamper_dst.modelCount(), @as(usize, 0));

        // 5c. Lossless cross-instance full restore
        let dst = ModelRouter.init(alloc)?;
        defer dst.deinit();
        const imp = dst.importArchive(full_archive)?;
        expect_eq(imp.models_imported, @as(usize, 19));
        expect_eq(imp.tenants_imported, @as(usize, 20));
        expect_eq(dst.modelCount(), @as(usize, 19));
        expect_eq(dst.tenantCount(), @as(usize, 20));

        let restored_mistral = dst.getModelProfile(alloc, "mistral-large-eu")?;
        defer restored_mistral.deinit();
        expect_eq(restored_mistral.total_actual_cost_micro_usd, @as(u64, 9_800));
        expect_eq(restored_mistral.total_successes, @as(u64, 1));

        let restored_ds = dst.getModelProfile(alloc, "deepseek-r1")?;
        defer restored_ds.deinit();
        expect(restored_ds.health == .CircuitOpen);

        // 5d. Single-tenant privacy-isolated archive export for EU tenant `tenant-org-000`
        //     Must ONLY export EU-compliant models (never US/CN/Local models) + 1 tenant!
        const eu_archive = src.exportTenantArchive(alloc, "tenant-org-000")?;
        defer alloc.free(eu_archive);

        const eu_hdr = inspectArchiveHeader(eu_archive)?;
        expect_eq(eu_hdr.tenant_count, @as(u32, 1));
        expect(eu_hdr.model_count < 19);

        let eu_dst = ModelRouter.init(alloc)?;
        defer eu_dst.deinit();
        const eu_imp = eu_dst.importArchive(eu_archive)?;
        expect_eq(eu_imp.tenants_imported, @as(usize, 1));
        expect(eu_dst.hasTenant("tenant-org-000"));
        expect(!eu_dst.hasTenant("tenant-org-001"));
        expect(eu_dst.hasModel("mistral-large-eu"));
        expect(!eu_dst.hasModel("gpt-4o-mini"));
        expect(!eu_dst.hasModel("deepseek-r1"));

        // Restored single-tenant EU router routes cleanly
        let eu_plan = eu_dst.routeAndPlanFallback(alloc, RouteRequest {
            tenant_id: "tenant-org-000",
            required_capabilities: CAP_TOOL_CALL,
            max_fallback_count: 2,
        })?;
        defer eu_plan.deinit();
        expect(eu_plan.primary().residency == .EU);
    }

    expect(gpa.deinit() == .ok);
});
