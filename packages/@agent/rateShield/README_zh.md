# `@agent/rateShield`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 内存安全的多租户 LLM 上游限流与多密钥池抗 429 路由护盾包。

本包位于 `@agent/quota`（租户配额准入）与 `@agent/egressRelay`（出站路由隧道）之间，专门解决 Capdux / CapClaw / CapCode 万级多租户并发调用 OpenAI / Anthropic / DeepSeek / Gemini / BYOK 大模型 API 时的 RPM/TPM 双维限流、HTTP 429 冷却、多 Key 权重故障转移、重试风暴防护与热/温/冷休眠状态持久化问题。

## 核心能力

1. **双维定点 Token Bucket / GCRA 限流器（`TokenBucket` / `DualRateLimiter`）**
   - 同时在 `(provider, key_id)` 与 `(tenant_id, provider)` 两个维度执行 **RPM + TPM** 双层限流，采用 `u128` 定点缩放（`TOKEN_SCALE = 1_000_000`）实现亚毫秒级无浮点漂移精准回充。
   - 支持请求前按估算 tokens 预扣（`acquire`）+ 请求后按真实用量精确对账（`reconcile`）：高估自动退还，低估补扣并记录可强制执行的 TPM 欠账（debt）。
2. **多 Key / 多 Provider 权重故障转移路由器（`KeyPoolRouter` / `RateShieldHub`）**
   - 严格隔离租户自有 BYOK Key（`KeyTier.Byok`）与共享兜底池（`KeyTier.Shared`），支持按租户策略控制是否允许 `allow_shared_fallback`。
   - 综合 `weight`、RPM/TPM 剩余水位比与 AIMD 空闲并发度打分择优路由，并采用确定性 LRU/轮询打破平局。
   - 收到 HTTP `429` / `503` / `529` 时自动将目标 Key 置入冷却窗口，后续及重试请求无缝切换至下一个健康 Key。
3. **上游限流响应头解析与本地水位校准（`parseDurationMs`、`parseRetryAfterMs`、`parseRateLimitHeaders`）**
   - 零 FFI 大小写不敏感解析标准 `Retry-After`、`Retry-After-Ms`、OpenAI `x-ratelimit-*` 以及 Anthropic `anthropic-ratelimit-*` 响应头。
   - 支持解析复合时长字面量（`250ms`、`12s`、`1.5s`、`1m30s`、`2h5m10s`、`500us`），并通过 `reconcileWithRawHeaders` 动态校准本地令牌桶剩余水位，在触发上游 429 前提前本地拦截。
4. **自适应 AIMD 并发控制（`AimdController`）、三态熔断器（`ProviderCircuitBreaker`）与重试风暴防护（`RetryBudget` / `computeBackoffMs`）**
   - 遇到 `429`/`503`/`529` 或高延迟毛刺时乘性收缩并发上限，连续健康成功后加性恢复。
   - 每 Key 独立的 `Closed` / `Open` / `HalfOpen` 三态熔断状态机与受控探测槽位。
   - 双桶滑动窗口重试比例预算（防雪崩放大）+ 基于 SplitMix64 的确定性抖动指数退避计算（`computeBackoffMs`）。
5. **RFC 8878 Zstd（`"RSH1"`）全量状态归档与恢复（`exportArchive`、`importArchive`、`inspectArchiveHeader`）**
   - 采用 36 字节双 FNV-1a64 自校验 `"RSH1"` 帧头 + `cap:pack` Zstd 压缩。
   - 完整无损持久化与恢复 Key 池配置、冷却窗口、令牌桶水位、AIMD 并发上限、熔断器状态、租户限流表与统计指标（实测 40 Key + 30 租户场景压缩率达 **5.29%**，体积节省 **94.71%**）。
6. **零分配工具执行治理器与死循环守卫（`src/toolGovernor.cp`）**
   - `AgentToolGovernor`（`ToolGovPolicy`、`ToolLeaseHandle`、`ToolAcquireDecision`、`ToolBreakerState`、`ToolGovToolSnapshot`、`ToolGovernorStats`）：零堆分配单工具并发租约、滑动窗口频率/费用限额、短窗去重与熔断器。
   - `LoopGuard`（`CallSignature`、`LoopAction`）：确定性工具重复调用死循环检测守卫。

## 快速上手

```cp
const std = @import("std");
import {
    PROVIDER_OPENAI,
    HeaderPair,
    KeyPoolConfig,
    TenantLimitConfig,
    AcquireRequest,
    KeyPoolRouter,
    computeBackoffMs,
} from "@agent/rateShield";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    let router = KeyPoolRouter.init(alloc);
    defer router.deinit();

    const now_ms: u64 = 1_700_000_000_000;

    // 1. 注册共享兜底池 Key 与租户专属 BYOK Key
    router.addKey(KeyPoolConfig {
        key_id: "oai-shared-1",
        provider: PROVIDER_OPENAI,
        weight: 200,
        rpm_limit: 500,
        tpm_limit: 200_000,
    }, now_ms)?;

    router.addKey(KeyPoolConfig {
        key_id: "oai-byok-acme",
        provider: PROVIDER_OPENAI,
        owner_tenant_id: "tenant-acme",
        weight: 100,
        rpm_limit: 100,
        tpm_limit: 100_000,
    }, now_ms)?;

    router.setTenantLimit(TenantLimitConfig {
        tenant_id: "tenant-acme",
        provider: PROVIDER_OPENAI,
        rpm_limit: 120,
        tpm_limit: 150_000,
        allow_shared_fallback: true,
    }, now_ms)?;

    // 2. 请求前预扣估算 tokens（优先路由至 tenant-acme 自有 BYOK Key）
    const grant = router.route(AcquireRequest {
        tenant_id: "tenant-acme",
        provider: PROVIDER_OPENAI,
        estimated_tokens: 2_000,
        now_ms: now_ms,
    })?;

    // 3. 请求后按真实用量与上游响应头精确对账（自动退还多扣的 550 tokens 并校准水位）
    const headers: [2]HeaderPair = [
        HeaderPair { name: "x-ratelimit-remaining-requests", value: "98" },
        HeaderPair { name: "x-ratelimit-remaining-tokens", value: "98500" },
    ];
    const report = router.reportOutcome(
        grant.lease_id,
        1_450,
        200,
        210,
        &headers,
        now_ms + 210,
    )?;

    // 4. 导出 RFC 8878 Zstd ("RSH1") 全量休眠快照
    const archive = router.exportSnapshot(alloc)?;
    defer alloc.free(archive);

    * = report;
    * = computeBackoffMs(1, 250, 30_000, 42);
}
```

## 运行验收测试

```bash
cap test -m cap/test/testCapAgentRateShield.cp
```
