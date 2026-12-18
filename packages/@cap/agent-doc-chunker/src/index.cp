// @cap/agent-doc-chunker — Pure-CP, zero-FFI multi-tenant structured document chunking,
// content-hash incremental deduplication, verifiable anti-hallucination citation anchor,
// and RFC 8878 Zstd ("DCK1") cold archive engine for CapRead / CapCode / CapClaw RAG ingestion.
//
// Architecture:
//   1. Four Format-Aware Structural Chunkers (`chunkDocument`):
//      - `DocFormat.Markdown`: tracks 6-level ATX heading breadcrumbs (e.g. `Guide > Auth > OAuth`)
//        injected into every chunk anchor, never splits inside fenced code blocks (``` / ~~~) or
//        Markdown table rows, and respects UTF-8 multi-byte boundaries.
//      - `DocFormat.Code`: splits on function/class/struct/enum/trait/def boundaries (`fn `,
//        `pub fn `, `class `, `struct `, `def `, etc.), attaches leading doc comments, extracts
//        symbol names, and records exact `line_start..line_end` line numbers.
//      - `DocFormat.Prose`: UTF-8 multi-byte safe (CJK/Emoji never split) paragraph and sentence
//        boundary chunking with configurable `max_chunk_bytes` and sliding-window `overlap_bytes`.
//      - `DocFormat.JsonLines`: splits strictly along newline record boundaries without bisecting
//        any JSON record.
//   2. Content-Hash Incremental Diff Engine (`diffDocumentChunks`):
//      - Uses dual FNV-1a64 + SHA-256 content hashes to classify chunks into `Unchanged`, `Added`,
//        and `Removed`, enabling RAG re-indexing pipelines to skip redundant vector embedding
//        computation (typically saving 80–95% of embedding cost).
//   3. Verifiable Anti-Hallucination Citation Anchors (`CitationAnchor` & `verifyCitationQuote`):
//      - Every chunk carries `(doc_id, chunk_index, byte_start, byte_end, line_start, line_end,
//        heading_path, symbol_name, content_hash, sha256_digest)`.
//      - Exact substring & content-hash quote verification rejects fabricated or altered LLM
//        citations while returning exact document byte offset and line span on match.
//   4. Multi-Tenant Document Chunk Registry (`DocChunkerHub`) & RFC 8878 Zstd ("DCK1") Archive:
//      - Strict tenant isolation with incremental update diffing, operational metrics & Markdown
//        report generation.
//      - 36-byte dual FNV-1a64 self-verifying `"DCK1"` frame compressed via `cap:pack`
//        `zstdCompressWithLevel`/`zstdDecompress`, supporting full and single-tenant export,
//        single-bit tamper detection (`ChecksumMismatch`), and lossless cross-instance restore.
//
// Zero external C/FFI deps, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const DCK_MAGIC: []const u8 = "DCK1";
pub const DCK_VERSION: u8 = 1;
pub const DCK_HEADER_SIZE: usize = 36;
pub const DCK_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_MAX_CHUNK_BYTES: usize = 1024;
pub const DEFAULT_MIN_CHUNK_BYTES: usize = 64;
pub const DEFAULT_OVERLAP_BYTES: usize = 128;
pub const DEFAULT_MAX_HEADING_DEPTH: usize = 6;
pub const DEFAULT_MAX_TENANTS: usize = 2_048;
pub const DEFAULT_MAX_DOCS_PER_TENANT: usize = 4_096;
pub const DEFAULT_MAX_CHUNKS_PER_DOC: usize = 16_384;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;
pub const BPS_SCALE: u32 = 10_000;
pub const NO_INDEX: u32 = 0xffff_ffff;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Configuration
// ============================================================================

pub err DocChunkerError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyDocId,
    EmptyDocument,
    EmptyQuote,
    InvalidChunkParams,
    OverlapTooLarge,
    TenantNotFound,
    TenantCapacityExceeded,
    DocumentNotFound,
    DocumentCapacityExceeded,
    ChunkNotFound,
    ChunkCapacityExceeded,
    InvalidAnchorRange,
    ArchiveTooSmall,
    ArchiveTooLarge,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    UnsupportedArchiveFlags,
    ChecksumMismatch,
    CorruptArchive,
    ZstdError,
}

pub enum DocFormat: u8 {
    Markdown = 0,
    Code = 1,
    Prose = 2,
    JsonLines = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            DocFormat.Markdown => "markdown",
            DocFormat.Code => "code",
            DocFormat.Prose => "prose",
            DocFormat.JsonLines => "jsonl",
        };
    }

    pub static fn fromU8(v: u8): DocFormat! {
        return switch (v) {
            0 => DocFormat.Markdown,
            1 => DocFormat.Code,
            2 => DocFormat.Prose,
            3 => DocFormat.JsonLines,
            else => error.CorruptArchive,
        };
    }
}

pub enum ChunkKind: u8 {
    MarkdownSection = 0,
    MarkdownCodeBlock = 1,
    MarkdownTable = 2,
    CodeSymbol = 3,
    CodePreamble = 4,
    ProseParagraph = 5,
    JsonRecordBatch = 6,

    pub fn asStr(): []const u8 {
        return switch (_) {
            ChunkKind.MarkdownSection => "markdown_section",
            ChunkKind.MarkdownCodeBlock => "markdown_code_block",
            ChunkKind.MarkdownTable => "markdown_table",
            ChunkKind.CodeSymbol => "code_symbol",
            ChunkKind.CodePreamble => "code_preamble",
            ChunkKind.ProseParagraph => "prose_paragraph",
            ChunkKind.JsonRecordBatch => "json_record_batch",
        };
    }

    pub static fn fromU8(v: u8): ChunkKind! {
        return switch (v) {
            0 => ChunkKind.MarkdownSection,
            1 => ChunkKind.MarkdownCodeBlock,
            2 => ChunkKind.MarkdownTable,
            3 => ChunkKind.CodeSymbol,
            4 => ChunkKind.CodePreamble,
            5 => ChunkKind.ProseParagraph,
            6 => ChunkKind.JsonRecordBatch,
            else => error.CorruptArchive,
        };
    }
}

pub enum DiffStatus: u8 {
    Unchanged = 0,
    Added = 1,
    Removed = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            DiffStatus.Unchanged => "unchanged",
            DiffStatus.Added => "added",
            DiffStatus.Removed => "removed",
        };
    }

    pub static fn fromU8(v: u8): DiffStatus! {
        return switch (v) {
            0 => DiffStatus.Unchanged,
            1 => DiffStatus.Added,
            2 => DiffStatus.Removed,
            else => error.CorruptArchive,
        };
    }
}

pub enum CitationFailureReason: u8 {
    None = 0,
    EmptyQuote = 1,
    TenantNotFound = 2,
    DocumentNotFound = 3,
    ChunkIndexOutOfRange = 4,
    HashMismatch = 5,
    QuoteNotFound = 6,
    ByteRangeMismatch = 7,
    HeadingPathMismatch = 8,

    pub fn asStr(): []const u8 {
        return switch (_) {
            CitationFailureReason.None => "none",
            CitationFailureReason.EmptyQuote => "empty_quote",
            CitationFailureReason.TenantNotFound => "tenant_not_found",
            CitationFailureReason.DocumentNotFound => "document_not_found",
            CitationFailureReason.ChunkIndexOutOfRange => "chunk_index_out_of_range",
            CitationFailureReason.HashMismatch => "hash_mismatch",
            CitationFailureReason.QuoteNotFound => "quote_not_found",
            CitationFailureReason.ByteRangeMismatch => "byte_range_mismatch",
            CitationFailureReason.HeadingPathMismatch => "heading_path_mismatch",
        };
    }
}

pub struct ChunkConfig {
    format: DocFormat = DocFormat.Markdown,
    max_chunk_bytes: usize = DEFAULT_MAX_CHUNK_BYTES,
    min_chunk_bytes: usize = DEFAULT_MIN_CHUNK_BYTES,
    overlap_bytes: usize = DEFAULT_OVERLAP_BYTES,
    preserve_code_blocks: bool = true,
    preserve_tables: bool = true,
    include_heading_prefix: bool = true,
    heading_separator: []const u8 = " > ",
    trim_whitespace: bool = true,

    pub fn validate(): void! {
        if (_.max_chunk_bytes < 16) {
            return error.InvalidChunkParams;
        }
        if (_.min_chunk_bytes > _.max_chunk_bytes) {
            return error.InvalidChunkParams;
        }
        if (_.overlap_bytes >= _.max_chunk_bytes) {
            return error.OverlapTooLarge;
        }
    }
}

pub struct HubConfig {
    max_tenants: usize = DEFAULT_MAX_TENANTS,
    max_docs_per_tenant: usize = DEFAULT_MAX_DOCS_PER_TENANT,
    max_chunks_per_doc: usize = DEFAULT_MAX_CHUNKS_PER_DOC,
    zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_tenants == 0 || _.max_docs_per_tenant == 0 || _.max_chunks_per_doc == 0) {
            return error.InvalidConfig;
        }
        if (_.zstd_level < 1 || _.zstd_level > 22) {
            return error.InvalidConfig;
        }
        if (_.max_archive_bytes < DCK_HEADER_SIZE) {
            return error.InvalidConfig;
        }
    }
}

// ============================================================================
// 2. Public Data Structures with Deterministic RAII
// ============================================================================

pub struct CitationAnchor {
    alloc: std.mem.Allocator,
    doc_id: []u8,
    chunk_index: u32,
    byte_start: u32,
    byte_end: u32,
    line_start: u32,
    line_end: u32,
    heading_path: []u8,
    symbol_name: []u8,
    content_hash: u64,
    sha256_digest: [32]u8,
    freed: bool = false,

    pub fn clone(out_alloc: std.mem.Allocator): CitationAnchor! {
        const d = dupSlice(out_alloc, _.doc_id)?;
        errdefer if (d.len > 0) out_alloc.free(d);
        const h = dupSlice(out_alloc, _.heading_path)?;
        errdefer if (h.len > 0) out_alloc.free(h);
        const s = dupSlice(out_alloc, _.symbol_name)?;
        errdefer if (s.len > 0) out_alloc.free(s);
        return CitationAnchor {
            alloc: out_alloc,
            doc_id: d,
            chunk_index: _.chunk_index,
            byte_start: _.byte_start,
            byte_end: _.byte_end,
            line_start: _.line_start,
            line_end: _.line_end,
            heading_path: h,
            symbol_name: s,
            content_hash: _.content_hash,
            sha256_digest: _.sha256_digest,
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        if (_.doc_id.len > 0) {
            _.alloc.free(_.doc_id);
            _.doc_id = &.{};
        }
        if (_.heading_path.len > 0) {
            _.alloc.free(_.heading_path);
            _.heading_path = &.{};
        }
        if (_.symbol_name.len > 0) {
            _.alloc.free(_.symbol_name);
            _.symbol_name = &.{};
        }
        _.freed = true;
    }
}

pub struct DocumentChunk {
    alloc: std.mem.Allocator,
    kind: ChunkKind,
    text: []u8,
    token_estimate: u32,
    anchor: CitationAnchor,
    freed: bool = false,

    pub fn clone(out_alloc: std.mem.Allocator): DocumentChunk! {
        const t = dupSlice(out_alloc, _.text)?;
        errdefer if (t.len > 0) out_alloc.free(t);
        let a = _.anchor.clone(out_alloc)?;
        errdefer a.deinit();
        return DocumentChunk {
            alloc: out_alloc,
            kind: _.kind,
            text: t,
            token_estimate: _.token_estimate,
            anchor: a,
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        if (_.text.len > 0) {
            _.alloc.free(_.text);
            _.text = &.{};
        }
        _.anchor.deinit();
        _.freed = true;
    }
}

pub struct ChunkResult {
    alloc: std.mem.Allocator,
    doc_id: []u8,
    format: DocFormat,
    source_bytes: u32,
    source_lines: u32,
    doc_hash: u64,
    chunks: []DocumentChunk,
    freed: bool = false,

    pub fn len(): usize {
        return _.chunks.len;
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        if (_.doc_id.len > 0) {
            _.alloc.free(_.doc_id);
            _.doc_id = &.{};
        }
        let i: usize = 0;
        while (i < _.chunks.len) {
            _.chunks[i].deinit();
            i += 1;
        }
        if (_.chunks.len > 0) {
            _.alloc.free(_.chunks);
            _.chunks = &.{};
        }
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct ChunkDiffEntry {
    status: DiffStatus,
    old_chunk_index: u32,
    new_chunk_index: u32,
    content_hash: u64,
    byte_len: u32,
}

pub struct ChunkDiffReport {
    alloc: std.mem.Allocator,
    unchanged_count: u32,
    added_count: u32,
    removed_count: u32,
    unchanged_bytes: u64,
    added_bytes: u64,
    removed_bytes: u64,
    entries: []ChunkDiffEntry,
    freed: bool = false,

    pub fn embeddingSavingsBps(): u32 {
        const total_new = @as(u64, _.unchanged_count) + @as(u64, _.added_count);
        if (total_new == 0) {
            return 0;
        }
        return @as(u32, @intCast((@as(u64, _.unchanged_count) * @as(u64, BPS_SCALE)) / total_new));
    }

    pub fn embeddingSavingsPercent(): f64 {
        return @as(f64, @floatFromInt(_.embeddingSavingsBps())) / 100.0;
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        if (_.entries.len > 0) {
            _.alloc.free(_.entries);
            _.entries = &.{};
        }
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct CitationVerifyResult {
    alloc: std.mem.Allocator,
    verified: bool,
    reason: CitationFailureReason,
    matched_byte_offset: u32,
    matched_line_start: u32,
    matched_line_end: u32,
    content_hash: u64,
    heading_path: []u8,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        if (_.heading_path.len > 0) {
            _.alloc.free(_.heading_path);
            _.heading_path = &.{};
        }
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct IngestDocReport {
    doc_hash: u64,
    total_chunks: u32,
    unchanged_chunks: u32,
    added_chunks: u32,
    removed_chunks: u32,
    embedding_savings_bps: u32,
    version: u32,
    is_update: bool,
}

pub struct TenantDocStats {
    doc_count: u32,
    chunk_count: u32,
    total_source_bytes: u64,
    total_chunk_bytes: u64,
    total_tokens_est: u64,
    total_ingests: u64,
    total_reused_chunks: u64,
    total_embedded_chunks: u64,
}

pub struct HubMetrics {
    tenant_count: u32,
    doc_count: u32,
    chunk_count: u32,
    total_source_bytes: u64,
    total_chunk_bytes: u64,
    total_ingests: u64,
    total_reused_chunks: u64,
    total_embedded_chunks: u64,
    total_citation_checks: u64,
    total_citation_passed: u64,
    total_citation_rejected: u64,
}

pub struct ArchiveHeader {
    version: u8,
    flags: u8,
    raw_len: u64,
    compressed_len: u64,
    raw_checksum: u64,
    frame_checksum: u64,
    doc_count: u32,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_len == 0) {
            return 0;
        }
        return @as(u32, @intCast((_.compressed_len * @as(u64, BPS_SCALE)) / _.raw_len));
    }
}

pub struct ArchiveImportReport {
    tenants_imported: u32,
    docs_imported: u32,
    chunks_imported: u32,
    raw_bytes: u64,
    compressed_bytes: u64,
}

// ============================================================================
// 3. Low-Level Utilities: UTF-8 Safety, Hashing, LineIndex, Token Estimator
// ============================================================================

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) {
        return &.{};
    }
    const buf = alloc.alloc(u8, src.len) catch return error.OutOfMemory;
    @memcpy(buf, src);
    return buf;
}

pub fn isUtf8Continuation(b: u8): bool {
    return (b & 0xc0) == 0x80;
}

pub fn utf8SeqLen(lead: u8): usize {
    if (lead < 0x80) {
        return 1;
    }
    if ((lead & 0xe0) == 0xc0) {
        return 2;
    }
    if ((lead & 0xf0) == 0xe0) {
        return 3;
    }
    if ((lead & 0xf8) == 0xf0) {
        return 4;
    }
    return 1;
}

pub fn floorUtf8Boundary(text: []const u8, pos: usize): usize {
    if (pos == 0 || text.len == 0) {
        return 0;
    }
    let idx = if (pos > text.len) text.len else pos;
    if (idx == text.len) {
        return idx;
    }
    while (idx > 0 && isUtf8Continuation(text[idx])) {
        idx -= 1;
    }
    return idx;
}

pub fn ceilUtf8Boundary(text: []const u8, pos: usize): usize {
    if (pos >= text.len) {
        return text.len;
    }
    let idx = pos;
    while (idx < text.len && isUtf8Continuation(text[idx])) {
        idx += 1;
    }
    return idx;
}

pub fn isValidUtf8Slice(text: []const u8): bool {
    return std.unicode.utf8ValidateSlice(text);
}

pub fn computeFnv1a64(data: []const u8): u64 {
    let hash: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        hash ^= @as(u64, data[i]);
        hash *%= FNV_PRIME;
        i += 1;
    }
    return hash;
}

fn fnv1aUpdate(hash_in: u64, data: []const u8): u64 {
    let hash = hash_in;
    let i: usize = 0;
    while (i < data.len) {
        hash ^= @as(u64, data[i]);
        hash *%= FNV_PRIME;
        i += 1;
    }
    return hash;
}

fn fnv1aUpdateU64(hash_in: u64, val: u64): u64 {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, &buf, val, .little);
    return fnv1aUpdate(hash_in, &buf);
}

pub fn computeSha256(data: []const u8): [32]u8 {
    let out: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(data, &out, .{});
    return out;
}

pub fn digestEql(a: [32]u8, b: [32]u8): bool {
    return std.mem.eql(u8, &a, &b);
}

pub fn digestToHex(digest: [32]u8): [64]u8 {
    const hex_chars = "0123456789abcdef";
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        out[i * 2] = hex_chars[(digest[i] >> 4) & 0x0f];
        out[i * 2 + 1] = hex_chars[digest[i] & 0x0f];
        i += 1;
    }
    return out;
}

pub fn estimateTokens(text: []const u8): u32 {
    if (text.len == 0) {
        return 0;
    }
    let ascii_bytes: usize = 0;
    let non_ascii_chars: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b < 0x80) {
            ascii_bytes += 1;
            i += 1;
        } else {
            const step = utf8SeqLen(b);
            non_ascii_chars += 1;
            if (i + step <= text.len) {
                i += step;
            } else {
                i += 1;
            }
        }
    }
    const ascii_tokens = (ascii_bytes + 3) / 4;
    const cjk_tokens = (non_ascii_chars * 2 + 2) / 3;
    const total = ascii_tokens + cjk_tokens;
    return if (total == 0) 1 else @as(u32, @intCast(total));
}

pub fn detectDocFormat(path_or_hint: []const u8, content: []const u8): DocFormat {
    if (endsWithIgnoreCase(path_or_hint, ".md") || endsWithIgnoreCase(path_or_hint, ".markdown")) {
        return DocFormat.Markdown;
    }
    if (endsWithIgnoreCase(path_or_hint, ".jsonl") || endsWithIgnoreCase(path_or_hint, ".ndjson")) {
        return DocFormat.JsonLines;
    }
    if (endsWithIgnoreCase(path_or_hint, ".cp") ||
        endsWithIgnoreCase(path_or_hint, ".zig") ||
        endsWithIgnoreCase(path_or_hint, ".rs") ||
        endsWithIgnoreCase(path_or_hint, ".ts") ||
        endsWithIgnoreCase(path_or_hint, ".tsx") ||
        endsWithIgnoreCase(path_or_hint, ".js") ||
        endsWithIgnoreCase(path_or_hint, ".py") ||
        endsWithIgnoreCase(path_or_hint, ".go") ||
        endsWithIgnoreCase(path_or_hint, ".c") ||
        endsWithIgnoreCase(path_or_hint, ".cpp"))
    {
        return DocFormat.Code;
    }
    const trimmed = trimAscii(content);
    if (trimmed.len > 0 && trimmed[0] == '{') {
        if (std.mem.indexOf(u8, trimmed, "\n{") != null) {
            return DocFormat.JsonLines;
        }
    }
    if (trimmed.len >= 2 && trimmed[0] == '#' && (trimmed[1] == ' ' || trimmed[1] == '#')) {
        return DocFormat.Markdown;
    }
    if (std.mem.indexOf(u8, content, "\n```") != null || std.mem.indexOf(u8, content, "\n## ") != null) {
        return DocFormat.Markdown;
    }
    if (std.mem.indexOf(u8, content, "pub fn ") != null ||
        std.mem.indexOf(u8, content, "\nfn ") != null ||
        std.mem.indexOf(u8, content, "\ndef ") != null ||
        std.mem.indexOf(u8, content, "\nclass ") != null)
    {
        return DocFormat.Code;
    }
    return DocFormat.Prose;
}

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn endsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) {
        return false;
    }
    const start = haystack.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) {
        if (asciiLower(haystack[start + i]) != asciiLower(suffix[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn trimHorizontal(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r')) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r')) {
        end -= 1;
    }
    return s[start..end];
}

struct LineSpan {
    start: usize,
    end: usize,
    content_end: usize,
    line_num: u32,
}

struct LineIndex {
    alloc: std.mem.Allocator,
    lines: std.ArrayListUnmanaged(LineSpan),

    static fn build(alloc: std.mem.Allocator, text: []const u8): LineIndex! {
        let lines: std.ArrayListUnmanaged(LineSpan) = .empty;
        errdefer lines.deinit(alloc);

        let pos: usize = 0;
        let line_num: u32 = 1;
        while (pos < text.len) {
            const line_start = pos;
            while (pos < text.len && text[pos] != '\n') {
                pos += 1;
            }
            let content_end = pos;
            if (content_end > line_start && text[content_end - 1] == '\r') {
                content_end -= 1;
            }
            if (pos < text.len && text[pos] == '\n') {
                pos += 1;
            }
            lines.append(alloc, LineSpan {
                start: line_start,
                end: pos,
                content_end: content_end,
                line_num: line_num,
            }) catch return error.OutOfMemory;
            line_num += 1;
        }
        return LineIndex {
            alloc: alloc,
            lines: lines,
        };
    }

    fn deinit(*_) {
        _.lines.deinit(_.alloc);
    }

    fn lineCount(): u32 {
        return @as(u32, @intCast(_.lines.items.len));
    }

    fn lineNumberAt(byte_offset: usize): u32 {
        if (_.lines.items.len == 0) {
            return 1;
        }
        let lo: usize = 0;
        let hi: usize = _.lines.items.len;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.lines.items[mid].start <= byte_offset) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        return _.lines.items[lo].line_num;
    }
}

// ============================================================================
// 4. Chunk Assembly Helper
// ============================================================================

fn buildChunk(
    alloc: std.mem.Allocator,
    doc_id: []const u8,
    chunk_index: u32,
    kind: ChunkKind,
    raw_slice: []const u8,
    byte_start: usize,
    byte_end: usize,
    line_index: *const LineIndex,
    heading_path: []const u8,
    symbol_name: []const u8,
    config: ChunkConfig,
): DocumentChunk! {
    let eff_start = byte_start;
    let eff_end = byte_end;
    let body = raw_slice;

    if (config.trim_whitespace) {
        let ltrim: usize = 0;
        while (ltrim < body.len && isAsciiSpace(body[ltrim])) {
            ltrim += 1;
        }
        let rtrim: usize = body.len;
        while (rtrim > ltrim && isAsciiSpace(body[rtrim - 1])) {
            rtrim -= 1;
        }
        eff_start += ltrim;
        eff_end = byte_start + rtrim;
        body = body[ltrim..rtrim];
    }

    let final_text: []u8 = undefined;
    if (config.format == DocFormat.Markdown && config.include_heading_prefix && heading_path.len > 0) {
        const prefix_hdr = "[";
        const suffix_hdr = "]\n";
        const total_len = prefix_hdr.len + heading_path.len + suffix_hdr.len + body.len;
        final_text = alloc.alloc(u8, total_len) catch return error.OutOfMemory;
        let off: usize = 0;
        @memcpy(final_text[off .. off + prefix_hdr.len], prefix_hdr);
        off += prefix_hdr.len;
        @memcpy(final_text[off .. off + heading_path.len], heading_path);
        off += heading_path.len;
        @memcpy(final_text[off .. off + suffix_hdr.len], suffix_hdr);
        off += suffix_hdr.len;
        @memcpy(final_text[off .. off + body.len], body);
    } else {
        final_text = dupSlice(alloc, body)?;
    }
    errdefer if (final_text.len > 0) alloc.free(final_text);

    const doc_dup = dupSlice(alloc, doc_id)?;
    errdefer if (doc_dup.len > 0) alloc.free(doc_dup);

    const heading_dup = dupSlice(alloc, heading_path)?;
    errdefer if (heading_dup.len > 0) alloc.free(heading_dup);

    const symbol_dup = dupSlice(alloc, symbol_name)?;
    errdefer if (symbol_dup.len > 0) alloc.free(symbol_dup);

    const line_start = line_index.lineNumberAt(eff_start);
    const end_probe = if (eff_end > eff_start) eff_end - 1 else eff_start;
    const line_end = line_index.lineNumberAt(end_probe);

    const content_hash = computeFnv1a64(final_text);
    const sha256_digest = computeSha256(final_text);
    const tok_est = estimateTokens(final_text);

    return DocumentChunk {
        alloc: alloc,
        kind: kind,
        text: final_text,
        token_estimate: tok_est,
        anchor: CitationAnchor {
            alloc: alloc,
            doc_id: doc_dup,
            chunk_index: chunk_index,
            byte_start: @as(u32, @intCast(eff_start)),
            byte_end: @as(u32, @intCast(eff_end)),
            line_start: line_start,
            line_end: line_end,
            heading_path: heading_dup,
            symbol_name: symbol_dup,
            content_hash: content_hash,
            sha256_digest: sha256_digest,
            freed: false,
        },
        freed: false,
    };
}

// ============================================================================
// 5. Four Format-Aware Structural Chunkers
// ============================================================================

struct HeadingMatch {
    level: usize,
    title: []const u8,
}

fn parseAtxHeading(line: []const u8): HeadingMatch? {
    const t = trimHorizontal(line);
    if (t.len < 2 || t[0] != '#') {
        return null;
    }
    let level: usize = 0;
    while (level < t.len && level < DEFAULT_MAX_HEADING_DEPTH && t[level] == '#') {
        level += 1;
    }
    if (level == 0 || level >= t.len || t[level] != ' ') {
        return null;
    }
    let title = trimHorizontal(t[level + 1 ..]);
    // Strip optional trailing '#' markers
    while (title.len > 0 && title[title.len - 1] == '#') {
        title = title[0 .. title.len - 1];
    }
    title = trimHorizontal(title);
    if (title.len == 0) {
        return null;
    }
    return HeadingMatch {
        level: level,
        title: title,
    };
}

struct FenceMarker {
    ch: u8,
    len: usize,
}

fn parseFenceOpen(line: []const u8): FenceMarker? {
    const t = trimHorizontal(line);
    if (t.len < 3) {
        return null;
    }
    const ch = t[0];
    if (ch != '`' && ch != '~') {
        return null;
    }
    let n: usize = 0;
    while (n < t.len && t[n] == ch) {
        n += 1;
    }
    if (n < 3) {
        return null;
    }
    return FenceMarker { ch: ch, len: n };
}

fn isFenceClose(line: []const u8, open: FenceMarker): bool {
    const t = trimHorizontal(line);
    if (t.len < open.len) {
        return false;
    }
    let n: usize = 0;
    while (n < t.len && t[n] == open.ch) {
        n += 1;
    }
    if (n < open.len) {
        return false;
    }
    const rest = trimHorizontal(t[n..]);
    return rest.len == 0;
}

fn isTableSeparatorLine(line: []const u8): bool {
    const t = trimHorizontal(line);
    if (t.len < 3) {
        return false;
    }
    if (std.mem.indexOfScalar(u8, t, '-') == null) {
        return false;
    }
    let has_pipe = false;
    let dash_count: usize = 0;
    let i: usize = 0;
    while (i < t.len) {
        const c = t[i];
        if (c == '|') {
            has_pipe = true;
        } else if (c == '-') {
            dash_count += 1;
        } else if (c != ':' && c != ' ' && c != '\t') {
            return false;
        }
        i += 1;
    }
    return has_pipe && dash_count >= 2;
}

fn isTableRowLine(line: []const u8): bool {
    const t = trimHorizontal(line);
    if (t.len == 0) {
        return false;
    }
    return std.mem.indexOfScalar(u8, t, '|') != null;
}

fn buildHeadingBreadcrumb(
    alloc: std.mem.Allocator,
    stack: *const [DEFAULT_MAX_HEADING_DEPTH][]const u8,
    sep: []const u8,
): []u8! {
    let total_len: usize = 0;
    let count: usize = 0;
    let i: usize = 0;
    while (i < DEFAULT_MAX_HEADING_DEPTH) {
        if (stack[i].len > 0) {
            if (count > 0) {
                total_len += sep.len;
            }
            total_len += stack[i].len;
            count += 1;
        }
        i += 1;
    }
    if (total_len == 0) {
        return &.{};
    }
    const out = alloc.alloc(u8, total_len) catch return error.OutOfMemory;
    let off: usize = 0;
    let wrote: usize = 0;
    i = 0;
    while (i < DEFAULT_MAX_HEADING_DEPTH) {
        if (stack[i].len > 0) {
            if (wrote > 0) {
                @memcpy(out[off .. off + sep.len], sep);
                off += sep.len;
            }
            @memcpy(out[off .. off + stack[i].len], stack[i]);
            off += stack[i].len;
            wrote += 1;
        }
        i += 1;
    }
    return out;
}

fn findSafeSplitPoint(text: []const u8, start: usize, max_bytes: usize): usize {
    if (start >= text.len) {
        return text.len;
    }
    const remaining = text.len - start;
    if (remaining <= max_bytes) {
        return text.len;
    }
    let hard_limit = floorUtf8Boundary(text, start + max_bytes);
    if (hard_limit <= start) {
        hard_limit = ceilUtf8Boundary(text, start + 1);
        return if (hard_limit > text.len) text.len else hard_limit;
    }

    const min_preferred = start + (hard_limit - start) / 3;

    // 1. Prefer paragraph break ("\n\n")
    let p = hard_limit;
    while (p > min_preferred + 1) {
        if (text[p - 1] == '\n' && text[p - 2] == '\n') {
            return p;
        }
        p -= 1;
    }

    // 2. Prefer sentence boundary (ASCII .!? followed by space/newline, or CJK 。！？)
    p = hard_limit;
    while (p > min_preferred) {
        // CJK sentence punctuation:
        // '。' = E3 80 82, '！' = EF BC 81, '？' = EF BC 9F
        if (p >= start + 3) {
            const b0 = text[p - 3];
            const b1 = text[p - 2];
            const b2 = text[p - 1];
            if ((b0 == 0xe3 && b1 == 0x80 && b2 == 0x82) ||
                (b0 == 0xef && b1 == 0xbc && b2 == 0x81) ||
                (b0 == 0xef && b1 == 0xbc && b2 == 0x9f))
            {
                return p;
            }
        }
        if (p >= start + 2) {
            const prev = text[p - 2];
            const curr = text[p - 1];
            if ((prev == '.' || prev == '!' || prev == '?') &&
                (curr == ' ' || curr == '\n' || curr == '\r' || curr == '\t'))
            {
                return p;
            }
        }
        p -= 1;
    }

    // 3. Prefer newline boundary
    p = hard_limit;
    while (p > min_preferred) {
        if (text[p - 1] == '\n') {
            return p;
        }
        p -= 1;
    }

    // 4. Prefer ASCII space boundary
    p = hard_limit;
    while (p > min_preferred) {
        if (text[p - 1] == ' ' || text[p - 1] == '\t') {
            return p;
        }
        p -= 1;
    }

    // 5. Fallback to exact UTF-8 character boundary
    return hard_limit;
}

fn appendProseRangeChunks(
    alloc: std.mem.Allocator,
    out_chunks: *std.ArrayListUnmanaged(DocumentChunk),
    doc_id: []const u8,
    full_text: []const u8,
    range_start: usize,
    range_end: usize,
    kind: ChunkKind,
    line_index: *const LineIndex,
    heading_path: []const u8,
    symbol_name: []const u8,
    config: ChunkConfig,
    enable_overlap: bool,
): void! {
    let cursor = range_start;
    while (cursor < range_end) {
        while (cursor < range_end && isAsciiSpace(full_text[cursor])) {
            cursor += 1;
        }
        if (cursor >= range_end) {
            break;
        }

        const heading_overhead = if (config.format == DocFormat.Markdown && config.include_heading_prefix && heading_path.len > 0)
            heading_path.len + 3
        else
            0;
        const budget = if (config.max_chunk_bytes > heading_overhead + 16)
            config.max_chunk_bytes - heading_overhead
        else
            16;

        let end = findSafeSplitPoint(full_text[0..range_end], cursor, budget);
        if (end <= cursor) {
            end = ceilUtf8Boundary(full_text[0..range_end], cursor + 1);
        }
        if (end > range_end) {
            end = range_end;
        }

        const seg = trimAscii(full_text[cursor..end]);
        if (seg.len > 0) {
            const idx = @as(u32, @intCast(out_chunks.items.len));
            let ch = buildChunk(
                alloc,
                doc_id,
                idx,
                kind,
                full_text[cursor..end],
                cursor,
                end,
                line_index,
                heading_path,
                symbol_name,
                config,
            )?;
            errdefer ch.deinit();
            out_chunks.append(alloc, ch) catch return error.OutOfMemory;
        }

        if (end >= range_end) {
            break;
        }

        if (enable_overlap && config.overlap_bytes > 0) {
            const back_target = if (end > cursor + config.overlap_bytes)
                end - config.overlap_bytes
            else
                cursor + 1;
            let next_cursor = ceilUtf8Boundary(full_text[0..range_end], back_target);
            // Snap forward to next ASCII space if we landed mid-word (ASCII only)
            if (next_cursor > cursor && next_cursor < end && full_text[next_cursor] < 0x80 && !isAsciiSpace(full_text[next_cursor - 1])) {
                let probe = next_cursor;
                while (probe < end && full_text[probe] < 0x80 && !isAsciiSpace(full_text[probe])) {
                    probe += 1;
                }
                if (probe < end && probe > cursor) {
                    next_cursor = probe;
                    while (next_cursor < end && isAsciiSpace(full_text[next_cursor])) {
                        next_cursor += 1;
                    }
                }
            }
            if (next_cursor <= cursor) {
                next_cursor = end;
            }
            cursor = next_cursor;
        } else {
            cursor = end;
        }
    }
}

struct MdAtom {
    kind: ChunkKind,
    start: usize,
    end: usize,
    heading_path: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.heading_path.len > 0) {
            alloc.free(_.heading_path);
            _.heading_path = &.{};
        }
    }
}

fn chunkMarkdown(
    alloc: std.mem.Allocator,
    doc_id: []const u8,
    text: []const u8,
    line_index: *const LineIndex,
    config: ChunkConfig,
    out_chunks: *std.ArrayListUnmanaged(DocumentChunk),
): void! {
    let heading_stack: [DEFAULT_MAX_HEADING_DEPTH][]const u8 = .{ "", "", "", "", "", "" };
    let atoms: std.ArrayListUnmanaged(MdAtom) = .empty;
    defer {
        let k: usize = 0;
        while (k < atoms.items.len) {
            atoms.items[k].deinit(alloc);
            k += 1;
        }
        atoms.deinit(alloc);
    }

    const lines = line_index.lines.items;
    let i: usize = 0;
    while (i < lines.len) {
        const ls = lines[i];
        const line_str = text[ls.start..ls.content_end];
        const trimmed = trimHorizontal(line_str);

        // Skip blank lines
        if (trimmed.len == 0) {
            i += 1;
            continue;
        }

        // 1. ATX Heading: update heading breadcrumb stack
        const maybe_hdr = parseAtxHeading(line_str);
        if (hdr := maybe_hdr) {
            heading_stack[hdr.level - 1] = hdr.title;
            let clr = hdr.level;
            while (clr < DEFAULT_MAX_HEADING_DEPTH) {
                heading_stack[clr] = "";
                clr += 1;
            }
            i += 1;
            continue;
        }

        // 2. Fenced code block (``` or ~~~) — never split inside
        const maybe_fence = parseFenceOpen(line_str);
        if (open := maybe_fence) {
            const block_start = ls.start;
            let block_end = ls.end;
            i += 1;
            while (i < lines.len) {
                const fl = lines[i];
                block_end = fl.end;
                const fl_str = text[fl.start..fl.content_end];
                i += 1;
                if (isFenceClose(fl_str, open)) {
                    break;
                }
            }
            const hpath = buildHeadingBreadcrumb(alloc, &heading_stack, config.heading_separator)?;
            errdefer if (hpath.len > 0) alloc.free(hpath);
            atoms.append(alloc, MdAtom {
                kind: ChunkKind.MarkdownCodeBlock,
                start: block_start,
                end: block_end,
                heading_path: hpath,
            }) catch return error.OutOfMemory;
            continue;
        }

        // 3. Markdown Table (header row + separator row + body rows) — never split a row
        if (isTableRowLine(line_str) && i + 1 < lines.len) {
            const next_str = text[lines[i + 1].start..lines[i + 1].content_end];
            if (isTableSeparatorLine(next_str)) {
                const tbl_start = ls.start;
                let tbl_end = lines[i + 1].end;
                i += 2;
                while (i < lines.len) {
                    const tl = lines[i];
                    const tl_str = text[tl.start..tl.content_end];
                    if (!isTableRowLine(tl_str)) {
                        break;
                    }
                    tbl_end = tl.end;
                    i += 1;
                }
                const hpath = buildHeadingBreadcrumb(alloc, &heading_stack, config.heading_separator)?;
                errdefer if (hpath.len > 0) alloc.free(hpath);
                atoms.append(alloc, MdAtom {
                    kind: ChunkKind.MarkdownTable,
                    start: tbl_start,
                    end: tbl_end,
                    heading_path: hpath,
                }) catch return error.OutOfMemory;
                continue;
            }
        }

        // 4. Ordinary Markdown paragraph / list block until blank line, heading, fence, or table
        const para_start = ls.start;
        let para_end = ls.end;
        i += 1;
        while (i < lines.len) {
            const pl = lines[i];
            const pl_str = text[pl.start..pl.content_end];
            if (trimHorizontal(pl_str).len == 0) {
                break;
            }
            if (parseAtxHeading(pl_str) != null || parseFenceOpen(pl_str) != null) {
                break;
            }
            if (isTableRowLine(pl_str) && i + 1 < lines.len &&
                isTableSeparatorLine(text[lines[i + 1].start..lines[i + 1].content_end]))
            {
                break;
            }
            para_end = pl.end;
            i += 1;
        }
        const hpath = buildHeadingBreadcrumb(alloc, &heading_stack, config.heading_separator)?;
        errdefer if (hpath.len > 0) alloc.free(hpath);
        atoms.append(alloc, MdAtom {
            kind: ChunkKind.MarkdownSection,
            start: para_start,
            end: para_end,
            heading_path: hpath,
        }) catch return error.OutOfMemory;
    }

    // Group adjacent MarkdownSection atoms sharing the same heading_path up to max_chunk_bytes,
    // while keeping code blocks and tables atomic when preserve_code_blocks / preserve_tables is set.
    let idx: usize = 0;
    while (idx < atoms.items.len) {
        const atom = atoms.items[idx];
        const heading_overhead = if (config.include_heading_prefix && atom.heading_path.len > 0)
            atom.heading_path.len + 3
        else
            0;
        const budget = if (config.max_chunk_bytes > heading_overhead + 16)
            config.max_chunk_bytes - heading_overhead
        else
            16;

        // Atomic fenced code block
        if (atom.kind == ChunkKind.MarkdownCodeBlock && config.preserve_code_blocks) {
            const cidx = @as(u32, @intCast(out_chunks.items.len));
            let ch = buildChunk(
                alloc,
                doc_id,
                cidx,
                ChunkKind.MarkdownCodeBlock,
                text[atom.start..atom.end],
                atom.start,
                atom.end,
                line_index,
                atom.heading_path,
                "",
                config,
            )?;
            errdefer ch.deinit();
            out_chunks.append(alloc, ch) catch return error.OutOfMemory;
            idx += 1;
            continue;
        }

        // Atomic Markdown table (or split strictly on whole-row boundaries if oversized & !preserve_tables)
        if (atom.kind == ChunkKind.MarkdownTable) {
            const tbl_len = atom.end - atom.start;
            if (config.preserve_tables || tbl_len <= budget) {
                const cidx = @as(u32, @intCast(out_chunks.items.len));
                let ch = buildChunk(
                    alloc,
                    doc_id,
                    cidx,
                    ChunkKind.MarkdownTable,
                    text[atom.start..atom.end],
                    atom.start,
                    atom.end,
                    line_index,
                    atom.heading_path,
                    "",
                    config,
                )?;
                errdefer ch.deinit();
                out_chunks.append(alloc, ch) catch return error.OutOfMemory;
            } else {
                // Split table only along complete line boundaries
                let pos = atom.start;
                while (pos < atom.end) {
                    let next_end = pos;
                    while (next_end < atom.end) {
                        const nl = std.mem.indexOfScalarPos(u8, text[0..atom.end], next_end, '\n');
                        let row_end = atom.end;
                        if (p := nl) {
                            row_end = p + 1;
                        }
                        if (next_end > pos && row_end - pos > budget) {
                            break;
                        }
                        next_end = row_end;
                    }
                    if (next_end <= pos) {
                        next_end = atom.end;
                    }
                    const cidx = @as(u32, @intCast(out_chunks.items.len));
                    let ch = buildChunk(
                        alloc,
                        doc_id,
                        cidx,
                        ChunkKind.MarkdownTable,
                        text[pos..next_end],
                        pos,
                        next_end,
                        line_index,
                        atom.heading_path,
                        "",
                        config,
                    )?;
                    errdefer ch.deinit();
                    out_chunks.append(alloc, ch) catch return error.OutOfMemory;
                    pos = next_end;
                }
            }
            idx += 1;
            continue;
        }

        // Merge consecutive MarkdownSection atoms under the same heading path
        let group_start = atom.start;
        let group_end = atom.end;
        let j = idx + 1;
        while (j < atoms.items.len) {
            const nxt = atoms.items[j];
            if (nxt.kind != ChunkKind.MarkdownSection) {
                break;
            }
            if (!std.mem.eql(u8, nxt.heading_path, atom.heading_path)) {
                break;
            }
            if (nxt.end - group_start > budget) {
                break;
            }
            group_end = nxt.end;
            j += 1;
        }

        if (group_end - group_start <= budget) {
            const cidx = @as(u32, @intCast(out_chunks.items.len));
            let ch = buildChunk(
                alloc,
                doc_id,
                cidx,
                ChunkKind.MarkdownSection,
                text[group_start..group_end],
                group_start,
                group_end,
                line_index,
                atom.heading_path,
                "",
                config,
            )?;
            errdefer ch.deinit();
            out_chunks.append(alloc, ch) catch return error.OutOfMemory;
        } else {
            appendProseRangeChunks(
                alloc,
                out_chunks,
                doc_id,
                text,
                group_start,
                group_end,
                ChunkKind.MarkdownSection,
                line_index,
                atom.heading_path,
                "",
                config,
                false,
            )?;
        }
        idx = j;
    }
}

fn isIdentChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

fn extractCodeSymbol(line: []const u8): ([]const u8)? {
    // Only recognize declarations at column 0..4 so nested local lambdas do not split top-level symbols
    let indent: usize = 0;
    while (indent < line.len && (line[indent] == ' ' || line[indent] == '\t')) {
        indent += 1;
    }
    if (indent > 4) {
        return null;
    }
    const t = line[indent..];
    const prefixes: [20][]const u8 = .{
        "pub async fn ",
        "pub fn ",
        "async fn ",
        "fn ",
        "export async function ",
        "export function ",
        "export fn ",
        "function ",
        "pub class ",
        "export class ",
        "class ",
        "pub struct ",
        "export struct ",
        "struct ",
        "pub enum ",
        "enum ",
        "pub trait ",
        "trait ",
        "async def ",
        "def ",
    };

    let p_idx: usize = 0;
    while (p_idx < prefixes.len) {
        const pfx = prefixes[p_idx];
        if (t.len > pfx.len && std.mem.startsWith(u8, t, pfx)) {
            const rest = trimHorizontal(t[pfx.len..]);
            let end: usize = 0;
            while (end < rest.len && isIdentChar(rest[end])) {
                end += 1;
            }
            if (end > 0) {
                return rest[0..end];
            }
        }
        p_idx += 1;
    }
    return null;
}

fn isCommentLine(line: []const u8): bool {
    const t = trimHorizontal(line);
    return std.mem.startsWith(u8, t, "//") ||
        std.mem.startsWith(u8, t, "#") ||
        std.mem.startsWith(u8, t, "/*") ||
        std.mem.startsWith(u8, t, "*");
}

fn updateBraceDepth(line: []const u8, depth_in: i32): i32 {
    let depth = depth_in;
    let in_str: u8 = 0;
    let i: usize = 0;
    while (i < line.len) {
        const c = line[i];
        if (in_str != 0) {
            if (c == '\\' && i + 1 < line.len) {
                i += 2;
                continue;
            }
            if (c == in_str) {
                in_str = 0;
            }
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < line.len && line[i + 1] == '/') {
            break;
        }
        if (c == '"' || c == '\'') {
            in_str = c;
            i += 1;
            continue;
        }
        if (c == '{') {
            depth += 1;
        } else if (c == '}' && depth > 0) {
            depth -= 1;
        }
        i += 1;
    }
    return depth;
}

struct CodeBlockSpan {
    start_line: usize,
    end_line: usize,
    symbol_name: []const u8,
    kind: ChunkKind,
}

fn chunkCode(
    alloc: std.mem.Allocator,
    doc_id: []const u8,
    text: []const u8,
    line_index: *const LineIndex,
    config: ChunkConfig,
    out_chunks: *std.ArrayListUnmanaged(DocumentChunk),
): void! {
    const lines = line_index.lines.items;
    let blocks: std.ArrayListUnmanaged(CodeBlockSpan) = .empty;
    defer blocks.deinit(alloc);

    let brace_depth: i32 = 0;
    let current_start: usize = 0;
    let current_symbol: []const u8 = "";
    let current_kind: ChunkKind = ChunkKind.CodePreamble;
    let has_content = false;

    let i: usize = 0;
    while (i < lines.len) {
        const line_str = text[lines[i].start..lines[i].content_end];
        const trimmed = trimHorizontal(line_str);

        if (brace_depth == 0) {
            const maybe_sym = extractCodeSymbol(line_str);
            if (sym := maybe_sym) {
                // Attach immediately preceding contiguous comment lines to this new symbol
                let sym_start = i;
                while (sym_start > current_start && isCommentLine(text[lines[sym_start - 1].start..lines[sym_start - 1].content_end])) {
                    sym_start -= 1;
                }
                if (has_content && sym_start > current_start) {
                    blocks.append(alloc, CodeBlockSpan {
                        start_line: current_start,
                        end_line: sym_start,
                        symbol_name: current_symbol,
                        kind: current_kind,
                    }) catch return error.OutOfMemory;
                }
                current_start = sym_start;
                current_symbol = sym;
                current_kind = ChunkKind.CodeSymbol;
                has_content = true;
            }
        }

        if (trimmed.len > 0) {
            has_content = true;
        }
        brace_depth = updateBraceDepth(line_str, brace_depth);
        i += 1;
    }

    if (has_content && current_start < lines.len) {
        blocks.append(alloc, CodeBlockSpan {
            start_line: current_start,
            end_line: lines.len,
            symbol_name: current_symbol,
            kind: current_kind,
        }) catch return error.OutOfMemory;
    }

    let b_idx: usize = 0;
    while (b_idx < blocks.items.len) {
        const blk = blocks.items[b_idx];
        const b_start = lines[blk.start_line].start;
        const b_end = lines[blk.end_line - 1].end;
        const raw_seg = trimAscii(text[b_start..b_end]);
        if (raw_seg.len == 0) {
            b_idx += 1;
            continue;
        }

        if (b_end - b_start <= config.max_chunk_bytes) {
            const cidx = @as(u32, @intCast(out_chunks.items.len));
            let ch = buildChunk(
                alloc,
                doc_id,
                cidx,
                blk.kind,
                text[b_start..b_end],
                b_start,
                b_end,
                line_index,
                "",
                blk.symbol_name,
                config,
            )?;
            errdefer ch.deinit();
            out_chunks.append(alloc, ch) catch return error.OutOfMemory;
        } else {
            // Oversized symbol: split strictly on line boundaries preserving symbol_name
            let li = blk.start_line;
            while (li < blk.end_line) {
                const sub_start = lines[li].start;
                let sub_end = lines[li].end;
                li += 1;
                while (li < blk.end_line && lines[li].end - sub_start <= config.max_chunk_bytes) {
                    sub_end = lines[li].end;
                    li += 1;
                }
                if (trimAscii(text[sub_start..sub_end]).len > 0) {
                    const cidx = @as(u32, @intCast(out_chunks.items.len));
                    let ch = buildChunk(
                        alloc,
                        doc_id,
                        cidx,
                        blk.kind,
                        text[sub_start..sub_end],
                        sub_start,
                        sub_end,
                        line_index,
                        "",
                        blk.symbol_name,
                        config,
                    )?;
                    errdefer ch.deinit();
                    out_chunks.append(alloc, ch) catch return error.OutOfMemory;
                }
            }
        }
        b_idx += 1;
    }
}

fn chunkProse(
    alloc: std.mem.Allocator,
    doc_id: []const u8,
    text: []const u8,
    line_index: *const LineIndex,
    config: ChunkConfig,
    out_chunks: *std.ArrayListUnmanaged(DocumentChunk),
): void! {
    appendProseRangeChunks(
        alloc,
        out_chunks,
        doc_id,
        text,
        0,
        text.len,
        ChunkKind.ProseParagraph,
        line_index,
        "",
        "",
        config,
        true,
    )?;
}

fn chunkJsonLines(
    alloc: std.mem.Allocator,
    doc_id: []const u8,
    text: []const u8,
    line_index: *const LineIndex,
    config: ChunkConfig,
    out_chunks: *std.ArrayListUnmanaged(DocumentChunk),
): void! {
    const lines = line_index.lines.items;
    let i: usize = 0;
    while (i < lines.len) {
        // Skip empty lines
        while (i < lines.len && trimHorizontal(text[lines[i].start..lines[i].content_end]).len == 0) {
            i += 1;
        }
        if (i >= lines.len) {
            break;
        }

        const batch_start = lines[i].start;
        let batch_end = lines[i].end;
        i += 1;

        while (i < lines.len) {
            const candidate = trimHorizontal(text[lines[i].start..lines[i].content_end]);
            if (candidate.len == 0) {
                i += 1;
                continue;
            }
            if (lines[i].end - batch_start > config.max_chunk_bytes) {
                break;
            }
            batch_end = lines[i].end;
            i += 1;
        }

        const cidx = @as(u32, @intCast(out_chunks.items.len));
        let ch = buildChunk(
            alloc,
            doc_id,
            cidx,
            ChunkKind.JsonRecordBatch,
            text[batch_start..batch_end],
            batch_start,
            batch_end,
            line_index,
            "",
            "",
            config,
        )?;
        errdefer ch.deinit();
        out_chunks.append(alloc, ch) catch return error.OutOfMemory;
    }
}

pub fn chunkDocument(
    alloc: std.mem.Allocator,
    doc_id: []const u8,
    content: []const u8,
    config: ChunkConfig,
): ChunkResult! {
    if (doc_id.len == 0) {
        return error.EmptyDocId;
    }
    if (content.len == 0) {
        return error.EmptyDocument;
    }
    config.validate()?;

    let line_index = LineIndex.build(alloc, content)?;
    defer line_index.deinit();

    let out_chunks: std.ArrayListUnmanaged(DocumentChunk) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < out_chunks.items.len) {
            out_chunks.items[k].deinit();
            k += 1;
        }
        out_chunks.deinit(alloc);
    }

    switch (config.format) {
        DocFormat.Markdown => chunkMarkdown(alloc, doc_id, content, &line_index, config, &out_chunks)?,
        DocFormat.Code => chunkCode(alloc, doc_id, content, &line_index, config, &out_chunks)?,
        DocFormat.Prose => chunkProse(alloc, doc_id, content, &line_index, config, &out_chunks)?,
        DocFormat.JsonLines => chunkJsonLines(alloc, doc_id, content, &line_index, config, &out_chunks)?,
    }

    const doc_id_dup = dupSlice(alloc, doc_id)?;
    errdefer if (doc_id_dup.len > 0) alloc.free(doc_id_dup);

    const owned_chunks = out_chunks.toOwnedSlice(alloc) catch return error.OutOfMemory;
    return ChunkResult {
        alloc: alloc,
        doc_id: doc_id_dup,
        format: config.format,
        source_bytes: @as(u32, @intCast(content.len)),
        source_lines: line_index.lineCount(),
        doc_hash: computeFnv1a64(content),
        chunks: owned_chunks,
        freed: false,
    };
}

// ============================================================================
// 6. Content-Hash Incremental Diff Engine (`diffDocumentChunks`)
// ============================================================================

pub fn diffDocumentChunks(
    alloc: std.mem.Allocator,
    old_chunks: []const DocumentChunk,
    new_chunks: []const DocumentChunk,
): ChunkDiffReport! {
    let old_matched = alloc.alloc(bool, old_chunks.len) catch return error.OutOfMemory;
    defer if (old_matched.len > 0) alloc.free(old_matched);
    let m: usize = 0;
    while (m < old_matched.len) {
        old_matched[m] = false;
        m += 1;
    }

    let entries: std.ArrayListUnmanaged(ChunkDiffEntry) = .empty;
    errdefer entries.deinit(alloc);

    let unchanged_count: u32 = 0;
    let added_count: u32 = 0;
    let removed_count: u32 = 0;
    let unchanged_bytes: u64 = 0;
    let added_bytes: u64 = 0;
    let removed_bytes: u64 = 0;

    let ni: usize = 0;
    while (ni < new_chunks.len) {
        const nc = &new_chunks[ni];
        let matched_old: usize? = null;

        let oi: usize = 0;
        while (oi < old_chunks.len) {
            if (!old_matched[oi]) {
                const oc = &old_chunks[oi];
                if (oc.anchor.content_hash == nc.anchor.content_hash &&
                    digestEql(oc.anchor.sha256_digest, nc.anchor.sha256_digest))
                {
                    matched_old = oi;
                    break;
                }
            }
            oi += 1;
        }

        if (old_idx := matched_old) {
            old_matched[old_idx] = true;
            unchanged_count += 1;
            unchanged_bytes += @as(u64, nc.text.len);
            entries.append(alloc, ChunkDiffEntry {
                status: DiffStatus.Unchanged,
                old_chunk_index: @as(u32, @intCast(old_idx)),
                new_chunk_index: @as(u32, @intCast(ni)),
                content_hash: nc.anchor.content_hash,
                byte_len: @as(u32, @intCast(nc.text.len)),
            }) catch return error.OutOfMemory;
        } else {
            added_count += 1;
            added_bytes += @as(u64, nc.text.len);
            entries.append(alloc, ChunkDiffEntry {
                status: DiffStatus.Added,
                old_chunk_index: NO_INDEX,
                new_chunk_index: @as(u32, @intCast(ni)),
                content_hash: nc.anchor.content_hash,
                byte_len: @as(u32, @intCast(nc.text.len)),
            }) catch return error.OutOfMemory;
        }
        ni += 1;
    }

    let oi: usize = 0;
    while (oi < old_chunks.len) {
        if (!old_matched[oi]) {
            const oc = &old_chunks[oi];
            removed_count += 1;
            removed_bytes += @as(u64, oc.text.len);
            entries.append(alloc, ChunkDiffEntry {
                status: DiffStatus.Removed,
                old_chunk_index: @as(u32, @intCast(oi)),
                new_chunk_index: NO_INDEX,
                content_hash: oc.anchor.content_hash,
                byte_len: @as(u32, @intCast(oc.text.len)),
            }) catch return error.OutOfMemory;
        }
        oi += 1;
    }

    const owned = entries.toOwnedSlice(alloc) catch return error.OutOfMemory;
    return ChunkDiffReport {
        alloc: alloc,
        unchanged_count: unchanged_count,
        added_count: added_count,
        removed_count: removed_count,
        unchanged_bytes: unchanged_bytes,
        added_bytes: added_bytes,
        removed_bytes: removed_bytes,
        entries: owned,
        freed: false,
    };
}

// ============================================================================
// 7. Verifiable Anti-Hallucination Citation Verification (`verifyCitationQuote`)
// ============================================================================

fn countNewlines(s: []const u8): u32 {
    let n: u32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\n') {
            n += 1;
        }
        i += 1;
    }
    return n;
}

fn makeCitationFailure(
    alloc: std.mem.Allocator,
    reason: CitationFailureReason,
    content_hash: u64,
    heading_path: []const u8,
): CitationVerifyResult! {
    const h = dupSlice(alloc, heading_path)?;
    errdefer if (h.len > 0) alloc.free(h);
    return CitationVerifyResult {
        alloc: alloc,
        verified: false,
        reason: reason,
        matched_byte_offset: 0,
        matched_line_start: 0,
        matched_line_end: 0,
        content_hash: content_hash,
        heading_path: h,
        freed: false,
    };
}

pub fn verifyCitationQuote(
    alloc: std.mem.Allocator,
    chunk: *const DocumentChunk,
    quote: []const u8,
    expected_content_hash: u64,
): CitationVerifyResult! {
    return verifyCitationQuoteWithHeading(alloc, chunk, quote, expected_content_hash, "");
}

pub fn verifyCitationQuoteWithHeading(
    alloc: std.mem.Allocator,
    chunk: *const DocumentChunk,
    quote: []const u8,
    expected_content_hash: u64,
    expected_heading_path: []const u8,
): CitationVerifyResult! {
    if (quote.len == 0) {
        return makeCitationFailure(alloc, CitationFailureReason.EmptyQuote, chunk.anchor.content_hash, chunk.anchor.heading_path);
    }

    // Recompute live content hash to guard against in-memory corruption as well as stale anchors
    const live_hash = computeFnv1a64(chunk.text);
    if (live_hash != chunk.anchor.content_hash) {
        return makeCitationFailure(alloc, CitationFailureReason.HashMismatch, live_hash, chunk.anchor.heading_path);
    }
    if (expected_content_hash != 0 && expected_content_hash != chunk.anchor.content_hash) {
        return makeCitationFailure(alloc, CitationFailureReason.HashMismatch, chunk.anchor.content_hash, chunk.anchor.heading_path);
    }
    if (expected_heading_path.len > 0 && !std.mem.eql(u8, chunk.anchor.heading_path, expected_heading_path)) {
        return makeCitationFailure(alloc, CitationFailureReason.HeadingPathMismatch, chunk.anchor.content_hash, chunk.anchor.heading_path);
    }

    // Account for optional Markdown heading prefix "[Heading]\n" when computing original document offset
    let prefix_len: usize = 0;
    if (chunk.anchor.heading_path.len > 0 && chunk.text.len > chunk.anchor.heading_path.len + 3) {
        if (chunk.text[0] == '[' &&
            std.mem.eql(u8, chunk.text[1 .. 1 + chunk.anchor.heading_path.len], chunk.anchor.heading_path) &&
            chunk.text[1 + chunk.anchor.heading_path.len] == ']' &&
            chunk.text[2 + chunk.anchor.heading_path.len] == '\n')
        {
            prefix_len = chunk.anchor.heading_path.len + 3;
        }
    }

    const search_body = chunk.text[prefix_len..];
    const maybe_pos = std.mem.indexOf(u8, search_body, quote);
    if (rel_pos := maybe_pos) {
        const lines_before = countNewlines(search_body[0..rel_pos]);
        const quote_newlines = countNewlines(quote);
        const match_line_start = chunk.anchor.line_start + lines_before;
        const match_line_end = match_line_start + quote_newlines;
        const abs_offset = chunk.anchor.byte_start + @as(u32, @intCast(rel_pos));

        const h = dupSlice(alloc, chunk.anchor.heading_path)?;
        errdefer if (h.len > 0) alloc.free(h);
        return CitationVerifyResult {
            alloc: alloc,
            verified: true,
            reason: CitationFailureReason.None,
            matched_byte_offset: abs_offset,
            matched_line_start: match_line_start,
            matched_line_end: match_line_end,
            content_hash: chunk.anchor.content_hash,
            heading_path: h,
            freed: false,
        };
    }

    return makeCitationFailure(alloc, CitationFailureReason.QuoteNotFound, chunk.anchor.content_hash, chunk.anchor.heading_path);
}

// ============================================================================
// 8. Binary Serialization & RFC 8878 Zstd ("DCK1") Archive Codec
// ============================================================================

fn appendU8(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): void! {
    buf.append(alloc, v) catch return error.OutOfMemory;
}

fn appendU32Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(u32, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return error.OutOfMemory;
}

fn appendU64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(u64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return error.OutOfMemory;
}

fn appendBytesWithLen(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, data: []const u8): void! {
    appendU32Le(buf, alloc, @as(u32, @intCast(data.len)))?;
    if (data.len > 0) {
        buf.appendSlice(alloc, data) catch return error.OutOfMemory;
    }
}

fn readU32LeAt(data: []const u8, off: usize): u32 {
    return std.mem.readInt(u32, data[off .. off + 4][0..4], .little);
}

fn readU64LeAt(data: []const u8, off: usize): u64 {
    return std.mem.readInt(u64, data[off .. off + 8][0..8], .little);
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32Le(*_): u32! {
        if (_.pos + 4 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = readU32LeAt(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.pos + 8 > _.data.len) {
            return error.CorruptArchive;
        }
        const v = readU64LeAt(_.data, _.pos);
        _.pos += 8;
        return v;
    }

    fn readFixed32(*_): [32]u8! {
        if (_.pos + 32 > _.data.len) {
            return error.CorruptArchive;
        }
        let out: [32]u8 = undefined;
        @memcpy(&out, _.data[_.pos .. _.pos + 32]);
        _.pos += 32;
        return out;
    }

    fn readSlice(*_): []const u8! {
        const len = @as(usize, _.readU32Le()?);
        if (_.pos + len > _.data.len) {
            return error.CorruptArchive;
        }
        const s = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return s;
    }
}

fn computeDckFrameChecksum(frame: []const u8): u64 {
    // Frame checksum is FNV-1a64 over the entire frame with bytes [24..32] zeroed
    let h: u64 = FNV_OFFSET_BASIS;
    h = fnv1aUpdate(h, frame[0..24]);
    const zeros: []const u8 = "\x00\x00\x00\x00\x00\x00\x00\x00";
    h = fnv1aUpdate(h, zeros);
    h = fnv1aUpdate(h, frame[32..]);
    return h;
}

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < DCK_HEADER_SIZE) {
        return error.ArchiveTooSmall;
    }
    if (!std.mem.eql(u8, archive[0..4], DCK_MAGIC)) {
        return error.InvalidArchiveMagic;
    }
    const version = archive[4];
    if (version != DCK_VERSION) {
        return error.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    if ((flags & DCK_FLAG_ZSTD) == 0) {
        return error.UnsupportedArchiveFlags;
    }

    // 36-byte DCK1 header layout:
    //   [0..4]   magic "DCK1"
    //   [4]      version (1)
    //   [5]      flags (DCK_FLAG_ZSTD = 1)
    //   [6..8]   reserved (0)
    //   [8..12]  raw_len (u32 LE)
    //   [12..16] compressed_len (u32 LE)
    //   [16..24] raw_checksum (FNV-1a64 u64 LE)
    //   [24..32] frame_checksum (FNV-1a64 u64 LE over full frame with [24..32] zeroed)
    //   [32..36] doc_count (u32 LE)
    const raw_len32 = readU32LeAt(archive, 8);
    const comp_len32 = readU32LeAt(archive, 12);
    const raw_checksum = readU64LeAt(archive, 16);
    const frame_checksum = readU64LeAt(archive, 24);
    const doc_count = readU32LeAt(archive, 32);

    if (archive.len != DCK_HEADER_SIZE + @as(usize, comp_len32)) {
        return error.CorruptArchive;
    }
    const actual_frame_checksum = computeDckFrameChecksum(archive);
    if (actual_frame_checksum != frame_checksum) {
        return error.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_len: @as(u64, raw_len32),
        compressed_len: @as(u64, comp_len32),
        raw_checksum: raw_checksum,
        frame_checksum: frame_checksum,
        doc_count: doc_count,
    };
}

// ============================================================================
// 9. Multi-Tenant Document Chunk Registry (`DocChunkerHub`)
// ============================================================================

struct DocRecord {
    doc_id: []u8,
    format: DocFormat,
    source_bytes: u32,
    source_lines: u32,
    doc_hash: u64,
    version: u32,
    updated_at_ms: i64,
    chunks: []DocumentChunk,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.doc_id.len > 0) {
            alloc.free(_.doc_id);
            _.doc_id = &.{};
        }
        let i: usize = 0;
        while (i < _.chunks.len) {
            _.chunks[i].deinit();
            i += 1;
        }
        if (_.chunks.len > 0) {
            alloc.free(_.chunks);
            _.chunks = &.{};
        }
    }
}

struct TenantBucket {
    tenant_id: []u8,
    docs: std.ArrayListUnmanaged(DocRecord),
    total_ingests: u64,
    total_reused_chunks: u64,
    total_embedded_chunks: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) {
            alloc.free(_.tenant_id);
            _.tenant_id = &.{};
        }
        let i: usize = 0;
        while (i < _.docs.items.len) {
            _.docs.items[i].deinit(alloc);
            i += 1;
        }
        _.docs.deinit(alloc);
    }

    fn findDocIndex(doc_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.docs.items.len) {
            if (std.mem.eql(u8, _.docs.items[i].doc_id, doc_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }
}

pub struct DocChunkerHub {
    alloc: std.mem.Allocator,
    config: HubConfig,
    tenants: std.ArrayListUnmanaged(TenantBucket),
    total_citation_checks: u64 = 0,
    total_citation_passed: u64 = 0,
    total_citation_rejected: u64 = 0,
    freed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): DocChunkerHub {
        return DocChunkerHub {
            alloc: alloc,
            config: HubConfig {},
            tenants: .empty,
            total_citation_checks: 0,
            total_citation_passed: 0,
            total_citation_rejected: 0,
            freed: false,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: HubConfig): DocChunkerHub! {
        config.validate()?;
        return DocChunkerHub {
            alloc: alloc,
            config: config,
            tenants: .empty,
            total_citation_checks: 0,
            total_citation_passed: 0,
            total_citation_rejected: 0,
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) {
            return;
        }
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit(_.alloc);
        _.freed = true;
    }

    ~init() {
        _.deinit();
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn getOrCreateTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) {
            return error.EmptyTenantId;
        }
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return error.TenantCapacityExceeded;
        }
        const tid = dupSlice(_.alloc, tenant_id)?;
        errdefer if (tid.len > 0) _.alloc.free(tid);
        _.tenants.append(_.alloc, TenantBucket {
            tenant_id: tid,
            docs: .empty,
            total_ingests: 0,
            total_reused_chunks: 0,
            total_embedded_chunks: 0,
        }) catch return error.OutOfMemory;
        return _.tenants.items.len - 1;
    }

    pub fn hasTenant(tenant_id: []const u8): bool {
        return _.findTenantIndex(tenant_id) != null;
    }

    pub fn hasDocument(tenant_id: []const u8, doc_id: []const u8): bool {
        const tidx = _.findTenantIndex(tenant_id) orelse return false;
        return _.tenants.items[tidx].findDocIndex(doc_id) != null;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn documentCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            total += _.tenants.items[i].docs.items.len;
            i += 1;
        }
        return total;
    }

    pub fn chunkCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            let j: usize = 0;
            while (j < _.tenants.items[i].docs.items.len) {
                total += _.tenants.items[i].docs.items[j].chunks.len;
                j += 1;
            }
            i += 1;
        }
        return total;
    }

    pub fn ingestDocument(
        *_,
        tenant_id: []const u8,
        doc_id: []const u8,
        content: []const u8,
        config: ChunkConfig,
        now_ms: i64,
    ): IngestDocReport! {
        if (tenant_id.len == 0) {
            return error.EmptyTenantId;
        }
        if (doc_id.len == 0) {
            return error.EmptyDocId;
        }
        if (content.len == 0) {
            return error.EmptyDocument;
        }

        let res = chunkDocument(_.alloc, doc_id, content, config)?;
        errdefer res.deinit();

        if (res.chunks.len > _.config.max_chunks_per_doc) {
            return error.ChunkCapacityExceeded;
        }

        const tidx = _.getOrCreateTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[tidx];

        if (didx := tenant.findDocIndex(doc_id)) {
            // Incremental update: diff old vs new chunks
            let existing = &tenant.docs.items[didx];
            let diff = diffDocumentChunks(_.alloc, existing.chunks, res.chunks)?;
            defer diff.deinit();

            const savings = diff.embeddingSavingsBps();
            const unchanged = diff.unchanged_count;
            const added = diff.added_count;
            const removed = diff.removed_count;

            // Free old chunks and swap in new chunks
            let ci: usize = 0;
            while (ci < existing.chunks.len) {
                existing.chunks[ci].deinit();
                ci += 1;
            }
            if (existing.chunks.len > 0) {
                _.alloc.free(existing.chunks);
            }

            existing.format = res.format;
            existing.source_bytes = res.source_bytes;
            existing.source_lines = res.source_lines;
            existing.doc_hash = res.doc_hash;
            existing.version += 1;
            existing.updated_at_ms = now_ms;
            existing.chunks = res.chunks;

            // Transfer ownership of chunks out of res
            res.chunks = res.chunks[0..0];
            res.deinit();

            tenant.total_ingests += 1;
            tenant.total_reused_chunks += @as(u64, unchanged);
            tenant.total_embedded_chunks += @as(u64, added);

            return IngestDocReport {
                doc_hash: existing.doc_hash,
                total_chunks: @as(u32, @intCast(existing.chunks.len)),
                unchanged_chunks: unchanged,
                added_chunks: added,
                removed_chunks: removed,
                embedding_savings_bps: savings,
                version: existing.version,
                is_update: true,
            };
        } else {
            if (tenant.docs.items.len >= _.config.max_docs_per_tenant) {
                return error.DocumentCapacityExceeded;
            }
            const doc_id_dup = dupSlice(_.alloc, doc_id)?;
            errdefer if (doc_id_dup.len > 0) _.alloc.free(doc_id_dup);

            const total_chunks = @as(u32, @intCast(res.chunks.len));
            const doc_hash = res.doc_hash;
            const rec = DocRecord {
                doc_id: doc_id_dup,
                format: res.format,
                source_bytes: res.source_bytes,
                source_lines: res.source_lines,
                doc_hash: doc_hash,
                version: 1,
                updated_at_ms: now_ms,
                chunks: res.chunks,
            };
            tenant.docs.append(_.alloc, rec) catch return error.OutOfMemory;

            // Ownership transferred to rec
            res.chunks = res.chunks[0..0];
            res.deinit();

            tenant.total_ingests += 1;
            tenant.total_embedded_chunks += @as(u64, total_chunks);

            return IngestDocReport {
                doc_hash: doc_hash,
                total_chunks: total_chunks,
                unchanged_chunks: 0,
                added_chunks: total_chunks,
                removed_chunks: 0,
                embedding_savings_bps: 0,
                version: 1,
                is_update: false,
            };
        }
    }

    pub fn deleteDocument(*_, tenant_id: []const u8, doc_id: []const u8): void! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let tenant = &_.tenants.items[tidx];
        const didx = tenant.findDocIndex(doc_id) orelse return error.DocumentNotFound;
        tenant.docs.items[didx].deinit(_.alloc);
        * = tenant.docs.orderedRemove(didx);
    }

    pub fn deleteTenant(*_, tenant_id: []const u8): void! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        _.tenants.items[tidx].deinit(_.alloc);
        * = _.tenants.orderedRemove(tidx);
    }

    pub fn getDocumentChunks(tenant_id: []const u8, doc_id: []const u8): ([]const DocumentChunk)? {
        const tidx = _.findTenantIndex(tenant_id) orelse return null;
        const didx = _.tenants.items[tidx].findDocIndex(doc_id) orelse return null;
        return _.tenants.items[tidx].docs.items[didx].chunks;
    }

    pub fn getChunk(tenant_id: []const u8, doc_id: []const u8, chunk_index: u32): (*const DocumentChunk)? {
        const tidx = _.findTenantIndex(tenant_id) orelse return null;
        const didx = _.tenants.items[tidx].findDocIndex(doc_id) orelse return null;
        const chunks = _.tenants.items[tidx].docs.items[didx].chunks;
        if (@as(usize, chunk_index) >= chunks.len) {
            return null;
        }
        return &chunks[@as(usize, chunk_index)];
    }

    pub fn verifyCitationQuote(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        doc_id: []const u8,
        chunk_index: u32,
        quote: []const u8,
        expected_content_hash: u64,
    ): CitationVerifyResult! {
        _.total_citation_checks += 1;

        if (quote.len == 0) {
            _.total_citation_rejected += 1;
            return makeCitationFailure(out_alloc, CitationFailureReason.EmptyQuote, 0, "");
        }
        const tidx = _.findTenantIndex(tenant_id) orelse {
            _.total_citation_rejected += 1;
            return makeCitationFailure(out_alloc, CitationFailureReason.TenantNotFound, 0, "");
        };
        const didx = _.tenants.items[tidx].findDocIndex(doc_id) orelse {
            _.total_citation_rejected += 1;
            return makeCitationFailure(out_alloc, CitationFailureReason.DocumentNotFound, 0, "");
        };
        const chunks = _.tenants.items[tidx].docs.items[didx].chunks;
        if (@as(usize, chunk_index) >= chunks.len) {
            _.total_citation_rejected += 1;
            return makeCitationFailure(out_alloc, CitationFailureReason.ChunkIndexOutOfRange, 0, "");
        }

        const res = verifyCitationQuoteWithHeading(out_alloc, &chunks[@as(usize, chunk_index)], quote, expected_content_hash, "")?;
        if (res.verified) {
            _.total_citation_passed += 1;
        } else {
            _.total_citation_rejected += 1;
        }
        return res;
    }

    pub fn getTenantStats(tenant_id: []const u8): TenantDocStats! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const t = &_.tenants.items[tidx];
        let chunk_cnt: u32 = 0;
        let src_bytes: u64 = 0;
        let chk_bytes: u64 = 0;
        let tok_est: u64 = 0;

        let di: usize = 0;
        while (di < t.docs.items.len) {
            const d = &t.docs.items[di];
            src_bytes += @as(u64, d.source_bytes);
            chunk_cnt += @as(u32, @intCast(d.chunks.len));
            let ci: usize = 0;
            while (ci < d.chunks.len) {
                chk_bytes += @as(u64, d.chunks[ci].text.len);
                tok_est += @as(u64, d.chunks[ci].token_estimate);
                ci += 1;
            }
            di += 1;
        }

        return TenantDocStats {
            doc_count: @as(u32, @intCast(t.docs.items.len)),
            chunk_count: chunk_cnt,
            total_source_bytes: src_bytes,
            total_chunk_bytes: chk_bytes,
            total_tokens_est: tok_est,
            total_ingests: t.total_ingests,
            total_reused_chunks: t.total_reused_chunks,
            total_embedded_chunks: t.total_embedded_chunks,
        };
    }

    pub fn getMetrics(): HubMetrics {
        let doc_cnt: u32 = 0;
        let chunk_cnt: u32 = 0;
        let src_bytes: u64 = 0;
        let chk_bytes: u64 = 0;
        let ingests: u64 = 0;
        let reused: u64 = 0;
        let embedded: u64 = 0;

        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const t = &_.tenants.items[ti];
            ingests += t.total_ingests;
            reused += t.total_reused_chunks;
            embedded += t.total_embedded_chunks;
            doc_cnt += @as(u32, @intCast(t.docs.items.len));
            let di: usize = 0;
            while (di < t.docs.items.len) {
                const d = &t.docs.items[di];
                src_bytes += @as(u64, d.source_bytes);
                chunk_cnt += @as(u32, @intCast(d.chunks.len));
                let ci: usize = 0;
                while (ci < d.chunks.len) {
                    chk_bytes += @as(u64, d.chunks[ci].text.len);
                    ci += 1;
                }
                di += 1;
            }
            ti += 1;
        }

        return HubMetrics {
            tenant_count: @as(u32, @intCast(_.tenants.items.len)),
            doc_count: doc_cnt,
            chunk_count: chunk_cnt,
            total_source_bytes: src_bytes,
            total_chunk_bytes: chk_bytes,
            total_ingests: ingests,
            total_reused_chunks: reused,
            total_embedded_chunks: embedded,
            total_citation_checks: _.total_citation_checks,
            total_citation_passed: _.total_citation_passed,
            total_citation_rejected: _.total_citation_rejected,
        };
    }

    pub fn renderMarkdownReport(out_alloc: std.mem.Allocator): []u8! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(out_alloc);

        const m = _.getMetrics();
        const header = std.fmt.allocPrint(
            out_alloc,
            "# DocChunkerHub Report\n\n- Tenants: {d}\n- Documents: {d}\n- Chunks: {d}\n- Source Bytes: {d}\n- Chunk Bytes: {d}\n- Ingests: {d} (reused={d}, embedded={d})\n- Citations: checks={d}, passed={d}, rejected={d}\n\n| Tenant | Docs | Chunks | Reused | Embedded |\n| --- | ---: | ---: | ---: | ---: |\n",
            .{
                m.tenant_count,
                m.doc_count,
                m.chunk_count,
                m.total_source_bytes,
                m.total_chunk_bytes,
                m.total_ingests,
                m.total_reused_chunks,
                m.total_embedded_chunks,
                m.total_citation_checks,
                m.total_citation_passed,
                m.total_citation_rejected,
            },
        ) catch return error.OutOfMemory;
        defer out_alloc.free(header);
        buf.appendSlice(out_alloc, header) catch return error.OutOfMemory;

        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const t = &_.tenants.items[ti];
            let t_chunks: usize = 0;
            let di: usize = 0;
            while (di < t.docs.items.len) {
                t_chunks += t.docs.items[di].chunks.len;
                di += 1;
            }
            const row = std.fmt.allocPrint(
                out_alloc,
                "| {s} | {d} | {d} | {d} | {d} |\n",
                .{ t.tenant_id, t.docs.items.len, t_chunks, t.total_reused_chunks, t.total_embedded_chunks },
            ) catch return error.OutOfMemory;
            defer out_alloc.free(row);
            buf.appendSlice(out_alloc, row) catch return error.OutOfMemory;
            ti += 1;
        }

        return buf.toOwnedSlice(out_alloc) catch return error.OutOfMemory;
    }

    // --- RFC 8878 Zstd ("DCK1") Cold Archive & Lossless Restore ---

    static fn serializeTenantBucket(
        buf: *std.ArrayListUnmanaged(u8),
        alloc: std.mem.Allocator,
        t: *const TenantBucket,
    ): void! {
        appendBytesWithLen(buf, alloc, t.tenant_id)?;
        appendU64Le(buf, alloc, t.total_ingests)?;
        appendU64Le(buf, alloc, t.total_reused_chunks)?;
        appendU64Le(buf, alloc, t.total_embedded_chunks)?;
        appendU32Le(buf, alloc, @as(u32, @intCast(t.docs.items.len)))?;

        let di: usize = 0;
        while (di < t.docs.items.len) {
            const d = &t.docs.items[di];
            appendBytesWithLen(buf, alloc, d.doc_id)?;
            appendU8(buf, alloc, @intFromEnum(d.format))?;
            appendU32Le(buf, alloc, d.source_bytes)?;
            appendU32Le(buf, alloc, d.source_lines)?;
            appendU64Le(buf, alloc, d.doc_hash)?;
            appendU32Le(buf, alloc, d.version)?;
            appendU64Le(buf, alloc, @as(u64, @bitCast(d.updated_at_ms)))?;
            appendU32Le(buf, alloc, @as(u32, @intCast(d.chunks.len)))?;

            let ci: usize = 0;
            while (ci < d.chunks.len) {
                const c = &d.chunks[ci];
                appendU8(buf, alloc, @intFromEnum(c.kind))?;
                appendU32Le(buf, alloc, c.token_estimate)?;
                appendBytesWithLen(buf, alloc, c.text)?;
                appendU32Le(buf, alloc, c.anchor.chunk_index)?;
                appendU32Le(buf, alloc, c.anchor.byte_start)?;
                appendU32Le(buf, alloc, c.anchor.byte_end)?;
                appendU32Le(buf, alloc, c.anchor.line_start)?;
                appendU32Le(buf, alloc, c.anchor.line_end)?;
                appendBytesWithLen(buf, alloc, c.anchor.heading_path)?;
                appendBytesWithLen(buf, alloc, c.anchor.symbol_name)?;
                appendU64Le(buf, alloc, c.anchor.content_hash)?;
                buf.appendSlice(alloc, &c.anchor.sha256_digest) catch return error.OutOfMemory;
                ci += 1;
            }
            di += 1;
        }
    }

    fn encodeRawToDck1Frame(out_alloc: std.mem.Allocator,
        raw: []const u8,
        doc_count: u32,
    ): []u8! {
        const raw_checksum = computeFnv1a64(raw);
        const compressed = zstdCompressWithLevel(out_alloc, raw, _.config.zstd_level, true) catch return error.ZstdError;
        defer out_alloc.free(compressed);

        const total_len = DCK_HEADER_SIZE + compressed.len;
        if (total_len > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }

        let frame = out_alloc.alloc(u8, total_len) catch return error.OutOfMemory;
        errdefer out_alloc.free(frame);

        @memcpy(frame[0..4], DCK_MAGIC);
        frame[4] = DCK_VERSION;
        frame[5] = DCK_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12][0..4], @as(u32, @intCast(raw.len)), .little);
        std.mem.writeInt(u32, frame[12..16][0..4], @as(u32, @intCast(compressed.len)), .little);
        std.mem.writeInt(u64, frame[16..24][0..8], raw_checksum, .little);
        std.mem.writeInt(u64, frame[24..32][0..8], 0, .little);
        std.mem.writeInt(u32, frame[32..36][0..4], doc_count, .little);
        if (compressed.len > 0) {
            @memcpy(frame[DCK_HEADER_SIZE..], compressed);
        }

        const frame_checksum = computeDckFrameChecksum(frame);
        std.mem.writeInt(u64, frame[24..32][0..8], frame_checksum, .little);
        return frame;
    }

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        let raw: std.ArrayListUnmanaged(u8) = .empty;
        defer raw.deinit(out_alloc);

        appendU32Le(&raw, out_alloc, @as(u32, @intCast(_.tenants.items.len)))?;
        let total_docs: u32 = 0;
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            total_docs += @as(u32, @intCast(_.tenants.items[ti].docs.items.len));
            serializeTenantBucket(&raw, out_alloc, &_.tenants.items[ti])?;
            ti += 1;
        }
        return _.encodeRawToDck1Frame(out_alloc, raw.items, total_docs);
    }

    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        const tidx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let raw: std.ArrayListUnmanaged(u8) = .empty;
        defer raw.deinit(out_alloc);

        appendU32Le(&raw, out_alloc, 1)?;
        const t = &_.tenants.items[tidx];
        serializeTenantBucket(&raw, out_alloc, t)?;
        return _.encodeRawToDck1Frame(out_alloc, raw.items, @as(u32, @intCast(t.docs.items.len)));
    }

    pub fn importArchive(*_, archive: []const u8): ArchiveImportReport! {
        if (archive.len > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }
        const hdr = inspectArchiveHeader(archive)?;
        if (hdr.raw_len > @as(u64, _.config.max_archive_bytes)) {
            return error.ArchiveTooLarge;
        }

        const comp_payload = archive[DCK_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch return error.ZstdError;
        defer _.alloc.free(raw);

        if (@as(u64, raw.len) != hdr.raw_len) {
            return error.CorruptArchive;
        }
        const actual_raw_checksum = computeFnv1a64(raw);
        if (actual_raw_checksum != hdr.raw_checksum) {
            return error.ChecksumMismatch;
        }

        // Parse into staged buckets first so any corrupt payload leaves the hub untouched
        let reader = BinReader { data: raw, pos: 0 };
        const tenant_cnt = @as(usize, reader.readU32Le()?);
        if (tenant_cnt > _.config.max_tenants) {
            return error.TenantCapacityExceeded;
        }

        let staged: std.ArrayListUnmanaged(TenantBucket) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < staged.items.len) {
                staged.items[k].deinit(_.alloc);
                k += 1;
            }
            staged.deinit(_.alloc);
        }

        let docs_imported: u32 = 0;
        let chunks_imported: u32 = 0;

        let ti: usize = 0;
        while (ti < tenant_cnt) {
            const tid_slice = reader.readSlice()?;
            if (tid_slice.len == 0) {
                return error.CorruptArchive;
            }
            const t_ingests = reader.readU64Le()?;
            const t_reused = reader.readU64Le()?;
            const t_embedded = reader.readU64Le()?;
            const doc_cnt = @as(usize, reader.readU32Le()?);
            if (doc_cnt > _.config.max_docs_per_tenant) {
                return error.DocumentCapacityExceeded;
            }

            const tid_dup = dupSlice(_.alloc, tid_slice)?;
            errdefer if (tid_dup.len > 0) _.alloc.free(tid_dup);

            let bucket = TenantBucket {
                tenant_id: tid_dup,
                docs: .empty,
                total_ingests: t_ingests,
                total_reused_chunks: t_reused,
                total_embedded_chunks: t_embedded,
            };
            errdefer bucket.deinit(_.alloc);

            let di: usize = 0;
            while (di < doc_cnt) {
                const doc_id_slice = reader.readSlice()?;
                if (doc_id_slice.len == 0) {
                    return error.CorruptArchive;
                }
                const fmt = DocFormat.fromU8(reader.readU8()?)?;
                const src_bytes = reader.readU32Le()?;
                const src_lines = reader.readU32Le()?;
                const doc_hash = reader.readU64Le()?;
                const ver = reader.readU32Le()?;
                const updated_at_ms = @as(i64, @bitCast(reader.readU64Le()?));
                const chunk_cnt = @as(usize, reader.readU32Le()?);
                if (chunk_cnt > _.config.max_chunks_per_doc) {
                    return error.ChunkCapacityExceeded;
                }

                const doc_id_dup = dupSlice(_.alloc, doc_id_slice)?;
                errdefer if (doc_id_dup.len > 0) _.alloc.free(doc_id_dup);

                let chunk_list: std.ArrayListUnmanaged(DocumentChunk) = .empty;
                errdefer {
                    let ck: usize = 0;
                    while (ck < chunk_list.items.len) {
                        chunk_list.items[ck].deinit();
                        ck += 1;
                    }
                    chunk_list.deinit(_.alloc);
                }

                let ci: usize = 0;
                while (ci < chunk_cnt) {
                    const kind = ChunkKind.fromU8(reader.readU8()?)?;
                    const tok_est = reader.readU32Le()?;
                    const text_slice = reader.readSlice()?;
                    const c_idx = reader.readU32Le()?;
                    const b_start = reader.readU32Le()?;
                    const b_end = reader.readU32Le()?;
                    const l_start = reader.readU32Le()?;
                    const l_end = reader.readU32Le()?;
                    const hpath_slice = reader.readSlice()?;
                    const sym_slice = reader.readSlice()?;
                    const c_hash = reader.readU64Le()?;
                    const sha_digest = reader.readFixed32()?;

                    // Verify chunk content hash integrity during restore
                    if (computeFnv1a64(text_slice) != c_hash) {
                        return error.ChecksumMismatch;
                    }

                    const text_dup = dupSlice(_.alloc, text_slice)?;
                    errdefer if (text_dup.len > 0) _.alloc.free(text_dup);
                    const anchor_doc_dup = dupSlice(_.alloc, doc_id_slice)?;
                    errdefer if (anchor_doc_dup.len > 0) _.alloc.free(anchor_doc_dup);
                    const hpath_dup = dupSlice(_.alloc, hpath_slice)?;
                    errdefer if (hpath_dup.len > 0) _.alloc.free(hpath_dup);
                    const sym_dup = dupSlice(_.alloc, sym_slice)?;
                    errdefer if (sym_dup.len > 0) _.alloc.free(sym_dup);

                    chunk_list.append(_.alloc, DocumentChunk {
                        alloc: _.alloc,
                        kind: kind,
                        text: text_dup,
                        token_estimate: tok_est,
                        anchor: CitationAnchor {
                            alloc: _.alloc,
                            doc_id: anchor_doc_dup,
                            chunk_index: c_idx,
                            byte_start: b_start,
                            byte_end: b_end,
                            line_start: l_start,
                            line_end: l_end,
                            heading_path: hpath_dup,
                            symbol_name: sym_dup,
                            content_hash: c_hash,
                            sha256_digest: sha_digest,
                            freed: false,
                        },
                        freed: false,
                    }) catch return error.OutOfMemory;

                    chunks_imported += 1;
                    ci += 1;
                }

                const owned_chunks = chunk_list.toOwnedSlice(_.alloc) catch return error.OutOfMemory;
                bucket.docs.append(_.alloc, DocRecord {
                    doc_id: doc_id_dup,
                    format: fmt,
                    source_bytes: src_bytes,
                    source_lines: src_lines,
                    doc_hash: doc_hash,
                    version: ver,
                    updated_at_ms: updated_at_ms,
                    chunks: owned_chunks,
                }) catch {
                    let fk: usize = 0;
                    while (fk < owned_chunks.len) {
                        owned_chunks[fk].deinit();
                        fk += 1;
                    }
                    if (owned_chunks.len > 0) _.alloc.free(owned_chunks);
                    return error.OutOfMemory;
                };

                docs_imported += 1;
                di += 1;
            }

            staged.append(_.alloc, bucket) catch return error.OutOfMemory;
            ti += 1;
        }

        if (reader.pos != raw.len) {
            return error.CorruptArchive;
        }

        // Commit staged tenants into hub (replacing existing tenants with matching tenant_id)
        let si: usize = 0;
        while (si < staged.items.len) {
            const incoming = staged.items[si];
            if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                _.tenants.items[existing_idx].deinit(_.alloc);
                _.tenants.items[existing_idx] = incoming;
            } else {
                if (_.tenants.items.len >= _.config.max_tenants) {
                    // Clean up remaining uncommitted staged buckets
                    let rem = si;
                    while (rem < staged.items.len) {
                        staged.items[rem].deinit(_.alloc);
                        rem += 1;
                    }
                    staged.deinit(_.alloc);
                    return error.TenantCapacityExceeded;
                }
                _.tenants.append(_.alloc, incoming) catch {
                    let rem = si;
                    while (rem < staged.items.len) {
                        staged.items[rem].deinit(_.alloc);
                        rem += 1;
                    }
                    staged.deinit(_.alloc);
                    return error.OutOfMemory;
                };
            }
            si += 1;
        }
        staged.deinit(_.alloc);

        return ArchiveImportReport {
            tenants_imported: @as(u32, @intCast(tenant_cnt)),
            docs_imported: docs_imported,
            chunks_imported: chunks_imported,
            raw_bytes: hdr.raw_len,
            compressed_bytes: hdr.compressed_len,
        };
    }
}
