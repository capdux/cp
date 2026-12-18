// End-to-end test suite for @cap/agent-rate-shield
// Covers 5 comprehensive scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Dual-dimension RPM/TPM rate limiting + pre-reserve & exact reconcile (refund + overage debt)
//   2. Multi-key weighted routing + 429/503/529 auto-cooldown failover + BYOK tenant isolation
//   3. Retry-After & compound duration (`250ms`, `1m30s`, `2h5m10s`) header parser + watermark calibration
//   4. AIMD concurrency contraction/recovery + 3-state circuit breaker + retry-storm budget & backoff
//   5. RFC 8878 Zstd ("RSH1") full-state archive compression, tamper rejection & lossless restore

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    RSH_MAGIC,
    RSH_HEADER_SIZE,
    MS_PER_MINUTE,
    BPS_SCALE,
    PROVIDER_OPENAI,
    PROVIDER_ANTHROPIC,
    RateShieldError,
    KeyTier,
    KeyHealthStatus,
    CircuitState,
    HeaderPair,
    RateLimitHeaders,
    KeyPoolConfig,
    TenantLimitConfig,
    CircuitBreakerConfig,
    AimdConfig,
    RetryBudgetConfig,
    RateShieldConfig,
    AcquireRequest,
    RateShieldHub,
    KeyPoolRouter,
    parseDurationMs,
    parseRetryAfterMs,
    parseRateLimitHeaders,
    computeBackoffMs,
    inspectArchiveHeader,
} from "@cap/agent-rate-shield";

// ============================================================================
// Scenario 1: Dual-Dimension RPM/TPM + Pre-Reserve & Exact Reconcile
// ============================================================================

test("1. @cap/agent-rate-shield — RPM/TPM dual-dimension limiter & exact reconcile refund/debt", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = RateShieldHub.init(alloc);
        defer hub.deinit();

        const t0: u64 = 1_700_000_000_000;

        // Register a shared OpenAI key: 3 RPM, 2000 TPM
        hub.registerKey(KeyPoolConfig {
            key_id: "oai-shared-1",
            provider: PROVIDER_OPENAI,
            weight: 100,
            rpm_limit: 3,
            tpm_limit: 2_000,
            initial_concurrency: 8,
            min_concurrency: 2,
            max_concurrency: 16,
        }, t0)?;

        // Register tenant-level cap: 10 RPM, 800 TPM (tighter TPM than key)
        hub.registerTenantLimit(TenantLimitConfig {
            tenant_id: "tenant-alpha",
            provider: PROVIDER_OPENAI,
            rpm_limit: 10,
            tpm_limit: 800,
        }, t0)?;

        // 1) Pre-reserve 600 tokens, actual usage is only 200 -> 400 tokens refunded!
        const g1 = hub.acquire(AcquireRequest {
            tenant_id: "tenant-alpha",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 600,
            now_ms: t0,
        })?;
        expect(std.mem.eql(u8, g1.key_id, "oai-shared-1"));
        expect_eq(g1.remaining_tpm_approx, 1_400);
        expect_eq(hub.activeLeaseCount(), 1);

        const r1 = hub.reconcile(g1.lease_id, 200, 200, 120, RateLimitHeaders {}, t0 + 100)?;
        expect_eq(r1.tokens_refunded, 400);
        expect_eq(r1.tokens_extra_deducted, 0);
        expect_eq(hub.activeLeaseCount(), 0);

        // Tenant TPM was 800 - 600 + 400 = 600 (+ small refill over 100ms)
        const tl_snap1 = hub.getTenantLimitSnapshot("tenant-alpha", PROVIDER_OPENAI, t0 + 100)?;
        expect(tl_snap1.remaining_tpm >= 600);

        // 2) Pre-reserve 300 tokens, actual usage is 900 -> 600 extra deducted, creating tenant TPM debt
        const g2 = hub.acquire(AcquireRequest {
            tenant_id: "tenant-alpha",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 300,
            now_ms: t0 + 100,
        })?;
        const r2 = hub.reconcile(g2.lease_id, 900, 200, 150, RateLimitHeaders {}, t0 + 200)?;
        expect_eq(r2.tokens_refunded, 0);
        expect_eq(r2.tokens_extra_deducted, 600);

        const tl_snap2 = hub.getTenantLimitSnapshot("tenant-alpha", PROVIDER_OPENAI, t0 + 200)?;
        expect_eq(tl_snap2.remaining_tpm, 0);
        expect(tl_snap2.tpm_debt > 0);

        // 3) Next request from tenant-alpha must be rejected with TokenLimitExceeded due to TPM debt
        let tpm_denied = false;
        * = hub.acquire(AcquireRequest {
            tenant_id: "tenant-alpha",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 50,
            now_ms: t0 + 250,
        }) catch |e| {
            if (e == RateShieldError.TokenLimitExceeded) tpm_denied = true;
        };
        expect(tpm_denied);

        // 4) Another tenant (tenant-beta) sharing the key can still use remaining RPM (1 left)
        const g3 = hub.acquire(AcquireRequest {
            tenant_id: "tenant-beta",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 100,
            now_ms: t0 + 300,
        })?;
        * = hub.reconcile(g3.lease_id, 100, 200, 80, RateLimitHeaders {}, t0 + 350)?;

        // 4th request within same second hits key RPM limit (3/3 consumed)
        let rpm_denied = false;
        * = hub.acquire(AcquireRequest {
            tenant_id: "tenant-beta",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 10,
            now_ms: t0 + 400,
        }) catch |e| {
            if (e == RateShieldError.RateLimitExceeded) rpm_denied = true;
        };
        expect(rpm_denied);

        // 5) Advance 1 full minute -> both key RPM/TPM and tenant TPM debt fully recover
        const t1 = t0 + MS_PER_MINUTE + 1_000;
        const g4 = hub.acquire(AcquireRequest {
            tenant_id: "tenant-alpha",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 500,
            now_ms: t1,
        })?;
        * = hub.reconcile(g4.lease_id, 500, 200, 90, RateLimitHeaders {}, t1 + 50)?;
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Multi-Key Weighted Routing, 429 Failover & BYOK Isolation
// ============================================================================

test("2. @cap/agent-rate-shield — Multi-key weighted routing, 429 cooldown failover & BYOK isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let router = KeyPoolRouter.init(alloc);
        defer router.deinit();

        const t0: u64 = 1_700_010_000_000;

        // Shared pool: primary (weight 300) and backup (weight 100)
        router.addKey(KeyPoolConfig {
            key_id: "shared-primary",
            provider: PROVIDER_ANTHROPIC,
            weight: 300,
            rpm_limit: 100,
            tpm_limit: 200_000,
            default_cooldown_ms: 10_000,
        }, t0)?;
        router.addKey(KeyPoolConfig {
            key_id: "shared-backup",
            provider: PROVIDER_ANTHROPIC,
            weight: 100,
            rpm_limit: 100,
            tpm_limit: 200_000,
            default_cooldown_ms: 10_000,
        }, t0)?;

        // Enterprise tenant BYOK key (isolated to tenant-enterprise)
        router.addKey(KeyPoolConfig {
            key_id: "byok-ent-1",
            provider: PROVIDER_ANTHROPIC,
            owner_tenant_id: "tenant-enterprise",
            weight: 50,
            rpm_limit: 50,
            tpm_limit: 100_000,
            default_cooldown_ms: 8_000,
        }, t0)?;

        // Lock tenant-strict to BYOK only (no shared fallback)
        router.setTenantLimit(TenantLimitConfig {
            tenant_id: "tenant-strict",
            provider: PROVIDER_ANTHROPIC,
            rpm_limit: 50,
            tpm_limit: 100_000,
            allow_shared_fallback: false,
        }, t0)?;

        // 1) tenant-enterprise prefers its own BYOK key even though shared-primary has higher weight
        const g_ent = router.route(AcquireRequest {
            tenant_id: "tenant-enterprise",
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 1_000,
            now_ms: t0,
        })?;
        expect(std.mem.eql(u8, g_ent.key_id, "byok-ent-1"));
        expect(g_ent.key_tier == .Byok);

        // 2) tenant-free MUST NOT see tenant-enterprise's BYOK key; gets highest-weight shared-primary
        const g_free1 = router.route(AcquireRequest {
            tenant_id: "tenant-free",
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 1_000,
            now_ms: t0,
        })?;
        expect(std.mem.eql(u8, g_free1.key_id, "shared-primary"));
        expect(g_free1.key_tier == .Shared);

        // 3) shared-primary returns HTTP 429 with Retry-After: 20 -> enters 20s cooldown
        const hdrs_429: [1]HeaderPair = [
            HeaderPair { name: "Retry-After", value: "20" },
        ];
        const empty_hdrs: [0]HeaderPair = [];
        const rep_429 = router.reportOutcome(g_free1.lease_id, 0, 429, 250, &hdrs_429, t0 + 250)?;
        expect_eq(rep_429.cooldown_applied_ms, 20_000);

        const snap_prim = router.hub.getKeySnapshot("shared-primary", t0 + 300)?;
        expect(snap_prim.health == .Cooldown);

        // 4) Retry seamlessly fails over to shared-backup
        const g_free2 = router.route(AcquireRequest {
            tenant_id: "tenant-free",
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 1_000,
            now_ms: t0 + 300,
            is_retry: true,
            exclude_key_id: "shared-primary",
        })?;
        expect(std.mem.eql(u8, g_free2.key_id, "shared-backup"));
        * = router.reportOutcome(g_free2.lease_id, 950, 200, 180, &empty_hdrs, t0 + 500)?;
        expect_eq(router.hub.getStats().total_failover_switches, 1);

        // 5) BYOK key hits 529 -> tenant-enterprise automatically falls back to healthy shared-backup
        * = router.reportOutcome(g_ent.lease_id, 0, 529, 400, &empty_hdrs, t0 + 400)?;
        const g_ent_fb = router.route(AcquireRequest {
            tenant_id: "tenant-enterprise",
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 500,
            now_ms: t0 + 450,
            is_retry: true,
        })?;
        expect(std.mem.eql(u8, g_ent_fb.key_id, "shared-backup"));
        expect(g_ent_fb.key_tier == .Shared);
        * = router.reportOutcome(g_ent_fb.lease_id, 500, 200, 100, &empty_hdrs, t0 + 550)?;

        // 6) tenant-strict (allow_shared_fallback = false, no BYOK key) is strictly denied
        let strict_denied = false;
        * = router.route(AcquireRequest {
            tenant_id: "tenant-strict",
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 100,
            now_ms: t0 + 600,
        }) catch |e| {
            if (e == RateShieldError.NoHealthyKeyAvailable) strict_denied = true;
        };
        expect(strict_denied);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Rate-Limit Header Parsing & Local Watermark Calibration
// ============================================================================

test("3. @cap/agent-rate-shield — Retry-After & compound duration header parser + bucket calibration", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 1) Duration & Retry-After unit coverage
        expect_eq(parseRetryAfterMs("12")?, 12_000);
        expect_eq(parseRetryAfterMs("0.5")?, 500);
        expect_eq(parseDurationMs("250ms")?, 250);
        expect_eq(parseDurationMs("12s")?, 12_000);
        expect_eq(parseDurationMs("1m30s")?, 90_000);
        expect_eq(parseDurationMs("2h5m10s")?, 7_510_000);
        expect_eq(parseDurationMs("500us")?, 1);
        expect_eq(parseDurationMs("  1.5s  ")?, 1_500);

        let bad_hdr = false;
        * = parseDurationMs("not-a-duration") catch |e| {
            if (e == RateShieldError.InvalidHeaderValue) bad_hdr = true;
        };
        expect(bad_hdr);

        // 2) Full OpenAI-style header parsing (case-insensitive)
        const raw_headers: [7]HeaderPair = [
            HeaderPair { name: "X-RateLimit-Limit-Requests", value: "500" },
            HeaderPair { name: "x-ratelimit-remaining-requests", value: "2" },
            HeaderPair { name: "X-RateLimit-Limit-Tokens", value: "200000" },
            HeaderPair { name: "x-ratelimit-remaining-tokens", value: "450" },
            HeaderPair { name: "x-ratelimit-reset-requests", value: "1m30s" },
            HeaderPair { name: "x-ratelimit-reset-tokens", value: "250ms" },
            HeaderPair { name: "Retry-After", value: "15" },
        ];
        const parsed = parseRateLimitHeaders(&raw_headers);
        expect_eq(parsed.limit_requests.?, 500);
        expect_eq(parsed.remaining_requests.?, 2);
        expect_eq(parsed.limit_tokens.?, 200_000);
        expect_eq(parsed.remaining_tokens.?, 450);
        expect_eq(parsed.reset_requests_ms.?, 90_000);
        expect_eq(parsed.reset_tokens_ms.?, 250);
        expect_eq(parsed.retry_after_ms.?, 15_000);
        expect_eq(parsed.suggestedCooldownMs(5_000), 90_000);

        // 3) Local bucket calibration via reconcileWithRawHeaders
        let hub = RateShieldHub.init(alloc);
        defer hub.deinit();
        const t0: u64 = 1_700_020_000_000;

        hub.registerKey(KeyPoolConfig {
            key_id: "oai-cal-1",
            provider: PROVIDER_OPENAI,
            rpm_limit: 500,
            tpm_limit: 200_000,
        }, t0)?;

        const g = hub.acquire(AcquireRequest {
            tenant_id: "t-cal",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 1_000,
            now_ms: t0,
        })?;

        // Upstream tells us only 2 requests and 450 tokens remain (e.g., shared with another worker)
        const cal_headers: [2]HeaderPair = [
            HeaderPair { name: "x-ratelimit-remaining-requests", value: "2" },
            HeaderPair { name: "x-ratelimit-remaining-tokens", value: "450" },
        ];
        const rep = hub.reconcileWithRawHeaders(g.lease_id, 1_000, 200, 120, &cal_headers, t0 + 120)?;
        expect(rep.headers_calibrated);

        const snap = hub.getKeySnapshot("oai-cal-1", t0 + 120)?;
        expect_eq(snap.remaining_rpm, 2);
        expect_eq(snap.remaining_tpm, 450);

        // Requesting 500 tokens immediately must now be rejected locally before hitting upstream 429!
        let pre_blocked = false;
        * = hub.acquire(AcquireRequest {
            tenant_id: "t-cal",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 500,
            now_ms: t0 + 120,
        }) catch |e| {
            if (e == RateShieldError.TokenLimitExceeded) pre_blocked = true;
        };
        expect(pre_blocked);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: AIMD Concurrency, 3-State Circuit Breaker & Retry Budget Storm Guard
// ============================================================================

test("4. @cap/agent-rate-shield — AIMD contraction/recovery, 3-state circuit breaker & retry budget", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const cfg = RateShieldConfig {
            circuit: CircuitBreakerConfig {
                failure_threshold: 3,
                consecutive_429_threshold: 2,
                open_duration_ms: 5_000,
                half_open_max_probes: 1,
                half_open_success_threshold: 2,
            },
            aimd: AimdConfig {
                additive_increase_step: 2,
                successes_per_increase: 2,
                multiplicative_decrease_bps: 5_000,
                high_latency_threshold_ms: 10_000,
                latency_decrease_bps: 8_000,
            },
            retry_budget: RetryBudgetConfig {
                window_ms: 60_000,
                max_retry_ratio_bps: 2_000, // 20%
                min_free_retries_per_window: 2,
                base_backoff_ms: 200,
                max_backoff_ms: 5_000,
            },
        };
        let hub = RateShieldHub.initWithConfig(alloc, cfg)?;
        defer hub.deinit();

        const t0: u64 = 1_700_030_000_000;
        hub.registerKey(KeyPoolConfig {
            key_id: "cb-key-1",
            provider: PROVIDER_OPENAI,
            rpm_limit: 500,
            tpm_limit: 500_000,
            initial_concurrency: 10,
            min_concurrency: 2,
            max_concurrency: 20,
            default_cooldown_ms: 1_000,
        }, t0)?;

        // 1) Two consecutive 429s -> AIMD drops 10 -> 5 -> 2, and circuit trips Closed -> Open!
        const g1 = hub.acquire(AcquireRequest {
            tenant_id: "t1",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 100,
            now_ms: t0,
        })?;
        const r1 = hub.reconcile(g1.lease_id, 0, 429, 100, RateLimitHeaders {}, t0 + 100)?;
        expect_eq(r1.new_concurrency_limit, 5);
        expect(r1.circuit_state == .Closed);

        // Wait past 1s key cooldown, hit second 429 -> circuit opens!
        const g2 = hub.acquire(AcquireRequest {
            tenant_id: "t1",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 100,
            now_ms: t0 + 1_200,
        })?;
        const r2 = hub.reconcile(g2.lease_id, 0, 429, 100, RateLimitHeaders {}, t0 + 1_300)?;
        expect_eq(r2.new_concurrency_limit, 2);
        expect(r2.circuit_state == .Open);

        // While circuit is Open (even after 1s key cooldown expires at t0+2300), acquire returns CircuitOpen
        let open_err = false;
        * = hub.acquire(AcquireRequest {
            tenant_id: "t1",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 100,
            now_ms: t0 + 2_500,
        }) catch |e| {
            if (e == RateShieldError.CircuitOpen) open_err = true;
        };
        expect(open_err);

        // 2) Advance past 5s open_duration_ms -> transitions to HalfOpen; 2 probe successes close it
        //    and AIMD additively recovers 2 -> 4!
        const t_ho = t0 + 6_500;
        const p1 = hub.acquire(AcquireRequest {
            tenant_id: "t1",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 100,
            now_ms: t_ho,
        })?;
        const rp1 = hub.reconcile(p1.lease_id, 100, 200, 90, RateLimitHeaders {}, t_ho + 90)?;
        expect(rp1.circuit_state == .HalfOpen);

        const p2 = hub.acquire(AcquireRequest {
            tenant_id: "t1",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 100,
            now_ms: t_ho + 150,
        })?;
        const rp2 = hub.reconcile(p2.lease_id, 100, 200, 95, RateLimitHeaders {}, t_ho + 250)?;
        expect(rp2.circuit_state == .Closed);
        expect_eq(rp2.new_concurrency_limit, 4); // AIMD additive increase (+2 after 2 successes)

        // 3) RetryBudget storm guard: min_free_retries=2, then 20% ratio cap blocks storm retries
        const rt1 = hub.acquire(AcquireRequest {
            tenant_id: "t1",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 50,
            now_ms: t_ho + 300,
            is_retry: true,
        })?;
        * = hub.reconcile(rt1.lease_id, 50, 200, 80, RateLimitHeaders {}, t_ho + 350)?;

        const rt2 = hub.acquire(AcquireRequest {
            tenant_id: "t1",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 50,
            now_ms: t_ho + 400,
            is_retry: true,
        })?;
        * = hub.reconcile(rt2.lease_id, 50, 200, 80, RateLimitHeaders {}, t_ho + 450)?;

        // Total requests so far = 6, retries = 2 (33% > 20%) -> 3rd retry must be blocked!
        let storm_blocked = false;
        * = hub.acquire(AcquireRequest {
            tenant_id: "t1",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 50,
            now_ms: t_ho + 500,
            is_retry: true,
        }) catch |e| {
            if (e == RateShieldError.RetryBudgetExhausted) storm_blocked = true;
        };
        expect(storm_blocked);

        // 4) Deterministic jittered exponential backoff
        const b0_a = computeBackoffMs(0, 200, 5_000, 42);
        const b0_b = computeBackoffMs(0, 200, 5_000, 42);
        const b3 = computeBackoffMs(3, 200, 5_000, 42);
        const b10 = computeBackoffMs(10, 200, 5_000, 42);
        expect_eq(b0_a, b0_b);
        expect(b0_a >= 100 && b0_a <= 200);
        expect(b3 >= 800 && b3 <= 1_600);
        expect(b10 >= 2_500 && b10 <= 5_000);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("RSH1") Full-State Archive, Tamper Check & Restore
// ============================================================================

test("5. @cap/agent-rate-shield — RFC 8878 Zstd (RSH1) archive compression, tamper rejection & lossless restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub_a = RateShieldHub.init(alloc);
        defer hub_a.deinit();

        const t0: u64 = 1_700_040_000_000;

        // Populate 40 multi-provider keys (shared + BYOK) and 30 tenant limits
        let i: usize = 0;
        let name_buf: [64]u8 = undefined;
        let tenant_buf: [64]u8 = undefined;
        while (i < 40) {
            const prov = if (i % 2 == 0) PROVIDER_OPENAI else PROVIDER_ANTHROPIC;
            const key_name = std.fmt.bufPrint(&name_buf, "pool-key-{d:0>3}", .{i}) catch unreachable;
            const owner = if (i % 4 == 0)
                (std.fmt.bufPrint(&tenant_buf, "tenant-{d:0>3}", .{i}) catch unreachable)
            else
                "";

            hub_a.registerKey(KeyPoolConfig {
                key_id: key_name,
                provider: prov,
                owner_tenant_id: owner,
                weight: (100 + (i % 5) * 20) as u32,
                rpm_limit: 120,
                tpm_limit: 250_000,
                initial_concurrency: 16,
                min_concurrency: 2,
                max_concurrency: 64,
            }, t0)?;
            i += 1;
        }

        let ti: usize = 0;
        while (ti < 30) {
            const prov = if (ti % 2 == 0) PROVIDER_OPENAI else PROVIDER_ANTHROPIC;
            const t_name = std.fmt.bufPrint(&tenant_buf, "tenant-{d:0>3}", .{ti}) catch unreachable;
            hub_a.registerTenantLimit(TenantLimitConfig {
                tenant_id: t_name,
                provider: prov,
                rpm_limit: 60,
                tpm_limit: 120_000,
                allow_shared_fallback: (ti % 3 != 0),
            }, t0)?;
            ti += 1;
        }

        // Drive real traffic including a 429 cooldown so dynamic state is serialized
        const g1 = hub_a.acquire(AcquireRequest {
            tenant_id: "tenant-000",
            provider: PROVIDER_OPENAI,
            estimated_tokens: 4_000,
            now_ms: t0,
        })?;
        const hdrs: [1]HeaderPair = [
            HeaderPair { name: "Retry-After", value: "30" },
        ];
        * = hub_a.reconcileWithRawHeaders(g1.lease_id, 1_500, 429, 320, &hdrs, t0 + 320)?;

        const g2 = hub_a.acquire(AcquireRequest {
            tenant_id: "tenant-001",
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 2_000,
            now_ms: t0 + 400,
        })?;
        * = hub_a.reconcile(g2.lease_id, 1_800, 200, 140, RateLimitHeaders {}, t0 + 540)?;

        // Export RFC 8878 Zstd ("RSH1") archive
        const archive = hub_a.exportArchive(alloc)?;
        defer alloc.free(archive);

        const hdr = inspectArchiveHeader(archive)?;
        expect(std.mem.eql(u8, archive[0..4], RSH_MAGIC));
        expect_eq(hdr.key_count, 40);
        expect_eq(hdr.tenant_limit_count, 30);
        expect(hdr.compressed_size < hdr.raw_size);

        const ratio_bps = hdr.compressionRatioBps();
        std.debug.print(
            "[RSH1 Zstd] raw={d}B compressed={d}B frame={d}B ratio={d}.{d:0>2}% (savings={d}.{d:0>2}%)\n",
            .{
                hdr.raw_size,
                hdr.compressed_size,
                archive.len,
                ratio_bps / 100,
                ratio_bps % 100,
                (BPS_SCALE - ratio_bps) / 100,
                (BPS_SCALE - ratio_bps) % 100,
            },
        );

        // Tamper detection: flipping a compressed payload byte must fail ChecksumMismatch
        let tampered = alloc.alloc(u8, archive.len) catch unreachable;
        defer alloc.free(tampered);
        @memcpy(tampered, archive);
        tampered[RSH_HEADER_SIZE + 2] ^= 0x55;

        let tamper_rejected = false;
        * = inspectArchiveHeader(tampered) catch |e| {
            if (e == RateShieldError.ChecksumMismatch) tamper_rejected = true;
        };
        expect(tamper_rejected);

        // Lossless cross-instance restore into a fresh RateShieldHub
        let hub_b = RateShieldHub.init(alloc);
        defer hub_b.deinit();

        const rep = hub_b.importArchive(archive)?;
        expect_eq(rep.keys_restored, 40);
        expect_eq(rep.tenant_limits_restored, 30);
        expect_eq(rep.total_acquire_granted_restored, 2);
        expect_eq(rep.total_429_events_restored, 1);
        expect_eq(hub_b.keyCount(), 40);
        expect_eq(hub_b.tenantLimitCount(), 30);

        // Verify the cooled-down key retained its exact cooldown window, AIMD limit, and stats
        const k0_a = hub_a.getKeySnapshot("pool-key-000", t0 + 1_000)?;
        const k0_b = hub_b.getKeySnapshot("pool-key-000", t0 + 1_000)?;
        expect(k0_b.health == .Cooldown);
        expect_eq(k0_b.cooldown_until_ms, k0_a.cooldown_until_ms);
        expect_eq(k0_b.concurrency_limit, k0_a.concurrency_limit);
        expect_eq(k0_b.stats.total_429, 1);
        expect_eq(k0_b.stats.total_tokens_refunded, 2_500);
        expect_eq(hub_b.getStats().total_tokens_refunded, 2_700);
    }

    expect(gpa.deinit() == .ok);
});
