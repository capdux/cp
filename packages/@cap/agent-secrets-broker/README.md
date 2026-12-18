# `@cap/agent-secrets-broker`

Pure-CP, zero-FFI, deterministic `~init()` / `deinit()` RAII multi-tenant secrets envelope broker with HKDF-SHA256 per-tenant DEK derivation, ChaCha20-Poly1305 AEAD encryption, zero-downtime dual-version secret rotation, short-lived least-privilege HMAC-SHA256 capability tokens, and RFC 8878 Zstd (`"SEC1"`) ciphertext-only vault archiving.

## Core Capabilities

1. **Tenant-Isolated Envelope Encryption (`SecretsBroker`)**
   - Uses Zig 0.17 native `std.crypto.kdf.hkdf.HkdfSha256` to derive an independent 32-byte Data Encryption Key (DEK) per `tenant_id` (`info = "cap:secrets:dek:v1:" + tenant_id`) and domain-separated 32-byte token signing keys (`info = "cap:secrets:tok:v1:" + tenant_id`).
   - Encrypts every secret version via `std.crypto.aead.chacha_poly.ChaCha20Poly1305` with `AAD = tenant_id + ":" + secret_name + ":v" + version`. No plaintext is ever stored in broker memory or exported archives.
   - Deterministically wipes all master keys, salts, nonces, tags, ciphertexts, and decrypted buffers with `std.crypto.secureZero` inside `~init()` / `deinit()`.
2. **Zero-Downtime Dual-Version Secret Rotation (`putSecret` / `rotateSecret` / `getSecret` / `getSecretVersion` / `pruneExpiredVersions`)**
   - `rotateSecret` creates `version + 1` and assigns `retire_at_ms = now_ms + grace_window_ms` to the previous active version.
   - During the grace window, callers can read either the current version (`getSecret`) or a specific prior version (`getSecretVersion`). Once `now_ms > retire_at_ms`, reads fail with `SecretsError.SecretVersionExpired`, and `pruneExpiredVersions` securely zeroes and reclaims expired versions.
3. **Short-Lived Least-Privilege Capability Tokens (`issueScopedToken` / `verifyScopedToken` / `revokeToken` / `revokeTenantTokens` / `verifyAndGetSecret`)**
   - Issues compact, delimiter-injection-safe HMAC-SHA256 tokens (`capsec1.<token_id>.<tenant_hex>.<subject_hex>.<scope_hex>.<iat_hex>.<exp_hex>.<epoch_hex>.<mac_hex>`) scoped to a `u64` capability bitmask (`SCOPE_SECRET_READ`, `SCOPE_SECRET_WRITE`, `SCOPE_SECRET_ROTATE`, etc.).
   - `verifyScopedToken` enforces tenant binding (`TenantMismatch`), branchless constant-time HMAC-SHA256 verification (`InvalidTokenSignature`), TTL expiration (`TokenExpired`), per-token & O(1) tenant-epoch revocation (`TokenRevoked`), and required scope bits (`InsufficientScope`).
4. **RFC 8878 Zstd (`"SEC1"`) Ciphertext-Only Vault Archive (`exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader`)**
   - Encapsulates a 36-byte `"SEC1"` dual FNV-1a self-verifying frame compressed via `cap:pack` containing only ciphertext envelopes, public salts, revocation state, and metadata (zero plaintext bytes).
   - Atomically restores tenant vaults across broker instances sharing the same master key while rejecting tampered frames (`ChecksumMismatch`) or mismatched master keys (`DecryptionFailed`).

## Quick Example

```cp
import {
    SCOPE_SECRET_READ,
    SecretsBrokerConfig,
    IssueTokenRequest,
    SecretsBroker,
} from "@cap/agent-secrets-broker";

let broker = SecretsBroker.init(alloc, "my-32-byte-production-master-key!", SecretsBrokerConfig {})?;
defer broker.deinit();

const now: u64 = 1_700_000_000_000;
* = broker.putSecret("tenant-acme", "openai_api_key", "sk-live-v1-secret", now)?;
* = broker.rotateSecret("tenant-acme", "openai_api_key", "sk-live-v2-secret", now + 10_000, 300_000)?;

let tok = broker.issueScopedToken(alloc, IssueTokenRequest {
    tenant_id: "tenant-acme",
    subject_id: "subagent-researcher",
    scope_mask: SCOPE_SECRET_READ,
    now_ms: now + 15_000,
    ttl_ms: 60_000,
})?;
defer tok.deinit();

let secret = broker.verifyAndGetSecret(alloc, tok.token, "tenant-acme", "openai_api_key", now + 20_000)?;
defer secret.deinit();
// Use secret.asSlice(), automatically zeroized on deinit()
```

## Verification

```bash
cap test -m cap/test/testCapAgentSecretsBroker.cp
```
