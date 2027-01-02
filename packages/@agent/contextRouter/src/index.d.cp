// Type definitions for CP

import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error RouterError { OutOfMemory, EmptySessionKey, EmptyTenantId, EmptyModelId, EmptyQuery, EmptyResponse, InvalidBudget, InvalidThreshold, InvalidMaxEntries, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, TenantMismatch, TenantNotFound }

export enum MessageRole {
    System = 0,
    User = 1,
    Assistant = 2,
    Tool = 3
}

export fn roleName(role: MessageRole): &[]u8;
export class ChatMessage {
    role: MessageRole,
    content: &[]u8,
    name: &[]u8,
}

export class OwnedChatMessage {
    role: MessageRole,
    content: []u8,
    name: []u8,
    fn deinit(alloc: std.mem.Allocator);
}

export enum PrefixBustReason {
    None = 0,
    FirstTurn = 1,
    SystemPromptChanged = 2,
    ToolSchemasChanged = 3,
    HistoryDiverged = 4
}

export fn bustReasonName(r: PrefixBustReason): &[]u8;
export class PrefixPlan {
    prefix_sha256_hex: [64]u8,
    base_prefix_sha256_hex: [64]u8,
    cached_prefix_tokens: u64,
    uncached_suffix_tokens: u64,
    total_tokens: u64,
    shared_prefix_messages: usize,
    estimated_cache_hit_bps: u32,
    prefix_reused: bool,
    prefix_busted: bool,
    bust_reason: PrefixBustReason,
}

export class PrefixPlannerStats {
    tracked_sessions: usize,
    total_plans: u64,
    reused_plans: u64,
    busted_plans: u64,
    total_cached_tokens: u64,
    total_uncached_tokens: u64,
}

export enum CacheHitKind {
    Miss = 0,
    ExactHit = 1,
    SemanticHit = 2
}

export fn hitKindName(kind: CacheHitKind): &[]u8;
export class CacheLookupResult {
    kind: CacheHitKind,
    response_text: []u8,
    matched_entry_id: u64,
    similarity_bps: u32,
    saved_prompt_tokens: u64,
    saved_completion_tokens: u64,
    fn deinit(alloc: std.mem.Allocator);
}

export class CachePutInput {
    tenant_id: &[]u8,
    model_id: &[]u8,
    query_text: &[]u8,
    response_text: &[]u8,
    prompt_tokens: u64,
    completion_tokens: u64,
    now_ms: i64,
    ttl_ms: i64,
}

export class TenantRouterStats {
    active_entries: usize,
    exact_hits: u64,
    semantic_hits: u64,
    misses: u64,
    evictions: u64,
    expired_evictions: u64,
    saved_prompt_tokens: u64,
    saved_completion_tokens: u64,
}

export class HubConfig {
    max_entries_per_tenant: usize,
    default_min_similarity_bps: u32,
    zstd_level: i32,
    max_archive_bytes: usize,
}

export class CompactionPolicy {
    max_context_tokens: u64,
    keep_recent_turns: usize,
    max_tool_output_chars: usize,
    tool_head_chars: usize,
    tool_tail_chars: usize,
}

export class CompactedContext {
    messages: []OwnedChatMessage,
    original_tokens: u64,
    final_tokens: u64,
    saved_tokens: u64,
    dropped_turns: usize,
    truncated_messages: usize,
    fn deinit(alloc: std.mem.Allocator);
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    entry_count: u32,
    raw_fnv1a: u64,
    compressed_fnv1a: u64,
}

export class RestoreReport {
    entries_restored: usize,
    raw_size: usize,
    compressed_size: usize,
}

export fn fnv1a64(data: &[]u8): u64;
export fn fnv1a64Seeded(seed: u64, data: &[]u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn freeSlice(alloc: std.mem.Allocator, s: []u8);
export fn feedSha256U32(hasher: &mut std.crypto.hash.sha2.Sha256, v: u32);
export fn feedSha256LenPrefixed(hasher: &mut std.crypto.hash.sha2.Sha256, s: &[]u8);
export fn digestToHex(digest: [32]u8): [64]u8;
export fn estimateTokens(text: &[]u8): u64;
export fn estimateMessageTokens(msg: ChatMessage): u64;
export fn estimateOwnedMessageTokens(msg: OwnedChatMessage): u64;
export fn isAsciiSpaceOrPunct(b: u8): bool;
export fn toLowerAscii(b: u8): u8;
export fn normalizeQuery(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn makeModelQueryKey(alloc: std.mem.Allocator, model_id: &[]u8, normalized_query: &[]u8): ![]u8;
export fn sortAndDeduplicateU64(list: &mut ManagedVec<u64>);
export fn buildTokenShingles(alloc: std.mem.Allocator, normalized: &[]u8): !ManagedVec<u64>;
export fn jaccardSimilarityBps(a: &[]u64, b: &[]u64): u32;
export class SessionPrefixState {
    session_key: []u8,
    system_digest: [32]u8,
    tools_digest: [32]u8,
    base_digest: [32]u8,
    base_tokens: u64,
    msg_prefix_digests: ManagedVec<[32]u8>,
    msg_tokens: ManagedVec<u64>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PrefixCachePlanner {
    alloc: std.mem.Allocator,
    sessions: ManagedVec<SessionPrefixState>,
    session_index: ManagedStringMap<usize>,
    total_plans: u64,
    reused_plans: u64,
    busted_plans: u64,
    total_cached_tokens: u64,
    total_uncached_tokens: u64,
    fn init(alloc: std.mem.Allocator): PrefixCachePlanner;
    fn __cp_deinit(_: &mut PrefixCachePlanner);
    fn deinit(_: auto);
    fn plan(_: auto, session_key: &[]u8, system_prompt: &[]u8, tool_schemas: &[]&[]u8, messages: &[]ChatMessage): !PrefixPlan;
    fn stats(): PrefixPlannerStats;
}

export fn truncateToolOutput(alloc: std.mem.Allocator, content: &[]u8, head_chars: usize, tail_chars: usize): ![]u8;
export fn compactContextToBudget(alloc: std.mem.Allocator, messages: &[]ChatMessage, policy: CompactionPolicy): !CompactedContext;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeI64(_: auto, v: i64): !void;
    fn writeSlice(_: auto, s: &[]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class CacheEntry {
    entry_id: u64,
    model_id: []u8,
    raw_query: []u8,
    normalized_query: []u8,
    exact_key: []u8,
    response_text: []u8,
    shingles: ManagedVec<u64>,
    prompt_tokens: u64,
    completion_tokens: u64,
    created_at_ms: i64,
    expires_at_ms: i64,
    last_accessed_seq: u64,
    alive: bool,
    fn isExpired(now_ms: i64): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantBucket {
    tenant_id: []u8,
    entries: ManagedVec<CacheEntry>,
    exact_index: ManagedStringMap<usize>,
    active_count: usize,
    next_entry_id: u64,
    access_seq: u64,
    exact_hits: u64,
    semantic_hits: u64,
    misses: u64,
    evictions: u64,
    expired_evictions: u64,
    saved_prompt_tokens: u64,
    saved_completion_tokens: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn removeEntryAt(_: auto, alloc: std.mem.Allocator, idx: usize);
    fn purgeExpired(_: auto, alloc: std.mem.Allocator, now_ms: i64): usize;
    fn evictLruOne(_: auto, alloc: std.mem.Allocator): bool;
    fn findFreeSlot(): usize?;
}

export class ContextRouterHub {
    alloc: std.mem.Allocator,
    max_entries_per_tenant: usize,
    default_min_similarity_bps: u32,
    zstd_level: i32,
    max_archive_bytes: usize,
    tenants: ManagedVec<TenantBucket>,
    tenant_index: ManagedStringMap<usize>,
    fn init(alloc: std.mem.Allocator): ContextRouterHub;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: HubConfig): !ContextRouterHub;
    fn __cp_deinit(_: &mut ContextRouterHub);
    fn deinit(_: auto);
    fn getOrCreateTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn putCache(_: auto, input: CachePutInput): !u64;
    fn lookupCache(_: auto, tenant_id: &[]u8, model_id: &[]u8, query_text: &[]u8, now_ms: i64, min_similarity_bps_opt: u32, out_alloc: std.mem.Allocator): !CacheLookupResult;
    fn tenantStats(tenant_id: &[]u8): !TenantRouterStats;
    fn exportTenantArchive(tenant_id: &[]u8, out_alloc: std.mem.Allocator): ![]u8;
    fn importTenantArchive(_: auto, expected_tenant_id: &[]u8, archive: &[]u8): !RestoreReport;
}

export { COMPACTOR_MAX_MESSAGES, COMPACTOR_NO_GROUP, CompactMessageRole, CompactionAction, CompactionStatus, ToolPairIssueKind, CompactMessage, CompactionConfig, ToolPairIntegrityReport, CompactionPlan, validateToolPairIntegrity, markOrphanToolMessages, planContextCompaction, ContextStatus, ContextReport, ContextWindowAdvisor } from "./toolPairCompactor.cp";
export { PromptBlockKind, PromptBlockDesc, CachePlanConfig, CachePlanResult, planPromptCacheBreakpoints, computePrefixMatchTokens } from "./cacheBreakpoints.cp";
export { ContextSectionRequest, ContextSectionAlloc, ContextBudgetSummary, allocateContextBudget } from "./sectionBudget.cp";
