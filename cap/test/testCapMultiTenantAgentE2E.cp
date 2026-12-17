// Multi-Tenant Agent Platform End-to-End Integration Suite (Batch 60a)
// Verifies seamless cooperation across all 5 pure-CP, zero-FFI @cap/* core packages:
//   1. @cap/agent-gateway      — Webhook/Slack HMAC auth, rate limiting, idempotency, sticky routing, UTF-8 chunking & Zstd DLQ
//   2. @cap/oauth-vault        — Per-tenant HKDF + ChaCha20-Poly1305 credential vault with strict cross-tenant isolation
//   3. @cap/agent-egress-relay — "CRLY" ChaCha20-Poly1305 tunnel framing, BYO-Edge failover, 3-strike circuit breaker & Zstd audit
//   4. @cap/agent-scheduler    — Multi-tenant Cron/Interval/OneShot heartbeat scheduling, missed-window coalescing & Zstd hibernation
//   5. @cap/usage-ledger       — 128-bit micro-USD token metering, per-tenant budget circuit breaker & Zstd snapshot
// Every scenario runs under std.heap.DebugAllocator(.{}) and asserts zero memory leaks (deinit() == .ok).

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    SLACK_MAX_BYTES,
    DISCORD_MAX_BYTES,
    GatewayError,
    ChannelKind,
    InboundEnvelope,
    OutboundEnvelope,
    GatewayRouter,
    DeadLetterQueue,
    splitForChannel,
    freeChunks,
    freeEnvelopes,
    computeHmacSha256Hex,
    verifyWebhookHmacSha256,
    computeSlackSignatureV0,
    verifySlackSignature,
} from "@cap/agent-gateway";

import {
    OAuthVaultError,
    OAuthTokenSet,
    TenantTokenVault,
} from "@cap/oauth-vault";

import {
    FRAME_OVERHEAD,
    RelayError,
    EdgeKind,
    RelayFrameKind,
    RelayConfig,
    EgressRelayHub,
    encodeEncryptedFrame,
    decodeEncryptedFrame,
} from "@cap/agent-egress-relay";

import {
    AgentScheduler,
    utcToEpoch,
    freeDueTriggers,
} from "@cap/agent-scheduler";

import {
    MICRO_USD_PER_USD,
    UsageLedgerError,
    ModelPrice,
    UsageLedger,
} from "@cap/usage-ledger";

fn makeSecret32(seed: u8): [32]u8 {
    let out: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        out[i] = seed +% ((i * 3) as u8);
        i += 1;
    }
    return out;
}

fn makeNonce12(seed: u8): [12]u8 {
    let out: [12]u8 = undefined;
    let i: usize = 0;
    while (i < 12) {
        out[i] = seed +% ((i * 5) as u8);
        i += 1;
    }
    return out;
}

fn buildRepeatedText(alloc: std.mem.Allocator, unit: []const u8, reps: usize): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    let i: usize = 0;
    while (i < reps) {
        buf.appendSlice(alloc, unit) catch return GatewayError.OutOfMemory;
        i += 1;
    }
    return buf.toOwnedSlice(alloc) catch return GatewayError.OutOfMemory;
}

fn joinChunks(alloc: std.mem.Allocator, chunks: [][]u8): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < chunks.len) {
        out.appendSlice(alloc, chunks[i]) catch return GatewayError.OutOfMemory;
        i += 1;
    }
    return out.toOwnedSlice(alloc) catch return GatewayError.OutOfMemory;
}

test("1. E2E Inbound Gateway — Multi-tenant HMAC/Slack auth, rate limit, idempotency, sticky routing, UTF-8 chunking & Zstd DLQ", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 1a. Webhook & Slack v0 signature verification + tamper/replay rejection
        const alpha_slack_secret = "slack-signing-secret-tenant-alpha-v1";
        const alpha_ts_str = "1735689600";
        const alpha_body = "{\"tenant\":\"tenant-alpha\",\"text\":\"summarize quarterly metrics\"}";
        const alpha_sig = computeSlackSignatureV0(alpha_slack_secret, alpha_ts_str, alpha_body);
        verifySlackSignature(alpha_slack_secret, alpha_ts_str, alpha_body, alpha_sig[0..], 1735689610, 300)?;
        // Stale replay beyond 300s window must fail with ReplayWindowExceeded
        let replay_rejected = false;
        * = verifySlackSignature(alpha_slack_secret, alpha_ts_str, alpha_body, alpha_sig[0..], 1735690500, 300) catch |e| {
            if (e == GatewayError.ReplayWindowExceeded) replay_rejected = true;
        };
        expect(replay_rejected).toBe(true);
        // Cross-tenant secret must fail with InvalidSignature
        let sig_rejected = false;
        * = verifySlackSignature("slack-signing-secret-tenant-beta-v1", alpha_ts_str, alpha_body, alpha_sig[0..], 1735689610, 300) catch |e| {
            if (e == GatewayError.InvalidSignature) sig_rejected = true;
        };
        expect(sig_rejected).toBe(true);

        const beta_wh_secret = "webhook-hmac-secret-tenant-beta-v1";
        const beta_body = "{\"tenant\":\"tenant-beta\",\"text\":\"deploy staging build\"}";
        const beta_mac = computeHmacSha256Hex(beta_wh_secret, beta_body);
        expect(verifyWebhookHmacSha256(beta_wh_secret, beta_body, beta_mac[0..])).toBe(true);
        expect(verifyWebhookHmacSha256(alpha_slack_secret, beta_body, beta_mac[0..])).toBe(false);

        // 1b. Multi-tenant router: sticky session affinity, idempotency & token-bucket isolation
        let router = GatewayRouter.init(alloc);
        defer router.deinit();

        router.registerTenant("tenant-alpha", 1, 3, 2)?;
        router.registerTenant("tenant-beta", 2, 5, 2)?;
        expect_eq(router.tenantCount(), 2 as usize);

        const now_ms: i64 = 1_735_689_600_000;

        // First message for tenant-alpha on shared thread_id creates a new sticky slot
        const d_a1 = router.routeInbound(InboundEnvelope {
            tenant_id: "tenant-alpha",
            channel: .Slack,
            channel_user_id: "U-A1",
            thread_id: "thread-shared-01",
            message_id: "msg-a1",
            text: "hello alpha 1",
            timestamp_ms: now_ms,
            idempotency_key: "idem-a1",
        }, now_ms)?;
        expect(d_a1.is_new_session).toBe(true);

        // Same tenant + channel + thread_id must stick to exact same actor_slot_id
        const d_a2 = router.routeInbound(InboundEnvelope {
            tenant_id: "tenant-alpha",
            channel: .Slack,
            channel_user_id: "U-A1",
            thread_id: "thread-shared-01",
            message_id: "msg-a2",
            text: "hello alpha 2",
            timestamp_ms: now_ms + 10,
            idempotency_key: "idem-a2",
        }, now_ms + 10)?;
        expect(d_a2.is_new_session).toBe(false);
        expect_eq(d_a2.actor_slot_id, d_a1.actor_slot_id);

        // Replaying idem-a2 must be rejected as DuplicateMessage
        let dup_rejected = false;
        * = router.routeInbound(InboundEnvelope {
            tenant_id: "tenant-alpha",
            channel: .Slack,
            channel_user_id: "U-A1",
            thread_id: "thread-shared-01",
            message_id: "msg-a2-retry",
            text: "hello alpha 2",
            timestamp_ms: now_ms + 20,
            idempotency_key: "idem-a2",
        }, now_ms + 20) catch |e| {
            if (e == GatewayError.DuplicateEvent) dup_rejected = true;
        };
        expect(dup_rejected).toBe(true);

        // Same thread_id for tenant-beta must be completely isolated (distinct actor_slot_id)
        const d_b1 = router.routeInbound(InboundEnvelope {
            tenant_id: "tenant-beta",
            channel: .Slack,
            channel_user_id: "U-B1",
            thread_id: "thread-shared-01",
            message_id: "msg-b1",
            text: "hello beta 1",
            timestamp_ms: now_ms + 25,
            idempotency_key: "idem-b1",
        }, now_ms + 25)?;
        expect(d_b1.is_new_session).toBe(true);
        expect(d_b1.actor_slot_id != d_a1.actor_slot_id).toBe(true);

        // Exhaust tenant-alpha's burst_cap=3 (2 already consumed: a1, a2; a2-retry was checked after token or before?
        // Consume tokens until RateLimited)
        let dlq = DeadLetterQueue.init(alloc);
        defer dlq.deinit();

        const dlq_payload = buildRepeatedText(
            alloc,
            "tenant-alpha: queued-response-chunk 你好世界🚀 status=rate_limited_backoff;\n",
            40,
        )?;
        defer alloc.free(dlq_payload);

        let alpha_rate_limited_hits: usize = 0;
        let k: usize = 0;
        while (k < 6) {
            let key_buf: [32]u8 = undefined;
            const ikey = std.fmt.bufPrint(&key_buf, "idem-a-burst-{d}", .{k}) catch unreachable;
            let msg_buf: [32]u8 = undefined;
            const mid = std.fmt.bufPrint(&msg_buf, "msg-a-burst-{d}", .{k}) catch unreachable;

            let hit_rl = false;
            * = router.routeInbound(InboundEnvelope {
                tenant_id: "tenant-alpha",
                channel: .Slack,
                channel_user_id: "U-A1",
                thread_id: "thread-shared-01",
                message_id: mid,
                text: "burst message",
                timestamp_ms: now_ms + 30,
                idempotency_key: ikey,
            }, now_ms + 30) catch |e| {
                if (e == GatewayError.RateLimited) hit_rl = true;
            };

            if (hit_rl) {
                alpha_rate_limited_hits += 1;
                dlq.enqueue(OutboundEnvelope {
                    tenant_id: "tenant-alpha",
                    channel: .Slack,
                    thread_id: "thread-shared-01",
                    reply_to_id: mid,
                    text: dlq_payload,
                    chunks_total: 1,
                    chunk_index: 0,
                })?;
            }
            k += 1;
        }
        expect(alpha_rate_limited_hits >= 4).toBe(true);

        // Verify tenant-beta is completely unaffected by tenant-alpha's rate limit saturation
        const d_b2 = router.routeInbound(InboundEnvelope {
            tenant_id: "tenant-beta",
            channel: .Discord,
            channel_user_id: "U-B2",
            thread_id: "discord-thread-99",
            message_id: "msg-b2",
            text: "beta still healthy",
            timestamp_ms: now_ms + 35,
            idempotency_key: "idem-b2",
        }, now_ms + 35)?;
        expect(d_b2.is_new_session).toBe(true);

        // Also enqueue one DLQ item for tenant-beta to verify tenant-isolated draining
        dlq.enqueue(OutboundEnvelope {
            tenant_id: "tenant-beta",
            channel: .Discord,
            thread_id: "discord-thread-99",
            reply_to_id: "msg-b2",
            text: "beta offline retry payload",
            chunks_total: 1,
            chunk_index: 0,
        })?;

        const dlq_raw = dlq.totalRawBytes();
        const dlq_cmp = dlq.totalCompressedBytes();
        expect(dlq_raw > 0).toBe(true);
        expect(dlq_cmp > 0 && dlq_cmp < dlq_raw).toBe(true);
        std.debug.print(
            "[E2E-1] DLQ Zstd compression: raw={d}B -> compressed={d}B (ratio={d:.2}x)\n",
            .{ dlq_raw, dlq_cmp, (dlq_raw as f64) / (dlq_cmp as f64) },
        );

        // Drain tenant-alpha only -> lossless replay, tenant-beta remains queued
        const drained_alpha = dlq.drainTenant(alloc, "tenant-alpha")?;
        defer freeEnvelopes(alloc, drained_alpha);
        expect_eq(drained_alpha.len, alpha_rate_limited_hits);
        expect(std.mem.eql(u8, drained_alpha[0].text, dlq_payload)).toBe(true);
        expect_eq(dlq.countForTenant("tenant-alpha"), 0 as usize);
        expect_eq(dlq.countForTenant("tenant-beta"), 1 as usize);

        const drained_beta = dlq.drainTenant(alloc, "tenant-beta")?;
        defer freeEnvelopes(alloc, drained_beta);
        expect_eq(drained_beta.len, 1 as usize);
        expect(std.mem.eql(u8, drained_beta[0].text, "beta offline retry payload")).toBe(true);

        // 1c. UTF-8 safe outbound chunking for Slack (4000B) & Discord (2000B) with CJK + 4-byte emoji
        const long_reply = buildRepeatedText(alloc, "Agent回复:多租户隔离验证✅🚀\n", 200)?;
        defer alloc.free(long_reply);
        expect(long_reply.len > SLACK_MAX_BYTES).toBe(true);

        const slack_chunks = splitForChannel(alloc, .Slack, long_reply)?;
        defer freeChunks(alloc, slack_chunks);
        expect(slack_chunks.len >= 2).toBe(true);
        let si: usize = 0;
        while (si < slack_chunks.len) {
            expect(slack_chunks[si].len <= SLACK_MAX_BYTES).toBe(true);
            expect(std.unicode.utf8ValidateSlice(slack_chunks[si])).toBe(true);
            si += 1;
        }
        const slack_joined = joinChunks(alloc, slack_chunks)?;
        defer alloc.free(slack_joined);
        expect(std.mem.eql(u8, slack_joined, long_reply)).toBe(true);

        const discord_chunks = splitForChannel(alloc, .Discord, long_reply)?;
        defer freeChunks(alloc, discord_chunks);
        expect(discord_chunks.len >= 3).toBe(true);
        let di: usize = 0;
        while (di < discord_chunks.len) {
            expect(discord_chunks[di].len <= DISCORD_MAX_BYTES).toBe(true);
            expect(std.unicode.utf8ValidateSlice(discord_chunks[di])).toBe(true);
            di += 1;
        }
        const discord_joined = joinChunks(alloc, discord_chunks)?;
        defer alloc.free(discord_joined);
        expect(std.mem.eql(u8, discord_joined, long_reply)).toBe(true);

        const m_alpha = router.getTenantMetrics("tenant-alpha")?;
        expect(m_alpha.rate_limited_count >= 4).toBe(true);
        expect(m_alpha.duplicate_count >= 1).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("2. E2E OAuth Vault + BYO-Edge Relay — Isolated tenant secrets, CRLY AEAD tunnel, 3-strike failover & Zstd audit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 2a. Multi-tenant credential vault with strict cross-tenant key isolation
        const master_key = "cp-platform-master-key-32bytes!!";
        let vault = TenantTokenVault.init(alloc, master_key)?;
        defer vault.deinit();

        let tok_alpha = OAuthTokenSet.initOwned(
            alloc,
            "sk-ant-alpha-secret-token-98765",
            "rt-alpha-refresh-001",
            "Bearer",
            "model:invoke usage:read",
            1_740_000_000,
        )?;
        defer tok_alpha.deinit();

        let tok_beta = OAuthTokenSet.initOwned(
            alloc,
            "sk-oai-beta-secret-token-12345",
            "rt-beta-refresh-002",
            "Bearer",
            "model:invoke",
            1_740_003_600,
        )?;
        defer tok_beta.deinit();

        const sealed_alpha = vault.sealToken(alloc, "tenant-alpha", "anthropic", &tok_alpha)?;
        defer alloc.free(sealed_alpha);
        const sealed_beta = vault.sealToken(alloc, "tenant-beta", "openai", &tok_beta)?;
        defer alloc.free(sealed_beta);

        // Ciphertext blobs must never leak plaintext secrets
        expect(std.mem.indexOf(u8, sealed_alpha, "sk-ant-alpha-secret") == null).toBe(true);
        expect(std.mem.indexOf(u8, sealed_beta, "sk-oai-beta-secret") == null).toBe(true);

        // Authorized unseal succeeds for each tenant
        let unsealed_alpha = vault.unsealToken(alloc, "tenant-alpha", "anthropic", sealed_alpha)?;
        defer unsealed_alpha.deinit();
        expect(std.mem.eql(u8, unsealed_alpha.access_token, "sk-ant-alpha-secret-token-98765")).toBe(true);
        expect(std.mem.eql(u8, unsealed_alpha.refresh_token, "rt-alpha-refresh-001")).toBe(true);

        let unsealed_beta = vault.unsealToken(alloc, "tenant-beta", "openai", sealed_beta)?;
        defer unsealed_beta.deinit();
        expect(std.mem.eql(u8, unsealed_beta.access_token, "sk-oai-beta-secret-token-12345")).toBe(true);

        // Cross-tenant decryption MUST fail with DecryptionFailed
        let cross_tenant_failed = false;
        * = vault.unsealToken(alloc, "tenant-beta", "anthropic", sealed_alpha) catch |e| {
            if (e == OAuthVaultError.DecryptionFailed) cross_tenant_failed = true;
        };
        expect(cross_tenant_failed).toBe(true);

        // Cross-provider decryption for same tenant MUST also fail
        let cross_provider_failed = false;
        * = vault.unsealToken(alloc, "tenant-alpha", "openai", sealed_alpha) catch |e| {
            if (e == OAuthVaultError.DecryptionFailed) cross_provider_failed = true;
        };
        expect(cross_provider_failed).toBe(true);

        // 2b. BYO-Edge Relay Hub: tenant-bound nodes + CRLY AEAD tunnel framing
        const t0: i64 = 1_735_689_600_000;
        let hub = EgressRelayHub.initWithConfig(alloc, RelayConfig {
            heartbeat_stale_ms: 30_000,
            circuit_fail_threshold: 3,
            circuit_cooldown_ms: 60_000,
            ewma_alpha: 0.3,
            zstd_level: 3,
        });
        defer hub.deinit();

        const key_alpha_primary = makeSecret32(0x11);
        const key_alpha_backup = makeSecret32(0x22);
        const key_beta_primary = makeSecret32(0x33);

        hub.registerNode("tenant-alpha", "alpha-home-1", .HomeRouter, "us-west", key_alpha_primary, 4, t0)?;
        hub.registerNode("tenant-alpha", "alpha-office-2", .DesktopDaemon, "us-west", key_alpha_backup, 4, t0)?;
        hub.registerNode("tenant-beta", "beta-home-1", .HomeRouter, "eu-central", key_beta_primary, 4, t0)?;

        // Primary edge has lower EWMA latency (18ms vs 45ms) so router picks alpha-home-1 first
        hub.heartbeat("tenant-alpha", "alpha-home-1", 18.0, t0 + 100)?;
        hub.heartbeat("tenant-alpha", "alpha-office-2", 45.0, t0 + 100)?;
        hub.heartbeat("tenant-beta", "beta-home-1", 12.0, t0 + 100)?;

        const r1 = hub.selectRoute("tenant-alpha", "us-west", t0 + 200, false)?;
        expect(r1.decision == .EdgeNode).toBe(true);
        expect(std.mem.eql(u8, r1.node_id, "alpha-home-1")).toBe(true);

        // Encapsulate unsealed tenant-alpha credential inside a "CRLY" AEAD tunnel frame
        let req_buf: [256]u8 = undefined;
        const upstream_req = std.fmt.bufPrint(
            &req_buf,
            "{{\"auth\":\"Bearer {s}\",\"model\":\"claude-sonnet-4\",\"prompt\":\"ping\"}}",
            .{unsealed_alpha.access_token},
        ) catch unreachable;

        const nonce = makeNonce12(0x44);
        const wire_frame = encodeEncryptedFrame(alloc, key_alpha_primary, .HttpRequest, 1001, 1, nonce, upstream_req)?;
        defer alloc.free(wire_frame);
        expect_eq(wire_frame.len, FRAME_OVERHEAD + upstream_req.len);
        expect(std.mem.eql(u8, wire_frame[0..4], "CRLY")).toBe(true);
        expect(std.mem.indexOf(u8, wire_frame, "sk-ant-alpha-secret") == null).toBe(true);

        // Edge node decodes frame with its shared secret -> exact plaintext recovered
        let decoded = decodeEncryptedFrame(alloc, key_alpha_primary, wire_frame)?;
        defer decoded.deinit(alloc);
        expect(decoded.kind == .HttpRequest).toBe(true);
        expect_eq(decoded.stream_id, 1001 as u64);
        expect(std.mem.eql(u8, decoded.payload, upstream_req)).toBe(true);

        // Tenant-beta's edge key MUST fail to decrypt tenant-alpha's tunnel frame
        let wrong_edge_key = false;
        * = decodeEncryptedFrame(alloc, key_beta_primary, wire_frame) catch |e| {
            if (e == RelayError.AuthFailed) wrong_edge_key = true;
        };
        expect(wrong_edge_key).toBe(true);

        // 2c. Simulate 3 consecutive failures on primary edge -> circuit opens -> automatic failover to backup edge
        hub.recordFailure("tenant-alpha", "alpha-home-1", t0 + 300)?;

        const r2 = hub.selectRoute("tenant-alpha", "us-west", t0 + 400, false)?;
        expect(std.mem.eql(u8, r2.node_id, "alpha-home-1")).toBe(true);
        hub.recordFailure("tenant-alpha", "alpha-home-1", t0 + 500)?;

        const r3 = hub.selectRoute("tenant-alpha", "us-west", t0 + 600, false)?;
        expect(std.mem.eql(u8, r3.node_id, "alpha-home-1")).toBe(true);
        hub.recordFailure("tenant-alpha", "alpha-home-1", t0 + 700)?;

        // Primary node circuit must now be OPEN
        const primary_state = hub.getNode("tenant-alpha", "alpha-home-1").?;
        expect(primary_state.isCircuitOpen(t0 + 800)).toBe(true);

        // Next route selection automatically fails over to backup edge node alpha-office-2
        const r4 = hub.selectRoute("tenant-alpha", "us-west", t0 + 800, false)?;
        expect(r4.decision == .EdgeNode).toBe(true);
        expect(std.mem.eql(u8, r4.node_id, "alpha-office-2")).toBe(true);
        hub.recordSuccess("tenant-alpha", "alpha-office-2", 38.5, t0 + 840)?;

        // Generate additional audit trail across both tenants to verify Zstd audit compression & lossless recovery
        let round: usize = 0;
        while (round < 40) {
            const ts = t0 + 1_000 + ((round as i64) * 50);
            const ra = hub.selectRoute("tenant-alpha", "us-west", ts, false)?;
            expect(std.mem.eql(u8, ra.node_id, "alpha-office-2")).toBe(true);
            hub.recordSuccess("tenant-alpha", "alpha-office-2", 36.0, ts + 20)?;

            const rb = hub.selectRoute("tenant-beta", "eu-central", ts, false)?;
            expect(std.mem.eql(u8, rb.node_id, "beta-home-1")).toBe(true);
            hub.recordSuccess("tenant-beta", "beta-home-1", 14.0, ts + 15)?;
            round += 1;
        }

        const expected_audits = hub.auditCount();
        expect_eq(expected_audits, 84 as usize);

        const raw_audit_bytes = hub.rawAuditSize();
        const zstd_audit = hub.exportAuditZstd(alloc)?;
        defer alloc.free(zstd_audit);
        expect(zstd_audit.len > 0 && zstd_audit.len < raw_audit_bytes).toBe(true);
        std.debug.print(
            "[E2E-2] Relay Audit Zstd compression: raw={d}B -> compressed={d}B (ratio={d:.2}x)\n",
            .{ raw_audit_bytes, zstd_audit.len, (raw_audit_bytes as f64) / (zstd_audit.len as f64) },
        );

        let restored_hub = EgressRelayHub.init(alloc);
        defer restored_hub.deinit();
        const imported = restored_hub.importAuditZstd(zstd_audit)?;
        expect_eq(imported, expected_audits);
        expect_eq(restored_hub.auditCount(), expected_audits);

        const orig_0 = hub.getAuditEntry(0).?;
        const rest_0 = restored_hub.getAuditEntry(0).?;
        expect(std.mem.eql(u8, orig_0.tenant_id, rest_0.tenant_id)).toBe(true);
        expect(std.mem.eql(u8, orig_0.node_id, rest_0.node_id)).toBe(true);
        expect_eq(orig_0.timestamp_ms, rest_0.timestamp_ms);

        const orig_last = hub.getAuditEntry(expected_audits - 1).?;
        const rest_last = restored_hub.getAuditEntry(expected_audits - 1).?;
        expect(std.mem.eql(u8, orig_last.tenant_id, rest_last.tenant_id)).toBe(true);
        expect(std.mem.eql(u8, orig_last.node_id, rest_last.node_id)).toBe(true);
        expect_eq(orig_last.timestamp_ms, rest_last.timestamp_ms);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("3. E2E Multi-Tenant Heartbeat Scheduler — Cron/Interval firing, missed-window coalescing & Zstd hibernation restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Base epoch: 2025-01-15 10:00:00 UTC
        const base_sec = utcToEpoch(2025, 1, 15, 10, 0, 0);

        let sched = AgentScheduler.init(alloc);
        defer sched.deinit();

        // Register Cron + coalesced Interval + OneShot jobs for tenant-alpha & tenant-beta
        const alpha_cron_next = sched.addCronJob(
            "tenant-alpha",
            "alpha-report-15m",
            "actor:alpha:analyst",
            "*/15 * * * *",
            base_sec,
            0,
            true,
            "{\"action\":\"digest\",\"tenant\":\"tenant-alpha\"}",
        )?;
        expect_eq(alpha_cron_next, base_sec + 900);

        const alpha_hb_next = sched.addIntervalJob(
            "tenant-alpha",
            "alpha-heartbeat-60s",
            "actor:alpha:watcher",
            60,
            base_sec,
            0,
            true,
            "{\"action\":\"heartbeat\",\"tenant\":\"tenant-alpha\"}",
        )?;
        expect_eq(alpha_hb_next, base_sec + 60);

        const beta_cron_next = sched.addCronJob(
            "tenant-beta",
            "beta-sync-15m",
            "actor:beta:sync",
            "*/15 * * * *",
            base_sec,
            0,
            true,
            "{\"action\":\"sync\",\"tenant\":\"tenant-beta\"}",
        )?;
        expect_eq(beta_cron_next, base_sec + 900);

        const beta_hb_next = sched.addIntervalJob(
            "tenant-beta",
            "beta-heartbeat-120s",
            "actor:beta:watcher",
            120,
            base_sec,
            0,
            true,
            "{\"action\":\"heartbeat\",\"tenant\":\"tenant-beta\"}",
        )?;
        expect_eq(beta_hb_next, base_sec + 120);

        // Register extra multi-tenant standby jobs to measure realistic Zstd hibernation compression
        let ti: usize = 0;
        while (ti < 20) {
            let tid_buf: [32]u8 = undefined;
            const tid = std.fmt.bufPrint(&tid_buf, "tenant-standby-{d:0>2}", .{ti}) catch unreachable;
            let act_buf: [48]u8 = undefined;
            const act = std.fmt.bufPrint(&act_buf, "actor:{s}:daemon", .{tid}) catch unreachable;
            * = sched.addCronJob(
                tid,
                "daily-healthcheck",
                act,
                "0 12 * * *",
                base_sec,
                30,
                true,
                "{\"action\":\"healthcheck\",\"mode\":\"standby\",\"priority\":\"normal\"}",
            )?;
            ti += 1;
        }
        expect_eq(sched.jobCount(), 24 as usize);

        // Advance clock by 5 minutes (+300s): alpha-heartbeat-60s missed 5 intervals, beta-heartbeat-120s missed 2 intervals.
        // With coalesce_missed=true, each MUST fire exactly once (no catch-up storm).
        const t_5m = base_sec + 300;
        const due_5m = sched.pollDue(alloc, t_5m, 64)?;
        defer freeDueTriggers(alloc, due_5m);
        expect_eq(due_5m.len, 2 as usize);

        let saw_alpha_hb = false;
        let saw_beta_hb = false;
        let i: usize = 0;
        while (i < due_5m.len) {
            if (std.mem.eql(u8, due_5m[i].tenant_id, "tenant-alpha") &&
                std.mem.eql(u8, due_5m[i].job_id, "alpha-heartbeat-60s"))
            {
                saw_alpha_hb = true;
                expect(std.mem.eql(u8, due_5m[i].actor_key, "actor:alpha:watcher")).toBe(true);
            } else if (std.mem.eql(u8, due_5m[i].tenant_id, "tenant-beta") &&
                std.mem.eql(u8, due_5m[i].job_id, "beta-heartbeat-120s"))
            {
                saw_beta_hb = true;
                expect(std.mem.eql(u8, due_5m[i].actor_key, "actor:beta:watcher")).toBe(true);
            }
            i += 1;
        }
        expect(saw_alpha_hb).toBe(true);
        expect(saw_beta_hb).toBe(true);

        // Next scheduled run for alpha-heartbeat-60s must now be strictly after t_5m (coalesced forward)
        const alpha_hb_after = sched.getJob("tenant-alpha", "alpha-heartbeat-60s").?;
        expect(alpha_hb_after.next_run_sec > t_5m).toBe(true);
        expect_eq(alpha_hb_after.run_count, 1 as u64);

        // Hibernate entire scheduler state via Zstd checkpoint
        const raw_ckpt = sched.rawCheckpointSize();
        const zstd_ckpt = sched.exportCheckpoint(alloc)?;
        defer alloc.free(zstd_ckpt);
        expect(zstd_ckpt.len > 0 && zstd_ckpt.len < raw_ckpt).toBe(true);
        std.debug.print(
            "[E2E-3] Scheduler Zstd hibernation: raw={d}B -> compressed={d}B (ratio={d:.2}x)\n",
            .{ raw_ckpt, zstd_ckpt.len, (raw_ckpt as f64) / (zstd_ckpt.len as f64) },
        );

        // Wake up in a brand-new AgentScheduler instance
        let woken = AgentScheduler.init(alloc);
        defer woken.deinit();
        const restored_jobs = woken.importCheckpoint(zstd_ckpt)?;
        expect_eq(restored_jobs, 24 as usize);
        expect_eq(woken.jobCount(), 24 as usize);
        expect_eq(woken.tenantJobCount("tenant-alpha"), 2 as usize);
        expect_eq(woken.tenantJobCount("tenant-beta"), 2 as usize);

        // Advance clock to +15m (base_sec + 900): both 15m Cron jobs + both heartbeats fire cleanly
        const t_15m = base_sec + 900;
        const due_15m = woken.pollDue(alloc, t_15m, 64)?;
        defer freeDueTriggers(alloc, due_15m);
        expect_eq(due_15m.len, 4 as usize);

        let alpha_fires: usize = 0;
        let beta_fires: usize = 0;
        let j: usize = 0;
        while (j < due_15m.len) {
            if (std.mem.eql(u8, due_15m[j].tenant_id, "tenant-alpha")) alpha_fires += 1;
            if (std.mem.eql(u8, due_15m[j].tenant_id, "tenant-beta")) beta_fires += 1;
            j += 1;
        }
        expect_eq(alpha_fires, 2 as usize);
        expect_eq(beta_fires, 2 as usize);

        // Cancelling tenant-beta jobs must not disturb tenant-alpha
        expect_eq(woken.cancelTenantJobs("tenant-beta"), 2 as usize);
        expect_eq(woken.tenantJobCount("tenant-beta"), 0 as usize);
        expect_eq(woken.tenantJobCount("tenant-alpha"), 2 as usize);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("4. E2E Full-Stack 5-Package Pipeline — Token metering, budget circuit breaker & zero-leak DebugAllocator verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Spin up all 5 platform subsystems on the same DebugAllocator
        let gateway = GatewayRouter.init(alloc);
        defer gateway.deinit();

        let dlq = DeadLetterQueue.init(alloc);
        defer dlq.deinit();

        let vault = TenantTokenVault.init(alloc, "full-stack-e2e-master-secret-32b")?;
        defer vault.deinit();

        let relay = EgressRelayHub.init(alloc);
        defer relay.deinit();

        let scheduler = AgentScheduler.init(alloc);
        defer scheduler.deinit();

        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();

        // Provision 2 isolated tenants across all subsystems
        gateway.registerTenant("tenant-alpha", 10, 20, 4)?;
        gateway.registerTenant("tenant-beta", 10, 20, 4)?;

        let tok_a = OAuthTokenSet.initOwned(alloc, "sk-alpha-live-key", "rt-a", "Bearer", "all", 1_750_000_000)?;
        defer tok_a.deinit();
        let tok_b = OAuthTokenSet.initOwned(alloc, "sk-beta-live-key", "rt-b", "Bearer", "all", 1_750_000_000)?;
        defer tok_b.deinit();

        const blob_a = vault.sealToken(alloc, "tenant-alpha", "anthropic", &tok_a)?;
        defer alloc.free(blob_a);
        const blob_b = vault.sealToken(alloc, "tenant-beta", "openai", &tok_b)?;
        defer alloc.free(blob_b);

        const base_sec: i64 = utcToEpoch(2025, 2, 1, 0, 0, 0);
        const base_ms: i64 = base_sec * 1000;

        const key_a = makeSecret32(0xA1);
        const key_b = makeSecret32(0xB2);
        relay.registerNode("tenant-alpha", "edge-a1", .HomeRouter, "us-east", key_a, 8, base_ms)?;
        relay.registerNode("tenant-beta", "edge-b1", .HomeRouter, "eu-west", key_b, 8, base_ms)?;
        relay.heartbeat("tenant-alpha", "edge-a1", 20.0, base_ms + 50)?;
        relay.heartbeat("tenant-beta", "edge-b1", 15.0, base_ms + 50)?;

        // Register LLM pricing (micro-USD per 1k tokens):
        // claude-sonnet-4: $3/M in (3000/1k), $0.30/M cached (300/1k), $15/M out (15000/1k)
        // gpt-4.1:         $2/M in (2000/1k), $0.50/M cached (500/1k), $8/M out (8000/1k)
        ledger.setModelPrice(ModelPrice {
            model: "claude-sonnet-4",
            input_micro_usd_per_1k: 3_000,
            cached_input_micro_usd_per_1k: 300,
            output_micro_usd_per_1k: 15_000,
        })?;
        ledger.setModelPrice(ModelPrice {
            model: "gpt-4.1",
            input_micro_usd_per_1k: 2_000,
            cached_input_micro_usd_per_1k: 500,
            output_micro_usd_per_1k: 8_000,
        })?;

        // Monthly budgets: tenant-alpha = $1.00 (1_000_000 uUSD), tenant-beta = $5.00 (5_000_000 uUSD)
        const alpha_budget_uusd: u64 = 1 * MICRO_USD_PER_USD;
        const beta_budget_uusd: u64 = 5 * MICRO_USD_PER_USD;

        // Execute 2 turns for tenant-alpha that push it over its $1.00 budget:
        // Each turn: 100k input ($0.30) + 50k cached ($0.015) + 20k output ($0.30) = $0.615 = 615_000 uUSD
        // Turn 1 -> 615_000 uUSD (within $1.00); Turn 2 -> 1_230_000 uUSD (exceeds $1.00)
        let turn: usize = 0;
        while (turn < 2) {
            const ts_sec = base_sec + 60 + ((turn as i64) * 120);
            const ts_ms = ts_sec * 1000;

            let idem_buf: [32]u8 = undefined;
            const idem = std.fmt.bufPrint(&idem_buf, "alpha-turn-{d}", .{turn}) catch unreachable;

            // Step 1: Gateway route
            const gw_dec = gateway.routeInbound(InboundEnvelope {
                tenant_id: "tenant-alpha",
                channel: .WebChat,
                channel_user_id: "user-a",
                thread_id: "conv-alpha-1",
                message_id: idem,
                text: "analyze codebase",
                timestamp_ms: ts_ms,
                idempotency_key: idem,
            }, ts_ms)?;
            expect(gw_dec.actor_slot_id > 0).toBe(true);

            // Step 2: Unseal tenant-alpha credential
            let cred = vault.unsealToken(alloc, "tenant-alpha", "anthropic", blob_a)?;
            defer cred.deinit();
            expect(std.mem.eql(u8, cred.access_token, "sk-alpha-live-key")).toBe(true);

            // Step 3: Refresh edge heartbeat, select BYO-Edge & wrap in CRLY AEAD frame
            relay.heartbeat("tenant-alpha", "edge-a1", 20.0, ts_ms - 500)?;
            const route = relay.selectRoute("tenant-alpha", "us-east", ts_ms, false)?;
            expect(std.mem.eql(u8, route.node_id, "edge-a1")).toBe(true);
            const frame = encodeEncryptedFrame(
                alloc,
                key_a,
                .HttpRequest,
                10 + (turn as u64),
                1,
                makeNonce12((0x50 + turn) as u8),
                cred.access_token,
            )?;
            defer alloc.free(frame);
            let decoded_frame = decodeEncryptedFrame(alloc, key_a, frame)?;
            defer decoded_frame.deinit(alloc);
            expect(std.mem.eql(u8, decoded_frame.payload, "sk-alpha-live-key")).toBe(true);
            relay.recordSuccess("tenant-alpha", "edge-a1", 21.0, ts_ms + 25)?;

            // Step 4: Record token usage in UsageLedger
            * = ledger.recordUsage(
                "tenant-alpha",
                "agent-alpha-01",
                "claude-sonnet-4",
                100_000,
                50_000,
                20_000,
                ts_sec,
            )?;

            turn += 1;
        }

        // Schedule a follow-up check for tenant-alpha
        * = scheduler.addOneShotJob(
            "tenant-alpha",
            "alpha-billing-alert",
            "actor:alpha:billing",
            base_sec + 600,
            0,
            "{\"event\":\"budget_check\"}",
        )?;

        // Budget gate MUST intercept tenant-alpha with UsageLedgerError.Exceeded
        let alpha_blocked = false;
        * = ledger.checkMonthlyLimit("tenant-alpha", base_sec, alpha_budget_uusd) catch |e| {
            if (e == UsageLedgerError.Exceeded) alpha_blocked = true;
        };
        expect(alpha_blocked).toBe(true);

        // Route blocked notification into DLQ for audit/deferred delivery
        dlq.enqueue(OutboundEnvelope {
            tenant_id: "tenant-alpha",
            channel: .WebChat,
            thread_id: "conv-alpha-1",
            reply_to_id: "alpha-turn-2",
            text: "Monthly budget exceeded ($1.00 limit reached). Please upgrade or top up.",
            chunks_total: 1,
            chunk_index: 0,
        })?;
        expect_eq(dlq.countForTenant("tenant-alpha"), 1 as usize);

        // Meanwhile, tenant-beta executes a full pipeline turn completely unaffected
        const beta_ts_sec = base_sec + 360;
        const beta_ts_ms = beta_ts_sec * 1000;
        const gw_b = gateway.routeInbound(InboundEnvelope {
            tenant_id: "tenant-beta",
            channel: .Telegram,
            channel_user_id: "user-b",
            thread_id: "conv-beta-1",
            message_id: "beta-turn-0",
            text: "run daily summary",
            timestamp_ms: beta_ts_ms,
            idempotency_key: "beta-turn-0",
        }, beta_ts_ms)?;
        expect(gw_b.is_new_session).toBe(true);

        let cred_b = vault.unsealToken(alloc, "tenant-beta", "openai", blob_b)?;
        defer cred_b.deinit();
        expect(std.mem.eql(u8, cred_b.access_token, "sk-beta-live-key")).toBe(true);

        relay.heartbeat("tenant-beta", "edge-b1", 15.0, beta_ts_ms - 500)?;
        const route_b = relay.selectRoute("tenant-beta", "eu-west", beta_ts_ms, false)?;
        expect(std.mem.eql(u8, route_b.node_id, "edge-b1")).toBe(true);
        relay.recordSuccess("tenant-beta", "edge-b1", 16.0, beta_ts_ms + 20)?;

        // Beta usage: 50k in ($0.10) + 10k cached ($0.005) + 10k out ($0.08) = $0.185 = 185_000 uUSD
        * = ledger.recordUsage(
            "tenant-beta",
            "agent-beta-01",
            "gpt-4.1",
            50_000,
            10_000,
            10_000,
            beta_ts_sec,
        )?;

        const beta_remaining = ledger.checkMonthlyLimit("tenant-beta", base_sec, beta_budget_uusd)?;
        expect_eq(beta_remaining, (5_000_000 - 185_000) as u64);

        // Verify strict tenant rollup isolation
        const alpha_rollup = ledger.rollupTenant("tenant-alpha", base_sec, base_sec + 3600);
        expect_eq(alpha_rollup.total_requests, 2 as u64);
        expect_eq(alpha_rollup.total_input_tokens, 200_000 as u64);
        expect_eq(alpha_rollup.total_cached_tokens, 100_000 as u64);
        expect_eq(alpha_rollup.total_output_tokens, 40_000 as u64);
        expect_eq(alpha_rollup.total_cost_micro_usd, 1_230_000 as u64);

        const beta_rollup = ledger.rollupTenant("tenant-beta", base_sec, base_sec + 3600);
        expect_eq(beta_rollup.total_requests, 1 as u64);
        expect_eq(beta_rollup.total_cost_micro_usd, 185_000 as u64);

        // Verify Zstd snapshot & tenant-isolated CSV invoice export under DebugAllocator
        const snap = ledger.exportZstdSnapshot(alloc, 3)?;
        defer alloc.free(snap);
        expect(snap.len > 0).toBe(true);

        const beta_csv = ledger.exportTenantCsv(alloc, "tenant-beta", base_sec, base_sec + 3600)?;
        defer alloc.free(beta_csv);
        expect(std.mem.indexOf(u8, beta_csv, "tenant-beta") != null).toBe(true);
        expect(std.mem.indexOf(u8, beta_csv, "tenant-alpha") == null).toBe(true);

        // Fire the scheduled billing alert for tenant-alpha
        const fired = scheduler.pollDue(alloc, base_sec + 600, 16)?;
        defer freeDueTriggers(alloc, fired);
        expect_eq(fired.len, 1 as usize);
        expect(std.mem.eql(u8, fired[0].tenant_id, "tenant-alpha")).toBe(true);
        expect(std.mem.eql(u8, fired[0].job_id, "alpha-billing-alert")).toBe(true);
    }

    // All 5 subsystems + all temporary buffers must release cleanly with 0 bytes leaked
    expect(gpa.deinit() == .ok).toBe(true);
});
