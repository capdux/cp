// packages/loom/src/sync_oneshot_watch.cp — Loom-tracked Oneshot, Watch, and Broadcast channels
// Built on loom's C11 atomics, Notify, and LoomMutex primitives

import { Vec } from "cap:collections";
import { Ordering } from "./rt_atomic.cp";
import { Execution } from "./rt_execution.cp";
import { AtomicUsize, AtomicBool } from "./sync_atomic.cp";
import { Notify, LoomMutex } from "./sync_locks.cp";

/// Lifecycle state of a oneshot channel slot.
pub enum OneshotState {
    Empty,
    Sent,
    Received,
    Closed,
}

/// Single-use loom-tracked oneshot channel synchronizing a producer and consumer.
pub struct OneshotChannel {
    pub state: AtomicUsize; // 0=Empty, 1=Sent, 2=Received, 3=Closed
    pub value: i64;
    pub notify: Notify;

    pub static fn new(exec: *Execution): OneshotChannel {
        return OneshotChannel {
            state: AtomicUsize.new(exec, 0),
            value: 0,
            notify: Notify.new(exec),
        };
    }

    pub fn currentState(exec: *Execution): OneshotState {
        let s = _.state.load(exec, Ordering.Acquire);
        if (s == 0) { return OneshotState.Empty; }
        if (s == 1) { return OneshotState.Sent; }
        if (s == 2) { return OneshotState.Received; }
        return OneshotState.Closed;
    }

    pub fn sendValue(*_, exec: *Execution, val: i64): bool {
        let cur = _.state.load(exec, Ordering.Acquire);
        if (cur != 0) {
            return false;
        }
        _.value = val;
        let cas = _.state.compareExchange(exec, 0, 1, Ordering.AcqRel, Ordering.Acquire);
        if (cas.succeeded) {
            _.notify.notify(exec);
            return true;
        }
        return false;
    }

    pub fn tryRecv(*_, exec: *Execution): i64? {
        let cur = _.state.load(exec, Ordering.Acquire);
        if (cur != 1) {
            return null;
        }
        let cas = _.state.compareExchange(exec, 1, 2, Ordering.AcqRel, Ordering.Acquire);
        if (cas.succeeded) {
            return _.value;
        }
        return null;
    }

    pub fn close(*_, exec: *Execution) {
        * = _.state.compareExchange(exec, 0, 3, Ordering.AcqRel, Ordering.Acquire);
        _.notify.notify(exec);
    }

    pub fn isClosed(exec: *Execution): bool {
        return _.state.load(exec, Ordering.Acquire) == 3;
    }
}

/// Loom-tracked single-producer, multi-consumer latest-value `WatchChannel`.
pub struct WatchChannel {
    pub version: AtomicUsize;
    pub value: i64;
    pub closed: AtomicBool;
    pub lock: LoomMutex;
    pub notify: Notify;

    pub static fn new(exec: *Execution, initial: i64): WatchChannel {
        return WatchChannel {
            version: AtomicUsize.new(exec, 1),
            value: initial,
            closed: AtomicBool.new(exec, false),
            lock: LoomMutex.new(exec, 0),
            notify: Notify.new(exec),
        };
    }

    pub fn sendValue(*_, exec: *Execution, new_val: i64): bool {
        if (_.closed.load(exec, Ordering.Acquire)) {
            return false;
        }
        if (!_.lock.tryLock(exec)) {
            return false;
        }
        _.value = new_val;
        * = _.version.fetchAdd(exec, 1, Ordering.Release);
        * = _.lock.unlock(exec);
        _.notify.notify(exec);
        return true;
    }

    pub fn borrow(exec: *Execution): i64 {
        * = _.version.load(exec, Ordering.Acquire);
        return _.value;
    }

    pub fn currentVersion(exec: *Execution): usize {
        return _.version.load(exec, Ordering.Acquire);
    }

    pub fn close(*_, exec: *Execution) {
        _.closed.store(exec, true, Ordering.Release);
        _.notify.notify(exec);
    }

    pub fn isClosed(exec: *Execution): bool {
        return _.closed.load(exec, Ordering.Acquire);
    }
}

/// Subscriber cursor for `WatchChannel`, tracking the last observed version.
pub struct WatchCursor {
    pub seen_version: usize;

    pub static fn new(initial_version: usize): WatchCursor {
        return WatchCursor { seen_version: initial_version };
    }

    pub fn hasChanged(exec: *Execution, ch: WatchChannel): bool {
        return ch.currentVersion(exec) != _.seen_version;
    }

    pub fn markAndRead(*_, exec: *Execution, ch: WatchChannel): i64 {
        _.seen_version = ch.currentVersion(exec);
        return ch.borrow(exec);
    }
}

/// Multi-consumer bounded broadcast ring buffer tracked under loom's C11 memory model.
pub struct BroadcastRing {
    pub buffer: Vec<i64>;
    pub capacity: usize;
    pub tail_seq: AtomicUsize;
    pub lock: LoomMutex;
    pub closed: AtomicBool;

    pub static fn new(exec: *Execution, capacity: usize): BroadcastRing {
        let cap = capacity;
        if (cap < 2) { cap = 2; }
        let buf = Vec<i64>.new();
        let i: usize = 0;
        while (i < cap) {
            buf.push(0);
            i += 1;
        }
        return BroadcastRing {
            buffer: buf,
            capacity: cap,
            tail_seq: AtomicUsize.new(exec, 0),
            lock: LoomMutex.new(exec, 0),
            closed: AtomicBool.new(exec, false),
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit();
    }

    pub fn publish(*_, exec: *Execution, value: i64): usize? {
        if (_.closed.load(exec, Ordering.Acquire)) {
            return null;
        }
        if (!_.lock.tryLock(exec)) {
            return null;
        }
        let seq = _.tail_seq.load(exec, Ordering.Relaxed);
        _.buffer.data[seq % _.capacity] = value;
        _.tail_seq.store(exec, seq + 1, Ordering.Release);
        * = _.lock.unlock(exec);
        return seq;
    }

    pub fn latestSeq(exec: *Execution): usize {
        return _.tail_seq.load(exec, Ordering.Acquire);
    }

    pub fn close(*_, exec: *Execution) {
        _.closed.store(exec, true, Ordering.Release);
    }
}

/// Outcome of reading from a `BroadcastRing` via a `BroadcastSub`.
pub enum BroadcastRecvKind {
    Value,
    Empty,
    Lagged,
    Closed,
}

/// Result returned by `BroadcastSub::tryRecv`.
pub struct BroadcastRecvResult {
    pub kind: BroadcastRecvKind;
    pub value: i64;
    pub skipped: usize;
}

/// Independent subscriber cursor reading from a `BroadcastRing`.
pub struct BroadcastSub {
    pub next_seq: usize;

    pub static fn new(start_seq: usize): BroadcastSub {
        return BroadcastSub { next_seq: start_seq };
    }

    pub fn tryRecv(*_, exec: *Execution, ring: BroadcastRing): BroadcastRecvResult {
        let tail = ring.latestSeq(exec);
        if (_.next_seq >= tail) {
            if (ring.closed.load(exec, Ordering.Acquire)) {
                return BroadcastRecvResult { kind: BroadcastRecvKind.Closed, value: 0, skipped: 0 };
            }
            return BroadcastRecvResult { kind: BroadcastRecvKind.Empty, value: 0, skipped: 0 };
        }
        if (tail - _.next_seq > ring.capacity) {
            let earliest = tail - ring.capacity;
            let skipped = earliest - _.next_seq;
            _.next_seq = earliest;
            return BroadcastRecvResult { kind: BroadcastRecvKind.Lagged, value: 0, skipped: skipped };
        }
        let val = ring.buffer.data[_.next_seq % ring.capacity];
        _.next_seq += 1;
        return BroadcastRecvResult { kind: BroadcastRecvKind.Value, value: val, skipped: 0 };
    }
}
