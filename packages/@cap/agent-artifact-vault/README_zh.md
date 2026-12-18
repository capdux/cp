# `@cap/agent-artifact-vault`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 的多租户 AI Agent **内容寻址制品库、分片流式存取、预签名下载令牌与 RFC 8878 Zstd（`"AVT1"`）冷归档引擎**。

专为 Capdux / CapClaw / CapCode / CapSurf 的大制品管理（代码补丁包、PDF/HTML 报告、网页截图、TTS 音频、日志与 IM 附件）打造，将大负载彻底移出大模型上下文窗口与 Actor 热内存。

## 核心能力

1. **SHA-256 内容寻址去重（CAS）+ 自动 RFC 8878 Zstd 压缩**
   - 所有二进制载荷基于 `std.crypto.hash.sha2.Sha256` 计算 64 字符十六进制摘要，并在引用计数 Blob 池中自动去重。
   - 同租户多对象或跨租户的相同内容共享唯一底层 Blob，同时保持严格的多租户元数据与命名空间隔离。
   - `CompressionMode.Auto` 自动通过 `cap:pack` 尝试 RFC 8878 Zstd 压缩，仅当压缩收益 ≥ `compression_min_savings_bytes` 时以 `StorageEncoding.Zstd` 落盘，不可压缩二进制（JPEG/Opus/ZIP）保持 `StorageEncoding.Raw`。
   - 每次读取均校验还原数据的 SHA-256 完整性（防静默损坏 `BlobCorrupted`）。

2. **多租户硬配额 + WORM 只读保护 + TTL 过期清理 + 引用计数 GC**
   - `setTenantQuota` 严格拦截超额字节与超额对象数写入（`TenantQuotaExceeded`）。
   - `immutable = true`（或 `setArtifactImmutable`）开启只读锁定，防止覆盖或手动误删（`ArtifactImmutable`）。
   - `sweepExpired(now_ms)` 扫描清理已过期可变制品，归还租户逻辑配额并递减 Blob 引用计数。
   - `gcUnreferencedBlobs()` 精准回收全部 `ref_count == 0` 的无引用 Blob 并统计释放字节数。

3. **分片流式上传（Multipart）与范围读取（Byte Range Read）**
   - 完整支持 `beginMultipart` -> `uploadPart`（乱序上传安全、同 `part_number` 覆盖安全）-> `completeMultipart` / `abortMultipart`。
   - `readRange(alloc, tenant_id, artifact_id, offset, len, now_ms)` 对 `Raw` Blob 直接切片拷贝（零整包加载），对 `Zstd` Blob 按需解压精准切片，并严格校验越界（`InvalidByteRange`）。

4. **HMAC-SHA256 预签名限时访问令牌**
   - `signAccessToken` / `verifyAccessToken` / `getArtifactWithToken` 基于 `std.crypto.auth.hmac.sha2.HmacSha256` 与恒定时间比对（`constantTimeEql`），绑定 `(tenant_id, artifact_id, permission, expires_at_ms, nonce)`。
   - 自动拦截签名篡改（`InvalidTokenSignature`）、超时过期（`TokenExpired`）、跨租户越权（`TokenTenantMismatch`）、跨制品滥用（`TokenArtifactMismatch`）以及权限不足（`TokenPermissionDenied`）。
   - 密钥轮换（`rotateSigningSecret`）与析构时全面调用 `std.crypto.secureZero` 安全清零内存。

5. **RFC 8878 Zstd（`"AVT1"`）冷归档与无损恢复**
   - 36 字节 `"AVT1"` 自校验帧头 + 原始/整帧双 FNV-1a64 校验和 + `cap:pack` Zstd 压缩。
   - 支持全量导出（`exportArchive`）与单租户隔离导出（`exportTenantArchive`）、单比特篡改检测（`ChecksumMismatch`）以及跨实例原子无损冷恢复（`importArchive`）。

## 快速上手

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

    // 签发 5 分钟只读预签名令牌
    const token = vault.signAccessToken(alloc, SignTokenInput {
        tenant_id: "org_capcode",
        artifact_id: "eval_001",
        permission: .Read,
        ttl_ms: 300_000,
        now_ms: 1_700_000_000_000,
    })?;
    defer alloc.free(token);

    // 验签并读取制品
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

## 运行验收测试

```bash
cap test -m cap/test/testCapAgentArtifactVault.cp
```
