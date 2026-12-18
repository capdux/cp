// packages/loom/src/rt_execution.cp — Execution state, ObjectStore, and cooperative Scheduler
// Ported 1:1 from crates.io/loom@0.7.3 (src/rt/execution.rs, src/rt/object.rs, src/rt/scheduler.rs, src/rt/mod.rs)

import { CpVec } from "cap:col";
import { MAX_THREADS, VersionVec, Location } from "./rt_vv.cp";
import { Path } from "./rt_path.cp";
import { ThreadSet, RtThreadId } from "./rt_thread.cp";
import { RtAtomic, Ordering, rtFence } from "./rt_atomic.cp";
import { RtMutex, RtRwLock, RtCondvar, RtNotify, RtArc, RtChannel } from "./rt_sync_primitives.cp";
import { RtCell, AllocTracker, LazyStaticSet, DataRaceReport } from "./rt_cell_alloc.cp";

/// Execution-scoped identifier for tracked synchronization objects.
pub struct ObjectId {
    pub execution_id: usize;
    pub index: usize;

    pub static fn new(execution_id: usize, index: usize): ObjectId {
        return ObjectId {
            execution_id: execution_id,
            index: index,
        };
    }
}

/// Central store of all runtime synchronization objects created during a single execution.
/// Ported from `loom/src/rt/object.rs::Store`.
pub struct ObjectStore {
    pub execution_id: usize;
    pub atomics: CpVec<RtAtomic>;
    pub mutexes: CpVec<RtMutex>;
    pub rwlocks: CpVec<RtRwLock>;
    pub condvars: CpVec<RtCondvar>;
    pub notifies: CpVec<RtNotify>;
    pub arcs: CpVec<RtArc>;
    pub channels: CpVec<RtChannel>;
    pub cells: CpVec<RtCell>;

    pub static fn new(execution_id: usize): ObjectStore {
        return ObjectStore {
            execution_id: execution_id,
            atomics: CpVec<RtAtomic>.new(),
            mutexes: CpVec<RtMutex>.new(),
            rwlocks: CpVec<RtRwLock>.new(),
            condvars: CpVec<RtCondvar>.new(),
            notifies: CpVec<RtNotify>.new(),
            arcs: CpVec<RtArc>.new(),
            channels: CpVec<RtChannel>.new(),
            cells: CpVec<RtCell>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.atomics.len) { _.atomics.data[i].deinit(); i += 1; }
        _.atomics.deinit();

        i = 0;
        while (i < _.mutexes.len) { _.mutexes.data[i].deinit(); i += 1; }
        _.mutexes.deinit();

        i = 0;
        while (i < _.rwlocks.len) { _.rwlocks.data[i].deinit(); i += 1; }
        _.rwlocks.deinit();

        i = 0;
        while (i < _.condvars.len) { _.condvars.data[i].deinit(); i += 1; }
        _.condvars.deinit();

        _.notifies.deinit();
        _.arcs.deinit();

        i = 0;
        while (i < _.channels.len) { _.channels.data[i].deinit(); i += 1; }
        _.channels.deinit();

        _.cells.deinit();
    }

    pub fn reset(*_, next_execution_id: usize) {
        let i: usize = 0;
        while (i < _.atomics.len) { _.atomics.data[i].deinit(); i += 1; }
        _.atomics.clear();

        i = 0;
        while (i < _.mutexes.len) { _.mutexes.data[i].deinit(); i += 1; }
        _.mutexes.clear();

        i = 0;
        while (i < _.rwlocks.len) { _.rwlocks.data[i].deinit(); i += 1; }
        _.rwlocks.clear();

        i = 0;
        while (i < _.condvars.len) { _.condvars.data[i].deinit(); i += 1; }
        _.condvars.clear();

        _.notifies.clear();
        _.arcs.clear();

        i = 0;
        while (i < _.channels.len) { _.channels.data[i].deinit(); i += 1; }
        _.channels.clear();

        _.cells.clear();
        _.execution_id = next_execution_id;
    }

    pub fn createAtomic(*_, initial: u64): ObjectId {
        let idx = _.atomics.len;
        _.atomics.push(RtAtomic.new(initial));
        return ObjectId.new(_.execution_id, idx);
    }

    pub fn createMutex(*_, track_seq_cst: bool): ObjectId {
        let idx = _.mutexes.len;
        _.mutexes.push(RtMutex.new(track_seq_cst));
        return ObjectId.new(_.execution_id, idx);
    }

    pub fn createRwLock(*_): ObjectId {
        let idx = _.rwlocks.len;
        _.rwlocks.push(RtRwLock.new());
        return ObjectId.new(_.execution_id, idx);
    }

    pub fn createCondvar(*_): ObjectId {
        let idx = _.condvars.len;
        _.condvars.push(RtCondvar.new());
        return ObjectId.new(_.execution_id, idx);
    }

    pub fn createNotify(*_, spurious: bool): ObjectId {
        let idx = _.notifies.len;
        _.notifies.push(RtNotify.new(spurious));
        return ObjectId.new(_.execution_id, idx);
    }

    pub fn createArc(*_): ObjectId {
        let idx = _.arcs.len;
        _.arcs.push(RtArc.new());
        return ObjectId.new(_.execution_id, idx);
    }

    pub fn createChannel(*_): ObjectId {
        let idx = _.channels.len;
        _.channels.push(RtChannel.new());
        return ObjectId.new(_.execution_id, idx);
    }

    pub fn createCell(*_, threads: *ThreadSet): ObjectId {
        let idx = _.cells.len;
        _.cells.push(RtCell.new(threads));
        return ObjectId.new(_.execution_id, idx);
    }

    pub fn totalObjects(): usize {
        return _.atomics.len + _.mutexes.len + _.rwlocks.len + _.condvars.len
            + _.notifies.len + _.arcs.len + _.channels.len + _.cells.len;
    }
}

/// Complete runtime execution context coordinating threads, exploration paths,
/// object stores, memory fences, race detection, and leak checking.
/// Ported 1:1 from `loom/src/rt/execution.rs::Execution`.
pub struct Execution {
    pub id: usize;
    pub path: Path;
    pub threads: ThreadSet;
    pub objects: ObjectStore;
    pub allocs: AllocTracker;
    pub lazy_statics: LazyStaticSet;
    pub seq_cst_fence: VersionVec;
    pub max_threads: usize;
    pub max_branches: usize;
    pub check_leaks: bool;
    pub race_detected: bool;
    pub deadlock_detected: bool;
    pub leak_detected: bool;
    pub step_count: usize;

    pub static fn new(max_threads: usize, max_branches: usize, preemption_bound: usize?): Execution {
        return Execution {
            id: 1,
            path: Path.new(max_branches, preemption_bound),
            threads: ThreadSet.new(max_threads),
            objects: ObjectStore.new(1),
            allocs: AllocTracker.new(),
            lazy_statics: LazyStaticSet.new(),
            seq_cst_fence: VersionVec.new(),
            max_threads: max_threads,
            max_branches: max_branches,
            check_leaks: true,
            race_detected: false,
            deadlock_detected: false,
            leak_detected: false,
            step_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.path.deinit();
        _.threads.deinit();
        _.objects.deinit();
        _.allocs.deinit();
        _.lazy_statics.deinit();
    }

    /// Schedules the next runnable thread at a yield/preemption point via `Path::branchThread`.
    /// Returns the chosen thread ID, or null if no thread is runnable.
    pub fn schedule(*_): usize? {
        _.step_count += 1;
        let mask = _.threads.runnableMask();
        if (mask == 0) {
            if (_.threads.isDeadlocked()) {
                _.deadlock_detected = true;
            }
            return null;
        }
        let active = _.threads.activeId();
        let bit: u8 = ((1 as u8) << (active as u3));
        if ((mask & bit) == 0) {
            if (first := _.threads.firstRunnable()) {
                active = first;
            } else {
                return null;
            }
        }
        let chosen = _.path.branchThread(active, mask);
        let chosen_bit: u8 = ((1 as u8) << (chosen as u3));
        if ((mask & chosen_bit) == 0) {
            if (fallback := _.threads.firstRunnable()) {
                chosen = fallback;
            }
        }
        _.threads.setActive(chosen);
        return chosen;
    }

    /// Spawns a new thread in the current execution.
    pub fn spawnThread(*_, name: string): RtThreadId? {
        return _.threads.spawn(name);
    }

    /// Executes a C11 memory fence on the active thread.
    pub fn fence(*_, order: Ordering) {
        rtFence(*_.threads, *_.seq_cst_fence, order);
    }

    /// Enables exploration branching for subsequent operations.
    pub fn explore(*_) {
        _.path.is_exploring = true;
    }

    /// Temporarily disables exploration branching (e.g. during test setup).
    pub fn stopExploring(*_) {
        _.path.is_exploring = false;
    }

    /// Marks the current branch as pruned/skipped.
    pub fn skipBranch(*_) {
        _.path.skip_current_branch = true;
    }

    /// Validates end-of-iteration invariants (deadlocks, data races, leaks).
    /// Returns true if the iteration completed cleanly without errors.
    pub fn finalizeIteration(*_): bool {
        if (_.threads.isDeadlocked()) {
            _.deadlock_detected = true;
        }
        if (_.check_leaks && _.allocs.hasErrors()) {
            _.leak_detected = true;
        }
        let i: usize = 0;
        while (i < _.objects.cells.len) {
            if (_.objects.cells.data[i].hasDetectedRace()) {
                _.race_detected = true;
                break;
            }
            i += 1;
        }
        return !_.race_detected && !_.deadlock_detected && !_.leak_detected;
    }

    /// Advances the exploration tree to the next unexplored permutation and resets execution state.
    /// Returns true if another permutation should be run, false if exploration is complete.
    pub fn nextExecution(*_): bool {
        if (!_.path.step()) {
            return false;
        }
        _.id += 1;
        _.threads.reset();
        _.objects.reset(_.id);
        _.allocs.reset();
        _.lazy_statics.reset();
        _.seq_cst_fence.reset();
        _.step_count = 0;
        return true;
    }
}
