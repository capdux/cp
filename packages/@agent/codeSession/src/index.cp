// @agent/codeSession — Pure-CP multi-tenant coding agent session tree, LSP diagnostic cache & model router
// Features:
//   1. Multi-Tenant Tree-Structured Sessions (`SessionStore` / `SessionNode`):
//      Strict `tenant_id` isolation, structured message roles (`System` / `User` / `Assistant` /
//      `ToolCall` / `ToolResult`) with token & cost-micro accounting, arbitrary node branching
//      (`forkSession` / `forkSessionWithId`), branch rollback (`rewindTo`), and token-budgeted
//      linear history extraction (`buildLinearHistory`) preserving System prompts + newest turns.
//   2. Multi-Tenant LSP / Compiler Diagnostic Cache (`DiagnosticCache`):
//      Content-hash keyed (`tenant_id + file_path + content_hash`) structured diagnostics with
//      automatic staleness detection on hash change, atomic per-file batch replacement, and
//      `Error > Warning > Info > Hint` prioritized LLM prompt formatting under `max_chars`.
//   3. Multi-Provider Model Router & Fallback Chain (`ModelRouter`):
//      Unified abstraction across `OpenAI` / `Anthropic` / `DeepSeek` / `Ollama` / `Custom`
//      endpoints with capability-tier, context-window, tool-support, and price-cap filtering,
//      3-strike circuit breaker health tracking, and automatic primary-to-fallback failover.
//   4. Zstd `"CSN1"` Session Hibernation & Cross-Instance Thaw (`hibernateSession` / `thawSession`):
//      Losslessly serializes multi-branch session trees via `cap:pack` (RFC 8878 Zstd) for
//      Capdux hibernation, migration, and resumption in fresh `SessionStore` instances.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const HIBERNATE_MAGIC: []const u8 = "CSN1";
pub const HIBERNATE_VERSION: u8 = 1;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_SNAPSHOT_BYTES: usize = 64 * 1024 * 1024;
pub const DEFAULT_CIRCUIT_BREAKER_THRESHOLD: u32 = 3;
pub const DEFAULT_CIRCUIT_COOLDOWN_MS: i64 = 60_000;

pub err SessionError {
    OutOfMemory,
    EmptyTenantId,
    EmptySessionId,
    EmptyModelId,
    EmptyPath,
    SessionNotFound,
    SessionAlreadyExists,
    NodeNotFound,
    TenantMismatch,
    ModelNotFound,
    ModelAlreadyExists,
    NoEligibleModel,
    CompressionFailed,
    DecompressionFailed,
    InvalidSnapshotBlob,
}

// ============================================================================
// 1. Enums & Shared Data Models
// ============================================================================

pub enum MessageRole: u8 {
    System = 0,
    User = 1,
    Assistant = 2,
    ToolCall = 3,
    ToolResult = 4,

    pub static fn fromU8(v: u8): MessageRole! {
        return switch (v) {
            0 => .System,
            1 => .User,
            2 => .Assistant,
            3 => .ToolCall,
            4 => .ToolResult,
            else => SessionError.InvalidSnapshotBlob,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .System => "system",
            .User => "user",
            .Assistant => "assistant",
            .ToolCall => "tool_call",
            .ToolResult => "tool_result",
        };
    }
}

pub enum DiagnosticSeverity: u8 {
    Error = 0,
    Warning = 1,
    Info = 2,
    Hint = 3,

    pub fn asTag(): []const u8 {
        return switch (_) {
            .Error => "ERROR",
            .Warning => "WARN",
            .Info => "INFO",
            .Hint => "HINT",
        };
    }
}

pub enum ModelProvider: u8 {
    OpenAI = 0,
    Anthropic = 1,
    DeepSeek = 2,
    Ollama = 3,
    Custom = 4,

    pub fn asName(): []const u8 {
        return switch (_) {
            .OpenAI => "openai",
            .Anthropic => "anthropic",
            .DeepSeek => "deepseek",
            .Ollama => "ollama",
            .Custom => "custom",
        };
    }
}

pub enum CapabilityTier: u8 {
    Fast = 0,
    Coding = 1,
    Reasoning = 2,

    pub fn rank(): u8 {
        return @intFromEnum(_);
    }

    pub fn asName(): []const u8 {
        return switch (_) {
            .Fast => "fast",
            .Coding => "coding",
            .Reasoning => "reasoning",
        };
    }
}

// ============================================================================
// 2. Internal Byte / Serialization / Hash Helpers
// ============================================================================

fn dupeOrEmpty(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    return alloc.dupe(u8, src) catch return SessionError.OutOfMemory;
}

fn freeIfNonEmpty(alloc: std.mem.Allocator, slice: []u8) {
    if (slice.len > 0) alloc.free(slice);
}

fn writeU32Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let bytes: [4]u8 = undefined;
    std.mem.writeInt(u32, &bytes, v, .little);
    buf.appendSlice(alloc, &bytes) catch return SessionError.OutOfMemory;
}

fn writeU64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let bytes: [8]u8 = undefined;
    std.mem.writeInt(u64, &bytes, v, .little);
    buf.appendSlice(alloc, &bytes) catch return SessionError.OutOfMemory;
}

fn writeI64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    let bytes: [8]u8 = undefined;
    std.mem.writeInt(i64, &bytes, v, .little);
    buf.appendSlice(alloc, &bytes) catch return SessionError.OutOfMemory;
}

fn writeLenSlice(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, data: []const u8): void! {
    writeU32Le(buf, alloc, data.len as u32)?;
    if (data.len > 0) {
        buf.appendSlice(alloc, data) catch return SessionError.OutOfMemory;
    }
}

fn readU32Le(data: []const u8, pos: *usize): u32! {
    if (pos.* + 4 > data.len) return SessionError.InvalidSnapshotBlob;
    const p = pos.*;
    const v = std.mem.readInt(u32, data[p .. p + 4][0..4], .little);
    pos.* = p + 4;
    return v;
}

fn readU64Le(data: []const u8, pos: *usize): u64! {
    if (pos.* + 8 > data.len) return SessionError.InvalidSnapshotBlob;
    const p = pos.*;
    const v = std.mem.readInt(u64, data[p .. p + 8][0..8], .little);
    pos.* = p + 8;
    return v;
}

fn readI64Le(data: []const u8, pos: *usize): i64! {
    if (pos.* + 8 > data.len) return SessionError.InvalidSnapshotBlob;
    const p = pos.*;
    const v = std.mem.readInt(i64, data[p .. p + 8][0..8], .little);
    pos.* = p + 8;
    return v;
}

fn readLenSlice(data: []const u8, pos: *usize): []const u8! {
    const n = readU32Le(data, pos)? as usize;
    if (pos.* + n > data.len) return SessionError.InvalidSnapshotBlob;
    const p = pos.*;
    pos.* = p + n;
    return data[p .. p + n];
}

/// Deterministic FNV-1a 64-bit hash for file content staleness checks.
pub fn computeContentHash(content: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < content.len) {
        h ^= content[i] as u64;
        h = h *% 1099511628211;
        i += 1;
    }
    return h;
}

fn appendU32Decimal(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, value: u32): void! {
    let tmp: [16]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{value}) catch return SessionError.OutOfMemory;
    out.appendSlice(alloc, s) catch return SessionError.OutOfMemory;
}

// ============================================================================
// 3. Multi-Tenant Tree-Structured Sessions (`SessionStore` / `SessionNode`)
// ============================================================================

pub struct MessageInput {
    role: MessageRole,
    content: []const u8,
    tool_name: []const u8 = "",
    tool_call_id: []const u8 = "",
    model_id: []const u8 = "",
    input_tokens: u32 = 0,
    output_tokens: u32 = 0,
    cost_micros: u64 = 0,
    timestamp_ms: i64 = 0,
}

pub struct SessionNode {
    id: u64,
    parent_id: u64,
    role: MessageRole,
    content: []u8,
    tool_name: []u8,
    tool_call_id: []u8,
    model_id: []u8,
    input_tokens: u32,
    output_tokens: u32,
    cost_micros: u64,
    timestamp_ms: i64,

    pub fn tokenCostForContext(): u32 {
        if (_.role == .Assistant && _.output_tokens > 0) return _.output_tokens;
        if (_.input_tokens > 0) return _.input_tokens;
        if (_.output_tokens > 0) return _.output_tokens;
        if (_.content.len == 0) return 1;
        const est = ((_.content.len + 3) / 4) as u32;
        return if (est == 0) 1 else est;
    }

    pub fn clone(alloc: std.mem.Allocator): SessionNode! {
        const content_copy = dupeOrEmpty(alloc, _.content)?;
        errdefer freeIfNonEmpty(alloc, content_copy);
        const tool_name_copy = dupeOrEmpty(alloc, _.tool_name)?;
        errdefer freeIfNonEmpty(alloc, tool_name_copy);
        const tool_call_id_copy = dupeOrEmpty(alloc, _.tool_call_id)?;
        errdefer freeIfNonEmpty(alloc, tool_call_id_copy);
        const model_id_copy = dupeOrEmpty(alloc, _.model_id)?;
        return SessionNode {
            id: _.id,
            parent_id: _.parent_id,
            role: _.role,
            content: content_copy,
            tool_name: tool_name_copy,
            tool_call_id: tool_call_id_copy,
            model_id: model_id_copy,
            input_tokens: _.input_tokens,
            output_tokens: _.output_tokens,
            cost_micros: _.cost_micros,
            timestamp_ms: _.timestamp_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.content);
        freeIfNonEmpty(alloc, _.tool_name);
        freeIfNonEmpty(alloc, _.tool_call_id);
        freeIfNonEmpty(alloc, _.model_id);
        _.content = &.{};
        _.tool_name = &.{};
        _.tool_call_id = &.{};
        _.model_id = &.{};
    }
}

struct SessionRecord {
    tenant_id: []u8,
    session_id: []u8,
    title: []u8,
    parent_session_id: []u8,
    forked_from_node_id: u64,
    head_node_id: u64,
    next_node_id: u64,
    created_at_ms: i64,
    updated_at_ms: i64,
    nodes: std.ArrayListUnmanaged(SessionNode) = .empty,

    fn findNodeIndex(node_id: u64): usize? {
        if (node_id == 0) return null;
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (_.nodes.items[i].id == node_id) return i;
            i += 1;
        }
        return null;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(alloc);
            i += 1;
        }
        _.nodes.deinit(alloc);
        freeIfNonEmpty(alloc, _.tenant_id);
        freeIfNonEmpty(alloc, _.session_id);
        freeIfNonEmpty(alloc, _.title);
        freeIfNonEmpty(alloc, _.parent_session_id);
        _.tenant_id = &.{};
        _.session_id = &.{};
        _.title = &.{};
        _.parent_session_id = &.{};
    }
}

pub struct SessionStats {
    node_count: usize,
    active_branch_depth: usize,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_cost_micros: u64,
    head_node_id: u64,
    forked_from_node_id: u64,
}

pub struct LinearMessage {
    node_id: u64,
    parent_id: u64,
    role: MessageRole,
    content: []u8,
    tool_name: []u8,
    tool_call_id: []u8,
    model_id: []u8,
    tokens: u32,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.content);
        freeIfNonEmpty(alloc, _.tool_name);
        freeIfNonEmpty(alloc, _.tool_call_id);
        freeIfNonEmpty(alloc, _.model_id);
        _.content = &.{};
        _.tool_name = &.{};
        _.tool_call_id = &.{};
        _.model_id = &.{};
    }
}

pub struct LinearHistory {
    messages: std.ArrayListUnmanaged(LinearMessage) = .empty,
    used_tokens: u32 = 0,
    total_branch_nodes: usize = 0,
    dropped_nodes: usize = 0,
    truncated: bool = false,

    pub fn len(): usize {
        return _.messages.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.messages.items.len) {
            _.messages.items[i].deinit(alloc);
            i += 1;
        }
        _.messages.deinit(alloc);
    }
}

pub struct SessionSnapshot {
    compressed: []u8,
    raw_bytes: usize,
    compressed_bytes: usize,
    node_count: usize,
    head_node_id: u64,

    pub fn compressionRatio(): f64 {
        if (_.compressed_bytes == 0) return 0.0;
        return (_.raw_bytes as f64) / (_.compressed_bytes as f64);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.compressed);
        _.compressed = &.{};
    }
}

pub struct ThawSummary {
    tenant_id: []u8,
    session_id: []u8,
    node_count: usize,
    head_node_id: u64,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_cost_micros: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.tenant_id);
        freeIfNonEmpty(alloc, _.session_id);
        _.tenant_id = &.{};
        _.session_id = &.{};
    }
}

pub struct SessionStore {
    alloc: std.mem.Allocator,
    zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    next_fork_seq: u64 = 1,
    sessions: std.ArrayListUnmanaged(SessionRecord) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SessionStore {
        return SessionStore {
            alloc: alloc,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            next_fork_seq: 1,
            sessions: .empty,
            active: true,
        };
    }

    pub static fn initWithZstdLevel(alloc: std.mem.Allocator, zstd_level: i32): SessionStore {
        return SessionStore {
            alloc: alloc,
            zstd_level: zstd_level,
            next_fork_seq: 1,
            sessions: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.sessions.items.len) {
                _.sessions.items[i].deinit(_.alloc);
                i += 1;
            }
            _.sessions.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    fn findSessionIndex(tenant_id: []const u8, session_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            const s = &_.sessions.items[i];
            if (std.mem.eql(u8, s.tenant_id, tenant_id) && std.mem.eql(u8, s.session_id, session_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Creates a new isolated session for a tenant.
    pub fn createSession(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        title: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return SessionError.EmptyTenantId;
        if (session_id.len == 0) return SessionError.EmptySessionId;
        if (_.findSessionIndex(tenant_id, session_id) != null) {
            return SessionError.SessionAlreadyExists;
        }

        const owned_tid = dupeOrEmpty(_.alloc, tenant_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_tid);
        const owned_sid = dupeOrEmpty(_.alloc, session_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_sid);
        const owned_title = dupeOrEmpty(_.alloc, title)?;
        errdefer freeIfNonEmpty(_.alloc, owned_title);

        let rec = SessionRecord {
            tenant_id: owned_tid,
            session_id: owned_sid,
            title: owned_title,
            parent_session_id: &.{},
            forked_from_node_id: 0,
            head_node_id: 0,
            next_node_id: 1,
            created_at_ms: now_ms,
            updated_at_ms: now_ms,
            nodes: .empty,
        };
        _.sessions.append(_.alloc, rec) catch {
            rec.deinit(_.alloc);
            return SessionError.OutOfMemory;
        };
    }

    /// Appends a message to the current head of the session and advances `head_node_id`.
    pub fn appendMessage(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        input: MessageInput,
    ): u64! {
        if (tenant_id.len == 0) return SessionError.EmptyTenantId;
        if (session_id.len == 0) return SessionError.EmptySessionId;
        const idx = _.findSessionIndex(tenant_id, session_id) orelse return SessionError.SessionNotFound;
        let rec = &_.sessions.items[idx];
        return _.appendNodeInternal(rec, rec.head_node_id, input);
    }

    /// Appends a message as a child of a specific historical node inside the same session,
    /// creating an in-session branch and moving `head_node_id` to the new node.
    pub fn appendMessageAt(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        parent_node_id: u64,
        input: MessageInput,
    ): u64! {
        if (tenant_id.len == 0) return SessionError.EmptyTenantId;
        if (session_id.len == 0) return SessionError.EmptySessionId;
        const idx = _.findSessionIndex(tenant_id, session_id) orelse return SessionError.SessionNotFound;
        let rec = &_.sessions.items[idx];
        if (parent_node_id != 0 && rec.findNodeIndex(parent_node_id) == null) {
            return SessionError.NodeNotFound;
        }
        return _.appendNodeInternal(rec, parent_node_id, input);
    }

    fn appendNodeInternal(*_, rec: *SessionRecord, parent_id: u64, input: MessageInput): u64! {
        const node_id = rec.next_node_id;
        const owned_content = dupeOrEmpty(_.alloc, input.content)?;
        errdefer freeIfNonEmpty(_.alloc, owned_content);
        const owned_tool_name = dupeOrEmpty(_.alloc, input.tool_name)?;
        errdefer freeIfNonEmpty(_.alloc, owned_tool_name);
        const owned_tool_call_id = dupeOrEmpty(_.alloc, input.tool_call_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_tool_call_id);
        const owned_model_id = dupeOrEmpty(_.alloc, input.model_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_model_id);

        let node = SessionNode {
            id: node_id,
            parent_id: parent_id,
            role: input.role,
            content: owned_content,
            tool_name: owned_tool_name,
            tool_call_id: owned_tool_call_id,
            model_id: owned_model_id,
            input_tokens: input.input_tokens,
            output_tokens: input.output_tokens,
            cost_micros: input.cost_micros,
            timestamp_ms: input.timestamp_ms,
        };
        rec.nodes.append(_.alloc, node) catch {
            node.deinit(_.alloc);
            return SessionError.OutOfMemory;
        };
        rec.head_node_id = node_id;
        rec.next_node_id = node_id + 1;
        if (input.timestamp_ms > rec.updated_at_ms) {
            rec.updated_at_ms = input.timestamp_ms;
        }
        return node_id;
    }

    /// Rewinds the active branch head of a session to an earlier node (or 0 for empty root)
    /// without destroying existing tree nodes.
    pub fn rewindTo(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        node_id: u64,
    ): void! {
        if (tenant_id.len == 0) return SessionError.EmptyTenantId;
        if (session_id.len == 0) return SessionError.EmptySessionId;
        const idx = _.findSessionIndex(tenant_id, session_id) orelse return SessionError.SessionNotFound;
        let rec = &_.sessions.items[idx];
        if (node_id != 0 && rec.findNodeIndex(node_id) == null) {
            return SessionError.NodeNotFound;
        }
        rec.head_node_id = node_id;
    }

    /// Forks a session from an arbitrary historical node into a newly auto-named child session.
    /// The ancestor chain from root..`from_node_id` is deep-cloned so subsequent writes never interfere.
    /// Caller owns the returned `new_session_id` slice allocated from `alloc`.
    pub fn forkSession(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id: []const u8,
        from_node_id: u64,
        new_title: []const u8,
    ): []u8! {
        const seq = _.next_fork_seq;
        _.next_fork_seq += 1;

        let id_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer id_buf.deinit(alloc);
        id_buf.appendSlice(alloc, session_id) catch return SessionError.OutOfMemory;
        id_buf.appendSlice(alloc, "#fork-") catch return SessionError.OutOfMemory;
        let num_tmp: [24]u8 = undefined;
        const num_s = std.fmt.bufPrint(&num_tmp, "{d}", .{seq}) catch return SessionError.OutOfMemory;
        id_buf.appendSlice(alloc, num_s) catch return SessionError.OutOfMemory;

        const generated_id = id_buf.toOwnedSlice(alloc) catch return SessionError.OutOfMemory;
        errdefer alloc.free(generated_id);

        _.forkSessionWithId(tenant_id, session_id, from_node_id, generated_id, new_title, 0)?;
        return generated_id;
    }

    /// Forks a session from an arbitrary historical node into an explicitly named child session.
    pub fn forkSessionWithId(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        from_node_id: u64,
        new_session_id: []const u8,
        new_title: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return SessionError.EmptyTenantId;
        if (session_id.len == 0 || new_session_id.len == 0) return SessionError.EmptySessionId;
        if (_.findSessionIndex(tenant_id, new_session_id) != null) {
            return SessionError.SessionAlreadyExists;
        }

        const src_idx = _.findSessionIndex(tenant_id, session_id) orelse return SessionError.SessionNotFound;
        const src = &_.sessions.items[src_idx];

        // Collect ancestor chain indices from `from_node_id` back to root
        let chain_indices: std.ArrayListUnmanaged(usize) = .empty;
        defer chain_indices.deinit(_.alloc);

        let cursor = from_node_id;
        let guard: usize = 0;
        let max_id: u64 = 0;
        while (cursor != 0) {
            if (guard > src.nodes.items.len) return SessionError.InvalidSnapshotBlob;
            const nidx = src.findNodeIndex(cursor) orelse return SessionError.NodeNotFound;
            chain_indices.append(_.alloc, nidx) catch return SessionError.OutOfMemory;
            const n = &src.nodes.items[nidx];
            if (n.id > max_id) max_id = n.id;
            cursor = n.parent_id;
            guard += 1;
        }

        const owned_tid = dupeOrEmpty(_.alloc, tenant_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_tid);
        const owned_sid = dupeOrEmpty(_.alloc, new_session_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_sid);
        const owned_title = dupeOrEmpty(_.alloc, new_title)?;
        errdefer freeIfNonEmpty(_.alloc, owned_title);
        const owned_parent_sid = dupeOrEmpty(_.alloc, session_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_parent_sid);

        const ts = if (now_ms > 0) now_ms else src.updated_at_ms;
        let forked = SessionRecord {
            tenant_id: owned_tid,
            session_id: owned_sid,
            title: owned_title,
            parent_session_id: owned_parent_sid,
            forked_from_node_id: from_node_id,
            head_node_id: from_node_id,
            next_node_id: max_id + 1,
            created_at_ms: ts,
            updated_at_ms: ts,
            nodes: .empty,
        };
        errdefer forked.deinit(_.alloc);

        // Deep-clone in root -> leaf chronological order
        let ci = chain_indices.items.len;
        while (ci > 0) {
            ci -= 1;
            const cloned = src.nodes.items[chain_indices.items[ci]].clone(_.alloc)?;
            forked.nodes.append(_.alloc, cloned) catch {
                let mut_cloned = cloned;
                mut_cloned.deinit(_.alloc);
                return SessionError.OutOfMemory;
            };
        }

        _.sessions.append(_.alloc, forked) catch return SessionError.OutOfMemory;
    }

    /// Extracts the linear message history along the active branch (`root -> head_node_id`).
    /// When `max_tokens > 0`, preserves leading `System` prompts first and then greedily retains
    /// the most recent turns that fit within the token budget.
    pub fn buildLinearHistory(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id: []const u8,
        max_tokens: u32,
    ): LinearHistory! {
        if (tenant_id.len == 0) return SessionError.EmptyTenantId;
        if (session_id.len == 0) return SessionError.EmptySessionId;
        const idx = _.findSessionIndex(tenant_id, session_id) orelse return SessionError.SessionNotFound;
        const rec = &_.sessions.items[idx];

        let rev_chain: std.ArrayListUnmanaged(usize) = .empty;
        defer rev_chain.deinit(alloc);

        let cursor = rec.head_node_id;
        let guard: usize = 0;
        while (cursor != 0) {
            if (guard > rec.nodes.items.len) return SessionError.InvalidSnapshotBlob;
            const nidx = rec.findNodeIndex(cursor) orelse return SessionError.NodeNotFound;
            rev_chain.append(alloc, nidx) catch return SessionError.OutOfMemory;
            cursor = rec.nodes.items[nidx].parent_id;
            guard += 1;
        }

        // Chronological order (root -> head)
        const total = rev_chain.items.len;
        let ordered: std.ArrayListUnmanaged(usize) = .empty;
        defer ordered.deinit(alloc);
        let ri = total;
        while (ri > 0) {
            ri -= 1;
            ordered.append(alloc, rev_chain.items[ri]) catch return SessionError.OutOfMemory;
        }

        let selected_flags = alloc.alloc(bool, total) catch return SessionError.OutOfMemory;
        defer alloc.free(selected_flags);
        let fi: usize = 0;
        while (fi < total) {
            selected_flags[fi] = false;
            fi += 1;
        }

        let used_tokens: u32 = 0;
        if (max_tokens == 0) {
            let i: usize = 0;
            while (i < total) {
                selected_flags[i] = true;
                used_tokens += rec.nodes.items[ordered.items[i]].tokenCostForContext();
                i += 1;
            }
        } else {
            // Pass 1: preserve leading System prompt nodes first
            let i: usize = 0;
            while (i < total) {
                const n = &rec.nodes.items[ordered.items[i]];
                if (n.role != .System) break;
                const cost = n.tokenCostForContext();
                if (used_tokens + cost <= max_tokens) {
                    selected_flags[i] = true;
                    used_tokens += cost;
                }
                i += 1;
            }
            // Pass 2: greedily include newest turns from head backwards
            let j = total;
            while (j > 0) {
                j -= 1;
                if (selected_flags[j]) continue;
                const n = &rec.nodes.items[ordered.items[j]];
                const cost = n.tokenCostForContext();
                if (used_tokens + cost <= max_tokens) {
                    selected_flags[j] = true;
                    used_tokens += cost;
                } else {
                    break;
                }
            }
        }

        let result = LinearHistory {
            messages: .empty,
            used_tokens: used_tokens,
            total_branch_nodes: total,
            dropped_nodes: 0,
            truncated: false,
        };
        errdefer result.deinit(alloc);

        let k: usize = 0;
        while (k < total) {
            if (!selected_flags[k]) {
                result.dropped_nodes += 1;
                k += 1;
                continue;
            }
            const n = &rec.nodes.items[ordered.items[k]];
            const content_copy = dupeOrEmpty(alloc, n.content)?;
            errdefer freeIfNonEmpty(alloc, content_copy);
            const tool_name_copy = dupeOrEmpty(alloc, n.tool_name)?;
            errdefer freeIfNonEmpty(alloc, tool_name_copy);
            const tool_call_id_copy = dupeOrEmpty(alloc, n.tool_call_id)?;
            errdefer freeIfNonEmpty(alloc, tool_call_id_copy);
            const model_id_copy = dupeOrEmpty(alloc, n.model_id)?;
            errdefer freeIfNonEmpty(alloc, model_id_copy);

            let msg = LinearMessage {
                node_id: n.id,
                parent_id: n.parent_id,
                role: n.role,
                content: content_copy,
                tool_name: tool_name_copy,
                tool_call_id: tool_call_id_copy,
                model_id: model_id_copy,
                tokens: n.tokenCostForContext(),
            };
            result.messages.append(alloc, msg) catch {
                msg.deinit(alloc);
                return SessionError.OutOfMemory;
            };
            k += 1;
        }
        result.truncated = result.dropped_nodes > 0;
        return result;
    }

    pub fn getSessionStats(tenant_id: []const u8, session_id: []const u8): SessionStats! {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse return SessionError.SessionNotFound;
        const rec = &_.sessions.items[idx];
        let total_in: u64 = 0;
        let total_out: u64 = 0;
        let total_cost: u64 = 0;
        let i: usize = 0;
        while (i < rec.nodes.items.len) {
            const n = &rec.nodes.items[i];
            total_in += n.input_tokens as u64;
            total_out += n.output_tokens as u64;
            total_cost += n.cost_micros;
            i += 1;
        }
        let depth: usize = 0;
        let cursor = rec.head_node_id;
        while (cursor != 0 && depth <= rec.nodes.items.len) {
            const nidx = rec.findNodeIndex(cursor) orelse break;
            depth += 1;
            cursor = rec.nodes.items[nidx].parent_id;
        }
        return SessionStats {
            node_count: rec.nodes.items.len,
            active_branch_depth: depth,
            total_input_tokens: total_in,
            total_output_tokens: total_out,
            total_cost_micros: total_cost,
            head_node_id: rec.head_node_id,
            forked_from_node_id: rec.forked_from_node_id,
        };
    }

    pub fn getNode(*_, tenant_id: []const u8, session_id: []const u8, node_id: u64): (*const SessionNode)! {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse return SessionError.SessionNotFound;
        const rec = &_.sessions.items[idx];
        const nidx = rec.findNodeIndex(node_id) orelse return SessionError.NodeNotFound;
        return &rec.nodes.items[nidx];
    }

    pub fn countTenantSessions(tenant_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            if (std.mem.eql(u8, _.sessions.items[i].tenant_id, tenant_id)) count += 1;
            i += 1;
        }
        return count;
    }

    pub fn deleteSession(*_, tenant_id: []const u8, session_id: []const u8): bool {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse return false;
        let removed = _.sessions.orderedRemove(idx);
        removed.deinit(_.alloc);
        return true;
    }

    /// Serializes a multi-node, multi-branch session tree into a `"CSN1"` binary archive
    /// compressed via `cap:pack` (RFC 8878 Zstd).
    pub fn hibernateSession(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id: []const u8,
    ): SessionSnapshot! {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse return SessionError.SessionNotFound;
        const rec = &_.sessions.items[idx];

        let raw: std.ArrayListUnmanaged(u8) = .empty;
        defer raw.deinit(alloc);

        // Header: magic (4) + version (1)
        raw.appendSlice(alloc, HIBERNATE_MAGIC) catch return SessionError.OutOfMemory;
        raw.append(alloc, HIBERNATE_VERSION) catch return SessionError.OutOfMemory;

        writeLenSlice(&raw, alloc, rec.tenant_id)?;
        writeLenSlice(&raw, alloc, rec.session_id)?;
        writeLenSlice(&raw, alloc, rec.title)?;
        writeLenSlice(&raw, alloc, rec.parent_session_id)?;
        writeU64Le(&raw, alloc, rec.forked_from_node_id)?;
        writeU64Le(&raw, alloc, rec.head_node_id)?;
        writeU64Le(&raw, alloc, rec.next_node_id)?;
        writeI64Le(&raw, alloc, rec.created_at_ms)?;
        writeI64Le(&raw, alloc, rec.updated_at_ms)?;
        writeU32Le(&raw, alloc, rec.nodes.items.len as u32)?;

        let i: usize = 0;
        while (i < rec.nodes.items.len) {
            const n = &rec.nodes.items[i];
            writeU64Le(&raw, alloc, n.id)?;
            writeU64Le(&raw, alloc, n.parent_id)?;
            raw.append(alloc, @intFromEnum(n.role)) catch return SessionError.OutOfMemory;
            writeU32Le(&raw, alloc, n.input_tokens)?;
            writeU32Le(&raw, alloc, n.output_tokens)?;
            writeU64Le(&raw, alloc, n.cost_micros)?;
            writeI64Le(&raw, alloc, n.timestamp_ms)?;
            writeLenSlice(&raw, alloc, n.content)?;
            writeLenSlice(&raw, alloc, n.tool_name)?;
            writeLenSlice(&raw, alloc, n.tool_call_id)?;
            writeLenSlice(&raw, alloc, n.model_id)?;
            i += 1;
        }

        const raw_bytes = raw.items.len;
        const compressed = zstdCompressWithLevel(alloc, raw.items, _.zstd_level, true) catch {
            return SessionError.CompressionFailed;
        };

        return SessionSnapshot {
            compressed: compressed,
            raw_bytes: raw_bytes,
            compressed_bytes: compressed.len,
            node_count: rec.nodes.items.len,
            head_node_id: rec.head_node_id,
        };
    }

    /// Decompresses a `"CSN1"` Zstd snapshot and restores (or atomically replaces) the session
    /// into this `SessionStore` instance, ready for continued appends and forks.
    pub fn thawSession(*_, alloc: std.mem.Allocator, compressed: []const u8): ThawSummary! {
        const raw = zstdDecompress(_.alloc, compressed, DEFAULT_MAX_SNAPSHOT_BYTES) catch {
            return SessionError.DecompressionFailed;
        };
        defer _.alloc.free(raw);

        if (raw.len < 65 || !std.mem.eql(u8, raw[0..4], HIBERNATE_MAGIC)) {
            return SessionError.InvalidSnapshotBlob;
        }
        if (raw[4] != HIBERNATE_VERSION) {
            return SessionError.InvalidSnapshotBlob;
        }

        let pos: usize = 5;
        const tid_slice = readLenSlice(raw, &pos)?;
        const sid_slice = readLenSlice(raw, &pos)?;
        const title_slice = readLenSlice(raw, &pos)?;
        const parent_sid_slice = readLenSlice(raw, &pos)?;
        if (tid_slice.len == 0 || sid_slice.len == 0) {
            return SessionError.InvalidSnapshotBlob;
        }

        const forked_from = readU64Le(raw, &pos)?;
        const head_node_id = readU64Le(raw, &pos)?;
        const next_node_id = readU64Le(raw, &pos)?;
        const created_at_ms = readI64Le(raw, &pos)?;
        const updated_at_ms = readI64Le(raw, &pos)?;
        const node_count = readU32Le(raw, &pos)? as usize;

        const owned_tid = dupeOrEmpty(_.alloc, tid_slice)?;
        errdefer freeIfNonEmpty(_.alloc, owned_tid);
        const owned_sid = dupeOrEmpty(_.alloc, sid_slice)?;
        errdefer freeIfNonEmpty(_.alloc, owned_sid);
        const owned_title = dupeOrEmpty(_.alloc, title_slice)?;
        errdefer freeIfNonEmpty(_.alloc, owned_title);
        const owned_parent_sid = dupeOrEmpty(_.alloc, parent_sid_slice)?;
        errdefer freeIfNonEmpty(_.alloc, owned_parent_sid);

        let restored = SessionRecord {
            tenant_id: owned_tid,
            session_id: owned_sid,
            title: owned_title,
            parent_session_id: owned_parent_sid,
            forked_from_node_id: forked_from,
            head_node_id: head_node_id,
            next_node_id: next_node_id,
            created_at_ms: created_at_ms,
            updated_at_ms: updated_at_ms,
            nodes: .empty,
        };
        errdefer restored.deinit(_.alloc);

        let total_in: u64 = 0;
        let total_out: u64 = 0;
        let total_cost: u64 = 0;

        let i: usize = 0;
        while (i < node_count) {
            const id = readU64Le(raw, &pos)?;
            const parent_id = readU64Le(raw, &pos)?;
            if (pos >= raw.len) return SessionError.InvalidSnapshotBlob;
            const role = MessageRole.fromU8(raw[pos])?;
            pos += 1;
            const input_tokens = readU32Le(raw, &pos)?;
            const output_tokens = readU32Le(raw, &pos)?;
            const cost_micros = readU64Le(raw, &pos)?;
            const timestamp_ms = readI64Le(raw, &pos)?;
            const content_s = readLenSlice(raw, &pos)?;
            const tool_name_s = readLenSlice(raw, &pos)?;
            const tool_call_id_s = readLenSlice(raw, &pos)?;
            const model_id_s = readLenSlice(raw, &pos)?;

            const owned_content = dupeOrEmpty(_.alloc, content_s)?;
            errdefer freeIfNonEmpty(_.alloc, owned_content);
            const owned_tool_name = dupeOrEmpty(_.alloc, tool_name_s)?;
            errdefer freeIfNonEmpty(_.alloc, owned_tool_name);
            const owned_tool_call_id = dupeOrEmpty(_.alloc, tool_call_id_s)?;
            errdefer freeIfNonEmpty(_.alloc, owned_tool_call_id);
            const owned_model_id = dupeOrEmpty(_.alloc, model_id_s)?;
            errdefer freeIfNonEmpty(_.alloc, owned_model_id);

            let node = SessionNode {
                id: id,
                parent_id: parent_id,
                role: role,
                content: owned_content,
                tool_name: owned_tool_name,
                tool_call_id: owned_tool_call_id,
                model_id: owned_model_id,
                input_tokens: input_tokens,
                output_tokens: output_tokens,
                cost_micros: cost_micros,
                timestamp_ms: timestamp_ms,
            };
            restored.nodes.append(_.alloc, node) catch {
                node.deinit(_.alloc);
                return SessionError.OutOfMemory;
            };

            total_in += input_tokens as u64;
            total_out += output_tokens as u64;
            total_cost += cost_micros;
            i += 1;
        }

        if (pos != raw.len) return SessionError.InvalidSnapshotBlob;

        const sum_tid = dupeOrEmpty(alloc, tid_slice)?;
        errdefer freeIfNonEmpty(alloc, sum_tid);
        const sum_sid = dupeOrEmpty(alloc, sid_slice)?;
        errdefer freeIfNonEmpty(alloc, sum_sid);

        if (existing_idx := _.findSessionIndex(tid_slice, sid_slice)) {
            _.sessions.items[existing_idx].deinit(_.alloc);
            _.sessions.items[existing_idx] = restored;
        } else {
            _.sessions.append(_.alloc, restored) catch return SessionError.OutOfMemory;
        }

        return ThawSummary {
            tenant_id: sum_tid,
            session_id: sum_sid,
            node_count: node_count,
            head_node_id: head_node_id,
            total_input_tokens: total_in,
            total_output_tokens: total_out,
            total_cost_micros: total_cost,
        };
    }
}

// ============================================================================
// 4. Multi-Tenant LSP / Compiler Diagnostic Cache (`DiagnosticCache`)
// ============================================================================

pub struct DiagnosticInput {
    severity: DiagnosticSeverity,
    line: u32,
    col: u32,
    code: []const u8 = "",
    message: []const u8,
    suggestion: []const u8 = "",
}

pub struct DiagnosticItem {
    severity: DiagnosticSeverity,
    line: u32,
    col: u32,
    code: []u8,
    message: []u8,
    suggestion: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.code);
        freeIfNonEmpty(alloc, _.message);
        freeIfNonEmpty(alloc, _.suggestion);
        _.code = &.{};
        _.message = &.{};
        _.suggestion = &.{};
    }
}

struct FileDiagnosticEntry {
    tenant_id: []u8,
    file_path: []u8,
    content_hash: u64,
    updated_at_ms: i64,
    items: std.ArrayListUnmanaged(DiagnosticItem) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(alloc);
            i += 1;
        }
        _.items.deinit(alloc);
        freeIfNonEmpty(alloc, _.tenant_id);
        freeIfNonEmpty(alloc, _.file_path);
        _.tenant_id = &.{};
        _.file_path = &.{};
    }
}

pub struct DiagnosticSummary {
    text: []u8,
    included_count: usize,
    total_count: usize,
    error_count: usize,
    warning_count: usize,
    info_count: usize,
    hint_count: usize,
    truncated: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.text);
        _.text = &.{};
    }
}

struct DiagRef {
    entry_idx: usize,
    item_idx: usize,
}

pub struct DiagnosticCache {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(FileDiagnosticEntry) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): DiagnosticCache {
        return DiagnosticCache {
            alloc: alloc,
            entries: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.entries.items.len) {
                _.entries.items[i].deinit(_.alloc);
                i += 1;
            }
            _.entries.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    fn findEntryIndex(tenant_id: []const u8, file_path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = &_.entries.items[i];
            if (std.mem.eql(u8, e.tenant_id, tenant_id) && std.mem.eql(u8, e.file_path, file_path)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Atomically replaces all cached diagnostics for `(tenant_id, file_path)` tagged with `content_hash`.
    pub fn replaceFileDiagnostics(
        *_,
        tenant_id: []const u8,
        file_path: []const u8,
        content_hash: u64,
        items: []const DiagnosticInput,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return SessionError.EmptyTenantId;
        if (file_path.len == 0) return SessionError.EmptyPath;

        const owned_tid = dupeOrEmpty(_.alloc, tenant_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_tid);
        const owned_path = dupeOrEmpty(_.alloc, file_path)?;
        errdefer freeIfNonEmpty(_.alloc, owned_path);

        let entry = FileDiagnosticEntry {
            tenant_id: owned_tid,
            file_path: owned_path,
            content_hash: content_hash,
            updated_at_ms: now_ms,
            items: .empty,
        };
        errdefer entry.deinit(_.alloc);

        let i: usize = 0;
        while (i < items.len) {
            const inp = &items[i];
            const owned_code = dupeOrEmpty(_.alloc, inp.code)?;
            errdefer freeIfNonEmpty(_.alloc, owned_code);
            const owned_msg = dupeOrEmpty(_.alloc, inp.message)?;
            errdefer freeIfNonEmpty(_.alloc, owned_msg);
            const owned_sug = dupeOrEmpty(_.alloc, inp.suggestion)?;
            errdefer freeIfNonEmpty(_.alloc, owned_sug);

            let item = DiagnosticItem {
                severity: inp.severity,
                line: inp.line,
                col: inp.col,
                code: owned_code,
                message: owned_msg,
                suggestion: owned_sug,
            };
            entry.items.append(_.alloc, item) catch {
                item.deinit(_.alloc);
                return SessionError.OutOfMemory;
            };
            i += 1;
        }

        if (idx := _.findEntryIndex(tenant_id, file_path)) {
            _.entries.items[idx].deinit(_.alloc);
            _.entries.items[idx] = entry;
        } else {
            _.entries.append(_.alloc, entry) catch return SessionError.OutOfMemory;
        }
    }

    /// Returns true if cached diagnostics exist for `(tenant_id, file_path)` and match `current_content_hash`.
    pub fn isCacheFresh(tenant_id: []const u8, file_path: []const u8, current_content_hash: u64): bool {
        const idx = _.findEntryIndex(tenant_id, file_path) orelse return false;
        return _.entries.items[idx].content_hash == current_content_hash;
    }

    /// Evicts the cached entry if `current_content_hash` differs from the stored hash.
    /// Returns true if a stale entry was evicted.
    pub fn invalidateIfStale(*_, tenant_id: []const u8, file_path: []const u8, current_content_hash: u64): bool {
        const idx = _.findEntryIndex(tenant_id, file_path) orelse return false;
        if (_.entries.items[idx].content_hash == current_content_hash) return false;
        let removed = _.entries.orderedRemove(idx);
        removed.deinit(_.alloc);
        return true;
    }

    /// Returns cached diagnostics only if `expected_content_hash` matches; returns `null` if missing or stale.
    pub fn getFileDiagnostics(
        tenant_id: []const u8,
        file_path: []const u8,
        expected_content_hash: u64,
    ): ([]const DiagnosticItem)? {
        const idx = _.findEntryIndex(tenant_id, file_path) orelse return null;
        const entry = &_.entries.items[idx];
        if (entry.content_hash != expected_content_hash) return null;
        return entry.items.items;
    }

    /// Clears all cached diagnostics for a tenant and returns the number of files evicted.
    pub fn clearTenant(*_, tenant_id: []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].tenant_id, tenant_id)) {
                let entry = _.entries.orderedRemove(i);
                entry.deinit(_.alloc);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    fn diagLessThan(a: DiagRef, b: DiagRef): bool {
        const ea = &_.entries.items[a.entry_idx];
        const eb = &_.entries.items[b.entry_idx];
        const ia = &ea.items.items[a.item_idx];
        const ib = &eb.items.items[b.item_idx];
        const sa = @intFromEnum(ia.severity);
        const sb = @intFromEnum(ib.severity);
        if (sa != sb) return sa < sb;
        const path_ord = std.mem.order(u8, ea.file_path, eb.file_path);
        if (path_ord != .eq) return path_ord == .lt;
        if (ia.line != ib.line) return ia.line < ib.line;
        return ia.col < ib.col;
    }

    /// Formats all cached diagnostics for a tenant ordered by `Error > Warning > Info > Hint`
    /// (then file path, line, col), strictly bounded by `max_chars`.
    pub fn formatDiagnosticsForPrompt(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        max_chars: usize,
    ): DiagnosticSummary! {
        if (tenant_id.len == 0) return SessionError.EmptyTenantId;

        let refs: std.ArrayListUnmanaged(DiagRef) = .empty;
        defer refs.deinit(alloc);

        let err_cnt: usize = 0;
        let warn_cnt: usize = 0;
        let info_cnt: usize = 0;
        let hint_cnt: usize = 0;

        let ei: usize = 0;
        while (ei < _.entries.items.len) {
            const entry = &_.entries.items[ei];
            if (std.mem.eql(u8, entry.tenant_id, tenant_id)) {
                let ii: usize = 0;
                while (ii < entry.items.items.len) {
                    refs.append(alloc, DiagRef { entry_idx: ei, item_idx: ii }) catch return SessionError.OutOfMemory;
                    switch (entry.items.items[ii].severity) {
                        .Error => { err_cnt += 1; },
                        .Warning => { warn_cnt += 1; },
                        .Info => { info_cnt += 1; },
                        .Hint => { hint_cnt += 1; },
                    }
                    ii += 1;
                }
            }
            ei += 1;
        }

        // Insertion sort by severity (Error > Warning > Info > Hint), file_path, line, col
        let si: usize = 1;
        while (si < refs.items.len) {
            const key = refs.items[si];
            let sj = si;
            while (sj > 0 && _.diagLessThan(key, refs.items[sj - 1])) {
                refs.items[sj] = refs.items[sj - 1];
                sj -= 1;
            }
            refs.items[sj] = key;
            si += 1;
        }

        let out: std.ArrayListUnmanaged(u8) = .empty;
        defer out.deinit(alloc);
        let line_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer line_buf.deinit(alloc);

        let included: usize = 0;
        let truncated = false;

        let ri: usize = 0;
        while (ri < refs.items.len) {
            const r = refs.items[ri];
            const entry = &_.entries.items[r.entry_idx];
            const item = &entry.items.items[r.item_idx];

            line_buf.clearRetainingCapacity();
            line_buf.appendSlice(alloc, "[") catch return SessionError.OutOfMemory;
            line_buf.appendSlice(alloc, item.severity.asTag()) catch return SessionError.OutOfMemory;
            line_buf.appendSlice(alloc, "] ") catch return SessionError.OutOfMemory;
            line_buf.appendSlice(alloc, entry.file_path) catch return SessionError.OutOfMemory;
            line_buf.append(alloc, ':') catch return SessionError.OutOfMemory;
            appendU32Decimal(&line_buf, alloc, item.line)?;
            line_buf.append(alloc, ':') catch return SessionError.OutOfMemory;
            appendU32Decimal(&line_buf, alloc, item.col)?;
            if (item.code.len > 0) {
                line_buf.appendSlice(alloc, " (") catch return SessionError.OutOfMemory;
                line_buf.appendSlice(alloc, item.code) catch return SessionError.OutOfMemory;
                line_buf.append(alloc, ')') catch return SessionError.OutOfMemory;
            }
            line_buf.appendSlice(alloc, ": ") catch return SessionError.OutOfMemory;
            line_buf.appendSlice(alloc, item.message) catch return SessionError.OutOfMemory;
            if (item.suggestion.len > 0) {
                line_buf.appendSlice(alloc, " | fix: ") catch return SessionError.OutOfMemory;
                line_buf.appendSlice(alloc, item.suggestion) catch return SessionError.OutOfMemory;
            }
            line_buf.append(alloc, '\n') catch return SessionError.OutOfMemory;

            if (max_chars > 0 && out.items.len + line_buf.items.len > max_chars) {
                truncated = true;
                break;
            }
            out.appendSlice(alloc, line_buf.items) catch return SessionError.OutOfMemory;
            included += 1;
            ri += 1;
        }

        const text = out.toOwnedSlice(alloc) catch return SessionError.OutOfMemory;
        return DiagnosticSummary {
            text: text,
            included_count: included,
            total_count: refs.items.len,
            error_count: err_cnt,
            warning_count: warn_cnt,
            info_count: info_cnt,
            hint_count: hint_cnt,
            truncated: truncated,
        };
    }
}

// ============================================================================
// 5. Multi-Provider Model Router & 3-Strike Circuit Breaker (`ModelRouter`)
// ============================================================================

pub struct ModelSpec {
    model_id: []const u8,
    provider: ModelProvider,
    endpoint: []const u8 = "",
    context_window: u32,
    input_price_per_m: u32,
    output_price_per_m: u32,
    supports_tools: bool = true,
    capability_tier: CapabilityTier = .Coding,
    priority: u16 = 100,
    fallback_model_id: []const u8 = "",
}

struct RegisteredModel {
    model_id: []u8,
    provider: ModelProvider,
    endpoint: []u8,
    context_window: u32,
    input_price_per_m: u32,
    output_price_per_m: u32,
    supports_tools: bool,
    capability_tier: CapabilityTier,
    priority: u16,
    fallback_model_id: []u8,
    consecutive_failures: u32 = 0,
    total_successes: u64 = 0,
    total_failures: u64 = 0,
    circuit_open: bool = false,
    opened_at_ms: i64 = 0,
    last_latency_ms: u32 = 0,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.model_id);
        freeIfNonEmpty(alloc, _.endpoint);
        freeIfNonEmpty(alloc, _.fallback_model_id);
        _.model_id = &.{};
        _.endpoint = &.{};
        _.fallback_model_id = &.{};
    }
}

pub struct RouteRequest {
    min_context_window: u32 = 0,
    require_tools: bool = false,
    min_tier: CapabilityTier = .Fast,
    max_input_price_per_m: u32 = 0,
    max_output_price_per_m: u32 = 0,
    preferred_model_id: []const u8 = "",
    preferred_provider: ModelProvider? = null,
    now_ms: i64 = 0,
}

pub struct RouteDecision {
    model_id: []u8,
    provider: ModelProvider,
    capability_tier: CapabilityTier,
    context_window: u32,
    input_price_per_m: u32,
    output_price_per_m: u32,
    used_fallback: bool,
    skipped_unhealthy: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.model_id);
        _.model_id = &.{};
    }
}

pub struct ModelHealthSnapshot {
    consecutive_failures: u32,
    total_successes: u64,
    total_failures: u64,
    circuit_open: bool,
    opened_at_ms: i64,
    last_latency_ms: u32,
}

pub struct ModelRouter {
    alloc: std.mem.Allocator,
    failure_threshold: u32 = DEFAULT_CIRCUIT_BREAKER_THRESHOLD,
    cooldown_ms: i64 = DEFAULT_CIRCUIT_COOLDOWN_MS,
    models: std.ArrayListUnmanaged(RegisteredModel) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): ModelRouter {
        return ModelRouter {
            alloc: alloc,
            failure_threshold: DEFAULT_CIRCUIT_BREAKER_THRESHOLD,
            cooldown_ms: DEFAULT_CIRCUIT_COOLDOWN_MS,
            models: .empty,
            active: true,
        };
    }

    pub static fn initWithPolicy(
        alloc: std.mem.Allocator,
        failure_threshold: u32,
        cooldown_ms: i64,
    ): ModelRouter {
        return ModelRouter {
            alloc: alloc,
            failure_threshold: if (failure_threshold == 0) 1 else failure_threshold,
            cooldown_ms: cooldown_ms,
            models: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.models.items.len) {
                _.models.items[i].deinit(_.alloc);
                i += 1;
            }
            _.models.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    fn findModelIndex(model_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.models.items.len) {
            if (std.mem.eql(u8, _.models.items[i].model_id, model_id)) return i;
            i += 1;
        }
        return null;
    }

    pub fn registerModel(*_, spec: ModelSpec): void! {
        if (spec.model_id.len == 0) return SessionError.EmptyModelId;
        if (_.findModelIndex(spec.model_id) != null) {
            return SessionError.ModelAlreadyExists;
        }

        const owned_id = dupeOrEmpty(_.alloc, spec.model_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_id);
        const owned_ep = dupeOrEmpty(_.alloc, spec.endpoint)?;
        errdefer freeIfNonEmpty(_.alloc, owned_ep);
        const owned_fb = dupeOrEmpty(_.alloc, spec.fallback_model_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_fb);

        let m = RegisteredModel {
            model_id: owned_id,
            provider: spec.provider,
            endpoint: owned_ep,
            context_window: spec.context_window,
            input_price_per_m: spec.input_price_per_m,
            output_price_per_m: spec.output_price_per_m,
            supports_tools: spec.supports_tools,
            capability_tier: spec.capability_tier,
            priority: spec.priority,
            fallback_model_id: owned_fb,
            consecutive_failures: 0,
            total_successes: 0,
            total_failures: 0,
            circuit_open: false,
            opened_at_ms: 0,
            last_latency_ms: 0,
        };
        _.models.append(_.alloc, m) catch {
            m.deinit(_.alloc);
            return SessionError.OutOfMemory;
        };
    }

    /// Records a successful invocation, resetting consecutive failures and closing any open circuit.
    pub fn recordSuccess(*_, model_id: []const u8, latency_ms: u32): void! {
        const idx = _.findModelIndex(model_id) orelse return SessionError.ModelNotFound;
        let m = &_.models.items[idx];
        m.consecutive_failures = 0;
        m.circuit_open = false;
        m.opened_at_ms = 0;
        m.total_successes += 1;
        m.last_latency_ms = latency_ms;
    }

    /// Records a failed invocation. Opens the circuit breaker once `consecutive_failures >= failure_threshold`.
    /// Returns true if the circuit is now open.
    pub fn recordFailure(*_, model_id: []const u8, now_ms: i64): bool! {
        const idx = _.findModelIndex(model_id) orelse return SessionError.ModelNotFound;
        let m = &_.models.items[idx];
        m.consecutive_failures += 1;
        m.total_failures += 1;
        if (m.consecutive_failures >= _.failure_threshold) {
            m.circuit_open = true;
            m.opened_at_ms = now_ms;
        }
        return m.circuit_open;
    }

    fn isEntryHealthy(m: *const RegisteredModel, now_ms: i64): bool {
        if (!m.circuit_open) return true;
        if (_.cooldown_ms > 0 && now_ms > m.opened_at_ms && (now_ms - m.opened_at_ms) >= _.cooldown_ms) {
            return true;
        }
        return false;
    }

    pub fn isModelHealthy(*_, model_id: []const u8, now_ms: i64): bool! {
        const idx = _.findModelIndex(model_id) orelse return SessionError.ModelNotFound;
        return _.isEntryHealthy(&_.models.items[idx], now_ms);
    }

    pub fn getHealth(model_id: []const u8): ModelHealthSnapshot! {
        const idx = _.findModelIndex(model_id) orelse return SessionError.ModelNotFound;
        const m = &_.models.items[idx];
        return ModelHealthSnapshot {
            consecutive_failures: m.consecutive_failures,
            total_successes: m.total_successes,
            total_failures: m.total_failures,
            circuit_open: m.circuit_open,
            opened_at_ms: m.opened_at_ms,
            last_latency_ms: m.last_latency_ms,
        };
    }

    fn matchesRequirements(m: *const RegisteredModel, req: RouteRequest): bool {
        if (m.context_window < req.min_context_window) return false;
        if (req.require_tools && !m.supports_tools) return false;
        if (m.capability_tier.rank() < req.min_tier.rank()) return false;
        if (req.max_input_price_per_m > 0 && m.input_price_per_m > req.max_input_price_per_m) return false;
        if (req.max_output_price_per_m > 0 && m.output_price_per_m > req.max_output_price_per_m) return false;
        return true;
    }

    fn isBetterCandidate(
        cand: *const RegisteredModel,
        best: *const RegisteredModel,
        req: RouteRequest,
    ): bool {
        if (pref_p := req.preferred_provider) {
            const c_match = cand.provider == pref_p;
            const b_match = best.provider == pref_p;
            if (c_match != b_match) return c_match;
        }
        if (cand.priority != best.priority) return cand.priority < best.priority;
        const c_price = (cand.input_price_per_m as u64) + (cand.output_price_per_m as u64);
        const b_price = (best.input_price_per_m as u64) + (best.output_price_per_m as u64);
        if (c_price != b_price) return c_price < b_price;
        return cand.context_window > best.context_window;
    }

    static fn buildDecision(
        alloc: std.mem.Allocator,
        m: *const RegisteredModel,
        used_fallback: bool,
        skipped_unhealthy: usize,
    ): RouteDecision! {
        const owned_id = dupeOrEmpty(alloc, m.model_id)?;
        return RouteDecision {
            model_id: owned_id,
            provider: m.provider,
            capability_tier: m.capability_tier,
            context_window: m.context_window,
            input_price_per_m: m.input_price_per_m,
            output_price_per_m: m.output_price_per_m,
            used_fallback: used_fallback,
            skipped_unhealthy: skipped_unhealthy,
        };
    }

    /// Selects the optimal healthy model satisfying `req`, honoring `preferred_model_id` and its
    /// explicit `fallback_model_id` chain before falling back to global priority/cost ranking.
    pub fn selectModel(*_, alloc: std.mem.Allocator, req: RouteRequest): RouteDecision! {
        let skipped_unhealthy: usize = 0;

        // 1. Walk preferred model + explicit fallback chain
        if (req.preferred_model_id.len > 0) {
            let cur_id: []const u8 = req.preferred_model_id;
            let hop: usize = 0;
            while (cur_id.len > 0 && hop < 16) {
                const idx = _.findModelIndex(cur_id) orelse break;
                const m = &_.models.items[idx];
                const healthy = _.isEntryHealthy(m, req.now_ms);
                if (!healthy) {
                    skipped_unhealthy += 1;
                } else if (_.matchesRequirements(m, req)) {
                    return ModelRouter.buildDecision(alloc, m, hop > 0, skipped_unhealthy);
                }
                cur_id = m.fallback_model_id;
                hop += 1;
            }
        }

        // 2. Global candidate scan across all registered models
        let best_idx: usize? = null;
        let i: usize = 0;
        while (i < _.models.items.len) {
            const m = &_.models.items[i];
            if (_.matchesRequirements(m, req)) {
                if (!_.isEntryHealthy(m, req.now_ms)) {
                    skipped_unhealthy += 1;
                } else {
                    if (bi := best_idx) {
                        if (_.isBetterCandidate(m, &_.models.items[bi], req)) {
                            best_idx = i;
                        }
                    } else {
                        best_idx = i;
                    }
                }
            }
            i += 1;
        }

        if (bi := best_idx) {
            const used_fb = req.preferred_model_id.len > 0 &&
                !std.mem.eql(u8, _.models.items[bi].model_id, req.preferred_model_id);
            return ModelRouter.buildDecision(alloc, &_.models.items[bi], used_fb, skipped_unhealthy);
        }

        return SessionError.NoEligibleModel;
    }
}
