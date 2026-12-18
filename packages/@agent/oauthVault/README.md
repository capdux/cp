# `@agent/oauthVault`

Pure-CP, zero-FFI multi-tenant **OAuth 2.0 + PKCE (RFC 7636 S256) + Device Code Flow (RFC 8628) + ChaCha20-Poly1305 encrypted token vault** for user-owned LLM subscriptions (OpenAI/ChatGPT, Anthropic, Google Gemini, GitHub Copilot).

## Features

- **Strict RFC 3986 Percent Encoding & Authorize URL Builder**: `percentEncodeRfc3986`, `buildAuthorizeUrl`, `OAuthProviderPreset` presets, and constant-time state verification (`generateStateToken`, `verifyStateConstantTime`).
- **RFC 7636 S256 PKCE & RFC 8628 Device Flow**: `generatePkceS256`, `computeS256Challenge`, `buildTokenExchangeForm`, `buildRefreshTokenForm`, `buildDeviceCodeForm`, `buildDevicePollForm`, `parseTokenResponseJson`.
- **Per-Tenant Cryptographic Isolation**: `TenantTokenVault` derives per-`(tenant_id, provider)` 256-bit keys via `HKDF-SHA256` (`deriveTenantKey`) and seals `OAuthTokenSet` blobs using `ChaCha20-Poly1305` AEAD (`v1:<nonce_hex>:<ct_tag_hex>`), wiping sensitive buffers with `std.crypto.secureZero`.
- **Deterministic RAII & Zero-Leak**: Verified with `std.heap.DebugAllocator(.{})` (0 bytes leaked).

## Quick Example

```cp
import { TenantTokenVault, OAuthTokenSet, OAuthProviderPreset } from "@agent/oauthVault";

let vault = TenantTokenVault.init(alloc, master_key_32b)?;
defer vault.deinit();

const sealed = vault.sealTokenForPreset(alloc, "tenant-alpha", OAuthProviderPreset.Anthropic, &token)?;
defer alloc.free(sealed);

let unsealed = vault.unsealTokenForPreset(alloc, "tenant-alpha", OAuthProviderPreset.Anthropic, sealed)?;
defer unsealed.deinit(alloc);
```

## Verification

```bash
cap test -m cap/test/testCapOAuthVault.cp
```
