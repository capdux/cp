// Multi-Tenant Zero-Trust Secrets Governance Full-Stack E2E Test (Batch 93a)
//
// Exercises 5 pure-CP, zero-FFI packages in a unified zero-trust security workflow
// under `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-secrets-broker — HKDF-SHA256 per-tenant DEK + ChaCha20-Poly1305 envelope vault,
//                                  dual-version zero-downtime rotation, short-lived least-privilege
//                                  HMAC-SHA256 capability tokens, O(1) tenant revocation & "SEC1" archive
//   2. @cap/agent-egress-relay   — BYO-Edge node routing & "CRLY" ChaCha20-Poly1305 AEAD tunnel framing
//   3. @cap/agent-webhook-sink   — Outbound SSRF-safe webhook fan-out, HMAC-SHA256 signing/verification
//                                  & "WHK1" Zstd archive
//   4. @cap/agent-audit-trail    — Tamper-evident SHA-256 hash chain, secret auto-redaction
//                                  & "AUD1" Zstd archive
//   5. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Short-Lived Scoped Token Unseal -> BYO-Edge "CRLY" Tunnel + Webhook Signing + Redacted Audit
//   2. Zero-Downtime Dual-Version Secret Rotation + O(1) Tenant Revocation + Cross-Tenant Isolation
//   3. "SEC1" + "WHK1" + "AUD1" Hibernation via TieredMemoryPool ("AMS1") & Zero-Plaintext Restore

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    SEC_MAGIC,
    SCOPE_SECRET_READ,
    SCOPE_SECRET_LIST,
    SCOPE_SECRET_ROTATE,
    SecretsError,
    SecretsBrokerConfig,
    IssueTokenRequest,
    SecretsBroker,
    inspectArchiveHeader as inspectSecArchiveHeader,
} from "@cap/agent-secrets-broker";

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
    WHK_MAGIC,
    RetryPolicy,
    EndpointConfig,
    WebhookSinkHub,
    signWebhookPayload,
    verifyWebhookSignature,
    inspectArchiveHeader as inspectWhkArchiveHeader,
} from "@cap/agent-webhook-sink";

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
// Short-Lived Scoped Token Unseal -> BYO-Edge "CRLY" AEAD Tunnel
// + WebhookSinkHub HMAC-SHA256 Delivery & Verify + AuditTrailHub Auto-Redaction
// ============================================================================
test("Scenario 1: Scoped Token Unseal -> BYO-Edge CRLY Tunnel + Webhook Signing + Redacted Audit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const master_key = "cap-zt-master-key-93a-prod-32bytes!!";
        const tenant = "tenant-sec";
        const llm_api_key = "sk-proj-93a111122223333444455556666";
        const whk_secret = "whsec_93a_tenant_sec_signing_v1_prod";
        const t0_ms: u64 = 1_700_500_000_000;
        const t0_i64: i64 = 1_700_500_000_000;

        let broker = SecretsBroker.init(alloc, master_key, SecretsBrokerConfig {})?;
        defer broker.deinit();

        let relay = EgressRelayHub.init(alloc);
        defer relay.deinit();

        let whk = WebhookSinkHub.init(alloc);
        defer whk.deinit();

        let aud = AuditTrailHub.init(alloc);
        defer aud.deinit();

        // 1. Store tenant-sec secrets in encrypted envelope vault
        const llm_meta = broker.putSecret(tenant, "llm_api_key", llm_api_key, t0_ms)?;
        expect_eq(llm_meta.version, 1 as u32);
        const whk_meta = broker.putSecret(tenant, "webhook_signing_secret", whk_secret, t0_ms)?;
        expect_eq(whk_meta.version, 1 as u32);

        // 2. Issue insufficient-scope token (list-only) and verify InsufficientScope interception
        let list_only_tok = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: tenant,
            subject_id: "subagent-observer",
            scope_mask: SCOPE_SECRET_LIST,
            now_ms: t0_ms,
            ttl_ms: 60_000,
        })?;
        defer list_only_tok.deinit();

        let scope_blocked = false;
        * = broker.verifyAndGetSecret(
            alloc,
            list_only_tok.token,
            tenant,
            "llm_api_key",
            t0_ms + 100,
        ) catch |e| {
            if (e == SecretsError.InsufficientScope) scope_blocked = true;
        };
        expect(scope_blocked);

        // 3. Issue least-privilege short-lived read token for subagent-worker
        let read_tok = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: tenant,
            subject_id: "subagent-worker",
            scope_mask: SCOPE_SECRET_READ,
            now_ms: t0_ms,
            ttl_ms: 60_000,
        })?;
        defer read_tok.deinit();

        let unsealed_llm = broker.verifyAndGetSecret(
            alloc,
            read_tok.token,
            tenant,
            "llm_api_key",
            t0_ms + 200,
        )?;
        defer unsealed_llm.deinit();
        expect(std.mem.eql(u8, unsealed_llm.asSlice(), llm_api_key));

        let unsealed_whk = broker.verifyAndGetSecret(
            alloc,
            read_tok.token,
            tenant,
            "webhook_signing_secret",
            t0_ms + 250,
        )?;
        defer unsealed_whk.deinit();
        expect(std.mem.eql(u8, unsealed_whk.asSlice(), whk_secret));

        // 4. Route through BYO-Edge EgressRelayHub and wrap unsealed LLM key into "CRLY" AEAD frame
        let edge_session_key: [32]u8 = undefined;
        let ki: usize = 0;
        while (ki < 32) {
            edge_session_key[ki] = ((ki * 17 + 0x5A) & 0xFF) as u8;
            ki += 1;
        }
        relay.registerNode(
            tenant,
            "edge-sec-usw-1",
            EdgeKind.DesktopDaemon,
            "us-west",
            edge_session_key,
            16,
            t0_i64,
        )?;
        relay.heartbeat(tenant, "edge-sec-usw-1", 14.5, t0_i64 + 100)?;

        const route = relay.selectRoute(tenant, "us-west", t0_i64 + 200, false)?;
        expect(route.decision == RouteDecision.EdgeNode);
        expect(std.mem.eql(u8, route.node_id, "edge-sec-usw-1"));
        expect(route.region_matched);

        let req_buf: [256]u8 = undefined;
        const req_payload = std.fmt.bufPrint(
            &req_buf,
            "POST /v1/responses HTTP/1.1\r\nAuthorization: Bearer {s}\r\nX-Tenant: {s}\r\n\r\n",
            .{ unsealed_llm.asSlice(), tenant },
        ) catch unreachable;

        let nonce: [12]u8 = undefined;
        let ni: usize = 0;
        while (ni < 12) {
            nonce[ni] = (ni + 1) as u8;
            ni += 1;
        }
        const crly_frame = encodeEncryptedFrame(
            alloc,
            edge_session_key,
            RelayFrameKind.HttpRequest,
            9301,
            1,
            nonce,
            req_payload,
        )?;
        defer alloc.free(crly_frame);

        // Verify "CRLY" magic and zero plaintext leakage in AEAD ciphertext
        expect_eq(std.mem.readInt(u32, crly_frame[0..4], .big), FRAME_MAGIC);
        expect(!containsSubstr(crly_frame, llm_api_key));

        let decoded_frame = decodeEncryptedFrame(alloc, edge_session_key, crly_frame)?;
        defer decoded_frame.deinit(alloc);
        expect_eq(decoded_frame.stream_id, 9301 as u64);
        expect_eq(decoded_frame.seq, 1 as u32);
        expect(std.mem.eql(u8, decoded_frame.payload, req_payload));
        relay.recordSuccess(tenant, "edge-sec-usw-1", 12.0, t0_i64 + 300)?;

        // 5. Register WebhookSinkHub endpoint with unsealed signing secret, deliver & verify HMAC-SHA256
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "sec-webhook-primary",
            tenant_id: tenant,
            url: "https://hooks.sec-partner.example/v1/zero-trust",
            secret: unsealed_whk.asSlice(),
            event_filters: &.{"egress.*"},
        })?;

        const whk_payload = "{\"event\":\"egress.completed\",\"node\":\"edge-sec-usw-1\",\"status\":200}";
        const fanned = whk.enqueueEvent(tenant, "egress.completed", whk_payload, t0_ms + 300)?;
        expect_eq(fanned, 1 as usize);

        let batch = whk.claimDueDeliveries(alloc, t0_ms + 300, 8)?;
        defer batch.deinit();
        expect_eq(batch.len(), 1 as usize);

        const deliv = &batch.items.items[0];
        verifyWebhookSignature(
            unsealed_whk.asSlice(),
            deliv.payload,
            deliv.signature_header,
            (t0_ms + 300) / 1000,
            300,
        )?;
        whk.recordDeliverySuccess(deliv.delivery_id, t0_ms + 350)?;

        // 6. Write audit events containing raw sensitive fragments -> verify auto-redaction & SHA-256 chain
        let sum_buf: [256]u8 = undefined;
        const sensitive_summary = std.fmt.bufPrint(
            &sum_buf,
            "subagent-worker unsealed key {s} and delivered signed webhook via edge-sec-usw-1",
            .{ unsealed_llm.asSlice() },
        ) catch unreachable;

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 100,
            category: AuditCategory.AuthEvent,
            actor_id: "subagent-observer",
            action: "secrets.denied.insufficient_scope",
            summary: "Denied unseal for list-only token on llm_api_key",
        })?;
        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 350,
            category: AuditCategory.EgressRelay,
            actor_id: "subagent-worker",
            action: "secrets.unseal_and_dispatch",
            summary: sensitive_summary,
        })?;

        const ev1 = aud.getEvent(tenant, 1)?;
        expect(containsSubstr(ev1.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev1.summary, llm_api_key));

        const chain_ver = aud.verifyTenantChain(tenant)?;
        expect(chain_ver.ok);
        expect_eq(chain_ver.verified_events, 2 as usize);

        const aud_stats = aud.tenantStats(tenant)?;
        expect_eq(aud_stats.total_redacted, 1 as u64);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Zero-Downtime Dual-Version Secret Rotation (5s Grace Window)
// + Expired Version Pruning + O(1) Tenant-Wide Token Revocation + Cross-Tenant Isolation
// ============================================================================
test("Scenario 2: Zero-Downtime Dual-Version Rotation + O(1) Tenant Revocation + Cross-Tenant Isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const master_key = "cap-zt-master-key-93a-prod-32bytes!!";
        const tenant = "tenant-sec";
        const other_tenant = "tenant-other";
        const secret_v1 = "whsec_93a_rotation_v1_primary_key";
        const secret_v2 = "whsec_93a_rotation_v2_next_gen_key";
        const other_secret = "sk-proj-other-tenant-isolated-99999";

        const t0_ms: u64 = 1_700_600_000_000;
        const grace_ms: u64 = 5_000; // 5s zero-downtime grace window

        let broker = SecretsBroker.init(alloc, master_key, SecretsBrokerConfig {})?;
        defer broker.deinit();

        // 1. Seed secrets for tenant-sec and tenant-other
        * = broker.putSecret(tenant, "webhook_signing_secret", secret_v1, t0_ms)?;
        * = broker.putSecret(other_tenant, "other_api_key", other_secret, t0_ms)?;

        // Issue two active tokens for tenant-sec and one for tenant-other
        let tok_sec_a = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: tenant,
            subject_id: "worker-alpha",
            scope_mask: SCOPE_SECRET_READ | SCOPE_SECRET_ROTATE,
            now_ms: t0_ms,
            ttl_ms: 120_000,
        })?;
        defer tok_sec_a.deinit();

        let tok_sec_b = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: tenant,
            subject_id: "worker-beta",
            scope_mask: SCOPE_SECRET_READ,
            now_ms: t0_ms,
            ttl_ms: 120_000,
        })?;
        defer tok_sec_b.deinit();

        let tok_other = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: other_tenant,
            subject_id: "other-worker",
            scope_mask: SCOPE_SECRET_READ,
            now_ms: t0_ms,
            ttl_ms: 120_000,
        })?;
        defer tok_other.deinit();

        // 2. Rotate tenant-sec webhook_signing_secret with 5s grace window
        const t_rot = t0_ms + 1_000;
        const rot = broker.rotateSecret(
            tenant,
            "webhook_signing_secret",
            secret_v2,
            t_rot,
            grace_ms,
        )?;
        expect_eq(rot.previous_version, 1 as u32);
        expect_eq(rot.new_version, 2 as u32);
        expect_eq(rot.previous_retire_at_ms, t_rot + grace_ms);
        expect_eq(rot.active_versions, 2 as usize);

        // 3. Within grace window (t_rot + 2.5s): both v1 and v2 are readable and verify webhooks
        const t_grace = t_rot + 2_500;
        let dec_v1 = broker.getSecretVersion(alloc, tenant, "webhook_signing_secret", 1, t_grace)?;
        defer dec_v1.deinit();
        expect(std.mem.eql(u8, dec_v1.asSlice(), secret_v1));

        let dec_v2 = broker.getSecret(alloc, tenant, "webhook_signing_secret", t_grace)?;
        defer dec_v2.deinit();
        expect_eq(dec_v2.version, 2 as u32);
        expect(std.mem.eql(u8, dec_v2.asSlice(), secret_v2));

        const payload = "{\"event\":\"rotation.check\",\"ok\":true}";
        const ts_sec = t_grace / 1000;

        const sig_v1 = signWebhookPayload(alloc, dec_v1.asSlice(), ts_sec, payload)?;
        defer alloc.free(sig_v1);
        verifyWebhookSignature(dec_v1.asSlice(), payload, sig_v1, ts_sec, 300)?;

        const sig_v2 = signWebhookPayload(alloc, dec_v2.asSlice(), ts_sec, payload)?;
        defer alloc.free(sig_v2);
        verifyWebhookSignature(dec_v2.asSlice(), payload, sig_v2, ts_sec, 300)?;

        // 4. Advance clock past grace window (t_rot + 6s): v1 returns SecretVersionExpired, v2 stays valid
        const t_expired = t_rot + grace_ms + 1_000;
        let v1_expired = false;
        * = broker.getSecretVersion(alloc, tenant, "webhook_signing_secret", 1, t_expired) catch |e| {
            if (e == SecretsError.SecretVersionExpired) v1_expired = true;
        };
        expect(v1_expired);

        let dec_v2_after = broker.getSecret(alloc, tenant, "webhook_signing_secret", t_expired)?;
        defer dec_v2_after.deinit();
        expect(std.mem.eql(u8, dec_v2_after.asSlice(), secret_v2));

        // Prune expired versions and verify zeroization report + metadata
        const prune_rep = broker.pruneExpiredVersions(tenant, t_expired);
        expect_eq(prune_rep.expired_versions_pruned, 1 as usize);
        expect(prune_rep.bytes_zeroed >= secret_v1.len);

        const meta_after = broker.getSecretMetadata(tenant, "webhook_signing_secret", t_expired)?;
        expect_eq(meta_after.current_version, 2 as u32);
        expect_eq(meta_after.total_versions, 1 as usize);
        expect_eq(meta_after.active_versions, 1 as usize);
        expect_eq(meta_after.expired_versions, 0 as usize);

        // 5. O(1) tenant-wide emergency revocation of all tenant-sec tokens
        const new_epoch = broker.revokeTenantTokens(tenant)?;
        expect_eq(new_epoch, 2 as u64);

        let tok_a_revoked = false;
        * = broker.verifyAndGetSecret(
            alloc,
            tok_sec_a.token,
            tenant,
            "webhook_signing_secret",
            t_expired + 100,
        ) catch |e| {
            if (e == SecretsError.TokenRevoked) tok_a_revoked = true;
        };
        expect(tok_a_revoked);

        let tok_b_revoked = false;
        * = broker.verifyAndGetSecret(
            alloc,
            tok_sec_b.token,
            tenant,
            "webhook_signing_secret",
            t_expired + 100,
        ) catch |e| {
            if (e == SecretsError.TokenRevoked) tok_b_revoked = true;
        };
        expect(tok_b_revoked);

        // 6. Cross-tenant isolation: tenant-other token & secret remain 100% unaffected,
        //    and cross-tenant token usage is rejected with TenantMismatch
        let other_dec = broker.verifyAndGetSecret(
            alloc,
            tok_other.token,
            other_tenant,
            "other_api_key",
            t_expired + 100,
        )?;
        defer other_dec.deinit();
        expect(std.mem.eql(u8, other_dec.asSlice(), other_secret));

        let cross_tenant_rejected = false;
        * = broker.verifyAndGetSecret(
            alloc,
            tok_other.token,
            tenant,
            "webhook_signing_secret",
            t_expired + 100,
        ) catch |e| {
            if (e == SecretsError.TenantMismatch) cross_tenant_rejected = true;
        };
        expect(cross_tenant_rejected);

        const other_stats = broker.tenantStats(other_tenant);
        expect_eq(other_stats.token_epoch, 1 as u64);
        expect_eq(other_stats.secret_count, 1 as usize);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// "SEC1" + "WHK1" + "AUD1" Hibernation via TieredMemoryPool ("AMS1")
// & Zero-Plaintext Verification + Cross-Instance Lossless Wake-Up
// ============================================================================
test("Scenario 3: SEC1 + WHK1 + AUD1 TieredMemoryPool Hibernation & Zero-Plaintext Cross-Instance Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const master_key = "cap-zt-master-key-93a-prod-32bytes!!";
        const wrong_master_key = "wrong-master-key-93a-must-fail-dec!!";
        const tenant = "tenant-sec";
        const other_tenant = "tenant-other";

        const raw_llm_key = "sk-proj-93a-hibernated-llm-secret-0001";
        const raw_whk_key = "whsec_93a_hibernated_webhook_secret_v2";
        const raw_db_key = "pgpass_93a_hibernated_vault_dsn_987654";

        const t0_ms: u64 = 1_700_700_000_000;
        const t0_i64: i64 = 1_700_700_000_000;

        let cold_frames: ColdFrameBatch = undefined;
        let active_tok_str: []u8 = undefined;
        let revoked_tok_str: []u8 = undefined;
        let pre_aud_head: [32]u8 = undefined;
        let pre_aud_events: usize = 0;
        let pre_aud_redacted: u64 = 0;

        let sec_raw_bytes: usize = 0;
        let sec_frame_bytes: usize = 0;
        let sec_ratio_bps: u32 = 0;
        let whk_raw_bytes: usize = 0;
        let whk_frame_bytes: usize = 0;
        let whk_ratio_bps: u32 = 0;
        let aud_raw_bytes: usize = 0;
        let aud_frame_bytes: usize = 0;
        let aud_ratio: f64 = 0.0;
        let ams_raw_bytes: usize = 0;
        let ams_frame_bytes: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Populate Instance A, export SEC1/WHK1/AUD1, verify zero plaintext,
        //          hibernate via TieredMemoryPool (Hot -> Warm -> Cold "AMS1")
        // --------------------------------------------------------------------
        {
            // 1. SecretsBroker vault with multiple secrets, dual-version rotation & individual revocation
            let broker_a = SecretsBroker.init(alloc, master_key, SecretsBrokerConfig {})?;
            defer broker_a.deinit();

            * = broker_a.putSecret(tenant, "llm_api_key", raw_llm_key, t0_ms)?;
            * = broker_a.putSecret(tenant, "webhook_signing_secret", "whsec_93a_old_v1_secret", t0_ms)?;
            * = broker_a.rotateSecret(tenant, "webhook_signing_secret", raw_whk_key, t0_ms + 500, 60_000)?;
            * = broker_a.putSecret(tenant, "db_dsn_secret", raw_db_key, t0_ms + 600)?;

            let tok_active = broker_a.issueScopedToken(alloc, IssueTokenRequest {
                tenant_id: tenant,
                subject_id: "agent-resumed",
                scope_mask: SCOPE_SECRET_READ,
                now_ms: t0_ms + 1_000,
                ttl_ms: 300_000,
            })?;
            defer tok_active.deinit();

            let tok_revoked = broker_a.issueScopedToken(alloc, IssueTokenRequest {
                tenant_id: tenant,
                subject_id: "agent-compromised",
                scope_mask: SCOPE_SECRET_READ,
                now_ms: t0_ms + 1_000,
                ttl_ms: 300_000,
            })?;
            defer tok_revoked.deinit();

            broker_a.revokeToken(tenant, tok_revoked.token_id, t0_ms + 1_200)?;

            // Copy tokens out for Phase B cross-instance verification
            active_tok_str = alloc.alloc(u8, tok_active.token.len)?;
            @memcpy(active_tok_str, tok_active.token);
            revoked_tok_str = alloc.alloc(u8, tok_revoked.token.len)?;
            @memcpy(revoked_tok_str, tok_revoked.token);

            // 2. WebhookSinkHub with 2 endpoints + dead-lettered events ready for post-wakeup replay
            let whk_a = WebhookSinkHub.init(alloc);
            defer whk_a.deinit();

            const fast_dl_policy = RetryPolicy {
                max_attempts: 1,
                base_delay_ms: 100,
                max_delay_ms: 1_000,
                jitter_bps: 0,
            };
            whk_a.registerEndpoint(EndpointConfig {
                endpoint_id: "sec-primary",
                tenant_id: tenant,
                url: "https://hooks.sec-partner.example/v1/primary",
                secret: raw_whk_key,
                event_filters: &.{"secret.*"},
                retry_policy: fast_dl_policy,
            })?;
            whk_a.registerEndpoint(EndpointConfig {
                endpoint_id: "sec-siem",
                tenant_id: tenant,
                url: "https://siem.sec-partner.example/v1/ingest",
                secret: raw_whk_key,
                event_filters: &.{"*"},
                retry_policy: fast_dl_policy,
            })?;

            let wi: usize = 0;
            while (wi < 4) {
                let pbuf: [160]u8 = undefined;
                const pl = std.fmt.bufPrint(
                    &pbuf,
                    "{{\"event\":\"secret.rotated\",\"tenant\":\"tenant-sec\",\"seq\":{d},\"version\":2}}",
                    .{wi},
                ) catch unreachable;
                * = whk_a.enqueueEvent(tenant, "secret.rotated", pl, t0_ms + 2_000 + (wi as u64) * 100)?;
                wi += 1;
            }
            let pre_batch = whk_a.claimDueDeliveries(alloc, t0_ms + 3_000, 16)?;
            defer pre_batch.deinit();
            expect_eq(pre_batch.len(), 8 as usize);
            let pbi: usize = 0;
            while (pbi < pre_batch.len()) {
                * = whk_a.recordDeliveryFailure(
                    pre_batch.items.items[pbi].delivery_id,
                    503,
                    "downstream_hibernating",
                    t0_ms + 3_100,
                )?;
                pbi += 1;
            }
            expect_eq(whk_a.deadLetterCount(tenant), 8 as usize);

            // 3. AuditTrailHub with 12 chained events (auto-redacting embedded raw_llm_key)
            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            let ai: usize = 0;
            while (ai < 12) {
                let sbuf: [192]u8 = undefined;
                const summary = if (ai % 3 == 0)
                    (std.fmt.bufPrint(
                        &sbuf,
                        "Zero-trust audit #{d}: unsealed {s} for tenant-sec egress dispatch",
                        .{ ai, raw_llm_key },
                    ) catch unreachable)
                else
                    (std.fmt.bufPrint(
                        &sbuf,
                        "Zero-trust audit #{d}: verified token epoch and webhook HMAC signature for tenant-sec",
                        .{ai},
                    ) catch unreachable);

                * = aud_a.recordEvent(tenant, AuditEventInput {
                    ts_ms: t0_i64 + (ai as i64) * 1_000,
                    category: AuditCategory.VaultAccess,
                    actor_id: "secrets-broker",
                    action: if (ai % 3 == 0) "secrets.unseal" else "secrets.verify",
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

            // 4. Export SEC1, WHK1, AUD1 archives & assert ZERO plaintext leakage in SEC1
            const sec_archive = broker_a.exportTenantArchive(alloc, tenant)?;
            defer alloc.free(sec_archive);
            const whk_archive = whk_a.exportTenantArchive(tenant, alloc)?;
            defer alloc.free(whk_archive);
            let aud_archive: AuditArchive = aud_a.exportArchive(alloc, tenant)?;
            defer aud_archive.deinit(alloc);

            expect(std.mem.eql(u8, sec_archive[0..4], SEC_MAGIC));
            expect(std.mem.eql(u8, whk_archive[0..4], WHK_MAGIC));
            expect(std.mem.eql(u8, aud_archive.bytes[0..4], AUD_MAGIC));

            // Zero-plaintext invariant on SEC1 archive bytes
            expect(!containsSubstr(sec_archive, raw_llm_key));
            expect(!containsSubstr(sec_archive, raw_whk_key));
            expect(!containsSubstr(sec_archive, raw_db_key));
            expect(!containsSubstr(sec_archive, "whsec_93a_old_v1_secret"));

            const sec_hdr = inspectSecArchiveHeader(sec_archive)?;
            const whk_hdr = inspectWhkArchiveHeader(whk_archive)?;
            const aud_hdr = inspectAudArchiveHeader(aud_archive.bytes)?;

            sec_raw_bytes = sec_hdr.raw_size as usize;
            sec_frame_bytes = sec_archive.len;
            sec_ratio_bps = sec_hdr.compressionRatioBps();
            whk_raw_bytes = whk_hdr.raw_size as usize;
            whk_frame_bytes = whk_archive.len;
            whk_ratio_bps = whk_hdr.compressionRatioBps();
            aud_raw_bytes = aud_hdr.raw_size as usize;
            aud_frame_bytes = aud_archive.bytes.len;
            aud_ratio = aud_archive.compression_ratio;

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

            const t_put: i64 = 900_000;
            * = pool_a.put(tenant, "sec_archive", sec_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant, "whk_archive", whk_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant, "aud_archive", aud_archive.bytes, t_put, EntryPriority.High)?;

            expect(pool_a.peekTier(tenant, "sec_archive").? == MemoryTier.Hot);
            expect(pool_a.peekTier(tenant, "whk_archive").? == MemoryTier.Hot);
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
        defer alloc.free(active_tok_str);
        defer alloc.free(revoked_tok_str);
        defer cold_frames.deinit(alloc);

        // Verify every exported "AMS1" cold frame header & ZERO plaintext leakage
        expect_eq(cold_frames.len(), 3 as usize);
        let fi: usize = 0;
        while (fi < cold_frames.len()) {
            const fb = cold_frames.frames.items[fi].frame_bytes;
            expect(std.mem.eql(u8, fb[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(fb)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant));
            expect(!containsSubstr(fb, raw_llm_key));
            expect(!containsSubstr(fb, raw_whk_key));
            expect(!containsSubstr(fb, raw_db_key));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B hydrates AMS1 cold frames,
        //          restores SEC1/WHK1/AUD1, and verifies 100% cryptographic parity
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant AMS1 hydration must be rejected
            let cross_ams_rejected = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                other_tenant,
                cold_frames.frames.items[0].frame_bytes,
                1_000_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_ams_rejected = true;
            };
            expect(cross_ams_rejected);

            // Hydrate all 3 frames for tenant-sec
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant,
                    cold_frames.frames.items[hi].frame_bytes,
                    1_000_000 + (hi as i64) * 10,
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let sec_get = pool_b.get(alloc, tenant, "sec_archive", 1_000_100)?;
            defer sec_get.deinit(alloc);
            let whk_get = pool_b.get(alloc, tenant, "whk_archive", 1_000_110)?;
            defer whk_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant, "aud_archive", 1_000_120)?;
            defer aud_get.deinit(alloc);

            // 1. Restore SEC1 into brand-new SecretsBroker (same master key)
            let broker_b = SecretsBroker.init(alloc, master_key, SecretsBrokerConfig {})?;
            defer broker_b.deinit();

            const sec_rep = broker_b.importTenantArchive(sec_get.payload)?;
            expect_eq(sec_rep.secrets_restored, 3 as usize);
            expect_eq(sec_rep.versions_restored, 4 as usize);
            expect_eq(sec_rep.revoked_tokens_restored, 1 as usize);

            // Active token seamlessly unseals restored secrets
            const t_wake = t0_ms + 5_000;
            let wake_llm = broker_b.verifyAndGetSecret(
                alloc,
                active_tok_str,
                tenant,
                "llm_api_key",
                t_wake,
            )?;
            defer wake_llm.deinit();
            expect(std.mem.eql(u8, wake_llm.asSlice(), raw_llm_key));

            let wake_whk = broker_b.verifyAndGetSecret(
                alloc,
                active_tok_str,
                tenant,
                "webhook_signing_secret",
                t_wake,
            )?;
            defer wake_whk.deinit();
            expect_eq(wake_whk.version, 2 as u32);
            expect(std.mem.eql(u8, wake_whk.asSlice(), raw_whk_key));

            // Previously revoked token remains rejected after cross-instance wake-up
            let revoked_persisted = false;
            * = broker_b.verifyAndGetSecret(
                alloc,
                revoked_tok_str,
                tenant,
                "llm_api_key",
                t_wake,
            ) catch |e| {
                if (e == SecretsError.TokenRevoked) revoked_persisted = true;
            };
            expect(revoked_persisted);

            // Wrong master key broker cannot decrypt restored ciphertext
            let broker_wrong = SecretsBroker.init(alloc, wrong_master_key, SecretsBrokerConfig {})?;
            defer broker_wrong.deinit();
            * = broker_wrong.importTenantArchive(sec_get.payload)?;
            let wrong_key_failed = false;
            * = broker_wrong.getSecret(alloc, tenant, "llm_api_key", t_wake) catch |e| {
                if (e == SecretsError.DecryptionFailed) wrong_key_failed = true;
            };
            expect(wrong_key_failed);

            // 2. Restore WHK1, replay dead letters & verify signatures with woken webhook secret
            let whk_b = WebhookSinkHub.init(alloc);
            defer whk_b.deinit();

            const whk_rep = whk_b.importTenantArchive(whk_get.payload)?;
            expect_eq(whk_rep.endpoints_restored, 2 as usize);
            expect_eq(whk_rep.dead_letters_restored, 8 as usize);

            const replayed = whk_b.replayDeadLetters(tenant, t_wake, 0)?;
            expect_eq(replayed, 8 as usize);

            let whk_batch = whk_b.claimDueDeliveries(alloc, t_wake, 16)?;
            defer whk_batch.deinit();
            expect_eq(whk_batch.len(), 8 as usize);

            let di: usize = 0;
            while (di < whk_batch.len()) {
                const item = &whk_batch.items.items[di];
                verifyWebhookSignature(
                    wake_whk.asSlice(),
                    item.payload,
                    item.signature_header,
                    t_wake / 1000,
                    300,
                )?;
                whk_b.recordDeliverySuccess(item.delivery_id, t_wake + 50)?;
                di += 1;
            }

            // 3. Restore AUD1 & verify 100% SHA-256 chain head hash parity + auto-redaction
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
            expect(!containsSubstr(ev0_b.summary, raw_llm_key));

            std.debug.print(
                "[Batch 93a S3] SEC1: raw={d}B -> frame={d}B (ratio={d} bps) | WHK1: raw={d}B -> frame={d}B (ratio={d} bps) | AUD1: raw={d}B -> frame={d}B (ratio={d:.2}x) | AMS1: raw={d}B -> frame={d}B\n",
                .{
                    sec_raw_bytes,
                    sec_frame_bytes,
                    sec_ratio_bps,
                    whk_raw_bytes,
                    whk_frame_bytes,
                    whk_ratio_bps,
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
