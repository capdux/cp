# `@cap/agent-memory-sync`

100% 纯 CP、零 FFI、跨 **Linux / macOS / Windows** 通用的多租户 **热 / 温 / 冷（Hot / Warm / Cold）三态 Agent 内存压缩与分级归档管理器**，基于 `cap:pack` RFC 8878 Zstd 与确定性 `~init()` / `deinit()` RAII，直接服务 Capdux 单机上万租户极致低内存托管。

## 核心特性

- **三态分层内存模型（`MemoryTier`: `Hot` / `Warm` / `Cold`）**：
  - **Hot 态**：明文原始字节（活跃对话上下文、工具工作集）驻留内存，零延迟读写。
  - **Warm 态**：跨平台应用层 RFC 8878 Zstd 压缩内存池（基于 `cap:pack`，不依赖 OS `zswap`，Linux/macOS/Windows 100% 一致），将空闲租户状态原地压缩驻留内存，立即释放原始明文堆内存。
  - **Cold 态（`"AMS1"` 自校验归档帧）**：将冷状态编码为含 `tenant_id`、`entry_key`、版本号、优先级、时间戳、明文 FNV-1a 校验和、全帧 FNV-1a 校验和与 Zstd 载荷的 `"AMS1"` 二进制帧，支持批量导出（`exportColdFrames` / `exportAllColdFrames`）至外部 SQLite / 对象存储并从堆内存彻底驱逐，按需通过 `hydrateColdFrame` / `hydrateColdFrameForTenant` 透明唤醒。
- **水位线自动分层调度与优先级 LRU 驱逐（`TieredMemoryPool`）**：
  - 支持配置 `hot_budget_bytes`、`warm_budget_bytes`、`hot_idle_ttl_ms`、`warm_idle_ttl_ms` 及按租户定制 Zstd 压缩级别（`setTenantPolicy`，默认 Warm 3 级、Cold 6 级）。
  - `put` / `get`（命中 Warm 自动无损解压升回 Hot 并刷新 LRU 时间戳） / `tick`（按空闲 TTL 与水位线自动按优先级 + LRU 执行 `Hot -> Warm` 压缩与 `Warm -> Cold` 归档驱逐，`Pinned` 条目受保护）。
  - 严格按 `tenant_id` 隔离（`deleteTenant`、`tenantStats`、`listTenantKeys`、`exportColdFrames`），不同租户同名 `key` 零串台。
- **实时内存节省可观测性（`PoolMetrics` / `TenantTierStats`）**：
  - 实时精确跟踪 `hot_entries`、`warm_entries`、`cold_evicted_entries`、`hot_bytes`、`warm_raw_bytes`、`warm_compressed_bytes`、`ram_saved_bytes`、`ram_savings_percent` 与 `effective_compression_ratio`。

## 快速示例

```cp
const std = @import("std");
import {
    TieredMemoryPool,
    PoolConfig,
    EntryPriority,
} from "@cap/agent-memory-sync";

const alloc = std.heap.page_allocator;
let pool = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
    hot_budget_bytes: 16 * 1024 * 1024,
    warm_budget_bytes: 64 * 1024 * 1024,
    hot_idle_ttl_ms: 30_000,
    warm_idle_ttl_ms: 300_000,
    zstd_level: 3,
    cold_zstd_level: 6,
})?;
defer pool.deinit();

* = pool.put("tenant-acme", "ctx:main", "{\"messages\":[...]}", 1_000, .Normal)?;
* = pool.tick(40_000)?; // Hot -> Warm Zstd 压缩

let hit = pool.get(alloc, "tenant-acme", "ctx:main", 41_000)?;
defer hit.deinit(alloc); // 命中 Warm 自动解压升回 Hot

let batch = pool.exportColdFrames(alloc, "tenant-acme")?;
defer batch.deinit(alloc);
```

## 许可证

MIT
