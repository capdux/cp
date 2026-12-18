# `@cap/agent-rag-index`

Pure-CP, zero-FFI, deterministic `~init()` / `deinit()` RAII multi-tenant hybrid RAG retrieval engine designed for ultra-low-memory AI agent deployments.

## Core Capabilities

1. **Zero-FFI Document Chunking & Okapi BM25 Lexical Retrieval (`chunkDocument` / `RagIndexHub`)**
   - UTF-8-safe overlapping character-window chunker with optional word-boundary alignment.
   - Standard Okapi BM25 (`k1 = 1.5, b = 0.75`) over compact sorted FNV-1a term-frequency slices with incremental document-frequency (`df`) maintenance across `upsertChunk`, `deleteDocument`, and `deleteTenant`.
2. **Int8 Symmetric Vector Quantization (4x Memory Compression) (`QuantizedVec` / `quantizeF32ToI8`)**
   - Compresses arbitrary-dimension `[]const f32` embeddings into `[]i8` + `f32 scale` + cached `norm_i8`, cutting vector payload memory by **75%** (4x reduction) while maintaining `< 0.02` absolute cosine error vs FP32.
3. **Reciprocal Rank Fusion (RRF) Hybrid Search (`searchHybrid`)**
   - Combines BM25 lexical ranks and Int8 quantized cosine similarity ranks via `w_bm25 / (k + r_bm25) + w_vec / (k + r_vec)` with `namespace` filtering and deterministic `top_k` truncation.
4. **Multi-Tenant Isolation & Global Read-Only Shared Knowledge Base**
   - Strict `tenant_id` isolation plus a shared read-only global knowledge pool (`tenant_id == ""`) accessible across tenants without copying, guarded by `lockSharedKnowledge()` and `RagError.ReadOnlySharedKnowledge`.
5. **RFC 8878 Zstd (`"RAG1"`) Tenant Archiving & Cross-Instance Restore**
   - Self-verifying 36-byte `"RAG1"` frame with dual FNV-1a checksums over compressed and uncompressed payloads via `cap:pack`.
   - Rejects tampered frames and cross-tenant restore attempts while losslessly restoring chunks, BM25 statistics, and Int8 vectors.

## Quick Example

```cp
import {
    RagIndexHub,
    DocumentChunk,
    HybridSearchOptions,
} from "@cap/agent-rag-index";

let hub = RagIndexHub.init(alloc);
defer hub.deinit();

* = hub.upsertChunk(DocumentChunk {
    tenant_id: "tenant-acme",
    doc_id: "doc-1",
    chunk_idx: 0,
    namespace: "docs",
    text: "Capdux deterministic RAII agent runtime with Zstd cold storage.",
    embedding: &.{ 0.85, 0.20, 0.15, 0.05 },
})?;

let hits = hub.searchHybrid(
    "tenant-acme",
    "RAII Zstd storage",
    &.{ 0.82, 0.25, 0.10, 0.05 },
    HybridSearchOptions { namespace: "docs", top_k: 5 },
    alloc,
)?;
defer hits.deinit(alloc);
```

## Testing

```bash
cap test -m cap/test/testCapAgentRagIndex.cp
```
