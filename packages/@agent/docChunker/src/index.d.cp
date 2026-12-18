// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error DocChunkerError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyDocId, EmptyDocument, EmptyQuote, InvalidChunkParams, OverlapTooLarge, TenantNotFound, TenantCapacityExceeded, DocumentNotFound, DocumentCapacityExceeded, ChunkNotFound, ChunkCapacityExceeded, InvalidAnchorRange, ArchiveTooSmall, ArchiveTooLarge, InvalidArchiveMagic, UnsupportedArchiveVersion, UnsupportedArchiveFlags, ChecksumMismatch, CorruptArchive, ZstdError }

export enum DocFormat {
    Markdown = 0,
    Code = 1,
    Prose = 2,
    JsonLines = 3
}

export enum ChunkKind {
    MarkdownSection = 0,
    MarkdownCodeBlock = 1,
    MarkdownTable = 2,
    CodeSymbol = 3,
    CodePreamble = 4,
    ProseParagraph = 5,
    JsonRecordBatch = 6
}

export enum DiffStatus {
    Unchanged = 0,
    Added = 1,
    Removed = 2
}

export enum CitationFailureReason {
    None = 0,
    EmptyQuote = 1,
    TenantNotFound = 2,
    DocumentNotFound = 3,
    ChunkIndexOutOfRange = 4,
    HashMismatch = 5,
    QuoteNotFound = 6,
    ByteRangeMismatch = 7,
    HeadingPathMismatch = 8
}

export class ChunkConfig {
    format: DocFormat,
    max_chunk_bytes: usize,
    min_chunk_bytes: usize,
    overlap_bytes: usize,
    preserve_code_blocks: bool,
    preserve_tables: bool,
    include_heading_prefix: bool,
    heading_separator: &[]u8,
    trim_whitespace: bool,
    fn validate(): !void;
}

export class HubConfig {
    max_tenants: usize,
    max_docs_per_tenant: usize,
    max_chunks_per_doc: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class CitationAnchor {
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
    freed: bool,
    fn clone(out_alloc: std.mem.Allocator): !CitationAnchor;
    fn deinit(_: auto);
}

export class DocumentChunk {
    alloc: std.mem.Allocator,
    kind: ChunkKind,
    text: []u8,
    token_estimate: u32,
    anchor: CitationAnchor,
    freed: bool,
    fn clone(out_alloc: std.mem.Allocator): !DocumentChunk;
    fn deinit(_: auto);
}

export class ChunkResult {
    alloc: std.mem.Allocator,
    doc_id: []u8,
    format: DocFormat,
    source_bytes: u32,
    source_lines: u32,
    doc_hash: u64,
    chunks: []DocumentChunk,
    freed: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ChunkResult);
}

export class ChunkDiffEntry {
    status: DiffStatus,
    old_chunk_index: u32,
    new_chunk_index: u32,
    content_hash: u64,
    byte_len: u32,
}

export class ChunkDiffReport {
    alloc: std.mem.Allocator,
    unchanged_count: u32,
    added_count: u32,
    removed_count: u32,
    unchanged_bytes: u64,
    added_bytes: u64,
    removed_bytes: u64,
    entries: []ChunkDiffEntry,
    freed: bool,
    fn embeddingSavingsBps(): u32;
    fn embeddingSavingsPercent(): f64;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ChunkDiffReport);
}

export class CitationVerifyResult {
    alloc: std.mem.Allocator,
    verified: bool,
    reason: CitationFailureReason,
    matched_byte_offset: u32,
    matched_line_start: u32,
    matched_line_end: u32,
    content_hash: u64,
    heading_path: []u8,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut CitationVerifyResult);
}

export class IngestDocReport {
    doc_hash: u64,
    total_chunks: u32,
    unchanged_chunks: u32,
    added_chunks: u32,
    removed_chunks: u32,
    embedding_savings_bps: u32,
    version: u32,
    is_update: bool,
}

export class TenantDocStats {
    doc_count: u32,
    chunk_count: u32,
    total_source_bytes: u64,
    total_chunk_bytes: u64,
    total_tokens_est: u64,
    total_ingests: u64,
    total_reused_chunks: u64,
    total_embedded_chunks: u64,
}

export class HubMetrics {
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

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_len: u64,
    compressed_len: u64,
    raw_checksum: u64,
    frame_checksum: u64,
    doc_count: u32,
    fn compressionRatioBps(): u32;
}

export class ArchiveImportReport {
    tenants_imported: u32,
    docs_imported: u32,
    chunks_imported: u32,
    raw_bytes: u64,
    compressed_bytes: u64,
}

export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn isUtf8Continuation(b: u8): bool;
export fn utf8SeqLen(lead: u8): usize;
export fn floorUtf8Boundary(text: &[]u8, pos: usize): usize;
export fn ceilUtf8Boundary(text: &[]u8, pos: usize): usize;
export fn isValidUtf8Slice(text: &[]u8): bool;
export fn computeFnv1a64(data: &[]u8): u64;
export fn fnv1aUpdate(hash_in: u64, data: &[]u8): u64;
export fn fnv1aUpdateU64(hash_in: u64, val: u64): u64;
export fn computeSha256(data: &[]u8): [32]u8;
export fn digestEql(a: [32]u8, b: [32]u8): bool;
export fn digestToHex(digest: [32]u8): [64]u8;
export fn estimateTokens(text: &[]u8): u32;
export fn detectDocFormat(path_or_hint: &[]u8, content: &[]u8): DocFormat;
export fn asciiLower(c: u8): u8;
export fn endsWithIgnoreCase(haystack: &[]u8, suffix: &[]u8): bool;
export fn isAsciiSpace(c: u8): bool;
export fn trimAscii(s: &[]u8): &[]u8;
export fn trimHorizontal(s: &[]u8): &[]u8;
export class LineSpan {
    start: usize,
    end: usize,
    content_end: usize,
    line_num: u32,
}

export class LineIndex {
    alloc: std.mem.Allocator,
    lines: std.ArrayListUnmanaged(LineSpan),
    fn build(alloc: std.mem.Allocator, text: &[]u8): !LineIndex;
    fn deinit(_: auto);
    fn lineCount(): u32;
    fn lineNumberAt(byte_offset: usize): u32;
}

export fn buildChunk(alloc: std.mem.Allocator, doc_id: &[]u8, chunk_index: u32, kind: ChunkKind, raw_slice: &[]u8, byte_start: usize, byte_end: usize, line_index: &LineIndex, heading_path: &[]u8, symbol_name: &[]u8, config: ChunkConfig): !DocumentChunk;
export class HeadingMatch {
    level: usize,
    title: &[]u8,
}

export fn parseAtxHeading(line: &[]u8): HeadingMatch?;
export class FenceMarker {
    ch: u8,
    len: usize,
}

export fn parseFenceOpen(line: &[]u8): FenceMarker?;
export fn isFenceClose(line: &[]u8, open: FenceMarker): bool;
export fn isTableSeparatorLine(line: &[]u8): bool;
export fn isTableRowLine(line: &[]u8): bool;
export fn buildHeadingBreadcrumb(alloc: std.mem.Allocator, stack: &[DEFAULT_MAX_HEADING_DEPTH]&[]u8, sep: &[]u8): ![]u8;
export fn findSafeSplitPoint(text: &[]u8, start: usize, max_bytes: usize): usize;
export fn appendProseRangeChunks(alloc: std.mem.Allocator, out_chunks: &mut std.ArrayListUnmanaged(DocumentChunk), doc_id: &[]u8, full_text: &[]u8, range_start: usize, range_end: usize, kind: ChunkKind, line_index: &LineIndex, heading_path: &[]u8, symbol_name: &[]u8, config: ChunkConfig, enable_overlap: bool): !void;
export class MdAtom {
    kind: ChunkKind,
    start: usize,
    end: usize,
    heading_path: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn chunkMarkdown(alloc: std.mem.Allocator, doc_id: &[]u8, text: &[]u8, line_index: &LineIndex, config: ChunkConfig, out_chunks: &mut std.ArrayListUnmanaged(DocumentChunk)): !void;
export fn isIdentChar(c: u8): bool;
export fn extractCodeSymbol(line: &[]u8): (&[]u8)?;
export fn isCommentLine(line: &[]u8): bool;
export fn updateBraceDepth(line: &[]u8, depth_in: i32): i32;
export class CodeBlockSpan {
    start_line: usize,
    end_line: usize,
    symbol_name: &[]u8,
    kind: ChunkKind,
}

export fn chunkCode(alloc: std.mem.Allocator, doc_id: &[]u8, text: &[]u8, line_index: &LineIndex, config: ChunkConfig, out_chunks: &mut std.ArrayListUnmanaged(DocumentChunk)): !void;
export fn chunkProse(alloc: std.mem.Allocator, doc_id: &[]u8, text: &[]u8, line_index: &LineIndex, config: ChunkConfig, out_chunks: &mut std.ArrayListUnmanaged(DocumentChunk)): !void;
export fn chunkJsonLines(alloc: std.mem.Allocator, doc_id: &[]u8, text: &[]u8, line_index: &LineIndex, config: ChunkConfig, out_chunks: &mut std.ArrayListUnmanaged(DocumentChunk)): !void;
export fn chunkDocument(alloc: std.mem.Allocator, doc_id: &[]u8, content: &[]u8, config: ChunkConfig): !ChunkResult;
export fn diffDocumentChunks(alloc: std.mem.Allocator, old_chunks: &[]DocumentChunk, new_chunks: &[]DocumentChunk): !ChunkDiffReport;
export fn countNewlines(s: &[]u8): u32;
export fn makeCitationFailure(alloc: std.mem.Allocator, reason: CitationFailureReason, content_hash: u64, heading_path: &[]u8): !CitationVerifyResult;
export fn verifyCitationQuote(alloc: std.mem.Allocator, chunk: &DocumentChunk, quote: &[]u8, expected_content_hash: u64): !CitationVerifyResult;
export fn verifyCitationQuoteWithHeading(alloc: std.mem.Allocator, chunk: &DocumentChunk, quote: &[]u8, expected_content_hash: u64, expected_heading_path: &[]u8): !CitationVerifyResult;
export fn appendU8(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): !void;
export fn appendU32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn appendU64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn appendBytesWithLen(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, data: &[]u8): !void;
export fn readU32LeAt(data: &[]u8, off: usize): u32;
export fn readU64LeAt(data: &[]u8, off: usize): u64;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32Le(_: auto): !u32;
    fn readU64Le(_: auto): !u64;
    fn readFixed32(_: auto): ![32]u8;
    fn readSlice(_: auto): !&[]u8;
}

export fn computeDckFrameChecksum(frame: &[]u8): u64;
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class DocRecord {
    doc_id: []u8,
    format: DocFormat,
    source_bytes: u32,
    source_lines: u32,
    doc_hash: u64,
    version: u32,
    updated_at_ms: i64,
    chunks: []DocumentChunk,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantBucket {
    tenant_id: []u8,
    docs: std.ArrayListUnmanaged(DocRecord),
    total_ingests: u64,
    total_reused_chunks: u64,
    total_embedded_chunks: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findDocIndex(doc_id: &[]u8): usize?;
}

export class DocChunkerHub {
    alloc: std.mem.Allocator,
    config: HubConfig,
    tenants: std.ArrayListUnmanaged(TenantBucket),
    total_citation_checks: u64,
    total_citation_passed: u64,
    total_citation_rejected: u64,
    freed: bool,
    fn init(alloc: std.mem.Allocator): DocChunkerHub;
    fn initWithConfig(alloc: std.mem.Allocator, config: HubConfig): !DocChunkerHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut DocChunkerHub);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn getOrCreateTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn hasDocument(tenant_id: &[]u8, doc_id: &[]u8): bool;
    fn tenantCount(): usize;
    fn documentCount(): usize;
    fn chunkCount(): usize;
    fn ingestDocument(_: auto, tenant_id: &[]u8, doc_id: &[]u8, content: &[]u8, config: ChunkConfig, now_ms: i64): !IngestDocReport;
    fn deleteDocument(_: auto, tenant_id: &[]u8, doc_id: &[]u8): !void;
    fn deleteTenant(_: auto, tenant_id: &[]u8): !void;
    fn getDocumentChunks(tenant_id: &[]u8, doc_id: &[]u8): (&[]DocumentChunk)?;
    fn getChunk(tenant_id: &[]u8, doc_id: &[]u8, chunk_index: u32): (&DocumentChunk)?;
    fn verifyCitationQuote(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, doc_id: &[]u8, chunk_index: u32, quote: &[]u8, expected_content_hash: u64): !CitationVerifyResult;
    fn getTenantStats(tenant_id: &[]u8): !TenantDocStats;
    fn getMetrics(): HubMetrics;
    fn renderMarkdownReport(out_alloc: std.mem.Allocator): ![]u8;
    fn serializeTenantBucket(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, t: &TenantBucket): !void;
    fn encodeRawToDck1Frame(out_alloc: std.mem.Allocator, raw: &[]u8, doc_count: u32): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !ArchiveImportReport;
}

