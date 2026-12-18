# `@cap/agent-doc-chunker`

Pure-CP, zero-FFI multi-tenant structured document chunking, content-hash incremental deduplication, verifiable anti-hallucination citation anchor, and RFC 8878 Zstd (`"DCK1"`) cold archive engine for **CapRead / CapCode / CapClaw** RAG knowledge-base ingestion.

## Key Capabilities

1. **Four Format-Aware Structural Chunkers (`DocFormat` / `chunkDocument`)**
   - **`Markdown`**: Tracks 6-level ATX heading breadcrumbs (e.g. `Guide > Auth > OAuth`) and injects them into every chunk's anchor and optional prefix. Never splits inside fenced code blocks (`` ``` `` / `~~~`) or Markdown table rows.
   - **`Code`**: Splits along top-level symbol boundaries (`fn `, `pub fn `, `async fn `, `class `, `struct `, `enum `, `trait `, `def `, `function `), attaches leading doc comments, extracts `symbol_name`, and records exact `line_start..line_end` spans.
   - **`Prose`**: UTF-8 multi-byte safe (CJK and Emoji sequences are never split mid-character) paragraph & sentence boundary chunking with configurable `max_chunk_bytes` and sliding-window `overlap_bytes`.
   - **`JsonLines`**: Splits strictly on newline record boundaries without bisecting any JSON line.

2. **Content-Hash Incremental Diff (`diffDocumentChunks`)**
   - Dual FNV-1a64 + SHA-256 chunk fingerprinting classifies updated document chunks into `Unchanged`, `Added`, and `Removed`.
   - Upstream RAG pipelines only embed `Added` chunks and delete `Removed` chunks, typically saving **80–95%** of vector embedding cost on document updates.

3. **Verifiable Anti-Hallucination Citation Anchors (`CitationAnchor` & `verifyCitationQuote`)**
   - Every chunk carries `(doc_id, chunk_index, byte_start, byte_end, line_start, line_end, heading_path, symbol_name, content_hash, sha256_digest)`.
   - `verifyCitationQuote` / `verifyCitationQuoteWithHeading` verifies exact LLM quote spans against the live chunk content and content hash, returning exact document byte offsets and line ranges while rejecting fabricated, altered, or stale citations.

4. **Multi-Tenant Registry (`DocChunkerHub`) & RFC 8878 Zstd (`"DCK1"`) Cold Archive**
   - Strict per-tenant isolation, incremental re-indexing metrics, and Markdown operational reports (`renderMarkdownReport`).
   - 36-byte dual FNV-1a64 self-verifying `"DCK1"` frame compressed via `cap:pack` (`zstdCompressWithLevel`/`zstdDecompress`), supporting full & single-tenant export, single-bit tamper detection (`ChecksumMismatch`), and lossless cross-instance restore.
   - Zero FFI, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII (`DebugAllocator` verified **0 bytes leaked**).

## Quick Start & `@cap/agent-rag-index` Pipeline Integration

```cp
const std = @import("std");
import {
    DocFormat,
    DiffStatus,
    ChunkConfig,
    DocChunkerHub,
    diffDocumentChunks,
} from "@cap/agent-doc-chunker";
import { RagIndexHub } from "@cap/agent-rag-index";

pub fn ingestAndSyncRag(
    alloc: std.mem.Allocator,
    chunker: *DocChunkerHub,
    rag: *RagIndexHub,
    tenant_id: []const u8,
    doc_id: []const u8,
    markdown: []const u8,
    now_ms: i64,
): void! {
    const cfg = ChunkConfig {
        format: DocFormat.Markdown,
        max_chunk_bytes: 512,
        min_chunk_bytes: 64,
        overlap_bytes: 0,
        preserve_code_blocks: true,
        preserve_tables: true,
        include_heading_prefix: true,
    };

    // 1. Ingest into DocChunkerHub (automatically computes incremental diff on updates)
    const report = chunker.ingestDocument(tenant_id, doc_id, markdown, cfg, now_ms)?;

    // 2. Sync chunks to @cap/agent-rag-index (only embed newly added chunks when updating)
    if (chunks := chunker.getDocumentChunks(tenant_id, doc_id)) {
        let i: usize = 0;
        while (i < chunks.len) {
            const c = &chunks[i];
            // Embed c.text using your embedding provider, then upsert into RagIndexHub
            * = c;
            i += 1;
        }
    }

    // 3. Verify an LLM-generated citation before returning the answer to the user
    let check = chunker.verifyCitationQuote(
        alloc,
        tenant_id,
        doc_id,
        0,
        "exact quoted phrase from chunk 0",
        0,
    )?;
    defer check.deinit();
    if (!check.verified) {
        // Reject hallucinated citation
    }
    * = report;
}
```

## `"DCK1"` Archive Frame Layout (36 Bytes)

| Offset | Size | Field | Description |
| --- | --- | --- | --- |
| `0..4` | 4B | `magic` | ASCII `"DCK1"` |
| `4` | 1B | `version` | Format version (`1`) |
| `5` | 1B | `flags` | Bit 0: `DCK_FLAG_ZSTD` (`1`) |
| `6..8` | 2B | `reserved` | Zero-padded |
| `8..12` | 4B | `raw_len` | Uncompressed payload length (`u32` LE) |
| `12..16` | 4B | `compressed_len` | Zstd payload length (`u32` LE) |
| `16..24` | 8B | `raw_checksum` | FNV-1a64 of uncompressed payload (`u64` LE) |
| `24..32` | 8B | `frame_checksum` | FNV-1a64 of full frame with `[24..32]` zeroed (`u64` LE) |
| `32..36` | 4B | `doc_count` | Total document count in archive (`u32` LE) |

## Verification

```bash
cap test -m cap/test/testCapAgentDocChunker.cp
```

All 5 test suites pass with `std.heap.DebugAllocator(.{})` confirming **0 bytes leaked**.
