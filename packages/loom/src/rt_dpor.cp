// packages/loom/src/rt_dpor.cp — Dynamic Partial Order Reduction (DPOR) trace analysis, conflict & sleep sets
// Ported from crates.io/loom@0.7.3 (DPOR scheduling engine across src/rt/{path,execution,access,thread}.rs)

import { CpVec } from "cap:col";
import { MAX_THREADS, VersionVec, Location } from "./rt_vv.cp";

/// Category of concurrent event recorded in a DPOR execution trace.
pub enum DporOpKind {
    AtomicLoad,
    AtomicStore,
    AtomicRmw,
    Fence,
    MutexLock,
    MutexUnlock,
    RwReadLock,
    RwWriteLock,
    CellRead,
    CellWrite,
    ThreadSpawn,
    ThreadJoin,
    ChannelSend,
    ChannelRecv,
}

/// Returns true if an operation kind mutates shared state (can conflict with reads or writes).
pub fn dporOpIsWrite(kind: DporOpKind): bool {
    match (kind) {
        DporOpKind.AtomicStore => return true,
        DporOpKind.AtomicRmw => return true,
        DporOpKind.MutexLock => return true,
        DporOpKind.MutexUnlock => return true,
        DporOpKind.RwWriteLock => return true,
        DporOpKind.CellWrite => return true,
        DporOpKind.ChannelSend => return true,
        DporOpKind.ChannelRecv => return true,
        DporOpKind.AtomicLoad => return false,
        DporOpKind.Fence => return false,
        DporOpKind.RwReadLock => return false,
        DporOpKind.CellRead => return false,
        DporOpKind.ThreadSpawn => return false,
        DporOpKind.ThreadJoin => return false,
    }
}

/// Single event node in a DPOR execution trace.
pub struct DporEvent {
    pub step_index: usize;
    pub thread_id: usize;
    pub object_index: usize;
    pub kind: DporOpKind;
    pub causality: VersionVec;
    pub location: Location;

    pub static fn new(
        step_index: usize,
        thread_id: usize,
        object_index: usize,
        kind: DporOpKind,
        causality: VersionVec,
        loc: Location,
    ): DporEvent {
        return DporEvent {
            step_index: step_index,
            thread_id: thread_id,
            object_index: object_index,
            kind: kind,
            causality: causality,
            location: loc,
        };
    }

    /// Returns true if `self` and `other` are dependent (same object, different threads, at least one write).
    pub fn isDependentWith(other: DporEvent): bool {
        if (_.thread_id == other.thread_id) {
            return false;
        }
        if (_.object_index != other.object_index) {
            return false;
        }
        return dporOpIsWrite(_.kind) || dporOpIsWrite(other.kind);
    }

    /// Returns true if `self` and `other` form a DPOR race (dependent and causally concurrent).
    pub fn racesWith(other: DporEvent): bool {
        if (!_.isDependentWith(other)) {
            return false;
        }
        return _.causality.isConcurrentWith(other.causality);
    }
}

/// A pair of event indices `(earlier_step, later_step)` representing a reversible DPOR race.
pub struct ConflictPair {
    pub earlier_step: usize;
    pub later_step: usize;
    pub earlier_tid: usize;
    pub later_tid: usize;
    pub object_index: usize;
}

/// Sleep set tracking already-explored independent thread transitions at a given state.
pub struct SleepSet {
    pub thread_mask: u8;

    pub static fn empty(): SleepSet {
        return SleepSet { thread_mask: 0 };
    }

    pub fn add(*_, tid: usize) {
        if (tid < MAX_THREADS) {
            _.thread_mask = _.thread_mask | ((1 as u8) << (tid as u3));
        }
    }

    pub fn remove(*_, tid: usize) {
        if (tid < MAX_THREADS) {
            let bit: u8 = ((1 as u8) << (tid as u3));
            _.thread_mask = _.thread_mask & (~bit);
        }
    }

    pub fn contains(tid: usize): bool {
        if (tid >= MAX_THREADS) {
            return false;
        }
        let bit: u8 = ((1 as u8) << (tid as u3));
        return (_.thread_mask & bit) != 0;
    }

    pub fn isEmpty(): bool {
        return _.thread_mask == 0;
    }

    pub fn count(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < MAX_THREADS) {
            if (_.contains(i)) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }

    pub fn clear(*_) {
        _.thread_mask = 0;
    }
}

/// Backtrack set recording which threads must be explored from a state to reverse detected races.
pub struct BacktrackSet {
    pub thread_mask: u8;
    pub done_mask: u8;

    pub static fn empty(): BacktrackSet {
        return BacktrackSet {
            thread_mask: 0,
            done_mask: 0,
        };
    }

    pub fn add(*_, tid: usize) {
        if (tid < MAX_THREADS) {
            _.thread_mask = _.thread_mask | ((1 as u8) << (tid as u3));
        }
    }

    pub fn markDone(*_, tid: usize) {
        if (tid < MAX_THREADS) {
            _.done_mask = _.done_mask | ((1 as u8) << (tid as u3));
        }
    }

    pub fn nextPending(): usize? {
        let pending = _.thread_mask & (~_.done_mask);
        let i: usize = 0;
        while (i < MAX_THREADS) {
            let bit: u8 = ((1 as u8) << (i as u3));
            if ((pending & bit) != 0) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn hasPending(): bool {
        return _.nextPending() != null;
    }

    pub fn pendingCount(): usize {
        let pending = _.thread_mask & (~_.done_mask);
        let c: usize = 0;
        let i: usize = 0;
        while (i < MAX_THREADS) {
            let bit: u8 = ((1 as u8) << (i as u3));
            if ((pending & bit) != 0) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }
}

/// Full DPOR execution trace and conflict analyzer.
/// Computes reversible conflict pairs and populates backtrack sets per state.
pub struct DporTrace {
    pub events: CpVec<DporEvent>;
    pub conflicts: CpVec<ConflictPair>;
    pub backtrack_sets: CpVec<BacktrackSet>;
    pub sleep_sets: CpVec<SleepSet>;

    pub static fn new(): DporTrace {
        return DporTrace {
            events: CpVec<DporEvent>.new(),
            conflicts: CpVec<ConflictPair>.new(),
            backtrack_sets: CpVec<BacktrackSet>.new(),
            sleep_sets: CpVec<SleepSet>.new(),
        };
    }

    pub fn deinit(*_) {
        _.events.deinit();
        _.conflicts.deinit();
        _.backtrack_sets.deinit();
        _.sleep_sets.deinit();
    }

    pub fn reset(*_) {
        _.events.clear();
        _.conflicts.clear();
        _.backtrack_sets.clear();
        _.sleep_sets.clear();
    }

    /// Appends an event to the trace and initializes its backtrack & sleep sets.
    pub fn recordEvent(
        *_,
        thread_id: usize,
        object_index: usize,
        kind: DporOpKind,
        causality: VersionVec,
        loc: Location,
    ): usize {
        let idx = _.events.len;
        _.events.push(DporEvent.new(idx, thread_id, object_index, kind, causality, loc));
        let bt = BacktrackSet.empty();
        bt.add(thread_id);
        bt.markDone(thread_id);
        _.backtrack_sets.push(bt);
        _.sleep_sets.push(SleepSet.empty());
        return idx;
    }

    /// Runs Flanagan-Godefroid DPOR conflict analysis over all recorded events.
    /// Populates `conflicts` and adds racing threads to the earlier state's `backtrack_sets`.
    pub fn analyzeConflicts(*_): usize {
        _.conflicts.clear();
        let n = _.events.len;
        let j: usize = 0;
        while (j < n) {
            let later = _.events.data[j];
            // Search backwards for the most recent dependent event on the same object
            let i = j;
            while (i > 0) {
                i -= 1;
                let earlier = _.events.data[i];
                if (earlier.isDependentWith(later)) {
                    if (!earlier.causality.happensBefore(later.causality)) {
                        _.conflicts.push(ConflictPair {
                            earlier_step: i,
                            later_step: j,
                            earlier_tid: earlier.thread_id,
                            later_tid: later.thread_id,
                            object_index: earlier.object_index,
                        });
                        _.backtrack_sets.data[i].add(later.thread_id);
                    }
                    break;
                }
            }
            j += 1;
        }
        return _.conflicts.len;
    }

    /// Computes total number of pending backtrack points across the entire trace.
    pub fn totalPendingBacktracks(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.backtrack_sets.len) {
            total += _.backtrack_sets.data[i].pendingCount();
            i += 1;
        }
        return total;
    }

    /// Returns true if `tid` is asleep at step `step_idx` and should be pruned.
    pub fn isPrunedBySleepSet(step_idx: usize, tid: usize): bool {
        if (step_idx >= _.sleep_sets.len) {
            return false;
        }
        return _.sleep_sets.data[step_idx].contains(tid);
    }

    /// Propagates sleep-set entries from `step_idx` to `step_idx + 1`, waking any thread
    /// whose next operation is dependent with the event executed at `step_idx`.
    pub fn propagateSleepSet(*_, step_idx: usize) {
        if (step_idx + 1 >= _.sleep_sets.len || step_idx >= _.events.len) {
            return;
        }
        let executed = _.events.data[step_idx];
        let prev_sleep = _.sleep_sets.data[step_idx];
        let next_sleep = SleepSet.empty();
        let tid: usize = 0;
        while (tid < MAX_THREADS) {
            if (prev_sleep.contains(tid) && tid != executed.thread_id) {
                next_sleep.add(tid);
            }
            tid += 1;
        }
        _.sleep_sets.data[step_idx + 1] = next_sleep;
    }

    pub fn len(): usize {
        return _.events.len;
    }

    pub fn conflictCount(): usize {
        return _.conflicts.len;
    }
}
