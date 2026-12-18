# `@agent/oauthVault`

纯 CP、零 FFI 多租户 **OAuth 2.0 + PKCE（RFC 7636 S256）+ Device Code Flow（RFC 8628）+ ChaCha20-Poly1305 加密令牌金库**，面向用户自带 LLM 订阅凭证（OpenAI/ChatGPT、Anthropic、Google Gemini、GitHub Copilot）。

## 核心能力

- **严格 RFC 3986 编码与授权链接构造**：提供 `percentEncodeRfc3986`、`buildAuthorizeUrl`、主流 Provider 预设 `OAuthProviderPreset`，以及常量时间 State 校验（`generateStateToken`、`verifyStateConstantTime`）。
- **RFC 7636 S256 PKCE 与 RFC 8628 设备码流**：提供 `generatePkceS256`、`computeS256Challenge`、`buildTokenExchangeForm`、`buildRefreshTokenForm`、`buildDeviceCodeForm`、`buildDevicePollForm`、`parseTokenResponseJson`。
- **按租户密码学强隔离**：`TenantTokenVault` 通过 `HKDF-SHA256` 按 `(tenant_id, provider)` 派生独立 256 位密钥（`deriveTenantKey`），使用 `ChaCha20-Poly1305` AEAD 封包（`v1:<nonce_hex>:<ct_tag_hex>`），并在析构与临时缓冲区释放时自动 `std.crypto.secureZero` 清零。
- **确定性 RAII 与零泄漏**：在 `std.heap.DebugAllocator(.{})` 下验证 0 bytes leaked。

## 快速示例

```cp
import { TenantTokenVault, OAuthTokenSet, OAuthProviderPreset } from "@agent/oauthVault";

let vault = TenantTokenVault.init(alloc, master_key_32b)?;
defer vault.deinit();

const sealed = vault.sealTokenForPreset(alloc, "tenant-alpha", OAuthProviderPreset.Anthropic, &token)?;
defer alloc.free(sealed);

let unsealed = vault.unsealTokenForPreset(alloc, "tenant-alpha", OAuthProviderPreset.Anthropic, sealed)?;
defer unsealed.deinit(alloc);
```

## 回归测试

```bash
cap test -m cap/test/testCapOAuthVault.cp
```
