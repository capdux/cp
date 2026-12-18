// End-to-end test suite for @cap/agent-webhook-sink
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Strict outbound SSRF firewall (private IPv4, cloud metadata, IPv6, localhost/.local,
//      obfuscated numeric IPs, embedded credentials & insecure scheme blocking)
//   2. HMAC-SHA256 replay-resistant signing & constant-time verification with skew window
//   3. Wildcard event fan-out, exponential backoff retry with deterministic FNV-1a jitter &
//      dead-letter transition
//   4. Consecutive failure circuit breaker open/recovery & strict multi-tenant isolation
//   5. RFC 8878 Zstd ("WHK1") tenant archive compression, tamper rejection, cross-instance
//      lossless restore & dead-letter replay

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    WHK_MAGIC,
    WHK_HEADER_SIZE,
    BPS_SCALE,
    WebhookError,
    EndpointStatus,
    UrlValidationOptions,
    RetryPolicy,
    WebhookSinkHubConfig,
    EndpointConfig,
    WebhookSinkHub,
    validateWebhookUrl,
    signWebhookPayload,
    verifyWebhookSignature,
    matchEventPattern,
    inspectArchiveHeader,
} from "@cap/agent-webhook-sink";

// ============================================================================
// Scenario 1: Strict Outbound SSRF Firewall (IPv4 / Cloud Metadata / IPv6)
// ============================================================================

test("1. @cap/agent-webhook-sink — strict SSRF firewall blocks private, cloud metadata & IPv6 targets", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    const strict_opts = UrlValidationOptions {};

    // Valid public HTTPS URLs pass
    const parsed_domain = validateWebhookUrl("https://hooks.example.com:8443/v1/events?a=1", strict_opts)?;
    expect(parsed_domain.is_https);
    expect(!parsed_domain.is_ipv6);
    expect_eq(parsed_domain.port, 8443);
    expect(std.mem.eql(u8, parsed_domain.hostSlice("https://hooks.example.com:8443/v1/events?a=1"), "hooks.example.com"));

    const parsed_pub_v4 = validateWebhookUrl("https://93.184.216.34/webhook", strict_opts)?;
    expect_eq(parsed_pub_v4.port, 443);

    const parsed_pub_v6 = validateWebhookUrl("https://[2606:2800:220:1:248:1893:25c8:1946]/hook", strict_opts)?;
    expect(parsed_pub_v6.is_ipv6);

    // Insecure http:// blocked by default, allowed when allow_insecure_http_for_test = true
    let http_err = false;
    * = validateWebhookUrl("http://hooks.example.com/hook", strict_opts) catch |e| {
        if (e == WebhookError.InsecureScheme) http_err = true;
    };
    expect(http_err);

    const parsed_test_http = validateWebhookUrl("http://hooks.example.com/hook", UrlValidationOptions {
        allow_insecure_http_for_test: true,
    })?;
    expect(!parsed_test_http.is_https);
    expect_eq(parsed_test_http.port, 80);

    // Embedded credentials rejected
    let cred_err = false;
    * = validateWebhookUrl("https://admin:secret@hooks.example.com/hook", strict_opts) catch |e| {
        if (e == WebhookError.CredentialsInUrl) cred_err = true;
    };
    expect(cred_err);

    // Full SSRF blocklist matrix
    const blocked_urls: []const []const u8 = &.{
        "https://localhost/hook",
        "https://LOCALHOST./hook",
        "https://api.localhost/hook",
        "https://printer.local/hook",
        "https://metadata.google.internal/computeMetadata/v1/",
        "https://127.0.0.1/hook",
        "https://127.12.34.56:8080/hook",
        "https://10.0.0.1/hook",
        "https://172.16.0.1/hook",
        "https://172.31.255.254/hook",
        "https://192.168.1.100/hook",
        "https://169.254.169.254/latest/meta-data/",
        "https://0.0.0.0/hook",
        "https://2130706433/hook",
        "https://0x7f000001/hook",
        "https://0177.0.0.1/hook",
        "https://[::1]/hook",
        "https://[::]/hook",
        "https://[fe80::1]/hook",
        "https://[fc00::1234]/hook",
        "https://[fd12:3456:789a::1]/hook",
        "https://[::ffff:127.0.0.1]/hook",
        "https://[::ffff:169.254.169.254]/latest/meta-data/",
    };

    let idx: usize = 0;
    while (idx < blocked_urls.len) {
        let ssrf_blocked = false;
        * = validateWebhookUrl(blocked_urls[idx], strict_opts) catch |e| {
            if (e == WebhookError.SsrfBlocked) ssrf_blocked = true;
        };
        expect(ssrf_blocked);
        idx += 1;
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 2: HMAC-SHA256 Replay-Resistant Signing & Constant-Time Verification
// ============================================================================

test("2. @cap/agent-webhook-sink — HMAC-SHA256 signing, constant-time verification & replay window", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const secret = "whsec_live_9f8e7d6c5b4a3210";
        const payload = "{\"event\":\"agent.run.completed\",\"run_id\":\"run_42\",\"tokens\":1280}";
        const ts_sec: u64 = 1_700_000_500;

        const sig_header = signWebhookPayload(alloc, secret, ts_sec, payload)?;
        defer alloc.free(sig_header);

        // Format check: "t=1700000500,v1=<64 hex chars>"
        expect(std.mem.startsWith(u8, sig_header, "t=1700000500,v1="));
        expect_eq(sig_header.len, 16 + 64);

        // Valid within 300s skew window (past & future clock drift)
        verifyWebhookSignature(secret, payload, sig_header, ts_sec + 120, 300)?;
        verifyWebhookSignature(secret, payload, sig_header, ts_sec - 45, 300)?;

        // Replay outside skew window rejected
        let skew_err = false;
        verifyWebhookSignature(secret, payload, sig_header, ts_sec + 301, 300) catch |e| {
            if (e == WebhookError.TimestampOutOfWindow) skew_err = true;
        };
        expect(skew_err);

        // Tampered payload rejected
        let payload_mismatch = false;
        verifyWebhookSignature(
            secret,
            "{\"event\":\"agent.run.completed\",\"run_id\":\"run_99\",\"tokens\":1280}",
            sig_header,
            ts_sec + 10,
            300,
        ) catch |e| {
            if (e == WebhookError.SignatureMismatch) payload_mismatch = true;
        };
        expect(payload_mismatch);

        // Wrong secret rejected
        let secret_mismatch = false;
        verifyWebhookSignature("whsec_wrong_key", payload, sig_header, ts_sec + 10, 300) catch |e| {
            if (e == WebhookError.SignatureMismatch) secret_mismatch = true;
        };
        expect(secret_mismatch);

        // Flipped nibble in v1 hex rejected
        let tampered_sig = alloc.alloc(u8, sig_header.len)?;
        defer alloc.free(tampered_sig);
        @memcpy(tampered_sig, sig_header);
        tampered_sig[tampered_sig.len - 1] = if (tampered_sig[tampered_sig.len - 1] == '0') '1' else '0';

        let sig_mismatch = false;
        verifyWebhookSignature(secret, payload, tampered_sig, ts_sec + 10, 300) catch |e| {
            if (e == WebhookError.SignatureMismatch) sig_mismatch = true;
        };
        expect(sig_mismatch);

        // Malformed header rejected
        let bad_hdr = false;
        verifyWebhookSignature(secret, payload, "t=abc,v1=1234", ts_sec, 300) catch |e| {
            if (e == WebhookError.InvalidSignatureHeader) bad_hdr = true;
        };
        expect(bad_hdr);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 3: Wildcard Fan-Out, Exponential Backoff Retry & Dead-Letter Flow
// ============================================================================

test("3. @cap/agent-webhook-sink — wildcard event fan-out, exponential backoff & dead-letter queue", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        expect(matchEventPattern("agent.*", "agent.run.completed"));
        expect(!matchEventPattern("agent.*", "billing.invoice.paid"));
        expect(matchEventPattern("*", "anything.goes"));
        expect(matchEventPattern("billing.paid", "billing.paid"));
        expect(!matchEventPattern("billing.paid", "billing.paid.v2"));

        let hub = WebhookSinkHub.init(alloc);
        defer hub.deinit();

        const policy = RetryPolicy {
            max_attempts: 3,
            base_delay_ms: 1_000,
            max_delay_ms: 10_000,
            jitter_bps: 2000,
            circuit_breaker_threshold: 10,
        };

        const filters_agent: []const []const u8 = &.{ "agent.*" };
        const filters_exact: []const []const u8 = &.{ "agent.run.failed" };
        const filters_billing: []const []const u8 = &.{ "billing.*" };

        hub.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-agent-all",
            tenant_id: "tenant-1",
            url: "https://hooks.tenant1.example.com/agent",
            secret: "sec-agent-all",
            event_filters: filters_agent,
            retry_policy: policy,
        })?;
        hub.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-agent-fail",
            tenant_id: "tenant-1",
            url: "https://hooks.tenant1.example.com/fail",
            secret: "sec-agent-fail",
            event_filters: filters_exact,
            retry_policy: policy,
        })?;
        hub.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-billing",
            tenant_id: "tenant-1",
            url: "https://hooks.tenant1.example.com/billing",
            secret: "sec-billing",
            event_filters: filters_billing,
            retry_policy: policy,
        })?;

        const t0: u64 = 1_700_000_000_000;
        const payload = "{\"run\":\"r-101\",\"status\":\"failed\"}";

        // "agent.run.failed" matches ep-agent-all ("agent.*") and ep-agent-fail (exact), not ep-billing
        const fanned = hub.enqueueEvent("tenant-1", "agent.run.failed", payload, t0)?;
        expect_eq(fanned, 2);

        // Claim both deliveries at t0
        let batch1 = hub.claimDueDeliveries(alloc, t0, 10)?;
        defer batch1.deinit();
        expect_eq(batch1.len(), 2);

        // Verify signature on first delivery
        verifyWebhookSignature(
            "sec-agent-all",
            batch1.items.items[0].payload,
            batch1.items.items[0].signature_header,
            t0 / 1000,
            60,
        )?;

        // First endpoint succeeds immediately
        hub.recordDeliverySuccess(batch1.items.items[0].delivery_id, t0 + 50)?;
        const ep0_snap = hub.getEndpointSnapshot("tenant-1", "ep-agent-all")?;
        expect_eq(ep0_snap.total_succeeded, 1);
        expect_eq(ep0_snap.consecutive_failures, 0);

        // Second endpoint fails attempt 1 -> exponential backoff [1000..1200] ms
        const d_fail_id = batch1.items.items[1].delivery_id;
        const f1 = hub.recordDeliveryFailure(d_fail_id, 503, "Service Unavailable", t0 + 100)?;
        expect(!f1.moved_to_dead_letter);
        expect_eq(f1.attempts_used, 1);
        expect(f1.backoff_delay_ms >= 1_000 && f1.backoff_delay_ms <= 1_200);
        expect_eq(f1.next_retry_at_ms, t0 + 100 + f1.backoff_delay_ms);

        // Not due yet before next_retry_at_ms
        let empty_batch = hub.claimDueDeliveries(alloc, f1.next_retry_at_ms - 1, 10)?;
        defer empty_batch.deinit();
        expect_eq(empty_batch.len(), 0);

        // Claim attempt 2 at next_retry_at_ms -> fail -> backoff [2000..2400] ms
        let batch2 = hub.claimDueDeliveries(alloc, f1.next_retry_at_ms, 10)?;
        defer batch2.deinit();
        expect_eq(batch2.len(), 1);
        expect_eq(batch2.items.items[0].attempt, 2);

        const f2 = hub.recordDeliveryFailure(d_fail_id, 502, "Bad Gateway", f1.next_retry_at_ms + 50)?;
        expect(!f2.moved_to_dead_letter);
        expect_eq(f2.attempts_used, 2);
        expect(f2.backoff_delay_ms >= 2_000 && f2.backoff_delay_ms <= 2_400);

        // Claim attempt 3 -> fail -> exhausted max_attempts (3) -> DeadLetter
        let batch3 = hub.claimDueDeliveries(alloc, f2.next_retry_at_ms, 10)?;
        defer batch3.deinit();
        expect_eq(batch3.len(), 1);
        expect_eq(batch3.items.items[0].attempt, 3);

        const f3 = hub.recordDeliveryFailure(d_fail_id, 504, "Gateway Timeout", f2.next_retry_at_ms + 50)?;
        expect(f3.moved_to_dead_letter);
        expect(f3.dead_letter_id > 0);
        expect_eq(hub.deadLetterCount("tenant-1"), 1);

        const stats = hub.getTenantStats("tenant-1");
        expect_eq(stats.pending_deliveries, 0);
        expect_eq(stats.in_flight_deliveries, 0);
        expect_eq(stats.dead_letter_count, 1);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 4: Circuit Breaker Trip/Recovery & Multi-Tenant Isolation
// ============================================================================

test("4. @cap/agent-webhook-sink — circuit breaker trip/recovery & strict multi-tenant isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = WebhookSinkHub.init(alloc);
        defer hub.deinit();

        const cb_policy = RetryPolicy {
            max_attempts: 5,
            base_delay_ms: 500,
            max_delay_ms: 5_000,
            jitter_bps: 0,
            circuit_breaker_threshold: 3,
        };

        // Tenant A and Tenant B register endpoints with the same endpoint_id ("ep-main")
        hub.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-main",
            tenant_id: "tenant-A",
            url: "https://hooks.tenant-a.example.com/events",
            secret: "sec-tenant-a",
            retry_policy: cb_policy,
        })?;
        hub.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-main",
            tenant_id: "tenant-B",
            url: "https://hooks.tenant-b.example.com/events",
            secret: "sec-tenant-b",
            retry_policy: cb_policy,
        })?;

        const t0: u64 = 1_700_001_000_000;
        // Enqueue 3 events for tenant-A
        expect_eq(hub.enqueueEvent("tenant-A", "agent.step", "{\"n\":1}", t0)?, 1);
        expect_eq(hub.enqueueEvent("tenant-A", "agent.step", "{\"n\":2}", t0)?, 1);
        expect_eq(hub.enqueueEvent("tenant-A", "agent.step", "{\"n\":3}", t0)?, 1);

        // Tenant B sees zero pending deliveries
        const b_stats_before = hub.getTenantStats("tenant-B");
        expect_eq(b_stats_before.pending_deliveries, 0);

        let batch_a = hub.claimDueDeliveries(alloc, t0, 10)?;
        defer batch_a.deinit();
        expect_eq(batch_a.len(), 3);

        // Fail 3 times -> consecutive_failures == 3 -> CircuitOpen
        const r1 = hub.recordDeliveryFailure(batch_a.items.items[0].delivery_id, 500, "err1", t0 + 10)?;
        expect(r1.endpoint_status == EndpointStatus.Active);
        const r2 = hub.recordDeliveryFailure(batch_a.items.items[1].delivery_id, 500, "err2", t0 + 20)?;
        expect(r2.endpoint_status == EndpointStatus.Active);
        const r3 = hub.recordDeliveryFailure(batch_a.items.items[2].delivery_id, 500, "err3", t0 + 30)?;
        expect(r3.endpoint_status == EndpointStatus.CircuitOpen);
        expect_eq(r3.consecutive_failures, 3);

        // While circuit is open, tenant-A fan-out skips the broken endpoint
        expect_eq(hub.enqueueEvent("tenant-A", "agent.step", "{\"n\":4}", t0 + 100)?, 0);

        // Tenant B is completely unaffected
        expect_eq(hub.enqueueEvent("tenant-B", "agent.step", "{\"b\":1}", t0 + 100)?, 1);
        let batch_b = hub.claimDueDeliveries(alloc, t0 + 100, 10)?;
        defer batch_b.deinit();
        expect_eq(batch_b.len(), 1);
        expect(std.mem.eql(u8, batch_b.items.items[0].tenant_id, "tenant-B"));
        hub.recordDeliverySuccess(batch_b.items.items[0].delivery_id, t0 + 150)?;

        // Reset circuit breaker for tenant-A -> Active again and accepts new events
        hub.resetCircuitBreaker("tenant-A", "ep-main")?;
        const a_snap = hub.getEndpointSnapshot("tenant-A", "ep-main")?;
        expect(a_snap.status == EndpointStatus.Active);
        expect_eq(a_snap.consecutive_failures, 0);
        expect_eq(a_snap.circuit_opened_count, 1);

        expect_eq(hub.enqueueEvent("tenant-A", "agent.step", "{\"recovered\":true}", t0 + 200)?, 1);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("WHK1") Archive, Tamper Rejection & DLQ Replay
// ============================================================================

test("5. @cap/agent-webhook-sink — Zstd WHK1 archive, tamper rejection, restore & dead-letter replay", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub1 = WebhookSinkHub.initWithConfig(alloc, WebhookSinkHubConfig {
            allow_insecure_http_for_test: false,
            default_retry_policy: RetryPolicy {
                max_attempts: 1,
                base_delay_ms: 500,
                max_delay_ms: 5_000,
                jitter_bps: 0,
                circuit_breaker_threshold: 100,
            },
            zstd_level: 3,
        })?;
        defer hub1.deinit();

        const flt: []const []const u8 = &.{ "agent.*" };
        hub1.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-audit-1",
            tenant_id: "tenant-enterprise",
            url: "https://webhooks.enterprise.example.com/v2/ingest",
            secret: "whsec_enterprise_primary_key_2026",
            event_filters: flt,
        })?;
        hub1.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-audit-2",
            tenant_id: "tenant-enterprise",
            url: "https://webhooks-dr.enterprise.example.com/v2/ingest",
            secret: "whsec_enterprise_backup_key_2026",
            event_filters: flt,
        })?;

        // Generate 20 failed deliveries -> 40 dead letters with realistic structured JSON payloads
        const t0: u64 = 1_700_002_000_000;
        let i: usize = 0;
        while (i < 20) {
            const payload = "{\"tenant\":\"tenant-enterprise\",\"event\":\"agent.tool.executed\",\"tool\":\"sql_query\",\"region\":\"us-east-1\",\"status\":\"ok\",\"latency_ms\":42,\"trace\":\"0000000000000000abcdef1234567890\"}";
            * = hub1.enqueueEvent("tenant-enterprise", "agent.tool.executed", payload, t0 + ((i as u64) * 1000))?;
            i += 1;
        }

        let batch = hub1.claimDueDeliveries(alloc, t0 + 30_000, 100)?;
        defer batch.deinit();
        expect_eq(batch.len(), 40);

        let bi: usize = 0;
        while (bi < batch.len()) {
            const res = hub1.recordDeliveryFailure(
                batch.items.items[bi].delivery_id,
                503,
                "upstream receiver overloaded",
                t0 + 31_000,
            )?;
            expect(res.moved_to_dead_letter);
            bi += 1;
        }
        expect_eq(hub1.deadLetterCount("tenant-enterprise"), 40);

        // Export RFC 8878 Zstd ("WHK1") archive
        const archive = hub1.exportTenantArchive("tenant-enterprise", alloc)?;
        defer alloc.free(archive);

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.endpoint_count, 2);
        expect_eq(hdr.dead_letter_count, 40);
        expect(hdr.compressed_size < hdr.raw_size);
        expect(hdr.compressionRatioBps() < 2500); // > 75% compression savings on repetitive JSON DLQs

        std.debug.print(
            "[WHK1 Zstd] raw={d}B compressed={d}B ratio={d}.{d:0>2}% savings={d}.{d:0>2}%\n",
            .{
                hdr.raw_size,
                hdr.compressed_size,
                hdr.compressionRatioBps() / 100,
                hdr.compressionRatioBps() % 100,
                hdr.spaceSavingsBps() / 100,
                hdr.spaceSavingsBps() % 100,
            },
        );

        // Tamper detection (flip a byte in compressed payload)
        let tampered = alloc.alloc(u8, archive.len)?;
        defer alloc.free(tampered);
        @memcpy(tampered, archive);
        tampered[WHK_HEADER_SIZE + 2] ^= 0x55;

        let tamper_err = false;
        * = inspectArchiveHeader(tampered) catch |e| {
            if (e == WebhookError.ChecksumMismatch) tamper_err = true;
        };
        expect(tamper_err);

        // Cross-instance lossless restore into fresh hub2
        let hub2 = WebhookSinkHub.init(alloc);
        defer hub2.deinit();

        const report = hub2.importTenantArchive(archive)?;
        expect_eq(report.endpoints_restored, 2);
        expect_eq(report.dead_letters_restored, 40);
        expect_eq(hub2.deadLetterCount("tenant-enterprise"), 40);

        const ep1_snap = hub2.getEndpointSnapshot("tenant-enterprise", "ep-audit-1")?;
        expect(ep1_snap.status == EndpointStatus.Active);
        expect_eq(ep1_snap.total_dead_lettered, 20);

        // Replay 10 dead letters first, then replay remaining 30
        const replayed_1 = hub2.replayDeadLetters("tenant-enterprise", t0 + 60_000, 10)?;
        expect_eq(replayed_1, 10);
        expect_eq(hub2.deadLetterCount("tenant-enterprise"), 30);

        const replayed_2 = hub2.replayDeadLetters("tenant-enterprise", t0 + 60_000, 0)?;
        expect_eq(replayed_2, 30);
        expect_eq(hub2.deadLetterCount("tenant-enterprise"), 0);

        // Claim replayed deliveries and verify HMAC signature using restored secret
        let replay_batch = hub2.claimDueDeliveries(alloc, t0 + 60_000, 10)?;
        defer replay_batch.deinit();
        expect_eq(replay_batch.len(), 10);

        const first_replayed = &replay_batch.items.items[0];
        const expected_secret = if (std.mem.eql(u8, first_replayed.endpoint_id, "ep-audit-1"))
            "whsec_enterprise_primary_key_2026"
        else
            "whsec_enterprise_backup_key_2026";
        verifyWebhookSignature(
            expected_secret,
            first_replayed.payload,
            first_replayed.signature_header,
            (t0 + 60_000) / 1000,
            60,
        )?;
        hub2.recordDeliverySuccess(first_replayed.delivery_id, t0 + 60_100)?;
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});
