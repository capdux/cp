# `@agent/toolCache`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 多租户 AI Agent **确定性工具调用缓存、硬字节预算 LRU 淘汰、TTL/SWR/负缓存/标签批量失效、Singleflight 请求合并与 RFC 8878 Zstd（`"TLC1"`）温启动归档引擎**。

专为 Capdux / CapClaw / CapCode 万级并发 Agent 调用高成本外部工具（Web Search、文档抓取、代码搜索、只读 SQL、MCP 工具）时的去重降本与内存预算管控而设计。

## 核心能力

1. **规范化缓存键与双作用域隔离（`CacheScope`）**：
   - `TenantPrivate`：严格按 `(tenant_id, tool_name, canonical_args_hash)` 隔离，杜绝跨租户数据泄漏。
   - `GlobalReadOnly`：面向只读公共查询结果实现跨租户零冗余共享命中。
   - 内置空白无关的 JSON 参数规范化器（`canonicalizeArgs` / `computeCanonicalArgsHash`）与确定性 FNV-1a64 哈希。
2. **硬字节预算 LRU 淘汰与单租户配额**：
   - 对每条缓存记录进行精确字节核算（包含键、负载、元数据、标签与固定结构开销）。
   - 超大条目在写入前即以 `ToolCacheError.EntryTooLarge` 拦截，不破坏现有缓存。
   - 先按单租户配额（`setTenantQuota`）、再按全局预算通过单调递增 `lru_clock` 精准淘汰最久未访问条目，杜绝 OOM。
3. **TTL + Stale-While-Revalidate（SWR）+ 负缓存 + 标签批量失效**：
   - 新鲜期内返回 `FreshHit`；处于 SWR 宽限窗口内返回 `StaleHit` 并置位 `needs_background_refresh = true` 供调用方先服务后后台刷新。
   - 支持短 TTL 负缓存（`putNegative` -> `NegativeHit`），防止 404 / 无效符号引发重复错误风暴。
   - 支持按标签（`invalidateTag`）、按工具（`invalidateTool`）、按租户（`invalidateTenant`）一键批量失效，以及主动过期清扫（`sweepExpired`）。
4. **Singleflight 在途请求合并**：
   - `beginInFlight`：同一未命中工具调用并发涌入时，仅首位获得 `Leader` 身份执行真实调用，其余均挂入 `CoalescedWaiter` 零冗余共享结果。
   - `completeInFlight`：填充缓存（正向或负向）、清除在途锁、返回合并等待者列表，并将节省的延迟与成本自动计入统计。
   - `failInFlight` / `reclaimExpiredInFlight`：上游失败或租约超时立即释放锁，允许后续请求平滑重试。
5. **RFC 8878 Zstd（`"TLC1"`）归档与跨实例冷恢复**：
   - 基于 `cap:pack` 的 36 字节双 FNV-1a64 自校验帧头（原始哈希 + 压缩哈希），支持单比特篡改检测（`ChecksumMismatch`）。
   - 支持全量导出（`exportArchive`）、单租户导出（`exportTenantArchive`）与跨实例无损冷恢复（`restoreFromArchive`，自动跳过已过期条目）。
6. **零 FFI & 零泄漏 RAII**：
   - 显式 `std.mem.Allocator` + 幂等 `~init()` / `deinit()`，经 `std.heap.DebugAllocator(.{})` 实测 **0 bytes leaked**。
7. **工具副作用可缓存性分类（`src/sideEffect.cp`）**：
   - `ToolSideEffectMode` 与 `isSideEffectCacheable`：零分配工具副作用模式分级，用于前置判定工具调用结果是否允许写入缓存。

## 快速上手

```cp
const std = @import("std");
import {
    ToolCacheEngine,
    ToolPolicyInput,
    CacheKeyInput,
    InFlightBeginInput,
    InFlightCompleteInput,
    CacheScope,
    LookupOutcome,
    InFlightRole,
} from "@agent/toolCache";

pub fn main() void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    let cache = ToolCacheEngine.init(alloc);
    defer cache.deinit();

    // 1. 配置单工具缓存策略
    cache.setToolPolicy(ToolPolicyInput {
        tool_name: "web_search",
        default_scope: .GlobalReadOnly,
        ttl_ms: 120_000,
        swr_window_ms: 60_000,
        negative_ttl_ms: 5_000,
        estimated_cost_micros: 2_500,
    })?;

    // 2. 并发未命中时通过 Singleflight 合并请求
    let ticket = cache.beginInFlight(alloc, InFlightBeginInput {
        scope: .GlobalReadOnly,
        tenant_id: "tenant-alpha",
        tool_name: "web_search",
        canonical_args: "{\"q\":\"cp language\"}",
        caller_id: "agent-01",
        now_ms: 10_000,
    })?;
    defer ticket.deinit();

    if (ticket.role == InFlightRole.Leader) {
        let done = cache.completeInFlight(alloc, InFlightCompleteInput {
            cache_key: ticket.cache_key,
            leader_caller_id: "agent-01",
            payload: "{\"results\":[\"https://cp-lang.dev\"]}",
            tags: &.{ "docs:cp" },
            origin_latency_ms: 420,
            now_ms: 10_420,
        })?;
        defer done.deinit();
    }

    // 3. 其他租户跨租户共享命中（且自动忽略 JSON 空白差异）
    let res = cache.lookup(alloc, CacheKeyInput {
        scope: .GlobalReadOnly,
        tenant_id: "tenant-beta",
        tool_name: "web_search",
        canonical_args: "{ \"q\" : \"cp language\" }",
    }, 11_000)?;
    defer res.deinit();
    // res.outcome == LookupOutcome.FreshHit
}
```

## 关键导出符号

- **核心引擎**：`ToolCacheEngine`
- **配置与策略**：`ToolCacheConfig`, `TenantQuotaInput`, `TenantQuotaView`, `ToolPolicyInput`, `ToolPolicyView`
- **缓存读写与失效**：`CacheScope`, `LookupOutcome`, `CacheKeyInput`, `CachePutInput`, `NegativePutInput`, `LookupResult`, `PutReceipt`, `InvalidationReport`, `SweepReport`, `CacheEntrySummary`, `CacheEntryList`
- **Singleflight 请求合并**：`InFlightRole`, `InFlightBeginInput`, `InFlightTicket`, `InFlightCompleteInput`, `InFlightCompleteReceipt`, `InFlightFailReceipt`, `InFlightView`, `InFlightList`
- **统计、审计与归档**：`CacheStats`, `TenantCacheStats`, `CacheAuditKind`, `CacheAuditEvent`, `CacheAuditList`, `ArchiveHeader`, `RestoreReport`, `TLC_MAGIC`, `TLC_HEADER_SIZE`
- **工具函数**：`canonicalizeArgs`, `computeCanonicalArgsHash`, `computePayloadHash`, `buildCanonicalCacheKey`, `inspectArchiveHeader`

## 许可证

MIT
