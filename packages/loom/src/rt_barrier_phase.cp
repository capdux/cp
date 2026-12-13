// packages/loom/src/rt_barrier_phase.cp — Multi-phase Barrier and two-thread Exchanger under loom
// Extends loom's barrier & synchronization verification capabilities

import { Vec } from "cap:collections";
import { Location } from "./rt_vv.cp";
import { Ordering } from "./rt_atomic.cp";
import { Execution } from "./rt_execution.cp";
import { AtomicUsize } from "./sync_atomic.cp";
import { Notify } from "./sync_locks.cp";
import { RtThreadState } from "./rt_thread.cp";

/// Multi-phase reusable barrier with waiter parking and causal vector-clock handoff.
pub struct PhasedBarrier {
    pub parties: usize;
    pub arrived: usize;
    pub phase: usize;
    pub waiters: Vec<usize>;

    pub static fn new(parties: usize): PhasedBarrier {
        let p = parties;
        if (p == 0) { p = 1; }
        return PhasedBarrier {
            parties: p,
            arrived: 0,
            phase: 0,
            waiters: Vec<usize>.new(),
        };
    }

    pub fn deinit(*_) {
        _.waiters.deinit();
    }

    /// Arrives at the barrier. Returns true if this thread was the last to arrive
    /// (completing the phase and waking all parked waiters), or false if parked.
    pub fn arriveAndWait(*_, exec: *Execution): bool {
        let tid = exec.threads.activeId();
        let cur_vv = exec.threads.stepActive();
        _.arrived += 1;
        if (_.arrived >= _.parties) {
            _.arrived = 0;
            _.phase += 1;
            // Synchronize causality across all waking waiters
            while (_.waiters.len > 0) {
                if (wtid := _.waiters.pop()) {
                    if (wtid < exec.threads.spawned_count) {
                        exec.threads.threads.data[wtid].causality.join(cur_vv);
                        exec.threads.threads.data[wtid].state = RtThreadState.Runnable;
                    }
                }
            }
            return true;
        }
        _.waiters.push(tid);
        exec.threads.threads.data[tid].last_location = Location.unknown();
        exec.threads.threads.data[tid].state = RtThreadState.Blocked;
        return false;
    }

    pub fn currentPhase(): usize {
        return _.phase;
    }

    pub fn waitingCount(): usize {
        return _.waiters.len;
    }
}

/// Two-thread synchronous value exchanger verified under loom's C11 atomics.
pub struct Exchanger {
    pub state: AtomicUsize; // 0=Empty, 1=FirstArrived, 2=Exchanged
    pub first_val: i64;
    pub second_val: i64;
    pub notify: Notify;
    pub exchange_count: usize;

    pub static fn new(exec: *Execution): Exchanger {
        return Exchanger {
            state: AtomicUsize.new(exec, 0),
            first_val: 0,
            second_val: 0,
            notify: Notify.new(exec),
            exchange_count: 0,
        };
    }

    /// Offers `val` for exchange. If a partner is already waiting, completes the exchange
    /// and returns the partner's value; otherwise stores `val` and returns null.
    pub fn tryExchange(*_, exec: *Execution, val: i64): i64? {
        let s = _.state.load(exec, Ordering.Acquire);
        if (s == 0) {
            _.first_val = val;
            let cas = _.state.compareExchange(exec, 0, 1, Ordering.AcqRel, Ordering.Acquire);
            if (cas.succeeded) {
                return null;
            }
        }
        if (_.state.load(exec, Ordering.Acquire) == 1) {
            _.second_val = val;
            let cas = _.state.compareExchange(exec, 1, 2, Ordering.AcqRel, Ordering.Acquire);
            if (cas.succeeded) {
                _.exchange_count += 1;
                _.notify.notify(exec);
                return _.first_val;
            }
        }
        return null;
    }

    /// Called by the first thread once `state == 2` to retrieve the partner's value and reset.
    pub fn takePartnerValue(*_, exec: *Execution): i64? {
        if (_.state.load(exec, Ordering.Acquire) == 2) {
            let v = _.second_val;
            _.state.store(exec, 0, Ordering.Release);
            return v;
        }
        return null;
    }
}
