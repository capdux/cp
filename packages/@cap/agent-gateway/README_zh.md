# `@cap/agent-gateway`

100% 纯 CP 实现（零 C/FFI、确定性 `~init()` / `deinit()` RAII、`std.heap.DebugAllocator` 零内存泄漏）的多租户 **Agent 渠道网关与会话路由器**。

## 核心能力

- **渠道归一化与 UTF-8 边界安全分片**：
  - 支持 `ChannelKind`（`Slack`、`Discord`、`Telegram`、`WebChat`、`Webhook`、`Cli`）及各平台真实字节上限（Slack 4000B、Discord 2000B、Telegram 4096B、WebChat 16384B）。
  - 提供统一消息信封 `InboundEnvelope` 与 `OutboundEnvelope`。
  - `splitForChannel(alloc, channel, text)` 按平台字节限制精确分片，绝不在 UTF-8 多字节序列（中文、Emoji 等）中间截断。
- **常量时间 Webhook HMAC-SHA256 与 Slack 签名校验**：
  - `verifyWebhookHmacSha256(secret, payload, expected_hex)` 基于 `std.crypto.auth.hmac.sha2.HmacSha256` 与常量时间字节比对，抵御时序侧信道。
  - `verifySlackSignature(secret, timestamp_str, body, sig_v0, now_sec, max_skew_sec)` 校验 Slack `v0=<hex>` 签名并强制防重放时间窗口校验（`ReplayWindowExceeded`）。
- **多租户令牌桶限流与粘性 Actor 会话路由（`GatewayRouter`）**：
  - 按租户独立配置令牌桶限流（`registerTenant`、`RateLimited`），采用无浮点漂移的定点整数计算。
  - 租户级有界幂等去重环（`DuplicateEvent`）。
  - 基于 `(tenant_id, channel, thread_id)` 的粘性 `actor_slot_id` 路由亲和性、`max_sessions` 会话配额隔离（`SessionLimitReached`）及实时租户指标（`getTenantMetrics`）。
- **Zstd 压缩离线死信队列（`DeadLetterQueue`）**：
  - 基于 `cap:pack`（`zstdCompressWithLevel` / `zstdDecompress`）在内存中实时压缩离线/失败的 `OutboundEnvelope` 载荷，显著降低多租户 Capdux 托管内存占用。
  - 支持按租户 FIFO 精确排空 `drainTenant(alloc, tenant_id)`、`totalRawBytes()`、`totalCompressedBytes()` 与确定性 RAII 释放。

## 快速上手

```cp
const std = @import("std");
import {
    ChannelKind,
    InboundEnvelope,
    GatewayRouter,
    DeadLetterQueue,
} from "@cap/agent-gateway";

const alloc = std.heap.page_allocator;

let router = GatewayRouter.init(alloc);
defer router.deinit();

router.registerTenant("acme", 10, 20, 64)?;
const decision = router.routeInbound(InboundEnvelope {
    tenant_id: "acme",
    channel: .Slack,
    channel_user_id: "U12345",
    thread_id: "1700000000.000100",
    message_id: "msg-1",
    text: "将 v2 发布到预发环境",
    timestamp_ms: 1700000000000,
    idempotency_key: "evt-001",
}, 1700000000000)?;
```

## 许可证

MIT
