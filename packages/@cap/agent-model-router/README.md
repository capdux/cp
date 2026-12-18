# `@cap/agent-model-router`

Pure-CP, zero-FFI multi-tenant AI Agent **LLM model routing, cost/latency/quality Pareto optimization, strict data-residency compliance, dynamic circuit-breaker fallback planning, and RFC 8878 Zstd (`"MRT1"`) cold archive** engine for Capdux / CapClaw / CapCode.

## Highlights

- **Multi-Dimensional Model Catalog (`ModelProfileInput` / `ModelProfileView`)**:
  - Capability bitmasks (`CAP_TOOL_CALL`, `CAP_VISION`, `CAP_REASONING`, `CAP_JSON_SCHEMA`, `CAP_PROMPT_CACHE`, `CAP_STREAMING`, `CAP_CODE_EXEC`, `CAP_LONG_CONTEXT`).
  - Context & output token window limits, 128-bit overflow-safe per-million-token micro-USD pricing (uncached input, output, cached input), quality score (`0..10000`), data residency (`US`, `EU`, `CN`, `APAC`, `Local`), integer EMA latency, and live health (`Healthy`, `Degraded`, `CircuitOpen`).
- **Four Deterministic Routing Strategies (`RoutingStrategy`)**:
  - `CheapestQualified` — minimum estimated micro-USD request cost among compliant qualified models.
  - `LowestLatency` — lowest live EMA latency among compliant qualified models.
  - `QualityFirst` — highest quality score within the effective `max_cost_micro_usd` budget.
  - `BalancedPareto` — pure-integer normalized weighted Pareto score (`cost_weight_bps + latency_weight_bps + quality_weight_bps == 10000`).
- **Strict Data Residency & Tenant Compliance Boundaries**:
  - Tenants restricted to `REGION_MASK_EU` (GDPR) or `REGION_MASK_LOCAL` (air-gapped on-prem) **never** cross regional boundaries even during cascading failover; returns `error.NoQualifiedModel` if no compliant candidate survives filtering.
  - Supports per-tenant model allowlists, model blocklists, provider blocklists, default & per-request cost budgets, and degraded-fallback toggles.
- **Dynamic Health Feedback & Ordered Cascading Fallback Chains**:
  - `recordOutcome` updates EMA latency, resets failure streaks on success, transitions `Healthy -> Degraded -> CircuitOpen` on consecutive failures, and supports cooldown-based half-open probing plus manual `resetModelHealth` / `tripModelCircuit`.
  - `routeAndPlanFallback` returns an ordered failover chain (`primary -> secondary -> fallback`) with estimated micro-USD costs and `ExcludedCandidate` diagnostics (`ExclusionReason`).
- **RFC 8878 Zstd (`"MRT1"`) Cold Archive & Lossless Recovery**:
  - 36-byte dual FNV-1a64 self-verifying `"MRT1"` frame compressed via `cap:pack`.
  - Supports full-router export, single-tenant privacy-isolated export (strictly excluding non-compliant residency models), single-bit tamper detection (`ChecksumMismatch`), and atomic staged cross-instance restore with `DebugAllocator` **0 bytes leaked**.

## Quick Start

```cp
const std = @import("std");
import {
    CAP_TOOL_CALL,
    CAP_REASONING,
    REGION_MASK_EU,
    ModelProfileInput,
    TenantPolicyInput,
    RouteRequest,
    OutcomeInput,
    ModelRouter,
} from "@cap/agent-model-router";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer _ = gpa.deinit();
    const alloc = gpa.allocator();

    let router = ModelRouter.init(alloc)?;
    defer router.deinit();

    router.registerModel(ModelProfileInput {
        model_id: "claude-3-7-sonnet-eu",
        provider: "anthropic-eu",
        capabilities: CAP_TOOL_CALL | CAP_REASONING,
        max_context_tokens: 200_000,
        max_output_tokens: 16_384,
        input_price_micro_usd_per_m: 3_300_000,
        output_price_micro_usd_per_m: 16_500_000,
        cached_input_price_micro_usd_per_m: 330_000,
        quality_score: 9_600,
        residency: .EU,
        initial_latency_ms: 820,
    })?;

    router.upsertTenantPolicy(TenantPolicyInput {
        tenant_id: "tenant-eu-bank",
        allowed_residency_mask: REGION_MASK_EU,
        default_strategy: .BalancedPareto,
    })?;

    let plan = router.routeAndPlanFallback(alloc, RouteRequest {
        tenant_id: "tenant-eu-bank",
        required_capabilities: CAP_TOOL_CALL | CAP_REASONING,
        estimated_input_tokens: 4_000,
        estimated_output_tokens: 1_000,
        max_fallback_count: 2,
    })?;
    defer plan.deinit();

    // Record live outcome to update EMA latency & circuit-breaker state
    * = router.recordOutcome(OutcomeInput {
        tenant_id: "tenant-eu-bank",
        model_id: plan.primary().model_id,
        success: true,
        latency_ms: 740,
        actual_cost_micro_usd: plan.primary().estimated_cost_micro_usd,
    })?;
}
```

## Key Exports

- **Constants**: `MRT_MAGIC` (`"MRT1"`), `MRT_VERSION`, `MRT_HEADER_SIZE` (`36`), `MRT_FLAG_ZSTD`, `CAP_*`, `REGION_MASK_*`, `DEFAULT_*`, `MAX_QUALITY_SCORE`, `BPS_SCALE`, `TOKENS_PER_MILLION`
- **Types**: `ModelRouterError`, `DataResidency`, `ModelHealth`, `RoutingStrategy`, `ExclusionReason`, `ParetoWeights`, `ModelRouterConfig`, `ModelProfileInput`, `ModelProfileView`, `ModelProfileList`, `TenantPolicyInput`, `TenantPolicyView`, `RouteRequest`, `RankedCandidate`, `ExcludedCandidate`, `RoutePlan`, `OutcomeInput`, `OutcomeReport`, `RouterMetrics`, `TenantRoutingStatsView`, `ArchiveHeader`, `ArchiveImportReport`
- **Utilities**: `computeFnv1a64`, `residencyMaskContains`, `estimateRequestCostMicroUsd`, `computeEmaLatencyMs`, `formatCapabilityMask`, `formatResidencyMask`, `inspectArchiveHeader`
- **Engine**: `ModelRouter` (`init`, `initWithConfig`, `deinit`, `registerModel`, `updateModelPricing`, `setModelEnabled`, `removeModel`, `hasModel`, `modelCount`, `getModelProfile`, `listModels`, `upsertTenantPolicy`, `removeTenantPolicy`, `hasTenant`, `tenantCount`, `getTenantPolicy`, `getTenantStats`, `routeAndPlanFallback`, `routePrimary`, `recordOutcome`, `resetModelHealth`, `tripModelCircuit`, `getMetrics`, `renderMarkdownReport`, `exportArchive`, `exportArchiveWithLevel`, `exportTenantArchive`, `exportTenantArchiveWithLevel`, `importArchive`)

## Testing

```bash
cap test -m cap/test/testCapAgentModelRouter.cp
```

## License

MIT
