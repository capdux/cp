// Task synchronization group (`Group`, `GroupGuard`, mirroring `dispatch::Group`).
const std = @import("std");
import { WaitTimeoutError } from "./sem.cp";

pub struct Group {
    pub pending: std.atomic.Value(usize),
    pub completed_tasks: std.atomic.Value(u64),

    pub static fn create(): Group {
        return Group{
            .pending = std.atomic.Value(usize).init(0),
            .completed_tasks = std.atomic.Value(u64).init(0),
        };
    }

    pub fn enter(*_): GroupGuard {
        * = _.pending.fetchAdd(1, .acq_rel);
        return GroupGuard{ .group = _, .left = false };
    }

    pub fn leave(*_) {
        const prev = _.pending.fetchSub(1, .acq_rel);
        if (prev > 0) {
            * = _.completed_tasks.fetchAdd(1, .release);
        }
    }

    pub fn isEmpty(): bool {
        return _.pending.load(.acquire) == 0;
    }

    pub fn pendingCount(): usize {
        return _.pending.load(.acquire);
    }

    pub fn completedCount(): u64 {
        return _.completed_tasks.load(.acquire);
    }

    pub fn wait(*_) {
        while (_.pending.load(.acquire) != 0) {
            std.atomic.spinLoopHint();
        }
    }

    pub fn waitTimeoutMs(*_, timeout_ms: u64): !void {
        if (_.pending.load(.acquire) == 0) return;
        if (timeout_ms == 0) return WaitTimeoutError.TimedOut;
        let spins: u64 = 0;
        const limit: u64 = timeout_ms * 1000;
        while (spins < limit) {
            if (_.pending.load(.acquire) == 0) return;
            std.atomic.spinLoopHint();
            spins += 1;
        }
        return WaitTimeoutError.TimedOut;
    }

    pub fn notify(*_, ctx: anytype, callback: *const fn (@TypeOf(ctx)) void) {
        _.wait();
        callback(ctx);
    }

    pub fn execSync(*_, ctx: anytype, work: *const fn (@TypeOf(ctx)) void) {
        let g = _.enter();
        defer g.drop();
        work(ctx);
    }
}

pub struct GroupGuard {
    pub group: *Group,
    pub left: bool,

    pub fn drop(*_) {
        if (!_.left) {
            _.left = true;
            _.group.leave();
        }
    }

    pub fn cancel(*_) {
        _.drop();
    }
}
