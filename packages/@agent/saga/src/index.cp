// @agent/saga — Pure-CP, zero-FFI multi-tenant AI Agent durable execution engine
// with deterministic step replay log, strict LIFO Saga compensating transactions,
// external signal & timer suspension/wakeup, Markdown workflow diagnostics, and
// RFC 8878 Zstd ("STM1") cold archive & lossless recovery for Capdux / CapClaw / CapCode.
//
// Architecture:
//   1. Deterministic Step Log & Zero-Rerun Replay (`beginStep` / `completeStep` / `failStep`):
//      - Long-running agent workflows spanning hours/days or node restarts persist every step
//        input hash, status, attempt count, and output payload.
//      - Re-executing a completed `step_id` validates input determinism and immediately returns
//        `StepBeginOutcome.ReplayedHit` with the cached output, preventing duplicate LLM calls,
//        duplicate tool side-effects, or duplicate external billing.
//   2. Strict LIFO Saga Compensating Transactions (`registerCompensation` / `beginSagaRollback` /
//      `nextCompensation` / `completeCompensation` / `failCompensation`):
//      - Registers rollback actions (revert PR, refund pre-auth, delete temp branch) bound to
//        completed steps with monotonically increasing sequence numbers.
//      - On downstream failure, `beginSagaRollback` transitions the workflow to `Compensating`
//        and schedules compensations in strict reverse LIFO order (`step N -> ... -> step 1`),
//        supporting bounded retries and terminal `Compensated` / `CompensationFailed` states.
//   3. External Signal & Timer Suspension (`awaitSignal` / `deliverSignal` / `awaitTimer` /
//      `wakeDueTimers`):
//      - Suspends workflows into `SuspendedSignal` or `SuspendedTimer` for Capdux 0B hibernation.
//      - Supports early-arriving signal buffering (FIFO per signal name) so signals delivered
//        before `awaitSignal` are consumed immediately without blocking.
//      - Batch wakes due timers and expired signal waits via `wakeDueTimers`.
//   4. RFC 8878 Zstd ("STM1") Cold Archive & Atomic Lossless Recovery:
//      - 36-byte dual FNV-1a64 self-verifying `"STM1"` binary frame compressed via `cap:pack`
//        `zstdCompressWithLevel` / `zstdDecompress`.
//      - Supports full-engine and single-tenant privacy-isolated export, single-bit tamper
//        detection (`ChecksumMismatch`), and atomic staged cross-instance restore with 0-leak `errdefer`.
//
// Zero external C/FFI deps, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const STM_MAGIC: []const u8 = "STM1";
pub const STM_VERSION: u8 = 1;
pub const STM_HEADER_SIZE: usize = 36;
pub const STM_FLAG_ZSTD: u8 = 1;

// Default engine limits
pub const DEFAULT_MAX_TENANTS: usize = 1_024;
pub const DEFAULT_MAX_WORKFLOWS_PER_TENANT: usize = 4_096;
pub const DEFAULT_MAX_STEPS_PER_WORKFLOW: usize = 256;
pub const DEFAULT_MAX_COMPENSATIONS_PER_WORKFLOW: usize = 128;
pub const DEFAULT_MAX_BUFFERED_SIGNALS_PER_WORKFLOW: usize = 256;
pub const DEFAULT_MAX_HISTORY_EVENTS_PER_WORKFLOW: usize = 2_048;
pub const DEFAULT_MAX_COMPENSATION_ATTEMPTS: u32 = 3;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Configuration
// ============================================================================

pub err StateMachineError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyWorkflowId,
    EmptyWorkflowType,
    EmptyStepId,
    EmptyStepName,
    EmptyCompensationId,
    EmptyActionName,
    EmptySignalName,
    EmptyTimerId,
    InvalidTimestamp,
    InvalidMaxSteps,
    InvalidMaxAttempts,
    TenantNotFound,
    TenantAlreadyExists,
    TenantCapacityExceeded,
    WorkflowNotFound,
    WorkflowAlreadyExists,
    WorkflowCapacityExceeded,
    WorkflowNotRunning,
    WorkflowAlreadyTerminal,
    WorkflowNotSuspended,
    WorkflowNotCompensating,
    StepNotFound,
    StepAlreadyInProgress,
    StepNotRunning,
    StepCapacityExceeded,
    MaxStepsExceeded,
    StepInputMismatch,
    CompensationNotFound,
    CompensationAlreadyExists,
    CompensationCapacityExceeded,
    CompensationNotRunning,
    CompensationOrderViolation,
    NoPendingCompensation,
    SignalBufferFull,
    SignalNameMismatch,
    TimerNotDue,
    TimerIdMismatch,
    CrossTenantAccessDenied,
    ArchiveTooSmall,
    ArchiveTooLarge,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    UnsupportedArchiveFlags,
    ChecksumMismatch,
    CorruptArchive,
    ZstdError,
}

pub enum WorkflowStatus: u8 {
    Running = 0,
    SuspendedSignal = 1,
    SuspendedTimer = 2,
    Compensating = 3,
    Completed = 4,
    Compensated = 5,
    Failed = 6,
    CompensationFailed = 7,
    Cancelled = 8,

    pub fn isTerminal(): bool {
        return switch (_) {
            .Completed, .Compensated, .Failed, .CompensationFailed, .Cancelled => true,
            else => false,
        };
    }

    pub fn isSuspended(): bool {
        return switch (_) {
            .SuspendedSignal, .SuspendedTimer => true,
            else => false,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Running => "Running",
            .SuspendedSignal => "SuspendedSignal",
            .SuspendedTimer => "SuspendedTimer",
            .Compensating => "Compensating",
            .Completed => "Completed",
            .Compensated => "Compensated",
            .Failed => "Failed",
            .CompensationFailed => "CompensationFailed",
            .Cancelled => "Cancelled",
        };
    }

    pub static fn fromU8(v: u8): WorkflowStatus! {
        return switch (v) {
            0 => .Running,
            1 => .SuspendedSignal,
            2 => .SuspendedTimer,
            3 => .Compensating,
            4 => .Completed,
            5 => .Compensated,
            6 => .Failed,
            7 => .CompensationFailed,
            8 => .Cancelled,
            else => error.CorruptArchive,
        };
    }
}

pub enum StepStatus: u8 {
    Running = 0,
    Completed = 1,
    Failed = 2,
    Skipped = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Running => "Running",
            .Completed => "Completed",
            .Failed => "Failed",
            .Skipped => "Skipped",
        };
    }

    pub static fn fromU8(v: u8): StepStatus! {
        return switch (v) {
            0 => .Running,
            1 => .Completed,
            2 => .Failed,
            3 => .Skipped,
            else => error.CorruptArchive,
        };
    }
}

pub enum StepBeginOutcome: u8 {
    ExecuteNew = 0,
    ReplayedHit = 1,
    RetryFailed = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .ExecuteNew => "ExecuteNew",
            .ReplayedHit => "ReplayedHit",
            .RetryFailed => "RetryFailed",
        };
    }
}

pub enum CompensationStatus: u8 {
    Registered = 0,
    Running = 1,
    Succeeded = 2,
    Failed = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Registered => "Registered",
            .Running => "Running",
            .Succeeded => "Succeeded",
            .Failed => "Failed",
        };
    }

    pub static fn fromU8(v: u8): CompensationStatus! {
        return switch (v) {
            0 => .Registered,
            1 => .Running,
            2 => .Succeeded,
            3 => .Failed,
            else => error.CorruptArchive,
        };
    }
}

pub enum SignalWaitOutcome: u8 {
    DeliveredImmediately = 0,
    Suspended = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .DeliveredImmediately => "DeliveredImmediately",
            .Suspended => "Suspended",
        };
    }
}

pub enum WakeReason: u8 {
    TimerDue = 0,
    SignalTimeout = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .TimerDue => "TimerDue",
            .SignalTimeout => "SignalTimeout",
        };
    }
}

pub enum EventKind: u8 {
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
    WorkflowCancelled = 18,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .WorkflowStarted => "WorkflowStarted",
            .StepStarted => "StepStarted",
            .StepReplayed => "StepReplayed",
            .StepCompleted => "StepCompleted",
            .StepFailed => "StepFailed",
            .CompensationRegistered => "CompensationRegistered",
            .SagaRollbackStarted => "SagaRollbackStarted",
            .CompensationStarted => "CompensationStarted",
            .CompensationSucceeded => "CompensationSucceeded",
            .CompensationFailed => "CompensationFailed",
            .SignalBuffered => "SignalBuffered",
            .SignalWaitStarted => "SignalWaitStarted",
            .SignalDelivered => "SignalDelivered",
            .TimerScheduled => "TimerScheduled",
            .TimerFired => "TimerFired",
            .WorkflowCompleted => "WorkflowCompleted",
            .WorkflowFailed => "WorkflowFailed",
            .WorkflowCompensated => "WorkflowCompensated",
            .WorkflowCancelled => "WorkflowCancelled",
        };
    }

    pub static fn fromU8(v: u8): EventKind! {
        return switch (v) {
            0 => .WorkflowStarted,
            1 => .StepStarted,
            2 => .StepReplayed,
            3 => .StepCompleted,
            4 => .StepFailed,
            5 => .CompensationRegistered,
            6 => .SagaRollbackStarted,
            7 => .CompensationStarted,
            8 => .CompensationSucceeded,
            9 => .CompensationFailed,
            10 => .SignalBuffered,
            11 => .SignalWaitStarted,
            12 => .SignalDelivered,
            13 => .TimerScheduled,
            14 => .TimerFired,
            15 => .WorkflowCompleted,
            16 => .WorkflowFailed,
            17 => .WorkflowCompensated,
            18 => .WorkflowCancelled,
            else => error.CorruptArchive,
        };
    }
}

pub struct StateMachineConfig {
    max_tenants: usize = DEFAULT_MAX_TENANTS,
    max_workflows_per_tenant: usize = DEFAULT_MAX_WORKFLOWS_PER_TENANT,
    max_steps_per_workflow: usize = DEFAULT_MAX_STEPS_PER_WORKFLOW,
    max_compensations_per_workflow: usize = DEFAULT_MAX_COMPENSATIONS_PER_WORKFLOW,
    max_buffered_signals_per_workflow: usize = DEFAULT_MAX_BUFFERED_SIGNALS_PER_WORKFLOW,
    max_history_events_per_workflow: usize = DEFAULT_MAX_HISTORY_EVENTS_PER_WORKFLOW,
    default_max_compensation_attempts: u32 = DEFAULT_MAX_COMPENSATION_ATTEMPTS,
    default_zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_tenants == 0) return error.InvalidConfig;
        if (_.max_workflows_per_tenant == 0) return error.InvalidConfig;
        if (_.max_steps_per_workflow == 0) return error.InvalidConfig;
        if (_.max_compensations_per_workflow == 0) return error.InvalidConfig;
        if (_.max_buffered_signals_per_workflow == 0) return error.InvalidConfig;
        if (_.max_history_events_per_workflow == 0) return error.InvalidConfig;
        if (_.default_max_compensation_attempts == 0) return error.InvalidConfig;
        if (_.default_zstd_level < 1 || _.default_zstd_level > 22) return error.InvalidConfig;
        if (_.max_archive_bytes < STM_HEADER_SIZE) return error.InvalidConfig;
    }
}

// ============================================================================
// 2. Public Request & Owned Response/View Types (RAII)
// ============================================================================

pub struct StartWorkflowInput {
    tenant_id: []const u8,
    workflow_id: []const u8,
    workflow_type: []const u8,
    idempotency_key: []const u8 = "",
    input_payload: []const u8 = "",
    max_steps: u32 = 0, // 0 => inherit config.max_steps_per_workflow
    now_ms: i64 = 0,
}

pub struct StartWorkflowResult {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    workflow_id: []u8,
    created: bool,
    deduplicated: bool,
    status: WorkflowStatus,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.workflow_id); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct BeginStepInput {
    tenant_id: []const u8,
    workflow_id: []const u8,
    step_id: []const u8,
    step_name: []const u8,
    input_payload: []const u8 = "",
    allow_retry_failed: bool = false,
    verify_input_determinism: bool = true,
    now_ms: i64 = 0,
}

pub struct BeginStepResult {
    alloc: std.mem.Allocator,
    outcome: StepBeginOutcome,
    step_index: u32,
    attempt: u32,
    input_hash: u64,
    cached_output: []u8,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.cached_output); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct CompleteStepInput {
    tenant_id: []const u8,
    workflow_id: []const u8,
    step_id: []const u8,
    output_payload: []const u8 = "",
    now_ms: i64 = 0,
}

pub struct FailStepInput {
    tenant_id: []const u8,
    workflow_id: []const u8,
    step_id: []const u8,
    error_code: []const u8 = "",
    error_message: []const u8 = "",
    now_ms: i64 = 0,
}

pub struct RegisterCompensationInput {
    tenant_id: []const u8,
    workflow_id: []const u8,
    step_id: []const u8,
    compensation_id: []const u8,
    action_name: []const u8,
    payload: []const u8 = "",
    max_attempts: u32 = 0, // 0 => inherit config.default_max_compensation_attempts
    now_ms: i64 = 0,
}

pub struct CompensationTaskView {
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
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.compensation_id); }
        unsafe { _.alloc.free(_.step_id); }
        unsafe { _.alloc.free(_.action_name); }
        unsafe { _.alloc.free(_.payload); }
        unsafe { _.alloc.free(_.last_error); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct BeginSagaRollbackResult {
    workflow_status: WorkflowStatus,
    total_compensations: u32,
    has_next_task: bool,
    next_task: CompensationTaskView?,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        if (*t := _.next_task) {
            t.deinit();
        }
        _.next_task = null;
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct CompleteCompensationResult {
    workflow_status: WorkflowStatus,
    completed_count: u32,
    remaining_count: u32,
    has_next_task: bool,
    next_task: CompensationTaskView?,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        if (*t := _.next_task) {
            t.deinit();
        }
        _.next_task = null;
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct FailCompensationResult {
    workflow_status: WorkflowStatus,
    can_retry: bool,
    attempt: u32,
    max_attempts: u32,
    has_next_task: bool,
    next_task: CompensationTaskView?,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        if (*t := _.next_task) {
            t.deinit();
        }
        _.next_task = null;
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct AwaitSignalInput {
    tenant_id: []const u8,
    workflow_id: []const u8,
    signal_name: []const u8,
    timeout_at_ms: i64 = 0, // 0 => wait indefinitely
    now_ms: i64 = 0,
}

pub struct AwaitSignalResult {
    alloc: std.mem.Allocator,
    outcome: SignalWaitOutcome,
    workflow_status: WorkflowStatus,
    signal_name: []u8,
    sender_id: []u8,
    payload: []u8,
    signal_seq: u64,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.signal_name); }
        unsafe { _.alloc.free(_.sender_id); }
        unsafe { _.alloc.free(_.payload); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct DeliverSignalInput {
    tenant_id: []const u8,
    workflow_id: []const u8,
    signal_name: []const u8,
    sender_id: []const u8 = "",
    payload: []const u8 = "",
    now_ms: i64 = 0,
}

pub struct DeliverSignalResult {
    woke_workflow: bool,
    buffered: bool,
    signal_seq: u64,
    workflow_status: WorkflowStatus,
}

pub struct AwaitTimerInput {
    tenant_id: []const u8,
    workflow_id: []const u8,
    timer_id: []const u8,
    fire_at_ms: i64,
    reason: []const u8 = "",
    now_ms: i64 = 0,
}

pub struct WakeTimerEntry {
    tenant_id: []u8,
    workflow_id: []u8,
    timer_or_signal_id: []u8,
    wake_reason: WakeReason,
    scheduled_at_ms: i64,
    woken_at_ms: i64,
}

pub struct WakeTimersReport {
    alloc: std.mem.Allocator,
    items: []WakeTimerEntry,
    woken_timers: usize,
    woken_signal_timeouts: usize,
    deinitialized: bool = false,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.items.len) {
            unsafe { _.alloc.free(_.items[i].tenant_id); }
            unsafe { _.alloc.free(_.items[i].workflow_id); }
            unsafe { _.alloc.free(_.items[i].timer_or_signal_id); }
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct StepLogView {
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

pub struct CompensationLogView {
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

pub struct BufferedSignalView {
    signal_seq: u64,
    signal_name: []u8,
    sender_id: []u8,
    payload: []u8,
    received_at_ms: i64,
}

pub struct WorkflowSnapshotView {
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
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.workflow_id); }
        unsafe { _.alloc.free(_.workflow_type); }
        unsafe { _.alloc.free(_.idempotency_key); }
        unsafe { _.alloc.free(_.input_payload); }
        unsafe { _.alloc.free(_.output_payload); }
        unsafe { _.alloc.free(_.failure_reason); }
        unsafe { _.alloc.free(_.waiting_signal_name); }
        unsafe { _.alloc.free(_.last_signal_payload); }
        unsafe { _.alloc.free(_.waiting_timer_id); }
        unsafe { _.alloc.free(_.timer_reason); }

        let i: usize = 0;
        while (i < _.steps.len) {
            unsafe { _.alloc.free(_.steps[i].step_id); }
            unsafe { _.alloc.free(_.steps[i].step_name); }
            unsafe { _.alloc.free(_.steps[i].output_payload); }
            unsafe { _.alloc.free(_.steps[i].error_code); }
            unsafe { _.alloc.free(_.steps[i].error_message); }
            i += 1;
        }
        unsafe { _.alloc.free(_.steps); }

        i = 0;
        while (i < _.compensations.len) {
            unsafe { _.alloc.free(_.compensations[i].compensation_id); }
            unsafe { _.alloc.free(_.compensations[i].step_id); }
            unsafe { _.alloc.free(_.compensations[i].action_name); }
            unsafe { _.alloc.free(_.compensations[i].payload); }
            unsafe { _.alloc.free(_.compensations[i].last_error); }
            i += 1;
        }
        unsafe { _.alloc.free(_.compensations); }

        i = 0;
        while (i < _.buffered_signals.len) {
            unsafe { _.alloc.free(_.buffered_signals[i].signal_name); }
            unsafe { _.alloc.free(_.buffered_signals[i].sender_id); }
            unsafe { _.alloc.free(_.buffered_signals[i].payload); }
            i += 1;
        }
        unsafe { _.alloc.free(_.buffered_signals); }

        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct WorkflowSummaryView {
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

pub struct WorkflowList {
    alloc: std.mem.Allocator,
    items: []WorkflowSummaryView,
    deinitialized: bool = false,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.items.len) {
            unsafe { _.alloc.free(_.items[i].tenant_id); }
            unsafe { _.alloc.free(_.items[i].workflow_id); }
            unsafe { _.alloc.free(_.items[i].workflow_type); }
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct TenantStatsView {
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
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        unsafe { _.alloc.free(_.tenant_id); }
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct EngineMetrics {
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

pub struct ArchiveHeader {
    version: u8,
    flags: u8,
    tenant_count: u32,
    raw_len: u32,
    compressed_len: u32,
    raw_fnv64: u64,
    compressed_fnv64: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_len == 0) return 10_000;
        const total = @as(u64, STM_HEADER_SIZE) + @as(u64, _.compressed_len);
        return @as(u32, @intCast((total * 10_000) / @as(u64, _.raw_len)));
    }
}

pub struct ArchiveImportReport {
    tenants_imported: usize,
    workflows_imported: usize,
    steps_imported: usize,
    compensations_imported: usize,
    buffered_signals_imported: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

// ============================================================================
// 3. Pure Utility Functions (FNV-1a64 & STM1 Frame Inspection)
// ============================================================================

pub fn computeFnv1a64(data: []const u8): u64 {
    let hash: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        hash ^= @as(u64, data[i]);
        hash *%= FNV_PRIME;
        i += 1;
    }
    return hash;
}

fn readU16LeSlice(buf: []const u8): u16 {
    return @as(u16, buf[0]) | (@as(u16, buf[1]) << 8);
}

fn readU32LeSlice(buf: []const u8): u32 {
    return @as(u32, buf[0]) |
        (@as(u32, buf[1]) << 8) |
        (@as(u32, buf[2]) << 16) |
        (@as(u32, buf[3]) << 24);
}

fn readU64LeSlice(buf: []const u8): u64 {
    let v: u64 = 0;
    let i: usize = 0;
    while (i < 8) {
        v |= @as(u64, buf[i]) << @as(u6, @intCast(i * 8));
        i += 1;
    }
    return v;
}

fn writeU16LeSlice(buf: []u8, v: u16) {
    buf[0] = @as(u8, @truncate(v));
    buf[1] = @as(u8, @truncate(v >> 8));
}

fn writeU32LeSlice(buf: []u8, v: u32) {
    buf[0] = @as(u8, @truncate(v));
    buf[1] = @as(u8, @truncate(v >> 8));
    buf[2] = @as(u8, @truncate(v >> 16));
    buf[3] = @as(u8, @truncate(v >> 24));
}

fn writeU64LeSlice(buf: []u8, v: u64) {
    let i: usize = 0;
    while (i < 8) {
        buf[i] = @as(u8, @truncate(v >> @as(u6, @intCast(i * 8))));
        i += 1;
    }
}

/// Inspects and cryptographically verifies the 36-byte `"STM1"` Zstd archive header
/// and compressed payload FNV-1a64 checksum without decompressing.
pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < STM_HEADER_SIZE) return error.ArchiveTooSmall;
    if (!std.mem.eql(u8, archive[0..4], STM_MAGIC)) return error.InvalidArchiveMagic;
    const version = archive[4];
    if (version != STM_VERSION) return error.UnsupportedArchiveVersion;
    const flags = archive[5];
    if (flags != STM_FLAG_ZSTD) return error.UnsupportedArchiveFlags;
    const reserved = readU16LeSlice(archive[6..8]);
    if (reserved != 0) return error.CorruptArchive;

    const tenant_count = readU32LeSlice(archive[8..12]);
    const raw_len = readU32LeSlice(archive[12..16]);
    const compressed_len = readU32LeSlice(archive[16..20]);
    const raw_fnv64 = readU64LeSlice(archive[20..28]);
    const compressed_fnv64 = readU64LeSlice(archive[28..36]);

    if (STM_HEADER_SIZE + @as(usize, compressed_len) != archive.len) {
        return error.CorruptArchive;
    }

    const comp_payload = archive[STM_HEADER_SIZE..];
    if (computeFnv1a64(comp_payload) != compressed_fnv64) {
        return error.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        tenant_count: tenant_count,
        raw_len: raw_len,
        compressed_len: compressed_len,
        raw_fnv64: raw_fnv64,
        compressed_fnv64: compressed_fnv64,
    };
}

// ============================================================================
// 4. Internal Binary Codec & Storage Records
// ============================================================================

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
        _.buf.appendByte(v) catch return error.OutOfMemory;
    }

    fn writeBool(*_, v: bool): void! {
        _.writeU8(if (v) 1 else 0)?;
    }

    fn writeU32Le(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        writeU32LeSlice(&tmp, v);
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeU64Le(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        writeU64LeSlice(&tmp, v);
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeI64Le(*_, v: i64): void! {
        _.writeU64Le(@as(u64, @bitCast(v)))?;
    }

    fn writeStr(*_, s: []const u8): void! {
        _.writeU32Le(@as(u32, @intCast(s.len)))?;
        if (s.len > 0) {
            _.buf.appendSlice(s) catch return error.OutOfMemory;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize = 0,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return error.CorruptArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readBool(*_): bool! {
        const v = _.readU8()?;
        if (v == 0) return false;
        if (v == 1) return true;
        return error.CorruptArchive;
    }

    fn readU32Le(*_): u32! {
        if (_.pos + 4 > _.data.len) return error.CorruptArchive;
        const v = readU32LeSlice(_.data[_.pos .. _.pos + 4]);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.pos + 8 > _.data.len) return error.CorruptArchive;
        const v = readU64LeSlice(_.data[_.pos .. _.pos + 8]);
        _.pos += 8;
        return v;
    }

    fn readI64Le(*_): i64! {
        const u = _.readU64Le()?;
        return @as(i64, @bitCast(u));
    }

    fn readStrDup(*_, alloc: std.mem.Allocator): []u8! {
        const n = @as(usize, _.readU32Le()?);
        if (_.pos + n > _.data.len) return error.CorruptArchive;
        const slice = _.data[_.pos .. _.pos + n];
        _.pos += n;
        return dupSlice(alloc, slice);
    }
}

fn dupSlice(alloc: std.mem.Allocator, s: []const u8): []u8! {
    return unsafe { alloc.dupe(u8, s) } catch return error.OutOfMemory;
}

fn swapOwnedSlice(alloc: std.mem.Allocator, old_val: []u8, new_val: []const u8): []u8! {
    const copy = dupSlice(alloc, new_val)?;
    unsafe { alloc.free(old_val); }
    return copy;
}

struct StepRecord {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.step_id); }
        unsafe { alloc.free(_.step_name); }
        unsafe { alloc.free(_.output_payload); }
        unsafe { alloc.free(_.error_code); }
        unsafe { alloc.free(_.error_message); }
    }
}

struct CompensationRecord {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.compensation_id); }
        unsafe { alloc.free(_.step_id); }
        unsafe { alloc.free(_.action_name); }
        unsafe { alloc.free(_.payload); }
        unsafe { alloc.free(_.last_error); }
    }
}

struct BufferedSignalRecord {
    signal_seq: u64,
    signal_name: []u8,
    sender_id: []u8,
    payload: []u8,
    received_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.signal_name); }
        unsafe { alloc.free(_.sender_id); }
        unsafe { alloc.free(_.payload); }
    }
}

struct HistoryEventRecord {
    seq: u64,
    kind: EventKind,
    timestamp_ms: i64,
    ref_id: []u8,
    detail: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.ref_id); }
        unsafe { alloc.free(_.detail); }
    }
}

struct WorkflowRecord {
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
    steps: ManagedVec<StepRecord>,
    compensations: ManagedVec<CompensationRecord>,
    buffered_signals: ManagedVec<BufferedSignalRecord>,
    history: ManagedVec<HistoryEventRecord>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.workflow_id); }
        unsafe { alloc.free(_.workflow_type); }
        unsafe { alloc.free(_.idempotency_key); }
        unsafe { alloc.free(_.input_payload); }
        unsafe { alloc.free(_.output_payload); }
        unsafe { alloc.free(_.failure_reason); }
        unsafe { alloc.free(_.waiting_signal_name); }
        unsafe { alloc.free(_.last_signal_payload); }
        unsafe { alloc.free(_.waiting_timer_id); }
        unsafe { alloc.free(_.timer_reason); }

        let i: usize = 0;
        while (i < _.steps.items.len) {
            _.steps.items[i].deinit(alloc);
            i += 1;
        }
        _.steps.deinit();

        i = 0;
        while (i < _.compensations.items.len) {
            _.compensations.items[i].deinit(alloc);
            i += 1;
        }
        _.compensations.deinit();

        i = 0;
        while (i < _.buffered_signals.items.len) {
            _.buffered_signals.items[i].deinit(alloc);
            i += 1;
        }
        _.buffered_signals.deinit();

        i = 0;
        while (i < _.history.items.len) {
            _.history.items[i].deinit(alloc);
            i += 1;
        }
        _.history.deinit();
    }

    fn findStepIndex(step_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.steps.items.len) {
            if (std.mem.eql(u8, _.steps.items[i].step_id, step_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findCompensationIndex(compensation_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.compensations.items.len) {
            if (std.mem.eql(u8, _.compensations.items[i].compensation_id, compensation_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findTopPendingCompensationIndex(): usize? {
        // Strict LIFO: pick the highest-sequence compensation that is still Running or Registered
        let best_idx: usize? = null;
        let best_seq: u32 = 0;
        let i: usize = 0;
        while (i < _.compensations.items.len) {
            const c = &_.compensations.items[i];
            if (c.status == .Running || c.status == .Registered) {
                if (best_idx == null || c.sequence > best_seq) {
                    best_idx = i;
                    best_seq = c.sequence;
                }
            }
            i += 1;
        }
        return best_idx;
    }

    fn appendHistory(
        *_,
        alloc: std.mem.Allocator,
        max_events: usize,
        kind: EventKind,
        timestamp_ms: i64,
        ref_id: []const u8,
        detail: []const u8,
    ): void! {
        const ref_copy = dupSlice(alloc, ref_id)?;
        errdefer { unsafe { alloc.free(ref_copy); } }
        const detail_copy = dupSlice(alloc, detail)?;
        errdefer { unsafe { alloc.free(detail_copy); } }

        if (_.history.items.len >= max_events) {
            _.history.items[0].deinit(alloc);
            let k: usize = 1;
            while (k < _.history.items.len) {
                _.history.items[k - 1] = _.history.items[k];
                k += 1;
            }
            _.history.items.len -= 1;
        }

        const seq = _.next_event_seq;
        _.next_event_seq += 1;

        _.history.push(HistoryEventRecord {
            seq: seq,
            kind: kind,
            timestamp_ms: timestamp_ms,
            ref_id: ref_copy,
            detail: detail_copy,
        }) catch return error.OutOfMemory;
    }
}

struct TenantSpace {
    tenant_id: []u8,
    workflows: ManagedVec<WorkflowRecord>,
    total_steps_executed: u64 = 0,
    total_replayed_step_hits: u64 = 0,
    total_compensations_succeeded: u64 = 0,
    total_compensations_failed: u64 = 0,
    total_signals_delivered: u64 = 0,
    total_timers_fired: u64 = 0,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
        let i: usize = 0;
        while (i < _.workflows.items.len) {
            _.workflows.items[i].deinit(alloc);
            i += 1;
        }
        _.workflows.deinit();
    }

    fn findWorkflowIndex(workflow_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.workflows.items.len) {
            if (std.mem.eql(u8, _.workflows.items[i].workflow_id, workflow_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findWorkflowByIdempotencyKey(key: []const u8): usize? {
        if (key.len == 0) return null;
        let i: usize = 0;
        while (i < _.workflows.items.len) {
            if (std.mem.eql(u8, _.workflows.items[i].idempotency_key, key)) return i;
            i += 1;
        }
        return null;
    }
}

// ============================================================================
// 5. Core Durable Execution Engine: AgentStateMachine
// ============================================================================

pub struct AgentStateMachine {
    alloc: std.mem.Allocator,
    config: StateMachineConfig,
    tenants: ManagedVec<TenantSpace>,
    deinitialized: bool = false,

    pub static fn init(alloc: std.mem.Allocator): AgentStateMachine! {
        return AgentStateMachine.initWithConfig(alloc, StateMachineConfig {});
    }

    pub static fn initWithConfig(
        alloc: std.mem.Allocator,
        config: StateMachineConfig,
    ): AgentStateMachine! {
        config.validate()?;
        return AgentStateMachine {
            alloc: alloc,
            config: config,
            tenants: ManagedVec<TenantSpace>.init(alloc),
            deinitialized: false,
        };
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit();
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }

    // ------------------------------------------------------------------------
    // 5.1 Tenant Management
    // ------------------------------------------------------------------------

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) return i;
            i += 1;
        }
        return null;
    }

    pub fn hasTenant(tenant_id: []const u8): bool {
        return _.findTenantIndex(tenant_id) != null;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn ensureTenant(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (_.findTenantIndex(tenant_id) != null) return;
        if (_.tenants.items.len >= _.config.max_tenants) return error.TenantCapacityExceeded;

        const id_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer { unsafe { _.alloc.free(id_copy); } }

        _.tenants.push(TenantSpace {
            tenant_id: id_copy,
            workflows: ManagedVec<WorkflowRecord>.init(_.alloc),
        }) catch return error.OutOfMemory;
    }

    pub fn removeTenant(*_, tenant_id: []const u8): bool {
        const idx = _.findTenantIndex(tenant_id) orelse return false;
        _.tenants.items[idx].deinit(_.alloc);
        let k = idx + 1;
        while (k < _.tenants.items.len) {
            _.tenants.items[k - 1] = _.tenants.items[k];
            k += 1;
        }
        _.tenants.items.len -= 1;
        return true;
    }

    fn getTenantMut(*_, tenant_id: []const u8): (*TenantSpace)! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        return &_.tenants.items[idx];
    }

    fn requireTenantIndex(tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        return _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
    }

    fn getWorkflowMut(
        *_,
        tenant_id: []const u8,
        workflow_id: []const u8,
    ): struct { tenant: *TenantSpace, wf: *WorkflowRecord }! {
        if (workflow_id.len == 0) return error.EmptyWorkflowId;
        let tenant = _.getTenantMut(tenant_id)?;
        const w_idx = tenant.findWorkflowIndex(workflow_id) orelse return error.WorkflowNotFound;
        return .{ .tenant = tenant, .wf = &tenant.workflows.items[w_idx] };
    }

    // ------------------------------------------------------------------------
    // 5.2 Workflow Lifecycle & Idempotent Creation
    // ------------------------------------------------------------------------

    pub fn startWorkflow(
        *_,
        alloc: std.mem.Allocator,
        input: StartWorkflowInput,
    ): StartWorkflowResult! {
        if (input.tenant_id.len == 0) return error.EmptyTenantId;
        if (input.workflow_id.len == 0) return error.EmptyWorkflowId;
        if (input.workflow_type.len == 0) return error.EmptyWorkflowType;

        _.ensureTenant(input.tenant_id)?;
        let tenant = _.getTenantMut(input.tenant_id)?;

        // Idempotency check 1: by idempotency_key (if provided)
        if (input.idempotency_key.len > 0) {
            if (existing_idx := tenant.findWorkflowByIdempotencyKey(input.idempotency_key)) {
                const existing = &tenant.workflows.items[existing_idx];
                const t_copy = dupSlice(alloc, tenant.tenant_id)?;
                errdefer { unsafe { alloc.free(t_copy); } }
                const w_copy = dupSlice(alloc, existing.workflow_id)?;
                errdefer { unsafe { alloc.free(w_copy); } }
                return StartWorkflowResult {
                    alloc: alloc,
                    tenant_id: t_copy,
                    workflow_id: w_copy,
                    created: false,
                    deduplicated: true,
                    status: existing.status,
                };
            }
        }

        // Idempotency check 2: by workflow_id
        if (existing_idx := tenant.findWorkflowIndex(input.workflow_id)) {
            const existing = &tenant.workflows.items[existing_idx];
            const t_copy = dupSlice(alloc, tenant.tenant_id)?;
            errdefer { unsafe { alloc.free(t_copy); } }
            const w_copy = dupSlice(alloc, existing.workflow_id)?;
            errdefer { unsafe { alloc.free(w_copy); } }
            return StartWorkflowResult {
                alloc: alloc,
                tenant_id: t_copy,
                workflow_id: w_copy,
                created: false,
                deduplicated: true,
                status: existing.status,
            };
        }

        if (tenant.workflows.items.len >= _.config.max_workflows_per_tenant) {
            return error.WorkflowCapacityExceeded;
        }

        const effective_max_steps: u32 = if (input.max_steps == 0)
            @as(u32, @intCast(_.config.max_steps_per_workflow))
        else
            input.max_steps;
        if (effective_max_steps == 0 || @as(usize, effective_max_steps) > _.config.max_steps_per_workflow) {
            return error.InvalidMaxSteps;
        }

        const wf_id = dupSlice(_.alloc, input.workflow_id)?;
        errdefer { unsafe { _.alloc.free(wf_id); } }
        const wf_type = dupSlice(_.alloc, input.workflow_type)?;
        errdefer { unsafe { _.alloc.free(wf_type); } }
        const idem_key = dupSlice(_.alloc, input.idempotency_key)?;
        errdefer { unsafe { _.alloc.free(idem_key); } }
        const in_payload = dupSlice(_.alloc, input.input_payload)?;
        errdefer { unsafe { _.alloc.free(in_payload); } }
        const out_payload = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(out_payload); } }
        const fail_reason = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(fail_reason); } }
        const wait_sig = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(wait_sig); } }
        const last_sig = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(last_sig); } }
        const wait_timer = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(wait_timer); } }
        const timer_reason = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(timer_reason); } }

        let rec = WorkflowRecord {
            workflow_id: wf_id,
            workflow_type: wf_type,
            idempotency_key: idem_key,
            status: .Running,
            max_steps: effective_max_steps,
            input_payload: in_payload,
            output_payload: out_payload,
            failure_reason: fail_reason,
            waiting_signal_name: wait_sig,
            signal_timeout_at_ms: 0,
            last_signal_payload: last_sig,
            waiting_timer_id: wait_timer,
            timer_fire_at_ms: 0,
            timer_reason: timer_reason,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
            completed_at_ms: 0,
            next_compensation_seq: 1,
            next_signal_seq: 1,
            next_event_seq: 1,
            steps: ManagedVec<StepRecord>.init(_.alloc),
            compensations: ManagedVec<CompensationRecord>.init(_.alloc),
            buffered_signals: ManagedVec<BufferedSignalRecord>.init(_.alloc),
            history: ManagedVec<HistoryEventRecord>.init(_.alloc),
        };

        rec.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .WorkflowStarted,
            input.now_ms,
            input.workflow_id,
            input.workflow_type,
        ) catch |e| {
            rec.deinit(_.alloc);
            return e;
        };

        tenant.workflows.push(rec) catch {
            rec.deinit(_.alloc);
            return error.OutOfMemory;
        };

        const res_tenant = dupSlice(alloc, input.tenant_id)?;
        errdefer { unsafe { alloc.free(res_tenant); } }
        const res_wf = dupSlice(alloc, input.workflow_id)?;
        errdefer { unsafe { alloc.free(res_wf); } }

        return StartWorkflowResult {
            alloc: alloc,
            tenant_id: res_tenant,
            workflow_id: res_wf,
            created: true,
            deduplicated: false,
            status: .Running,
        };
    }

    pub fn completeWorkflow(
        *_,
        tenant_id: []const u8,
        workflow_id: []const u8,
        output_payload: []const u8,
        now_ms: i64,
    ): void! {
        let pair = _.getWorkflowMut(tenant_id, workflow_id)?;
        let wf = pair.wf;
        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;
        if (wf.status != .Running) return error.WorkflowNotRunning;

        wf.output_payload = swapOwnedSlice(_.alloc, wf.output_payload, output_payload)?;
        wf.status = .Completed;
        wf.updated_at_ms = now_ms;
        wf.completed_at_ms = now_ms;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .WorkflowCompleted,
            now_ms,
            wf.workflow_id,
            output_payload,
        )?;
    }

    pub fn failWorkflow(
        *_,
        tenant_id: []const u8,
        workflow_id: []const u8,
        reason: []const u8,
        now_ms: i64,
    ): void! {
        let pair = _.getWorkflowMut(tenant_id, workflow_id)?;
        let wf = pair.wf;
        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;

        wf.failure_reason = swapOwnedSlice(_.alloc, wf.failure_reason, reason)?;
        wf.status = .Failed;
        wf.updated_at_ms = now_ms;
        wf.completed_at_ms = now_ms;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .WorkflowFailed,
            now_ms,
            wf.workflow_id,
            reason,
        )?;
    }

    pub fn cancelWorkflow(
        *_,
        tenant_id: []const u8,
        workflow_id: []const u8,
        reason: []const u8,
        now_ms: i64,
    ): void! {
        let pair = _.getWorkflowMut(tenant_id, workflow_id)?;
        let wf = pair.wf;
        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;

        wf.failure_reason = swapOwnedSlice(_.alloc, wf.failure_reason, reason)?;
        wf.waiting_signal_name = swapOwnedSlice(_.alloc, wf.waiting_signal_name, "")?;
        wf.signal_timeout_at_ms = 0;
        wf.waiting_timer_id = swapOwnedSlice(_.alloc, wf.waiting_timer_id, "")?;
        wf.timer_fire_at_ms = 0;
        wf.timer_reason = swapOwnedSlice(_.alloc, wf.timer_reason, "")?;

        wf.status = .Cancelled;
        wf.updated_at_ms = now_ms;
        wf.completed_at_ms = now_ms;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .WorkflowCancelled,
            now_ms,
            wf.workflow_id,
            reason,
        )?;
    }

    pub fn removeWorkflow(*_, tenant_id: []const u8, workflow_id: []const u8): bool {
        const t_idx = _.findTenantIndex(tenant_id) orelse return false;
        let tenant = &_.tenants.items[t_idx];
        const w_idx = tenant.findWorkflowIndex(workflow_id) orelse return false;
        tenant.workflows.items[w_idx].deinit(_.alloc);
        let k = w_idx + 1;
        while (k < tenant.workflows.items.len) {
            tenant.workflows.items[k - 1] = tenant.workflows.items[k];
            k += 1;
        }
        tenant.workflows.items.len -= 1;
        return true;
    }

    // ------------------------------------------------------------------------
    // 5.3 Deterministic Step Log & Zero-Rerun Replay
    // ------------------------------------------------------------------------

    pub fn beginStep(
        *_,
        alloc: std.mem.Allocator,
        input: BeginStepInput,
    ): BeginStepResult! {
        if (input.step_id.len == 0) return error.EmptyStepId;
        if (input.step_name.len == 0) return error.EmptyStepName;

        let pair = _.getWorkflowMut(input.tenant_id, input.workflow_id)?;
        let tenant = pair.tenant;
        let wf = pair.wf;

        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;
        if (wf.status != .Running) return error.WorkflowNotRunning;

        const input_hash = computeFnv1a64(input.input_payload);

        // Check existing step log for idempotent replay or retry
        if (s_idx := wf.findStepIndex(input.step_id)) {
            let step = &wf.steps.items[s_idx];

            if (step.status == .Completed) {
                if (input.verify_input_determinism && step.input_hash != input_hash) {
                    return error.StepInputMismatch;
                }
                step.replay_hits += 1;
                tenant.total_replayed_step_hits += 1;
                wf.updated_at_ms = input.now_ms;

                wf.appendHistory(
                    _.alloc,
                    _.config.max_history_events_per_workflow,
                    .StepReplayed,
                    input.now_ms,
                    step.step_id,
                    step.step_name,
                )?;

                const cached = dupSlice(alloc, step.output_payload)?;
                return BeginStepResult {
                    alloc: alloc,
                    outcome: .ReplayedHit,
                    step_index: @as(u32, @intCast(s_idx)),
                    attempt: step.attempt,
                    input_hash: step.input_hash,
                    cached_output: cached,
                };
            }

            if (step.status == .Running) {
                return error.StepAlreadyInProgress;
            }

            if (step.status == .Failed && input.allow_retry_failed) {
                step.status = .Running;
                step.attempt += 1;
                step.input_hash = input_hash;
                step.started_at_ms = input.now_ms;
                step.finished_at_ms = 0;
                step.error_code = swapOwnedSlice(_.alloc, step.error_code, "")?;
                step.error_message = swapOwnedSlice(_.alloc, step.error_message, "")?;
                tenant.total_steps_executed += 1;
                wf.updated_at_ms = input.now_ms;

                wf.appendHistory(
                    _.alloc,
                    _.config.max_history_events_per_workflow,
                    .StepStarted,
                    input.now_ms,
                    step.step_id,
                    "retry",
                )?;

                const empty = dupSlice(alloc, "")?;
                return BeginStepResult {
                    alloc: alloc,
                    outcome: .RetryFailed,
                    step_index: @as(u32, @intCast(s_idx)),
                    attempt: step.attempt,
                    input_hash: step.input_hash,
                    cached_output: empty,
                };
            }

            return error.StepNotRunning;
        }

        // New step: enforce max_steps guard & capacity
        if (wf.steps.items.len >= @as(usize, wf.max_steps)) {
            return error.MaxStepsExceeded;
        }
        if (wf.steps.items.len >= _.config.max_steps_per_workflow) {
            return error.StepCapacityExceeded;
        }

        const sid = dupSlice(_.alloc, input.step_id)?;
        errdefer { unsafe { _.alloc.free(sid); } }
        const sname = dupSlice(_.alloc, input.step_name)?;
        errdefer { unsafe { _.alloc.free(sname); } }
        const out_empty = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(out_empty); } }
        const ec_empty = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(ec_empty); } }
        const em_empty = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(em_empty); } }

        const new_idx = @as(u32, @intCast(wf.steps.items.len));
        wf.steps.push(StepRecord {
            step_id: sid,
            step_name: sname,
            status: .Running,
            attempt: 1,
            replay_hits: 0,
            input_hash: input_hash,
            output_payload: out_empty,
            error_code: ec_empty,
            error_message: em_empty,
            started_at_ms: input.now_ms,
            finished_at_ms: 0,
        }) catch return error.OutOfMemory;

        tenant.total_steps_executed += 1;
        wf.updated_at_ms = input.now_ms;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .StepStarted,
            input.now_ms,
            input.step_id,
            input.step_name,
        )?;

        const empty = dupSlice(alloc, "")?;
        return BeginStepResult {
            alloc: alloc,
            outcome: .ExecuteNew,
            step_index: new_idx,
            attempt: 1,
            input_hash: input_hash,
            cached_output: empty,
        };
    }

    pub fn completeStep(*_, input: CompleteStepInput): void! {
        if (input.step_id.len == 0) return error.EmptyStepId;
        let pair = _.getWorkflowMut(input.tenant_id, input.workflow_id)?;
        let wf = pair.wf;

        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;
        if (wf.status != .Running) return error.WorkflowNotRunning;

        const s_idx = wf.findStepIndex(input.step_id) orelse return error.StepNotFound;
        let step = &wf.steps.items[s_idx];
        if (step.status != .Running) return error.StepNotRunning;

        step.output_payload = swapOwnedSlice(_.alloc, step.output_payload, input.output_payload)?;
        step.status = .Completed;
        step.finished_at_ms = input.now_ms;
        wf.updated_at_ms = input.now_ms;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .StepCompleted,
            input.now_ms,
            step.step_id,
            step.step_name,
        )?;
    }

    pub fn failStep(*_, input: FailStepInput): void! {
        if (input.step_id.len == 0) return error.EmptyStepId;
        let pair = _.getWorkflowMut(input.tenant_id, input.workflow_id)?;
        let wf = pair.wf;

        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;
        if (wf.status != .Running) return error.WorkflowNotRunning;

        const s_idx = wf.findStepIndex(input.step_id) orelse return error.StepNotFound;
        let step = &wf.steps.items[s_idx];
        if (step.status != .Running) return error.StepNotRunning;

        step.error_code = swapOwnedSlice(_.alloc, step.error_code, input.error_code)?;
        step.error_message = swapOwnedSlice(_.alloc, step.error_message, input.error_message)?;
        step.status = .Failed;
        step.finished_at_ms = input.now_ms;
        wf.updated_at_ms = input.now_ms;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .StepFailed,
            input.now_ms,
            step.step_id,
            input.error_message,
        )?;
    }

    // ------------------------------------------------------------------------
    // 5.4 Strict LIFO Saga Compensating Transactions
    // ------------------------------------------------------------------------

    static fn buildCompensationTaskView(
        alloc: std.mem.Allocator,
        rec: *const CompensationRecord,
    ): CompensationTaskView! {
        const cid = dupSlice(alloc, rec.compensation_id)?;
        errdefer { unsafe { alloc.free(cid); } }
        const sid = dupSlice(alloc, rec.step_id)?;
        errdefer { unsafe { alloc.free(sid); } }
        const act = dupSlice(alloc, rec.action_name)?;
        errdefer { unsafe { alloc.free(act); } }
        const pay = dupSlice(alloc, rec.payload)?;
        errdefer { unsafe { alloc.free(pay); } }
        const err_str = dupSlice(alloc, rec.last_error)?;
        errdefer { unsafe { alloc.free(err_str); } }

        return CompensationTaskView {
            alloc: alloc,
            compensation_id: cid,
            step_id: sid,
            action_name: act,
            payload: pay,
            sequence: rec.sequence,
            attempt: rec.attempt,
            max_attempts: rec.max_attempts,
            status: rec.status,
            last_error: err_str,
        };
    }

    pub fn registerCompensation(*_, input: RegisterCompensationInput): u32! {
        if (input.step_id.len == 0) return error.EmptyStepId;
        if (input.compensation_id.len == 0) return error.EmptyCompensationId;
        if (input.action_name.len == 0) return error.EmptyActionName;

        let pair = _.getWorkflowMut(input.tenant_id, input.workflow_id)?;
        let wf = pair.wf;
        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;
        if (wf.status != .Running) return error.WorkflowNotRunning;

        // Idempotent if same compensation_id already registered (e.g. during replay)
        if (existing_idx := wf.findCompensationIndex(input.compensation_id)) {
            return wf.compensations.items[existing_idx].sequence;
        }

        if (wf.compensations.items.len >= _.config.max_compensations_per_workflow) {
            return error.CompensationCapacityExceeded;
        }

        const max_attempts = if (input.max_attempts == 0)
            _.config.default_max_compensation_attempts
        else
            input.max_attempts;
        if (max_attempts == 0) return error.InvalidMaxAttempts;

        const cid = dupSlice(_.alloc, input.compensation_id)?;
        errdefer { unsafe { _.alloc.free(cid); } }
        const sid = dupSlice(_.alloc, input.step_id)?;
        errdefer { unsafe { _.alloc.free(sid); } }
        const act = dupSlice(_.alloc, input.action_name)?;
        errdefer { unsafe { _.alloc.free(act); } }
        const pay = dupSlice(_.alloc, input.payload)?;
        errdefer { unsafe { _.alloc.free(pay); } }
        const err_empty = dupSlice(_.alloc, "")?;
        errdefer { unsafe { _.alloc.free(err_empty); } }

        const seq = wf.next_compensation_seq;
        wf.next_compensation_seq += 1;

        wf.compensations.push(CompensationRecord {
            compensation_id: cid,
            step_id: sid,
            action_name: act,
            payload: pay,
            sequence: seq,
            status: .Registered,
            attempt: 0,
            max_attempts: max_attempts,
            last_error: err_empty,
            registered_at_ms: input.now_ms,
            finished_at_ms: 0,
        }) catch return error.OutOfMemory;

        wf.updated_at_ms = input.now_ms;
        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .CompensationRegistered,
            input.now_ms,
            input.compensation_id,
            input.action_name,
        )?;

        return seq;
    }

    pub fn beginSagaRollback(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        workflow_id: []const u8,
        reason: []const u8,
        now_ms: i64,
    ): BeginSagaRollbackResult! {
        let pair = _.getWorkflowMut(tenant_id, workflow_id)?;
        let wf = pair.wf;
        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;

        wf.failure_reason = swapOwnedSlice(_.alloc, wf.failure_reason, reason)?;
        wf.waiting_signal_name = swapOwnedSlice(_.alloc, wf.waiting_signal_name, "")?;
        wf.signal_timeout_at_ms = 0;
        wf.waiting_timer_id = swapOwnedSlice(_.alloc, wf.waiting_timer_id, "")?;
        wf.timer_fire_at_ms = 0;
        wf.timer_reason = swapOwnedSlice(_.alloc, wf.timer_reason, "")?;

        wf.updated_at_ms = now_ms;
        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .SagaRollbackStarted,
            now_ms,
            wf.workflow_id,
            reason,
        )?;

        const total_comp = @as(u32, @intCast(wf.compensations.items.len));
        const top_idx_opt = wf.findTopPendingCompensationIndex();
        if (top_idx_opt == null) {
            wf.status = .Compensated;
            wf.completed_at_ms = now_ms;
            wf.appendHistory(
                _.alloc,
                _.config.max_history_events_per_workflow,
                .WorkflowCompensated,
                now_ms,
                wf.workflow_id,
                "no-op rollback",
            )?;
            return BeginSagaRollbackResult {
                workflow_status: .Compensated,
                total_compensations: total_comp,
                has_next_task: false,
                next_task: null,
            };
        }

        wf.status = .Compensating;
        const top_idx = top_idx_opt.?;
        let top = &wf.compensations.items[top_idx];
        if (top.status == .Registered) {
            top.status = .Running;
            top.attempt += 1;
            wf.appendHistory(
                _.alloc,
                _.config.max_history_events_per_workflow,
                .CompensationStarted,
                now_ms,
                top.compensation_id,
                top.action_name,
            )?;
        }

        return BeginSagaRollbackResult {
            workflow_status: .Compensating,
            total_compensations: total_comp,
            has_next_task: true,
            next_task: AgentStateMachine.buildCompensationTaskView(alloc, top)?,
        };
    }

    pub fn nextCompensation(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        workflow_id: []const u8,
        now_ms: i64,
    ): CompensationTaskView?! {
        let pair = _.getWorkflowMut(tenant_id, workflow_id)?;
        let wf = pair.wf;
        if (wf.status != .Compensating) return error.WorkflowNotCompensating;

        const top_idx = wf.findTopPendingCompensationIndex() orelse return null;
        let top = &wf.compensations.items[top_idx];
        if (top.status == .Registered) {
            top.status = .Running;
            top.attempt += 1;
            wf.updated_at_ms = now_ms;
            wf.appendHistory(
                _.alloc,
                _.config.max_history_events_per_workflow,
                .CompensationStarted,
                now_ms,
                top.compensation_id,
                top.action_name,
            )?;
        }
        return AgentStateMachine.buildCompensationTaskView(alloc, top)?;
    }

    pub fn completeCompensation(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        workflow_id: []const u8,
        compensation_id: []const u8,
        now_ms: i64,
    ): CompleteCompensationResult! {
        if (compensation_id.len == 0) return error.EmptyCompensationId;
        let pair = _.getWorkflowMut(tenant_id, workflow_id)?;
        let tenant = pair.tenant;
        let wf = pair.wf;
        if (wf.status != .Compensating) return error.WorkflowNotCompensating;

        const top_idx = wf.findTopPendingCompensationIndex() orelse return error.NoPendingCompensation;
        const c_idx = wf.findCompensationIndex(compensation_id) orelse return error.CompensationNotFound;
        if (c_idx != top_idx) return error.CompensationOrderViolation;

        let comp = &wf.compensations.items[c_idx];
        if (comp.status != .Running) return error.CompensationNotRunning;

        comp.status = .Succeeded;
        comp.finished_at_ms = now_ms;
        tenant.total_compensations_succeeded += 1;
        wf.updated_at_ms = now_ms;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .CompensationSucceeded,
            now_ms,
            comp.compensation_id,
            comp.action_name,
        )?;

        // Count completed vs remaining
        let completed_count: u32 = 0;
        let remaining_count: u32 = 0;
        let i: usize = 0;
        while (i < wf.compensations.items.len) {
            const st = wf.compensations.items[i].status;
            if (st == .Succeeded) {
                completed_count += 1;
            } else if (st == .Registered || st == .Running) {
                remaining_count += 1;
            }
            i += 1;
        }

        // Advance to next LIFO compensation or finish
        if (next_idx := wf.findTopPendingCompensationIndex()) {
            let next_rec = &wf.compensations.items[next_idx];
            if (next_rec.status == .Registered) {
                next_rec.status = .Running;
                next_rec.attempt += 1;
                wf.appendHistory(
                    _.alloc,
                    _.config.max_history_events_per_workflow,
                    .CompensationStarted,
                    now_ms,
                    next_rec.compensation_id,
                    next_rec.action_name,
                )?;
            }
            return CompleteCompensationResult {
                workflow_status: .Compensating,
                completed_count: completed_count,
                remaining_count: remaining_count,
                has_next_task: true,
                next_task: AgentStateMachine.buildCompensationTaskView(alloc, next_rec)?,
            };
        }

        wf.status = .Compensated;
        wf.completed_at_ms = now_ms;
        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .WorkflowCompensated,
            now_ms,
            wf.workflow_id,
            "all compensations succeeded",
        )?;

        return CompleteCompensationResult {
            workflow_status: .Compensated,
            completed_count: completed_count,
            remaining_count: 0,
            has_next_task: false,
            next_task: null,
        };
    }

    pub fn failCompensation(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        workflow_id: []const u8,
        compensation_id: []const u8,
        error_message: []const u8,
        now_ms: i64,
    ): FailCompensationResult! {
        if (compensation_id.len == 0) return error.EmptyCompensationId;
        let pair = _.getWorkflowMut(tenant_id, workflow_id)?;
        let tenant = pair.tenant;
        let wf = pair.wf;
        if (wf.status != .Compensating) return error.WorkflowNotCompensating;

        const top_idx = wf.findTopPendingCompensationIndex() orelse return error.NoPendingCompensation;
        const c_idx = wf.findCompensationIndex(compensation_id) orelse return error.CompensationNotFound;
        if (c_idx != top_idx) return error.CompensationOrderViolation;

        let comp = &wf.compensations.items[c_idx];
        if (comp.status != .Running) return error.CompensationNotRunning;

        comp.last_error = swapOwnedSlice(_.alloc, comp.last_error, error_message)?;
        wf.updated_at_ms = now_ms;

        if (comp.attempt < comp.max_attempts) {
            // Re-arm for retry on next attempt
            comp.attempt += 1;
            wf.appendHistory(
                _.alloc,
                _.config.max_history_events_per_workflow,
                .CompensationFailed,
                now_ms,
                comp.compensation_id,
                error_message,
            )?;
            return FailCompensationResult {
                workflow_status: .Compensating,
                can_retry: true,
                attempt: comp.attempt,
                max_attempts: comp.max_attempts,
                has_next_task: true,
                next_task: AgentStateMachine.buildCompensationTaskView(alloc, comp)?,
            };
        }

        // Exhausted retries -> terminal CompensationFailed
        comp.status = .Failed;
        comp.finished_at_ms = now_ms;
        tenant.total_compensations_failed += 1;
        wf.status = .CompensationFailed;
        wf.completed_at_ms = now_ms;
        wf.failure_reason = swapOwnedSlice(_.alloc, wf.failure_reason, error_message)?;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .CompensationFailed,
            now_ms,
            comp.compensation_id,
            error_message,
        )?;

        return FailCompensationResult {
            workflow_status: .CompensationFailed,
            can_retry: false,
            attempt: comp.attempt,
            max_attempts: comp.max_attempts,
            has_next_task: false,
            next_task: null,
        };
    }

    // ------------------------------------------------------------------------
    // 5.5 External Signal & Timer Suspension / Wakeup (0B Hibernation Ready)
    // ------------------------------------------------------------------------

    pub fn awaitSignal(
        *_,
        alloc: std.mem.Allocator,
        input: AwaitSignalInput,
    ): AwaitSignalResult! {
        if (input.signal_name.len == 0) return error.EmptySignalName;
        let pair = _.getWorkflowMut(input.tenant_id, input.workflow_id)?;
        let tenant = pair.tenant;
        let wf = pair.wf;

        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;
        if (wf.status != .Running) return error.WorkflowNotRunning;

        // Check if an early-arriving matching signal is already buffered (FIFO)
        let match_idx: usize? = null;
        let i: usize = 0;
        while (i < wf.buffered_signals.items.len) {
            if (std.mem.eql(u8, wf.buffered_signals.items[i].signal_name, input.signal_name)) {
                match_idx = i;
                break;
            }
            i += 1;
        }

        if (idx := match_idx) {
            const sig = &wf.buffered_signals.items[idx];
            const res_name = dupSlice(alloc, sig.signal_name)?;
            errdefer { unsafe { alloc.free(res_name); } }
            const res_sender = dupSlice(alloc, sig.sender_id)?;
            errdefer { unsafe { alloc.free(res_sender); } }
            const res_payload = dupSlice(alloc, sig.payload)?;
            errdefer { unsafe { alloc.free(res_payload); } }
            const seq = sig.signal_seq;

            wf.last_signal_payload = swapOwnedSlice(_.alloc, wf.last_signal_payload, sig.payload)?;

            // Remove consumed signal from FIFO buffer
            wf.buffered_signals.items[idx].deinit(_.alloc);
            let k = idx + 1;
            while (k < wf.buffered_signals.items.len) {
                wf.buffered_signals.items[k - 1] = wf.buffered_signals.items[k];
                k += 1;
            }
            wf.buffered_signals.items.len -= 1;

            tenant.total_signals_delivered += 1;
            wf.updated_at_ms = input.now_ms;
            wf.appendHistory(
                _.alloc,
                _.config.max_history_events_per_workflow,
                .SignalDelivered,
                input.now_ms,
                input.signal_name,
                "consumed-from-buffer",
            )?;

            return AwaitSignalResult {
                alloc: alloc,
                outcome: .DeliveredImmediately,
                workflow_status: .Running,
                signal_name: res_name,
                sender_id: res_sender,
                payload: res_payload,
                signal_seq: seq,
            };
        }

        // Otherwise suspend waiting for external signal
        wf.waiting_signal_name = swapOwnedSlice(_.alloc, wf.waiting_signal_name, input.signal_name)?;
        wf.signal_timeout_at_ms = input.timeout_at_ms;
        wf.status = .SuspendedSignal;
        wf.updated_at_ms = input.now_ms;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .SignalWaitStarted,
            input.now_ms,
            input.signal_name,
            "suspended",
        )?;

        const res_name = dupSlice(alloc, input.signal_name)?;
        errdefer { unsafe { alloc.free(res_name); } }
        const res_sender = dupSlice(alloc, "")?;
        errdefer { unsafe { alloc.free(res_sender); } }
        const res_payload = dupSlice(alloc, "")?;
        errdefer { unsafe { alloc.free(res_payload); } }

        return AwaitSignalResult {
            alloc: alloc,
            outcome: .Suspended,
            workflow_status: .SuspendedSignal,
            signal_name: res_name,
            sender_id: res_sender,
            payload: res_payload,
            signal_seq: 0,
        };
    }

    pub fn deliverSignal(*_, input: DeliverSignalInput): DeliverSignalResult! {
        if (input.signal_name.len == 0) return error.EmptySignalName;
        let pair = _.getWorkflowMut(input.tenant_id, input.workflow_id)?;
        let tenant = pair.tenant;
        let wf = pair.wf;

        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;

        const seq = wf.next_signal_seq;
        wf.next_signal_seq += 1;

        // If workflow is actively suspended waiting for this exact signal -> wake immediately
        if (wf.status == .SuspendedSignal &&
            std.mem.eql(u8, wf.waiting_signal_name, input.signal_name))
        {
            wf.last_signal_payload = swapOwnedSlice(_.alloc, wf.last_signal_payload, input.payload)?;
            wf.waiting_signal_name = swapOwnedSlice(_.alloc, wf.waiting_signal_name, "")?;
            wf.signal_timeout_at_ms = 0;
            wf.status = .Running;
            wf.updated_at_ms = input.now_ms;
            tenant.total_signals_delivered += 1;

            wf.appendHistory(
                _.alloc,
                _.config.max_history_events_per_workflow,
                .SignalDelivered,
                input.now_ms,
                input.signal_name,
                input.sender_id,
            )?;

            return DeliverSignalResult {
                woke_workflow: true,
                buffered: false,
                signal_seq: seq,
                workflow_status: .Running,
            };
        }

        // Otherwise buffer signal for future `awaitSignal` consumption
        if (wf.buffered_signals.items.len >= _.config.max_buffered_signals_per_workflow) {
            return error.SignalBufferFull;
        }

        const sname = dupSlice(_.alloc, input.signal_name)?;
        errdefer { unsafe { _.alloc.free(sname); } }
        const sender = dupSlice(_.alloc, input.sender_id)?;
        errdefer { unsafe { _.alloc.free(sender); } }
        const payload = dupSlice(_.alloc, input.payload)?;
        errdefer { unsafe { _.alloc.free(payload); } }

        wf.buffered_signals.push(BufferedSignalRecord {
            signal_seq: seq,
            signal_name: sname,
            sender_id: sender,
            payload: payload,
            received_at_ms: input.now_ms,
        }) catch return error.OutOfMemory;

        wf.updated_at_ms = input.now_ms;
        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .SignalBuffered,
            input.now_ms,
            input.signal_name,
            input.sender_id,
        )?;

        return DeliverSignalResult {
            woke_workflow: false,
            buffered: true,
            signal_seq: seq,
            workflow_status: wf.status,
        };
    }

    pub fn awaitTimer(*_, input: AwaitTimerInput): void! {
        if (input.timer_id.len == 0) return error.EmptyTimerId;
        let pair = _.getWorkflowMut(input.tenant_id, input.workflow_id)?;
        let wf = pair.wf;

        if (wf.status.isTerminal()) return error.WorkflowAlreadyTerminal;
        if (wf.status != .Running) return error.WorkflowNotRunning;

        wf.waiting_timer_id = swapOwnedSlice(_.alloc, wf.waiting_timer_id, input.timer_id)?;
        wf.timer_reason = swapOwnedSlice(_.alloc, wf.timer_reason, input.reason)?;
        wf.timer_fire_at_ms = input.fire_at_ms;
        wf.status = .SuspendedTimer;
        wf.updated_at_ms = input.now_ms;

        wf.appendHistory(
            _.alloc,
            _.config.max_history_events_per_workflow,
            .TimerScheduled,
            input.now_ms,
            input.timer_id,
            input.reason,
        )?;
    }

    /// Scans either a single tenant (when `tenant_id_filter.len > 0`) or all tenants
    /// and wakes every workflow whose timer is due (`timer_fire_at_ms <= now_ms`) or
    /// whose signal wait has timed out (`signal_timeout_at_ms > 0 && signal_timeout_at_ms <= now_ms`).
    pub fn wakeDueTimers(
        *_,
        alloc: std.mem.Allocator,
        tenant_id_filter: []const u8,
        now_ms: i64,
    ): WakeTimersReport! {
        let entries = ManagedVec<WakeTimerEntry>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < entries.items.len) {
                unsafe { alloc.free(entries.items[k].tenant_id); }
                unsafe { alloc.free(entries.items[k].workflow_id); }
                unsafe { alloc.free(entries.items[k].timer_or_signal_id); }
                k += 1;
            }
            entries.deinit();
        }

        let woken_timers: usize = 0;
        let woken_signal_timeouts: usize = 0;

        let t_idx: usize = 0;
        while (t_idx < _.tenants.items.len) {
            let tenant = &_.tenants.items[t_idx];
            if (tenant_id_filter.len > 0 && !std.mem.eql(u8, tenant.tenant_id, tenant_id_filter)) {
                t_idx += 1;
                continue;
            }

            let w_idx: usize = 0;
            while (w_idx < tenant.workflows.items.len) {
                let wf = &tenant.workflows.items[w_idx];

                if (wf.status == .SuspendedTimer && wf.timer_fire_at_ms <= now_ms) {
                    const tid_copy = dupSlice(alloc, tenant.tenant_id)?;
                    errdefer { unsafe { alloc.free(tid_copy); } }
                    const wid_copy = dupSlice(alloc, wf.workflow_id)?;
                    errdefer { unsafe { alloc.free(wid_copy); } }
                    const timer_copy = dupSlice(alloc, wf.waiting_timer_id)?;
                    errdefer { unsafe { alloc.free(timer_copy); } }

                    const scheduled = wf.timer_fire_at_ms;
                    entries.push(WakeTimerEntry {
                        tenant_id: tid_copy,
                        workflow_id: wid_copy,
                        timer_or_signal_id: timer_copy,
                        wake_reason: .TimerDue,
                        scheduled_at_ms: scheduled,
                        woken_at_ms: now_ms,
                    }) catch return error.OutOfMemory;

                    wf.appendHistory(
                        _.alloc,
                        _.config.max_history_events_per_workflow,
                        .TimerFired,
                        now_ms,
                        wf.waiting_timer_id,
                        wf.timer_reason,
                    )?;

                    wf.waiting_timer_id = swapOwnedSlice(_.alloc, wf.waiting_timer_id, "")?;
                    wf.timer_reason = swapOwnedSlice(_.alloc, wf.timer_reason, "")?;
                    wf.timer_fire_at_ms = 0;
                    wf.status = .Running;
                    wf.updated_at_ms = now_ms;
                    tenant.total_timers_fired += 1;
                    woken_timers += 1;
                } else if (wf.status == .SuspendedSignal &&
                    wf.signal_timeout_at_ms > 0 &&
                    wf.signal_timeout_at_ms <= now_ms)
                {
                    const tid_copy = dupSlice(alloc, tenant.tenant_id)?;
                    errdefer { unsafe { alloc.free(tid_copy); } }
                    const wid_copy = dupSlice(alloc, wf.workflow_id)?;
                    errdefer { unsafe { alloc.free(wid_copy); } }
                    const sig_copy = dupSlice(alloc, wf.waiting_signal_name)?;
                    errdefer { unsafe { alloc.free(sig_copy); } }

                    const scheduled = wf.signal_timeout_at_ms;
                    entries.push(WakeTimerEntry {
                        tenant_id: tid_copy,
                        workflow_id: wid_copy,
                        timer_or_signal_id: sig_copy,
                        wake_reason: .SignalTimeout,
                        scheduled_at_ms: scheduled,
                        woken_at_ms: now_ms,
                    }) catch return error.OutOfMemory;

                    wf.appendHistory(
                        _.alloc,
                        _.config.max_history_events_per_workflow,
                        .TimerFired,
                        now_ms,
                        wf.waiting_signal_name,
                        "signal-timeout",
                    )?;

                    wf.waiting_signal_name = swapOwnedSlice(_.alloc, wf.waiting_signal_name, "")?;
                    wf.signal_timeout_at_ms = 0;
                    wf.status = .Running;
                    wf.updated_at_ms = now_ms;
                    tenant.total_timers_fired += 1;
                    woken_signal_timeouts += 1;
                }

                w_idx += 1;
            }

            t_idx += 1;
        }

        const owned_slice = unsafe { alloc.alloc(WakeTimerEntry, entries.items.len) } catch return error.OutOfMemory;
        if (entries.items.len > 0) {
            @memcpy(owned_slice, entries.items);
            entries.clear();
        }
        entries.deinit();
        return WakeTimersReport {
            alloc: alloc,
            items: owned_slice,
            woken_timers: woken_timers,
            woken_signal_timeouts: woken_signal_timeouts,
        };
    }

    // ------------------------------------------------------------------------
    // 5.6 Inspection, Listing, Metrics & Markdown Diagnostics
    // ------------------------------------------------------------------------

    pub fn getWorkflowSnapshot(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        workflow_id: []const u8,
    ): WorkflowSnapshotView! {
        if (workflow_id.len == 0) return error.EmptyWorkflowId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const w_idx = tenant.findWorkflowIndex(workflow_id) orelse return error.WorkflowNotFound;
        const wf = &tenant.workflows.items[w_idx];

        const tid_copy = dupSlice(alloc, tenant.tenant_id)?;
        errdefer { unsafe { alloc.free(tid_copy); } }
        const wid_copy = dupSlice(alloc, wf.workflow_id)?;
        errdefer { unsafe { alloc.free(wid_copy); } }
        const wtype_copy = dupSlice(alloc, wf.workflow_type)?;
        errdefer { unsafe { alloc.free(wtype_copy); } }
        const idem_copy = dupSlice(alloc, wf.idempotency_key)?;
        errdefer { unsafe { alloc.free(idem_copy); } }
        const in_copy = dupSlice(alloc, wf.input_payload)?;
        errdefer { unsafe { alloc.free(in_copy); } }
        const out_copy = dupSlice(alloc, wf.output_payload)?;
        errdefer { unsafe { alloc.free(out_copy); } }
        const fail_copy = dupSlice(alloc, wf.failure_reason)?;
        errdefer { unsafe { alloc.free(fail_copy); } }
        const wsig_copy = dupSlice(alloc, wf.waiting_signal_name)?;
        errdefer { unsafe { alloc.free(wsig_copy); } }
        const lsig_copy = dupSlice(alloc, wf.last_signal_payload)?;
        errdefer { unsafe { alloc.free(lsig_copy); } }
        const wtim_copy = dupSlice(alloc, wf.waiting_timer_id)?;
        errdefer { unsafe { alloc.free(wtim_copy); } }
        const treas_copy = dupSlice(alloc, wf.timer_reason)?;
        errdefer { unsafe { alloc.free(treas_copy); } }

        // Steps
        let steps_buf = unsafe { alloc.alloc(StepLogView, wf.steps.items.len) } catch return error.OutOfMemory;
        let built_steps: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built_steps) {
                unsafe { alloc.free(steps_buf[k].step_id); }
                unsafe { alloc.free(steps_buf[k].step_name); }
                unsafe { alloc.free(steps_buf[k].output_payload); }
                unsafe { alloc.free(steps_buf[k].error_code); }
                unsafe { alloc.free(steps_buf[k].error_message); }
                k += 1;
            }
            unsafe { alloc.free(steps_buf); }
        }
        while (built_steps < wf.steps.items.len) {
            const s = &wf.steps.items[built_steps];
            const s_id = dupSlice(alloc, s.step_id)?;
            errdefer { unsafe { alloc.free(s_id); } }
            const s_name = dupSlice(alloc, s.step_name)?;
            errdefer { unsafe { alloc.free(s_name); } }
            const s_out = dupSlice(alloc, s.output_payload)?;
            errdefer { unsafe { alloc.free(s_out); } }
            const s_ec = dupSlice(alloc, s.error_code)?;
            errdefer { unsafe { alloc.free(s_ec); } }
            const s_em = dupSlice(alloc, s.error_message)?;
            errdefer { unsafe { alloc.free(s_em); } }

            steps_buf[built_steps] = StepLogView {
                step_id: s_id,
                step_name: s_name,
                status: s.status,
                attempt: s.attempt,
                replay_hits: s.replay_hits,
                input_hash: s.input_hash,
                output_payload: s_out,
                error_code: s_ec,
                error_message: s_em,
                started_at_ms: s.started_at_ms,
                finished_at_ms: s.finished_at_ms,
            };
            built_steps += 1;
        }

        // Compensations
        let comps_buf = unsafe { alloc.alloc(CompensationLogView, wf.compensations.items.len) } catch return error.OutOfMemory;
        let built_comps: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built_comps) {
                unsafe { alloc.free(comps_buf[k].compensation_id); }
                unsafe { alloc.free(comps_buf[k].step_id); }
                unsafe { alloc.free(comps_buf[k].action_name); }
                unsafe { alloc.free(comps_buf[k].payload); }
                unsafe { alloc.free(comps_buf[k].last_error); }
                k += 1;
            }
            unsafe { alloc.free(comps_buf); }
        }
        while (built_comps < wf.compensations.items.len) {
            const c = &wf.compensations.items[built_comps];
            const c_id = dupSlice(alloc, c.compensation_id)?;
            errdefer { unsafe { alloc.free(c_id); } }
            const c_sid = dupSlice(alloc, c.step_id)?;
            errdefer { unsafe { alloc.free(c_sid); } }
            const c_act = dupSlice(alloc, c.action_name)?;
            errdefer { unsafe { alloc.free(c_act); } }
            const c_pay = dupSlice(alloc, c.payload)?;
            errdefer { unsafe { alloc.free(c_pay); } }
            const c_err = dupSlice(alloc, c.last_error)?;
            errdefer { unsafe { alloc.free(c_err); } }

            comps_buf[built_comps] = CompensationLogView {
                compensation_id: c_id,
                step_id: c_sid,
                action_name: c_act,
                payload: c_pay,
                sequence: c.sequence,
                status: c.status,
                attempt: c.attempt,
                max_attempts: c.max_attempts,
                last_error: c_err,
                registered_at_ms: c.registered_at_ms,
                finished_at_ms: c.finished_at_ms,
            };
            built_comps += 1;
        }

        // Buffered signals
        let sigs_buf = unsafe { alloc.alloc(BufferedSignalView, wf.buffered_signals.items.len) } catch return error.OutOfMemory;
        let built_sigs: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built_sigs) {
                unsafe { alloc.free(sigs_buf[k].signal_name); }
                unsafe { alloc.free(sigs_buf[k].sender_id); }
                unsafe { alloc.free(sigs_buf[k].payload); }
                k += 1;
            }
            unsafe { alloc.free(sigs_buf); }
        }
        while (built_sigs < wf.buffered_signals.items.len) {
            const sig = &wf.buffered_signals.items[built_sigs];
            const sn = dupSlice(alloc, sig.signal_name)?;
            errdefer { unsafe { alloc.free(sn); } }
            const ss = dupSlice(alloc, sig.sender_id)?;
            errdefer { unsafe { alloc.free(ss); } }
            const sp = dupSlice(alloc, sig.payload)?;
            errdefer { unsafe { alloc.free(sp); } }

            sigs_buf[built_sigs] = BufferedSignalView {
                signal_seq: sig.signal_seq,
                signal_name: sn,
                sender_id: ss,
                payload: sp,
                received_at_ms: sig.received_at_ms,
            };
            built_sigs += 1;
        }

        return WorkflowSnapshotView {
            alloc: alloc,
            tenant_id: tid_copy,
            workflow_id: wid_copy,
            workflow_type: wtype_copy,
            idempotency_key: idem_copy,
            status: wf.status,
            max_steps: wf.max_steps,
            input_payload: in_copy,
            output_payload: out_copy,
            failure_reason: fail_copy,
            waiting_signal_name: wsig_copy,
            signal_timeout_at_ms: wf.signal_timeout_at_ms,
            last_signal_payload: lsig_copy,
            waiting_timer_id: wtim_copy,
            timer_fire_at_ms: wf.timer_fire_at_ms,
            timer_reason: treas_copy,
            created_at_ms: wf.created_at_ms,
            updated_at_ms: wf.updated_at_ms,
            completed_at_ms: wf.completed_at_ms,
            steps: steps_buf,
            compensations: comps_buf,
            buffered_signals: sigs_buf,
            history_event_count: wf.history.items.len,
        };
    }

    pub fn listWorkflows(alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): WorkflowList! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        let out = unsafe { alloc.alloc(WorkflowSummaryView, tenant.workflows.items.len) } catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                unsafe { alloc.free(out[k].tenant_id); }
                unsafe { alloc.free(out[k].workflow_id); }
                unsafe { alloc.free(out[k].workflow_type); }
                k += 1;
            }
            unsafe { alloc.free(out); }
        }

        while (built < tenant.workflows.items.len) {
            const wf = &tenant.workflows.items[built];
            let comp_steps: usize = 0;
            let s: usize = 0;
            while (s < wf.steps.items.len) {
                if (wf.steps.items[s].status == .Completed) comp_steps += 1;
                s += 1;
            }

            const t_copy = dupSlice(alloc, tenant.tenant_id)?;
            errdefer { unsafe { alloc.free(t_copy); } }
            const w_copy = dupSlice(alloc, wf.workflow_id)?;
            errdefer { unsafe { alloc.free(w_copy); } }
            const wt_copy = dupSlice(alloc, wf.workflow_type)?;
            errdefer { unsafe { alloc.free(wt_copy); } }

            out[built] = WorkflowSummaryView {
                tenant_id: t_copy,
                workflow_id: w_copy,
                workflow_type: wt_copy,
                status: wf.status,
                step_count: wf.steps.items.len,
                completed_steps: comp_steps,
                compensation_count: wf.compensations.items.len,
                buffered_signal_count: wf.buffered_signals.items.len,
                created_at_ms: wf.created_at_ms,
                updated_at_ms: wf.updated_at_ms,
            };
            built += 1;
        }

        return WorkflowList {
            alloc: alloc,
            items: out,
        };
    }

    pub fn getTenantStats(alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): TenantStatsView! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const tid_copy = dupSlice(alloc, tenant.tenant_id)?;

        let running: usize = 0;
        let suspended: usize = 0;
        let compensating: usize = 0;
        let completed: usize = 0;
        let compensated: usize = 0;
        let failed: usize = 0;
        let cancelled: usize = 0;

        let i: usize = 0;
        while (i < tenant.workflows.items.len) {
            switch (tenant.workflows.items[i].status) {
                .Running => running += 1,
                .SuspendedSignal, .SuspendedTimer => suspended += 1,
                .Compensating => compensating += 1,
                .Completed => completed += 1,
                .Compensated => compensated += 1,
                .Failed, .CompensationFailed => failed += 1,
                .Cancelled => cancelled += 1,
            }
            i += 1;
        }

        return TenantStatsView {
            alloc: alloc,
            tenant_id: tid_copy,
            workflow_count: tenant.workflows.items.len,
            running_workflows: running,
            suspended_workflows: suspended,
            compensating_workflows: compensating,
            completed_workflows: completed,
            compensated_workflows: compensated,
            failed_workflows: failed,
            cancelled_workflows: cancelled,
            total_steps_executed: tenant.total_steps_executed,
            total_replayed_step_hits: tenant.total_replayed_step_hits,
            total_compensations_succeeded: tenant.total_compensations_succeeded,
            total_compensations_failed: tenant.total_compensations_failed,
            total_signals_delivered: tenant.total_signals_delivered,
            total_timers_fired: tenant.total_timers_fired,
        };
    }

    pub fn getMetrics(): EngineMetrics {
        let m = EngineMetrics {
            tenant_count: _.tenants.items.len,
            workflow_count: 0,
            running_workflows: 0,
            suspended_workflows: 0,
            compensating_workflows: 0,
            terminal_workflows: 0,
            total_steps_executed: 0,
            total_replayed_step_hits: 0,
            total_compensations_succeeded: 0,
            total_compensations_failed: 0,
            total_signals_delivered: 0,
            total_timers_fired: 0,
        };

        let t: usize = 0;
        while (t < _.tenants.items.len) {
            const tenant = &_.tenants.items[t];
            m.workflow_count += tenant.workflows.items.len;
            m.total_steps_executed += tenant.total_steps_executed;
            m.total_replayed_step_hits += tenant.total_replayed_step_hits;
            m.total_compensations_succeeded += tenant.total_compensations_succeeded;
            m.total_compensations_failed += tenant.total_compensations_failed;
            m.total_signals_delivered += tenant.total_signals_delivered;
            m.total_timers_fired += tenant.total_timers_fired;

            let w: usize = 0;
            while (w < tenant.workflows.items.len) {
                const st = tenant.workflows.items[w].status;
                if (st == .Running) {
                    m.running_workflows += 1;
                } else if (st.isSuspended()) {
                    m.suspended_workflows += 1;
                } else if (st == .Compensating) {
                    m.compensating_workflows += 1;
                } else if (st.isTerminal()) {
                    m.terminal_workflows += 1;
                }
                w += 1;
            }
            t += 1;
        }
        return m;
    }

    pub fn renderWorkflowMarkdown(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        workflow_id: []const u8,
    ): []u8! {
        if (workflow_id.len == 0) return error.EmptyWorkflowId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        const w_idx = tenant.findWorkflowIndex(workflow_id) orelse return error.WorkflowNotFound;
        const wf = &tenant.workflows.items[w_idx];

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.print(alloc, "# Durable Workflow Report: `{s}`\n\n", .{wf.workflow_id}) catch return error.OutOfMemory;
        out.print(alloc, "- **Tenant**: `{s}`\n", .{tenant.tenant_id}) catch return error.OutOfMemory;
        out.print(alloc, "- **Type**: `{s}`\n", .{wf.workflow_type}) catch return error.OutOfMemory;
        out.print(alloc, "- **Status**: `{s}`\n", .{wf.status.asStr()}) catch return error.OutOfMemory;
        out.print(alloc, "- **Steps**: {d} / {d}\n", .{ wf.steps.items.len, wf.max_steps }) catch return error.OutOfMemory;
        out.print(alloc, "- **Saga Compensations**: {d}\n", .{wf.compensations.items.len}) catch return error.OutOfMemory;
        out.print(alloc, "- **Buffered Signals**: {d}\n", .{wf.buffered_signals.items.len}) catch return error.OutOfMemory;
        out.print(alloc, "- **History Events**: {d}\n", .{wf.history.items.len}) catch return error.OutOfMemory;
        if (wf.failure_reason.len > 0) {
            out.print(alloc, "- **Failure / Cancel Reason**: {s}\n", .{wf.failure_reason}) catch return error.OutOfMemory;
        }
        if (wf.waiting_signal_name.len > 0) {
            out.print(alloc, "- **Waiting Signal**: `{s}` (timeout_ms={d})\n", .{ wf.waiting_signal_name, wf.signal_timeout_at_ms }) catch return error.OutOfMemory;
        }
        if (wf.waiting_timer_id.len > 0) {
            out.print(alloc, "- **Waiting Timer**: `{s}` (fire_at_ms={d})\n", .{ wf.waiting_timer_id, wf.timer_fire_at_ms }) catch return error.OutOfMemory;
        }

        out.appendSlice("\n## Deterministic Step Log\n\n") catch return error.OutOfMemory;
        if (wf.steps.items.len == 0) {
            out.appendSlice("_No steps recorded._\n") catch return error.OutOfMemory;
        } else {
            out.appendSlice("| # | Step ID | Name | Status | Attempts | Replay Hits |\n") catch return error.OutOfMemory;
            out.appendSlice("|---|---|---|---|---|---|\n") catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < wf.steps.items.len) {
                const s = &wf.steps.items[i];
                out.print(alloc, "| {d} | `{s}` | {s} | `{s}` | {d} | {d} |\n", .{
                    i + 1,
                    s.step_id,
                    s.step_name,
                    s.status.asStr(),
                    s.attempt,
                    s.replay_hits,
                }) catch return error.OutOfMemory;
                i += 1;
            }
        }

        out.appendSlice("\n## Saga Compensation Stack (LIFO)\n\n") catch return error.OutOfMemory;
        if (wf.compensations.items.len == 0) {
            out.appendSlice("_No compensations registered._\n") catch return error.OutOfMemory;
        } else {
            out.appendSlice("| Seq | Compensation ID | Step ID | Action | Status | Attempts |\n") catch return error.OutOfMemory;
            out.appendSlice("|---|---|---|---|---|---|\n") catch return error.OutOfMemory;
            let j: usize = wf.compensations.items.len;
            while (j > 0) {
                j -= 1;
                const c = &wf.compensations.items[j];
                out.print(alloc, "| {d} | `{s}` | `{s}` | {s} | `{s}` | {d}/{d} |\n", .{
                    c.sequence,
                    c.compensation_id,
                    c.step_id,
                    c.action_name,
                    c.status.asStr(),
                    c.attempt,
                    c.max_attempts,
                }) catch return error.OutOfMemory;
            }
        }

        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 5.7 RFC 8878 Zstd ("STM1") Cold Archive & Atomic Staged Recovery
    // ------------------------------------------------------------------------

    static fn serializeTenant(w: *BinWriter, t: *const TenantSpace): void! {
        w.writeStr(t.tenant_id)?;
        w.writeU64Le(t.total_steps_executed)?;
        w.writeU64Le(t.total_replayed_step_hits)?;
        w.writeU64Le(t.total_compensations_succeeded)?;
        w.writeU64Le(t.total_compensations_failed)?;
        w.writeU64Le(t.total_signals_delivered)?;
        w.writeU64Le(t.total_timers_fired)?;

        w.writeU32Le(@as(u32, @intCast(t.workflows.items.len)))?;
        let i: usize = 0;
        while (i < t.workflows.items.len) {
            const wf = &t.workflows.items[i];
            w.writeStr(wf.workflow_id)?;
            w.writeStr(wf.workflow_type)?;
            w.writeStr(wf.idempotency_key)?;
            w.writeU8(@intFromEnum(wf.status))?;
            w.writeU32Le(wf.max_steps)?;
            w.writeStr(wf.input_payload)?;
            w.writeStr(wf.output_payload)?;
            w.writeStr(wf.failure_reason)?;
            w.writeStr(wf.waiting_signal_name)?;
            w.writeI64Le(wf.signal_timeout_at_ms)?;
            w.writeStr(wf.last_signal_payload)?;
            w.writeStr(wf.waiting_timer_id)?;
            w.writeI64Le(wf.timer_fire_at_ms)?;
            w.writeStr(wf.timer_reason)?;
            w.writeI64Le(wf.created_at_ms)?;
            w.writeI64Le(wf.updated_at_ms)?;
            w.writeI64Le(wf.completed_at_ms)?;
            w.writeU32Le(wf.next_compensation_seq)?;
            w.writeU64Le(wf.next_signal_seq)?;
            w.writeU64Le(wf.next_event_seq)?;

            // Steps
            w.writeU32Le(@as(u32, @intCast(wf.steps.items.len)))?;
            let s: usize = 0;
            while (s < wf.steps.items.len) {
                const st = &wf.steps.items[s];
                w.writeStr(st.step_id)?;
                w.writeStr(st.step_name)?;
                w.writeU8(@intFromEnum(st.status))?;
                w.writeU32Le(st.attempt)?;
                w.writeU32Le(st.replay_hits)?;
                w.writeU64Le(st.input_hash)?;
                w.writeStr(st.output_payload)?;
                w.writeStr(st.error_code)?;
                w.writeStr(st.error_message)?;
                w.writeI64Le(st.started_at_ms)?;
                w.writeI64Le(st.finished_at_ms)?;
                s += 1;
            }

            // Compensations
            w.writeU32Le(@as(u32, @intCast(wf.compensations.items.len)))?;
            let c: usize = 0;
            while (c < wf.compensations.items.len) {
                const comp = &wf.compensations.items[c];
                w.writeStr(comp.compensation_id)?;
                w.writeStr(comp.step_id)?;
                w.writeStr(comp.action_name)?;
                w.writeStr(comp.payload)?;
                w.writeU32Le(comp.sequence)?;
                w.writeU8(@intFromEnum(comp.status))?;
                w.writeU32Le(comp.attempt)?;
                w.writeU32Le(comp.max_attempts)?;
                w.writeStr(comp.last_error)?;
                w.writeI64Le(comp.registered_at_ms)?;
                w.writeI64Le(comp.finished_at_ms)?;
                c += 1;
            }

            // Buffered Signals
            w.writeU32Le(@as(u32, @intCast(wf.buffered_signals.items.len)))?;
            let b: usize = 0;
            while (b < wf.buffered_signals.items.len) {
                const sig = &wf.buffered_signals.items[b];
                w.writeU64Le(sig.signal_seq)?;
                w.writeStr(sig.signal_name)?;
                w.writeStr(sig.sender_id)?;
                w.writeStr(sig.payload)?;
                w.writeI64Le(sig.received_at_ms)?;
                b += 1;
            }

            // History Events
            w.writeU32Le(@as(u32, @intCast(wf.history.items.len)))?;
            let h: usize = 0;
            while (h < wf.history.items.len) {
                const ev = &wf.history.items[h];
                w.writeU64Le(ev.seq)?;
                w.writeU8(@intFromEnum(ev.kind))?;
                w.writeI64Le(ev.timestamp_ms)?;
                w.writeStr(ev.ref_id)?;
                w.writeStr(ev.detail)?;
                h += 1;
            }

            i += 1;
        }
    }

    static fn deserializeTenant(
        r: *BinReader,
        alloc: std.mem.Allocator,
        steps_count: *usize,
        comps_count: *usize,
        sigs_count: *usize,
    ): TenantSpace! {
        const tenant_id = r.readStrDup(alloc)?;
        errdefer { unsafe { alloc.free(tenant_id); } }

        let ts = TenantSpace {
            tenant_id: tenant_id,
            workflows: ManagedVec<WorkflowRecord>.init(alloc),
            total_steps_executed: r.readU64Le()?,
            total_replayed_step_hits: r.readU64Le()?,
            total_compensations_succeeded: r.readU64Le()?,
            total_compensations_failed: r.readU64Le()?,
            total_signals_delivered: r.readU64Le()?,
            total_timers_fired: r.readU64Le()?,
        };
        errdefer {
            let k: usize = 0;
            while (k < ts.workflows.items.len) {
                ts.workflows.items[k].deinit(alloc);
                k += 1;
            }
            ts.workflows.deinit();
        }

        const wf_count = @as(usize, r.readU32Le()?);
        let i: usize = 0;
        while (i < wf_count) {
            const wf_id = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(wf_id); } }
            const wf_type = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(wf_type); } }
            const idem_key = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(idem_key); } }
            const status = WorkflowStatus.fromU8(r.readU8()?)?;
            const max_steps = r.readU32Le()?;
            const input_payload = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(input_payload); } }
            const output_payload = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(output_payload); } }
            const failure_reason = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(failure_reason); } }
            const waiting_signal_name = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(waiting_signal_name); } }
            const signal_timeout_at_ms = r.readI64Le()?;
            const last_signal_payload = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(last_signal_payload); } }
            const waiting_timer_id = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(waiting_timer_id); } }
            const timer_fire_at_ms = r.readI64Le()?;
            const timer_reason = r.readStrDup(alloc)?;
            errdefer { unsafe { alloc.free(timer_reason); } }
            const created_at_ms = r.readI64Le()?;
            const updated_at_ms = r.readI64Le()?;
            const completed_at_ms = r.readI64Le()?;
            const next_comp_seq = r.readU32Le()?;
            const next_sig_seq = r.readU64Le()?;
            const next_ev_seq = r.readU64Le()?;

            let wf = WorkflowRecord {
                workflow_id: wf_id,
                workflow_type: wf_type,
                idempotency_key: idem_key,
                status: status,
                max_steps: max_steps,
                input_payload: input_payload,
                output_payload: output_payload,
                failure_reason: failure_reason,
                waiting_signal_name: waiting_signal_name,
                signal_timeout_at_ms: signal_timeout_at_ms,
                last_signal_payload: last_signal_payload,
                waiting_timer_id: waiting_timer_id,
                timer_fire_at_ms: timer_fire_at_ms,
                timer_reason: timer_reason,
                created_at_ms: created_at_ms,
                updated_at_ms: updated_at_ms,
                completed_at_ms: completed_at_ms,
                next_compensation_seq: next_comp_seq,
                next_signal_seq: next_sig_seq,
                next_event_seq: next_ev_seq,
                steps: ManagedVec<StepRecord>.init(alloc),
                compensations: ManagedVec<CompensationRecord>.init(alloc),
                buffered_signals: ManagedVec<BufferedSignalRecord>.init(alloc),
                history: ManagedVec<HistoryEventRecord>.init(alloc),
            };
            errdefer {
                let s_k: usize = 0;
                while (s_k < wf.steps.items.len) {
                    wf.steps.items[s_k].deinit(alloc);
                    s_k += 1;
                }
                wf.steps.deinit();
                let c_k: usize = 0;
                while (c_k < wf.compensations.items.len) {
                    wf.compensations.items[c_k].deinit(alloc);
                    c_k += 1;
                }
                wf.compensations.deinit();
                let b_k: usize = 0;
                while (b_k < wf.buffered_signals.items.len) {
                    wf.buffered_signals.items[b_k].deinit(alloc);
                    b_k += 1;
                }
                wf.buffered_signals.deinit();
                let h_k: usize = 0;
                while (h_k < wf.history.items.len) {
                    wf.history.items[h_k].deinit(alloc);
                    h_k += 1;
                }
                wf.history.deinit();
            }

            // Steps
            const s_count = @as(usize, r.readU32Le()?);
            let s: usize = 0;
            while (s < s_count) {
                const sid = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(sid); } }
                const sname = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(sname); } }
                const sst = StepStatus.fromU8(r.readU8()?)?;
                const attempt = r.readU32Le()?;
                const replay_hits = r.readU32Le()?;
                const input_hash = r.readU64Le()?;
                const sout = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(sout); } }
                const sec = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(sec); } }
                const sem = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(sem); } }
                const s_start = r.readI64Le()?;
                const s_end = r.readI64Le()?;

                wf.steps.push(StepRecord {
                    step_id: sid,
                    step_name: sname,
                    status: sst,
                    attempt: attempt,
                    replay_hits: replay_hits,
                    input_hash: input_hash,
                    output_payload: sout,
                    error_code: sec,
                    error_message: sem,
                    started_at_ms: s_start,
                    finished_at_ms: s_end,
                }) catch return error.OutOfMemory;
                steps_count.* += 1;
                s += 1;
            }

            // Compensations
            const c_count = @as(usize, r.readU32Le()?);
            let c: usize = 0;
            while (c < c_count) {
                const cid = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(cid); } }
                const csid = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(csid); } }
                const cact = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(cact); } }
                const cpay = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(cpay); } }
                const cseq = r.readU32Le()?;
                const cst = CompensationStatus.fromU8(r.readU8()?)?;
                const catt = r.readU32Le()?;
                const cmax = r.readU32Le()?;
                const cerr = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(cerr); } }
                const creg = r.readI64Le()?;
                const cfin = r.readI64Le()?;

                wf.compensations.push(CompensationRecord {
                    compensation_id: cid,
                    step_id: csid,
                    action_name: cact,
                    payload: cpay,
                    sequence: cseq,
                    status: cst,
                    attempt: catt,
                    max_attempts: cmax,
                    last_error: cerr,
                    registered_at_ms: creg,
                    finished_at_ms: cfin,
                }) catch return error.OutOfMemory;
                comps_count.* += 1;
                c += 1;
            }

            // Buffered Signals
            const b_count = @as(usize, r.readU32Le()?);
            let b: usize = 0;
            while (b < b_count) {
                const bseq = r.readU64Le()?;
                const bname = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(bname); } }
                const bsender = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(bsender); } }
                const bpay = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(bpay); } }
                const brecv = r.readI64Le()?;

                wf.buffered_signals.push(BufferedSignalRecord {
                    signal_seq: bseq,
                    signal_name: bname,
                    sender_id: bsender,
                    payload: bpay,
                    received_at_ms: brecv,
                }) catch return error.OutOfMemory;
                sigs_count.* += 1;
                b += 1;
            }

            // History Events
            const h_count = @as(usize, r.readU32Le()?);
            let h: usize = 0;
            while (h < h_count) {
                const hseq = r.readU64Le()?;
                const hkind = EventKind.fromU8(r.readU8()?)?;
                const hts = r.readI64Le()?;
                const href = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(href); } }
                const hdet = r.readStrDup(alloc)?;
                errdefer { unsafe { alloc.free(hdet); } }

                wf.history.push(HistoryEventRecord {
                    seq: hseq,
                    kind: hkind,
                    timestamp_ms: hts,
                    ref_id: href,
                    detail: hdet,
                }) catch return error.OutOfMemory;
                h += 1;
            }

            ts.workflows.push(wf) catch return error.OutOfMemory;
            i += 1;
        }

        return ts;
    }

    static fn buildArchiveFrame(
        alloc: std.mem.Allocator,
        raw: []const u8,
        tenant_count: u32,
        level: i32,
        max_archive_bytes: usize,
    ): []u8! {
        if (raw.len > max_archive_bytes) return error.ArchiveTooLarge;
        const compressed = zstdCompressWithLevel(alloc, raw, level, true) catch return error.ZstdError;
        defer { unsafe { alloc.free(compressed); } }

        const total_len = STM_HEADER_SIZE + compressed.len;
        if (total_len > max_archive_bytes) return error.ArchiveTooLarge;

        let frame = unsafe { alloc.alloc(u8, total_len) } catch return error.OutOfMemory;
        @memcpy(frame[0..4], STM_MAGIC);
        frame[4] = STM_VERSION;
        frame[5] = STM_FLAG_ZSTD;
        writeU16LeSlice(frame[6..8], 0);
        writeU32LeSlice(frame[8..12], tenant_count);
        writeU32LeSlice(frame[12..16], @as(u32, @intCast(raw.len)));
        writeU32LeSlice(frame[16..20], @as(u32, @intCast(compressed.len)));
        writeU64LeSlice(frame[20..28], computeFnv1a64(raw));
        writeU64LeSlice(frame[28..36], computeFnv1a64(compressed));
        @memcpy(frame[STM_HEADER_SIZE..], compressed);
        return frame;
    }

    pub fn exportArchive(alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(alloc, _.config.default_zstd_level);
    }

    pub fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): []u8! {
        let w = BinWriter.init(alloc);
        defer w.deinit();

        const t_count = @as(u32, @intCast(_.tenants.items.len));
        w.writeU32Le(t_count)?;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            AgentStateMachine.serializeTenant(&w, &_.tenants.items[i])?;
            i += 1;
        }

        return AgentStateMachine.buildArchiveFrame(
            alloc,
            w.buf.items,
            t_count,
            level,
            _.config.max_archive_bytes,
        );
    }

    pub fn exportTenantArchive(alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): []u8! {
        return _.exportTenantArchiveWithLevel(alloc, tenant_id, _.config.default_zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator,
        tenant_id: []const u8,
        level: i32,
    ): []u8! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const tenant = &_.tenants.items[t_idx];
        let w = BinWriter.init(alloc);
        defer w.deinit();

        w.writeU32Le(1)?;
        AgentStateMachine.serializeTenant(&w, tenant)?;

        return AgentStateMachine.buildArchiveFrame(
            alloc,
            w.buf.items,
            1,
            level,
            _.config.max_archive_bytes,
        );
    }

    /// Atomically verifies, decompresses, and imports a `"STM1"` Zstd archive.
    /// When `replace_existing` is true, existing tenants are replaced atomically;
    /// otherwise imported tenants are merged (replacing matching tenant IDs).
    /// Any corruption or OOM rolls back cleanly with 0 bytes leaked.
    pub fn importArchive(
        *_,
        archive: []const u8,
        replace_existing: bool,
    ): ArchiveImportReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if (@as(usize, hdr.raw_len) > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }

        const comp_payload = archive[STM_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch return error.ZstdError;
        defer { unsafe { _.alloc.free(raw); } }

        if (raw.len != @as(usize, hdr.raw_len)) return error.CorruptArchive;
        if (computeFnv1a64(raw) != hdr.raw_fnv64) return error.ChecksumMismatch;

        let reader = BinReader { data: raw, pos: 0 };
        const t_count = @as(usize, reader.readU32Le()?);
        if (t_count != @as(usize, hdr.tenant_count)) return error.CorruptArchive;

        let staged = ManagedVec<TenantSpace>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < staged.items.len) {
                staged.items[k].deinit(_.alloc);
                k += 1;
            }
            staged.deinit();
        }

        let wf_total: usize = 0;
        let steps_total: usize = 0;
        let comps_total: usize = 0;
        let sigs_total: usize = 0;

        let i: usize = 0;
        while (i < t_count) {
            const ts = AgentStateMachine.deserializeTenant(
                &reader,
                _.alloc,
                &steps_total,
                &comps_total,
                &sigs_total,
            )?;
            wf_total += ts.workflows.items.len;
            staged.push(ts) catch return error.OutOfMemory;
            i += 1;
        }

        if (reader.pos != raw.len) return error.CorruptArchive;

        // Atomic commit into live engine
        if (replace_existing) {
            let old_i: usize = 0;
            while (old_i < _.tenants.items.len) {
                _.tenants.items[old_i].deinit(_.alloc);
                old_i += 1;
            }
            _.tenants.deinit();
            _.tenants = staged;
        } else {
            let s_i: usize = 0;
            while (s_i < staged.items.len) {
                const incoming = staged.items[s_i];
                if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                    _.tenants.items[existing_idx].deinit(_.alloc);
                    _.tenants.items[existing_idx] = incoming;
                } else {
                    _.tenants.push(incoming) catch {
                        // Clean up remaining un-transferred staged items
                        let rem = s_i;
                        while (rem < staged.items.len) {
                            staged.items[rem].deinit(_.alloc);
                            rem += 1;
                        }
                        staged.deinit();
                        return error.OutOfMemory;
                    };
                }
                s_i += 1;
            }
            staged.deinit();
        }

        return ArchiveImportReport {
            tenants_imported: t_count,
            workflows_imported: wf_total,
            steps_imported: steps_total,
            compensations_imported: comps_total,
            buffered_signals_imported: sigs_total,
            raw_bytes: raw.len,
            compressed_bytes: archive.len,
        };
    }
}
