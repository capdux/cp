// packages/loom/src/rt_atomic.cp — C11 memory model atomic history, fences, and RMW operations
// Ported 1:1 from crates.io/loom@0.7.3 (src/rt/atomic.rs)

import { CpVec } from "cap:col";
import { MAX_THREADS, MAX_ATOMIC_HISTORY, VersionVec, Synchronize, Location } from "./rt_vv.cp";
import { Path } from "./rt_path.cp";
import { ThreadSet } from "./rt_thread.cp";

/// C11/Rust atomic memory ordering.
pub enum Ordering {
    Relaxed,
    Release,
    Acquire,
    AcqRel,
    SeqCst,
}

/// Returns true if `order` has Acquire semantics.
pub fn hasAcquireSemantics(order: Ordering): bool {
    return order == Ordering.Acquire || order == Ordering.AcqRel || order == Ordering.SeqCst;
}

/// Returns true if `order` has Release semantics.
pub fn hasReleaseSemantics(order: Ordering): bool {
    return order == Ordering.Release || order == Ordering.AcqRel || order == Ordering.SeqCst;
}

/// Returns true if `order` is sequentially consistent.
pub fn isSeqCst(order: Ordering): bool {
    return order == Ordering.SeqCst;
}

/// Single historical store entry in a loom `RtAtomic` object.
/// Ported from `loom/src/rt/atomic.rs::Store`.
pub struct AtomicStore {
    pub value: u64;
    pub sync: Synchronize;
    pub store_vv: VersionVec;
    pub seq_cst: bool;
    pub first_seen: [5]u16;
    pub writer_tid: usize;
    pub location: Location;

    pub static fn initial(value: u64): AtomicStore {
        return AtomicStore {
            value: value,
            sync: Synchronize.new(),
            store_vv: VersionVec.new(),
            seq_cst: true,
            first_seen: [0, 0, 0, 0, 0],
            writer_tid: 0,
            location: Location.unknown(),
        };
    }

    pub static fn written(
        value: u64,
        writer_tid: usize,
        writer_vv: VersionVec,
        seq_cst: bool,
        loc: Location,
    ): AtomicStore {
        let st = AtomicStore {
            value: value,
            sync: Synchronize.new(),
            store_vv: writer_vv.clone(),
            seq_cst: seq_cst,
            first_seen: [0, 0, 0, 0, 0],
            writer_tid: writer_tid,
            location: loc,
        };
        st.sync.syncStore(writer_vv);
        return st;
    }

    pub fn recordFirstSeen(*_, tid: usize, thread_version: u16) {
        if (tid < MAX_THREADS && _.first_seen[tid] == 0) {
            _.first_seen[tid] = thread_version;
        }
    }
}

/// Result of an atomic compare-and-exchange operation.
pub struct CasResult {
    pub succeeded: bool;
    pub previous: u64;

    pub static fn ok(prev: u64): CasResult {
        return CasResult { succeeded: true, previous: prev };
    }

    pub static fn err(actual: u64): CasResult {
        return CasResult { succeeded: false, previous: actual };
    }
}

/// Runtime atomic cell maintaining a bounded C11 modification-order store history.
/// Ported 1:1 from `loom/src/rt/atomic.rs::Atomic<T>`.
pub struct RtAtomic {
    pub history: CpVec<AtomicStore>;
    pub seq_cst_index: usize;
    pub load_count: usize;
    pub store_count: usize;
    pub rmw_count: usize;

    pub static fn new(initial_val: u64): RtAtomic {
        let a = RtAtomic {
            history: CpVec<AtomicStore>.new(),
            seq_cst_index: 0,
            load_count: 0,
            store_count: 1,
            rmw_count: 0,
        };
        a.history.push(AtomicStore.initial(initial_val));
        return a;
    }

    pub fn deinit(*_) {
        _.history.deinit();
    }

    pub fn reset(*_, initial_val: u64) {
        _.history.clear();
        _.history.push(AtomicStore.initial(initial_val));
        _.seq_cst_index = 0;
        _.load_count = 0;
        _.store_count = 1;
        _.rmw_count = 0;
    }

    /// Returns the most recent value in the modification order (bypassing history exploration).
    pub fn latestValue(): u64 {
        if (_.history.len == 0) {
            return 0;
        }
        return _.history.data[_.history.len - 1].value;
    }

    /// Computes all valid store indices visible to `reader_vv` under C11 memory ordering `order`.
    pub fn visibleStoreIndices(reader_vv: VersionVec, order: Ordering): CpVec<usize> {
        let indices = CpVec<usize>.new();
        if (_.history.len == 0) {
            return indices;
        }

        // For SeqCst loads, only the latest store (or stores after last seq_cst store) are visible.
        let min_idx: usize = 0;
        if (isSeqCst(order)) {
            min_idx = _.seq_cst_index;
        }

        // Advance lower bound past any store strictly overwritten by a store the reader already observed.
        let i: usize = min_idx;
        let latest_observed: usize = min_idx;
        while (i < _.history.len) {
            if (_.history.data[i].store_vv.happensBeforeOrEq(reader_vv)) {
                latest_observed = i;
            }
            i += 1;
        }

        i = latest_observed;
        while (i < _.history.len) {
            indices.push(i);
            i += 1;
        }

        if (indices.len == 0) {
            indices.push(_.history.len - 1);
        }
        return indices;
    }

    /// Performs a C11 atomic load, branching via `path` over all valid visible historical stores.
    pub fn load(*_, threads: *ThreadSet, path: *Path, order: Ordering, loc: Location): u64 {
        * = loc;
        _.load_count += 1;
        let tid = threads.activeId();
        let reader_vv = threads.stepActive();
        let visible = _.visibleStoreIndices(reader_vv, order);
        defer visible.deinit();

        let chosen_idx: usize = _.history.len - 1;
        if (visible.len == 1) {
            chosen_idx = visible.data[0];
        } else if (visible.len > 1) {
            chosen_idx = path.branchLoad(visible.data[0..visible.len]);
        }

        if (chosen_idx >= _.history.len) {
            chosen_idx = _.history.len - 1;
        }

        _.history.data[chosen_idx].recordFirstSeen(tid, reader_vv.get(tid));
        if (hasAcquireSemantics(order)) {
            _.history.data[chosen_idx].sync.syncLoad(*threads.threads.data[tid].causality);
        }
        return _.history.data[chosen_idx].value;
    }

    /// Performs a C11 atomic store, appending to the modification order history.
    pub fn store(*_, threads: *ThreadSet, val: u64, order: Ordering, loc: Location) {
        _.store_count += 1;
        let tid = threads.activeId();
        let writer_vv = threads.stepActive();
        let sc = isSeqCst(order);

        let entry = AtomicStore.written(val, tid, writer_vv, sc, loc);
        if (hasReleaseSemantics(order)) {
            threads.threads.data[tid].released_vv.join(writer_vv);
        }

        // Maintain bounded history window of MAX_ATOMIC_HISTORY
        if (_.history.len >= MAX_ATOMIC_HISTORY) {
            let k: usize = 1;
            while (k < _.history.len) {
                _.history.data[k - 1] = _.history.data[k];
                k += 1;
            }
            _.history.data[_.history.len - 1] = entry;
            if (_.seq_cst_index > 0) {
                _.seq_cst_index -= 1;
            }
        } else {
            _.history.push(entry);
        }

        if (sc) {
            _.seq_cst_index = _.history.len - 1;
        }
    }

    /// Performs an atomic swap (read-modify-write) returning the previous value.
    pub fn swap(*_, threads: *ThreadSet, val: u64, order: Ordering, loc: Location): u64 {
        _.rmw_count += 1;
        let tid = threads.activeId();
        let prev_idx = _.history.len - 1;
        let prev = _.history.data[prev_idx].value;
        if (hasAcquireSemantics(order)) {
            _.history.data[prev_idx].sync.syncLoad(*threads.threads.data[tid].causality);
        }
        _.store(threads, val, order, loc);
        return prev;
    }

    /// Performs a strong atomic compare-and-exchange.
    pub fn compareExchange(
        *_,
        threads: *ThreadSet,
        current: u64,
        new_val: u64,
        success_order: Ordering,
        failure_order: Ordering,
        loc: Location,
    ): CasResult {
        _.rmw_count += 1;
        let tid = threads.activeId();
        let prev_idx = _.history.len - 1;
        let actual = _.history.data[prev_idx].value;
        if (actual == current) {
            if (hasAcquireSemantics(success_order)) {
                _.history.data[prev_idx].sync.syncLoad(*threads.threads.data[tid].causality);
            }
            _.store(threads, new_val, success_order, loc);
            return CasResult.ok(actual);
        }
        if (hasAcquireSemantics(failure_order)) {
            _.history.data[prev_idx].sync.syncLoad(*threads.threads.data[tid].causality);
        }
        * = threads.stepActive();
        return CasResult.err(actual);
    }

    /// Performs a weak atomic compare-and-exchange that may spuriously fail along a branch.
    pub fn compareExchangeWeak(
        *_,
        threads: *ThreadSet,
        path: *Path,
        current: u64,
        new_val: u64,
        success_order: Ordering,
        failure_order: Ordering,
        loc: Location,
    ): CasResult {
        if (path.branchSpurious()) {
            let actual = _.latestValue();
            * = threads.stepActive();
            return CasResult.err(actual);
        }
        return _.compareExchange(threads, current, new_val, success_order, failure_order, loc);
    }

    pub fn fetchAdd(*_, threads: *ThreadSet, delta: u64, order: Ordering, loc: Location): u64 {
        let prev = _.latestValue();
        * = _.swap(threads, prev +% delta, order, loc);
        return prev;
    }

    pub fn fetchSub(*_, threads: *ThreadSet, delta: u64, order: Ordering, loc: Location): u64 {
        let prev = _.latestValue();
        * = _.swap(threads, prev -% delta, order, loc);
        return prev;
    }

    pub fn fetchAnd(*_, threads: *ThreadSet, mask: u64, order: Ordering, loc: Location): u64 {
        let prev = _.latestValue();
        * = _.swap(threads, prev & mask, order, loc);
        return prev;
    }

    pub fn fetchOr(*_, threads: *ThreadSet, mask: u64, order: Ordering, loc: Location): u64 {
        let prev = _.latestValue();
        * = _.swap(threads, prev | mask, order, loc);
        return prev;
    }

    pub fn fetchXor(*_, threads: *ThreadSet, mask: u64, order: Ordering, loc: Location): u64 {
        let prev = _.latestValue();
        * = _.swap(threads, prev ^ mask, order, loc);
        return prev;
    }

    pub fn fetchMax(*_, threads: *ThreadSet, val: u64, order: Ordering, loc: Location): u64 {
        let prev = _.latestValue();
        let next = prev;
        if (val > next) {
            next = val;
        }
        * = _.swap(threads, next, order, loc);
        return prev;
    }

    pub fn fetchMin(*_, threads: *ThreadSet, val: u64, order: Ordering, loc: Location): u64 {
        let prev = _.latestValue();
        let next = prev;
        if (val < next) {
            next = val;
        }
        * = _.swap(threads, next, order, loc);
        return prev;
    }
}

/// Executes a C11 memory fence on the active thread against the global SeqCst fence clock.
/// Ported from `loom/src/rt/atomic.rs::fence`.
pub fn rtFence(threads: *ThreadSet, global_seq_cst: *VersionVec, order: Ordering) {
    let tid = threads.activeId();
    * = threads.stepActive();
    match (order) {
        Ordering.Relaxed => {},
        Ordering.Acquire => {
            threads.threads.data[tid].causality.join(global_seq_cst.*);
        },
        Ordering.Release => {
            threads.threads.data[tid].released_vv.join(threads.threads.data[tid].causality);
        },
        Ordering.AcqRel => {
            threads.threads.data[tid].causality.join(global_seq_cst.*);
            threads.threads.data[tid].released_vv.join(threads.threads.data[tid].causality);
        },
        Ordering.SeqCst => {
            threads.threads.data[tid].causality.join(global_seq_cst.*);
            global_seq_cst.join(threads.threads.data[tid].causality);
            threads.threads.data[tid].released_vv.join(threads.threads.data[tid].causality);
        },
    }
}
