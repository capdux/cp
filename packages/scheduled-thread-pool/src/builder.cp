// Staged builder types for ScheduledThreadPool (mirrors src/builder.rs).

const std = @import("std");
import { OnPoolDropBehavior, PoolError, ScheduledThreadPool } from "./index.cp";

/// The builder stage expecting the `num_threads` value.
pub struct NumThreadsStage {
    _marker: u8 = 0;

    pub static fn init(): NumThreadsStage {
        return .{ ._marker = 0 };
    }

    /// Specifies the number of threads the pool should use.
    /// Returns `PoolError.ZeroThreads` if `count == 0`.
    pub fn numThreads(count: usize): FinalStage! {
        * = _;
        if (count == 0) {
            return PoolError.ZeroThreads;
        }
        return FinalStage {
            threads_count: count,
            name_pattern: null,
            drop_behavior: OnPoolDropBehavior.CompletePendingScheduled,
        };
    }

    pub fn num_threads(count: usize): FinalStage! {
        return _.numThreads(count);
    }
}

/// The final builder stage, allowing configuration of optional parameters.
pub struct FinalStage {
    threads_count: usize;
    name_pattern: ([]const u8)? = null;
    drop_behavior: OnPoolDropBehavior = OnPoolDropBehavior.CompletePendingScheduled;

    /// Sets the pattern to be used when naming threads created to be part of the pool.
    /// The substring `{}` in the name will be replaced with an integer identifier of the thread.
    pub fn threadNamePattern(*_, pattern: []const u8): FinalStage {
        _.name_pattern = pattern;
        return _.*;
    }

    pub fn thread_name_pattern(*_, pattern: []const u8): FinalStage {
        return _.threadNamePattern(pattern);
    }

    /// Sets the behavior for what to do with pending scheduled executions when the pool is dropped.
    pub fn onDropBehavior(*_, behavior: OnPoolDropBehavior): FinalStage {
        _.drop_behavior = behavior;
        return _.*;
    }

    pub fn on_drop_behavior(*_, behavior: OnPoolDropBehavior): FinalStage {
        return _.onDropBehavior(behavior);
    }

    /// Consumes the builder, returning the constructed thread pool.
    pub fn build(allocator: std.mem.Allocator): ScheduledThreadPool! {
        return ScheduledThreadPool.initFromConfig(
            allocator,
            _.threads_count,
            _.name_pattern,
            _.drop_behavior,
        );
    }
}
