// Origin: Losslessly ported from `lib/agent/handoff.cp` into `@agent/handoff`
// Zero-heap-allocation parallel fan-out / fan-in quorum aggregator for multi-agent execution.

const std = @import("std");

fn isFiniteF32(x: f32): bool {
    return !std.math.isNan(x) && !std.math.isInf(x);
}

/// Execution state of an individual fanned-out sub-agent task.
pub enum FanOutTaskState {
    Pending,
    Succeeded,
    Failed,
}

/// Overall quorum readiness status of a `FanOutAggregator`.
pub enum FanOutStatus {
    InProgress,
    QuorumReached,
    QuorumFailed,
}

/// Tracking slot for a single fanned-out sub-agent task and its result payload.
pub struct FanOutSlot {
    pub occupied: bool = false,
    pub task_id: u32 = 0,
    pub worker_agent_id: u32 = 0,
    pub state: FanOutTaskState = .Pending,
    pub score: f32 = 0.0,
    pub result_summary: string = "",
    pub completed_ms: i64 = 0,
}

/// Snapshot of fan-out task progress and quorum status.
pub struct FanOutSummary {
    pub submitted: usize = 0,
    pub pending: usize = 0,
    pub succeeded: usize = 0,
    pub failed: usize = 0,
    pub quorum: usize = 0,
    pub status: FanOutStatus = .InProgress,
}

fn fanOutSlotBetterDesc(a: FanOutSlot, b: FanOutSlot): bool {
    if (a.score != b.score) return a.score > b.score;
    return a.task_id < b.task_id;
}

fn sortFanOutSlotsDesc(slots: *[]FanOutSlot, count: usize) {
    if (count <= 1) return;
    let i: usize = 1;
    while (i < count) : (i += 1) {
        const key = slots[i];
        let j: usize = i;
        while (j > 0 && fanOutSlotBetterDesc(key, slots[j - 1])) : (j -= 1) {
            slots[j] = slots[j - 1];
        }
        slots[j] = key;
    }
}

/// Zero-heap-allocation parallel fan-out / fan-in quorum aggregator for multi-agent execution.
/// Tracks sub-agent task completion/failure, detects early quorum readiness (`succeeded >= quorum`)
/// or quorum impossibility, and extracts succeeded results ranked descending by score.
pub struct FanOutAggregator {
    pub slots: []FanOutSlot,
    pub submitted_count: usize = 0,
    pub succeeded_count: usize = 0,
    pub failed_count: usize = 0,
    pub quorum: usize = 1,

    /// Initializes a fan-out aggregator over caller-provided `slots` with required `quorum`.
    /// Returns `null` if `quorum == 0` or `slots.len < quorum`.
    pub static fn init(slots: *[]FanOutSlot, quorum: usize): FanOutAggregator? {
        if (quorum == 0 || slots.len < quorum) return null;

        let i: usize = 0;
        while (i < slots.len) : (i += 1) {
            slots[i] = FanOutSlot{};
        }

        return FanOutAggregator{
            slots: slots,
            submitted_count: 0,
            succeeded_count: 0,
            failed_count: 0,
            quorum: quorum,
        };
    }

    /// Registers a new parallel sub-agent task in `.Pending` state.
    /// Rejects duplicate `task_id` or full slot capacity (returns `false`).
    pub fn submit(*_, task_id: u32, worker_agent_id: u32): bool {
        if (_.submitted_count >= _.slots.len) return false;

        let i: usize = 0;
        while (i < _.submitted_count) : (i += 1) {
            if (_.slots[i].occupied && _.slots[i].task_id == task_id) {
                return false;
            }
        }

        _.slots[_.submitted_count] = FanOutSlot{
            occupied: true,
            task_id: task_id,
            worker_agent_id: worker_agent_id,
            state: FanOutTaskState.Pending,
            score: 0.0,
            result_summary: "",
            completed_ms: 0,
        };
        _.submitted_count += 1;
        return true;
    }

    /// Marks a `.Pending` task as `.Succeeded` with its confidence/relevance `score` and `result_summary`.
    /// Rejects unknown `task_id`, already-terminal tasks, or non-finite `score` (returns `false`).
    pub fn recordSuccess(
        *_,
        task_id: u32,
        score: f32,
        result_summary: string,
        completed_ms: i64,
    ): bool {
        if (!isFiniteF32(score)) return false;

        let i: usize = 0;
        while (i < _.submitted_count) : (i += 1) {
            if (_.slots[i].occupied && _.slots[i].task_id == task_id) {
                if (_.slots[i].state != FanOutTaskState.Pending) return false;
                _.slots[i].state = FanOutTaskState.Succeeded;
                _.slots[i].score = score;
                _.slots[i].result_summary = result_summary;
                _.slots[i].completed_ms = completed_ms;
                _.succeeded_count += 1;
                return true;
            }
        }
        return false;
    }

    /// Marks a `.Pending` task as `.Failed` with a failure `reason`.
    /// Rejects unknown `task_id` or already-terminal tasks (returns `false`).
    pub fn recordFailure(*_, task_id: u32, reason: string, completed_ms: i64): bool {
        let i: usize = 0;
        while (i < _.submitted_count) : (i += 1) {
            if (_.slots[i].occupied && _.slots[i].task_id == task_id) {
                if (_.slots[i].state != FanOutTaskState.Pending) return false;
                _.slots[i].state = FanOutTaskState.Failed;
                _.slots[i].result_summary = reason;
                _.slots[i].completed_ms = completed_ms;
                _.failed_count += 1;
                return true;
            }
        }
        return false;
    }

    /// Returns `true` as soon as `succeeded_count >= quorum` (enabling early fan-in proceed).
    pub fn isQuorumReady(): bool {
        return _.succeeded_count >= _.quorum;
    }

    /// Computes overall quorum status:
    /// - `.QuorumReached`: `succeeded_count >= quorum`
    /// - `.QuorumFailed`: remaining capacity or submitted pending tasks cannot reach `quorum`
    /// - `.InProgress`: quorum not yet reached and still achievable
    pub fn status(): FanOutStatus {
        if (_.succeeded_count >= _.quorum) return FanOutStatus.QuorumReached;

        const pending: usize = _.submitted_count - _.succeeded_count - _.failed_count;
        const max_possible_in_slots: usize = _.slots.len - _.failed_count;
        if (max_possible_in_slots < _.quorum) return FanOutStatus.QuorumFailed;
        if (_.submitted_count >= _.quorum && (_.succeeded_count + pending) < _.quorum) {
            return FanOutStatus.QuorumFailed;
        }
        return FanOutStatus.InProgress;
    }

    /// Returns an immutable progress & quorum summary snapshot.
    pub fn summary(): FanOutSummary {
        const pending: usize = _.submitted_count - _.succeeded_count - _.failed_count;
        return FanOutSummary{
            submitted: _.submitted_count,
            pending: pending,
            succeeded: _.succeeded_count,
            failed: _.failed_count,
            quorum: _.quorum,
            status: _.status(),
        };
    }

    /// Extracts all `.Succeeded` task slots into `out_slots` (sorted descending by `score`,
    /// tie-broken deterministically by ascending `task_id`), returning the count written.
    pub fn collectSucceeded(out_slots: *[]FanOutSlot): usize {
        if (out_slots.len == 0) return 0;

        let collected: usize = 0;
        let i: usize = 0;
        while (i < _.submitted_count) : (i += 1) {
            if (_.slots[i].occupied && _.slots[i].state == FanOutTaskState.Succeeded) {
                if (collected < out_slots.len) {
                    out_slots[collected] = _.slots[i];
                    collected += 1;
                } else {
                    sortFanOutSlotsDesc(out_slots, collected);
                    if (fanOutSlotBetterDesc(_.slots[i], out_slots[collected - 1])) {
                        out_slots[collected - 1] = _.slots[i];
                    }
                }
            }
        }

        sortFanOutSlotsDesc(out_slots, collected);
        return collected;
    }
}
