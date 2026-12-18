// End-to-end test suite for @cap/agent-secrets-broker
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. HKDF-SHA256 + ChaCha20-Poly1305 per-tenant envelope isolation & wrong-master-key rejection
//   2. Zero-downtime dual-version secret rotation, grace-window expiry & secure zeroize pruning
//   3. Short-lived least-privilege HMAC-SHA256 capability tokens (issue, scope bits, expiry & instant revocation)
//   4. Zero-plaintext leakage assertion on exported SEC1 archive bytes & tamper/checksum detection
//   5. RFC 8878 Zstd ("SEC1") cross-instance lossless vault restore & full decryption verification

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    SEC_MAGIC,
    SEC_HEADER_SIZE,
    BPS_SCALE,
    SCOPE_SECRET_READ,
    SCOPE_SECRET_WRITE,
    SCOPE_SECRET_ROTATE,
    SCOPE_ARCHIVE_EXPORT,
    SecretsError,
    SecretsBrokerConfig,
    IssueTokenRequest,
    SecretsBroker,
    inspectArchiveHeader,
} from "@cap/agent-secrets-broker";

// ============================================================================
// Scenario 1: HKDF-SHA256 + ChaCha20-Poly1305 Tenant Isolation & Wrong Key Rejection
// ============================================================================

test("1. @cap/agent-secrets-broker — HKDF+ChaCha20-Poly1305 tenant isolation & wrong master key rejection", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    // Reject weak master keys (< 16 bytes)
    let weak_rejected = false;
    * = SecretsBroker.init(alloc, "too-short", SecretsBrokerConfig {}) catch |e| {
        if (e == SecretsError.InvalidMasterKey) weak_rejected = true;
    };
    expect(weak_rejected);

    const master_a = "cp-master-key-alpha-2026-32bytes!";
    const master_b = "cp-master-key-bravo-2026-32bytes!";

    {
        let broker_a = SecretsBroker.init(alloc, master_a, SecretsBrokerConfig {})?;
        defer broker_a.deinit();

        const shared_name = "openai_api_key";
        const shared_val_a = "sk-live-tenant-alpha-9911882277";
        const shared_val_b = "sk-live-tenant-bravo-5544332211";

        const meta_a = broker_a.putSecret("tenant-alpha", shared_name, shared_val_a, 1_000_000)?;
        expect_eq(meta_a.version, 1);
        expect_eq(meta_a.retire_at_ms, 0);
        expect_eq(meta_a.ciphertext_len, shared_val_a.len);

        // Same secret name under another tenant is strictly isolated
        const meta_b = broker_a.putSecret("tenant-bravo", shared_name, shared_val_b, 1_000_000)?;
        expect_eq(meta_b.version, 1);

        // Duplicate put on same tenant+name must fail with SecretAlreadyExists
        let dup_err = false;
        * = broker_a.putSecret("tenant-alpha", shared_name, "override", 1_000_001) catch |e| {
            if (e == SecretsError.SecretAlreadyExists) dup_err = true;
        };
        expect(dup_err);

        // Decrypting each tenant yields only its own plaintext
        let dec_a = broker_a.getSecret(alloc, "tenant-alpha", shared_name, 1_000_100)?;
        defer dec_a.deinit();
        expect_eq(dec_a.version, 1);
        expect(std.mem.eql(u8, dec_a.asSlice(), shared_val_a));

        let dec_b = broker_a.getSecret(alloc, "tenant-bravo", shared_name, 1_000_100)?;
        defer dec_b.deinit();
        expect_eq(dec_b.version, 1);
        expect(std.mem.eql(u8, dec_b.asSlice(), shared_val_b));

        // Cross-tenant lookup for non-existent secret fails with SecretNotFound
        let not_found = false;
        * = broker_a.getSecret(alloc, "tenant-charlie", shared_name, 1_000_100) catch |e| {
            if (e == SecretsError.SecretNotFound) not_found = true;
        };
        expect(not_found);

        // Export tenant-alpha archive and import into a broker with a DIFFERENT master key -> DecryptionFailed
        const archive = broker_a.exportTenantArchive(alloc, "tenant-alpha")?;
        defer alloc.free(archive);

        let wrong_broker = SecretsBroker.init(alloc, master_b, SecretsBrokerConfig {})?;
        defer wrong_broker.deinit();

        const rep = wrong_broker.importTenantArchive(archive)?;
        expect_eq(rep.secrets_restored, 1);

        let wrong_key_rejected = false;
        * = wrong_broker.getSecret(alloc, "tenant-alpha", shared_name, 1_000_200) catch |e| {
            if (e == SecretsError.DecryptionFailed) wrong_key_rejected = true;
        };
        expect(wrong_key_rejected);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 2: Zero-Downtime Dual-Version Rotation, Grace Window & Pruning
// ============================================================================

test("2. @cap/agent-secrets-broker — zero-downtime dual-version rotation, grace window expiry & pruning", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let broker = SecretsBroker.init(alloc, "cp-rotation-master-key-2026-0001", SecretsBrokerConfig {
            default_grace_window_ms: 60_000,
        })?;
        defer broker.deinit();

        const t0: u64 = 10_000_000;
        * = broker.putSecret("tenant-rot", "db_password", "pg-pass-v1-initial", t0)?;

        // Rotate v1 -> v2 with explicit 30,000ms grace window
        const t1 = t0 + 5_000;
        const rot1 = broker.rotateSecret("tenant-rot", "db_password", "pg-pass-v2-rotated", t1, 30_000)?;
        expect_eq(rot1.previous_version, 1);
        expect_eq(rot1.new_version, 2);
        expect_eq(rot1.previous_retire_at_ms, t1 + 30_000);
        expect_eq(rot1.active_versions, 2);

        // Within grace window (t1 + 15_000): getSecret returns v2, getSecretVersion(1) still returns v1
        {
            let cur = broker.getSecret(alloc, "tenant-rot", "db_password", t1 + 15_000)?;
            defer cur.deinit();
            expect_eq(cur.version, 2);
            expect(std.mem.eql(u8, cur.asSlice(), "pg-pass-v2-rotated"));

            let old_v1 = broker.getSecretVersion(alloc, "tenant-rot", "db_password", 1, t1 + 15_000)?;
            defer old_v1.deinit();
            expect_eq(old_v1.version, 1);
            expect_eq(old_v1.retire_at_ms, t1 + 30_000);
            expect(std.mem.eql(u8, old_v1.asSlice(), "pg-pass-v1-initial"));
        }

        // At exact boundary (t1 + 30_000): v1 is still valid
        {
            let edge_v1 = broker.getSecretVersion(alloc, "tenant-rot", "db_password", 1, t1 + 30_000)?;
            defer edge_v1.deinit();
            expect(std.mem.eql(u8, edge_v1.asSlice(), "pg-pass-v1-initial"));
        }

        // Past grace window (t1 + 30_001): v1 must fail with SecretVersionExpired
        let v1_expired = false;
        * = broker.getSecretVersion(alloc, "tenant-rot", "db_password", 1, t1 + 30_001) catch |e| {
            if (e == SecretsError.SecretVersionExpired) v1_expired = true;
        };
        expect(v1_expired);

        // Rotate again v2 -> v3 using default 60,000ms grace window
        const t2 = t1 + 35_000;
        const rot2 = broker.rotateSecret("tenant-rot", "db_password", "pg-pass-v3-latest", t2, 0)?;
        expect_eq(rot2.previous_version, 2);
        expect_eq(rot2.new_version, 3);
        expect_eq(rot2.previous_retire_at_ms, t2 + 60_000);
        expect_eq(rot2.active_versions, 2);

        const md_before = broker.getSecretMetadata("tenant-rot", "db_password", t2)?;
        expect_eq(md_before.current_version, 3);
        expect_eq(md_before.total_versions, 3);
        expect_eq(md_before.active_versions, 2);
        expect_eq(md_before.expired_versions, 1);

        // Prune expired versions at t2 -> removes v1 only, securely zeroing its ciphertext/nonce/tag
        const prune1 = broker.pruneExpiredVersions("tenant-rot", t2);
        expect_eq(prune1.expired_versions_pruned, 1);
        expect(prune1.bytes_zeroed >= "pg-pass-v1-initial".len + 28);

        // v1 is now completely gone (SecretVersionNotFound), v2 and v3 remain readable
        let v1_gone = false;
        * = broker.getSecretVersion(alloc, "tenant-rot", "db_password", 1, t2) catch |e| {
            if (e == SecretsError.SecretVersionNotFound) v1_gone = true;
        };
        expect(v1_gone);

        {
            let v2_ok = broker.getSecretVersion(alloc, "tenant-rot", "db_password", 2, t2 + 10_000)?;
            defer v2_ok.deinit();
            expect(std.mem.eql(u8, v2_ok.asSlice(), "pg-pass-v2-rotated"));

            let v3_ok = broker.getSecret(alloc, "tenant-rot", "db_password", t2 + 10_000)?;
            defer v3_ok.deinit();
            expect_eq(v3_ok.version, 3);
            expect(std.mem.eql(u8, v3_ok.asSlice(), "pg-pass-v3-latest"));
        }

        // Advance past v2 grace window and prune -> only v3 remains
        const prune2 = broker.pruneExpiredVersions("tenant-rot", t2 + 60_001);
        expect_eq(prune2.expired_versions_pruned, 1);
        const md_after = broker.getSecretMetadata("tenant-rot", "db_password", t2 + 60_001)?;
        expect_eq(md_after.total_versions, 1);
        expect_eq(md_after.active_versions, 1);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 3: Short-Lived Least-Privilege Capability Tokens & Instant Revocation
// ============================================================================

test("3. @cap/agent-secrets-broker — scoped capability tokens, scope enforcement, expiry & revocation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let broker = SecretsBroker.init(alloc, "cp-token-master-key-2026-0002", SecretsBrokerConfig {
            default_token_ttl_ms: 60_000,
            max_token_ttl_ms: 300_000,
        })?;
        defer broker.deinit();

        const now: u64 = 50_000_000;
        * = broker.putSecret("tenant-sec", "anthropic_key", "sk-ant-prod-secret-778899", now)?;

        // Issue a least-privilege read-only token for subagent-researcher
        let tok_read = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: "tenant-sec",
            subject_id: "agent.researcher#42",
            scope_mask: SCOPE_SECRET_READ,
            now_ms: now,
            ttl_ms: 120_000,
        })?;
        defer tok_read.deinit();
        expect_eq(tok_read.exp_ms, now + 120_000);
        expect_eq(tok_read.token_epoch, 1);

        // Valid verification for SCOPE_SECRET_READ succeeds
        {
            let claims = broker.verifyScopedToken(alloc, tok_read.token, "tenant-sec", SCOPE_SECRET_READ, now + 10_000)?;
            defer claims.deinit();
            expect(std.mem.eql(u8, claims.tenant_id, "tenant-sec"));
            expect(std.mem.eql(u8, claims.subject_id, "agent.researcher#42"));
            expect(claims.hasScope(SCOPE_SECRET_READ));
            expect(!claims.hasScope(SCOPE_SECRET_WRITE));
        }

        // Combined verifyAndGetSecret works seamlessly
        {
            let decrypted = broker.verifyAndGetSecret(alloc, tok_read.token, "tenant-sec", "anthropic_key", now + 15_000)?;
            defer decrypted.deinit();
            expect(std.mem.eql(u8, decrypted.asSlice(), "sk-ant-prod-secret-778899"));
        }

        // Insufficient scope (requires SCOPE_SECRET_ROTATE) -> InsufficientScope
        let scope_err = false;
        * = broker.verifyScopedToken(alloc, tok_read.token, "tenant-sec", SCOPE_SECRET_ROTATE, now + 10_000) catch |e| {
            if (e == SecretsError.InsufficientScope) scope_err = true;
        };
        expect(scope_err);

        // Wrong expected tenant -> TenantMismatch
        let tenant_err = false;
        * = broker.verifyScopedToken(alloc, tok_read.token, "tenant-other", SCOPE_SECRET_READ, now + 10_000) catch |e| {
            if (e == SecretsError.TenantMismatch) tenant_err = true;
        };
        expect(tenant_err);

        // Tampered token signature -> InvalidTokenSignature
        let tampered = alloc.alloc(u8, tok_read.token.len) catch return SecretsError.OutOfMemory;
        defer alloc.free(tampered);
        @memcpy(tampered, tok_read.token);
        tampered[tampered.len - 1] = if (tampered[tampered.len - 1] == '0') '1' else '0';
        let sig_err = false;
        * = broker.verifyScopedToken(alloc, tampered, "tenant-sec", SCOPE_SECRET_READ, now + 10_000) catch |e| {
            if (e == SecretsError.InvalidTokenSignature) sig_err = true;
        };
        expect(sig_err);

        // Expired token (now_ms == exp_ms) -> TokenExpired
        let exp_err = false;
        * = broker.verifyScopedToken(alloc, tok_read.token, "tenant-sec", SCOPE_SECRET_READ, now + 120_000) catch |e| {
            if (e == SecretsError.TokenExpired) exp_err = true;
        };
        expect(exp_err);

        // Instant single-token revocation -> TokenRevoked
        broker.revokeToken("tenant-sec", tok_read.token_id, now + 20_000)?;
        let rev_err = false;
        * = broker.verifyScopedToken(alloc, tok_read.token, "tenant-sec", SCOPE_SECRET_READ, now + 20_001) catch |e| {
            if (e == SecretsError.TokenRevoked) rev_err = true;
        };
        expect(rev_err);

        // Tenant-wide epoch revocation invalidates all previously issued tokens in O(1)
        let tok_ops = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: "tenant-sec",
            subject_id: "agent.ops",
            scope_mask: SCOPE_SECRET_READ | SCOPE_SECRET_WRITE | SCOPE_ARCHIVE_EXPORT,
            now_ms: now + 25_000,
            ttl_ms: 120_000,
        })?;
        defer tok_ops.deinit();

        const new_epoch = broker.revokeTenantTokens("tenant-sec")?;
        expect_eq(new_epoch, 2);

        let epoch_rev_err = false;
        * = broker.verifyScopedToken(alloc, tok_ops.token, "tenant-sec", SCOPE_SECRET_READ, now + 26_000) catch |e| {
            if (e == SecretsError.TokenRevoked) epoch_rev_err = true;
        };
        expect(epoch_rev_err);

        // Newly issued token under epoch 2 works
        let tok_fresh = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: "tenant-sec",
            subject_id: "agent.ops",
            scope_mask: SCOPE_SECRET_READ,
            now_ms: now + 27_000,
            ttl_ms: 60_000,
        })?;
        defer tok_fresh.deinit();
        expect_eq(tok_fresh.token_epoch, 2);

        let fresh_claims = broker.verifyScopedToken(alloc, tok_fresh.token, "tenant-sec", SCOPE_SECRET_READ, now + 28_000)?;
        defer fresh_claims.deinit();
        expect_eq(fresh_claims.token_epoch, 2);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 4: Archive Zero-Plaintext Leakage Assertion & Tamper Detection
// ============================================================================

test("4. @cap/agent-secrets-broker — zero plaintext leakage in SEC1 archive & tamper detection", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let broker = SecretsBroker.init(alloc, "cp-zero-leak-master-key-2026-003", SecretsBrokerConfig {})?;
        defer broker.deinit();

        const canary_1 = "SUPER_SECRET_CANARY_STRIPE_KEY_9876543210";
        const canary_2 = "ULTRA_CONFIDENTIAL_SIGNING_SEED_ABCDEF123456";

        * = broker.putSecret("tenant-vault", "stripe_live_key", canary_1, 100_000)?;
        * = broker.putSecret("tenant-vault", "jwt_signing_seed", canary_2, 100_000)?;
        * = broker.rotateSecret("tenant-vault", "stripe_live_key", "ROTATED_CANARY_STRIPE_V2_00001111", 105_000, 60_000)?;

        const archive = broker.exportTenantArchive(alloc, "tenant-vault")?;
        defer alloc.free(archive);

        // Verify header integrity
        const hdr = inspectArchiveHeader(archive)?;
        expect(std.mem.eql(u8, archive[0..4], SEC_MAGIC));
        expect_eq(hdr.secret_count, 2);
        expect_eq(hdr.version_count, 3);
        expect_eq((hdr.compressed_size as usize) + SEC_HEADER_SIZE, archive.len);

        // Assert zero raw plaintext substrings appear anywhere in the exported archive bytes
        expect(std.mem.indexOf(u8, archive, canary_1) == null);
        expect(std.mem.indexOf(u8, archive, canary_2) == null);
        expect(std.mem.indexOf(u8, archive, "ROTATED_CANARY_STRIPE_V2_00001111") == null);

        // Tamper 1: flip a bit in compressed payload -> ChecksumMismatch
        let tampered_body = alloc.alloc(u8, archive.len) catch return SecretsError.OutOfMemory;
        defer alloc.free(tampered_body);
        @memcpy(tampered_body, archive);
        tampered_body[SEC_HEADER_SIZE + 2] ^= 0x55;

        let body_checksum_err = false;
        * = inspectArchiveHeader(tampered_body) catch |e| {
            if (e == SecretsError.ChecksumMismatch) body_checksum_err = true;
        };
        expect(body_checksum_err);

        let import_tamper_err = false;
        * = broker.importTenantArchive(tampered_body) catch |e| {
            if (e == SecretsError.ChecksumMismatch) import_tamper_err = true;
        };
        expect(import_tamper_err);

        // Tamper 2: corrupt magic header -> InvalidArchive
        let bad_magic = alloc.alloc(u8, archive.len) catch return SecretsError.OutOfMemory;
        defer alloc.free(bad_magic);
        @memcpy(bad_magic, archive);
        bad_magic[0] = 'X';

        let magic_err = false;
        * = inspectArchiveHeader(bad_magic) catch |e| {
            if (e == SecretsError.InvalidArchive) magic_err = true;
        };
        expect(magic_err);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("SEC1") Cross-Instance Lossless Restore
// ============================================================================

test("5. @cap/agent-secrets-broker — RFC 8878 Zstd SEC1 cross-instance lossless restore & decryption", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    const master_key = "cp-zstd-archive-master-key-2026-004";
    const t0: u64 = 200_000_000;

    {
        let src_broker = SecretsBroker.init(alloc, master_key, SecretsBrokerConfig {
            zstd_level: 3,
        })?;
        defer src_broker.deinit();

        // Populate 12 secrets with rotations and revoked tokens so Zstd compression is exercised
        const names: []const []const u8 = &.{
            "service.llm.openai.primary",
            "service.llm.anthropic.primary",
            "service.llm.gemini.primary",
            "service.db.postgres.writer",
            "service.db.postgres.reader",
            "service.cache.redis.auth",
            "service.storage.s3.access",
            "service.storage.s3.secret",
            "service.queue.nats.token",
            "service.webhook.signing.key",
            "service.oauth.client.secret",
            "service.telemetry.otlp.token",
        };

        let i: usize = 0;
        while (i < names.len) {
            * = src_broker.putSecret("tenant-prod", names[i], "initial-secret-payload-value-0001", t0)?;
            if ((i % 2) == 0) {
                * = src_broker.rotateSecret("tenant-prod", names[i], "rotated-secret-payload-value-0002", t0 + 10_000, 120_000)?;
            }
            i += 1;
        }

        // Issue two tokens and revoke one of them before archiving
        let tok_revoked = src_broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: "tenant-prod",
            subject_id: "worker-revoked",
            scope_mask: SCOPE_SECRET_READ,
            now_ms: t0 + 12_000,
            ttl_ms: 300_000,
        })?;
        defer tok_revoked.deinit();
        src_broker.revokeToken("tenant-prod", tok_revoked.token_id, t0 + 13_000)?;

        let tok_active = src_broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: "tenant-prod",
            subject_id: "worker-active",
            scope_mask: SCOPE_SECRET_READ,
            now_ms: t0 + 14_000,
            ttl_ms: 300_000,
        })?;
        defer tok_active.deinit();

        // Export RFC 8878 Zstd ("SEC1") archive
        const archive = src_broker.exportTenantArchive(alloc, "tenant-prod")?;
        defer alloc.free(archive);

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.secret_count, 12);
        expect_eq(hdr.version_count, 18);
        expect(hdr.compressed_size > 0);
        expect(hdr.raw_size > 0);
        expect(hdr.compressionRatioBps() <= BPS_SCALE);
        std.debug.print(
            "  [SEC1 Zstd] raw={}B -> comp={}B (frame={}B, ratio={} bps)\n",
            .{ hdr.raw_size, hdr.compressed_size, archive.len, hdr.compressionRatioBps() },
        );

        // Restore into a brand new SecretsBroker instance with the same master key
        let dst_broker = SecretsBroker.init(alloc, master_key, SecretsBrokerConfig {})?;
        defer dst_broker.deinit();

        const report = dst_broker.importTenantArchive(archive)?;
        expect_eq(report.secrets_restored, 12);
        expect_eq(report.versions_restored, 18);
        expect_eq(report.revoked_tokens_restored, 1);
        expect_eq(report.raw_size, hdr.raw_size as usize);
        expect_eq(report.compressed_size, hdr.compressed_size as usize);

        // Verify decrypted current & grace-window historical versions match 100%
        let k: usize = 0;
        while (k < names.len) {
            let cur = dst_broker.getSecret(alloc, "tenant-prod", names[k], t0 + 20_000)?;
            defer cur.deinit();
            if ((k % 2) == 0) {
                expect_eq(cur.version, 2);
                expect(std.mem.eql(u8, cur.asSlice(), "rotated-secret-payload-value-0002"));

                let prev = dst_broker.getSecretVersion(alloc, "tenant-prod", names[k], 1, t0 + 20_000)?;
                defer prev.deinit();
                expect_eq(prev.version, 1);
                expect(std.mem.eql(u8, prev.asSlice(), "initial-secret-payload-value-0001"));
            } else {
                expect_eq(cur.version, 1);
                expect(std.mem.eql(u8, cur.asSlice(), "initial-secret-payload-value-0001"));
            }
            k += 1;
        }

        // Verify token revocation state & active token survived cross-instance restore
        let still_revoked = false;
        * = dst_broker.verifyScopedToken(alloc, tok_revoked.token, "tenant-prod", SCOPE_SECRET_READ, t0 + 20_000) catch |e| {
            if (e == SecretsError.TokenRevoked) still_revoked = true;
        };
        expect(still_revoked);

        let active_dec = dst_broker.verifyAndGetSecret(
            alloc,
            tok_active.token,
            "tenant-prod",
            "service.llm.openai.primary",
            t0 + 20_000,
        )?;
        defer active_dec.deinit();
        expect(std.mem.eql(u8, active_dec.asSlice(), "rotated-secret-payload-value-0002"));

        const stats = dst_broker.tenantStats("tenant-prod");
        expect_eq(stats.secret_count, 12);
        expect_eq(stats.version_count, 18);
        expect_eq(stats.revoked_token_count, 1);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});
