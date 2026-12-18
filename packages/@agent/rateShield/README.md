# `@agent/rateShield`

Pure-CP, zero-FFI multi-tenant LLM upstream rate-limit shield and multi-key anti-429 failover router with deterministic `~init()` / `deinit()` RAII memory safety.

Positioned between `@agent/quota` (tenant admission) and `@agent/egressRelay` (outbound tunnel), `@agent/rateShield` protects multi-tenant AI gateways against upstream 429 storms, token-budget drift, and cascading provider outages across OpenAI, Anthropic, DeepSeek, Gemini, and tenant BYOK pools.

## Core Capabilities

1. **Dual-Dimension Fixed-Point Token Bucket / GCRA Limiter (`TokenBucket` / `DualRateLimiter`)**
   - Enforces both **RPM** and **TPM** simultaneously at both `(provider, key_id)` and `(tenant_id, provider)` layers using `u128` fixed-point arithmetic (`TOKEN_SCALE = 1_000_000`) for exact sub-millisecond refill with zero floating-point drift.
   - Supports pre-request token reservation (`acquire`) and post-request settlement (`reconcile`) that refunds unused estimated tokens or deducts overage into enforceable TPM debt.
2. **Multi-Key / Multi-Provider Weighted Failover Router (`KeyPoolRouter` / `RateShieldHub`)**
   - Separates tenant-owned BYOK keys (`KeyTier.Byok`) from shared fallback pools (`KeyTier.Shared`) with strict tenant isolation and per-tenant `allow_shared_fallback` enforcement.
   - Scores eligible healthy keys by `weight`, combined RPM/TPM headroom, and inverse in-flight concurrency load, with deterministic LRU/round-robin tie-breaking.
   - Automatically cools down keys on HTTP `429` / `503` / `529` and seamlessly fails over retries to the next healthy key.
3. **Upstream Rate-Limit Header Parser (`parseDurationMs`, `parseRetryAfterMs`, `parseRateLimitHeaders`)**
   - Case-insensitive zero-FFI parser for `Retry-After`, `Retry-After-Ms`, OpenAI `x-ratelimit-*`, and Anthropic `anthropic-ratelimit-*` headers.
   - Parses compound durations (`250ms`, `12s`, `1.5s`, `1m30s`, `2h5m10s`, `500us`) and dynamically calibrates local token buckets via `reconcileWithRawHeaders`.
4. **AIMD Concurrency Control (`AimdController`), 3-State Circuit Breaker (`ProviderCircuitBreaker`), & Retry-Storm Guard (`RetryBudget` / `computeBackoffMs`)**
   - Multiplicative concurrency contraction on `429`/`503`/`529` or high-latency spikes, with additive recovery on healthy streaks.
   - `Closed` / `Open` / `HalfOpen` per-key circuit breaker with bounded probe slots.
   - Sliding-window retry ratio budget + deterministic SplitMix64 equal-jitter exponential backoff (`computeBackoffMs`).
5. **RFC 8878 Zstd (`"RSH1"`) Full-State Archive & Restore (`exportArchive`, `importArchive`, `inspectArchiveHeader`)**
   - Dual FNV-1a64 self-verifying 36-byte `"RSH1"` frame compressed with `cap:pack`.
   - Losslessly persists and restores key pools, cooldown windows, token bucket watermarks, AIMD limits, circuit breaker states, tenant limits, and telemetry stats across warm/cold hibernation (~94.7% size reduction on 40-key/30-tenant pools).
6. **Zero-Allocation Tool Execution Governor & Loop Guard (`src/toolGovernor.cp`)**
   - `AgentToolGovernor` (`ToolGovPolicy`, `ToolLeaseHandle`, `ToolAcquireDecision`, `ToolBreakerState`, `ToolGovToolSnapshot`, `ToolGovernorStats`): zero-heap per-tool concurrency lease, sliding-window rate/cost cap, dedupe window, and circuit breaker.
   - `LoopGuard` (`CallSignature`, `LoopAction`): deterministic repeated-tool-call loop detector.

## Quick Start

```cp
const std = @import("std");
import {
    PROVIDER_OPENAI,
    HeaderPair,
    KeyPoolConfig,
    TenantLimitConfig,
    AcquireRequest,
    KeyPoolRouter,
    computeBackoffMs,
} from "@agent/rateShield";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    let router = KeyPoolRouter.init(alloc);
    defer router.deinit();

    const now_ms: u64 = 1_700_000_000_000;

    // 1. Register shared failover pool + tenant BYOK key
    router.addKey(KeyPoolConfig {
        key_id: "oai-shared-1",
        provider: PROVIDER_OPENAI,
        weight: 200,
        rpm_limit: 500,
        tpm_limit: 200_000,
    }, now_ms)?;

    router.addKey(KeyPoolConfig {
        key_id: "oai-byok-acme",
        provider: PROVIDER_OPENAI,
        owner_tenant_id: "tenant-acme",
        weight: 100,
        rpm_limit: 100,
        tpm_limit: 100_000,
    }, now_ms)?;

    router.setTenantLimit(TenantLimitConfig {
        tenant_id: "tenant-acme",
        provider: PROVIDER_OPENAI,
        rpm_limit: 120,
        tpm_limit: 150_000,
        allow_shared_fallback: true,
    }, now_ms)?;

    // 2. Acquire lease with estimated tokens (prefers tenant-acme's BYOK key)
    const grant = router.route(AcquireRequest {
        tenant_id: "tenant-acme",
        provider: PROVIDER_OPENAI,
        estimated_tokens: 2_000,
        now_ms: now_ms,
    })?;

    // 3. Reconcile after upstream response with real token count & rate-limit headers
    const headers: [2]HeaderPair = [
        HeaderPair { name: "x-ratelimit-remaining-requests", value: "98" },
        HeaderPair { name: "x-ratelimit-remaining-tokens", value: "98500" },
    ];
    const report = router.reportOutcome(
        grant.lease_id,
        1_450, // actual tokens -> 550 refunded automatically
        200,
        210,
        &headers,
        now_ms + 210,
    )?;

    // 4. Snapshot full state to RFC 8878 Zstd ("RSH1") archive
    const archive = router.exportSnapshot(alloc)?;
    defer alloc.free(archive);

    * = report;
    * = computeBackoffMs(1, 250, 30_000, 42);
}
```

## Verification

```bash
cap test -m cap/test/testCapAgentRateShield.cp
```
