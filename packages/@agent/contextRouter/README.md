# `@agent/contextRouter`

Pure-CP, zero-FFI multi-tenant LLM prompt prefix cache planner, exact + 3-gram Jaccard semantic response cache with TTL/LRU eviction, adaptive token-budget context compactor, and RFC 8878 Zstd (`"CTX1"`) self-verifying lossless tenant archive/restore.

Designed to cut multi-tenant LLM token cost and latency directly in **CapClaw**, **CapCode**, and **Harness** agent runtimes.

## Features

- **Prompt Prefix Cache Planner (`PrefixCachePlanner` / `PrefixPlan`)**:
  - Computes deterministic SHA-256 fingerprints over `system_prompt`, `tool_schemas`, and cumulative conversation prefixes (`prefix_sha256_hex`, `base_prefix_sha256_hex`).
  - Estimates `cached_prefix_tokens`, `uncached_suffix_tokens`, and `estimated_cache_hit_bps` across multi-turn conversations, and detects prefix busts (`SystemPromptChanged`, `ToolSchemasChanged`, `HistoryDiverged`).
- **Multi-Tenant Exact + Near-Duplicate Semantic Cache (`ContextRouterHub` / `CacheLookupResult`)**:
  - Strictly isolated by `(tenant_id, model_id)` with zero cross-tenant sharing or leakage.
  - Serves O(1) normalized-text exact matches (`ExactHit`) and falls back to zero-FFI token 3-gram Jaccard similarity lookup (`SemanticHit`, `similarity_bps >= min_similarity_bps`) with TTL expiration and per-tenant LRU eviction.
  - Tracks live telemetry: `exact_hits`, `semantic_hits`, `misses`, `evictions`, `expired_evictions`, `saved_prompt_tokens`, and `saved_completion_tokens`.
- **Adaptive Token-Budget Context Compactor (`compactContextToBudget` / `CompactedContext`)**:
  - Preserves System Prompt and the most recent `keep_recent_turns` turns intact under `max_context_tokens`.
  - Applies head+tail truncation (`[... omitted N chars ...]`) to oversized historical tool outputs first, then folds oldest middle turns until fitting within budget.
- **RFC 8878 Zstd (`"CTX1"`) Tenant Archive & Cross-Instance Restore**:
  - `exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader` wrap serialized tenant cache entries and telemetry in a 36-byte `"CTX1"` dual FNV-1a checksum Zstd frame via `cap:pack`, rejecting tampered frames and cross-tenant restores.
- **Deterministic RAII**:
  - `~init()` / `deinit()` idempotent resource cleanup verified with `std.heap.DebugAllocator(.{})` (0 bytes leaked).
- **Zero-Allocation Compaction, Prompt-Cache Breakpoints & Section Budget Submodules (`toolPairCompactor`, `cacheBreakpoints`, `sectionBudget`)**:
  - `src/toolPairCompactor.cp`: `validateToolPairIntegrity`, `markOrphanToolMessages`, `planContextCompaction` (`CompactMessage`, `CompactionConfig`, `CompactionPlan`, `ToolPairIntegrityReport`), and `ContextWindowAdvisor` (`ContextStatus`, `ContextReport`).
  - `src/cacheBreakpoints.cp`: `planPromptCacheBreakpoints` & `computePrefixMatchTokens` (`PromptBlockKind`, `PromptBlockDesc`, `CachePlanConfig`, `CachePlanResult`).
  - `src/sectionBudget.cp`: `allocateContextBudget` (`ContextSectionRequest`, `ContextSectionAlloc`, `ContextBudgetSummary`) two-phase priority + weighted water-filling token allocator.

## Quick Start

```cp
const std = @import("std");
import {
    ChatMessage,
    PrefixCachePlanner,
    CachePutInput,
    ContextRouterHub,
    CompactionPolicy,
    compactContextToBudget,
} from "@agent/contextRouter";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    // 1. Plan Prompt Prefix Cache reuse
    let planner = PrefixCachePlanner.init(alloc);
    defer planner.deinit();

    const plan = planner.plan(
        "tenant-acme:sess-01",
        "You are a concise systems assistant.",
        &.{ "{\"name\":\"read_file\"}" },
        &.{ ChatMessage { role: .User, content: "Inspect build.cp" } },
    )?;
    * = plan;

    // 2. Multi-tenant Exact + 3-Gram Jaccard Semantic Cache
    let hub = ContextRouterHub.init(alloc);
    defer hub.deinit();

    * = hub.putCache(CachePutInput {
        tenant_id: "tenant-acme",
        model_id: "cap-coder-v2",
        query_text: "How do I configure Zstd compression level in Cap pack module?",
        response_text: "Call zstdCompressWithLevel(alloc, data, 3, true) from cap:pack.",
        prompt_tokens: 420,
        completion_tokens: 180,
        now_ms: 1000,
        ttl_ms: 60000,
    })?;

    const hit = hub.lookupCache(
        "tenant-acme",
        "cap-coder-v2",
        "How do I configure Zstd compression level in Cap pack library",
        1500,
        5500,
        alloc,
    )?;
    defer hit.deinit(alloc);

    // 3. Adaptive Token-Budget Compaction
    const compacted = compactContextToBudget(alloc, &.{
        ChatMessage { role: .System, content: "You are a systems debugger." },
        ChatMessage { role: .User, content: "Check latest test run." },
    }, CompactionPolicy { max_context_tokens: 256, keep_recent_turns: 1 })?;
    defer compacted.deinit(alloc);
}
```

## Testing

```bash
cap test -m cap/test/testCapAgentContextRouter.cp
```
