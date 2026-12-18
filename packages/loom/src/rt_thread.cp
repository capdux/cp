// packages/loom/src/rt_thread.cp — Simulated runtime threads, ThreadSet, causality clocks, and deadlock detection
// Ported 1:1 from crates.io/loom@0.7.3 (src/rt/thread.rs)

import { CpVec } from "cap:col";
import { MAX_THREADS, VersionVec, Location } from "./rt_vv.cp";

/// Unique identifier for a simulated thread within a loom execution.
pub struct RtThreadId {
    pub id: usize;

    pub static fn new(id: usize): RtThreadId {
        return RtThreadId { id: id };
    }

    pub fn asUsize(): usize {
        return _.id;
    }

    pub fn equals(other: RtThreadId): bool {
        return _.id == other.id;
    }
}

/// Scheduling state of a simulated thread.
pub enum RtThreadState {
    Runnable,
    Blocked,
    Yield,
    Terminated,
}

/// Error returned when accessing thread-local storage after thread destruction.
pub struct AccessError {
    pub message: string;

    pub static fn new(): AccessError {
        return AccessError {
            message: "cannot access a Thread Local Storage value during or after destruction",
        };
    }
}

/// Key-value slot for simulated thread-local storage (`LocalKey`).
pub struct ThreadLocalSlot {
    pub key_id: usize;
    pub value: i64;
    pub initialized: bool;
}

/// Per-thread runtime state including causality vector clock, DPOR clock,
/// park/unpark tokens, and thread-local storage.
pub struct RtThread {
    pub id: usize;
    pub name: string;
    pub state: RtThreadState;
    pub causality: VersionVec;
    pub dpor_vv: VersionVec;
    pub released_vv: VersionVec;
    pub unpark_token: bool;
    pub yield_count: usize;
    pub last_location: Location;
    pub locals: CpVec<ThreadLocalSlot>;
    pub active: bool;

    pub static fn empty(id: usize): RtThread {
        return RtThread {
            id: id,
            name: "",
            state: RtThreadState.Terminated,
            causality: VersionVec.new(),
            dpor_vv: VersionVec.new(),
            released_vv: VersionVec.new(),
            unpark_token: false,
            yield_count: 0,
            last_location: Location.unknown(),
            locals: CpVec<ThreadLocalSlot>.new(),
            active: false,
        };
    }

    pub fn deinit(*_) {
        _.locals.deinit();
    }

    pub fn initMain(*_) {
        _.name = "main";
        _.state = RtThreadState.Runnable;
        _.causality.reset();
        _.dpor_vv.reset();
        _.released_vv.reset();
        * = _.causality.inc(_.id);
        * = _.dpor_vv.inc(_.id);
        _.unpark_token = false;
        _.yield_count = 0;
        _.active = true;
        _.locals.clear();
    }

    pub fn initSpawned(*_, name: string, parent_causality: VersionVec) {
        _.name = name;
        _.state = RtThreadState.Runnable;
        _.causality = parent_causality.clone();
        _.dpor_vv = parent_causality.clone();
        _.released_vv.reset();
        * = _.causality.inc(_.id);
        * = _.dpor_vv.inc(_.id);
        _.unpark_token = false;
        _.yield_count = 0;
        _.active = true;
        _.locals.clear();
    }

    pub fn isRunnable(): bool {
        return _.active && (_.state == RtThreadState.Runnable || _.state == RtThreadState.Yield);
    }

    pub fn isBlocked(): bool {
        return _.active && _.state == RtThreadState.Blocked;
    }

    pub fn isTerminated(): bool {
        return !_.active || _.state == RtThreadState.Terminated;
    }

    pub fn setLocal(*_, key_id: usize, value: i64) {
        let i: usize = 0;
        while (i < _.locals.len) {
            if (_.locals.data[i].key_id == key_id) {
                _.locals.data[i].value = value;
                _.locals.data[i].initialized = true;
                return;
            }
            i += 1;
        }
        _.locals.push(ThreadLocalSlot {
            key_id: key_id,
            value: value,
            initialized: true,
        });
    }

    pub fn getLocal(key_id: usize): i64? {
        let i: usize = 0;
        while (i < _.locals.len) {
            if (_.locals.data[i].key_id == key_id && _.locals.data[i].initialized) {
                return _.locals.data[i].value;
            }
            i += 1;
        }
        return null;
    }
}

/// Manages the fixed-size set of up to `MAX_THREADS` simulated threads in an execution.
/// Ported 1:1 from `loom/src/rt/thread.rs::Set`.
pub struct ThreadSet {
    pub threads: CpVec<RtThread>;
    pub active_id: usize;
    pub max_threads: usize;
    pub spawned_count: usize;

    pub static fn new(max_threads: usize): ThreadSet {
        let cap = max_threads;
        if (cap > MAX_THREADS) {
            cap = MAX_THREADS;
        }
        let ts = ThreadSet {
            threads: CpVec<RtThread>.new(),
            active_id: 0,
            max_threads: cap,
            spawned_count: 1,
        };
        let i: usize = 0;
        while (i < MAX_THREADS) {
            ts.threads.push(RtThread.empty(i));
            i += 1;
        }
        ts.threads.data[0].initMain();
        return ts;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.threads.len) {
            _.threads.data[i].deinit();
            i += 1;
        }
        _.threads.deinit();
    }

    /// Resets the thread set for the next execution permutation.
    pub fn reset(*_) {
        let i: usize = 0;
        while (i < _.threads.len) {
            _.threads.data[i].state = RtThreadState.Terminated;
            _.threads.data[i].active = false;
            _.threads.data[i].locals.clear();
            i += 1;
        }
        _.threads.data[0].initMain();
        _.active_id = 0;
        _.spawned_count = 1;
    }

    /// Spawns a new simulated thread inheriting causality from the active thread.
    /// Returns the new thread's ID, or null if `max_threads` has been reached.
    pub fn spawn(*_, name: string): RtThreadId? {
        if (_.spawned_count >= _.max_threads) {
            return null;
        }
        let tid = _.spawned_count;
        _.spawned_count += 1;
        let parent_vv = _.threads.data[_.active_id].causality.clone();
        * = _.threads.data[_.active_id].causality.inc(_.active_id);
        _.threads.data[tid].initSpawned(name, parent_vv);
        return RtThreadId.new(tid);
    }

    pub fn activeId(): usize {
        return _.active_id;
    }

    pub fn setActive(*_, tid: usize) {
        if (tid < _.spawned_count) {
            _.active_id = tid;
        }
    }

    /// Increments the active thread's logical clock and returns its updated causality vector.
    pub fn stepActive(*_): VersionVec {
        * = _.threads.data[_.active_id].causality.inc(_.active_id);
        * = _.threads.data[_.active_id].dpor_vv.inc(_.active_id);
        return _.threads.data[_.active_id].causality.clone();
    }

    /// Returns a bitmask of currently runnable threads.
    pub fn runnableMask(): u8 {
        let mask: u8 = 0;
        let i: usize = 0;
        while (i < _.spawned_count) {
            if (_.threads.data[i].isRunnable()) {
                mask = mask | ((1 as u8) << (i as u3));
            }
            i += 1;
        }
        return mask;
    }

    /// Parks the active thread unless an unpark token is already pending.
    /// Returns true if the thread became blocked, false if it consumed a pending unpark token.
    pub fn parkActive(*_, loc: Location): bool {
        _.threads.data[_.active_id].last_location = loc;
        if (_.threads.data[_.active_id].unpark_token) {
            _.threads.data[_.active_id].unpark_token = false;
            return false;
        }
        _.threads.data[_.active_id].state = RtThreadState.Blocked;
        return true;
    }

    /// Unparks target thread `tid`, transferring causality from the active thread.
    pub fn unpark(*_, tid: usize) {
        if (tid >= _.spawned_count) {
            return;
        }
        let src_vv = _.threads.data[_.active_id].causality.clone();
        _.threads.data[tid].causality.join(src_vv);
        if (_.threads.data[tid].state == RtThreadState.Blocked) {
            _.threads.data[tid].state = RtThreadState.Runnable;
        } else {
            _.threads.data[tid].unpark_token = true;
        }
    }

    /// Marks the active thread as yielded.
    pub fn yieldActive(*_) {
        _.threads.data[_.active_id].state = RtThreadState.Yield;
        _.threads.data[_.active_id].yield_count += 1;
    }

    /// Marks the active thread as terminated.
    pub fn terminateActive(*_) {
        _.threads.data[_.active_id].state = RtThreadState.Terminated;
    }

    /// Joins `target_tid` into the active thread, merging causality once terminated.
    /// Returns true if the target has terminated and causality was merged.
    pub fn tryJoin(*_, target_tid: usize): bool {
        if (target_tid >= _.spawned_count) {
            return true;
        }
        if (_.threads.data[target_tid].state != RtThreadState.Terminated) {
            return false;
        }
        let target_vv = _.threads.data[target_tid].causality.clone();
        _.threads.data[_.active_id].causality.join(target_vv);
        return true;
    }

    /// Returns true if all spawned threads have terminated.
    pub fn allTerminated(): bool {
        let i: usize = 0;
        while (i < _.spawned_count) {
            if (!_.threads.data[i].isTerminated()) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns true if no thread is runnable while at least one thread is still blocked (deadlock).
    pub fn isDeadlocked(): bool {
        let any_blocked = false;
        let i: usize = 0;
        while (i < _.spawned_count) {
            if (_.threads.data[i].isRunnable()) {
                return false;
            }
            if (_.threads.data[i].isBlocked()) {
                any_blocked = true;
            }
            i += 1;
        }
        return any_blocked;
    }

    /// Picks the first runnable thread ID, or null if none are runnable.
    pub fn firstRunnable(): usize? {
        let i: usize = 0;
        while (i < _.spawned_count) {
            if (_.threads.data[i].isRunnable()) {
                return i;
            }
            i += 1;
        }
        return null;
    }
}
