# `@cap/agent-tenant-quota`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户资源配额统一总控闸门，专为 Capdux 单机万级租户硬性资源隔离防线打造。

## 核心能力

1. **五维多租户硬配额模型（`TenantQuotaHub` / `TenantTier` / `QuotaLimits`）**
   - 内置预设档位（`Free` / `Pro` / `Enterprise` / `Custom`），统一管控 5 项硬配额：
     1. `max_concurrent_runs`：最大并发执行槽位，支持 `lease_ttl_ms` 超时自动回收防止僵尸槽位泄漏；
     2. `max_rpm`：滑动 60 秒请求速率上限；
     3. `max_memory_bytes`：租户热/温常驻内存字节配额；
     4. `max_storage_bytes`：租户冷归档/工作区磁盘字节配额；
     5. `max_daily_cost_micros`：租户每日大模型成本上限（微美元），按 UTC 零点自动滚动清零。
2. **原子准入与租约全生命周期管理（`acquireRunLease` / `releaseRunLease` / `renewRunLease` / `reclaimExpiredLeases`）**
   - 单次准入原子校验租户暂停状态（`TenantSuspended`）、并发槽位（`ConcurrencyLimitExceeded`）、滑动 RPM（`RateLimitExceeded`）、内存与存储配额（`MemoryQuotaExceeded` / `StorageQuotaExceeded`）、日预算（`DailyCostQuotaExceeded`）以及全局集群水位，全部通过后签发单调递增 `lease_id`；
   - 提供 `updateMemoryUsage`、`updateStorageUsage`、`recordCost`、`suspendTenant`、`resumeTenant`、无副作用预检 `canAdmit`、基点利用率快照 `getTenantSnapshot`（含 5 项 `*_util_bps` 与 `peakUtilBps()`）以及高水位热点租户排序 `listHotTenants`。
3. **全局集群容量守卫（`ClusterAdmissionPolicy`）**
   - 保护集群总并发与总内存上限；
   - 极端过载时按 `pro_reserve_bps` 与 `enterprise_reserve_bps` 分级泄流，优先保障 **`Enterprise > Pro > Free`**（拒绝时返回 `ClusterOverloaded`）。
4. **RFC 8878 Zstd（`"QTA1"`）配额配置与状态归档**
   - 基于 `cap:pack` 封装 36 字节 `"QTA1"` 双 FNV-1a 自校验帧（`exportArchive` / `importArchive` / `inspectArchiveHeader`），跨实例无损恢复全部租户配额策略、暂停状态与当日累计消费。

## 运行测试

```bash
cap test -m cap/test/testCapAgentTenantQuota.cp
```
