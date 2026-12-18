// Multi-Tenant AI Agent Artifact Pipeline Full-Stack Zero-Leak E2E Test (Batch 115a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified artifact production, delivery,
// governance & cold-archive pipeline under a single `std.heap.DebugAllocator(.{})`
// with strict 0-bytes-leaked verification:
//   1. @cap/agent-artifact-vault — SHA-256 CAS cross-object dedup, Auto RFC 8878 Zstd
//                                  compression, out-of-order multipart upload, byte-range
//                                  reads, HMAC-SHA256 pre-signed access tokens, WORM
//                                  immutability, hard tenant quotas, TTL sweep & Blob GC,
//                                  and "AVT1" dual FNV-1a64 Zstd cold archive
//   2. @cap/code-workspace       — TenantPathJail workspace, atomic SEARCH/REPLACE patching
//                                  & "CWK1" Zstd checkpoint snapshot
//   3. @cap/agent-channel-router — Multi-tenant Telegram & Slack channel registration,
//                                  chunked outbound delivery & ACK lifecycle
//   4. @cap/agent-secrets-broker — HKDF-SHA256 per-tenant DEK + ChaCha20-Poly1305 envelope
//                                  vault, least-privilege scoped tokens & secret rotation
//   5. @cap/agent-billing-ledger — 64-bit micro-USD double-entry ledger, per-call/per-KB
//                                  artifact & tool metering & "BLG1" Zstd archive
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 hash chain, secret auto-redaction
//                                  & "AUD1" Zstd archive
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold
//                                  hydration with single-bit tamper detection
//
// Scenarios:
//   1. CapCode Patch Artifact + CapSurf Multipart Report -> SHA-256 CAS Dedup & Auto Zstd ->
//      SecretsBroker Derived Signing Secret -> Pre-Signed Token + Telegram/Slack Chunked Push ->
//      getArtifactWithToken + readRange Byte-Range Verify + BillingLedgerHub Metering
//   2. Security & Lifecycle Governance: TenantQuotaExceeded + ArtifactImmutable WORM ->
//      InvalidTokenSignature / TokenExpired / TokenTenantMismatch -> rotateSigningSecret
//      Invalidates Legacy Tokens -> sweepExpired & gcUnreferencedBlobs -> AuditTrailHub Chain
//   3. Multi-Tenant "AVT1" + "CWK1" + "BLG1" + "AUD1" Zstd Archives via TieredMemoryPool
//      ("AMS1") -> Cross-Tenant Isolation & Single-Bit ChecksumMismatch Detection ->
//      Lossless Cold Restore to Brand-New Instances (0 bytes leaked)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    AVT_MAGIC,
    AVT_HEADER_SIZE,
    ArtifactVaultError,
    StorageEncoding,
    CompressionMode,
    AccessPermission,
    VaultConfig,
    TenantQuotaInput,
    PutArtifactInput,
    BeginMultipartInput,
    UploadPartInput,
    CompleteMultipartInput,
    SignTokenInput,
    VerifyTokenInput,
    ArtifactVault,
    computeSha256Hex,
    inspectArchiveHeader as inspectAvtArchiveHeader,
} from "@cap/agent-artifact-vault";

import {
    SNAPSHOT_MAGIC,
    TenantQuota,
    SnapshotArtifact,
    CodeWorkspaceHub,
} from "@cap/code-workspace";

import {
    ChannelKind,
    DmPolicy,
    ChannelEndpointConfig,
    OutboundMessageInput,
    ChannelRouterHub,
} from "@cap/agent-channel-router";

import {
    SCOPE_SECRET_READ,
    SecretsBrokerConfig,
    IssueTokenRequest,
    SecretsBroker,
} from "@cap/agent-secrets-broker";

import {
    BLG_MAGIC,
    MICRO_USD_PER_USD,
    BPS_BASE,
    ToolPriceInput,
    TokenUsageInput,
    TenantAccountConfig,
    BillingLedgerHub,
    inspectArchiveHeader as inspectBlgArchiveHeader,
} from "@cap/agent-billing-ledger";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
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
// CapCode Patch Artifact + CapSurf Multipart Report -> SHA-256 CAS Dedup &
// Auto Zstd -> SecretsBroker Derived Signing Key -> Pre-Signed Token +
// Telegram/Slack Chunked Push -> getArtifactWithToken + readRange + Billing
// ============================================================================
test("Scenario 1: CapCode Patch & CapSurf Multipart -> CAS Dedup/Zstd -> SecretsBroker Token -> IM Push -> Range & Billing", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-acme";
        const t0_i64: i64 = 1_790_000_000_000;
        const t0_u64: u64 = 1_790_000_000_000;

        // 1. Derive artifact signing secret from SecretsBroker envelope vault
        let broker = SecretsBroker.init(
            alloc,
            "cap-master-key-batch115a-prod-32bytes!",
            SecretsBrokerConfig {},
        )?;
        defer broker.deinit();

        const raw_signing_key = "avt_hmac_prod_v1_99887766554433221100aabbccddeeff";
        const sec_meta = broker.putSecret(tenant, "artifact_signing_key", raw_signing_key, t0_u64)?;
        expect_eq(sec_meta.version, 1 as u32);

        let read_tok = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: tenant,
            subject_id: "agent-artifact-publisher",
            scope_mask: SCOPE_SECRET_READ,
            now_ms: t0_u64,
            ttl_ms: 120_000,
        })?;
        defer read_tok.deinit();

        let unsealed_key = broker.verifyAndGetSecret(
            alloc,
            read_tok.token,
            tenant,
            "artifact_signing_key",
            t0_u64 + 50,
        )?;
        defer unsealed_key.deinit();
        expect(std.mem.eql(u8, unsealed_key.asSlice(), raw_signing_key));

        // 2. Initialize ArtifactVault with broker-derived signing key
        let vault = ArtifactVault.initWithConfig(alloc, VaultConfig {
            signing_secret: unsealed_key.asSlice(),
            compression_min_bytes: 128,
            compression_min_savings_bytes: 16,
            zstd_level: 3,
        })?;
        defer vault.deinit();

        // 3. CapCode produces a patched source file in CodeWorkspaceHub
        let workspace = CodeWorkspaceHub.initWithQuota(alloc, TenantQuota {
            max_files: 64,
            max_total_bytes: 256 * 1024,
            max_file_bytes: 64 * 1024,
            zstd_level: 3,
        });
        defer workspace.deinit();

        * = workspace.writeFile(
            tenant,
            "src/agent/router.cp",
            "pub const ROUTER_VERSION: []const u8 = \"1.0.0\";\n" ++
            "pub const MAX_RETRIES: u32 = 3;\n" ++
            "pub const ENABLE_CAS_CACHE: bool = false;\n" ++
            "// CapCode generated routing pipeline module with deterministic retry backoff.\n" ++
            "// CapCode generated routing pipeline module with deterministic retry backoff.\n" ++
            "// CapCode generated routing pipeline module with deterministic retry backoff.\n" ++
            "// CapCode generated routing pipeline module with deterministic retry backoff.\n",
            t0_i64,
        )?;
        const patch_rev = workspace.applySearchReplace(
            tenant,
            "src/agent/router.cp",
            "pub const ENABLE_CAS_CACHE: bool = false;",
            "pub const ENABLE_CAS_CACHE: bool = true;",
            true,
            t0_i64 + 100,
        )?;
        expect(patch_rev >= 2);
        const patched_src = workspace.readFile(tenant, "src/agent/router.cp")?;
        expect(containsSubstr(patched_src, "ENABLE_CAS_CACHE: bool = true;"));

        // 4. Persist CapCode patch artifact into ArtifactVault -> Auto Zstd compression
        const patch_tags: [2][]const u8 = ["capcode", "patch"];
        let patch_meta = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: tenant,
            artifact_id: "art-patch-001",
            filename: "router.cp.patch",
            content_type: "text/x-cp-patch",
            payload: patched_src,
            tags: &patch_tags,
            metadata_json: "{\"source\":\"capcode\",\"rev\":2}",
            ttl_ms: 3_600_000,
            immutable: false,
            compression_mode: CompressionMode.Auto,
            now_ms: t0_i64 + 150,
        })?;
        defer patch_meta.deinit();

        expect(!patch_meta.deduplicated);
        expect_eq(patch_meta.blob_ref_count, 1 as u32);
        expect(patch_meta.encoding == StorageEncoding.Zstd);
        expect(patch_meta.stored_size < patch_meta.raw_size);
        const expected_patch_sha = computeSha256Hex(patched_src);
        expect(std.mem.eql(u8, &patch_meta.sha256_hex, &expected_patch_sha));

        // Re-upload identical patch under a mirror artifact ID -> SHA-256 CAS dedup hit
        let mirror_meta = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: tenant,
            artifact_id: "art-patch-001-mirror",
            filename: "router.cp.patch",
            content_type: "text/x-cp-patch",
            payload: patched_src,
            tags: &patch_tags,
            compression_mode: CompressionMode.Auto,
            now_ms: t0_i64 + 160,
        })?;
        defer mirror_meta.deinit();

        expect(mirror_meta.deduplicated);
        expect_eq(mirror_meta.blob_ref_count, 2 as u32);
        expect(std.mem.eql(u8, &mirror_meta.sha256_hex, &patch_meta.sha256_hex));

        // 5. CapSurf streams a multi-part HTML/Markdown research report out-of-order
        const report_tags: [2][]const u8 = ["capsurf", "report"];
        const upload_id = vault.beginMultipart(alloc, BeginMultipartInput {
            tenant_id: tenant,
            artifact_id: "art-report-001",
            filename: "capsurf_market_report.md",
            content_type: "text/markdown",
            tags: &report_tags,
            metadata_json: "{\"source\":\"capsurf\",\"pages\":3}",
            ttl_ms: 7_200_000,
            immutable: true,
            compression_mode: CompressionMode.Auto,
            now_ms: t0_i64 + 200,
        })?;
        defer alloc.free(upload_id);

        const part1 =
            "# CapSurf Market Intelligence Report\n" ++
            "Section 1: Multi-tenant AI agent infrastructure adoption accelerated across Q4.\n" ++
            "Section 1: Multi-tenant AI agent infrastructure adoption accelerated across Q4.\n";
        const part2 =
            "Section 2: Zero-FFI content-addressed artifact vaults reduced egress by 84%.\n" ++
            "Section 2: Zero-FFI content-addressed artifact vaults reduced egress by 84%.\n";
        const part3 =
            "Section 3: Pre-signed HMAC-SHA256 links ensure deterministic access governance.\n" ++
            "END_OF_CAPSURF_REPORT\n";

        // Upload out-of-order: part 3, part 1, part 2
        const r3 = vault.uploadPart(UploadPartInput {
            tenant_id: tenant,
            upload_id: upload_id,
            part_number: 3,
            data: part3,
            now_ms: t0_i64 + 210,
        })?;
        expect_eq(r3.part_number, 3 as u32);
        expect_eq(r3.total_parts, 1 as usize);

        const r1 = vault.uploadPart(UploadPartInput {
            tenant_id: tenant,
            upload_id: upload_id,
            part_number: 1,
            data: part1,
            now_ms: t0_i64 + 220,
        })?;
        expect_eq(r1.total_parts, 2 as usize);

        const r2 = vault.uploadPart(UploadPartInput {
            tenant_id: tenant,
            upload_id: upload_id,
            part_number: 2,
            data: part2,
            now_ms: t0_i64 + 230,
        })?;
        expect_eq(r2.total_parts, 3 as usize);

        let report_meta = vault.completeMultipart(alloc, CompleteMultipartInput {
            tenant_id: tenant,
            upload_id: upload_id,
            now_ms: t0_i64 + 250,
        })?;
        defer report_meta.deinit();

        const expected_report_len: u64 = (part1.len + part2.len + part3.len) as u64;
        expect_eq(report_meta.raw_size, expected_report_len);
        expect(report_meta.encoding == StorageEncoding.Zstd);
        expect(report_meta.stored_size < report_meta.raw_size);
        expect(report_meta.immutable);

        // 6. Sign pre-signed read access token for the CapSurf report
        const access_token = vault.signAccessToken(alloc, SignTokenInput {
            tenant_id: tenant,
            artifact_id: "art-report-001",
            permission: AccessPermission.Read,
            ttl_ms: 300_000,
            now_ms: t0_i64 + 300,
        })?;
        defer alloc.free(access_token);
        expect(std.mem.startsWith(u8, access_token, "avt1."));

        // 7. Push pre-signed download link to Telegram & Slack via ChannelRouterHub
        let router = ChannelRouterHub.init(alloc);
        defer router.deinit();

        router.registerChannel(ChannelEndpointConfig {
            tenant_id: tenant,
            channel: ChannelKind.Telegram,
            account_id: "tg-artifact-bot",
            dm_policy: DmPolicy.Open,
            default_agent_id: "agent-capsurf",
            created_at_ms: t0_i64,
        })?;
        router.registerChannel(ChannelEndpointConfig {
            tenant_id: tenant,
            channel: ChannelKind.Slack,
            account_id: "slack-artifact-bot",
            dm_policy: DmPolicy.Open,
            default_agent_id: "agent-capsurf",
            created_at_ms: t0_i64,
        })?;

        let msg_buf: [1024]u8 = undefined;
        const notify_msg = std.fmt.bufPrint(
            &msg_buf,
            "CapSurf Report Ready (`art-report-001`, {d}B -> {d}B Zstd).\nDownload: https://vault.cap.local/dl?token={s}",
            .{ report_meta.raw_size, report_meta.stored_size, access_token },
        ) catch unreachable;

        const tg_chunks = router.enqueueChunkedOutbound(OutboundMessageInput {
            tenant_id: tenant,
            delivery_id: "dlv-tg-report-001",
            channel: ChannelKind.Telegram,
            account_id: "tg-artifact-bot",
            peer_id: "chat-acme-exec",
            thread_id: "thread-report-001",
            agent_session_id: "sess-capsurf-001",
            payload: notify_msg,
            now_ms: t0_i64 + 320,
        })?;
        expect(tg_chunks >= 1);

        const slack_chunks = router.enqueueChunkedOutbound(OutboundMessageInput {
            tenant_id: tenant,
            delivery_id: "dlv-slack-report-001",
            channel: ChannelKind.Slack,
            account_id: "slack-artifact-bot",
            peer_id: "C-ACME-REPORTS",
            thread_id: "ts-report-001",
            agent_session_id: "sess-capsurf-001",
            payload: notify_msg,
            now_ms: t0_i64 + 325,
        })?;
        expect(slack_chunks >= 1);

        let due = router.pollDueDeliveries(alloc, tenant, t0_i64 + 350, 10)?;
        defer due.deinit();
        expect_eq(due.count(), 2 as usize);
        expect(containsSubstr(due.at(0).payload, access_token));
        expect(containsSubstr(due.at(1).payload, access_token));
        router.ackDelivery(tenant, due.at(0).delivery_id, t0_i64 + 360)?;
        router.ackDelivery(tenant, due.at(1).delivery_id, t0_i64 + 365)?;

        // 8. Recipient fetches artifact using pre-signed token & verifies Byte-Range read
        let fetched = vault.getArtifactWithToken(
            alloc,
            access_token,
            tenant,
            "art-report-001",
            t0_i64 + 400,
        )?;
        defer fetched.deinit();
        expect_eq(fetched.data.len, (part1.len + part2.len + part3.len) as usize);
        expect(std.mem.startsWith(u8, fetched.data, "# CapSurf Market Intelligence Report"));
        expect(std.mem.endsWith(u8, fetched.data, "END_OF_CAPSURF_REPORT\n"));

        // Exact byte-range slice spanning the boundary of part1 -> part2
        const range_offset: u64 = (part1.len - 12) as u64;
        const range_len: usize = 36;
        let range_res = vault.readRange(
            alloc,
            tenant,
            "art-report-001",
            range_offset,
            range_len,
            t0_i64 + 410,
        )?;
        defer range_res.deinit();
        expect_eq(range_res.offset, range_offset);
        expect_eq(range_res.total_size, expected_report_len);
        expect_eq(range_res.data.len, range_len);
        expect(std.mem.eql(
            u8,
            range_res.data,
            fetched.data[(range_offset as usize) .. (range_offset as usize) + range_len],
        ));

        // 9. Meter artifact storage & delivery operations in BillingLedgerHub
        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();

        billing.registerDefaultPresets()?;
        billing.upsertToolPrice(ToolPriceInput {
            tool_name: "artifact.vault.store",
            per_call_micro_usd: 1_500,
            per_kb_micro_usd: 250,
        })?;
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant,
            initial_balance_micro_usd: 10 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
            created_at_ms: t0_u64,
        })?;

        const bill_rec = billing.recordUsage(
            tenant,
            "idem-art-pipeline-001",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "agent-capsurf",
                input_tokens: 0,
                cached_input_tokens: 0,
                output_tokens: 0,
                reasoning_tokens: 0,
                tool_name: "artifact.vault.store",
                tool_calls: 2,
                tool_payload_kb: 4,
            },
            t0_u64 + 450,
            "Stored CapCode patch + CapSurf multipart report with CAS dedup",
        )?;
        // 2 * 1,500 + 4 * 250 = 4,000 micro-USD
        expect_eq(bill_rec.cost.total_cost_micro_usd, 4_000 as i64);
        expect_eq(bill_rec.balance_after_micro_usd, (10 * MICRO_USD_PER_USD) - 4_000);

        const blg_chain = billing.verifyTenantLedgerChain(tenant)?;
        expect(blg_chain.valid);

        const vstats = vault.stats();
        expect_eq(vstats.total_artifacts, 3 as usize);
        expect_eq(vstats.live_blobs, 2 as usize);
        expect_eq(vstats.dedup_hits, 1 as u64);
        expect_eq(vstats.multipart_completed, 1 as u64);
        expect_eq(vstats.tokens_issued, 1 as u64);
        expect_eq(vstats.tokens_verified, 1 as u64);
        expect_eq(vstats.range_read_count, 1 as u64);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Security & Lifecycle Governance: TenantQuotaExceeded + ArtifactImmutable WORM
// + InvalidTokenSignature / TokenExpired / TokenTenantMismatch +
// rotateSigningSecret Invalidates Old Tokens + sweepExpired & gcUnreferencedBlobs
// + AuditTrailHub SHA-256 Tamper-Evident Chain
// ============================================================================
test("Scenario 2: Quota, WORM Immutability, Token Forgery/Expiry/Rotation, TTL Sweep, Blob GC & Audit Chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-gov-alpha";
        const tenant_b = "tenant-gov-beta";
        const t0_i64: i64 = 1_791_000_000_000;
        const t0_u64: u64 = 1_791_000_000_000;

        let broker = SecretsBroker.init(
            alloc,
            "cap-master-key-batch115a-gov-32bytes!!",
            SecretsBrokerConfig {},
        )?;
        defer broker.deinit();

        const key_v1 = "avt_hmac_gov_secret_v1_aaaa1111bbbb2222cccc3333";
        const key_v2 = "avt_hmac_gov_secret_v2_xxxx9999yyyy8888zzzz7777";
        * = broker.putSecret(tenant_a, "vault_hmac_key", key_v1, t0_u64)?;

        let vault = ArtifactVault.initWithConfig(alloc, VaultConfig {
            signing_secret: key_v1,
            compression_min_bytes: 128,
            compression_min_savings_bytes: 16,
            auto_gc: false,
        })?;
        defer vault.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        // 1. Enforce strict tenant byte quota -> TenantQuotaExceeded
        vault.setTenantQuota(TenantQuotaInput {
            tenant_id: tenant_a,
            max_bytes: 600,
            max_objects: 4,
        })?;

        let worm_meta = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: tenant_a,
            artifact_id: "art-worm-compliance",
            filename: "soc2_attestation.json",
            content_type: "application/json",
            payload: "{\"attestation\":\"SOC2-Type-II\",\"immutable\":true,\"records\":\"0123456789012345678901234567890123456789\"}",
            ttl_ms: 5_000,
            immutable: true,
            now_ms: t0_i64,
        })?;
        defer worm_meta.deinit();
        expect(worm_meta.immutable);

        let ephem_meta = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: tenant_a,
            artifact_id: "art-temp-scratch",
            filename: "scratch.log",
            content_type: "text/plain",
            payload: "temporary diagnostic scratch log that will expire after 10 seconds.",
            ttl_ms: 10_000,
            immutable: false,
            now_ms: t0_i64,
        })?;
        defer ephem_meta.deinit();

        // Oversized payload triggers hard TenantQuotaExceeded
        let big_buf: [550]u8 = undefined;
        @memset(&big_buf, 'Q');
        let quota_blocked = false;
        * = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: tenant_a,
            artifact_id: "art-too-big",
            payload: &big_buf,
            now_ms: t0_i64 + 10,
        }) catch |e| {
            if (e == ArtifactVaultError.TenantQuotaExceeded) quota_blocked = true;
        };
        expect(quota_blocked);

        * = audit.recordEvent(tenant_a, AuditEventInput {
            ts_ms: t0_i64 + 15,
            category: AuditCategory.VaultAccess,
            actor_id: "agent-uploader",
            action: "artifact.quota_exceeded",
            summary: "Blocked art-too-big exceeding 600B hard tenant quota",
        })?;

        // 2. WORM protection blocks both deleteArtifact and overwrite
        let worm_del_blocked = false;
        vault.deleteArtifact(tenant_a, "art-worm-compliance") catch |e| {
            if (e == ArtifactVaultError.ArtifactImmutable) worm_del_blocked = true;
        };
        expect(worm_del_blocked);

        let worm_overwrite_blocked = false;
        * = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: tenant_a,
            artifact_id: "art-worm-compliance",
            payload: "tampered",
            overwrite: true,
            now_ms: t0_i64 + 20,
        }) catch |e| {
            if (e == ArtifactVaultError.ArtifactImmutable) worm_overwrite_blocked = true;
        };
        expect(worm_overwrite_blocked);

        // 3. Pre-signed token security matrix: InvalidTokenSignature, TokenExpired, TokenTenantMismatch
        const tok_v1 = vault.signAccessToken(alloc, SignTokenInput {
            tenant_id: tenant_a,
            artifact_id: "art-worm-compliance",
            permission: AccessPermission.Read,
            ttl_ms: 60_000,
            now_ms: t0_i64 + 100,
        })?;
        defer alloc.free(tok_v1);

        // 3a. Forged signature (flip last hex char) -> InvalidTokenSignature
        let forged_tok = alloc.dupe(u8, tok_v1) catch unreachable;
        defer alloc.free(forged_tok);
        const last_idx = forged_tok.len - 1;
        forged_tok[last_idx] = if (forged_tok[last_idx] == '0') '1' else '0';

        let sig_rejected = false;
        * = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: forged_tok,
            expected_tenant_id: tenant_a,
            expected_artifact_id: "art-worm-compliance",
            required_permission: AccessPermission.Read,
            now_ms: t0_i64 + 200,
        }) catch |e| {
            if (e == ArtifactVaultError.InvalidTokenSignature) sig_rejected = true;
        };
        expect(sig_rejected);

        // 3b. Expired token -> TokenExpired
        let exp_rejected = false;
        * = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: tok_v1,
            expected_tenant_id: tenant_a,
            expected_artifact_id: "art-worm-compliance",
            required_permission: AccessPermission.Read,
            now_ms: t0_i64 + 100 + 60_001,
        }) catch |e| {
            if (e == ArtifactVaultError.TokenExpired) exp_rejected = true;
        };
        expect(exp_rejected);

        // 3c. Cross-tenant token replay -> TokenTenantMismatch
        let tenant_mismatch = false;
        * = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: tok_v1,
            expected_tenant_id: tenant_b,
            expected_artifact_id: "art-worm-compliance",
            required_permission: AccessPermission.Read,
            now_ms: t0_i64 + 200,
        }) catch |e| {
            if (e == ArtifactVaultError.TokenTenantMismatch) tenant_mismatch = true;
        };
        expect(tenant_mismatch);

        // 4. Rotate signing secret via SecretsBroker -> legacy tok_v1 immediately fails, tok_v2 passes
        const rot_meta = broker.rotateSecret(tenant_a, "vault_hmac_key", key_v2, t0_u64 + 300, 0)?;
        expect_eq(rot_meta.new_version, 2 as u32);
        vault.rotateSigningSecret(key_v2)?;

        let old_tok_invalid = false;
        * = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: tok_v1,
            expected_tenant_id: tenant_a,
            expected_artifact_id: "art-worm-compliance",
            required_permission: AccessPermission.Read,
            now_ms: t0_i64 + 310,
        }) catch |e| {
            if (e == ArtifactVaultError.InvalidTokenSignature) old_tok_invalid = true;
        };
        expect(old_tok_invalid);

        const tok_v2 = vault.signAccessToken(alloc, SignTokenInput {
            tenant_id: tenant_a,
            artifact_id: "art-worm-compliance",
            permission: AccessPermission.Read,
            ttl_ms: 60_000,
            now_ms: t0_i64 + 320,
        })?;
        defer alloc.free(tok_v2);

        let v2_claims = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: tok_v2,
            expected_tenant_id: tenant_a,
            expected_artifact_id: "art-worm-compliance",
            required_permission: AccessPermission.Read,
            now_ms: t0_i64 + 330,
        })?;
        defer v2_claims.deinit();
        expect(std.mem.eql(u8, v2_claims.tenant_id, tenant_a));
        expect(std.mem.eql(u8, v2_claims.artifact_id, "art-worm-compliance"));

        // 5. TTL sweep & explicit zero-refcount Blob GC
        // At t0 + 20_000: art-temp-scratch expires and is swept; art-worm-compliance is immutable so skipped
        const sweep_res = vault.sweepExpired(t0_i64 + 20_000);
        expect_eq(sweep_res.expired_artifacts, 1 as u64);
        expect_eq(sweep_res.skipped_immutable, 1 as u64);

        const pre_gc_stats = vault.stats();
        expect_eq(pre_gc_stats.unreferenced_blobs, 1 as usize);

        const gc_res = vault.gcUnreferencedBlobs();
        expect_eq(gc_res.reclaimed_blobs, 1 as u64);
        expect(gc_res.reclaimed_stored_bytes > 0);
        expect_eq(gc_res.live_blobs, 1 as u64);

        const post_gc_stats = vault.stats();
        expect_eq(post_gc_stats.unreferenced_blobs, 0 as usize);
        expect_eq(post_gc_stats.total_artifacts, 1 as usize);

        // 6. Record governance events with secret auto-redaction in AuditTrailHub
        * = audit.recordEvent(tenant_a, AuditEventInput {
            ts_ms: t0_i64 + 350,
            category: AuditCategory.VaultAccess,
            actor_id: "security-governor",
            action: "vault.secret_rotated",
            summary: "Rotated signing secret using bearer sk-proj-1234567890abcdefghijklmnop and swept expired blobs",
        })?;

        const aud_ev = audit.getEvent(tenant_a, 1)?;
        expect(containsSubstr(aud_ev.summary, REDACTED_MARKER));
        expect(!containsSubstr(aud_ev.summary, "sk-proj-1234567890"));

        const aud_chain = audit.verifyTenantChain(tenant_a)?;
        expect(aud_chain.ok);
        expect_eq(aud_chain.verified_events, 2 as usize);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "AVT1" + "CWK1" + "BLG1" + "AUD1" Zstd Archives via
// TieredMemoryPool ("AMS1") -> Cross-Tenant Isolation & Single-Bit Tamper
// Detection (ChecksumMismatch) -> Lossless Cold Restore to Brand-New Instances
// ============================================================================
test("Scenario 3: AVT1+CWK1+BLG1+AUD1 -> AMS1 Cold Frame -> Tamper ChecksumMismatch -> Lossless Cold Restore (0B Leaked)", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_alpha = "tenant-cold-alpha";
        const tenant_beta = "tenant-cold-beta";
        const t0_i64: i64 = 1_792_000_000_000;
        const t0_u64: u64 = 1_792_000_000_000;

        const alpha_report =
            "# Alpha Quarterly Architecture Audit\n" ++
            "Finding 01: Content-addressed Zstd storage achieved 96% cold compression ratio.\n" ++
            "Finding 02: Multi-tenant isolation verified across AVT1, CWK1, BLG1, and AUD1.\n" ++
            "Finding 03: Zero-FFI pure-CP runtime exhibits deterministic 0-byte leak behavior.\n" ++
            "Finding 01: Content-addressed Zstd storage achieved 96% cold compression ratio.\n" ++
            "Finding 02: Multi-tenant isolation verified across AVT1, CWK1, BLG1, and AUD1.\n";

        let cold_frames: ColdFrameBatch = undefined;
        let expected_avt_sha: [64]u8 = undefined;
        let expected_blg_balance: i64 = 0;
        let expected_aud_head: [32]u8 = undefined;
        let expected_aud_events: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Live production state -> export AVT1/CWK1/BLG1/AUD1 -> AMS1
        // --------------------------------------------------------------------
        {
            let vault_a = ArtifactVault.initWithConfig(alloc, VaultConfig {
                compression_min_bytes: 128,
                compression_min_savings_bytes: 16,
                zstd_level: 3,
            })?;
            defer vault_a.deinit();

            let ws_a = CodeWorkspaceHub.initWithQuota(alloc, TenantQuota {
                max_files: 32,
                max_total_bytes: 128 * 1024,
                max_file_bytes: 32 * 1024,
                zstd_level: 3,
            });
            defer ws_a.deinit();

            let blg_a = BillingLedgerHub.init(alloc);
            defer blg_a.deinit();

            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            // 1. Seed ArtifactVault with 2 deduped alpha artifacts + 1 isolated beta artifact
            const alpha_tags: [2][]const u8 = ["audit", "q4"];
            let m1 = vault_a.putArtifact(alloc, PutArtifactInput {
                tenant_id: tenant_alpha,
                artifact_id: "art-alpha-main",
                filename: "alpha_audit.md",
                content_type: "text/markdown",
                payload: alpha_report,
                tags: &alpha_tags,
                immutable: true,
                now_ms: t0_i64,
            })?;
            expected_avt_sha = m1.sha256_hex;
            m1.deinit();

            let m2 = vault_a.putArtifact(alloc, PutArtifactInput {
                tenant_id: tenant_alpha,
                artifact_id: "art-alpha-dup",
                filename: "alpha_audit_copy.md",
                content_type: "text/markdown",
                payload: alpha_report,
                tags: &alpha_tags,
                now_ms: t0_i64 + 10,
            })?;
            expect(m2.deduplicated);
            expect_eq(m2.blob_ref_count, 2 as u32);
            m2.deinit();

            let m3 = vault_a.putArtifact(alloc, PutArtifactInput {
                tenant_id: tenant_beta,
                artifact_id: "art-beta-secret",
                filename: "beta_private.txt",
                content_type: "text/plain",
                payload: "Confidential beta tenant payload isolated from alpha.",
                now_ms: t0_i64 + 20,
            })?;
            m3.deinit();

            // Verify cross-tenant isolation in live ArtifactVault
            let cross_blocked = false;
            * = vault_a.getArtifact(alloc, tenant_beta, "art-alpha-main", t0_i64 + 30) catch |e| {
                if (e == ArtifactVaultError.ArtifactNotFound) cross_blocked = true;
            };
            expect(cross_blocked);

            // 2. Seed CodeWorkspaceHub for tenant_alpha
            * = ws_a.writeFile(
                tenant_alpha,
                "src/vault_client.cp",
                "pub const VAULT_ENDPOINT: []const u8 = \"https://vault.alpha.internal\";\n" ++
                "pub const DEFAULT_CHUNK_SIZE: usize = 65536;\n",
                t0_i64 + 40,
            )?;

            // 3. Seed BillingLedgerHub for tenant_alpha
            blg_a.registerDefaultPresets()?;
            blg_a.upsertToolPrice(ToolPriceInput {
                tool_name: "artifact.vault.archive",
                per_call_micro_usd: 2_000,
                per_kb_micro_usd: 100,
            })?;
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_alpha,
                initial_balance_micro_usd: 20 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 0,
                rate_bps: BPS_BASE,
                low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
                created_at_ms: t0_u64,
            })?;
            const brec = blg_a.recordUsage(
                tenant_alpha,
                "idem-cold-archive-alpha",
                TokenUsageInput {
                    model_id: "claude-sonnet-4",
                    agent_id: "agent-archiver",
                    input_tokens: 0,
                    cached_input_tokens: 0,
                    output_tokens: 0,
                    reasoning_tokens: 0,
                    tool_name: "artifact.vault.archive",
                    tool_calls: 1,
                    tool_payload_kb: 5,
                },
                t0_u64 + 50,
                "Cold archive metering for tenant-cold-alpha",
            )?;
            expected_blg_balance = brec.balance_after_micro_usd;
            expect_eq(expected_blg_balance, (20 * MICRO_USD_PER_USD) - 2_500);

            // 4. Seed AuditTrailHub for tenant_alpha
            * = aud_a.recordEvent(tenant_alpha, AuditEventInput {
                ts_ms: t0_i64 + 60,
                category: AuditCategory.ToolExec,
                actor_id: "agent-archiver",
                action: "artifact.cold_export",
                summary: "Exported AVT1 + CWK1 + BLG1 + AUD1 into AMS1 cold hibernation frame",
            })?;
            const aud_v = aud_a.verifyTenantChain(tenant_alpha)?;
            expect(aud_v.ok);
            expected_aud_head = aud_v.head_hash;
            expected_aud_events = aud_v.verified_events;

            // 5. Export all 4 Zstd archives: AVT1 (tenant-scoped), CWK1, BLG1, AUD1
            const avt_archive = vault_a.exportTenantArchive(alloc, tenant_alpha)?;
            defer alloc.free(avt_archive);
            expect(std.mem.eql(u8, avt_archive[0..4], AVT_MAGIC));
            const avt_hdr = inspectAvtArchiveHeader(avt_archive)?;
            expect(avt_hdr.compressed_len < avt_hdr.raw_len);

            // Verify single-bit tamper detection on AVT1 frame -> ChecksumMismatch
            let tampered_avt = alloc.dupe(u8, avt_archive) catch unreachable;
            defer alloc.free(tampered_avt);
            tampered_avt[AVT_HEADER_SIZE] ^= 0x01;
            let avt_tamper_caught = false;
            * = inspectAvtArchiveHeader(tampered_avt) catch |e| {
                if (e == ArtifactVaultError.ChecksumMismatch) avt_tamper_caught = true;
            };
            expect(avt_tamper_caught);

            let cwk_snap: SnapshotArtifact = ws_a.snapshotTenant(alloc, tenant_alpha)?;
            defer cwk_snap.deinit(alloc);
            expect(cwk_snap.compressed_bytes > 0);
            expect_eq(cwk_snap.file_count, 1 as usize);

            const blg_archive = blg_a.exportTenantArchive(alloc, tenant_alpha)?;
            defer alloc.free(blg_archive);
            expect(std.mem.eql(u8, blg_archive[0..4], BLG_MAGIC));
            * = inspectBlgArchiveHeader(blg_archive)?;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_alpha)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // 6. Store all 4 archives in TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
                max_payload_bytes: 4 * 1024 * 1024,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = t0_i64 + 1_000;
            * = pool_a.put(tenant_alpha, "archive:avt1", avt_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_alpha, "archive:cwk1", cwk_snap.compressed, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_alpha, "archive:blg1", blg_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_alpha, "archive:aud1", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant_alpha, "archive:avt1").? == MemoryTier.Hot);

            const warm_rep = pool_a.tick(t_put + 2_000)?;
            expect_eq(warm_rep.demoted_hot_to_warm, 4 as usize);
            const cold_rep = pool_a.tick(t_put + 10_000)?;
            expect_eq(cold_rep.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant_alpha), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_alpha)?;
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 4 as usize);
        let fi: usize = 0;
        while (fi < cold_frames.len()) {
            const fb = cold_frames.frames.items[fi].frame_bytes;
            expect(std.mem.eql(u8, fb[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(fb)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant_alpha));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Cross-tenant isolation + single-bit tamper + lossless restore
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // 1. Cross-tenant AMS1 hydration MUST be blocked with TenantMismatch
            let cross_ams_blocked = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_beta,
                cold_frames.frames.items[0].frame_bytes,
                t0_i64 + 20_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_ams_blocked = true;
            };
            expect(cross_ams_blocked);

            // 2. Flip 1 bit in AMS1 frame payload -> MemorySyncError.ChecksumMismatch
            let tampered_ams = alloc.dupe(u8, cold_frames.frames.items[0].frame_bytes) catch unreachable;
            defer alloc.free(tampered_ams);
            tampered_ams[tampered_ams.len - 1] ^= 0x80;

            let ams_tamper_caught = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_alpha,
                tampered_ams,
                t0_i64 + 20_005,
            ) catch |e| {
                if (e == MemorySyncError.ChecksumMismatch) ams_tamper_caught = true;
            };
            expect(ams_tamper_caught);

            // 3. Hydrate all 4 valid AMS1 frames into brand-new TieredMemoryPool
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_alpha,
                    cold_frames.frames.items[hi].frame_bytes,
                    t0_i64 + 20_010 + ((hi as i64) * 10),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let r_avt = pool_b.get(alloc, tenant_alpha, "archive:avt1", t0_i64 + 20_100)?;
            defer r_avt.deinit(alloc);
            let r_cwk = pool_b.get(alloc, tenant_alpha, "archive:cwk1", t0_i64 + 20_110)?;
            defer r_cwk.deinit(alloc);
            let r_blg = pool_b.get(alloc, tenant_alpha, "archive:blg1", t0_i64 + 20_120)?;
            defer r_blg.deinit(alloc);
            let r_aud = pool_b.get(alloc, tenant_alpha, "archive:aud1", t0_i64 + 20_130)?;
            defer r_aud.deinit(alloc);

            // 4. Restore brand-new ArtifactVault from AVT1
            let vault_b = ArtifactVault.init(alloc)?;
            defer vault_b.deinit();
            const avt_rep = vault_b.importArchive(r_avt.payload)?;
            expect_eq(avt_rep.tenants_imported, 1 as usize);
            expect_eq(avt_rep.artifacts_imported, 2 as usize);
            expect_eq(avt_rep.blobs_imported, 1 as usize);

            // Verify tenant_beta was NOT leaked into tenant_alpha's archive
            let beta_absent = false;
            * = vault_b.getArtifact(alloc, tenant_beta, "art-beta-secret", t0_i64 + 20_220) catch |e| {
                if (e == ArtifactVaultError.ArtifactNotFound) beta_absent = true;
            };
            expect(beta_absent);

            // Verify lossless getArtifact, CAS refcount == 2, and readRange
            let restored_art = vault_b.getArtifact(alloc, tenant_alpha, "art-alpha-main", t0_i64 + 20_225)?;
            defer restored_art.deinit();
            expect(std.mem.eql(u8, restored_art.data, alpha_report));
            expect(std.mem.eql(u8, &restored_art.meta.sha256_hex, &expected_avt_sha));
            expect_eq(restored_art.meta.blob_ref_count, 2 as u32);
            expect(restored_art.meta.immutable);

            let restored_rng = vault_b.readRange(alloc, tenant_alpha, "art-alpha-dup", 10, 48, t0_i64 + 20_230)?;
            defer restored_rng.deinit();
            expect(std.mem.eql(u8, restored_rng.data, alpha_report[10..58]));

            // 5. Restore brand-new CodeWorkspaceHub from CWK1
            let ws_b = CodeWorkspaceHub.init(alloc);
            defer ws_b.deinit();
            const ws_res = ws_b.restoreTenant(r_cwk.payload)?;
            expect_eq(ws_res.file_count, 1 as usize);
            const restored_code = ws_b.readFile(tenant_alpha, "src/vault_client.cp")?;
            expect(containsSubstr(restored_code, "https://vault.alpha.internal"));

            // 6. Restore brand-new BillingLedgerHub from BLG1
            let blg_b = BillingLedgerHub.init(alloc);
            defer blg_b.deinit();
            * = blg_b.importArchive(r_blg.payload)?;
            const snap_b = blg_b.getTenantSnapshot(tenant_alpha)?;
            expect_eq(snap_b.balance_micro_usd, expected_blg_balance);
            const blg_v_b = blg_b.verifyTenantLedgerChain(tenant_alpha)?;
            expect(blg_v_b.valid);

            // 7. Restore brand-new AuditTrailHub from AUD1
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            * = aud_b.importArchive(tenant_alpha, r_aud.payload, true)?;
            const aud_v_b = aud_b.verifyTenantChain(tenant_alpha)?;
            expect(aud_v_b.ok);
            expect_eq(aud_v_b.verified_events, expected_aud_events);
            expect(hashEql(aud_v_b.head_hash, expected_aud_head));
            expect(std.mem.eql(u8, SNAPSHOT_MAGIC, "CWK1"));
        }
    }

    expect(gpa.deinit() == .ok);
});
