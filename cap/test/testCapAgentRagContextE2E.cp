// Multi-Tenant Hybrid RAG + Context Cache Optimization + Tiered Hibernation E2E Test (Batch 84a)
// Exercises 4 pure-CP, zero-FFI packages in a single unified workflow under
// `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-rag-index      — Multi-tenant hybrid RAG (Okapi BM25 + Int8 4x vector quantization
//                                  + RRF fusion), locked global read-only knowledge base, and
//                                  RFC 8878 Zstd ("RAG1") lossless tenant archive/restore
//   2. @cap/agent-context-router — Adaptive token-budget context compactor, SHA-256 prompt prefix
//                                  cache planner, multi-tenant exact + 3-gram Jaccard semantic cache,
//                                  and RFC 8878 Zstd ("CTX1") archive
//   3. @cap/agent-audit-trail    — Tamper-evident SHA-256 hash chain, automatic secret redaction,
//                                  and RFC 8878 Zstd ("AUD1") compliance archive
//   4. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Global Read-Only KB + Tenant Private KB RRF Hybrid Recall -> Context Compaction -> Prefix Plan -> Semantic Cache Hit
//   2. Multi-Tenant RAG & Cache Double Isolation + Auto-Redacted SHA-256 Audit Chain
//   3. "RAG1" + "CTX1" + "AUD1" Archives -> TieredMemoryPool Hot/Warm/Cold -> Cross-Instance Lossless Hydration

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    RAG_MAGIC,
    GLOBAL_TENANT_ID,
    RagError,
    ChunkConfig,
    DocumentChunk,
    HybridSearchOptions,
    RagHit,
    RagIndexHub,
    chunkDocument,
    inspectArchiveHeader as inspectRagArchiveHeader,
} from "@cap/agent-rag-index";

import {
    CTX_MAGIC,
    RouterError,
    MessageRole,
    ChatMessage,
    PrefixBustReason,
    CacheHitKind,
    CachePutInput,
    CompactionPolicy,
    PrefixCachePlanner,
    ContextRouterHub,
    compactContextToBudget,
    inspectArchiveHeader as inspectCtxArchiveHeader,
} from "@cap/agent-context-router";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader as inspectAuditArchiveHeader,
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

fn buildLargeToolLog(alloc: std.mem.Allocator, tag: []const u8, lines: usize): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    let i: usize = 0;
    while (i < lines) {
        let line_buf: [160]u8 = undefined;
        const line = std.fmt.bufPrint(
            &line_buf,
            "[{s}] row={d:0>3} service=rag-retrieval latency_ms=18 status=200 payload=chunk_telemetry_snapshot_ok\n",
            .{ tag, i },
        ) catch unreachable;
        buf.appendSlice(alloc, line) catch return error.OutOfMemory;
        i += 1;
    }
    return buf.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

fn buildRagContextBlock(alloc: std.mem.Allocator, hits: []const RagHit): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    buf.appendSlice(alloc, "Retrieved RAG Citations:\n") catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < hits.len) {
        const h = &hits[i];
        let hdr_buf: [160]u8 = undefined;
        const scope_tag: []const u8 = if (h.is_shared) "GLOBAL" else "TENANT";
        const hdr = std.fmt.bufPrint(
            &hdr_buf,
            "[{d}] ({s}) doc={s}#{d} rrf={d:.4}: ",
            .{ i + 1, scope_tag, h.doc_id, h.chunk_idx, h.rrf_score },
        ) catch unreachable;
        buf.appendSlice(alloc, hdr) catch return error.OutOfMemory;
        buf.appendSlice(alloc, h.text) catch return error.OutOfMemory;
        buf.appendSlice(alloc, "\n") catch return error.OutOfMemory;
        i += 1;
    }
    return buf.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

// ============================================================================
// Scenario 1: Global Read-Only KB + Tenant Private KB RRF Hybrid Recall ->
//             Context Budget Compaction -> Prefix Plan -> Exact/Semantic Cache
// ============================================================================

test("1. RAG + Context E2E — Global & Tenant RRF Recall -> Budget Compaction -> Prefix Cache -> Semantic Cache Hit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-alpha";
        const model = "gpt-4o-mini";

        // --------------------------------------------------------------------
        // Part A: RagIndexHub with locked global KB + tenant-alpha private KB
        // --------------------------------------------------------------------
        let rag = RagIndexHub.init(alloc);
        defer rag.deinit();

        const v_global_slo: [8]f32 = [0.92, 0.85, 0.20, 0.10, 0.05, 0.05, 0.02, 0.01];
        const v_global_sec: [8]f32 = [0.10, 0.15, 0.90, 0.88, 0.10, 0.05, 0.02, 0.01];
        const v_alpha_runbook: [8]f32 = [0.95, 0.88, 0.25, 0.12, 0.08, 0.04, 0.02, 0.01];
        const v_alpha_billing: [8]f32 = [0.05, 0.10, 0.12, 0.15, 0.92, 0.86, 0.05, 0.04];

        // Load global public knowledge base and lock it as read-only
        const global_doc = "Global Agent Platform SLO policy requires p99 hybrid retrieval latency under 50ms, deterministic RRF reranking across shared and tenant partitions, and strict zero-leak RAII memory budgets during rolling upgrades.";
        let global_chunks = chunkDocument(alloc, global_doc, ChunkConfig {
            chunk_size: 256,
            chunk_overlap: 32,
            respect_word_boundary: true,
        })?;
        defer global_chunks.deinit(alloc);
        expect(global_chunks.items.len >= 1).toBe(true);

        * = rag.upsertSharedChunk(
            "global-slo-policy",
            0,
            "ops",
            global_chunks.items[0].text,
            &v_global_slo,
        )?;
        * = rag.upsertSharedChunk(
            "global-sec-policy",
            0,
            "ops",
            "Global security policy enforces tenant namespace isolation, automatic PII and credential redaction in audit logs, and cryptographic SHA-256 verification.",
            &v_global_sec,
        )?;
        rag.lockSharedKnowledge();
        expect(rag.isSharedKnowledgeLocked()).toBe(true);

        // Mutations against locked global KB or empty tenant_id must fail
        expect(
            rag.upsertSharedChunk("global-tamper", 0, "ops", "unauthorized update", &v_global_slo) == RagError.ReadOnlySharedKnowledge,
        ).toBe(true);
        expect(
            rag.upsertChunk(DocumentChunk {
                tenant_id: GLOBAL_TENANT_ID,
                doc_id: "global-bypass",
                chunk_idx: 0,
                namespace: "ops",
                text: "bypass attempt",
                embedding: &v_global_slo,
            }) == RagError.ReadOnlySharedKnowledge,
        ).toBe(true);

        // Int8 symmetric quantization compresses FP32 vectors by 75% (7500 bps)
        const s_stats = rag.sharedStats();
        expect_eq(s_stats.active_chunks, 2 as usize);
        expect_eq(s_stats.vector_memory_savings_bps, 7500 as u32);

        // Load tenant-alpha private documents
        * = rag.upsertChunk(DocumentChunk {
            tenant_id: tenant,
            doc_id: "alpha-ops-runbook",
            chunk_idx: 0,
            namespace: "ops",
            text: "Tenant Alpha production runbook for rolling upgrades: drain Actor mailboxes, snapshot hybrid retrieval indices with RAG1 Zstd archive, and enforce p99 latency SLO under 50ms.",
            embedding: &v_alpha_runbook,
        })?;
        * = rag.upsertChunk(DocumentChunk {
            tenant_id: tenant,
            doc_id: "alpha-billing-policy",
            chunk_idx: 0,
            namespace: "ops",
            text: "Tenant Alpha billing policy caps monthly inference spend at 500 USD and enables semantic cache deduplication for repetitive customer questions.",
            embedding: &v_alpha_billing,
        })?;

        // Execute RRF hybrid search combining global read-only KB + tenant-alpha private KB
        const q_vec: [8]f32 = [0.94, 0.87, 0.22, 0.11, 0.06, 0.04, 0.02, 0.01];
        const q_text = "rolling upgrades p99 hybrid retrieval latency SLO";
        let hits = rag.searchHybrid(
            tenant,
            q_text,
            &q_vec,
            HybridSearchOptions {
                namespace: "ops",
                top_k: 3,
                include_shared: true,
            },
            alloc,
        )?;
        defer hits.deinit(alloc);

        expect_eq(hits.items.len, 3 as usize);
        expect(hits.items[0].rrf_score >= hits.items[1].rrf_score).toBe(true);
        expect(hits.items[1].rrf_score >= hits.items[2].rrf_score).toBe(true);

        let saw_private = false;
        let saw_shared = false;
        let hi: usize = 0;
        while (hi < hits.items.len) {
            if (hits.items[hi].is_shared) {
                saw_shared = true;
            } else {
                saw_private = true;
            }
            hi += 1;
        }
        expect(saw_private).toBe(true);
        expect(saw_shared).toBe(true);

        // Assemble RAG citation prompt block
        const rag_prompt_block = buildRagContextBlock(alloc, hits.items)?;
        defer alloc.free(rag_prompt_block);
        expect(containsSubstr(rag_prompt_block, "alpha-ops-runbook")).toBe(true);
        expect(containsSubstr(rag_prompt_block, "global-slo-policy")).toBe(true);

        // --------------------------------------------------------------------
        // Part B: Adaptive token-budget context compaction on assembled prompt
        // --------------------------------------------------------------------
        const sys_prompt = "You are Tenant Alpha's SRE RAG assistant. Ground every recommendation in the provided GLOBAL and TENANT citations and obey SLO budgets.";
        const big_tool_1 = buildLargeToolLog(alloc, "rag-trace-turn1", 26)?;
        defer alloc.free(big_tool_1);
        const big_tool_2 = buildLargeToolLog(alloc, "rag-trace-turn3", 26)?;
        defer alloc.free(big_tool_2);

        const conv: [15]ChatMessage = [
            ChatMessage { role: .System, content: sys_prompt, name: "" },
            // Turn 1
            ChatMessage { role: .User, content: "Turn 1: check historical cluster ingress latency.", name: "" },
            ChatMessage { role: .Tool, content: big_tool_1, name: "trace_dump" },
            ChatMessage { role: .Assistant, content: "Turn 1 summary: ingress p99 held at 31ms.", name: "" },
            // Turn 2
            ChatMessage { role: .User, content: "Turn 2: inspect vector quantization memory savings.", name: "" },
            ChatMessage { role: .Assistant, content: "Turn 2 summary: Int8 quantization saved 75% vector RAM.", name: "" },
            // Turn 3
            ChatMessage { role: .User, content: "Turn 3: dump recent retrieval latency histograms.", name: "" },
            ChatMessage { role: .Tool, content: big_tool_2, name: "metrics_dump" },
            ChatMessage { role: .Assistant, content: "Turn 3 summary: hybrid RRF retrieval stayed below 18ms.", name: "" },
            // Turn 4 (recent protected turn)
            ChatMessage { role: .User, content: "Turn 4: verify global knowledge base lock state.", name: "" },
            ChatMessage { role: .Assistant, content: "Turn 4 summary: global KB is locked read-only.", name: "" },
            // Turn 5 (latest protected RAG turn)
            ChatMessage { role: .User, content: "Turn 5: How should Tenant Alpha execute rolling upgrades while meeting the hybrid retrieval SLO?", name: "" },
            ChatMessage { role: .Tool, content: rag_prompt_block, name: "rag_hybrid_search" },
            ChatMessage { role: .Assistant, content: "Drain Actor mailboxes, archive tenant RAG indices into RAG1 Zstd frames, and maintain p99 retrieval latency under 50ms per global-slo-policy and alpha-ops-runbook.", name: "" },
            ChatMessage { role: .User, content: "Summarize the exact citations used in Turn 5.", name: "" },
        ];

        let compacted = compactContextToBudget(alloc, &conv, CompactionPolicy {
            max_context_tokens: 460,
            keep_recent_turns: 2,
            max_tool_output_chars: 320,
            tool_head_chars: 120,
            tool_tail_chars: 120,
        })?;
        defer compacted.deinit(alloc);

        expect(compacted.saved_tokens > 0).toBe(true);
        expect(compacted.final_tokens <= 460).toBe(true);
        expect(compacted.original_tokens > compacted.final_tokens).toBe(true);
        expect(compacted.messages[0].role == .System).toBe(true);
        expect(std.mem.eql(u8, compacted.messages[0].content, sys_prompt)).toBe(true);

        // --------------------------------------------------------------------
        // Part C: PrefixCachePlanner verifies multi-turn prefix cache reuse
        // --------------------------------------------------------------------
        let planner = PrefixCachePlanner.init(alloc);
        defer planner.deinit();

        const tools: [2][]const u8 = [
            "{\"name\":\"rag_hybrid_search\",\"parameters\":{\"type\":\"object\",\"properties\":{\"query\":{\"type\":\"string\"}}}}",
            "{\"name\":\"audit_record\",\"parameters\":{\"type\":\"object\",\"properties\":{\"summary\":{\"type\":\"string\"}}}}",
        ];

        const p_turn1: [2]ChatMessage = [
            ChatMessage { role: .User, content: "Verify global knowledge base lock state.", name: "" },
            ChatMessage { role: .Assistant, content: "Global KB is locked read-only.", name: "" },
        ];
        const plan1 = planner.plan("sess-alpha-rag", sys_prompt, &tools, &p_turn1)?;
        expect(plan1.prefix_reused).toBe(false);
        expect(plan1.bust_reason == .FirstTurn).toBe(true);
        expect_eq(plan1.cached_prefix_tokens, 0 as u64);

        const p_turn2: [4]ChatMessage = [
            p_turn1[0],
            p_turn1[1],
            ChatMessage { role: .User, content: "How should Tenant Alpha execute rolling upgrades while meeting the hybrid retrieval SLO?", name: "" },
            ChatMessage { role: .Tool, content: rag_prompt_block, name: "rag_hybrid_search" },
        ];
        const plan2 = planner.plan("sess-alpha-rag", sys_prompt, &tools, &p_turn2)?;
        expect(plan2.prefix_reused).toBe(true);
        expect(plan2.prefix_busted).toBe(false);
        expect(plan2.bust_reason == .None).toBe(true);
        expect_eq(plan2.cached_prefix_tokens, plan1.total_tokens);
        expect(plan2.uncached_suffix_tokens > 0).toBe(true);

        // --------------------------------------------------------------------
        // Part D: ContextRouterHub exact + semantic cache hit verification
        // --------------------------------------------------------------------
        let router = ContextRouterHub.init(alloc);
        defer router.deinit();

        const t0: i64 = 1_760_300_000_000;
        const user_q = "How should Tenant Alpha execute rolling upgrades while meeting the hybrid retrieval latency SLO?";
        const rag_answer = "Per alpha-ops-runbook and global-slo-policy: drain Actor mailboxes, snapshot hybrid RAG indices via RAG1 Zstd archive, and keep p99 retrieval latency under 50ms.";

        let miss = router.lookupCache(tenant, model, user_q, t0, 0, alloc)?;
        defer miss.deinit(alloc);
        expect(miss.kind == .Miss).toBe(true);

        * = router.putCache(CachePutInput {
            tenant_id: tenant,
            model_id: model,
            query_text: user_q,
            response_text: rag_answer,
            prompt_tokens: 1_950,
            completion_tokens: 420,
            now_ms: t0,
            ttl_ms: 3_600_000,
        })?;

        // Exact repeat hits ExactHit
        let exact = router.lookupCache(tenant, model, user_q, t0 + 1_000, 0, alloc)?;
        defer exact.deinit(alloc);
        expect(exact.kind == .ExactHit).toBe(true);
        expect(std.mem.eql(u8, exact.response_text, rag_answer)).toBe(true);

        // Near-duplicate phrasing hits SemanticHit
        const near_q = "How should Tenant Alpha execute rolling upgrades while meeting the hybrid retrieval SLO?";
        let sem = router.lookupCache(tenant, model, near_q, t0 + 2_000, 0, alloc)?;
        defer sem.deinit(alloc);
        expect(sem.kind == .SemanticHit).toBe(true);
        expect(sem.similarity_bps >= 6500).toBe(true);
        expect(std.mem.eql(u8, sem.response_text, rag_answer)).toBe(true);

        const r_stats = router.tenantStats(tenant)?;
        expect_eq(r_stats.exact_hits, 1 as u64);
        expect_eq(r_stats.semantic_hits, 1 as u64);
        expect_eq(r_stats.saved_prompt_tokens, 3_900 as u64);
        expect_eq(r_stats.saved_completion_tokens, 840 as u64);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 2: Multi-Tenant RAG & Cache Double Isolation + Auto-Redacted
//             SHA-256 Audit Trail Verification
// ============================================================================

test("2. RAG + Context E2E — Multi-Tenant Retrieval & Cache Double Isolation + Auto-Redacted SHA-256 Audit Chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        const alpha = "tenant-alpha";
        const beta = "tenant-beta";
        const model = "gpt-4o-mini";

        // --------------------------------------------------------------------
        // Part A: RAG multi-tenant isolation (tenant-beta never sees tenant-alpha)
        // --------------------------------------------------------------------
        let rag = RagIndexHub.init(alloc);
        defer rag.deinit();

        const v_shared: [8]f32 = [0.80, 0.80, 0.20, 0.10, 0.05, 0.05, 0.01, 0.01];
        const v_alpha_secret: [8]f32 = [0.99, 0.99, 0.05, 0.05, 0.01, 0.01, 0.01, 0.01];
        const v_beta_doc: [8]f32 = [0.75, 0.78, 0.30, 0.20, 0.10, 0.05, 0.02, 0.01];

        * = rag.upsertSharedChunk(
            "global-compliance-01",
            0,
            "kb",
            "Global compliance baseline: all tenants share public architecture docs while private operational playbooks remain strictly partitioned.",
            &v_shared,
        )?;
        rag.lockSharedKnowledge();

        * = rag.upsertChunk(DocumentChunk {
            tenant_id: alpha,
            doc_id: "alpha-secret-vault",
            chunk_idx: 0,
            namespace: "kb",
            text: "ALPHA_CONFIDENTIAL_PLAYBOOK project-obsidian proprietary pricing model and internal escalation matrix.",
            embedding: &v_alpha_secret,
        })?;

        * = rag.upsertChunk(DocumentChunk {
            tenant_id: beta,
            doc_id: "beta-ops-guide",
            chunk_idx: 0,
            namespace: "kb",
            text: "Tenant Beta standard operations playbook for multi-region failover and compliance baseline checks.",
            embedding: &v_beta_doc,
        })?;

        // Tenant Beta probes with Alpha's exact secret keyword + Alpha's exact vector
        let beta_hits = rag.searchHybrid(
            beta,
            "ALPHA_CONFIDENTIAL_PLAYBOOK compliance playbook",
            &v_alpha_secret,
            HybridSearchOptions {
                namespace: "kb",
                top_k: 5,
                include_shared: true,
            },
            alloc,
        )?;
        defer beta_hits.deinit(alloc);

        expect_eq(beta_hits.items.len, 2 as usize);
        let saw_global = false;
        let saw_beta_own = false;
        let i: usize = 0;
        while (i < beta_hits.items.len) {
            const h = &beta_hits.items[i];
            // Must NEVER see tenant-alpha private documents
            expect(containsSubstr(h.doc_id, "alpha")).toBe(false);
            expect(containsSubstr(h.text, "ALPHA_CONFIDENTIAL_PLAYBOOK")).toBe(false);
            if (h.is_shared && std.mem.eql(u8, h.doc_id, "global-compliance-01")) {
                saw_global = true;
            }
            if (!h.is_shared && std.mem.eql(u8, h.doc_id, "beta-ops-guide")) {
                saw_beta_own = true;
            }
            i += 1;
        }
        expect(saw_global).toBe(true);
        expect(saw_beta_own).toBe(true);

        // Tenant Beta cannot delete Tenant Alpha's document
        const removed_by_beta = rag.deleteDocument(beta, "alpha-secret-vault")?;
        expect_eq(removed_by_beta, 0 as usize);
        const alpha_stats = rag.tenantStats(alpha)?;
        expect_eq(alpha_stats.active_chunks, 1 as usize);

        // --------------------------------------------------------------------
        // Part B: ContextRouterHub multi-tenant cache isolation
        // --------------------------------------------------------------------
        let router = ContextRouterHub.init(alloc);
        defer router.deinit();

        const t0: i64 = 1_760_310_000_000;
        const shared_question = "What is our internal escalation matrix and compliance failover procedure?";
        const alpha_resp = "Alpha private response: invoke project-obsidian escalation tree.";
        const beta_resp = "Beta private response: trigger multi-region failover per beta-ops-guide.";

        * = router.putCache(CachePutInput {
            tenant_id: alpha,
            model_id: model,
            query_text: shared_question,
            response_text: alpha_resp,
            prompt_tokens: 1_200,
            completion_tokens: 300,
            now_ms: t0,
            ttl_ms: 3_600_000,
        })?;

        // Tenant Beta asking the exact same question must NOT hit Tenant Alpha's cache
        let beta_miss = router.lookupCache(beta, model, shared_question, t0 + 500, 0, alloc)?;
        defer beta_miss.deinit(alloc);
        expect(beta_miss.kind == .Miss).toBe(true);

        // Tenant Beta stores its own cached response; both tenants hit only their own
        * = router.putCache(CachePutInput {
            tenant_id: beta,
            model_id: model,
            query_text: shared_question,
            response_text: beta_resp,
            prompt_tokens: 1_100,
            completion_tokens: 280,
            now_ms: t0 + 600,
            ttl_ms: 3_600_000,
        })?;

        let alpha_hit = router.lookupCache(alpha, model, shared_question, t0 + 1_000, 0, alloc)?;
        defer alpha_hit.deinit(alloc);
        expect(alpha_hit.kind == .ExactHit).toBe(true);
        expect(std.mem.eql(u8, alpha_hit.response_text, alpha_resp)).toBe(true);

        let beta_hit = router.lookupCache(beta, model, shared_question, t0 + 1_000, 0, alloc)?;
        defer beta_hit.deinit(alloc);
        expect(beta_hit.kind == .ExactHit).toBe(true);
        expect(std.mem.eql(u8, beta_hit.response_text, beta_resp)).toBe(true);

        // --------------------------------------------------------------------
        // Part C: Auto-redacted SHA-256 tamper-evident RAG audit trail
        // --------------------------------------------------------------------
        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        * = audit.recordEvent(alpha, AuditEventInput {
            ts_ms: t0 + 1_100,
            category: .ToolExec,
            actor_id: "rag-index-hub",
            action: "rag:search_hybrid",
            summary: "tenant-alpha hybrid recall top_k=3 auth=Bearer eyJhbGciOiJIUzI1NiJ9.alpha_secret_payload.sig api_key=sk-live-00112233445566778899aabbccddeeff",
        })?;
        * = audit.recordEvent(alpha, AuditEventInput {
            ts_ms: t0 + 1_200,
            category: .BudgetEvent,
            actor_id: "context-router",
            action: "router:cache_hit",
            summary: "tenant-alpha cache ExactHit saved_tokens=1500 provider_key=sk-live-99887766554433221100ffeeddccbbaa",
        })?;
        * = audit.recordEvent(beta, AuditEventInput {
            ts_ms: t0 + 1_300,
            category: .ToolExec,
            actor_id: "rag-index-hub",
            action: "rag:search_hybrid",
            summary: "tenant-beta isolated recall hits=2 token=Bearer eyJhbGciOiJIUzI1NiJ9.beta_payload.sig",
        })?;

        // Verify automatic redaction on all recorded events
        const a_ev0 = audit.getEvent(alpha, 0)?;
        expect(containsSubstr(a_ev0.summary, REDACTED_MARKER)).toBe(true);
        expect(containsSubstr(a_ev0.summary, "eyJhbGciOiJIUzI1NiJ9")).toBe(false);
        expect(containsSubstr(a_ev0.summary, "sk-live-0011223344556677")).toBe(false);

        const a_ev1 = audit.getEvent(alpha, 1)?;
        expect(containsSubstr(a_ev1.summary, REDACTED_MARKER)).toBe(true);
        expect(containsSubstr(a_ev1.summary, "sk-live-9988776655443322")).toBe(false);

        const b_ev0 = audit.getEvent(beta, 0)?;
        expect(containsSubstr(b_ev0.summary, REDACTED_MARKER)).toBe(true);
        expect(containsSubstr(b_ev0.summary, "beta_payload")).toBe(false);

        // Verify SHA-256 hash chain integrity for both tenants independently
        const v_alpha = audit.verifyTenantChain(alpha)?;
        expect(v_alpha.ok).toBe(true);
        expect_eq(v_alpha.verified_events, 2 as usize);

        const v_beta = audit.verifyTenantChain(beta)?;
        expect(v_beta.ok).toBe(true);
        expect_eq(v_beta.verified_events, 1 as usize);
        expect(hashEql(v_alpha.head_hash, v_beta.head_hash)).toBe(false);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 3: "RAG1" + "CTX1" + "AUD1" Archives -> TieredMemoryPool
//             Hot -> Warm -> Cold ("AMS1") -> Cross-Instance Lossless Hydration
// ============================================================================

struct BaselineHit {
    doc_id: []u8,
    chunk_idx: u32,
    is_shared: bool,
    rrf_score: f32,
    bm25_score: f32,
    vec_score: f32,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.doc_id.len > 0) alloc.free(_.doc_id);
        _.doc_id = &.{};
    }
}

test("3. RAG + Context E2E — RAG1 + CTX1 + AUD1 -> TieredMemoryPool Cold Hibernation -> Cross-Instance Lossless Hydration", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-alpha";
        const model = "gpt-4o-mini";

        let cold_frames = ColdFrameBatch { frames: .empty };
        let orig_head_hash: [32]u8 = undefined;

        let rag_raw_bytes: usize = 0;
        let rag_frame_bytes: usize = 0;
        let ctx_raw_bytes: usize = 0;
        let ctx_frame_bytes: usize = 0;
        let aud_raw_bytes: usize = 0;
        let aud_frame_bytes: usize = 0;
        let ams_total_raw: usize = 0;
        let ams_total_frame: usize = 0;

        const target_query = "How should we hibernate multi tenant RAG indices and semantic caches into cold storage?";
        const target_resp = "Export RAG1, CTX1, and AUD1 Zstd frames, demote them through TieredMemoryPool Hot->Warm->Cold into AMS1 cold frames, and hydrate losslessly on wake-up.";

        const shared_vec: [16]f32 = [
            0.85, 0.72, 0.40, 0.25, 0.12, 0.08, 0.05, 0.04,
            0.03, 0.02, 0.01, 0.01, 0.02, 0.03, 0.04, 0.05,
        ];
        const query_vec: [16]f32 = [
            0.92, 0.80, 0.35, 0.22, 0.14, 0.09, 0.06, 0.04,
            0.03, 0.02, 0.02, 0.01, 0.02, 0.03, 0.05, 0.04,
        ];
        const rag_query = "hibernate multi tenant RAG1 cold storage lossless wakeup";

        let baseline_hits: std.ArrayListUnmanaged(BaselineHit) = .empty;
        defer {
            let bi: usize = 0;
            while (bi < baseline_hits.items.len) {
                baseline_hits.items[bi].deinit(alloc);
                bi += 1;
            }
            baseline_hits.deinit(alloc);
        }

        // --------------------------------------------------------------------
        // Phase A: Instance A populates RagIndexHub + ContextRouterHub +
        //          AuditTrailHub, exports RAG1/CTX1/AUD1, demotes Hot->Warm->Cold
        // --------------------------------------------------------------------
        {
            let rag_a = RagIndexHub.init(alloc);
            defer rag_a.deinit();

            * = rag_a.upsertSharedChunk(
                "global-hibernation-spec",
                0,
                "ops",
                "Global hibernation specification: idle multi-tenant agents demote RAG1, CTX1, and AUD1 frames through Hot, Warm, and Cold AMS1 tiers for zero-overhead lossless wakeup.",
                &shared_vec,
            )?;
            rag_a.lockSharedKnowledge();

            // Insert 8 structured tenant-alpha chunks with 16-dim embeddings
            let ci: usize = 0;
            while (ci < 8) {
                let doc_buf: [64]u8 = undefined;
                let txt_buf: [320]u8 = undefined;
                const doc_str = std.fmt.bufPrint(&doc_buf, "alpha-hibernation-doc-{d}", .{ci + 1}) catch unreachable;
                const txt_str = std.fmt.bufPrint(
                    &txt_buf,
                    "Tenant Alpha runbook section {d}: hibernate multi tenant RAG1 index and CTX1 semantic cache into AMS1 cold storage with RFC 8878 Zstd compression and lossless wakeup verification.",
                    .{ci + 1},
                ) catch unreachable;

                let emb: [16]f32 = undefined;
                let d: usize = 0;
                while (d < 16) {
                    const base = query_vec[d];
                    const delta: f32 = ((ci as f32) * 0.04) - ((d as f32) * 0.005);
                    emb[d] = base - delta;
                    d += 1;
                }

                * = rag_a.upsertChunk(DocumentChunk {
                    tenant_id: tenant,
                    doc_id: doc_str,
                    chunk_idx: ci as u32,
                    namespace: "ops",
                    text: txt_str,
                    embedding: &emb,
                })?;
                ci += 1;
            }

            // Capture pre-archive searchHybrid baseline scores and order
            let pre_hits = rag_a.searchHybrid(
                tenant,
                rag_query,
                &query_vec,
                HybridSearchOptions {
                    namespace: "ops",
                    top_k: 4,
                    include_shared: true,
                },
                alloc,
            )?;
            defer pre_hits.deinit(alloc);
            expect_eq(pre_hits.items.len, 4 as usize);

            let hi: usize = 0;
            while (hi < pre_hits.items.len) {
                const h = &pre_hits.items[hi];
                const dcopy = alloc.alloc(u8, h.doc_id.len) catch return error.OutOfMemory;
                @memcpy(dcopy, h.doc_id);
                baseline_hits.append(alloc, BaselineHit {
                    doc_id: dcopy,
                    chunk_idx: h.chunk_idx,
                    is_shared: h.is_shared,
                    rrf_score: h.rrf_score,
                    bm25_score: h.bm25_score,
                    vec_score: h.vec_score,
                }) catch {
                    alloc.free(dcopy);
                    return error.OutOfMemory;
                };
                hi += 1;
            }

            const rag_archive = rag_a.exportTenantArchive(tenant, alloc)?;
            defer alloc.free(rag_archive);
            expect(std.mem.eql(u8, rag_archive[0..4], RAG_MAGIC)).toBe(true);
            const rag_hdr = inspectRagArchiveHeader(rag_archive)?;
            expect_eq(rag_hdr.chunk_count, 8 as u32);
            rag_raw_bytes = rag_hdr.raw_size as usize;
            rag_frame_bytes = rag_archive.len;

            // ContextRouterHub with 8 entries + 1 pre-archive exact hit
            let ctx_a = ContextRouterHub.init(alloc);
            defer ctx_a.deinit();

            const t0: i64 = 1_760_320_000_000;
            * = ctx_a.putCache(CachePutInput {
                tenant_id: tenant,
                model_id: model,
                query_text: target_query,
                response_text: target_resp,
                prompt_tokens: 2_200,
                completion_tokens: 550,
                now_ms: t0,
                ttl_ms: 86_400_000,
            })?;

            let k: usize = 0;
            while (k < 7) {
                let q_buf: [192]u8 = undefined;
                let a_buf: [320]u8 = undefined;
                const q_str = std.fmt.bufPrint(
                    &q_buf,
                    "Explain tenant alpha RAG and context cache hibernation step {d} for production cluster",
                    .{k + 1},
                ) catch unreachable;
                const a_str = std.fmt.bufPrint(
                    &a_buf,
                    "Hibernation step {d}: export RAG1 index, CTX1 semantic cache, and AUD1 audit trail frames into TieredMemoryPool cold AMS1 storage.",
                    .{k + 1},
                ) catch unreachable;
                * = ctx_a.putCache(CachePutInput {
                    tenant_id: tenant,
                    model_id: model,
                    query_text: q_str,
                    response_text: a_str,
                    prompt_tokens: 1_600,
                    completion_tokens: 380,
                    now_ms: t0 + ((k as i64) * 100),
                    ttl_ms: 86_400_000,
                })?;
                k += 1;
            }

            let pre_ctx_hit = ctx_a.lookupCache(tenant, model, target_query, t0 + 1_000, 0, alloc)?;
            defer pre_ctx_hit.deinit(alloc);
            expect(pre_ctx_hit.kind == .ExactHit).toBe(true);

            const ctx_archive = ctx_a.exportTenantArchive(tenant, alloc)?;
            defer alloc.free(ctx_archive);
            expect(std.mem.eql(u8, ctx_archive[0..4], CTX_MAGIC)).toBe(true);
            const ctx_hdr = inspectCtxArchiveHeader(ctx_archive)?;
            expect_eq(ctx_hdr.entry_count, 8 as u32);
            ctx_raw_bytes = ctx_hdr.raw_size as usize;
            ctx_frame_bytes = ctx_archive.len;

            // AuditTrailHub with 10 auto-redacted events
            let audit_a = AuditTrailHub.init(alloc);
            defer audit_a.deinit();

            let ai: usize = 0;
            while (ai < 10) {
                let sum_buf: [256]u8 = undefined;
                const sum_str = std.fmt.bufPrint(
                    &sum_buf,
                    "rag-ctx-audit-{d}: tenant={s} rrf_top_k=4 cache_hit=true auth=Bearer eyJhbGciOiJIUzI1NiJ9.rag{d}.sig key=sk-live-00112233445566778899aabbccddeeff",
                    .{ ai, tenant, ai },
                ) catch unreachable;
                * = audit_a.recordEvent(tenant, AuditEventInput {
                    ts_ms: t0 + ((ai as i64) * 1_000),
                    category: if ((ai % 2) == 0) .ToolExec else .BudgetEvent,
                    actor_id: "rag-context-pipeline",
                    action: if ((ai % 2) == 0) "rag:search_hybrid" else "router:cache_hit",
                    summary: sum_str,
                })?;
                ai += 1;
            }
            orig_head_hash = audit_a.tenantHeadHash(tenant)?;

            let aud_arch = audit_a.exportArchive(alloc, tenant)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC)).toBe(true);
            const aud_hdr = inspectAuditArchiveHeader(aud_arch.bytes)?;
            expect_eq(aud_hdr.raw_size as usize, aud_arch.raw_size);
            expect_eq(aud_arch.event_count, 10 as usize);
            aud_raw_bytes = aud_arch.raw_size;
            aud_frame_bytes = aud_arch.bytes.len;

            // Push all three archives ("RAG1" + "CTX1" + "AUD1") into TieredMemoryPool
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
            * = pool_a.put(tenant, "rag_archive", rag_archive, t_put, .High)?;
            * = pool_a.put(tenant, "ctx_archive", ctx_archive, t_put, .High)?;
            * = pool_a.put(tenant, "aud_archive", aud_arch.bytes, t_put, .High)?;
            expect(pool_a.peekTier(tenant, "rag_archive").? == .Hot).toBe(true);
            expect(pool_a.peekTier(tenant, "ctx_archive").? == .Hot).toBe(true);
            expect(pool_a.peekTier(tenant, "aud_archive").? == .Hot).toBe(true);

            // Hot -> Warm transition
            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 3 as usize);
            expect(pool_a.peekTier(tenant, "rag_archive").? == .Warm).toBe(true);
            expect(pool_a.peekTier(tenant, "ctx_archive").? == .Warm).toBe(true);
            expect(pool_a.peekTier(tenant, "aud_archive").? == .Warm).toBe(true);

            // Warm -> Cold transition
            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 3 as usize);
            expect(pool_a.exists(tenant, "rag_archive")).toBe(false);
            expect(pool_a.exists(tenant, "ctx_archive")).toBe(false);
            expect(pool_a.exists(tenant, "aud_archive")).toBe(false);
            expect_eq(pool_a.pendingColdFrameCount(tenant), 3 as usize);

            // Export 3 "AMS1" cold frames before Instance A shuts down
            cold_frames = pool_a.exportColdFrames(alloc, tenant)?;
            ams_total_raw = cold_frames.totalRawBytes();
            ams_total_frame = cold_frames.totalFrameBytes();
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 3 as usize);
        let fi_check: usize = 0;
        while (fi_check < 3) {
            expect(std.mem.eql(u8, cold_frames.frames.items[fi_check].frame_bytes[0..4], AMS_MAGIC)).toBe(true);
            const hdr = inspectColdFrameHeader(cold_frames.frames.items[fi_check].frame_bytes)?;
            expect(std.mem.eql(u8, hdr.tenant_id, tenant)).toBe(true);
            fi_check += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B rejects cross-tenant hydration,
        //          hydrates all 3 "AMS1" frames, restores RAG1/CTX1/AUD1,
        //          and verifies identical RRF order/scores, cache hits & hash chain
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant hydration must be rejected
            expect(
                pool_b.hydrateColdFrameForTenant(
                    alloc,
                    "tenant-other",
                    cold_frames.frames.items[0].frame_bytes,
                    600_000,
                ) == MemorySyncError.TenantMismatch,
            ).toBe(true);

            let fi: usize = 0;
            while (fi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant,
                    cold_frames.frames.items[fi].frame_bytes,
                    600_000,
                )?;
                hsum.deinit(alloc);
                fi += 1;
            }
            expect(pool_b.peekTier(tenant, "rag_archive").? == .Hot).toBe(true);
            expect(pool_b.peekTier(tenant, "ctx_archive").? == .Hot).toBe(true);
            expect(pool_b.peekTier(tenant, "aud_archive").? == .Hot).toBe(true);

            let rag_get = pool_b.get(alloc, tenant, "rag_archive", 600_100)?;
            defer rag_get.deinit(alloc);
            let ctx_get = pool_b.get(alloc, tenant, "ctx_archive", 600_100)?;
            defer ctx_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant, "aud_archive", 600_100)?;
            defer aud_get.deinit(alloc);

            // 1. Restore RAG1 archive into brand-new RagIndexHub with same global KB
            let rag_b = RagIndexHub.init(alloc);
            defer rag_b.deinit();

            * = rag_b.upsertSharedChunk(
                "global-hibernation-spec",
                0,
                "ops",
                "Global hibernation specification: idle multi-tenant agents demote RAG1, CTX1, and AUD1 frames through Hot, Warm, and Cold AMS1 tiers for zero-overhead lossless wakeup.",
                &shared_vec,
            )?;
            rag_b.lockSharedKnowledge();

            // Cross-tenant RAG1 restore must be rejected
            expect(rag_b.importTenantArchive("tenant-other", rag_get.payload) == RagError.TenantMismatch).toBe(true);

            const rag_rep = rag_b.importTenantArchive(tenant, rag_get.payload)?;
            expect_eq(rag_rep.chunks_restored, 8 as usize);
            expect_eq(rag_rep.raw_size, rag_raw_bytes);
            expect_eq(rag_rep.vector_memory_savings_bps, 7500 as u32);

            let post_hits = rag_b.searchHybrid(
                tenant,
                rag_query,
                &query_vec,
                HybridSearchOptions {
                    namespace: "ops",
                    top_k: 4,
                    include_shared: true,
                },
                alloc,
            )?;
            defer post_hits.deinit(alloc);

            // Verify identical ranking order and scores after cross-instance restore
            expect_eq(post_hits.items.len, baseline_hits.items.len);
            let ri: usize = 0;
            while (ri < post_hits.items.len) {
                const got = &post_hits.items[ri];
                const want = &baseline_hits.items[ri];
                expect(std.mem.eql(u8, got.doc_id, want.doc_id)).toBe(true);
                expect_eq(got.chunk_idx, want.chunk_idx);
                expect_eq(got.is_shared, want.is_shared);
                expect(approxEq(got.rrf_score, want.rrf_score, 1e-6)).toBe(true);
                expect(approxEq(got.bm25_score, want.bm25_score, 1e-5)).toBe(true);
                expect(approxEq(got.vec_score, want.vec_score, 1e-6)).toBe(true);
                ri += 1;
            }

            // 2. Restore CTX1 archive into brand-new ContextRouterHub
            let ctx_b = ContextRouterHub.init(alloc);
            defer ctx_b.deinit();

            expect(ctx_b.importTenantArchive("tenant-other", ctx_get.payload) == RouterError.TenantMismatch).toBe(true);

            const ctx_rep = ctx_b.importTenantArchive(tenant, ctx_get.payload)?;
            expect_eq(ctx_rep.entries_restored, 8 as usize);
            expect_eq(ctx_rep.raw_size, ctx_raw_bytes);

            const t_wake: i64 = 1_760_320_100_000;
            let wake_exact = ctx_b.lookupCache(tenant, model, target_query, t_wake, 0, alloc)?;
            defer wake_exact.deinit(alloc);
            expect(wake_exact.kind == .ExactHit).toBe(true);
            expect(std.mem.eql(u8, wake_exact.response_text, target_resp)).toBe(true);

            const near_query = "How should we hibernate multi tenant RAG indices and semantic caches into cold AMS1 storage?";
            let wake_sem = ctx_b.lookupCache(tenant, model, near_query, t_wake + 100, 0, alloc)?;
            defer wake_sem.deinit(alloc);
            expect(wake_sem.kind == .SemanticHit).toBe(true);
            expect(wake_sem.similarity_bps >= 6500).toBe(true);
            expect(std.mem.eql(u8, wake_sem.response_text, target_resp)).toBe(true);

            const ctx_stats = ctx_b.tenantStats(tenant)?;
            expect_eq(ctx_stats.active_entries, 8 as usize);
            expect_eq(ctx_stats.exact_hits, 2 as u64);
            expect_eq(ctx_stats.semantic_hits, 1 as u64);

            // 3. Restore AUD1 archive into brand-new AuditTrailHub & verify head hash
            let audit_b = AuditTrailHub.init(alloc);
            defer audit_b.deinit();

            const imp_rep = audit_b.importArchive(tenant, aud_get.payload, false)?;
            expect(imp_rep.ok).toBe(true);
            expect_eq(imp_rep.verified_events, 10 as usize);

            const verify_b = audit_b.verifyTenantChain(tenant)?;
            expect(verify_b.ok).toBe(true);
            expect_eq(verify_b.verified_events, 10 as usize);
            expect(hashEql(verify_b.head_hash, orig_head_hash)).toBe(true);

            const ev0 = audit_b.getEvent(tenant, 0)?;
            expect(containsSubstr(ev0.summary, REDACTED_MARKER)).toBe(true);
            expect(containsSubstr(ev0.summary, "sk-live-0011223344556677")).toBe(false);
            expect(containsSubstr(ev0.summary, "eyJhbGciOiJIUzI1NiJ9")).toBe(false);
        }

        const rag_ratio = (rag_raw_bytes as f64) / (rag_frame_bytes as f64);
        const ctx_ratio = (ctx_raw_bytes as f64) / (ctx_frame_bytes as f64);
        const aud_ratio = (aud_raw_bytes as f64) / (aud_frame_bytes as f64);
        const combined_raw = rag_raw_bytes + ctx_raw_bytes + aud_raw_bytes;
        const combined_ratio = (combined_raw as f64) / (ams_total_frame as f64);
        std.debug.print(
            "[RagCtxE2E] RAG1: {d}B->{d}B ({d:.2}x), CTX1: {d}B->{d}B ({d:.2}x), AUD1: {d}B->{d}B ({d:.2}x), AMS1-Cold: {d}B->{d}B (end-to-end {d:.2}x)\n",
            .{ rag_raw_bytes, rag_frame_bytes, rag_ratio, ctx_raw_bytes, ctx_frame_bytes, ctx_ratio, aud_raw_bytes, aud_frame_bytes, aud_ratio, ams_total_raw, ams_total_frame, combined_ratio },
        );
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
