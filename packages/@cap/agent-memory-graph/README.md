# `@cap/agent-memory-graph`

**100% Pure-CP, zero-FFI, multi-tenant AI Agent bi-temporal knowledge graph & episodic memory engine** with functional fact conflict supersession, time-travel multi-hop BFS subgraph retrieval, shortest path reasoning, compact LLM context rendering, Markdown operations reports, and RFC 8878 Zstd (`"MGR1"`) cold archive.

Designed to complement `@cap/agent-rag-index` (vector/BM25 retrieval) by providing Zep/Graphiti-grade structured long-term relational memory for **CapClaw / CapCode / CapRead / Capdux**.

## Key Capabilities

1. **Multi-Tenant Bi-Temporal Entities & Directed Relations (`MemoryGraphHub`)**:
   - Physically isolated tenant partitions (`ensureTenant`, `removeTenant`, `hasTenant`).
   - Versioned typed entities (`upsertEntity`, `getEntity`, `removeEntity`, `listEntities`, `searchEntitiesByType`, `findEntitiesByName`) with attributes and basis-point confidence (`0..10_000` bps).
   - Directed relation triples carrying bi-temporal validity intervals `[valid_from_ms, valid_until_ms)` (`NO_EXPIRY_MS = 0` for open-ended active facts), `recorded_at_ms`, `source_episode_id` provenance, and manual invalidation (`invalidateRelation`).
2. **Automatic Functional Fact Conflict Supersession (`assertFunctionalFact`)**:
   - For single-valued predicates (`prefers_model`, `owned_by`, `current_role`, `default_vcs`), asserting a new fact automatically closes overlapping active facts on `(tenant, source_id, relation)` by setting `valid_until_ms = new_valid_from_ms`, transitioning status to `EdgeStatus.Superseded`, and recording `superseded_by_edge_id` lineage—never losing historical memory.
   - `getFactHistory` returns the complete chronological evolution chain of `(source_id, relation)`.
3. **Time-Travel Multi-Hop BFS Subgraph Retrieval & Shortest Path (`traverseNeighborhood` / `findShortestPath` / `renderSubgraphContext`)**:
   - Evaluates the graph at any historical timestamp `as_of_ms` with cycle-safe, bounded-depth BFS traversal (`Outgoing` / `Incoming` / `Both`), relation-type filter, and minimum confidence filter.
   - Finds shortest relation paths between entities at any `as_of_ms` slice.
   - Renders retrieved subgraphs directly into deterministic, token-compact LLM prompt context (`renderSubgraphContext`) with strict `max_chars` budget enforcement.
4. **RFC 8878 Zstd (`"MGR1"`) Cold Archive & Lossless Recovery**:
   - 36-byte dual FNV-1a64 self-verifying `"MGR1"` binary frame compressed via `cap:pack`.
   - Full-hub (`exportArchive`) and single-tenant privacy-isolated (`exportTenantArchive`) export, single-bit tamper detection (`ChecksumMismatch`), and atomic staged cross-instance restore (`importArchive`).
   - Explicit `std.mem.Allocator` + idempotent `~init()`/`deinit()` RAII verified with `std.heap.DebugAllocator(.{})` at **0 bytes leaked**.

## Quick Start

```cp
const std = @import("std");
import {
    MemoryGraphHub,
    EntityInput,
    RelationInput,
    TraversalOptions,
    ShortestPathOptions,
    ContextRenderOptions,
    renderSubgraphContext,
} from "@cap/agent-memory-graph";

pub fn main(): void! {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer _ = gpa.deinit();
    const alloc = gpa.allocator();

    let hub = MemoryGraphHub.init(alloc)?;
    defer hub.deinit();

    // 1. Upsert entities
    let u = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "acme",
        entity_id: "user:alice",
        entity_type: "user",
        name: "Alice",
        summary: "Principal AI Architect",
        now_ms: 1_000,
    })?;
    defer u.deinit();

    let m1 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "acme",
        entity_id: "model:sonnet",
        entity_type: "model",
        name: "Claude Sonnet",
        now_ms: 1_000,
    })?;
    defer m1.deinit();

    let m2 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "acme",
        entity_id: "model:gemini",
        entity_type: "model",
        name: "Gemini Pro",
        now_ms: 1_000,
    })?;
    defer m2.deinit();

    // 2. Assert functional facts over time (automatic conflict supersession)
    let f1 = hub.assertFunctionalFact(alloc, RelationInput {
        tenant_id: "acme",
        edge_id: "pref-1",
        source_id: "user:alice",
        relation: "prefers_model",
        target_id: "model:sonnet",
        fact_text: "Alice used Sonnet in Q1",
        valid_from_ms: 1_000,
    })?;
    defer f1.deinit();

    let f2 = hub.assertFunctionalFact(alloc, RelationInput {
        tenant_id: "acme",
        edge_id: "pref-2",
        source_id: "user:alice",
        relation: "prefers_model",
        target_id: "model:gemini",
        fact_text: "Alice switched to Gemini Pro in Q2",
        valid_from_ms: 5_000,
    })?;
    defer f2.deinit();

    // 3. Time-travel multi-hop traversal at t=2_000 (sees Q1 preference)
    let sub = hub.traverseNeighborhood(alloc, "acme", "user:alice", TraversalOptions {
        as_of_ms: 2_000,
        max_depth: 2,
        direction: .Outgoing,
    })?;
    defer sub.deinit();

    const prompt_ctx = renderSubgraphContext(alloc, sub, ContextRenderOptions {
        max_chars: 1_024,
    })?;
    defer alloc.free(prompt_ctx);
    std.debug.print("{s}\n", .{prompt_ctx});
}
```

## License

MIT
