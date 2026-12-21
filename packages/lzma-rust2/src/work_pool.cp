// lzma-rust2/src/work_pool.cp
// Bounded FIFO WorkQueue and block-ordered WorkPool for multi-threaded
// LZMA/LZMA2/XZ readers and writers
// matching crates.io/lzma-rust2@0.26.0 (src/work_pool.rs & src/work_queue.rs).

const std = @import("std");
import { LzmaErrorKind, LzmaErrorSet, LzmaError } from "./error.cp";

/// Minimum number of worker slots permitted in a `WorkPool`.
pub const WORK_POOL_MIN_WORKERS: u32 = 1;

/// Maximum number of worker slots permitted in a `WorkPool` (matching upstream clamp(1, 256)).
pub const WORK_POOL_MAX_WORKERS: u32 = 256;

/// Sentinel `num_work` value representing an unbounded stream of work items.
pub const WORK_POOL_UNBOUNDED_WORK: u64 = 0xFFFFFFFFFFFFFFFF;

/// Default queue capacity multiplier relative to `num_workers`.
pub const WORK_POOL_DEFAULT_QUEUE_FACTOR: usize = 2;

/// Configuration for a `WorkPool` (`lzma_rust2::work_pool::WorkPoolConfig`).
pub struct WorkPoolConfig {
    /// Requested number of concurrent workers (clamped to `1..=256`).
    pub num_workers: u32,
    /// Total expected number of work items (`WORK_POOL_UNBOUNDED_WORK` if unknown).
    pub num_work: u64,
    /// Optional explicit bounded FIFO queue capacity (0 = derive from `num_workers`).
    pub queue_capacity: usize,

    /// Creates a new `WorkPoolConfig` with `num_workers` and total `num_work`.
    pub static fn init(num_workers: u32, num_work: u64): WorkPoolConfig {
        return WorkPoolConfig {
            num_workers: num_workers,
            num_work: num_work,
            queue_capacity: 0,
        };
    }

    /// Creates a `WorkPoolConfig` with explicit queue capacity.
    pub static fn withCapacity(num_workers: u32, num_work: u64, queue_capacity: usize): WorkPoolConfig {
        return WorkPoolConfig {
            num_workers: num_workers,
            num_work: num_work,
            queue_capacity: queue_capacity,
        };
    }

    /// Returns a default single-worker unbounded `WorkPoolConfig`.
    pub static fn default(): WorkPoolConfig {
        return WorkPoolConfig {
            num_workers: 1,
            num_work: WORK_POOL_UNBOUNDED_WORK,
            queue_capacity: 4,
        };
    }

    /// Returns `num_workers` clamped to `[WORK_POOL_MIN_WORKERS, WORK_POOL_MAX_WORKERS]`.
    pub fn clampedWorkers(): u32 {
        if (_.num_workers < WORK_POOL_MIN_WORKERS) return WORK_POOL_MIN_WORKERS;
        if (_.num_workers > WORK_POOL_MAX_WORKERS) return WORK_POOL_MAX_WORKERS;
        return _.num_workers;
    }

    /// Computes the effective slot/queue capacity for this configuration.
    /// Ensures at least `clampedWorkers() + 2` slots so `isFull()` matches upstream
    /// `next_index_to_dispatch - next_index_to_return > num_workers`.
    pub fn effectiveQueueCapacity(): usize {
        const min_cap: usize = (_.clampedWorkers() as usize) + 2;
        if (_.queue_capacity >= min_cap) {
            return _.queue_capacity;
        }
        const scaled: usize = (_.clampedWorkers() as usize) * WORK_POOL_DEFAULT_QUEUE_FACTOR + 2;
        return if (scaled > min_cap) scaled else min_cap;
    }

    /// Validates the configuration parameters.
    pub fn validate(): !void {
        if (_.queue_capacity > 0 and _.queue_capacity < (_.clampedWorkers() as usize) + 1) {
            return LzmaErrorSet.InvalidInput;
        }
    }
}

/// Lifecycle state of an individual `WorkSlot`.
pub enum WorkState: u8 {
    Empty = 0,
    Queued = 1,
    InProgress = 2,
    Completed = 3,
    Failed = 4,
    Cancelled = 5,

    /// Returns true if the slot is currently occupied by an unfinished item.
    pub fn isActive(): bool {
        return _ == WorkState.Queued or _ == WorkState.InProgress;
    }

    /// Returns true if the slot holds a completed result ready for ordered retrieval.
    pub fn isReady(): bool {
        return _ == WorkState.Completed;
    }

    /// Returns true if the slot ended in a terminal state (Completed, Failed, Cancelled).
    pub fn isTerminal(): bool {
        return _ == WorkState.Completed or _ == WorkState.Failed or _ == WorkState.Cancelled;
    }

    /// Returns a human-readable state label.
    pub fn name(): []const u8 {
        return switch (_) {
            WorkState.Empty => "empty",
            WorkState.Queued => "queued",
            WorkState.InProgress => "in_progress",
            WorkState.Completed => "completed",
            WorkState.Failed => "failed",
            WorkState.Cancelled => "cancelled",
        };
    }
}

/// Overall lifecycle state of a `WorkPool` (`lzma_rust2::work_pool::WorkPoolState`).
pub enum WorkPoolState: u8 {
    /// Actively accepting work and dispatching to workers.
    Dispatching = 0,
    /// No more work will be submitted; draining existing in-flight work.
    Draining = 1,
    /// All dispatched work has completed and been returned in order.
    Finished = 2,
    /// An error or cancellation occurred and the pool has been aborted.
    Error = 3,

    /// Returns true if new work items may still be submitted.
    pub fn canDispatch(): bool {
        return _ == WorkPoolState.Dispatching;
    }

    /// Returns true if the pool is in a terminal state (`Finished` or `Error`).
    pub fn isTerminal(): bool {
        return _ == WorkPoolState.Finished or _ == WorkPoolState.Error;
    }

    /// Returns a human-readable pool state label.
    pub fn name(): []const u8 {
        return switch (_) {
            WorkPoolState.Dispatching => "dispatching",
            WorkPoolState.Draining => "draining",
            WorkPoolState.Finished => "finished",
            WorkPoolState.Error => "error",
        };
    }
}

/// Owned completed result returned in strict sequence order by `WorkPool`.
pub struct WorkResult {
    pub allocator: std.mem.Allocator,
    pub seq: u64,
    pub data: []u8,
    pub uncompressed_len: usize,
    pub compressed_len: usize,
    pub checksum: u64,

    /// Frees the owned `data` buffer.
    pub fn deinit(*_) {
        if (_.data.len > 0) {
            unsafe { _.allocator.free(_.data); }
            _.data = &.{};
        }
    }

    /// Returns a read-only view of the result payload.
    pub fn bytes(): []const u8 {
        return _.data;
    }
}

/// Indexed work-item and result slot stored inside `WorkPool`.
pub struct WorkSlot {
    pub seq: u64,
    pub state: WorkState,
    pub input_data: []u8,
    pub input_owned: bool,
    pub output_data: []u8,
    pub output_owned: bool,
    pub uncompressed_len: usize,
    pub compressed_len: usize,
    pub checksum: u64,
    pub error_kind: LzmaErrorKind,
    pub error_detail: []const u8,

    /// Returns an empty, unoccupied `WorkSlot`.
    pub static fn initEmpty(): WorkSlot {
        return WorkSlot {
            seq: 0,
            state: WorkState.Empty,
            input_data: &.{},
            input_owned: false,
            output_data: &.{},
            output_owned: false,
            uncompressed_len: 0,
            compressed_len: 0,
            checksum: 0,
            error_kind: LzmaErrorKind.Ok,
            error_detail: "",
        };
    }

    /// Frees any owned input/output buffers and resets the slot to `WorkState.Empty`.
    pub fn clear(*_, allocator: std.mem.Allocator) {
        if (_.input_owned and _.input_data.len > 0) {
            unsafe { allocator.free(_.input_data); }
        }
        if (_.output_owned and _.output_data.len > 0) {
            unsafe { allocator.free(_.output_data); }
        }
        _.seq = 0;
        _.state = WorkState.Empty;
        _.input_data = &.{};
        _.input_owned = false;
        _.output_data = &.{};
        _.output_owned = false;
        _.uncompressed_len = 0;
        _.compressed_len = 0;
        _.checksum = 0;
        _.error_kind = LzmaErrorKind.Ok;
        _.error_detail = "";
    }

    /// Populates this slot with a newly queued work item, copying `src` into owned memory.
    pub fn assignQueued(*_, allocator: std.mem.Allocator, seq: u64, src: []const u8): !void {
        _.clear(allocator);
        if (src.len > 0) {
            const copy = try unsafe { allocator.alloc(u8, src.len) };
            @memcpy(copy, src);
            _.input_data = copy;
            _.input_owned = true;
        }
        _.seq = seq;
        _.state = WorkState.Queued;
        _.uncompressed_len = src.len;
    }

    /// Transitions the slot from `Queued` to `InProgress`.
    pub fn markInProgress(*_) {
        _.state = WorkState.InProgress;
    }

    /// Stores the completed output slice (copied into pool-owned memory), releases
    /// the input payload, and marks the slot `WorkState.Completed`.
    pub fn markCompleted(
        *_,
        allocator: std.mem.Allocator,
        out_bytes: []const u8,
        uncompressed_len: usize,
        compressed_len: usize,
        checksum: u64,
    ): !void {
        if (_.output_owned and _.output_data.len > 0) {
            unsafe { allocator.free(_.output_data); }
            _.output_data = &.{};
            _.output_owned = false;
        }
        if (out_bytes.len > 0) {
            const copy = try unsafe { allocator.alloc(u8, out_bytes.len) };
            @memcpy(copy, out_bytes);
            _.output_data = copy;
            _.output_owned = true;
        }
        if (_.input_owned and _.input_data.len > 0) {
            unsafe { allocator.free(_.input_data); }
            _.input_data = &.{};
            _.input_owned = false;
        }
        _.uncompressed_len = uncompressed_len;
        _.compressed_len = compressed_len;
        _.checksum = checksum;
        _.state = WorkState.Completed;
    }

    /// Stores an already-allocated output slice (transferring ownership to the slot).
    pub fn markCompletedOwned(
        *_,
        allocator: std.mem.Allocator,
        owned_out: []u8,
        uncompressed_len: usize,
        compressed_len: usize,
        checksum: u64,
    ) {
        if (_.output_owned and _.output_data.len > 0) {
            unsafe { allocator.free(_.output_data); }
        }
        if (_.input_owned and _.input_data.len > 0) {
            unsafe { allocator.free(_.input_data); }
            _.input_data = &.{};
            _.input_owned = false;
        }
        _.output_data = owned_out;
        _.output_owned = owned_out.len > 0;
        _.uncompressed_len = uncompressed_len;
        _.compressed_len = compressed_len;
        _.checksum = checksum;
        _.state = WorkState.Completed;
    }

    /// Marks the slot as failed with structured error information.
    pub fn markFailed(*_, kind: LzmaErrorKind, detail: []const u8) {
        _.state = WorkState.Failed;
        _.error_kind = kind;
        _.error_detail = detail;
    }

    /// Marks the slot as cancelled.
    pub fn markCancelled(*_) {
        _.state = WorkState.Cancelled;
    }

    /// Returns true if this slot recorded an error.
    pub fn hasError(): bool {
        return _.state == WorkState.Failed or _.error_kind != LzmaErrorKind.Ok;
    }

    /// Returns a read-only view of the slot's input buffer.
    pub fn input(): []const u8 {
        return _.input_data;
    }

    /// Returns a read-only view of the slot's output buffer.
    pub fn output(): []const u8 {
        return _.output_data;
    }

    /// Detaches the completed output buffer into a `WorkResult` and resets the slot.
    pub fn takeResult(*_, allocator: std.mem.Allocator): WorkResult {
        const res = WorkResult {
            allocator: allocator,
            seq: _.seq,
            data: _.output_data,
            uncompressed_len: _.uncompressed_len,
            compressed_len: _.compressed_len,
            checksum: _.checksum,
        };
        _.output_data = &.{};
        _.output_owned = false;
        _.clear(allocator);
        return res;
    }
}

// ============================================================================
// Bounded FIFO WorkQueue (src/work_queue.rs)
// ============================================================================

/// Bounded FIFO work-item ring buffer (`lzma_rust2::work_queue::WorkStealingQueue`).
///
/// Supports O(1) push, pop/steal, peek, graceful `close()` (which preserves
/// already-queued work while rejecting new pushes), and `discardPending()` for
/// immediate abort/shutdown.
pub struct WorkQueue {
    pub allocator: std.mem.Allocator,
    pub ring: []u64,
    pub cap: usize,
    pub head: usize,
    pub tail: usize,
    pub count: usize,
    pub closed: bool,
    pub total_pushed: u64,
    pub total_popped: u64,
    pub total_discarded: u64,

    /// Allocates a bounded FIFO `WorkQueue` with capacity `cap` (must be >= 1).
    pub static fn init(allocator: std.mem.Allocator, cap: usize): !WorkQueue {
        if (cap == 0) {
            return LzmaErrorSet.InvalidInput;
        }
        const buf = try unsafe { allocator.alloc(u64, cap) };
        @memset(buf, 0);
        return WorkQueue {
            allocator: allocator,
            ring: buf,
            cap: cap,
            head: 0,
            tail: 0,
            count: 0,
            closed: false,
            total_pushed: 0,
            total_popped: 0,
            total_discarded: 0,
        };
    }

    /// Frees the underlying ring buffer.
    pub fn deinit(*_) {
        if (_.ring.len > 0) {
            unsafe { _.allocator.free(_.ring); }
            _.ring = &.{};
            _.cap = 0;
            _.count = 0;
        }
    }

    /// Returns the maximum number of items the queue can hold.
    pub fn capacity(): usize {
        return _.cap;
    }

    /// Returns the current number of queued items.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns the number of free slots remaining before the queue is full.
    pub fn available(): usize {
        if (_.count >= _.cap) return 0;
        return _.cap - _.count;
    }

    /// Returns true if the queue currently holds zero items.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns true if the queue is at capacity.
    pub fn isFull(): bool {
        return _.count >= _.cap;
    }

    /// Returns true if `close()` has been called.
    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Returns true if the queue is both closed and empty (no more work will ever arrive).
    pub fn isClosedAndEmpty(): bool {
        return _.closed and _.count == 0;
    }

    /// Pushes `item` onto the back of the FIFO ring.
    /// Returns `false` if the queue is closed or full.
    pub fn push(*_, item: u64): bool {
        if (_.closed or _.count >= _.cap) {
            return false;
        }
        _.ring[_.tail] = item;
        _.tail += 1;
        if (_.tail == _.cap) {
            _.tail = 0;
        }
        _.count += 1;
        _.total_pushed += 1;
        return true;
    }

    /// Pops the oldest item from the front of the FIFO ring, or returns `null` if empty.
    pub fn pop(*_): u64? {
        if (_.count == 0) {
            return null;
        }
        const item = _.ring[_.head];
        _.head += 1;
        if (_.head == _.cap) {
            _.head = 0;
        }
        _.count -= 1;
        _.total_popped += 1;
        return item;
    }

    /// Non-blocking steal alias matching upstream `WorkerHandle::try_steal`.
    pub fn trySteal(*_): u64? {
        return _.pop();
    }

    /// Peeks at the front item without removing it, or returns `null` if empty.
    pub fn peek(): u64? {
        if (_.count == 0) {
            return null;
        }
        return _.ring[_.head];
    }

    /// Marks the queue as closed; subsequent `push()` calls return `false`,
    /// while already-queued items remain available to `pop()` / `trySteal()`.
    pub fn close(*_) {
        _.closed = true;
    }

    /// Immediately drops all queued items (used during `abort()` / shutdown).
    /// Returns the number of discarded items.
    pub fn discardPending(*_): usize {
        const dropped = _.count;
        _.head = 0;
        _.tail = 0;
        _.count = 0;
        _.total_discarded += dropped as u64;
        return dropped;
    }

    /// Resets the queue to open and empty while keeping its allocated capacity.
    pub fn reset(*_) {
        _.head = 0;
        _.tail = 0;
        _.count = 0;
        _.closed = false;
        _.total_pushed = 0;
        _.total_popped = 0;
        _.total_discarded = 0;
    }
}

// ============================================================================
// WorkPoolStats & WorkPool (src/work_pool.rs)
// ============================================================================

/// Snapshot of runtime counters and state for a `WorkPool`.
pub struct WorkPoolStats {
    pub num_workers: u32,
    pub num_work: u64,
    pub dispatched: u64,
    pub completed: u64,
    pub returned: u64,
    pub failed: u64,
    pub in_flight: u64,
    pub queued: usize,
    pub out_of_order_ready: usize,
    pub state: WorkPoolState,
    pub cancelled: bool,
}

/// Block-ordered work pool for multi-threaded LZMA/XZ compression and decompression
/// (`lzma_rust2::work_pool::WorkPool`).
///
/// Jobs are assigned monotonic sequence indices (`0, 1, 2, ...`), placed into a
/// bounded `WorkQueue`, executed in any order, and returned to the caller in
/// strict sequence order via `tryGetResult()` / `drainOrderedResults()`.
pub struct WorkPool {
    pub allocator: std.mem.Allocator,
    pub queue: WorkQueue,
    pub slots: []WorkSlot,
    pub slot_cap: usize,
    pub next_index_to_dispatch: u64,
    pub next_index_to_return: u64,
    pub completed_count: u64,
    pub failed_count: u64,
    pub out_of_order_ready: usize,
    pub num_workers: u32,
    pub num_work: u64,
    pub pool_state: WorkPoolState,
    pub cancelled: bool,
    pub stored_error: LzmaError,
    pub has_error: bool,

    /// Initializes a new `WorkPool` from `config`.
    pub static fn init(allocator: std.mem.Allocator, config: WorkPoolConfig): !WorkPool {
        try config.validate();
        const workers = config.clampedWorkers();
        const cap = config.effectiveQueueCapacity();

        let q = try WorkQueue.init(allocator, cap);
        errdefer q.deinit();

        let slots = try unsafe { allocator.alloc(WorkSlot, cap) };
        errdefer { unsafe { allocator.free(slots); } }
        let i: usize = 0;
        while (i < cap) {
            slots[i] = WorkSlot.initEmpty();
            i += 1;
        }

        return WorkPool {
            allocator: allocator,
            queue: q,
            slots: slots,
            slot_cap: cap,
            next_index_to_dispatch: 0,
            next_index_to_return: 0,
            completed_count: 0,
            failed_count: 0,
            out_of_order_ready: 0,
            num_workers: workers,
            num_work: config.num_work,
            pool_state: WorkPoolState.Dispatching,
            cancelled: false,
            stored_error: LzmaError.ok(),
            has_error: false,
        };
    }

    /// Frees all slot buffers, the slot table, and the underlying `WorkQueue`.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            _.slots[i].clear(_.allocator);
            i += 1;
        }
        if (_.slots.len > 0) {
            unsafe { _.allocator.free(_.slots); }
            _.slots = &.{};
            _.slot_cap = 0;
        }
        _.queue.deinit();
    }

    fn slotIndex(seq: u64): usize {
        return @intCast(seq % (_.slot_cap as u64));
    }

    /// Returns the next sequence index that will be assigned on `submit()`.
    pub fn nextIndexToDispatch(): u64 {
        return _.next_index_to_dispatch;
    }

    /// Returns the next sequence index expected by `tryGetResult()`.
    pub fn nextIndexToReturn(): u64 {
        return _.next_index_to_return;
    }

    /// Returns the number of jobs currently in flight (queued, running, or awaiting ordered return).
    pub fn inFlightCount(): u64 {
        return _.next_index_to_dispatch - _.next_index_to_return;
    }

    /// Returns true if the pool has reached its in-flight bound (`inFlight > num_workers`).
    /// Matches upstream `WorkPool::is_full`.
    pub fn isFull(): bool {
        return (_.next_index_to_dispatch - _.next_index_to_return) > (_.num_workers as u64);
    }

    /// Returns true if the pending dispatch queue has no items waiting to be popped.
    pub fn isWorkQueueEmpty(): bool {
        return _.queue.isEmpty();
    }

    /// Returns the current `WorkPoolState`.
    pub fn state(): WorkPoolState {
        return _.pool_state;
    }

    /// Sets or clears the cooperative cancellation flag.
    pub fn setCancelled(*_, flag: bool) {
        _.cancelled = flag;
    }

    /// Returns true if cancellation has been requested.
    pub fn isCancelled(): bool {
        return _.cancelled;
    }

    /// Records the first fatal error and transitions the pool to `WorkPoolState.Error`.
    pub fn recordError(*_, kind: LzmaErrorKind, detail: []const u8) {
        if (!_.has_error) {
            _.stored_error = LzmaError.init(kind, detail);
            _.has_error = true;
        }
        _.abort();
    }

    /// Checks for any recorded error or cancellation; aborts and returns the error if present.
    pub fn checkErrorAndAbort(*_): !void {
        if (_.has_error) {
            const err_set = _.stored_error.toErrorSet();
            _.abort();
            return err_set;
        }
        if (_.cancelled) {
            _.abort();
            return LzmaErrorSet.InvalidInput;
        }
        if (_.pool_state == WorkPoolState.Error) {
            return LzmaErrorSet.InvalidData;
        }
    }

    /// Submits a new work block to the pool and assigns it the next monotonic sequence index.
    /// Returns `null` if `next_index_to_dispatch >= num_work` (no more work expected).
    /// Returns `BufferTooSmall` if the pool is currently full (`isFull()`).
    pub fn submit(*_, input: []const u8): !u64? {
        try _.checkErrorAndAbort();
        if (_.pool_state != WorkPoolState.Dispatching) {
            return LzmaErrorSet.InvalidInput;
        }
        const seq = _.next_index_to_dispatch;
        if (seq >= _.num_work) {
            return null;
        }
        if (_.isFull() or _.queue.isFull()) {
            return LzmaErrorSet.BufferTooSmall;
        }

        const idx = _.slotIndex(seq);
        try _.slots[idx].assignQueued(_.allocator, seq, input);

        if (!_.queue.push(seq)) {
            _.slots[idx].clear(_.allocator);
            _.recordError(LzmaErrorKind.InvalidData, "work queue closed during submit");
            return LzmaErrorSet.InvalidData;
        }

        _.next_index_to_dispatch += 1;
        return seq;
    }

    /// Pops the next queued job's sequence index for a worker and marks its slot `InProgress`.
    /// Returns `null` if no queued work is available.
    pub fn popNextWork(*_): u64? {
        if (_.has_error or _.cancelled or _.pool_state == WorkPoolState.Error) {
            return null;
        }
        if (seq := _.queue.pop()) {
            const idx = _.slotIndex(seq);
            _.slots[idx].markInProgress();
            return seq;
        }
        return null;
    }

    /// Returns a read-only slice of the input payload for an in-flight job `seq`.
    pub fn getWorkInput(seq: u64): ([]const u8)? {
        if (seq < _.next_index_to_return or seq >= _.next_index_to_dispatch) {
            return null;
        }
        const idx = _.slotIndex(seq);
        if (_.slots[idx].seq != seq or _.slots[idx].state == WorkState.Empty) {
            return null;
        }
        return _.slots[idx].input();
    }

    /// Records the completed output for job `seq` (copying `output` into slot-owned memory).
    /// Jobs may complete in any order; `tryGetResult()` reorders them by `seq`.
    pub fn completeWork(
        *_,
        seq: u64,
        output: []const u8,
        uncompressed_len: usize,
        compressed_len: usize,
        checksum: u64,
    ): !void {
        if (seq < _.next_index_to_return or seq >= _.next_index_to_dispatch) {
            return LzmaErrorSet.InvalidInput;
        }
        const idx = _.slotIndex(seq);
        if (_.slots[idx].seq != seq) {
            return LzmaErrorSet.InvalidInput;
        }
        try _.slots[idx].markCompleted(_.allocator, output, uncompressed_len, compressed_len, checksum);
        _.completed_count += 1;
        if (seq != _.next_index_to_return) {
            _.out_of_order_ready += 1;
        }
    }

    /// Records a completed output using an already-allocated slice (transferring ownership).
    pub fn completeWorkOwned(
        *_,
        seq: u64,
        owned_output: []u8,
        uncompressed_len: usize,
        compressed_len: usize,
        checksum: u64,
    ): !void {
        if (seq < _.next_index_to_return or seq >= _.next_index_to_dispatch) {
            unsafe { _.allocator.free(owned_output); }
            return LzmaErrorSet.InvalidInput;
        }
        const idx = _.slotIndex(seq);
        if (_.slots[idx].seq != seq) {
            unsafe { _.allocator.free(owned_output); }
            return LzmaErrorSet.InvalidInput;
        }
        _.slots[idx].markCompletedOwned(_.allocator, owned_output, uncompressed_len, compressed_len, checksum);
        _.completed_count += 1;
        if (seq != _.next_index_to_return) {
            _.out_of_order_ready += 1;
        }
    }

    /// Marks job `seq` as failed and aborts the pool.
    pub fn failWork(*_, seq: u64, kind: LzmaErrorKind, detail: []const u8) {
        if (seq >= _.next_index_to_return and seq < _.next_index_to_dispatch) {
            const idx = _.slotIndex(seq);
            if (_.slots[idx].seq == seq) {
                _.slots[idx].markFailed(kind, detail);
            }
        }
        _.failed_count += 1;
        _.recordError(kind, detail);
    }

    /// Returns true if the next in-order result (`next_index_to_return`) is ready to retrieve.
    pub fn hasNextOrderedResult(): bool {
        if (_.next_index_to_return >= _.next_index_to_dispatch) {
            return false;
        }
        const idx = _.slotIndex(_.next_index_to_return);
        return _.slots[idx].state == WorkState.Completed and _.slots[idx].seq == _.next_index_to_return;
    }

    /// Attempts to retrieve the next completed result in strict sequence order.
    /// Returns `null` if the next expected sequence item has not yet completed.
    /// Caller owns the returned `WorkResult` and must call `.deinit()`.
    pub fn tryGetResult(*_): !WorkResult? {
        try _.checkErrorAndAbort();

        if (_.next_index_to_return >= _.next_index_to_dispatch) {
            if (_.pool_state == WorkPoolState.Draining) {
                _.pool_state = WorkPoolState.Finished;
            }
            return null;
        }

        const idx = _.slotIndex(_.next_index_to_return);
        if (_.slots[idx].state != WorkState.Completed or _.slots[idx].seq != _.next_index_to_return) {
            return null;
        }

        const res = _.slots[idx].takeResult(_.allocator);
        _.next_index_to_return += 1;
        if (_.out_of_order_ready > 0 and _.hasNextOrderedResult()) {
            _.out_of_order_ready -= 1;
        } else if (_.next_index_to_return == _.next_index_to_dispatch) {
            _.out_of_order_ready = 0;
        }

        if (_.pool_state == WorkPoolState.Draining and _.next_index_to_return == _.next_index_to_dispatch) {
            _.pool_state = WorkPoolState.Finished;
        }

        return res;
    }

    /// Marks that no more work will be submitted and transitions `Dispatching -> Draining`
    /// (or directly to `Finished` if all dispatched work has already been returned).
    pub fn finish(*_) {
        if (_.pool_state == WorkPoolState.Dispatching) {
            _.queue.close();
            if (_.next_index_to_return == _.next_index_to_dispatch) {
                _.pool_state = WorkPoolState.Finished;
            } else {
                _.pool_state = WorkPoolState.Draining;
            }
        }
    }

    /// Immediately aborts the pool, discards all pending queued items, closes the queue,
    /// releases all buffered slot payloads, and sets state to `WorkPoolState.Error`.
    pub fn abort(*_) {
        _.pool_state = WorkPoolState.Error;
        * = _.queue.discardPending();
        _.queue.close();
        let i: usize = 0;
        while (i < _.slots.len) {
            _.slots[i].clear(_.allocator);
            i += 1;
        }
        _.out_of_order_ready = 0;
    }

    /// Resets the pool back to `Dispatching` for a new stream while keeping allocated capacity.
    pub fn reset(*_, new_num_work: u64) {
        let i: usize = 0;
        while (i < _.slots.len) {
            _.slots[i].clear(_.allocator);
            i += 1;
        }
        _.queue.reset();
        _.next_index_to_dispatch = 0;
        _.next_index_to_return = 0;
        _.completed_count = 0;
        _.failed_count = 0;
        _.out_of_order_ready = 0;
        _.num_work = new_num_work;
        _.pool_state = WorkPoolState.Dispatching;
        _.cancelled = false;
        _.stored_error = LzmaError.ok();
        _.has_error = false;
    }

    /// Returns a snapshot of current pool statistics.
    pub fn stats(): WorkPoolStats {
        return WorkPoolStats {
            num_workers: _.num_workers,
            num_work: _.num_work,
            dispatched: _.next_index_to_dispatch,
            completed: _.completed_count,
            returned: _.next_index_to_return,
            failed: _.failed_count,
            in_flight: _.inFlightCount(),
            queued: _.queue.len(),
            out_of_order_ready: _.out_of_order_ready,
            state: _.pool_state,
            cancelled: _.cancelled,
        };
    }
}

export {
    WORK_POOL_MIN_WORKERS,
    WORK_POOL_MAX_WORKERS,
    WORK_POOL_UNBOUNDED_WORK,
    WORK_POOL_DEFAULT_QUEUE_FACTOR,
    WorkPoolConfig,
    WorkState,
    WorkPoolState,
    WorkResult,
    WorkSlot,
    WorkQueue,
    WorkPoolStats,
    WorkPool,
};
