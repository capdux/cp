// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error StateMachineError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyWorkflowId, EmptyWorkflowType, EmptyStepId, EmptyStepName, EmptyCompensationId, EmptyActionName, EmptySignalName, EmptyTimerId, InvalidTimestamp, InvalidMaxSteps, InvalidMaxAttempts, TenantNotFound, TenantAlreadyExists, TenantCapacityExceeded, WorkflowNotFound, WorkflowAlreadyExists, WorkflowCapacityExceeded, WorkflowNotRunning, WorkflowAlreadyTerminal, WorkflowNotSuspended, WorkflowNotCompensating, StepNotFound, StepAlreadyInProgress, StepNotRunning, StepCapacityExceeded, MaxStepsExceeded, StepInputMismatch, CompensationNotFound, CompensationAlreadyExists, CompensationCapacityExceeded, CompensationNotRunning, CompensationOrderViolation, NoPendingCompensation, SignalBufferFull, SignalNameMismatch, TimerNotDue, TimerIdMismatch, CrossTenantAccessDenied, ArchiveTooSmall, ArchiveTooLarge, InvalidArchiveMagic, UnsupportedArchiveVersion, UnsupportedArchiveFlags, ChecksumMismatch, CorruptArchive, ZstdError }

export enum WorkflowStatus {
    Running = 0,
    SuspendedSignal = 1,
    SuspendedTimer = 2,
    Compensating = 3,
    Completed = 4,
    Compensated = 5,
    Failed = 6,
    CompensationFailed = 7,
    Cancelled = 8
}

export enum StepStatus {
    Running = 0,
    Completed = 1,
    Failed = 2,
    Skipped = 3
}

export enum StepBeginOutcome {
    ExecuteNew = 0,
    ReplayedHit = 1,
    RetryFailed = 2
}

export enum CompensationStatus {
    Registered = 0,
    Running = 1,
    Succeeded = 2,
    Failed = 3
}

export enum SignalWaitOutcome {
    DeliveredImmediately = 0,
    Suspended = 1
}

export enum WakeReason {
    TimerDue = 0,
    SignalTimeout = 1
}

export enum EventKind {
    WorkflowStarted = 0,
    StepStarted = 1,
    StepReplayed = 2,
    StepCompleted = 3,
    StepFailed = 4,
    CompensationRegistered = 5,
    SagaRollbackStarted = 6,
    CompensationStarted = 7,
    CompensationSucceeded = 8,
    CompensationFailed = 9,
    SignalBuffered = 10,
    SignalWaitStarted = 11,
    SignalDelivered = 12,
    TimerScheduled = 13,
    TimerFired = 14,
    WorkflowCompleted = 15,
    WorkflowFailed = 16,
    WorkflowCompensated = 17,
    WorkflowCancelled = 18
}

export class StateMachineConfig {
    max_tenants: usize,
    max_workflows_per_tenant: usize,
    max_steps_per_workflow: usize,
    max_compensations_per_workflow: usize,
    max_buffered_signals_per_workflow: usize,
    max_history_events_per_workflow: usize,
    default_max_compensation_attempts: u32,
    default_zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class StartWorkflowInput {
    tenant_id: &[]u8,
    workflow_id: &[]u8,
    workflow_type: &[]u8,
    idempotency_key: &[]u8,
    input_payload: &[]u8,
    max_steps: u32,
    now_ms: i64,
}

export class StartWorkflowResult {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    workflow_id: []u8,
    created: bool,
    deduplicated: bool,
    status: WorkflowStatus,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut StartWorkflowResult);
}

export class BeginStepInput {
    tenant_id: &[]u8,
    workflow_id: &[]u8,
    step_id: &[]u8,
    step_name: &[]u8,
    input_payload: &[]u8,
    allow_retry_failed: bool,
    verify_input_determinism: bool,
    now_ms: i64,
}

export class BeginStepResult {
    alloc: std.mem.Allocator,
    outcome: StepBeginOutcome,
    step_index: u32,
    attempt: u32,
    input_hash: u64,
    cached_output: []u8,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BeginStepResult);
}

export class CompleteStepInput {
    tenant_id: &[]u8,
    workflow_id: &[]u8,
    step_id: &[]u8,
    output_payload: &[]u8,
    now_ms: i64,
}

export class FailStepInput {
    tenant_id: &[]u8,
    workflow_id: &[]u8,
    step_id: &[]u8,
    error_code: &[]u8,
    error_message: &[]u8,
    now_ms: i64,
}

export class RegisterCompensationInput {
    tenant_id: &[]u8,
    workflow_id: &[]u8,
    step_id: &[]u8,
    compensation_id: &[]u8,
    action_name: &[]u8,
    payload: &[]u8,
    max_attempts: u32,
    now_ms: i64,
}

export class CompensationTaskView {
    alloc: std.mem.Allocator,
    compensation_id: []u8,
    step_id: []u8,
    action_name: []u8,
    payload: []u8,
    sequence: u32,
    attempt: u32,
    max_attempts: u32,
    status: CompensationStatus,
    last_error: []u8,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut CompensationTaskView);
}

export class BeginSagaRollbackResult {
    workflow_status: WorkflowStatus,
    total_compensations: u32,
    has_next_task: bool,
    next_task: CompensationTaskView?,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BeginSagaRollbackResult);
}

export class CompleteCompensationResult {
    workflow_status: WorkflowStatus,
    completed_count: u32,
    remaining_count: u32,
    has_next_task: bool,
    next_task: CompensationTaskView?,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut CompleteCompensationResult);
}

export class FailCompensationResult {
    workflow_status: WorkflowStatus,
    can_retry: bool,
    attempt: u32,
    max_attempts: u32,
    has_next_task: bool,
    next_task: CompensationTaskView?,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut FailCompensationResult);
}

export class AwaitSignalInput {
    tenant_id: &[]u8,
    workflow_id: &[]u8,
    signal_name: &[]u8,
    timeout_at_ms: i64,
    now_ms: i64,
}

export class AwaitSignalResult {
    alloc: std.mem.Allocator,
    outcome: SignalWaitOutcome,
    workflow_status: WorkflowStatus,
    signal_name: []u8,
    sender_id: []u8,
    payload: []u8,
    signal_seq: u64,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut AwaitSignalResult);
}

export class DeliverSignalInput {
    tenant_id: &[]u8,
    workflow_id: &[]u8,
    signal_name: &[]u8,
    sender_id: &[]u8,
    payload: &[]u8,
    now_ms: i64,
}

export class DeliverSignalResult {
    woke_workflow: bool,
    buffered: bool,
    signal_seq: u64,
    workflow_status: WorkflowStatus,
}

export class AwaitTimerInput {
    tenant_id: &[]u8,
    workflow_id: &[]u8,
    timer_id: &[]u8,
    fire_at_ms: i64,
    reason: &[]u8,
    now_ms: i64,
}

export class WakeTimerEntry {
    tenant_id: []u8,
    workflow_id: []u8,
    timer_or_signal_id: []u8,
    wake_reason: WakeReason,
    scheduled_at_ms: i64,
    woken_at_ms: i64,
}

export class WakeTimersReport {
    alloc: std.mem.Allocator,
    items: []WakeTimerEntry,
    woken_timers: usize,
    woken_signal_timeouts: usize,
    deinitialized: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut WakeTimersReport);
}

export class StepLogView {
    step_id: []u8,
    step_name: []u8,
    status: StepStatus,
    attempt: u32,
    replay_hits: u32,
    input_hash: u64,
    output_payload: []u8,
    error_code: []u8,
    error_message: []u8,
    started_at_ms: i64,
    finished_at_ms: i64,
}

export class CompensationLogView {
    compensation_id: []u8,
    step_id: []u8,
    action_name: []u8,
    payload: []u8,
    sequence: u32,
    status: CompensationStatus,
    attempt: u32,
    max_attempts: u32,
    last_error: []u8,
    registered_at_ms: i64,
    finished_at_ms: i64,
}

export class BufferedSignalView {
    signal_seq: u64,
    signal_name: []u8,
    sender_id: []u8,
    payload: []u8,
    received_at_ms: i64,
}

export class WorkflowSnapshotView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    workflow_id: []u8,
    workflow_type: []u8,
    idempotency_key: []u8,
    status: WorkflowStatus,
    max_steps: u32,
    input_payload: []u8,
    output_payload: []u8,
    failure_reason: []u8,
    waiting_signal_name: []u8,
    signal_timeout_at_ms: i64,
    last_signal_payload: []u8,
    waiting_timer_id: []u8,
    timer_fire_at_ms: i64,
    timer_reason: []u8,
    created_at_ms: i64,
    updated_at_ms: i64,
    completed_at_ms: i64,
    steps: []StepLogView,
    compensations: []CompensationLogView,
    buffered_signals: []BufferedSignalView,
    history_event_count: usize,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut WorkflowSnapshotView);
}

export class WorkflowSummaryView {
    tenant_id: []u8,
    workflow_id: []u8,
    workflow_type: []u8,
    status: WorkflowStatus,
    step_count: usize,
    completed_steps: usize,
    compensation_count: usize,
    buffered_signal_count: usize,
    created_at_ms: i64,
    updated_at_ms: i64,
}

export class WorkflowList {
    alloc: std.mem.Allocator,
    items: []WorkflowSummaryView,
    deinitialized: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut WorkflowList);
}

export class TenantStatsView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    workflow_count: usize,
    running_workflows: usize,
    suspended_workflows: usize,
    compensating_workflows: usize,
    completed_workflows: usize,
    compensated_workflows: usize,
    failed_workflows: usize,
    cancelled_workflows: usize,
    total_steps_executed: u64,
    total_replayed_step_hits: u64,
    total_compensations_succeeded: u64,
    total_compensations_failed: u64,
    total_signals_delivered: u64,
    total_timers_fired: u64,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TenantStatsView);
}

export class EngineMetrics {
    tenant_count: usize,
    workflow_count: usize,
    running_workflows: usize,
    suspended_workflows: usize,
    compensating_workflows: usize,
    terminal_workflows: usize,
    total_steps_executed: u64,
    total_replayed_step_hits: u64,
    total_compensations_succeeded: u64,
    total_compensations_failed: u64,
    total_signals_delivered: u64,
    total_timers_fired: u64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    tenant_count: u32,
    raw_len: u32,
    compressed_len: u32,
    raw_fnv64: u64,
    compressed_fnv64: u64,
    fn compressionRatioBps(): u32;
}

export class ArchiveImportReport {
    tenants_imported: usize,
    workflows_imported: usize,
    steps_imported: usize,
    compensations_imported: usize,
    buffered_signals_imported: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

export fn computeFnv1a64(data: &[]u8): u64;
export fn readU16LeSlice(buf: &[]u8): u16;
export fn readU32LeSlice(buf: &[]u8): u32;
export fn readU64LeSlice(buf: &[]u8): u64;
export fn writeU16LeSlice(buf: []u8, v: u16);
export fn writeU32LeSlice(buf: []u8, v: u32);
export fn writeU64LeSlice(buf: []u8, v: u64);
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeBool(_: auto, v: bool): !void;
    fn writeU32Le(_: auto, v: u32): !void;
    fn writeU64Le(_: auto, v: u64): !void;
    fn writeI64Le(_: auto, v: i64): !void;
    fn writeStr(_: auto, s: &[]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readBool(_: auto): !bool;
    fn readU32Le(_: auto): !u32;
    fn readU64Le(_: auto): !u64;
    fn readI64Le(_: auto): !i64;
    fn readStrDup(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn swapOwnedSlice(alloc: std.mem.Allocator, old_val: []u8, new_val: &[]u8): ![]u8;
export class StepRecord {
    step_id: []u8,
    step_name: []u8,
    status: StepStatus,
    attempt: u32,
    replay_hits: u32,
    input_hash: u64,
    output_payload: []u8,
    error_code: []u8,
    error_message: []u8,
    started_at_ms: i64,
    finished_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CompensationRecord {
    compensation_id: []u8,
    step_id: []u8,
    action_name: []u8,
    payload: []u8,
    sequence: u32,
    status: CompensationStatus,
    attempt: u32,
    max_attempts: u32,
    last_error: []u8,
    registered_at_ms: i64,
    finished_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BufferedSignalRecord {
    signal_seq: u64,
    signal_name: []u8,
    sender_id: []u8,
    payload: []u8,
    received_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HistoryEventRecord {
    seq: u64,
    kind: EventKind,
    timestamp_ms: i64,
    ref_id: []u8,
    detail: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class WorkflowRecord {
    workflow_id: []u8,
    workflow_type: []u8,
    idempotency_key: []u8,
    status: WorkflowStatus,
    max_steps: u32,
    input_payload: []u8,
    output_payload: []u8,
    failure_reason: []u8,
    waiting_signal_name: []u8,
    signal_timeout_at_ms: i64,
    last_signal_payload: []u8,
    waiting_timer_id: []u8,
    timer_fire_at_ms: i64,
    timer_reason: []u8,
    created_at_ms: i64,
    updated_at_ms: i64,
    completed_at_ms: i64,
    next_compensation_seq: u32,
    next_signal_seq: u64,
    next_event_seq: u64,
    steps: std.ArrayListUnmanaged(StepRecord),
    compensations: std.ArrayListUnmanaged(CompensationRecord),
    buffered_signals: std.ArrayListUnmanaged(BufferedSignalRecord),
    history: std.ArrayListUnmanaged(HistoryEventRecord),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findStepIndex(step_id: &[]u8): usize?;
    fn findCompensationIndex(compensation_id: &[]u8): usize?;
    fn findTopPendingCompensationIndex(): usize?;
    fn appendHistory(_: auto, alloc: std.mem.Allocator, max_events: usize, kind: EventKind, timestamp_ms: i64, ref_id: &[]u8, detail: &[]u8): !void;
}

export class TenantSpace {
    tenant_id: []u8,
    workflows: std.ArrayListUnmanaged(WorkflowRecord),
    total_steps_executed: u64,
    total_replayed_step_hits: u64,
    total_compensations_succeeded: u64,
    total_compensations_failed: u64,
    total_signals_delivered: u64,
    total_timers_fired: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findWorkflowIndex(workflow_id: &[]u8): usize?;
    fn findWorkflowByIdempotencyKey(key: &[]u8): usize?;
}

export class AgentStateMachine {
    alloc: std.mem.Allocator,
    config: StateMachineConfig,
    tenants: std.ArrayListUnmanaged(TenantSpace),
    deinitialized: bool,
    fn init(alloc: std.mem.Allocator): !AgentStateMachine;
    fn initWithConfig(alloc: std.mem.Allocator, config: StateMachineConfig): !AgentStateMachine;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut AgentStateMachine);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn tenantCount(): usize;
    fn ensureTenant(_: auto, tenant_id: &[]u8): !void;
    fn removeTenant(_: auto, tenant_id: &[]u8): bool;
    fn getTenantMut(_: auto, tenant_id: &[]u8): !&mut TenantSpace;
    fn requireTenantIndex(tenant_id: &[]u8): !usize;
    fn getWorkflowMut(_: auto, tenant_id: &[]u8, workflow_id: &[]u8): !struct { tenant: *TenantSpace, wf: *WorkflowRecord };
    fn startWorkflow(_: auto, alloc: std.mem.Allocator, input: StartWorkflowInput): !StartWorkflowResult;
    fn completeWorkflow(_: auto, tenant_id: &[]u8, workflow_id: &[]u8, output_payload: &[]u8, now_ms: i64): !void;
    fn failWorkflow(_: auto, tenant_id: &[]u8, workflow_id: &[]u8, reason: &[]u8, now_ms: i64): !void;
    fn cancelWorkflow(_: auto, tenant_id: &[]u8, workflow_id: &[]u8, reason: &[]u8, now_ms: i64): !void;
    fn removeWorkflow(_: auto, tenant_id: &[]u8, workflow_id: &[]u8): bool;
    fn beginStep(_: auto, alloc: std.mem.Allocator, input: BeginStepInput): !BeginStepResult;
    fn completeStep(_: auto, input: CompleteStepInput): !void;
    fn failStep(_: auto, input: FailStepInput): !void;
    fn buildCompensationTaskView(alloc: std.mem.Allocator, rec: &CompensationRecord): !CompensationTaskView;
    fn registerCompensation(_: auto, input: RegisterCompensationInput): !u32;
    fn beginSagaRollback(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8, workflow_id: &[]u8, reason: &[]u8, now_ms: i64): !BeginSagaRollbackResult;
    fn nextCompensation(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8, workflow_id: &[]u8, now_ms: i64): !CompensationTaskView?;
    fn completeCompensation(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8, workflow_id: &[]u8, compensation_id: &[]u8, now_ms: i64): !CompleteCompensationResult;
    fn failCompensation(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8, workflow_id: &[]u8, compensation_id: &[]u8, error_message: &[]u8, now_ms: i64): !FailCompensationResult;
    fn awaitSignal(_: auto, alloc: std.mem.Allocator, input: AwaitSignalInput): !AwaitSignalResult;
    fn deliverSignal(_: auto, input: DeliverSignalInput): !DeliverSignalResult;
    fn awaitTimer(_: auto, input: AwaitTimerInput): !void;
    fn wakeDueTimers(_: auto, alloc: std.mem.Allocator, tenant_id_filter: &[]u8, now_ms: i64): !WakeTimersReport;
    fn getWorkflowSnapshot(alloc: std.mem.Allocator, tenant_id: &[]u8, workflow_id: &[]u8): !WorkflowSnapshotView;
    fn listWorkflows(alloc: std.mem.Allocator, tenant_id: &[]u8): !WorkflowList;
    fn getTenantStats(alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantStatsView;
    fn getMetrics(): EngineMetrics;
    fn renderWorkflowMarkdown(alloc: std.mem.Allocator, tenant_id: &[]u8, workflow_id: &[]u8): ![]u8;
    fn serializeTenant(w: &mut BinWriter, t: &TenantSpace): !void;
    fn deserializeTenant(r: &mut BinReader, alloc: std.mem.Allocator, steps_count: &mut usize, comps_count: &mut usize, sigs_count: &mut usize): !TenantSpace;
    fn buildArchiveFrame(alloc: std.mem.Allocator, raw: &[]u8, tenant_count: u32, level: i32, max_archive_bytes: usize): ![]u8;
    fn exportArchive(alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): ![]u8;
    fn exportTenantArchive(alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator, tenant_id: &[]u8, level: i32): ![]u8;
    fn importArchive(_: auto, archive: &[]u8, replace_existing: bool): !ArchiveImportReport;
}

