// @agent/harness — Pure-CP, zero-FFI multi-tenant long-horizon Agent Harness
// orchestration engine with DAG planning, parallel Fan-Out, Critique & Verify loop,
// HITL escalation, hard step/token/cost budget breakers, and RFC 8878 Zstd ("HRN1")
// checkpoint/resume for Capdux.
//
// Architecture:
//   1. Multi-Tenant DAG Planning & Parallel Fan-Out (`HarnessOrchestrator` / `PlanRun` / `TaskNode`):
//      - Strict `tenant_id` isolation across runs, nodes, progress queries, cancellation, and checkpoints.
//      - Real-time dependency validation (`MissingDependency`, `SelfDependency`) and graph cycle
//        detection (`CycleDetected`) across `addNode` and `addDependency`.
//      - `claimReadyTasks(alloc, tenant_id, run_id, max_parallel, now_ms)` dispatches up to
//        `max_parallel` `Pending` nodes whose dependencies are all `Verified`, ordered by priority.
//      - Supports automatic retry on task failure (`failTask`), downstream cascade cancellation
//        (`cancelRun`), and live topological progress snapshots (`RunProgress`).
//   2. Critique & Verify Loop + HITL Escalation (`CritiqueDecision`):
//      - Workers submit artifacts via `submitOutput` -> node enters `InReview`.
//      - Reviewers evaluate via `submitCritique`:
//          * `Approve` -> `Verified`, unlocking downstream DAG dependents; completes Run when all verified.
//          * `Revise`  -> injects feedback, increments `revision`, returns node to `Pending`; if
//                         `revision > max_revisions`, escalates node and Run to `NeedsHuman` (HITL).
//          * `Reject`  -> marks node `Failed` and optionally cascades `Cancelled` to downstream dependents.
//      - Human operators resolve escalations via `resolveHumanIntervention`.
//   3. Hard Step / Token / Cost Budget Breakers (`RunBudget` / `UsageDelta`):
//      - Every `submitOutput`, `failTask`, and `submitCritique` checks and accumulates
//        `steps_used`, `tokens_used`, and `cost_micros`.
//      - Breaching `max_steps`, `max_tokens`, or `max_cost_micros` returns `BudgetExceeded` and
//        transitions the Run to `BudgetHalted` while preserving all completed outputs.
//      - `expandBudget` raises limits and automatically resumes `BudgetHalted` runs.
//   4. RFC 8878 Zstd ("HRN1") Self-Verifying Checkpoint & Cross-Instance Resume:
//      - `checkpointRun` serializes the entire `PlanRun` (nodes, edges, outputs, critique history,
//        budgets, timestamps) into a deterministic binary stream, compresses it with `cap:pack`
//        Zstd, and wraps it in a 36-byte `"HRN1"` header with raw + full-frame FNV-1a checksums.
//      - `resumeRun` verifies magic, version, frame checksum, Zstd decompression, raw checksum,
//        and `tenant_id` binding before losslessly reconstructing the `PlanRun` in any new instance.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

pub const HRN_MAGIC: []const u8 = "HRN1";
pub const HRN_VERSION: u8 = 1;
pub const HRN_HEADER_SIZE: usize = 36;
pub const HRN_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_CHECKPOINT_BYTES: usize = 64 * 1024 * 1024;
pub const DEFAULT_MAX_REVISIONS: u32 = 2;
pub const DEFAULT_MAX_RETRIES: u32 = 1;

pub err HarnessError {
    OutOfMemory,
    EmptyTenantId,
    EmptyRunId,
    EmptyNodeId,
    DuplicateRun,
    DuplicateNode,
    RunNotFound,
    NodeNotFound,
    MissingDependency,
    SelfDependency,
    CycleDetected,
    InvalidState,
    RunNotActive,
    BudgetExceeded,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidCheckpoint,
    UnsupportedCheckpointVersion,
    ChecksumMismatch,
    TenantMismatch,
}

// ============================================================================
// 1. Enums & Value Types
// ============================================================================

pub enum RunStatus: u8 {
    Active = 0,
    Completed = 1,
    Failed = 2,
    Cancelled = 3,
    BudgetHalted = 4,
    NeedsHuman = 5,

    pub static fn fromU8(v: u8): RunStatus! {
        return switch (v) {
            0 => .Active,
            1 => .Completed,
            2 => .Failed,
            3 => .Cancelled,
            4 => .BudgetHalted,
            5 => .NeedsHuman,
            else => HarnessError.InvalidCheckpoint,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Active => "active",
            .Completed => "completed",
            .Failed => "failed",
            .Cancelled => "cancelled",
            .BudgetHalted => "budget_halted",
            .NeedsHuman => "needs_human",
        };
    }
}

pub enum NodeStatus: u8 {
    Pending = 0,
    Running = 1,
    InReview = 2,
    Verified = 3,
    Failed = 4,
    Cancelled = 5,
    NeedsHuman = 6,

    pub static fn fromU8(v: u8): NodeStatus! {
        return switch (v) {
            0 => .Pending,
            1 => .Running,
            2 => .InReview,
            3 => .Verified,
            4 => .Failed,
            5 => .Cancelled,
            6 => .NeedsHuman,
            else => HarnessError.InvalidCheckpoint,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Pending => "pending",
            .Running => "running",
            .InReview => "in_review",
            .Verified => "verified",
            .Failed => "failed",
            .Cancelled => "cancelled",
            .NeedsHuman => "needs_human",
        };
    }

    pub fn isTerminal(): bool {
        return switch (_) {
            .Verified, .Failed, .Cancelled => true,
            else => false,
        };
    }
}

pub enum CritiqueDecision: u8 {
    Approve = 0,
    Revise = 1,
    Reject = 2,

    pub static fn fromU8(v: u8): CritiqueDecision! {
        return switch (v) {
            0 => .Approve,
            1 => .Revise,
            2 => .Reject,
            else => HarnessError.InvalidCheckpoint,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Approve => "approve",
            .Revise => "revise",
            .Reject => "reject",
        };
    }
}

pub struct RunBudget {
    pub max_steps: u64 = 0,
    pub max_tokens: u64 = 0,
    pub max_cost_micros: u64 = 0,
    pub steps_used: u64 = 0,
    pub tokens_used: u64 = 0,
    pub cost_micros: u64 = 0,

    pub fn isExceeded(): bool {
        if (_.max_steps > 0 && _.steps_used > _.max_steps) {
            return true;
        }
        if (_.max_tokens > 0 && _.tokens_used > _.max_tokens) {
            return true;
        }
        if (_.max_cost_micros > 0 && _.cost_micros > _.max_cost_micros) {
            return true;
        }
        return false;
    }

    pub fn wouldExceed(delta: UsageDelta): bool {
        if (_.max_steps > 0 && (_.steps_used +| delta.steps) > _.max_steps) {
            return true;
        }
        if (_.max_tokens > 0 && (_.tokens_used +| delta.tokens) > _.max_tokens) {
            return true;
        }
        if (_.max_cost_micros > 0 && (_.cost_micros +| delta.cost_micros) > _.max_cost_micros) {
            return true;
        }
        return false;
    }

    pub fn addUsage(*_, delta: UsageDelta) {
        _.steps_used = _.steps_used +| delta.steps;
        _.tokens_used = _.tokens_used +| delta.tokens;
        _.cost_micros = _.cost_micros +| delta.cost_micros;
    }

    pub fn remainingSteps(): u64 {
        if (_.max_steps == 0) {
            return 0;
        }
        if (_.steps_used >= _.max_steps) {
            return 0;
        }
        return _.max_steps - _.steps_used;
    }

    pub fn remainingTokens(): u64 {
        if (_.max_tokens == 0) {
            return 0;
        }
        if (_.tokens_used >= _.max_tokens) {
            return 0;
        }
        return _.max_tokens - _.tokens_used;
    }

    pub fn remainingCostMicros(): u64 {
        if (_.max_cost_micros == 0) {
            return 0;
        }
        if (_.cost_micros >= _.max_cost_micros) {
            return 0;
        }
        return _.max_cost_micros - _.cost_micros;
    }
}

pub struct UsageDelta {
    pub steps: u64 = 1,
    pub tokens: u64 = 0,
    pub cost_micros: u64 = 0,
}

pub struct TaskNodeSpec {
    pub node_id: []const u8,
    pub role: []const u8,
    pub prompt: []const u8,
    pub deps: []const []const u8 = &.{},
    pub max_revisions: u32 = DEFAULT_MAX_REVISIONS,
    pub max_retries: u32 = DEFAULT_MAX_RETRIES,
    pub priority: u32 = 0,
}

pub struct CritiqueRecord {
    pub revision: u32,
    pub decision: CritiqueDecision,
    pub score_bps: u32,
    pub feedback: []u8,
    pub timestamp_ms: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.feedback.len > 0) {
            unsafe { alloc.free(_.feedback); }
            _.feedback = &.{};
        }
    }
}

pub struct TaskNode {
    pub node_id: []u8,
    pub role: []u8,
    pub prompt: []u8,
    pub deps: ManagedVec<[]u8>,
    pub status: NodeStatus,
    pub max_revisions: u32,
    pub revision: u32,
    pub max_retries: u32,
    pub retries: u32,
    pub priority: u32,
    pub output: []u8,
    pub last_feedback: []u8,
    pub last_score_bps: u32,
    pub created_at_ms: i64,
    pub updated_at_ms: i64,
    pub critiques: ManagedVec<CritiqueRecord>,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.node_id.len > 0) {
                alloc.free(_.node_id);
                _.node_id = &.{};
            }
            if (_.role.len > 0) {
                alloc.free(_.role);
                _.role = &.{};
            }
            if (_.prompt.len > 0) {
                alloc.free(_.prompt);
                _.prompt = &.{};
            }
        }
        let i: usize = 0;
        while (i < _.deps.items.len) {
            unsafe { alloc.free(_.deps.items[i]); }
            i += 1;
        }
        _.deps.deinit();

        unsafe {
            if (_.output.len > 0) {
                alloc.free(_.output);
                _.output = &.{};
            }
            if (_.last_feedback.len > 0) {
                alloc.free(_.last_feedback);
                _.last_feedback = &.{};
            }
        }
        let j: usize = 0;
        while (j < _.critiques.items.len) {
            _.critiques.items[j].deinit(alloc);
            j += 1;
        }
        _.critiques.deinit();
    }

    pub fn hasDep(dep_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.deps.items.len) {
            if (std.mem.eql(u8, _.deps.items[i], dep_id)) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

pub struct ClaimedTask {
    pub run_id: []u8,
    pub node_id: []u8,
    pub role: []u8,
    pub prompt: []u8,
    pub revision: u32,
    pub retries: u32,
    pub last_feedback: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.run_id.len > 0) {
                alloc.free(_.run_id);
                _.run_id = &.{};
            }
            if (_.node_id.len > 0) {
                alloc.free(_.node_id);
                _.node_id = &.{};
            }
            if (_.role.len > 0) {
                alloc.free(_.role);
                _.role = &.{};
            }
            if (_.prompt.len > 0) {
                alloc.free(_.prompt);
                _.prompt = &.{};
            }
            if (_.last_feedback.len > 0) {
                alloc.free(_.last_feedback);
                _.last_feedback = &.{};
            }
        }
    }
}

pub struct ClaimBatch {
    pub tasks: ManagedVec<ClaimedTask>,

    pub fn len(): usize {
        return _.tasks.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.tasks.items.len) {
            _.tasks.items[i].deinit(alloc);
            i += 1;
        }
        _.tasks.deinit();
    }
}

pub struct NodeSnapshot {
    pub node_id: []u8,
    pub role: []u8,
    pub status: NodeStatus,
    pub revision: u32,
    pub max_revisions: u32,
    pub retries: u32,
    pub max_retries: u32,
    pub priority: u32,
    pub output: []u8,
    pub last_feedback: []u8,
    pub last_score_bps: u32,
    pub critique_count: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.node_id.len > 0) {
                alloc.free(_.node_id);
                _.node_id = &.{};
            }
            if (_.role.len > 0) {
                alloc.free(_.role);
                _.role = &.{};
            }
            if (_.output.len > 0) {
                alloc.free(_.output);
                _.output = &.{};
            }
            if (_.last_feedback.len > 0) {
                alloc.free(_.last_feedback);
                _.last_feedback = &.{};
            }
        }
    }
}

pub struct RunProgress {
    pub status: RunStatus,
    pub total_nodes: usize,
    pub pending_nodes: usize,
    pub running_nodes: usize,
    pub in_review_nodes: usize,
    pub verified_nodes: usize,
    pub failed_nodes: usize,
    pub cancelled_nodes: usize,
    pub needs_human_nodes: usize,
    pub ready_nodes: usize,
    pub steps_used: u64,
    pub tokens_used: u64,
    pub cost_micros: u64,
    pub completion_bps: u32,
}

pub struct CheckpointHeader {
    pub version: u8,
    pub flags: u8,
    pub zstd_level: i32,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub raw_checksum: u64,
    pub frame_checksum: u64,
    pub compressed_payload: []const u8,
}

pub struct CheckpointArchive {
    pub bytes: []u8,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio: f64,
    pub raw_checksum: u64,
    pub frame_checksum: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) {
            unsafe { alloc.free(_.bytes); }
            _.bytes = &.{};
        }
    }
}

pub struct RunList {
    pub run_ids: ManagedVec<[]u8>,

    pub fn len(): usize {
        return _.run_ids.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.run_ids.items.len) {
            unsafe { alloc.free(_.run_ids.items[i]); }
            i += 1;
        }
        _.run_ids.deinit();
    }
}

pub struct PlanRun {
    pub tenant_id: []u8,
    pub run_id: []u8,
    pub goal: []u8,
    pub status: RunStatus,
    pub budget: RunBudget,
    pub abort_downstream_on_reject: bool,
    pub created_at_ms: i64,
    pub updated_at_ms: i64,
    pub nodes: ManagedVec<TaskNode>,
    pub node_index: ManagedStringMap<usize>,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.node_index.deinit();

        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(alloc);
            i += 1;
        }
        _.nodes.deinit();

        unsafe {
            if (_.tenant_id.len > 0) {
                alloc.free(_.tenant_id);
                _.tenant_id = &.{};
            }
            if (_.run_id.len > 0) {
                alloc.free(_.run_id);
                _.run_id = &.{};
            }
            if (_.goal.len > 0) {
                alloc.free(_.goal);
                _.goal = &.{};
            }
        }
    }

    pub fn findNodeIndex(node_id: []const u8): usize? {
        return _.node_index.get(node_id);
    }

    pub fn areDepsVerified(node_idx: usize): bool {
        const node = &_.nodes.items[node_idx];
        let i: usize = 0;
        while (i < node.deps.items.len) {
            const dep_idx = _.node_index.get(node.deps.items[i]) orelse return false;
            if (_.nodes.items[dep_idx].status != .Verified) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// 2. Internal Byte, Hash & Serialization Helpers
// ============================================================================

const FNV_OFFSET_BASIS: u64 = 14695981039346656037;
const FNV_PRIME: u64 = 1099511628211;

pub fn fnv1a64(data: []const u8): u64 {
    return fnv1a64Update(FNV_OFFSET_BASIS, data);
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

fn validateZstdLevel(level: i32): void! {
    if (level < 1 || level > 22) {
        return HarnessError.InvalidZstdLevel;
    }
}

fn dupeBytes(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) {
        return &.{};
    }
    return unsafe { alloc.dupe(u8, src) } catch return HarnessError.OutOfMemory;
}

fn swapOwnedBytes(alloc: std.mem.Allocator, old: []u8, src: []const u8): []u8! {
    const next = dupeBytes(alloc, src)?;
    if (old.len > 0) {
        unsafe { alloc.free(old); }
    }
    return next;
}

fn makeRunKey(alloc: std.mem.Allocator, tenant_id: []const u8, run_id: []const u8): []u8! {
    const total = tenant_id.len + 1 + run_id.len;
    let buf = unsafe { alloc.alloc(u8, total) } catch return HarnessError.OutOfMemory;
    @memcpy(buf[0..tenant_id.len], tenant_id);
    buf[tenant_id.len] = 0;
    @memcpy(buf[tenant_id.len + 1 .. total], run_id);
    return buf;
}

fn writeU32LE(buf: []u8, offset: usize, val: u32) {
    buf[offset] = (val & 0xFF) as u8;
    buf[offset + 1] = ((val >> 8) & 0xFF) as u8;
    buf[offset + 2] = ((val >> 16) & 0xFF) as u8;
    buf[offset + 3] = ((val >> 24) & 0xFF) as u8;
}

fn readU32LE(buf: []const u8, offset: usize): u32 {
    return (buf[offset] as u32) |
        ((buf[offset + 1] as u32) << 8) |
        ((buf[offset + 2] as u32) << 16) |
        ((buf[offset + 3] as u32) << 24);
}

fn writeI32LE(buf: []u8, offset: usize, val: i32) {
    writeU32LE(buf, offset, @bitCast(val));
}

fn readI32LE(buf: []const u8, offset: usize): i32 {
    return @bitCast(readU32LE(buf, offset));
}

fn writeU64LE(buf: []u8, offset: usize, val: u64) {
    buf[offset] = (val & 0xFF) as u8;
    buf[offset + 1] = ((val >> 8) & 0xFF) as u8;
    buf[offset + 2] = ((val >> 16) & 0xFF) as u8;
    buf[offset + 3] = ((val >> 24) & 0xFF) as u8;
    buf[offset + 4] = ((val >> 32) & 0xFF) as u8;
    buf[offset + 5] = ((val >> 40) & 0xFF) as u8;
    buf[offset + 6] = ((val >> 48) & 0xFF) as u8;
    buf[offset + 7] = ((val >> 56) & 0xFF) as u8;
}

fn readU64LE(buf: []const u8, offset: usize): u64 {
    return (buf[offset] as u64) |
        ((buf[offset + 1] as u64) << 8) |
        ((buf[offset + 2] as u64) << 16) |
        ((buf[offset + 3] as u64) << 24) |
        ((buf[offset + 4] as u64) << 32) |
        ((buf[offset + 5] as u64) << 40) |
        ((buf[offset + 6] as u64) << 48) |
        ((buf[offset + 7] as u64) << 56);
}

fn appendU8(out: *OwnedBytes, v: u8): void! {
    out.appendByte(v) catch return HarnessError.OutOfMemory;
}

fn appendU32LE(out: *OwnedBytes, v: u32): void! {
    let tmp: [4]u8 = undefined;
    writeU32LE(tmp[0..4], 0, v);
    out.appendSlice(tmp[0..4]) catch return HarnessError.OutOfMemory;
}

fn appendU64LE(out: *OwnedBytes, v: u64): void! {
    let tmp: [8]u8 = undefined;
    writeU64LE(tmp[0..8], 0, v);
    out.appendSlice(tmp[0..8]) catch return HarnessError.OutOfMemory;
}

fn appendI64LE(out: *OwnedBytes, v: i64): void! {
    appendU64LE(out, @bitCast(v))?;
}

fn appendBytes(out: *OwnedBytes, s: []const u8): void! {
    if (s.len > 0xFFFF_FFFF) {
        return HarnessError.InvalidCheckpoint;
    }
    appendU32LE(out, s.len as u32)?;
    if (s.len > 0) {
        out.appendSlice(s) catch return HarnessError.OutOfMemory;
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) {
            return HarnessError.InvalidCheckpoint;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) {
            return HarnessError.InvalidCheckpoint;
        }
        const v = readU32LE(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) {
            return HarnessError.InvalidCheckpoint;
        }
        const v = readU64LE(_.data, _.pos);
        _.pos += 8;
        return v;
    }

    fn readI64(*_): i64! {
        const raw = _.readU64()?;
        return @bitCast(raw);
    }

    fn readSlice(*_): []const u8! {
        const n = (_.readU32()?) as usize;
        if (_.pos + n > _.data.len) {
            return HarnessError.InvalidCheckpoint;
        }
        const s = _.data[_.pos .. _.pos + n];
        _.pos += n;
        return s;
    }
}

// ============================================================================
// 3. "HRN1" Checkpoint Serialization & Verification
// ============================================================================

fn serializeRunPayload(alloc: std.mem.Allocator, run: *const PlanRun): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    appendBytes(&out, run.tenant_id)?;
    appendBytes(&out, run.run_id)?;
    appendBytes(&out, run.goal)?;
    appendU8(&out, @intFromEnum(run.status))?;
    appendU8(&out, if (run.abort_downstream_on_reject) 1 else 0)?;
    appendI64LE(&out, run.created_at_ms)?;
    appendI64LE(&out, run.updated_at_ms)?;

    appendU64LE(&out, run.budget.max_steps)?;
    appendU64LE(&out, run.budget.max_tokens)?;
    appendU64LE(&out, run.budget.max_cost_micros)?;
    appendU64LE(&out, run.budget.steps_used)?;
    appendU64LE(&out, run.budget.tokens_used)?;
    appendU64LE(&out, run.budget.cost_micros)?;

    appendU32LE(&out, run.nodes.items.len as u32)?;

    let i: usize = 0;
    while (i < run.nodes.items.len) {
        const node = &run.nodes.items[i];
        appendBytes(&out, node.node_id)?;
        appendBytes(&out, node.role)?;
        appendBytes(&out, node.prompt)?;
        appendU8(&out, @intFromEnum(node.status))?;
        appendU32LE(&out, node.max_revisions)?;
        appendU32LE(&out, node.revision)?;
        appendU32LE(&out, node.max_retries)?;
        appendU32LE(&out, node.retries)?;
        appendU32LE(&out, node.priority)?;
        appendBytes(&out, node.output)?;
        appendBytes(&out, node.last_feedback)?;
        appendU32LE(&out, node.last_score_bps)?;
        appendI64LE(&out, node.created_at_ms)?;
        appendI64LE(&out, node.updated_at_ms)?;

        appendU32LE(&out, node.deps.items.len as u32)?;
        let d: usize = 0;
        while (d < node.deps.items.len) {
            appendBytes(&out, node.deps.items[d])?;
            d += 1;
        }

        appendU32LE(&out, node.critiques.items.len as u32)?;
        let c: usize = 0;
        while (c < node.critiques.items.len) {
            const cr = &node.critiques.items[c];
            appendU32LE(&out, cr.revision)?;
            appendU8(&out, @intFromEnum(cr.decision))?;
            appendU32LE(&out, cr.score_bps)?;
            appendI64LE(&out, cr.timestamp_ms)?;
            appendBytes(&out, cr.feedback)?;
            c += 1;
        }

        i += 1;
    }

    return out.toOwnedSlice() catch return HarnessError.OutOfMemory;
}

fn deserializeRunPayload(alloc: std.mem.Allocator, raw: []const u8): PlanRun! {
    let reader = BinReader { data: raw, pos: 0 };

    const tenant_slice = reader.readSlice()?;
    const run_slice = reader.readSlice()?;
    const goal_slice = reader.readSlice()?;
    if (tenant_slice.len == 0 || run_slice.len == 0) {
        return HarnessError.InvalidCheckpoint;
    }

    const status = RunStatus.fromU8(reader.readU8()?)?;
    const abort_flag = reader.readU8()?;
    const created_at_ms = reader.readI64()?;
    const updated_at_ms = reader.readI64()?;

    const budget = RunBudget {
        max_steps: reader.readU64()?,
        max_tokens: reader.readU64()?,
        max_cost_micros: reader.readU64()?,
        steps_used: reader.readU64()?,
        tokens_used: reader.readU64()?,
        cost_micros: reader.readU64()?,
    };

    const node_count = (reader.readU32()?) as usize;

    let run = PlanRun {
        tenant_id: dupeBytes(alloc, tenant_slice)?,
        run_id: dupeBytes(alloc, run_slice)?,
        goal: dupeBytes(alloc, goal_slice)?,
        status: status,
        budget: budget,
        abort_downstream_on_reject: abort_flag != 0,
        created_at_ms: created_at_ms,
        updated_at_ms: updated_at_ms,
        nodes: ManagedVec<TaskNode>.init(alloc),
        node_index: ManagedStringMap<usize>.init(alloc),
    };
    errdefer run.deinit(alloc);

    let i: usize = 0;
    while (i < node_count) {
        const nid_slice = reader.readSlice()?;
        if (nid_slice.len == 0) {
            return HarnessError.InvalidCheckpoint;
        }
        const role_slice = reader.readSlice()?;
        const prompt_slice = reader.readSlice()?;
        const nstatus = NodeStatus.fromU8(reader.readU8()?)?;
        const max_revisions = reader.readU32()?;
        const revision = reader.readU32()?;
        const max_retries = reader.readU32()?;
        const retries = reader.readU32()?;
        const priority = reader.readU32()?;
        const output_slice = reader.readSlice()?;
        const feedback_slice = reader.readSlice()?;
        const last_score_bps = reader.readU32()?;
        const n_created = reader.readI64()?;
        const n_updated = reader.readI64()?;

        let node = TaskNode {
            node_id: dupeBytes(alloc, nid_slice)?,
            role: dupeBytes(alloc, role_slice)?,
            prompt: dupeBytes(alloc, prompt_slice)?,
            deps: ManagedVec<[]u8>.init(alloc),
            status: nstatus,
            max_revisions: max_revisions,
            revision: revision,
            max_retries: max_retries,
            retries: retries,
            priority: priority,
            output: dupeBytes(alloc, output_slice)?,
            last_feedback: dupeBytes(alloc, feedback_slice)?,
            last_score_bps: last_score_bps,
            created_at_ms: n_created,
            updated_at_ms: n_updated,
            critiques: ManagedVec<CritiqueRecord>.init(alloc),
        };
        errdefer node.deinit(alloc);

        const dep_count = (reader.readU32()?) as usize;
        let d: usize = 0;
        while (d < dep_count) {
            const dep_slice = reader.readSlice()?;
            const dep_owned = dupeBytes(alloc, dep_slice)?;
            errdefer if (dep_owned.len > 0) unsafe { alloc.free(dep_owned); }
            node.deps.push(dep_owned) catch return HarnessError.OutOfMemory;
            d += 1;
        }

        const critique_count = (reader.readU32()?) as usize;
        let c: usize = 0;
        while (c < critique_count) {
            const c_rev = reader.readU32()?;
            const c_dec = CritiqueDecision.fromU8(reader.readU8()?)?;
            const c_score = reader.readU32()?;
            const c_ts = reader.readI64()?;
            const c_fb = reader.readSlice()?;
            let rec = CritiqueRecord {
                revision: c_rev,
                decision: c_dec,
                score_bps: c_score,
                feedback: dupeBytes(alloc, c_fb)?,
                timestamp_ms: c_ts,
            };
            errdefer rec.deinit(alloc);
            node.critiques.push(rec) catch return HarnessError.OutOfMemory;
            c += 1;
        }

        if (run.node_index.get(node.node_id) != null) {
            return HarnessError.InvalidCheckpoint;
        }
        const idx = run.nodes.items.len;
        const stable_key = node.node_id;
        run.nodes.push(node) catch return HarnessError.OutOfMemory;
        run.node_index.put(stable_key, idx) catch return HarnessError.OutOfMemory;

        i += 1;
    }

    if (reader.pos != raw.len) {
        return HarnessError.InvalidCheckpoint;
    }

    // Verify all dependency references exist in the restored run
    let k: usize = 0;
    while (k < run.nodes.items.len) {
        const nd = &run.nodes.items[k];
        let d: usize = 0;
        while (d < nd.deps.items.len) {
            if (run.node_index.get(nd.deps.items[d]) == null) {
                return HarnessError.InvalidCheckpoint;
            }
            d += 1;
        }
        k += 1;
    }

    return run;
}

pub fn inspectCheckpointHeader(archive_bytes: []const u8): CheckpointHeader! {
    if (archive_bytes.len < HRN_HEADER_SIZE) {
        return HarnessError.InvalidCheckpoint;
    }
    if (!std.mem.eql(u8, archive_bytes[0..4], HRN_MAGIC)) {
        return HarnessError.InvalidCheckpoint;
    }
    const version = archive_bytes[4];
    if (version != HRN_VERSION) {
        return HarnessError.UnsupportedCheckpointVersion;
    }
    const flags = archive_bytes[5];
    if ((flags & HRN_FLAG_ZSTD) == 0) {
        return HarnessError.InvalidCheckpoint;
    }

    const raw_size = readU32LE(archive_bytes, 8);
    const compressed_size = readU32LE(archive_bytes, 12);
    const raw_checksum = readU64LE(archive_bytes, 16);
    const frame_checksum = readU64LE(archive_bytes, 24);
    const zstd_level = readI32LE(archive_bytes, 32);

    if (HRN_HEADER_SIZE + (compressed_size as usize) != archive_bytes.len) {
        return HarnessError.InvalidCheckpoint;
    }

    const payload = archive_bytes[HRN_HEADER_SIZE..];
    let h = fnv1a64Update(FNV_OFFSET_BASIS, archive_bytes[0..24]);
    h = fnv1a64Update(h, archive_bytes[32..HRN_HEADER_SIZE]);
    h = fnv1a64Update(h, payload);
    if (h != frame_checksum) {
        return HarnessError.ChecksumMismatch;
    }

    return CheckpointHeader {
        version: version,
        flags: flags,
        zstd_level: zstd_level,
        raw_size: raw_size,
        compressed_size: compressed_size,
        raw_checksum: raw_checksum,
        frame_checksum: frame_checksum,
        compressed_payload: payload,
    };
}

// ============================================================================
// 4. Core Multi-Tenant Engine: `HarnessOrchestrator`
// ============================================================================

pub struct HarnessOrchestrator {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_checkpoint_bytes: usize,
    runs: ManagedVec<PlanRun>,
    run_index: ManagedStringMap<usize>,

    pub static fn init(alloc: std.mem.Allocator): HarnessOrchestrator {
        return HarnessOrchestrator {
            alloc: alloc,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_checkpoint_bytes: DEFAULT_MAX_CHECKPOINT_BYTES,
            runs: ManagedVec<PlanRun>.init(alloc),
            run_index: ManagedStringMap<usize>.init(alloc),
        };
    }

    pub static fn initWithOptions(
        alloc: std.mem.Allocator,
        zstd_level: i32,
        max_checkpoint_bytes: usize,
    ): HarnessOrchestrator! {
        validateZstdLevel(zstd_level)?;
        let orch = HarnessOrchestrator.init(alloc);
        orch.zstd_level = zstd_level;
        orch.max_checkpoint_bytes = if (max_checkpoint_bytes > 0) max_checkpoint_bytes else DEFAULT_MAX_CHECKPOINT_BYTES;
        return orch;
    }

    ~init() {
        _.releaseAll();
    }

    pub fn deinit(*_) {
        _.releaseAll();
    }

    fn releaseAll(*_) {
        _.run_index.deinit();

        let i: usize = 0;
        while (i < _.runs.items.len) {
            _.runs.items[i].deinit(_.alloc);
            i += 1;
        }
        _.runs.deinit();
    }

    fn lookupRunIndex(tenant_id: []const u8, run_id: []const u8): usize?! {
        if (tenant_id.len == 0) {
            return HarnessError.EmptyTenantId;
        }
        if (run_id.len == 0) {
            return HarnessError.EmptyRunId;
        }
        const key = makeRunKey(_.alloc, tenant_id, run_id)?;
        defer unsafe { _.alloc.free(key); }
        return _.run_index.get(key);
    }

    fn requireRunIndex(tenant_id: []const u8, run_id: []const u8): usize! {
        return (_.lookupRunIndex(tenant_id, run_id)?) orelse return HarnessError.RunNotFound;
    }

    // ------------------------------------------------------------------------
    // 4.1 Run Lifecycle & DAG Construction
    // ------------------------------------------------------------------------

    pub fn createRun(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        goal: []const u8,
        budget: RunBudget,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) {
            return HarnessError.EmptyTenantId;
        }
        if (run_id.len == 0) {
            return HarnessError.EmptyRunId;
        }
        const key = makeRunKey(_.alloc, tenant_id, run_id)?;
        defer unsafe { _.alloc.free(key); }

        if (_.run_index.get(key) != null) {
            return HarnessError.DuplicateRun;
        }

        let run = PlanRun {
            tenant_id: dupeBytes(_.alloc, tenant_id)?,
            run_id: dupeBytes(_.alloc, run_id)?,
            goal: dupeBytes(_.alloc, goal)?,
            status: .Active,
            budget: budget,
            abort_downstream_on_reject: true,
            created_at_ms: now_ms,
            updated_at_ms: now_ms,
            nodes: ManagedVec<TaskNode>.init(_.alloc),
            node_index: ManagedStringMap<usize>.init(_.alloc),
        };
        errdefer run.deinit(_.alloc);

        const idx = _.runs.items.len;
        _.runs.push(run) catch return HarnessError.OutOfMemory;
        errdefer {
            let popped = _.runs.pop();
            if (popped != null) {
                let p = popped.?;
                p.deinit(_.alloc);
            }
        }
        _.run_index.put(key, idx) catch return HarnessError.OutOfMemory;
    }

    pub fn setAbortDownstreamOnReject(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        enabled: bool,
    ): void! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        run.abort_downstream_on_reject = enabled;
    }

    pub fn addNode(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        spec: TaskNodeSpec,
        now_ms: i64,
    ): void! {
        if (spec.node_id.len == 0) {
            return HarnessError.EmptyNodeId;
        }
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        if (run.status != .Active && run.status != .BudgetHalted && run.status != .NeedsHuman) {
            return HarnessError.RunNotActive;
        }
        if (run.findNodeIndex(spec.node_id) != null) {
            return HarnessError.DuplicateNode;
        }

        // Validate all dependencies exist and are not self-references
        let d: usize = 0;
        while (d < spec.deps.len) {
            const dep_id = spec.deps[d];
            if (std.mem.eql(u8, dep_id, spec.node_id)) {
                return HarnessError.SelfDependency;
            }
            if (run.findNodeIndex(dep_id) == null) {
                return HarnessError.MissingDependency;
            }
            d += 1;
        }

        let node = TaskNode {
            node_id: dupeBytes(_.alloc, spec.node_id)?,
            role: dupeBytes(_.alloc, spec.role)?,
            prompt: dupeBytes(_.alloc, spec.prompt)?,
            deps: ManagedVec<[]u8>.init(_.alloc),
            status: .Pending,
            max_revisions: spec.max_revisions,
            revision: 0,
            max_retries: spec.max_retries,
            retries: 0,
            priority: spec.priority,
            output: &.{},
            last_feedback: &.{},
            last_score_bps: 0,
            created_at_ms: now_ms,
            updated_at_ms: now_ms,
            critiques: ManagedVec<CritiqueRecord>.init(_.alloc),
        };
        errdefer node.deinit(_.alloc);

        let i: usize = 0;
        while (i < spec.deps.len) {
            const dep_id = spec.deps[i];
            if (!node.hasDep(dep_id)) {
                const dep_owned = dupeBytes(_.alloc, dep_id)?;
                errdefer if (dep_owned.len > 0) unsafe { _.alloc.free(dep_owned); }
                node.deps.push(dep_owned) catch return HarnessError.OutOfMemory;
            }
            i += 1;
        }

        const idx = run.nodes.items.len;
        const stable_key = node.node_id;
        run.nodes.push(node) catch return HarnessError.OutOfMemory;
        run.node_index.put(stable_key, idx) catch return HarnessError.OutOfMemory;
        run.updated_at_ms = now_ms;
    }

    // Adds a dependency edge `node_id -> dep_id` (meaning `node_id` depends on `dep_id`)
    // with real-time cycle detection (`CycleDetected`).
    pub fn addDependency(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        node_id: []const u8,
        dep_id: []const u8,
        now_ms: i64,
    ): void! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        if (run.status != .Active && run.status != .BudgetHalted && run.status != .NeedsHuman) {
            return HarnessError.RunNotActive;
        }
        if (std.mem.eql(u8, node_id, dep_id)) {
            return HarnessError.SelfDependency;
        }
        const node_idx = run.findNodeIndex(node_id) orelse return HarnessError.NodeNotFound;
        const dep_idx = run.findNodeIndex(dep_id) orelse return HarnessError.MissingDependency;

        if (run.nodes.items[node_idx].hasDep(dep_id)) {
            return;
        }

        // Cycle check: adding edge (node_idx depends on dep_idx) creates a cycle iff
        // `dep_idx` already transitively depends on `node_idx`.
        if (_.hasDependencyPath(run, dep_idx, node_idx)?) {
            return HarnessError.CycleDetected;
        }

        const dep_owned = dupeBytes(_.alloc, dep_id)?;
        errdefer if (dep_owned.len > 0) unsafe { _.alloc.free(dep_owned); }
        run.nodes.items[node_idx].deps.push(dep_owned) catch return HarnessError.OutOfMemory;
        run.nodes.items[node_idx].updated_at_ms = now_ms;
        run.updated_at_ms = now_ms;
    }

    // Returns true if `start_idx` transitively depends on `target_idx`.
    fn hasDependencyPath(run: *const PlanRun, start_idx: usize, target_idx: usize): bool! {
        const n = run.nodes.items.len;
        if (n == 0) {
            return false;
        }
        let visited = unsafe { _.alloc.alloc(u8, n) } catch return HarnessError.OutOfMemory;
        defer unsafe { _.alloc.free(visited); }
        @memset(visited, 0);

        let stack = ManagedVec<usize>.init(_.alloc);
        defer stack.deinit();

        stack.push(start_idx) catch return HarnessError.OutOfMemory;
        visited[start_idx] = 1;

        while (stack.items.len > 0) {
            const cur = stack.pop().?;
            if (cur == target_idx) {
                return true;
            }
            const nd = &run.nodes.items[cur];
            let i: usize = 0;
            while (i < nd.deps.items.len) {
                const next_idx_opt = run.findNodeIndex(nd.deps.items[i]);
                if (next_idx_opt != null) {
                    const next_idx = next_idx_opt.?;
                    if (visited[next_idx] == 0) {
                        visited[next_idx] = 1;
                        stack.push(next_idx) catch return HarnessError.OutOfMemory;
                    }
                }
                i += 1;
            }
        }
        return false;
    }

    // ------------------------------------------------------------------------
    // 4.2 Parallel Fan-Out Dispatch & Task Execution
    // ------------------------------------------------------------------------

    pub fn claimReadyTasks(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        run_id: []const u8,
        max_parallel: usize,
        now_ms: i64,
    ): ClaimBatch! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        if (run.status != .Active) {
            return HarnessError.RunNotActive;
        }

        let batch = ClaimBatch { tasks: ManagedVec<ClaimedTask>.init(out_alloc) };
        errdefer batch.deinit(out_alloc);

        if (max_parallel == 0 || run.nodes.items.len == 0) {
            return batch;
        }

        // Collect all ready Pending node indices
        let ready = ManagedVec<usize>.init(_.alloc);
        defer ready.deinit();

        let i: usize = 0;
        while (i < run.nodes.items.len) {
            if (run.nodes.items[i].status == .Pending && run.areDepsVerified(i)) {
                ready.push(i) catch return HarnessError.OutOfMemory;
            }
            i += 1;
        }

        // Stable insertion sort by priority descending (tie-break by insertion order)
        let a: usize = 1;
        while (a < ready.items.len) {
            const key_idx = ready.items[a];
            const key_prio = run.nodes.items[key_idx].priority;
            let b: usize = a;
            while (b > 0 && run.nodes.items[ready.items[b - 1]].priority < key_prio) {
                ready.items[b] = ready.items[b - 1];
                b -= 1;
            }
            ready.items[b] = key_idx;
            a += 1;
        }

        const take = if (ready.items.len < max_parallel) ready.items.len else max_parallel;
        let k: usize = 0;
        while (k < take) {
            const idx = ready.items[k];
            const node = &run.nodes.items[idx];

            let claimed = ClaimedTask {
                run_id: dupeBytes(out_alloc, run.run_id)?,
                node_id: dupeBytes(out_alloc, node.node_id)?,
                role: dupeBytes(out_alloc, node.role)?,
                prompt: dupeBytes(out_alloc, node.prompt)?,
                revision: node.revision,
                retries: node.retries,
                last_feedback: dupeBytes(out_alloc, node.last_feedback)?,
            };
            errdefer claimed.deinit(out_alloc);

            batch.tasks.push(claimed) catch return HarnessError.OutOfMemory;
            k += 1;
        }

        // Commit state transitions only after all allocations succeeded
        let m: usize = 0;
        while (m < take) {
            const idx = ready.items[m];
            run.nodes.items[idx].status = .Running;
            run.nodes.items[idx].updated_at_ms = now_ms;
            m += 1;
        }
        if (take > 0) {
            run.updated_at_ms = now_ms;
        }

        return batch;
    }

    pub fn submitOutput(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        node_id: []const u8,
        output: []const u8,
        usage: UsageDelta,
        now_ms: i64,
    ): void! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        if (run.status != .Active) {
            return HarnessError.RunNotActive;
        }
        const node_idx = run.findNodeIndex(node_id) orelse return HarnessError.NodeNotFound;
        let node = &run.nodes.items[node_idx];
        if (node.status != .Running) {
            return HarnessError.InvalidState;
        }

        // Check hard budget before committing
        if (run.budget.wouldExceed(usage)) {
            run.budget.addUsage(usage);
            run.status = .BudgetHalted;
            // Revert in-flight node back to Pending so it can resume cleanly after budget expansion
            node.status = .Pending;
            node.updated_at_ms = now_ms;
            run.updated_at_ms = now_ms;
            return HarnessError.BudgetExceeded;
        }

        node.output = swapOwnedBytes(_.alloc, node.output, output)?;
        run.budget.addUsage(usage);
        node.status = .InReview;
        node.updated_at_ms = now_ms;
        run.updated_at_ms = now_ms;
    }

    pub fn failTask(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        node_id: []const u8,
        reason: []const u8,
        usage: UsageDelta,
        now_ms: i64,
    ): NodeStatus! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        if (run.status != .Active) {
            return HarnessError.RunNotActive;
        }
        const node_idx = run.findNodeIndex(node_id) orelse return HarnessError.NodeNotFound;
        let node = &run.nodes.items[node_idx];
        if (node.status != .Running) {
            return HarnessError.InvalidState;
        }

        if (run.budget.wouldExceed(usage)) {
            run.budget.addUsage(usage);
            run.status = .BudgetHalted;
            node.status = .Pending;
            node.updated_at_ms = now_ms;
            run.updated_at_ms = now_ms;
            return HarnessError.BudgetExceeded;
        }

        run.budget.addUsage(usage);
        node.last_feedback = swapOwnedBytes(_.alloc, node.last_feedback, reason)?;

        if (node.retries < node.max_retries) {
            node.retries += 1;
            node.status = .Pending;
        } else {
            node.status = .Failed;
            if (run.abort_downstream_on_reject) {
                _.cascadeCancelDownstream(run, node_idx, now_ms)?;
            }
            _.reconcileRunStatus(run, now_ms);
        }

        node.updated_at_ms = now_ms;
        run.updated_at_ms = now_ms;
        return node.status;
    }

    // ------------------------------------------------------------------------
    // 4.3 Critique & Verify Loop + HITL Escalation
    // ------------------------------------------------------------------------

    pub fn submitCritique(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        node_id: []const u8,
        decision: CritiqueDecision,
        feedback: []const u8,
        score_bps: u32,
        usage: UsageDelta,
        now_ms: i64,
    ): NodeStatus! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        if (run.status != .Active) {
            return HarnessError.RunNotActive;
        }
        const node_idx = run.findNodeIndex(node_id) orelse return HarnessError.NodeNotFound;
        let node = &run.nodes.items[node_idx];
        if (node.status != .InReview) {
            return HarnessError.InvalidState;
        }

        if (run.budget.wouldExceed(usage)) {
            run.budget.addUsage(usage);
            run.status = .BudgetHalted;
            run.updated_at_ms = now_ms;
            return HarnessError.BudgetExceeded;
        }

        let rec = CritiqueRecord {
            revision: node.revision,
            decision: decision,
            score_bps: score_bps,
            feedback: dupeBytes(_.alloc, feedback)?,
            timestamp_ms: now_ms,
        };
        errdefer rec.deinit(_.alloc);

        node.last_feedback = swapOwnedBytes(_.alloc, node.last_feedback, feedback)?;
        node.critiques.push(rec) catch return HarnessError.OutOfMemory;
        node.last_score_bps = score_bps;
        run.budget.addUsage(usage);

        switch (decision) {
            .Approve => {
                node.status = .Verified;
            },
            .Revise => {
                node.revision += 1;
                if (node.revision > node.max_revisions) {
                    node.status = .NeedsHuman;
                    run.status = .NeedsHuman;
                } else {
                    node.status = .Pending;
                }
            },
            .Reject => {
                node.status = .Failed;
                if (run.abort_downstream_on_reject) {
                    _.cascadeCancelDownstream(run, node_idx, now_ms)?;
                }
            },
        }

        node.updated_at_ms = now_ms;
        run.updated_at_ms = now_ms;
        if (run.status == .Active) {
            _.reconcileRunStatus(run, now_ms);
        }
        return node.status;
    }

    pub fn resolveHumanIntervention(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        node_id: []const u8,
        decision: CritiqueDecision,
        feedback: []const u8,
        override_output: []const u8,
        now_ms: i64,
    ): NodeStatus! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        if (run.status != .NeedsHuman && run.status != .Active) {
            return HarnessError.InvalidState;
        }
        const node_idx = run.findNodeIndex(node_id) orelse return HarnessError.NodeNotFound;
        let node = &run.nodes.items[node_idx];
        if (node.status != .NeedsHuman) {
            return HarnessError.InvalidState;
        }

        if (override_output.len > 0) {
            node.output = swapOwnedBytes(_.alloc, node.output, override_output)?;
        }
        node.last_feedback = swapOwnedBytes(_.alloc, node.last_feedback, feedback)?;

        let rec = CritiqueRecord {
            revision: node.revision,
            decision: decision,
            score_bps: if (decision == .Approve) 10_000 else 0,
            feedback: dupeBytes(_.alloc, feedback)?,
            timestamp_ms: now_ms,
        };
        errdefer rec.deinit(_.alloc);
        node.critiques.push(rec) catch return HarnessError.OutOfMemory;

        switch (decision) {
            .Approve => {
                node.status = .Verified;
                node.last_score_bps = 10_000;
            },
            .Revise => {
                // Reset revision counter to allow another autonomous attempt
                node.revision = 0;
                node.status = .Pending;
            },
            .Reject => {
                node.status = .Failed;
                if (run.abort_downstream_on_reject) {
                    _.cascadeCancelDownstream(run, node_idx, now_ms)?;
                }
            },
        }

        node.updated_at_ms = now_ms;
        run.updated_at_ms = now_ms;

        // Check if any other node still needs human intervention
        let still_human = false;
        let i: usize = 0;
        while (i < run.nodes.items.len) {
            if (run.nodes.items[i].status == .NeedsHuman) {
                still_human = true;
                break;
            }
            i += 1;
        }
        if (!still_human) {
            run.status = .Active;
            _.reconcileRunStatus(run, now_ms);
        }
        return node.status;
    }

    // ------------------------------------------------------------------------
    // 4.4 Budget Expansion, Cancellation & Progress Observability
    // ------------------------------------------------------------------------

    pub fn expandBudget(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        new_max_steps: u64,
        new_max_tokens: u64,
        new_max_cost_micros: u64,
        now_ms: i64,
    ): RunStatus! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        run.budget.max_steps = new_max_steps;
        run.budget.max_tokens = new_max_tokens;
        run.budget.max_cost_micros = new_max_cost_micros;
        if (run.status == .BudgetHalted && !run.budget.isExceeded()) {
            run.status = .Active;
            _.reconcileRunStatus(run, now_ms);
        }
        run.updated_at_ms = now_ms;
        return run.status;
    }

    pub fn cancelRun(*_, tenant_id: []const u8, run_id: []const u8, now_ms: i64): usize! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        let run = &_.runs.items[run_idx];
        let cancelled_count: usize = 0;
        let i: usize = 0;
        while (i < run.nodes.items.len) {
            const st = run.nodes.items[i].status;
            if (st == .Pending || st == .Running || st == .InReview || st == .NeedsHuman) {
                run.nodes.items[i].status = .Cancelled;
                run.nodes.items[i].updated_at_ms = now_ms;
                cancelled_count += 1;
            }
            i += 1;
        }
        run.status = .Cancelled;
        run.updated_at_ms = now_ms;
        return cancelled_count;
    }

    pub fn getProgress(*_, tenant_id: []const u8, run_id: []const u8): RunProgress! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        const run = &_.runs.items[run_idx];
        let prog = RunProgress {
            status: run.status,
            total_nodes: run.nodes.items.len,
            pending_nodes: 0,
            running_nodes: 0,
            in_review_nodes: 0,
            verified_nodes: 0,
            failed_nodes: 0,
            cancelled_nodes: 0,
            needs_human_nodes: 0,
            ready_nodes: 0,
            steps_used: run.budget.steps_used,
            tokens_used: run.budget.tokens_used,
            cost_micros: run.budget.cost_micros,
            completion_bps: 0,
        };

        let i: usize = 0;
        while (i < run.nodes.items.len) {
            const st = run.nodes.items[i].status;
            switch (st) {
                .Pending => {
                    prog.pending_nodes += 1;
                    if (run.areDepsVerified(i)) {
                        prog.ready_nodes += 1;
                    }
                },
                .Running => {
                    prog.running_nodes += 1;
                },
                .InReview => {
                    prog.in_review_nodes += 1;
                },
                .Verified => {
                    prog.verified_nodes += 1;
                },
                .Failed => {
                    prog.failed_nodes += 1;
                },
                .Cancelled => {
                    prog.cancelled_nodes += 1;
                },
                .NeedsHuman => {
                    prog.needs_human_nodes += 1;
                },
            }
            i += 1;
        }

        if (prog.total_nodes > 0) {
            prog.completion_bps = ((prog.verified_nodes * 10_000) / prog.total_nodes) as u32;
        }
        return prog;
    }

    pub fn getNodeSnapshot(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        run_id: []const u8,
        node_id: []const u8,
    ): NodeSnapshot! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        const run = &_.runs.items[run_idx];
        const idx = run.findNodeIndex(node_id) orelse return HarnessError.NodeNotFound;
        const node = &run.nodes.items[idx];

        let snap = NodeSnapshot {
            node_id: dupeBytes(out_alloc, node.node_id)?,
            role: dupeBytes(out_alloc, node.role)?,
            status: node.status,
            revision: node.revision,
            max_revisions: node.max_revisions,
            retries: node.retries,
            max_retries: node.max_retries,
            priority: node.priority,
            output: dupeBytes(out_alloc, node.output)?,
            last_feedback: dupeBytes(out_alloc, node.last_feedback)?,
            last_score_bps: node.last_score_bps,
            critique_count: node.critiques.items.len,
        };
        errdefer snap.deinit(out_alloc);
        return snap;
    }

    pub fn listTenantRuns(out_alloc: std.mem.Allocator, tenant_id: []const u8): RunList! {
        if (tenant_id.len == 0) {
            return HarnessError.EmptyTenantId;
        }
        let list = RunList { run_ids: ManagedVec<[]u8>.init(out_alloc) };
        errdefer list.deinit(out_alloc);

        let i: usize = 0;
        while (i < _.runs.items.len) {
            if (std.mem.eql(u8, _.runs.items[i].tenant_id, tenant_id)) {
                const rid = dupeBytes(out_alloc, _.runs.items[i].run_id)?;
                errdefer if (rid.len > 0) unsafe { out_alloc.free(rid); }
                list.run_ids.push(rid) catch return HarnessError.OutOfMemory;
            }
            i += 1;
        }
        return list;
    }

    pub fn deleteTenant(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) {
            return HarnessError.EmptyTenantId;
        }

        // Rebuild run_index after removing matching runs
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.runs.items.len) {
            if (std.mem.eql(u8, _.runs.items[i].tenant_id, tenant_id)) {
                let dead = _.runs.orderedRemove(i).?;
                dead.deinit(_.alloc);
                removed += 1;
            } else {
                i += 1;
            }
        }

        if (removed > 0) {
            _.run_index.clearRetainingCapacity();

            let j: usize = 0;
            while (j < _.runs.items.len) {
                const key = makeRunKey(_.alloc, _.runs.items[j].tenant_id, _.runs.items[j].run_id)?;
                defer unsafe { _.alloc.free(key); }
                _.run_index.put(key, j) catch return HarnessError.OutOfMemory;
                j += 1;
            }
        }
        return removed;
    }

    pub fn totalRuns(): usize {
        return _.runs.items.len;
    }

    // ------------------------------------------------------------------------
    // 4.5 Zstd ("HRN1") Checkpoint & Cross-Instance Resume
    // ------------------------------------------------------------------------

    pub fn checkpointRun(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        run_id: []const u8,
    ): CheckpointArchive! {
        const run_idx = _.requireRunIndex(tenant_id, run_id)?;
        const run = &_.runs.items[run_idx];
        const raw = serializeRunPayload(_.alloc, run)?;
        defer unsafe { _.alloc.free(raw); }

        if (raw.len > _.max_checkpoint_bytes || raw.len > 0xFFFF_FFFF) {
            return HarnessError.InvalidCheckpoint;
        }

        const raw_checksum = fnv1a64(raw);
        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return HarnessError.CompressionFailed;
        };
        defer unsafe { _.alloc.free(compressed); }

        if (compressed.len > 0xFFFF_FFFF) {
            return HarnessError.CompressionFailed;
        }

        const total_len = HRN_HEADER_SIZE + compressed.len;
        let frame = unsafe { out_alloc.alloc(u8, total_len) } catch return HarnessError.OutOfMemory;
        errdefer unsafe { out_alloc.free(frame); }

        @memcpy(frame[0..4], HRN_MAGIC);
        frame[4] = HRN_VERSION;
        frame[5] = HRN_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        writeU32LE(frame, 8, raw.len as u32);
        writeU32LE(frame, 12, compressed.len as u32);
        writeU64LE(frame, 16, raw_checksum);
        writeU64LE(frame, 24, 0);
        writeI32LE(frame, 32, _.zstd_level);
        @memcpy(frame[HRN_HEADER_SIZE..total_len], compressed);

        let fhash = fnv1a64Update(FNV_OFFSET_BASIS, frame[0..24]);
        fhash = fnv1a64Update(fhash, frame[32..HRN_HEADER_SIZE]);
        fhash = fnv1a64Update(fhash, compressed);
        writeU64LE(frame, 24, fhash);

        const ratio = if (frame.len > 0) (raw.len as f64) / (frame.len as f64) else 1.0;

        return CheckpointArchive {
            bytes: frame,
            raw_size: raw.len,
            compressed_size: compressed.len,
            compression_ratio: ratio,
            raw_checksum: raw_checksum,
            frame_checksum: fhash,
        };
    }

    pub fn resumeRun(
        *_,
        expected_tenant_id: []const u8,
        archive_bytes: []const u8,
        now_ms: i64,
    ): void! {
        if (expected_tenant_id.len == 0) {
            return HarnessError.EmptyTenantId;
        }

        const hdr = inspectCheckpointHeader(archive_bytes)?;
        const plain = zstdDecompress(_.alloc, hdr.compressed_payload, _.max_checkpoint_bytes) catch {
            return HarnessError.DecompressionFailed;
        };
        defer unsafe { _.alloc.free(plain); }

        if (plain.len != (hdr.raw_size as usize)) {
            return HarnessError.InvalidCheckpoint;
        }
        if (fnv1a64(plain) != hdr.raw_checksum) {
            return HarnessError.ChecksumMismatch;
        }

        let run = deserializeRunPayload(_.alloc, plain)?;
        errdefer run.deinit(_.alloc);

        if (!std.mem.eql(u8, run.tenant_id, expected_tenant_id)) {
            return HarnessError.TenantMismatch;
        }

        const key = makeRunKey(_.alloc, run.tenant_id, run.run_id)?;
        defer unsafe { _.alloc.free(key); }

        if (_.run_index.get(key) != null) {
            return HarnessError.DuplicateRun;
        }

        run.updated_at_ms = now_ms;
        const idx = _.runs.items.len;
        _.runs.push(run) catch return HarnessError.OutOfMemory;
        errdefer {
            let popped = _.runs.pop();
            if (popped != null) {
                let p = popped.?;
                p.deinit(_.alloc);
            }
        }
        _.run_index.put(key, idx) catch return HarnessError.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 4.6 Internal DAG Cascade & Run Reconciliation Helpers
    // ------------------------------------------------------------------------

    fn cascadeCancelDownstream(*_, run: *PlanRun, failed_idx: usize, now_ms: i64): void! {
        const n = run.nodes.items.len;
        if (n == 0) {
            return;
        }
        let cancelled = unsafe { _.alloc.alloc(u8, n) } catch return HarnessError.OutOfMemory;
        defer unsafe { _.alloc.free(cancelled); }
        @memset(cancelled, 0);
        cancelled[failed_idx] = 1;

        let changed = true;
        while (changed) {
            changed = false;
            let i: usize = 0;
            while (i < n) {
                if (cancelled[i] == 0) {
                    let nd = &run.nodes.items[i];
                    let d: usize = 0;
                    while (d < nd.deps.items.len) {
                        const dep_idx_opt = run.findNodeIndex(nd.deps.items[d]);
                        if (dep_idx_opt != null && cancelled[dep_idx_opt.?] == 1) {
                            cancelled[i] = 1;
                            changed = true;
                            if (!nd.status.isTerminal()) {
                                nd.status = .Cancelled;
                                nd.updated_at_ms = now_ms;
                            }
                            break;
                        }
                        d += 1;
                    }
                }
                i += 1;
            }
        }
    }

    fn reconcileRunStatus(run: *PlanRun, now_ms: i64) {
        if (run.nodes.items.len == 0) {
            return;
        }
        let all_verified = true;
        let has_active_work = false;
        let has_failed = false;
        let has_human = false;

        let i: usize = 0;
        while (i < run.nodes.items.len) {
            const st = run.nodes.items[i].status;
            switch (st) {
                .Verified => {},
                .Pending, .Running, .InReview => {
                    all_verified = false;
                    has_active_work = true;
                },
                .NeedsHuman => {
                    all_verified = false;
                    has_human = true;
                },
                .Failed => {
                    all_verified = false;
                    has_failed = true;
                },
                .Cancelled => {
                    all_verified = false;
                },
            }
            i += 1;
        }

        if (all_verified) {
            run.status = .Completed;
            run.updated_at_ms = now_ms;
        } else if (has_human) {
            run.status = .NeedsHuman;
            run.updated_at_ms = now_ms;
        } else if (!has_active_work && has_failed) {
            run.status = .Failed;
            run.updated_at_ms = now_ms;
        }
    }
}

// ============================================================================
// 5. DeepSeek Harness Modular Base Subsystems (Pure-CP Zero-FFI Strict-RAII)
// ============================================================================
export * from "./pluginKernel.cp";
export * from "./compactionSpill.cp";
export * from "./guardInteraction.cp";
export * from "./subagentTeam.cp";

// ============================================================================
// 6. Google Harness2 Self-Evolution & Comparative Search Subsystems (v0.3.0)
// ============================================================================
export * from "./harnessSpec.cp";
export * from "./experienceLedger.cp";
export * from "./proposeProbeCompose.cp";

// ============================================================================
// 7. DeerFlow 2.0 Subagent Batch Robustness Subsystems (v0.4.0)
// ============================================================================
export * from "./subagentBatches.cp";

// ============================================================================
// 8. Hermes Agent PTC RPC & Deferred Tool Search Subsystems (v0.5.0)
// ============================================================================
export * from "./ptcRpc.cp";
export * from "./toolDeferral.cp";

