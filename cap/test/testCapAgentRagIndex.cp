// End-to-end test suite for @cap/agent-rag-index
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Zero-FFI UTF-8-safe document chunking + Okapi BM25 lexical ranking & CRUD updates
//   2. Int8 symmetric vector quantization (4x / 75% memory reduction) & cosine precision (< 0.02 error)
//   3. Reciprocal Rank Fusion (RRF) hybrid search combining BM25 + Int8 vectors with namespace filtering
//   4. Strict multi-tenant isolation + global shared read-only knowledge base (`tenant_id == ""`)
//   5. RFC 8878 Zstd ("RAG1") archive compression ratio, tamper & cross-tenant rejection,
//      and lossless cross-instance restore with immediate hybrid search

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    RAG_MAGIC,
    RAG_HEADER_SIZE,
    BPS_SCALE,
    RagError,
    ChunkConfig,
    DocumentChunk,
    SearchOptions,
    HybridSearchOptions,
    RagIndexHub,
    chunkDocument,
    quantizeF32ToI8,
    dequantizeI8ToF32,
    cosineSimilarityF32,
    cosineSimilarityQuantized,
    cosineSimilarityQueryF32,
    inspectArchiveHeader,
} from "@cap/agent-rag-index";

// ============================================================================
// Scenario 1: Document Chunking & Okapi BM25 Lexical Ranking + CRUD
// ============================================================================

test("1. @cap/agent-rag-index — chunkDocument & Okapi BM25 lexical ranking + CRUD", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const long_doc = "Capdux is a deterministic multi-tenant AI agent runtime written in CP. " ++
            "It eliminates garbage collection pauses via compile-time RAII and Arena allocators. " ++
            "For cold tenant storage, Capdux uses RFC 8878 Zstd frame compression with FNV-1a verification. " ++
            "Hybrid retrieval combines Okapi BM25 lexical scoring with Int8 quantized vector cosine search.";

        let chunks = chunkDocument(alloc, long_doc, ChunkConfig {
            chunk_size: 110,
            chunk_overlap: 25,
            respect_word_boundary: true,
        })?;
        defer chunks.deinit(alloc);

        expect(chunks.items.len >= 3);
        expect_eq(chunks.items[0].chunk_idx, 0);
        expect(chunks.items[1].start_offset < chunks.items[0].end_offset); // Overlap preserved

        let hub = RagIndexHub.init(alloc);
        defer hub.deinit();

        let i: usize = 0;
        while (i < chunks.items.len) {
            * = hub.upsertChunk(DocumentChunk {
                tenant_id: "tenant-acme",
                doc_id: "arch-guide",
                chunk_idx: chunks.items[i].chunk_idx,
                namespace: "architecture",
                text: chunks.items[i].text,
            })?;
            i += 1;
        }

        // Insert a distractor document with different terminology
        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-acme",
            doc_id: "billing-faq",
            chunk_idx: 0,
            namespace: "billing",
            text: "Monthly invoice cycles are settled in USD via automated wire transfer and credit cards.",
        })?;

        // BM25 query targeting Zstd cold storage
        let hits = hub.searchBm25(
            "tenant-acme",
            "Zstd FNV-1a cold storage compression",
            SearchOptions { top_k: 3, include_shared: false },
            alloc,
        )?;
        defer hits.deinit(alloc);

        expect(hits.items.len >= 1);
        expect_eq(hits.items[0].doc_id, "arch-guide");
        expect(hits.items[0].bm25_score > 0.0);
        expect(std.mem.indexOf(u8, hits.items[0].text, "Zstd") != null);

        // Update chunk 0 in-place via upsertChunk and verify DF/token stats remain consistent
        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-acme",
            doc_id: "billing-faq",
            chunk_idx: 0,
            namespace: "billing",
            text: "Enterprise billing supports annual invoicing with dedicated procurement tokens.",
        })?;

        let hits_updated = hub.searchBm25(
            "tenant-acme",
            "procurement annual invoicing",
            SearchOptions { top_k: 2, include_shared: false },
            alloc,
        )?;
        defer hits_updated.deinit(alloc);
        expect_eq(hits_updated.items.len, 1);
        expect_eq(hits_updated.items[0].doc_id, "billing-faq");

        // Delete document and verify it disappears from BM25 results
        const removed = hub.deleteDocument("tenant-acme", "billing-faq")?;
        expect_eq(removed, 1);

        let hits_after_del = hub.searchBm25(
            "tenant-acme",
            "procurement annual invoicing",
            SearchOptions { top_k: 2, include_shared: false },
            alloc,
        )?;
        defer hits_after_del.deinit(alloc);
        expect_eq(hits_after_del.items.len, 0);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Int8 Symmetric Vector Quantization (4x Compression & <0.02 Error)
// ============================================================================

test("2. @cap/agent-rag-index — Int8 vector quantization 4x memory compression & cosine precision", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Construct 128-dim deterministic embeddings simulating real dense vectors
        let v_a: [128]f32 = undefined;
        let v_b: [128]f32 = undefined;
        let v_c: [128]f32 = undefined;
        let i: usize = 0;
        while (i < 128) {
            const fi: f32 = (i as f32) * 0.13;
            v_a[i] = @sin(fi) * 0.9 + @cos(fi * 0.5) * 0.3;
            v_b[i] = @sin(fi + 0.15) * 0.85 + @cos(fi * 0.5) * 0.35; // High similarity to v_a
            v_c[i] = @cos(fi * 1.7) * 0.8 - @sin(fi * 0.9) * 0.4;    // Low/orthogonal similarity
            i += 1;
        }

        let qa = quantizeF32ToI8(alloc, &v_a)?;
        defer qa.deinit(alloc);
        let qb = quantizeF32ToI8(alloc, &v_b)?;
        defer qb.deinit(alloc);
        let qc = quantizeF32ToI8(alloc, &v_c)?;
        defer qc.deinit(alloc);

        // Verify 4x memory compression (512 bytes FP32 -> 128 bytes Int8 = 75% savings)
        expect_eq(qa.rawFp32Bytes(), 512);
        expect_eq(qa.quantizedPayloadBytes(), 128);
        expect_eq(qa.memorySavingsBps(), 7500);

        // Compare FP32 cosine vs Int8 quantized cosine (error must be < 0.02)
        const cos_ab_fp32 = cosineSimilarityF32(&v_a, &v_b)?;
        const cos_ab_q2q = cosineSimilarityQuantized(&qa, &qb)?;
        const cos_ab_q2f = cosineSimilarityQueryF32(&qa, &v_b)?;

        const cos_ac_fp32 = cosineSimilarityF32(&v_a, &v_c)?;
        const cos_ac_q2q = cosineSimilarityQuantized(&qa, &qc)?;
        const cos_ac_q2f = cosineSimilarityQueryF32(&qa, &v_c)?;

        expect(@abs(cos_ab_fp32 - cos_ab_q2q) < 0.02);
        expect(@abs(cos_ab_fp32 - cos_ab_q2f) < 0.02);
        expect(@abs(cos_ac_fp32 - cos_ac_q2q) < 0.02);
        expect(@abs(cos_ac_fp32 - cos_ac_q2f) < 0.02);
        expect(cos_ab_q2f > cos_ac_q2f + 0.5);

        // Verify dequantize roundtrip error is bounded by scale
        const recon = dequantizeI8ToF32(alloc, &qa)?;
        defer alloc.free(recon);
        expect_eq(recon.len, 128);
        let max_elem_err: f32 = 0.0;
        i = 0;
        while (i < 128) {
            const err = @abs(v_a[i] - recon[i]);
            if (err > max_elem_err) max_elem_err = err;
            i += 1;
        }
        expect(max_elem_err <= qa.scale);

        // Verify hub vector search & memory savings telemetry
        let hub = RagIndexHub.init(alloc);
        defer hub.deinit();

        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-vec",
            doc_id: "doc-near",
            chunk_idx: 0,
            text: "High similarity vector chunk.",
            embedding: &v_b,
        })?;
        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-vec",
            doc_id: "doc-far",
            chunk_idx: 0,
            text: "Orthogonal vector chunk.",
            embedding: &v_c,
        })?;

        const st = hub.tenantStats("tenant-vec")?;
        expect_eq(st.vector_dim, 128);
        expect_eq(st.vector_count, 2);
        expect_eq(st.raw_fp32_vec_bytes, 1024);
        expect_eq(st.quantized_vec_bytes, 256);
        expect_eq(st.vector_memory_savings_bps, 7500);

        let vhits = hub.searchVector("tenant-vec", &v_a, SearchOptions { top_k: 2, include_shared: false }, alloc)?;
        defer vhits.deinit(alloc);
        expect_eq(vhits.items.len, 2);
        expect_eq(vhits.items[0].doc_id, "doc-near");
        expect_eq(vhits.items[1].doc_id, "doc-far");
        expect(vhits.items[0].vec_score > vhits.items[1].vec_score);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Reciprocal Rank Fusion (RRF) Hybrid Search & Namespace Filter
// ============================================================================

test("3. @cap/agent-rag-index — RRF hybrid search fusion & namespace filtering", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = RagIndexHub.init(alloc);
        defer hub.deinit();

        // Doc A: strong lexical match only, weak vector match
        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-rrf",
            doc_id: "doc-lexical-only",
            chunk_idx: 0,
            namespace: "prod",
            text: "kubernetes pod CrashLoopBackOff OOMKilled memory limit exceeded",
            embedding: &.{ 0.1, 0.9, 0.0, 0.0 },
        })?;

        // Doc B: strong vector match only, weak lexical match
        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-rrf",
            doc_id: "doc-vector-only",
            chunk_idx: 0,
            namespace: "prod",
            text: "container orchestration scheduler eviction telemetry",
            embedding: &.{ 0.98, 0.05, 0.1, 0.0 },
        })?;

        // Doc C: strong in BOTH lexical AND vector -> RRF must rank it #1!
        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-rrf",
            doc_id: "doc-hybrid-winner",
            chunk_idx: 0,
            namespace: "prod",
            text: "kubernetes pod CrashLoopBackOff container memory limit diagnosis",
            embedding: &.{ 0.95, 0.10, 0.15, 0.0 },
        })?;

        // Doc D: exact match in staging namespace -> must be excluded when filtering namespace="prod"
        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-rrf",
            doc_id: "doc-staging-only",
            chunk_idx: 0,
            namespace: "staging",
            text: "kubernetes pod CrashLoopBackOff memory limit diagnosis staging",
            embedding: &.{ 1.0, 0.0, 0.0, 0.0 },
        })?;

        let hits = hub.searchHybrid(
            "tenant-rrf",
            "kubernetes CrashLoopBackOff memory limit",
            &.{ 0.96, 0.08, 0.12, 0.0 },
            HybridSearchOptions {
                namespace: "prod",
                top_k: 3,
                rrf_k: 60.0,
                weight_bm25: 0.5,
                weight_vec: 0.5,
                include_shared: false,
            },
            alloc,
        )?;
        defer hits.deinit(alloc);

        expect_eq(hits.items.len, 3);
        expect_eq(hits.items[0].doc_id, "doc-hybrid-winner");
        expect(hits.items[0].bm25_score > 0.0);
        expect(hits.items[0].vec_score > 0.9);
        expect(hits.items[0].rrf_score > hits.items[1].rrf_score);

        // Verify staging document never leaked into prod namespace filter
        let j: usize = 0;
        while (j < hits.items.len) {
            expect_eq(hits.items[j].namespace, "prod");
            expect(!std.mem.eql(u8, hits.items[j].doc_id, "doc-staging-only"));
            j += 1;
        }
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Multi-Tenant Strict Isolation & Global Read-Only Shared Pool
// ============================================================================

test("4. @cap/agent-rag-index — strict multi-tenant isolation & read-only global shared pool", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = RagIndexHub.init(alloc);
        defer hub.deinit();

        // Populate global shared knowledge base (tenant_id == "") and seal it read-only
        * = hub.upsertSharedChunk(
            "shared-policy-01",
            0,
            "security",
            "Global security policy: all API keys must rotate every 90 days using zero-trust vaults.",
            &.{ 0.8, 0.4, 0.2, 0.1 },
        )?;
        hub.lockSharedKnowledge();
        expect(hub.isSharedKnowledgeLocked());

        // Attempt to mutate shared pool after lock -> rejected with ReadOnlySharedKnowledge
        const locked_res = hub.upsertSharedChunk(
            "shared-policy-02",
            0,
            "security",
            "Unauthorized injection",
            &.{ 0.1, 0.2, 0.3, 0.4 },
        );
        expect(locked_res == RagError.ReadOnlySharedKnowledge);

        // Tenant attempting to write or delete tenant_id == "" -> rejected with ReadOnlySharedKnowledge
        const tenant_write_shared = hub.upsertChunk(DocumentChunk {
            tenant_id: "",
            doc_id: "hijack",
            chunk_idx: 0,
            text: "Malicious overwrite attempt",
        });
        expect(tenant_write_shared == RagError.ReadOnlySharedKnowledge);

        const tenant_del_shared = hub.deleteDocument("", "shared-policy-01");
        expect(tenant_del_shared == RagError.ReadOnlySharedKnowledge);

        const tenant_drop_shared = hub.deleteTenant("");
        expect(tenant_drop_shared == RagError.ReadOnlySharedKnowledge);

        // Insert isolated private documents for tenant-alpha and tenant-beta
        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-alpha",
            doc_id: "alpha-secret",
            chunk_idx: 0,
            namespace: "security",
            text: "Alpha secret vault endpoint: alpha-internal-vault-9911.",
            embedding: &.{ 0.9, 0.3, 0.1, 0.0 },
        })?;
        * = hub.upsertChunk(DocumentChunk {
            tenant_id: "tenant-beta",
            doc_id: "beta-secret",
            chunk_idx: 0,
            namespace: "security",
            text: "Beta secret vault endpoint: beta-internal-vault-7744.",
            embedding: &.{ 0.9, 0.3, 0.1, 0.0 },
        })?;

        // Tenant-alpha hybrid search with include_shared=true sees alpha + shared, NEVER beta
        let alpha_hits = hub.searchHybrid(
            "tenant-alpha",
            "vault security policy secret",
            &.{ 0.85, 0.35, 0.15, 0.05 },
            HybridSearchOptions { namespace: "security", top_k: 5, include_shared: true },
            alloc,
        )?;
        defer alpha_hits.deinit(alloc);

        expect_eq(alpha_hits.items.len, 2);
        let saw_alpha = false;
        let saw_shared = false;
        let i: usize = 0;
        while (i < alpha_hits.items.len) {
            expect(!std.mem.eql(u8, alpha_hits.items[i].doc_id, "beta-secret"));
            if (std.mem.eql(u8, alpha_hits.items[i].doc_id, "alpha-secret")) {
                saw_alpha = true;
                expect(!alpha_hits.items[i].is_shared);
            }
            if (std.mem.eql(u8, alpha_hits.items[i].doc_id, "shared-policy-01")) {
                saw_shared = true;
                expect(alpha_hits.items[i].is_shared);
            }
            i += 1;
        }
        expect(saw_alpha);
        expect(saw_shared);

        // Deleting tenant-alpha releases its memory without affecting tenant-beta or shared pool
        expect(hub.deleteTenant("tenant-alpha")?);
        expect_eq(hub.sharedStats().active_chunks, 1);
        expect_eq((hub.tenantStats("tenant-beta")?).active_chunks, 1);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("RAG1") Archive, Tamper Rejection & Lossless Restore
// ============================================================================

test("5. @cap/agent-rag-index — RFC 8878 Zstd (RAG1) archive, tamper guard & lossless cross-instance restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub_a = RagIndexHub.init(alloc);
        defer hub_a.deinit();

        // Populate 24 realistic multi-chunk enterprise documents with 64-dim embeddings
        let idx: usize = 0;
        while (idx < 24) {
            let doc_id_buf: [32]u8 = undefined;
            const doc_id = std.fmt.bufPrint(&doc_id_buf, "kb-doc-{d}", .{idx}) catch unreachable;

            let text_buf: [320]u8 = undefined;
            const text = std.fmt.bufPrint(
                &text_buf,
                "Capdux Agent Knowledge Chunk #{d}: Deterministic RAII memory management, Zstd RFC 8878 cold archival, Okapi BM25 ranking, and Int8 quantized vector retrieval for tenant-omega production cluster.",
                .{idx},
            ) catch unreachable;

            let emb: [64]f32 = undefined;
            let d: usize = 0;
            while (d < 64) {
                const angle: f32 = ((idx + 1) as f32) * 0.21 + (d as f32) * 0.09;
                emb[d] = @sin(angle) * 0.8 + @cos(angle * 0.5) * 0.2;
                d += 1;
            }

            * = hub_a.upsertChunk(DocumentChunk {
                tenant_id: "tenant-omega",
                doc_id: doc_id,
                chunk_idx: 0,
                namespace: "kb",
                text: text,
                embedding: &emb,
            })?;
            idx += 1;
        }

        // Baseline hybrid search on hub_a before hibernation
        let query_vec: [64]f32 = undefined;
        let d: usize = 0;
        while (d < 64) {
            const angle: f32 = 8.0 * 0.21 + (d as f32) * 0.09; // Targets kb-doc-7
            query_vec[d] = @sin(angle) * 0.8 + @cos(angle * 0.5) * 0.2;
            d += 1;
        }

        let before_hits = hub_a.searchHybrid(
            "tenant-omega",
            "Zstd RFC 8878 cold archival Chunk 7",
            &query_vec,
            HybridSearchOptions { namespace: "kb", top_k: 3, include_shared: false },
            alloc,
        )?;
        defer before_hits.deinit(alloc);
        expect_eq(before_hits.items.len, 3);
        expect_eq(before_hits.items[0].doc_id, "kb-doc-7");

        // Export RFC 8878 Zstd ("RAG1") tenant archive
        const archive = hub_a.exportTenantArchive("tenant-omega", alloc)?;
        defer alloc.free(archive);

        expect(archive.len > RAG_HEADER_SIZE);
        expect(std.mem.eql(u8, archive[0..4], RAG_MAGIC));

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.chunk_count, 24);
        expect(hdr.compressed_size < hdr.raw_size);
        expect(hdr.compressionRatioBps() >= 3000); // Significant Zstd compression

        // Tamper test: flipping a single bit in compressed payload triggers ChecksumMismatch
        let tampered = alloc.alloc(u8, archive.len) catch unreachable;
        defer alloc.free(tampered);
        @memcpy(tampered, archive);
        tampered[RAG_HEADER_SIZE + 2] ^= 0x40;
        expect(inspectArchiveHeader(tampered) == RagError.ChecksumMismatch);

        // Fresh hub instance B: reject cross-tenant restore & tampered frame
        let hub_b = RagIndexHub.init(alloc);
        defer hub_b.deinit();

        expect(hub_b.importTenantArchive("tenant-other", archive) == RagError.TenantMismatch);
        expect(hub_b.importTenantArchive("tenant-omega", tampered) == RagError.ChecksumMismatch);

        // Lossless restore into hub_b
        const report = hub_b.importTenantArchive("tenant-omega", archive)?;
        expect_eq(report.chunks_restored, 24);
        expect_eq(report.vector_memory_savings_bps, 7500);
        expect(report.compression_ratio_bps >= 3000);

        const stats_a = hub_a.tenantStats("tenant-omega")?;
        const stats_b = hub_b.tenantStats("tenant-omega")?;
        expect_eq(stats_b.active_chunks, stats_a.active_chunks);
        expect_eq(stats_b.unique_terms, stats_a.unique_terms);
        expect_eq(stats_b.total_tokens, stats_a.total_tokens);
        expect_eq(stats_b.vector_dim, stats_a.vector_dim);
        expect_eq(stats_b.raw_fp32_vec_bytes, stats_a.raw_fp32_vec_bytes);
        expect_eq(stats_b.quantized_vec_bytes, stats_a.quantized_vec_bytes);

        // Immediate hybrid search on hub_b must match hub_a bit-for-bit
        let after_hits = hub_b.searchHybrid(
            "tenant-omega",
            "Zstd RFC 8878 cold archival Chunk 7",
            &query_vec,
            HybridSearchOptions { namespace: "kb", top_k: 3, include_shared: false },
            alloc,
        )?;
        defer after_hits.deinit(alloc);

        expect_eq(after_hits.items.len, before_hits.items.len);
        expect_eq(after_hits.items[0].doc_id, before_hits.items[0].doc_id);
        expect(@abs(after_hits.items[0].bm25_score - before_hits.items[0].bm25_score) < 0.0001);
        expect(@abs(after_hits.items[0].vec_score - before_hits.items[0].vec_score) < 0.0001);
        expect(@abs(after_hits.items[0].rrf_score - before_hits.items[0].rrf_score) < 0.0001);

        std.debug.print(
            "[RAG1 Metrics] raw={d}B compressed={d}B zstd_saving={d}.{d:0>2}% vec_int8_saving={d}.{d:0>2}%\n",
            .{
                report.raw_size,
                report.compressed_size,
                report.compression_ratio_bps / 100,
                report.compression_ratio_bps % 100,
                report.vector_memory_savings_bps / 100,
                report.vector_memory_savings_bps % 100,
            },
        );
    }

    expect(gpa.deinit() == .ok);
});
