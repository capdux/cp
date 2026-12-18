// Multi-Tenant SLA Alerting -> Outbound SSRF-Safe Webhook Delivery -> Circuit Breaker & Dead-Letter Replay
// -> Redacted Audit Trail -> Tiered Memory Cold Hibernation Full-Stack E2E Test (Batch 91a)
//
// Exercises 4 pure-CP, zero-FFI packages in a unified security & alerting workflow
// under `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-telemetry-hub — Multi-tenant Trace/Span SLA quantiles (P50/P95/P99),
//                                 Critical error-rate alert rules & "TEL1" Zstd archive
//   2. @cap/agent-webhook-sink  — Outbound SSRF URL firewall, HMAC-SHA256 replay-resistant signing,
//                                 wildcard event fan-out, exponential backoff, circuit breaker,
//                                 dead-letter replay & "WHK1" Zstd archive
//   3. @cap/agent-audit-trail   — Tamper-evident SHA-256 hash chain, secret auto-redaction
//                                 & "AUD1" Zstd archive
//   4. @cap/agent-memory-sync   — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. SLA Critical Alert Fan-Out -> HMAC-SHA256 Constant-Time Verification + SSRF Boundary Audit
//   2. Downstream Fault Exponential Backoff + Circuit Breaker + Dead-Letter Replay + Tenant Isolation
//   3. "WHK1" + "TEL1" + "AUD1" Hibernation via TieredMemoryPool ("AMS1") & Cross-Instance Lossless Restore

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    WHK_MAGIC,
    WebhookError,
    EndpointStatus,
    UrlValidationOptions,
    RetryPolicy,
    WebhookSinkHubConfig,
    EndpointConfig,
    WebhookSinkHub,
    validateWebhookUrl,
    verifyWebhookSignature,
    inspectArchiveHeader as inspectWhkArchiveHeader,
} from "@cap/agent-webhook-sink";

import {
    TEL_MAGIC,
    TelemetryError,
    SpanKind,
    SpanStatus,
    AlertSeverity,
    AlertMetric,
    SpanInput,
    SlaQuery,
    AlertRule,
    TelemetryHub,
    inspectArchiveHeader as inspectTelArchiveHeader,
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
// TelemetryHub Critical SLA Alert -> WebhookSinkHub "alert.*" Wildcard Fan-Out
// + HMAC-SHA256 Constant-Time Verification + SSRF Boundary Interception Audit
// ============================================================================
test("Scenario 1: SLA Critical Alert Fan-Out + HMAC-SHA256 Verify + SSRF Boundary Audit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-ops";
        const ops_secret = "whsec_ops_prod_91a_hmac_key";
        const t0_ms: u64 = 1_700_300_000_000;
        const t0_i64: i64 = 1_700_300_000_000;

        let tel = TelemetryHub.init(alloc);
        defer tel.deinit();

        let whk = WebhookSinkHub.init(alloc);
        defer whk.deinit();

        let aud = AuditTrailHub.init(alloc);
        defer aud.deinit();

        // 1. Configure Critical error-rate SLA rule on TelemetryHub for tenant-ops
        tel.upsertAlertRule(AlertRule {
            rule_id: "rule-ops-err-critical",
            tenant_id: tenant,
            kind_filter: SpanKind.LlmCall,
            severity: AlertSeverity.Critical,
            max_error_rate_bps: 2000, // > 20.00% triggers Critical
            min_sample_count: 5,
        })?;

        // Record 10 LLM spans: 4 Error/Timeout -> 4000 bps (40% error rate) > 2000 bps threshold
        let si: usize = 0;
        while (si < 10) {
            let tr_buf: [32]u8 = undefined;
            let sp_buf: [32]u8 = undefined;
            const tr_id = std.fmt.bufPrint(&tr_buf, "trace-ops-{d:0>2}", .{si}) catch unreachable;
            const sp_id = std.fmt.bufPrint(&sp_buf, "span-ops-{d:0>2}", .{si}) catch unreachable;
            const is_err = (si == 2 || si == 5 || si == 8);
            const is_to = (si == 9);

            * = tel.recordSpan(SpanInput {
                tenant_id: tenant,
                trace_id: tr_id,
                span_id: sp_id,
                kind: SpanKind.LlmCall,
                name: "llm.claude_sonnet_4",
                start_ms: t0_ms + ((si as u64) * 500),
                duration_ms: 140 + ((si as u64) * 35),
                ttft_ms: 45,
                input_tokens: 1_000,
                output_tokens: 250,
                cost_micros: 6_750,
                status: if (is_err) SpanStatus.Error else if (is_to) SpanStatus.Timeout else SpanStatus.Ok,
                error_msg: if (is_err) "upstream_502" else if (is_to) "upstream_timeout" else "",
            })?;
            si += 1;
        }

        const sla = tel.computeTenantSla(tenant, SlaQuery {
            kind_filter: SpanKind.LlmCall,
            from_ms: t0_ms,
            to_ms: t0_ms + 10_000,
        })?;
        expect_eq(sla.total_spans, 10 as usize);
        expect_eq(sla.error_rate_bps, 4000 as u32);

        let alerts = tel.evaluateAlerts(tenant, t0_ms, t0_ms + 10_000, alloc)?;
        defer alerts.deinit(alloc);
        expect_eq(alerts.items.len, 1 as usize);
        expect(alerts.items[0].severity == AlertSeverity.Critical);
        expect(alerts.items[0].metric == AlertMetric.ErrorRateBps);
        expect_eq(alerts.items[0].actual_value, 4000 as u64);

        // 2. WebhookSinkHub rejects prohibited SSRF endpoints & logs each block to AuditTrailHub
        //    (a) Cloud metadata IPv4 via plaintext http -> InsecureScheme on strict hub,
        //        and SsrfBlocked even when HTTP is allowed for test validation.
        const alert_filters: [1][]const u8 = ["alert.*"];
        const metadata_url = "http://169.254.169.254/latest/meta-data";
        let blocked_metadata_strict = false;
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-ssrf-meta",
            tenant_id: tenant,
            url: metadata_url,
            secret: "whsec_blocked_meta",
            event_filters: &alert_filters,
        }) catch |e| {
            if (e == WebhookError.InsecureScheme || e == WebhookError.SsrfBlocked) {
                blocked_metadata_strict = true;
            }
        };
        expect(blocked_metadata_strict);

        // Also verify SSRF rule specifically blocks 169.254.169.254 even if HTTP were permitted
        let blocked_metadata_ssrf = false;
        * = validateWebhookUrl(metadata_url, UrlValidationOptions {
            allow_insecure_http_for_test: true,
        }) catch |e| {
            if (e == WebhookError.SsrfBlocked) blocked_metadata_ssrf = true;
        };
        expect(blocked_metadata_ssrf);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 5_100,
            category: AuditCategory.EgressRelay,
            actor_id: "webhook-egress-guard",
            action: "webhook.ssrf_blocked",
            summary: "Blocked prohibited egress registration http://169.254.169.254/latest/meta-data; credential sk-proj-ops00001111222233334444 redacted",
        })?;

        //    (b) IPv4-mapped IPv6 loopback over HTTPS -> SsrfBlocked
        const v6_mapped_url = "https://[::ffff:127.0.0.1]/hook";
        let blocked_v6_ssrf = false;
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-ssrf-v6",
            tenant_id: tenant,
            url: v6_mapped_url,
            secret: "whsec_blocked_v6",
            event_filters: &alert_filters,
        }) catch |e| {
            if (e == WebhookError.SsrfBlocked) blocked_v6_ssrf = true;
        };
        expect(blocked_v6_ssrf);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 5_200,
            category: AuditCategory.EgressRelay,
            actor_id: "webhook-egress-guard",
            action: "webhook.ssrf_blocked",
            summary: "Blocked prohibited IPv4-mapped IPv6 loopback endpoint https://[::ffff:127.0.0.1]/hook",
        })?;

        expect_eq(whk.endpointCount(), 0 as usize);

        // 3. Register legitimate HTTPS endpoints:
        //    - ops-alert-sink subscribes to "alert.*"
        //    - ops-billing-sink subscribes to "billing.*" (must NOT receive alert events)
        const ops_filters: [1][]const u8 = ["alert.*"];
        const billing_filters: [1][]const u8 = ["billing.*"];

        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ops-alert-sink",
            tenant_id: tenant,
            url: "https://ops.example.com/hooks",
            secret: ops_secret,
            event_filters: &ops_filters,
        })?;

        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ops-billing-sink",
            tenant_id: tenant,
            url: "https://billing.example.com/hooks",
            secret: "whsec_billing_only_secret",
            event_filters: &billing_filters,
        })?;

        expect_eq(whk.endpointCount(), 2 as usize);

        // 4. Fan out Critical SLA alert into WebhookSinkHub under "alert.sla.critical"
        let payload_buf: [512]u8 = undefined;
        const alert_payload = std.fmt.bufPrint(
            &payload_buf,
            "{{\"tenant\":\"{s}\",\"rule_id\":\"{s}\",\"severity\":\"{s}\",\"metric\":\"{s}\",\"actual_bps\":{d},\"threshold_bps\":{d}}}",
            .{
                tenant,
                alerts.items[0].rule_id,
                alerts.items[0].severity.toString(),
                alerts.items[0].metric.toString(),
                alerts.items[0].actual_value,
                alerts.items[0].threshold_value,
            },
        ) catch unreachable;

        const dispatch_ms: u64 = t0_ms + 6_000;
        const fanned_out = whk.enqueueEvent(tenant, "alert.sla.critical", alert_payload, dispatch_ms)?;
        expect_eq(fanned_out, 1 as usize);

        // Claim due deliveries and verify HMAC-SHA256 signature on receiver side
        let batch = whk.claimDueDeliveries(alloc, dispatch_ms, 10)?;
        defer batch.deinit();
        expect_eq(batch.len(), 1 as usize);

        const delivery = &batch.items.items[0];
        expect(std.mem.eql(u8, delivery.tenant_id, tenant));
        expect(std.mem.eql(u8, delivery.endpoint_id, "ops-alert-sink"));
        expect(std.mem.eql(u8, delivery.url, "https://ops.example.com/hooks"));
        expect(std.mem.eql(u8, delivery.event_type, "alert.sla.critical"));
        expect(std.mem.eql(u8, delivery.payload, alert_payload));
        expect_eq(delivery.attempt, 1 as u32);

        const receiver_now_sec: u64 = (dispatch_ms / 1000) + 5;
        verifyWebhookSignature(
            ops_secret,
            delivery.payload,
            delivery.signature_header,
            receiver_now_sec,
            300,
        )?;

        // Negative checks: wrong secret -> SignatureMismatch, expired window -> TimestampOutOfWindow
        let wrong_secret_rejected = false;
        verifyWebhookSignature(
            "whsec_wrong_key",
            delivery.payload,
            delivery.signature_header,
            receiver_now_sec,
            300,
        ) catch |e| {
            if (e == WebhookError.SignatureMismatch) wrong_secret_rejected = true;
        };
        expect(wrong_secret_rejected);

        let stale_ts_rejected = false;
        verifyWebhookSignature(
            ops_secret,
            delivery.payload,
            delivery.signature_header,
            receiver_now_sec + 600,
            300,
        ) catch |e| {
            if (e == WebhookError.TimestampOutOfWindow) stale_ts_rejected = true;
        };
        expect(stale_ts_rejected);

        // Mark delivery succeeded & append audit record
        whk.recordDeliverySuccess(delivery.delivery_id, dispatch_ms + 80)?;
        const ep_snap = whk.getEndpointSnapshot(tenant, "ops-alert-sink")?;
        expect(ep_snap.status == EndpointStatus.Active);
        expect_eq(ep_snap.total_enqueued, 1 as u64);
        expect_eq(ep_snap.total_succeeded, 1 as u64);
        expect_eq(ep_snap.total_failed, 0 as u64);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: (dispatch_ms + 80) as i64,
            category: AuditCategory.EgressRelay,
            actor_id: "webhook-dispatcher",
            action: "webhook.delivered",
            summary: "Delivered alert.sla.critical to ops-alert-sink with verified HMAC-SHA256 signature",
        })?;

        // Verify tamper-evident SHA-256 audit chain and auto-redaction
        const aud_ver = aud.verifyTenantChain(tenant)?;
        expect(aud_ver.ok);
        expect_eq(aud_ver.verified_events, 3 as usize);
        const ev0 = aud.getEvent(tenant, 0)?;
        expect(containsSubstr(ev0.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev0.summary, "sk-proj-ops0000"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Downstream Fault Exponential Backoff + Circuit Breaker (CircuitOpen)
// + Dead-Letter Replay + Strict Multi-Tenant Isolation
// ============================================================================
test("Scenario 2: Exponential Backoff + CircuitOpen + Dead-Letter Replay + Multi-Tenant Isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_ops = "tenant-ops";
        const tenant_other = "tenant-other";
        const ops_secret = "whsec_ops_backoff_key";
        const other_secret = "whsec_other_isolated_key";
        const t0_ms: u64 = 1_700_400_000_000;

        let whk = WebhookSinkHub.init(alloc);
        defer whk.deinit();

        const alert_filters: [1][]const u8 = ["alert.*"];

        // tenant-ops endpoint: 3 max attempts, 1000ms base backoff, 20% jitter, circuit opens at 3 failures
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ops-pager",
            tenant_id: tenant_ops,
            url: "https://pager.ops.example.com/v1/alerts",
            secret: ops_secret,
            event_filters: &alert_filters,
            retry_policy: RetryPolicy {
                max_attempts: 3,
                base_delay_ms: 1_000,
                max_delay_ms: 10_000,
                jitter_bps: 2000,
                circuit_breaker_threshold: 3,
            },
        })?;

        // tenant-other independent endpoint subscribing to the same event pattern
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "other-pager",
            tenant_id: tenant_other,
            url: "https://hooks.other.example.com/alerts",
            secret: other_secret,
            event_filters: &alert_filters,
        })?;

        const ops_payload = "{\"tenant\":\"tenant-ops\",\"alert\":\"p99_latency_breach\",\"p99_ms\":920}";
        expect_eq(whk.enqueueEvent(tenant_ops, "alert.sla.critical", ops_payload, t0_ms)?, 1 as usize);

        // Attempt 1 -> downstream 503 -> exponential backoff in [1000, 1200] ms
        let b1 = whk.claimDueDeliveries(alloc, t0_ms, 10)?;
        defer b1.deinit();
        expect_eq(b1.len(), 1 as usize);
        expect_eq(b1.items.items[0].attempt, 1 as u32);
        const del_id = b1.items.items[0].delivery_id;

        const f1 = whk.recordDeliveryFailure(del_id, 503, "service_unavailable_1", t0_ms + 50)?;
        expect(!f1.moved_to_dead_letter);
        expect_eq(f1.attempts_used, 1 as u32);
        expect(f1.backoff_delay_ms >= 1_000 && f1.backoff_delay_ms <= 1_200);
        expect(f1.endpoint_status == EndpointStatus.Active);
        expect_eq(f1.consecutive_failures, 1 as u32);

        // Cannot claim before backoff deadline
        let early_b = whk.claimDueDeliveries(alloc, f1.next_retry_at_ms - 1, 10)?;
        defer early_b.deinit();
        expect_eq(early_b.len(), 0 as usize);

        // Attempt 2 at next_retry_at_ms -> downstream 503 -> exponential backoff in [2000, 2400] ms
        let b2 = whk.claimDueDeliveries(alloc, f1.next_retry_at_ms, 10)?;
        defer b2.deinit();
        expect_eq(b2.len(), 1 as usize);
        expect_eq(b2.items.items[0].attempt, 2 as u32);

        const f2 = whk.recordDeliveryFailure(del_id, 503, "service_unavailable_2", f1.next_retry_at_ms + 50)?;
        expect(!f2.moved_to_dead_letter);
        expect_eq(f2.attempts_used, 2 as u32);
        expect(f2.backoff_delay_ms >= 2_000 && f2.backoff_delay_ms <= 2_400);
        expect(f2.backoff_delay_ms > f1.backoff_delay_ms);
        expect(f2.endpoint_status == EndpointStatus.Active);
        expect_eq(f2.consecutive_failures, 2 as u32);

        // Attempt 3 at next_retry_at_ms -> downstream 503 -> DeadLettered + CircuitOpen
        let b3 = whk.claimDueDeliveries(alloc, f2.next_retry_at_ms, 10)?;
        defer b3.deinit();
        expect_eq(b3.len(), 1 as usize);
        expect_eq(b3.items.items[0].attempt, 3 as u32);

        const f3_ms = f2.next_retry_at_ms + 50;
        const f3 = whk.recordDeliveryFailure(del_id, 503, "service_unavailable_3", f3_ms)?;
        expect(f3.moved_to_dead_letter);
        expect(f3.dead_letter_id > 0);
        expect(f3.endpoint_status == EndpointStatus.CircuitOpen);
        expect_eq(f3.consecutive_failures, 3 as u32);

        expect_eq(whk.deadLetterCount(tenant_ops), 1 as usize);
        const ops_stats_open = whk.getTenantStats(tenant_ops);
        expect_eq(ops_stats_open.circuit_open_endpoint_count, 1 as usize);
        expect_eq(ops_stats_open.active_endpoint_count, 0 as usize);
        expect_eq(ops_stats_open.dead_letter_count, 1 as usize);

        // New event for tenant-ops must NOT fan out while circuit breaker is open
        expect_eq(whk.enqueueEvent(tenant_ops, "alert.sla.critical", ops_payload, f3_ms + 100)?, 0 as usize);

        // Multi-tenant isolation: tenant-other remains completely healthy and unaffected
        const other_payload = "{\"tenant\":\"tenant-other\",\"alert\":\"healthy_probe\"}";
        const other_ts = f3_ms + 200;
        expect_eq(whk.enqueueEvent(tenant_other, "alert.sla.critical", other_payload, other_ts)?, 1 as usize);

        let b_other = whk.claimDueDeliveries(alloc, other_ts, 10)?;
        defer b_other.deinit();
        expect_eq(b_other.len(), 1 as usize);
        expect(std.mem.eql(u8, b_other.items.items[0].tenant_id, tenant_other));
        expect(std.mem.eql(u8, b_other.items.items[0].endpoint_id, "other-pager"));

        verifyWebhookSignature(
            other_secret,
            b_other.items.items[0].payload,
            b_other.items.items[0].signature_header,
            other_ts / 1000,
            300,
        )?;
        whk.recordDeliverySuccess(b_other.items.items[0].delivery_id, other_ts + 40)?;

        const other_stats = whk.getTenantStats(tenant_other);
        expect_eq(other_stats.active_endpoint_count, 1 as usize);
        expect_eq(other_stats.circuit_open_endpoint_count, 0 as usize);
        expect_eq(other_stats.dead_letter_count, 0 as usize);

        // Dead-letter replay before circuit reset must not replay onto CircuitOpen endpoint
        expect_eq(whk.replayDeadLetters(tenant_ops, other_ts + 500, 0)?, 0 as usize);
        expect_eq(whk.deadLetterCount(tenant_ops), 1 as usize);

        // Reset circuit breaker for tenant-ops and replay dead letters
        whk.resetCircuitBreaker(tenant_ops, "ops-pager")?;
        const snap_recovered = whk.getEndpointSnapshot(tenant_ops, "ops-pager")?;
        expect(snap_recovered.status == EndpointStatus.Active);
        expect_eq(snap_recovered.consecutive_failures, 0 as u32);
        expect_eq(snap_recovered.circuit_opened_count, 1 as u64);

        const replay_ts = other_ts + 1_000;
        const replayed = whk.replayDeadLetters(tenant_ops, replay_ts, 0)?;
        expect_eq(replayed, 1 as usize);
        expect_eq(whk.deadLetterCount(tenant_ops), 0 as usize);

        // Claim replayed delivery, verify HMAC signature, and mark succeeded
        let b_replay = whk.claimDueDeliveries(alloc, replay_ts, 10)?;
        defer b_replay.deinit();
        expect_eq(b_replay.len(), 1 as usize);
        expect(std.mem.eql(u8, b_replay.items.items[0].tenant_id, tenant_ops));
        expect(std.mem.eql(u8, b_replay.items.items[0].payload, ops_payload));
        expect_eq(b_replay.items.items[0].attempt, 1 as u32);

        verifyWebhookSignature(
            ops_secret,
            b_replay.items.items[0].payload,
            b_replay.items.items[0].signature_header,
            replay_ts / 1000,
            300,
        )?;
        whk.recordDeliverySuccess(b_replay.items.items[0].delivery_id, replay_ts + 30)?;

        const snap_final = whk.getEndpointSnapshot(tenant_ops, "ops-pager")?;
        expect_eq(snap_final.total_succeeded, 1 as u64);
        expect_eq(snap_final.total_failed, 3 as u64);
        expect_eq(snap_final.total_dead_lettered, 1 as u64);
        expect_eq(snap_final.circuit_opened_count, 1 as u64);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// "WHK1" + "TEL1" + "AUD1" Three-Package Hibernation via TieredMemoryPool
// (Hot -> Warm -> Cold "AMS1") & Cross-Instance Lossless Restore
// ============================================================================
test("Scenario 3: WHK1 + TEL1 + AUD1 TieredMemoryPool Cold Hibernation & Cross-Instance Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-ops";
        const other_tenant = "tenant-other";
        const ops_secret = "whsec_ops_hibernate_key_91a";
        const t0_ms: u64 = 1_700_500_000_000;
        const t0_i64: i64 = 1_700_500_000_000;

        // Baseline metrics captured from Instance A before hibernation
        let pre_sla_spans: usize = 0;
        let pre_sla_err_bps: u32 = 0;
        let pre_sla_p50: u64 = 0;
        let pre_sla_p95: u64 = 0;
        let pre_sla_p99: u64 = 0;
        let pre_sla_tokens: u64 = 0;
        let pre_sla_cost: u64 = 0;
        let pre_alert_count: usize = 0;

        let pre_aud_head: [32]u8 = std.mem.zeroes([32]u8);
        let pre_aud_events: usize = 0;
        let pre_aud_redacted: u64 = 0;

        let pre_whk_dl_count: usize = 0;
        let whk_raw_bytes: usize = 0;
        let whk_frame_bytes: usize = 0;
        let whk_ratio_bps: u32 = 0;
        let tel_raw_bytes: usize = 0;
        let tel_frame_bytes: usize = 0;
        let tel_ratio_bps: u32 = 0;
        let aud_raw_bytes: usize = 0;
        let aud_frame_bytes: usize = 0;
        let aud_ratio: f64 = 0.0;
        let ams_raw_bytes: usize = 0;
        let ams_frame_bytes: usize = 0;

        let cold_frames: ColdFrameBatch = undefined;

        // --------------------------------------------------------------------
        // Phase A: Populate Instance A, export WHK1/TEL1/AUD1, hibernate into AMS1
        // --------------------------------------------------------------------
        {
            // 1. Populate WebhookSinkHub with 2 endpoints and 8 dead letters (for rich WHK1 archive)
            let whk_a = WebhookSinkHub.initWithConfig(alloc, WebhookSinkHubConfig {
                zstd_level: 3,
            })?;
            defer whk_a.deinit();

            const alert_filters: [1][]const u8 = ["alert.*"];
            const audit_filters: [1][]const u8 = ["audit.*"];

            whk_a.registerEndpoint(EndpointConfig {
                endpoint_id: "ops-primary",
                tenant_id: tenant,
                url: "https://ops.example.com/hooks/primary",
                secret: ops_secret,
                event_filters: &alert_filters,
                retry_policy: RetryPolicy {
                    max_attempts: 1,
                    base_delay_ms: 1_000,
                    max_delay_ms: 10_000,
                    jitter_bps: 1000,
                    circuit_breaker_threshold: 8,
                },
            })?;

            whk_a.registerEndpoint(EndpointConfig {
                endpoint_id: "ops-audit-mirror",
                tenant_id: tenant,
                url: "https://audit.ops.example.com/hooks/mirror",
                secret: "whsec_ops_audit_mirror_key",
                event_filters: &audit_filters,
            })?;

            let wi: usize = 0;
            while (wi < 8) {
                let pl_buf: [256]u8 = undefined;
                const pl = std.fmt.bufPrint(
                    &pl_buf,
                    "{{\"tenant\":\"tenant-ops\",\"seq\":{d},\"severity\":\"critical\",\"rule\":\"rule-ops-err-critical\",\"message\":\"High LLM error rate exceeded SLA budget threshold\"}}",
                    .{wi},
                ) catch unreachable;
                expect_eq(whk_a.enqueueEvent(tenant, "alert.sla.critical", pl, t0_ms + ((wi as u64) * 100))?, 1 as usize);
                wi += 1;
            }

            let wb = whk_a.claimDueDeliveries(alloc, t0_ms + 2_000, 16)?;
            defer wb.deinit();
            expect_eq(wb.len(), 8 as usize);

            let bi: usize = 0;
            while (bi < wb.len()) {
                const fr = whk_a.recordDeliveryFailure(
                    wb.items.items[bi].delivery_id,
                    503,
                    "downstream_ops_endpoint_unavailable",
                    t0_ms + 2_100 + ((bi as u64) * 10),
                )?;
                expect(fr.moved_to_dead_letter);
                bi += 1;
            }

            pre_whk_dl_count = whk_a.deadLetterCount(tenant);
            expect_eq(pre_whk_dl_count, 8 as usize);
            const pre_ep_snap = whk_a.getEndpointSnapshot(tenant, "ops-primary")?;
            expect(pre_ep_snap.status == EndpointStatus.CircuitOpen);
            expect_eq(pre_ep_snap.circuit_opened_count, 1 as u64);

            // 2. Populate TelemetryHub with 24 LLM spans + 2 SLA rules
            let tel_a = TelemetryHub.init(alloc);
            defer tel_a.deinit();

            tel_a.upsertAlertRule(AlertRule {
                rule_id: "rule-ops-p99-warn",
                tenant_id: tenant,
                kind_filter: SpanKind.LlmCall,
                severity: AlertSeverity.Warning,
                max_p99_ms: 400,
                min_sample_count: 5,
            })?;
            tel_a.upsertAlertRule(AlertRule {
                rule_id: "rule-ops-err-crit",
                tenant_id: tenant,
                kind_filter: SpanKind.LlmCall,
                severity: AlertSeverity.Critical,
                max_error_rate_bps: 1500,
                min_sample_count: 5,
            })?;

            let si: usize = 0;
            while (si < 24) {
                let tr_buf: [32]u8 = undefined;
                let sp_buf: [32]u8 = undefined;
                const tr_id = std.fmt.bufPrint(&tr_buf, "trace-hib-ops-{d:0>2}", .{si}) catch unreachable;
                const sp_id = std.fmt.bufPrint(&sp_buf, "span-hib-ops-{d:0>2}", .{si}) catch unreachable;
                const is_err = (si == 3 || si == 9 || si == 15 || si == 21);
                const is_to = (si == 23);

                * = tel_a.recordSpan(SpanInput {
                    tenant_id: tenant,
                    trace_id: tr_id,
                    span_id: sp_id,
                    kind: SpanKind.LlmCall,
                    name: "llm.claude_sonnet_4",
                    start_ms: t0_ms + ((si as u64) * 500),
                    duration_ms: 120 + ((si as u64) * 20),
                    ttft_ms: 35 + ((si as u64) * 2),
                    input_tokens: 950,
                    output_tokens: 240,
                    cost_micros: 6_450,
                    status: if (is_err) SpanStatus.Error else if (is_to) SpanStatus.Timeout else SpanStatus.Ok,
                    error_msg: if (is_err) "upstream_503" else if (is_to) "upstream_timeout" else "",
                })?;
                si += 1;
            }

            const sla_a = tel_a.computeTenantSla(tenant, SlaQuery {
                kind_filter: SpanKind.LlmCall,
                from_ms: t0_ms,
                to_ms: t0_ms + 30_000,
            })?;
            pre_sla_spans = sla_a.total_spans;
            pre_sla_err_bps = sla_a.error_rate_bps;
            pre_sla_p50 = sla_a.p50_ms;
            pre_sla_p95 = sla_a.p95_ms;
            pre_sla_p99 = sla_a.p99_ms;
            pre_sla_tokens = sla_a.total_tokens;
            pre_sla_cost = sla_a.total_cost_micros;
            expect_eq(pre_sla_spans, 24 as usize);
            expect(pre_sla_p99 >= 450);

            let alerts_a = tel_a.evaluateAlerts(tenant, t0_ms, t0_ms + 30_000, alloc)?;
            defer alerts_a.deinit(alloc);
            pre_alert_count = alerts_a.items.len;
            expect_eq(pre_alert_count, 2 as usize);

            // 3. Populate AuditTrailHub with 12 chained events (with auto-redacted credentials)
            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            let ai: usize = 0;
            while (ai < 12) {
                let sum_buf: [192]u8 = undefined;
                const summary = if (ai % 3 == 0)
                    (std.fmt.bufPrint(
                        &sum_buf,
                        "Egress policy event #{d}: blocked invalid URL for tenant-ops; redacted token sk-proj-91a00001111222233334444",
                        .{ai},
                    ) catch unreachable)
                else
                    (std.fmt.bufPrint(
                        &sum_buf,
                        "Egress policy event #{d}: webhook dead-lettered and circuit breaker audited for tenant-ops",
                        .{ai},
                    ) catch unreachable);

                * = aud_a.recordEvent(tenant, AuditEventInput {
                    ts_ms: t0_i64 + ((ai as i64) * 1_000),
                    category: AuditCategory.EgressRelay,
                    actor_id: "webhook-egress-guard",
                    action: if (ai % 3 == 0) "webhook.ssrf_blocked" else "webhook.circuit_audit",
                    summary: summary,
                })?;
                ai += 1;
            }

            const aud_ver_a = aud_a.verifyTenantChain(tenant)?;
            expect(aud_ver_a.ok);
            const aud_stats_a = aud_a.tenantStats(tenant)?;
            pre_aud_head = aud_stats_a.head_hash;
            pre_aud_events = aud_stats_a.total_events;
            pre_aud_redacted = aud_stats_a.total_redacted;
            expect_eq(pre_aud_events, 12 as usize);
            expect_eq(pre_aud_redacted, 4 as u64);

            // 4. Export WHK1, TEL1, AUD1 Zstd archives
            const whk_archive = whk_a.exportTenantArchive(tenant, alloc)?;
            defer alloc.free(whk_archive);
            const tel_archive = tel_a.exportTenantArchive(tenant, alloc)?;
            defer alloc.free(tel_archive);
            let aud_archive: AuditArchive = aud_a.exportArchive(alloc, tenant)?;
            defer aud_archive.deinit(alloc);

            expect(std.mem.eql(u8, whk_archive[0..4], WHK_MAGIC));
            expect(std.mem.eql(u8, tel_archive[0..4], TEL_MAGIC));
            expect(std.mem.eql(u8, aud_archive.bytes[0..4], AUD_MAGIC));

            const whk_hdr = inspectWhkArchiveHeader(whk_archive)?;
            const tel_hdr = inspectTelArchiveHeader(tel_archive)?;
            const aud_hdr = inspectAudArchiveHeader(aud_archive.bytes)?;

            whk_raw_bytes = whk_hdr.raw_size as usize;
            whk_frame_bytes = whk_archive.len;
            whk_ratio_bps = whk_hdr.compressionRatioBps();
            tel_raw_bytes = tel_hdr.raw_size as usize;
            tel_frame_bytes = tel_archive.len;
            tel_ratio_bps = tel_hdr.compressionRatioBps();
            aud_raw_bytes = aud_hdr.raw_size as usize;
            aud_frame_bytes = aud_archive.bytes.len;
            aud_ratio = aud_archive.compression_ratio;

            expect(whk_frame_bytes < whk_raw_bytes);
            expect(tel_frame_bytes < tel_raw_bytes);
            expect(aud_frame_bytes < aud_raw_bytes);

            // 5. Push all 3 archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 64 * 1024,
                warm_budget_bytes: 64 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 800_000;
            * = pool_a.put(tenant, "whk_archive", whk_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant, "tel_archive", tel_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant, "aud_archive", aud_archive.bytes, t_put, EntryPriority.High)?;

            expect(pool_a.peekTier(tenant, "whk_archive").? == MemoryTier.Hot);
            expect(pool_a.peekTier(tenant, "tel_archive").? == MemoryTier.Hot);
            expect(pool_a.peekTier(tenant, "aud_archive").? == MemoryTier.Hot);

            // Hot -> Warm
            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 3 as usize);
            expect(pool_a.peekTier(tenant, "whk_archive").? == MemoryTier.Warm);
            expect(pool_a.peekTier(tenant, "tel_archive").? == MemoryTier.Warm);
            expect(pool_a.peekTier(tenant, "aud_archive").? == MemoryTier.Warm);

            // Warm -> Cold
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
            expect(std.mem.eql(u8, cold_frames.frames.items[fi].frame_bytes[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(cold_frames.frames.items[fi].frame_bytes)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B rejects cross-tenant hydration/restore,
        //          losslessly restores WHK1/TEL1/AUD1, and verifies 100% parity
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant AMS1 cold hydration must be rejected
            let cross_ams_rejected = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                other_tenant,
                cold_frames.frames.items[0].frame_bytes,
                900_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_ams_rejected = true;
            };
            expect(cross_ams_rejected);

            // Hydrate all 3 cold frames for legitimate tenant-ops
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant,
                    cold_frames.frames.items[hi].frame_bytes,
                    900_000 + ((hi as i64) * 10),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let whk_get = pool_b.get(alloc, tenant, "whk_archive", 900_100)?;
            defer whk_get.deinit(alloc);
            let tel_get = pool_b.get(alloc, tenant, "tel_archive", 900_110)?;
            defer tel_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant, "aud_archive", 900_120)?;
            defer aud_get.deinit(alloc);

            // 1. Restore WHK1 & verify circuit reset + dead-letter replay + HMAC verify
            let whk_b = WebhookSinkHub.init(alloc);
            defer whk_b.deinit();

            const whk_rep = whk_b.importTenantArchive(whk_get.payload)?;
            expect_eq(whk_rep.endpoints_restored, 2 as usize);
            expect_eq(whk_rep.dead_letters_restored, pre_whk_dl_count);
            expect_eq(whk_rep.raw_size, whk_raw_bytes);
            expect_eq(whk_rep.compression_ratio_bps, whk_ratio_bps);

            const post_ep_snap = whk_b.getEndpointSnapshot(tenant, "ops-primary")?;
            expect(post_ep_snap.status == EndpointStatus.CircuitOpen);
            expect_eq(whk_b.deadLetterCount(tenant), 8 as usize);

            whk_b.resetCircuitBreaker(tenant, "ops-primary")?;
            const replay_ts = t0_ms + 60_000;
            const replayed = whk_b.replayDeadLetters(tenant, replay_ts, 0)?;
            expect_eq(replayed, 8 as usize);
            expect_eq(whk_b.deadLetterCount(tenant), 0 as usize);

            let replay_batch = whk_b.claimDueDeliveries(alloc, replay_ts, 16)?;
            defer replay_batch.deinit();
            expect_eq(replay_batch.len(), 8 as usize);

            let ri: usize = 0;
            while (ri < replay_batch.len()) {
                const item = &replay_batch.items.items[ri];
                verifyWebhookSignature(
                    ops_secret,
                    item.payload,
                    item.signature_header,
                    replay_ts / 1000,
                    300,
                )?;
                whk_b.recordDeliverySuccess(item.delivery_id, replay_ts + 50)?;
                ri += 1;
            }
            const post_replay_snap = whk_b.getEndpointSnapshot(tenant, "ops-primary")?;
            expect_eq(post_replay_snap.total_succeeded, 8 as u64);

            // 2. Restore TEL1 (rejecting cross-tenant restore) & verify exact SLA quantiles + alerts
            let tel_b = TelemetryHub.init(alloc);
            defer tel_b.deinit();

            let cross_tel_rejected = false;
            * = tel_b.importTenantArchive(other_tenant, tel_get.payload) catch |e| {
                if (e == TelemetryError.TenantMismatch) cross_tel_rejected = true;
            };
            expect(cross_tel_rejected);

            const tel_rep = tel_b.importTenantArchive(tenant, tel_get.payload)?;
            expect_eq(tel_rep.spans_restored, 24 as usize);
            expect_eq(tel_rep.rules_restored, 2 as usize);

            const sla_b = tel_b.computeTenantSla(tenant, SlaQuery {
                kind_filter: SpanKind.LlmCall,
                from_ms: t0_ms,
                to_ms: t0_ms + 30_000,
            })?;
            expect_eq(sla_b.total_spans, pre_sla_spans);
            expect_eq(sla_b.error_rate_bps, pre_sla_err_bps);
            expect_eq(sla_b.p50_ms, pre_sla_p50);
            expect_eq(sla_b.p95_ms, pre_sla_p95);
            expect_eq(sla_b.p99_ms, pre_sla_p99);
            expect_eq(sla_b.total_tokens, pre_sla_tokens);
            expect_eq(sla_b.total_cost_micros, pre_sla_cost);

            let alerts_b = tel_b.evaluateAlerts(tenant, t0_ms, t0_ms + 30_000, alloc)?;
            defer alerts_b.deinit(alloc);
            expect_eq(alerts_b.items.len, pre_alert_count);

            // 3. Restore AUD1 (rejecting cross-tenant restore) & verify SHA-256 chain head hash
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

            const aud_ver_b = aud_b.verifyTenantChain(tenant)?;
            expect(aud_ver_b.ok);
            expect(hashEql(aud_ver_b.head_hash, pre_aud_head));

            const aud_stats_b = aud_b.tenantStats(tenant)?;
            expect_eq(aud_stats_b.total_events, pre_aud_events);
            expect_eq(aud_stats_b.total_redacted, pre_aud_redacted);

            const ev0_b = aud_b.getEvent(tenant, 0)?;
            expect(containsSubstr(ev0_b.summary, REDACTED_MARKER));
            expect(!containsSubstr(ev0_b.summary, "sk-proj-91a0000"));

            std.debug.print(
                "[Batch 91a S3] WHK1: raw={d}B -> frame={d}B (ratio={d} bps) | TEL1: raw={d}B -> frame={d}B (ratio={d} bps) | AUD1: raw={d}B -> frame={d}B (ratio={d:.2}x) | AMS1: raw={d}B -> frame={d}B\n",
                .{
                    whk_raw_bytes,
                    whk_frame_bytes,
                    whk_ratio_bps,
                    tel_raw_bytes,
                    tel_frame_bytes,
                    tel_ratio_bps,
                    aud_raw_bytes,
                    aud_frame_bytes,
                    aud_ratio,
                    ams_raw_bytes,
                    ams_frame_bytes,
                },
            );
        }
    }

    expect(gpa.deinit() == .ok);
});
