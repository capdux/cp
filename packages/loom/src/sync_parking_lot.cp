// packages/loom/src/sync_parking_lot.cp — ReentrantMutex, OnceLock, and address-keyed ParkingLot
// Built on loom's runtime synchronization primitives and C11 atomics

import { Vec } from "cap:collections";
import { Location } from "./rt_vv.cp";
import { Ordering } from "./rt_atomic.cp";
import { Execution } from "./rt_execution.cp";
import { AtomicUsize, AtomicBool } from "./sync_atomic.cp";
import { LoomMutex } from "./sync_locks.cp";
import { RtThreadState } from "./rt_thread.cp";

/// Reentrant mutual exclusion lock allowing the owning thread to lock multiple times.
pub struct ReentrantMutex {
    pub inner: LoomMutex;
    pub owner_tid: usize?;
    pub recursion_depth: usize;
    pub value: i64;

    pub static fn new(exec: *Execution, value: i64): ReentrantMutex {
        return ReentrantMutex {
            inner: LoomMutex.new(exec, 0),
            owner_tid: null,
            recursion_depth: 0,
            value: value,
        };
    }

    pub fn tryLock(*_, exec: *Execution): bool {
        let tid = exec.threads.activeId();
        if (owner := _.owner_tid) {
            if (owner == tid) {
                _.recursion_depth += 1;
                return true;
            }
            return false;
        }
        if (_.inner.tryLock(exec)) {
            _.owner_tid = tid;
            _.recursion_depth = 1;
            return true;
        }
        return false;
    }

    pub fn unlock(*_, exec: *Execution): bool {
        let tid = exec.threads.activeId();
        if (owner := _.owner_tid) {
            if (owner != tid) {
                return false;
            }
        } else {
            return false;
        }
        if (_.recursion_depth > 1) {
            _.recursion_depth -= 1;
            return true;
        }
        _.recursion_depth = 0;
        _.owner_tid = null;
        return _.inner.unlock(exec);
    }

    pub fn depth(): usize {
        return _.recursion_depth;
    }
}

/// Thread-safe one-time cell (`OnceLock`) verified under loom's Acquire/Release semantics.
pub struct OnceLock {
    pub state: AtomicUsize; // 0=Empty, 1=Initializing, 2=Initialized
    pub value: i64;

    pub static fn new(exec: *Execution): OnceLock {
        return OnceLock {
            state: AtomicUsize.new(exec, 0),
            value: 0,
        };
    }

    pub fn isInitialized(exec: *Execution): bool {
        return _.state.load(exec, Ordering.Acquire) == 2;
    }

    pub fn get(exec: *Execution): i64? {
        if (_.state.load(exec, Ordering.Acquire) == 2) {
            return _.value;
        }
        return null;
    }

    pub fn set(*_, exec: *Execution, val: i64): bool {
        let cas = _.state.compareExchange(exec, 0, 1, Ordering.AcqRel, Ordering.Acquire);
        if (!cas.succeeded) {
            return false;
        }
        _.value = val;
        _.state.store(exec, 2, Ordering.Release);
        return true;
    }

    pub fn getOrInit(*_, exec: *Execution, val: i64): i64 {
        if (existing := _.get(exec)) {
            return existing;
        }
        * = _.set(exec, val);
        return _.value;
    }

    pub fn take(*_, exec: *Execution): i64? {
        let cas = _.state.compareExchange(exec, 2, 0, Ordering.AcqRel, Ordering.Acquire);
        if (cas.succeeded) {
            return _.value;
        }
        return null;
    }
}

/// Waiter entry parked on a specific key address inside `ParkingLot`.
pub struct ParkWaiter {
    pub key: usize;
    pub tid: usize;
    pub token: usize;
}

/// Address-keyed parking lot table modeling futex-style park/unpark queues under loom.
pub struct ParkingLot {
    pub waiters: Vec<ParkWaiter>;
    pub park_count: usize;
    pub unpark_count: usize;

    pub static fn new(): ParkingLot {
        return ParkingLot {
            waiters: Vec<ParkWaiter>.new(),
            park_count: 0,
            unpark_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.waiters.deinit();
    }

    pub fn park(*_, exec: *Execution, key: usize, token: usize) {
        let tid = exec.threads.activeId();
        * = exec.threads.stepActive();
        _.waiters.push(ParkWaiter { key: key, tid: tid, token: token });
        _.park_count += 1;
        exec.threads.threads.data[tid].last_location = Location.unknown();
        exec.threads.threads.data[tid].state = RtThreadState.Blocked;
    }

    pub fn unparkOne(*_, exec: *Execution, key: usize): bool {
        let tid = exec.threads.activeId();
        let src_vv = exec.threads.stepActive();
        let i: usize = 0;
        while (i < _.waiters.len) {
            if (_.waiters.data[i].key == key) {
                let target_tid = _.waiters.data[i].tid;
                let k = i + 1;
                while (k < _.waiters.len) {
                    _.waiters.data[k - 1] = _.waiters.data[k];
                    k += 1;
                }
                * = _.waiters.pop();
                _.unpark_count += 1;
                if (target_tid < exec.threads.spawned_count) {
                    exec.threads.threads.data[target_tid].causality.join(src_vv);
                    exec.threads.threads.data[target_tid].state = RtThreadState.Runnable;
                }
                * = tid;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn unparkAll(*_, exec: *Execution, key: usize): usize {
        let woken: usize = 0;
        while (_.unparkOne(exec, key)) {
            woken += 1;
        }
        return woken;
    }

    pub fn waitingCount(key: usize): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.waiters.len) {
            if (_.waiters.data[i].key == key) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }
}
