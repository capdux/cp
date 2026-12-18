// ============================================================================
// Batch 138a: 7-Package Hybrid Knowledge Graph + Vector RAG + Bi-Temporal
// Memory Full-Stack Zero-Leak E2E Test Suite (40th Package Capstone E2E)
// ============================================================================
// Exercises 7 pure-CP, zero-FFI @cap/* packages under a single
// `std.heap.DebugAllocator(.{})` per scenario with strict 0-bytes-leaked check:
//   1. @cap/agent-memory-graph   — Multi-tenant bi-temporal knowledge graph,
//                                  assertFunctionalFact supersession, BFS
//                                  neighborhood, shortest path, LLM context
//                                  rendering & RFC 8878 Zstd ("MGR1") archive
//   2. @cap/agent-rag-index      — Hybrid Okapi BM25 + Int8 quantized vector
//                                  RRF retrieval & ("RAG1") Zstd archive
//   3. @cap/agent-doc-chunker    — Structure-aware Markdown chunking, citation
//                                  verification & ("DCK1") Zstd archive
//   4. @cap/agent-context-router — Adaptive token-budget compaction, SHA-256
//                                  prefix cache planner & exact/semantic cache
//   5. @cap/agent-session-replay — Deterministic FlightRecorder trajectory log
//   6. @cap/agent-audit-trail    — SHA-256 tamper-evident hash chain, secret
//                                  redaction & ("AUD1") Zstd archive
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression &
//                                  ("AMS1") cold frame hydration
//
// Scenarios:
//   1. DocChunkerHub -> RagIndexHub + MemoryGraphHub -> traverseNeighborhood +
//      findShortestPath + renderSubgraphContext -> ContextRouter assembly ->
//      FlightRecorder trajectory recording
//   2. Bi-temporal knowledge evolution & time-travel (`assertFunctionalFact`
//      automatic `valid_until_ms` closure + `superseded_by_edge_id` lineage,
//      `as_of_ms = T1` vs `T2` vs `T3`) + AuditTrailHub SHA-256 tamper-evident log
//   3. Multi-tenant "MGR1" + "RAG1" + "DCK1" + "AUD1" Zstd archives ->
//      TieredMemoryPool -> "AMS1" cold frames -> cross-tenant isolation &
//      single-bit tamper (`ChecksumMismatch`) -> cold restore into fresh
//      instances with 100% lossless time-travel, shortest path, RAG & audit continuity

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    MGR_MAGIC,
    MGR_HEADER_SIZE,
    NO_EXPIRY_MS,
    MemoryGraphError,
    EdgeStatus,
    TraversalDirection,
    AttrKv,
    EntityInput,
    RelationInput,
    TraversalOptions,
    ShortestPathOptions,
    ContextRenderOptions,
    MemoryGraphHub,
    inspectArchiveHeader as inspectMgrArchiveHeader,
    renderSubgraphContext,
} from "@cap/agent-memory-graph";

import {
    RAG_MAGIC,
    RagError,
    DocumentChunk,
    HybridSearchOptions,
    RagHit,
    RagIndexHub,
    inspectArchiveHeader as inspectRagArchiveHeader,
} from "@cap/agent-rag-index";

import {
    DCK_MAGIC,
    DCK_HEADER_SIZE,
    DocFormat,
    ChunkConfig as DocChunkConfig,
    DocChunkerHub,
    inspectArchiveHeader as inspectDckArchiveHeader,
} from "@cap/agent-doc-chunker";

import {
    MessageRole,
    ChatMessage,
    CompactionPolicy,
    PrefixCachePlanner,
    CachePutInput,
    ContextRouterHub,
    compactContextToBudget,
} from "@cap/agent-context-router";

import {
    FlightRecorder,
    GuardrailAction,
} from "@cap/agent-session-replay";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader as inspectAudArchiveHeader,
} from "@cap/agent-audit-trail";

import {
    AMS_MAGIC,
    MemorySyncError,
    MemoryTier,
    EntryPriority,
    PoolConfig,
    ColdFrameBatch,
    TieredMemoryPool,
    inspectColdFrameHeader,
} from "@cap/agent-memory-sync";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn approxEq(a: f32, b: f32, eps: f32): bool {
    return @abs(a - b) <= eps;
}

fn buildHybridRagBlock(alloc: std.mem.Allocator, hits: []const RagHit): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    buf.appendSlice(alloc, "[Vector+BM25 RAG Citations]\n") catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < hits.len) {
        const h = &hits[i];
        let hdr_buf: [160]u8 = undefined;
        const hdr = std.fmt.bufPrint(
            &hdr_buf,
            "- ({d}) doc={s}#{d} rrf={d:.4}: ",
            .{ i + 1, h.doc_id, h.chunk_idx, h.rrf_score },
        ) catch unreachable;
        buf.appendSlice(alloc, hdr) catch return error.OutOfMemory;
        buf.appendSlice(alloc, h.text) catch return error.OutOfMemory;
        buf.appendSlice(alloc, "\n") catch return error.OutOfMemory;
        i += 1;
    }
    return buf.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

fn buildVerboseTraceLog(alloc: std.mem.Allocator, lines: usize): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    let i: usize = 0;
    while (i < lines) {
        let line_buf: [160]u8 = undefined;
        const line = std.fmt.bufPrint(
            &line_buf,
            "[trace-line-{d:0>3}] span=graph_rag_eval latency_ms=11 hops=3 status=ok\n",
            .{i},
        ) catch unreachable;
        buf.appendSlice(alloc, line) catch return error.OutOfMemory;
        i += 1;
    }
    return buf.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

// ============================================================================
// Scenario 1: Hybrid Knowledge Graph + Vector RAG + ContextRouter + FlightRecorder
// ============================================================================

test("1. Hybrid Graph+RAG E2E — DocChunker -> RagIndex + MemoryGraph -> ContextRouter -> FlightRecorder", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-acme";
        const model = "claude-sonnet-4";
        const t0_ms: i64 = 1_760_500_000_000;

        // --------------------------------------------------------------------
        // Step 1: Structure-aware document chunking via DocChunkerHub
        // --------------------------------------------------------------------
        let chunker = DocChunkerHub.init(alloc);
        defer chunker.deinit();

        const arch_doc =
            "# Payments Platform Architecture\n\n" ++
            "## Checkout Service\n" ++
            "Checkout Gateway is maintained by Alice Chen and calls Ledger Engine via internal RPC.\n" ++
            "Strict p99 latency SLO is 40ms with zero-leak RAII memory budgets.\n\n" ++
            "## Ledger Engine\n" ++
            "Ledger Engine persists double-entry journal rows into Primary Postgres Cluster.\n" ++
            "Failover snapshots are archived with Zstd frames for deterministic recovery.\n\n" ++
            "## Incident Runbook\n" ++
            "During checkout latency spikes, inspect Ledger Engine queue depth and Primary Postgres lock waits.\n";

        const chunk_cfg = DocChunkConfig {
            format: DocFormat.Markdown,
            max_chunk_bytes: 220,
            min_chunk_bytes: 24,
            overlap_bytes: 0,
            preserve_code_blocks: true,
            preserve_tables: true,
            include_heading_prefix: true,
        };

        const ingest_rep = chunker.ingestDocument(tenant, "docs/payments_arch.md", arch_doc, chunk_cfg, t0_ms)?;
        expect(!ingest_rep.is_update);
        expect(ingest_rep.total_chunks >= 3);

        // --------------------------------------------------------------------
        // Step 2: Index chunks into RagIndexHub (BM25 + Int8 quantized vectors)
        // --------------------------------------------------------------------
        let rag = RagIndexHub.init(alloc);
        defer rag.deinit();

        const shared_vec: [8]f32 = [0.20, 0.20, 0.85, 0.80, 0.10, 0.05, 0.05, 0.02];
        * = rag.upsertSharedChunk(
            "global-incident-slo",
            0,
            "payments",
            "Global SLO handbook: combine dependency graph traversal with hybrid RAG citations during incident triage.",
            &shared_vec,
        )?;
        rag.lockSharedKnowledge();

        let ci: usize = 0;
        while (ci < ingest_rep.total_chunks) {
            const ch = chunker.getChunk(tenant, "docs/payments_arch.md", @as(u32, @intCast(ci))).?;
            let emb: [8]f32 = [0.90, 0.85, 0.25, 0.15, 0.10, 0.08, 0.04, 0.02];
            emb[0] = 0.94 - (@as(f32, @floatFromInt(ci)) * 0.05);
            emb[1] = 0.88 - (@as(f32, @floatFromInt(ci)) * 0.03);
            * = rag.upsertChunk(DocumentChunk {
                tenant_id: tenant,
                doc_id: "docs/payments_arch.md",
                chunk_idx: @as(u32, @intCast(ci)),
                namespace: "payments",
                text: ch.text,
                embedding: &emb,
            })?;
            ci += 1;
        }

        // --------------------------------------------------------------------
        // Step 3: Populate bi-temporal knowledge graph in MemoryGraphHub
        // --------------------------------------------------------------------
        let graph = MemoryGraphHub.init(alloc)?;
        defer graph.deinit();

        const alice_attrs: [1]AttrKv = .{
            AttrKv { key: "team", value: "payments-core" },
        };
        let e_alice = graph.upsertEntity(alloc, EntityInput {
            tenant_id: tenant,
            entity_id: "user:alice",
            entity_type: "engineer",
            name: "Alice Chen",
            summary: "Staff engineer maintaining Checkout Gateway",
            confidence_bps: 9_800,
            attributes: &alice_attrs,
            now_ms: 1_000,
        })?;
        defer e_alice.deinit();

        let e_checkout = graph.upsertEntity(alloc, EntityInput {
            tenant_id: tenant,
            entity_id: "svc:checkout",
            entity_type: "service",
            name: "Checkout Gateway",
            summary: "Public payments ingress with 40ms p99 SLO",
            confidence_bps: 9_900,
            now_ms: 1_000,
        })?;
        defer e_checkout.deinit();

        let e_ledger = graph.upsertEntity(alloc, EntityInput {
            tenant_id: tenant,
            entity_id: "svc:ledger",
            entity_type: "service",
            name: "Ledger Engine",
            summary: "Double-entry accounting microservice",
            confidence_bps: 9_700,
            now_ms: 1_000,
        })?;
        defer e_ledger.deinit();

        let e_pg = graph.upsertEntity(alloc, EntityInput {
            tenant_id: tenant,
            entity_id: "db:postgres",
            entity_type: "database",
            name: "Primary Postgres Cluster",
            summary: "Transactional ACID store for ledger journals",
            confidence_bps: 9_950,
            now_ms: 1_000,
        })?;
        defer e_pg.deinit();

        let r1 = graph.addRelation(alloc, RelationInput {
            tenant_id: tenant,
            edge_id: "edge:maintains",
            source_id: "user:alice",
            relation: "maintains",
            target_id: "svc:checkout",
            fact_text: "Alice Chen maintains Checkout Gateway",
            source_episode_id: "ep-doc-ingest-1",
            confidence_bps: 9_800,
            valid_from_ms: 1_000,
        })?;
        defer r1.deinit();

        let r2 = graph.addRelation(alloc, RelationInput {
            tenant_id: tenant,
            edge_id: "edge:calls-ledger",
            source_id: "svc:checkout",
            relation: "calls_rpc",
            target_id: "svc:ledger",
            fact_text: "Checkout Gateway calls Ledger Engine via internal RPC",
            source_episode_id: "ep-doc-ingest-1",
            confidence_bps: 9_900,
            valid_from_ms: 1_000,
        })?;
        defer r2.deinit();

        let r3 = graph.addRelation(alloc, RelationInput {
            tenant_id: tenant,
            edge_id: "edge:persists-pg",
            source_id: "svc:ledger",
            relation: "writes_to",
            target_id: "db:postgres",
            fact_text: "Ledger Engine persists journal rows into Primary Postgres Cluster",
            source_episode_id: "ep-doc-ingest-1",
            confidence_bps: 9_950,
            valid_from_ms: 1_000,
        })?;
        defer r3.deinit();

        // --------------------------------------------------------------------
        // Step 4: Multi-hop BFS + Shortest Path + Subgraph Context Rendering
        // --------------------------------------------------------------------
        let subgraph = graph.traverseNeighborhood(alloc, tenant, "user:alice", TraversalOptions {
            as_of_ms: 2_000,
            max_depth: 3,
            direction: TraversalDirection.Outgoing,
        })?;
        defer subgraph.deinit();
        expect_eq(subgraph.nodeCount(), 4);
        expect(!subgraph.truncated);

        let sp = graph.findShortestPath(alloc, tenant, "user:alice", "db:postgres", ShortestPathOptions {
            as_of_ms: 2_000,
            max_depth: 6,
            direction: TraversalDirection.Outgoing,
        })?;
        defer sp.deinit();
        expect(sp.found);
        expect_eq(sp.hop_count, 3);
        expect(std.mem.eql(u8, sp.node_ids[0], "user:alice"));
        expect(std.mem.eql(u8, sp.node_ids[1], "svc:checkout"));
        expect(std.mem.eql(u8, sp.node_ids[2], "svc:ledger"));
        expect(std.mem.eql(u8, sp.node_ids[3], "db:postgres"));

        const graph_ctx = renderSubgraphContext(alloc, subgraph, ContextRenderOptions {
            max_chars: 2_048,
            include_timestamps: true,
            include_confidence: true,
            include_entity_summaries: true,
        })?;
        defer alloc.free(graph_ctx);
        expect(containsSubstr(graph_ctx, "[MemoryGraph tenant=tenant-acme seed=user:alice"));
        expect(containsSubstr(graph_ctx, "-[calls_rpc]->"));
        expect(containsSubstr(graph_ctx, "-[writes_to]->"));

        // Hybrid RAG recall for the same incident query
        const q_vec: [8]f32 = [0.92, 0.86, 0.25, 0.15, 0.10, 0.08, 0.04, 0.02];
        const user_query = "Which database does Alice's Checkout Gateway transitively depend on during latency spikes?";
        let rag_hits = rag.searchHybrid(
            tenant,
            "Checkout Gateway Ledger Engine Primary Postgres latency spikes",
            &q_vec,
            HybridSearchOptions {
                namespace: "payments",
                top_k: 3,
                include_shared: true,
            },
            alloc,
        )?;
        defer rag_hits.deinit(alloc);
        expect(rag_hits.items.len >= 2);

        const rag_ctx = buildHybridRagBlock(alloc, rag_hits.items)?;
        defer alloc.free(rag_ctx);
        expect(containsSubstr(rag_ctx, "docs/payments_arch.md"));

        // --------------------------------------------------------------------
        // Step 5: Assemble Graph + RAG context via ContextRouter
        // --------------------------------------------------------------------
        const sys_prompt = "You are a GraphRAG SRE Copilot. Combine MemoryGraph dependency paths with RAG citations.";
        const verbose_log = buildVerboseTraceLog(alloc, 28)?;
        defer alloc.free(verbose_log);

        const conv: [9]ChatMessage = [
            ChatMessage { role: .System, content: sys_prompt, name: "" },
            ChatMessage { role: .User, content: "Turn 1: dump raw cluster telemetry.", name: "" },
            ChatMessage { role: .Tool, content: verbose_log, name: "telemetry_dump" },
            ChatMessage { role: .Assistant, content: "Turn 1 summary: checkout p99 spiked to 120ms.", name: "" },
            ChatMessage { role: .User, content: user_query, name: "" },
            ChatMessage { role: .Tool, content: graph_ctx, name: "memory_graph_traverse" },
            ChatMessage { role: .Tool, content: rag_ctx, name: "rag_hybrid_search" },
            ChatMessage { role: .Assistant, content: "Alice maintains Checkout Gateway -> calls_rpc -> Ledger Engine -> writes_to -> Primary Postgres Cluster (3 hops).", name: "" },
            ChatMessage { role: .User, content: "Confirm exact shortest path hops.", name: "" },
        ];

        let compacted = compactContextToBudget(alloc, &conv, CompactionPolicy {
            max_context_tokens: 640,
            keep_recent_turns: 2,
            max_tool_output_chars: 320,
            tool_head_chars: 120,
            tool_tail_chars: 120,
        })?;
        defer compacted.deinit(alloc);
        expect(compacted.saved_tokens > 0);
        expect(compacted.final_tokens <= 640);

        let planner = PrefixCachePlanner.init(alloc);
        defer planner.deinit();
        const tools: [2][]const u8 = [
            "{\"name\":\"memory_graph_traverse\"}",
            "{\"name\":\"rag_hybrid_search\"}",
        ];
        const p_t1: [2]ChatMessage = [
            ChatMessage { role: .User, content: "Inspect checkout topology.", name: "" },
            ChatMessage { role: .Assistant, content: "Topology loaded.", name: "" },
        ];
        const plan1 = planner.plan("sess-graphrag-1", sys_prompt, &tools, &p_t1)?;
        expect(!plan1.prefix_reused);

        const p_t2: [4]ChatMessage = [
            p_t1[0],
            p_t1[1],
            ChatMessage { role: .Tool, content: graph_ctx, name: "memory_graph_traverse" },
            ChatMessage { role: .Tool, content: rag_ctx, name: "rag_hybrid_search" },
        ];
        const plan2 = planner.plan("sess-graphrag-1", sys_prompt, &tools, &p_t2)?;
        expect(plan2.prefix_reused);
        expect_eq(plan2.cached_prefix_tokens, plan1.total_tokens);

        let router = ContextRouterHub.init(alloc);
        defer router.deinit();
        const final_answer = "Alice -> Checkout Gateway -> Ledger Engine -> Primary Postgres Cluster (3 hops). Inspect Ledger Engine queue depth and Postgres lock waits.";
        * = router.putCache(CachePutInput {
            tenant_id: tenant,
            model_id: model,
            query_text: user_query,
            response_text: final_answer,
            prompt_tokens: 480,
            completion_tokens: 42,
            now_ms: t0_ms,
            ttl_ms: 3_600_000,
        })?;
        let hit = router.lookupCache(tenant, model, user_query, t0_ms + 500, 0, alloc)?;
        defer hit.deinit(alloc);
        expect(hit.kind == .ExactHit);
        expect(std.mem.eql(u8, hit.response_text, final_answer));

        // --------------------------------------------------------------------
        // Step 6: Record full GraphRAG execution trajectory in FlightRecorder
        // --------------------------------------------------------------------
        let recorder = FlightRecorder.init(alloc);
        defer recorder.deinit();

        recorder.startSession(tenant, "sess-graphrag-1", t0_ms)?;
        const ev_u = recorder.recordUserInput(tenant, "sess-graphrag-1", t0_ms + 10, user_query)?;
        const ev_g = recorder.recordGuardrail(
            tenant,
            "sess-graphrag-1",
            t0_ms + 15,
            ev_u,
            GuardrailAction.Allow,
            "graphrag-input-check",
            "clean",
        )?;
        const ev_tc1 = recorder.recordToolCall(tenant, "sess-graphrag-1", t0_ms + 20, ev_g, "memory_graph_traverse", "{\"seed\":\"user:alice\",\"depth\":3}")?;
        const ev_tr1 = recorder.recordToolResult(tenant, "sess-graphrag-1", t0_ms + 32, ev_tc1, "memory_graph_traverse", graph_ctx, 12, false, 0)?;
        const ev_tc2 = recorder.recordToolCall(tenant, "sess-graphrag-1", t0_ms + 35, ev_tr1, "rag_hybrid_search", "{\"namespace\":\"payments\",\"top_k\":3}")?;
        const ev_tr2 = recorder.recordToolResult(tenant, "sess-graphrag-1", t0_ms + 48, ev_tc2, "rag_hybrid_search", rag_ctx, 13, false, 0)?;
        * = recorder.recordLlmResponse(tenant, "sess-graphrag-1", t0_ms + 120, ev_tr2, model, final_answer, 480, 42, 650, 72)?;
        * = recorder.endSession(tenant, "sess-graphrag-1", t0_ms + 130, false, "completed_graphrag")?;

        expect(recorder.verifySessionChain(tenant, "sess-graphrag-1")?);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Bi-Temporal Knowledge Evolution, Time-Travel & SHA-256 Audit Chain
// ============================================================================

test("2. Bi-Temporal Evolution & Time-Travel — assertFunctionalFact supersession + AuditTrailHub SHA-256 chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-finops";
        const t1_ms: i64 = 10_000;
        const t2_ms: i64 = 20_000;
        const t3_ms: i64 = 30_000;

        let graph = MemoryGraphHub.init(alloc)?;
        defer graph.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        // Seed entities: user, service, 2 teams, 3 models
        const e_ids: [7][]const u8 = .{
            "user:alice",
            "svc:checkout",
            "team:core",
            "team:payments",
            "model:gpt4o",
            "model:claude-sonnet",
            "model:gemini-pro",
        };
        const e_types: [7][]const u8 = .{
            "user", "service", "team", "team", "model", "model", "model",
        };
        const e_names: [7][]const u8 = .{
            "Alice Chen",
            "Checkout Gateway",
            "Core Platform Team",
            "Payments SRE Team",
            "GPT-4o",
            "Claude Sonnet 4",
            "Gemini 2.5 Pro",
        };
        let i: usize = 0;
        while (i < e_ids.len) {
            let res = graph.upsertEntity(alloc, EntityInput {
                tenant_id: tenant,
                entity_id: e_ids[i],
                entity_type: e_types[i],
                name: e_names[i],
                confidence_bps: 9_800,
                now_ms: 1_000,
            })?;
            res.deinit();
            i += 1;
        }

        // T1 (10_000): Checkout owned_by team:core; Alice prefers model:gpt4o
        let own_v1 = graph.assertFunctionalFact(alloc, RelationInput {
            tenant_id: tenant,
            edge_id: "edge:own-v1",
            source_id: "svc:checkout",
            relation: "owned_by",
            target_id: "team:core",
            fact_text: "Checkout Gateway initially owned by Core Platform Team",
            source_episode_id: "ep-q1-org",
            confidence_bps: 9_400,
            valid_from_ms: t1_ms,
        })?;
        defer own_v1.deinit();
        expect_eq(own_v1.superseded_count, 0);

        let pref_v1 = graph.assertFunctionalFact(alloc, RelationInput {
            tenant_id: tenant,
            edge_id: "edge:pref-v1",
            source_id: "user:alice",
            relation: "prefers_model",
            target_id: "model:gpt4o",
            fact_text: "Alice selected GPT-4o during Q1 pilot",
            source_episode_id: "ep-q1-pref",
            confidence_bps: 9_200,
            valid_from_ms: t1_ms,
        })?;
        defer pref_v1.deinit();
        expect_eq(pref_v1.superseded_count, 0);

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t1_ms,
            category: AuditCategory.ToolExec,
            actor_id: "graph-sync-worker",
            action: "memory_graph:assert_fact",
            summary: "T1 fact baseline: svc:checkout owned_by team:core; user:alice prefers_model model:gpt4o token=sk-live-99887766554433221100aabbccddeeff",
        })?;

        // T2 (20_000): Service ownership migrates to team:payments; Alice switches to claude-sonnet
        let own_v2 = graph.assertFunctionalFact(alloc, RelationInput {
            tenant_id: tenant,
            edge_id: "edge:own-v2",
            source_id: "svc:checkout",
            relation: "owned_by",
            target_id: "team:payments",
            fact_text: "Checkout Gateway transferred to Payments SRE Team",
            source_episode_id: "ep-q2-org",
            confidence_bps: 9_900,
            valid_from_ms: t2_ms,
        })?;
        defer own_v2.deinit();
        expect_eq(own_v2.superseded_count, 1);
        expect(std.mem.eql(u8, own_v2.superseded_edge_ids[0], "edge:own-v1"));

        let pref_v2 = graph.assertFunctionalFact(alloc, RelationInput {
            tenant_id: tenant,
            edge_id: "edge:pref-v2",
            source_id: "user:alice",
            relation: "prefers_model",
            target_id: "model:claude-sonnet",
            fact_text: "Alice migrated coding workflows to Claude Sonnet 4",
            source_episode_id: "ep-q2-pref",
            confidence_bps: 9_700,
            valid_from_ms: t2_ms,
        })?;
        defer pref_v2.deinit();
        expect_eq(pref_v2.superseded_count, 1);
        expect(std.mem.eql(u8, pref_v2.superseded_edge_ids[0], "edge:pref-v1"));

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t2_ms,
            category: AuditCategory.ToolExec,
            actor_id: "graph-sync-worker",
            action: "memory_graph:supersede_fact",
            summary: "T2 supersession: edge:own-v1 -> edge:own-v2 (team:payments); edge:pref-v1 -> edge:pref-v2 (model:claude-sonnet)",
        })?;

        // T3 (30_000): Alice adopts Gemini 2.5 Pro for long-context analysis
        let pref_v3 = graph.assertFunctionalFact(alloc, RelationInput {
            tenant_id: tenant,
            edge_id: "edge:pref-v3",
            source_id: "user:alice",
            relation: "prefers_model",
            target_id: "model:gemini-pro",
            fact_text: "Alice switched long-context review to Gemini 2.5 Pro",
            source_episode_id: "ep-q3-pref",
            confidence_bps: 9_950,
            valid_from_ms: t3_ms,
        })?;
        defer pref_v3.deinit();
        expect_eq(pref_v3.superseded_count, 1);
        expect(std.mem.eql(u8, pref_v3.superseded_edge_ids[0], "edge:pref-v2"));

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t3_ms,
            category: AuditCategory.ToolExec,
            actor_id: "graph-sync-worker",
            action: "memory_graph:supersede_fact",
            summary: "T3 supersession: edge:pref-v2 -> edge:pref-v3 (model:gemini-pro)",
        })?;

        // Verify automatic valid_until_ms closure + superseded_by_edge_id lineage
        let closed_own = graph.getEdge(alloc, tenant, "edge:own-v1")?;
        defer closed_own.deinit();
        expect(closed_own.status == EdgeStatus.Superseded);
        expect_eq(closed_own.valid_from_ms, t1_ms);
        expect_eq(closed_own.valid_until_ms, t2_ms);
        expect(std.mem.eql(u8, closed_own.superseded_by_edge_id, "edge:own-v2"));

        let closed_pref1 = graph.getEdge(alloc, tenant, "edge:pref-v1")?;
        defer closed_pref1.deinit();
        expect(closed_pref1.status == EdgeStatus.Superseded);
        expect_eq(closed_pref1.valid_until_ms, t2_ms);
        expect(std.mem.eql(u8, closed_pref1.superseded_by_edge_id, "edge:pref-v2"));

        let closed_pref2 = graph.getEdge(alloc, tenant, "edge:pref-v2")?;
        defer closed_pref2.deinit();
        expect(closed_pref2.status == EdgeStatus.Superseded);
        expect_eq(closed_pref2.valid_until_ms, t3_ms);
        expect(std.mem.eql(u8, closed_pref2.superseded_by_edge_id, "edge:pref-v3"));

        let active_pref3 = graph.getEdge(alloc, tenant, "edge:pref-v3")?;
        defer active_pref3.deinit();
        expect(active_pref3.status == EdgeStatus.Active);
        expect_eq(active_pref3.valid_until_ms, NO_EXPIRY_MS);

        // Time-travel queries: as_of_ms = T1+500 vs T2+500 vs T3+500
        let own_at_t1 = graph.listEntityEdges(alloc, tenant, "svc:checkout", .Outgoing, t1_ms + 500, false)?;
        defer own_at_t1.deinit();
        expect_eq(own_at_t1.len(), 1);
        expect(std.mem.eql(u8, own_at_t1.items[0].target_id, "team:core"));

        let own_at_t2 = graph.listEntityEdges(alloc, tenant, "svc:checkout", .Outgoing, t2_ms + 500, false)?;
        defer own_at_t2.deinit();
        expect_eq(own_at_t2.len(), 1);
        expect(std.mem.eql(u8, own_at_t2.items[0].target_id, "team:payments"));

        let pref_at_t1 = graph.listEntityEdges(alloc, tenant, "user:alice", .Outgoing, t1_ms + 500, false)?;
        defer pref_at_t1.deinit();
        expect_eq(pref_at_t1.len(), 1);
        expect(std.mem.eql(u8, pref_at_t1.items[0].target_id, "model:gpt4o"));

        let pref_at_t2 = graph.listEntityEdges(alloc, tenant, "user:alice", .Outgoing, t2_ms + 500, false)?;
        defer pref_at_t2.deinit();
        expect_eq(pref_at_t2.len(), 1);
        expect(std.mem.eql(u8, pref_at_t2.items[0].target_id, "model:claude-sonnet"));

        let pref_at_t3 = graph.listEntityEdges(alloc, tenant, "user:alice", .Outgoing, t3_ms + 500, false)?;
        defer pref_at_t3.deinit();
        expect_eq(pref_at_t3.len(), 1);
        expect(std.mem.eql(u8, pref_at_t3.items[0].target_id, "model:gemini-pro"));

        // Full chronological fact history retains all 3 model preference records
        let pref_hist = graph.getFactHistory(alloc, tenant, "user:alice", "prefers_model")?;
        defer pref_hist.deinit();
        expect_eq(pref_hist.len(), 3);
        expect(std.mem.eql(u8, pref_hist.items[0].edge_id, "edge:pref-v1"));
        expect(std.mem.eql(u8, pref_hist.items[1].edge_id, "edge:pref-v2"));
        expect(std.mem.eql(u8, pref_hist.items[2].edge_id, "edge:pref-v3"));

        // AuditTrailHub SHA-256 hash chain + secret redaction verification
        const verify_rep = audit.verifyTenantChain(tenant)?;
        expect(verify_rep.ok);
        expect_eq(verify_rep.verified_events, 3);

        const ev0 = audit.getEvent(tenant, 0)?;
        expect(containsSubstr(ev0.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev0.summary, "sk-live-9988776655443322"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Multi-Tenant "MGR1"+"RAG1"+"DCK1"+"AUD1" -> TieredMemoryPool
//             "AMS1" Cold Frames -> Isolation & Tamper Check -> Cold Restore
// ============================================================================

test("3. Full-Stack Cold Hibernation — MGR1+RAG1+DCK1+AUD1 -> AMS1 Cold Frames -> Tamper/Isolation -> Lossless Wakeup", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-alpha";
        const tenant_b = "tenant-beta";
        const t_base: i64 = 1_760_600_000_000;

        const query_vec: [8]f32 = [0.92, 0.88, 0.22, 0.14, 0.08, 0.05, 0.03, 0.02];
        const rag_query = "cold hibernation MGR1 RAG1 DCK1 AUD1 AMS1 lossless wakeup";

        let cold_frames: ColdFrameBatch = undefined;
        let orig_audit_head: [32]u8 = undefined;
        let orig_chunk_hash: u64 = 0;
        let orig_top_doc: []u8 = undefined;
        let orig_top_rrf: f32 = 0.0;
        let mgr_raw_bytes: usize = 0;
        let mgr_frame_bytes: usize = 0;
        let rag_frame_bytes: usize = 0;
        let dck_frame_bytes: usize = 0;
        let aud_frame_bytes: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Instance A builds multi-tenant state across 4 stateful hubs,
        //          verifies single-bit tamper detection, packs into AMS1 cold frames
        // --------------------------------------------------------------------
        {
            // 1. MemoryGraphHub (tenant_a + tenant_b with temporal lineage & path)
            let mgr_a = MemoryGraphHub.init(alloc)?;
            defer mgr_a.deinit();

            const alpha_nodes: [5][]const u8 = .{
                "agent:planner",
                "svc:router",
                "svc:indexer",
                "store:cold_ams",
                "model:gemini-pro",
            };
            const alpha_names: [5][]const u8 = .{
                "Planner Agent",
                "Context Router",
                "Hybrid Indexer",
                "Cold AMS1 Store",
                "Gemini 2.5 Pro",
            };
            let ni: usize = 0;
            while (ni < alpha_nodes.len) {
                let res = mgr_a.upsertEntity(alloc, EntityInput {
                    tenant_id: tenant_a,
                    entity_id: alpha_nodes[ni],
                    entity_type: "component",
                    name: alpha_names[ni],
                    summary: "Production GraphRAG component for tenant-alpha cold hibernation",
                    confidence_bps: 9_800,
                    now_ms: 1_000,
                })?;
                res.deinit();
                ni += 1;
            }

            // Add isolated tenant-beta entity (must NOT leak into tenant-alpha export)
            let b_ent = mgr_a.upsertEntity(alloc, EntityInput {
                tenant_id: tenant_b,
                entity_id: "secret:beta-vault",
                entity_type: "secret",
                name: "Beta Private Graph",
                summary: "Confidential tenant-beta graph node",
                confidence_bps: 9_900,
                now_ms: 1_000,
            })?;
            b_ent.deinit();

            // Path: planner -> router -> indexer -> cold_ams
            let e1 = mgr_a.addRelation(alloc, RelationInput {
                tenant_id: tenant_a,
                edge_id: "p-1",
                source_id: "agent:planner",
                relation: "dispatches",
                target_id: "svc:router",
                fact_text: "Planner dispatches prompts to Context Router",
                valid_from_ms: 1_000,
            })?;
            e1.deinit();
            let e2 = mgr_a.addRelation(alloc, RelationInput {
                tenant_id: tenant_a,
                edge_id: "p-2",
                source_id: "svc:router",
                relation: "queries",
                target_id: "svc:indexer",
                fact_text: "Context Router queries Hybrid Indexer",
                valid_from_ms: 1_000,
            })?;
            e2.deinit();
            let e3 = mgr_a.addRelation(alloc, RelationInput {
                tenant_id: tenant_a,
                edge_id: "p-3",
                source_id: "svc:indexer",
                relation: "archives_to",
                target_id: "store:cold_ams",
                fact_text: "Hybrid Indexer archives snapshots into Cold AMS1 Store",
                valid_from_ms: 1_000,
            })?;
            e3.deinit();

            // Functional fact supersession for time-travel check after restore
            let f1 = mgr_a.assertFunctionalFact(alloc, RelationInput {
                tenant_id: tenant_a,
                edge_id: "ff-1",
                source_id: "agent:planner",
                relation: "active_model",
                target_id: "svc:router",
                fact_text: "Phase 1 baseline routing target",
                source_episode_id: "ep-1",
                valid_from_ms: 2_000,
            })?;
            f1.deinit();
            let f2 = mgr_a.assertFunctionalFact(alloc, RelationInput {
                tenant_id: tenant_a,
                edge_id: "ff-2",
                source_id: "agent:planner",
                relation: "active_model",
                target_id: "model:gemini-pro",
                fact_text: "Phase 2 upgraded reasoning model to Gemini 2.5 Pro",
                source_episode_id: "ep-2",
                valid_from_ms: 5_000,
            })?;
            f2.deinit();

            const mgr_archive = mgr_a.exportTenantArchive(alloc, tenant_a)?;
            defer alloc.free(mgr_archive);
            expect(std.mem.eql(u8, mgr_archive[0..4], MGR_MAGIC));
            const mgr_hdr = inspectMgrArchiveHeader(mgr_archive)?;
            expect_eq(mgr_hdr.tenant_count, 1);
            mgr_raw_bytes = @as(usize, mgr_hdr.raw_len);
            mgr_frame_bytes = mgr_archive.len;

            // Single-bit tamper detection on MGR1 -> ChecksumMismatch
            let mgr_tampered = alloc.dupe(u8, mgr_archive) catch return error.OutOfMemory;
            defer alloc.free(mgr_tampered);
            mgr_tampered[MGR_HEADER_SIZE + (mgr_tampered.len - MGR_HEADER_SIZE) / 2] ^= 0x01;
            expect(inspectMgrArchiveHeader(mgr_tampered) == error.ChecksumMismatch);

            // 2. DocChunkerHub (tenant_a + tenant_b)
            let dck_a = DocChunkerHub.init(alloc);
            defer dck_a.deinit();

            const alpha_md =
                "# Cold Hibernation Specification\n\n" ++
                "## Zstd Frame Pipeline\n" ++
                "All tenant archives (MGR1, RAG1, DCK1, AUD1) are packed into AMS1 cold frames with dual FNV-1a checksums and lossless wakeup.\n";
            const beta_md = "# Beta Confidential Policy\n\nIsolated tenant-beta document.\n";

            const dcfg = DocChunkConfig {
                format: DocFormat.Markdown,
                max_chunk_bytes: 256,
                min_chunk_bytes: 16,
                overlap_bytes: 0,
            };
            * = dck_a.ingestDocument(tenant_a, "docs/hibernation.md", alpha_md, dcfg, t_base)?;
            * = dck_a.ingestDocument(tenant_b, "docs/beta_secret.md", beta_md, dcfg, t_base)?;
            orig_chunk_hash = dck_a.getChunk(tenant_a, "docs/hibernation.md", 0).?.anchor.content_hash;

            const dck_archive = dck_a.exportTenantArchive(alloc, tenant_a)?;
            defer alloc.free(dck_archive);
            expect(std.mem.eql(u8, dck_archive[0..4], DCK_MAGIC));
            const dck_hdr = inspectDckArchiveHeader(dck_archive)?;
            expect_eq(dck_hdr.doc_count, 1);
            dck_frame_bytes = dck_archive.len;

            // Single-bit tamper detection on DCK1 -> ChecksumMismatch
            let dck_tampered = alloc.dupe(u8, dck_archive) catch return error.OutOfMemory;
            defer alloc.free(dck_tampered);
            dck_tampered[dck_tampered.len - 1] ^= 0x01;
            expect(inspectDckArchiveHeader(dck_tampered) == error.ChecksumMismatch);

            // 3. RagIndexHub (tenant_a)
            let rag_a = RagIndexHub.init(alloc);
            defer rag_a.deinit();

            let ri: usize = 0;
            while (ri < 4) {
                let doc_buf: [64]u8 = undefined;
                let txt_buf: [256]u8 = undefined;
                const d_id = std.fmt.bufPrint(&doc_buf, "alpha-spec-{d}", .{ri + 1}) catch unreachable;
                const txt = std.fmt.bufPrint(
                    &txt_buf,
                    "Section {d}: cold hibernation packs MGR1 RAG1 DCK1 AUD1 frames into AMS1 storage for lossless wakeup.",
                    .{ri + 1},
                ) catch unreachable;
                let emb: [8]f32 = query_vec;
                emb[0] -= @as(f32, @floatFromInt(ri)) * 0.05;
                * = rag_a.upsertChunk(DocumentChunk {
                    tenant_id: tenant_a,
                    doc_id: d_id,
                    chunk_idx: @as(u32, @intCast(ri)),
                    namespace: "hibernation",
                    text: txt,
                    embedding: &emb,
                })?;
                ri += 1;
            }

            let pre_hits = rag_a.searchHybrid(
                tenant_a,
                rag_query,
                &query_vec,
                HybridSearchOptions {
                    namespace: "hibernation",
                    top_k: 2,
                    include_shared: false,
                },
                alloc,
            )?;
            defer pre_hits.deinit(alloc);
            expect_eq(pre_hits.items.len, 2);
            orig_top_doc = alloc.dupe(u8, pre_hits.items[0].doc_id) catch return error.OutOfMemory;
            orig_top_rrf = pre_hits.items[0].rrf_score;

            const rag_archive = rag_a.exportTenantArchive(tenant_a, alloc)?;
            defer alloc.free(rag_archive);
            expect(std.mem.eql(u8, rag_archive[0..4], RAG_MAGIC));
            const rag_hdr = inspectRagArchiveHeader(rag_archive)?;
            expect_eq(rag_hdr.chunk_count, 4);
            rag_frame_bytes = rag_archive.len;

            // 4. AuditTrailHub (tenant_a)
            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            let ai: usize = 0;
            while (ai < 6) {
                let sum_buf: [224]u8 = undefined;
                const sum_str = std.fmt.bufPrint(
                    &sum_buf,
                    "hibernation-audit-{d}: tenant={s} packed MGR1+RAG1+DCK1 secret=sk-live-00112233445566778899aabbccddeeff",
                    .{ ai, tenant_a },
                ) catch unreachable;
                * = aud_a.recordEvent(tenant_a, AuditEventInput {
                    ts_ms: t_base + (@as(i64, @intCast(ai)) * 1_000),
                    category: AuditCategory.ToolExec,
                    actor_id: "hibernation-daemon",
                    action: "tier:archive_flush",
                    summary: sum_str,
                })?;
                ai += 1;
            }
            orig_audit_head = aud_a.tenantHeadHash(tenant_a)?;

            let aud_arch = aud_a.exportArchive(alloc, tenant_a)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            const aud_hdr = inspectAudArchiveHeader(aud_arch.bytes)?;
            expect_eq(@as(usize, aud_hdr.raw_size), aud_arch.raw_size);
            aud_frame_bytes = aud_arch.bytes.len;

            // 5. TieredMemoryPool: Hot -> Warm -> Cold -> Export 4 "AMS1" cold frames
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 128 * 1024,
                warm_budget_bytes: 128 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 500_000;
            * = pool_a.put(tenant_a, "mgr1_archive", mgr_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant_a, "rag1_archive", rag_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant_a, "dck1_archive", dck_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant_a, "aud1_archive", aud_arch.bytes, t_put, EntryPriority.High)?;

            const warm_rep = pool_a.tick(t_put + 2_000)?;
            expect_eq(warm_rep.demoted_hot_to_warm, 4);
            const cold_rep = pool_a.tick(t_put + 10_000)?;
            expect_eq(cold_rep.evicted_warm_to_cold, 4);
            expect_eq(pool_a.pendingColdFrameCount(tenant_a), 4);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_a)?;
        }
        defer alloc.free(orig_top_doc);
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 4);
        let fcheck: usize = 0;
        while (fcheck < 4) {
            const fbytes = cold_frames.frames.items[fcheck].frame_bytes;
            expect(std.mem.eql(u8, fbytes[0..4], AMS_MAGIC));
            const chdr = inspectColdFrameHeader(fbytes)?;
            expect(std.mem.eql(u8, chdr.tenant_id, tenant_a));
            fcheck += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B enforces cross-tenant isolation,
        //          hydrates all 4 "AMS1" cold frames, restores MGR1+RAG1+DCK1+AUD1,
        //          and verifies 100% lossless time-travel, shortest path, RAG & audit
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant hydration MUST be rejected
            expect(
                pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_b,
                    cold_frames.frames.items[0].frame_bytes,
                    700_000,
                ) == MemorySyncError.TenantMismatch,
            );

            // Hydrate all 4 frames for tenant_a
            let fi: usize = 0;
            while (fi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_a,
                    cold_frames.frames.items[fi].frame_bytes,
                    700_000,
                )?;
                hsum.deinit(alloc);
                fi += 1;
            }

            let mgr_get = pool_b.get(alloc, tenant_a, "mgr1_archive", 700_100)?;
            defer mgr_get.deinit(alloc);
            let rag_get = pool_b.get(alloc, tenant_a, "rag1_archive", 700_100)?;
            defer rag_get.deinit(alloc);
            let dck_get = pool_b.get(alloc, tenant_a, "dck1_archive", 700_100)?;
            defer dck_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_a, "aud1_archive", 700_100)?;
            defer aud_get.deinit(alloc);

            // 1. Restore MGR1 -> verify tenant isolation + time-travel + shortest path
            let mgr_b = MemoryGraphHub.init(alloc)?;
            defer mgr_b.deinit();
            const mgr_imp = mgr_b.importArchive(mgr_get.payload, true)?;
            expect_eq(mgr_imp.tenants_imported, 1);
            expect_eq(mgr_imp.entities_imported, 5);
            expect_eq(mgr_imp.edges_imported, 5);
            expect(mgr_b.hasTenant(tenant_a));
            expect(!mgr_b.hasTenant(tenant_b));

            // Time-travel lineage after cold restore
            let hist_b = mgr_b.getFactHistory(alloc, tenant_a, "agent:planner", "active_model")?;
            defer hist_b.deinit();
            expect_eq(hist_b.len(), 2);
            expect(hist_b.items[0].status == EdgeStatus.Superseded);
            expect_eq(hist_b.items[0].valid_until_ms, 5_000);
            expect(std.mem.eql(u8, hist_b.items[0].superseded_by_edge_id, "ff-2"));
            expect(hist_b.items[1].status == EdgeStatus.Active);
            expect(std.mem.eql(u8, hist_b.items[1].target_id, "model:gemini-pro"));

            // Shortest path after cold restore: planner -> router -> indexer -> cold_ams (3 hops)
            let sp_b = mgr_b.findShortestPath(alloc, tenant_a, "agent:planner", "store:cold_ams", ShortestPathOptions {
                as_of_ms: 6_000,
                max_depth: 6,
                direction: TraversalDirection.Outgoing,
            })?;
            defer sp_b.deinit();
            expect(sp_b.found);
            expect_eq(sp_b.hop_count, 3);
            expect(std.mem.eql(u8, sp_b.node_ids[3], "store:cold_ams"));

            // 2. Restore RAG1 -> verify cross-tenant rejection + identical RRF top hit
            let rag_b = RagIndexHub.init(alloc);
            defer rag_b.deinit();
            expect(rag_b.importTenantArchive(tenant_b, rag_get.payload) == RagError.TenantMismatch);
            const rag_rep = rag_b.importTenantArchive(tenant_a, rag_get.payload)?;
            expect_eq(rag_rep.chunks_restored, 4);

            let post_hits = rag_b.searchHybrid(
                tenant_a,
                rag_query,
                &query_vec,
                HybridSearchOptions {
                    namespace: "hibernation",
                    top_k: 2,
                    include_shared: false,
                },
                alloc,
            )?;
            defer post_hits.deinit(alloc);
            expect_eq(post_hits.items.len, 2);
            expect(std.mem.eql(u8, post_hits.items[0].doc_id, orig_top_doc));
            expect(approxEq(post_hits.items[0].rrf_score, orig_top_rrf, 1e-6));

            // 3. Restore DCK1 -> verify tenant isolation + anti-hallucination citation check
            let dck_b = DocChunkerHub.init(alloc);
            defer dck_b.deinit();
            const dck_imp = dck_b.importArchive(dck_get.payload)?;
            expect_eq(dck_imp.tenants_imported, 1);
            expect_eq(dck_imp.docs_imported, 1);
            expect(dck_b.hasTenant(tenant_a));
            expect(!dck_b.hasTenant(tenant_b));

            let cite = dck_b.verifyCitationQuote(
                alloc,
                tenant_a,
                "docs/hibernation.md",
                0,
                "packed into AMS1 cold frames with dual FNV-1a checksums",
                orig_chunk_hash,
            )?;
            defer cite.deinit();
            expect(cite.verified);

            // 4. Restore AUD1 -> verify SHA-256 hash chain continuity & redaction
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            const aud_imp = aud_b.importArchive(tenant_a, aud_get.payload, false)?;
            expect(aud_imp.ok);
            expect_eq(aud_imp.verified_events, 6);

            const aud_ver = aud_b.verifyTenantChain(tenant_a)?;
            expect(aud_ver.ok);
            expect_eq(aud_ver.verified_events, 6);
            expect(hashEql(aud_ver.head_hash, orig_audit_head));

            const aud_ev0 = aud_b.getEvent(tenant_a, 0)?;
            expect(containsSubstr(aud_ev0.summary, REDACTED_MARKER));
            expect(!containsSubstr(aud_ev0.summary, "sk-live-0011223344556677"));
        }

        std.debug.print(
            "[MemoryGraphE2E] MGR1={d}B(raw={d}B) RAG1={d}B DCK1={d}B AUD1={d}B -> AMS1-Cold={d}B (4 frames)\n",
            .{ mgr_frame_bytes, mgr_raw_bytes, rag_frame_bytes, dck_frame_bytes, aud_frame_bytes, cold_frames.totalFrameBytes() },
        );
    }

    expect(gpa.deinit() == .ok);
});
