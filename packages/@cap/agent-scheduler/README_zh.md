# `@cap/agent-scheduler`

100% 纯 CP 实现（零 C/FFI、确定性 `~init()` / `deinit()` RAII、`std.heap.DebugAllocator` 零内存泄漏）的多租户 **Agent 定时 Cron / 心跳 / 延迟任务调度器**。

## 核心能力

- **5 字段 Cron 表达式解析与位掩码求值器（`CronExpr`）**：
  - 完整支持标准 5 字段 Cron（`minute hour dom month dow`）：通配符 `*`、精确值、范围 `a-b`、步长 `*/n` 与 `a-b/n` 以及逗号列表 `1,15,30`（周日同时兼容 `0` 与 `7`）。
  - 极紧凑位掩码存储（`u64` 分钟、`u32` 小时、`u32` 日、`u16` 月、`u8` 星期）。
  - 纯整数闰年精确 UTC 公历日历算术（`epochToUtc`、`utcToEpoch`、`matchesUtc`、`nextFireAfter`），支持按字段快进跳过多年闰日（如 `2024-02-29` 及 `2096 -> 2104`）。
- **多租户心跳与延迟任务调度器（`AgentScheduler`）**：
  - 原生支持 `Cron`、`Interval`、`OneShot` 三类任务（`addCronJob`、`addIntervalJob`、`addOneShotJob`）。
  - 确定性 FNV-1a 防惊群抖动算法（`computeJitterSec(tenant_id, job_id, run_count, jitter_max_sec)`），避免上万租户在 `:00` 整点同时冲击 LLM API。
  - 完整生命周期与租户隔离：`pauseJob`、`resumeJob`、`cancelJob`、`cancelTenantJobs(tenant_id)`。
  - 确定性 `pollDue(alloc, now_sec, max_batch)` 按 `(next_run_sec, tenant_id, job_id)` 升序触发，支持 `coalesce_missed` 漏触发合并防风暴，并自动禁用已完成的 `OneShot` 任务。
- **Zstd 压缩休眠检查点（`exportCheckpoint` / `importCheckpoint`）**：
  - 将全部租户任务序列化为紧凑二进制帧（`CPS1`）并基于 `cap:pack`（`zstdCompressWithLevel` 3 级压缩 / `zstdDecompress`）实时压缩，实现约 10 倍休眠体积压缩，助力 Capdux 无缝落盘 SQLite 与快速唤醒恢复。

## 快速上手

```cp
const std = @import("std");
import {
    AgentScheduler,
    freeDueTriggers,
    utcToEpoch,
} from "@cap/agent-scheduler";

const alloc = std.heap.page_allocator;

let sched = AgentScheduler.init(alloc);
defer sched.deinit();

const now = utcToEpoch(2024, 2, 29, 8, 50, 0);
* = sched.addCronJob("tenant-acme", "heartbeat", "actor-1", "*/15 9-17 * * 1-5", now, 15, true, "{\"op\":\"ping\"}")?;
* = sched.addIntervalJob("tenant-acme", "sync", "actor-2", 60, now, 5, true, "{\"op\":\"sync\"}")?;
* = sched.addOneShotJob("tenant-acme", "followup", "actor-1", now + 30, 0, "{\"op\":\"remind\"}")?;

const triggers = sched.pollDue(alloc, now + 900, 16)?;
defer freeDueTriggers(alloc, triggers);

// 导出 Zstd 压缩休眠快照
const blob = sched.exportCheckpoint(alloc)?;
defer alloc.free(blob);
```

## 许可证

MIT
