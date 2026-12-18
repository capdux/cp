// Multi-Tenant LLM Rate-Limit Shield & Anti-429 Failover Full-Stack E2E Test (Batch 99a)
//
// Exercises 6 pure-CP, zero-FFI packages in a unified LLM upstream traffic-governance pipeline
// under `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-rate-shield  — Dual-dimension fixed-point RPM/TPM limiter, BYOK/shared multi-key
//                                failover router, Retry-After & x-ratelimit-* header calibration,
//                                AIMD concurrency control, 3-state circuit breaker, retry-storm
//                                budget & RFC 8878 Zstd ("RSH1") full-state archive
//   2. @cap/agent-tenant-quota — 5D multi-tenant admission gate & "QTA1" Zstd archive
//   3. @cap/agent-egress-relay — BYO-Edge node routing & "CRLY" ChaCha20-Poly1305 AEAD tunnel
//   4. @cap/agent-telemetry-hub— Distributed LlmCall spans, SLA latency percentiles & OTLP/JSON export
//   5. @cap/agent-audit-trail  — Tamper-evident SHA-256 hash chain, secret auto-redaction & "AUD1" archive
//   6. @cap/agent-memory-sync  — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. TenantQuotaHub Admission -> BYOK/Shared Multi-Key Routing & TPM Pre-Reserve -> EgressRelay
//      AEAD Tunnel -> Exact Token Reconcile + TelemetryHub Latency Spans & OTLP/JSON Export
//   2. Upstream HTTP 429 Burst (Retry-After + x-ratelimit-reset-requests: 1m30s) -> Auto-Cooldown
//      Failover + AIMD Contraction + Circuit Breaker & Retry-Budget Storm Guard + SHA-256 Audit Chain
//   3. Multi-Tenant Hibernation ("RSH1" + "QTA1" + "AUD1" via TieredMemoryPool "AMS1") -> Cold
//      Wakeup & Cross-Instance Lossless Continuation with 0 Bytes Leaked

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    RSH_MAGIC,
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
    parseRateLimitHeaders,
    inspectArchiveHeader as inspectRshArchiveHeader,
} from "@cap/agent-rate-shield";

import {
    QTA_MAGIC,
    QuotaError,
    TenantTier,
    QuotaLimits,
    LeaseAcquireOptions,
    TenantQuotaHub,
    inspectArchiveHeader as inspectQtaArchiveHeader,
} from "@cap/agent-tenant-quota";

import {
    FRAME_MAGIC,
    EdgeKind,
    RelayFrameKind,
    RouteDecision,
    EgressRelayHub,
    encodeEncryptedFrame,
    decodeEncryptedFrame,
} from "@cap/agent-egress-relay";

import {
    SpanKind,
    SpanStatus,
    SpanInput,
    SlaQuery,
    TelemetryHub,
} from "@cap/agent-telemetry-hub";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditError,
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

// ============================================================================
// Scenario 1:
// TenantQuotaHub Admission -> RateShieldHub BYOK/Shared Routing & TPM Pre-Reserve
// -> EgressRelayHub AEAD Tunnel -> Exact Token Reconcile + TelemetryHub OTLP Export
// ============================================================================
test("Scenario 1: Quota Admission -> BYOK/Shared RateShield -> Egress AEAD Relay -> Exact Reconcile & OTLP", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_ent = "tenant-ent-byok";
        const tenant_pro = "tenant-pro-shared";
        const byok_secret = "sk-byok-99a-ent-secret-111122223333";
        const t0_ms: u64 = 1_767_000_000_000;
        const t0_i64: i64 = 1_767_000_000_000;

        let quota = TenantQuotaHub.init(alloc);
        defer quota.deinit();

        let shield = RateShieldHub.init(alloc);
        defer shield.deinit();

        let relay = EgressRelayHub.init(alloc);
        defer relay.deinit();

        let tel = TelemetryHub.init(alloc);
        defer tel.deinit();

        // 1. Register tenants in TenantQuotaHub
        quota.registerTenant(tenant_ent, TenantTier.Enterprise, QuotaLimits {
            max_concurrent_runs: 16,
            lease_ttl_ms: 30_000,
            max_rpm: 300,
            max_memory_bytes: 512 * 1024 * 1024,
            max_storage_bytes: 1024 * 1024 * 1024,
            max_daily_cost_micros: 100_000_000,
        })?;
        quota.registerTenant(tenant_pro, TenantTier.Pro, QuotaLimits {
            max_concurrent_runs: 8,
            lease_ttl_ms: 30_000,
            max_rpm: 120,
            max_memory_bytes: 256 * 1024 * 1024,
            max_storage_bytes: 512 * 1024 * 1024,
            max_daily_cost_micros: 25_000_000,
        })?;

        // 2. Register BYOK key for tenant_ent + shared fallback key in RateShieldHub
        shield.registerKey(KeyPoolConfig {
            key_id: "oai-byok-ent-1",
            provider: PROVIDER_OPENAI,
            owner_tenant_id: tenant_ent,
            weight: 100,
            rpm_limit: 60,
            tpm_limit: 10_000,
            initial_concurrency: 8,
            min_concurrency: 2,
            max_concurrency: 32,
        }, t0_ms)?;
        shield.registerKey(KeyPoolConfig {
            key_id: "oai-shared-pool-1",
            provider: PROVIDER_OPENAI,
            weight: 100,
            rpm_limit: 120,
            tpm_limit: 20_000,
            initial_concurrency: 12,
            min_concurrency: 2,
            max_concurrency: 64,
        }, t0_ms)?;

        shield.registerTenantLimit(TenantLimitConfig {
            tenant_id: tenant_ent,
            provider: PROVIDER_OPENAI,
            rpm_limit: 60,
            tpm_limit: 8_000,
            allow_shared_fallback: true,
        }, t0_ms)?;
        shield.registerTenantLimit(TenantLimitConfig {
            tenant_id: tenant_pro,
            provider: PROVIDER_OPENAI,
            rpm_limit: 30,
            tpm_limit: 4_000,
            allow_shared_fallback: true,
        }, t0_ms)?;

        // 3. Register BYO-Edge relay node for tenant_ent
        let edge_key: [32]u8 = undefined;
        let ki: usize = 0;
        while (ki < 32) {
            edge_key[ki] = ((ki * 19 + 0x3C) & 0xFF) as u8;
            ki += 1;
        }
        relay.registerNode(
            tenant_ent,
            "edge-ent-usw-1",
            EdgeKind.DesktopDaemon,
            "us-west",
            edge_key,
            16,
            t0_i64,
        )?;
        relay.heartbeat(tenant_ent, "edge-ent-usw-1", 11.5, t0_i64 + 20)?;

        // 4. Enterprise tenant: Quota admission -> RateShield BYOK acquisition -> Egress AEAD relay
        const q_lease_ent = quota.acquireRunLease(tenant_ent, t0_ms + 50, LeaseAcquireOptions {})?;

        const g_ent = shield.acquire(AcquireRequest {
            tenant_id: tenant_ent,
            provider: PROVIDER_OPENAI,
            estimated_tokens: 2_500,
            now_ms: t0_ms + 50,
            prefer_byok: true,
        })?;
        expect(std.mem.eql(u8, g_ent.key_id, "oai-byok-ent-1"));
        expect(g_ent.key_tier == KeyTier.Byok);
        expect_eq(g_ent.remaining_tpm_approx, 7_500 as u64);

        // Route via BYO-Edge & seal request payload inside "CRLY" AEAD frame
        const route = relay.selectRoute(tenant_ent, "us-west", t0_i64 + 60, false)?;
        expect(route.decision == RouteDecision.EdgeNode);
        expect(std.mem.eql(u8, route.node_id, "edge-ent-usw-1"));

        let req_buf: [256]u8 = undefined;
        const req_payload = std.fmt.bufPrint(
            &req_buf,
            "POST /v1/responses HTTP/1.1\r\nAuthorization: Bearer {s}\r\nX-Key-Id: {s}\r\n\r\n",
            .{ byok_secret, g_ent.key_id },
        ) catch unreachable;

        let nonce: [12]u8 = undefined;
        let ni: usize = 0;
        while (ni < 12) {
            nonce[ni] = (ni + 7) as u8;
            ni += 1;
        }
        const crly_frame = encodeEncryptedFrame(
            alloc,
            edge_key,
            RelayFrameKind.HttpRequest,
            9901,
            1,
            nonce,
            req_payload,
        )?;
        defer alloc.free(crly_frame);

        expect_eq(std.mem.readInt(u32, crly_frame[0..4], .big), FRAME_MAGIC);
        expect(!containsSubstr(crly_frame, byok_secret));

        let decoded = decodeEncryptedFrame(alloc, edge_key, crly_frame)?;
        defer decoded.deinit(alloc);
        expect(std.mem.eql(u8, decoded.payload, req_payload));
        relay.recordSuccess(tenant_ent, "edge-ent-usw-1", 12.5, t0_i64 + 240)?;

        // 5. Post-request exact reconcile: estimated 2500, actual 1400 -> 1100 tokens refunded!
        const ok_headers: [2]HeaderPair = [
            HeaderPair { name: "x-ratelimit-remaining-requests", value: "58" },
            HeaderPair { name: "x-ratelimit-remaining-tokens", value: "8600" },
        ];
        const rep_ent = shield.reconcileWithRawHeaders(
            g_ent.lease_id,
            1_400,
            200,
            190,
            &ok_headers,
            t0_ms + 240,
        )?;
        expect_eq(rep_ent.tokens_refunded, 1_100 as u64);
        expect_eq(rep_ent.tokens_extra_deducted, 0 as u64);
        expect(rep_ent.headers_calibrated);

        * = quota.recordCost(tenant_ent, 420, t0_ms + 240)?;
        quota.releaseRunLease(q_lease_ent.lease_id)?;

        // 6. Pro tenant MUST NOT see tenant_ent's BYOK key; must route to shared pool
        const q_lease_pro = quota.acquireRunLease(tenant_pro, t0_ms + 300, LeaseAcquireOptions {})?;
        const g_pro = shield.acquire(AcquireRequest {
            tenant_id: tenant_pro,
            provider: PROVIDER_OPENAI,
            estimated_tokens: 1_000,
            now_ms: t0_ms + 300,
            prefer_byok: true,
        })?;
        expect(std.mem.eql(u8, g_pro.key_id, "oai-shared-pool-1"));
        expect(g_pro.key_tier == KeyTier.Shared);

        // Actual usage 1350 > estimated 1000 -> 350 extra tokens deducted
        const rep_pro = shield.reconcile(
            g_pro.lease_id,
            1_350,
            200,
            260,
            RateLimitHeaders {},
            t0_ms + 560,
        )?;
        expect_eq(rep_pro.tokens_refunded, 0 as u64);
        expect_eq(rep_pro.tokens_extra_deducted, 350 as u64);
        quota.releaseRunLease(q_lease_pro.lease_id)?;

        // 7. Emit LlmCall latency spans to TelemetryHub & export OTLP/JSON
        const trace_id = "trace-rsh-s1-001";
        * = tel.recordSpan(SpanInput {
            tenant_id: tenant_ent,
            trace_id: trace_id,
            span_id: "span-quota-admit",
            kind: SpanKind.GatewayIngress,
            name: "quota.admit_and_route",
            start_ms: t0_ms + 50,
            duration_ms: 5,
            status: SpanStatus.Ok,
        })?;
        * = tel.recordSpan(SpanInput {
            tenant_id: tenant_ent,
            trace_id: trace_id,
            span_id: "span-llm-byok-call",
            parent_span_id: "span-quota-admit",
            kind: SpanKind.LlmCall,
            name: "openai.responses.byok",
            start_ms: t0_ms + 55,
            duration_ms: 190,
            status: SpanStatus.Ok,
            input_tokens: 900,
            output_tokens: 500,
            cost_micros: 420,
        })?;

        const sla = tel.computeTenantSla(tenant_ent, SlaQuery {
            kind_filter: SpanKind.LlmCall,
            from_ms: t0_ms,
            to_ms: t0_ms + 10_000,
        })?;
        expect_eq(sla.total_spans, 1 as usize);
        expect_eq(sla.p95_ms, 190 as u64);
        expect_eq(sla.error_rate_bps, 0 as u32);

        const otlp_json = tel.exportTraceOtlpJson(tenant_ent, trace_id, alloc)?;
        defer alloc.free(otlp_json);
        expect(containsSubstr(otlp_json, "openai.responses.byok"));
        expect(containsSubstr(otlp_json, trace_id));

        const stats = shield.getStats();
        expect_eq(stats.total_acquire_granted, 2 as u64);
        expect_eq(stats.total_reconciled, 2 as u64);
        expect_eq(stats.total_tokens_refunded, 1_100 as u64);
        expect_eq(stats.total_tokens_extra_deducted, 350 as u64);
        expect_eq(shield.activeLeaseCount(), 0 as usize);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Upstream HTTP 429 Burst (Retry-After + x-ratelimit-reset-requests: 1m30s)
// -> Auto-Cooldown Failover + AIMD Contraction + Circuit Breaker & Retry Budget
// -> Tamper-Evident SHA-256 Audit Chain with Secret Auto-Redaction
// ============================================================================
test("Scenario 2: HTTP 429 Burst -> Auto-Cooldown Failover + AIMD + Circuit/Retry Budget + SHA-256 Audit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-burst-ops";
        const leaked_bearer = "sk-live-99a429burstsecret777788889999";
        const t0_ms: u64 = 1_767_100_000_000;
        const t0_i64: i64 = 1_767_100_000_000;

        let shield = RateShieldHub.initWithConfig(alloc, RateShieldConfig {
            circuit: CircuitBreakerConfig {
                failure_threshold: 4,
                consecutive_429_threshold: 2,
                open_duration_ms: 30_000,
                half_open_max_probes: 1,
                half_open_success_threshold: 1,
            },
            aimd: AimdConfig {
                additive_increase_step: 1,
                successes_per_increase: 2,
                multiplicative_decrease_bps: 5_000,
                high_latency_threshold_ms: 10_000,
                latency_decrease_bps: 8_000,
            },
            retry_budget: RetryBudgetConfig {
                window_ms: 60_000,
                max_retry_ratio_bps: 2_000,
                min_free_retries_per_window: 2,
                base_backoff_ms: 250,
                max_backoff_ms: 30_000,
            },
        })?;
        defer shield.deinit();

        let aud = AuditTrailHub.init(alloc);
        defer aud.deinit();

        // Register Primary (higher weight=200) and Backup (weight=100) keys
        shield.registerKey(KeyPoolConfig {
            key_id: "anth-primary",
            provider: PROVIDER_ANTHROPIC,
            weight: 200,
            rpm_limit: 60,
            tpm_limit: 50_000,
            initial_concurrency: 16,
            min_concurrency: 2,
            max_concurrency: 32,
        }, t0_ms)?;
        shield.registerKey(KeyPoolConfig {
            key_id: "anth-backup",
            provider: PROVIDER_ANTHROPIC,
            weight: 100,
            rpm_limit: 60,
            tpm_limit: 50_000,
            initial_concurrency: 12,
            min_concurrency: 2,
            max_concurrency: 32,
        }, t0_ms)?;

        // 1. Primary key gets selected first and receives HTTP 429 with Retry-After: 20 & x-ratelimit-reset-requests: 1m30s
        const g1 = shield.acquire(AcquireRequest {
            tenant_id: tenant,
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 1_200,
            now_ms: t0_ms,
        })?;
        expect(std.mem.eql(u8, g1.key_id, "anth-primary"));
        expect_eq(g1.effective_concurrency_limit, 16 as u32);

        const raw_429_headers: [3]HeaderPair = [
            HeaderPair { name: "Retry-After", value: "20" },
            HeaderPair { name: "x-ratelimit-reset-requests", value: "1m30s" },
            HeaderPair { name: "x-ratelimit-remaining-requests", value: "0" },
        ];
        const parsed_429 = parseRateLimitHeaders(&raw_429_headers);
        expect_eq(parsed_429.retry_after_ms.?, 20_000 as u64);
        expect_eq(parsed_429.reset_requests_ms.?, 90_000 as u64);
        expect_eq(parsed_429.suggestedCooldownMs(15_000), 90_000 as u64);

        const r1 = shield.reconcileWithRawHeaders(
            g1.lease_id,
            0,
            429,
            150,
            &raw_429_headers,
            t0_ms + 150,
        )?;
        expect_eq(r1.tokens_refunded, 1_200 as u64);
        expect_eq(r1.cooldown_applied_ms, 90_000 as u64);
        // AIMD multiplicative decrease: 16 * 5000 / 10000 = 8
        expect_eq(r1.new_concurrency_limit, 8 as u32);

        const snap_prim_cd = shield.getKeySnapshot("anth-primary", t0_ms + 200)?;
        expect(snap_prim_cd.health == KeyHealthStatus.Cooldown);
        expect_eq(snap_prim_cd.concurrency_limit, 8 as u32);

        // Compute retry delay (respects 90s server hint)
        const retry_delay = shield.computeRetryDelayMs(0, parsed_429, 0x99a as u64);
        expect_eq(retry_delay, 90_000 as u64);

        // Record 429 cooldown event in AuditTrailHub (intentionally embeds raw bearer to verify auto-redaction)
        let aud_buf: [256]u8 = undefined;
        const aud_summary = std.fmt.bufPrint(
            &aud_buf,
            "HTTP 429 on anth-primary (token {s}), cooldown 90000ms applied, AIMD 16->8",
            .{leaked_bearer},
        ) catch unreachable;
        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 160,
            category: AuditCategory.EgressRelay,
            actor_id: "rate-shield-hub",
            action: "rate_shield.key_cooldown",
            summary: aud_summary,
        })?;

        // 2. Immediate retry seamlessly fails over to anth-backup!
        const g2 = shield.acquire(AcquireRequest {
            tenant_id: tenant,
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 1_200,
            now_ms: t0_ms + 200,
            is_retry: true,
            exclude_key_id: "anth-primary",
        })?;
        expect(std.mem.eql(u8, g2.key_id, "anth-backup"));

        const r2 = shield.reconcile(g2.lease_id, 900, 200, 210, RateLimitHeaders {}, t0_ms + 410)?;
        expect_eq(r2.tokens_refunded, 300 as u64);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 410,
            category: AuditCategory.EgressRelay,
            actor_id: "rate-shield-hub",
            action: "rate_shield.failover_succeeded",
            summary: "Retry seamlessly failed over from anth-primary to anth-backup with HTTP 200",
        })?;

        // 3. Trip anth-primary circuit breaker on 2nd consecutive 429 after cooldown expires
        const t_after_cd = t0_ms + 95_000;
        const g3 = shield.acquire(AcquireRequest {
            tenant_id: tenant,
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 500,
            now_ms: t_after_cd,
        })?;
        expect(std.mem.eql(u8, g3.key_id, "anth-primary"));

        const r3 = shield.reconcile(g3.lease_id, 0, 429, 90, RateLimitHeaders {}, t_after_cd + 90)?;
        expect(r3.circuit_state == CircuitState.Open);
        expect_eq(r3.new_concurrency_limit, 4 as u32);

        const snap_prim_open = shield.getKeySnapshot("anth-primary", t_after_cd + 100)?;
        expect(snap_prim_open.health == KeyHealthStatus.CircuitOpen);
        expect(snap_prim_open.circuit_state == CircuitState.Open);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: (t_after_cd + 100) as i64,
            category: AuditCategory.HitlDecision,
            actor_id: "rate-shield-hub",
            action: "rate_shield.circuit_opened",
            summary: "Circuit breaker tripped to Open on anth-primary after 2 consecutive 429 events",
        })?;

        // 4. Exhaust sliding-window retry budget (min_free_retries_per_window=2) -> RetryBudgetExhausted
        const g4 = shield.acquire(AcquireRequest {
            tenant_id: tenant,
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 400,
            now_ms: t_after_cd + 120,
            is_retry: true,
        })?;
        expect(std.mem.eql(u8, g4.key_id, "anth-backup"));
        * = shield.reconcile(g4.lease_id, 400, 200, 120, RateLimitHeaders {}, t_after_cd + 240)?;

        const g5 = shield.acquire(AcquireRequest {
            tenant_id: tenant,
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 400,
            now_ms: t_after_cd + 250,
            is_retry: true,
        })?;
        * = shield.reconcile(g5.lease_id, 400, 200, 110, RateLimitHeaders {}, t_after_cd + 360)?;

        let retry_blocked = false;
        * = shield.acquire(AcquireRequest {
            tenant_id: tenant,
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 400,
            now_ms: t_after_cd + 370,
            is_retry: true,
        }) catch |e| {
            if (e == RateShieldError.RetryBudgetExhausted) retry_blocked = true;
        };
        expect(retry_blocked);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: (t_after_cd + 380) as i64,
            category: AuditCategory.HitlDecision,
            actor_id: "rate-shield-hub",
            action: "rate_shield.retry_storm_blocked",
            summary: "Retry budget exhausted; rejected retry amplification storm for tenant-burst-ops",
        })?;

        // 5. Verify SHA-256 audit chain integrity & zero raw secret leakage
        const chain_ver = aud.verifyTenantChain(tenant)?;
        expect(chain_ver.ok);
        expect_eq(chain_ver.verified_events, 4 as usize);

        const ev0 = aud.getEvent(tenant, 0)?;
        expect(containsSubstr(ev0.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev0.summary, leaked_bearer));

        const st = shield.getStats();
        expect_eq(st.total_429_events, 2 as u64);
        expect_eq(st.total_circuit_trips, 1 as u64);
        expect_eq(st.total_retry_denied, 1 as u64);
        expect(st.total_failover_switches >= 1);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant Hot -> Warm -> Cold Hibernation ("RSH1" + "QTA1" + "AUD1" via
// TieredMemoryPool "AMS1") -> Cold Wakeup & Cross-Instance Lossless Continuation
// ============================================================================
test("Scenario 3: RSH1 + QTA1 + AUD1 Hibernation via TieredMemoryPool AMS1 & Cross-Instance Wakeup", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-hibernate-ops";
        const other_tenant = "tenant-unauthorized";
        const raw_secret = "sk-live-99ahibernatesecret44445555";
        const t0_ms: u64 = 1_767_200_000_000;
        const t0_i64: i64 = 1_767_200_000_000;

        let pre_rsh_granted: u64 = 0;
        let pre_rsh_429: u64 = 0;
        let pre_prim_cd_until: u64 = 0;
        let pre_prim_aimd: u32 = 0;
        let pre_aud_head: [32]u8 = undefined;
        let pre_aud_events: usize = 0;

        let rsh_raw_bytes: usize = 0;
        let rsh_frame_bytes: usize = 0;
        let rsh_ratio_bps: u32 = 0;
        let qta_raw_bytes: usize = 0;
        let qta_frame_bytes: usize = 0;
        let aud_raw_bytes: usize = 0;
        let aud_frame_bytes: usize = 0;
        let ams_raw_bytes: usize = 0;
        let ams_frame_bytes: usize = 0;

        let cold_frames: ColdFrameBatch = undefined;

        // --------------------------------------------------------------------
        // Phase A: Instance A builds active RateShield + Quota + Audit state,
        //          exports "RSH1", "QTA1", "AUD1", demotes Hot->Warm->Cold ("AMS1")
        // --------------------------------------------------------------------
        {
            let shield_a = RateShieldHub.init(alloc);
            defer shield_a.deinit();

            let quota_a = TenantQuotaHub.init(alloc);
            defer quota_a.deinit();

            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            // Register multiple keys & tenant limits in RateShieldHub
            let ki: usize = 0;
            while (ki < 6) {
                let kbuf: [32]u8 = undefined;
                const kid = std.fmt.bufPrint(&kbuf, "oai-pool-key-{d:0>2}", .{ki}) catch unreachable;
                shield_a.registerKey(KeyPoolConfig {
                    key_id: kid,
                    provider: PROVIDER_OPENAI,
                    weight: if (ki == 0) 200 else 100,
                    rpm_limit: 120,
                    tpm_limit: 100_000,
                    initial_concurrency: 16,
                    min_concurrency: 2,
                    max_concurrency: 64,
                }, t0_ms)?;
                ki += 1;
            }
            shield_a.registerTenantLimit(TenantLimitConfig {
                tenant_id: tenant,
                provider: PROVIDER_OPENAI,
                rpm_limit: 60,
                tpm_limit: 40_000,
            }, t0_ms)?;

            // Trigger 1 HTTP 429 cooldown on key-00 + 1 successful failover on key-01
            const ga1 = shield_a.acquire(AcquireRequest {
                tenant_id: tenant,
                provider: PROVIDER_OPENAI,
                estimated_tokens: 1_500,
                now_ms: t0_ms + 10,
            })?;
            expect(std.mem.eql(u8, ga1.key_id, "oai-pool-key-00"));
            const h429: [1]HeaderPair = [
                HeaderPair { name: "x-ratelimit-reset-requests", value: "1m30s" },
            ];
            * = shield_a.reconcileWithRawHeaders(ga1.lease_id, 0, 429, 100, &h429, t0_ms + 110)?;

            const ga2 = shield_a.acquire(AcquireRequest {
                tenant_id: tenant,
                provider: PROVIDER_OPENAI,
                estimated_tokens: 1_500,
                now_ms: t0_ms + 120,
                is_retry: true,
            })?;
            expect(!std.mem.eql(u8, ga2.key_id, "oai-pool-key-00"));
            * = shield_a.reconcile(ga2.lease_id, 1_100, 200, 180, RateLimitHeaders {}, t0_ms + 300)?;

            const st_a = shield_a.getStats();
            pre_rsh_granted = st_a.total_acquire_granted;
            pre_rsh_429 = st_a.total_429_events;
            const k0_a = shield_a.getKeySnapshot("oai-pool-key-00", t0_ms + 300)?;
            pre_prim_cd_until = k0_a.cooldown_until_ms;
            pre_prim_aimd = k0_a.concurrency_limit;
            expect(k0_a.health == KeyHealthStatus.Cooldown);
            expect_eq(pre_prim_aimd, 8 as u32);

            // Populate TenantQuotaHub
            quota_a.registerTenant(tenant, TenantTier.Enterprise, QuotaLimits {
                max_concurrent_runs: 12,
                lease_ttl_ms: 30_000,
                max_rpm: 240,
                max_memory_bytes: 256 * 1024 * 1024,
                max_storage_bytes: 1024 * 1024 * 1024,
                max_daily_cost_micros: 50_000_000,
            })?;
            const ql = quota_a.acquireRunLease(tenant, t0_ms + 10, LeaseAcquireOptions {})?;
            * = quota_a.recordCost(tenant, 1_250, t0_ms + 300)?;
            quota_a.releaseRunLease(ql.lease_id)?;

            // Populate AuditTrailHub with 8 chained events
            let ai: usize = 0;
            while (ai < 8) {
                let sbuf: [200]u8 = undefined;
                const summary = if (ai == 0)
                    (std.fmt.bufPrint(
                        &sbuf,
                        "RateShield failover audit #0 with leaked key {s} redacted",
                        .{raw_secret},
                    ) catch unreachable)
                else
                    (std.fmt.bufPrint(
                        &sbuf,
                        "RateShield audit checkpoint #{d}: tenant-hibernate-ops healthy failover verified",
                        .{ai},
                    ) catch unreachable);
                * = aud_a.recordEvent(tenant, AuditEventInput {
                    ts_ms: t0_i64 + ((ai as i64) * 50),
                    category: AuditCategory.EgressRelay,
                    actor_id: "rate-shield-hub",
                    action: "rate_shield.checkpoint",
                    summary: summary,
                })?;
                ai += 1;
            }
            const aud_ver_a = aud_a.verifyTenantChain(tenant)?;
            expect(aud_ver_a.ok);
            pre_aud_head = aud_ver_a.head_hash;
            pre_aud_events = aud_ver_a.verified_events;

            // Export "RSH1", "QTA1", "AUD1" Zstd archives
            const rsh_archive = shield_a.exportArchive(alloc)?;
            defer alloc.free(rsh_archive);
            expect(std.mem.eql(u8, rsh_archive[0..4], RSH_MAGIC));
            const rsh_hdr = inspectRshArchiveHeader(rsh_archive)?;
            rsh_raw_bytes = rsh_hdr.raw_size as usize;
            rsh_frame_bytes = rsh_archive.len;
            rsh_ratio_bps = rsh_hdr.compressionRatioBps();
            expect(rsh_hdr.compressed_size < rsh_hdr.raw_size);

            const qta_archive = quota_a.exportArchive(alloc)?;
            defer alloc.free(qta_archive);
            expect(std.mem.eql(u8, qta_archive[0..4], QTA_MAGIC));
            const qta_hdr = inspectQtaArchiveHeader(qta_archive)?;
            qta_raw_bytes = qta_hdr.raw_size as usize;
            qta_frame_bytes = qta_archive.len;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            const aud_hdr = inspectAudArchiveHeader(aud_arch.bytes)?;
            aud_raw_bytes = aud_hdr.raw_size as usize;
            aud_frame_bytes = aud_arch.bytes.len;

            // Store all 3 archives into TieredMemoryPool and drive Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 1_000_000;
            * = pool_a.put(tenant, "rsh_archive", rsh_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant, "qta_archive", qta_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant, "aud_archive", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant, "rsh_archive").? == MemoryTier.Hot);
            expect(pool_a.peekTier(tenant, "qta_archive").? == MemoryTier.Hot);
            expect(pool_a.peekTier(tenant, "aud_archive").? == MemoryTier.Hot);

            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 3 as usize);

            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 3 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant), 3 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant)?;
            ams_raw_bytes = cold_frames.totalRawBytes();
            ams_frame_bytes = cold_frames.totalFrameBytes();
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 3 as usize);
        let fi: usize = 0;
        while (fi < cold_frames.len()) {
            const fb = cold_frames.frames.items[fi].frame_bytes;
            expect(std.mem.eql(u8, fb[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(fb)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B rejects cross-tenant hydration, restores
        //          "RSH1" + "QTA1" + "AUD1" and continues serving traffic losslessly
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            let cross_ams_rejected = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                other_tenant,
                cold_frames.frames.items[0].frame_bytes,
                1_100_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_ams_rejected = true;
            };
            expect(cross_ams_rejected);

            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant,
                    cold_frames.frames.items[hi].frame_bytes,
                    1_100_000 + (hi as i64) * 10,
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let rsh_get = pool_b.get(alloc, tenant, "rsh_archive", 1_100_100)?;
            defer rsh_get.deinit(alloc);
            let qta_get = pool_b.get(alloc, tenant, "qta_archive", 1_100_110)?;
            defer qta_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant, "aud_archive", 1_100_120)?;
            defer aud_get.deinit(alloc);

            // 1. Restore "RSH1" into brand-new RateShieldHub & verify cooldown + AIMD parity
            let shield_b = RateShieldHub.init(alloc);
            defer shield_b.deinit();

            const rsh_rep = shield_b.importArchive(rsh_get.payload)?;
            expect_eq(rsh_rep.keys_restored, 6 as usize);
            expect_eq(rsh_rep.tenant_limits_restored, 1 as usize);
            expect_eq(rsh_rep.total_acquire_granted_restored, pre_rsh_granted);
            expect_eq(rsh_rep.total_429_events_restored, pre_rsh_429);

            const k0_b = shield_b.getKeySnapshot("oai-pool-key-00", t0_ms + 300)?;
            expect(k0_b.health == KeyHealthStatus.Cooldown);
            expect_eq(k0_b.cooldown_until_ms, pre_prim_cd_until);
            expect_eq(k0_b.concurrency_limit, pre_prim_aimd);

            // Continue serving traffic on restored instance: must still bypass cooling key-00!
            const gb_cont = shield_b.acquire(AcquireRequest {
                tenant_id: tenant,
                provider: PROVIDER_OPENAI,
                estimated_tokens: 800,
                now_ms: t0_ms + 500,
            })?;
            expect(!std.mem.eql(u8, gb_cont.key_id, "oai-pool-key-00"));
            const rb_cont = shield_b.reconcile(gb_cont.lease_id, 600, 200, 140, RateLimitHeaders {}, t0_ms + 640)?;
            expect_eq(rb_cont.tokens_refunded, 200 as u64);

            // 2. Restore "QTA1" into brand-new TenantQuotaHub & continue acquiring leases
            let quota_b = TenantQuotaHub.init(alloc);
            defer quota_b.deinit();

            const qta_rep = quota_b.importArchive(qta_get.payload)?;
            expect_eq(qta_rep.tenants_restored, 1 as usize);
            const q_snap_b = quota_b.getTenantSnapshot(tenant, t0_ms + 640)?;
            expect_eq(q_snap_b.daily_cost_micros, 1_250 as u64);

            const ql_b = quota_b.acquireRunLease(tenant, t0_ms + 650, LeaseAcquireOptions {})?;
            quota_b.releaseRunLease(ql_b.lease_id)?;

            // 3. Restore "AUD1" into brand-new AuditTrailHub & verify SHA-256 chain parity
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();

            let cross_aud_rejected = false;
            * = aud_b.importArchive(other_tenant, aud_get.payload, false) catch |e| {
                if (e == AuditError.TenantMismatch) cross_aud_rejected = true;
            };
            expect(cross_aud_rejected);

            const aud_rep = aud_b.importArchive(tenant, aud_get.payload, false)?;
            expect(aud_rep.ok);
            expect_eq(aud_rep.verified_events, pre_aud_events);
            expect(hashEql(aud_rep.head_hash, pre_aud_head));

            const ev0_b = aud_b.getEvent(tenant, 0)?;
            expect(containsSubstr(ev0_b.summary, REDACTED_MARKER));
            expect(!containsSubstr(ev0_b.summary, raw_secret));

            std.debug.print(
                "[Batch 99a S3] RSH1: raw={d}B -> frame={d}B (ratio={d} bps) | QTA1: raw={d}B -> frame={d}B | AUD1: raw={d}B -> frame={d}B | AMS1: raw={d}B -> frame={d}B\n",
                .{
                    rsh_raw_bytes,
                    rsh_frame_bytes,
                    rsh_ratio_bps,
                    qta_raw_bytes,
                    qta_frame_bytes,
                    aud_raw_bytes,
                    aud_frame_bytes,
                    ams_raw_bytes,
                    ams_frame_bytes,
                },
            );
        }
    }

    expect(gpa.deinit() == .ok);
});
