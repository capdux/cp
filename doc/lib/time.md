# CP 标准库：时间、RFC 3339 / ISO 8601、Cron 调度与限流套件手册 (`cap:time`)

> 参考来源：`/data/dev/bun/docs/runtime/utils.mdx`, `/data/dev/bun/src/bun_core/time.cp` | 吸收日期：2026-11-22

## 一、 架构总览与设计准则

`cap:time` 是 CP 语言官方内置的工业生产级纯 CP 时间、日历转换、Cron 调度与限流退避标准库，**零外部依赖、零 `std.posix`、零 `@import("bun")`、零堆分配**，适用于 BEAM 调度器、分布式定时任务、API 网关限流与重试退避场景。

```text
┌─────────────────────────────────────────────────────────────────────────┐
│                       CP 用户层时间与调度应用 (cap:time)                  │
├───────────────────┬─────────────────────┬───────────────────────────────┤
│ 日历与 RFC 3339    │ POSIX Cron 调度器   │ 限流与抖动退避引擎              │
│ CivilDateTime     │ CronExpr            │ TokenBucket                   │
│ Iso8601           │ matches()           │ SlidingWindowLimiter          │
│ IsoDuration       │ nextAfter()         │ ExponentialBackoff            │
├───────────────────┴─────────────────────┴───────────────────────────────┤
│  Duration / WallClock (std.os.linux.clock_gettime & Howard Hinnant)     │
└─────────────────────────────────────────────────────────────────────────┘
```

### 1. 模块文件拓扑与谱系来源

`lib/time/` 下全部 5 个源文件首行均严格标记 `// Source:` 谱系注释：

| 文件路径 | 谱系注释 | 核心职责 |
| :--- | :--- | :--- |
| `lib/time/clock.cp` | `// Source: cp/lib/time/clock.cp (Monotonic Clock, Wall Clock & Duration Primitives)` | `TimeUnit`、`Duration`（纳秒/微秒/毫秒/秒/分/时/天算术）与基于 `std.os.linux.clock_gettime` 的 `WallClock` |
| `lib/time/iso8601.cp` | `// Source: cp/lib/time/iso8601.cp (RFC 3339 / ISO 8601 DateTime & Duration)` | `CivilDateTime`（Howard Hinnant 日历与 Epoch 双向纯算法转换）、`Iso8601` 严格解析/格式化与 `IsoDuration` |
| `lib/time/cron.cp` | `// Source: cp/lib/time/cron.cp (POSIX 5-Field Cron Expression Scheduler)` | `CronExpr` 位掩码解析（支持 `*`、`*/n`、`a-b`、`a-b/n`、逗号列表、`JAN-DEC`/`SUN-SAT` 及 `@yearly`/`@monthly`/`@weekly`/`@daily`/`@hourly`）、`matches()` 与跳步式 `nextAfter()` |
| `lib/time/ratelimit.cp` | `// Source: cp/lib/time/ratelimit.cp (TokenBucket, SlidingWindow & ExponentialBackoff)` | `TokenBucket` 令牌桶、`SlidingWindowLimiter` 滑动窗口计数器与 `ExponentialBackoff` 确定性全抖动/等抖动退避 |
| `lib/time/index.cp` | `// Source: cp/lib/time/index.cp (Unified Public Exports for cap:time)` | `cap:time` 统一公开导出入口 |

---

## 二、 核心 API 详解

### 1. `CivilDateTime`、`Iso8601` 与 `IsoDuration`（`iso8601.cp`）

- **`CivilDateTime`**：包含 `year`, `month`, `day`, `hour`, `minute`, `second`, `nanosecond`, `tz_offset_minutes`。
  - **Howard Hinnant 算法**（`daysFromCivil` / `civilFromDays`）：纯整数运算，无查表、无堆分配，精确支持 1970 年前后（含负时间戳与负年份）、400 年闰年周期（`1900`/`2100` 非闰年、`2000`/`2024` 闰年）。
  - **双向转换**：`toUnixSeconds()` / `toUnixMillis()` / `fromUnixSeconds(sec)` / `fromUnixMillis(ms)` / `fromUnixSecondsWithOffset(sec, offset)` / `toUtc()` / `withOffset(offset)` / `dayOfWeek()`（0=Sunday..6=Saturday）。
- **`Iso8601`**：
  - `Iso8601.parseDateTime(input)`：严格解析 `YYYY-MM-DDTHH:MM:SS[.fff...][Z|+HH:MM|-HH:MM]`（校验闰日、月份天数、时分秒范围及合法偏移），非法输入返回 `null`。
  - `Iso8601.parseDate(input)`：解析 `YYYY-MM-DD`。
  - `Iso8601.formatRfc3339(dt, out)`：零堆分配格式化为规范 RFC 3339 字符串。
- **`IsoDuration`**：
  - `IsoDuration.parse("P1DT2H30M15S")`：支持负号、年/月/周/日、时间段 `T`（时/分/秒及小数毫秒如 `PT1.5S`），严格校验字段顺序。
  - `toMilliseconds()` / `toMillisecondsExact()`（若包含非零年/月则返回 `null`）/ `toSeconds()` / `format(out)`。

### 2. `CronExpr`（`cron.cp`）

- **5 字段解析 (`CronExpr.parse`)**：`分(0-59) 时(0-23) 日(1-31) 月(1-12/JAN-DEC) 周(0-7/SUN-SAT)`。
  - 支持 `*`、`*/n`、`a-b`、`a-b/n`、`a/n`、逗号列表，以及 `@yearly`/`@annually`、`@monthly`、`@weekly`、`@daily`/`@midnight`、`@hourly`。
  - 遵循 POSIX / Vixie Cron 语义：当“日”与“周”均受限时采用“或（OR）”匹配，任一为 `*` 时采用“与（AND）”匹配。
- **匹配与调度**：
  - `matches(dt: CivilDateTime): bool` 与 `matchesEpochSec(epoch_sec: i64): bool`。
  - `nextAfter(from_epoch_sec: i64): i64?`：采用字段跳跃推进算法，O(1) 跨越无效月份与非闰年（例如 `0 0 29 2 *` 从 `2096-02-29` 精确跳至 `2104-02-29`）；对永不满足的表达式（如 `0 0 31 2 *`）立即返回 `null`。

### 3. `TokenBucket`、`SlidingWindowLimiter` 与 `ExponentialBackoff`（`ratelimit.cp`）

- **`TokenBucket`**：
  - `init(capacity, refill_per_sec, now_ms)` / `initWithTokens(...)`；
  - `tryAcquire(tokens, now_ms)` / `tryAcquireOne(now_ms)` / `retryAfterMs(tokens, now_ms)` / `available(now_ms)` / `reset(now_ms)`。
  - 外部显式注入 `now_ms`，无需系统调用即可进行 100% 确定性单元测试。
- **`SlidingWindowLimiter`**：
  - O(1) 空间双窗口加权计数算法，防止固定窗口跨边界 2 倍突发流量；
  - 提供 `tryAcquire(now_ms)`、`tryAcquireN(count, now_ms)`、`currentCount(now_ms)`、`remaining(now_ms)`、`retryAfterMs(now_ms)`、`reset(now_ms)`。
- **`ExponentialBackoff`**：
  - 配置 `base_ms`、`max_ms`、`multiplier` 与状态字段 `attempt`；
  - `nextDelayMs(seed)`：基于 SplitMix64 的确定性 AWS Full Jitter（区间 `[0, min(max_ms, base_ms * multiplier^attempt)]`）并自增 `attempt`；
  - `nextEqualJitterMs(seed)`、`peekDelayMs(seed)`、`rawDelayMs()`、`reset()`。

---

## 三、 可运行代码示例

```typescript
const std = @import("std");
import {
    CivilDateTime,
    Iso8601,
    IsoDuration,
    CronExpr,
    TokenBucket,
    SlidingWindowLimiter,
    ExponentialBackoff,
} from "cap:time";

pub fn demoTimeSuite() {
    // 1. RFC 3339 解析与转换
    const dt = Iso8601.parseDateTime("2026-11-20T22:30:00.5+08:00").?;
    const epoch_ms = dt.toUnixMillis();
    let out: [64]u8 = [0; 64];
    const utc_str = dt.toUtc().formatRfc3339(&out) catch unreachable;

    // 2. ISO Duration 与 Cron 调度
    const dur = IsoDuration.parse("P1DT2H30M15S").?;
    const dur_ms = dur.toMilliseconds();
    const cron = CronExpr.parse("0 0 29 2 *").?;
    const next_leap = cron.nextAfter(CivilDateTime.utc(2024, 2, 29, 0, 0, 0).toUnixSeconds()).?;

    // 3. 限流与退避
    let bucket = TokenBucket.init(10.0, 5.0, 0);
    const ok = bucket.tryAcquire(4.0, 100);

    let limiter = SlidingWindowLimiter.init(100, 1000, 0);
    const allowed = limiter.tryAcquire(50);

    let backoff = ExponentialBackoff.init(100, 5000, 2.0);
    const wait_ms = backoff.nextDelayMs(42);

    * = epoch_ms;
    * = utc_str;
    * = dur_ms;
    * = next_leap;
    * = ok;
    * = allowed;
    * = wait_ms;
}
```

---

## 零分配时长与 RFC 3339 子模块（收敛自 `duration_parse` / `rfc3339_time`）

- **人类可读时长解析与格式化 (`duration.cp`)**：`NS_PER_US`..`NS_PER_WEEK`、`parseDurationNs`、`parseDurationMs`、`formatDurationNs`、`formatDurationCompact`。
- **RFC 3339 / ISO 8601 时间戳编解码 (`rfc3339.cp`)**：`isLeapYear`、`daysInMonth`、`Rfc3339Time`。

---

## Batch 21 时间/时钟/时区/时序/调度域收敛子模块

以下 16 个纯 CP 子模块已统一收敛至 `lib/time/`（0 覆盖、0 符号冲突，Bun 资产 `duration.cp` / `rfc3339.cp` 保持最高优先权）：

| 目标文件 | 原目录 | 核心导出符号与职责 |
| :--- | :--- | :--- |
| `lib/time/tz.cp` | `lib/tz` | `TzError`, `DstRule`, `LocalDateTime`, `Timezone`, `isValidDateTime`, `daysFromCivil`, `weekdayFromDays`（POSIX TZ & DST 规则引擎；`isLeapYear`/`daysInMonth` 沿用 `rfc3339.cp`） |
| `lib/time/hlc.cp` | `lib/hlc` | `HlcTimestamp`, `HlcClock`, `formatHlc`, `parseHlc`（Kulkarni 混合逻辑时钟 HLC） |
| `lib/time/ptp.cp` | `lib/ptp` | `PtpTimestamp`, `PtpPortIdentity`, `PtpHeader`, `PtpPacket`, `parsePtp`, `encodePtpHeader` 等（IEEE 1588-2008/2019 PTPv2/v2.1 精密时间协议编解码） |
| `lib/time/supervisor.cp` | `lib/supervisor` | `SupervisorError`, `RestartStrategy`, `ChildRestartPolicy`, `SupervisorConfig`, `SupervisorTree`（OTP 监督树与重启风暴防护） |
| `lib/time/supervisorResilience.cp` | `lib/supervisor` | `BackoffKind`, `BackoffPolicy`, `Bulkhead`, `RetryBudget`（退避策略、舱壁隔离与重试预算） |
| `lib/time/timeseries.cp` | `lib/timeseries` | `TimeSeriesError`, `AggOp`, `DataPoint`, `AnomalyPoint`, `SeriesSummary`, `TimeSeries`（时序存储、对齐降采样、SMA/EMA 与 Z-Score 异常检测） |
| `lib/time/prometheus.cp` | `lib/prometheus` | `PromError`, `MetricType`, `LabelPair`, `ParsedSample`, `PromRegistry`, `parseExposition`, `freeParsedSamples`（Prometheus 时序指标与 Exposition 解析） |
| `lib/time/promql.cp` | `lib/promql` | `PromqlError`, `MatchOp`, `VectorSelector`, `MatrixSelector`, `AggregationExpr`, `BinaryExpr`, `Expr`, `parseDuration`, `parse`（PromQL 时序查询词法与 AST 解析） |
| `lib/time/interval.cp` | `lib/interval` | `IntervalError`, `Interval`, `IntervalSet`, `IntervalEntry`, `IntervalTree`（半开区间集合代数与增广区间树） |
| `lib/time/tween.cp` | `lib/tween` | `TweenError`, `EaseKind`, `Easing`, `Tween`, `Keyframe`, `KeyframeTrack`, `SpringDamper`（时间轴缓动、关键帧轨道与弹簧阻尼引擎） |
| `lib/time/health.cp` | `lib/health` | `HealthError`, `ProbeKind`, `HealthStatus`, `CheckOutcome`, `ProbeReport`, `HealthRegistry`, `ShutdownCoordinator`（探针聚合器与优雅停机协调） |
| `lib/time/uuidV7.cp` | `lib/uuid_v7` | `UuidError`, `Uuid`, `NAMESPACE_DNS` 等（RFC 9562 单调时间戳 UUID v7 / v4 / v5） |
| `lib/time/job.cp`, `lib/time/jobSched.cp` | `lib/queue` | `QueueError`, `JobPriority`, `JobState`, `RetryPolicy`, `Job`, `QueueStats`, `JobQueue`（优先级、延迟调度、租约超时与死信作业队列） |
| `lib/time/vcd.cp` | `lib/vcd` | `VcdTimeUnit`, `VcdVarType`, `VcdEventKind`, `VcdTimescale`, `VcdHeader`, `VcdEvent`, `parseVcdTimescale`, `parseVcdHeader`, `VcdVarIter`, `VcdValueIter`（IEEE 1364 VCD 时序波形解析） |
| `lib/time/pqueue.cp` | `lib/pqueue` | `PQueueError`, `PriorityItem`, `TopKEntry`, `IndexedMinHeap`, `BoundedTopK`, `StreamingMedian`（可索引最小堆与流式分位数） |
| `lib/time/pool.cp` | `lib/pool` | `PoolError`, `BorrowOrder`, `PoolConfig`, `PooledHandle`, `PoolStats`, `ResourcePool`（带空闲/生命周期超时的有界资源池） |
| `lib/time/union_interval_.cp` *(Reference Only)* | `lib/union_interval` | 参考归档（与 `lib/time/interval.cp` 功能重叠，不从 `index.cp` 导出，保留用于对比分析） |

---

## 上游行为契约与时间边界注意事项

1. **单调时钟 vs 墙钟严格区分（`WallClock` / `Duration`）**：
   - 测量耗时、限流窗口（`TokenBucket` / `SlidingWindowLimiter`）与超时控制必须使用单调递增时间戳，避免 NTP 校时或夏令时回拨导致负耗时或限流误判；仅在日志与外部协议序列化时使用墙钟 UTC 时间戳。
2. **公历闰年与 RFC 3339 严格校验（`CivilDateTime` / `Iso8601` / `Rfc3339Time`）**：
   - 采用 Howard Hinnant 纯算法实现公历与 Unix Epoch 双向转换，精确处理 400 年闰年周期（`isLeapYear` / `daysInMonth`）并拦截 `2025-02-29` 等非法日期与越界时区偏移。
3. **POSIX Cron 日/周并集与跳步推进（`CronExpr`）**：
   - 遵循 POSIX Cron 规范：当“日（DOM）”与“星期（DOW）”均非通配符 `*` 时，满足任一即触发；`nextAfter` 按月/日/时/分位掩码跳步推进，无需逐分钟空转扫描。
4. **抖动退避防惊群（`ExponentialBackoff`）**：
   - 分布式重试场景推荐传入确定性随机种子启用抖动（Jitter），避免多节点在故障恢复瞬间同步重连引发雪崩。

---

## 零堆分配确定性定时与周期调度器（`recurring.cp`）

面向服务端定时任务、事件循环超时计算与 AI Agent 周期巡检的 100% 纯 CP 零堆分配调度引擎：

- **核心类型**：`ScheduleKind`（`OneShot | FixedInterval | FixedDelay`）、`ScheduleState`（`Active | Paused | Completed | Failed | Cancelled`）、`ScheduledTaskSlot`、`SchedulerStats`、`RecurringScheduler`
- **核心能力**：
  - `scheduleOneShot` / `scheduleInterval` / `scheduleFixedDelay`：支持一次性任务、漂移无关的固定间隔任务（超时跳帧防惊群）与完成后固定延迟任务，内置确定性 SplitMix64 哈希抖动（`jitter_window_ms`）；
  - `nextDueMs(): i64?`：O(N) 精确返回下一个最近触发时间戳，可直接喂给事件循环 `epoll`/`poll`；
  - `pollDue(*_, now_ms, out_task_ids): usize`：按 `(next_run_ms asc, task_id asc)` 确定性提取全部到期任务并标记 `in_flight` 防止重入并发；
  - `reportResult(*_, task_id, succeeded, now_ms): bool`：成功推进 `run_count` 与下一周期（达 `max_runs` 自动标记 `Completed`）；失败按指数退避（`retry_backoff_ms * 2^(retry-1)`）自动重排直至 `max_retries` 后标记 `Failed`；
  - `pause` / `resumeTask` / `cancel` / `releaseTerminal` / `stats`。

### QuickStart 示例

```cp
import { ScheduledTaskSlot, RecurringScheduler } from "cap:time";

pub fn demoRecurringScheduler() {
    let slots: [8]ScheduledTaskSlot = [ScheduledTaskSlot{}; 8];
    let slots_s: []ScheduledTaskSlot = slots[0..];
    let sched = RecurringScheduler.init(slots_s) ?? return;

    * = sched.scheduleOneShot(1, "warmup", 1000);
    * = sched.scheduleInterval(2, "heartbeat", 1000, 5000, 0, 200);
    * = sched.setRetryPolicy(2, 3, 500);

    if (next_ms := sched.nextDueMs()) {
        let due: [4]u64 = [0; 4];
        let due_s: []u64 = due[0..];
        const n = sched.pollDue(next_ms, due_s);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            * = sched.reportResult(due[i], true, next_ms + 20);
        }
    }
    * = sched.stats();
}
```

---

## 高精度多租户 GCRA 速率限流器（`gcra.cp`）

对标 Stripe / Cloudflare 工业级限流架构的 100% 纯 CP、零堆分配 GCRA（Generic Cell Rate Algorithm）平滑突发限流与多租户配额表：单租户仅需单个 `tat_ms`（Theoretical Arrival Time）时间戳槽位，零后台定时器，内置开放寻址与最旧 TAT 淘汰防止多租户内存膨胀：

- **核心类型**：
  - `GcraConfig`（`emission_interval_ms`, `burst_capacity`, `max_cost_per_call`，提供 `init(...)`、`isValid()`、`burstWindowMs()`）
  - `GcraDecision`（`allowed`, `remaining_burst`, `retry_after_ms`, `reset_after_ms`, `tat_ms` —— 直接映射 HTTP `X-RateLimit-Remaining`、`Retry-After` 与 `X-RateLimit-Reset` 响应头）
  - `GcraTenantSlot`（`key_hash`, `tat_ms`, `occupied`）
  - `GcraStats`（`capacity`, `active_tenants`, `total_allowed`, `total_rejected`, `total_evictions`）
- **核心能力（`GcraLimiter`）**：
  - `init(slots_buf: *[]GcraTenantSlot, cfg: GcraConfig): GcraLimiter?`
  - `checkAndConsume(*_, key_hash: u64, cost: u32, now_ms: i64): GcraDecision`（支持加权 `cost >= 1` 扣减、精确 `retry_after_ms` 到点瞬间放行、时钟回拨钳制与满槽最旧 TAT 淘汰）
  - `peek(key_hash: u64, cost: u32, now_ms: i64): GcraDecision`（只读试探，零副作用）
  - `resetTenant(*_, key_hash: u64): bool` / `resetAll(*_)` / `stats(): GcraStats`

### QuickStart 示例

```cp
import { GcraConfig, GcraTenantSlot, GcraLimiter } from "cap:time";

pub fn demoGcraRateLimiter() {
    // 每 100ms 补充 1 配额（10 req/s），突发上限 3，单次最高消耗 3
    const cfg = GcraConfig.init(100, 3, 3) ?? return;
    let slots: [128]GcraTenantSlot = [GcraTenantSlot{}; 128];
    let slots_s: []GcraTenantSlot = slots[0..];
    let limiter = GcraLimiter.init(slots_s, cfg) ?? return;

    const tenant_hash: u64 = 0xA1B2C3D4;
    const d1 = limiter.checkAndConsume(tenant_hash, 1, 1000); // allowed=true, remaining=2
    const d2 = limiter.checkAndConsume(tenant_hash, 2, 1000); // allowed=true, remaining=0
    const d3 = limiter.checkAndConsume(tenant_hash, 1, 1000); // allowed=false, retry_after_ms=100
    const d4 = limiter.checkAndConsume(tenant_hash, 1, 1000 + d3.retry_after_ms); // allowed=true!
    * = d1;
    * = d2;
    * = d4;
}
```

---

## 零分配分层哈希时间轮 O(1) 定时器引擎（`timingWheel.cp`）

面向百万级并发 Agent 超时控制、RPC 截止时间与 TCP Keepalive 的 Kafka / Netty / Linux 内核级 100% 纯 CP 零动态堆分配 3 级 64 槽分层哈希时间轮（总跨度 `64^3 = 262,144` ticks，O(1) 调度、O(1) ABA 防护取消、自动级联降级）：

- **常量与模型**：`TW_SLOTS_PER_LEVEL` (`64`)、`TW_LEVELS` (`3`)、`TW_MAX_TIMERS` (`256`)、`TW_INVALID_IDX` (`0xFFFF`)、`TimerHandle`（`slot_idx` + `generation` 防 ABA）、`WheelTimerEntry`、`TimingWheelStats`。
- **核心引擎 `HierarchicalTimingWheel`**：
  - `init(start_tick: u64): HierarchicalTimingWheel`
  - `schedule(*_, delay_ticks, user_tag): TimerHandle?` / `schedule_periodic(*_, delay_ticks, interval_ticks, user_tag): TimerHandle?`（O(1) 侵入式入桶，超 `262,143` ticks 或满 256 槽安全返回 `null`）
  - `cancel(*_, handle): bool`（严格校验 `generation` 防 ABA，O(1) 双向链表摘除并归还空闲栈）
  - `advance_to(*_, target_tick, out_fired_tags): usize`（逐 tick 推进并自动触发 Level 2 -> Level 1 -> Level 0 级联降级，到期输出 `user_tag`，周期定时器自动重新入轮；时间倒退安全空操作）
  - `next_expiry_tick(): u64?` / `stats(): TimingWheelStats`

### QuickStart 示例

```cp
import { HierarchicalTimingWheel } from "cap:time";

pub fn demoTimingWheel() {
    let tw = HierarchicalTimingWheel.init(0);
    const h1 = tw.schedule(5, 1001) ?? return;
    const h2 = tw.schedule_periodic(10, 10, 2002) ?? return;
    * = tw.schedule(5000, 3003); // Level 2 远程定时器

    let fired: [8]u64 = [0; 8];
    let fired_s: []u64 = fired[0..];
    * = tw.advance_to(25, fired_s); // 触发 1001(@5), 2002(@10), 2002(@20)
    * = tw.cancel(h2);              // O(1) 停止周期定时器
    * = h1;
}
```

---

## 零分配 RFC 5545 重复日程规则 `RRULE` 解析与迭代触发调度器（`rrule.cp`）

面向日历同步、定时提醒、周期计费与 AI Agent 长期日程编排的 100% 纯 CP 零动态堆分配 RFC 5545 `RRULE` 解析、规范化往返格式化与纯整数公历调度器：

- **常量与枚举**：
  - `RRULE_MAX_ITER_STEPS = 200_000`（单次查询防无限循环安全步数上限）
  - `RRuleFreq`（`daily | weekly | monthly | yearly`）、`RRuleWeekday`（`mo | tu | we | th | fr | sa | su`）
- **纯整数公历辅助函数（零浮点误差）**：
  - `RRuleDateTime`、`isLeapYear(year)`、`daysInMonth(year, month)`、`rruleDateTimeToUnix(dt)`、`rruleUnixToDateTime(ts)`、`rruleWeekdayOfUnix(ts)`、`parseRRuleUtcTimestamp(s)`（解析 `YYYYMMDDTHHMMSSZ`）
- **核心规则模型与调度 API**：
  - `parseRRule(input): RRule?`：支持 `FREQ`、`INTERVAL`、`COUNT`、`UNTIL`、`BYDAY`、`BYMONTHDAY`、`BYMONTH`、`BYHOUR`、`BYMINUTE`、`WKST`（兼容 `"RRULE:"` 前缀）；严格按 RFC 5545 拒绝缺失 `FREQ`、`INTERVAL=0`、`COUNT` 与 `UNTIL` 同时出现、重复键值与越界参数。
  - `formatRRule(rule, out_buf: *[]u8): usize?`：规范化往返输出标准 `RRULE` 字符串。
  - `RRule.nextOccurrence(dtstart, after_ts): i64?` / `rruleNextOccurrence`：精确计算下一次触发时间戳，完美处理闰年 2 月 29 日与 31 日跳过规则。
  - `RRule.expandOccurrences(dtstart, window_start, window_end, out_ts: *[]i64): usize` / `rruleExpandOccurrences`：在闭区间 `[window_start, window_end]` 批量展开触发点并严格遵守 `COUNT` / `UNTIL`。

### QuickStart 示例

```cp
import {
    RRuleDateTime,
    rruleDateTimeToUnix,
    parseRRule,
} from "cap:time";

pub fn demoRRuleScheduler() {
    const rule = parseRRule("FREQ=WEEKLY;INTERVAL=2;BYDAY=MO,WE,FR;COUNT=4") ?? return;
    const dtstart = rruleDateTimeToUnix(RRuleDateTime{ year: 2026, month: 1, day: 5, hour: 9, minute: 0, second: 0 }) ?? return;

    let out: [8]i64 = [0; 8];
    let out_s: []i64 = out[0..];
    const n = rule.expandOccurrences(dtstart, dtstart, dtstart + 60 * 86400, *out_s);
    * = n; // 4 (2026-01-05 MO, 01-07 WE, 01-09 FR, 01-19 MO)
}
```

---

## 零分配分布式租约锁表与单调递增 Fencing Token 管理器（`leaseLock.cp`）

面向分布式协调、选主、任务抢占与防脑裂存储写入门禁的 100% 纯 CP 零动态堆分配租约锁管理器：

- **常量与枚举**：
  - `LEASE_LOCK_MAX_LOCKS = 64`
  - `LeaseAcquireStatus`（`acquired | reentered_renewed | already_held | table_full | invalid_arg`）
  - `LeaseOpStatus`（`ok | not_found | expired | owner_mismatch | token_mismatch | invalid_arg`）
  - `FencingCheckStatus`（`valid | stale_token | invalid_token`）
- **数据模型**：
  - `LeaseSlot`、`LeaseAcquireResult`、`LeaseView`、`LeaseSweepResult`、`LeaseManagerStats`
- **核心引擎 `LeaseLockManager`**：
  - `init()`
  - `acquire(*_, resource_id, owner_id, ttl_ms, now_ms): LeaseAcquireResult`：空闲/过期授予严格递增 `fencing_token`；同 `owner_id` 重入自动续期；冲突返回 `already_held` 与剩余 TTL；满表时先自动清扫过期锁再重试。
  - `renew(*_, resource_id, owner_id, fencing_token, ttl_ms, now_ms): LeaseOpStatus` / `release(*_, resource_id, owner_id, fencing_token, now_ms): LeaseOpStatus`：严格校验持有者与 `fencing_token` 且未过期，释放后保留最高 `last_fencing_token`。
  - `validateFencingToken(resource_id, fencing_token): FencingCheckStatus`：存储层防脑裂写门禁，拒绝所有 `< last_fencing_token` 的迟到旧写。
  - `sweepExpired(*_, now_ms): LeaseSweepResult` / `inspect(resource_id): LeaseView?` / `stats(): LeaseManagerStats`：批量过期回收与单调时钟防回退、防 `now_ms + ttl_ms` 溢出保护。

### QuickStart 示例

```cp
import {
    LeaseAcquireStatus,
    FencingCheckStatus,
    LeaseLockManager,
} from "cap:time";

pub fn demoLeaseLock() {
    let mgr = LeaseLockManager.init();
    const res = mgr.acquire(100, 1, 5_000, 1_000);
    if (res.status == LeaseAcquireStatus.acquired) {
        const verdict = mgr.validateFencingToken(100, res.fencing_token);
        * = verdict == FencingCheckStatus.valid;
    }
}
```

---

## 零分配 POSIX 文件时间戳规范化器（`timeLike.cp`）

吸收自 `/data/dev/bun/src/runtime/node/time_like.cp`（对应 Node/Bun `fs.utimes` / `utimensat(2)` 的 `TimeLike` 规范化契约，参考 `/data/dev/bun/docs/runtime/nodejs-compat.mdx`）：

- **常量与错误集**：
  - `TIMELIKE_NS_PER_S` (`1_000_000_000`)、`TIMELIKE_NS_PER_MS` (`1_000_000`)、`TIMELIKE_MS_PER_S` (`1_000`)
  - `UTIME_NOW_LINUX` (`0x3fffffff`)、`UTIME_OMIT_LINUX` (`0x3ffffffe`)
  - `TimeLikeError`（`NonFinite` | `InvalidNumericString` | `OutOfRange`）
- **核心结构体 `TimeLikeSpec`**：
  - `nowSentinel()` / `omitSentinel()` / `isNow()` / `isOmit()` / `isSpecial()`：生成与检测 Linux `utimensat(2)` `UTIME_NOW` / `UTIME_OMIT` 哨兵值；
  - `fromSeconds(seconds: f64)` / `fromNumericString(raw: []const u8)`：遵循 Node/Bun `fs.utimes` 契约——拒绝 `NaN`/`Infinity`，负数自动映射为 `UTIME_NOW` 哨兵，正数拆分为严格归一化 `(sec, nsec)`；
  - `fromUnixSeconds(seconds: f64)` / `fromMilliseconds(ms: f64)`：保留 1970 之前负时间戳并执行向下取整与纳秒借位归一化（保证 `0 <= nsec < 1_000_000_000`）；
  - `toFloatSeconds()` / `toUnixMillis()` / `eql(other)`。
- **POSIX `utimensat(2)` 权限最佳实践**：
  - 当 `atime`/`mtime` 均使用 `UTIME_NOW` 时，调用进程仅需文件写权限即可更新时间戳；若指定显式时间戳，则要求进程为文件所有者或具备特权；若均为 `UTIME_OMIT`，内核跳过所有权检查且不修改时间戳。

### QuickStart 示例

```cp
import { TimeLikeSpec } from "cap:time";

pub fn demoTimeLike() {
    const t1 = TimeLikeSpec.fromNumericString("1700000000.25") catch TimeLikeSpec{};
    const t2 = TimeLikeSpec.fromMilliseconds(-250.0) catch TimeLikeSpec{}; // sec=-1, nsec=750_000_000
    const now_s = TimeLikeSpec.fromSeconds(-1.0) catch TimeLikeSpec{};     // UTIME_NOW_LINUX
    * = t1; * = t2; * = now_s;
}
```

---

## 零分配多租户滑动窗口计数器限流器（`rateWindow.cp`）

面向高并发 API 网关与多租户配额治理的 100% 纯 CP 零动态堆分配 Cloudflare 风格混合滑动窗口计数器限流器（Sliding Window Counter），采用 `u128` 纯整数精确插值算法（`effective_count = prev_count * (1 - elapsed_in_curr / window_ms) + curr_count`），彻底消除固定窗口跨边界 2x 突发毛刺与浮点舍入误差：

- **常量与数据模型**：
  - `RATE_WINDOW_MAX_KEYS = 128`（内联定长多租户表，零堆分配）
  - `RateWindowConfig`（`default_limit`, `default_window_ms`；提供 `init(...)` 与 `isValid()`）
  - `RateWindowDecision`（`allowed`, `remaining`, `effective_used`, `limit`, `retry_after_ms`, `reset_at_ms`）
  - `RateWindowSlot`、`RateWindowStats`（`capacity`, `active_keys`, `total_requests`, `total_allowed`, `total_rejected`, `total_evictions`）
- **核心引擎 `RateWindowLimiter`**：
  - `init(default_limit, default_window_ms): RateWindowLimiter?` / `initWithConfig(cfg): RateWindowLimiter?`
  - `checkAndConsume(*_, key_hash, cost, now_ms): RateWindowDecision`：支持任意 `cost` 权重扣减，拒绝时计算 1ms 级精确 `retry_after_ms`（到点即刻放行），并给出彻底清零时间戳 `reset_at_ms`；
  - `peek(key_hash, now_ms): RateWindowDecision`：纯只读探测当前有效占用、剩余额度与预计等待时间，零副作用；
  - `setKeyQuota(*_, key_hash, limit, window_ms): bool` / `clearKeyQuota(*_, key_hash): bool`：按租户独立覆盖配额与窗口时长；
  - `removeKey(*_, key_hash)` / `purgeExpired(*_, now_ms)` / `resetAll(*_)` / `activeCount()` / `stats()`：自动归零过期窗口，满 128 槽时优先淘汰已过期冷槽位，再按 LRU 淘汰最久未活跃租户。

### QuickStart 示例

```cp
import { RateWindowLimiter } from "cap:time";

pub fn demoRateWindowLimiter() {
    let limiter = RateWindowLimiter.init(10, 1000) ?? return;
    const tenant: u64 = 0xCAFE_BABE;

    // 窗口 0 末尾打满 10 次请求
    const d1 = limiter.checkAndConsume(tenant, 10, 900); // allowed=true, remaining=0
    // 窗口 1 刚开始（t=1200, elapsed=200ms）：prev 权重 0.8 => effective_used=8，仅可再放行 2 次（防止 2x 突发）
    const d2 = limiter.checkAndConsume(tenant, 3, 1200); // allowed=false, remaining=2, retry_after_ms=100
    const d3 = limiter.checkAndConsume(tenant, 3, 1200 + @as(i64, @intCast(d2.retry_after_ms))); // allowed=true!
    * = d1; * = d3;
}
```

---

## 零分配分布式心跳看门狗与 Phi-Accrual 自适应故障检测器（`watchdog.cp`）

面向分布式集群、Actor 监督树与多 Agent Worker 活性监控的 100% 纯 CP 零动态堆分配双模故障检测引擎：

- **常量与枚举**：
  - `WATCHDOG_MAX_NODES = 64`、`WATCHDOG_SAMPLE_WINDOW = 16`（每节点 16 槽心跳间隔环形样本窗）
  - `WatchdogMode`（`fixed_timeout | phi_accrual`）
  - `WatchdogState`（`healthy | suspect | dead | paused`）
  - `WatchdogEventKind`（`became_suspect | became_dead | recovered`）
- **核心算法与数据模型**：
  - `computePhiAccrual(elapsed_ms, mean_ms, std_dev_ms): f64`：Akka/Cassandra 风格 Phi-Accrual 自适应怀疑度评分（数值稳定，防下溢/NaN）。
  - `WatchdogNodeConfig`（`fixedDefaults()`, `phiDefaults()`, `isValid()`）、`WatchdogNodeState`（`meanIntervalMs()`, `stdDevIntervalMs()`）、`WatchdogTransitionEvent`、`WatchdogStats`
- **核心引擎 `HeartbeatWatchdog`**：
  - `init()` / `registerNode(*_, node_id, config, now_ms)` / `unregisterNode(*_, node_id)`
  - `heartbeat(*_, node_id, now_ms)`：记录心跳样本，若节点原处于 `suspect`/`dead` 则自动恢复 `healthy` 并排队一次性 `recovered` 跃迁事件。
  - `pauseNode(*_, node_id, now_ms)` / `resumeNode(*_, node_id, now_ms)`：维护窗口免检与恢复重置。
  - `phiOf(node_id, now_ms)` / `pollTransitions(*_, now_ms, *out_events)` / `getNode(node_id)` / `stats()`。

### QuickStart 示例

```cp
import {
    WatchdogNodeConfig,
    WatchdogTransitionEvent,
    HeartbeatWatchdog,
} from "cap:time";

pub fn demoWatchdog() {
    let wd = HeartbeatWatchdog.init();
    * = wd.registerNode(1, WatchdogNodeConfig.phiDefaults(), 1000);
    * = wd.heartbeat(1, 2000);
    * = wd.heartbeat(1, 3000);

    let evs: [8]WatchdogTransitionEvent = [WatchdogTransitionEvent{}; 8];
    let evs_s: []WatchdogTransitionEvent = evs[0..];
    const n = wd.pollTransitions(6000, *evs_s); // 静默 3s -> phi 飙升触发 became_dead
    * = n;
}
```

---

## 零分配分布式层次请求截止时间与 RPC 超时传播引擎 (`deadlines.cp`)

面向微服务 RPC 链式调用与多阶段 Agent 执行预算控制的 100% 纯 CP 零动态堆分配截止时间与 `grpc-timeout` 线缆协议引擎：

- **常量与枚举**：
  - `DEADLINE_MAX_NODES = 64`、`DEADLINE_NO_NODE = 0xFFFF`、`DEADLINE_TAG_MAX_LEN = 32`、`GRPC_TIMEOUT_MAX_DIGITS = 8`
  - `DeadlineStatus`（`active | expired | cancelled | parent_cancelled | exhausted_reserve`；配套 `formatDeadlineStatus`）
  - `DeadlineUnit`（`ns | us | ms | sec | min | hour`；配套 `formatDeadlineUnit`）
- **`grpc-timeout` 线缆编解码**：
  - `parseGrpcTimeoutHeader(header): i64?`：解析 `<1..8位数字><n|u|m|S|M|H>` 为微秒，严格拒绝负值、超长数字、非法后缀与溢出。
  - `formatGrpcTimeoutHeader(remaining_us, *out_buf): usize?`：自动挑选符合 gRPC 8 位数字上限的最优紧凑单位。
- **值对象 `RequestDeadline`**：
  - `fromTimeoutUs(now_us, timeout_us)` / `deriveChild(local_timeout_us, now_us)`（单调不增截断：`<=` 父截止时间）
  - `remainingUs(now_us)` / `isExpired(now_us)` / `canFitStage(now_us, min_stage_us)` / `reserveForRetry(now_us, reserve_us)`
- **层次取消树 `DeadlineTree`**：
  - `init()` / `createRoot(*_, now_us, timeout_us, tag)` / `createChild(*_, parent_id, now_us, local_timeout_us, tag)`
  - `statusAt(id, now_us)` / `remainingUs(id, now_us)` / `getNode(id)`
  - `cancel(*_, id)`（纯迭代零递归级联传播 `parent_cancelled`）/ `release(*_, id)` / `sweepExpired(*_, now_us)` / `stats()`

```cp
import {
    parseGrpcTimeoutHeader,
    formatGrpcTimeoutHeader,
    DeadlineTree,
} from "cap:time";

pub fn demoDeadlines() {
    const budget_us = parseGrpcTimeoutHeader("500m") ?? return; // 500_000 us
    let tree = DeadlineTree.init();
    const root = tree.createRoot(1_000_000, budget_us, "api.checkout") ?? return;
    const child = tree.createChild(root, 1_100_000, 1_000_000, "rpc.pay") ?? return; // 自动截断至父截止时间

    const rem = tree.remainingUs(child, 1_200_000) ?? 0; // 300_000 us
    let hdr_buf: [16]u8 = [0; 16];
    let hdr_s: []u8 = hdr_buf[0..];
    * = formatGrpcTimeoutHeader(rem, *hdr_s); // "300m"
    * = tree.cancel(root); // 级联取消 child (parent_cancelled)
}
```

---

## 事件循环延迟监控器与零分配对数直方图（`eventLoopDelay.cp`）

吸收自 `/data/dev/bun/src/runtime/timer/EventLoopDelayMonitor.cp`，对标 Node.js `perf_hooks.monitorEventLoopDelay({ resolution })` 的 100% 纯 CP、零堆分配事件循环卡顿观测引擎：

- **核心常量**：`EVENT_LOOP_DELAY_DEFAULT_RESOLUTION_MS` (`10`)、`EVENT_LOOP_DELAY_NS_PER_MS` (`1_000_000`)、`EVENT_LOOP_DELAY_MAX_RECORDABLE_NS` (`3_600_000_000_000`)、`EVENT_LOOP_DELAY_HIST_BUCKETS` (`44`)
- **核心类型**：`EventLoopDelayError`（`InvalidResolution` / `NotEnabled` / `InvalidPercentile`）、`EventLoopDelaySample`、`EventLoopDelayStats`、`EventLoopDelayMonitor`
- **核心能力**：
  - `init(resolution_ms)` / `initWithMax(resolution_ms, max_recordable_ns)`：校验采样分辨率并配置最大记录上限；
  - `enable(now_ns)` / `disable()` / `isEnabled()` / `reset()`：幂等启停调度、保留或清零直方图；
  - `onFire(now_ns)`：首次触发建立 `last_fire_ns` 基线，后续每次触发计算 `actual_ns - expected_ns`（时钟回拨安全钳位为 `0`）并自动写入 44 桶 log2 纳秒直方图，返回下一次 `next_fire_ns`；
  - `recordDelay(delay_ns)` / `meanNs()` / `percentileNs(p)` / `stats()`：零分配实时查询 `min`/`max`/`mean`/`p50`/`p95`/`p99` 与 `exceeds` 溢出计数。

### QuickStart 示例

```cp
import { EventLoopDelayMonitor } from "cap:time";

pub fn demoEventLoopDelay() {
    let mon = EventLoopDelayMonitor.init(10) catch return; // 10ms 分辨率
    const t0: u64 = 1_000_000_000;
    * = mon.enable(t0);
    * = mon.onFire(t0 + 10_000_000) catch return; // 首次建立基线
    const s = mon.onFire(t0 + 24_500_000) catch return; // 超额延迟 4.5ms
    const st = mon.stats();
    * = s;
    * = st;
}
```

---

## 收敛子模块深度文档

- [health.md](time/health.md)
- [hlc.md](time/hlc.md)
- [interval.md](time/interval.md)
- [pool.md](time/pool.md)
- [pqueue.md](time/pqueue.md)
- [prometheus.md](time/prometheus.md)
- [promql.md](time/promql.md)
- [ptp.md](time/ptp.md)
- [queue.md](time/queue.md)
- [supervisor.md](time/supervisor.md)
- [timeseries.md](time/timeseries.md)
- [tween.md](time/tween.md)
- [tz.md](time/tz.md)
- [union_interval.md](time/union_interval.md)
- [uuid_v7.md](time/uuid_v7.md)
- [vcd.md](time/vcd.md)

---

## Wave 32 工业级安全加固与 16-Lane SIMD 加速（对标 `chronotope/chrono` MIT/Apache-2.0）

`lib/time/rfc3339.cp` 与 `lib/time/iso8601.cp` 已对照 `chronotope/chrono`（MIT/Apache-2.0）、RFC 3339、RFC 2822 及 RFC 9110 (IMF-fixdate) 完成历法边界加固与 16-lane `@Vector(16, u8)` / `cap:simd` 加速，保持 100% 向后兼容。

### 1. 加固清单与新增符号

| 符号 | 所在文件 | 说明 |
| :--- | :--- | :--- |
| `RFC3339_MAX_LEN` (`128`) | `lib/time/rfc3339.cp` | 时间戳输入长度硬上限防护 |
| `simdIsDigits16` / `simdValidateRfc3339Prefix` / `simdFindTimeDelimiter` | `lib/time/rfc3339.cp` | 16-lane `@Vector(16, u8)` 并行 RFC 3339 前缀数字位校验与 `cap:simd` 分隔符扫描（配标量参考函数 0 差异对拍） |
| `Rfc3339Time.parseWithOptions` / `Rfc3339Time.parseAllowLeapSecond` / `Iso8601.parseDateTimeWithOptions` | `lib/time/rfc3339.cp`, `lib/time/iso8601.cp` | 支持可选闰秒 `60`、`T`/`t`/` ` 分隔符、1..9+ 位纳秒截断/补零、`-23:59..+23:59` 严格校验与尾随/前导空白拒绝 |
| `parseHttpDate(input)` / `parseRfc2822(input)` | `lib/time/iso8601.cp` | 严格 RFC 9110 IMF-fixdate 与 RFC 2822 解析器，校验星期/月份精确大小写、星期与公历日期一致性及 `±HHMM`/`GMT`/`UTC`/`UT` 偏移 |

### 2. 测试与 Fuzz 覆盖

- **权威回归与 Fuzz 套件**：`cap/test/testTimeRustRefSuite.cp` 覆盖 1900/2000/2024/2038/2100/2400/9999 年闰年与负时间戳双向 Epoch↔Civil 往返、RFC 3339/RFC 2822/HTTP-Date 全矩阵、16-lane SIMD vs 标量 0 差异对拍，以及 1,600 组确定性 PRNG 畸形时间串与 0001–9999 年大跨度随机时间戳往返 Fuzz（0 panic / 0 OOB / 0 死循环）。


---

## 确定性虚拟时钟（`cap:time/fakeClock`）

> 溯源：吸收自 Playwright `clock.ts`，零外部依赖，适合单元测试、协议超时仿真与定时任务回放。

### 核心 API
- `FakeClock.init()`：创建虚拟时钟（零堆分配，内置 64 槽位定时器池）
- `install(start_time_ms)` / `setFixedTime(ms)` / `setSystemTime(ms)` / `pauseAt(ms)` / `resumeClock()`
- `scheduleTimeout(delay_ms, tag)` / `scheduleInterval(interval_ms, tag)` / `cancelTimer(id)`
- `runFor(ms)` / `runForStr("01:30")`：按时间顺序逐次触发区间内所有到期定时器和周期任务
- `fastForward(ms)` / `fastForwardStr("05:00")`：直接跳跃推进时间，每个到期周期任务最多触发一次
- `FakeClock.parseTicks("ss" | "mm:ss" | "hh:mm:ss")`：将可读时长解析为毫秒

### 使用示例
```typescript
import { FakeClock } from "cap:time/fakeClock";

let clock = FakeClock.init();
clock.install(1_700_000_000_000);
const id = clock.scheduleInterval(1000, "heartbeat")?;
const fired = clock.runForStr("00:05")?; // 推进 5 秒，触发 5 次
// clock.timerFiredCount(id) == 5
```

## 2026-12-04 Rust 1:1 深度对齐升级（`crates.io/chrono`）
- 新增 `lib/time/chrono{Traits,NaiveDate,NaiveTime,NaiveDateTime,Offset,Format}.cp`（18,570 纯代码 = 91.8%），完整迁移 15/15 宏、6/6 Trait（`Datelike`/`Timelike`/`Offset`/`TimeZone`/`SubsecRound`/`DurationRound`）、TZif 二进制时区解析与 `StrftimeItems`。
