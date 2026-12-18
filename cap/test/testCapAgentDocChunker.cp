// Comprehensive end-to-end test suite for @cap/agent-doc-chunker
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Markdown heading breadcrumb inheritance (`Guide > Auth > OAuth`), atomic fenced code blocks
//      & Markdown tables never split mid-fence/mid-row, and CJK/Emoji UTF-8 boundary safety
//   2. Code format splitting on function/struct/class/def boundaries with exact `line_start..line_end`
//      and symbol extraction, Prose sliding-window overlap with UTF-8 safety, and JsonLines record boundaries
//   3. `diffDocumentChunks` & `DocChunkerHub.ingestDocument` incremental re-indexing: modifying 1 section
//      reuses all unchanged chunks and reports embedding savings ratio
//   4. `verifyCitationQuote` exact anti-hallucination verification (authentic quotes pass with exact byte/line
//      location; altered/fabricated quotes and stale hashes rejected) plus strict multi-tenant isolation
//   5. RFC 8878 Zstd ("DCK1") archive compression, single-bit tamper detection (`ChecksumMismatch`),
//      full & single-tenant export, cross-instance lossless cold restore & real compression ratio output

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
    ChunkConfig,
    HubConfig,
    DocChunkerHub,
    chunkDocument,
    diffDocumentChunks,
    verifyCitationQuote,
    verifyCitationQuoteWithHeading,
    inspectArchiveHeader,
    isValidUtf8Slice,
    detectDocFormat,
    computeFnv1a64,
    digestToHex,
} from "@cap/agent-doc-chunker";

// ============================================================================
// Scenario 1: Markdown Heading Breadcrumbs, Atomic Code/Tables & CJK UTF-8 Safety
// ============================================================================

test("1. @cap/agent-doc-chunker — Markdown breadcrumbs, atomic code/table & CJK UTF-8 safety", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        const md_doc =
            "# Guide\n" ++
            "\n" ++
            "Welcome to the CapRead multi-tenant ingestion guide.\n" ++
            "\n" ++
            "## Auth\n" ++
            "\n" ++
            "### OAuth\n" ++
            "\n" ++
            "All agents must authenticate using PKCE S256 tokens before accessing tenant knowledge bases.\n" ++
            "\n" ++
            "```cp\n" ++
            "pub fn verifyToken(token: []const u8): bool {\n" ++
            "    if (token.len < 32) { return false; }\n" ++
            "    return true;\n" ++
            "}\n" ++
            "```\n" ++
            "\n" ++
            "| Role | Scope | RateLimit |\n" ++
            "| --- | --- | ---: |\n" ++
            "| reader | kb:read | 600 |\n" ++
            "| writer | kb:write | 120 |\n" ++
            "| admin | kb:all | 60 |\n" ++
            "\n" ++
            "## 中文多字节边界测试\n" ++
            "\n" ++
            "人工智能代理在处理多租户知识库文档时，必须保证中文汉字与表情符号🚀🔥不会被分块器从多字节序列中间劈断。每个分块都携带精确的字节偏移与行号锚点，以便溯源核验！这是第二句用于触发分块切分的长中文测试文本，确保切分后每一段都是合法的UTF-8字符串。\n";

        const cfg = ChunkConfig {
            format: DocFormat.Markdown,
            max_chunk_bytes: 160,
            min_chunk_bytes: 32,
            overlap_bytes: 0,
            preserve_code_blocks: true,
            preserve_tables: true,
            include_heading_prefix: true,
        };

        let res = chunkDocument(alloc, "docs/guide.md", md_doc, cfg)?;
        defer res.deinit();

        expect(res.chunks.len >= 5);
        expect_eq(detectDocFormat("docs/guide.md", md_doc), DocFormat.Markdown);

        let saw_oauth_prose = false;
        let saw_atomic_code = false;
        let saw_atomic_table = false;
        let saw_cjk_chunks: usize = 0;

        let i: usize = 0;
        while (i < res.chunks.len) {
            const c = &res.chunks[i];
            // Every chunk must be valid UTF-8 (no split CJK/Emoji bytes)
            expect(isValidUtf8Slice(c.text));
            expect(c.anchor.line_start >= 1);
            expect(c.anchor.line_end >= c.anchor.line_start);
            expect(c.anchor.byte_end > c.anchor.byte_start);
            expect_eq(c.anchor.content_hash, computeFnv1a64(c.text));

            if (std.mem.eql(u8, c.anchor.heading_path, "Guide > Auth > OAuth")) {
                if (c.kind == ChunkKind.MarkdownSection) {
                    saw_oauth_prose = true;
                    expect(std.mem.startsWith(u8, c.text, "[Guide > Auth > OAuth]\n"));
                } else if (c.kind == ChunkKind.MarkdownCodeBlock) {
                    saw_atomic_code = true;
                    // Entire fenced code block preserved intact
                    expect(std.mem.indexOf(u8, c.text, "```cp") != null);
                    expect(std.mem.indexOf(u8, c.text, "verifyToken") != null);
                    expect(std.mem.indexOf(u8, c.text, "return true;") != null);
                    // Must contain both opening and closing fences
                    const first_fence = std.mem.indexOf(u8, c.text, "```").?;
                    const second_fence = std.mem.indexOfPos(u8, c.text, first_fence + 3, "```");
                    expect(second_fence != null);
                } else if (c.kind == ChunkKind.MarkdownTable) {
                    saw_atomic_table = true;
                    // All rows preserved intact
                    expect(std.mem.indexOf(u8, c.text, "| Role | Scope | RateLimit |") != null);
                    expect(std.mem.indexOf(u8, c.text, "| reader | kb:read | 600 |") != null);
                    expect(std.mem.indexOf(u8, c.text, "| admin | kb:all | 60 |") != null);
                }
            }

            if (std.mem.eql(u8, c.anchor.heading_path, "Guide > 中文多字节边界测试")) {
                saw_cjk_chunks += 1;
            }
            i += 1;
        }

        expect(saw_oauth_prose);
        expect(saw_atomic_code);
        expect(saw_atomic_table);
        expect(saw_cjk_chunks >= 2);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Code Symbol/Line Chunking, Prose Overlap & JsonLines Boundaries
// ============================================================================

test("2. @cap/agent-doc-chunker — Code symbols/lines, Prose overlap & JsonLines boundaries", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        // 2a. Code format
        const code_src =
            "const std = @import(\"std\");\n" ++
            "\n" ++
            "// Represents an authenticated session\n" ++
            "pub struct Session {\n" ++
            "    id: u64,\n" ++
            "    active: bool,\n" ++
            "}\n" ++
            "\n" ++
            "// Validates session status\n" ++
            "pub fn isSessionValid(s: Session): bool {\n" ++
            "    return s.active && s.id > 0;\n" ++
            "}\n" ++
            "\n" ++
            "def compute_score(x, y):\n" ++
            "    return x * 2 + y\n";

        let code_res = chunkDocument(alloc, "src/session.cp", code_src, ChunkConfig {
            format: DocFormat.Code,
            max_chunk_bytes: 512,
            min_chunk_bytes: 16,
            overlap_bytes: 0,
        })?;
        defer code_res.deinit();

        expect(code_res.chunks.len >= 3);
        let saw_session_struct = false;
        let saw_valid_fn = false;
        let saw_py_def = false;

        let i: usize = 0;
        while (i < code_res.chunks.len) {
            const c = &code_res.chunks[i];
            if (std.mem.eql(u8, c.anchor.symbol_name, "Session")) {
                saw_session_struct = true;
                expect_eq(c.kind, ChunkKind.CodeSymbol);
                expect_eq(c.anchor.line_start, 3);
                expect_eq(c.anchor.line_end, 7);
            } else if (std.mem.eql(u8, c.anchor.symbol_name, "isSessionValid")) {
                saw_valid_fn = true;
                expect_eq(c.kind, ChunkKind.CodeSymbol);
                expect_eq(c.anchor.line_start, 9);
                expect_eq(c.anchor.line_end, 12);
            } else if (std.mem.eql(u8, c.anchor.symbol_name, "compute_score")) {
                saw_py_def = true;
                expect_eq(c.anchor.line_start, 14);
                expect_eq(c.anchor.line_end, 15);
            }
            i += 1;
        }
        expect(saw_session_struct);
        expect(saw_valid_fn);
        expect(saw_py_def);

        // 2b. Prose format with sliding window overlap & CJK/Emoji safety
        const prose_src =
            "First sentence explains deterministic RAII memory management in CP language. " ++
            "Second sentence describes multi-tenant isolation for enterprise knowledge bases. " ++
            "Third sentence introduces zero-FFI Zstd cold archive compression with dual checksums. " ++
            "第四句验证滑动窗口重叠切分时的中文与表情符号🎯安全边界。第五句确保所有分块都能通过UTF-8完整性校验。";

        let prose_res = chunkDocument(alloc, "notes/prose.txt", prose_src, ChunkConfig {
            format: DocFormat.Prose,
            max_chunk_bytes: 120,
            min_chunk_bytes: 32,
            overlap_bytes: 32,
        })?;
        defer prose_res.deinit();

        expect(prose_res.chunks.len >= 3);
        let overlap_confirmed = false;
        let pi: usize = 0;
        while (pi < prose_res.chunks.len) {
            expect(isValidUtf8Slice(prose_res.chunks[pi].text));
            expect_eq(prose_res.chunks[pi].kind, ChunkKind.ProseParagraph);
            if (pi > 0) {
                // Verify sliding window overlap: next chunk starts before previous chunk ended
                if (prose_res.chunks[pi].anchor.byte_start < prose_res.chunks[pi - 1].anchor.byte_end) {
                    overlap_confirmed = true;
                }
            }
            pi += 1;
        }
        expect(overlap_confirmed);

        // 2c. JsonLines format: strict record boundary preservation
        const jsonl_src =
            "{\"id\":1,\"event\":\"login\",\"user\":\"alice\"}\n" ++
            "{\"id\":2,\"event\":\"query\",\"user\":\"bob\",\"tokens\":128}\n" ++
            "{\"id\":3,\"event\":\"ingest\",\"user\":\"carol\",\"chunks\":14}\n" ++
            "{\"id\":4,\"event\":\"archive\",\"user\":\"dave\",\"ratio\":0.32}\n";

        let jsonl_res = chunkDocument(alloc, "logs/events.jsonl", jsonl_src, ChunkConfig {
            format: DocFormat.JsonLines,
            max_chunk_bytes: 110,
            min_chunk_bytes: 16,
            overlap_bytes: 0,
        })?;
        defer jsonl_res.deinit();

        expect(jsonl_res.chunks.len >= 2);
        let ji: usize = 0;
        while (ji < jsonl_res.chunks.len) {
            const txt = jsonl_res.chunks[ji].text;
            expect_eq(jsonl_res.chunks[ji].kind, ChunkKind.JsonRecordBatch);
            // Every chunk must start with '{' and end with '}' (no bisected JSON record)
            expect_eq(txt[0], '{');
            expect_eq(txt[txt.len - 1], '}');
            ji += 1;
        }
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Content-Hash Incremental Diff & Re-Indexing Embedding Savings
// ============================================================================

test("3. @cap/agent-doc-chunker — diffDocumentChunks incremental re-indexing & embedding savings", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        const doc_v1 =
            "# Manual\n\n" ++
            "## Section 1\nSection one explains system architecture and core actor scheduling.\n\n" ++
            "## Section 2\nSection two details zero-copy tensor transfer across isolated agents.\n\n" ++
            "## Section 3\nSection three covers OAuth2 PKCE authentication and key rotation.\n\n" ++
            "## Section 4\nSection four outlines Zstd cold hibernation archive framing.\n\n" ++
            "## Section 5\nSection five provides troubleshooting playbooks for production ops.\n";

        // Only Section 3 is modified; Sections 1, 2, 4, 5 are completely unchanged
        const doc_v2 =
            "# Manual\n\n" ++
            "## Section 1\nSection one explains system architecture and core actor scheduling.\n\n" ++
            "## Section 2\nSection two details zero-copy tensor transfer across isolated agents.\n\n" ++
            "## Section 3\nSection three now supports Device Code Flow and hardware passkeys.\n\n" ++
            "## Section 4\nSection four outlines Zstd cold hibernation archive framing.\n\n" ++
            "## Section 5\nSection five provides troubleshooting playbooks for production ops.\n";

        const cfg = ChunkConfig {
            format: DocFormat.Markdown,
            max_chunk_bytes: 256,
            min_chunk_bytes: 32,
            overlap_bytes: 0,
        };

        let r1 = chunkDocument(alloc, "manual.md", doc_v1, cfg)?;
        defer r1.deinit();
        let r2 = chunkDocument(alloc, "manual.md", doc_v2, cfg)?;
        defer r2.deinit();

        expect_eq(r1.chunks.len, 5);
        expect_eq(r2.chunks.len, 5);

        let diff = diffDocumentChunks(alloc, r1.chunks, r2.chunks)?;
        defer diff.deinit();

        expect_eq(diff.unchanged_count, 4);
        expect_eq(diff.added_count, 1);
        expect_eq(diff.removed_count, 1);
        // 4/5 unchanged = 8000 bps (80.0% embedding compute saved)
        expect_eq(diff.embeddingSavingsBps(), 8000);

        // Verify incremental update through DocChunkerHub as well
        let hub = DocChunkerHub.init(alloc);
        defer hub.deinit();

        const rep1 = hub.ingestDocument("tenant-alpha", "manual.md", doc_v1, cfg, 1_700_000_000)?;
        expect(!rep1.is_update);
        expect_eq(rep1.version, 1);
        expect_eq(rep1.total_chunks, 5);
        expect_eq(rep1.added_chunks, 5);

        const rep2 = hub.ingestDocument("tenant-alpha", "manual.md", doc_v2, cfg, 1_700_001_000)?;
        expect(rep2.is_update);
        expect_eq(rep2.version, 2);
        expect_eq(rep2.unchanged_chunks, 4);
        expect_eq(rep2.added_chunks, 1);
        expect_eq(rep2.removed_chunks, 1);
        expect_eq(rep2.embedding_savings_bps, 8000);

        const stats = hub.getTenantStats("tenant-alpha")?;
        expect_eq(stats.doc_count, 1);
        expect_eq(stats.chunk_count, 5);
        expect_eq(stats.total_ingests, 2);
        expect_eq(stats.total_reused_chunks, 4);
        expect_eq(stats.total_embedded_chunks, 6);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Verifiable Anti-Hallucination Citation Anchors & Tenant Isolation
// ============================================================================

test("4. @cap/agent-doc-chunker — verifyCitationQuote anti-hallucination & multi-tenant isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = DocChunkerHub.init(alloc);
        defer hub.deinit();

        const acme_doc =
            "# Security Policy\n\n" ++
            "## Token Lifetime\n" ++
            "Access tokens expire after 15 minutes and refresh tokens rotate on every use.\n" ++
            "Revoked sessions are rejected within 50 milliseconds.\n";

        const beta_doc =
            "# Billing FAQ\n\n" ++
            "Invoices are settled monthly in USD with 128-bit micro-USD precision.\n";

        const cfg = ChunkConfig {
            format: DocFormat.Markdown,
            max_chunk_bytes: 512,
            min_chunk_bytes: 16,
            overlap_bytes: 0,
        };

        * = hub.ingestDocument("acme", "policy.md", acme_doc, cfg, 1000)?;
        * = hub.ingestDocument("beta", "billing.md", beta_doc, cfg, 2000)?;

        const chunk0 = hub.getChunk("acme", "policy.md", 0).?;
        const expected_hash = chunk0.anchor.content_hash;
        const hex = digestToHex(chunk0.anchor.sha256_digest);
        expect_eq(hex.len, 64);

        // 1. Authentic quote passes with exact line numbers & heading breadcrumb
        let ok_res = hub.verifyCitationQuote(
            alloc,
            "acme",
            "policy.md",
            0,
            "Access tokens expire after 15 minutes",
            expected_hash,
        )?;
        defer ok_res.deinit();
        expect(ok_res.verified);
        expect_eq(ok_res.reason, CitationFailureReason.None);
        expect_eq(ok_res.matched_line_start, 4);
        expect_eq(ok_res.matched_line_end, 4);
        expect(std.mem.eql(u8, ok_res.heading_path, "Security Policy > Token Lifetime"));

        // 2. Altered/hallucinated quote is rejected
        let fake_res = hub.verifyCitationQuote(
            alloc,
            "acme",
            "policy.md",
            0,
            "Access tokens expire after 24 hours",
            expected_hash,
        )?;
        defer fake_res.deinit();
        expect(!fake_res.verified);
        expect_eq(fake_res.reason, CitationFailureReason.QuoteNotFound);

        // 3. Stale content hash is rejected
        let stale_res = hub.verifyCitationQuote(
            alloc,
            "acme",
            "policy.md",
            0,
            "Access tokens expire after 15 minutes",
            expected_hash ^ 1,
        )?;
        defer stale_res.deinit();
        expect(!stale_res.verified);
        expect_eq(stale_res.reason, CitationFailureReason.HashMismatch);

        // 4. Cross-tenant isolation: tenant "beta" cannot verify or read "acme" doc
        let cross_res = hub.verifyCitationQuote(
            alloc,
            "beta",
            "policy.md",
            0,
            "Access tokens expire after 15 minutes",
            0,
        )?;
        defer cross_res.deinit();
        expect(!cross_res.verified);
        expect_eq(cross_res.reason, CitationFailureReason.DocumentNotFound);
        expect(hub.getChunk("beta", "policy.md", 0) == null);

        // 5. Direct standalone heading-checked verification
        let h_fail = verifyCitationQuoteWithHeading(
            alloc,
            chunk0,
            "Revoked sessions are rejected",
            expected_hash,
            "Wrong > Heading",
        )?;
        defer h_fail.deinit();
        expect(!h_fail.verified);
        expect_eq(h_fail.reason, CitationFailureReason.HeadingPathMismatch);

        const m = hub.getMetrics();
        expect_eq(m.total_citation_checks, 4);
        expect_eq(m.total_citation_passed, 1);
        expect_eq(m.total_citation_rejected, 3);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("DCK1") Archive, Tamper Detection & Cold Restore
// ============================================================================

test("5. @cap/agent-doc-chunker — DCK1 Zstd archive, single-bit tamper detection & lossless restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = DocChunkerHub.initWithConfig(alloc, HubConfig {
            zstd_level: 3,
        })?;
        defer hub.deinit();

        const cfg_md = ChunkConfig {
            format: DocFormat.Markdown,
            max_chunk_bytes: 384,
            min_chunk_bytes: 32,
            overlap_bytes: 0,
        };

        // Populate realistic multi-tenant knowledge base documents
        const kb_doc =
            "# CapClaw Platform Architecture\n\n" ++
            "## Multi-Tenant Isolation\n" ++
            "Every tenant operates inside an isolated namespace with deterministic RAII memory cleanup and zero cross-tenant leakage. " ++
            "Chunk anchors record exact byte offsets, line ranges, heading breadcrumbs, FNV-1a64 hashes, and SHA-256 digests.\n\n" ++
            "## Incremental Embedding Deduplication\n" ++
            "When a document is edited, unchanged chunks are matched by content hash so upstream vector pipelines avoid redundant embedding calls, " ++
            "saving 80-95% compute cost on large technical manuals and code repositories.\n\n" ++
            "## Cold Hibernation Archive\n" ++
            "Inactive tenant knowledge bases are serialized into 36-byte DCK1 self-verifying Zstd frames with dual FNV-1a64 integrity protection.\n";

        let d_idx: usize = 0;
        while (d_idx < 6) {
            let id_buf: [32]u8 = undefined;
            const doc_id = std.fmt.bufPrint(&id_buf, "docs/arch_{d}.md", .{d_idx}) catch unreachable;
            * = hub.ingestDocument("tenant-one", doc_id, kb_doc, cfg_md, 1_700_000_000 + @as(i64, @intCast(d_idx)))?;
            d_idx += 1;
        }
        * = hub.ingestDocument("tenant-two", "docs/only_two.md", kb_doc, cfg_md, 1_700_000_999)?;

        // Render Markdown operational report
        const md_report = hub.renderMarkdownReport(alloc)?;
        defer alloc.free(md_report);
        expect(std.mem.indexOf(u8, md_report, "# DocChunkerHub Report") != null);
        expect(std.mem.indexOf(u8, md_report, "tenant-one") != null);

        // 1. Export full DCK1 Zstd archive
        const full_archive = hub.exportArchive(alloc)?;
        defer alloc.free(full_archive);

        expect(full_archive.len > DCK_HEADER_SIZE);
        expect(std.mem.eql(u8, full_archive[0..4], DCK_MAGIC));

        const hdr = inspectArchiveHeader(full_archive)?;
        expect_eq(hdr.doc_count, 7);
        expect(hdr.compressed_len < hdr.raw_len);
        const ratio_bps = hdr.compressionRatioBps();
        expect(ratio_bps < 5000); // > 50% compression savings on structured docs

        std.debug.print(
            "[DCK1 Archive] raw={d}B compressed={d}B frame={d}B ratio={d}.{d:0>2}% docs={d}\n",
            .{
                hdr.raw_len,
                hdr.compressed_len,
                full_archive.len,
                ratio_bps / 100,
                ratio_bps % 100,
                hdr.doc_count,
            },
        );

        // 2. Single-bit tamper detection must return ChecksumMismatch
        let tampered = alloc.alloc(u8, full_archive.len) catch unreachable;
        defer alloc.free(tampered);
        @memcpy(tampered, full_archive);
        tampered[full_archive.len - 1] ^= 0x01;

        const tamper_hdr = inspectArchiveHeader(tampered);
        expect(tamper_hdr == error.ChecksumMismatch);

        // 3. Lossless cross-instance full restore
        let restored = DocChunkerHub.init(alloc);
        defer restored.deinit();

        const tamper_imp = restored.importArchive(tampered);
        expect(tamper_imp == error.ChecksumMismatch);
        expect_eq(restored.tenantCount(), 0);

        const imp = restored.importArchive(full_archive)?;
        expect_eq(imp.tenants_imported, 2);
        expect_eq(imp.docs_imported, 7);
        expect_eq(restored.tenantCount(), 2);
        expect_eq(restored.documentCount(), 7);
        expect_eq(restored.chunkCount(), hub.chunkCount());

        // Verify citation works identically after cold restore
        const orig_chunk = hub.getChunk("tenant-one", "docs/arch_0.md", 0).?;
        let post_verify = restored.verifyCitationQuote(
            alloc,
            "tenant-one",
            "docs/arch_0.md",
            0,
            "isolated namespace with deterministic RAII",
            orig_chunk.anchor.content_hash,
        )?;
        defer post_verify.deinit();
        expect(post_verify.verified);

        // 4. Single-tenant export & restore into isolated hub
        const t2_archive = hub.exportTenantArchive(alloc, "tenant-two")?;
        defer alloc.free(t2_archive);

        let isolated = DocChunkerHub.init(alloc);
        defer isolated.deinit();
        const t2_imp = isolated.importArchive(t2_archive)?;
        expect_eq(t2_imp.tenants_imported, 1);
        expect_eq(t2_imp.docs_imported, 1);
        expect(isolated.hasTenant("tenant-two"));
        expect(!isolated.hasTenant("tenant-one"));
    }

    expect(gpa.deinit() == .ok);
});
