# `@cap/agent-cron-scheduler`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 多租户 AI Agent **主动心跳、5 段 POSIX Cron 定时唤醒与防惊群调度引擎**。

专为 CapClaw（主动型定时任务/晨报/监控/提醒）与 Capdux 万级休眠 Actor 的高并发唤醒调度而设计。

## 核心能力

- **纯 CP 5 段 POSIX Cron 解析与精确历法引擎**（`parseCronExpr` / `nextCronFireEpochSec` / `nextCronFireEpochMs`）：
  - 完整支持 `*`、`*/step`、`a-b`、`a-b/step`、`a,b,c`、`a/step` 及标准预设宏（`@hourly`、`@daily`、`@midnight`、`@weekly`、`@monthly`、`@yearly`、`@annually`）。
  - 基于 Howard Hinnant O(1) 格里高利历法算法，精确处理闰年（含 2 月 29 日）、大小月、星期（`0`/`7` 均为周日）及任务级固定时区偏移（`tz_offset_minutes`）。
- **确定性防惊群抖动**（`computeDeterministicJitterMs`）：
  - 基于 `(tenant_id, job_id, scheduled_epoch_ms)` 的 FNV-1a64 + SplitMix64 雪崩哈希，将整点（如上万租户同时配置的 `0 9 * * *` 晨报）平滑打散到 `[0, jitter_max_ms]` 窗口内，彻底消除整点 LLM API 与 CPU 惊群尖峰。
- **三种调度模式与错失触发补偿策略**：
  - 支持 `Cron` 定时、`Interval` 固定间隔心跳与 `OneShot` 一次性延迟提醒（触发后自动完结）。
  - 三种 `MisfirePolicy`：`Skip`（跳过过期）、`CoalesceOne`（合并补发一次）、`FireAll`（受 `max_misfire_burst` 上限保护的批量补发）。
- **多租户并发限流、租约防重入、指数退避重试与 DLQ 熔断**：
  - 租户级并发槽位上限（`setTenantConcurrencyLimit`）与任务级 `max_concurrent_runs` 控制。
  - 独占 `lease_token` 防重入与防陈旧 Worker 误确认（`LeaseMismatch` / `LeaseExpired`），`reclaimExpiredLeases` 自动回收超时租约。
  - 失败指数退避重试（`failRun`），重试耗尽转入死信队列（`listDeadLetters` / `replayDeadLetter` / `purgeDeadLetter`），连续失败超限自动触发 `CircuitOpen` 熔断暂停。
- **RFC 8878 Zstd (`"CRN1"`) 调度表归档与冷恢复**：
  - 基于 `cap:pack` 的 36 字节双 FNV-1a64 自校验 `"CRN1"` 归档帧。
  - 支持全量（`exportArchive`）与单租户（`exportTenantArchive`）导出、单比特篡改检测（`ChecksumMismatch`）及原子化冷恢复（`importArchive`）。

## 快速上手

```cp
const std = @import("std");
import {
    CronSchedulerHub,
    CronJobConfig,
    MisfirePolicy,
} from "@cap/agent-cron-scheduler";

pub fn example(alloc: std.mem.Allocator): void! {
    let hub = CronSchedulerHub.init(alloc);
    defer hub.deinit();

    const now_ms: i64 = 1_767_225_600_000; // 2026-01-01T00:00:00Z

    // 注册 UTC+8 每天 09:00 晨报任务，开启 60 秒确定性防惊群抖动
    hub.registerCronJob(CronJobConfig {
        tenant_id: "tenant-acme",
        job_id: "morning-briefing",
        agent_id: "agent-exec-assistant",
        cron_expr: "0 9 * * *",
        payload: "{\"kind\":\"morning_briefing\"}",
        tz_offset_minutes: 480,
        jitter_max_ms: 60_000,
        misfire_policy: .CoalesceOne,
        now_ms: now_ms,
    })?;

    // 在 2026-01-01T01:01:00Z (UTC+8 09:01) 轮询到期任务
    let batch = hub.pollDueRuns(alloc, now_ms + 3_660_000, 64)?;
    defer batch.deinit();

    let i: usize = 0;
    while (i < batch.len()) {
        const lease = batch.items[i];
        hub.completeRun(lease.tenant_id, lease.run_id, lease.lease_token, now_ms + 3_661_000)?;
        i += 1;
    }

    // 导出 Zstd "CRN1" 调度表归档
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
}
```

## 许可证

MIT
