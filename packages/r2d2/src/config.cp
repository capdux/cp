// Configuration and fluent Builder for r2d2 connection pools.

const std = @import("std");
import { Duration } from "cap:time/clock";
import { EventHandler } from "./event.cp";

pub const AnyCtx = (*anyopaque)?;

/// Error handler hook mirroring upstream `HandleError<E>`.
pub fn ErrorHandler(comptime E: type): type {
    return struct {
        ctx: AnyCtx = null;
        on_error: (*const fn (AnyCtx, E) void)? = null;

        pub static fn nop(): @This() {
            return .{};
        }

        pub static fn logging(): @This() {
            return .{
                .ctx = null,
                .on_error = struct {
                    static fn logErr(_ctx: AnyCtx, err: E) {
                        * = _ctx;
                        * = err;
                    }
                }.logErr,
            };
        }

        pub fn handleError(err: E) {
            if (cb := _.on_error) cb(_.ctx, err);
        }
    };
}

/// Connection customizer hook mirroring upstream `CustomizeConnection<C, E>`.
pub fn ConnectionCustomizer(comptime C: type, comptime E: type): type {
    return struct {
        ctx: AnyCtx = null;
        on_acquire_fn: (*const fn (AnyCtx, *C) E!void)? = null;
        on_release_fn: (*const fn (AnyCtx, C) void)? = null;

        pub static fn nop(): @This() {
            return .{};
        }

        pub fn onAcquire(conn: *C): E!void {
            if (cb := _.on_acquire_fn) {
                try cb(_.ctx, conn);
            }
        }

        pub fn onRelease(conn: C) {
            if (cb := _.on_release_fn) cb(_.ctx, conn);
        }
    };
}

/// Pool configuration parameters matching upstream `r2d2::config::Config`.
pub fn Config(comptime C: type, comptime E: type): type {
    return struct {
        max_size: u32 = 10;
        min_idle: u32? = null;
        test_on_check_out: bool = true;
        max_lifetime: Duration? = Duration.fromSeconds(30 * 60);
        idle_timeout: Duration? = Duration.fromSeconds(10 * 60);
        connection_timeout: Duration = Duration.fromSeconds(30);
        reaper_rate: Duration = Duration.fromSeconds(30);
        error_handler: ErrorHandler(E) = ErrorHandler(E).logging();
        event_handler: EventHandler = EventHandler.nop();
        connection_customizer: ConnectionCustomizer(C, E) = ConnectionCustomizer(C, E).nop();

        pub static fn defaultConfig(): @This() {
            return .{};
        }

        pub fn effectiveMinIdle(): u32 {
            return _.min_idle orelse _.max_size;
        }

        pub fn validate(): bool {
            if (_.max_size == 0) return false;
            if (mi := _.min_idle) {
                if (mi > _.max_size) return false;
            }
            if (_.connection_timeout.toNanos() <= 0) return false;
            if (ml := _.max_lifetime) {
                if (ml.toNanos() <= 0) return false;
            }
            if (it := _.idle_timeout) {
                if (it.toNanos() <= 0) return false;
            }
            return true;
        }
    };
}

/// Fluent builder for configuring and constructing an r2d2 `Pool(M)`.
pub fn Builder(comptime M: type, comptime PoolType: type): type {
    const C = M.Connection;
    const E = M.Error;
    return struct {
        cfg: Config(C, E) = Config(C, E).defaultConfig();

        pub static fn init(): @This() {
            return .{ .cfg = Config(C, E).defaultConfig() };
        }

        /// Sets the maximum number of connections managed by the pool (default: 10).
        pub fn maxSize(*_, size: u32): *@This() {
            std.debug.assert(size > 0);
            _.cfg.max_size = size;
            return _;
        }

        /// Sets the minimum idle connection count maintained by the pool.
        pub fn minIdle(*_, count: u32?): *@This() {
            _.cfg.min_idle = count;
            return _;
        }

        /// If true, verifies connection health via `manager.isValid` before checkout.
        pub fn testOnCheckOut(*_, enabled: bool): *@This() {
            _.cfg.test_on_check_out = enabled;
            return _;
        }

        /// Sets the maximum lifetime of connections in the pool (default: 30 minutes).
        pub fn maxLifetime(*_, lifetime: Duration?): *@This() {
            if (l := lifetime) std.debug.assert(l.toNanos() > 0);
            _.cfg.max_lifetime = lifetime;
            return _;
        }

        /// Sets the idle timeout of connections in the pool (default: 10 minutes).
        pub fn idleTimeout(*_, timeout: Duration?): *@This() {
            if (t := timeout) std.debug.assert(t.toNanos() > 0);
            _.cfg.idle_timeout = timeout;
            return _;
        }

        /// Sets the connection checkout timeout (default: 30 seconds).
        pub fn connectionTimeout(*_, timeout: Duration): *@This() {
            std.debug.assert(timeout.toNanos() > 0);
            _.cfg.connection_timeout = timeout;
            return _;
        }

        /// Sets the reaper cadence used for evicting expired/idle connections.
        pub fn reaperRate(*_, rate: Duration): *@This() {
            std.debug.assert(rate.toNanos() > 0);
            _.cfg.reaper_rate = rate;
            return _;
        }

        /// Sets the error handler for pool errors.
        pub fn errorHandler(*_, handler: ErrorHandler(E)): *@This() {
            _.cfg.error_handler = handler;
            return _;
        }

        /// Sets the event handler for pool lifecycle events.
        pub fn eventHandler(*_, handler: EventHandler): *@This() {
            _.cfg.event_handler = handler;
            return _;
        }

        /// Sets the connection customizer for acquire/release hooks.
        pub fn connectionCustomizer(*_, customizer: ConnectionCustomizer(C, E)): *@This() {
            _.cfg.connection_customizer = customizer;
            return _;
        }

        /// Builds and initializes a new `Pool(M)`, establishing `min_idle` connections.
        pub fn build(allocator: std.mem.Allocator, manager: M): (*PoolType)! {
            let pool = try _.buildUnchecked(allocator, manager);
            errdefer pool.deinit();
            try pool.waitForInitialization();
            return pool;
        }

        /// Builds a new `Pool(M)` without waiting for initial connections to be created.
        pub fn buildUnchecked(allocator: std.mem.Allocator, manager: M): (*PoolType)! {
            if (mi := _.cfg.min_idle) {
                std.debug.assert(_.cfg.max_size >= mi);
            }
            return PoolType.initInner(allocator, _.cfg, manager);
        }
    };
}
