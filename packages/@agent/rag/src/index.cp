// @agent/rag — Pure-CP, zero-FFI multi-tenant hybrid RAG index engine
// with Okapi BM25 lexical retrieval, Int8 symmetric vector quantization (4x memory
// compression), Reciprocal Rank Fusion (RRF), shared read-only knowledge pool,
// and RFC 8878 Zstd ("RAG1") lossless tenant archive/restore.
//
// Architecture:
//   1. Zero-FFI Document Chunker & Tokenizer (`chunkDocument` / `tokenizeTerms`):
//      - UTF-8 boundary-safe sliding window chunking with configurable `chunk_size`
//        and `chunk_overlap` plus optional word-boundary snapping.
//      - Lowercase ASCII alphanumeric + UTF-8 non-ASCII token hashing (FNV-1a 64-bit)
//        into compact sorted `TermFreq` slices per chunk.
//   2. Int8 Symmetric Vector Quantizer (`QuantizedVec` / `quantizeF32ToI8`):
//      - Compresses arbitrary-dimension `[]const f32` embeddings into `[]i8` + `f32 scale`
//        + cached `norm_i8`, reducing vector payload memory by 75% (4x compression).
//      - Exact cosine similarity (`cosineSimilarityQueryF32` / `cosineSimilarityQuantized`)
//        maintaining `< 0.02` absolute error vs full FP32 cosine similarity.
//   3. Multi-Tenant Hybrid RAG Engine (`RagIndexHub`):
//      - Strict isolation by `tenant_id` plus global shared read-only knowledge pool
//        (`tenant_id == ""`) protected against unauthorized tenant mutation.
//      - Standard Okapi BM25 (`k1 = 1.5, b = 0.75`), Int8 cosine vector search, and
//        Reciprocal Rank Fusion (`w_bm25 / (k + r_bm25) + w_vec / (k + r_vec)`) with
//        namespace filtering and deterministic `top_k` ranking.
//      - Full incremental CRUD (`upsertChunk` / `deleteDocument` / `deleteTenant`)
//        with real-time DF & average document length maintenance.
//   4. RFC 8878 Zstd ("RAG1") Tenant Archive & Cross-Instance Restore:
//      - 36-byte `"RAG1"` dual FNV-1a self-verifying frame compressed via `cap:pack`.
//      - Losslessly restores chunks, BM25 statistics, and Int8 quantized vectors into
//        a fresh hub instance, rejecting tampered frames and cross-tenant restores.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec, ManagedStringMap, ManagedAutoMap } from "cap:col";

pub const RAG_MAGIC: []const u8 = "RAG1";
pub const RAG_VERSION: u8 = 1;
pub const RAG_HEADER_SIZE: usize = 36;
pub const RAG_FLAG_ZSTD: u8 = 1;

pub const GLOBAL_TENANT_ID: []const u8 = "";

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_BM25_K1: f32 = 1.5;
pub const DEFAULT_BM25_B: f32 = 0.75;
pub const DEFAULT_RRF_K: f32 = 60.0;
pub const DEFAULT_RRF_WEIGHT_BM25: f32 = 0.5;
pub const DEFAULT_RRF_WEIGHT_VEC: f32 = 0.5;
pub const BPS_SCALE: u32 = 10000;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err RagError {
    OutOfMemory,
    EmptyTenantId,
    EmptyDocId,
    EmptyText,
    EmptyQuery,
    EmptyVector,
    InvalidChunkParams,
    DimensionMismatch,
    InvalidTopK,
    InvalidBm25Params,
    InvalidRrfParams,
    InvalidZstdLevel,
    ReadOnlySharedKnowledge,
    TenantNotFound,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    TenantMismatch,
}

// ============================================================================
// 1. Public Data Contracts
// ============================================================================

pub struct ChunkConfig {
    pub chunk_size: usize = 512,
    pub chunk_overlap: usize = 64,
    pub respect_word_boundary: bool = true,
}

pub struct TextChunk {
    pub chunk_idx: u32,
    pub start_offset: usize,
    pub end_offset: usize,
    pub text: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) {
            unsafe {
                alloc.free(_.text);
            }
        }
        _.text = &.{};
    }
}

pub struct ChunkList {
    pub items: []TextChunk,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(alloc);
            i += 1;
        }
        if (_.items.len > 0) {
            unsafe {
                alloc.free(_.items);
            }
        }
        _.items = &.{};
    }
}

pub struct QuantizedVec {
    pub data: []i8,
    pub scale: f32,
    pub norm_i8: f32,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe {
                alloc.free(_.data);
            }
        }
        _.data = &.{};
        _.scale = 0.0;
        _.norm_i8 = 0.0;
    }

    pub fn dim(): usize {
        return _.data.len;
    }

    pub fn rawFp32Bytes(): usize {
        return _.data.len * @sizeOf(f32);
    }

    pub fn quantizedPayloadBytes(): usize {
        return _.data.len * @sizeOf(i8);
    }

    pub fn memorySavingsBps(): u32 {
        if (_.data.len == 0) return 0;
        const fp32_bytes: u64 = (_.data.len as u64) * 4;
        const q_bytes: u64 = _.data.len as u64;
        return (((fp32_bytes - q_bytes) * (BPS_SCALE as u64)) / fp32_bytes) as u32;
    }
}

pub struct DocumentChunk {
    pub tenant_id: []const u8,
    pub doc_id: []const u8,
    pub chunk_idx: u32,
    pub namespace: []const u8 = "",
    pub text: []const u8,
    pub embedding: []const f32 = &.{},
}

pub struct SearchOptions {
    pub namespace: []const u8 = "",
    pub top_k: usize = 10,
    pub include_shared: bool = true,
}

pub struct HybridSearchOptions {
    pub namespace: []const u8 = "",
    pub top_k: usize = 10,
    pub rrf_k: f32 = DEFAULT_RRF_K,
    pub weight_bm25: f32 = DEFAULT_RRF_WEIGHT_BM25,
    pub weight_vec: f32 = DEFAULT_RRF_WEIGHT_VEC,
    pub include_shared: bool = true,
}

pub struct RagHit {
    pub doc_id: []u8,
    pub chunk_idx: u32,
    pub namespace: []u8,
    pub rrf_score: f32,
    pub bm25_score: f32,
    pub vec_score: f32,
    pub text: []u8,
    pub is_shared: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.doc_id.len > 0) alloc.free(_.doc_id);
            if (_.namespace.len > 0) alloc.free(_.namespace);
            if (_.text.len > 0) alloc.free(_.text);
        }
        _.doc_id = &.{};
        _.namespace = &.{};
        _.text = &.{};
    }
}

pub struct SearchResultList {
    pub items: []RagHit,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(alloc);
            i += 1;
        }
        if (_.items.len > 0) {
            unsafe {
                alloc.free(_.items);
            }
        }
        _.items = &.{};
    }
}

pub struct RagHubConfig {
    pub bm25_k1: f32 = DEFAULT_BM25_K1,
    pub bm25_b: f32 = DEFAULT_BM25_B,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
}

pub struct TenantIndexStats {
    pub active_chunks: usize,
    pub unique_terms: usize,
    pub total_tokens: u64,
    pub avg_doc_len: f32,
    pub vector_dim: usize,
    pub vector_count: usize,
    pub raw_fp32_vec_bytes: u64,
    pub quantized_vec_bytes: u64,
    pub vector_memory_savings_bps: u32,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub chunk_count: u32,
    pub raw_fnv1a: u64,
    pub compressed_fnv1a: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_size == 0) return 0;
        const saved: i64 = (_.raw_size as i64) - (_.compressed_size as i64);
        if (saved <= 0) return 0;
        return (((saved as u64) * (BPS_SCALE as u64)) / (_.raw_size as u64)) as u32;
    }
}

pub struct RestoreReport {
    pub chunks_restored: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio_bps: u32,
    pub vector_memory_savings_bps: u32,
}

// ============================================================================
// 2. Internal Utilities (FNV-1a, Memory Helpers, Binary Codec)
// ============================================================================

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    const buf = unsafe { alloc.alloc(u8, src.len) } catch return RagError.OutOfMemory;
    @memcpy(buf, src);
    return buf;
}

fn dupI8Slice(alloc: std.mem.Allocator, src: []const i8): []i8! {
    if (src.len == 0) return &.{};
    const buf = unsafe { alloc.alloc(i8, src.len) } catch return RagError.OutOfMemory;
    @memcpy(buf, src);
    return buf;
}

fn makeDocChunkKey(alloc: std.mem.Allocator, doc_id: []const u8, chunk_idx: u32): []u8! {
    let num_buf: [16]u8 = undefined;
    const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{chunk_idx}) catch return RagError.OutOfMemory;
    const total = doc_id.len + 1 + num_str.len;
    let out = unsafe { alloc.alloc(u8, total) } catch return RagError.OutOfMemory;
    @memcpy(out[0..doc_id.len], doc_id);
    out[doc_id.len] = 0;
    @memcpy(out[doc_id.len + 1 .. total], num_str);
    return out;
}

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter {
            alloc: alloc,
            buf: OwnedBytes.init(alloc),
        };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU32(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return RagError.OutOfMemory;
    }

    fn writeU64(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return RagError.OutOfMemory;
    }

    fn writeF32(*_, v: f32): void! {
        const bits: u32 = @bitCast(v);
        _.writeU32(bits)?;
    }

    fn writeSlice(*_, s: []const u8): void! {
        _.writeU32(s.len as u32)?;
        if (s.len > 0) {
            _.buf.appendSlice(s) catch return RagError.OutOfMemory;
        }
    }

    fn writeI8Slice(*_, s: []const i8): void! {
        _.writeU32(s.len as u32)?;
        let i: usize = 0;
        while (i < s.len) {
            const b: u8 = @bitCast(s[i]);
            _.buf.appendByte(b) catch return RagError.OutOfMemory;
            i += 1;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    static fn init(data: []const u8): BinReader {
        return BinReader {
            data: data,
            pos: 0,
        };
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return RagError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return RagError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readF32(*_): f32! {
        const bits = _.readU32()?;
        return @bitCast(bits);
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return RagError.InvalidArchive;
        const s = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return s;
    }

    fn readI8Slice(*_, alloc: std.mem.Allocator): []i8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return RagError.InvalidArchive;
        if (len == 0) return &.{};
        let out = unsafe { alloc.alloc(i8, len) } catch return RagError.OutOfMemory;
        let i: usize = 0;
        while (i < len) {
            out[i] = @bitCast(_.data[_.pos + i]);
            i += 1;
        }
        _.pos += len;
        return out;
    }
}

// ============================================================================
// 3. Zero-FFI Document Chunker & Lexical Tokenizer
// ============================================================================

fn isUtf8Continuation(b: u8): bool {
    return (b & 0xC0) == 0x80;
}

fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r';
}

fn isAsciiAlphaNum(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
}

fn toAsciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn snapBackToUtf8Start(text: []const u8, pos: usize, min_pos: usize): usize {
    let p = pos;
    while (p > min_pos && p < text.len && isUtf8Continuation(text[p])) {
        p -= 1;
    }
    return p;
}

fn snapForwardToUtf8Start(text: []const u8, pos: usize): usize {
    let p = pos;
    while (p < text.len && isUtf8Continuation(text[p])) {
        p += 1;
    }
    return p;
}

/// Splits `text` into UTF-8-safe overlapping windows using zero-FFI scanning.
pub fn chunkDocument(alloc: std.mem.Allocator, text: []const u8, cfg: ChunkConfig): ChunkList! {
    if (text.len == 0) return RagError.EmptyText;
    if (cfg.chunk_size == 0 || cfg.chunk_overlap >= cfg.chunk_size) {
        return RagError.InvalidChunkParams;
    }

    let chunks = ManagedVec<TextChunk>.init(alloc);
    errdefer {
        let j: usize = 0;
        while (j < chunks.items.len) {
            chunks.items[j].deinit(alloc);
            j += 1;
        }
        chunks.deinit();
    }

    let start: usize = 0;
    let idx: u32 = 0;

    while (start < text.len) {
        let target_end = start + cfg.chunk_size;
        if (target_end >= text.len) {
            target_end = text.len;
        } else {
            target_end = snapBackToUtf8Start(text, target_end, start);
            if (target_end <= start) {
                target_end = snapForwardToUtf8Start(text, start + 1);
            }
            if (cfg.respect_word_boundary && target_end < text.len) {
                // Look back up to 25% of chunk_size for a clean whitespace boundary
                const min_snap = start + (cfg.chunk_size / 2);
                let probe = target_end;
                let found_ws = false;
                while (probe > min_snap) {
                    if (isAsciiWhitespace(text[probe - 1])) {
                        target_end = probe;
                        found_ws = true;
                        break;
                    }
                    probe -= 1;
                }
                * = found_ws;
            }
        }

        // Trim leading/trailing whitespace within slice view while preserving offsets
        let slice_start = start;
        let slice_end = target_end;
        while (slice_start < slice_end && isAsciiWhitespace(text[slice_start])) {
            slice_start += 1;
        }
        while (slice_end > slice_start && isAsciiWhitespace(text[slice_end - 1])) {
            slice_end -= 1;
        }

        if (slice_end > slice_start) {
            const copied = dupSlice(alloc, text[slice_start..slice_end])?;
            chunks.push(TextChunk {
                chunk_idx: idx,
                start_offset: slice_start,
                end_offset: slice_end,
                text: copied,
            }) catch {
                unsafe {
                    alloc.free(copied);
                }
                return RagError.OutOfMemory;
            };
            idx += 1;
        }

        if (target_end >= text.len) break;

        // Compute next window start with overlap, guaranteeing forward progress
        let next_start: usize = if (target_end > cfg.chunk_overlap) (target_end - cfg.chunk_overlap) else 0;
        next_start = snapForwardToUtf8Start(text, next_start);
        if (next_start <= start) {
            next_start = target_end;
        }
        start = next_start;
    }

    if (chunks.items.len == 0) {
        return ChunkList { items: &.{} };
    }
    const owned = unsafe { alloc.alloc(TextChunk, chunks.items.len) } catch return RagError.OutOfMemory;
    @memcpy(owned, chunks.items);
    chunks.clear();
    return ChunkList { items: owned };
}

struct TermFreq {
    hash: u64,
    tf: u32,
}

struct TokenizedDoc {
    terms: []TermFreq,
    doc_len: u32,
}

fn sortU64Slice(slice: []u64) {
    if (slice.len < 2) return;
    let i: usize = 1;
    while (i < slice.len) {
        const key = slice[i];
        let j = i;
        while (j > 0 && slice[j - 1] > key) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
        i += 1;
    }
}

fn utf8CharLen(first_byte: u8): usize {
    if (first_byte < 0x80) return 1;
    if ((first_byte & 0xE0) == 0xC0) return 2;
    if ((first_byte & 0xF0) == 0xE0) return 3;
    if ((first_byte & 0xF8) == 0xF0) return 4;
    return 1;
}

/// Tokenizes ASCII alphanumeric words (lowercased) and UTF-8 non-ASCII characters
/// into sorted `(term_hash, tf)` pairs plus total token length.
fn tokenizeText(alloc: std.mem.Allocator, text: []const u8): TokenizedDoc! {
    let raw_hashes = ManagedVec<u64>.init(alloc);

    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b < 0x80) {
            if (isAsciiAlphaNum(b)) {
                let h: u64 = FNV_OFFSET_BASIS;
                while (i < text.len && text[i] < 0x80 && isAsciiAlphaNum(text[i])) {
                    h ^= toAsciiLower(text[i]) as u64;
                    h = h *% FNV_PRIME;
                    i += 1;
                }
                raw_hashes.push(h) catch return RagError.OutOfMemory;
            } else {
                i += 1;
            }
        } else {
            // Non-ASCII UTF-8 character (e.g., CJK unigram token)
            const clen = utf8CharLen(b);
            const end_pos = if (i + clen <= text.len) (i + clen) else text.len;
            const h = fnv1a64(text[i..end_pos]);
            raw_hashes.push(h) catch return RagError.OutOfMemory;
            i = end_pos;
        }
    }

    const total_len: u32 = raw_hashes.items.len as u32;
    if (total_len == 0) {
        return TokenizedDoc {
            terms: &.{},
            doc_len: 0,
        };
    }

    sortU64Slice(raw_hashes.items);

    // Count unique hashes
    let unique_count: usize = 1;
    let k: usize = 1;
    while (k < raw_hashes.items.len) {
        if (raw_hashes.items[k] != raw_hashes.items[k - 1]) {
            unique_count += 1;
        }
        k += 1;
    }

    let terms = unsafe { alloc.alloc(TermFreq, unique_count) } catch return RagError.OutOfMemory;
    let out_idx: usize = 0;
    let cur_hash = raw_hashes.items[0];
    let cur_tf: u32 = 1;
    k = 1;
    while (k < raw_hashes.items.len) {
        if (raw_hashes.items[k] == cur_hash) {
            cur_tf += 1;
        } else {
            terms[out_idx] = TermFreq { hash: cur_hash, tf: cur_tf };
            out_idx += 1;
            cur_hash = raw_hashes.items[k];
            cur_tf = 1;
        }
        k += 1;
    }
    terms[out_idx] = TermFreq { hash: cur_hash, tf: cur_tf };

    return TokenizedDoc {
        terms: terms,
        doc_len: total_len,
    };
}

fn lookupTermFreq(terms: []const TermFreq, target_hash: u64): u32 {
    let lo: usize = 0;
    let hi: usize = terms.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const h = terms[mid].hash;
        if (h == target_hash) return terms[mid].tf;
        if (h < target_hash) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return 0;
}

// ============================================================================
// 4. Int8 Symmetric Vector Quantization (4x Memory Compression) & Cosine
// ============================================================================

/// Quantizes an arbitrary-dimension FP32 embedding vector into symmetric Int8
/// (`[-127, 127]`) with a single `f32` scale factor (75% vector payload reduction).
pub fn quantizeF32ToI8(alloc: std.mem.Allocator, vec: []const f32): QuantizedVec! {
    if (vec.len == 0) return RagError.EmptyVector;

    let max_abs: f32 = 0.0;
    let i: usize = 0;
    while (i < vec.len) {
        const a = @abs(vec[i]);
        if (a > max_abs) max_abs = a;
        i += 1;
    }

    let out = unsafe { alloc.alloc(i8, vec.len) } catch return RagError.OutOfMemory;
    if (max_abs == 0.0) {
        @memset(out, 0);
        return QuantizedVec {
            data: out,
            scale: 0.0,
            norm_i8: 0.0,
        };
    }

    const scale: f32 = max_abs / 127.0;
    const inv_scale: f32 = 127.0 / max_abs;
    let sum_sq: i64 = 0;

    i = 0;
    while (i < vec.len) {
        const scaled = vec[i] * inv_scale;
        let rounded: i32 = @intFromFloat(@round(scaled));
        if (rounded > 127) rounded = 127;
        if (rounded < -127) rounded = -127;
        const q: i8 = @intCast(rounded);
        out[i] = q;
        sum_sq += (q as i64) * (q as i64);
        i += 1;
    }

    const norm_i8: f32 = @sqrt(sum_sq as f32);
    return QuantizedVec {
        data: out,
        scale: scale,
        norm_i8: norm_i8,
    };
}

/// Reconstructs an approximate FP32 vector from an Int8 `QuantizedVec`.
pub fn dequantizeI8ToF32(alloc: std.mem.Allocator, qv: *const QuantizedVec): []f32! {
    if (qv.data.len == 0) return RagError.EmptyVector;
    let out = unsafe { alloc.alloc(f32, qv.data.len) } catch return RagError.OutOfMemory;
    let i: usize = 0;
    while (i < qv.data.len) {
        out[i] = (qv.data[i] as f32) * qv.scale;
        i += 1;
    }
    return out;
}

/// Computes exact FP32 cosine similarity between two equal-dimension vectors.
pub fn cosineSimilarityF32(a: []const f32, b: []const f32): f32! {
    if (a.len == 0 || b.len == 0) return RagError.EmptyVector;
    if (a.len != b.len) return RagError.DimensionMismatch;

    let dot: f64 = 0.0;
    let na: f64 = 0.0;
    let nb: f64 = 0.0;
    let i: usize = 0;
    while (i < a.len) {
        const va = a[i] as f64;
        const vb = b[i] as f64;
        dot += va * vb;
        na += va * va;
        nb += vb * vb;
        i += 1;
    }
    if (na == 0.0 || nb == 0.0) return 0.0;
    return (dot / (@sqrt(na) * @sqrt(nb))) as f32;
}

/// Computes cosine similarity between two Int8 quantized vectors using exact integer
/// dot products (scale factors cancel analytically under symmetric quantization).
pub fn cosineSimilarityQuantized(a: *const QuantizedVec, b: *const QuantizedVec): f32! {
    if (a.data.len == 0 || b.data.len == 0) return RagError.EmptyVector;
    if (a.data.len != b.data.len) return RagError.DimensionMismatch;
    if (a.norm_i8 == 0.0 || b.norm_i8 == 0.0) return 0.0;

    let dot: i64 = 0;
    let i: usize = 0;
    while (i < a.data.len) {
        dot += (a.data[i] as i64) * (b.data[i] as i64);
        i += 1;
    }
    const denom: f64 = (a.norm_i8 as f64) * (b.norm_i8 as f64);
    if (denom == 0.0) return 0.0;
    return ((dot as f64) / denom) as f32;
}

/// Computes cosine similarity between an Int8 quantized vector and an FP32 query vector.
pub fn cosineSimilarityQueryF32(qv: *const QuantizedVec, query: []const f32): f32! {
    if (qv.data.len == 0 || query.len == 0) return RagError.EmptyVector;
    if (qv.data.len != query.len) return RagError.DimensionMismatch;
    if (qv.norm_i8 == 0.0) return 0.0;

    let dot: f64 = 0.0;
    let q_norm_sq: f64 = 0.0;
    let i: usize = 0;
    while (i < query.len) {
        const qv_val = qv.data[i] as f64;
        const q_val = query[i] as f64;
        dot += qv_val * q_val;
        q_norm_sq += q_val * q_val;
        i += 1;
    }
    if (q_norm_sq == 0.0) return 0.0;
    return (dot / ((qv.norm_i8 as f64) * @sqrt(q_norm_sq))) as f32;
}

// ============================================================================
// 5. RFC 8878 Zstd ("RAG1") Archive Header Inspection
// ============================================================================

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < RAG_HEADER_SIZE) return RagError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], RAG_MAGIC)) return RagError.InvalidArchive;

    const version = archive[4];
    if (version != RAG_VERSION) return RagError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & RAG_FLAG_ZSTD) == 0) return RagError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const compressed_size = std.mem.readInt(u32, archive[12..16], .little);
    const chunk_count = std.mem.readInt(u32, archive[16..20], .little);
    const raw_fnv1a = std.mem.readInt(u64, archive[20..28], .little);
    const compressed_fnv1a = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != RAG_HEADER_SIZE + (compressed_size as usize)) {
        return RagError.InvalidArchive;
    }

    const payload = archive[RAG_HEADER_SIZE..];
    if (fnv1a64(payload) != compressed_fnv1a) {
        return RagError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: compressed_size,
        chunk_count: chunk_count,
        raw_fnv1a: raw_fnv1a,
        compressed_fnv1a: compressed_fnv1a,
    };
}

// ============================================================================
// 6. Multi-Tenant RagIndexHub (BM25 + Int8 Vector + RRF + RAG1 Archive)
// ============================================================================

struct StoredChunk {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.doc_id.len > 0) alloc.free(_.doc_id);
            if (_.namespace.len > 0) alloc.free(_.namespace);
            if (_.doc_key.len > 0) alloc.free(_.doc_key);
            if (_.text.len > 0) alloc.free(_.text);
            if (_.terms.len > 0) alloc.free(_.terms);
        }
        _.vec.deinit(alloc);
        _.doc_id = &.{};
        _.namespace = &.{};
        _.doc_key = &.{};
        _.text = &.{};
        _.terms = &.{};
        _.doc_len = 0;
        _.alive = false;
    }
}

struct TenantIndexBucket {
    tenant_id: []u8,
    chunks: ManagedVec<StoredChunk>,
    doc_chunk_index: ManagedStringMap<usize>,
    df_map: ManagedAutoMap<u64, u32>,
    active_chunks: usize,
    total_doc_len: u64,
    vector_dim: usize,
    vector_count: usize,
    raw_fp32_vec_bytes: u64,
    quantized_vec_bytes: u64,
    next_chunk_id: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) {
            unsafe {
                alloc.free(_.tenant_id);
            }
        }
        let i: usize = 0;
        while (i < _.chunks.items.len) {
            _.chunks.items[i].deinit(alloc);
            i += 1;
        }
        _.chunks.deinit();
        _.doc_chunk_index.deinit();
        _.df_map.deinit();
        _.tenant_id = &.{};
        _.active_chunks = 0;
        _.total_doc_len = 0;
        _.vector_dim = 0;
        _.vector_count = 0;
        _.raw_fp32_vec_bytes = 0;
        _.quantized_vec_bytes = 0;
    }

    fn addTermStats(*_, alloc: std.mem.Allocator, terms: []const TermFreq, doc_len: u32): void! {
        * = alloc;
        let i: usize = 0;
        while (i < terms.len) {
            const h = terms[i].hash;
            if (cur := _.df_map.get(h)) {
                _.df_map.put(h, cur + 1) catch return RagError.OutOfMemory;
            } else {
                _.df_map.put(h, 1) catch return RagError.OutOfMemory;
            }
            i += 1;
        }
        _.total_doc_len += doc_len as u64;
    }

    fn removeTermStats(*_, terms: []const TermFreq, doc_len: u32) {
        let i: usize = 0;
        while (i < terms.len) {
            const h = terms[i].hash;
            if (cur := _.df_map.get(h)) {
                if (cur <= 1) {
                    * = _.df_map.remove(h);
                } else {
                    _.df_map.put(h, cur - 1) catch {};
                }
            }
            i += 1;
        }
        if (_.total_doc_len >= (doc_len as u64)) {
            _.total_doc_len -= doc_len as u64;
        } else {
            _.total_doc_len = 0;
        }
    }

    fn removeChunkAt(*_, alloc: std.mem.Allocator, slot: usize) {
        if (slot >= _.chunks.items.len || !_.chunks.items[slot].alive) return;
        * = _.doc_chunk_index.remove(_.chunks.items[slot].doc_key);
        _.removeTermStats(_.chunks.items[slot].terms, _.chunks.items[slot].doc_len);
        if (_.chunks.items[slot].vec.dim() > 0) {
            const fp32_b = _.chunks.items[slot].vec.rawFp32Bytes() as u64;
            const q_b = _.chunks.items[slot].vec.quantizedPayloadBytes() as u64;
            if (_.vector_count > 0) _.vector_count -= 1;
            if (_.raw_fp32_vec_bytes >= fp32_b) _.raw_fp32_vec_bytes -= fp32_b else _.raw_fp32_vec_bytes = 0;
            if (_.quantized_vec_bytes >= q_b) _.quantized_vec_bytes -= q_b else _.quantized_vec_bytes = 0;
        }
        _.chunks.items[slot].deinit(alloc);
        if (_.active_chunks > 0) _.active_chunks -= 1;
        if (_.vector_count == 0) _.vector_dim = 0;
    }

    fn upsertInternal(*_, alloc: std.mem.Allocator, input: DocumentChunk): u64! {
        if (input.doc_id.len == 0) return RagError.EmptyDocId;
        if (input.text.len == 0) return RagError.EmptyText;

        if (input.embedding.len > 0 && _.vector_dim > 0 && input.embedding.len != _.vector_dim) {
            return RagError.DimensionMismatch;
        }

        const doc_key = makeDocChunkKey(alloc, input.doc_id, input.chunk_idx)?;
        errdefer {
            unsafe {
                alloc.free(doc_key);
            }
        }

        const tok = tokenizeText(alloc, input.text)?;
        errdefer {
            if (tok.terms.len > 0) {
                unsafe {
                    alloc.free(tok.terms);
                }
            }
        }

        let qvec = QuantizedVec { data: &.{}, scale: 0.0, norm_i8: 0.0 };
        if (input.embedding.len > 0) {
            qvec = quantizeF32ToI8(alloc, input.embedding)?;
        }
        errdefer qvec.deinit(alloc);

        const doc_id_copy = dupSlice(alloc, input.doc_id)?;
        errdefer {
            if (doc_id_copy.len > 0) {
                unsafe {
                    alloc.free(doc_id_copy);
                }
            }
        }

        const ns_copy = dupSlice(alloc, input.namespace)?;
        errdefer {
            if (ns_copy.len > 0) {
                unsafe {
                    alloc.free(ns_copy);
                }
            }
        }

        const text_copy = dupSlice(alloc, input.text)?;
        errdefer {
            if (text_copy.len > 0) {
                unsafe {
                    alloc.free(text_copy);
                }
            }
        }

        // If replacing an existing (doc_id, chunk_idx), remove old stats first
        let target_slot: usize = 0;
        let is_replace = false;
        if (existing_slot := _.doc_chunk_index.get(doc_key)) {
            _.removeChunkAt(alloc, existing_slot);
            target_slot = existing_slot;
            is_replace = true;
        }

        _.addTermStats(alloc, tok.terms, tok.doc_len)?;

        const cid = _.next_chunk_id;
        _.next_chunk_id += 1;

        const stored = StoredChunk {
            chunk_id: cid,
            doc_id: doc_id_copy,
            chunk_idx: input.chunk_idx,
            namespace: ns_copy,
            doc_key: doc_key,
            text: text_copy,
            doc_len: tok.doc_len,
            terms: tok.terms,
            vec: qvec,
            alive: true,
        };

        if (is_replace) {
            _.chunks.items[target_slot] = stored;
        } else {
            target_slot = _.chunks.items.len;
            _.chunks.push(stored) catch {
                // Rollback term stats & owned buffers
                _.removeTermStats(tok.terms, tok.doc_len);
                return RagError.OutOfMemory;
            };
        }

        _.doc_chunk_index.put(_.chunks.items[target_slot].doc_key, target_slot) catch {
            return RagError.OutOfMemory;
        };

        _.active_chunks += 1;
        if (_.chunks.items[target_slot].vec.dim() > 0) {
            if (_.vector_dim == 0) _.vector_dim = _.chunks.items[target_slot].vec.dim();
            _.vector_count += 1;
            _.raw_fp32_vec_bytes += _.chunks.items[target_slot].vec.rawFp32Bytes() as u64;
            _.quantized_vec_bytes += _.chunks.items[target_slot].vec.quantizedPayloadBytes() as u64;
        }

        return cid;
    }

    fn stats(): TenantIndexStats {
        const avg_len: f32 = if (_.active_chunks > 0) ((_.total_doc_len as f32) / (_.active_chunks as f32)) else 0.0;
        const savings_bps: u32 = if (_.raw_fp32_vec_bytes > 0)
            ((((_.raw_fp32_vec_bytes - _.quantized_vec_bytes) * (BPS_SCALE as u64)) / _.raw_fp32_vec_bytes) as u32)
        else
            0;
        return TenantIndexStats {
            active_chunks: _.active_chunks,
            unique_terms: _.df_map.count(),
            total_tokens: _.total_doc_len,
            avg_doc_len: avg_len,
            vector_dim: _.vector_dim,
            vector_count: _.vector_count,
            raw_fp32_vec_bytes: _.raw_fp32_vec_bytes,
            quantized_vec_bytes: _.quantized_vec_bytes,
            vector_memory_savings_bps: savings_bps,
        };
    }
}

struct CandidateScore {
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

fn sortCandidatesByBm25(items: []CandidateScore) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j = i;
        while (j > 0) {
            const prev = items[j - 1];
            const should_swap = (key.bm25_score > prev.bm25_score) ||
                (key.bm25_score == prev.bm25_score && key.chunk_id < prev.chunk_id);
            if (!should_swap) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

fn sortCandidatesByVec(items: []CandidateScore) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j = i;
        while (j > 0) {
            const prev = items[j - 1];
            const should_swap = (key.has_vec && !prev.has_vec) ||
                (key.has_vec == prev.has_vec && key.vec_score > prev.vec_score) ||
                (key.has_vec == prev.has_vec && key.vec_score == prev.vec_score && key.chunk_id < prev.chunk_id);
            if (!should_swap) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

fn sortCandidatesByRrf(items: []CandidateScore) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j = i;
        while (j > 0) {
            const prev = items[j - 1];
            const should_swap = (key.rrf_score > prev.rrf_score) ||
                (key.rrf_score == prev.rrf_score && key.bm25_score > prev.bm25_score) ||
                (key.rrf_score == prev.rrf_score && key.bm25_score == prev.bm25_score && key.chunk_id < prev.chunk_id);
            if (!should_swap) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

fn computeBm25ForChunk(
    chunk: *const StoredChunk,
    query_terms: []const TermFreq,
    df_primary: *const ManagedAutoMap<u64, u32>,
    df_shared: (*const ManagedAutoMap<u64, u32>)?,
    total_docs: f64,
    avgdl: f64,
    k1: f64,
    b: f64,
): f32 {
    if (chunk.doc_len == 0 || query_terms.len == 0 || total_docs <= 0.0 || avgdl <= 0.0) {
        return 0.0;
    }

    let score: f64 = 0.0;
    const dl: f64 = chunk.doc_len as f64;
    let i: usize = 0;
    while (i < query_terms.len) {
        const h = query_terms[i].hash;
        const tf = lookupTermFreq(chunk.terms, h);
        if (tf > 0) {
            let df: u64 = 0;
            if (c1 := df_primary.get(h)) df += c1 as u64;
            if (shared_map := df_shared) {
                if (c2 := shared_map.get(h)) df += c2 as u64;
            }
            const df_f: f64 = df as f64;
            const idf: f64 = @log(((total_docs - df_f + 0.5) / (df_f + 0.5)) + 1.0);
            const tf_f: f64 = tf as f64;
            const numer: f64 = tf_f * (k1 + 1.0);
            const denom: f64 = tf_f + k1 * (1.0 - b + b * (dl / avgdl));
            score += idf * (numer / denom);
        }
        i += 1;
    }
    return score as f32;
}

pub struct RagIndexHub {
    alloc: std.mem.Allocator,
    bm25_k1: f32,
    bm25_b: f32,
    zstd_level: i32,
    max_archive_bytes: usize,
    shared_bucket: TenantIndexBucket,
    shared_locked: bool,
    tenants: ManagedVec<TenantIndexBucket>,
    tenant_index: ManagedStringMap<usize>,

    pub static fn init(alloc: std.mem.Allocator): RagIndexHub {
        return RagIndexHub {
            alloc: alloc,
            bm25_k1: DEFAULT_BM25_K1,
            bm25_b: DEFAULT_BM25_B,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_archive_bytes: DEFAULT_MAX_ARCHIVE_BYTES,
            shared_bucket: TenantIndexBucket {
                tenant_id: &.{},
                chunks: ManagedVec<StoredChunk>.init(alloc),
                doc_chunk_index: ManagedStringMap<usize>.init(alloc),
                df_map: ManagedAutoMap<u64, u32>.init(alloc),
                active_chunks: 0,
                total_doc_len: 0,
                vector_dim: 0,
                vector_count: 0,
                raw_fp32_vec_bytes: 0,
                quantized_vec_bytes: 0,
                next_chunk_id: 1,
            },
            shared_locked: false,
            tenants: ManagedVec<TenantIndexBucket>.init(alloc),
            tenant_index: ManagedStringMap<usize>.init(alloc),
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, cfg: RagHubConfig): RagIndexHub! {
        if (cfg.bm25_k1 < 0.0 || cfg.bm25_b < 0.0 || cfg.bm25_b > 1.0) {
            return RagError.InvalidBm25Params;
        }
        if (cfg.zstd_level < 1 || cfg.zstd_level > 19) {
            return RagError.InvalidZstdLevel;
        }
        return RagIndexHub {
            alloc: alloc,
            bm25_k1: cfg.bm25_k1,
            bm25_b: cfg.bm25_b,
            zstd_level: cfg.zstd_level,
            max_archive_bytes: cfg.max_archive_bytes,
            shared_bucket: TenantIndexBucket {
                tenant_id: &.{},
                chunks: ManagedVec<StoredChunk>.init(alloc),
                doc_chunk_index: ManagedStringMap<usize>.init(alloc),
                df_map: ManagedAutoMap<u64, u32>.init(alloc),
                active_chunks: 0,
                total_doc_len: 0,
                vector_dim: 0,
                vector_count: 0,
                raw_fp32_vec_bytes: 0,
                quantized_vec_bytes: 0,
                next_chunk_id: 1,
            },
            shared_locked: false,
            tenants: ManagedVec<TenantIndexBucket>.init(alloc),
            tenant_index: ManagedStringMap<usize>.init(alloc),
        };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        _.shared_bucket.deinit(_.alloc);
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit();
        _.tenant_index.deinit();
    }

    fn getOrCreateTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return RagError.ReadOnlySharedKnowledge;
        if (idx := _.tenant_index.get(tenant_id)) {
            return idx;
        }
        const tid_copy = dupSlice(_.alloc, tenant_id)?;
        let bucket = TenantIndexBucket {
            tenant_id: tid_copy,
            chunks: ManagedVec<StoredChunk>.init(_.alloc),
            doc_chunk_index: ManagedStringMap<usize>.init(_.alloc),
            df_map: ManagedAutoMap<u64, u32>.init(_.alloc),
            active_chunks: 0,
            total_doc_len: 0,
            vector_dim: 0,
            vector_count: 0,
            raw_fp32_vec_bytes: 0,
            quantized_vec_bytes: 0,
            next_chunk_id: 1,
        };
        const new_idx = _.tenants.items.len;
        _.tenants.push(bucket) catch {
            bucket.deinit(_.alloc);
            return RagError.OutOfMemory;
        };
        _.tenant_index.put(_.tenants.items[new_idx].tenant_id, new_idx) catch {
            let popped = _.tenants.pop().?;
            popped.deinit(_.alloc);
            return RagError.OutOfMemory;
        };
        return new_idx;
    }

    // ------------------------------------------------------------------------
    // 6.1 Global Shared Read-Only Knowledge Base Management
    // ------------------------------------------------------------------------

    /// Inserts or updates a chunk in the global shared knowledge base (`tenant_id == ""`).
    /// Rejects with `ReadOnlySharedKnowledge` once `lockSharedKnowledge()` is called.
    pub fn upsertSharedChunk(
        *_,
        doc_id: []const u8,
        chunk_idx: u32,
        namespace: []const u8,
        text: []const u8,
        embedding: []const f32,
    ): u64! {
        if (_.shared_locked) return RagError.ReadOnlySharedKnowledge;
        return _.shared_bucket.upsertInternal(_.alloc, DocumentChunk {
            tenant_id: GLOBAL_TENANT_ID,
            doc_id: doc_id,
            chunk_idx: chunk_idx,
            namespace: namespace,
            text: text,
            embedding: embedding,
        });
    }

    /// Seals the global shared knowledge base as strictly read-only.
    pub fn lockSharedKnowledge(*_) {
        _.shared_locked = true;
    }

    pub fn isSharedKnowledgeLocked(): bool {
        return _.shared_locked;
    }

    pub fn sharedStats(): TenantIndexStats {
        return _.shared_bucket.stats();
    }

    // ------------------------------------------------------------------------
    // 6.2 Tenant Document Chunk CRUD
    // ------------------------------------------------------------------------

    /// Inserts or updates a document chunk for a specific tenant.
    /// Passing `tenant_id == ""` is always rejected with `ReadOnlySharedKnowledge`
    /// to prevent tenants from mutating the global shared knowledge base.
    pub fn upsertChunk(*_, chunk: DocumentChunk): u64! {
        if (chunk.tenant_id.len == 0) return RagError.ReadOnlySharedKnowledge;
        const idx = _.getOrCreateTenantIndex(chunk.tenant_id)?;
        return _.tenants.items[idx].upsertInternal(_.alloc, chunk);
    }

    /// Deletes all chunks belonging to `doc_id` within `tenant_id`.
    /// Returns the number of chunks removed.
    pub fn deleteDocument(*_, tenant_id: []const u8, doc_id: []const u8): usize! {
        if (tenant_id.len == 0) return RagError.ReadOnlySharedKnowledge;
        if (doc_id.len == 0) return RagError.EmptyDocId;
        const idx = _.tenant_index.get(tenant_id) orelse return RagError.TenantNotFound;
        const b = &_.tenants.items[idx];

        let removed: usize = 0;
        let i: usize = 0;
        while (i < b.chunks.items.len) {
            if (b.chunks.items[i].alive && std.mem.eql(u8, b.chunks.items[i].doc_id, doc_id)) {
                b.removeChunkAt(_.alloc, i);
                removed += 1;
            }
            i += 1;
        }
        return removed;
    }

    /// Deletes an entire tenant's index and releases all associated memory.
    pub fn deleteTenant(*_, tenant_id: []const u8): bool! {
        if (tenant_id.len == 0) return RagError.ReadOnlySharedKnowledge;
        const idx = _.tenant_index.get(tenant_id) orelse return false;
        * = _.tenant_index.remove(_.tenants.items[idx].tenant_id);
        _.tenants.items[idx].deinit(_.alloc);
        return true;
    }

    pub fn tenantStats(tenant_id: []const u8): TenantIndexStats! {
        if (tenant_id.len == 0) return _.shared_bucket.stats();
        const idx = _.tenant_index.get(tenant_id) orelse return RagError.TenantNotFound;
        return _.tenants.items[idx].stats();
    }

    // ------------------------------------------------------------------------
    // 6.3 Okapi BM25 Lexical Search
    // ------------------------------------------------------------------------

    pub fn searchBm25(
        tenant_id: []const u8,
        query: []const u8,
        opts: SearchOptions,
        out_alloc: std.mem.Allocator,
    ): SearchResultList! {
        if (query.len == 0) return RagError.EmptyQuery;
        if (opts.top_k == 0) return RagError.InvalidTopK;

        const q_tok = tokenizeText(_.alloc, query)?;
        defer {
            if (q_tok.terms.len > 0) {
                unsafe {
                    _.alloc.free(q_tok.terms);
                }
            }
        }

        if (q_tok.terms.len == 0) {
            return SearchResultList { items: &.{} };
        }

        const tenant_bucket_opt: (*const TenantIndexBucket)? = if (tenant_id.len > 0) blk: {
            if (t_idx := _.tenant_index.get(tenant_id)) {
                break :blk &_.tenants.items[t_idx];
            } else {
                break :blk null;
            }
        } else null;

        const use_shared = (tenant_id.len == 0) || (opts.include_shared && _.shared_bucket.active_chunks > 0);
        const primary_bucket: *const TenantIndexBucket = tenant_bucket_opt orelse &_.shared_bucket;
        const shared_df_opt: (*const ManagedAutoMap<u64, u32>)? =
            if (tenant_bucket_opt != null && use_shared) &_.shared_bucket.df_map else null;

        let total_docs: usize = 0;
        let total_len: u64 = 0;
        if (tb := tenant_bucket_opt) {
            total_docs += tb.active_chunks;
            total_len += tb.total_doc_len;
        }
        if (use_shared) {
            total_docs += _.shared_bucket.active_chunks;
            total_len += _.shared_bucket.total_doc_len;
        }
        if (total_docs == 0 || total_len == 0) {
            return SearchResultList { items: &.{} };
        }

        const total_docs_f: f64 = total_docs as f64;
        const avgdl: f64 = (total_len as f64) / total_docs_f;
        const k1: f64 = _.bm25_k1 as f64;
        const b_param: f64 = _.bm25_b as f64;

        let cands = ManagedVec<CandidateScore>.init(_.alloc);

        if (tb := tenant_bucket_opt) {
            let i: usize = 0;
            while (i < tb.chunks.items.len) {
                const c = &tb.chunks.items[i];
                if (c.alive && (opts.namespace.len == 0 || std.mem.eql(u8, c.namespace, opts.namespace))) {
                    const s = computeBm25ForChunk(c, q_tok.terms, &primary_bucket.df_map, shared_df_opt, total_docs_f, avgdl, k1, b_param);
                    if (s > 0.0) {
                        cands.push(CandidateScore {
                            is_shared: false,
                            slot: i,
                            chunk_id: c.chunk_id,
                            bm25_score: s,
                            vec_score: 0.0,
                            has_vec: false,
                            bm25_rank: 0,
                            vec_rank: 0,
                            rrf_score: s,
                        }) catch return RagError.OutOfMemory;
                    }
                }
                i += 1;
            }
        }

        if (use_shared) {
            let i: usize = 0;
            while (i < _.shared_bucket.chunks.items.len) {
                const c = &_.shared_bucket.chunks.items[i];
                if (c.alive && (opts.namespace.len == 0 || std.mem.eql(u8, c.namespace, opts.namespace))) {
                    const s = computeBm25ForChunk(c, q_tok.terms, &primary_bucket.df_map, shared_df_opt, total_docs_f, avgdl, k1, b_param);
                    if (s > 0.0) {
                        cands.push(CandidateScore {
                            is_shared: true,
                            slot: i,
                            chunk_id: c.chunk_id,
                            bm25_score: s,
                            vec_score: 0.0,
                            has_vec: false,
                            bm25_rank: 0,
                            vec_rank: 0,
                            rrf_score: s,
                        }) catch return RagError.OutOfMemory;
                    }
                }
                i += 1;
            }
        }

        sortCandidatesByBm25(cands.items);
        return _.materializeHits(tenant_bucket_opt, cands.items, opts.top_k, out_alloc);
    }

    // ------------------------------------------------------------------------
    // 6.4 Int8 Quantized Vector Cosine Search
    // ------------------------------------------------------------------------

    pub fn searchVector(
        tenant_id: []const u8,
        query_embedding: []const f32,
        opts: SearchOptions,
        out_alloc: std.mem.Allocator,
    ): SearchResultList! {
        if (query_embedding.len == 0) return RagError.EmptyVector;
        if (opts.top_k == 0) return RagError.InvalidTopK;

        const tenant_bucket_opt: (*const TenantIndexBucket)? = if (tenant_id.len > 0) blk: {
            if (t_idx := _.tenant_index.get(tenant_id)) {
                break :blk &_.tenants.items[t_idx];
            } else {
                break :blk null;
            }
        } else null;

        const use_shared = (tenant_id.len == 0) || (opts.include_shared && _.shared_bucket.active_chunks > 0);

        let cands = ManagedVec<CandidateScore>.init(_.alloc);

        if (tb := tenant_bucket_opt) {
            if (tb.vector_dim > 0 && tb.vector_dim != query_embedding.len) {
                return RagError.DimensionMismatch;
            }
            let i: usize = 0;
            while (i < tb.chunks.items.len) {
                const c = &tb.chunks.items[i];
                if (c.alive && c.vec.dim() > 0 && (opts.namespace.len == 0 || std.mem.eql(u8, c.namespace, opts.namespace))) {
                    const sim = cosineSimilarityQueryF32(&c.vec, query_embedding)?;
                    cands.push(CandidateScore {
                        is_shared: false,
                        slot: i,
                        chunk_id: c.chunk_id,
                        bm25_score: 0.0,
                        vec_score: sim,
                        has_vec: true,
                        bm25_rank: 0,
                        vec_rank: 0,
                        rrf_score: sim,
                    }) catch return RagError.OutOfMemory;
                }
                i += 1;
            }
        }

        if (use_shared) {
            if (_.shared_bucket.vector_dim > 0 && _.shared_bucket.vector_dim != query_embedding.len) {
                return RagError.DimensionMismatch;
            }
            let i: usize = 0;
            while (i < _.shared_bucket.chunks.items.len) {
                const c = &_.shared_bucket.chunks.items[i];
                if (c.alive && c.vec.dim() > 0 && (opts.namespace.len == 0 || std.mem.eql(u8, c.namespace, opts.namespace))) {
                    const sim = cosineSimilarityQueryF32(&c.vec, query_embedding)?;
                    cands.push(CandidateScore {
                        is_shared: true,
                        slot: i,
                        chunk_id: c.chunk_id,
                        bm25_score: 0.0,
                        vec_score: sim,
                        has_vec: true,
                        bm25_rank: 0,
                        vec_rank: 0,
                        rrf_score: sim,
                    }) catch return RagError.OutOfMemory;
                }
                i += 1;
            }
        }

        sortCandidatesByVec(cands.items);
        return _.materializeHits(tenant_bucket_opt, cands.items, opts.top_k, out_alloc);
    }

    // ------------------------------------------------------------------------
    // 6.5 Reciprocal Rank Fusion (RRF) Hybrid Search
    // ------------------------------------------------------------------------

    pub fn searchHybrid(
        tenant_id: []const u8,
        query: []const u8,
        query_embedding: []const f32,
        opts: HybridSearchOptions,
        out_alloc: std.mem.Allocator,
    ): SearchResultList! {
        if (query.len == 0 && query_embedding.len == 0) return RagError.EmptyQuery;
        if (opts.top_k == 0) return RagError.InvalidTopK;
        if (opts.rrf_k <= 0.0 || opts.weight_bm25 < 0.0 || opts.weight_vec < 0.0) {
            return RagError.InvalidRrfParams;
        }

        const q_tok = if (query.len > 0) tokenizeText(_.alloc, query)? else TokenizedDoc { terms: &.{}, doc_len: 0 };
        defer {
            if (q_tok.terms.len > 0) {
                unsafe {
                    _.alloc.free(q_tok.terms);
                }
            }
        }

        const tenant_bucket_opt: (*const TenantIndexBucket)? = if (tenant_id.len > 0) blk: {
            if (t_idx := _.tenant_index.get(tenant_id)) {
                break :blk &_.tenants.items[t_idx];
            } else {
                break :blk null;
            }
        } else null;

        const use_shared = (tenant_id.len == 0) || (opts.include_shared && _.shared_bucket.active_chunks > 0);
        const primary_bucket: *const TenantIndexBucket = tenant_bucket_opt orelse &_.shared_bucket;
        const shared_df_opt: (*const ManagedAutoMap<u64, u32>)? =
            if (tenant_bucket_opt != null && use_shared) &_.shared_bucket.df_map else null;

        let total_docs: usize = 0;
        let total_len: u64 = 0;
        if (tb := tenant_bucket_opt) {
            if (query_embedding.len > 0 && tb.vector_dim > 0 && tb.vector_dim != query_embedding.len) {
                return RagError.DimensionMismatch;
            }
            total_docs += tb.active_chunks;
            total_len += tb.total_doc_len;
        }
        if (use_shared) {
            if (query_embedding.len > 0 && _.shared_bucket.vector_dim > 0 && _.shared_bucket.vector_dim != query_embedding.len) {
                return RagError.DimensionMismatch;
            }
            total_docs += _.shared_bucket.active_chunks;
            total_len += _.shared_bucket.total_doc_len;
        }
        if (total_docs == 0) {
            return SearchResultList { items: &.{} };
        }

        const total_docs_f: f64 = total_docs as f64;
        const avgdl: f64 = if (total_len > 0) ((total_len as f64) / total_docs_f) else 0.0;
        const k1: f64 = _.bm25_k1 as f64;
        const b_param: f64 = _.bm25_b as f64;

        let cands = ManagedVec<CandidateScore>.init(_.alloc);

        if (tb := tenant_bucket_opt) {
            let i: usize = 0;
            while (i < tb.chunks.items.len) {
                const c = &tb.chunks.items[i];
                if (c.alive && (opts.namespace.len == 0 || std.mem.eql(u8, c.namespace, opts.namespace))) {
                    const bm25 = if (q_tok.terms.len > 0)
                        computeBm25ForChunk(c, q_tok.terms, &primary_bucket.df_map, shared_df_opt, total_docs_f, avgdl, k1, b_param)
                    else
                        0.0;
                    const has_v = (query_embedding.len > 0 && c.vec.dim() > 0);
                    const vs = if (has_v) cosineSimilarityQueryF32(&c.vec, query_embedding)? else 0.0;
                    if (bm25 > 0.0 || has_v) {
                        cands.push(CandidateScore {
                            is_shared: false,
                            slot: i,
                            chunk_id: c.chunk_id,
                            bm25_score: bm25,
                            vec_score: vs,
                            has_vec: has_v,
                            bm25_rank: 0,
                            vec_rank: 0,
                            rrf_score: 0.0,
                        }) catch return RagError.OutOfMemory;
                    }
                }
                i += 1;
            }
        }

        if (use_shared) {
            let i: usize = 0;
            while (i < _.shared_bucket.chunks.items.len) {
                const c = &_.shared_bucket.chunks.items[i];
                if (c.alive && (opts.namespace.len == 0 || std.mem.eql(u8, c.namespace, opts.namespace))) {
                    const bm25 = if (q_tok.terms.len > 0)
                        computeBm25ForChunk(c, q_tok.terms, &primary_bucket.df_map, shared_df_opt, total_docs_f, avgdl, k1, b_param)
                    else
                        0.0;
                    const has_v = (query_embedding.len > 0 && c.vec.dim() > 0);
                    const vs = if (has_v) cosineSimilarityQueryF32(&c.vec, query_embedding)? else 0.0;
                    if (bm25 > 0.0 || has_v) {
                        cands.push(CandidateScore {
                            is_shared: true,
                            slot: i,
                            chunk_id: c.chunk_id,
                            bm25_score: bm25,
                            vec_score: vs,
                            has_vec: has_v,
                            bm25_rank: 0,
                            vec_rank: 0,
                            rrf_score: 0.0,
                        }) catch return RagError.OutOfMemory;
                    }
                }
                i += 1;
            }
        }

        if (cands.items.len == 0) {
            return SearchResultList { items: &.{} };
        }

        // Assign 1-based BM25 ranks for candidates with positive lexical score
        sortCandidatesByBm25(cands.items);
        let r: usize = 0;
        let i: usize = 0;
        while (i < cands.items.len) {
            if (cands.items[i].bm25_score > 0.0) {
                r += 1;
                cands.items[i].bm25_rank = r;
            }
            i += 1;
        }

        // Assign 1-based vector ranks for candidates with embeddings
        sortCandidatesByVec(cands.items);
        r = 0;
        i = 0;
        while (i < cands.items.len) {
            if (cands.items[i].has_vec) {
                r += 1;
                cands.items[i].vec_rank = r;
            }
            i += 1;
        }

        // Compute Reciprocal Rank Fusion score: w_bm25/(k + r_bm25) + w_vec/(k + r_vec)
        i = 0;
        while (i < cands.items.len) {
            let fused: f32 = 0.0;
            if (cands.items[i].bm25_rank > 0) {
                fused += opts.weight_bm25 / (opts.rrf_k + (cands.items[i].bm25_rank as f32));
            }
            if (cands.items[i].vec_rank > 0) {
                fused += opts.weight_vec / (opts.rrf_k + (cands.items[i].vec_rank as f32));
            }
            cands.items[i].rrf_score = fused;
            i += 1;
        }

        sortCandidatesByRrf(cands.items);
        return _.materializeHits(tenant_bucket_opt, cands.items, opts.top_k, out_alloc);
    }

    fn materializeHits(
        tenant_bucket_opt: (*const TenantIndexBucket)?,
        cands: []const CandidateScore,
        top_k: usize,
        out_alloc: std.mem.Allocator,
    ): SearchResultList! {
        const count = if (cands.len < top_k) cands.len else top_k;
        if (count == 0) {
            return SearchResultList { items: &.{} };
        }

        let hits = unsafe { out_alloc.alloc(RagHit, count) } catch return RagError.OutOfMemory;
        let filled: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < filled) {
                hits[j].deinit(out_alloc);
                j += 1;
            }
            unsafe {
                out_alloc.free(hits);
            }
        }

        let i: usize = 0;
        while (i < count) {
            const cand = cands[i];
            const src: *const StoredChunk = if (cand.is_shared)
                &_.shared_bucket.chunks.items[cand.slot]
            else
                &tenant_bucket_opt.?.chunks.items[cand.slot];

            const doc_copy = dupSlice(out_alloc, src.doc_id)?;
            errdefer {
                if (doc_copy.len > 0) {
                    unsafe {
                        out_alloc.free(doc_copy);
                    }
                }
            }
            const ns_copy = dupSlice(out_alloc, src.namespace)?;
            errdefer {
                if (ns_copy.len > 0) {
                    unsafe {
                        out_alloc.free(ns_copy);
                    }
                }
            }
            const text_copy = dupSlice(out_alloc, src.text)?;

            hits[i] = RagHit {
                doc_id: doc_copy,
                chunk_idx: src.chunk_idx,
                namespace: ns_copy,
                rrf_score: cand.rrf_score,
                bm25_score: cand.bm25_score,
                vec_score: cand.vec_score,
                text: text_copy,
                is_shared: cand.is_shared,
            };
            filled += 1;
            i += 1;
        }

        return SearchResultList { items: hits };
    }

    // ------------------------------------------------------------------------
    // 6.6 RFC 8878 Zstd ("RAG1") Tenant Archive & Cross-Instance Restore
    // ------------------------------------------------------------------------

    pub fn exportTenantArchive(tenant_id: []const u8, out_alloc: std.mem.Allocator): []u8! {
        if (tenant_id.len == 0) return RagError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return RagError.TenantNotFound;
        const b = &_.tenants.items[idx];

        let w = BinWriter.init(_.alloc);
        defer w.deinit();

        w.writeSlice(b.tenant_id)?;
        w.writeU64(b.next_chunk_id)?;
        w.writeU32(b.vector_dim as u32)?;
        w.writeU32(b.active_chunks as u32)?;

        let written_chunks: u32 = 0;
        let i: usize = 0;
        while (i < b.chunks.items.len) {
            if (b.chunks.items[i].alive) {
                const c = &b.chunks.items[i];
                w.writeU64(c.chunk_id)?;
                w.writeSlice(c.doc_id)?;
                w.writeU32(c.chunk_idx)?;
                w.writeSlice(c.namespace)?;
                w.writeSlice(c.text)?;
                w.writeF32(c.vec.scale)?;
                w.writeF32(c.vec.norm_i8)?;
                w.writeI8Slice(c.vec.data)?;
                written_chunks += 1;
            }
            i += 1;
        }

        const raw = w.buf.items;
        const raw_hash = fnv1a64(raw);

        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return RagError.CompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(compressed);
            }
        }

        const comp_hash = fnv1a64(compressed);
        let frame = unsafe { out_alloc.alloc(u8, RAG_HEADER_SIZE + compressed.len) } catch return RagError.OutOfMemory;

        @memcpy(frame[0..4], RAG_MAGIC);
        frame[4] = RAG_VERSION;
        frame[5] = RAG_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], raw.len as u32, .little);
        std.mem.writeInt(u32, frame[12..16], compressed.len as u32, .little);
        std.mem.writeInt(u32, frame[16..20], written_chunks, .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        @memcpy(frame[RAG_HEADER_SIZE..], compressed);

        return frame;
    }

    pub fn importTenantArchive(*_, expected_tenant_id: []const u8, archive: []const u8): RestoreReport! {
        if (expected_tenant_id.len == 0) return RagError.EmptyTenantId;

        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.max_archive_bytes) return RagError.InvalidArchive;

        const raw = zstdDecompress(_.alloc, archive[RAG_HEADER_SIZE..], _.max_archive_bytes) catch {
            return RagError.DecompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(raw);
            }
        }

        if (raw.len != (hdr.raw_size as usize)) return RagError.InvalidArchive;
        if (fnv1a64(raw) != hdr.raw_fnv1a) return RagError.ChecksumMismatch;

        let r = BinReader.init(raw);
        const archived_tid = r.readSlice()?;
        if (!std.mem.eql(u8, archived_tid, expected_tenant_id)) {
            return RagError.TenantMismatch;
        }

        const next_chunk_id = r.readU64()?;
        const vector_dim = (r.readU32()?) as usize;
        const chunk_count = (r.readU32()?) as usize;

        if (chunk_count != (hdr.chunk_count as usize)) return RagError.InvalidArchive;

        const tid_copy = dupSlice(_.alloc, expected_tenant_id)?;
        let staged = TenantIndexBucket {
            tenant_id: tid_copy,
            chunks: ManagedVec<StoredChunk>.init(_.alloc),
            doc_chunk_index: ManagedStringMap<usize>.init(_.alloc),
            df_map: ManagedAutoMap<u64, u32>.init(_.alloc),
            active_chunks: 0,
            total_doc_len: 0,
            vector_dim: vector_dim,
            vector_count: 0,
            raw_fp32_vec_bytes: 0,
            quantized_vec_bytes: 0,
            next_chunk_id: next_chunk_id,
        };
        errdefer staged.deinit(_.alloc);

        let c_idx: usize = 0;
        while (c_idx < chunk_count) {
            const chunk_id = r.readU64()?;
            const doc_id = r.readSlice()?;
            const chunk_idx = r.readU32()?;
            const namespace = r.readSlice()?;
            const text = r.readSlice()?;
            const vec_scale = r.readF32()?;
            const vec_norm = r.readF32()?;
            const vec_data = r.readI8Slice(_.alloc)?;
            errdefer {
                if (vec_data.len > 0) {
                    unsafe {
                        _.alloc.free(vec_data);
                    }
                }
            }

            if (doc_id.len == 0 || text.len == 0) return RagError.InvalidArchive;
            if (vec_data.len > 0 && vector_dim > 0 && vec_data.len != vector_dim) {
                return RagError.InvalidArchive;
            }

            const doc_key = makeDocChunkKey(_.alloc, doc_id, chunk_idx)?;
            errdefer {
                unsafe {
                    _.alloc.free(doc_key);
                }
            }

            const tok = tokenizeText(_.alloc, text)?;
            errdefer {
                if (tok.terms.len > 0) {
                    unsafe {
                        _.alloc.free(tok.terms);
                    }
                }
            }

            const doc_copy = dupSlice(_.alloc, doc_id)?;
            errdefer {
                if (doc_copy.len > 0) {
                    unsafe {
                        _.alloc.free(doc_copy);
                    }
                }
            }

            const ns_copy = dupSlice(_.alloc, namespace)?;
            errdefer {
                if (ns_copy.len > 0) {
                    unsafe {
                        _.alloc.free(ns_copy);
                    }
                }
            }

            const text_copy = dupSlice(_.alloc, text)?;
            errdefer {
                if (text_copy.len > 0) {
                    unsafe {
                        _.alloc.free(text_copy);
                    }
                }
            }

            const qvec = QuantizedVec {
                data: vec_data,
                scale: vec_scale,
                norm_i8: vec_norm,
            };

            const slot = staged.chunks.items.len;
            staged.chunks.push(StoredChunk {
                chunk_id: chunk_id,
                doc_id: doc_copy,
                chunk_idx: chunk_idx,
                namespace: ns_copy,
                doc_key: doc_key,
                text: text_copy,
                doc_len: tok.doc_len,
                terms: tok.terms,
                vec: qvec,
                alive: true,
            }) catch return RagError.OutOfMemory;

            staged.doc_chunk_index.put(staged.chunks.items[slot].doc_key, slot) catch {
                return RagError.OutOfMemory;
            };
            staged.addTermStats(_.alloc, staged.chunks.items[slot].terms, tok.doc_len)?;
            staged.active_chunks += 1;

            if (staged.chunks.items[slot].vec.dim() > 0) {
                if (staged.vector_dim == 0) staged.vector_dim = staged.chunks.items[slot].vec.dim();
                staged.vector_count += 1;
                staged.raw_fp32_vec_bytes += staged.chunks.items[slot].vec.rawFp32Bytes() as u64;
                staged.quantized_vec_bytes += staged.chunks.items[slot].vec.quantizedPayloadBytes() as u64;
            }

            c_idx += 1;
        }

        if (r.pos != raw.len) return RagError.InvalidArchive;

        const savings_bps: u32 = if (staged.raw_fp32_vec_bytes > 0)
            ((((staged.raw_fp32_vec_bytes - staged.quantized_vec_bytes) * (BPS_SCALE as u64)) / staged.raw_fp32_vec_bytes) as u32)
        else
            0;

        // Commit staged tenant bucket atomically
        if (existing_idx := _.tenant_index.get(expected_tenant_id)) {
            * = _.tenant_index.remove(_.tenants.items[existing_idx].tenant_id);
            _.tenants.items[existing_idx].deinit(_.alloc);
            _.tenants.items[existing_idx] = staged;
            _.tenant_index.put(_.tenants.items[existing_idx].tenant_id, existing_idx) catch {
                return RagError.OutOfMemory;
            };
        } else {
            const new_idx = _.tenants.items.len;
            _.tenants.push(staged) catch return RagError.OutOfMemory;
            _.tenant_index.put(_.tenants.items[new_idx].tenant_id, new_idx) catch {
                let popped = _.tenants.pop().?;
                popped.deinit(_.alloc);
                return RagError.OutOfMemory;
            };
        }

        return RestoreReport {
            chunks_restored: chunk_count,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
            compression_ratio_bps: hdr.compressionRatioBps(),
            vector_memory_savings_bps: savings_bps,
        };
    }
}
