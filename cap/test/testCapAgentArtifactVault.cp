// Comprehensive end-to-end test suite for @cap/agent-artifact-vault
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. SHA-256 content-addressed deduplication (ref-counted shared Blob across objects &
//      tenants), auto RFC 8878 Zstd compression (compressible vs incompressible payloads),
//      savings telemetry, tag filtering, and strict tenant namespace isolation
//   2. Hard per-tenant byte/object quotas (`TenantQuotaExceeded`), WORM `immutable`
//      delete/overwrite protection (`ArtifactImmutable`), TTL expiration sweep
//      (`sweepExpired`), and exact zero-refcount `gcUnreferencedBlobs` reclamation
//   3. Multipart streaming upload (`beginMultipart` / out-of-order & overwrite `uploadPart`
//      / `completeMultipart` / `abortMultipart`) and `readRange` byte-range reads
//      (both Raw zero-whole-object slicing and Zstd range extraction + bounds checks)
//   4. HMAC-SHA256 pre-signed time-limited access tokens (`signAccessToken` /
//      `verifyAccessToken` / `getArtifactWithToken`): valid pass, tamper rejection
//      (`InvalidTokenSignature`), expiry rejection (`TokenExpired`), cross-tenant
//      (`TokenTenantMismatch`), cross-artifact (`TokenArtifactMismatch`), insufficient
//      permission (`TokenPermissionDenied`), and secret rotation invalidation
//   5. RFC 8878 Zstd ("AVT1") cold archive compression, single-bit tamper detection
//      (`ChecksumMismatch`), full & single-tenant export, cross-instance lossless cold
//      restore, Markdown operational report, and real compression ratio output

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
    constantTimeEql,
    hasPermission,
    inspectArchiveHeader,
} from "@cap/agent-artifact-vault";

// ============================================================================
// Scenario 1: SHA-256 CAS Dedup, Auto Zstd Compression & Tenant Isolation
// ============================================================================

test("1. @cap/agent-artifact-vault — SHA-256 CAS dedup, auto Zstd compression & tenant isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let vault = ArtifactVault.init(alloc)?;
        defer vault.deinit();

        // Build a highly compressible ~8 KiB HTML/log report payload
        let report_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer report_buf.deinit(alloc);
        let r: usize = 0;
        while (r < 64) {
            report_buf.appendSlice(
                alloc,
                "<tr><td>agent-task-2026</td><td>PASS</td><td>Deterministic pure-CP artifact payload line for Zstd compression verification.</td></tr>\n",
            ) catch return error.OutOfMemory;
            r += 1;
        }
        const report_bytes = report_buf.items;
        const expected_sha = computeSha256Hex(report_bytes);

        // Tenant A stores first copy (must compress with Zstd and store 1 unique blob)
        const tags_a: [2][]const u8 = .{ "report", "html" };
        let m1 = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_alpha",
            artifact_id: "report_v1",
            filename: "eval_report.html",
            content_type: "text/html",
            payload: report_bytes,
            tags: &tags_a,
            metadata_json: "{\"run\":\"batch-114\"}",
            now_ms: 1_000,
        })?;
        defer m1.deinit();

        expect(std.mem.eql(u8, &m1.sha256_hex, &expected_sha));
        expect_eq(m1.encoding, StorageEncoding.Zstd);
        expect(m1.stored_size < m1.raw_size);
        expect(!m1.deduplicated);
        expect_eq(m1.blob_ref_count, 1);

        // Tenant A stores second artifact with identical content -> CAS dedup hit (ref_count = 2)
        let m2 = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_alpha",
            artifact_id: "report_backup",
            filename: "eval_report_copy.html",
            content_type: "text/html",
            payload: report_bytes,
            tags: &tags_a,
            now_ms: 2_000,
        })?;
        defer m2.deinit();

        expect(m2.deduplicated);
        expect_eq(m2.blob_ref_count, 2);
        expect(std.mem.eql(u8, &m2.sha256_hex, &expected_sha));

        // Tenant B stores identical content -> shares underlying CAS blob (ref_count = 3),
        // while metadata & namespace remain strictly isolated per tenant
        let m3 = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_beta",
            artifact_id: "beta_report",
            filename: "beta.html",
            content_type: "text/html",
            payload: report_bytes,
            now_ms: 3_000,
        })?;
        defer m3.deinit();

        expect(m3.deduplicated);
        expect_eq(m3.blob_ref_count, 3);

        // Tenant B must NOT be able to read Tenant A's artifact_id
        let cross_err = vault.getArtifact(alloc, "tenant_beta", "report_v1", 3_500);
        expect(std.meta.isError(cross_err));

        // Verify incompressible pseudo-random bytes stay StorageEncoding.Raw in Auto mode
        let rand_buf: [512]u8 = undefined;
        let x: u64 = 0x9e3779b97f4a7c15;
        let bi: usize = 0;
        while (bi < rand_buf.len) {
            x = x *% 6364136223846793005 +% 1442695040888963407;
            rand_buf[bi] = @truncate(x >> 56);
            bi += 1;
        }
        let m_raw = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_alpha",
            artifact_id: "audio_frame",
            filename: "tts_clip.opus",
            content_type: "audio/opus",
            payload: &rand_buf,
            compression_mode: .Auto,
            now_ms: 4_000,
        })?;
        defer m_raw.deinit();
        expect_eq(m_raw.encoding, StorageEncoding.Raw);
        expect_eq(m_raw.stored_size, 512);

        // Read back compressed artifact and verify exact byte-for-byte match
        let fetched = vault.getArtifact(alloc, "tenant_alpha", "report_v1", 4_500)?;
        defer fetched.deinit();
        expect(std.mem.eql(u8, fetched.data, report_bytes));

        // Tag filtering returns only matching objects in tenant_alpha
        let tagged = vault.listArtifactsByTenant(alloc, "tenant_alpha", "html", 4_500)?;
        defer tagged.deinit();
        expect_eq(tagged.items.len, 2);

        // Verify savings telemetry (dedup_saved_bytes + compression_saved_bytes)
        const st = vault.stats();
        expect_eq(st.total_tenants, 2);
        expect_eq(st.total_artifacts, 4);
        expect_eq(st.live_blobs, 2);
        expect_eq(st.dedup_hits, 2);
        expect(st.dedup_saved_bytes >= @as(u64, @intCast(report_bytes.len * 2)));
        expect(st.compression_saved_bytes > 0);
        expect(st.total_saved_bytes > st.dedup_saved_bytes);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 2: Hard Tenant Quotas, Immutability, TTL Sweep & Refcount GC
// ============================================================================

test("2. @cap/agent-artifact-vault — Hard tenant quotas, immutable WORM, TTL sweep & refcount GC", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let vault = ArtifactVault.init(alloc)?;
        defer vault.deinit();

        // Set strict quota for tenant_strict: max 1024 bytes, max 2 objects
        vault.setTenantQuota(TenantQuotaInput {
            tenant_id: "tenant_strict",
            max_bytes: 1024,
            max_objects: 2,
        })?;

        let payload_a: [400]u8 = undefined;
        @memset(&payload_a, 'A');
        let payload_b: [400]u8 = undefined;
        @memset(&payload_b, 'B');
        let payload_c: [400]u8 = undefined;
        @memset(&payload_c, 'C');

        // Object 1: immutable WORM artifact (400B, no TTL)
        let m1 = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_strict",
            artifact_id: "audit_lock",
            payload: &payload_a,
            immutable: true,
            now_ms: 10_000,
        })?;
        defer m1.deinit();
        expect(m1.immutable);

        // Object 2: mutable artifact with 5,000ms TTL (400B -> total 800B, 2 objects)
        let m2 = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_strict",
            artifact_id: "temp_shot",
            payload: &payload_b,
            ttl_ms: 5_000,
            now_ms: 10_000,
        })?;
        defer m2.deinit();
        expect_eq(m2.expires_at_ms, 15_000);

        // Object 3 exceeds object-count quota (max_objects = 2) -> TenantQuotaExceeded
        const obj_quota_err = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_strict",
            artifact_id: "obj_three",
            payload: "tiny",
            now_ms: 11_000,
        });
        expect(obj_quota_err == ArtifactVaultError.TenantQuotaExceeded);

        // Raise object count cap to 5, test byte quota (800 + 400 = 1200 > 1024) -> TenantQuotaExceeded
        vault.setTenantQuota(TenantQuotaInput {
            tenant_id: "tenant_strict",
            max_bytes: 1024,
            max_objects: 5,
        })?;
        const byte_quota_err = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_strict",
            artifact_id: "too_many_bytes",
            payload: &payload_c,
            now_ms: 11_000,
        });
        expect(byte_quota_err == ArtifactVaultError.TenantQuotaExceeded);

        // Immutable WORM artifact cannot be deleted or overwritten
        const del_imm_err = vault.deleteArtifact("tenant_strict", "audit_lock");
        expect(del_imm_err == ArtifactVaultError.ArtifactImmutable);

        const ovw_imm_err = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_strict",
            artifact_id: "audit_lock",
            payload: "tampered",
            overwrite: true,
            now_ms: 12_000,
        });
        expect(ovw_imm_err == ArtifactVaultError.ArtifactImmutable);

        // Before TTL expiry (t = 14_000), sweepExpired removes nothing
        const sw0 = vault.sweepExpired(14_000);
        expect_eq(sw0.expired_artifacts, 0);

        // After TTL expiry (t = 16_000), temp_shot is swept and its blob ref_count drops to 0
        const sw1 = vault.sweepExpired(16_000);
        expect_eq(sw1.expired_artifacts, 1);
        expect_eq(sw1.freed_logical_bytes, 400);

        // Tenant usage dropped back to 400B / 1 object
        let usage = vault.getTenantUsage(alloc, "tenant_strict")?;
        defer usage.deinit();
        expect_eq(usage.used_logical_bytes, 400);
        expect_eq(usage.object_count, 1);
        expect_eq(usage.immutable_count, 1);

        // Before GC, 1 unreferenced blob remains in blob pool
        const st_pre_gc = vault.stats();
        expect_eq(st_pre_gc.live_blobs, 1);
        expect_eq(st_pre_gc.unreferenced_blobs, 1);

        // Explicit GC reclaims the unreferenced blob cleanly
        const gc = vault.gcUnreferencedBlobs();
        expect_eq(gc.reclaimed_blobs, 1);
        expect_eq(gc.reclaimed_raw_bytes, 400);
        expect_eq(gc.live_blobs, 1);

        const st_post_gc = vault.stats();
        expect_eq(st_post_gc.total_blobs, 1);
        expect_eq(st_post_gc.unreferenced_blobs, 0);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 3: Multipart Streaming Upload & Byte-Range Reads
// ============================================================================

test("3. @cap/agent-artifact-vault — Multipart out-of-order/overwrite upload & byte-range reads", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let vault = ArtifactVault.init(alloc)?;
        defer vault.deinit();

        const mp_tags: [2][]const u8 = .{ "patch", "multipart" };
        const upload_id = vault.beginMultipart(alloc, BeginMultipartInput {
            tenant_id: "tenant_code",
            artifact_id: "patch_bundle_01",
            filename: "fix.diff",
            content_type: "text/x-diff",
            tags: &mp_tags,
            compression_mode: .Disabled,
            now_ms: 1_000,
        })?;
        defer alloc.free(upload_id);

        // Upload parts out of order: part 3, part 1, part 2 (stale), then overwrite part 2
        const r3 = vault.uploadPart(UploadPartInput {
            tenant_id: "tenant_code",
            upload_id: upload_id,
            part_number: 3,
            data: "[PART-3-TAIL-9999]",
            now_ms: 1_100,
        })?;
        expect(!r3.replaced_existing);
        expect_eq(r3.total_parts, 1);

        const r1 = vault.uploadPart(UploadPartInput {
            tenant_id: "tenant_code",
            upload_id: upload_id,
            part_number: 1,
            data: "[PART-1-HEAD-0000]",
            now_ms: 1_200,
        })?;
        expect_eq(r1.total_parts, 2);

        const r2_bad = vault.uploadPart(UploadPartInput {
            tenant_id: "tenant_code",
            upload_id: upload_id,
            part_number: 2,
            data: "[STALE-DATA]",
            now_ms: 1_300,
        })?;
        expect(!r2_bad.replaced_existing);
        expect_eq(r2_bad.total_parts, 3);

        // Overwrite part 2 with corrected bytes
        const r2_good = vault.uploadPart(UploadPartInput {
            tenant_id: "tenant_code",
            upload_id: upload_id,
            part_number: 2,
            data: "[PART-2-MID-55555]",
            now_ms: 1_400,
        })?;
        expect(r2_good.replaced_existing);
        expect_eq(r2_good.total_parts, 3);

        let status = vault.getMultipartStatus(alloc, "tenant_code", upload_id)?;
        defer status.deinit();
        expect_eq(status.part_count, 3);
        expect_eq(status.staged_bytes, 54);

        // Complete multipart -> assembled in ascending part_number order
        let meta = vault.completeMultipart(alloc, CompleteMultipartInput {
            tenant_id: "tenant_code",
            upload_id: upload_id,
            now_ms: 1_500,
        })?;
        defer meta.deinit();

        const expected_full = "[PART-1-HEAD-0000][PART-2-MID-55555][PART-3-TAIL-9999]";
        expect_eq(meta.raw_size, @as(u64, @intCast(expected_full.len)));
        expect_eq(meta.encoding, StorageEncoding.Raw);

        // Byte-range read directly on Raw blob (middle slice = "[PART-2-MID-55555]")
        let range_mid = vault.readRange(alloc, "tenant_code", "patch_bundle_01", 18, 18, 1_600)?;
        defer range_mid.deinit();
        expect_eq(range_mid.offset, 18);
        expect_eq(range_mid.total_size, 54);
        expect(std.mem.eql(u8, range_mid.data, "[PART-2-MID-55555]"));

        // Clamped tail read (requesting 100 bytes from offset 36 returns remaining 18 bytes)
        let range_tail = vault.readRange(alloc, "tenant_code", "patch_bundle_01", 36, 100, 1_600)?;
        defer range_tail.deinit();
        expect(std.mem.eql(u8, range_tail.data, "[PART-3-TAIL-9999]"));

        // Out-of-bounds offset fails with InvalidByteRange
        const oob_err = vault.readRange(alloc, "tenant_code", "patch_bundle_01", 55, 4, 1_600);
        expect(oob_err == ArtifactVaultError.InvalidByteRange);

        // Also verify range read on a Zstd-compressed artifact
        const zstd_payload = "0123456789ABCDEF" ** 40;
        let zm = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_code",
            artifact_id: "zstd_log",
            payload: zstd_payload,
            compression_mode: .AlwaysZstd,
            now_ms: 1_700,
        })?;
        defer zm.deinit();
        expect_eq(zm.encoding, StorageEncoding.Zstd);

        let zrange = vault.readRange(alloc, "tenant_code", "zstd_log", 160, 16, 1_800)?;
        defer zrange.deinit();
        expect(std.mem.eql(u8, zrange.data, "0123456789ABCDEF"));

        // Verify abortMultipart frees staged memory cleanly
        const abort_uid = vault.beginMultipart(alloc, BeginMultipartInput {
            tenant_id: "tenant_code",
            artifact_id: "abandoned_upload",
            now_ms: 2_000,
        })?;
        defer alloc.free(abort_uid);
        * = vault.uploadPart(UploadPartInput {
            tenant_id: "tenant_code",
            upload_id: abort_uid,
            part_number: 1,
            data: "discarded bytes payload",
            now_ms: 2_100,
        })?;
        vault.abortMultipart("tenant_code", abort_uid)?;
        expect_eq(vault.stats().active_uploads, 0);
        expect_eq(vault.stats().multipart_aborted, 1);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 4: HMAC-SHA256 Pre-Signed Time-Limited Access Tokens
// ============================================================================

test("4. @cap/agent-artifact-vault — HMAC-SHA256 pre-signed tokens, anti-tamper & tenant/perm guards", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let vault = ArtifactVault.initWithConfig(alloc, VaultConfig {
            signing_secret: "prod-vault-hmac-secret-2026-xyz",
        })?;
        defer vault.deinit();

        let m = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: "tenant_im",
            artifact_id: "voice_note_42",
            filename: "reply.ogg",
            content_type: "audio/ogg",
            payload: "OggS-simulated-voice-payload-bytes",
            now_ms: 100_000,
        })?;
        defer m.deinit();

        // Issue a Read-only token valid for 60s (expires at 160_000)
        const token = vault.signAccessToken(alloc, SignTokenInput {
            tenant_id: "tenant_im",
            artifact_id: "voice_note_42",
            permission: .Read,
            ttl_ms: 60_000,
            now_ms: 100_000,
        })?;
        defer alloc.free(token);

        // 1) Valid verification & one-shot download via getArtifactWithToken
        let claims = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: token,
            expected_tenant_id: "tenant_im",
            expected_artifact_id: "voice_note_42",
            required_permission: .Read,
            now_ms: 120_000,
        })?;
        defer claims.deinit();
        expect(std.mem.eql(u8, claims.tenant_id, "tenant_im"));
        expect(std.mem.eql(u8, claims.artifact_id, "voice_note_42"));
        expect_eq(claims.permission, AccessPermission.Read);
        expect_eq(claims.expires_at_ms, 160_000);

        let dl = vault.getArtifactWithToken(alloc, token, "tenant_im", "voice_note_42", 125_000)?;
        defer dl.deinit();
        expect(std.mem.eql(u8, dl.data, "OggS-simulated-voice-payload-bytes"));

        // 2) Single-character signature tamper -> InvalidTokenSignature
        let tampered = alloc.alloc(u8, token.len) catch return error.OutOfMemory;
        defer alloc.free(tampered);
        @memcpy(tampered, token);
        tampered[tampered.len - 1] = if (tampered[tampered.len - 1] == 'a') 'b' else 'a';

        const sig_err = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: tampered,
            expected_tenant_id: "tenant_im",
            expected_artifact_id: "voice_note_42",
            required_permission: .Read,
            now_ms: 120_000,
        });
        expect(sig_err == ArtifactVaultError.InvalidTokenSignature);

        // 3) Expired token (now_ms >= 160_000) -> TokenExpired
        const exp_err = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: token,
            expected_tenant_id: "tenant_im",
            expected_artifact_id: "voice_note_42",
            required_permission: .Read,
            now_ms: 160_000,
        });
        expect(exp_err == ArtifactVaultError.TokenExpired);

        // 4) Cross-tenant escalation -> TokenTenantMismatch
        const tenant_err = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: token,
            expected_tenant_id: "tenant_other",
            expected_artifact_id: "voice_note_42",
            required_permission: .Read,
            now_ms: 120_000,
        });
        expect(tenant_err == ArtifactVaultError.TokenTenantMismatch);

        // 5) Cross-artifact misuse -> TokenArtifactMismatch
        const art_err = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: token,
            expected_tenant_id: "tenant_im",
            expected_artifact_id: "other_artifact",
            required_permission: .Read,
            now_ms: 120_000,
        });
        expect(art_err == ArtifactVaultError.TokenArtifactMismatch);

        // 6) Insufficient permission (Read token attempting Delete) -> TokenPermissionDenied
        const perm_err = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: token,
            expected_tenant_id: "tenant_im",
            expected_artifact_id: "voice_note_42",
            required_permission: .Delete,
            now_ms: 120_000,
        });
        expect(perm_err == ArtifactVaultError.TokenPermissionDenied);
        expect(!hasPermission(.Read, .Delete));
        expect(hasPermission(.Full, .Delete));

        // 7) Secret rotation invalidates previously issued tokens
        vault.rotateSigningSecret("rotated-secret-2026-v2")?;
        const rot_err = vault.verifyAccessToken(alloc, VerifyTokenInput {
            token: token,
            expected_tenant_id: "tenant_im",
            expected_artifact_id: "voice_note_42",
            required_permission: .Read,
            now_ms: 120_000,
        });
        expect(rot_err == ArtifactVaultError.InvalidTokenSignature);
        expect(constantTimeEql("abc", "abc"));
        expect(!constantTimeEql("abc", "abd"));
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("AVT1") Cold Archive, Tamper Detection & Restore
// ============================================================================

test("5. @cap/agent-artifact-vault — AVT1 Zstd cold archive, single-bit tamper detection & lossless restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let src = ArtifactVault.init(alloc)?;
        defer src.deinit();

        // Populate multiple tenants with realistic repetitive JSON/Markdown artifacts
        let big_doc: std.ArrayListUnmanaged(u8) = .empty;
        defer big_doc.deinit(alloc);
        let k: usize = 0;
        while (k < 80) {
            big_doc.appendSlice(
                alloc,
                "{\"agent\":\"capcode\",\"step\":42,\"status\":\"ok\",\"diff\":\"@@ -12,4 +12,8 @@ pure-cp zero-ffi artifact vault\"}\n",
            ) catch return error.OutOfMemory;
            k += 1;
        }

        const t1_tags: [2][]const u8 = .{ "diff", "release" };
        let a1 = src.putArtifact(alloc, PutArtifactInput {
            tenant_id: "org_capdux",
            artifact_id: "patch_001",
            filename: "patch_001.jsonl",
            content_type: "application/x-ndjson",
            payload: big_doc.items,
            tags: &t1_tags,
            immutable: true,
            now_ms: 50_000,
        })?;
        defer a1.deinit();

        let a2 = src.putArtifact(alloc, PutArtifactInput {
            tenant_id: "org_capdux",
            artifact_id: "patch_002_dup",
            filename: "patch_002.jsonl",
            content_type: "application/x-ndjson",
            payload: big_doc.items,
            tags: &t1_tags,
            now_ms: 51_000,
        })?;
        defer a2.deinit();

        let a3 = src.putArtifact(alloc, PutArtifactInput {
            tenant_id: "org_capsurf",
            artifact_id: "dom_snapshot",
            filename: "page.html",
            content_type: "text/html",
            payload: "<html><body><h1>CapSurf Snapshot</h1><p>Isolated tenant payload</p></body></html>",
            now_ms: 52_000,
        })?;
        defer a3.deinit();

        // Render Markdown report
        const md = src.renderMarkdownReport(alloc)?;
        defer alloc.free(md);
        expect(std.mem.indexOf(u8, md, "# Agent Artifact Vault Report") != null);
        expect(std.mem.indexOf(u8, md, "org_capdux") != null);

        // Export full "AVT1" Zstd archive
        const full_archive = src.exportArchive(alloc)?;
        defer alloc.free(full_archive);

        const hdr = inspectArchiveHeader(full_archive)?;
        expect(std.mem.eql(u8, full_archive[0..4], AVT_MAGIC));
        expect(full_archive.len >= AVT_HEADER_SIZE);
        expect(hdr.compressed_len < hdr.raw_len);

        const ratio_pct = (@as(f64, @floatFromInt(full_archive.len)) * 100.0) /
            @as(f64, @floatFromInt(hdr.raw_len));
        std.debug.print(
            "[AVT1] full archive raw={d}B -> frame={d}B (compressed={d}B, ratio={d:.1}%)\n",
            .{ hdr.raw_len, full_archive.len, hdr.compressed_len, ratio_pct },
        );

        // Single-bit tamper detection -> ChecksumMismatch
        let tampered = alloc.alloc(u8, full_archive.len) catch return error.OutOfMemory;
        defer alloc.free(tampered);
        @memcpy(tampered, full_archive);
        tampered[AVT_HEADER_SIZE + 3] ^= 0x01;

        let dst_bad = ArtifactVault.init(alloc)?;
        defer dst_bad.deinit();
        const tamper_err = dst_bad.importArchive(tampered);
        expect(tamper_err == ArtifactVaultError.ChecksumMismatch);
        expect_eq(dst_bad.stats().total_artifacts, 0);

        // Lossless full restore into fresh vault instance
        let dst_full = ArtifactVault.init(alloc)?;
        defer dst_full.deinit();
        const rep_full = dst_full.importArchive(full_archive)?;
        expect_eq(rep_full.tenants_imported, 2);
        expect_eq(rep_full.blobs_imported, 2);
        expect_eq(rep_full.artifacts_imported, 3);

        let restored1 = dst_full.getArtifact(alloc, "org_capdux", "patch_001", 60_000)?;
        defer restored1.deinit();
        expect(std.mem.eql(u8, restored1.data, big_doc.items));
        expect(restored1.meta.immutable);
        expect_eq(restored1.meta.blob_ref_count, 2);

        let restored3 = dst_full.getArtifact(alloc, "org_capsurf", "dom_snapshot", 60_000)?;
        defer restored3.deinit();
        expect(std.mem.eql(
            u8,
            restored3.data,
            "<html><body><h1>CapSurf Snapshot</h1><p>Isolated tenant payload</p></body></html>",
        ));

        // Single-tenant export restores ONLY org_capsurf without leaking org_capdux
        const tenant_archive = src.exportTenantArchive(alloc, "org_capsurf")?;
        defer alloc.free(tenant_archive);

        let dst_tenant = ArtifactVault.init(alloc)?;
        defer dst_tenant.deinit();
        const rep_tenant = dst_tenant.importArchive(tenant_archive)?;
        expect_eq(rep_tenant.tenants_imported, 1);
        expect_eq(rep_tenant.blobs_imported, 1);
        expect_eq(rep_tenant.artifacts_imported, 1);

        const leak_check = dst_tenant.headArtifact(alloc, "org_capdux", "patch_001", 60_000);
        expect(leak_check == ArtifactVaultError.ArtifactNotFound);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});
