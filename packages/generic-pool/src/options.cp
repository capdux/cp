// PoolDefaults, PoolOptions, and Factory validation
// Ported from lib/PoolDefaults.js, lib/PoolOptions.js, and lib/factoryValidator.js
const std = @import("std");
import { PoolError } from "./errors.cp";

pub struct PoolDefaults {
    fifo: bool = true,
    priority_range: usize = 1,
    test_on_borrow: bool = false,
    test_on_return: bool = false,
    autostart: bool = true,
    eviction_run_interval_ms: i64 = 0,
    num_tests_per_eviction_run: usize = 3,
    soft_idle_timeout_ms: i64 = -1,
    idle_timeout_ms: i64 = 30_000,
    max: usize = 1,
    min: usize = 0,

    pub static fn init(): PoolDefaults {
        return PoolDefaults{};
    }
}

pub struct PoolOptions {
    /// Maximum number of resources that can exist at the same time (min 1, default 1).
    max: usize = 1,
    /// Minimum number of resources to maintain in the pool (clamped to <= max, default 0).
    min: usize = 0,
    /// Maximum number of queued waiting clients before acquire rejects (null = unlimited).
    max_waiting_clients: usize? = null,
    /// Validate idle resources before handing them out on acquire.
    test_on_borrow: bool = false,
    /// Validate resources when returned via release.
    test_on_return: bool = false,
    /// Milliseconds before a pending acquire request times out (null = no timeout).
    acquire_timeout_ms: i64? = null,
    /// Milliseconds before a destroy operation is considered timed out (null = no timeout).
    destroy_timeout_ms: i64? = null,
    /// Number of priority levels supported (0..priority_range-1, default 1).
    priority_range: usize = 1,
    /// If true, idle resources are reused FIFO; if false, LIFO.
    fifo: bool = true,
    /// Whether `Pool.init` automatically populates `min` resources on start.
    autostart: bool = true,
    /// Interval between eviction sweeps (0 disables automatic scheduling).
    eviction_run_interval_ms: i64 = 0,
    /// Maximum idle resources checked per eviction sweep.
    num_tests_per_eviction_run: usize = 3,
    /// Soft idle timeout (ms); evicts only while available > min (-1 disables).
    soft_idle_timeout_ms: i64 = -1,
    /// Hard idle timeout (ms); supersedes soft_idle_timeout_ms (default 30000).
    idle_timeout_ms: i64 = 30_000,

    pub static fn defaults(): PoolOptions {
        return PoolOptions{};
    }

    /// Normalizes options identically to upstream `new PoolOptions(opts)`:
    /// ensures `max >= 1`, `min <= max`, `priority_range >= 1`, and positive `num_tests_per_eviction_run`.
    pub fn normalized(): PoolOptions {
        let out = PoolOptions {
            max: _.max,
            min: _.min,
            max_waiting_clients: _.max_waiting_clients,
            test_on_borrow: _.test_on_borrow,
            test_on_return: _.test_on_return,
            acquire_timeout_ms: _.acquire_timeout_ms,
            destroy_timeout_ms: _.destroy_timeout_ms,
            priority_range: _.priority_range,
            fifo: _.fifo,
            autostart: _.autostart,
            eviction_run_interval_ms: _.eviction_run_interval_ms,
            num_tests_per_eviction_run: _.num_tests_per_eviction_run,
            soft_idle_timeout_ms: _.soft_idle_timeout_ms,
            idle_timeout_ms: _.idle_timeout_ms,
        };
        if (out.max < 1) out.max = 1;
        if (out.min > out.max) out.min = out.max;
        if (out.priority_range < 1) out.priority_range = 1;
        if (out.num_tests_per_eviction_run < 1) out.num_tests_per_eviction_run = 3;
        if (out.idle_timeout_ms <= 0) out.idle_timeout_ms = 30_000;
        return out;
    }

    pub fn validate(): PoolError!void {
        if (t := _.acquire_timeout_ms) {
            if (t <= 0) return err.InvalidTimeout;
        }
        if (d := _.destroy_timeout_ms) {
            if (d <= 0) return err.InvalidTimeout;
        }
    }
}

/// Resource lifecycle factory callbacks for `Pool<T>`.
/// `create` allocates a new resource, `destroy` releases it, and optional `validate` checks health.
pub struct Factory<T> {
    ctx: *anyopaque,
    create_fn: *const fn (*anyopaque) PoolError!T,
    destroy_fn: *const fn (*anyopaque, T) void,
    validate_fn: (*const fn (*anyopaque, T) bool)? = null,

    pub fn create(): PoolError!T {
        return _.create_fn(_.ctx);
    }

    pub fn destroy(resource: T) {
        _.destroy_fn(_.ctx, resource);
    }

    pub fn validate(resource: T): bool {
        if (vfn := _.validate_fn) {
            return vfn(_.ctx, resource);
        }
        return true;
    }

    pub fn hasValidator(): bool {
        return _.validate_fn != null;
    }
}

/// Validates factory configuration against pool options (mirrors lib/factoryValidator.js).
pub fn validateFactory(comptime T: type, factory: Factory<T>, opts: PoolOptions): PoolError!void {
    if ((opts.test_on_borrow || opts.test_on_return) && !factory.hasValidator()) {
        return err.InvalidFactory;
    }
    * = factory;
}

/// Returns current wall-clock time in epoch milliseconds.
pub fn nowMillis(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(std.os.linux.CLOCK.REALTIME, &ts);
    return (ts.sec as i64) * 1000 + @divTrunc(ts.nsec as i64, 1_000_000);
}
