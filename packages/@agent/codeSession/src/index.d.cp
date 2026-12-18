// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error SessionError { OutOfMemory, EmptyTenantId, EmptySessionId, EmptyModelId, EmptyPath, SessionNotFound, SessionAlreadyExists, NodeNotFound, TenantMismatch, ModelNotFound, ModelAlreadyExists, NoEligibleModel, CompressionFailed, DecompressionFailed, InvalidSnapshotBlob }

export enum MessageRole {
    System = 0,
    User = 1,
    Assistant = 2,
    ToolCall = 3,
    ToolResult = 4
}

export enum DiagnosticSeverity {
    Error = 0,
    Warning = 1,
    Info = 2,
    Hint = 3
}

export enum ModelProvider {
    OpenAI = 0,
    Anthropic = 1,
    DeepSeek = 2,
    Ollama = 3,
    Custom = 4
}

export enum CapabilityTier {
    Fast = 0,
    Coding = 1,
    Reasoning = 2
}

export fn dupeOrEmpty(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn freeIfNonEmpty(alloc: std.mem.Allocator, slice: []u8);
export fn writeU32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn writeU64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn writeI64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): !void;
export fn writeLenSlice(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, data: &[]u8): !void;
export fn readU32Le(data: &[]u8, pos: &mut usize): !u32;
export fn readU64Le(data: &[]u8, pos: &mut usize): !u64;
export fn readI64Le(data: &[]u8, pos: &mut usize): !i64;
export fn readLenSlice(data: &[]u8, pos: &mut usize): !&[]u8;
export fn computeContentHash(content: &[]u8): u64;
export fn appendU32Decimal(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, value: u32): !void;
export class MessageInput {
    role: MessageRole,
    content: &[]u8,
    tool_name: &[]u8,
    tool_call_id: &[]u8,
    model_id: &[]u8,
    input_tokens: u32,
    output_tokens: u32,
    cost_micros: u64,
    timestamp_ms: i64,
}

export class SessionNode {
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
    fn tokenCostForContext(): u32;
    fn clone(alloc: std.mem.Allocator): !SessionNode;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SessionRecord {
    tenant_id: []u8,
    session_id: []u8,
    title: []u8,
    parent_session_id: []u8,
    forked_from_node_id: u64,
    head_node_id: u64,
    next_node_id: u64,
    created_at_ms: i64,
    updated_at_ms: i64,
    nodes: std.ArrayListUnmanaged(SessionNode),
    fn findNodeIndex(node_id: u64): usize?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SessionStats {
    node_count: usize,
    active_branch_depth: usize,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_cost_micros: u64,
    head_node_id: u64,
    forked_from_node_id: u64,
}

export class LinearMessage {
    node_id: u64,
    parent_id: u64,
    role: MessageRole,
    content: []u8,
    tool_name: []u8,
    tool_call_id: []u8,
    model_id: []u8,
    tokens: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LinearHistory {
    messages: std.ArrayListUnmanaged(LinearMessage),
    used_tokens: u32,
    total_branch_nodes: usize,
    dropped_nodes: usize,
    truncated: bool,
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SessionSnapshot {
    compressed: []u8,
    raw_bytes: usize,
    compressed_bytes: usize,
    node_count: usize,
    head_node_id: u64,
    fn compressionRatio(): f64;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ThawSummary {
    tenant_id: []u8,
    session_id: []u8,
    node_count: usize,
    head_node_id: u64,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_cost_micros: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SessionStore {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    next_fork_seq: u64,
    sessions: std.ArrayListUnmanaged(SessionRecord),
    active: bool,
    fn init(alloc: std.mem.Allocator): SessionStore;
    fn initWithZstdLevel(alloc: std.mem.Allocator, zstd_level: i32): SessionStore;
    fn __cp_deinit(_: &mut SessionStore);
    fn deinit(_: auto);
    fn findSessionIndex(tenant_id: &[]u8, session_id: &[]u8): usize?;
    fn createSession(_: auto, tenant_id: &[]u8, session_id: &[]u8, title: &[]u8, now_ms: i64): !void;
    fn appendMessage(_: auto, tenant_id: &[]u8, session_id: &[]u8, input: MessageInput): !u64;
    fn appendMessageAt(_: auto, tenant_id: &[]u8, session_id: &[]u8, parent_node_id: u64, input: MessageInput): !u64;
    fn appendNodeInternal(_: auto, rec: &mut SessionRecord, parent_id: u64, input: MessageInput): !u64;
    fn rewindTo(_: auto, tenant_id: &[]u8, session_id: &[]u8, node_id: u64): !void;
    fn forkSession(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8, session_id: &[]u8, from_node_id: u64, new_title: &[]u8): ![]u8;
    fn forkSessionWithId(_: auto, tenant_id: &[]u8, session_id: &[]u8, from_node_id: u64, new_session_id: &[]u8, new_title: &[]u8, now_ms: i64): !void;
    fn buildLinearHistory(alloc: std.mem.Allocator, tenant_id: &[]u8, session_id: &[]u8, max_tokens: u32): !LinearHistory;
    fn getSessionStats(tenant_id: &[]u8, session_id: &[]u8): !SessionStats;
    fn getNode(_: auto, tenant_id: &[]u8, session_id: &[]u8, node_id: u64): !&SessionNode;
    fn countTenantSessions(tenant_id: &[]u8): usize;
    fn deleteSession(_: auto, tenant_id: &[]u8, session_id: &[]u8): bool;
    fn hibernateSession(alloc: std.mem.Allocator, tenant_id: &[]u8, session_id: &[]u8): !SessionSnapshot;
    fn thawSession(_: auto, alloc: std.mem.Allocator, compressed: &[]u8): !ThawSummary;
}

export class DiagnosticInput {
    severity: DiagnosticSeverity,
    line: u32,
    col: u32,
    code: &[]u8,
    message: &[]u8,
    suggestion: &[]u8,
}

export class DiagnosticItem {
    severity: DiagnosticSeverity,
    line: u32,
    col: u32,
    code: []u8,
    message: []u8,
    suggestion: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FileDiagnosticEntry {
    tenant_id: []u8,
    file_path: []u8,
    content_hash: u64,
    updated_at_ms: i64,
    items: std.ArrayListUnmanaged(DiagnosticItem),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DiagnosticSummary {
    text: []u8,
    included_count: usize,
    total_count: usize,
    error_count: usize,
    warning_count: usize,
    info_count: usize,
    hint_count: usize,
    truncated: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DiagRef {
    entry_idx: usize,
    item_idx: usize,
}

export class DiagnosticCache {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(FileDiagnosticEntry),
    active: bool,
    fn init(alloc: std.mem.Allocator): DiagnosticCache;
    fn __cp_deinit(_: &mut DiagnosticCache);
    fn deinit(_: auto);
    fn findEntryIndex(tenant_id: &[]u8, file_path: &[]u8): usize?;
    fn replaceFileDiagnostics(_: auto, tenant_id: &[]u8, file_path: &[]u8, content_hash: u64, items: &[]DiagnosticInput, now_ms: i64): !void;
    fn isCacheFresh(tenant_id: &[]u8, file_path: &[]u8, current_content_hash: u64): bool;
    fn invalidateIfStale(_: auto, tenant_id: &[]u8, file_path: &[]u8, current_content_hash: u64): bool;
    fn getFileDiagnostics(tenant_id: &[]u8, file_path: &[]u8, expected_content_hash: u64): (&[]DiagnosticItem)?;
    fn clearTenant(_: auto, tenant_id: &[]u8): usize;
    fn diagLessThan(a: DiagRef, b: DiagRef): bool;
    fn formatDiagnosticsForPrompt(alloc: std.mem.Allocator, tenant_id: &[]u8, max_chars: usize): !DiagnosticSummary;
}

export class ModelSpec {
    model_id: &[]u8,
    provider: ModelProvider,
    endpoint: &[]u8,
    context_window: u32,
    input_price_per_m: u32,
    output_price_per_m: u32,
    supports_tools: bool,
    capability_tier: CapabilityTier,
    priority: u16,
    fallback_model_id: &[]u8,
}

export class RegisteredModel {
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
    consecutive_failures: u32,
    total_successes: u64,
    total_failures: u64,
    circuit_open: bool,
    opened_at_ms: i64,
    last_latency_ms: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RouteRequest {
    min_context_window: u32,
    require_tools: bool,
    min_tier: CapabilityTier,
    max_input_price_per_m: u32,
    max_output_price_per_m: u32,
    preferred_model_id: &[]u8,
    preferred_provider: ModelProvider?,
    now_ms: i64,
}

export class RouteDecision {
    model_id: []u8,
    provider: ModelProvider,
    capability_tier: CapabilityTier,
    context_window: u32,
    input_price_per_m: u32,
    output_price_per_m: u32,
    used_fallback: bool,
    skipped_unhealthy: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ModelHealthSnapshot {
    consecutive_failures: u32,
    total_successes: u64,
    total_failures: u64,
    circuit_open: bool,
    opened_at_ms: i64,
    last_latency_ms: u32,
}

export class ModelRouter {
    alloc: std.mem.Allocator,
    failure_threshold: u32,
    cooldown_ms: i64,
    models: std.ArrayListUnmanaged(RegisteredModel),
    active: bool,
    fn init(alloc: std.mem.Allocator): ModelRouter;
    fn initWithPolicy(alloc: std.mem.Allocator, failure_threshold: u32, cooldown_ms: i64): ModelRouter;
    fn __cp_deinit(_: &mut ModelRouter);
    fn deinit(_: auto);
    fn findModelIndex(model_id: &[]u8): usize?;
    fn registerModel(_: auto, spec: ModelSpec): !void;
    fn recordSuccess(_: auto, model_id: &[]u8, latency_ms: u32): !void;
    fn recordFailure(_: auto, model_id: &[]u8, now_ms: i64): !bool;
    fn isEntryHealthy(m: &RegisteredModel, now_ms: i64): bool;
    fn isModelHealthy(_: auto, model_id: &[]u8, now_ms: i64): !bool;
    fn getHealth(model_id: &[]u8): !ModelHealthSnapshot;
    fn matchesRequirements(m: &RegisteredModel, req: RouteRequest): bool;
    fn isBetterCandidate(cand: &RegisteredModel, best: &RegisteredModel, req: RouteRequest): bool;
    fn buildDecision(alloc: std.mem.Allocator, m: &RegisteredModel, used_fallback: bool, skipped_unhealthy: usize): !RouteDecision;
    fn selectModel(_: auto, alloc: std.mem.Allocator, req: RouteRequest): !RouteDecision;
}

