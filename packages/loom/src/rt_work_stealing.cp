// packages/loom/src/rt_work_stealing.cp — Loom-verified Chase-Lev work-stealing deque and task pool
// Models Tokio's lock-free work-stealing scheduler patterns under C11 memory orderings

import { Vec } from "cap:collections";
import { Ordering } from "./rt_atomic.cp";
import { Execution } from "./rt_execution.cp";
import { AtomicUsize } from "./sync_atomic.cp";

/// Outcome of a thief attempting to steal from a `ChaseLevDeque`.
pub enum StealKind {
    Empty,
    Success,
    Retry,
}

/// Result returned by `ChaseLevDeque::steal`.
pub struct StealOutcome {
    pub kind: StealKind;
    pub value: i64;

    pub static fn empty(): StealOutcome {
        return StealOutcome { kind: StealKind.Empty, value: 0 };
    }

    pub static fn success(val: i64): StealOutcome {
        return StealOutcome { kind: StealKind.Success, value: val };
    }

    pub static fn retry(): StealOutcome {
        return StealOutcome { kind: StealKind.Retry, value: 0 };
    }
}

/// Classic Chase-Lev lock-free work-stealing deque verified under loom's C11 memory model.
/// Owner pushes and pops at `bottom`; thieves steal from `top` via SeqCst CAS.
pub struct ChaseLevDeque {
    pub buffer: Vec<i64>;
    pub capacity: usize;
    pub top: AtomicUsize;
    pub bottom: AtomicUsize;
    pub push_ops: usize;
    pub pop_ops: usize;
    pub steal_ops: usize;

    pub static fn new(exec: *Execution, capacity: usize): ChaseLevDeque {
        let cap = capacity;
        if (cap < 4) { cap = 4; }
        let buf = Vec<i64>.new();
        let i: usize = 0;
        while (i < cap) {
            buf.push(0);
            i += 1;
        }
        return ChaseLevDeque {
            buffer: buf,
            capacity: cap,
            top: AtomicUsize.new(exec, 0),
            bottom: AtomicUsize.new(exec, 0),
            push_ops: 0,
            pop_ops: 0,
            steal_ops: 0,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit();
    }

    /// Owner pushes a task ID onto the bottom of the deque.
    pub fn push(*_, exec: *Execution, task: i64): bool {
        let b = _.bottom.load(exec, Ordering.Relaxed);
        let t = _.top.load(exec, Ordering.Acquire);
        if (b >= t && (b - t) >= _.capacity) {
            return false;
        }
        _.buffer.data[b % _.capacity] = task;
        _.bottom.store(exec, b + 1, Ordering.Release);
        _.push_ops += 1;
        return true;
    }

    /// Owner pops a task ID from the bottom of the deque (LIFO).
    pub fn pop(*_, exec: *Execution): i64? {
        let b = _.bottom.load(exec, Ordering.Relaxed);
        if (b == 0) {
            return null;
        }
        let new_b = b - 1;
        _.bottom.store(exec, new_b, Ordering.Relaxed);
        exec.fence(Ordering.SeqCst);
        let t = _.top.load(exec, Ordering.Relaxed);

        if (t <= new_b) {
            let val = _.buffer.data[new_b % _.capacity];
            if (t == new_b) {
                let cas = _.top.compareExchange(exec, t, t + 1, Ordering.SeqCst, Ordering.Relaxed);
                _.bottom.store(exec, new_b + 1, Ordering.Relaxed);
                if (!cas.succeeded) {
                    return null;
                }
            }
            _.pop_ops += 1;
            return val;
        }

        // Deque was empty; restore bottom
        _.bottom.store(exec, new_b + 1, Ordering.Relaxed);
        return null;
    }

    /// Thief steals a task ID from the top of the deque (FIFO).
    pub fn steal(*_, exec: *Execution): StealOutcome {
        let t = _.top.load(exec, Ordering.Acquire);
        exec.fence(Ordering.SeqCst);
        let b = _.bottom.load(exec, Ordering.Acquire);
        if (t >= b) {
            return StealOutcome.empty();
        }
        let val = _.buffer.data[t % _.capacity];
        let cas = _.top.compareExchange(exec, t, t + 1, Ordering.SeqCst, Ordering.Relaxed);
        if (!cas.succeeded) {
            return StealOutcome.retry();
        }
        _.steal_ops += 1;
        return StealOutcome.success(val);
    }

    pub fn len(exec: *Execution): usize {
        let b = _.bottom.load(exec, Ordering.Acquire);
        let t = _.top.load(exec, Ordering.Acquire);
        if (b > t) {
            return b - t;
        }
        return 0;
    }

    pub fn isEmpty(exec: *Execution): bool {
        return _.len(exec) == 0;
    }
}

/// Multi-worker work-stealing pool summary for verifying task conservation
/// (every pushed task is executed exactly once across all workers).
pub struct WorkStealingAudit {
    pub pushed_sum: i64;
    pub executed_sum: i64;
    pub pushed_count: usize;
    pub executed_count: usize;

    pub static fn new(): WorkStealingAudit {
        return WorkStealingAudit {
            pushed_sum: 0,
            executed_sum: 0,
            pushed_count: 0,
            executed_count: 0,
        };
    }

    pub fn recordPush(*_, task_id: i64) {
        _.pushed_sum += task_id;
        _.pushed_count += 1;
    }

    pub fn recordExec(*_, task_id: i64) {
        _.executed_sum += task_id;
        _.executed_count += 1;
    }

    pub fn isConserved(): bool {
        return _.pushed_count == _.executed_count && _.pushed_sum == _.executed_sum;
    }
}
