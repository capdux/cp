# `@cap/agent-channel-router`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户 AI Agent **全渠道 IM/Web 网关路由与会话绑定引擎**（经 `DebugAllocator` 验证 **0 bytes leaked**）。

## 核心能力

- **全渠道入站归一化与斜杠命令解析（`ChannelKind`、`InboundMessageInput`、`NormalizedEnvelope`、`parseSlashCommand`）**：
  将 Telegram、Discord、Slack、WhatsApp、WebChat、Email、CustomWebhook 等异构入站消息统一归一化为标准信封，并提供零分配斜杠命令解析（支持 `/new`、`/reset`、`/model`、`/stop`、`/status`、自定义 `/cmd` 以及 `@bot` 后缀剥离）。
- **多租户渠道注册、配对码准入与滑动窗口去重（`ChannelRouterHub`）**：
  严格多租户隔离，支持按租户注册渠道端点（`registerChannel`）、DM 准入策略（`Open` / `Pairing` / `AllowlistOnly`）、发送者白名单/黑名单（`allowPeer` / `denyPeer`）、确定性配对码签发与核销（`issuePairingCode` / `redeemPairingCode`），以及滑动窗口 `(channel, account_id, message_id)` 去重防重试风暴（`DuplicateMessage`）。
- **确定性会话粘性路由与热迁移（`routeInbound`、`rebindSession`、`resetSession`、`lookupSession`）**：
  将 `(tenant_id, channel, account_id, peer_id, thread_id)` 确定性映射到稳定的 `agent_session_id`，自动响应 `/reset` 与 `/new` 进行会话轮转，并支持跨 Agent 热迁移重绑。
- **UTF-8 与 Markdown 代码块感知智能分块器（`chunkMessageForChannel`、`chunkMessageWithLimit`）**：
  严格遵循各渠道字节上限（Telegram `4096B`、Discord `2000B`、Slack `3000B`、WhatsApp `4096B`、WebChat `16384B`、Email `65536B`、Webhook `32768B`），绝不截断 UTF-8 多字节字符，优先按段落/换行/空格切分，跨块切分 ```` ``` ```` 代码块时自动闭合前块围栏并在下一块续开语言围栏。
- **出站投递队列、指数退避重试与死信箱（DLQ）**：
  支持幂等入队（`enqueueOutbound`、`enqueueChunkedOutbound`）、到期拉取（`pollDueDeliveries`）、投递确认（`ackDelivery`）、指数退避失败重试（`failDelivery`）、超限自动转入 DLQ 及人工重放（`listDeadLetters`、`replayDeadLetter`、`purgeDeadLetter`）。
- **RFC 8878 Zstd（`"CHR1"`）状态快照归档与冷恢复**：
  支持全量与单租户归档导出/导入（`exportArchive`、`exportTenantArchive`、`importArchive`、`inspectArchiveHeader`），内置 36 字节双 FNV-1a64 自校验帧头、单比特篡改检测（`ChecksumMismatch`）与原子暂存恢复。

## 快速上手

```cp
const std = @import("std");
import {
    ChannelKind,
    DmPolicy,
    ChannelEndpointConfig,
    InboundMessageInput,
    ChannelRouterHub,
    chunkMessageForChannel,
} from "@cap/agent-channel-router";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    let hub = ChannelRouterHub.init(alloc);
    defer hub.deinit();

    // 1. 注册租户的 Telegram 渠道端点（启用 Pairing 配对码策略）
    hub.registerChannel(ChannelEndpointConfig {
        tenant_id: "acme",
        channel: .Telegram,
        account_id: "tg-main",
        default_agent_id: "support-agent",
        dm_policy: .Pairing,
        created_at_ms: 1_700_000_000_000,
    })?;

    // 2. 签发并核销配对码
    let ticket = hub.issuePairingCode(alloc, "acme", .Telegram, "tg-main", "user-42", 1_700_000_000_000, 900_000)?;
    defer ticket.deinit();
    hub.redeemPairingCode("acme", ticket.code, "user-42", 1_700_000_010_000)?;

    // 3. 路由入站消息到确定性会话
    let decision = hub.routeInbound(alloc, InboundMessageInput {
        tenant_id: "acme",
        channel: .Telegram,
        account_id: "tg-main",
        peer_id: "user-42",
        thread_id: "topic-1",
        message_id: "msg-001",
        text: "你好，请帮我查询订单状态",
        timestamp_ms: 1_700_000_020_000,
    })?;
    defer decision.deinit();

    // 4. 按 Discord 2000B 限制智能分块（UTF-8 & ``` 围栏安全）
    let chunks = chunkMessageForChannel(alloc, .Discord, "长文本回复...")?;
    defer chunks.deinit();

    // 5. 导出带防篡改校验的 Zstd ("CHR1") 状态归档
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
}
```
