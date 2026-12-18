# @cap/agent-event-bus

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 多租户 AI Agent **通配符主题事件总线、消费组游标、背压重放与 RFC 8878 Zstd（`"EVB1"`）冷归档引擎**。

作为 **Capdux / CapClaw / CapCode** 的内部异步解耦神经中枢，让各 Agent 引擎、计费账本、审计流水线与可观测模块通过轻量多租户主题事件总线实现零耦合通信。

## 核心特性

1. **AMQP/NATS 风格通配符主题匹配引擎（`matchTopicPattern` / `validateTopic` / `validateTopicPattern`）**
   - 支持 `.` 分隔层级主题（如 `agent.coder.completed`、`billing.usage.recorded`）。
   - 支持 `*` 单段通配（如 `agent.*.completed`）与 `#` 零或多段通配（如 `billing.#`、`#.error`、`a.#.b.*.c`）。
   - 严格校验并拒绝空主题、首尾 `.`、连续 `..`、空白/控制字符、具体主题含通配符及混合通配段（如 `foo*`）。
   - 零堆分配迭代回溯算法，杜绝递归栈溢出风险。

2. **多租户分区事件日志与独立消费组游标（`EventBusHub`）**
   - 严格按 `tenant_id` 物理分区隔离，每租户维护单调递增 64 位偏移量（`1, 2, 3, ...`）与独立 `TenantQuota` 配额。
   - **发布与背压防护（`publish`）**：支持 `idempotency_key` 滑动窗口防重投（重投返回原 `event_seq` 且 `deduplicated = true`），以及按租户硬事件数上限（`TenantQueueFull`）与内存字节上限（`TenantMemoryExceeded`）背压保护。
   - **多消费组独立游标**：`subscribeGroup`、`addGroupPattern`、`removeGroupPattern`、`unsubscribeGroup`、`pollGroup`、`ackGroup`、`seekGroupOffset`（历史事件回放）与 `listGroups`，各消费组互不干扰。
   - **安全日志压缩回收**：`compactAcknowledged` / `compactAllTenants` 计算租户内所有消费组的最小已确认偏移量，安全释放已确认事件堆内存并推进 `floor_offset`。
   - **死信队列（DLQ）与重放**：`nackToDlq` 隔离毒丸事件避免队头阻塞，`listDeadLetters` 查阅失败详情，`replayDeadLetter` 将修复后的事件重新投递回日志。
   - **可观测与运维报表**：`getTenantStats`、`getMetrics` 与 `renderMarkdownReport`（生成 Markdown 租户分区与消费组 Lag 运维报表）。

3. **RFC 8878 Zstd（`"EVB1"`）冷归档与无损恢复**
   - 基于 `cap:pack` `zstdCompressWithLevel`/`zstdDecompress` 与 36 字节双 FNV-1a64 自校验帧头。
   - 支持全量（`exportArchive`）与单租户隐私隔离导出（`exportTenantArchive`）、帧头无解压检查（`inspectArchiveHeader`）、单比特篡改拦截（`ChecksumMismatch`）与跨实例原子无损恢复（`importArchive`），全路径 `DebugAllocator` **0 bytes leaked**。

## 快速示例

```cp
const std = @import("std");
import {
    EventBusHub,
    PublishInput,
    GroupSubscribeInput,
    inspectArchiveHeader,
} from "@cap/agent-event-bus";

pub fn demo(alloc: std.mem.Allocator): void! {
    let hub = EventBusHub.init(alloc)?;
    defer hub.deinit();

    hub.subscribeGroup(GroupSubscribeInput {
        tenant_id: "tenant-alpha",
        group_id: "billing_sink",
        patterns: &.{ "billing.#", "agent.*.completed" },
        now_ms: 1_700_000_000_000,
    })?;

    const r = hub.publish(PublishInput {
        tenant_id: "tenant-alpha",
        topic: "agent.coder.completed",
        payload: "{\"tokens\":4200}",
        idempotency_key: "req-42",
        timestamp_ms: 1_700_000_001_000,
    })?;
    * = r;

    let batch = hub.pollGroup(alloc, "tenant-alpha", "billing_sink", 16, 1_700_000_002_000)?;
    defer batch.deinit();

    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
    const hdr = inspectArchiveHeader(archive)?;
    * = hdr;
}
```

## 许可证

MIT
