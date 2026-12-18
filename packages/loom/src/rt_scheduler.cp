// packages/loom/src/rt_scheduler.cp — Cooperative task scheduler, audit log, and deadlock cycle analyzer
// Ported from crates.io/loom@0.7.3 (src/rt/scheduler.rs)

import { CpVec } from "cap:col";
import { MAX_THREADS } from "./rt_vv.cp";
import { Execution } from "./rt_execution.cp";
import { RtThreadState } from "./rt_thread.cp";

/// Result of advancing a simulated task by one atomic scheduling quantum.
pub enum TaskQuantumResult {
    Continue,
    Yielded,
    Blocked,
    Completed,
}

/// Entry in the scheduler's deterministic execution audit log.
pub struct ScheduleLogEntry {
    pub step: usize;
    pub tid: usize;
    pub prev_tid: usize;
    pub preempted: bool;
    pub result: TaskQuantumResult;
}

/// Descriptor for a simulated cooperative task driven by `CooperativeScheduler`.
pub struct SimulatedTask {
    pub tid: usize;
    pub name: string;
    pub pc: usize;
    pub total_steps: usize;
    pub completed: bool;
    pub wait_on_tid: usize?;

    pub static fn new(tid: usize, name: string, total_steps: usize): SimulatedTask {
        return SimulatedTask {
            tid: tid,
            name: name,
            pc: 0,
            total_steps: total_steps,
            completed: false,
            wait_on_tid: null,
        };
    }

    pub fn remainingSteps(): usize {
        if (_.pc >= _.total_steps) {
            return 0;
        }
        return _.total_steps - _.pc;
    }

    pub fn isDone(): bool {
        return _.completed || _.pc >= _.total_steps;
    }
}

/// Deterministic cooperative scheduler managing simulated threads, preemption counts,
/// and wait-for-graph deadlock cycle detection.
pub struct CooperativeScheduler {
    pub tasks: CpVec<SimulatedTask>;
    pub audit_log: CpVec<ScheduleLogEntry>;
    pub last_tid: usize;
    pub preemption_count: usize;
    pub max_steps_per_run: usize;
    pub step_limit_hit: bool;

    pub static fn new(max_steps_per_run: usize): CooperativeScheduler {
        return CooperativeScheduler {
            tasks: CpVec<SimulatedTask>.new(),
            audit_log: CpVec<ScheduleLogEntry>.new(),
            last_tid: 0,
            preemption_count: 0,
            max_steps_per_run: max_steps_per_run,
            step_limit_hit: false,
        };
    }

    pub fn deinit(*_) {
        _.tasks.deinit();
        _.audit_log.deinit();
    }

    pub fn reset(*_) {
        _.tasks.clear();
        _.audit_log.clear();
        _.last_tid = 0;
        _.preemption_count = 0;
        _.step_limit_hit = false;
    }

    pub fn registerTask(*_, tid: usize, name: string, total_steps: usize) {
        _.tasks.push(SimulatedTask.new(tid, name, total_steps));
    }

    pub fn findTaskIndex(tid: usize): usize? {
        let i: usize = 0;
        while (i < _.tasks.len) {
            if (_.tasks.data[i].tid == tid) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Executes a single scheduling step on `exec`, updating preemption statistics and audit log.
    pub fn stepOnce(*_, exec: *Execution): usize? {
        if (_.audit_log.len >= _.max_steps_per_run) {
            _.step_limit_hit = true;
            return null;
        }
        if (chosen := exec.schedule()) {
            let was_preempted = (chosen != _.last_tid) && (_.audit_log.len > 0);
            if (was_preempted) {
                _.preemption_count += 1;
            }
            let res = TaskQuantumResult.Continue;
            if (tidx := _.findTaskIndex(chosen)) {
                _.tasks.data[tidx].pc += 1;
                if (_.tasks.data[tidx].pc >= _.tasks.data[tidx].total_steps) {
                    _.tasks.data[tidx].completed = true;
                    exec.threads.terminateActive();
                    res = TaskQuantumResult.Completed;
                }
            }
            _.audit_log.push(ScheduleLogEntry {
                step: _.audit_log.len,
                tid: chosen,
                prev_tid: _.last_tid,
                preempted: was_preempted,
                result: res,
            });
            _.last_tid = chosen;
            return chosen;
        }
        return null;
    }

    /// Runs all registered tasks until completion, deadlock, or step limit.
    pub fn runToCompletion(*_, exec: *Execution): usize {
        let steps: usize = 0;
        while (!exec.threads.allTerminated()) {
            if (tid := _.stepOnce(exec)) {
                * = tid;
                steps += 1;
            } else {
                break;
            }
        }
        return steps;
    }

    /// Detects whether a wait-for cycle exists among currently blocked tasks.
    pub fn hasWaitCycle(): bool {
        let i: usize = 0;
        while (i < _.tasks.len) {
            let start_tid = _.tasks.data[i].tid;
            let cur_wait = _.tasks.data[i].wait_on_tid;
            let hops: usize = 0;
            while (hops < MAX_THREADS) {
                if (next_tid := cur_wait) {
                    if (next_tid == start_tid) {
                        return true;
                    }
                    if (nidx := _.findTaskIndex(next_tid)) {
                        cur_wait = _.tasks.data[nidx].wait_on_tid;
                    } else {
                        break;
                    }
                } else {
                    break;
                }
                hops += 1;
            }
            i += 1;
        }
        return false;
    }

    pub fn logLen(): usize {
        return _.audit_log.len;
    }
}
