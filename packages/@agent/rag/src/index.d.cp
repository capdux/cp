// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error RagError { OutOfMemory, EmptyTenantId, EmptyDocId, EmptyText, EmptyQuery, EmptyVector, InvalidChunkParams, DimensionMismatch, InvalidTopK, InvalidBm25Params, InvalidRrfParams, InvalidZstdLevel, ReadOnlySharedKnowledge, TenantNotFound, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, TenantMismatch }

export class ChunkConfig {
    chunk_size: usize,
    chunk_overlap: usize,
    respect_word_boundary: bool,
}

export class TextChunk {
    chunk_idx: u32,
    start_offset: usize,
    end_offset: usize,
    text: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ChunkList {
    items: []TextChunk,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class QuantizedVec {
    data: []i8,
    scale: f32,
    norm_i8: f32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn dim(): usize;
    fn rawFp32Bytes(): usize;
    fn quantizedPayloadBytes(): usize;
    fn memorySavingsBps(): u32;
}

export class DocumentChunk {
    tenant_id: &[]u8,
    doc_id: &[]u8,
    chunk_idx: u32,
    namespace: &[]u8,
    text: &[]u8,
    embedding: &[]f32,
}

export class SearchOptions {
    namespace: &[]u8,
    top_k: usize,
    include_shared: bool,
}

export class HybridSearchOptions {
    namespace: &[]u8,
    top_k: usize,
    rrf_k: f32,
    weight_bm25: f32,
    weight_vec: f32,
    include_shared: bool,
}

export class RagHit {
    doc_id: []u8,
    chunk_idx: u32,
    namespace: []u8,
    rrf_score: f32,
    bm25_score: f32,
    vec_score: f32,
    text: []u8,
    is_shared: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SearchResultList {
    items: []RagHit,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RagHubConfig {
    bm25_k1: f32,
    bm25_b: f32,
    zstd_level: i32,
    max_archive_bytes: usize,
}

export class TenantIndexStats {
    active_chunks: usize,
    unique_terms: usize,
    total_tokens: u64,
    avg_doc_len: f32,
    vector_dim: usize,
    vector_count: usize,
    raw_fp32_vec_bytes: u64,
    quantized_vec_bytes: u64,
    vector_memory_savings_bps: u32,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    chunk_count: u32,
    raw_fnv1a: u64,
    compressed_fnv1a: u64,
    fn compressionRatioBps(): u32;
}

export class RestoreReport {
    chunks_restored: usize,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio_bps: u32,
    vector_memory_savings_bps: u32,
}

export fn fnv1a64(data: &[]u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn dupI8Slice(alloc: std.mem.Allocator, src: &[]i8): ![]i8;
export fn makeDocChunkKey(alloc: std.mem.Allocator, doc_id: &[]u8, chunk_idx: u32): ![]u8;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeF32(_: auto, v: f32): !void;
    fn writeSlice(_: auto, s: &[]u8): !void;
    fn writeI8Slice(_: auto, s: &[]i8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readF32(_: auto): !f32;
    fn readSlice(_: auto): !&[]u8;
    fn readI8Slice(_: auto, alloc: std.mem.Allocator): ![]i8;
}

export fn isUtf8Continuation(b: u8): bool;
export fn isAsciiWhitespace(b: u8): bool;
export fn isAsciiAlphaNum(b: u8): bool;
export fn toAsciiLower(b: u8): u8;
export fn snapBackToUtf8Start(text: &[]u8, pos: usize, min_pos: usize): usize;
export fn snapForwardToUtf8Start(text: &[]u8, pos: usize): usize;
export fn chunkDocument(alloc: std.mem.Allocator, text: &[]u8, cfg: ChunkConfig): !ChunkList;
export class TermFreq {
    hash: u64,
    tf: u32,
}

export class TokenizedDoc {
    terms: []TermFreq,
    doc_len: u32,
}

export fn sortU64Slice(slice: []u64);
export fn utf8CharLen(first_byte: u8): usize;
export fn tokenizeText(alloc: std.mem.Allocator, text: &[]u8): !TokenizedDoc;
export fn lookupTermFreq(terms: &[]TermFreq, target_hash: u64): u32;
export fn quantizeF32ToI8(alloc: std.mem.Allocator, vec: &[]f32): !QuantizedVec;
export fn dequantizeI8ToF32(alloc: std.mem.Allocator, qv: &QuantizedVec): ![]f32;
export fn cosineSimilarityF32(a: &[]f32, b: &[]f32): !f32;
export fn cosineSimilarityQuantized(a: &QuantizedVec, b: &QuantizedVec): !f32;
export fn cosineSimilarityQueryF32(qv: &QuantizedVec, query: &[]f32): !f32;
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class StoredChunk {
    chunk_id: u64,
    doc_id: []u8,
    chunk_idx: u32,
    namespace: []u8,
    doc_key: []u8,
    text: []u8,
    doc_len: u32,
    terms: []TermFreq,
    vec: QuantizedVec,
    alive: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantIndexBucket {
    tenant_id: []u8,
    chunks: std.ArrayListUnmanaged(StoredChunk),
    doc_chunk_index: std.StringHashMapUnmanaged(usize),
    df_map: std.AutoHashMapUnmanaged(u64, u32),
    active_chunks: usize,
    total_doc_len: u64,
    vector_dim: usize,
    vector_count: usize,
    raw_fp32_vec_bytes: u64,
    quantized_vec_bytes: u64,
    next_chunk_id: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addTermStats(_: auto, alloc: std.mem.Allocator, terms: &[]TermFreq, doc_len: u32): !void;
    fn removeTermStats(_: auto, terms: &[]TermFreq, doc_len: u32);
    fn removeChunkAt(_: auto, alloc: std.mem.Allocator, slot: usize);
    fn upsertInternal(_: auto, alloc: std.mem.Allocator, input: DocumentChunk): !u64;
    fn stats(): TenantIndexStats;
}

export class CandidateScore {
    is_shared: bool,
    slot: usize,
    chunk_id: u64,
    bm25_score: f32,
    vec_score: f32,
    has_vec: bool,
    bm25_rank: usize,
    vec_rank: usize,
    rrf_score: f32,
}

export fn sortCandidatesByBm25(items: []CandidateScore);
export fn sortCandidatesByVec(items: []CandidateScore);
export fn sortCandidatesByRrf(items: []CandidateScore);
export fn computeBm25ForChunk(chunk: &StoredChunk, query_terms: &[]TermFreq, df_primary: &std.AutoHashMapUnmanaged(u64, u32), df_shared: (&std.AutoHashMapUnmanaged(u64, u32))?, total_docs: f64, avgdl: f64, k1: f64, b: f64): f32;
export class RagIndexHub {
    alloc: std.mem.Allocator,
    bm25_k1: f32,
    bm25_b: f32,
    zstd_level: i32,
    max_archive_bytes: usize,
    shared_bucket: TenantIndexBucket,
    shared_locked: bool,
    tenants: std.ArrayListUnmanaged(TenantIndexBucket),
    tenant_index: std.StringHashMapUnmanaged(usize),
    fn init(alloc: std.mem.Allocator): RagIndexHub;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: RagHubConfig): !RagIndexHub;
    fn __cp_deinit(_: &mut RagIndexHub);
    fn deinit(_: auto);
    fn getOrCreateTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn upsertSharedChunk(_: auto, doc_id: &[]u8, chunk_idx: u32, namespace: &[]u8, text: &[]u8, embedding: &[]f32): !u64;
    fn lockSharedKnowledge(_: auto);
    fn isSharedKnowledgeLocked(): bool;
    fn sharedStats(): TenantIndexStats;
    fn upsertChunk(_: auto, chunk: DocumentChunk): !u64;
    fn deleteDocument(_: auto, tenant_id: &[]u8, doc_id: &[]u8): !usize;
    fn deleteTenant(_: auto, tenant_id: &[]u8): !bool;
    fn tenantStats(tenant_id: &[]u8): !TenantIndexStats;
    fn searchBm25(tenant_id: &[]u8, query: &[]u8, opts: SearchOptions, out_alloc: std.mem.Allocator): !SearchResultList;
    fn searchVector(tenant_id: &[]u8, query_embedding: &[]f32, opts: SearchOptions, out_alloc: std.mem.Allocator): !SearchResultList;
    fn searchHybrid(tenant_id: &[]u8, query: &[]u8, query_embedding: &[]f32, opts: HybridSearchOptions, out_alloc: std.mem.Allocator): !SearchResultList;
    fn materializeHits(tenant_bucket_opt: (&TenantIndexBucket)?, cands: &[]CandidateScore, top_k: usize, out_alloc: std.mem.Allocator): !SearchResultList;
    fn exportTenantArchive(tenant_id: &[]u8, out_alloc: std.mem.Allocator): ![]u8;
    fn importTenantArchive(_: auto, expected_tenant_id: &[]u8, archive: &[]u8): !RestoreReport;
}

