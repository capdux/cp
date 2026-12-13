// packages/loom/src/rt_futures.cp — Future polling, Waker notifications, and block_on executor
// Ported from crates.io/loom@0.7.3 (src/future/mod.rs, src/future/atomic_waker.rs, src/rt/futures.rs)

import { Vec } from "cap:collections";
import { Location } from "./rt_vv.cp";
import { Execution, ObjectId } from "./rt_execution.cp";
import { Ordering } from "./rt_atomic.cp";
import { AtomicUsize } from "./sync_atomic.cp";

/// Outcome of polling a future under loom's `block_on` executor.
pub enum PollStatus {
    Pending,
    Ready,
}

/// Waker handle that triggers a loom runtime `RtNotify` when woken.
pub struct TaskWaker {
    pub notify_id: ObjectId;
    pub wake_count: usize;

    pub static fn new(exec: *Execution): TaskWaker {
        return TaskWaker {
            notify_id: exec.objects.createNotify(true),
            wake_count: 0,
        };
    }

    pub fn wake(*_, exec: *Execution) {
        _.wake_count += 1;
        exec.objects.notifies.data[_.notify_id.index].notify(*exec.threads);
    }

    pub fn wait(*_, exec: *Execution): bool {
        return exec.objects.notifies.data[_.notify_id.index].wait(*exec.threads, *exec.path, Location.unknown());
    }

    pub fn isNotified(exec: Execution): bool {
        return exec.objects.notifies.data[_.notify_id.index].notified;
    }
}

/// Tracks a future that yields once before becoming `Ready`.
pub struct YieldNowFuture {
    pub yielded: bool;

    pub static fn new(): YieldNowFuture {
        return YieldNowFuture { yielded: false };
    }

    pub fn poll(*_, exec: *Execution, waker: *TaskWaker): PollStatus {
        if (!_.yielded) {
            _.yielded = true;
            waker.wake(exec);
            return PollStatus.Pending;
        }
        return PollStatus.Ready;
    }
}

/// Tracks a future waiting on an `AtomicUsize` reaching a target threshold.
pub struct WaitThresholdFuture {
    pub counter: AtomicUsize;
    pub threshold: usize;
    pub polls: usize;

    pub static fn new(counter: AtomicUsize, threshold: usize): WaitThresholdFuture {
        return WaitThresholdFuture {
            counter: counter,
            threshold: threshold,
            polls: 0,
        };
    }

    pub fn poll(*_, exec: *Execution): PollStatus {
        _.polls += 1;
        let v = _.counter.load(exec, Ordering.Acquire);
        if (v >= _.threshold) {
            return PollStatus.Ready;
        }
        return PollStatus.Pending;
    }
}

/// Combinator state for joining two sub-futures under loom's `block_on`.
pub struct JoinTwoState {
    pub left_done: bool;
    pub right_done: bool;
    pub left_value: i64;
    pub right_value: i64;

    pub static fn new(): JoinTwoState {
        return JoinTwoState {
            left_done: false,
            right_done: false,
            left_value: 0,
            right_value: 0,
        };
    }

    pub fn completeLeft(*_, val: i64) {
        _.left_done = true;
        _.left_value = val;
    }

    pub fn completeRight(*_, val: i64) {
        _.right_done = true;
        _.right_value = val;
    }

    pub fn status(): PollStatus {
        if (_.left_done && _.right_done) {
            return PollStatus.Ready;
        }
        return PollStatus.Pending;
    }
}

/// Combinator state for racing two sub-futures (`select`).
pub struct SelectTwoState {
    pub winner: u8; // 0 = none, 1 = left, 2 = right
    pub value: i64;

    pub static fn new(): SelectTwoState {
        return SelectTwoState { winner: 0, value: 0 };
    }

    pub fn tryCompleteLeft(*_, val: i64): bool {
        if (_.winner != 0) {
            return false;
        }
        _.winner = 1;
        _.value = val;
        return true;
    }

    pub fn tryCompleteRight(*_, val: i64): bool {
        if (_.winner != 0) {
            return false;
        }
        _.winner = 2;
        _.value = val;
        return true;
    }

    pub fn status(): PollStatus {
        if (_.winner != 0) {
            return PollStatus.Ready;
        }
        return PollStatus.Pending;
    }
}

/// Single-threaded `loom::future::block_on` polling driver with spurious wakeup handling.
pub struct BlockOnExecutor {
    pub waker: TaskWaker;
    pub poll_count: usize;
    pub max_polls: usize;
    pub completed: bool;

    pub static fn new(exec: *Execution, max_polls: usize): BlockOnExecutor {
        return BlockOnExecutor {
            waker: TaskWaker.new(exec),
            poll_count: 0,
            max_polls: max_polls,
            completed: false,
        };
    }

    /// Drives a `YieldNowFuture` to completion under loom's scheduler.
    pub fn driveYieldNow(*_, exec: *Execution, fut: *YieldNowFuture): bool {
        while (_.poll_count < _.max_polls) {
            _.poll_count += 1;
            let st = fut.poll(exec, *_.waker);
            if (st == PollStatus.Ready) {
                _.completed = true;
                return true;
            }
            if (!_.waker.wait(exec)) {
                return false;
            }
        }
        return false;
    }
}
