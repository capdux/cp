// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
export error HarnessError { OutOfMemory, EmptyTenantId, EmptyRunId, EmptyNodeId, DuplicateRun, DuplicateNode, RunNotFound, NodeNotFound, MissingDependency, SelfDependency, CycleDetected, InvalidState, RunNotActive, BudgetExceeded, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidCheckpoint, UnsupportedCheckpointVersion, ChecksumMismatch, TenantMismatch }

export enum RunStatus {
    Active = 0,
    Completed = 1,
    Failed = 2,
    Cancelled = 3,
    BudgetHalted = 4,
    NeedsHuman = 5
}

export enum NodeStatus {
    Pending = 0,
    Running = 1,
    InReview = 2,
    Verified = 3,
    Failed = 4,
    Cancelled = 5,
    NeedsHuman = 6
}

export enum CritiqueDecision {
    Approve = 0,
    Revise = 1,
    Reject = 2
}

export class RunBudget {
    max_steps: u64,
    max_tokens: u64,
    max_cost_micros: u64,
    steps_used: u64,
    tokens_used: u64,
    cost_micros: u64,
    fn isExceeded(): bool;
    fn wouldExceed(delta: UsageDelta): bool;
    fn addUsage(_: auto, delta: UsageDelta);
    fn remainingSteps(): u64;
    fn remainingTokens(): u64;
    fn remainingCostMicros(): u64;
}

export class UsageDelta {
    steps: u64,
    tokens: u64,
    cost_micros: u64,
}

export class TaskNodeSpec {
    node_id: &[]u8,
    role: &[]u8,
    prompt: &[]u8,
    deps: &[]&[]u8,
    max_revisions: u32,
    max_retries: u32,
    priority: u32,
}

export class CritiqueRecord {
    revision: u32,
    decision: CritiqueDecision,
    score_bps: u32,
    feedback: []u8,
    timestamp_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TaskNode {
    node_id: []u8,
    role: []u8,
    prompt: []u8,
    deps: ManagedVec<[]u8>,
    status: NodeStatus,
    max_revisions: u32,
    revision: u32,
    max_retries: u32,
    retries: u32,
    priority: u32,
    output: []u8,
    last_feedback: []u8,
    last_score_bps: u32,
    created_at_ms: i64,
    updated_at_ms: i64,
    critiques: ManagedVec<CritiqueRecord>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasDep(dep_id: &[]u8): bool;
}

export class ClaimedTask {
    run_id: []u8,
    node_id: []u8,
    role: []u8,
    prompt: []u8,
    revision: u32,
    retries: u32,
    last_feedback: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ClaimBatch {
    tasks: ManagedVec<ClaimedTask>,
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NodeSnapshot {
    node_id: []u8,
    role: []u8,
    status: NodeStatus,
    revision: u32,
    max_revisions: u32,
    retries: u32,
    max_retries: u32,
    priority: u32,
    output: []u8,
    last_feedback: []u8,
    last_score_bps: u32,
    critique_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RunProgress {
    status: RunStatus,
    total_nodes: usize,
    pending_nodes: usize,
    running_nodes: usize,
    in_review_nodes: usize,
    verified_nodes: usize,
    failed_nodes: usize,
    cancelled_nodes: usize,
    needs_human_nodes: usize,
    ready_nodes: usize,
    steps_used: u64,
    tokens_used: u64,
    cost_micros: u64,
    completion_bps: u32,
}

export class CheckpointHeader {
    version: u8,
    flags: u8,
    zstd_level: i32,
    raw_size: u32,
    compressed_size: u32,
    raw_checksum: u64,
    frame_checksum: u64,
    compressed_payload: &[]u8,
}

export class CheckpointArchive {
    bytes: []u8,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio: f64,
    raw_checksum: u64,
    frame_checksum: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RunList {
    run_ids: ManagedVec<[]u8>,
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PlanRun {
    tenant_id: []u8,
    run_id: []u8,
    goal: []u8,
    status: RunStatus,
    budget: RunBudget,
    abort_downstream_on_reject: bool,
    created_at_ms: i64,
    updated_at_ms: i64,
    nodes: ManagedVec<TaskNode>,
    node_index: ManagedStringMap<usize>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findNodeIndex(node_id: &[]u8): usize?;
    fn areDepsVerified(node_idx: usize): bool;
}

export fn fnv1a64(data: &[]u8): u64;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn validateZstdLevel(level: i32): !void;
export fn dupeBytes(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn swapOwnedBytes(alloc: std.mem.Allocator, old: []u8, src: &[]u8): ![]u8;
export fn makeRunKey(alloc: std.mem.Allocator, tenant_id: &[]u8, run_id: &[]u8): ![]u8;
export fn writeU32LE(buf: []u8, offset: usize, val: u32);
export fn readU32LE(buf: &[]u8, offset: usize): u32;
export fn writeI32LE(buf: []u8, offset: usize, val: i32);
export fn readI32LE(buf: &[]u8, offset: usize): i32;
export fn writeU64LE(buf: []u8, offset: usize, val: u64);
export fn readU64LE(buf: &[]u8, offset: usize): u64;
export fn appendU8(out: &mut OwnedBytes, v: u8): !void;
export fn appendU32LE(out: &mut OwnedBytes, v: u32): !void;
export fn appendU64LE(out: &mut OwnedBytes, v: u64): !void;
export fn appendI64LE(out: &mut OwnedBytes, v: i64): !void;
export fn appendBytes(out: &mut OwnedBytes, s: &[]u8): !void;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
}

export fn serializeRunPayload(alloc: std.mem.Allocator, run: &PlanRun): ![]u8;
export fn deserializeRunPayload(alloc: std.mem.Allocator, raw: &[]u8): !PlanRun;
export fn inspectCheckpointHeader(archive_bytes: &[]u8): !CheckpointHeader;
export class HarnessOrchestrator {
    alloc: std.mem.Allocator,
    zstd_level: i32,
    max_checkpoint_bytes: usize,
    runs: ManagedVec<PlanRun>,
    run_index: ManagedStringMap<usize>,
    fn init(alloc: std.mem.Allocator): HarnessOrchestrator;
    fn initWithOptions(alloc: std.mem.Allocator, zstd_level: i32, max_checkpoint_bytes: usize): !HarnessOrchestrator;
    fn __cp_deinit(_: &mut HarnessOrchestrator);
    fn deinit(_: auto);
    fn releaseAll(_: auto);
    fn lookupRunIndex(tenant_id: &[]u8, run_id: &[]u8): !usize?;
    fn requireRunIndex(tenant_id: &[]u8, run_id: &[]u8): !usize;
    fn createRun(_: auto, tenant_id: &[]u8, run_id: &[]u8, goal: &[]u8, budget: RunBudget, now_ms: i64): !void;
    fn setAbortDownstreamOnReject(_: auto, tenant_id: &[]u8, run_id: &[]u8, enabled: bool): !void;
    fn addNode(_: auto, tenant_id: &[]u8, run_id: &[]u8, spec: TaskNodeSpec, now_ms: i64): !void;
    fn addDependency(_: auto, tenant_id: &[]u8, run_id: &[]u8, node_id: &[]u8, dep_id: &[]u8, now_ms: i64): !void;
    fn hasDependencyPath(run: &PlanRun, start_idx: usize, target_idx: usize): !bool;
    fn claimReadyTasks(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, run_id: &[]u8, max_parallel: usize, now_ms: i64): !ClaimBatch;
    fn submitOutput(_: auto, tenant_id: &[]u8, run_id: &[]u8, node_id: &[]u8, output: &[]u8, usage: UsageDelta, now_ms: i64): !void;
    fn failTask(_: auto, tenant_id: &[]u8, run_id: &[]u8, node_id: &[]u8, reason: &[]u8, usage: UsageDelta, now_ms: i64): !NodeStatus;
    fn submitCritique(_: auto, tenant_id: &[]u8, run_id: &[]u8, node_id: &[]u8, decision: CritiqueDecision, feedback: &[]u8, score_bps: u32, usage: UsageDelta, now_ms: i64): !NodeStatus;
    fn resolveHumanIntervention(_: auto, tenant_id: &[]u8, run_id: &[]u8, node_id: &[]u8, decision: CritiqueDecision, feedback: &[]u8, override_output: &[]u8, now_ms: i64): !NodeStatus;
    fn expandBudget(_: auto, tenant_id: &[]u8, run_id: &[]u8, new_max_steps: u64, new_max_tokens: u64, new_max_cost_micros: u64, now_ms: i64): !RunStatus;
    fn cancelRun(_: auto, tenant_id: &[]u8, run_id: &[]u8, now_ms: i64): !usize;
    fn getProgress(_: auto, tenant_id: &[]u8, run_id: &[]u8): !RunProgress;
    fn getNodeSnapshot(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, run_id: &[]u8, node_id: &[]u8): !NodeSnapshot;
    fn listTenantRuns(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !RunList;
    fn deleteTenant(_: auto, tenant_id: &[]u8): !usize;
    fn totalRuns(): usize;
    fn checkpointRun(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, run_id: &[]u8): !CheckpointArchive;
    fn resumeRun(_: auto, expected_tenant_id: &[]u8, archive_bytes: &[]u8, now_ms: i64): !void;
    fn cascadeCancelDownstream(_: auto, run: &mut PlanRun, failed_idx: usize, now_ms: i64): !void;
    fn reconcileRunStatus(run: &mut PlanRun, now_ms: i64);
}

export * from "./pluginKernel.cp";
export * from "./compactionSpill.cp";
export * from "./guardInteraction.cp";
export * from "./subagentTeam.cp";
export * from "./harnessSpec.cp";
export * from "./experienceLedger.cp";
export * from "./proposeProbeCompose.cp";
export * from "./subagentBatches.cp";
export * from "./ptcRpc.cp";
export * from "./toolDeferral.cp";
