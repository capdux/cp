// packages/loom/src/cell_future_model.cp — UnsafeCell, Cell, AtomicWaker, Track, Lazy, and ModelBuilder
// Ported 1:1 from crates.io/loom@0.7.3 (src/cell/*, src/future/*, src/alloc.rs, src/lazy_static.rs, src/model.rs, src/hint.rs)

import { Location } from "./rt_vv.cp";
import { DataRaceReport } from "./rt_cell_alloc.cp";
import { Execution, ObjectId } from "./rt_execution.cp";
import { Ordering } from "./rt_atomic.cp";
import { AtomicUsize } from "./sync_atomic.cp";

/// Default maximum threads per loom model (matches `loom/src/model.rs`).
pub const DEFAULT_MAX_THREADS: usize = 5;

/// Default maximum branches per loom model (matches `loom/src/model.rs`).
pub const DEFAULT_MAX_BRANCHES: usize = 1000;

/// Mock `UnsafeCell` with runtime C11 data-race detection via `RtCell`.
pub struct UnsafeCell {
    pub object_id: ObjectId;
    pub value: i64;

    pub static fn new(exec: *Execution, value: i64): UnsafeCell {
        return UnsafeCell {
            object_id: exec.objects.createCell(*exec.threads),
            value: value,
        };
    }

    /// Reads the cell's value under race checking. Sets `race_out` if a data race is detected.
    pub fn withRead(exec: *Execution, race_out: *DataRaceReport): i64 {
        let rep = exec.objects.cells.data[_.object_id.index].startRead(*exec.threads, Location.unknown());
        race_out.* = rep;
        let v = _.value;
        exec.objects.cells.data[_.object_id.index].endRead();
        if (rep.detected) {
            exec.race_detected = true;
        }
        return v;
    }

    /// Writes a new value to the cell under race checking. Returns any detected `DataRaceReport`.
    pub fn withMut(*_, exec: *Execution, new_val: i64): DataRaceReport {
        let rep = exec.objects.cells.data[_.object_id.index].startWrite(*exec.threads, Location.unknown());
        if (rep.detected) {
            exec.race_detected = true;
        }
        _.value = new_val;
        exec.objects.cells.data[_.object_id.index].endWrite();
        return rep;
    }
}

/// Mock `Cell` built on top of `UnsafeCell`.
pub struct Cell {
    pub inner: UnsafeCell;

    pub static fn new(exec: *Execution, value: i64): Cell {
        return Cell { inner: UnsafeCell.new(exec, value) };
    }

    pub fn get(exec: *Execution): i64 {
        let rep = DataRaceReport.none();
        return _.inner.withRead(exec, *rep);
    }

    pub fn set(*_, exec: *Execution, value: i64) {
        * = _.inner.withMut(exec, value);
    }
}

/// Mock `AtomicWaker` (ported from `loom/src/future/atomic_waker.rs`).
pub struct AtomicWaker {
    pub state: AtomicUsize;
    pub notify_id: ObjectId;
    pub registered_waker_id: usize;

    pub static fn new(exec: *Execution): AtomicWaker {
        return AtomicWaker {
            state: AtomicUsize.new(exec, 0),
            notify_id: exec.objects.createNotify(false),
            registered_waker_id: 0,
        };
    }

    pub fn register(*_, exec: *Execution, waker_id: usize) {
        _.registered_waker_id = waker_id;
        _.state.store(exec, 1, Ordering.Release);
    }

    pub fn wake(*_, exec: *Execution): bool {
        let prev = _.state.swap(exec, 2, Ordering.AcqRel);
        exec.objects.notifies.data[_.notify_id.index].notify(*exec.threads);
        return prev == 1;
    }

    pub fn isWoken(exec: *Execution): bool {
        return _.state.load(exec, Ordering.Acquire) == 2;
    }
}

/// Leak-tracked wrapper matching `loom::alloc::Track<T>`.
pub struct Track {
    pub ptr_id: usize;
    pub value: i64;
    pub active: bool;

    pub static fn new(exec: *Execution, ptr_id: usize, value: i64): Track {
        exec.allocs.trackAlloc(ptr_id, 8, Location.unknown());
        return Track {
            ptr_id: ptr_id,
            value: value,
            active: true,
        };
    }

    pub fn dropTracked(*_, exec: *Execution): bool {
        if (!_.active) {
            return exec.allocs.trackDealloc(_.ptr_id, Location.unknown());
        }
        _.active = false;
        return exec.allocs.trackDealloc(_.ptr_id, Location.unknown());
    }
}

/// Resettable lazy static handle matching `loom::lazy_static::Lazy`.
pub struct LazyStatic {
    pub key_id: usize;
    pub default_val: i64;

    pub static fn new(key_id: usize, default_val: i64): LazyStatic {
        return LazyStatic {
            key_id: key_id,
            default_val: default_val,
        };
    }

    pub fn get(exec: *Execution): i64 {
        return exec.lazy_statics.getOrInit(_.key_id, _.default_val);
    }
}

/// Hint matching `loom::hint::spin_loop`.
pub fn hintSpinLoop(exec: *Execution) {
    exec.threads.yieldActive();
    * = exec.schedule();
}

/// Configuration builder for running loom concurrency permutation models.
/// Ported 1:1 from `loom/src/model.rs::Builder`.
pub struct ModelBuilder {
    pub max_threads: usize;
    pub max_branches: usize;
    pub max_permutations: usize?;
    pub preemption_bound: usize?;
    pub check_leaks: bool;
    pub log: bool;
    pub checkpoint_interval: usize;

    pub static fn new(): ModelBuilder {
        return ModelBuilder {
            max_threads: DEFAULT_MAX_THREADS,
            max_branches: DEFAULT_MAX_BRANCHES,
            max_permutations: null,
            preemption_bound: null,
            check_leaks: true,
            log: false,
            checkpoint_interval: 100,
        };
    }

    pub fn createExecution(): Execution {
        let exec = Execution.new(_.max_threads, _.max_branches, _.preemption_bound);
        exec.check_leaks = _.check_leaks;
        return exec;
    }
}

/// Summary report emitted after exploring all permutations of a loom model.
pub struct ModelReport {
    pub permutations_explored: usize;
    pub races_detected: usize;
    pub deadlocks_detected: usize;
    pub leaks_detected: usize;

    pub static fn empty(): ModelReport {
        return ModelReport {
            permutations_explored: 0,
            races_detected: 0,
            deadlocks_detected: 0,
            leaks_detected: 0,
        };
    }

    pub fn recordExecution(*_, exec: Execution) {
        _.permutations_explored += 1;
        if (exec.race_detected) { _.races_detected += 1; }
        if (exec.deadlock_detected) { _.deadlocks_detected += 1; }
        if (exec.leak_detected) { _.leaks_detected += 1; }
    }

    pub fn isClean(): bool {
        return _.races_detected == 0 && _.deadlocks_detected == 0 && _.leaks_detected == 0;
    }
}
