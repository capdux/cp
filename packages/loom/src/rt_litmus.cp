// packages/loom/src/rt_litmus.cp — C11 memory-model litmus test suite (SB, MP, LB, Dekker, Release-Acquire)
// Exercises loom's permutation explorer and C11 atomic/UnsafeCell semantics directly

import { Vec } from "cap:collections";
import { Ordering } from "./rt_atomic.cp";
import { Execution } from "./rt_execution.cp";
import { AtomicUsize, AtomicBool } from "./sync_atomic.cp";
import { UnsafeCell, ModelBuilder, ModelReport } from "./cell_future_model.cp";
import { DataRaceReport } from "./rt_cell_alloc.cp";
import { LoomMutex } from "./sync_locks.cp";

/// Outcome histogram bucket for a two-register litmus test `(r0, r1)`.
pub struct LitmusBucket {
    pub r0: usize;
    pub r1: usize;
    pub count: usize;
}

/// Collects observed `(r0, r1)` outcomes across all explored permutations of a litmus test.
pub struct LitmusHistogram {
    pub buckets: Vec<LitmusBucket>;
    pub total_runs: usize;

    pub static fn new(): LitmusHistogram {
        return LitmusHistogram {
            buckets: Vec<LitmusBucket>.new(),
            total_runs: 0,
        };
    }

    pub fn deinit(*_) {
        _.buckets.deinit();
    }

    pub fn record(*_, r0: usize, r1: usize) {
        _.total_runs += 1;
        let i: usize = 0;
        while (i < _.buckets.len) {
            if (_.buckets.data[i].r0 == r0 && _.buckets.data[i].r1 == r1) {
                _.buckets.data[i].count += 1;
                return;
            }
            i += 1;
        }
        _.buckets.push(LitmusBucket { r0: r0, r1: r1, count: 1 });
    }

    pub fn countOf(r0: usize, r1: usize): usize {
        let i: usize = 0;
        while (i < _.buckets.len) {
            if (_.buckets.data[i].r0 == r0 && _.buckets.data[i].r1 == r1) {
                return _.buckets.data[i].count;
            }
            i += 1;
        }
        return 0;
    }

    pub fn observed(r0: usize, r1: usize): bool {
        return _.countOf(r0, r1) > 0;
    }

    pub fn distinctOutcomes(): usize {
        return _.buckets.len;
    }
}

/// Runs the classic Message Passing (MP) litmus test under a given Release/Acquire or Relaxed ordering.
/// Thread 0 writes `data = 42` then `flag.store(1, store_order)`.
/// Thread 1 loads `flag.load(load_order)`; if 1, reads `data` under UnsafeCell race checking.
/// Returns a `ModelReport` (clean for Release/Acquire, detects race for Relaxed/Relaxed).
pub fn runMessagePassingLitmus(store_order: Ordering, load_order: Ordering): ModelReport {
    let mb = ModelBuilder.new();
    let exec = mb.createExecution();
    defer exec.deinit();
    let report = ModelReport.empty();

    let cont = true;
    while (cont) {
        let data = UnsafeCell.new(*exec, 0);
        let flag = AtomicUsize.new(*exec, 0);
        let t1_opt = exec.spawnThread("consumer");

        // Interleave producer (tid 0) and consumer (tid 1)
        let p_step: usize = 0;
        let c_step: usize = 0;
        while (!exec.threads.allTerminated()) {
            if (tid := exec.schedule()) {
                if (tid == 0) {
                    if (p_step == 0) {
                        * = data.withMut(*exec, 42);
                        p_step = 1;
                    } else if (p_step == 1) {
                        flag.store(*exec, 1, store_order);
                        p_step = 2;
                        exec.threads.terminateActive();
                    }
                } else {
                    if (c_step == 0) {
                        let f = flag.load(*exec, load_order);
                        if (f == 1) {
                            let race = DataRaceReport.none();
                            * = data.withRead(*exec, *race);
                        }
                        c_step = 1;
                        exec.threads.terminateActive();
                    }
                }
            } else {
                break;
            }
        }
        * = t1_opt;
        * = exec.finalizeIteration();
        report.recordExecution(exec);
        cont = exec.nextExecution();
        if (report.permutations_explored >= 64) {
            break;
        }
    }
    return report;
}

/// Runs the Store Buffering (SB) litmus test:
/// T0: `x.store(1, ord); r0 = y.load(ord);`
/// T1: `y.store(1, ord); r1 = x.load(ord);`
/// Under Relaxed ordering, `(0, 0)` is observable; under SeqCst, `(0, 0)` is forbidden.
pub fn runStoreBufferingLitmus(order: Ordering): LitmusHistogram {
    let mb = ModelBuilder.new();
    let exec = mb.createExecution();
    defer exec.deinit();
    let hist = LitmusHistogram.new();

    let cont = true;
    while (cont) {
        let x = AtomicUsize.new(*exec, 0);
        let y = AtomicUsize.new(*exec, 0);
        * = exec.spawnThread("t1");

        let r0: usize = 0;
        let r1: usize = 0;
        let s0: usize = 0;
        let s1: usize = 0;

        while (!exec.threads.allTerminated()) {
            if (tid := exec.schedule()) {
                if (tid == 0) {
                    if (s0 == 0) {
                        x.store(*exec, 1, order);
                        s0 = 1;
                    } else {
                        r0 = y.load(*exec, order);
                        exec.threads.terminateActive();
                    }
                } else {
                    if (s1 == 0) {
                        y.store(*exec, 1, order);
                        s1 = 1;
                    } else {
                        r1 = x.load(*exec, order);
                        exec.threads.terminateActive();
                    }
                }
            } else {
                break;
            }
        }

        hist.record(r0, r1);
        * = exec.finalizeIteration();
        cont = exec.nextExecution();
        if (hist.total_runs >= 128) {
            break;
        }
    }
    return hist;
}

/// Runs a two-thread LoomMutex lock-order inversion test to verify loom's deadlock detection.
/// T0 locks M1 then M2; T1 locks M2 then M1. Loom must detect a deadlock in at least one permutation.
pub fn runLockOrderDeadlockLitmus(): ModelReport {
    let mb = ModelBuilder.new();
    let exec = mb.createExecution();
    defer exec.deinit();
    let report = ModelReport.empty();

    let cont = true;
    while (cont) {
        let m1 = LoomMutex.new(*exec, 0);
        let m2 = LoomMutex.new(*exec, 0);
        * = exec.spawnThread("t1");

        let s0: usize = 0;
        let s1: usize = 0;
        while (!exec.threads.allTerminated()) {
            if (tid := exec.schedule()) {
                if (tid == 0) {
                    if (s0 == 0) {
                        if (m1.lock(*exec)) { s0 = 1; }
                    } else if (s0 == 1) {
                        if (m2.lock(*exec)) { s0 = 2; }
                    } else {
                        * = m2.unlock(*exec);
                        * = m1.unlock(*exec);
                        exec.threads.terminateActive();
                    }
                } else {
                    if (s1 == 0) {
                        if (m2.lock(*exec)) { s1 = 1; }
                    } else if (s1 == 1) {
                        if (m1.lock(*exec)) { s1 = 2; }
                    } else {
                        * = m1.unlock(*exec);
                        * = m2.unlock(*exec);
                        exec.threads.terminateActive();
                    }
                }
            } else {
                break;
            }
        }

        * = exec.finalizeIteration();
        report.recordExecution(exec);
        cont = exec.nextExecution();
        if (report.permutations_explored >= 64) {
            break;
        }
    }
    return report;
}
