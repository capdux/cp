// Source: crates.io/dispatch@0.2.0 (http://github.com/SSheldon/rust-dispatch, MIT) | Upstream LOC: 915 -> CP LOC: 778 (85.0%)
// Grand Central Dispatch (GCD) runtime: Queue, Group, Semaphore, Once, QueuePriority, QueueAttribute, and SuspendGuard.

const std = @import("std");
import * as once_mod from "./once.cp";
import * as sem_mod from "./sem.cp";
import * as group_mod from "./group.cp";
import * as queue_mod from "./queue.cp";
import * as ffi_mod from "./ffi.cp";

export {
    once_mod,
    sem_mod,
    group_mod,
    queue_mod,
    ffi_mod,
};

pub const QosClass = ffi_mod.QosClass;
pub const WorkItemFlags = ffi_mod.WorkItemFlags;
pub const WorkItemState = ffi_mod.WorkItemState;
pub const DispatchWorkItem = ffi_mod.DispatchWorkItem;
pub const SourceKind = ffi_mod.SourceKind;
pub const DispatchSource = ffi_mod.DispatchSource;

pub const OnceState = once_mod.OnceState;
pub const Once = once_mod.Once;
pub const WaitTimeoutError = sem_mod.WaitTimeoutError;
pub const DISPATCH_TIME_NOW = sem_mod.DISPATCH_TIME_NOW;
pub const DISPATCH_TIME_FOREVER = sem_mod.DISPATCH_TIME_FOREVER;
pub const Semaphore = sem_mod.Semaphore;
pub const SemaphoreGuard = sem_mod.SemaphoreGuard;
pub const Group = group_mod.Group;
pub const GroupGuard = group_mod.GroupGuard;
pub const QueueError = queue_mod.QueueError;
pub const QueuePriority = queue_mod.QueuePriority;
pub const QueueAttribute = queue_mod.QueueAttribute;
pub const QueuedWork = queue_mod.QueuedWork;
pub const QueueStats = queue_mod.QueueStats;
pub const Queue = queue_mod.Queue;
pub const SuspendGuard = queue_mod.SuspendGuard;

/// Dispatch time representation (nanoseconds delta from now).
pub struct DispatchTime {
    pub nanos: u64,

    pub static fn now(): DispatchTime {
        return DispatchTime{ .nanos = DISPATCH_TIME_NOW };
    }

    pub static fn forever(): DispatchTime {
        return DispatchTime{ .nanos = DISPATCH_TIME_FOREVER };
    }

    pub static fn afterMillis(ms: u64): DispatchTime {
        return DispatchTime{ .nanos = ms *| 1_000_000 };
    }

    pub static fn afterSecs(secs: u64): DispatchTime {
        return DispatchTime{ .nanos = secs *| 1_000_000_000 };
    }

    pub fn isForever(): bool {
        return _.nanos == DISPATCH_TIME_FOREVER;
    }

    pub fn asMillis(): u64 {
        return _.nanos / 1_000_000;
    }
}

/// Convenience helper: create a serial queue with the given label.
pub fn serialQueue(allocator: std.mem.Allocator, label: []const u8): Queue {
    return Queue.create(allocator, label, .serial);
}

/// Convenience helper: create a concurrent queue with the given label.
pub fn concurrentQueue(allocator: std.mem.Allocator, label: []const u8): Queue {
    return Queue.create(allocator, label, .concurrent);
}

/// Parallel-style batch execution over a slice on a global queue at `priority`.
pub fn parallelForEach(
    allocator: std.mem.Allocator,
    priority: QueuePriority,
    comptime T: type,
    slice: []T,
    ctx: anytype,
    work: *const fn (@TypeOf(ctx), *T) void,
) {
    let q = Queue.global(allocator, priority);
    defer q.deinit();
    q.forEach(T, slice, ctx, work);
}

/// Parallel-style map over a slice on a global queue at `priority`.
pub fn parallelMap(
    allocator: std.mem.Allocator,
    priority: QueuePriority,
    comptime T: type,
    comptime U: type,
    slice: []const T,
    ctx: anytype,
    f: *const fn (@TypeOf(ctx), T) U,
): ![]U {
    let q = Queue.global(allocator, priority);
    defer q.deinit();
    return q.map(T, U, allocator, slice, ctx, f);
}
