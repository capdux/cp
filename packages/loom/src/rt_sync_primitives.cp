// packages/loom/src/rt_sync_primitives.cp — Runtime LoomMutex, LoomRwLock, Condvar, Notify, Arc, and MPSC Channel
// Ported 1:1 from crates.io/loom@0.7.3 (src/rt/mutex.rs, rwlock.rs, condvar.rs, notify.rs, arc.rs, mpsc.rs)

import { CpVec } from "cap:col";
import { MAX_THREADS, VersionVec, Synchronize, Location } from "./rt_vv.cp";
import { ThreadSet, RtThreadState } from "./rt_thread.cp";
import { Path } from "./rt_path.cp";

/// Runtime LoomMutex state tracking owner, waiters, and happens-before handoff.
/// Ported from `loom/src/rt/mutex.rs::LoomMutex`.
pub struct RtMutex {
    pub locked: bool;
    pub owner_tid: usize?;
    pub waiters: CpVec<usize>;
    pub sync: Synchronize;
    pub track_seq_cst: bool;
    pub lock_count: usize;

    pub static fn new(track_seq_cst: bool): RtMutex {
        return RtMutex {
            locked: false,
            owner_tid: null,
            waiters: CpVec<usize>.new(),
            sync: Synchronize.new(),
            track_seq_cst: track_seq_cst,
            lock_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.waiters.deinit();
    }

    pub fn tryLock(*_, threads: *ThreadSet): bool {
        let tid = threads.activeId();
        * = threads.stepActive();
        if (_.locked) {
            return false;
        }
        _.locked = true;
        _.owner_tid = tid;
        _.lock_count += 1;
        _.sync.syncLoad(*threads.threads.data[tid].causality);
        return true;
    }

    /// Acquires the mutex or blocks the active thread if already held.
    /// Returns true if acquired immediately, false if the active thread was parked.
    pub fn lock(*_, threads: *ThreadSet, loc: Location): bool {
        if (_.tryLock(threads)) {
            return true;
        }
        let tid = threads.activeId();
        _.waiters.push(tid);
        threads.threads.data[tid].last_location = loc;
        threads.threads.data[tid].state = RtThreadState.Blocked;
        return false;
    }

    /// Releases the mutex, publishing causality and waking the next waiter if present.
    pub fn unlock(*_, threads: *ThreadSet): bool {
        let tid = threads.activeId();
        if (!_.locked) {
            return false;
        }
        if (owner := _.owner_tid) {
            if (owner != tid) {
                return false;
            }
        }
        * = threads.stepActive();
        _.sync.syncStore(threads.threads.data[tid].causality);
        _.locked = false;
        _.owner_tid = null;

        if (_.waiters.len > 0) {
            let next_tid = _.waiters.data[0];
            let i: usize = 1;
            while (i < _.waiters.len) {
                _.waiters.data[i - 1] = _.waiters.data[i];
                i += 1;
            }
            * = _.waiters.pop();
            if (next_tid < threads.spawned_count) {
                threads.threads.data[next_tid].state = RtThreadState.Runnable;
            }
        }
        return true;
    }

    pub fn isLocked(): bool {
        return _.locked;
    }
}

/// Lock state for `RtRwLock`.
pub enum RwLockState {
    Unlocked,
    Reading,
    Writing,
}

/// Runtime Read-Write Lock with concurrent reader counts, exclusive writer ownership, and causality tracking.
/// Ported from `loom/src/rt/rwlock.rs::LoomRwLock`.
pub struct RtRwLock {
    pub state: RwLockState;
    pub reader_count: usize;
    pub writer_tid: usize?;
    pub reader_waiters: CpVec<usize>;
    pub writer_waiters: CpVec<usize>;
    pub sync: Synchronize;

    pub static fn new(): RtRwLock {
        return RtRwLock {
            state: RwLockState.Unlocked,
            reader_count: 0,
            writer_tid: null,
            reader_waiters: CpVec<usize>.new(),
            writer_waiters: CpVec<usize>.new(),
            sync: Synchronize.new(),
        };
    }

    pub fn deinit(*_) {
        _.reader_waiters.deinit();
        _.writer_waiters.deinit();
    }

    pub fn tryRead(*_, threads: *ThreadSet): bool {
        let tid = threads.activeId();
        * = threads.stepActive();
        if (_.state == RwLockState.Writing) {
            return false;
        }
        _.state = RwLockState.Reading;
        _.reader_count += 1;
        _.sync.syncLoad(*threads.threads.data[tid].causality);
        return true;
    }

    pub fn readLock(*_, threads: *ThreadSet, loc: Location): bool {
        if (_.tryRead(threads)) {
            return true;
        }
        let tid = threads.activeId();
        _.reader_waiters.push(tid);
        threads.threads.data[tid].last_location = loc;
        threads.threads.data[tid].state = RtThreadState.Blocked;
        return false;
    }

    pub fn readUnlock(*_, threads: *ThreadSet): bool {
        if (_.state != RwLockState.Reading || _.reader_count == 0) {
            return false;
        }
        let tid = threads.activeId();
        * = threads.stepActive();
        _.sync.syncStore(threads.threads.data[tid].causality);
        _.reader_count -= 1;
        if (_.reader_count == 0) {
            _.state = RwLockState.Unlocked;
            _.wakeNextWaiters(threads);
        }
        return true;
    }

    pub fn tryWrite(*_, threads: *ThreadSet): bool {
        let tid = threads.activeId();
        * = threads.stepActive();
        if (_.state != RwLockState.Unlocked) {
            return false;
        }
        _.state = RwLockState.Writing;
        _.writer_tid = tid;
        _.sync.syncLoad(*threads.threads.data[tid].causality);
        return true;
    }

    pub fn writeLock(*_, threads: *ThreadSet, loc: Location): bool {
        if (_.tryWrite(threads)) {
            return true;
        }
        let tid = threads.activeId();
        _.writer_waiters.push(tid);
        threads.threads.data[tid].last_location = loc;
        threads.threads.data[tid].state = RtThreadState.Blocked;
        return false;
    }

    pub fn writeUnlock(*_, threads: *ThreadSet): bool {
        if (_.state != RwLockState.Writing) {
            return false;
        }
        let tid = threads.activeId();
        * = threads.stepActive();
        _.sync.syncStore(threads.threads.data[tid].causality);
        _.state = RwLockState.Unlocked;
        _.writer_tid = null;
        _.wakeNextWaiters(threads);
        return true;
    }

    pub fn wakeNextWaiters(*_, threads: *ThreadSet) {
        if (_.writer_waiters.len > 0) {
            let wtid = _.writer_waiters.data[0];
            let i: usize = 1;
            while (i < _.writer_waiters.len) {
                _.writer_waiters.data[i - 1] = _.writer_waiters.data[i];
                i += 1;
            }
            * = _.writer_waiters.pop();
            if (wtid < threads.spawned_count) {
                threads.threads.data[wtid].state = RtThreadState.Runnable;
            }
            return;
        }
        while (_.reader_waiters.len > 0) {
            if (rtid := _.reader_waiters.pop()) {
                if (rtid < threads.spawned_count) {
                    threads.threads.data[rtid].state = RtThreadState.Runnable;
                }
            }
        }
    }
}

/// Runtime Condition Variable supporting spurious wakeup exploration and notify_one / notify_all.
/// Ported from `loom/src/rt/condvar.rs::Condvar`.
pub struct RtCondvar {
    pub waiters: CpVec<usize>;
    pub sync: Synchronize;
    pub notify_count: usize;

    pub static fn new(): RtCondvar {
        return RtCondvar {
            waiters: CpVec<usize>.new(),
            sync: Synchronize.new(),
            notify_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.waiters.deinit();
    }

    /// Waits on the condvar, unlocking `mutex`. May return immediately on a spurious wakeup branch.
    /// Returns true if woke spuriously (mutex re-locked), false if parked on waiter queue.
    pub fn wait(*_, threads: *ThreadSet, path: *Path, mutex: *RtMutex, loc: Location): bool {
        let tid = threads.activeId();
        if (path.branchSpurious()) {
            * = threads.stepActive();
            return true;
        }
        * = mutex.unlock(threads);
        _.waiters.push(tid);
        threads.threads.data[tid].last_location = loc;
        threads.threads.data[tid].state = RtThreadState.Blocked;
        return false;
    }

    pub fn notifyOne(*_, threads: *ThreadSet): bool {
        let tid = threads.activeId();
        * = threads.stepActive();
        _.sync.syncStore(threads.threads.data[tid].causality);
        _.notify_count += 1;
        if (_.waiters.len == 0) {
            return false;
        }
        let target = _.waiters.data[0];
        let i: usize = 1;
        while (i < _.waiters.len) {
            _.waiters.data[i - 1] = _.waiters.data[i];
            i += 1;
        }
        * = _.waiters.pop();
        if (target < threads.spawned_count) {
            _.sync.syncLoad(*threads.threads.data[target].causality);
            threads.threads.data[target].state = RtThreadState.Runnable;
        }
        return true;
    }

    pub fn notifyAll(*_, threads: *ThreadSet): usize {
        let tid = threads.activeId();
        * = threads.stepActive();
        _.sync.syncStore(threads.threads.data[tid].causality);
        _.notify_count += 1;
        let woken: usize = 0;
        while (_.waiters.len > 0) {
            if (target := _.waiters.pop()) {
                if (target < threads.spawned_count) {
                    _.sync.syncLoad(*threads.threads.data[target].causality);
                    threads.threads.data[target].state = RtThreadState.Runnable;
                    woken += 1;
                }
            }
        }
        return woken;
    }
}

/// Runtime single-permit Notify primitive (used by `loom::sync::Notify` and `loom::future`).
/// Ported from `loom/src/rt/notify.rs::Notify`.
pub struct RtNotify {
    pub notified: bool;
    pub spurious: bool;
    pub waiter_tid: usize?;
    pub sync: Synchronize;

    pub static fn new(spurious: bool): RtNotify {
        return RtNotify {
            notified: false,
            spurious: spurious,
            waiter_tid: null,
            sync: Synchronize.new(),
        };
    }

    pub fn notify(*_, threads: *ThreadSet) {
        let tid = threads.activeId();
        * = threads.stepActive();
        _.sync.syncStore(threads.threads.data[tid].causality);
        _.notified = true;
        if (wtid := _.waiter_tid) {
            _.waiter_tid = null;
            if (wtid < threads.spawned_count) {
                _.sync.syncLoad(*threads.threads.data[wtid].causality);
                threads.threads.data[wtid].state = RtThreadState.Runnable;
            }
        }
    }

    /// Consumes a pending notification or parks the active thread.
    /// Returns true if immediately woken (notified or spurious), false if blocked.
    pub fn wait(*_, threads: *ThreadSet, path: *Path, loc: Location): bool {
        let tid = threads.activeId();
        * = threads.stepActive();
        if (_.notified) {
            _.notified = false;
            _.sync.syncLoad(*threads.threads.data[tid].causality);
            return true;
        }
        if (_.spurious && path.branchSpurious()) {
            return true;
        }
        _.waiter_tid = tid;
        threads.threads.data[tid].last_location = loc;
        threads.threads.data[tid].state = RtThreadState.Blocked;
        return false;
    }
}

/// Runtime atomic reference count tracker for `loom::sync::Arc`.
/// Ported from `loom/src/rt/arc.rs::Arc`.
pub struct RtArc {
    pub ref_cnt: usize;
    pub weak_cnt: usize;
    pub sync: Synchronize;
    pub dropped: bool;

    pub static fn new(): RtArc {
        return RtArc {
            ref_cnt: 1,
            weak_cnt: 0,
            sync: Synchronize.new(),
            dropped: false,
        };
    }

    pub fn refInc(*_, threads: *ThreadSet): usize {
        * = threads.stepActive();
        _.ref_cnt += 1;
        return _.ref_cnt;
    }

    /// Decrements the strong reference count with Release semantics;
    /// when reaching 0, acquires all prior Release decrements and returns true (caller runs Drop).
    pub fn refDec(*_, threads: *ThreadSet): bool {
        let tid = threads.activeId();
        * = threads.stepActive();
        _.sync.syncStore(threads.threads.data[tid].causality);
        if (_.ref_cnt > 0) {
            _.ref_cnt -= 1;
        }
        if (_.ref_cnt == 0) {
            _.sync.syncLoad(*threads.threads.data[tid].causality);
            _.dropped = true;
            return true;
        }
        return false;
    }

    pub fn weakInc(*_, threads: *ThreadSet): usize {
        * = threads.stepActive();
        _.weak_cnt += 1;
        return _.weak_cnt;
    }

    pub fn weakDec(*_, threads: *ThreadSet): usize {
        * = threads.stepActive();
        if (_.weak_cnt > 0) {
            _.weak_cnt -= 1;
        }
        return _.weak_cnt;
    }

    pub fn strongCount(): usize {
        return _.ref_cnt;
    }
}

/// Single queued message inside `RtChannel`, carrying its sender's causal vector clock.
pub struct ChannelMsg {
    pub value: i64;
    pub sender_vv: VersionVec;
}

/// Runtime MPSC channel with causal vector clock handoff and receiver parking.
/// Ported from `loom/src/rt/mpsc.rs::Channel`.
pub struct RtChannel {
    pub queue: CpVec<ChannelMsg>;
    pub closed: bool;
    pub receiver_waiter: usize?;

    pub static fn new(): RtChannel {
        return RtChannel {
            queue: CpVec<ChannelMsg>.new(),
            closed: false,
            receiver_waiter: null,
        };
    }

    pub fn deinit(*_) {
        _.queue.deinit();
    }

    pub fn sendMsg(*_, threads: *ThreadSet, value: i64): bool {
        if (_.closed) {
            return false;
        }
        let tid = threads.activeId();
        let vv = threads.stepActive();
        _.queue.push(ChannelMsg { value: value, sender_vv: vv });
        if (rtid := _.receiver_waiter) {
            _.receiver_waiter = null;
            if (rtid < threads.spawned_count) {
                threads.threads.data[rtid].state = RtThreadState.Runnable;
            }
        }
        return true;
    }

    pub fn tryRecv(*_, threads: *ThreadSet): i64? {
        let tid = threads.activeId();
        * = threads.stepActive();
        if (_.queue.len == 0) {
            return null;
        }
        let msg = _.queue.data[0];
        let i: usize = 1;
        while (i < _.queue.len) {
            _.queue.data[i - 1] = _.queue.data[i];
            i += 1;
        }
        * = _.queue.pop();
        threads.threads.data[tid].causality.join(msg.sender_vv);
        return msg.value;
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn len(): usize {
        return _.queue.len;
    }
}
