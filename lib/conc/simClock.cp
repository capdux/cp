// Origin: Absorbed from _ref/blood/docs/guide/concurrency.md & std/tasks (MIT, anomalyco/blood)
// ============================================================================
// lib/conc/simClock.cp — Deterministic Virtual-Clock & Fiber-Like Scheduler
// 100% Pure Safe CP Strict-RAII (zero OS sleep, zero nondeterminism, zero manual alloc/free)
// ============================================================================

import std from "std";
import { ManagedVec } from "cap:col";
import { ConcError } from "./scope.cp";

pub const NS_PER_US: u64 = 1_000;
pub const NS_PER_MS: u64 = 1_000_000;
pub const NS_PER_SEC: u64 = 1_000_000_000;

/// Kind of scheduled virtual event in `DeterministicScheduler`.
pub enum SimEventKind: u8 {
    Wake = 0,
    Timeout = 1,
    Cancel = 2,
    Custom = 3,
}

/// Deterministic scheduled timer entry ordered strictly by `(fire_at_ns, id)`.
pub struct SimTimer {
    pub id: u64 = 0,
    pub task_id: u64 = 0,
    pub fire_at_ns: u64 = 0,
    pub kind: SimEventKind = SimEventKind.Wake,
    pub cancelled: bool = false,
    pub payload: i64 = 0,

    /// Strict total-order comparator: earlier `fire_at_ns` first, ties broken by registration `id`.
    pub fn precedes(other: SimTimer): bool {
        if (_.fire_at_ns != other.fire_at_ns) {
            return _.fire_at_ns < other.fire_at_ns;
        }
        return _.id < other.id;
    }
}

/// Virtual task state tracked by `DeterministicScheduler`.
pub struct SimTask {
    pub id: u64 = 0,
    pub parent_id: u64 = 0,
    pub cancelled: bool = false,
    pub finished: bool = false,
    pub exit_code: i64 = 0,
}

/// Pure virtual nanosecond clock (Blood `SimClock` equivalent).
/// Never queries OS clocks and never sleeps; time moves strictly on `advanceBy`/`advanceTo`.
pub struct DeterministicClock {
    pub now_ns: u64 = 0,

    pub static fn init(): DeterministicClock {
        return DeterministicClock{ now_ns: 0 };
    }

    pub static fn initAt(start_ns: u64): DeterministicClock {
        return DeterministicClock{ now_ns: start_ns };
    }

    pub fn nowNs(): u64 {
        return _.now_ns;
    }

    pub fn nowMs(): u64 {
        return _.now_ns / NS_PER_MS;
    }

    /// Advances virtual time by `delta_ns` (saturating on `u64` overflow) and returns new `now_ns`.
    pub fn advanceBy(*_, delta_ns: u64): u64 {
        _.now_ns +|= delta_ns;
        return _.now_ns;
    }

    /// Monotonically advances virtual time to `target_ns` if `target_ns > now_ns`.
    /// Returns `true` if the clock moved forward, `false` otherwise.
    pub fn advanceTo(*_, target_ns: u64): bool {
        if (target_ns > _.now_ns) {
            _.now_ns = target_ns;
            return true;
        }
        return false;
    }

    pub fn reset(*_) {
        _.now_ns = 0;
    }
}

/// Winner classification for `DeterministicScheduler.simulateRace`.
pub enum RaceWinner: u8 {
    ArmA = 0,
    ArmB = 1,
    TimedOut = 2,
}

/// Deterministic verdict of a virtual-time `race` + `with_timeout` simulation.
pub struct RaceSimVerdict {
    pub winner: RaceWinner = RaceWinner.ArmA,
    pub winner_index: usize = 0,
    pub completed_at_ns: u64 = 0,
    pub timed_out: bool = false,
    pub cancelled_count: usize = 0,
}

/// Deterministic virtual-time event & task scheduler (Blood `Tasks.Deterministic` + `SimClock`).
/// Maintains a binary min-heap of timers ordered strictly by `(fire_at_ns, id)`:
/// ZERO OS `sleep`, ZERO nondeterminism, instant simulation of arbitrary durations.
pub struct DeterministicScheduler {
    pub clock: DeterministicClock = DeterministicClock.init(),
    timers: ManagedVec<SimTimer>,
    tasks: ManagedVec<SimTask>,
    next_timer_id: u64 = 1,
    next_task_id: u64 = 1,
    pub fired_count: u64 = 0,
    pub cancelled_count: u64 = 0,

    pub static fn init(): DeterministicScheduler {
        return DeterministicScheduler.initWithAlloc(std.heap.page_allocator);
    }

    pub static fn initWithAlloc(alloc: std.mem.Allocator): DeterministicScheduler {
        return DeterministicScheduler{
            clock: DeterministicClock.init(),
            timers: ManagedVec<SimTimer>.init(alloc),
            tasks: ManagedVec<SimTask>.init(alloc),
            next_timer_id: 1,
            next_task_id: 1,
            fired_count: 0,
            cancelled_count: 0,
        };
    }

    pub fn nowNs(): u64 {
        return _.clock.now_ns;
    }

    /// Registers a new virtual task and returns its unique monotonic `task_id`.
    pub fn spawnVirtualTask(*_, parent_id: u64): ConcError!u64 {
        const tid = _.next_task_id;
        _.next_task_id += 1;
        _.tasks.push(SimTask{
            id: tid,
            parent_id: parent_id,
            cancelled: false,
            finished: false,
            exit_code: 0,
        }) catch return ConcError.OutOfMemory;
        return tid;
    }

    /// Marks `task_id` as cancelled and cancels all pending timers owned by that task.
    pub fn cancelTask(*_, task_id: u64): bool {
        let found = false;
        let i: usize = 0;
        while (i < _.tasks.len) : (i += 1) {
            if (_.tasks.buf[i].id == task_id) {
                _.tasks.buf[i].cancelled = true;
                found = true;
                break;
            }
        }
        let j: usize = 0;
        while (j < _.timers.len) : (j += 1) {
            if (_.timers.buf[j].task_id == task_id && !_.timers.buf[j].cancelled) {
                _.timers.buf[j].cancelled = true;
                _.cancelled_count += 1;
            }
        }
        return found;
    }

    /// Marks `task_id` as finished with `exit_code`.
    pub fn finishTask(*_, task_id: u64, exit_code: i64): bool {
        let i: usize = 0;
        while (i < _.tasks.len) : (i += 1) {
            if (_.tasks.buf[i].id == task_id) {
                _.tasks.buf[i].finished = true;
                _.tasks.buf[i].exit_code = exit_code;
                return true;
            }
        }
        return false;
    }

    pub fn isTaskCancelled(task_id: u64): bool {
        let i: usize = 0;
        while (i < _.tasks.len) : (i += 1) {
            if (_.tasks.buf[i].id == task_id) {
                return _.tasks.buf[i].cancelled;
            }
        }
        return false;
    }

    pub fn isTaskFinished(task_id: u64): bool {
        let i: usize = 0;
        while (i < _.tasks.len) : (i += 1) {
            if (_.tasks.buf[i].id == task_id) {
                return _.tasks.buf[i].finished;
            }
        }
        return false;
    }

    fn siftUp(*_, start_idx: usize) {
        let idx = start_idx;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.timers.buf[idx].precedes(_.timers.buf[parent])) {
                const tmp = _.timers.buf[parent];
                _.timers.buf[parent] = _.timers.buf[idx];
                _.timers.buf[idx] = tmp;
                idx = parent;
            } else {
                break;
            }
        }
    }

    fn siftDown(*_, start_idx: usize) {
        let idx = start_idx;
        const n = _.timers.len;
        while (true) {
            const left = idx * 2 + 1;
            if (left >= n) break;
            const right = left + 1;
            let smallest = left;
            if (right < n && _.timers.buf[right].precedes(_.timers.buf[left])) {
                smallest = right;
            }
            if (_.timers.buf[smallest].precedes(_.timers.buf[idx])) {
                const tmp = _.timers.buf[idx];
                _.timers.buf[idx] = _.timers.buf[smallest];
                _.timers.buf[smallest] = tmp;
                idx = smallest;
            } else {
                break;
            }
        }
    }

    fn popMinRaw(*_): SimTimer? {
        if (_.timers.len == 0) return null;
        const top = _.timers.buf[0];
        const last_idx = _.timers.len - 1;
        if (last_idx > 0) {
            _.timers.buf[0] = _.timers.buf[last_idx];
        }
        _.timers.len = last_idx;
        _.timers.items = _.timers.buf[0.._.timers.len];
        if (_.timers.len > 1) {
            _.siftDown(0);
        }
        return top;
    }

    /// Schedules an event `delay_ns` from the current virtual clock timestamp.
    /// Returns the unique monotonic `timer_id`.
    pub fn scheduleAfter(
        *_,
        task_id: u64,
        delay_ns: u64,
        kind: SimEventKind,
        payload: i64,
    ): ConcError!u64 {
        const fire_at = _.clock.now_ns +| delay_ns;
        return _.scheduleAt(task_id, fire_at, kind, payload);
    }

    /// Schedules an event at an absolute virtual timestamp `fire_at_ns`.
    pub fn scheduleAt(
        *_,
        task_id: u64,
        fire_at_ns: u64,
        kind: SimEventKind,
        payload: i64,
    ): ConcError!u64 {
        const tid = _.next_timer_id;
        _.next_timer_id += 1;
        _.timers.push(SimTimer{
            id: tid,
            task_id: task_id,
            fire_at_ns: fire_at_ns,
            kind: kind,
            cancelled: false,
            payload: payload,
        }) catch return ConcError.OutOfMemory;
        _.siftUp(_.timers.len - 1);
        return tid;
    }

    /// Cancels a pending timer by `timer_id`. Returns `true` if it was active and cancelled.
    pub fn cancelTimer(*_, timer_id: u64): bool {
        let i: usize = 0;
        while (i < _.timers.len) : (i += 1) {
            if (_.timers.buf[i].id == timer_id) {
                if (_.timers.buf[i].cancelled) return false;
                _.timers.buf[i].cancelled = true;
                _.cancelled_count += 1;
                return true;
            }
        }
        return false;
    }

    /// Counts currently active (non-cancelled) timers in the queue.
    pub fn pendingCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.timers.len) : (i += 1) {
            if (!_.timers.buf[i].cancelled) count += 1;
        }
        return count;
    }

    /// Advances the virtual clock directly to the next non-cancelled event and returns it.
    /// Returns `null` when no active events remain.
    pub fn stepNext(*_): SimTimer? {
        while (true) {
            const next_opt = _.popMinRaw();
            if (ev := next_opt) {
                if (ev.cancelled) continue;
                * = _.clock.advanceTo(ev.fire_at_ns);
                _.fired_count += 1;
                return ev;
            } else {
                return null;
            }
        }
    }

    /// Runs all non-cancelled timers scheduled at or before `limit_ns` in deterministic
    /// `(fire_at_ns, id)` total order, advancing the virtual clock to `limit_ns`.
    pub fn runUntil(*_, limit_ns: u64): ConcError!ManagedVec<SimTimer> {
        let fired = ManagedVec<SimTimer>.init(_.timers.alloc);
        while (_.timers.len > 0) {
            // Discard cancelled heap tops first.
            if (_.timers.buf[0].cancelled) {
                * = _.popMinRaw();
                continue;
            }
            if (_.timers.buf[0].fire_at_ns > limit_ns) {
                break;
            }
            const next_opt = _.popMinRaw();
            if (ev := next_opt) {
                * = _.clock.advanceTo(ev.fire_at_ns);
                _.fired_count += 1;
                fired.push(ev) catch return ConcError.OutOfMemory;
            }
        }
        * = _.clock.advanceTo(limit_ns);
        return fired;
    }

    /// Instant, zero-sleep deterministic simulation of `race(arm_a, arm_b)` under `with_timeout(timeout_ns)`.
    /// Ties at identical timestamps are broken strictly by registration order: ArmA < ArmB < Timeout.
    /// Zero `timeout_ns` times out immediately without advancing virtual time (matching Blood).
    pub fn simulateRace(
        *_,
        delay_a_ns: u64,
        delay_b_ns: u64,
        timeout_ns: u64,
    ): ConcError!RaceSimVerdict {
        if (timeout_ns == 0) {
            return RaceSimVerdict{
                winner: RaceWinner.TimedOut,
                winner_index: 2,
                completed_at_ns: _.clock.now_ns,
                timed_out: true,
                cancelled_count: 2,
            };
        }

        const task_a = _.spawnVirtualTask(0)?;
        const task_b = _.spawnVirtualTask(0)?;
        const task_to = _.spawnVirtualTask(0)?;

        const id_a = _.scheduleAfter(task_a, delay_a_ns, SimEventKind.Wake, 0)?;
        const id_b = _.scheduleAfter(task_b, delay_b_ns, SimEventKind.Wake, 1)?;
        const id_to = _.scheduleAfter(task_to, timeout_ns, SimEventKind.Timeout, 2)?;

        while (true) {
            const ev_opt = _.stepNext();
            if (ev := ev_opt) {
                if (ev.id == id_a) {
                    let cancelled: usize = 0;
                    if (_.cancelTimer(id_b)) cancelled += 1;
                    if (_.cancelTimer(id_to)) cancelled += 1;
                    * = _.finishTask(task_a, 0);
                    * = _.cancelTask(task_b);
                    * = _.cancelTask(task_to);
                    return RaceSimVerdict{
                        winner: RaceWinner.ArmA,
                        winner_index: 0,
                        completed_at_ns: ev.fire_at_ns,
                        timed_out: false,
                        cancelled_count: cancelled,
                    };
                }
                if (ev.id == id_b) {
                    let cancelled: usize = 0;
                    if (_.cancelTimer(id_a)) cancelled += 1;
                    if (_.cancelTimer(id_to)) cancelled += 1;
                    * = _.finishTask(task_b, 0);
                    * = _.cancelTask(task_a);
                    * = _.cancelTask(task_to);
                    return RaceSimVerdict{
                        winner: RaceWinner.ArmB,
                        winner_index: 1,
                        completed_at_ns: ev.fire_at_ns,
                        timed_out: false,
                        cancelled_count: cancelled,
                    };
                }
                if (ev.id == id_to) {
                    let cancelled: usize = 0;
                    if (_.cancelTimer(id_a)) cancelled += 1;
                    if (_.cancelTimer(id_b)) cancelled += 1;
                    * = _.finishTask(task_to, 0);
                    * = _.cancelTask(task_a);
                    * = _.cancelTask(task_b);
                    return RaceSimVerdict{
                        winner: RaceWinner.TimedOut,
                        winner_index: 2,
                        completed_at_ns: ev.fire_at_ns,
                        timed_out: true,
                        cancelled_count: cancelled,
                    };
                }
            } else {
                break;
            }
        }

        return RaceSimVerdict{
            winner: RaceWinner.TimedOut,
            winner_index: 2,
            completed_at_ns: _.clock.now_ns,
            timed_out: true,
            cancelled_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.timers.~init();
        _.tasks.~init();
    }
}
