# `@agent/toolCache`

Pure-CP, zero-FFI multi-tenant AI Agent **deterministic tool-call cache, hard byte-budget LRU eviction, TTL + Stale-While-Revalidate (SWR) + negative caching + tag invalidation, Singleflight in-flight request coalescing, and RFC 8878 Zstd (`"TLC1"`) warm-start archive**.

Built for Capdux, CapClaw, and CapCode fleets running tens of thousands of concurrent Agents invoking expensive external tools (Web Search, Document Fetch, Code Search, Read-Only SQL, MCP tools).

## Features

1. **Canonical Cache Keys & Dual-Scope Isolation (`CacheScope`)**:
   - `TenantPrivate`: strictly isolated per `(tenant_id, tool_name, canonical_args_hash)`.
   - `GlobalReadOnly`: cross-tenant shared cache for deterministic read-only public queries.
   - Whitespace-insensitive JSON argument canonicalizer (`canonicalizeArgs`, `computeCanonicalArgsHash`) with deterministic FNV-1a64 digests.
2. **Hard Byte-Budget LRU Eviction & Per-Tenant Quotas**:
   - Exact byte accounting for every entry (`entry_bytes` includes key, payload, metadata, tags, and fixed struct overhead).
   - Rejects oversized entries upfront with `ToolCacheError.EntryTooLarge` before mutating state.
   - Enforces per-tenant byte/entry quotas (`setTenantQuota`) first, then global byte/entry caps via monotonic `lru_clock` LRU eviction.
3. **TTL + Stale-While-Revalidate (SWR) + Negative Cache + Tag Invalidation**:
   - `FreshHit` within TTL, `StaleHit` with `needs_background_refresh = true` inside SWR grace window, `NegativeHit` for short-TTL 404/invalid-symbol shielding, and `Miss` on expiration or absence.
   - Bulk invalidation by tag (`invalidateTag`), by tool (`invalidateTool`), by tenant (`invalidateTenant`), and active expiration sweeping (`sweepExpired`).
4. **Singleflight In-Flight Request Coalescing**:
   - `beginInFlight`: first concurrent caller becomes `Leader`; subsequent callers for the same canonical key become `CoalescedWaiter` with zero duplicate upstream tool execution.
   - `completeInFlight`: populates cache, clears lock, returns coalesced waiter IDs, and credits saved latency & estimated cost.
   - `failInFlight` & `reclaimExpiredInFlight`: releases lock immediately on upstream failure or lease expiration for clean retry.
5. **RFC 8878 Zstd (`"TLC1"`) Warm-Start Archive & Cold Restore**:
   - 36-byte self-verifying `"TLC1"` header with dual FNV-1a64 checksums (raw + compressed) via `cap:pack`.
   - Full (`exportArchive`) and single-tenant (`exportTenantArchive`) export, single-bit tamper detection (`ChecksumMismatch`), and atomic cross-instance cold restore (`restoreFromArchive`).
6. **Zero FFI & Deterministic RAII**:
   - Explicit `std.mem.Allocator`, idempotent `~init()` / `deinit()` on all owned types, verified **0 bytes leaked** under `std.heap.DebugAllocator(.{})`.
7. **Side-Effect Cacheability Classification (`src/sideEffect.cp`)**:
   - `ToolSideEffectMode` & `isSideEffectCacheable`: zero-alloc side-effect mode classification determining whether a tool call result is eligible for caching.

## Quick Start

```cp
const std = @import("std");
import {
    ToolCacheEngine,
    ToolPolicyInput,
    CachePutInput,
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

    // 1. Register per-tool caching policy
    cache.setToolPolicy(ToolPolicyInput {
        tool_name: "web_search",
        default_scope: .GlobalReadOnly,
        ttl_ms: 120_000,
        swr_window_ms: 60_000,
        negative_ttl_ms: 5_000,
        estimated_cost_micros: 2_500,
    })?;

    // 2. Singleflight coalescing on cache miss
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

    // 3. Cross-tenant GlobalReadOnly hit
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

## Key Exports

- **Engine**: `ToolCacheEngine`
- **Config & Policies**: `ToolCacheConfig`, `TenantQuotaInput`, `TenantQuotaView`, `ToolPolicyInput`, `ToolPolicyView`
- **Cache Operations**: `CacheScope`, `LookupOutcome`, `CacheKeyInput`, `CachePutInput`, `NegativePutInput`, `LookupResult`, `PutReceipt`, `InvalidationReport`, `SweepReport`, `CacheEntrySummary`, `CacheEntryList`
- **Singleflight**: `InFlightRole`, `InFlightBeginInput`, `InFlightTicket`, `InFlightCompleteInput`, `InFlightCompleteReceipt`, `InFlightFailReceipt`, `InFlightView`, `InFlightList`
- **Observability & Archive**: `CacheStats`, `TenantCacheStats`, `CacheAuditKind`, `CacheAuditEvent`, `CacheAuditList`, `ArchiveHeader`, `RestoreReport`, `TLC_MAGIC`, `TLC_HEADER_SIZE`
- **Utilities**: `canonicalizeArgs`, `computeCanonicalArgsHash`, `computePayloadHash`, `buildCanonicalCacheKey`, `inspectArchiveHeader`

## License

MIT
