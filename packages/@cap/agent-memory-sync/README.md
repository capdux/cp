# `@cap/agent-memory-sync`

Pure-CP, zero-FFI, cross-platform (**Linux / macOS / Windows**) multi-tenant **Hot / Warm / Cold** tiered agent memory compressor and archive manager powered by RFC 8878 Zstd (`cap:pack`) — engineered for ultra-low-RAM single-host Capdux hosting of 10,000+ concurrent AI agent tenants.

## Features

- **Three-Tier Memory Lifecycle (`MemoryTier`: `Hot` / `Warm` / `Cold`)**:
  - **Hot Tier**: Plaintext raw bytes (active conversation context, tool working sets) resident in heap memory for zero-latency read/write.
  - **Warm Tier**: Cross-platform application-layer RFC 8878 Zstd compressed memory pool (`cap:pack`, no OS `zswap` dependency). Idle tenant entries are compressed in-place and original plaintext buffers are freed immediately.
  - **Cold Tier (`"AMS1"` Archive Frames)**: Self-verifying binary frames embedding `tenant_id`, `entry_key`, version, priority, timestamps, plaintext FNV-1a checksum, full-frame FNV-1a checksum, and Zstd payload — ready for batch export (`exportColdFrames` / `exportAllColdFrames`) to SQLite or object storage with complete heap eviction and transparent on-demand wake-up (`hydrateColdFrame` / `hydrateColdFrameForTenant`).
- **Watermark & Idle-TTL Scheduler (`TieredMemoryPool`)**:
  - Configurable `hot_budget_bytes`, `warm_budget_bytes`, `hot_idle_ttl_ms`, `warm_idle_ttl_ms`, and per-tenant Zstd compression levels (`setTenantPolicy`, default Warm level 3, Cold level 6).
  - Priority-aware LRU eviction (`Low` -> `Normal` -> `High`; `Pinned` preserved from automatic demotion).
  - Transparent `Warm -> Hot` promotion on `get()` with LRU refresh.
  - Strict `tenant_id` isolation (`deleteTenant`, `tenantStats`, `listTenantKeys`, `exportColdFrames`) with zero cross-tenant key collision.
- **Real-Time RAM Savings Observability (`PoolMetrics` / `TenantTierStats`)**:
  - Tracks `hot_entries`, `warm_entries`, `cold_evicted_entries`, `hot_bytes`, `warm_raw_bytes`, `warm_compressed_bytes`, `ram_saved_bytes`, `ram_savings_percent`, and `effective_compression_ratio` in real time.

## Quick Example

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
* = pool.tick(40_000)?; // Hot -> Warm Zstd compression

let hit = pool.get(alloc, "tenant-acme", "ctx:main", 41_000)?;
defer hit.deinit(alloc); // Transparently promoted Warm -> Hot

let batch = pool.exportColdFrames(alloc, "tenant-acme")?;
defer batch.deinit(alloc);
```

## License

MIT
