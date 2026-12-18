# `@cap/agent-secrets-broker`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户密钥信封托管、零停机双版本轮换、短期最小权限能力令牌签发与 RFC 8878 Zstd (`"SEC1"`) 密文金库归档包。

## 核心能力

1. **租户隔离信封加密（`SecretsBroker`）**
   - 基于 Zig 0.17 原生 `std.crypto.kdf.hkdf.HkdfSha256` 为每个 `tenant_id` 独立派生 32 字节数据加密密钥（DEK，`info = "cap:secrets:dek:v1:" + tenant_id`）及域分离的 32 字节令牌签名密钥（`info = "cap:secrets:tok:v1:" + tenant_id`）。
   - 使用 `std.crypto.aead.chacha_poly.ChaCha20Poly1305`（关联数据 `AAD = tenant_id + ":" + secret_name + ":v" + version`）加密存储每个密钥版本，内存与归档中绝不保留任何明文。
   - `~init()` / `deinit()` 销毁时对主密钥、盐值、Nonce、Tag、密文及解密副本全面调用 `std.crypto.secureZero` 彻底清零。
2. **零停机双版本密钥轮换（`putSecret` / `rotateSecret` / `getSecret` / `getSecretVersion` / `pruneExpiredVersions`）**
   - 轮换时签发 `version + 1` 并为旧版本写入 `retire_at_ms = now_ms + grace_window_ms`。
   - 宽限期内可无感读取最新版（`getSecret`）或指定旧版（`getSecretVersion`）；超过宽限期自动拒绝（`SecretsError.SecretVersionExpired`），并可通过 `pruneExpiredVersions` 彻底清零回收旧版密文。
3. **短期最小权限能力令牌（`issueScopedToken` / `verifyScopedToken` / `revokeToken` / `revokeTenantTokens` / `verifyAndGetSecret`）**
   - 签发紧凑 HMAC-SHA256 自校验令牌（`capsec1.<token_id>.<tenant_hex>.<subject_hex>.<scope_hex>.<iat_hex>.<exp_hex>.<epoch_hex>.<mac_hex>`），携带 `token_id`、`tenant_id`、`subject_id`、`scope_mask: u64`、`iat_ms`、`exp_ms` 与 `token_epoch`。
   - `verifyScopedToken` 严格校验租户归属（`TenantMismatch`）、无分支常量时间 HMAC-SHA256 签名（`InvalidTokenSignature`）、有效期（`TokenExpired`）、单令牌及租户级 Epoch 即时吊销（`TokenRevoked`）与最小权限位（`InsufficientScope`）。
4. **RFC 8878 Zstd (`"SEC1"`) 密文金库归档（`exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader`）**
   - 基于 `cap:pack` 封装 36 字节 `"SEC1"` 双 FNV-1a 自校验帧，仅打包密文信封、公开盐值、吊销状态与元数据（零明文泄露），支持跨实例原子无损恢复并拒绝篡改帧与错误主密钥。

## 快速示例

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
// 使用 secret.asSlice()，deinit() 时自动 secureZero 清零释放
```

## 运行验证

```bash
cap test -m cap/test/testCapAgentSecretsBroker.cp
```
