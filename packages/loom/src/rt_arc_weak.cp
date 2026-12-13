// packages/loom/src/rt_arc_weak.cp — Weak reference upgrades, AtomicArc, and RefCount audit tracker
// Ported from crates.io/loom@0.7.3 (src/sync/arc.rs & src/rt/arc.rs)

import { Vec } from "cap:collections";
import { Ordering } from "./rt_atomic.cp";
import { Execution, ObjectId } from "./rt_execution.cp";
import { Arc } from "./sync_locks.cp";
import { AtomicUsize } from "./sync_atomic.cp";

/// Weak handle associated with a loom-tracked `Arc` (mirrors `std::sync::Weak`).
pub struct WeakRef {
    pub object_id: ObjectId;
    pub value: i64;
    pub alive: bool;

    pub static fn downgrade(exec: *Execution, arc: Arc): WeakRef {
        * = exec.objects.arcs.data[arc.object_id.index].weakInc(*exec.threads);
        return WeakRef {
            object_id: arc.object_id,
            value: arc.value,
            alive: true,
        };
    }

    /// Attempts to upgrade this `WeakRef` back into a strong `Arc`.
    /// Returns null if the strong count has already dropped to zero.
    pub fn upgrade(exec: *Execution): Arc? {
        if (!_.alive) {
            return null;
        }
        let strong = exec.objects.arcs.data[_.object_id.index].strongCount();
        if (strong == 0 || exec.objects.arcs.data[_.object_id.index].dropped) {
            return null;
        }
        * = exec.objects.arcs.data[_.object_id.index].refInc(*exec.threads);
        return Arc {
            object_id: _.object_id,
            value: _.value,
        };
    }

    pub fn cloneWeak(exec: *Execution): WeakRef {
        if (_.alive) {
            * = exec.objects.arcs.data[_.object_id.index].weakInc(*exec.threads);
        }
        return WeakRef {
            object_id: _.object_id,
            value: _.value,
            alive: _.alive,
        };
    }

    pub fn dropWeak(*_, exec: *Execution) {
        if (_.alive) {
            _.alive = false;
            * = exec.objects.arcs.data[_.object_id.index].weakDec(*exec.threads);
        }
    }

    pub fn strongCount(exec: Execution): usize {
        return exec.objects.arcs.data[_.object_id.index].strongCount();
    }

    pub fn weakCount(exec: Execution): usize {
        return exec.objects.arcs.data[_.object_id.index].weak_cnt;
    }
}

/// Atomic swap container for `Arc` object indices (lock-free pointer exchange pattern).
pub struct AtomicArcSlot {
    pub current_index: AtomicUsize;
    pub swap_count: usize;

    pub static fn new(exec: *Execution, initial: Arc): AtomicArcSlot {
        return AtomicArcSlot {
            current_index: AtomicUsize.new(exec, initial.object_id.index),
            swap_count: 0,
        };
    }

    pub fn loadIndex(exec: *Execution): usize {
        return _.current_index.load(exec, Ordering.Acquire);
    }

    pub fn swapArc(*_, exec: *Execution, next: Arc): usize {
        _.swap_count += 1;
        return _.current_index.swap(exec, next.object_id.index, Ordering.AcqRel);
    }

    pub fn compareSwapArc(*_, exec: *Execution, expected_idx: usize, next: Arc): bool {
        let cas = _.current_index.compareExchange(exec, expected_idx, next.object_id.index, Ordering.AcqRel, Ordering.Acquire);
        if (cas.succeeded) {
            _.swap_count += 1;
            return true;
        }
        return false;
    }
}

/// Single event recorded by `RefCountAuditor` for verifying Arc/Weak drop invariants.
pub struct RefAuditEntry {
    pub object_index: usize;
    pub tid: usize;
    pub delta: i32;
    pub is_weak: bool;
    pub resulting_count: usize;
}

/// Tracks all strong and weak reference count transitions during a permutation
/// to verify no use-after-free, underflow, or leaked strong references remain.
pub struct RefCountAuditor {
    pub entries: Vec<RefAuditEntry>;
    pub underflow_count: usize;

    pub static fn new(): RefCountAuditor {
        return RefCountAuditor {
            entries: Vec<RefAuditEntry>.new(),
            underflow_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn clear(*_) {
        _.entries.clear();
        _.underflow_count = 0;
    }

    pub fn recordStrongInc(*_, obj_idx: usize, tid: usize, new_cnt: usize) {
        _.entries.push(RefAuditEntry {
            object_index: obj_idx,
            tid: tid,
            delta: 1,
            is_weak: false,
            resulting_count: new_cnt,
        });
    }

    pub fn recordStrongDec(*_, obj_idx: usize, tid: usize, new_cnt: usize) {
        _.entries.push(RefAuditEntry {
            object_index: obj_idx,
            tid: tid,
            delta: -1,
            is_weak: false,
            resulting_count: new_cnt,
        });
    }

    pub fn recordWeakInc(*_, obj_idx: usize, tid: usize, new_cnt: usize) {
        _.entries.push(RefAuditEntry {
            object_index: obj_idx,
            tid: tid,
            delta: 1,
            is_weak: true,
            resulting_count: new_cnt,
        });
    }

    pub fn recordWeakDec(*_, obj_idx: usize, tid: usize, new_cnt: usize) {
        _.entries.push(RefAuditEntry {
            object_index: obj_idx,
            tid: tid,
            delta: -1,
            is_weak: true,
            resulting_count: new_cnt,
        });
    }

    /// Counts how many `RtArc` objects in `exec` still have non-zero strong counts at teardown.
    pub fn countLeakedArcs(exec: Execution): usize {
        let leaks: usize = 0;
        let i: usize = 0;
        while (i < exec.objects.arcs.len) {
            if (exec.objects.arcs.data[i].strongCount() > 0) {
                leaks += 1;
            }
            i += 1;
        }
        return leaks;
    }

    pub fn len(): usize {
        return _.entries.len;
    }
}
