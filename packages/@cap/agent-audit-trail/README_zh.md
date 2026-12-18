# `@cap/agent-audit-trail`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的企业级多租户 AI Agent **不可篡改 SHA-256 哈希链审计日志与自动脱敏合规归档包** — 为 Capdux 打造。

## 核心特性

- **多租户独立 SHA-256 哈希链（`AuditTrailHub` / `AuditEvent`）**：
  - 基于 Zig 0.17 原生 `std.crypto.hash.sha2.Sha256`（零 C/FFI 依赖），按 `tenant_id` 严格隔离维护独立防篡改链。
  - 每条 `AuditEvent` 加密绑定 `tenant_id`、单调递增 `seq`、`ts_ms`、`category`（`ToolExec` / `CodePatch` / `VaultAccess` / `EgressRelay` / `HitlDecision` / `BudgetEvent` / `AuthEvent`）、`actor_id`、`action`、`summary`、`redacted_count` 与 `prev_hash`。
  - `verifyTenantChain(tenant_id)` 从创世块重算整条链的 SHA-256，任一字节被篡改或序列号断裂立即返回 `AuditError.TamperDetected`；`inspectTenantChain(tenant_id)` 暴露精确的 `VerifyReport`（含 `failed_index`、`failed_seq`、`reason`）。
- **自动凭证脱敏管线（`redactSecrets`）**：
  - 默认开启（`auto_redact = true`），在计算哈希和落盘前自动拦截并脱敏，杜绝审计日志二次泄露租户自有大模型或云凭证。
  - 精准识别并替换 `sk-...`、`sk-ant-...`、`Bearer ...`、`ghp_...`、`github_pat_...`、`AKIA...`、`AIza...`、`xoxb-...` 以及 `api_key=` / `access_token=` / `secret_key=` / `x-api-key:` 等常见密钥片段为 `[REDACTED]`，同时记录 `redacted_count`。
- **多维查询过滤、NDJSON 导出与 Zstd（`"AUD1"`）合规冷归档**：
  - 支持按 `category`、`actor_id`、`action_prefix`、`[from_ts_ms, to_ts_ms]` 与 `limit` 组合过滤查询；支持导出标准 NDJSON（含完整 JSON 字符串转义与 64 位十六进制哈希）。
  - `exportArchive` / `importArchive` 基于 `cap:pack`（RFC 8878 Zstd）将租户审计链打包为 `"AUD1"` 魔数自校验冷归档（36 字节头 + 原始/整帧双 FNV-1a 校验），跨实例恢复时自动重算并校验整条 SHA-256 链完整性。

## 快速上手

```cp
const std = @import("std");
import {
    AuditTrailHub,
    AuditCategory,
    AuditEventInput,
    AuditQuery,
} from "@cap/agent-audit-trail";

const alloc = std.heap.page_allocator;
let hub = AuditTrailHub.init(alloc);
defer hub.deinit();

const seq = hub.recordEvent("tenant-acme", AuditEventInput {
    ts_ms: 1_700_000_000_000,
    category: .EgressRelay,
    actor_id: "agent-coder-01",
    action: "llm.invoke",
    summary: "Sent Authorization: Bearer sk-ant-api03-secret-token-1234567890",
})?;

const report = hub.verifyTenantChain("tenant-acme")?;
let ndjson = hub.exportNdjson(alloc, "tenant-acme", AuditQuery {})?;
defer alloc.free(ndjson);

let archive = hub.exportArchive(alloc, "tenant-acme")?;
defer archive.deinit(alloc);
```

## 许可证

MIT
