# `@cap/agent-artifact-vault`

Pure-CP, zero-FFI multi-tenant AI Agent **content-addressed artifact vault, multipart streaming upload, byte-range reader, HMAC-SHA256 pre-signed access tokens, and RFC 8878 Zstd (`"AVT1"`) cold archive**.

Built for Capdux / CapClaw / CapCode / CapSurf to move large artifacts (code patch bundles, PDF/HTML reports, DOM screenshots, TTS audio clips, logs, and IM attachments) completely out of LLM context windows and Actor hot memory.

## Key Capabilities

1. **SHA-256 Content-Addressed Storage (CAS) & Auto RFC 8878 Zstd Compression**
   - Every payload is hashed with `std.crypto.hash.sha2.Sha256` and stored in a ref-counted Blob pool.
   - Identical content across objects or tenants shares a single underlying Blob while preserving strict per-tenant metadata & namespace isolation.
   - `CompressionMode.Auto` runs RFC 8878 Zstd via `cap:pack` only when payload size meets `compression_min_bytes` and achieves at least `compression_min_savings_bytes`; incompressible payloads (JPEG/Opus/ZIP) remain `StorageEncoding.Raw`.
   - Every read verifies the SHA-256 digest of the materialized payload (`BlobCorrupted` protection).

2. **Hard Multi-Tenant Quotas, WORM Immutability, TTL Lifecycle & Refcount GC**
   - `setTenantQuota` enforces strict per-tenant byte and object caps upfront (`TenantQuotaExceeded`).
   - `immutable = true` (or `setArtifactImmutable`) locks artifacts against overwrite and manual deletion (`ArtifactImmutable`).
   - `sweepExpired(now_ms)` reclaims expired mutable objects, releases logical tenant quota, and decrements Blob refcounts.
   - `gcUnreferencedBlobs()` frees all zero-refcount Blobs and reports exact reclaimed bytes.

3. **Multipart Streaming Upload & Byte-Range Reads**
   - `beginMultipart` -> `uploadPart` (out-of-order & part overwrite safe) -> `completeMultipart` / `abortMultipart`.
   - `readRange(alloc, tenant_id, artifact_id, offset, len, now_ms)` slices `Raw` blobs directly without whole-payload allocation and extracts exact byte ranges from `Zstd` blobs with strict bounds validation (`InvalidByteRange`).

4. **HMAC-SHA256 Pre-Signed Time-Limited Access Tokens**
   - `signAccessToken` / `verifyAccessToken` / `getArtifactWithToken` bind `(tenant_id, artifact_id, permission, expires_at_ms, nonce)` using `std.crypto.auth.hmac.sha2.HmacSha256` and constant-time comparison (`constantTimeEql`).
   - Rejects forged signatures (`InvalidTokenSignature`), expired tokens (`TokenExpired`), cross-tenant misuse (`TokenTenantMismatch`), cross-artifact misuse (`TokenArtifactMismatch`), and insufficient permissions (`TokenPermissionDenied`).
   - Signing secrets are zeroized via `std.crypto.secureZero` on `rotateSigningSecret` and `deinit()`.

5. **RFC 8878 Zstd (`"AVT1"`) Cold Archive & Lossless Restore**
   - 36-byte `"AVT1"` self-verifying frame with dual FNV-1a64 checksums (raw + full-frame) compressed via `cap:pack`.
   - Supports full (`exportArchive`) and single-tenant (`exportTenantArchive`) export, single-bit tamper detection (`ChecksumMismatch`), and atomic cross-instance restore (`importArchive`).

## Quick Start

```cp
const std = @import("std");
import {
    ArtifactVault,
    PutArtifactInput,
    SignTokenInput,
    TenantQuotaInput,
} from "@cap/agent-artifact-vault";

pub fn example(alloc: std.mem.Allocator): void! {
    let vault = ArtifactVault.init(alloc)?;
    defer vault.deinit();

    vault.setTenantQuota(TenantQuotaInput {
        tenant_id: "org_capcode",
        max_bytes: 64 * 1024 * 1024,
        max_objects: 2_048,
    })?;

    const tags: [2][]const u8 = .{ "report", "html" };
    let meta = vault.putArtifact(alloc, PutArtifactInput {
        tenant_id: "org_capcode",
        artifact_id: "eval_001",
        filename: "report.html",
        content_type: "text/html",
        payload: "<html><body>Eval Report</body></html>",
        tags: &tags,
        ttl_ms: 3_600_000,
        now_ms: 1_700_000_000_000,
    })?;
    defer meta.deinit();

    // Issue a 5-minute read-only pre-signed token
    const token = vault.signAccessToken(alloc, SignTokenInput {
        tenant_id: "org_capcode",
        artifact_id: "eval_001",
        permission: .Read,
        ttl_ms: 300_000,
        now_ms: 1_700_000_000_000,
    })?;
    defer alloc.free(token);

    // Download via token verification
    let payload = vault.getArtifactWithToken(
        alloc,
        token,
        "org_capcode",
        "eval_001",
        1_700_000_010_000,
    )?;
    defer payload.deinit();
}
```

## Exported Symbols

- **Constants**: `AVT_MAGIC`, `AVT_VERSION`, `AVT_HEADER_SIZE`, `AVT_FLAG_ZSTD`, `TOKEN_PREFIX`, `DEFAULT_*`
- **Errors & Enums**: `ArtifactVaultError`, `StorageEncoding`, `CompressionMode`, `AccessPermission`
- **Core Engine**: `ArtifactVault` (`init`, `initWithConfig`, `deinit`, `rotateSigningSecret`, `setTenantQuota`, `getTenantUsage`, `putArtifact`, `headArtifact`, `getArtifact`, `readRange`, `setArtifactImmutable`, `deleteArtifact`, `listArtifactsByTenant`, `sweepExpired`, `gcUnreferencedBlobs`, `beginMultipart`, `uploadPart`, `getMultipartStatus`, `completeMultipart`, `abortMultipart`, `signAccessToken`, `verifyAccessToken`, `getArtifactWithToken`, `stats`, `renderMarkdownReport`, `exportArchive`, `exportTenantArchive`, `importArchive`)
- **Utilities**: `computeFnv1a64`, `computeSha256Hex`, `computeHmacSha256Hex`, `constantTimeEql`, `hasPermission`, `inspectArchiveHeader`

## Verification

```bash
cap test -m cap/test/testCapAgentArtifactVault.cp
```
