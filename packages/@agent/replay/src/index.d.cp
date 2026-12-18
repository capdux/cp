// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error ReplayError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptySessionId, EmptyToolName, SessionAlreadyExists, SessionNotFound, TenantMismatch, SessionClosed, SessionCapacityExceeded, EventCapacityExceeded, PayloadTooLarge, InvalidSequence, CursorOutOfBounds, StubNotFound, StubArgsDrift, InvalidForkStep, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch }

export enum EventKind {
    UserInput,
    LlmRequest,
    LlmResponse,
    ToolCall,
    ToolResult,
    GuardrailDecision,
    MemoryCheckpoint,
    ErrorEvent,
    SessionEnd
}

export enum GuardrailAction {
    None,
    Allow,
    Mask,
    Warn,
    Block
}

export enum SessionStatus {
    Active,
    Completed,
    Failed,
    Forked
}

export enum StubMatchMode {
    Strict,
    RelaxedByName
}

export enum ToolDiffKind {
    Added,
    Removed,
    Modified
}

export class ReplayHubConfig {
    max_events_per_session: usize,
    max_sessions_per_tenant: usize,
    max_payload_bytes: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
    verify_hash_chain_on_restore: bool,
}

export class EventInput {
    kind: EventKind,
    timestamp_ms: u64,
    parent_seq: u64,
    model: &[]u8,
    tool_name: &[]u8,
    payload: &[]u8,
    args_hash: u64,
    checkpoint_hash: u64,
    input_tokens: u64,
    output_tokens: u64,
    cost_micros: u64,
    duration_ms: u64,
    guardrail_action: GuardrailAction,
    guardrail_rule: &[]u8,
    error_code: u32,
    is_error: bool,
}

export class EventView {
    seq: u64,
    kind: EventKind,
    timestamp_ms: u64,
    parent_seq: u64,
    model: &[]u8,
    tool_name: &[]u8,
    payload: &[]u8,
    args_hash: u64,
    checkpoint_hash: u64,
    input_tokens: u64,
    output_tokens: u64,
    cost_micros: u64,
    duration_ms: u64,
    guardrail_action: GuardrailAction,
    guardrail_rule: &[]u8,
    error_code: u32,
    is_error: bool,
    event_hash: u64,
}

export class SessionSummary {
    tenant_id: &[]u8,
    session_id: &[]u8,
    parent_session_id: &[]u8,
    forked_from_seq: u64,
    status: SessionStatus,
    created_at_ms: u64,
    updated_at_ms: u64,
    event_count: usize,
    user_input_count: u32,
    llm_request_count: u32,
    llm_response_count: u32,
    tool_call_count: u32,
    tool_result_count: u32,
    guardrail_decision_count: u32,
    guardrail_block_count: u32,
    checkpoint_count: u32,
    error_count: u32,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_cost_micros: u64,
    total_duration_ms: u64,
    last_checkpoint_hash: u64,
    chain_hash: u64,
}

export class TenantStats {
    session_count: usize,
    active_session_count: usize,
    completed_session_count: usize,
    failed_session_count: usize,
    forked_session_count: usize,
    total_events: usize,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_cost_micros: u64,
    total_duration_ms: u64,
    total_tool_calls: u64,
    total_guardrail_blocks: u64,
    total_errors: u64,
}

export class ToolCallSummary {
    tool_name: []u8,
    call_count: u32,
    result_count: u32,
    error_count: u32,
    total_duration_ms: u64,
    last_args_hash: u64,
}

export class ReplayStateSnapshot {
    alloc: std.mem.Allocator,
    released: bool,
    current_seq: u64,
    total_events: usize,
    cumulative_input_tokens: u64,
    cumulative_output_tokens: u64,
    cumulative_cost_micros: u64,
    cumulative_duration_ms: u64,
    llm_turns: u32,
    tool_calls: u32,
    tool_results: u32,
    guardrail_decisions: u32,
    guardrail_blocks: u32,
    checkpoint_count: u32,
    error_count: u32,
    last_checkpoint_hash: u64,
    has_last_event: bool,
    last_event_kind: EventKind,
    tool_summaries: std.ArrayListUnmanaged(ToolCallSummary),
    fn __cp_deinit(_: &mut ReplayStateSnapshot);
    fn deinit(_: auto);
    fn findToolSummary(tool_name: &[]u8): ToolCallSummary?;
}

export class StubInvocationResult {
    call_seq: u64,
    result_seq: u64,
    tool_name: &[]u8,
    result_payload: &[]u8,
    duration_ms: u64,
    is_error: bool,
    error_code: u32,
    args_drifted: bool,
    expected_args_hash: u64,
    actual_args_hash: u64,
}

export class StubStats {
    total_entries: usize,
    exact_hits: u64,
    relaxed_hits: u64,
    drift_warnings: u64,
    misses: u64,
    remaining_entries: usize,
}

export class ToolDiffEntry {
    kind: ToolDiffKind,
    baseline_seq: u64,
    candidate_seq: u64,
    tool_name: []u8,
    baseline_args_hash: u64,
    candidate_args_hash: u64,
    baseline_duration_ms: u64,
    candidate_duration_ms: u64,
}

export class GuardrailDiffEntry {
    step_index: u64,
    baseline_action: GuardrailAction,
    candidate_action: GuardrailAction,
    baseline_rule: []u8,
    candidate_rule: []u8,
}

export class TrajectoryDiffReport {
    alloc: std.mem.Allocator,
    released: bool,
    tenant_id: []u8,
    baseline_session_id: []u8,
    candidate_session_id: []u8,
    baseline_event_count: usize,
    candidate_event_count: usize,
    identical: bool,
    first_divergence_step: u64,
    divergence_reason: []u8,
    baseline_total_tokens: u64,
    candidate_total_tokens: u64,
    token_delta: i64,
    baseline_cost_micros: u64,
    candidate_cost_micros: u64,
    cost_delta_micros: i64,
    baseline_duration_ms: u64,
    candidate_duration_ms: u64,
    duration_delta_ms: i64,
    baseline_guardrail_blocks: u32,
    candidate_guardrail_blocks: u32,
    guardrail_block_delta: i32,
    tool_diffs: std.ArrayListUnmanaged(ToolDiffEntry),
    guardrail_diffs: std.ArrayListUnmanaged(GuardrailDiffEntry),
    fn __cp_deinit(_: &mut TrajectoryDiffReport);
    fn deinit(_: auto);
    fn addedToolCount(): usize;
    fn removedToolCount(): usize;
    fn modifiedToolCount(): usize;
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    session_count: u16,
    tenant_count: u16,
    raw_fnv1a64: u64,
    comp_fnv1a64: u64,
}

export class RestoreReport {
    raw_size: u32,
    compressed_size: u32,
    sessions_restored: usize,
    events_restored: usize,
    tenants_restored: usize,
    hash_chains_verified: usize,
}

export fn fnv1a64(data: &[]u8): u64;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn fnv1a64UpdateU64(seed: u64, v: u64): u64;
export fn fnv1a64UpdateU32(seed: u64, v: u32): u64;
export fn fnv1a64UpdateU8(seed: u64, v: u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn computeEventHash(prev_hash: u64, seq: u64, kind: EventKind, timestamp_ms: u64, parent_seq: u64, model: &[]u8, tool_name: &[]u8, payload: &[]u8, args_hash: u64, checkpoint_hash: u64, input_tokens: u64, output_tokens: u64, cost_micros: u64, duration_ms: u64, guardrail_action: GuardrailAction, guardrail_rule: &[]u8, error_code: u32, is_error: bool): u64;
export fn validateConfig(cfg: ReplayHubConfig): !void;
export fn signedDeltaU64(candidate: u64, baseline: u64): i64;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU16(_: auto, v: u16): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeBytes32(_: auto, s: &[]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU8(_: auto): !u8;
    fn readU16(_: auto): !u16;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readBytes32(_: auto): !&[]u8;
}

export fn appendStr(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn appendU64(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: u64): !void;
export fn appendSignedI64(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: i64): !void;
export fn appendHexU64(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: u64): !void;
export class FlightEvent {
    seq: u64,
    kind: EventKind,
    timestamp_ms: u64,
    parent_seq: u64,
    model: []u8,
    tool_name: []u8,
    payload: []u8,
    args_hash: u64,
    checkpoint_hash: u64,
    input_tokens: u64,
    output_tokens: u64,
    cost_micros: u64,
    duration_ms: u64,
    guardrail_action: GuardrailAction,
    guardrail_rule: []u8,
    error_code: u32,
    is_error: bool,
    event_hash: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !FlightEvent;
    fn toView(): EventView;
}

export class SessionRecord {
    tenant_id: []u8,
    session_id: []u8,
    parent_session_id: []u8,
    forked_from_seq: u64,
    status: SessionStatus,
    created_at_ms: u64,
    updated_at_ms: u64,
    user_input_count: u32,
    llm_request_count: u32,
    llm_response_count: u32,
    tool_call_count: u32,
    tool_result_count: u32,
    guardrail_decision_count: u32,
    guardrail_block_count: u32,
    checkpoint_count: u32,
    error_count: u32,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_cost_micros: u64,
    total_duration_ms: u64,
    last_checkpoint_hash: u64,
    chain_hash: u64,
    events: std.ArrayListUnmanaged(FlightEvent),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn applyEventCounters(_: auto, ev: FlightEvent);
    fn summary(): SessionSummary;
    fn verifyHashChain(): bool;
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class ReplayCursor {
    alloc: std.mem.Allocator,
    released: bool,
    tenant_id: []u8,
    session_id: []u8,
    events: std.ArrayListUnmanaged(FlightEvent),
    pos: usize,
    cumulative_input_tokens: u64,
    cumulative_output_tokens: u64,
    cumulative_cost_micros: u64,
    cumulative_duration_ms: u64,
    llm_turns: u32,
    tool_calls: u32,
    tool_results: u32,
    guardrail_decisions: u32,
    guardrail_blocks: u32,
    checkpoint_count: u32,
    error_count: u32,
    last_checkpoint_hash: u64,
    fn __cp_deinit(_: &mut ReplayCursor);
    fn deinit(_: auto);
    fn tenantId(): &[]u8;
    fn sessionId(): &[]u8;
    fn currentSeq(): u64;
    fn totalEvents(): usize;
    fn isAtStart(): bool;
    fn isAtEnd(): bool;
    fn currentEvent(): EventView?;
    fn resetCounters(_: auto);
    fn applyEvent(_: auto, ev: FlightEvent);
    fn recomputeUpTo(_: auto, target_pos: usize);
    fn rewind(_: auto);
    fn stepForward(_: auto): EventView?;
    fn stepBackward(_: auto): EventView?;
    fn seekTo(_: auto, target_seq: u64): !EventView?;
    fn snapshotState(out_alloc: std.mem.Allocator): !ReplayStateSnapshot;
}

export class StubEntry {
    call_seq: u64,
    result_seq: u64,
    tool_name: []u8,
    args_hash: u64,
    result_payload: []u8,
    duration_ms: u64,
    is_error: bool,
    error_code: u32,
    consumed: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DeterministicStub {
    alloc: std.mem.Allocator,
    released: bool,
    mode: StubMatchMode,
    entries: std.ArrayListUnmanaged(StubEntry),
    exact_hits: u64,
    relaxed_hits: u64,
    drift_warnings: u64,
    misses: u64,
    fn __cp_deinit(_: &mut DeterministicStub);
    fn deinit(_: auto);
    fn modeValue(): StubMatchMode;
    fn setMode(_: auto, new_mode: StubMatchMode);
    fn reset(_: auto);
    fn stats(): StubStats;
    fn invoke(_: auto, tool_name: &[]u8, args_payload: &[]u8): !StubInvocationResult;
    fn invokeWithHash(_: auto, tool_name: &[]u8, args_hash: u64): !StubInvocationResult;
}

export class FlightRecorder {
    alloc: std.mem.Allocator,
    config: ReplayHubConfig,
    released: bool,
    sessions: std.ArrayListUnmanaged(SessionRecord),
    fn init(alloc: std.mem.Allocator): FlightRecorder;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: ReplayHubConfig): !FlightRecorder;
    fn __cp_deinit(_: &mut FlightRecorder);
    fn deinit(_: auto);
    fn clearSessions(_: auto);
    fn getConfig(): ReplayHubConfig;
    fn totalSessionCount(): usize;
    fn totalEventCount(): usize;
    fn findSessionIndex(tenant_id: &[]u8, session_id: &[]u8): usize?;
    fn countTenantSessions(tenant_id: &[]u8): usize;
    fn startSession(_: auto, tenant_id: &[]u8, session_id: &[]u8, created_at_ms: u64): !void;
    fn recordEvent(_: auto, tenant_id: &[]u8, session_id: &[]u8, input: EventInput): !u64;
    fn recordUserInput(_: auto, tenant_id: &[]u8, session_id: &[]u8, timestamp_ms: u64, content: &[]u8): !u64;
    fn recordLlmResponse(_: auto, tenant_id: &[]u8, session_id: &[]u8, timestamp_ms: u64, parent_seq: u64, model: &[]u8, payload: &[]u8, input_tokens: u64, output_tokens: u64, cost_micros: u64, duration_ms: u64): !u64;
    fn recordToolCall(_: auto, tenant_id: &[]u8, session_id: &[]u8, timestamp_ms: u64, parent_seq: u64, tool_name: &[]u8, args_json: &[]u8): !u64;
    fn recordToolResult(_: auto, tenant_id: &[]u8, session_id: &[]u8, timestamp_ms: u64, call_seq: u64, tool_name: &[]u8, result_payload: &[]u8, duration_ms: u64, is_error: bool, error_code: u32): !u64;
    fn recordGuardrail(_: auto, tenant_id: &[]u8, session_id: &[]u8, timestamp_ms: u64, parent_seq: u64, action: GuardrailAction, rule_name: &[]u8, detail: &[]u8): !u64;
    fn recordMemoryCheckpoint(_: auto, tenant_id: &[]u8, session_id: &[]u8, timestamp_ms: u64, parent_seq: u64, state_summary: &[]u8, checkpoint_hash: u64): !u64;
    fn endSession(_: auto, tenant_id: &[]u8, session_id: &[]u8, timestamp_ms: u64, failed: bool, reason: &[]u8): !u64;
    fn getSessionSummary(tenant_id: &[]u8, session_id: &[]u8): !SessionSummary;
    fn getEventView(tenant_id: &[]u8, session_id: &[]u8, seq: u64): !EventView;
    fn verifySessionChain(tenant_id: &[]u8, session_id: &[]u8): !bool;
    fn deleteSession(_: auto, tenant_id: &[]u8, session_id: &[]u8): !void;
    fn getTenantStats(tenant_id: &[]u8): TenantStats;
    fn openCursor(out_alloc: std.mem.Allocator, tenant_id: &[]u8, session_id: &[]u8): !ReplayCursor;
    fn buildDeterministicStub(out_alloc: std.mem.Allocator, tenant_id: &[]u8, session_id: &[]u8, mode: StubMatchMode): !DeterministicStub;
    fn forkFromStep(_: auto, tenant_id: &[]u8, source_session_id: &[]u8, new_session_id: &[]u8, fork_seq: u64, fork_timestamp_ms: u64): !SessionSummary;
    fn diffTrajectories(out_alloc: std.mem.Allocator, tenant_id: &[]u8, baseline_session_id: &[]u8, candidate_session_id: &[]u8): !TrajectoryDiffReport;
    fn encodeSessionsToArchive(out_alloc: std.mem.Allocator, filter_tenant: (&[]u8)?): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportTenantArchive(tenant_id: &[]u8, out_alloc: std.mem.Allocator): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !RestoreReport;
}

export class ToolCallRef {
    seq: u64,
    tool_name: &[]u8,
    args_hash: u64,
    duration_ms: u64,
}

export fn findToolCallDuration(sess: SessionRecord, call_seq: u64, tool_name: &[]u8): u64;
export fn extractToolCalls(alloc: std.mem.Allocator, sess: SessionRecord): !std.ArrayListUnmanaged(ToolCallRef);
export fn eventsMatchForDivergence(a: FlightEvent, b: FlightEvent): &[]u8;
export fn computeTrajectoryDiff(out_alloc: std.mem.Allocator, base: SessionRecord, cand: SessionRecord): !TrajectoryDiffReport;
export fn diffTrajectories(out_alloc: std.mem.Allocator, recorder: FlightRecorder, tenant_id: &[]u8, baseline_session_id: &[]u8, candidate_session_id: &[]u8): !TrajectoryDiffReport;
export fn renderDiffMarkdown(out_alloc: std.mem.Allocator, report: TrajectoryDiffReport): ![]u8;
