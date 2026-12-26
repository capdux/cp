// @agent/replay — Pure-CP, zero-FFI multi-tenant AI Agent deterministic
// flight recorder, time-travel replay cursor, offline tool stub injector, fork-replay
// branching engine, structured trajectory diff & Markdown diagnostics, and RFC 8878
// Zstd ("SRP1") tamper-evident flight archive.
//
// Architecture:
//   1. Multi-Tenant Flight Recorder (`FlightRecorder` / `ReplayHub`):
//      - Strictly isolates trajectories by `(tenant_id, session_id)` composite keys.
//      - Records typed execution events (`UserInput`, `LlmRequest`, `LlmResponse`,
//        `ToolCall`, `ToolResult`, `GuardrailDecision`, `MemoryCheckpoint`,
//        `ErrorEvent`, `SessionEnd`) with monotonic `seq`, logical timestamps, model
//        names, input/output token counts, micro-dollar costs, latencies, parent step
//        links, and tamper-evident chained FNV-1a64 integrity hashes.
//   2. Time-Travel Replay Cursor (`ReplayCursor` & `ReplayStateSnapshot`):
//      - Decoupled, RAII-managed snapshot timeline supporting `stepForward`,
//        `stepBackward`, random-access `seekTo(seq)`, and `rewind()`.
//      - Incrementally reconstructs and rolls back exact cumulative state (tokens,
//        micro-dollar cost, latency, LLM turns, tool call table, guardrail blocks,
//        errors, and latest memory checkpoint hash) at any historical step.
//   3. Offline Deterministic Tool Stub (`DeterministicStub`):
//      - Extracts `(tool_name, args_hash) -> recorded ToolResult` bindings from any
//        recorded trajectory for zero-network offline regression replay.
//      - Tracks exact hits, relaxed hits, misses, and parameter drift warnings in
//        either `Strict` or `RelaxedByName` matching modes.
//   4. Fork-Replay Branching (`forkFromStep`):
//      - Clones the exact prefix `[1..fork_seq]` of any session into a new active
//        branch session while recording lineage (`parent_session_id`, `forked_from_seq`),
//        enabling counterfactual prompt/tool/guardrail evolution.
//   5. Structured Trajectory Diff & Markdown Diagnostics (`diffTrajectories`,
//      `renderDiffMarkdown`):
//      - Compares Baseline vs. Candidate trajectories to pinpoint `first_divergence_step`
//        and root-cause reason, aligns tool call sequences via DP LCS to classify
//        `Added` / `Removed` / `Modified` tool invocations, tracks guardrail decision
//        shifts, computes exact token/cost/latency deltas, and renders a clean
//        Markdown troubleshooting report.
//   6. RFC 8878 Zstd ("SRP1") Tamper-Evident Flight Archive (`exportArchive`,
//      `exportTenantArchive`, `importArchive`, `inspectArchiveHeader`):
//      - 36-byte dual FNV-1a64 self-verifying `"SRP1"` frame compressed via `cap:pack`.
//      - Supports full-hub or single-tenant export, zero-allocation header inspection,
//        tamper detection (`ChecksumMismatch`), and atomic cross-instance restore.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const SRP_MAGIC: []const u8 = "SRP1";
pub const SRP_VERSION: u8 = 1;
pub const SRP_HEADER_SIZE: usize = 36;
pub const SRP_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_EVENTS_PER_SESSION: usize = 16_384;
pub const DEFAULT_MAX_SESSIONS_PER_TENANT: usize = 4_096;
pub const DEFAULT_MAX_PAYLOAD_BYTES: usize = 256 * 1024;
pub const NO_PARENT_SEQ: u64 = 0;
pub const NO_DIVERGENCE: u64 = 0;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err ReplayError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptySessionId,
    EmptyToolName,
    SessionAlreadyExists,
    SessionNotFound,
    TenantMismatch,
    SessionClosed,
    SessionCapacityExceeded,
    EventCapacityExceeded,
    PayloadTooLarge,
    InvalidSequence,
    CursorOutOfBounds,
    StubNotFound,
    StubArgsDrift,
    InvalidForkStep,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
}

// ============================================================================
// 1. Public Enums, Configurations & Data Contracts
// ============================================================================

pub enum EventKind {
    UserInput,
    LlmRequest,
    LlmResponse,
    ToolCall,
    ToolResult,
    GuardrailDecision,
    MemoryCheckpoint,
    ErrorEvent,
    SessionEnd,

    pub fn toU8(): u8 {
        return switch (_) {
            .UserInput => 0,
            .LlmRequest => 1,
            .LlmResponse => 2,
            .ToolCall => 3,
            .ToolResult => 4,
            .GuardrailDecision => 5,
            .MemoryCheckpoint => 6,
            .ErrorEvent => 7,
            .SessionEnd => 8,
        };
    }

    pub static fn fromU8(v: u8): EventKind! {
        return switch (v) {
            0 => .UserInput,
            1 => .LlmRequest,
            2 => .LlmResponse,
            3 => .ToolCall,
            4 => .ToolResult,
            5 => .GuardrailDecision,
            6 => .MemoryCheckpoint,
            7 => .ErrorEvent,
            8 => .SessionEnd,
            else => ReplayError.InvalidArchive,
        };
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .UserInput => "UserInput",
            .LlmRequest => "LlmRequest",
            .LlmResponse => "LlmResponse",
            .ToolCall => "ToolCall",
            .ToolResult => "ToolResult",
            .GuardrailDecision => "GuardrailDecision",
            .MemoryCheckpoint => "MemoryCheckpoint",
            .ErrorEvent => "ErrorEvent",
            .SessionEnd => "SessionEnd",
        };
    }
}

pub enum GuardrailAction {
    None,
    Allow,
    Mask,
    Warn,
    Block,

    pub fn toU8(): u8 {
        return switch (_) {
            .None => 0,
            .Allow => 1,
            .Mask => 2,
            .Warn => 3,
            .Block => 4,
        };
    }

    pub static fn fromU8(v: u8): GuardrailAction! {
        return switch (v) {
            0 => .None,
            1 => .Allow,
            2 => .Mask,
            3 => .Warn,
            4 => .Block,
            else => ReplayError.InvalidArchive,
        };
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .None => "None",
            .Allow => "Allow",
            .Mask => "Mask",
            .Warn => "Warn",
            .Block => "Block",
        };
    }
}

pub enum SessionStatus {
    Active,
    Completed,
    Failed,
    Forked,

    pub fn toU8(): u8 {
        return switch (_) {
            .Active => 0,
            .Completed => 1,
            .Failed => 2,
            .Forked => 3,
        };
    }

    pub static fn fromU8(v: u8): SessionStatus! {
        return switch (v) {
            0 => .Active,
            1 => .Completed,
            2 => .Failed,
            3 => .Forked,
            else => ReplayError.InvalidArchive,
        };
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .Active => "Active",
            .Completed => "Completed",
            .Failed => "Failed",
            .Forked => "Forked",
        };
    }
}

pub enum StubMatchMode {
    Strict,
    RelaxedByName,
}

pub enum ToolDiffKind {
    Added,
    Removed,
    Modified,

    pub fn label(): []const u8 {
        return switch (_) {
            .Added => "Added",
            .Removed => "Removed",
            .Modified => "Modified",
        };
    }
}

pub struct ReplayHubConfig {
    pub max_events_per_session: usize = DEFAULT_MAX_EVENTS_PER_SESSION,
    pub max_sessions_per_tenant: usize = DEFAULT_MAX_SESSIONS_PER_TENANT,
    pub max_payload_bytes: usize = DEFAULT_MAX_PAYLOAD_BYTES,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
    pub verify_hash_chain_on_restore: bool = true,
}

pub struct EventInput {
    pub kind: EventKind,
    pub timestamp_ms: u64 = 0,
    pub parent_seq: u64 = NO_PARENT_SEQ,
    pub model: []const u8 = "",
    pub tool_name: []const u8 = "",
    pub payload: []const u8 = "",
    pub args_hash: u64 = 0,
    pub checkpoint_hash: u64 = 0,
    pub input_tokens: u64 = 0,
    pub output_tokens: u64 = 0,
    pub cost_micros: u64 = 0,
    pub duration_ms: u64 = 0,
    pub guardrail_action: GuardrailAction = .None,
    pub guardrail_rule: []const u8 = "",
    pub error_code: u32 = 0,
    pub is_error: bool = false,
}

pub struct EventView {
    pub seq: u64,
    pub kind: EventKind,
    pub timestamp_ms: u64,
    pub parent_seq: u64,
    pub model: []const u8,
    pub tool_name: []const u8,
    pub payload: []const u8,
    pub args_hash: u64,
    pub checkpoint_hash: u64,
    pub input_tokens: u64,
    pub output_tokens: u64,
    pub cost_micros: u64,
    pub duration_ms: u64,
    pub guardrail_action: GuardrailAction,
    pub guardrail_rule: []const u8,
    pub error_code: u32,
    pub is_error: bool,
    pub event_hash: u64,
}

pub struct SessionSummary {
    pub tenant_id: []const u8,
    pub session_id: []const u8,
    pub parent_session_id: []const u8,
    pub forked_from_seq: u64,
    pub status: SessionStatus,
    pub created_at_ms: u64,
    pub updated_at_ms: u64,
    pub event_count: usize,
    pub user_input_count: u32,
    pub llm_request_count: u32,
    pub llm_response_count: u32,
    pub tool_call_count: u32,
    pub tool_result_count: u32,
    pub guardrail_decision_count: u32,
    pub guardrail_block_count: u32,
    pub checkpoint_count: u32,
    pub error_count: u32,
    pub total_input_tokens: u64,
    pub total_output_tokens: u64,
    pub total_cost_micros: u64,
    pub total_duration_ms: u64,
    pub last_checkpoint_hash: u64,
    pub chain_hash: u64,
}

pub struct TenantStats {
    pub session_count: usize,
    pub active_session_count: usize,
    pub completed_session_count: usize,
    pub failed_session_count: usize,
    pub forked_session_count: usize,
    pub total_events: usize,
    pub total_input_tokens: u64,
    pub total_output_tokens: u64,
    pub total_cost_micros: u64,
    pub total_duration_ms: u64,
    pub total_tool_calls: u64,
    pub total_guardrail_blocks: u64,
    pub total_errors: u64,
}

pub struct ToolCallSummary {
    pub tool_name: []u8,
    pub call_count: u32,
    pub result_count: u32,
    pub error_count: u32,
    pub total_duration_ms: u64,
    pub last_args_hash: u64,
}

pub struct ReplayStateSnapshot {
    alloc: std.mem.Allocator,
    released: bool,
    pub current_seq: u64,
    pub total_events: usize,
    pub cumulative_input_tokens: u64,
    pub cumulative_output_tokens: u64,
    pub cumulative_cost_micros: u64,
    pub cumulative_duration_ms: u64,
    pub llm_turns: u32,
    pub tool_calls: u32,
    pub tool_results: u32,
    pub guardrail_decisions: u32,
    pub guardrail_blocks: u32,
    pub checkpoint_count: u32,
    pub error_count: u32,
    pub last_checkpoint_hash: u64,
    pub has_last_event: bool,
    pub last_event_kind: EventKind,
    pub tool_summaries: ManagedVec<ToolCallSummary>,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        if (_.released) return;
        let i: usize = 0;
        while (i < _.tool_summaries.items.len) {
            freeSlice(_.alloc, _.tool_summaries.items[i].tool_name);
            i += 1;
        }
        _.tool_summaries.deinit();
        _.released = true;
    }

    pub fn findToolSummary(tool_name: []const u8): ToolCallSummary? {
        let i: usize = 0;
        while (i < _.tool_summaries.items.len) {
            if (std.mem.eql(u8, _.tool_summaries.items[i].tool_name, tool_name)) {
                return _.tool_summaries.items[i];
            }
            i += 1;
        }
        return null;
    }
}

pub struct StubInvocationResult {
    pub call_seq: u64,
    pub result_seq: u64,
    pub tool_name: []const u8,
    pub result_payload: []const u8,
    pub duration_ms: u64,
    pub is_error: bool,
    pub error_code: u32,
    pub args_drifted: bool,
    pub expected_args_hash: u64,
    pub actual_args_hash: u64,
}

pub struct StubStats {
    pub total_entries: usize,
    pub exact_hits: u64,
    pub relaxed_hits: u64,
    pub drift_warnings: u64,
    pub misses: u64,
    pub remaining_entries: usize,
}

pub struct ToolDiffEntry {
    pub kind: ToolDiffKind,
    pub baseline_seq: u64,
    pub candidate_seq: u64,
    pub tool_name: []u8,
    pub baseline_args_hash: u64,
    pub candidate_args_hash: u64,
    pub baseline_duration_ms: u64,
    pub candidate_duration_ms: u64,
}

pub struct GuardrailDiffEntry {
    pub step_index: u64,
    pub baseline_action: GuardrailAction,
    pub candidate_action: GuardrailAction,
    pub baseline_rule: []u8,
    pub candidate_rule: []u8,
}

pub struct TrajectoryDiffReport {
    alloc: std.mem.Allocator,
    released: bool,
    pub tenant_id: []u8,
    pub baseline_session_id: []u8,
    pub candidate_session_id: []u8,
    pub baseline_event_count: usize,
    pub candidate_event_count: usize,
    pub identical: bool,
    pub first_divergence_step: u64,
    pub divergence_reason: []u8,
    pub baseline_total_tokens: u64,
    pub candidate_total_tokens: u64,
    pub token_delta: i64,
    pub baseline_cost_micros: u64,
    pub candidate_cost_micros: u64,
    pub cost_delta_micros: i64,
    pub baseline_duration_ms: u64,
    pub candidate_duration_ms: u64,
    pub duration_delta_ms: i64,
    pub baseline_guardrail_blocks: u32,
    pub candidate_guardrail_blocks: u32,
    pub guardrail_block_delta: i32,
    pub tool_diffs: ManagedVec<ToolDiffEntry>,
    pub guardrail_diffs: ManagedVec<GuardrailDiffEntry>,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        if (_.released) return;
        freeSlice(_.alloc, _.tenant_id);
        freeSlice(_.alloc, _.baseline_session_id);
        freeSlice(_.alloc, _.candidate_session_id);
        freeSlice(_.alloc, _.divergence_reason);
        let i: usize = 0;
        while (i < _.tool_diffs.items.len) {
            freeSlice(_.alloc, _.tool_diffs.items[i].tool_name);
            i += 1;
        }
        _.tool_diffs.deinit();
        let j: usize = 0;
        while (j < _.guardrail_diffs.items.len) {
            freeSlice(_.alloc, _.guardrail_diffs.items[j].baseline_rule);
            freeSlice(_.alloc, _.guardrail_diffs.items[j].candidate_rule);
            j += 1;
        }
        _.guardrail_diffs.deinit();
        _.released = true;
    }

    pub fn addedToolCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.tool_diffs.items.len) {
            if (_.tool_diffs.items[i].kind == .Added) c += 1;
            i += 1;
        }
        return c;
    }

    pub fn removedToolCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.tool_diffs.items.len) {
            if (_.tool_diffs.items[i].kind == .Removed) c += 1;
            i += 1;
        }
        return c;
    }

    pub fn modifiedToolCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.tool_diffs.items.len) {
            if (_.tool_diffs.items[i].kind == .Modified) c += 1;
            i += 1;
        }
        return c;
    }
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub session_count: u16,
    pub tenant_count: u16,
    pub raw_fnv1a64: u64,
    pub comp_fnv1a64: u64,
}

pub struct RestoreReport {
    pub raw_size: u32,
    pub compressed_size: u32,
    pub sessions_restored: usize,
    pub events_restored: usize,
    pub tenants_restored: usize,
    pub hash_chains_verified: usize,
}

// ============================================================================
// 2. Internal Hashing, Binary Codec & String Formatting Helpers
// ============================================================================

pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64Update(seed: u64, data: []const u8): u64 {
    let h: u64 = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64UpdateU64(seed: u64, v: u64): u64 {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, &buf, v, .little);
    return fnv1a64Update(seed, &buf);
}

fn fnv1a64UpdateU32(seed: u64, v: u32): u64 {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, v, .little);
    return fnv1a64Update(seed, &buf);
}

fn fnv1a64UpdateU8(seed: u64, v: u8): u64 {
    let buf: [1]u8 = .{ v };
    return fnv1a64Update(seed, &buf);
}

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): []u8! {
    const out = unsafe { alloc.alloc(u8, s.len) } catch {
        return ReplayError.OutOfMemory;
    };
    if (s.len > 0) {
        @memcpy(out, s);
    }
    return out;
}

fn freeSlice(alloc: std.mem.Allocator, s: []u8) {
    unsafe {
        alloc.free(s);
    }
}

fn computeEventHash(
    prev_hash: u64,
    seq: u64,
    kind: EventKind,
    timestamp_ms: u64,
    parent_seq: u64,
    model: []const u8,
    tool_name: []const u8,
    payload: []const u8,
    args_hash: u64,
    checkpoint_hash: u64,
    input_tokens: u64,
    output_tokens: u64,
    cost_micros: u64,
    duration_ms: u64,
    guardrail_action: GuardrailAction,
    guardrail_rule: []const u8,
    error_code: u32,
    is_error: bool,
): u64 {
    let h: u64 = fnv1a64UpdateU64(FNV_OFFSET_BASIS, prev_hash);
    h = fnv1a64UpdateU64(h, seq);
    h = fnv1a64UpdateU8(h, kind.toU8());
    h = fnv1a64UpdateU64(h, timestamp_ms);
    h = fnv1a64UpdateU64(h, parent_seq);
    h = fnv1a64UpdateU64(h, model.len as u64);
    h = fnv1a64Update(h, model);
    h = fnv1a64UpdateU64(h, tool_name.len as u64);
    h = fnv1a64Update(h, tool_name);
    h = fnv1a64UpdateU64(h, payload.len as u64);
    h = fnv1a64Update(h, payload);
    h = fnv1a64UpdateU64(h, args_hash);
    h = fnv1a64UpdateU64(h, checkpoint_hash);
    h = fnv1a64UpdateU64(h, input_tokens);
    h = fnv1a64UpdateU64(h, output_tokens);
    h = fnv1a64UpdateU64(h, cost_micros);
    h = fnv1a64UpdateU64(h, duration_ms);
    h = fnv1a64UpdateU8(h, guardrail_action.toU8());
    h = fnv1a64UpdateU64(h, guardrail_rule.len as u64);
    h = fnv1a64Update(h, guardrail_rule);
    h = fnv1a64UpdateU32(h, error_code);
    h = fnv1a64UpdateU8(h, if (is_error) 1 else 0);
    return h;
}

fn validateConfig(cfg: ReplayHubConfig): void! {
    if (cfg.max_events_per_session == 0) return ReplayError.InvalidConfig;
    if (cfg.max_sessions_per_tenant == 0) return ReplayError.InvalidConfig;
    if (cfg.max_payload_bytes == 0) return ReplayError.InvalidConfig;
    if (cfg.max_archive_bytes < SRP_HEADER_SIZE) return ReplayError.InvalidConfig;
    if (cfg.zstd_level < 1 || cfg.zstd_level > 22) return ReplayError.InvalidZstdLevel;
}

fn signedDeltaU64(candidate: u64, baseline: u64): i64 {
    if (candidate >= baseline) {
        const diff = candidate - baseline;
        if (diff > 0x7fff_ffff_ffff_ffff) return 0x7fff_ffff_ffff_ffff;
        return diff as i64;
    } else {
        const diff = baseline - candidate;
        if (diff > 0x7fff_ffff_ffff_ffff) return -0x7fff_ffff_ffff_ffff;
        return -(diff as i64);
    }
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

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch {
            return ReplayError.OutOfMemory;
        };
    }

    fn writeU16(*_, v: u16): void! {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch {
            return ReplayError.OutOfMemory;
        };
    }

    fn writeU32(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch {
            return ReplayError.OutOfMemory;
        };
    }

    fn writeU64(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch {
            return ReplayError.OutOfMemory;
        };
    }

    fn writeBytes32(*_, s: []const u8): void! {
        if (s.len > 0xffff_ffff) return ReplayError.InvalidArchive;
        _.writeU32(s.len as u32)?;
        if (s.len > 0) {
            _.buf.appendSlice(s) catch {
                return ReplayError.OutOfMemory;
            };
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

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return ReplayError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16(*_): u16! {
        if (_.pos + 2 > _.data.len) return ReplayError.InvalidArchive;
        const v = std.mem.readInt(u16, _.data[_.pos..][0..2], .little);
        _.pos += 2;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return ReplayError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos..][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return ReplayError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos..][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readBytes32(*_): []const u8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return ReplayError.InvalidArchive;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }
}

fn appendStr(alloc: std.mem.Allocator, out: *OwnedBytes, s: []const u8): void! {
    * = alloc;
    out.appendSlice(s) catch {
        return ReplayError.OutOfMemory;
    };
}

fn appendU64(alloc: std.mem.Allocator, out: *OwnedBytes, v: u64): void! {
    let tmp: [32]u8 = undefined;
    let idx: usize = tmp.len;
    let n: u64 = v;
    if (n == 0) {
        idx -= 1;
        tmp[idx] = '0';
    } else {
        while (n > 0) {
            idx -= 1;
            tmp[idx] = ('0' as u8) + ((n % 10) as u8);
            n /= 10;
        }
    }
    appendStr(alloc, out, tmp[idx..])?;
}

fn appendSignedI64(alloc: std.mem.Allocator, out: *OwnedBytes, v: i64): void! {
    if (v > 0) {
        appendStr(alloc, out, "+")?;
        appendU64(alloc, out, v as u64)?;
    } else if (v < 0) {
        appendStr(alloc, out, "-")?;
        appendU64(alloc, out, (-v) as u64)?;
    } else {
        appendStr(alloc, out, "0")?;
    }
}

fn appendHexU64(alloc: std.mem.Allocator, out: *OwnedBytes, v: u64): void! {
    const hex_chars = "0123456789abcdef";
    let tmp: [18]u8 = undefined;
    tmp[0] = '0';
    tmp[1] = 'x';
    let i: usize = 0;
    while (i < 16) {
        const shift: u6 = ((15 - i) * 4) as u6;
        const nibble: usize = ((v >> shift) & 0xf) as usize;
        tmp[2 + i] = hex_chars[nibble];
        i += 1;
    }
    appendStr(alloc, out, &tmp)?;
}

// ============================================================================
// 3. Internal Owned Event & Session Structures
// ============================================================================

struct FlightEvent {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.model);
        freeSlice(alloc, _.tool_name);
        freeSlice(alloc, _.payload);
        freeSlice(alloc, _.guardrail_rule);
    }

    fn clone(alloc: std.mem.Allocator): FlightEvent! {
        const model = dupSlice(alloc, _.model)?;
        errdefer freeSlice(alloc, model);
        const tool_name = dupSlice(alloc, _.tool_name)?;
        errdefer freeSlice(alloc, tool_name);
        const payload = dupSlice(alloc, _.payload)?;
        errdefer freeSlice(alloc, payload);
        const guardrail_rule = dupSlice(alloc, _.guardrail_rule)?;
        return FlightEvent {
            seq: _.seq,
            kind: _.kind,
            timestamp_ms: _.timestamp_ms,
            parent_seq: _.parent_seq,
            model: model,
            tool_name: tool_name,
            payload: payload,
            args_hash: _.args_hash,
            checkpoint_hash: _.checkpoint_hash,
            input_tokens: _.input_tokens,
            output_tokens: _.output_tokens,
            cost_micros: _.cost_micros,
            duration_ms: _.duration_ms,
            guardrail_action: _.guardrail_action,
            guardrail_rule: guardrail_rule,
            error_code: _.error_code,
            is_error: _.is_error,
            event_hash: _.event_hash,
        };
    }

    fn toView(): EventView {
        return EventView {
            seq: _.seq,
            kind: _.kind,
            timestamp_ms: _.timestamp_ms,
            parent_seq: _.parent_seq,
            model: _.model,
            tool_name: _.tool_name,
            payload: _.payload,
            args_hash: _.args_hash,
            checkpoint_hash: _.checkpoint_hash,
            input_tokens: _.input_tokens,
            output_tokens: _.output_tokens,
            cost_micros: _.cost_micros,
            duration_ms: _.duration_ms,
            guardrail_action: _.guardrail_action,
            guardrail_rule: _.guardrail_rule,
            error_code: _.error_code,
            is_error: _.is_error,
            event_hash: _.event_hash,
        };
    }
}

struct SessionRecord {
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
    events: ManagedVec<FlightEvent>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.tenant_id);
        freeSlice(alloc, _.session_id);
        freeSlice(alloc, _.parent_session_id);
        let i: usize = 0;
        while (i < _.events.items.len) {
            _.events.items[i].deinit(alloc);
            i += 1;
        }
        _.events.deinit();
    }

    fn applyEventCounters(*_, ev: FlightEvent) {
        switch (ev.kind) {
            .UserInput => { _.user_input_count += 1; },
            .LlmRequest => { _.llm_request_count += 1; },
            .LlmResponse => { _.llm_response_count += 1; },
            .ToolCall => { _.tool_call_count += 1; },
            .ToolResult => { _.tool_result_count += 1; },
            .GuardrailDecision => {
                _.guardrail_decision_count += 1;
                if (ev.guardrail_action == .Block) {
                    _.guardrail_block_count += 1;
                }
            },
            .MemoryCheckpoint => {
                _.checkpoint_count += 1;
                _.last_checkpoint_hash = ev.checkpoint_hash;
            },
            .ErrorEvent => {
                _.error_count += 1;
            },
            .SessionEnd => {
                if (ev.is_error || ev.error_code != 0) {
                    _.status = .Failed;
                } else {
                    _.status = .Completed;
                }
            },
        }
        if (ev.is_error && ev.kind != .ErrorEvent) {
            _.error_count += 1;
        }
        _.total_input_tokens += ev.input_tokens;
        _.total_output_tokens += ev.output_tokens;
        _.total_cost_micros += ev.cost_micros;
        _.total_duration_ms += ev.duration_ms;
        if (ev.timestamp_ms > _.updated_at_ms) {
            _.updated_at_ms = ev.timestamp_ms;
        }
        _.chain_hash = ev.event_hash;
    }

    fn summary(): SessionSummary {
        return SessionSummary {
            tenant_id: _.tenant_id,
            session_id: _.session_id,
            parent_session_id: _.parent_session_id,
            forked_from_seq: _.forked_from_seq,
            status: _.status,
            created_at_ms: _.created_at_ms,
            updated_at_ms: _.updated_at_ms,
            event_count: _.events.items.len,
            user_input_count: _.user_input_count,
            llm_request_count: _.llm_request_count,
            llm_response_count: _.llm_response_count,
            tool_call_count: _.tool_call_count,
            tool_result_count: _.tool_result_count,
            guardrail_decision_count: _.guardrail_decision_count,
            guardrail_block_count: _.guardrail_block_count,
            checkpoint_count: _.checkpoint_count,
            error_count: _.error_count,
            total_input_tokens: _.total_input_tokens,
            total_output_tokens: _.total_output_tokens,
            total_cost_micros: _.total_cost_micros,
            total_duration_ms: _.total_duration_ms,
            last_checkpoint_hash: _.last_checkpoint_hash,
            chain_hash: _.chain_hash,
        };
    }

    fn verifyHashChain(): bool {
        let prev_hash: u64 = FNV_OFFSET_BASIS;
        let i: usize = 0;
        while (i < _.events.items.len) {
            const ev = _.events.items[i];
            const expected_seq: u64 = (i as u64) + 1;
            if (ev.seq != expected_seq) return false;
            const h = computeEventHash(
                prev_hash,
                ev.seq,
                ev.kind,
                ev.timestamp_ms,
                ev.parent_seq,
                ev.model,
                ev.tool_name,
                ev.payload,
                ev.args_hash,
                ev.checkpoint_hash,
                ev.input_tokens,
                ev.output_tokens,
                ev.cost_micros,
                ev.duration_ms,
                ev.guardrail_action,
                ev.guardrail_rule,
                ev.error_code,
                ev.is_error,
            );
            if (h != ev.event_hash) return false;
            prev_hash = h;
            i += 1;
        }
        if (_.events.items.len == 0) {
            return _.chain_hash == FNV_OFFSET_BASIS;
        }
        return _.chain_hash == prev_hash;
    }
}

// ============================================================================
// 4. Archive Header Inspection (Zero-Allocation)
// ============================================================================

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < SRP_HEADER_SIZE) return ReplayError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], SRP_MAGIC)) return ReplayError.InvalidArchive;

    const version = archive[4];
    if (version != SRP_VERSION) return ReplayError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & SRP_FLAG_ZSTD) == 0) return ReplayError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const comp_size = std.mem.readInt(u32, archive[12..16], .little);
    const session_count = std.mem.readInt(u16, archive[16..18], .little);
    const tenant_count = std.mem.readInt(u16, archive[18..20], .little);
    const raw_hash = std.mem.readInt(u64, archive[20..28], .little);
    const comp_hash = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != SRP_HEADER_SIZE + (comp_size as usize)) {
        return ReplayError.InvalidArchive;
    }
    const payload = archive[SRP_HEADER_SIZE..];
    if (fnv1a64(payload) != comp_hash) {
        return ReplayError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: comp_size,
        session_count: session_count,
        tenant_count: tenant_count,
        raw_fnv1a64: raw_hash,
        comp_fnv1a64: comp_hash,
    };
}

// ============================================================================
// 5. Time-Travel Replay Cursor (`ReplayCursor`)
// ============================================================================

pub struct ReplayCursor {
    alloc: std.mem.Allocator,
    released: bool,
    tenant_id: []u8,
    session_id: []u8,
    events: ManagedVec<FlightEvent>,
    // Position: 0 means before first event (rewound); 1..events.len means at that 1-based seq.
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

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        if (_.released) return;
        freeSlice(_.alloc, _.tenant_id);
        freeSlice(_.alloc, _.session_id);
        let i: usize = 0;
        while (i < _.events.items.len) {
            _.events.items[i].deinit(_.alloc);
            i += 1;
        }
        _.events.deinit();
        _.released = true;
    }

    pub fn tenantId(): []const u8 {
        return _.tenant_id;
    }

    pub fn sessionId(): []const u8 {
        return _.session_id;
    }

    pub fn currentSeq(): u64 {
        return _.pos as u64;
    }

    pub fn totalEvents(): usize {
        return _.events.items.len;
    }

    pub fn isAtStart(): bool {
        return _.pos == 0;
    }

    pub fn isAtEnd(): bool {
        return _.pos == _.events.items.len;
    }

    pub fn currentEvent(): EventView? {
        if (_.pos == 0 || _.pos > _.events.items.len) return null;
        return _.events.items[_.pos - 1].toView();
    }

    fn resetCounters(*_) {
        _.cumulative_input_tokens = 0;
        _.cumulative_output_tokens = 0;
        _.cumulative_cost_micros = 0;
        _.cumulative_duration_ms = 0;
        _.llm_turns = 0;
        _.tool_calls = 0;
        _.tool_results = 0;
        _.guardrail_decisions = 0;
        _.guardrail_blocks = 0;
        _.checkpoint_count = 0;
        _.error_count = 0;
        _.last_checkpoint_hash = 0;
    }

    fn applyEvent(*_, ev: FlightEvent) {
        _.cumulative_input_tokens += ev.input_tokens;
        _.cumulative_output_tokens += ev.output_tokens;
        _.cumulative_cost_micros += ev.cost_micros;
        _.cumulative_duration_ms += ev.duration_ms;
        switch (ev.kind) {
            .LlmResponse => { _.llm_turns += 1; },
            .ToolCall => { _.tool_calls += 1; },
            .ToolResult => { _.tool_results += 1; },
            .GuardrailDecision => {
                _.guardrail_decisions += 1;
                if (ev.guardrail_action == .Block) {
                    _.guardrail_blocks += 1;
                }
            },
            .MemoryCheckpoint => {
                _.checkpoint_count += 1;
                _.last_checkpoint_hash = ev.checkpoint_hash;
            },
            .ErrorEvent => {
                _.error_count += 1;
            },
            else => {},
        }
        if (ev.is_error && ev.kind != .ErrorEvent) {
            _.error_count += 1;
        }
    }

    fn recomputeUpTo(*_, target_pos: usize) {
        _.resetCounters();
        let i: usize = 0;
        while (i < target_pos) {
            _.applyEvent(_.events.items[i]);
            i += 1;
        }
        _.pos = target_pos;
    }

    pub fn rewind(*_) {
        _.resetCounters();
        _.pos = 0;
    }

    pub fn stepForward(*_): EventView? {
        if (_.pos >= _.events.items.len) return null;
        const ev = _.events.items[_.pos];
        _.applyEvent(ev);
        _.pos += 1;
        return ev.toView();
    }

    pub fn stepBackward(*_): EventView? {
        if (_.pos == 0) return null;
        const next_pos = _.pos - 1;
        _.recomputeUpTo(next_pos);
        if (next_pos == 0) return null;
        return _.events.items[next_pos - 1].toView();
    }

    pub fn seekTo(*_, target_seq: u64): (EventView?)! {
        const target_pos = target_seq as usize;
        if (target_pos > _.events.items.len) {
            return ReplayError.CursorOutOfBounds;
        }
        if (target_pos == _.pos) {
            return _.currentEvent();
        }
        if (target_pos > _.pos) {
            let i = _.pos;
            while (i < target_pos) {
                _.applyEvent(_.events.items[i]);
                i += 1;
            }
            _.pos = target_pos;
        } else {
            _.recomputeUpTo(target_pos);
        }
        return _.currentEvent();
    }

    pub fn snapshotState(out_alloc: std.mem.Allocator): ReplayStateSnapshot! {
        let summaries = ManagedVec<ToolCallSummary>.init(out_alloc);
        errdefer {
            let k: usize = 0;
            while (k < summaries.items.len) {
                freeSlice(out_alloc, summaries.items[k].tool_name);
                k += 1;
            }
            summaries.deinit();
        }

        let i: usize = 0;
        while (i < _.pos) {
            const ev = _.events.items[i];
            if ((ev.kind == .ToolCall || ev.kind == .ToolResult) && ev.tool_name.len > 0) {
                let found_idx: usize? = null;
                let j: usize = 0;
                while (j < summaries.items.len) {
                    if (std.mem.eql(u8, summaries.items[j].tool_name, ev.tool_name)) {
                        found_idx = j;
                        break;
                    }
                    j += 1;
                }
                if (idx := found_idx) {
                    if (ev.kind == .ToolCall) {
                        summaries.items[idx].call_count += 1;
                        summaries.items[idx].last_args_hash = ev.args_hash;
                    } else {
                        summaries.items[idx].result_count += 1;
                        summaries.items[idx].total_duration_ms += ev.duration_ms;
                        if (ev.is_error || ev.error_code != 0) {
                            summaries.items[idx].error_count += 1;
                        }
                    }
                } else {
                    const name_copy = dupSlice(out_alloc, ev.tool_name)?;
                    errdefer freeSlice(out_alloc, name_copy);
                    let entry = ToolCallSummary {
                        tool_name: name_copy,
                        call_count: if (ev.kind == .ToolCall) 1 else 0,
                        result_count: if (ev.kind == .ToolResult) 1 else 0,
                        error_count: if (ev.kind == .ToolResult && (ev.is_error || ev.error_code != 0)) 1 else 0,
                        total_duration_ms: if (ev.kind == .ToolResult) ev.duration_ms else 0,
                        last_args_hash: if (ev.kind == .ToolCall) ev.args_hash else 0,
                    };
                    summaries.push(entry) catch {
                        return ReplayError.OutOfMemory;
                    };
                }
            }
            i += 1;
        }

        const has_last = _.pos > 0;
        const last_kind: EventKind = if (has_last) _.events.items[_.pos - 1].kind else .UserInput;

        const snap = ReplayStateSnapshot {
            alloc: out_alloc,
            released: false,
            current_seq: _.pos as u64,
            total_events: _.events.items.len,
            cumulative_input_tokens: _.cumulative_input_tokens,
            cumulative_output_tokens: _.cumulative_output_tokens,
            cumulative_cost_micros: _.cumulative_cost_micros,
            cumulative_duration_ms: _.cumulative_duration_ms,
            llm_turns: _.llm_turns,
            tool_calls: _.tool_calls,
            tool_results: _.tool_results,
            guardrail_decisions: _.guardrail_decisions,
            guardrail_blocks: _.guardrail_blocks,
            checkpoint_count: _.checkpoint_count,
            error_count: _.error_count,
            last_checkpoint_hash: _.last_checkpoint_hash,
            has_last_event: has_last,
            last_event_kind: last_kind,
            tool_summaries: summaries,
        };
        summaries = ManagedVec<ToolCallSummary>.init(out_alloc);
        return snap;
    }
}

// ============================================================================
// 6. Offline Deterministic Tool Stub (`DeterministicStub`)
// ============================================================================

struct StubEntry {
    call_seq: u64,
    result_seq: u64,
    tool_name: []u8,
    args_hash: u64,
    result_payload: []u8,
    duration_ms: u64,
    is_error: bool,
    error_code: u32,
    consumed: bool,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.tool_name);
        freeSlice(alloc, _.result_payload);
    }
}

pub struct DeterministicStub {
    alloc: std.mem.Allocator,
    released: bool,
    mode: StubMatchMode,
    entries: ManagedVec<StubEntry>,
    exact_hits: u64,
    relaxed_hits: u64,
    drift_warnings: u64,
    misses: u64,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        if (_.released) return;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.alloc);
            i += 1;
        }
        _.entries.deinit();
        _.released = true;
    }

    pub fn modeValue(): StubMatchMode {
        return _.mode;
    }

    pub fn setMode(*_, new_mode: StubMatchMode) {
        _.mode = new_mode;
    }

    pub fn reset(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].consumed = false;
            i += 1;
        }
        _.exact_hits = 0;
        _.relaxed_hits = 0;
        _.drift_warnings = 0;
        _.misses = 0;
    }

    pub fn stats(): StubStats {
        let rem: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (!_.entries.items[i].consumed) rem += 1;
            i += 1;
        }
        return StubStats {
            total_entries: _.entries.items.len,
            exact_hits: _.exact_hits,
            relaxed_hits: _.relaxed_hits,
            drift_warnings: _.drift_warnings,
            misses: _.misses,
            remaining_entries: rem,
        };
    }

    pub fn invoke(*_, tool_name: []const u8, args_payload: []const u8): StubInvocationResult! {
        const args_hash = fnv1a64(args_payload);
        return _.invokeWithHash(tool_name, args_hash);
    }

    pub fn invokeWithHash(*_, tool_name: []const u8, args_hash: u64): StubInvocationResult! {
        if (tool_name.len == 0) return ReplayError.EmptyToolName;

        // Pass 1: exact unconsumed (tool_name, args_hash)
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (!e.consumed && e.args_hash == args_hash && std.mem.eql(u8, e.tool_name, tool_name)) {
                _.entries.items[i].consumed = true;
                _.exact_hits += 1;
                return StubInvocationResult {
                    call_seq: e.call_seq,
                    result_seq: e.result_seq,
                    tool_name: e.tool_name,
                    result_payload: e.result_payload,
                    duration_ms: e.duration_ms,
                    is_error: e.is_error,
                    error_code: e.error_code,
                    args_drifted: false,
                    expected_args_hash: e.args_hash,
                    actual_args_hash: args_hash,
                };
            }
            i += 1;
        }

        // Pass 2: check if there is an unconsumed entry with same tool_name (parameter drift!)
        let j: usize = 0;
        while (j < _.entries.items.len) {
            const e = _.entries.items[j];
            if (!e.consumed && std.mem.eql(u8, e.tool_name, tool_name)) {
                _.drift_warnings += 1;
                if (_.mode == .Strict) {
                    return ReplayError.StubArgsDrift;
                }
                _.entries.items[j].consumed = true;
                _.relaxed_hits += 1;
                return StubInvocationResult {
                    call_seq: e.call_seq,
                    result_seq: e.result_seq,
                    tool_name: e.tool_name,
                    result_payload: e.result_payload,
                    duration_ms: e.duration_ms,
                    is_error: e.is_error,
                    error_code: e.error_code,
                    args_drifted: true,
                    expected_args_hash: e.args_hash,
                    actual_args_hash: args_hash,
                };
            }
            j += 1;
        }

        // Pass 3: check if an already-consumed exact match exists (idempotent replay retry)
        let k: usize = 0;
        while (k < _.entries.items.len) {
            const e = _.entries.items[k];
            if (e.consumed && e.args_hash == args_hash && std.mem.eql(u8, e.tool_name, tool_name)) {
                _.exact_hits += 1;
                return StubInvocationResult {
                    call_seq: e.call_seq,
                    result_seq: e.result_seq,
                    tool_name: e.tool_name,
                    result_payload: e.result_payload,
                    duration_ms: e.duration_ms,
                    is_error: e.is_error,
                    error_code: e.error_code,
                    args_drifted: false,
                    expected_args_hash: e.args_hash,
                    actual_args_hash: args_hash,
                };
            }
            k += 1;
        }

        _.misses += 1;
        return ReplayError.StubNotFound;
    }
}

// ============================================================================
// 7. Multi-Tenant Flight Recorder (`FlightRecorder` / `ReplayHub`)
// ============================================================================

pub struct FlightRecorder {
    alloc: std.mem.Allocator,
    config: ReplayHubConfig,
    released: bool,
    sessions: ManagedVec<SessionRecord>,

    pub static fn init(alloc: std.mem.Allocator): FlightRecorder {
        return FlightRecorder {
            alloc: alloc,
            config: ReplayHubConfig {},
            released: false,
            sessions: ManagedVec<SessionRecord>.init(alloc),
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, cfg: ReplayHubConfig): FlightRecorder! {
        validateConfig(cfg)?;
        return FlightRecorder {
            alloc: alloc,
            config: cfg,
            released: false,
            sessions: ManagedVec<SessionRecord>.init(alloc),
        };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.clearSessions();
        _.sessions.deinit();
        _.released = true;
    }

    fn clearSessions(*_) {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            _.sessions.items[i].deinit(_.alloc);
            i += 1;
        }
        _.sessions.clearRetainingCapacity();
    }

    pub fn getConfig(): ReplayHubConfig {
        return _.config;
    }

    pub fn totalSessionCount(): usize {
        return _.sessions.items.len;
    }

    pub fn totalEventCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            total += _.sessions.items[i].events.items.len;
            i += 1;
        }
        return total;
    }

    fn findSessionIndex(tenant_id: []const u8, session_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            const s = _.sessions.items[i];
            if (std.mem.eql(u8, s.tenant_id, tenant_id) && std.mem.eql(u8, s.session_id, session_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn countTenantSessions(tenant_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            if (std.mem.eql(u8, _.sessions.items[i].tenant_id, tenant_id)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn startSession(*_, tenant_id: []const u8, session_id: []const u8, created_at_ms: u64): void! {
        if (tenant_id.len == 0) return ReplayError.EmptyTenantId;
        if (session_id.len == 0) return ReplayError.EmptySessionId;
        if (_.findSessionIndex(tenant_id, session_id) != null) {
            return ReplayError.SessionAlreadyExists;
        }
        if (_.countTenantSessions(tenant_id) >= _.config.max_sessions_per_tenant) {
            return ReplayError.SessionCapacityExceeded;
        }

        const t_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer freeSlice(_.alloc, t_copy);
        const s_copy = dupSlice(_.alloc, session_id)?;
        errdefer freeSlice(_.alloc, s_copy);
        const p_copy = dupSlice(_.alloc, "")?;
        errdefer freeSlice(_.alloc, p_copy);

        const rec = SessionRecord {
            tenant_id: t_copy,
            session_id: s_copy,
            parent_session_id: p_copy,
            forked_from_seq: 0,
            status: .Active,
            created_at_ms: created_at_ms,
            updated_at_ms: created_at_ms,
            user_input_count: 0,
            llm_request_count: 0,
            llm_response_count: 0,
            tool_call_count: 0,
            tool_result_count: 0,
            guardrail_decision_count: 0,
            guardrail_block_count: 0,
            checkpoint_count: 0,
            error_count: 0,
            total_input_tokens: 0,
            total_output_tokens: 0,
            total_cost_micros: 0,
            total_duration_ms: 0,
            last_checkpoint_hash: 0,
            chain_hash: FNV_OFFSET_BASIS,
            events: ManagedVec<FlightEvent>.init(_.alloc),
        };

        _.sessions.push(rec) catch {
            return ReplayError.OutOfMemory;
        };
    }

    pub fn recordEvent(*_, tenant_id: []const u8, session_id: []const u8, input: EventInput): u64! {
        if (tenant_id.len == 0) return ReplayError.EmptyTenantId;
        if (session_id.len == 0) return ReplayError.EmptySessionId;

        const idx = _.findSessionIndex(tenant_id, session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        const sess = &_.sessions.items[idx];
        if (sess.status == .Completed || sess.status == .Failed) {
            return ReplayError.SessionClosed;
        }
        if (sess.events.items.len >= _.config.max_events_per_session) {
            return ReplayError.EventCapacityExceeded;
        }
        if (input.payload.len > _.config.max_payload_bytes) {
            return ReplayError.PayloadTooLarge;
        }
        if ((input.kind == .ToolCall || input.kind == .ToolResult) && input.tool_name.len == 0) {
            return ReplayError.EmptyToolName;
        }

        const next_seq: u64 = (sess.events.items.len as u64) + 1;
        if (input.parent_seq != NO_PARENT_SEQ && input.parent_seq >= next_seq) {
            return ReplayError.InvalidSequence;
        }

        let resolved_args_hash = input.args_hash;
        if (resolved_args_hash == 0 && input.kind == .ToolCall && input.payload.len > 0) {
            resolved_args_hash = fnv1a64(input.payload);
        }

        let resolved_cp_hash = input.checkpoint_hash;
        if (resolved_cp_hash == 0 && input.kind == .MemoryCheckpoint && input.payload.len > 0) {
            resolved_cp_hash = fnv1a64(input.payload);
        }

        const model_copy = dupSlice(_.alloc, input.model)?;
        errdefer freeSlice(_.alloc, model_copy);
        const tool_copy = dupSlice(_.alloc, input.tool_name)?;
        errdefer freeSlice(_.alloc, tool_copy);
        const payload_copy = dupSlice(_.alloc, input.payload)?;
        errdefer freeSlice(_.alloc, payload_copy);
        const rule_copy = dupSlice(_.alloc, input.guardrail_rule)?;
        errdefer freeSlice(_.alloc, rule_copy);

        const ev_hash = computeEventHash(
            sess.chain_hash,
            next_seq,
            input.kind,
            input.timestamp_ms,
            input.parent_seq,
            model_copy,
            tool_copy,
            payload_copy,
            resolved_args_hash,
            resolved_cp_hash,
            input.input_tokens,
            input.output_tokens,
            input.cost_micros,
            input.duration_ms,
            input.guardrail_action,
            rule_copy,
            input.error_code,
            input.is_error,
        );

        const ev = FlightEvent {
            seq: next_seq,
            kind: input.kind,
            timestamp_ms: input.timestamp_ms,
            parent_seq: input.parent_seq,
            model: model_copy,
            tool_name: tool_copy,
            payload: payload_copy,
            args_hash: resolved_args_hash,
            checkpoint_hash: resolved_cp_hash,
            input_tokens: input.input_tokens,
            output_tokens: input.output_tokens,
            cost_micros: input.cost_micros,
            duration_ms: input.duration_ms,
            guardrail_action: input.guardrail_action,
            guardrail_rule: rule_copy,
            error_code: input.error_code,
            is_error: input.is_error,
            event_hash: ev_hash,
        };

        sess.events.push(ev) catch {
            return ReplayError.OutOfMemory;
        };
        sess.applyEventCounters(ev);
        return next_seq;
    }

    pub fn recordUserInput(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        timestamp_ms: u64,
        content: []const u8,
    ): u64! {
        return _.recordEvent(tenant_id, session_id, EventInput {
            kind: .UserInput,
            timestamp_ms: timestamp_ms,
            payload: content,
        });
    }

    pub fn recordLlmResponse(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        timestamp_ms: u64,
        parent_seq: u64,
        model: []const u8,
        payload: []const u8,
        input_tokens: u64,
        output_tokens: u64,
        cost_micros: u64,
        duration_ms: u64,
    ): u64! {
        return _.recordEvent(tenant_id, session_id, EventInput {
            kind: .LlmResponse,
            timestamp_ms: timestamp_ms,
            parent_seq: parent_seq,
            model: model,
            payload: payload,
            input_tokens: input_tokens,
            output_tokens: output_tokens,
            cost_micros: cost_micros,
            duration_ms: duration_ms,
        });
    }

    pub fn recordToolCall(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        timestamp_ms: u64,
        parent_seq: u64,
        tool_name: []const u8,
        args_json: []const u8,
    ): u64! {
        return _.recordEvent(tenant_id, session_id, EventInput {
            kind: .ToolCall,
            timestamp_ms: timestamp_ms,
            parent_seq: parent_seq,
            tool_name: tool_name,
            payload: args_json,
            args_hash: fnv1a64(args_json),
        });
    }

    pub fn recordToolResult(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        timestamp_ms: u64,
        call_seq: u64,
        tool_name: []const u8,
        result_payload: []const u8,
        duration_ms: u64,
        is_error: bool,
        error_code: u32,
    ): u64! {
        return _.recordEvent(tenant_id, session_id, EventInput {
            kind: .ToolResult,
            timestamp_ms: timestamp_ms,
            parent_seq: call_seq,
            tool_name: tool_name,
            payload: result_payload,
            duration_ms: duration_ms,
            is_error: is_error,
            error_code: error_code,
        });
    }

    pub fn recordGuardrail(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        timestamp_ms: u64,
        parent_seq: u64,
        action: GuardrailAction,
        rule_name: []const u8,
        detail: []const u8,
    ): u64! {
        return _.recordEvent(tenant_id, session_id, EventInput {
            kind: .GuardrailDecision,
            timestamp_ms: timestamp_ms,
            parent_seq: parent_seq,
            guardrail_action: action,
            guardrail_rule: rule_name,
            payload: detail,
        });
    }

    pub fn recordMemoryCheckpoint(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        timestamp_ms: u64,
        parent_seq: u64,
        state_summary: []const u8,
        checkpoint_hash: u64,
    ): u64! {
        return _.recordEvent(tenant_id, session_id, EventInput {
            kind: .MemoryCheckpoint,
            timestamp_ms: timestamp_ms,
            parent_seq: parent_seq,
            payload: state_summary,
            checkpoint_hash: checkpoint_hash,
        });
    }

    pub fn endSession(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        timestamp_ms: u64,
        failed: bool,
        reason: []const u8,
    ): u64! {
        return _.recordEvent(tenant_id, session_id, EventInput {
            kind: .SessionEnd,
            timestamp_ms: timestamp_ms,
            payload: reason,
            is_error: failed,
            error_code: if (failed) 1 else 0,
        });
    }

    pub fn getSessionSummary(tenant_id: []const u8, session_id: []const u8): SessionSummary! {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        return _.sessions.items[idx].summary();
    }

    pub fn getEventView(tenant_id: []const u8, session_id: []const u8, seq: u64): EventView! {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        const sess = _.sessions.items[idx];
        if (seq == 0 || (seq as usize) > sess.events.items.len) {
            return ReplayError.InvalidSequence;
        }
        return sess.events.items[(seq as usize) - 1].toView();
    }

    pub fn verifySessionChain(tenant_id: []const u8, session_id: []const u8): bool! {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        return _.sessions.items[idx].verifyHashChain();
    }

    pub fn deleteSession(*_, tenant_id: []const u8, session_id: []const u8): void! {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        _.sessions.items[idx].deinit(_.alloc);
        * = _.sessions.orderedRemove(idx);
    }

    pub fn getTenantStats(tenant_id: []const u8): TenantStats {
        let stats = TenantStats {
            session_count: 0,
            active_session_count: 0,
            completed_session_count: 0,
            failed_session_count: 0,
            forked_session_count: 0,
            total_events: 0,
            total_input_tokens: 0,
            total_output_tokens: 0,
            total_cost_micros: 0,
            total_duration_ms: 0,
            total_tool_calls: 0,
            total_guardrail_blocks: 0,
            total_errors: 0,
        };
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            const s = _.sessions.items[i];
            if (std.mem.eql(u8, s.tenant_id, tenant_id)) {
                stats.session_count += 1;
                switch (s.status) {
                    .Active => { stats.active_session_count += 1; },
                    .Completed => { stats.completed_session_count += 1; },
                    .Failed => { stats.failed_session_count += 1; },
                    .Forked => { stats.forked_session_count += 1; },
                }
                if (s.forked_from_seq > 0 && s.status != .Forked) {
                    stats.forked_session_count += 1;
                }
                stats.total_events += s.events.items.len;
                stats.total_input_tokens += s.total_input_tokens;
                stats.total_output_tokens += s.total_output_tokens;
                stats.total_cost_micros += s.total_cost_micros;
                stats.total_duration_ms += s.total_duration_ms;
                stats.total_tool_calls += s.tool_call_count as u64;
                stats.total_guardrail_blocks += s.guardrail_block_count as u64;
                stats.total_errors += s.error_count as u64;
            }
            i += 1;
        }
        return stats;
    }

    // ------------------------------------------------------------------------
    // Time-Travel Cursor & Deterministic Tool Stub Builders
    // ------------------------------------------------------------------------

    pub fn openCursor(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id: []const u8,
    ): ReplayCursor! {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        const sess = _.sessions.items[idx];

        const t_copy = dupSlice(out_alloc, sess.tenant_id)?;
        errdefer freeSlice(out_alloc, t_copy);
        const s_copy = dupSlice(out_alloc, sess.session_id)?;
        errdefer freeSlice(out_alloc, s_copy);

        let cloned = ManagedVec<FlightEvent>.init(out_alloc);
        errdefer {
            let k: usize = 0;
            while (k < cloned.items.len) {
                cloned.items[k].deinit(out_alloc);
                k += 1;
            }
            cloned.deinit();
        }

        let i: usize = 0;
        while (i < sess.events.items.len) {
            let ev_copy = sess.events.items[i].clone(out_alloc)?;
            errdefer ev_copy.deinit(out_alloc);
            cloned.push(ev_copy) catch {
                return ReplayError.OutOfMemory;
            };
            i += 1;
        }

        const cur = ReplayCursor {
            alloc: out_alloc,
            released: false,
            tenant_id: t_copy,
            session_id: s_copy,
            events: cloned,
            pos: 0,
            cumulative_input_tokens: 0,
            cumulative_output_tokens: 0,
            cumulative_cost_micros: 0,
            cumulative_duration_ms: 0,
            llm_turns: 0,
            tool_calls: 0,
            tool_results: 0,
            guardrail_decisions: 0,
            guardrail_blocks: 0,
            checkpoint_count: 0,
            error_count: 0,
            last_checkpoint_hash: 0,
        };
        cloned = ManagedVec<FlightEvent>.init(out_alloc);
        return cur;
    }

    pub fn buildDeterministicStub(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id: []const u8,
        mode: StubMatchMode,
    ): DeterministicStub! {
        const idx = _.findSessionIndex(tenant_id, session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        const sess = _.sessions.items[idx];

        let entries = ManagedVec<StubEntry>.init(out_alloc);
        errdefer {
            let k: usize = 0;
            while (k < entries.items.len) {
                entries.items[k].deinit(out_alloc);
                k += 1;
            }
            entries.deinit();
        }

        // Track which ToolResult indices have been paired so sequential fallback never double-pairs.
        const n = sess.events.items.len;
        let used_results = unsafe { out_alloc.alloc(bool, n) } catch {
            return ReplayError.OutOfMemory;
        };
        defer {
            unsafe {
                out_alloc.free(used_results);
            }
        }
        let z: usize = 0;
        while (z < n) {
            used_results[z] = false;
            z += 1;
        }

        let i: usize = 0;
        while (i < n) {
            const call_ev = sess.events.items[i];
            if (call_ev.kind == .ToolCall) {
                let matched_idx: usize? = null;

                // Priority 1: match ToolResult whose parent_seq == call_ev.seq
                let j: usize = i + 1;
                while (j < n) {
                    const cand = sess.events.items[j];
                    if (!used_results[j] && cand.kind == .ToolResult && cand.parent_seq == call_ev.seq) {
                        matched_idx = j;
                        break;
                    }
                    j += 1;
                }

                // Priority 2: fallback to next unpaired ToolResult with same tool_name
                if (matched_idx == null) {
                    let m: usize = i + 1;
                    while (m < n) {
                        const cand = sess.events.items[m];
                        if (!used_results[m] && cand.kind == .ToolResult && std.mem.eql(u8, cand.tool_name, call_ev.tool_name)) {
                            matched_idx = m;
                            break;
                        }
                        m += 1;
                    }
                }

                if (res_idx := matched_idx) {
                    used_results[res_idx] = true;
                    const res_ev = sess.events.items[res_idx];
                    const name_copy = dupSlice(out_alloc, call_ev.tool_name)?;
                    errdefer freeSlice(out_alloc, name_copy);
                    const payload_copy = dupSlice(out_alloc, res_ev.payload)?;
                    errdefer freeSlice(out_alloc, payload_copy);

                    const entry = StubEntry {
                        call_seq: call_ev.seq,
                        result_seq: res_ev.seq,
                        tool_name: name_copy,
                        args_hash: call_ev.args_hash,
                        result_payload: payload_copy,
                        duration_ms: res_ev.duration_ms,
                        is_error: res_ev.is_error,
                        error_code: res_ev.error_code,
                        consumed: false,
                    };
                    entries.push(entry) catch {
                        return ReplayError.OutOfMemory;
                    };
                }
            }
            i += 1;
        }

        const stub = DeterministicStub {
            alloc: out_alloc,
            released: false,
            mode: mode,
            entries: entries,
            exact_hits: 0,
            relaxed_hits: 0,
            drift_warnings: 0,
            misses: 0,
        };
        entries = ManagedVec<StubEntry>.init(out_alloc);
        return stub;
    }

    // ------------------------------------------------------------------------
    // Fork-Replay Branching (`forkFromStep`)
    // ------------------------------------------------------------------------

    pub fn forkFromStep(
        *_,
        tenant_id: []const u8,
        source_session_id: []const u8,
        new_session_id: []const u8,
        fork_seq: u64,
        fork_timestamp_ms: u64,
    ): SessionSummary! {
        if (tenant_id.len == 0) return ReplayError.EmptyTenantId;
        if (source_session_id.len == 0 || new_session_id.len == 0) {
            return ReplayError.EmptySessionId;
        }
        const src_idx = _.findSessionIndex(tenant_id, source_session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        if (_.findSessionIndex(tenant_id, new_session_id) != null) {
            return ReplayError.SessionAlreadyExists;
        }
        if (_.countTenantSessions(tenant_id) >= _.config.max_sessions_per_tenant) {
            return ReplayError.SessionCapacityExceeded;
        }

        const src_len = _.sessions.items[src_idx].events.items.len;
        const prefix_len = fork_seq as usize;
        if (prefix_len == 0 || prefix_len > src_len) {
            return ReplayError.InvalidForkStep;
        }

        const t_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer freeSlice(_.alloc, t_copy);
        const s_copy = dupSlice(_.alloc, new_session_id)?;
        errdefer freeSlice(_.alloc, s_copy);
        const p_copy = dupSlice(_.alloc, source_session_id)?;
        errdefer freeSlice(_.alloc, p_copy);

        let rec = SessionRecord {
            tenant_id: t_copy,
            session_id: s_copy,
            parent_session_id: p_copy,
            forked_from_seq: fork_seq,
            status: .Active,
            created_at_ms: fork_timestamp_ms,
            updated_at_ms: fork_timestamp_ms,
            user_input_count: 0,
            llm_request_count: 0,
            llm_response_count: 0,
            tool_call_count: 0,
            tool_result_count: 0,
            guardrail_decision_count: 0,
            guardrail_block_count: 0,
            checkpoint_count: 0,
            error_count: 0,
            total_input_tokens: 0,
            total_output_tokens: 0,
            total_cost_micros: 0,
            total_duration_ms: 0,
            last_checkpoint_hash: 0,
            chain_hash: FNV_OFFSET_BASIS,
            events: ManagedVec<FlightEvent>.init(_.alloc),
        };
        errdefer {
            let k: usize = 0;
            while (k < rec.events.items.len) {
                rec.events.items[k].deinit(_.alloc);
                k += 1;
            }
            rec.events.deinit();
        }

        let i: usize = 0;
        while (i < prefix_len) {
            let ev_copy = _.sessions.items[src_idx].events.items[i].clone(_.alloc)?;
            errdefer ev_copy.deinit(_.alloc);
            rec.events.push(ev_copy) catch {
                return ReplayError.OutOfMemory;
            };
            rec.applyEventCounters(ev_copy);
            // Keep forked branch active even if the prefix ended at a SessionEnd event.
            rec.status = .Active;
            i += 1;
        }

        _.sessions.push(rec) catch {
            return ReplayError.OutOfMemory;
        };
        return _.sessions.items[_.sessions.items.len - 1].summary();
    }

    // ------------------------------------------------------------------------
    // Structured Trajectory Diff
    // ------------------------------------------------------------------------

    pub fn diffTrajectories(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        baseline_session_id: []const u8,
        candidate_session_id: []const u8,
    ): TrajectoryDiffReport! {
        const base_idx = _.findSessionIndex(tenant_id, baseline_session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        const cand_idx = _.findSessionIndex(tenant_id, candidate_session_id) orelse {
            return ReplayError.SessionNotFound;
        };
        return computeTrajectoryDiff(
            out_alloc,
            _.sessions.items[base_idx],
            _.sessions.items[cand_idx],
        );
    }

    // ------------------------------------------------------------------------
    // RFC 8878 Zstd ("SRP1") Flight Archive Export & Atomic Restore
    // ------------------------------------------------------------------------

    fn encodeSessionsToArchive(
        out_alloc: std.mem.Allocator,
        filter_tenant: ([]const u8)?,
    ): []u8! {
        let w = BinWriter.init(_.alloc);
        defer w.deinit();

        // Collect indices to export and count unique tenants
        let export_indices = ManagedVec<usize>.init(_.alloc);

        let unique_tenants = ManagedVec<[]const u8>.init(_.alloc);

        let i: usize = 0;
        while (i < _.sessions.items.len) {
            const s = _.sessions.items[i];
            let include = true;
            if (ft := filter_tenant) {
                include = std.mem.eql(u8, s.tenant_id, ft);
            }
            if (include) {
                export_indices.push(i) catch {
                    return ReplayError.OutOfMemory;
                };
                let seen = false;
                let t: usize = 0;
                while (t < unique_tenants.items.len) {
                    if (std.mem.eql(u8, unique_tenants.items[t], s.tenant_id)) {
                        seen = true;
                        break;
                    }
                    t += 1;
                }
                if (!seen) {
                    unique_tenants.push(s.tenant_id) catch {
                        return ReplayError.OutOfMemory;
                    };
                }
            }
            i += 1;
        }

        if (export_indices.items.len > 0xffff || unique_tenants.items.len > 0xffff) {
            return ReplayError.InvalidArchive;
        }

        // 1. Config
        w.writeU64(_.config.max_events_per_session as u64)?;
        w.writeU64(_.config.max_sessions_per_tenant as u64)?;
        w.writeU64(_.config.max_payload_bytes as u64)?;
        w.writeU32(_.config.zstd_level as u32)?;
        w.writeU64(_.config.max_archive_bytes as u64)?;
        w.writeU8(if (_.config.verify_hash_chain_on_restore) 1 else 0)?;

        // 2. Sessions & Events
        w.writeU32(export_indices.items.len as u32)?;
        let si: usize = 0;
        while (si < export_indices.items.len) {
            const s = _.sessions.items[export_indices.items[si]];
            w.writeBytes32(s.tenant_id)?;
            w.writeBytes32(s.session_id)?;
            w.writeBytes32(s.parent_session_id)?;
            w.writeU64(s.forked_from_seq)?;
            w.writeU8(s.status.toU8())?;
            w.writeU64(s.created_at_ms)?;
            w.writeU64(s.updated_at_ms)?;
            w.writeU64(s.chain_hash)?;

            w.writeU32(s.events.items.len as u32)?;
            let ei: usize = 0;
            while (ei < s.events.items.len) {
                const ev = s.events.items[ei];
                w.writeU64(ev.seq)?;
                w.writeU8(ev.kind.toU8())?;
                w.writeU64(ev.timestamp_ms)?;
                w.writeU64(ev.parent_seq)?;
                w.writeBytes32(ev.model)?;
                w.writeBytes32(ev.tool_name)?;
                w.writeBytes32(ev.payload)?;
                w.writeU64(ev.args_hash)?;
                w.writeU64(ev.checkpoint_hash)?;
                w.writeU64(ev.input_tokens)?;
                w.writeU64(ev.output_tokens)?;
                w.writeU64(ev.cost_micros)?;
                w.writeU64(ev.duration_ms)?;
                w.writeU8(ev.guardrail_action.toU8())?;
                w.writeBytes32(ev.guardrail_rule)?;
                w.writeU32(ev.error_code)?;
                w.writeU8(if (ev.is_error) 1 else 0)?;
                w.writeU64(ev.event_hash)?;
                ei += 1;
            }
            si += 1;
        }

        const raw = w.buf.items;
        if (raw.len > _.config.max_archive_bytes || raw.len > 0xffff_ffff) {
            return ReplayError.InvalidArchive;
        }

        const raw_hash = fnv1a64(raw);
        const compressed = zstdCompressWithLevel(_.alloc, raw, _.config.zstd_level, true) catch {
            return ReplayError.CompressionFailed;
        };
        defer freeSlice(_.alloc, compressed);

        if (compressed.len > 0xffff_ffff) return ReplayError.CompressionFailed;
        const comp_hash = fnv1a64(compressed);

        let frame = unsafe { out_alloc.alloc(u8, SRP_HEADER_SIZE + compressed.len) } catch {
            return ReplayError.OutOfMemory;
        };
        @memcpy(frame[0..4], SRP_MAGIC);
        frame[4] = SRP_VERSION;
        frame[5] = SRP_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], raw.len as u32, .little);
        std.mem.writeInt(u32, frame[12..16], compressed.len as u32, .little);
        std.mem.writeInt(u16, frame[16..18], export_indices.items.len as u16, .little);
        std.mem.writeInt(u16, frame[18..20], unique_tenants.items.len as u16, .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        @memcpy(frame[SRP_HEADER_SIZE..], compressed);

        return frame;
    }

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.encodeSessionsToArchive(out_alloc, null);
    }

    pub fn exportTenantArchive(tenant_id: []const u8, out_alloc: std.mem.Allocator): []u8! {
        if (tenant_id.len == 0) return ReplayError.EmptyTenantId;
        return _.encodeSessionsToArchive(out_alloc, tenant_id);
    }

    pub fn importArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.config.max_archive_bytes) {
            return ReplayError.InvalidArchive;
        }

        const raw = zstdDecompress(_.alloc, archive[SRP_HEADER_SIZE..], _.config.max_archive_bytes) catch {
            return ReplayError.DecompressionFailed;
        };
        defer freeSlice(_.alloc, raw);

        if (raw.len != (hdr.raw_size as usize)) return ReplayError.InvalidArchive;
        if (fnv1a64(raw) != hdr.raw_fnv1a64) return ReplayError.ChecksumMismatch;

        let rd = BinReader.init(raw);

        // 1. Config
        const new_cfg = ReplayHubConfig {
            max_events_per_session: (rd.readU64()?) as usize,
            max_sessions_per_tenant: (rd.readU64()?) as usize,
            max_payload_bytes: (rd.readU64()?) as usize,
            zstd_level: (rd.readU32()?) as i32,
            max_archive_bytes: (rd.readU64()?) as usize,
            verify_hash_chain_on_restore: (rd.readU8()?) != 0,
        };
        validateConfig(new_cfg)?;

        // 2. Sessions & Events into staging list for atomic swap
        const sess_count = (rd.readU32()?) as usize;
        if (sess_count != (hdr.session_count as usize)) {
            return ReplayError.InvalidArchive;
        }

        let staged = ManagedVec<SessionRecord>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < staged.items.len) {
                staged.items[k].deinit(_.alloc);
                k += 1;
            }
            staged.deinit();
        }

        let total_events_restored: usize = 0;
        let chains_verified: usize = 0;

        let si: usize = 0;
        while (si < sess_count) {
            const t_slice = rd.readBytes32()?;
            const s_slice = rd.readBytes32()?;
            const p_slice = rd.readBytes32()?;
            if (t_slice.len == 0 || s_slice.len == 0) return ReplayError.InvalidArchive;

            const forked_from = rd.readU64()?;
            const status = SessionStatus.fromU8(rd.readU8()?)?;
            const created_at = rd.readU64()?;
            const updated_at = rd.readU64()?;
            const saved_chain_hash = rd.readU64()?;
            const ev_count = (rd.readU32()?) as usize;

            const t_copy = dupSlice(_.alloc, t_slice)?;
            errdefer freeSlice(_.alloc, t_copy);
            const s_copy = dupSlice(_.alloc, s_slice)?;
            errdefer freeSlice(_.alloc, s_copy);
            const p_copy = dupSlice(_.alloc, p_slice)?;
            errdefer freeSlice(_.alloc, p_copy);

            let rec = SessionRecord {
                tenant_id: t_copy,
                session_id: s_copy,
                parent_session_id: p_copy,
                forked_from_seq: forked_from,
                status: status,
                created_at_ms: created_at,
                updated_at_ms: updated_at,
                user_input_count: 0,
                llm_request_count: 0,
                llm_response_count: 0,
                tool_call_count: 0,
                tool_result_count: 0,
                guardrail_decision_count: 0,
                guardrail_block_count: 0,
                checkpoint_count: 0,
                error_count: 0,
                total_input_tokens: 0,
                total_output_tokens: 0,
                total_cost_micros: 0,
                total_duration_ms: 0,
                last_checkpoint_hash: 0,
                chain_hash: FNV_OFFSET_BASIS,
                events: ManagedVec<FlightEvent>.init(_.alloc),
            };
            errdefer {
                let e_i: usize = 0;
                while (e_i < rec.events.items.len) {
                    rec.events.items[e_i].deinit(_.alloc);
                    e_i += 1;
                }
                rec.events.deinit();
            }

            let ei: usize = 0;
            while (ei < ev_count) {
                const seq = rd.readU64()?;
                const kind = EventKind.fromU8(rd.readU8()?)?;
                const ts = rd.readU64()?;
                const parent_seq = rd.readU64()?;
                const model_s = rd.readBytes32()?;
                const tool_s = rd.readBytes32()?;
                const payload_s = rd.readBytes32()?;
                const args_hash = rd.readU64()?;
                const cp_hash = rd.readU64()?;
                const in_tok = rd.readU64()?;
                const out_tok = rd.readU64()?;
                const cost = rd.readU64()?;
                const dur = rd.readU64()?;
                const g_act = GuardrailAction.fromU8(rd.readU8()?)?;
                const g_rule_s = rd.readBytes32()?;
                const err_code = rd.readU32()?;
                const is_err = (rd.readU8()?) != 0;
                const ev_hash = rd.readU64()?;

                const m_copy = dupSlice(_.alloc, model_s)?;
                errdefer freeSlice(_.alloc, m_copy);
                const tn_copy = dupSlice(_.alloc, tool_s)?;
                errdefer freeSlice(_.alloc, tn_copy);
                const pl_copy = dupSlice(_.alloc, payload_s)?;
                errdefer freeSlice(_.alloc, pl_copy);
                const gr_copy = dupSlice(_.alloc, g_rule_s)?;
                errdefer freeSlice(_.alloc, gr_copy);

                const ev = FlightEvent {
                    seq: seq,
                    kind: kind,
                    timestamp_ms: ts,
                    parent_seq: parent_seq,
                    model: m_copy,
                    tool_name: tn_copy,
                    payload: pl_copy,
                    args_hash: args_hash,
                    checkpoint_hash: cp_hash,
                    input_tokens: in_tok,
                    output_tokens: out_tok,
                    cost_micros: cost,
                    duration_ms: dur,
                    guardrail_action: g_act,
                    guardrail_rule: gr_copy,
                    error_code: err_code,
                    is_error: is_err,
                    event_hash: ev_hash,
                };
                rec.events.push(ev) catch {
                    return ReplayError.OutOfMemory;
                };
                rec.applyEventCounters(ev);
                ei += 1;
            }

            // Preserve explicit status & timestamps from header
            rec.status = status;
            rec.created_at_ms = created_at;
            rec.updated_at_ms = updated_at;

            if (rec.chain_hash != saved_chain_hash) {
                return ReplayError.ChecksumMismatch;
            }
            if (new_cfg.verify_hash_chain_on_restore || _.config.verify_hash_chain_on_restore) {
                if (!rec.verifyHashChain()) {
                    return ReplayError.ChecksumMismatch;
                }
                chains_verified += 1;
            }

            total_events_restored += ev_count;
            staged.push(rec) catch {
                return ReplayError.OutOfMemory;
            };
            si += 1;
        }

        if (rd.pos != raw.len) return ReplayError.InvalidArchive;

        // Atomic swap
        _.clearSessions();
        _.sessions.deinit();
        _.sessions = staged;
        staged = ManagedVec<SessionRecord>.init(_.alloc);
        _.config = new_cfg;

        return RestoreReport {
            raw_size: hdr.raw_size,
            compressed_size: hdr.compressed_size,
            sessions_restored: sess_count,
            events_restored: total_events_restored,
            tenants_restored: hdr.tenant_count as usize,
            hash_chains_verified: chains_verified,
        };
    }
}

// Type alias for ergonomic import as either `FlightRecorder` or `ReplayHub`.
pub const ReplayHub = FlightRecorder;

// ============================================================================
// 8. Trajectory Diff Engine (`diffTrajectories`) & Markdown Report Renderer
// ============================================================================

struct ToolCallRef {
    seq: u64,
    tool_name: []const u8,
    args_hash: u64,
    duration_ms: u64,
}

fn findToolCallDuration(sess: SessionRecord, call_seq: u64, tool_name: []const u8): u64 {
    let i: usize = 0;
    while (i < sess.events.items.len) {
        const ev = sess.events.items[i];
        if (ev.kind == .ToolResult && ev.parent_seq == call_seq) {
            return ev.duration_ms;
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < sess.events.items.len) {
        const ev = sess.events.items[j];
        if (ev.kind == .ToolResult && ev.seq > call_seq && std.mem.eql(u8, ev.tool_name, tool_name)) {
            return ev.duration_ms;
        }
        j += 1;
    }
    return 0;
}

fn extractToolCalls(
    alloc: std.mem.Allocator,
    sess: SessionRecord,
): ManagedVec<ToolCallRef>! {
    let list = ManagedVec<ToolCallRef>.init(alloc);
    let i: usize = 0;
    while (i < sess.events.items.len) {
        const ev = sess.events.items[i];
        if (ev.kind == .ToolCall) {
            const dur = findToolCallDuration(sess, ev.seq, ev.tool_name);
            list.push(ToolCallRef {
                seq: ev.seq,
                tool_name: ev.tool_name,
                args_hash: ev.args_hash,
                duration_ms: dur,
            }) catch {
                return ReplayError.OutOfMemory;
            };
        }
        i += 1;
    }
    return list;
}

fn eventsMatchForDivergence(a: FlightEvent, b: FlightEvent): []const u8 {
    if (a.kind != b.kind) return "EventKind mismatch";
    if (!std.mem.eql(u8, a.model, b.model)) return "Model mismatch";
    if (!std.mem.eql(u8, a.tool_name, b.tool_name)) return "ToolCall name mismatch";
    if (a.kind == .ToolCall && a.args_hash != b.args_hash) return "ToolCall args_hash drift";
    if (a.kind == .GuardrailDecision) {
        if (a.guardrail_action != b.guardrail_action) return "GuardrailDecision action changed";
        if (!std.mem.eql(u8, a.guardrail_rule, b.guardrail_rule)) return "GuardrailDecision rule changed";
    }
    if (a.kind == .MemoryCheckpoint && a.checkpoint_hash != b.checkpoint_hash) {
        return "MemoryCheckpoint hash drift";
    }
    if (a.is_error != b.is_error || a.error_code != b.error_code) {
        return "Error status mismatch";
    }
    if (!std.mem.eql(u8, a.payload, b.payload)) {
        return "Event payload drift";
    }
    return "";
}

fn computeTrajectoryDiff(
    out_alloc: std.mem.Allocator,
    base: SessionRecord,
    cand: SessionRecord,
): TrajectoryDiffReport! {
    const t_copy = dupSlice(out_alloc, base.tenant_id)?;
    errdefer freeSlice(out_alloc, t_copy);
    const b_copy = dupSlice(out_alloc, base.session_id)?;
    errdefer freeSlice(out_alloc, b_copy);
    const c_copy = dupSlice(out_alloc, cand.session_id)?;
    errdefer freeSlice(out_alloc, c_copy);

    // 1. Find first divergence step
    let first_div: u64 = NO_DIVERGENCE;
    let div_reason_slice: []const u8 = "";
    const min_len = if (base.events.items.len < cand.events.items.len) base.events.items.len else cand.events.items.len;

    let step: usize = 0;
    while (step < min_len) {
        const reason = eventsMatchForDivergence(base.events.items[step], cand.events.items[step]);
        if (reason.len > 0) {
            first_div = (step as u64) + 1;
            div_reason_slice = reason;
            break;
        }
        step += 1;
    }
    if (first_div == NO_DIVERGENCE && base.events.items.len != cand.events.items.len) {
        first_div = (min_len as u64) + 1;
        div_reason_slice = "Trajectory length mismatch";
    }

    const reason_copy = dupSlice(out_alloc, div_reason_slice)?;
    errdefer freeSlice(out_alloc, reason_copy);

    // 2. Align ToolCall sequences via DP LCS on tool_name to classify Added / Removed / Modified
    let base_tools = extractToolCalls(out_alloc, base)?;
    let cand_tools = extractToolCalls(out_alloc, cand)?;

    let tool_diffs = ManagedVec<ToolDiffEntry>.init(out_alloc);
    errdefer {
        let k: usize = 0;
        while (k < tool_diffs.items.len) {
            freeSlice(out_alloc, tool_diffs.items[k].tool_name);
            k += 1;
        }
        tool_diffs.deinit();
    }

    const m = base_tools.items.len;
    const n = cand_tools.items.len;
    const cols = n + 1;
    let dp = unsafe { out_alloc.alloc(u32, (m + 1) * cols) } catch {
        return ReplayError.OutOfMemory;
    };
    defer {
        unsafe {
            out_alloc.free(dp);
        }
    }

    let r: usize = 0;
    while (r <= m) {
        let c: usize = 0;
        while (c <= n) {
            dp[r * cols + c] = 0;
            c += 1;
        }
        r += 1;
    }

    if (m > 0 && n > 0) {
        let bi: usize = m;
        while (bi > 0) {
            bi -= 1;
            let ci: usize = n;
            while (ci > 0) {
                ci -= 1;
                if (std.mem.eql(u8, base_tools.items[bi].tool_name, cand_tools.items[ci].tool_name)) {
                    dp[bi * cols + ci] = dp[(bi + 1) * cols + (ci + 1)] + 1;
                } else {
                    const down = dp[(bi + 1) * cols + ci];
                    const right = dp[bi * cols + (ci + 1)];
                    dp[bi * cols + ci] = if (down >= right) down else right;
                }
            }
        }
    }

    let bi_walk: usize = 0;
    let ci_walk: usize = 0;
    while (bi_walk < m && ci_walk < n) {
        const bt = base_tools.items[bi_walk];
        const ct = cand_tools.items[ci_walk];
        if (std.mem.eql(u8, bt.tool_name, ct.tool_name)) {
            if (bt.args_hash != ct.args_hash) {
                const name_copy = dupSlice(out_alloc, bt.tool_name)?;
                errdefer freeSlice(out_alloc, name_copy);
                tool_diffs.push(ToolDiffEntry {
                    kind: .Modified,
                    baseline_seq: bt.seq,
                    candidate_seq: ct.seq,
                    tool_name: name_copy,
                    baseline_args_hash: bt.args_hash,
                    candidate_args_hash: ct.args_hash,
                    baseline_duration_ms: bt.duration_ms,
                    candidate_duration_ms: ct.duration_ms,
                }) catch {
                    return ReplayError.OutOfMemory;
                };
            }
            bi_walk += 1;
            ci_walk += 1;
        } else if (dp[(bi_walk + 1) * cols + ci_walk] >= dp[bi_walk * cols + (ci_walk + 1)]) {
            const name_copy = dupSlice(out_alloc, bt.tool_name)?;
            errdefer freeSlice(out_alloc, name_copy);
            tool_diffs.push(ToolDiffEntry {
                kind: .Removed,
                baseline_seq: bt.seq,
                candidate_seq: 0,
                tool_name: name_copy,
                baseline_args_hash: bt.args_hash,
                candidate_args_hash: 0,
                baseline_duration_ms: bt.duration_ms,
                candidate_duration_ms: 0,
            }) catch {
                return ReplayError.OutOfMemory;
            };
            bi_walk += 1;
        } else {
            const name_copy = dupSlice(out_alloc, ct.tool_name)?;
            errdefer freeSlice(out_alloc, name_copy);
            tool_diffs.push(ToolDiffEntry {
                kind: .Added,
                baseline_seq: 0,
                candidate_seq: ct.seq,
                tool_name: name_copy,
                baseline_args_hash: 0,
                candidate_args_hash: ct.args_hash,
                baseline_duration_ms: 0,
                candidate_duration_ms: ct.duration_ms,
            }) catch {
                return ReplayError.OutOfMemory;
            };
            ci_walk += 1;
        }
    }
    while (bi_walk < m) {
        const bt = base_tools.items[bi_walk];
        const name_copy = dupSlice(out_alloc, bt.tool_name)?;
        errdefer freeSlice(out_alloc, name_copy);
        tool_diffs.push(ToolDiffEntry {
            kind: .Removed,
            baseline_seq: bt.seq,
            candidate_seq: 0,
            tool_name: name_copy,
            baseline_args_hash: bt.args_hash,
            candidate_args_hash: 0,
            baseline_duration_ms: bt.duration_ms,
            candidate_duration_ms: 0,
        }) catch {
            return ReplayError.OutOfMemory;
        };
        bi_walk += 1;
    }
    while (ci_walk < n) {
        const ct = cand_tools.items[ci_walk];
        const name_copy = dupSlice(out_alloc, ct.tool_name)?;
        errdefer freeSlice(out_alloc, name_copy);
        tool_diffs.push(ToolDiffEntry {
            kind: .Added,
            baseline_seq: 0,
            candidate_seq: ct.seq,
            tool_name: name_copy,
            baseline_args_hash: 0,
            candidate_args_hash: ct.args_hash,
            baseline_duration_ms: 0,
            candidate_duration_ms: ct.duration_ms,
        }) catch {
            return ReplayError.OutOfMemory;
        };
        ci_walk += 1;
    }

    // 3. Compare GuardrailDecision events step-by-step
    let guardrail_diffs = ManagedVec<GuardrailDiffEntry>.init(out_alloc);
    errdefer {
        let g: usize = 0;
        while (g < guardrail_diffs.items.len) {
            freeSlice(out_alloc, guardrail_diffs.items[g].baseline_rule);
            freeSlice(out_alloc, guardrail_diffs.items[g].candidate_rule);
            g += 1;
        }
        guardrail_diffs.deinit();
    }

    const max_len = if (base.events.items.len > cand.events.items.len) base.events.items.len else cand.events.items.len;
    let gi: usize = 0;
    while (gi < max_len) {
        const has_b = gi < base.events.items.len && base.events.items[gi].kind == .GuardrailDecision;
        const has_c = gi < cand.events.items.len && cand.events.items[gi].kind == .GuardrailDecision;
        if (has_b || has_c) {
            const b_act: GuardrailAction = if (has_b) base.events.items[gi].guardrail_action else .None;
            const c_act: GuardrailAction = if (has_c) cand.events.items[gi].guardrail_action else .None;
            const b_rule: []const u8 = if (has_b) base.events.items[gi].guardrail_rule else "";
            const c_rule: []const u8 = if (has_c) cand.events.items[gi].guardrail_rule else "";
            if (b_act != c_act || !std.mem.eql(u8, b_rule, c_rule)) {
                const br_copy = dupSlice(out_alloc, b_rule)?;
                errdefer freeSlice(out_alloc, br_copy);
                const cr_copy = dupSlice(out_alloc, c_rule)?;
                errdefer freeSlice(out_alloc, cr_copy);
                guardrail_diffs.push(GuardrailDiffEntry {
                    step_index: (gi as u64) + 1,
                    baseline_action: b_act,
                    candidate_action: c_act,
                    baseline_rule: br_copy,
                    candidate_rule: cr_copy,
                }) catch {
                    return ReplayError.OutOfMemory;
                };
            }
        }
        gi += 1;
    }

    const base_tokens = base.total_input_tokens + base.total_output_tokens;
    const cand_tokens = cand.total_input_tokens + cand.total_output_tokens;

    const rep = TrajectoryDiffReport {
        alloc: out_alloc,
        released: false,
        tenant_id: t_copy,
        baseline_session_id: b_copy,
        candidate_session_id: c_copy,
        baseline_event_count: base.events.items.len,
        candidate_event_count: cand.events.items.len,
        identical: first_div == NO_DIVERGENCE,
        first_divergence_step: first_div,
        divergence_reason: reason_copy,
        baseline_total_tokens: base_tokens,
        candidate_total_tokens: cand_tokens,
        token_delta: signedDeltaU64(cand_tokens, base_tokens),
        baseline_cost_micros: base.total_cost_micros,
        candidate_cost_micros: cand.total_cost_micros,
        cost_delta_micros: signedDeltaU64(cand.total_cost_micros, base.total_cost_micros),
        baseline_duration_ms: base.total_duration_ms,
        candidate_duration_ms: cand.total_duration_ms,
        duration_delta_ms: signedDeltaU64(cand.total_duration_ms, base.total_duration_ms),
        baseline_guardrail_blocks: base.guardrail_block_count,
        candidate_guardrail_blocks: cand.guardrail_block_count,
        guardrail_block_delta: (cand.guardrail_block_count as i32) - (base.guardrail_block_count as i32),
        tool_diffs: tool_diffs,
        guardrail_diffs: guardrail_diffs,
    };
    tool_diffs = ManagedVec<ToolDiffEntry>.init(out_alloc);
    guardrail_diffs = ManagedVec<GuardrailDiffEntry>.init(out_alloc);
    return rep;
}

pub fn diffTrajectories(
    out_alloc: std.mem.Allocator,
    recorder: FlightRecorder,
    tenant_id: []const u8,
    baseline_session_id: []const u8,
    candidate_session_id: []const u8,
): TrajectoryDiffReport! {
    return recorder.diffTrajectories(
        out_alloc,
        tenant_id,
        baseline_session_id,
        candidate_session_id,
    );
}

pub fn renderDiffMarkdown(out_alloc: std.mem.Allocator, report: TrajectoryDiffReport): []u8! {
    let out = OwnedBytes.init(out_alloc);

    appendStr(out_alloc, &out, "# Agent Trajectory Diff Report\n\n")?;
    appendStr(out_alloc, &out, "- **Tenant**: `")?;
    appendStr(out_alloc, &out, report.tenant_id)?;
    appendStr(out_alloc, &out, "`\n- **Baseline**: `")?;
    appendStr(out_alloc, &out, report.baseline_session_id)?;
    appendStr(out_alloc, &out, "` (")?;
    appendU64(out_alloc, &out, report.baseline_event_count as u64)?;
    appendStr(out_alloc, &out, " events)\n- **Candidate**: `")?;
    appendStr(out_alloc, &out, report.candidate_session_id)?;
    appendStr(out_alloc, &out, "` (")?;
    appendU64(out_alloc, &out, report.candidate_event_count as u64)?;
    appendStr(out_alloc, &out, " events)\n- **Status**: ")?;
    if (report.identical) {
        appendStr(out_alloc, &out, "IDENTICAL (no divergence)\n\n")?;
    } else {
        appendStr(out_alloc, &out, "DIVERGED at step **#")?;
        appendU64(out_alloc, &out, report.first_divergence_step)?;
        appendStr(out_alloc, &out, "** — ")?;
        appendStr(out_alloc, &out, report.divergence_reason)?;
        appendStr(out_alloc, &out, "\n\n")?;
    }

    appendStr(out_alloc, &out, "## Metrics Drift\n\n")?;
    appendStr(out_alloc, &out, "| Metric | Baseline | Candidate | Delta |\n")?;
    appendStr(out_alloc, &out, "| :--- | ---: | ---: | ---: |\n")?;

    appendStr(out_alloc, &out, "| Total Tokens | ")?;
    appendU64(out_alloc, &out, report.baseline_total_tokens)?;
    appendStr(out_alloc, &out, " | ")?;
    appendU64(out_alloc, &out, report.candidate_total_tokens)?;
    appendStr(out_alloc, &out, " | ")?;
    appendSignedI64(out_alloc, &out, report.token_delta)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| Cost (micro-USD) | ")?;
    appendU64(out_alloc, &out, report.baseline_cost_micros)?;
    appendStr(out_alloc, &out, " | ")?;
    appendU64(out_alloc, &out, report.candidate_cost_micros)?;
    appendStr(out_alloc, &out, " | ")?;
    appendSignedI64(out_alloc, &out, report.cost_delta_micros)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| Latency (ms) | ")?;
    appendU64(out_alloc, &out, report.baseline_duration_ms)?;
    appendStr(out_alloc, &out, " | ")?;
    appendU64(out_alloc, &out, report.candidate_duration_ms)?;
    appendStr(out_alloc, &out, " | ")?;
    appendSignedI64(out_alloc, &out, report.duration_delta_ms)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| Guardrail Blocks | ")?;
    appendU64(out_alloc, &out, report.baseline_guardrail_blocks as u64)?;
    appendStr(out_alloc, &out, " | ")?;
    appendU64(out_alloc, &out, report.candidate_guardrail_blocks as u64)?;
    appendStr(out_alloc, &out, " | ")?;
    appendSignedI64(out_alloc, &out, report.guardrail_block_delta as i64)?;
    appendStr(out_alloc, &out, " |\n\n")?;

    appendStr(out_alloc, &out, "## Tool Call Sequence Diff\n\n")?;
    if (report.tool_diffs.items.len == 0) {
        appendStr(out_alloc, &out, "_No tool call differences detected._\n\n")?;
    } else {
        appendStr(out_alloc, &out, "| Change | Tool | Base Seq | Cand Seq | Base Args Hash | Cand Args Hash |\n")?;
        appendStr(out_alloc, &out, "| :--- | :--- | ---: | ---: | :--- | :--- |\n")?;
        let i: usize = 0;
        while (i < report.tool_diffs.items.len) {
            const td = report.tool_diffs.items[i];
            appendStr(out_alloc, &out, "| ")?;
            appendStr(out_alloc, &out, td.kind.label())?;
            appendStr(out_alloc, &out, " | `")?;
            appendStr(out_alloc, &out, td.tool_name)?;
            appendStr(out_alloc, &out, "` | ")?;
            appendU64(out_alloc, &out, td.baseline_seq)?;
            appendStr(out_alloc, &out, " | ")?;
            appendU64(out_alloc, &out, td.candidate_seq)?;
            appendStr(out_alloc, &out, " | `")?;
            appendHexU64(out_alloc, &out, td.baseline_args_hash)?;
            appendStr(out_alloc, &out, "` | `")?;
            appendHexU64(out_alloc, &out, td.candidate_args_hash)?;
            appendStr(out_alloc, &out, "` |\n")?;
            i += 1;
        }
        appendStr(out_alloc, &out, "\n")?;
    }

    appendStr(out_alloc, &out, "## Guardrail Decision Changes\n\n")?;
    if (report.guardrail_diffs.items.len == 0) {
        appendStr(out_alloc, &out, "_No guardrail decision differences detected._\n")?;
    } else {
        let j: usize = 0;
        while (j < report.guardrail_diffs.items.len) {
            const gd = report.guardrail_diffs.items[j];
            appendStr(out_alloc, &out, "- Step #")?;
            appendU64(out_alloc, &out, gd.step_index)?;
            appendStr(out_alloc, &out, ": `")?;
            appendStr(out_alloc, &out, gd.baseline_action.label())?;
            appendStr(out_alloc, &out, "` (")?;
            appendStr(out_alloc, &out, if (gd.baseline_rule.len > 0) gd.baseline_rule else "none")?;
            appendStr(out_alloc, &out, ") -> `")?;
            appendStr(out_alloc, &out, gd.candidate_action.label())?;
            appendStr(out_alloc, &out, "` (")?;
            appendStr(out_alloc, &out, if (gd.candidate_rule.len > 0) gd.candidate_rule else "none")?;
            appendStr(out_alloc, &out, ")\n")?;
            j += 1;
        }
    }

    const owned = out.toOwnedSlice() catch {
        return ReplayError.OutOfMemory;
    };
    return owned;
}

export * from "./traceToEval.cp";
