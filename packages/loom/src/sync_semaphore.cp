// packages/loom/src/sync_semaphore.cp — Loom-tracked Semaphore, CountDownLatch, SeqLock, and TicketLock
// Built on loom's C11 atomics and runtime synchronization primitives

import { Vec } from "cap:collections";
import { Location } from "./rt_vv.cp";
import { Ordering } from "./rt_atomic.cp";
import { Execution, ObjectId } from "./rt_execution.cp";
import { AtomicUsize } from "./sync_atomic.cp";
import { LoomMutex, Notify } from "./sync_locks.cp";

/// Counting semaphore tracked by loom's C11 atomic and Notify runtime.
pub struct Semaphore {
    pub permits: AtomicUsize;
    pub max_permits: usize;
    pub notify: Notify;
    pub acquired_total: usize;
    pub released_total: usize;

    pub static fn new(exec: *Execution, initial_permits: usize): Semaphore {
        return Semaphore {
            permits: AtomicUsize.new(exec, initial_permits),
            max_permits: initial_permits,
            notify: Notify.new(exec),
            acquired_total: 0,
            released_total: 0,
        };
    }

    pub fn availablePermits(exec: *Execution): usize {
        return _.permits.load(exec, Ordering.Acquire);
    }

    pub fn tryAcquire(*_, exec: *Execution, n: usize): bool {
        let cur = _.permits.load(exec, Ordering.Acquire);
        if (cur < n) {
            return false;
        }
        let cas = _.permits.compareExchange(exec, cur, cur - n, Ordering.AcqRel, Ordering.Acquire);
        if (cas.succeeded) {
            _.acquired_total += n;
            return true;
        }
        return false;
    }

    pub fn release(*_, exec: *Execution, n: usize) {
        * = _.permits.fetchAdd(exec, n, Ordering.Release);
        _.released_total += n;
        _.notify.notify(exec);
    }

    pub fn waitForPermit(*_, exec: *Execution): bool {
        if (_.tryAcquire(exec, 1)) {
            return true;
        }
        return _.notify.wait(exec);
    }
}

/// One-shot countdown latch synchronizing worker threads with a waiter.
pub struct CountDownLatch {
    pub remaining: AtomicUsize;
    pub notify: Notify;

    pub static fn new(exec: *Execution, count: usize): CountDownLatch {
        return CountDownLatch {
            remaining: AtomicUsize.new(exec, count),
            notify: Notify.new(exec),
        };
    }

    pub fn countDown(*_, exec: *Execution): usize {
        let prev = _.remaining.fetchSub(exec, 1, Ordering.AcqRel);
        if (prev <= 1) {
            _.notify.notify(exec);
            return 0;
        }
        return prev - 1;
    }

    pub fn isZero(exec: *Execution): bool {
        return _.remaining.load(exec, Ordering.Acquire) == 0;
    }

    pub fn wait(*_, exec: *Execution): bool {
        if (_.isZero(exec)) {
            return true;
        }
        return _.notify.wait(exec);
    }
}

/// Optimistic Sequence Lock (SeqLock) verifying loom's Acquire/Release fence and retry semantics.
pub struct SeqLock {
    pub seq: AtomicUsize;
    pub data_a: i64;
    pub data_b: i64;
    pub read_retries: usize;

    pub static fn new(exec: *Execution, a: i64, b: i64): SeqLock {
        return SeqLock {
            seq: AtomicUsize.new(exec, 0),
            data_a: a,
            data_b: b,
            read_retries: 0,
        };
    }

    /// Writes a consistent pair `(a, b)` under odd/even sequence counter increments.
    pub fn write(*_, exec: *Execution, a: i64, b: i64) {
        let s = _.seq.load(exec, Ordering.Relaxed);
        _.seq.store(exec, s + 1, Ordering.Release); // odd = write in progress
        _.data_a = a;
        _.data_b = b;
        _.seq.store(exec, s + 2, Ordering.Release); // even = write complete
    }

    /// Snapshot returned by `SeqLock::tryRead`.
    pub fn tryRead(*_, exec: *Execution, out_a: *i64, out_b: *i64): bool {
        let s1 = _.seq.load(exec, Ordering.Acquire);
        if ((s1 & 1) != 0) {
            _.read_retries += 1;
            return false;
        }
        let a = _.data_a;
        let b = _.data_b;
        let s2 = _.seq.load(exec, Ordering.Acquire);
        if (s1 != s2) {
            _.read_retries += 1;
            return false;
        }
        *out_a = a;
        *out_b = b;
        return true;
    }

    pub fn sequence(exec: *Execution): usize {
        return _.seq.load(exec, Ordering.Acquire);
    }
}

/// Fair FIFO Ticket Lock built on `AtomicUsize` for testing starvation-free locking under loom.
pub struct TicketLock {
    pub next_ticket: AtomicUsize;
    pub now_serving: AtomicUsize;
    pub value: i64;

    pub static fn new(exec: *Execution, value: i64): TicketLock {
        return TicketLock {
            next_ticket: AtomicUsize.new(exec, 0),
            now_serving: AtomicUsize.new(exec, 0),
            value: value,
        };
    }

    /// Takes a ticket number; returns the ticket ID.
    pub fn takeTicket(exec: *Execution): usize {
        return _.next_ticket.fetchAdd(exec, 1, Ordering.Relaxed);
    }

    /// Returns true if `ticket` is currently being served (Acquire).
    pub fn isMyTurn(exec: *Execution, ticket: usize): bool {
        return _.now_serving.load(exec, Ordering.Acquire) == ticket;
    }

    /// Releases the lock by advancing `now_serving` (Release).
    pub fn unlock(exec: *Execution) {
        * = _.now_serving.fetchAdd(exec, 1, Ordering.Release);
    }

    pub fn waitersCount(exec: *Execution): usize {
        let next = _.next_ticket.load(exec, Ordering.Relaxed);
        let serving = _.now_serving.load(exec, Ordering.Acquire);
        if (next > serving) {
            return next - serving;
        }
        return 0;
    }
}

/// Read-Copy-Update (RCU) epoch counter for testing quiescent-state reclamation under loom.
pub struct EpochTracker {
    pub global_epoch: AtomicUsize;
    pub thread_epochs: [5]usize;
    pub pinned: [5]bool;

    pub static fn new(exec: *Execution): EpochTracker {
        return EpochTracker {
            global_epoch: AtomicUsize.new(exec, 1),
            thread_epochs: [0, 0, 0, 0, 0],
            pinned: [false, false, false, false, false],
        };
    }

    pub fn pin(*_, exec: *Execution): usize {
        let tid = exec.threads.activeId();
        let ep = _.global_epoch.load(exec, Ordering.Acquire);
        if (tid < 5) {
            _.thread_epochs[tid] = ep;
            _.pinned[tid] = true;
        }
        return ep;
    }

    pub fn unpin(*_, exec: *Execution) {
        let tid = exec.threads.activeId();
        if (tid < 5) {
            _.pinned[tid] = false;
        }
    }

    pub fn tryAdvance(*_, exec: *Execution): bool {
        let cur = _.global_epoch.load(exec, Ordering.Acquire);
        let i: usize = 0;
        while (i < 5) {
            if (_.pinned[i] && _.thread_epochs[i] < cur) {
                return false;
            }
            i += 1;
        }
        let cas = _.global_epoch.compareExchange(exec, cur, cur + 1, Ordering.AcqRel, Ordering.Acquire);
        return cas.succeeded;
    }

    pub fn currentEpoch(exec: *Execution): usize {
        return _.global_epoch.load(exec, Ordering.Acquire);
    }
}
