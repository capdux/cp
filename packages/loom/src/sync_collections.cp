// packages/loom/src/sync_collections.cp — Loom-tracked Once, TreiberStack, BoundedRingQueue, and RwTable
// Built on loom's C11 atomics, LoomMutex, LoomRwLock, and UnsafeCell race detection

import { CpVec } from "cap:col";
import { Ordering } from "./rt_atomic.cp";
import { Execution } from "./rt_execution.cp";
import { AtomicUsize, AtomicBool } from "./sync_atomic.cp";
import { LoomMutex, LoomRwLock } from "./sync_locks.cp";

/// Initialization state for `Once` (mirrors `std::sync::Once` / `loom::sync::Once`).
pub enum OnceState {
    Incomplete,
    Running,
    Complete,
    Poisoned,
}

/// Loom-tracked one-time initialization primitive (`Once`).
pub struct Once {
    pub state: AtomicUsize;
    pub mutex: LoomMutex;
    pub init_count: usize;

    pub static fn new(exec: *Execution): Once {
        return Once {
            state: AtomicUsize.new(exec, 0),
            mutex: LoomMutex.new(exec, 0),
            init_count: 0,
        };
    }

    pub fn currentState(exec: *Execution): OnceState {
        let v = _.state.load(exec, Ordering.Acquire);
        if (v == 0) { return OnceState.Incomplete; }
        if (v == 1) { return OnceState.Running; }
        if (v == 2) { return OnceState.Complete; }
        return OnceState.Poisoned;
    }

    pub fn isCompleted(exec: *Execution): bool {
        return _.state.load(exec, Ordering.Acquire) == 2;
    }

    /// Attempts to claim initialization. Returns true if the caller should run the init routine.
    pub fn beginInit(*_, exec: *Execution): bool {
        if (_.isCompleted(exec)) {
            return false;
        }
        if (!_.mutex.tryLock(exec)) {
            return false;
        }
        if (_.state.load(exec, Ordering.Acquire) == 2) {
            * = _.mutex.unlock(exec);
            return false;
        }
        _.state.store(exec, 1, Ordering.Release);
        return true;
    }

    /// Marks initialization complete and releases the internal lock.
    pub fn finishInit(*_, exec: *Execution) {
        _.init_count += 1;
        _.state.store(exec, 2, Ordering.Release);
        * = _.mutex.unlock(exec);
    }

    /// Marks initialization poisoned and releases the internal lock.
    pub fn poisonInit(*_, exec: *Execution) {
        _.state.store(exec, 3, Ordering.Release);
        * = _.mutex.unlock(exec);
    }
}

/// Node in a loom-tracked lock-free Treiber stack.
pub struct TreiberNode {
    pub value: i64;
    pub next_index: usize?;
    pub active: bool;
}

/// Lock-free Treiber stack operating under loom's C11 atomic CAS history.
/// Uses a tagged head index `(version << 16) | index` to prevent ABA hazards.
pub struct TreiberStack {
    pub nodes: CpVec<TreiberNode>;
    pub head_tagged: AtomicUsize;
    pub push_count: usize;
    pub pop_count: usize;

    pub static fn new(exec: *Execution): TreiberStack {
        // 0xFFFF sentinel indicates empty stack
        return TreiberStack {
            nodes: CpVec<TreiberNode>.new(),
            head_tagged: AtomicUsize.new(exec, 0xFFFF),
            push_count: 0,
            pop_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit();
    }

    pub fn push(*_, exec: *Execution, value: i64): bool {
        let cur_tagged = _.head_tagged.load(exec, Ordering.Acquire);
        let cur_idx = cur_tagged & 0xFFFF;
        let cur_ver = cur_tagged >> 16;

        let next_opt: usize? = null;
        if (cur_idx != 0xFFFF) {
            next_opt = cur_idx;
        }

        let new_idx = _.nodes.len;
        if (new_idx >= 0xFFFE) {
            return false;
        }
        _.nodes.push(TreiberNode {
            value: value,
            next_index: next_opt,
            active: true,
        });

        let new_tagged = ((cur_ver +% 1) << 16) | (new_idx & 0xFFFF);
        let cas = _.head_tagged.compareExchange(exec, cur_tagged, new_tagged, Ordering.AcqRel, Ordering.Acquire);
        if (cas.succeeded) {
            _.push_count += 1;
            return true;
        }
        return false;
    }

    pub fn pop(*_, exec: *Execution): i64? {
        let cur_tagged = _.head_tagged.load(exec, Ordering.Acquire);
        let cur_idx = cur_tagged & 0xFFFF;
        if (cur_idx == 0xFFFF || cur_idx >= _.nodes.len) {
            return null;
        }
        let cur_ver = cur_tagged >> 16;
        let next_idx: usize = 0xFFFF;
        if (ni := _.nodes.data[cur_idx].next_index) {
            next_idx = ni;
        }
        let new_tagged = ((cur_ver +% 1) << 16) | (next_idx & 0xFFFF);
        let cas = _.head_tagged.compareExchange(exec, cur_tagged, new_tagged, Ordering.AcqRel, Ordering.Acquire);
        if (cas.succeeded) {
            _.nodes.data[cur_idx].active = false;
            _.pop_count += 1;
            return _.nodes.data[cur_idx].value;
        }
        return null;
    }

    pub fn isEmpty(exec: *Execution): bool {
        let tagged = _.head_tagged.load(exec, Ordering.Acquire);
        return (tagged & 0xFFFF) == 0xFFFF;
    }
}

/// Loom-tracked bounded SPSC/MPMC ring buffer using Acquire/Release head & tail indices.
pub struct BoundedRingQueue {
    pub slots: CpVec<i64>;
    pub capacity: usize;
    pub head: AtomicUsize;
    pub tail: AtomicUsize;

    pub static fn new(exec: *Execution, capacity: usize): BoundedRingQueue {
        let cap = capacity;
        if (cap < 2) { cap = 2; }
        let slots = CpVec<i64>.new();
        let i: usize = 0;
        while (i < cap) {
            slots.push(0);
            i += 1;
        }
        return BoundedRingQueue {
            slots: slots,
            capacity: cap,
            head: AtomicUsize.new(exec, 0),
            tail: AtomicUsize.new(exec, 0),
        };
    }

    pub fn deinit(*_) {
        _.slots.deinit();
    }

    pub fn len(exec: *Execution): usize {
        let t = _.tail.load(exec, Ordering.Acquire);
        let h = _.head.load(exec, Ordering.Acquire);
        if (t >= h) {
            return t - h;
        }
        return 0;
    }

    pub fn isFull(exec: *Execution): bool {
        return _.len(exec) >= _.capacity;
    }

    pub fn isEmpty(exec: *Execution): bool {
        return _.len(exec) == 0;
    }

    pub fn tryPush(*_, exec: *Execution, value: i64): bool {
        let t = _.tail.load(exec, Ordering.Relaxed);
        let h = _.head.load(exec, Ordering.Acquire);
        if (t - h >= _.capacity) {
            return false;
        }
        _.slots.data[t % _.capacity] = value;
        _.tail.store(exec, t + 1, Ordering.Release);
        return true;
    }

    pub fn tryPop(*_, exec: *Execution): i64? {
        let h = _.head.load(exec, Ordering.Relaxed);
        let t = _.tail.load(exec, Ordering.Acquire);
        if (h >= t) {
            return null;
        }
        let val = _.slots.data[h % _.capacity];
        _.head.store(exec, h + 1, Ordering.Release);
        return val;
    }
}

/// Entry stored inside `RwTable`.
pub struct RwTableEntry {
    pub key: i64;
    pub value: i64;
}

/// Concurrent key-value table synchronized by `loom::sync::LoomRwLock`.
pub struct RwTable {
    pub lock: LoomRwLock;
    pub entries: CpVec<RwTableEntry>;

    pub static fn new(exec: *Execution): RwTable {
        return RwTable {
            lock: LoomRwLock.new(exec, 0),
            entries: CpVec<RwTableEntry>.new(),
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn insert(*_, exec: *Execution, key: i64, value: i64): bool {
        if (!_.lock.tryWrite(exec)) {
            return false;
        }
        let i: usize = 0;
        let updated = false;
        while (i < _.entries.len) {
            if (_.entries.data[i].key == key) {
                _.entries.data[i].value = value;
                updated = true;
                break;
            }
            i += 1;
        }
        if (!updated) {
            _.entries.push(RwTableEntry { key: key, value: value });
        }
        * = _.lock.writeUnlock(exec);
        return true;
    }

    pub fn get(exec: *Execution, key: i64): i64? {
        if (!_.lock.tryRead(exec)) {
            return null;
        }
        let found: i64? = null;
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.data[i].key == key) {
                found = _.entries.data[i].value;
                break;
            }
            i += 1;
        }
        * = _.lock.readUnlock(exec);
        return found;
    }

    pub fn len(exec: *Execution): usize {
        if (!_.lock.tryRead(exec)) {
            return 0;
        }
        let n = _.entries.len;
        * = _.lock.readUnlock(exec);
        return n;
    }
}

/// Loom-tracked SpinLock built on `AtomicBool` with Acquire/Release ordering.
pub struct SpinLock {
    pub locked: AtomicBool;
    pub value: i64;
    pub contention_spins: usize;

    pub static fn new(exec: *Execution, value: i64): SpinLock {
        return SpinLock {
            locked: AtomicBool.new(exec, false),
            value: value,
            contention_spins: 0,
        };
    }

    pub fn tryLock(*_, exec: *Execution): bool {
        let cas = _.locked.compareExchange(exec, false, true, Ordering.Acquire, Ordering.Relaxed);
        if (!cas.succeeded) {
            _.contention_spins += 1;
            return false;
        }
        return true;
    }

    pub fn unlock(*_, exec: *Execution) {
        _.locked.store(exec, false, Ordering.Release);
    }

    pub fn isLocked(exec: *Execution): bool {
        return _.locked.load(exec, Ordering.Relaxed);
    }
}
