// End-to-end test suite for @cap/llm-router
// Covers:
// 1. Priority-ordered route selection & automatic failover on 429 (Retry-After) and 503
// 2. Circuit breaker Closed -> Open -> HalfOpen -> Closed lifecycle + permanent open on 401
// 3. TenantQuotaGuard RPM token-bucket refill + spend budget ceiling + cross-tenant isolation
// 4. estimateCostMicroUsd & cumulative route stats / EWMA latency tracking
// 5. Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    LlmRouterError,
    CircuitState,
    FailureKind,
    QuotaVerdict,
    ProviderRoute,
    RouteStats,
    FailureOutcome,
    LlmRouter,
    TenantQuotaConfig,
    TenantUsageSnapshot,
    TenantQuotaGuard,
    classifyHttpStatus,
    parseRetryAfterMs,
    estimateCostMicroUsd,
} from "@cap/llm-router";

fn isAllow(v: QuotaVerdict): bool {
    return switch (v) {
        .Allow => true,
        else => false,
    };
}

fn isBudgetExceeded(v: QuotaVerdict): bool {
    return switch (v) {
        .BudgetExceeded => true,
        else => false,
    };
}

test("1. @cap/llm-router — Priority-ordered route selection & automatic failover on 429 (Retry-After) and 503", () => {
    const alloc = std.heap.page_allocator;
    let router = LlmRouter.initWithBackoff(alloc, 1000, 16000);
    defer router.deinit();

    // Verify helper parsers
    expect(classifyHttpStatus(429) == FailureKind.RateLimited429).toBe(true);
    expect(classifyHttpStatus(503) == FailureKind.Server5xx).toBe(true);
    expect(classifyHttpStatus(401) == FailureKind.Auth401_403).toBe(true);
    expect(classifyHttpStatus(403) == FailureKind.Auth401_403).toBe(true);
    expect(classifyHttpStatus(400) == FailureKind.BadRequest400).toBe(true);
    expect(classifyHttpStatus(408) == FailureKind.Timeout).toBe(true);
    expect_eq(parseRetryAfterMs(" 12 ").?, 12000 as i64);
    expect_eq(parseRetryAfterMs("1.5").?, 1500 as i64);
    expect(parseRetryAfterMs("") == null).toBe(true);
    expect(parseRetryAfterMs("not-a-number") == null).toBe(true);

    // Register 3 routes: primary (prio 1), secondary (prio 2, weight 200), tertiary (prio 2, weight 50)
    const r0 = router.addRoute(ProviderRoute {
        id: "openai-gpt4o",
        provider_name: "openai",
        model: "gpt-4o",
        priority: 1,
        weight: 100,
        max_failures: 3,
        open_cooldown_ms: 30000,
        input_micro_usd_per_1k: 2500,
        output_micro_usd_per_1k: 10000,
        enabled: true,
    })?;
    const r1 = router.addRoute(ProviderRoute {
        id: "anthropic-sonnet",
        provider_name: "anthropic",
        model: "claude-sonnet-4",
        priority: 2,
        weight: 200,
        max_failures: 3,
        open_cooldown_ms: 30000,
        input_micro_usd_per_1k: 3000,
        output_micro_usd_per_1k: 15000,
        enabled: true,
    })?;
    const r2 = router.addRoute(ProviderRoute {
        id: "gemini-pro",
        provider_name: "google",
        model: "gemini-2.5-pro",
        priority: 2,
        weight: 50,
        max_failures: 3,
        open_cooldown_ms: 30000,
        input_micro_usd_per_1k: 1250,
        output_micro_usd_per_1k: 5000,
        enabled: true,
    })?;

    expect_eq(router.routeCount(), 3 as usize);

    // Initial selection picks highest priority (r0)
    expect_eq(router.selectNextRoute(1000, 0).?, r0);

    // Excluding r0 via bitmask falls back to higher-weight priority-2 route (r1)
    expect_eq(router.selectNextRoute(1000, (1 as u64) << 0).?, r1);

    // Primary r0 hits HTTP 429 with Retry-After: 5 -> cooldown until 6000ms (still Closed, 1/3 failures)
    const out429 = router.recordFailure(r0, 429, "5", 1000)?;
    expect(out429.kind == FailureKind.RateLimited429).toBe(true);
    expect(out429.circuit_state == CircuitState.Closed).toBe(true);
    expect_eq(out429.backoff_ms, 5000 as i64);
    expect_eq(out429.cooldown_until_ms, 6000 as i64);

    // At t=2000, r0 is in Retry-After cooldown -> router automatically fails over to r1
    expect_eq(router.selectNextRoute(2000, 0).?, r1);

    // Secondary r1 hits HTTP 503 with no Retry-After -> exponential backoff 1000ms (until 3000ms)
    const out503 = router.recordFailure(r1, 503, "", 2000)?;
    expect(out503.kind == FailureKind.Server5xx).toBe(true);
    expect_eq(out503.backoff_ms, 1000 as i64);
    expect_eq(out503.cooldown_until_ms, 3000 as i64);

    // At t=2500, both r0 and r1 are cooling down -> router fails over to tertiary r2
    expect_eq(router.selectNextRoute(2500, 0).?, r2);

    // Client-side 400 BadRequest on r2 must NOT cool down or trip r2's circuit
    const out400 = router.recordFailure(r2, 400, "", 2500)?;
    expect(out400.kind == FailureKind.BadRequest400).toBe(true);
    expect_eq(out400.backoff_ms, 0 as i64);
    expect_eq(router.selectNextRoute(2500, 0).?, r2);

    // At t=3500, r1's 503 backoff has elapsed (r0 still cooling down until 6000) -> r1 selected
    expect_eq(router.selectNextRoute(3500, 0).?, r1);

    // At t=6000, r0's Retry-After has elapsed -> primary r0 is automatically restored
    expect_eq(router.selectNextRoute(6000, 0).?, r0);
});

test("2. @cap/llm-router — Circuit breaker Closed -> Open -> HalfOpen -> Closed lifecycle + permanent open on 401", () => {
    const alloc = std.heap.page_allocator;
    let router = LlmRouter.initWithBackoff(alloc, 500, 4000);
    defer router.deinit();

    const primary = router.addRoute(ProviderRoute {
        id: "primary",
        provider_name: "openai",
        model: "gpt-4o",
        priority: 1,
        weight: 100,
        max_failures: 2,
        open_cooldown_ms: 10000,
        enabled: true,
    })?;
    const backup = router.addRoute(ProviderRoute {
        id: "backup",
        provider_name: "anthropic",
        model: "claude-sonnet-4",
        priority: 2,
        weight: 100,
        max_failures: 3,
        open_cooldown_ms: 10000,
        enabled: true,
    })?;

    // 1st failure (502): remains Closed, consecutive_failures = 1, exp backoff = 500ms
    const f1 = router.recordFailure(primary, 502, "", 1000)?;
    expect(f1.circuit_state == CircuitState.Closed).toBe(true);
    expect_eq(f1.backoff_ms, 500 as i64);

    // 2nd failure (503): reaches max_failures=2 -> trips to Open for 10000ms (until 12000ms)
    const f2 = router.recordFailure(primary, 503, "", 2000)?;
    expect(f2.circuit_state == CircuitState.Open).toBe(true);
    expect_eq(f2.backoff_ms, 1000 as i64);
    expect_eq(router.getStats(primary).?.open_until_ms, 12000 as i64);

    // While Open (t=5000), router skips primary and picks backup
    expect_eq(router.selectNextRoute(5000, 0).?, backup);
    expect(router.getStats(primary).?.circuit_state == CircuitState.Open).toBe(true);

    // At t=12000, open_cooldown_ms has elapsed -> primary transitions Open -> HalfOpen and is probed
    expect_eq(router.selectNextRoute(12000, 0).?, primary);
    expect(router.getStats(primary).?.circuit_state == CircuitState.HalfOpen).toBe(true);

    // If HalfOpen probe fails -> immediately re-opens circuit!
    const f_probe = router.recordFailure(primary, 500, "", 12100)?;
    expect(f_probe.circuit_state == CircuitState.Open).toBe(true);
    expect_eq(router.selectNextRoute(15000, 0).?, backup);

    // Wait for second open cooldown (12100 + 10000 = 22100) -> transitions back to HalfOpen
    expect_eq(router.selectNextRoute(22100, 0).?, primary);
    expect(router.getStats(primary).?.circuit_state == CircuitState.HalfOpen).toBe(true);

    // Probe succeeds -> transitions HalfOpen -> Closed and resets failure counter
    * = router.recordSuccess(primary, 180, 500, 200)?;
    const st_closed = router.getStats(primary).?;
    expect(st_closed.circuit_state == CircuitState.Closed).toBe(true);
    expect_eq(st_closed.consecutive_failures, 0 as u32);

    // Auth failure (401) permanently opens backup circuit even after huge time advance
    const f_auth = router.recordFailure(backup, 401, "", 23000)?;
    expect(f_auth.kind == FailureKind.Auth401_403).toBe(true);
    expect(f_auth.circuit_state == CircuitState.Open).toBe(true);
    expect(f_auth.permanently_open).toBe(true);

    // Excluding primary, backup must NEVER auto-recover even 10 days later
    expect(router.selectNextRoute(23000 + 864_000_000, (1 as u64) << 0) == null).toBe(true);

    // Operator rotates API key and calls resetCircuit -> backup is healthy again
    router.resetCircuit(backup)?;
    expect_eq(router.selectNextRoute(24000, (1 as u64) << 0).?, backup);
    expect(router.getStats(backup).?.permanently_open).toBe(false);
});

test("3. @cap/llm-router — TenantQuotaGuard RPM token-bucket refill + spend budget ceiling + cross-tenant isolation", () => {
    const alloc = std.heap.page_allocator;
    let guard = TenantQuotaGuard.init(alloc);
    defer guard.deinit();

    // Tenant A: 60 RPM (1 req/sec), burst=2, max spend = 10_000 micro-USD ($0.01) per 60s window
    guard.configureTenant("tenant_a", TenantQuotaConfig {
        rpm_limit: 60,
        burst_capacity: 2,
        max_micro_usd: 10000,
        window_ms: 60000,
    }, 0)?;

    // Tenant B: 120 RPM, burst=3, max spend = 50_000 micro-USD
    guard.configureTenant("tenant_b", TenantQuotaConfig {
        rpm_limit: 120,
        burst_capacity: 3,
        max_micro_usd: 50000,
        window_ms: 60000,
    }, 0)?;

    expect_eq(guard.tenantCount(), 2 as usize);

    // Tenant A consumes burst of 2 requests at t=0
    const v1 = guard.checkAndConsume("tenant_a", 2000, 0)?;
    const v2 = guard.checkAndConsume("tenant_a", 2000, 0)?;
    expect(isAllow(v1)).toBe(true);
    expect(isAllow(v2)).toBe(true);

    // 3rd request at t=0 is RateLimited with retry_ms == 1000ms (1 req/sec)
    const v3 = guard.checkAndConsume("tenant_a", 2000, 0)?;
    let rate_limited_ms: i64 = 0;
    switch (v3) {
        .RateLimited retry_ms => { rate_limited_ms = retry_ms; },
        else => {},
    }
    expect_eq(rate_limited_ms, 1000 as i64);

    // Cross-tenant isolation: Tenant B is completely unaffected by Tenant A's rate limit
    const vb1 = guard.checkAndConsume("tenant_b", 5000, 0)?;
    expect(isAllow(vb1)).toBe(true);

    // Advance 500ms -> Tenant A only has 0.5 tokens -> still RateLimited (~500ms)
    const v4 = guard.checkAndConsume("tenant_a", 2000, 500)?;
    let retry_half: i64 = 0;
    switch (v4) {
        .RateLimited retry_ms => { retry_half = retry_ms; },
        else => {},
    }
    expect_eq(retry_half, 500 as i64);

    // Advance to t=1000ms -> 1.0 token refilled -> Allowed!
    const v5 = guard.checkAndConsume("tenant_a", 2000, 1000)?;
    expect(isAllow(v5)).toBe(true);

    // Record 9_000 micro-USD spend for Tenant A
    guard.recordSpend("tenant_a", 9000, 1000)?;

    // Request estimating 2_000 micro-USD exceeds 10_000 ceiling -> BudgetExceeded
    const v6 = guard.checkAndConsume("tenant_a", 2000, 2000)?;
    expect(isBudgetExceeded(v6)).toBe(true);

    // Request estimating 1_000 micro-USD fits within remaining 1_000 -> Allowed
    const v7 = guard.checkAndConsume("tenant_a", 1000, 2000)?;
    expect(isAllow(v7)).toBe(true);
    guard.recordSpend("tenant_a", 1000, 2000)?;

    // Now spent == 10_000 == ceiling -> even 0-cost estimate is BudgetExceeded
    const v8 = guard.checkAndConsume("tenant_a", 0, 3000)?;
    expect(isBudgetExceeded(v8)).toBe(true);

    // Tenant B still has full budget & tokens
    const vb2 = guard.checkAndConsume("tenant_b", 10000, 3000)?;
    expect(isAllow(vb2)).toBe(true);

    // Window rollover at t=60_000ms resets Tenant A's spend back to 0 -> Allowed again!
    const v9 = guard.checkAndConsume("tenant_a", 4000, 60000)?;
    expect(isAllow(v9)).toBe(true);

    const usage_a = guard.getTenantUsage("tenant_a").?;
    expect_eq(usage_a.spent_micro_usd, 0 as u64);
    expect_eq(usage_a.rate_limited_count, 2 as u64);
    expect_eq(usage_a.budget_exceeded_count, 2 as u64);
    expect_eq(usage_a.total_requests, 5 as u64);
});

test("4. @cap/llm-router — estimateCostMicroUsd & cumulative route stats / EWMA latency tracking", () => {
    // 1000 input @ 2500 micro-USD/1k + 500 output @ 10000 micro-USD/1k = 2500 + 5000 = 7500
    expect_eq(estimateCostMicroUsd(1000, 500, 2500, 10000), 7500 as u64);
    // Combined precision: 500 in @ 1 + 500 out @ 1 = 1000/1000 = 1 micro-USD
    expect_eq(estimateCostMicroUsd(500, 500, 1, 1), 1 as u64);
    // Zero tokens => 0 cost
    expect_eq(estimateCostMicroUsd(0, 0, 10000, 30000), 0 as u64);

    const alloc = std.heap.page_allocator;
    let router = LlmRouter.init(alloc);
    defer router.deinit();

    const r0 = router.addRoute(ProviderRoute {
        id: "claude-opus",
        provider_name: "anthropic",
        model: "claude-opus-4",
        priority: 1,
        input_micro_usd_per_1k: 15000,
        output_micro_usd_per_1k: 75000,
        enabled: true,
    })?;
    const r1 = router.addRoute(ProviderRoute {
        id: "gpt-4o-mini",
        provider_name: "openai",
        model: "gpt-4o-mini",
        priority: 2,
        input_micro_usd_per_1k: 150,
        output_micro_usd_per_1k: 600,
        enabled: true,
    })?;

    // 1st success on r0: 200ms latency, 2000 in + 1000 out => 30000 + 75000 = 105000 micro-USD
    const c1 = router.recordSuccess(r0, 200, 2000, 1000)?;
    expect_eq(c1, 105000 as u64);
    expect(router.getStats(r0).?.ewma_latency_ms == 200.0).toBe(true);

    // 2nd success on r0: 600ms latency => EWMA = 0.25 * 600 + 0.75 * 200 = 300.0ms
    const c2 = router.recordSuccess(r0, 600, 1000, 500)?;
    expect_eq(c2, 52500 as u64);

    // 1st success on r1: 80ms latency, 4000 in + 2000 out => 600 + 1200 = 1800 micro-USD
    const c3 = router.recordSuccess(r1, 80, 4000, 2000)?;
    expect_eq(c3, 1800 as u64);

    const st0 = router.getStats(r0).?;
    expect_eq(st0.total_requests, 2 as u64);
    expect_eq(st0.total_successes, 2 as u64);
    expect_eq(st0.total_input_tokens, 3000 as u64);
    expect_eq(st0.total_output_tokens, 1500 as u64);
    expect_eq(st0.total_cost_micro_usd, 157500 as u64);
    expect_eq(st0.last_latency_ms, 600 as u64);
    expect(st0.ewma_latency_ms == 300.0).toBe(true);

    // Cumulative router cost across all routes = 157500 + 1800 = 159300
    expect_eq(router.totalCostMicroUsd(), 159300 as u64);
});

test("5. @cap/llm-router — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        // 5a. Automatic `~init()` RAII on scope exit (no explicit `defer deinit()`)
        let auto_router = LlmRouter.init(alloc);
        const idx0 = auto_router.addRoute(ProviderRoute {
            id: "auto-r0",
            provider_name: "openai",
            model: "gpt-4o",
            priority: 1,
            input_micro_usd_per_1k: 2500,
            output_micro_usd_per_1k: 10000,
            enabled: true,
        })?;
        * = auto_router.recordSuccess(idx0, 120, 1000, 500)?;

        let auto_guard = TenantQuotaGuard.init(alloc);
        auto_guard.configureTenant("raii_tenant", TenantQuotaConfig {
            rpm_limit: 30,
            burst_capacity: 5,
            max_micro_usd: 50000,
            window_ms: 60000,
        }, 100)?;
        expect(isAllow(auto_guard.checkAndConsume("raii_tenant", 1000, 100)?)).toBe(true);
        auto_guard.recordSpend("raii_tenant", 1000, 100)?;

        // 5b. Explicit `defer deinit()` + idempotent `~init()` at scope exit
        let explicit_router = LlmRouter.init(alloc);
        defer explicit_router.deinit();
        * = explicit_router.addRoute(ProviderRoute {
            id: "exp-r0",
            provider_name: "anthropic",
            model: "claude-sonnet-4",
            priority: 1,
            enabled: true,
        })?;

        let explicit_guard = TenantQuotaGuard.init(alloc);
        defer explicit_guard.deinit();
        explicit_guard.configureTenant("exp_tenant", TenantQuotaConfig {
            rpm_limit: 10,
            max_micro_usd: 1000,
        }, 0)?;
        // Reconfigure existing tenant (updates in place, zero leaked string)
        explicit_guard.configureTenant("exp_tenant", TenantQuotaConfig {
            rpm_limit: 20,
            max_micro_usd: 2000,
        }, 10)?;

        // 5c. Error paths must leak zero bytes
        let dup_err = false;
        * = explicit_router.addRoute(ProviderRoute {
            id: "exp-r0",
            provider_name: "anthropic",
            model: "claude-sonnet-4",
            priority: 2,
            enabled: true,
        }) catch |e| {
            if (e == LlmRouterError.DuplicateRouteId) {
                dup_err = true;
            }
        };
        expect(dup_err).toBe(true);

        let invalid_route_err = false;
        * = explicit_router.addRoute(ProviderRoute {
            id: "",
            provider_name: "openai",
            model: "gpt-4o",
        }) catch |e| {
            if (e == LlmRouterError.InvalidRoute) {
                invalid_route_err = true;
            }
        };
        expect(invalid_route_err).toBe(true);

        let empty_tenant_err = false;
        * = explicit_guard.configureTenant("", TenantQuotaConfig {}, 0) catch |e| {
            if (e == LlmRouterError.EmptyTenantId) {
                empty_tenant_err = true;
            }
        };
        expect(empty_tenant_err).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
