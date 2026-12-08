// Counting semaphore (`Semaphore`, `SemaphoreGuard`, `WaitTimeoutError`, mirroring `dispatch::Semaphore`).
const std = @import("std");

pub const WaitTimeoutError = error{
    TimedOut,
};

pub const DISPATCH_TIME_NOW: u64 = 0;
pub const DISPATCH_TIME_FOREVER: u64 = std.math.maxInt(u64);

pub struct Semaphore {
    pub count: std.atomic.Value(isize),

    pub static fn init(initial_value: isize): Semaphore {
        return Semaphore{
            .count = std.atomic.Value(isize).init(initial_value),
        };
    }

    pub fn value(): isize {
        return _.count.load(.acquire);
    }

    pub fn signal(*_): bool {
        const prev = _.count.fetchAdd(1, .release);
        return prev < 0;
    }

    pub fn tryWait(*_): bool {
        let cur = _.count.load(.acquire);
        while (cur > 0) {
            if (actual := _.count.cmpxchgWeak(cur, cur - 1, .acq_rel, .acquire)) {
                cur = actual;
            } else {
                return true;
            }
        }
        return false;
    }

    pub fn wait(*_) {
        while (!_.tryWait()) {
            std.atomic.spinLoopHint();
        }
    }

    pub fn waitTimeoutMs(*_, timeout_ms: u64): !void {
        if (_.tryWait()) return;
        if (timeout_ms == 0) return WaitTimeoutError.TimedOut;
        let spins: u64 = 0;
        const limit: u64 = timeout_ms * 1000;
        while (spins < limit) {
            if (_.tryWait()) return;
            std.atomic.spinLoopHint();
            spins += 1;
        }
        return WaitTimeoutError.TimedOut;
    }

    pub fn access(*_): SemaphoreGuard {
        _.wait();
        return SemaphoreGuard{ .sem = _ };
    }

    pub fn tryAccess(*_): SemaphoreGuard? {
        if (_.tryWait()) {
            return SemaphoreGuard{ .sem = _ };
        }
        return null;
    }

    pub fn accessTimeoutMs(*_, timeout_ms: u64): !SemaphoreGuard {
        try _.waitTimeoutMs(timeout_ms);
        return SemaphoreGuard{ .sem = _ };
    }
}

pub struct SemaphoreGuard {
    pub sem: *Semaphore,
    pub released: bool = false,

    pub fn release(*_) {
        if (!_.released) {
            _.released = true;
            * = _.sem.signal();
        }
    }
}
