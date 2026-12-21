// @agent/contextRouter — Pure-CP, zero-FFI multi-tenant LLM prompt prefix
// cache planner, exact + 3-gram Jaccard semantic response cache with TTL/LRU
// eviction, adaptive token-budget context compactor, and RFC 8878 Zstd ("CTX1")
// lossless tenant archive/restore.
//
// Architecture:
//   1. Prompt Prefix Cache Planner (`PrefixCachePlanner` / `PrefixPlan`):
//      - Computes deterministic SHA-256 fingerprints over `system_prompt`,
//        `tool_schemas`, and cumulative message prefixes.
//      - Tracks per-session multi-turn prefix reuse (`cached_prefix_tokens`,
//        `uncached_suffix_tokens`, `estimated_cache_hit_bps`) and detects
//        prefix drift / busting (`SystemPromptChanged`, `ToolSchemasChanged`,
//        `HistoryDiverged`).
//   2. Multi-Tenant Exact + Near-Duplicate Semantic Response Cache (`ContextRouterHub`):
//      - Strictly isolated by `tenant_id + model_id` (zero cross-tenant sharing).
//      - O(1) normalized-text exact lookup (`ExactHit`), falling back to zero-FFI
//        token 3-gram Jaccard similarity search (`SemanticHit`, `similarity_bps >=
//        min_similarity_bps`) with TTL expiration and per-tenant LRU eviction.
//      - Real-time telemetry: `exact_hits`, `semantic_hits`, `misses`,
//        `saved_prompt_tokens`, `saved_completion_tokens`.
//   3. Adaptive Token-Budget Context Compactor (`compactContextToBudget`):
//      - Enforces `max_context_tokens` while preserving System Prompt and the
//        most recent `keep_recent_turns` turns intact.
//      - First applies head+tail truncation (`[... omitted N chars ...]`) to
//        oversized historical tool outputs, then folds oldest middle turns
//        until fitting within budget.
//   4. RFC 8878 Zstd ("CTX1") Tenant Cache Archive & Cross-Instance Restore:
//      - Wraps serialized tenant cache entries and telemetry in a 36-byte
//        `"CTX1"` dual FNV-1a self-verifying frame compressed via `cap:pack`.
//      - Rejects tampered frames and cross-tenant restore attempts.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const CTX_MAGIC: []const u8 = "CTX1";
pub const CTX_VERSION: u8 = 1;
pub const CTX_HEADER_SIZE: usize = 36;
pub const CTX_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_ENTRIES_PER_TENANT: usize = 256;
pub const DEFAULT_MIN_SIMILARITY_BPS: u32 = 6500;
pub const BPS_SCALE: u32 = 10000;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;
const MESSAGE_OVERHEAD_TOKENS: u64 = 4;

pub err RouterError {
    OutOfMemory,
    EmptySessionKey,
    EmptyTenantId,
    EmptyModelId,
    EmptyQuery,
    EmptyResponse,
    InvalidBudget,
    InvalidThreshold,
    InvalidMaxEntries,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    TenantMismatch,
    TenantNotFound,
}

// ============================================================================
// 1. Public Enums & Data Contracts
// ============================================================================

pub enum MessageRole: u8 {
    System = 0,
    User = 1,
    Assistant = 2,
    Tool = 3,
}

pub fn roleName(role: MessageRole): []const u8 {
    return switch (role) {
        .System => "system",
        .User => "user",
        .Assistant => "assistant",
        .Tool => "tool",
    };
}

pub struct ChatMessage {
    pub role: MessageRole,
    pub content: []const u8,
    pub name: []const u8 = "",
}

pub struct OwnedChatMessage {
    pub role: MessageRole,
    pub content: []u8,
    pub name: []u8,

    pub fn deinit(alloc: std.mem.Allocator) {
        freeSlice(alloc, _.content);
        freeSlice(alloc, _.name);
    }
}

pub enum PrefixBustReason: u8 {
    None = 0,
    FirstTurn = 1,
    SystemPromptChanged = 2,
    ToolSchemasChanged = 3,
    HistoryDiverged = 4,
}

pub fn bustReasonName(r: PrefixBustReason): []const u8 {
    return switch (r) {
        .None => "NONE",
        .FirstTurn => "FIRST_TURN",
        .SystemPromptChanged => "SYSTEM_PROMPT_CHANGED",
        .ToolSchemasChanged => "TOOL_SCHEMAS_CHANGED",
        .HistoryDiverged => "HISTORY_DIVERGED",
    };
}

pub struct PrefixPlan {
    pub prefix_sha256_hex: [64]u8,
    pub base_prefix_sha256_hex: [64]u8,
    pub cached_prefix_tokens: u64,
    pub uncached_suffix_tokens: u64,
    pub total_tokens: u64,
    pub shared_prefix_messages: usize,
    pub estimated_cache_hit_bps: u32,
    pub prefix_reused: bool,
    pub prefix_busted: bool,
    pub bust_reason: PrefixBustReason,
}

pub struct PrefixPlannerStats {
    pub tracked_sessions: usize,
    pub total_plans: u64,
    pub reused_plans: u64,
    pub busted_plans: u64,
    pub total_cached_tokens: u64,
    pub total_uncached_tokens: u64,
}

pub enum CacheHitKind: u8 {
    Miss = 0,
    ExactHit = 1,
    SemanticHit = 2,
}

pub fn hitKindName(kind: CacheHitKind): []const u8 {
    return switch (kind) {
        .Miss => "MISS",
        .ExactHit => "EXACT_HIT",
        .SemanticHit => "SEMANTIC_HIT",
    };
}

pub struct CacheLookupResult {
    pub kind: CacheHitKind,
    pub response_text: []u8,
    pub matched_entry_id: u64,
    pub similarity_bps: u32,
    pub saved_prompt_tokens: u64,
    pub saved_completion_tokens: u64,

    pub fn deinit(alloc: std.mem.Allocator) {
        freeSlice(alloc, _.response_text);
    }
}

pub struct CachePutInput {
    pub tenant_id: []const u8,
    pub model_id: []const u8,
    pub query_text: []const u8,
    pub response_text: []const u8,
    pub prompt_tokens: u64,
    pub completion_tokens: u64,
    pub now_ms: i64 = 0,
    pub ttl_ms: i64 = 0,
}

pub struct TenantRouterStats {
    pub active_entries: usize,
    pub exact_hits: u64,
    pub semantic_hits: u64,
    pub misses: u64,
    pub evictions: u64,
    pub expired_evictions: u64,
    pub saved_prompt_tokens: u64,
    pub saved_completion_tokens: u64,
}

pub struct HubConfig {
    pub max_entries_per_tenant: usize = DEFAULT_MAX_ENTRIES_PER_TENANT,
    pub default_min_similarity_bps: u32 = DEFAULT_MIN_SIMILARITY_BPS,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
}

pub struct CompactionPolicy {
    pub max_context_tokens: u64,
    pub keep_recent_turns: usize = 2,
    pub max_tool_output_chars: usize = 400,
    pub tool_head_chars: usize = 160,
    pub tool_tail_chars: usize = 160,
}

pub struct CompactedContext {
    pub messages: []OwnedChatMessage,
    pub original_tokens: u64,
    pub final_tokens: u64,
    pub saved_tokens: u64,
    pub dropped_turns: usize,
    pub truncated_messages: usize,

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.messages.len) {
            _.messages[i].deinit(alloc);
            i += 1;
        }
        if (_.messages.len > 0) {
            unsafe {
                alloc.free(_.messages);
            }
        }
    }
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub entry_count: u32,
    pub raw_fnv1a: u64,
    pub compressed_fnv1a: u64,
}

pub struct RestoreReport {
    pub entries_restored: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
}

// ============================================================================
// 2. Low-Level Helpers: FNV-1a, SHA-256, Token Estimator, Text Normalization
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

fn fnv1a64Seeded(seed: u64, data: []const u8): u64 {
    let h: u64 = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): []u8! {
    if (s.len == 0) return &.{};
    const buf = unsafe { alloc.alloc(u8, s.len) } catch return RouterError.OutOfMemory;
    @memcpy(buf, s);
    return buf;
}

fn freeSlice(alloc: std.mem.Allocator, s: []u8) {
    if (s.len > 0) {
        unsafe {
            alloc.free(s);
        }
    }
}

fn feedSha256U32(hasher: *std.crypto.hash.sha2.Sha256, v: u32) {
    let bytes: [4]u8 = undefined;
    std.mem.writeInt(u32, &bytes, v, .little);
    hasher.update(&bytes);
}

fn feedSha256LenPrefixed(hasher: *std.crypto.hash.sha2.Sha256, s: []const u8) {
    feedSha256U32(hasher, s.len as u32);
    if (s.len > 0) hasher.update(s);
}

fn digestToHex(digest: [32]u8): [64]u8 {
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

pub fn estimateTokens(text: []const u8): u64 {
    if (text.len == 0) return 0;
    let ascii_bytes: u64 = 0;
    let non_ascii_bytes: u64 = 0;
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] < 0x80) {
            ascii_bytes += 1;
        } else {
            non_ascii_bytes += 1;
        }
        i += 1;
    }
    // ~4 ASCII bytes per token, ~2 non-ASCII UTF-8 bytes per token (CJK ~1.5-2 bytes/token)
    const ascii_toks = (ascii_bytes + 3) / 4;
    const non_ascii_toks = (non_ascii_bytes + 1) / 2;
    const total = ascii_toks + non_ascii_toks;
    return if (total == 0) 1 else total;
}

pub fn estimateMessageTokens(msg: ChatMessage): u64 {
    return MESSAGE_OVERHEAD_TOKENS + estimateTokens(msg.name) + estimateTokens(msg.content);
}

fn estimateOwnedMessageTokens(msg: OwnedChatMessage): u64 {
    return MESSAGE_OVERHEAD_TOKENS + estimateTokens(msg.name) + estimateTokens(msg.content);
}

fn isAsciiSpaceOrPunct(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' ||
        b == ',' || b == '.' || b == '!' || b == '?' ||
        b == ';' || b == ':' || b == '"' || b == '\'' ||
        b == '(' || b == ')' || b == '[' || b == ']' ||
        b == '{' || b == '}';
}

fn toLowerAscii(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

// Normalizes query text: lowercase ASCII, collapse whitespace/punctuation into single spaces, trim edges.
pub fn normalizeQuery(alloc: std.mem.Allocator, text: []const u8): []u8! {
    let buf = OwnedBytes.init(alloc);
    errdefer buf.deinit();

    let prev_space = true;
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (isAsciiSpaceOrPunct(b)) {
            if (!prev_space) {
                buf.appendByte(' ') catch return RouterError.OutOfMemory;
                prev_space = true;
            }
        } else {
            buf.appendByte(toLowerAscii(b)) catch return RouterError.OutOfMemory;
            prev_space = false;
        }
        i += 1;
    }

    while (buf.len > 0 && buf.items[buf.len - 1] == ' ') {
        buf.len -= 1;
        buf.items = buf.buf[0..buf.len];
    }

    const out = buf.toOwnedSlice() catch return RouterError.OutOfMemory;
    return out;
}

fn makeModelQueryKey(alloc: std.mem.Allocator, model_id: []const u8, normalized_query: []const u8): []u8! {
    const total = model_id.len + 1 + normalized_query.len;
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.reserve(total) catch return RouterError.OutOfMemory;
    out.appendSlice(model_id) catch return RouterError.OutOfMemory;
    out.appendByte(0x1f) catch return RouterError.OutOfMemory;
    if (normalized_query.len > 0) {
        out.appendSlice(normalized_query) catch return RouterError.OutOfMemory;
    }
    return out.toOwnedSlice() catch return RouterError.OutOfMemory;
}

fn sortAndDeduplicateU64(list: *ManagedVec<u64>) {
    if (list.items.len <= 1) return;
    std.mem.sort(u64, list.items, {}, std.sort.asc(u64));
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < list.items.len) {
        if (list.items[read_idx] != list.items[write_idx - 1]) {
            list.items[write_idx] = list.items[read_idx];
            write_idx += 1;
        }
        read_idx += 1;
    }
    list.len = write_idx;
    list.items = list.buf[0..write_idx];
}

// Extracts sorted unique token 3-gram (plus token 1-gram/2-gram fallback for short queries)
// 64-bit FNV-1a hashes for fast O(N+M) Jaccard similarity.
fn buildTokenShingles(alloc: std.mem.Allocator, normalized: []const u8): ManagedVec<u64>! {
    let hashes = ManagedVec<u64>.init(alloc);
    errdefer hashes.deinit();
    if (normalized.len == 0) return hashes;

    let tokens = ManagedVec<[]const u8>.init(alloc);
    defer tokens.deinit();

    let i: usize = 0;
    while (i < normalized.len) {
        while (i < normalized.len && normalized[i] == ' ') i += 1;
        const start = i;
        while (i < normalized.len && normalized[i] != ' ') i += 1;
        if (i > start) {
            tokens.push(normalized[start..i]) catch return RouterError.OutOfMemory;
        }
    }

    if (tokens.items.len >= 3) {
        // Primary: token 3-grams
        let t: usize = 0;
        while (t + 2 < tokens.items.len) {
            let h = fnv1a64Seeded(FNV_OFFSET_BASIS, tokens.items[t]);
            h = fnv1a64Seeded(h, " ");
            h = fnv1a64Seeded(h, tokens.items[t + 1]);
            h = fnv1a64Seeded(h, " ");
            h = fnv1a64Seeded(h, tokens.items[t + 2]);
            hashes.push(h) catch return RouterError.OutOfMemory;
            t += 1;
        }
        // Also add token 1-grams tagged with a domain separator so minor single-word edits
        // retain smooth Jaccard overlap alongside strict 3-gram ordering.
        let u: usize = 0;
        while (u < tokens.items.len) {
            let h = fnv1a64Seeded(FNV_OFFSET_BASIS ^ 0x9e3779b97f4a7c15, tokens.items[u]);
            hashes.push(h) catch return RouterError.OutOfMemory;
            u += 1;
        }
    } else if (tokens.items.len > 0) {
        // Short query (< 3 tokens): combine token unigrams and character 3-grams
        let u: usize = 0;
        while (u < tokens.items.len) {
            const h = fnv1a64Seeded(FNV_OFFSET_BASIS ^ 0x9e3779b97f4a7c15, tokens.items[u]);
            hashes.push(h) catch return RouterError.OutOfMemory;
            u += 1;
        }
        if (normalized.len >= 3) {
            let c: usize = 0;
            while (c + 3 <= normalized.len) {
                const h = fnv1a64(normalized[c .. c + 3]);
                hashes.push(h) catch return RouterError.OutOfMemory;
                c += 1;
            }
        }
    }

    sortAndDeduplicateU64(&hashes);
    return hashes;
}

pub fn jaccardSimilarityBps(a: []const u64, b: []const u64): u32 {
    if (a.len == 0 && b.len == 0) return BPS_SCALE;
    if (a.len == 0 || b.len == 0) return 0;

    let ia: usize = 0;
    let ib: usize = 0;
    let inter: usize = 0;
    while (ia < a.len && ib < b.len) {
        if (a[ia] == b[ib]) {
            inter += 1;
            ia += 1;
            ib += 1;
        } else if (a[ia] < b[ib]) {
            ia += 1;
        } else {
            ib += 1;
        }
    }
    const uni = a.len + b.len - inter;
    if (uni == 0) return 0;
    return ((inter as u64 * (BPS_SCALE as u64)) / (uni as u64)) as u32;
}

// ============================================================================
// 3. Prompt Prefix Cache Planner (Deterministic ~init / deinit RAII)
// ============================================================================

struct SessionPrefixState {
    session_key: []u8,
    system_digest: [32]u8,
    tools_digest: [32]u8,
    base_digest: [32]u8,
    base_tokens: u64,
    msg_prefix_digests: ManagedVec<[32]u8>,
    msg_tokens: ManagedVec<u64>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.session_key);
        _.msg_prefix_digests.deinit();
        _.msg_tokens.deinit();
    }
}

pub struct PrefixCachePlanner {
    alloc: std.mem.Allocator,
    sessions: ManagedVec<SessionPrefixState>,
    session_index: ManagedStringMap<usize>,
    total_plans: u64,
    reused_plans: u64,
    busted_plans: u64,
    total_cached_tokens: u64,
    total_uncached_tokens: u64,

    pub static fn init(alloc: std.mem.Allocator): PrefixCachePlanner {
        return PrefixCachePlanner {
            alloc: alloc,
            sessions: ManagedVec<SessionPrefixState>.init(alloc),
            session_index: ManagedStringMap<usize>.init(alloc),
            total_plans: 0,
            reused_plans: 0,
            busted_plans: 0,
            total_cached_tokens: 0,
            total_uncached_tokens: 0,
        };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            _.sessions.items[i].deinit(_.alloc);
            i += 1;
        }
        _.sessions.deinit();
        _.session_index.deinit();
    }

    pub fn plan(
        *_,
        session_key: []const u8,
        system_prompt: []const u8,
        tool_schemas: []const []const u8,
        messages: []const ChatMessage,
    ): PrefixPlan! {
        if (session_key.len == 0) return RouterError.EmptySessionKey;

        // 1. Hash system prompt
        let sys_hasher = std.crypto.hash.sha2.Sha256.init(.{});
        feedSha256LenPrefixed(&sys_hasher, system_prompt);
        let sys_digest: [32]u8 = undefined;
        sys_hasher.final(&sys_digest);

        // 2. Hash tool schemas
        let tool_hasher = std.crypto.hash.sha2.Sha256.init(.{});
        feedSha256U32(&tool_hasher, tool_schemas.len as u32);
        let tools_tokens: u64 = 0;
        let ti: usize = 0;
        while (ti < tool_schemas.len) {
            feedSha256LenPrefixed(&tool_hasher, tool_schemas[ti]);
            tools_tokens += estimateTokens(tool_schemas[ti]);
            ti += 1;
        }
        let tools_digest: [32]u8 = undefined;
        tool_hasher.final(&tools_digest);

        // 3. Combined base prefix hash (system + tools)
        let base_hasher = std.crypto.hash.sha2.Sha256.init(.{});
        base_hasher.update(&sys_digest);
        base_hasher.update(&tools_digest);
        let base_digest: [32]u8 = undefined;
        base_hasher.final(&base_digest);

        const sys_tokens = if (system_prompt.len > 0) MESSAGE_OVERHEAD_TOKENS + estimateTokens(system_prompt) else 0;
        const base_tokens = sys_tokens + tools_tokens;

        // 4. Compute cumulative message prefix digests & token counts
        let new_digests = ManagedVec<[32]u8>.init(_.alloc);
        errdefer new_digests.deinit();
        let new_tokens = ManagedVec<u64>.init(_.alloc);
        errdefer new_tokens.deinit();

        let chain = base_digest;
        let total_msg_tokens: u64 = 0;
        let mi: usize = 0;
        while (mi < messages.len) {
            let mh = std.crypto.hash.sha2.Sha256.init(.{});
            mh.update(&chain);
            const role_byte: [1]u8 = .{ @intFromEnum(messages[mi].role) };
            mh.update(&role_byte);
            feedSha256LenPrefixed(&mh, messages[mi].name);
            feedSha256LenPrefixed(&mh, messages[mi].content);
            mh.final(&chain);

            const mtok = estimateMessageTokens(messages[mi]);
            total_msg_tokens += mtok;
            new_digests.push(chain) catch return RouterError.OutOfMemory;
            new_tokens.push(mtok) catch return RouterError.OutOfMemory;
            mi += 1;
        }

        const total_tokens = base_tokens + total_msg_tokens;

        // 5. Compare with previous session prefix state
        let cached_tokens: u64 = 0;
        let shared_msgs: usize = 0;
        let prefix_reused = false;
        let prefix_busted = false;
        let bust_reason = PrefixBustReason.FirstTurn;
        let effective_prefix_digest = base_digest;

        if (existing_idx := _.session_index.get(session_key)) {
            let prev = &_.sessions.items[existing_idx];
            const sys_same = std.mem.eql(u8, &prev.system_digest, &sys_digest);
            const tools_same = std.mem.eql(u8, &prev.tools_digest, &tools_digest);

            if (!sys_same) {
                prefix_busted = true;
                bust_reason = .SystemPromptChanged;
                cached_tokens = 0;
                shared_msgs = 0;
            } else if (!tools_same) {
                prefix_busted = true;
                bust_reason = .ToolSchemasChanged;
                cached_tokens = 0;
                shared_msgs = 0;
            } else {
                // Base prefix (system + tools) is intact and reusable!
                cached_tokens = base_tokens;
                prefix_reused = base_tokens > 0;
                const min_len = if (prev.msg_prefix_digests.items.len < new_digests.items.len)
                    prev.msg_prefix_digests.items.len
                else
                    new_digests.items.len;

                let k: usize = 0;
                while (k < min_len) {
                    if (std.mem.eql(u8, &prev.msg_prefix_digests.items[k], &new_digests.items[k])) {
                        cached_tokens += new_tokens.items[k];
                        effective_prefix_digest = new_digests.items[k];
                        shared_msgs += 1;
                        prefix_reused = true;
                        k += 1;
                    } else {
                        break;
                    }
                }

                if (prev.msg_prefix_digests.items.len > 0 && shared_msgs < prev.msg_prefix_digests.items.len) {
                    // Historical message mutated or truncated -> history diverged
                    prefix_busted = true;
                    bust_reason = .HistoryDiverged;
                } else {
                    prefix_busted = false;
                    bust_reason = .None;
                }
            }

            // Update existing session state in place
            prev.system_digest = sys_digest;
            prev.tools_digest = tools_digest;
            prev.base_digest = base_digest;
            prev.base_tokens = base_tokens;
            prev.msg_prefix_digests.deinit();
            prev.msg_prefix_digests = new_digests;
            prev.msg_tokens.deinit();
            prev.msg_tokens = new_tokens;
        } else {
            // First turn for this session: warm cache write (0 cached tokens yet)
            const key_copy = dupSlice(_.alloc, session_key)?;
            let st = SessionPrefixState {
                session_key: key_copy,
                system_digest: sys_digest,
                tools_digest: tools_digest,
                base_digest: base_digest,
                base_tokens: base_tokens,
                msg_prefix_digests: new_digests,
                msg_tokens: new_tokens,
            };
            const new_idx = _.sessions.items.len;
            _.sessions.push(st) catch {
                st.deinit(_.alloc);
                return RouterError.OutOfMemory;
            };
            _.session_index.put(_.sessions.items[new_idx].session_key, new_idx) catch {
                if (popped := _.sessions.pop()) {
                    let mut_popped = popped;
                    mut_popped.deinit(_.alloc);
                }
                return RouterError.OutOfMemory;
            };
            if (new_digests.items.len > 0) {
                effective_prefix_digest = _.sessions.items[new_idx].msg_prefix_digests.items[new_digests.items.len - 1];
            }
        }

        const uncached_tokens = if (total_tokens >= cached_tokens) total_tokens - cached_tokens else 0;
        const hit_bps: u32 = if (total_tokens == 0)
            0
        else
            ((cached_tokens * (BPS_SCALE as u64)) / total_tokens) as u32;

        _.total_plans += 1;
        if (prefix_reused) _.reused_plans += 1;
        if (prefix_busted) _.busted_plans += 1;
        _.total_cached_tokens += cached_tokens;
        _.total_uncached_tokens += uncached_tokens;

        return PrefixPlan {
            prefix_sha256_hex: digestToHex(effective_prefix_digest),
            base_prefix_sha256_hex: digestToHex(base_digest),
            cached_prefix_tokens: cached_tokens,
            uncached_suffix_tokens: uncached_tokens,
            total_tokens: total_tokens,
            shared_prefix_messages: shared_msgs,
            estimated_cache_hit_bps: hit_bps,
            prefix_reused: prefix_reused,
            prefix_busted: prefix_busted,
            bust_reason: bust_reason,
        };
    }

    pub fn stats(): PrefixPlannerStats {
        return PrefixPlannerStats {
            tracked_sessions: _.sessions.items.len,
            total_plans: _.total_plans,
            reused_plans: _.reused_plans,
            busted_plans: _.busted_plans,
            total_cached_tokens: _.total_cached_tokens,
            total_uncached_tokens: _.total_uncached_tokens,
        };
    }
}

// ============================================================================
// 4. Adaptive Token-Budget Context Compactor
// ============================================================================

fn truncateToolOutput(alloc: std.mem.Allocator, content: []const u8, head_chars: usize, tail_chars: usize): []u8! {
    const keep_head = if (head_chars < content.len) head_chars else content.len;
    const rem = content.len - keep_head;
    const keep_tail = if (tail_chars < rem) tail_chars else rem;
    const omitted = content.len - keep_head - keep_tail;
    if (omitted == 0) return dupSlice(alloc, content);

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (keep_head > 0) {
        out.appendSlice(content[0..keep_head]) catch return RouterError.OutOfMemory;
    }
    out.appendFmt("\n[... omitted {d} chars ...]\n", .{omitted}) catch return RouterError.OutOfMemory;
    if (keep_tail > 0) {
        out.appendSlice(content[content.len - keep_tail ..]) catch return RouterError.OutOfMemory;
    }
    return out.toOwnedSlice() catch return RouterError.OutOfMemory;
}

pub fn compactContextToBudget(
    alloc: std.mem.Allocator,
    messages: []const ChatMessage,
    policy: CompactionPolicy,
): CompactedContext! {
    if (policy.max_context_tokens == 0) return RouterError.InvalidBudget;

    // 1. Compute original token count
    let original_tokens: u64 = 0;
    let i: usize = 0;
    while (i < messages.len) {
        original_tokens += estimateMessageTokens(messages[i]);
        i += 1;
    }

    // 2. Partition indices:
    //    - Leading System messages: [0 .. sys_end)
    //    - Protected recent tail:   [tail_start .. messages.len) covering `keep_recent_turns` user turns
    //    - Compactable middle:      [sys_end .. tail_start)
    let sys_end: usize = 0;
    while (sys_end < messages.len && messages[sys_end].role == .System) {
        sys_end += 1;
    }

    let tail_start: usize = messages.len;
    if (policy.keep_recent_turns > 0 && messages.len > sys_end) {
        let user_turns_seen: usize = 0;
        let idx: usize = messages.len;
        while (idx > sys_end) {
            idx -= 1;
            if (messages[idx].role == .User) {
                user_turns_seen += 1;
                if (user_turns_seen == policy.keep_recent_turns) {
                    tail_start = idx;
                    break;
                }
            }
        }
        if (user_turns_seen < policy.keep_recent_turns) {
            tail_start = sys_end;
        }
    }

    // Build working owned copies of all messages
    let work = ManagedVec<OwnedChatMessage>.init(alloc);
    errdefer {
        let wi: usize = 0;
        while (wi < work.items.len) {
            work.items[wi].deinit(alloc);
            wi += 1;
        }
        work.deinit();
    }

    let active = ManagedVec<bool>.init(alloc);
    defer active.deinit();
    active.reserve(messages.len) catch return RouterError.OutOfMemory;

    i = 0;
    while (i < messages.len) {
        const c_copy = dupSlice(alloc, messages[i].content)?;
        errdefer freeSlice(alloc, c_copy);
        const n_copy = dupSlice(alloc, messages[i].name)?;
        work.push(OwnedChatMessage {
            role: messages[i].role,
            content: c_copy,
            name: n_copy,
        }) catch {
            freeSlice(alloc, n_copy);
            return RouterError.OutOfMemory;
        };
        active.appendAssumeCapacity(true);
        i += 1;
    }

    let current_tokens = original_tokens;
    let truncated_messages: usize = 0;
    let dropped_turns: usize = 0;

    // 3. Phase 1: Head+tail truncate oversized historical Tool outputs in middle window
    if (current_tokens > policy.max_context_tokens && sys_end < tail_start) {
        let m: usize = sys_end;
        while (m < tail_start) {
            if (work.items[m].role == .Tool && work.items[m].content.len > policy.max_tool_output_chars) {
                const old_toks = estimateOwnedMessageTokens(work.items[m]);
                const trunc = truncateToolOutput(
                    alloc,
                    work.items[m].content,
                    policy.tool_head_chars,
                    policy.tool_tail_chars,
                )?;
                freeSlice(alloc, work.items[m].content);
                work.items[m].content = trunc;
                const new_toks = estimateOwnedMessageTokens(work.items[m]);
                if (old_toks >= new_toks) {
                    current_tokens -= (old_toks - new_toks);
                } else {
                    current_tokens += (new_toks - old_toks);
                }
                truncated_messages += 1;
            }
            m += 1;
        }
    }

    // 4. Phase 2: Fold oldest middle turns (grouped by User turn boundaries) until <= budget
    if (current_tokens > policy.max_context_tokens && sys_end < tail_start) {
        let cursor: usize = sys_end;
        while (cursor < tail_start && current_tokens > policy.max_context_tokens) {
            // Find end of this turn: advance past current message, stop at next User message
            let turn_end: usize = cursor + 1;
            while (turn_end < tail_start && work.items[turn_end].role != .User) {
                turn_end += 1;
            }
            let k: usize = cursor;
            while (k < turn_end) {
                active.items[k] = false;
                const mtok = estimateOwnedMessageTokens(work.items[k]);
                if (current_tokens >= mtok) {
                    current_tokens -= mtok;
                } else {
                    current_tokens = 0;
                }
                k += 1;
            }
            dropped_turns += 1;
            cursor = turn_end;
        }
    }

    // 5. Assemble final output slice (optionally inserting a compact fold marker if turns were dropped)
    let out_list = ManagedVec<OwnedChatMessage>.init(alloc);
    errdefer {
        let oi: usize = 0;
        while (oi < out_list.items.len) {
            out_list.items[oi].deinit(alloc);
            oi += 1;
        }
        out_list.deinit();
    }

    // Move leading system messages
    let idx: usize = 0;
    while (idx < sys_end) {
        out_list.push(work.items[idx]) catch return RouterError.OutOfMemory;
        work.items[idx].content = &.{};
        work.items[idx].name = &.{};
        idx += 1;
    }

    // Insert fold notice if turns were dropped and budget accommodates it
    if (dropped_turns > 0) {
        let notice_buf = OwnedBytes.init(alloc);
        defer notice_buf.deinit();
        notice_buf.appendFmt(
            "[... folded {d} earlier turn(s) to fit token budget ...]",
            .{dropped_turns},
        ) catch return RouterError.OutOfMemory;
        const notice_toks = MESSAGE_OVERHEAD_TOKENS + estimateTokens(notice_buf.asSlice());
        if (current_tokens + notice_toks <= policy.max_context_tokens) {
            const notice = notice_buf.toOwnedSlice() catch return RouterError.OutOfMemory;
            out_list.push(OwnedChatMessage {
                role: .System,
                content: notice,
                name: &.{},
            }) catch {
                freeSlice(alloc, notice);
                return RouterError.OutOfMemory;
            };
            current_tokens += notice_toks;
        }
    }

    // Move remaining active messages; free dropped ones
    while (idx < work.items.len) {
        if (active.items[idx]) {
            out_list.push(work.items[idx]) catch return RouterError.OutOfMemory;
            work.items[idx].content = &.{};
            work.items[idx].name = &.{};
        } else {
            work.items[idx].deinit(alloc);
            work.items[idx].content = &.{};
            work.items[idx].name = &.{};
        }
        idx += 1;
    }

    work.deinit();

    const final_msgs = unsafe { alloc.alloc(OwnedChatMessage, out_list.items.len) } catch return RouterError.OutOfMemory;
    if (out_list.items.len > 0) {
        @memcpy(final_msgs, out_list.items);
        out_list.clear();
    }
    out_list.deinit();
    const saved = if (original_tokens >= current_tokens) original_tokens - current_tokens else 0;

    return CompactedContext {
        messages: final_msgs,
        original_tokens: original_tokens,
        final_tokens: current_tokens,
        saved_tokens: saved,
        dropped_turns: dropped_turns,
        truncated_messages: truncated_messages,
    };
}

// ============================================================================
// 5. Binary Codec & RFC 8878 Zstd ("CTX1") Framing Helpers
// ============================================================================

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter { alloc: alloc, buf: OwnedBytes.init(alloc) };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return RouterError.OutOfMemory;
    }

    fn writeU32(*_, v: u32): void! {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, v, .little);
        _.buf.appendSlice(&bytes) catch return RouterError.OutOfMemory;
    }

    fn writeU64(*_, v: u64): void! {
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(u64, &bytes, v, .little);
        _.buf.appendSlice(&bytes) catch return RouterError.OutOfMemory;
    }

    fn writeI64(*_, v: i64): void! {
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(i64, &bytes, v, .little);
        _.buf.appendSlice(&bytes) catch return RouterError.OutOfMemory;
    }

    fn writeSlice(*_, s: []const u8): void! {
        _.writeU32(s.len as u32)?;
        if (s.len > 0) {
            _.buf.appendSlice(s) catch return RouterError.OutOfMemory;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    static fn init(data: []const u8): BinReader {
        return BinReader { data: data, pos: 0 };
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return RouterError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return RouterError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64(*_): i64! {
        if (_.pos + 8 > _.data.len) return RouterError.InvalidArchive;
        const v = std.mem.readInt(i64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return RouterError.InvalidArchive;
        const s = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return s;
    }
}

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < CTX_HEADER_SIZE) return RouterError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], CTX_MAGIC)) return RouterError.InvalidArchive;

    const version = archive[4];
    if (version != CTX_VERSION) return RouterError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & CTX_FLAG_ZSTD) == 0) return RouterError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const compressed_size = std.mem.readInt(u32, archive[12..16], .little);
    const entry_count = std.mem.readInt(u32, archive[16..20], .little);
    const raw_fnv1a = std.mem.readInt(u64, archive[20..28], .little);
    const compressed_fnv1a = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != CTX_HEADER_SIZE + (compressed_size as usize)) {
        return RouterError.InvalidArchive;
    }

    const payload = archive[CTX_HEADER_SIZE..];
    if (fnv1a64(payload) != compressed_fnv1a) {
        return RouterError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: compressed_size,
        entry_count: entry_count,
        raw_fnv1a: raw_fnv1a,
        compressed_fnv1a: compressed_fnv1a,
    };
}

// ============================================================================
// 6. Multi-Tenant ContextRouterHub (Exact + 3-Gram Jaccard Cache + CTX1 Archive)
// ============================================================================

struct CacheEntry {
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

    fn isExpired(now_ms: i64): bool {
        if (_.expires_at_ms == 0) return false;
        return now_ms >= _.expires_at_ms;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.model_id);
        freeSlice(alloc, _.raw_query);
        freeSlice(alloc, _.normalized_query);
        freeSlice(alloc, _.exact_key);
        freeSlice(alloc, _.response_text);
        _.shingles.deinit();
    }
}

struct TenantBucket {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.tenant_id);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].alive) {
                _.entries.items[i].deinit(alloc);
            }
            i += 1;
        }
        _.entries.deinit();
        _.exact_index.deinit();
    }

    fn removeEntryAt(*_, alloc: std.mem.Allocator, idx: usize) {
        if (!_.entries.items[idx].alive) return;
        * = _.exact_index.remove(_.entries.items[idx].exact_key);
        _.entries.items[idx].deinit(alloc);
        _.entries.items[idx].model_id = &.{};
        _.entries.items[idx].raw_query = &.{};
        _.entries.items[idx].normalized_query = &.{};
        _.entries.items[idx].exact_key = &.{};
        _.entries.items[idx].response_text = &.{};
        _.entries.items[idx].alive = false;
        if (_.active_count > 0) _.active_count -= 1;
    }

    fn purgeExpired(*_, alloc: std.mem.Allocator, now_ms: i64): usize {
        let purged: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].alive && _.entries.items[i].isExpired(now_ms)) {
                _.removeEntryAt(alloc, i);
                _.expired_evictions += 1;
                purged += 1;
            }
            i += 1;
        }
        return purged;
    }

    fn evictLruOne(*_, alloc: std.mem.Allocator): bool {
        let found = false;
        let lru_idx: usize = 0;
        let lru_seq: u64 = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].alive) {
                if (!found || _.entries.items[i].last_accessed_seq < lru_seq) {
                    found = true;
                    lru_idx = i;
                    lru_seq = _.entries.items[i].last_accessed_seq;
                }
            }
            i += 1;
        }
        if (!found) return false;
        _.removeEntryAt(alloc, lru_idx);
        _.evictions += 1;
        return true;
    }

    fn findFreeSlot(): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (!_.entries.items[i].alive) return i;
            i += 1;
        }
        return null;
    }
}

pub struct ContextRouterHub {
    alloc: std.mem.Allocator,
    max_entries_per_tenant: usize,
    default_min_similarity_bps: u32,
    zstd_level: i32,
    max_archive_bytes: usize,
    tenants: ManagedVec<TenantBucket>,
    tenant_index: ManagedStringMap<usize>,

    pub static fn init(alloc: std.mem.Allocator): ContextRouterHub {
        return ContextRouterHub {
            alloc: alloc,
            max_entries_per_tenant: DEFAULT_MAX_ENTRIES_PER_TENANT,
            default_min_similarity_bps: DEFAULT_MIN_SIMILARITY_BPS,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_archive_bytes: DEFAULT_MAX_ARCHIVE_BYTES,
            tenants: ManagedVec<TenantBucket>.init(alloc),
            tenant_index: ManagedStringMap<usize>.init(alloc),
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, cfg: HubConfig): ContextRouterHub! {
        if (cfg.max_entries_per_tenant == 0) return RouterError.InvalidMaxEntries;
        if (cfg.default_min_similarity_bps == 0 || cfg.default_min_similarity_bps > BPS_SCALE) {
            return RouterError.InvalidThreshold;
        }
        if (cfg.zstd_level < 1 || cfg.zstd_level > 19) return RouterError.InvalidZstdLevel;
        return ContextRouterHub {
            alloc: alloc,
            max_entries_per_tenant: cfg.max_entries_per_tenant,
            default_min_similarity_bps: cfg.default_min_similarity_bps,
            zstd_level: cfg.zstd_level,
            max_archive_bytes: cfg.max_archive_bytes,
            tenants: ManagedVec<TenantBucket>.init(alloc),
            tenant_index: ManagedStringMap<usize>.init(alloc),
        };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit();
        _.tenant_index.deinit();
    }

    fn getOrCreateTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return RouterError.EmptyTenantId;
        if (idx := _.tenant_index.get(tenant_id)) {
            return idx;
        }
        const tid_copy = dupSlice(_.alloc, tenant_id)?;
        let bucket = TenantBucket {
            tenant_id: tid_copy,
            entries: ManagedVec<CacheEntry>.init(_.alloc),
            exact_index: ManagedStringMap<usize>.init(_.alloc),
            active_count: 0,
            next_entry_id: 1,
            access_seq: 0,
            exact_hits: 0,
            semantic_hits: 0,
            misses: 0,
            evictions: 0,
            expired_evictions: 0,
            saved_prompt_tokens: 0,
            saved_completion_tokens: 0,
        };
        const new_idx = _.tenants.items.len;
        _.tenants.push(bucket) catch {
            bucket.deinit(_.alloc);
            return RouterError.OutOfMemory;
        };
        _.tenant_index.put(_.tenants.items[new_idx].tenant_id, new_idx) catch {
            if (popped := _.tenants.pop()) {
                let mut_popped = popped;
                mut_popped.deinit(_.alloc);
            }
            return RouterError.OutOfMemory;
        };
        return new_idx;
    }

    pub fn putCache(*_, input: CachePutInput): u64! {
        if (input.tenant_id.len == 0) return RouterError.EmptyTenantId;
        if (input.model_id.len == 0) return RouterError.EmptyModelId;
        if (input.query_text.len == 0) return RouterError.EmptyQuery;
        if (input.response_text.len == 0) return RouterError.EmptyResponse;

        const bucket_idx = _.getOrCreateTenantIndex(input.tenant_id)?;
        let bucket = &_.tenants.items[bucket_idx];
        * = bucket.purgeExpired(_.alloc, input.now_ms);

        const norm = normalizeQuery(_.alloc, input.query_text)?;
        errdefer freeSlice(_.alloc, norm);
        if (norm.len == 0) return RouterError.EmptyQuery;

        const exact_key = makeModelQueryKey(_.alloc, input.model_id, norm)?;
        errdefer freeSlice(_.alloc, exact_key);

        const expires_at: i64 = if (input.ttl_ms > 0) input.now_ms + input.ttl_ms else 0;

        // If exact entry already exists for (tenant_id, model_id, normalized_query), update in place
        if (existing_idx := bucket.exact_index.get(exact_key)) {
            freeSlice(_.alloc, exact_key);
            freeSlice(_.alloc, norm);

            const resp_copy = dupSlice(_.alloc, input.response_text)?;
            errdefer freeSlice(_.alloc, resp_copy);
            const raw_copy = dupSlice(_.alloc, input.query_text)?;

            let e = &bucket.entries.items[existing_idx];
            freeSlice(_.alloc, e.response_text);
            freeSlice(_.alloc, e.raw_query);
            e.response_text = resp_copy;
            e.raw_query = raw_copy;
            e.prompt_tokens = input.prompt_tokens;
            e.completion_tokens = input.completion_tokens;
            e.created_at_ms = input.now_ms;
            e.expires_at_ms = expires_at;
            bucket.access_seq += 1;
            e.last_accessed_seq = bucket.access_seq;
            return e.entry_id;
        }

        // Enforce per-tenant max capacity via LRU eviction
        while (bucket.active_count >= _.max_entries_per_tenant) {
            if (!bucket.evictLruOne(_.alloc)) break;
        }

        let shingles = buildTokenShingles(_.alloc, norm)?;
        errdefer shingles.deinit();

        const model_copy = dupSlice(_.alloc, input.model_id)?;
        errdefer freeSlice(_.alloc, model_copy);
        const raw_copy = dupSlice(_.alloc, input.query_text)?;
        errdefer freeSlice(_.alloc, raw_copy);
        const resp_copy = dupSlice(_.alloc, input.response_text)?;
        errdefer freeSlice(_.alloc, resp_copy);

        const eid = bucket.next_entry_id;
        bucket.next_entry_id += 1;
        bucket.access_seq += 1;

        let entry = CacheEntry {
            entry_id: eid,
            model_id: model_copy,
            raw_query: raw_copy,
            normalized_query: norm,
            exact_key: exact_key,
            response_text: resp_copy,
            shingles: shingles,
            prompt_tokens: input.prompt_tokens,
            completion_tokens: input.completion_tokens,
            created_at_ms: input.now_ms,
            expires_at_ms: expires_at,
            last_accessed_seq: bucket.access_seq,
            alive: true,
        };

        let slot_idx: usize = 0;
        if (free_slot := bucket.findFreeSlot()) {
            slot_idx = free_slot;
            bucket.entries.items[slot_idx] = entry;
        } else {
            slot_idx = bucket.entries.items.len;
            bucket.entries.push(entry) catch {
                entry.deinit(_.alloc);
                return RouterError.OutOfMemory;
            };
        }

        bucket.exact_index.put(bucket.entries.items[slot_idx].exact_key, slot_idx) catch {
            bucket.entries.items[slot_idx].deinit(_.alloc);
            bucket.entries.items[slot_idx].alive = false;
            return RouterError.OutOfMemory;
        };
        bucket.active_count += 1;
        return eid;
    }

    pub fn lookupCache(
        *_,
        tenant_id: []const u8,
        model_id: []const u8,
        query_text: []const u8,
        now_ms: i64,
        min_similarity_bps_opt: u32,
        out_alloc: std.mem.Allocator,
    ): CacheLookupResult! {
        if (tenant_id.len == 0) return RouterError.EmptyTenantId;
        if (model_id.len == 0) return RouterError.EmptyModelId;
        if (query_text.len == 0) return RouterError.EmptyQuery;

        const min_sim = if (min_similarity_bps_opt == 0) _.default_min_similarity_bps else min_similarity_bps_opt;
        if (min_sim > BPS_SCALE) return RouterError.InvalidThreshold;

        let bucket_opt = _.tenant_index.get(tenant_id);
        if (bucket_opt == null) {
            return CacheLookupResult {
                kind: .Miss,
                response_text: &.{},
                matched_entry_id: 0,
                similarity_bps: 0,
                saved_prompt_tokens: 0,
                saved_completion_tokens: 0,
            };
        }
        let bucket = &_.tenants.items[bucket_opt.?];

        const norm = normalizeQuery(_.alloc, query_text)?;
        defer freeSlice(_.alloc, norm);
        if (norm.len == 0) {
            bucket.misses += 1;
            return CacheLookupResult {
                kind: .Miss,
                response_text: &.{},
                matched_entry_id: 0,
                similarity_bps: 0,
                saved_prompt_tokens: 0,
                saved_completion_tokens: 0,
            };
        }

        // 1. O(1) exact normalized-text lookup within (tenant_id, model_id)
        const exact_key = makeModelQueryKey(_.alloc, model_id, norm)?;
        defer freeSlice(_.alloc, exact_key);

        if (idx := bucket.exact_index.get(exact_key)) {
            if (bucket.entries.items[idx].alive && !bucket.entries.items[idx].isExpired(now_ms)) {
                bucket.access_seq += 1;
                bucket.entries.items[idx].last_accessed_seq = bucket.access_seq;
                bucket.exact_hits += 1;
                bucket.saved_prompt_tokens += bucket.entries.items[idx].prompt_tokens;
                bucket.saved_completion_tokens += bucket.entries.items[idx].completion_tokens;

                const resp_copy = dupSlice(out_alloc, bucket.entries.items[idx].response_text)?;
                return CacheLookupResult {
                    kind: .ExactHit,
                    response_text: resp_copy,
                    matched_entry_id: bucket.entries.items[idx].entry_id,
                    similarity_bps: BPS_SCALE,
                    saved_prompt_tokens: bucket.entries.items[idx].prompt_tokens,
                    saved_completion_tokens: bucket.entries.items[idx].completion_tokens,
                };
            } else if (bucket.entries.items[idx].alive && bucket.entries.items[idx].isExpired(now_ms)) {
                bucket.removeEntryAt(_.alloc, idx);
                bucket.expired_evictions += 1;
            }
        }

        // 2. Zero-FFI 3-gram Jaccard semantic fallback within same (tenant_id, model_id)
        let query_shingles = buildTokenShingles(_.alloc, norm)?;
        defer query_shingles.deinit();

        let best_found = false;
        let best_idx: usize = 0;
        let best_sim: u32 = 0;

        let i: usize = 0;
        while (i < bucket.entries.items.len) {
            if (bucket.entries.items[i].alive) {
                if (bucket.entries.items[i].isExpired(now_ms)) {
                    bucket.removeEntryAt(_.alloc, i);
                    bucket.expired_evictions += 1;
                    i += 1;
                    continue;
                }
                if (std.mem.eql(u8, bucket.entries.items[i].model_id, model_id)) {
                    const sim = jaccardSimilarityBps(query_shingles.asSlice(), bucket.entries.items[i].shingles.asSlice());
                    if (sim >= min_sim && (!best_found || sim > best_sim)) {
                        best_found = true;
                        best_idx = i;
                        best_sim = sim;
                    }
                }
            }
            i += 1;
        }

        if (best_found) {
            bucket.access_seq += 1;
            bucket.entries.items[best_idx].last_accessed_seq = bucket.access_seq;
            bucket.semantic_hits += 1;
            bucket.saved_prompt_tokens += bucket.entries.items[best_idx].prompt_tokens;
            bucket.saved_completion_tokens += bucket.entries.items[best_idx].completion_tokens;

            const resp_copy = dupSlice(out_alloc, bucket.entries.items[best_idx].response_text)?;
            return CacheLookupResult {
                kind: .SemanticHit,
                response_text: resp_copy,
                matched_entry_id: bucket.entries.items[best_idx].entry_id,
                similarity_bps: best_sim,
                saved_prompt_tokens: bucket.entries.items[best_idx].prompt_tokens,
                saved_completion_tokens: bucket.entries.items[best_idx].completion_tokens,
            };
        }

        bucket.misses += 1;
        return CacheLookupResult {
            kind: .Miss,
            response_text: &.{},
            matched_entry_id: 0,
            similarity_bps: 0,
            saved_prompt_tokens: 0,
            saved_completion_tokens: 0,
        };
    }

    pub fn tenantStats(tenant_id: []const u8): TenantRouterStats! {
        if (tenant_id.len == 0) return RouterError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return RouterError.TenantNotFound;
        const b = &_.tenants.items[idx];
        return TenantRouterStats {
            active_entries: b.active_count,
            exact_hits: b.exact_hits,
            semantic_hits: b.semantic_hits,
            misses: b.misses,
            evictions: b.evictions,
            expired_evictions: b.expired_evictions,
            saved_prompt_tokens: b.saved_prompt_tokens,
            saved_completion_tokens: b.saved_completion_tokens,
        };
    }

    // ------------------------------------------------------------------------
    // 6.1 RFC 8878 Zstd ("CTX1") Tenant Cache Archive & Cross-Instance Restore
    // ------------------------------------------------------------------------

    pub fn exportTenantArchive(tenant_id: []const u8, out_alloc: std.mem.Allocator): []u8! {
        if (tenant_id.len == 0) return RouterError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return RouterError.TenantNotFound;
        const b = &_.tenants.items[idx];

        let w = BinWriter.init(_.alloc);
        defer w.deinit();

        // Tenant header & telemetry
        w.writeSlice(b.tenant_id)?;
        w.writeU64(b.next_entry_id)?;
        w.writeU64(b.access_seq)?;
        w.writeU64(b.exact_hits)?;
        w.writeU64(b.semantic_hits)?;
        w.writeU64(b.misses)?;
        w.writeU64(b.evictions)?;
        w.writeU64(b.expired_evictions)?;
        w.writeU64(b.saved_prompt_tokens)?;
        w.writeU64(b.saved_completion_tokens)?;
        w.writeU32(b.active_count as u32)?;

        let written_entries: u32 = 0;
        let i: usize = 0;
        while (i < b.entries.items.len) {
            if (b.entries.items[i].alive) {
                const e = &b.entries.items[i];
                w.writeU64(e.entry_id)?;
                w.writeSlice(e.model_id)?;
                w.writeSlice(e.raw_query)?;
                w.writeSlice(e.response_text)?;
                w.writeU64(e.prompt_tokens)?;
                w.writeU64(e.completion_tokens)?;
                w.writeI64(e.created_at_ms)?;
                w.writeI64(e.expires_at_ms)?;
                w.writeU64(e.last_accessed_seq)?;
                written_entries += 1;
            }
            i += 1;
        }

        const raw = w.buf.items;
        const raw_hash = fnv1a64(raw);

        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return RouterError.CompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(compressed);
            }
        }

        const comp_hash = fnv1a64(compressed);
        let hdr_buf: [CTX_HEADER_SIZE]u8 = undefined;
        @memcpy(hdr_buf[0..4], CTX_MAGIC);
        hdr_buf[4] = CTX_VERSION;
        hdr_buf[5] = CTX_FLAG_ZSTD;
        hdr_buf[6] = 0;
        hdr_buf[7] = 0;
        std.mem.writeInt(u32, hdr_buf[8..12], raw.len as u32, .little);
        std.mem.writeInt(u32, hdr_buf[12..16], compressed.len as u32, .little);
        std.mem.writeInt(u32, hdr_buf[16..20], written_entries, .little);
        std.mem.writeInt(u64, hdr_buf[20..28], raw_hash, .little);
        std.mem.writeInt(u64, hdr_buf[28..36], comp_hash, .little);

        let frame_buf = OwnedBytes.init(out_alloc);
        errdefer frame_buf.deinit();
        frame_buf.reserve(CTX_HEADER_SIZE + compressed.len) catch return RouterError.OutOfMemory;
        frame_buf.appendSlice(&hdr_buf) catch return RouterError.OutOfMemory;
        frame_buf.appendSlice(compressed) catch return RouterError.OutOfMemory;
        return frame_buf.toOwnedSlice() catch return RouterError.OutOfMemory;
    }

    pub fn importTenantArchive(*_, expected_tenant_id: []const u8, archive: []const u8): RestoreReport! {
        if (expected_tenant_id.len == 0) return RouterError.EmptyTenantId;

        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.max_archive_bytes) return RouterError.InvalidArchive;

        const raw = zstdDecompress(_.alloc, archive[CTX_HEADER_SIZE..], _.max_archive_bytes) catch {
            return RouterError.DecompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(raw);
            }
        }

        if (raw.len != (hdr.raw_size as usize)) return RouterError.InvalidArchive;
        if (fnv1a64(raw) != hdr.raw_fnv1a) return RouterError.ChecksumMismatch;

        let r = BinReader.init(raw);
        const archived_tid = r.readSlice()?;
        if (!std.mem.eql(u8, archived_tid, expected_tenant_id)) {
            return RouterError.TenantMismatch;
        }

        const next_entry_id = r.readU64()?;
        const access_seq = r.readU64()?;
        const exact_hits = r.readU64()?;
        const semantic_hits = r.readU64()?;
        const misses = r.readU64()?;
        const evictions = r.readU64()?;
        const expired_evictions = r.readU64()?;
        const saved_prompt_tokens = r.readU64()?;
        const saved_completion_tokens = r.readU64()?;
        const entry_count = (r.readU32()?) as usize;

        if (entry_count != (hdr.entry_count as usize)) return RouterError.InvalidArchive;

        // Stage restored bucket fully before committing (atomic rollback on corrupt frame)
        const tid_copy = dupSlice(_.alloc, expected_tenant_id)?;
        let staged = TenantBucket {
            tenant_id: tid_copy,
            entries: ManagedVec<CacheEntry>.init(_.alloc),
            exact_index: ManagedStringMap<usize>.init(_.alloc),
            active_count: 0,
            next_entry_id: next_entry_id,
            access_seq: access_seq,
            exact_hits: exact_hits,
            semantic_hits: semantic_hits,
            misses: misses,
            evictions: evictions,
            expired_evictions: expired_evictions,
            saved_prompt_tokens: saved_prompt_tokens,
            saved_completion_tokens: saved_completion_tokens,
        };
        errdefer staged.deinit(_.alloc);

        let e_idx: usize = 0;
        while (e_idx < entry_count) {
            const entry_id = r.readU64()?;
            const model_id = r.readSlice()?;
            const raw_query = r.readSlice()?;
            const response_text = r.readSlice()?;
            const prompt_tokens = r.readU64()?;
            const completion_tokens = r.readU64()?;
            const created_at_ms = r.readI64()?;
            const expires_at_ms = r.readI64()?;
            const last_accessed_seq = r.readU64()?;

            if (model_id.len == 0 || raw_query.len == 0 || response_text.len == 0) {
                return RouterError.InvalidArchive;
            }

            const norm = normalizeQuery(_.alloc, raw_query)?;
            errdefer freeSlice(_.alloc, norm);
            const exact_key = makeModelQueryKey(_.alloc, model_id, norm)?;
            errdefer freeSlice(_.alloc, exact_key);
            let shingles = buildTokenShingles(_.alloc, norm)?;
            errdefer shingles.deinit();

            const model_copy = dupSlice(_.alloc, model_id)?;
            errdefer freeSlice(_.alloc, model_copy);
            const query_copy = dupSlice(_.alloc, raw_query)?;
            errdefer freeSlice(_.alloc, query_copy);
            const resp_copy = dupSlice(_.alloc, response_text)?;
            errdefer freeSlice(_.alloc, resp_copy);

            const slot = staged.entries.items.len;
            staged.entries.push(CacheEntry {
                entry_id: entry_id,
                model_id: model_copy,
                raw_query: query_copy,
                normalized_query: norm,
                exact_key: exact_key,
                response_text: resp_copy,
                shingles: shingles,
                prompt_tokens: prompt_tokens,
                completion_tokens: completion_tokens,
                created_at_ms: created_at_ms,
                expires_at_ms: expires_at_ms,
                last_accessed_seq: last_accessed_seq,
                alive: true,
            }) catch return RouterError.OutOfMemory;

            staged.exact_index.put(staged.entries.items[slot].exact_key, slot) catch {
                return RouterError.OutOfMemory;
            };
            staged.active_count += 1;
            e_idx += 1;
        }

        if (r.pos != raw.len) return RouterError.InvalidArchive;

        // Commit staged tenant bucket
        if (existing_idx := _.tenant_index.get(expected_tenant_id)) {
            * = _.tenant_index.remove(_.tenants.items[existing_idx].tenant_id);
            _.tenants.items[existing_idx].deinit(_.alloc);
            _.tenants.items[existing_idx] = staged;
            _.tenant_index.put(_.tenants.items[existing_idx].tenant_id, existing_idx) catch {
                return RouterError.OutOfMemory;
            };
        } else {
            const new_idx = _.tenants.items.len;
            _.tenants.push(staged) catch return RouterError.OutOfMemory;
            _.tenant_index.put(_.tenants.items[new_idx].tenant_id, new_idx) catch {
                if (popped := _.tenants.pop()) {
                    let mut_popped = popped;
                    mut_popped.deinit(_.alloc);
                }
                return RouterError.OutOfMemory;
            };
        }

        return RestoreReport {
            entries_restored: entry_count,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
        };
    }
}

// ============================================================================
// 6. Losslessly Merged Context Engineering Submodules
//    (Atomic Tool-Pair Compactor, ContextWindowAdvisor, Prompt-Cache Breakpoints,
//     Multi-Section Water-Filling Token Budget Allocator)
// ============================================================================

export {
    COMPACTOR_MAX_MESSAGES,
    COMPACTOR_NO_GROUP,
    CompactMessageRole,
    CompactionAction,
    CompactionStatus,
    ToolPairIssueKind,
    CompactMessage,
    CompactionConfig,
    ToolPairIntegrityReport,
    CompactionPlan,
    validateToolPairIntegrity,
    markOrphanToolMessages,
    planContextCompaction,
    ContextStatus,
    ContextReport,
    ContextWindowAdvisor,
} from "./toolPairCompactor.cp";

export {
    PromptBlockKind,
    PromptBlockDesc,
    CachePlanConfig,
    CachePlanResult,
    planPromptCacheBreakpoints,
    computePrefixMatchTokens,
} from "./cacheBreakpoints.cp";

export {
    ContextSectionRequest,
    ContextSectionAlloc,
    ContextBudgetSummary,
    allocateContextBudget,
} from "./sectionBudget.cp";
