// CapRead Grounded Knowledge-Base RAG Full-Stack Zero-Leak E2E Test (Batch 124a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified multi-tenant CapRead verifiable
// knowledge-base RAG ingestion, incremental re-indexing, citation anti-hallucination,
// metering, audit & cold-hibernation pipeline under a single `std.heap.DebugAllocator(.{})`
// with strict 0-bytes-leaked verification:
//   1. @cap/agent-doc-chunker    — Markdown heading breadcrumbs, atomic fenced code/tables,
//                                  Code symbol/line chunking, `diffDocumentChunks` 80% dedup,
//                                  `verifyCitationQuoteWithHeading` & "DCK1" Zstd archive
//   2. @cap/agent-rag-index      — Okapi BM25 + Int8 quantized vector search (4x / 75% savings),
//                                  RRF hybrid fusion & "RAG1" Zstd archive
//   3. @cap/agent-context-router — PrefixCachePlanner multi-turn prefix reuse & semantic cache
//   4. @cap/agent-artifact-vault — SHA-256 CAS + Auto Zstd source document storage & "AVT1" archive
//   5. @cap/agent-billing-ledger — 64-bit micro-USD double-entry metering (full vs incremental
//                                  embedding 80% cost savings proof) & ledger hash chain
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 knowledge audit chain & "AUD1" archive
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//                                  with cross-tenant isolation & single-bit tamper verification
//
// Scenarios:
//   1. CapRead Markdown/Code -> ArtifactVault -> DocChunkerHub -> RagIndexHub (BM25+Int8 RRF)
//      -> ContextRouter Prefix Cache -> verifyCitationQuoteWithHeading (pass + QuoteNotFound +
//      HeadingPathMismatch) -> BillingLedgerHub metering & AuditTrailHub chain
//   2. Incremental 1-of-5 Section Update -> diffDocumentChunks 80% chunk reuse -> BillingLedgerHub
//      full vs incremental embedding cost proof (8000 bps / 80.00% saved) -> RagIndexHub sync
//      refresh -> AuditTrailHub SHA-256 tamper-evident knowledge audit chain
//   3. Multi-Tenant "DCK1" + "RAG1" + "AVT1" + "AUD1" Zstd Archives -> TieredMemoryPool ("AMS1")
//      -> Cross-Tenant Isolation & Single-Bit ChecksumMismatch Detection -> Lossless Cold Restore
//      to Brand-New Instances with 100% continuity & 0 bytes leaked

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    DCK_MAGIC,
    DCK_HEADER_SIZE,
    DocChunkerError,
    DocFormat,
    ChunkKind,
    DiffStatus,
    CitationFailureReason,
    ChunkConfig as DocChunkConfig,
    HubConfig as DocHubConfig,
    DocChunkerHub,
    chunkDocument as docChunkDocument,
    diffDocumentChunks,
    verifyCitationQuote,
    verifyCitationQuoteWithHeading,
    inspectArchiveHeader as inspectDckArchiveHeader,
    isValidUtf8Slice,
    computeFnv1a64,
    digestToHex,
} from "@cap/agent-doc-chunker";

import {
    RAG_MAGIC,
    RAG_HEADER_SIZE,
    RagError,
    DocumentChunk,
    SearchOptions,
    HybridSearchOptions,
    RagIndexHub,
    inspectArchiveHeader as inspectRagArchiveHeader,
} from "@cap/agent-rag-index";

import {
    MessageRole,
    ChatMessage,
    PrefixBustReason,
    PrefixCachePlanner,
    CacheHitKind,
    CachePutInput,
    HubConfig as CtxHubConfig,
    ContextRouterHub,
    estimateTokens,
} from "@cap/agent-context-router";

import {
    AVT_MAGIC,
    AVT_HEADER_SIZE,
    ArtifactVaultError,
    VaultConfig,
    PutArtifactInput,
    ArtifactVault,
    inspectArchiveHeader as inspectAvtArchiveHeader,
} from "@cap/agent-artifact-vault";

import {
    MICRO_USD_PER_USD,
    BPS_BASE,
    ToolPriceInput,
    TokenUsageInput,
    TenantAccountConfig,
    BillingLedgerHub,
} from "@cap/agent-billing-ledger";

import {
    AUD_MAGIC,
    AuditCategory,
    AuditEventInput,
    AuditQuery,
    AuditArchive,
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

// Deterministic 32-dim semantic embedding helper keyed by topic bucket so
// vector cosine similarity aligns cleanly with lexical BM25 semantics.
fn buildTopicEmbedding(topic_id: usize): [32]f32 {
    let vec: [32]f32 = undefined;
    let i: usize = 0;
    while (i < 32) {
        const fi: f32 = (i as f32) * 0.17;
        const base: f32 = @sin(fi + ((topic_id as f32) * 1.13)) * 0.75 +
            @cos(fi * 0.5 - ((topic_id as f32) * 0.67)) * 0.25;
        vec[i] = base;
        i += 1;
    }
    return vec;
}

// Derive a topic bucket from chunk text so retrieval queries match target chunks cleanly.
fn classifyChunkEmbedding(text: []const u8): [32]f32 {
    if (std.mem.indexOf(u8, text, "PKCE") != null or std.mem.indexOf(u8, text, "OAuth") != null) {
        return buildTopicEmbedding(1);
    }
    if (std.mem.indexOf(u8, text, "verifyAnchor") != null or std.mem.indexOf(u8, text, "CitationGuard") != null) {
        return buildTopicEmbedding(2);
    }
    if (std.mem.indexOf(u8, text, "Device Code Flow") != null) {
        return buildTopicEmbedding(3);
    }
    if (std.mem.indexOf(u8, text, "Zstd") != null or std.mem.indexOf(u8, text, "hibernation") != null) {
        return buildTopicEmbedding(4);
    }
    return buildTopicEmbedding(5);
}

// ============================================================================
// Scenario 1:
// CapRead Markdown/Code -> ArtifactVault -> DocChunkerHub (breadcrumbs + line
// numbers) -> RagIndexHub (BM25 + Int8 Vector RRF) -> ContextRouter Prefix
// Cache -> verifyCitationQuoteWithHeading (pass + QuoteNotFound +
// HeadingPathMismatch) -> BillingLedgerHub Metering & AuditTrailHub Chain
// ============================================================================
test("Scenario 1: CapRead Markdown/Code -> ArtifactVault -> DocChunker -> HybridRAG -> PrefixCache -> CitationVerify -> Billing", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-capread-prod";
        const t0_i64: i64 = 1_796_000_000_000;
        const t0_u64: u64 = 1_796_000_000_000;

        let vault = ArtifactVault.initWithConfig(alloc, VaultConfig {
            signing_secret: "avt_capread_rag_signing_secret_batch124a!",
            compression_min_bytes: 128,
            compression_min_savings_bytes: 16,
            zstd_level: 3,
        })?;
        defer vault.deinit();

        let chunker = DocChunkerHub.initWithConfig(alloc, DocHubConfig {
            zstd_level: 3,
        })?;
        defer chunker.deinit();

        let rag = RagIndexHub.init(alloc);
        defer rag.deinit();

        let planner = PrefixCachePlanner.init(alloc);
        defer planner.deinit();

        let router = ContextRouterHub.initWithConfig(alloc, CtxHubConfig {
            max_entries_per_tenant: 64,
            default_min_similarity_bps: 6000,
            zstd_level: 3,
        })?;
        defer router.deinit();

        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        // 1. Store Markdown & Code source documents in ArtifactVault (SHA-256 CAS)
        const md_doc =
            "# CapRead Knowledge Guide\n\n" ++
            "## Security\n\n" ++
            "### OAuth PKCE\n\n" ++
            "All CapRead enterprise agents must authenticate with OAuth PKCE S256 tokens valid for 15 minutes.\n" ++
            "Revoked tenant sessions are terminated across all gateways within 50 milliseconds.\n\n" ++
            "```cp\n" ++
            "pub fn checkPkce(code_len: usize): bool {\n" ++
            "    return code_len >= 43 && code_len <= 128;\n" ++
            "}\n" ++
            "```\n\n" ++
            "| Role | Permission | RateLimit |\n" ++
            "| --- | --- | ---: |\n" ++
            "| reader | kb:read | 600 |\n" ++
            "| curator | kb:write | 120 |\n\n" ++
            "## Cold Hibernation\n\n" ++
            "Inactive tenant knowledge bases hibernate into Zstd DCK1 and RAG1 frames for 8x storage savings.\n";

        const code_doc =
            "const std = @import(\"std\");\n\n" ++
            "// Guards citation spans against LLM hallucinations\n" ++
            "pub struct CitationGuard {\n" ++
            "    min_quote_bytes: usize,\n" ++
            "    strict_heading: bool,\n" ++
            "}\n\n" ++
            "// Verifies anchor offset and heading breadcrumb\n" ++
            "pub fn verifyAnchor(guard: CitationGuard, quote_len: usize): bool {\n" ++
            "    return quote_len >= guard.min_quote_bytes;\n" ++
            "}\n";

        const md_tags: [2][]const u8 = ["capread", "markdown"];
        let art_md_meta = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: tenant,
            artifact_id: "doc-capread-guide",
            filename: "docs/capread_guide.md",
            content_type: "text/markdown",
            payload: md_doc,
            tags: &md_tags,
            immutable: true,
            now_ms: t0_i64,
        })?;
        defer art_md_meta.deinit();
        expect_eq(art_md_meta.sha256_hex.len, 64 as usize);

        const code_tags: [2][]const u8 = ["capread", "code"];
        let art_code_meta = vault.putArtifact(alloc, PutArtifactInput {
            tenant_id: tenant,
            artifact_id: "src-citation-guard",
            filename: "src/verifier.cp",
            content_type: "text/plain",
            payload: code_doc,
            tags: &code_tags,
            immutable: true,
            now_ms: t0_i64 + 10,
        })?;
        defer art_code_meta.deinit();

        // Fetch raw payloads back from ArtifactVault and ingest into DocChunkerHub
        let fetched_md = vault.getArtifact(alloc, tenant, "doc-capread-guide", t0_i64 + 20)?;
        defer fetched_md.deinit();
        expect(std.mem.eql(u8, fetched_md.data, md_doc));

        let fetched_code = vault.getArtifact(alloc, tenant, "src-citation-guard", t0_i64 + 30)?;
        defer fetched_code.deinit();
        expect(std.mem.eql(u8, fetched_code.data, code_doc));

        // 2. DocChunkerHub.ingestDocument (Markdown breadcrumbs + Code line numbers)
        const md_cfg = DocChunkConfig {
            format: DocFormat.Markdown,
            max_chunk_bytes: 280,
            min_chunk_bytes: 24,
            overlap_bytes: 0,
            preserve_code_blocks: true,
            preserve_tables: true,
            include_heading_prefix: true,
        };
        const md_rep = chunker.ingestDocument(tenant, "docs/capread_guide.md", fetched_md.data, md_cfg, t0_i64 + 40)?;
        expect(!md_rep.is_update);
        expect(md_rep.total_chunks >= 4);

        const code_cfg = DocChunkConfig {
            format: DocFormat.Code,
            max_chunk_bytes: 512,
            min_chunk_bytes: 16,
            overlap_bytes: 0,
        };
        const code_rep = chunker.ingestDocument(tenant, "src/verifier.cp", fetched_code.data, code_cfg, t0_i64 + 50)?;
        expect(!code_rep.is_update);
        expect(code_rep.total_chunks >= 2);

        // 3. Index all chunks into RagIndexHub (Okapi BM25 + Int8 quantized vectors)
        let total_indexed_chunks: u64 = 0;
        let oauth_chunk_idx: u32 = 0;
        let found_oauth_chunk = false;

        let ci: u32 = 0;
        while (ci < md_rep.total_chunks) {
            const c = chunker.getChunk(tenant, "docs/capread_guide.md", ci).?;
            expect(isValidUtf8Slice(c.text));
            expect_eq(c.anchor.content_hash, computeFnv1a64(c.text));
            if (std.mem.eql(u8, c.anchor.heading_path, "CapRead Knowledge Guide > Security > OAuth PKCE") and
                c.kind == ChunkKind.MarkdownSection)
            {
                oauth_chunk_idx = ci;
                found_oauth_chunk = true;
            }
            const emb = classifyChunkEmbedding(c.text);
            * = rag.upsertChunk(DocumentChunk {
                tenant_id: tenant,
                doc_id: "docs/capread_guide.md",
                chunk_idx: ci,
                namespace: "capread-kb",
                text: c.text,
                embedding: &emb,
            })?;
            total_indexed_chunks += 1;
            ci += 1;
        }
        expect(found_oauth_chunk);

        let verify_fn_chunk_idx: u32 = 0;
        let found_verify_fn = false;
        let ki: u32 = 0;
        while (ki < code_rep.total_chunks) {
            const c = chunker.getChunk(tenant, "src/verifier.cp", ki).?;
            expect(c.anchor.line_start >= 1);
            expect(c.anchor.line_end >= c.anchor.line_start);
            if (std.mem.eql(u8, c.anchor.symbol_name, "verifyAnchor")) {
                verify_fn_chunk_idx = ki;
                found_verify_fn = true;
                expect_eq(c.kind, ChunkKind.CodeSymbol);
                expect_eq(c.anchor.line_start, 9 as u32);
                expect_eq(c.anchor.line_end, 12 as u32);
            }
            const emb = classifyChunkEmbedding(c.text);
            * = rag.upsertChunk(DocumentChunk {
                tenant_id: tenant,
                doc_id: "src/verifier.cp",
                chunk_idx: ki,
                namespace: "capread-kb",
                text: c.text,
                embedding: &emb,
            })?;
            total_indexed_chunks += 1;
            ki += 1;
        }
        expect(found_verify_fn);

        const rag_stats = rag.tenantStats(tenant)?;
        expect_eq(rag_stats.active_chunks, total_indexed_chunks as usize);
        expect_eq(rag_stats.vector_dim, 32 as usize);
        expect_eq(rag_stats.vector_memory_savings_bps, 7500 as u32);

        // 4. Hybrid RRF retrieval (BM25 + Int8 cosine vector) for OAuth PKCE policy
        const q_oauth_vec = buildTopicEmbedding(1);
        let hits = rag.searchHybrid(
            tenant,
            "OAuth PKCE S256 tokens 15 minutes revoked 50 milliseconds",
            &q_oauth_vec,
            HybridSearchOptions {
                namespace: "capread-kb",
                top_k: 3,
                rrf_k: 60.0,
                weight_bm25: 0.5,
                weight_vec: 0.5,
                include_shared: false,
            },
            alloc,
        )?;
        defer hits.deinit(alloc);
        expect(hits.items.len >= 1);
        expect(std.mem.eql(u8, hits.items[0].doc_id, "docs/capread_guide.md"));
        expect_eq(hits.items[0].chunk_idx, oauth_chunk_idx);
        expect(hits.items[0].bm25_score > 0.0);
        expect(hits.items[0].vec_score > 0.9);
        expect(hits.items[0].rrf_score > 0.0);

        // 5. ContextRouter PrefixCachePlanner + Semantic Cache assembly
        const sys_prompt =
            "You are CapRead Grounded Assistant. Every factual claim must cite an exact substring and heading breadcrumb from retrieved chunks.";
        const tools: []const []const u8 = &.{
            "{\"name\":\"verify_citation\",\"parameters\":{\"doc_id\":\"string\",\"chunk_idx\":\"integer\",\"quote\":\"string\"}}",
        };

        const msgs_t1: []const ChatMessage = &.{
            ChatMessage { role: .User, content: hits.items[0].text },
            ChatMessage { role: .User, content: "How long are OAuth PKCE tokens valid?" },
        };
        const p1 = planner.plan("tenant-capread-prod:sess-01", sys_prompt, tools, msgs_t1)?;
        expect(!p1.prefix_reused);
        expect_eq(p1.bust_reason, PrefixBustReason.FirstTurn);

        const grounded_answer =
            "OAuth PKCE S256 tokens remain valid for 15 minutes and revoked sessions terminate within 50 milliseconds.";
        const msgs_t2: []const ChatMessage = &.{
            ChatMessage { role: .User, content: hits.items[0].text },
            ChatMessage { role: .User, content: "How long are OAuth PKCE tokens valid?" },
            ChatMessage { role: .Assistant, content: grounded_answer },
            ChatMessage { role: .User, content: "How fast are revoked tenant sessions terminated?" },
        };
        const p2 = planner.plan("tenant-capread-prod:sess-01", sys_prompt, tools, msgs_t2)?;
        expect(p2.prefix_reused);
        expect(!p2.prefix_busted);
        expect_eq(p2.shared_prefix_messages, 2 as usize);
        expect(p2.cached_prefix_tokens > 0);
        expect(p2.cached_prefix_tokens == p1.total_tokens);

        // Cache grounded answer in ContextRouterHub & verify exact lookup hit
        const q_text = "How long are CapRead OAuth PKCE S256 tokens valid?";
        * = router.putCache(CachePutInput {
            tenant_id: tenant,
            model_id: "claude-sonnet-4",
            query_text: q_text,
            response_text: grounded_answer,
            prompt_tokens: p2.total_tokens,
            completion_tokens: estimateTokens(grounded_answer),
            now_ms: t0_i64 + 100,
            ttl_ms: 60_000,
        })?;
        let cache_hit = router.lookupCache(tenant, "claude-sonnet-4", q_text, t0_i64 + 150, 0, alloc)?;
        defer cache_hit.deinit(alloc);
        expect_eq(cache_hit.kind, CacheHitKind.ExactHit);
        expect(std.mem.eql(u8, cache_hit.response_text, grounded_answer));

        // 6. Anti-hallucination citation verification via verifyCitationQuoteWithHeading
        const oauth_chunk = chunker.getChunk(tenant, "docs/capread_guide.md", oauth_chunk_idx).?;
        const oauth_hash = oauth_chunk.anchor.content_hash;
        const oauth_sha_hex = digestToHex(oauth_chunk.anchor.sha256_digest);
        expect_eq(oauth_sha_hex.len, 64 as usize);

        // 6a. Authentic quote + exact heading breadcrumb -> VERIFIED
        let ok_cite = verifyCitationQuoteWithHeading(
            alloc,
            oauth_chunk,
            "OAuth PKCE S256 tokens valid for 15 minutes",
            oauth_hash,
            "CapRead Knowledge Guide > Security > OAuth PKCE",
        )?;
        defer ok_cite.deinit();
        expect(ok_cite.verified);
        expect_eq(ok_cite.reason, CitationFailureReason.None);
        expect(ok_cite.matched_line_start >= 1);
        expect(std.mem.eql(u8, ok_cite.heading_path, "CapRead Knowledge Guide > Security > OAuth PKCE"));

        // 6b. Fabricated/hallucinated quote ("valid for 24 hours") -> QuoteNotFound
        let fake_cite = verifyCitationQuoteWithHeading(
            alloc,
            oauth_chunk,
            "OAuth PKCE S256 tokens valid for 24 hours",
            oauth_hash,
            "CapRead Knowledge Guide > Security > OAuth PKCE",
        )?;
        defer fake_cite.deinit();
        expect(!fake_cite.verified);
        expect_eq(fake_cite.reason, CitationFailureReason.QuoteNotFound);

        // 6c. Authentic quote with mismatched heading breadcrumb -> HeadingPathMismatch
        let bad_heading = verifyCitationQuoteWithHeading(
            alloc,
            oauth_chunk,
            "OAuth PKCE S256 tokens valid for 15 minutes",
            oauth_hash,
            "CapRead Knowledge Guide > Cold Hibernation",
        )?;
        defer bad_heading.deinit();
        expect(!bad_heading.verified);
        expect_eq(bad_heading.reason, CitationFailureReason.HeadingPathMismatch);

        // 6d. Code chunk citation verification preserves exact source lines
        const code_chunk = chunker.getChunk(tenant, "src/verifier.cp", verify_fn_chunk_idx).?;
        let code_cite = verifyCitationQuote(
            alloc,
            code_chunk,
            "return quote_len >= guard.min_quote_bytes;",
            code_chunk.anchor.content_hash,
        )?;
        defer code_cite.deinit();
        expect(code_cite.verified);
        expect_eq(code_cite.matched_line_start, 11 as u32);
        expect_eq(code_cite.matched_line_end, 11 as u32);

        // 7. BillingLedgerHub precise micro-USD metering & AuditTrailHub SHA-256 chain
        billing.registerDefaultPresets()?;
        billing.upsertToolPrice(ToolPriceInput {
            tool_name: "rag.embed.chunk",
            per_call_micro_usd: 1_000,
            per_kb_micro_usd: 0,
        })?;
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant,
            initial_balance_micro_usd: 25 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 2 * MICRO_USD_PER_USD,
            created_at_ms: t0_u64,
        })?;

        const bill_embed = billing.recordUsage(
            tenant,
            "idem-capread-embed-s1",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "agent-capread-ingestor",
                input_tokens: 0,
                cached_input_tokens: 0,
                output_tokens: 0,
                reasoning_tokens: 0,
                tool_name: "rag.embed.chunk",
                tool_calls: total_indexed_chunks,
                tool_payload_kb: 0,
            },
            t0_u64 + 200,
            "Initial CapRead Markdown + Code chunk embeddings",
        )?;
        expect_eq(bill_embed.cost.total_cost_micro_usd, (total_indexed_chunks as i64) * 1_000);

        const bill_rag_turn = billing.recordUsage(
            tenant,
            "idem-capread-qa-turn2",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "agent-capread-qa",
                input_tokens: p2.total_tokens,
                cached_input_tokens: p2.cached_prefix_tokens,
                output_tokens: estimateTokens(grounded_answer),
                reasoning_tokens: 0,
                tool_name: "",
                tool_calls: 0,
                tool_payload_kb: 0,
            },
            t0_u64 + 220,
            "Grounded RAG answer with PrefixCache reuse & verified citation",
        )?;
        expect(bill_rag_turn.cost.total_cost_micro_usd > 0);
        expect(bill_rag_turn.balance_after_micro_usd < (25 * MICRO_USD_PER_USD));

        const blg_chain = billing.verifyTenantLedgerChain(tenant)?;
        expect(blg_chain.valid);

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 250,
            category: AuditCategory.ToolExec,
            actor_id: "agent-capread-qa",
            action: "rag.citation_verified",
            summary: "Verified OAuth PKCE citation and blocked 2 fabricated/mismatched citations",
        })?;
        const aud_v = audit.verifyTenantChain(tenant)?;
        expect(aud_v.ok);
        expect_eq(aud_v.verified_events, 1 as usize);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// 5-Section Document with 1 Section Edited -> diffDocumentChunks 80% Reuse ->
// BillingLedgerHub Full vs Incremental Embedding Cost Savings Proof (80.00%) ->
// RagIndexHub Incremental Sync Refresh -> AuditTrailHub SHA-256 Knowledge Chain
// ============================================================================
test("Scenario 2: 1-of-5 Section Edit -> 80% Chunk Reuse -> Billing 80% Cost Proof -> RagIndex Sync & Audit Chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_incr = "tenant-capread-incremental";
        const tenant_full = "tenant-capread-full-baseline";
        const doc_id = "kb/platform_manual.md";
        const t0_i64: i64 = 1_796_100_000_000;
        const t0_u64: u64 = 1_796_100_000_000;

        const kb_v1 =
            "# CapRead Platform Manual\n\n" ++
            "## Section 1\nSection one explains deterministic RAII memory arenas and zero-GC latency guarantees.\n\n" ++
            "## Section 2\nSection two details multi-tenant namespace isolation and zero-copy tensor routing.\n\n" ++
            "## Section 3\nSection three covers legacy OAuth2 PKCE authentication and hourly key rotation.\n\n" ++
            "## Section 4\nSection four outlines RFC 8878 Zstd cold hibernation archive framing.\n\n" ++
            "## Section 5\nSection five provides production incident playbooks and telemetry SLO budgets.\n";

        // Only Section 3 changes; Sections 1, 2, 4, 5 are bit-for-bit identical (4/5 = 80% unchanged)
        const kb_v2 =
            "# CapRead Platform Manual\n\n" ++
            "## Section 1\nSection one explains deterministic RAII memory arenas and zero-GC latency guarantees.\n\n" ++
            "## Section 2\nSection two details multi-tenant namespace isolation and zero-copy tensor routing.\n\n" ++
            "## Section 3\nSection three upgrades to OAuth2 Device Code Flow with hardware FIDO2 passkeys.\n\n" ++
            "## Section 4\nSection four outlines RFC 8878 Zstd cold hibernation archive framing.\n\n" ++
            "## Section 5\nSection five provides production incident playbooks and telemetry SLO budgets.\n";

        const cfg = DocChunkConfig {
            format: DocFormat.Markdown,
            max_chunk_bytes: 256,
            min_chunk_bytes: 24,
            overlap_bytes: 0,
            preserve_code_blocks: true,
            preserve_tables: true,
            include_heading_prefix: true,
        };

        // 1. Standalone diffDocumentChunks verifies exact 4 unchanged / 1 added / 1 removed (8000 bps)
        let r1 = docChunkDocument(alloc, doc_id, kb_v1, cfg)?;
        defer r1.deinit();
        let r2 = docChunkDocument(alloc, doc_id, kb_v2, cfg)?;
        defer r2.deinit();
        expect_eq(r1.chunks.len, 5 as usize);
        expect_eq(r2.chunks.len, 5 as usize);

        let diff = diffDocumentChunks(alloc, r1.chunks, r2.chunks)?;
        defer diff.deinit();
        expect_eq(diff.unchanged_count, 4 as usize);
        expect_eq(diff.added_count, 1 as usize);
        expect_eq(diff.removed_count, 1 as usize);
        expect_eq(diff.embeddingSavingsBps(), 8000 as u32);

        // 2. Live DocChunkerHub + RagIndexHub + BillingLedgerHub + AuditTrailHub pipeline
        let chunker = DocChunkerHub.init(alloc);
        defer chunker.deinit();

        let rag = RagIndexHub.init(alloc);
        defer rag.deinit();

        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        billing.registerDefaultPresets()?;
        billing.upsertToolPrice(ToolPriceInput {
            tool_name: "rag.embed.chunk",
            per_call_micro_usd: 2_000,
            per_kb_micro_usd: 0,
        })?;
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant_incr,
            initial_balance_micro_usd: 10 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
            created_at_ms: t0_u64,
        })?;
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant_full,
            initial_balance_micro_usd: 10 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
            created_at_ms: t0_u64,
        })?;

        // v1 initial ingest (all 5 chunks embedded)
        const rep_v1 = chunker.ingestDocument(tenant_incr, doc_id, kb_v1, cfg, t0_i64)?;
        expect_eq(rep_v1.version, 1 as u32);
        expect_eq(rep_v1.total_chunks, 5 as u32);
        expect_eq(rep_v1.added_chunks, 5 as u32);

        let i: u32 = 0;
        while (i < rep_v1.total_chunks) {
            const c = chunker.getChunk(tenant_incr, doc_id, i).?;
            const emb = classifyChunkEmbedding(c.text);
            * = rag.upsertChunk(DocumentChunk {
                tenant_id: tenant_incr,
                doc_id: doc_id,
                chunk_idx: i,
                namespace: "manual",
                text: c.text,
                embedding: &emb,
            })?;
            i += 1;
        }

        * = audit.recordEvent(tenant_incr, AuditEventInput {
            ts_ms: t0_i64 + 10,
            category: AuditCategory.ToolExec,
            actor_id: "agent-capread-indexer",
            action: "kb.ingest_v1",
            summary: "Ingested kb/platform_manual.md v1 (5 chunks embedded, 0 reused)",
        })?;

        // v2 incremental update (4 unchanged reused, only 1 changed chunk re-embedded)
        const rep_v2 = chunker.ingestDocument(tenant_incr, doc_id, kb_v2, cfg, t0_i64 + 1_000)?;
        expect(rep_v2.is_update);
        expect_eq(rep_v2.version, 2 as u32);
        expect_eq(rep_v2.unchanged_chunks, 4 as u32);
        expect_eq(rep_v2.added_chunks, 1 as u32);
        expect_eq(rep_v2.removed_chunks, 1 as u32);
        expect_eq(rep_v2.embedding_savings_bps, 8000 as u32);

        // Compare Full Re-Index (5 chunks) vs Incremental Re-Index (1 chunk) in BillingLedgerHub
        const full_bill = billing.recordUsage(
            tenant_full,
            "idem-full-reindex-v2",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "agent-capread-indexer",
                input_tokens: 0,
                cached_input_tokens: 0,
                output_tokens: 0,
                reasoning_tokens: 0,
                tool_name: "rag.embed.chunk",
                tool_calls: rep_v2.total_chunks as u64,
                tool_payload_kb: 0,
            },
            t0_u64 + 1_010,
            "Full re-index baseline: all 5 chunks re-embedded",
        )?;
        const incr_bill = billing.recordUsage(
            tenant_incr,
            "idem-incr-reindex-v2",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "agent-capread-indexer",
                input_tokens: 0,
                cached_input_tokens: 0,
                output_tokens: 0,
                reasoning_tokens: 0,
                tool_name: "rag.embed.chunk",
                tool_calls: rep_v2.added_chunks as u64,
                tool_payload_kb: 0,
            },
            t0_u64 + 1_020,
            "Incremental diff re-index: 4 chunks reused, only 1 chunk re-embedded",
        )?;

        expect_eq(full_bill.cost.total_cost_micro_usd, 10_000 as i64);
        expect_eq(incr_bill.cost.total_cost_micro_usd, 2_000 as i64);
        const billing_savings_bps: i64 = @divTrunc(
            (full_bill.cost.total_cost_micro_usd - incr_bill.cost.total_cost_micro_usd) * 10_000,
            full_bill.cost.total_cost_micro_usd,
        );
        expect_eq(billing_savings_bps, 8_000 as i64); // Exact 80.00% billing savings verified

        expect((billing.verifyTenantLedgerChain(tenant_full)?).valid);
        expect((billing.verifyTenantLedgerChain(tenant_incr)?).valid);

        // 3. Synchronize ONLY the added/changed chunks into RagIndexHub
        let reembedded_in_rag: usize = 0;
        let di: usize = 0;
        while (di < diff.entries.len) {
            const entry = &diff.entries[di];
            if (entry.status == DiffStatus.Added) {
                const updated_chunk = chunker.getChunk(tenant_incr, doc_id, entry.new_chunk_index).?;
                const emb = classifyChunkEmbedding(updated_chunk.text);
                * = rag.upsertChunk(DocumentChunk {
                    tenant_id: tenant_incr,
                    doc_id: doc_id,
                    chunk_idx: entry.new_chunk_index,
                    namespace: "manual",
                    text: updated_chunk.text,
                    embedding: &emb,
                })?;
                reembedded_in_rag += 1;
            }
            di += 1;
        }
        expect_eq(reembedded_in_rag, 1 as usize);

        // Verify updated Section 3 ("Device Code Flow" + "FIDO2 passkeys") is immediately searchable
        const q_v2_vec = buildTopicEmbedding(3);
        let hits_v2 = rag.searchHybrid(
            tenant_incr,
            "Device Code Flow FIDO2 passkeys",
            &q_v2_vec,
            HybridSearchOptions {
                namespace: "manual",
                top_k: 2,
                include_shared: false,
            },
            alloc,
        )?;
        defer hits_v2.deinit(alloc);
        expect(hits_v2.items.len >= 1);
        expect(std.mem.indexOf(u8, hits_v2.items[0].text, "Device Code Flow") != null);
        expect_eq(hits_v2.items[0].chunk_idx, 2 as u32);

        // Verify unchanged Section 4 ("Zstd cold hibernation") remained intact without re-embedding
        const q_s4_vec = buildTopicEmbedding(4);
        let hits_s4 = rag.searchHybrid(
            tenant_incr,
            "RFC 8878 Zstd cold hibernation",
            &q_s4_vec,
            HybridSearchOptions {
                namespace: "manual",
                top_k: 2,
                include_shared: false,
            },
            alloc,
        )?;
        defer hits_s4.deinit(alloc);
        expect(hits_s4.items.len >= 1);
        expect(std.mem.indexOf(u8, hits_s4.items[0].text, "Zstd cold hibernation") != null);

        // 4. Record incremental update & cost savings in AuditTrailHub SHA-256 chain
        * = audit.recordEvent(tenant_incr, AuditEventInput {
            ts_ms: t0_i64 + 1_050,
            category: AuditCategory.ToolExec,
            actor_id: "agent-capread-indexer",
            action: "kb.incremental_reindex_v2",
            summary: "Reused 4/5 chunks (80% embedding cost saved: 10000 -> 2000 micro-USD) and refreshed RAG index",
        })?;
        const aud_check = audit.verifyTenantChain(tenant_incr)?;
        expect(aud_check.ok);
        expect_eq(aud_check.verified_events, 2 as usize);

        let aud_entries = audit.queryEvents(alloc, tenant_incr, AuditQuery { limit: 10 })?;
        defer aud_entries.deinit(alloc);
        expect_eq(aud_entries.events.items.len, 2 as usize);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "DCK1" + "RAG1" + "AVT1" + "AUD1" Zstd Archives into
// TieredMemoryPool ("AMS1") -> Cross-Tenant Isolation & Single-Bit
// ChecksumMismatch Detection -> Lossless Cold Restore to Brand-New Instances
// ============================================================================
test("Scenario 3: Multi-Tenant DCK1+RAG1+AVT1+AUD1 -> AMS1 Cold Hibernation -> Tamper & Isolation -> Lossless Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_alpha = "tenant-capread-alpha";
        const tenant_beta = "tenant-capread-beta";
        const doc_alpha_id = "kb/alpha_runbook.md";
        const doc_beta_id = "kb/beta_secret.md";
        const t0_i64: i64 = 1_796_200_000_000;

        const alpha_doc =
            "# Alpha CapRead Runbook\n\n" ++
            "## Auth Policy\n\n" ++
            "Alpha agents enforce OAuth PKCE S256 tokens with strict 15 minute rotation and hardware attestation.\n" ++
            "Every knowledge citation is cryptographically verified against FNV-1a64 and SHA-256 chunk anchors.\n\n" ++
            "## Hibernation Protocol\n\n" ++
            "Alpha cold hibernation packs DCK1, RAG1, AVT1, and AUD1 frames inside AMS1 tiered Zstd containers.\n" ++
            "Repeated operational telemetry line to verify high-ratio RFC 8878 Zstd archive compression.\n" ++
            "Repeated operational telemetry line to verify high-ratio RFC 8878 Zstd archive compression.\n" ++
            "Repeated operational telemetry line to verify high-ratio RFC 8878 Zstd archive compression.\n";

        const beta_doc =
            "# Beta Private Runbook\n\n" ++
            "## Confidential\n\n" ++
            "Beta tenant private knowledge base strictly isolated from Alpha tenant queries and archives.\n";

        let expected_avt_sha: [64]u8 = undefined;
        let expected_aud_head: [32]u8 = undefined;
        let expected_aud_events: usize = 0;
        let expected_alpha_chunks: usize = 0;
        let expected_chunk0_hash: u64 = 0;
        let expected_top_rrf: f32 = 0.0;
        let cold_frames: ColdFrameBatch = undefined;

        const q_alpha_vec = buildTopicEmbedding(1);

        // --------------------------------------------------------------------
        // Phase A: Live multi-tenant KB -> export DCK1/RAG1/AVT1/AUD1 -> AMS1
        // --------------------------------------------------------------------
        {
            let chunker_a = DocChunkerHub.initWithConfig(alloc, DocHubConfig { zstd_level: 3 })?;
            defer chunker_a.deinit();

            let rag_a = RagIndexHub.init(alloc);
            defer rag_a.deinit();

            let vault_a = ArtifactVault.initWithConfig(alloc, VaultConfig {
                compression_min_bytes: 128,
                compression_min_savings_bytes: 16,
                zstd_level: 3,
            })?;
            defer vault_a.deinit();

            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            const cfg = DocChunkConfig {
                format: DocFormat.Markdown,
                max_chunk_bytes: 320,
                min_chunk_bytes: 24,
                overlap_bytes: 0,
                preserve_code_blocks: true,
                preserve_tables: true,
                include_heading_prefix: true,
            };

            // 1. Seed ArtifactVault for alpha & beta
            let art_a = vault_a.putArtifact(alloc, PutArtifactInput {
                tenant_id: tenant_alpha,
                artifact_id: "art-alpha-runbook",
                filename: doc_alpha_id,
                content_type: "text/markdown",
                payload: alpha_doc,
                immutable: true,
                now_ms: t0_i64,
            })?;
            expected_avt_sha = art_a.sha256_hex;
            art_a.deinit();

            let art_b = vault_a.putArtifact(alloc, PutArtifactInput {
                tenant_id: tenant_beta,
                artifact_id: "art-beta-secret",
                filename: doc_beta_id,
                content_type: "text/markdown",
                payload: beta_doc,
                immutable: true,
                now_ms: t0_i64 + 10,
            })?;
            art_b.deinit();

            // Live cross-tenant artifact access MUST be blocked
            let live_avt_cross_blocked = false;
            * = vault_a.getArtifact(alloc, tenant_beta, "art-alpha-runbook", t0_i64 + 15) catch |e| {
                if (e == ArtifactVaultError.ArtifactNotFound) live_avt_cross_blocked = true;
            };
            expect(live_avt_cross_blocked);

            // 2. Seed DocChunkerHub + RagIndexHub for alpha & beta
            const rep_a = chunker_a.ingestDocument(tenant_alpha, doc_alpha_id, alpha_doc, cfg, t0_i64 + 20)?;
            expected_alpha_chunks = rep_a.total_chunks as usize;
            expect(expected_alpha_chunks >= 2);

            * = chunker_a.ingestDocument(tenant_beta, doc_beta_id, beta_doc, cfg, t0_i64 + 25)?;
            // Live cross-tenant chunk lookup MUST return null
            expect(chunker_a.getChunk(tenant_beta, doc_alpha_id, 0) == null);

            let ci: u32 = 0;
            while (ci < rep_a.total_chunks) {
                const c = chunker_a.getChunk(tenant_alpha, doc_alpha_id, ci).?;
                if (ci == 0) {
                    expected_chunk0_hash = c.anchor.content_hash;
                }
                const emb = classifyChunkEmbedding(c.text);
                * = rag_a.upsertChunk(DocumentChunk {
                    tenant_id: tenant_alpha,
                    doc_id: doc_alpha_id,
                    chunk_idx: ci,
                    namespace: "runbooks",
                    text: c.text,
                    embedding: &emb,
                })?;
                ci += 1;
            }

            // Baseline hybrid search on rag_a before hibernation
            let pre_hits = rag_a.searchHybrid(
                tenant_alpha,
                "OAuth PKCE S256 15 minute rotation hardware attestation",
                &q_alpha_vec,
                HybridSearchOptions {
                    namespace: "runbooks",
                    top_k: 2,
                    include_shared: false,
                },
                alloc,
            )?;
            defer pre_hits.deinit(alloc);
            expect(pre_hits.items.len >= 1);
            expect_eq(pre_hits.items[0].chunk_idx, 0 as u32);
            expected_top_rrf = pre_hits.items[0].rrf_score;

            // 3. Seed AuditTrailHub for alpha
            * = aud_a.recordEvent(tenant_alpha, AuditEventInput {
                ts_ms: t0_i64 + 50,
                category: AuditCategory.ToolExec,
                actor_id: "agent-capread-alpha",
                action: "kb.hibernate",
                summary: "Hibernating DCK1 + RAG1 + AVT1 + AUD1 into AMS1 cold frames",
            })?;
            const aud_v = aud_a.verifyTenantChain(tenant_alpha)?;
            expect(aud_v.ok);
            expected_aud_head = aud_v.head_hash;
            expected_aud_events = aud_v.verified_events;

            // 4. Export all 4 Zstd tenant archives: DCK1, RAG1, AVT1, AUD1
            const dck_archive = chunker_a.exportTenantArchive(alloc, tenant_alpha)?;
            defer alloc.free(dck_archive);
            expect(std.mem.eql(u8, dck_archive[0..4], DCK_MAGIC));
            const dck_hdr = inspectDckArchiveHeader(dck_archive)?;
            expect_eq(dck_hdr.doc_count, 1 as u32);
            expect(dck_hdr.compressed_len < dck_hdr.raw_len);

            const rag_archive = rag_a.exportTenantArchive(tenant_alpha, alloc)?;
            defer alloc.free(rag_archive);
            expect(std.mem.eql(u8, rag_archive[0..4], RAG_MAGIC));
            const rag_hdr = inspectRagArchiveHeader(rag_archive)?;
            expect_eq(rag_hdr.chunk_count, expected_alpha_chunks as u32);

            const avt_archive = vault_a.exportTenantArchive(alloc, tenant_alpha)?;
            defer alloc.free(avt_archive);
            expect(std.mem.eql(u8, avt_archive[0..4], AVT_MAGIC));
            * = inspectAvtArchiveHeader(avt_archive)?;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_alpha)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // 5. Store all 4 archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
                max_payload_bytes: 4 * 1024 * 1024,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = t0_i64 + 1_000;
            * = pool_a.put(tenant_alpha, "archive:dck1", dck_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_alpha, "archive:rag1", rag_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_alpha, "archive:avt1", avt_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_alpha, "archive:aud1", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant_alpha, "archive:dck1").? == MemoryTier.Hot);
            const warm_rep = pool_a.tick(t_put + 2_000)?;
            expect_eq(warm_rep.demoted_hot_to_warm, 4 as usize);
            const cold_rep = pool_a.tick(t_put + 10_000)?;
            expect_eq(cold_rep.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant_alpha), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_alpha)?;
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 4 as usize);
        let fi: usize = 0;
        while (fi < cold_frames.len()) {
            const fb = cold_frames.frames.items[fi].frame_bytes;
            expect(std.mem.eql(u8, fb[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(fb)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant_alpha));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Cross-tenant isolation + single-bit tamper + lossless restore
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // 1. Cross-tenant AMS1 hydration MUST be blocked with TenantMismatch
            let cross_ams_blocked = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_beta,
                cold_frames.frames.items[0].frame_bytes,
                t0_i64 + 20_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_ams_blocked = true;
            };
            expect(cross_ams_blocked);

            // 2. Single-bit flip in AMS1 frame -> MemorySyncError.ChecksumMismatch
            {
                let tampered_ams = alloc.dupe(u8, cold_frames.frames.items[0].frame_bytes) catch return error.OutOfMemory;
                defer alloc.free(tampered_ams);
                tampered_ams[tampered_ams.len - 1] ^= 0x01;

                let ams_tamper_caught = false;
                * = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_alpha,
                    tampered_ams,
                    t0_i64 + 20_005,
                ) catch |e| {
                    if (e == MemorySyncError.ChecksumMismatch) ams_tamper_caught = true;
                };
                expect(ams_tamper_caught);
            }

            // 3. Hydrate all 4 valid AMS1 frames into brand-new TieredMemoryPool
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_alpha,
                    cold_frames.frames.items[hi].frame_bytes,
                    t0_i64 + 20_010 + ((hi as i64) * 10),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let r_dck = pool_b.get(alloc, tenant_alpha, "archive:dck1", t0_i64 + 20_100)?;
            defer r_dck.deinit(alloc);
            let r_rag = pool_b.get(alloc, tenant_alpha, "archive:rag1", t0_i64 + 20_110)?;
            defer r_rag.deinit(alloc);
            let r_avt = pool_b.get(alloc, tenant_alpha, "archive:avt1", t0_i64 + 20_120)?;
            defer r_avt.deinit(alloc);
            let r_aud = pool_b.get(alloc, tenant_alpha, "archive:aud1", t0_i64 + 20_130)?;
            defer r_aud.deinit(alloc);

            // 4. Single-bit tamper detection across DCK1, RAG1, AVT1 -> ChecksumMismatch
            {
                let tampered_dck = alloc.dupe(u8, r_dck.payload) catch return error.OutOfMemory;
                defer alloc.free(tampered_dck);
                expect(tampered_dck.len > DCK_HEADER_SIZE);
                tampered_dck[tampered_dck.len - 1] ^= 0x01;
                expect(inspectDckArchiveHeader(tampered_dck) == DocChunkerError.ChecksumMismatch);
            }
            {
                let tampered_rag = alloc.dupe(u8, r_rag.payload) catch return error.OutOfMemory;
                defer alloc.free(tampered_rag);
                expect(tampered_rag.len > RAG_HEADER_SIZE);
                tampered_rag[RAG_HEADER_SIZE] ^= 0x01;
                expect(inspectRagArchiveHeader(tampered_rag) == RagError.ChecksumMismatch);
            }
            {
                let tampered_avt = alloc.dupe(u8, r_avt.payload) catch return error.OutOfMemory;
                defer alloc.free(tampered_avt);
                expect(tampered_avt.len > AVT_HEADER_SIZE);
                tampered_avt[AVT_HEADER_SIZE] ^= 0x01;
                let avt_tamper_caught = false;
                * = inspectAvtArchiveHeader(tampered_avt) catch |e| {
                    if (e == ArtifactVaultError.ChecksumMismatch) avt_tamper_caught = true;
                };
                expect(avt_tamper_caught);
            }

            // 5. Lossless cold restore into brand-new DocChunkerHub & verify citation continuity
            let chunker_b = DocChunkerHub.init(alloc);
            defer chunker_b.deinit();
            const dck_imp = chunker_b.importArchive(r_dck.payload)?;
            expect_eq(dck_imp.tenants_imported, 1 as usize);
            expect_eq(dck_imp.docs_imported, 1 as usize);
            expect_eq(chunker_b.chunkCount(), expected_alpha_chunks);
            expect(chunker_b.hasTenant(tenant_alpha));
            expect(!chunker_b.hasTenant(tenant_beta));

            const restored_c0 = chunker_b.getChunk(tenant_alpha, doc_alpha_id, 0).?;
            expect_eq(restored_c0.anchor.content_hash, expected_chunk0_hash);

            let post_ok = verifyCitationQuoteWithHeading(
                alloc,
                restored_c0,
                "OAuth PKCE S256 tokens with strict 15 minute rotation",
                expected_chunk0_hash,
                "Alpha CapRead Runbook > Auth Policy",
            )?;
            defer post_ok.deinit();
            expect(post_ok.verified);

            let post_fake = verifyCitationQuoteWithHeading(
                alloc,
                restored_c0,
                "OAuth PKCE tokens never expire",
                expected_chunk0_hash,
                "Alpha CapRead Runbook > Auth Policy",
            )?;
            defer post_fake.deinit();
            expect(!post_fake.verified);
            expect_eq(post_fake.reason, CitationFailureReason.QuoteNotFound);

            // 6. Lossless cold restore into brand-new RagIndexHub (with cross-tenant guard)
            let rag_b = RagIndexHub.init(alloc);
            defer rag_b.deinit();
            expect(rag_b.importTenantArchive(tenant_beta, r_rag.payload) == RagError.TenantMismatch);

            const rag_rep = rag_b.importTenantArchive(tenant_alpha, r_rag.payload)?;
            expect_eq(rag_rep.chunks_restored, expected_alpha_chunks);

            let post_hits = rag_b.searchHybrid(
                tenant_alpha,
                "OAuth PKCE S256 15 minute rotation hardware attestation",
                &q_alpha_vec,
                HybridSearchOptions {
                    namespace: "runbooks",
                    top_k: 2,
                    include_shared: false,
                },
                alloc,
            )?;
            defer post_hits.deinit(alloc);
            expect(post_hits.items.len >= 1);
            expect_eq(post_hits.items[0].chunk_idx, 0 as u32);
            expect(@abs(post_hits.items[0].rrf_score - expected_top_rrf) < 0.0001);

            // 7. Lossless cold restore into brand-new ArtifactVault
            let vault_b = ArtifactVault.init(alloc)?;
            defer vault_b.deinit();
            const avt_rep = vault_b.importArchive(r_avt.payload)?;
            expect_eq(avt_rep.tenants_imported, 1 as usize);
            expect_eq(avt_rep.artifacts_imported, 1 as usize);

            let restored_art = vault_b.getArtifact(alloc, tenant_alpha, "art-alpha-runbook", t0_i64 + 20_300)?;
            defer restored_art.deinit();
            expect(std.mem.eql(u8, restored_art.data, alpha_doc));
            expect(std.mem.eql(u8, &restored_art.meta.sha256_hex, &expected_avt_sha));

            // 8. Lossless cold restore into brand-new AuditTrailHub & seamless continuation
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            const aud_v_b = aud_b.importArchive(tenant_alpha, r_aud.payload, true)?;
            expect(aud_v_b.ok);
            expect_eq(aud_v_b.verified_events, expected_aud_events);
            expect(hashEql(aud_v_b.head_hash, expected_aud_head));

            // Append a post-restore audit event and verify chain stays unbroken
            * = aud_b.recordEvent(tenant_alpha, AuditEventInput {
                ts_ms: t0_i64 + 20_400,
                category: AuditCategory.ToolExec,
                actor_id: "agent-capread-alpha",
                action: "kb.restored_and_verified",
                summary: "Verified DCK1+RAG1+AVT1+AUD1 cold restore continuity with 0 leaks",
            })?;
            const aud_v_after = aud_b.verifyTenantChain(tenant_alpha)?;
            expect(aud_v_after.ok);
            expect_eq(aud_v_after.verified_events, expected_aud_events + 1);
        }
    }

    expect(gpa.deinit() == .ok);
});
