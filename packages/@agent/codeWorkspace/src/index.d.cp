// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error WorkspaceError { OutOfMemory, EmptyTenantId, EmptyPath, PathTooLong, PathTraversal, SensitivePathBlocked, QuotaExceeded, TenantNotFound, FileNotFound, ContextMismatch, PatchMalformed, AmbiguousMatch, CompressionFailed, DecompressionFailed, InvalidSnapshotBlob }

export enum RevisionOp {
    Write = 0,
    Delete = 1,
    UnifiedPatch = 2,
    SearchReplace = 3
}

export enum SourceLang {
    Unknown = 0,
    Cp = 1,
    Zig = 2,
    Rust = 3,
    TypeScript = 4,
    JavaScript = 5,
    Python = 6
}

export class TenantQuota {
    max_files: usize,
    max_total_bytes: usize,
    max_file_bytes: usize,
    zstd_level: i32,
}

export class TenantStats {
    file_count: usize,
    total_bytes: usize,
    revision_count: usize,
    next_rev_id: u64,
    dirty_files: usize,
}

export class RepoMapOptions {
    query: &[]u8,
    max_chars: usize,
    max_tokens_est: usize,
    max_symbols_per_file: usize,
}

export class RepoMapResult {
    text: []u8,
    files_scanned: usize,
    files_included: usize,
    symbols_included: usize,
    truncated: bool,
    est_tokens: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ChangesetEntry {
    path: []u8,
    content: []u8,
    revision: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ChangesetExport {
    entries: std.ArrayListUnmanaged(ChangesetEntry),
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SnapshotArtifact {
    compressed: []u8,
    raw_bytes: usize,
    compressed_bytes: usize,
    file_count: usize,
    revision_count: usize,
    fn compressionRatio(): f64;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RestoreSummary {
    file_count: usize,
    total_bytes: usize,
    revision_count: usize,
    next_rev_id: u64,
}

export fn dupeOrEmpty(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn endsWithIgnoreCase(haystack: &[]u8, suffix: &[]u8): bool;
export fn containsIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;
export fn writeU32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn writeU64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn writeI64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): !void;
export fn readU32Le(src: &[]u8, pos: &mut usize): !u32;
export fn readU64Le(src: &[]u8, pos: &mut usize): !u64;
export fn readI64Le(src: &[]u8, pos: &mut usize): !i64;
export fn readLenSlice(src: &[]u8, pos: &mut usize): !&[]u8;
export class TenantPathJail {
    alloc: std.mem.Allocator,
    max_path_len: usize,
    block_default_sensitive: bool,
    custom_denied: std.ArrayListUnmanaged([]u8),
    active: bool,
    fn init(alloc: std.mem.Allocator): TenantPathJail;
    fn __cp_deinit(_: &mut TenantPathJail);
    fn deinit(_: auto);
    fn addDeniedPattern(_: auto, pattern: &[]u8): !void;
    fn normalizePath(alloc: std.mem.Allocator, raw_path: &[]u8): ![]u8;
    fn isSensitivePath(canonical_path: &[]u8): bool;
}

export fn pathBasename(path: &[]u8): &[]u8;
export fn matchesDenyPattern(path: &[]u8, base: &[]u8, pattern: &[]u8): bool;
export class HunkHeader {
    old_start: usize,
    old_count: usize,
    new_start: usize,
    new_count: usize,
}

export fn splitLines(alloc: std.mem.Allocator, text: &[]u8): !std.ArrayListUnmanaged([]const u8);
export fn parseRangePair(s: &[]u8): !struct { start: usize, count: usize };
export fn parseHunkHeader(line: &[]u8): !HunkHeader;
export fn applyUnifiedPatchContent(alloc: std.mem.Allocator, original: &[]u8, diff_text: &[]u8): ![]u8;
export fn applySearchReplaceContent(alloc: std.mem.Allocator, original: &[]u8, search: &[]u8, replace: &[]u8, require_unique: bool): ![]u8;
export fn applySearchReplaceBlocksContent(alloc: std.mem.Allocator, original: &[]u8, blocks_text: &[]u8, require_unique: bool): ![]u8;
export class SymbolEntry {
    line: usize,
    signature: &[]u8,
}

export fn trimLeftSpaces(s: &[]u8): &[]u8;
export fn trimRightSpacesAndBrace(s: &[]u8): &[]u8;
export fn indentDepth(line: &[]u8): usize;
export fn isSymbolLine(lang: SourceLang, line: &[]u8): bool;
export fn extractFileSymbols(alloc: std.mem.Allocator, lang: SourceLang, content: &[]u8, max_symbols: usize): !std.ArrayListUnmanaged(SymbolEntry);
export fn tokenizeKeywords(alloc: std.mem.Allocator, query: &[]u8): !std.ArrayListUnmanaged([]const u8);
export fn isKeywordChar(c: u8): bool;
export class WorkspaceFile {
    path: []u8,
    content: []u8,
    revision: u64,
    updated_ms: i64,
    dirty: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RevisionRecord {
    rev_id: u64,
    timestamp_ms: i64,
    op: RevisionOp,
    delta_bytes: i64,
    path: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantWorkspace {
    tenant_id: []u8,
    quota: TenantQuota,
    files: std.ArrayListUnmanaged(WorkspaceFile),
    revisions: std.ArrayListUnmanaged(RevisionRecord),
    next_rev_id: u64,
    total_bytes: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findFileIndex(canonical_path: &[]u8): usize?;
    fn recordRevision(_: auto, alloc: std.mem.Allocator, op: RevisionOp, canonical_path: &[]u8, delta_bytes: i64, now_ms: i64): !u64;
}

export class RankedFile {
    file_idx: usize,
    score: u32,
    syms: std.ArrayListUnmanaged(SymbolEntry),
}

export class CodeWorkspaceHub {
    alloc: std.mem.Allocator,
    default_quota: TenantQuota,
    jail: TenantPathJail,
    tenants: std.ArrayListUnmanaged(TenantWorkspace),
    active: bool,
    fn init(alloc: std.mem.Allocator): CodeWorkspaceHub;
    fn initWithQuota(alloc: std.mem.Allocator, default_quota: TenantQuota): CodeWorkspaceHub;
    fn __cp_deinit(_: &mut CodeWorkspaceHub);
    fn deinit(_: auto);
    fn addDeniedPattern(_: auto, pattern: &[]u8): !void;
    fn validatePath(alloc: std.mem.Allocator, raw_path: &[]u8): ![]u8;
    fn tenantCount(): usize;
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn ensureTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn setTenantQuota(_: auto, tenant_id: &[]u8, quota: TenantQuota): !void;
    fn writeFile(_: auto, tenant_id: &[]u8, raw_path: &[]u8, content: &[]u8, now_ms: i64): !u64;
    fn readFile(tenant_id: &[]u8, raw_path: &[]u8): !&[]u8;
    fn fileExists(tenant_id: &[]u8, raw_path: &[]u8): bool;
    fn deleteFile(_: auto, tenant_id: &[]u8, raw_path: &[]u8, now_ms: i64): !void;
    fn tenantStats(tenant_id: &[]u8): !TenantStats;
    fn exportChangeset(alloc: std.mem.Allocator, tenant_id: &[]u8): !ChangesetExport;
    fn markTenantClean(_: auto, tenant_id: &[]u8): !void;
    fn evictTenant(_: auto, tenant_id: &[]u8): bool;
    fn commitPatchedContent(_: auto, tidx: usize, fidx: usize, canonical: &[]u8, patched: []u8, op: RevisionOp, now_ms: i64): !u64;
    fn applyUnifiedPatch(_: auto, tenant_id: &[]u8, raw_path: &[]u8, diff_text: &[]u8, now_ms: i64): !u64;
    fn applySearchReplace(_: auto, tenant_id: &[]u8, raw_path: &[]u8, search: &[]u8, replace: &[]u8, require_unique: bool, now_ms: i64): !u64;
    fn applySearchReplaceBlocks(_: auto, tenant_id: &[]u8, raw_path: &[]u8, blocks_text: &[]u8, require_unique: bool, now_ms: i64): !u64;
    fn buildRepoMap(alloc: std.mem.Allocator, tenant_id: &[]u8, opts: RepoMapOptions): !RepoMapResult;
    fn snapshotTenant(alloc: std.mem.Allocator, tenant_id: &[]u8): !SnapshotArtifact;
    fn restoreTenant(_: auto, compressed: &[]u8): !RestoreSummary;
}

