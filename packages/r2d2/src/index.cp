// Source: crates.io/r2d2@0.8.10 (https://github.com/sfackler/r2d2, MIT/Apache-2.0) | Upstream LOC: 1149 -> CP LOC: 971 (84.5%)
// Generic, thread-safe connection pool with checkout validation, idle/lifetime reaping, events, and extensions.

const std = @import("std");
import { ManagedVec } from "cap:col";

import mutexMod from "cap:sync/mutex";
const Mutex = mutexMod.Mutex;
import { Condition } from "cap:sync/condition";
import { Duration, WallClock } from "cap:time/clock";

export {
    AcquireEvent,
    ReleaseEvent,
    CheckoutEvent,
    TimeoutEvent,
    CheckinEvent,
    EventHandler,
    NopEventHandler,
} from "./event.cp";
export { Extensions, ExtensionEntry } from "./extensions.cp";
export { ErrorHandler, ConnectionCustomizer, Config, Builder } from "./config.cp";

import {
    AcquireEvent,
    ReleaseEvent,
    CheckoutEvent,
    TimeoutEvent,
    CheckinEvent,
} from "./event.cp";
import { Extensions } from "./extensions.cp";
import { Config, Builder } from "./config.cp";

let global_connection_id: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

/// Error set returned by r2d2 pool operations.
pub error PoolError {
    TimedOut,
    InvalidConfig,
    ConnectFailed,
    PoolClosed,
    OutOfMemory,
}

/// Descriptive error struct mirroring upstream `r2d2::Error`.
pub struct Error {
    kind: PoolError = PoolError.TimedOut;
    detail_msg: ([]const u8)? = null;

    pub static fn timedOut(detail_in: ([]const u8)?): Error {
        return .{ .kind = PoolError.TimedOut, .detail_msg = detail_in };
    }

    pub static fn fromKind(kind: PoolError, detail_in: ([]const u8)?): Error {
        return .{ .kind = kind, .detail_msg = detail_in };
    }

    pub fn description(): []const u8 {
        return switch (_.kind) {
            PoolError.TimedOut => "timed out waiting for connection",
            PoolError.InvalidConfig => "invalid pool configuration",
            PoolError.ConnectFailed => "failed to establish connection",
            PoolError.PoolClosed => "connection pool is closed",
            PoolError.OutOfMemory => "out of memory",
        };
    }

    pub fn detail(): ([]const u8)? {
        return _.detail_msg;
    }
}

/// Snapshot of the current pool state.
pub struct State {
    connections: u32 = 0;
    idle_connections: u32 = 0;

    pub static fn init(connections: u32, idle_connections: u32): State {
        return .{ .connections = connections, .idle_connections = idle_connections };
    }
}

/// Internal connection wrapper with metadata, birth timestamp, and per-connection extensions.
pub fn Conn(comptime C: type): type {
    return struct {
        conn: C;
        extensions: Extensions;
        birth_ns: i64;
        id: u64;
    };
}


/// Internal idle connection entry tracking idle start time.
pub fn IdleConn(comptime C: type): type {
    return struct {
        conn: Conn(C);
        idle_start_ns: i64;
    };
}


/// Smart handle wrapping a checked-out connection. Call `deinit()` (or `release()`) to return it to the pool.
pub fn PooledConnectionWithPool(comptime M: type, comptime PoolT: type): type {
    const C = M.Connection;
    return struct {
        pool: *PoolT;
        checkout_ns: i64;
        inner: (Conn(C))?;

        /// Returns a read-only pointer to the underlying connection.
        pub fn get(): *const C {
            return &_.inner.?.conn;
        }

        /// Returns a mutable pointer to the underlying connection.
        pub fn getMut(*_): *C {
            return &_.inner.?.conn;
        }

        /// Returns the unique connection ID.
        pub fn connectionId(): u64 {
            return _.inner.?.id;
        }

        /// Returns a read-only pointer to the connection's `Extensions` map.
        pub fn extensions(): *const Extensions {
            return &_.inner.?.extensions;
        }

        /// Returns a mutable pointer to the connection's `Extensions` map.
        pub fn extensionsMut(*_): *Extensions {
            return &_.inner.?.extensions;
        }

        /// Returns the connection to the pool (idempotent).
        pub fn release(*_) {
            if (c := _.inner) {
                _.inner = null;
                _.pool.putBack(_.checkout_ns, c);
            }
        }

        /// Alias for `release()` to support idiomatic `defer conn.deinit()`.
        pub fn deinit(*_) {
            _.release();
        }
    };
}


/// Generic, thread-safe connection pool parameterized by a connection manager `M`.
///
/// `M` must declare:
/// - `pub const Connection = ...;`
/// - `pub const Error = ...;`
/// - `pub fn connect(*_) M.Error!M.Connection`
/// - `pub fn isValid(*_, conn: *M.Connection) M.Error!void`
/// - `pub fn hasBroken(*_, conn: *M.Connection) bool`
pub fn Pool(comptime M: type): type {
    const C = M.Connection;
    const E = M.Error;
    const ConnT = Conn(C);
    const IdleConnT = IdleConn(C);
    const ConfigT = Config(C, E);

    return struct {
        const Self = @This();
        const PooledT = PooledConnectionWithPool(M, Self);

        allocator: std.mem.Allocator;
        config: ConfigT;
        manager: M;
        mutex: Mutex = .{};
        cond: Condition = .{};
        conns: std.ArrayList(IdleConnT);
        num_conns: u32 = 0;
        pending_conns: u32 = 0;
        closed: bool = false;
        last_error: ([]const u8)? = null;

        /// Creates a new connection pool with default configuration.
        pub static fn init(allocator: std.mem.Allocator, manager: M): (*Self)! {
            let b = builder();
            return b.build(allocator, manager);
        }

        /// Returns a fluent `Builder` for configuring a new pool.
        pub static fn builder(): Builder(M, Self) {
            return Builder(M, Self).init();
        }

        /// Internal constructor called by `Builder`.
        pub static fn initInner(allocator: std.mem.Allocator, cfg: ConfigT, manager: M): (*Self)! {
            if (!cfg.validate()) return PoolError.InvalidConfig;
            let pool = try unsafe { allocator.create(Self) };
            pool.* = .{
                .allocator = allocator,
                .config = cfg,
                .manager = manager,
                .mutex = .{},
                .cond = .{},
                .conns = std.ArrayList(IdleConnT).empty,
                .num_conns = 0,
                .pending_conns = 0,
                .closed = false,
                .last_error = null,
            };
            return pool;
        }

        /// Closes the pool, releases all idle connections, and frees pool memory.
        pub fn deinit(*_) {
            const alloc = _.allocator;
            let to_release = std.ArrayList(ConnT).empty;
            defer to_release.deinit(alloc);

            _.mutex.lock();
            _.closed = true;
            while (_.conns.items.len > 0) {
                const ic = _.conns.pop().?;
                to_release.append(_.allocator, ic.conn) catch {};
            }
            _.num_conns -|= @as(u32, @intCast(to_release.items.len));
            _.cond.broadcast();
            _.mutex.unlock();

            const now_ns = WallClock.nowUnixNs();
            for (i of 0..to_release.items.len) {
                let c = to_release.items[i];
                const age_ns = if (now_ns > c.birth_ns) now_ns - c.birth_ns else 0;
                _.config.event_handler.handleRelease(ReleaseEvent.init(c.id, Duration.fromNanos(age_ns)));
                _.config.connection_customizer.onRelease(c.conn);
                c.extensions.deinit();
            }

            _.conns.deinit(alloc);
            unsafe { alloc.destroy(_); }
        }

        /// Establishes initial `min_idle` connections up to `connection_timeout`.
        pub fn waitForInitialization(*_): (void)! {
            const target = _.config.effectiveMinIdle();
            const deadline_ns = WallClock.nowUnixNs() + _.config.connection_timeout.toNanos();
            while (true) {
                _.mutex.lock();
                const current = _.num_conns;
                const is_closed = _.closed;
                _.mutex.unlock();

                if (is_closed) return PoolError.PoolClosed;
                if (current >= target) return;

                if (WallClock.nowUnixNs() >= deadline_ns) {
                    return PoolError.TimedOut;
                }

                const added = _.tryCreateConnection();
                if (!added) {
                    if (WallClock.nowUnixNs() >= deadline_ns) return PoolError.TimedOut;
                    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 1_000_000 };
                    * = std.os.linux.nanosleep(&ts, null);
                }
            }
        }

        /// Retrieves a connection from the pool using the configured `connection_timeout`.
        pub fn get(*_): (PooledT)! {
            return _.getTimeout(_.config.connection_timeout);
        }

        /// Retrieves a connection from the pool, waiting up to `timeout`.
        pub fn getTimeout(*_, timeout: Duration): (PooledT)! {
            const start_ns = WallClock.nowUnixNs();
            const deadline_ns = start_ns + timeout.toNanos();

            while (true) {
                if (conn := _.tryGet()) {
                    const elapsed = WallClock.nowUnixNs() - start_ns;
                    _.config.event_handler.handleCheckout(
                        CheckoutEvent.init(conn.connectionId(), Duration.fromNanos(if (elapsed > 0) elapsed else 0)),
                    );
                    return conn;
                }

                // Attempt to grow the pool if under max_size
                if (_.tryCreateConnection()) {
                    continue;
                }

                const now_ns = WallClock.nowUnixNs();
                if (now_ns >= deadline_ns) {
                    _.config.event_handler.handleTimeout(TimeoutEvent.init(timeout));
                    return PoolError.TimedOut;
                }

                const remaining_ns: u64 = @intCast(deadline_ns - now_ns);
                _.mutex.lock();
                if (_.closed) {
                    _.mutex.unlock();
                    return PoolError.PoolClosed;
                }
                if (_.conns.items.len == 0) {
                    _.cond.timedWait(&_.mutex, remaining_ns) catch {};
                }
                _.mutex.unlock();
            }
        }

        /// Attempts to retrieve an idle connection without blocking.
        pub fn tryGet(*_): PooledT? {
            while (true) {
                _.mutex.lock();
                if (_.closed or _.conns.items.len == 0) {
                    _.mutex.unlock();
                    return null;
                }
                let idle_conn = _.conns.pop().?;
                _.mutex.unlock();

                const now_ns = WallClock.nowUnixNs();
                if (_.isExpired(idle_conn, now_ns)) {
                    _.dropSingleConn(idle_conn.conn);
                    continue;
                }

                if (_.config.test_on_check_out) {
                    _.manager.isValid(&idle_conn.conn.conn) catch |err| {
                        _.config.error_handler.handleError(err);
                        _.mutex.lock();
                        _.last_error = @errorName(err);
                        _.mutex.unlock();
                        _.dropSingleConn(idle_conn.conn);
                        continue;
                    };
                }

                return PooledT{
                    .pool = _,
                    .checkout_ns = now_ns,
                    .inner = idle_conn.conn,
                };
            }
        }

        /// Reaps idle connections that have exceeded `idle_timeout` or `max_lifetime`.
        /// Returns the number of reaped connections.
        pub fn reapIdle(*_): u32 {
            const now_ns = WallClock.nowUnixNs();
            let to_drop = ManagedVec<ConnT>.init(_.allocator);

            _.mutex.lock();
            let kept = ManagedVec<IdleConnT>.init(_.allocator);
            for (ic of _.conns.items) {
                if (_.isExpired(ic, now_ns)) {
                    to_drop.push(ic.conn) catch {};
                } else {
                    kept.push(ic) catch {};
                }
            }
            _.conns.deinit(_.allocator);
            _.conns = kept;
            const dropped_count: u32 = @intCast(to_drop.items.len);
            _.num_conns -|= dropped_count;
            _.mutex.unlock();

            for (i of 0..to_drop.items.len) {
                let c = to_drop.items[i];
                const age_ns = if (now_ns > c.birth_ns) now_ns - c.birth_ns else 0;
                _.config.event_handler.handleRelease(ReleaseEvent.init(c.id, Duration.fromNanos(age_ns)));
                _.config.connection_customizer.onRelease(c.conn);
                c.extensions.deinit();
            }

            // Replenish up to min_idle if needed
            const min_target = _.config.effectiveMinIdle();
            while (_.state().connections < min_target) {
                if (!_.tryCreateConnection()) break;
            }
            return dropped_count;
        }

        /// Returns a connection to the pool (called by `PooledConnection.release()`).
        pub fn putBack(*_, checkout_ns: i64, conn_in: ConnT) {
            let conn = conn_in;
            const now_ns = WallClock.nowUnixNs();
            const held_ns = if (now_ns > checkout_ns) now_ns - checkout_ns else 0;
            _.config.event_handler.handleCheckin(CheckinEvent.init(conn.id, Duration.fromNanos(held_ns)));

            const broken = _.manager.hasBroken(&conn.conn);
            const expired = if (ml := _.config.max_lifetime) (now_ns - conn.birth_ns >= ml.toNanos()) else false;

            _.mutex.lock();
            if (_.closed or broken or expired) {
                _.num_conns -|= 1;
                _.mutex.unlock();
                const age_ns = if (now_ns > conn.birth_ns) now_ns - conn.birth_ns else 0;
                _.config.event_handler.handleRelease(ReleaseEvent.init(conn.id, Duration.fromNanos(age_ns)));
                _.config.connection_customizer.onRelease(conn.conn);
                conn.extensions.deinit();
                return;
            }

            _.conns.append(_.allocator, .{
                .conn = conn,
                .idle_start_ns = now_ns,
            }) catch {
                _.num_conns -|= 1;
                _.mutex.unlock();
                _.config.connection_customizer.onRelease(conn.conn);
                conn.extensions.deinit();
                return;
            };
            _.cond.signal();
            _.mutex.unlock();
        }

        fn tryCreateConnection(*_): bool {
            _.mutex.lock();
            if (_.closed or _.num_conns + _.pending_conns >= _.config.max_size) {
                _.mutex.unlock();
                return false;
            }
            _.pending_conns += 1;
            _.mutex.unlock();

            let raw_conn = _.manager.connect() catch |err| {
                _.config.error_handler.handleError(err);
                _.mutex.lock();
                _.pending_conns -|= 1;
                _.last_error = @errorName(err);
                _.mutex.unlock();
                return false;
            };

            switch (_.config.connection_customizer.onAcquire(&raw_conn)) {
                .ok => {},
                .err => |err| {
                    _.config.error_handler.handleError(err);
                    _.mutex.lock();
                    _.pending_conns -|= 1;
                    _.last_error = @errorName(err);
                    _.mutex.unlock();
                    return false;
                },
            }

            const id = global_connection_id.fetchAdd(1, .monotonic);
            _.config.event_handler.handleAcquire(AcquireEvent.init(id));

            const now_ns = WallClock.nowUnixNs();
            let entry = IdleConnT{
                .conn = .{
                    .conn = raw_conn,
                    .extensions = Extensions.init(_.allocator),
                    .birth_ns = now_ns,
                    .id = id,
                },
                .idle_start_ns = now_ns,
            };

            _.mutex.lock();
            _.pending_conns -|= 1;
            if (_.closed) {
                _.mutex.unlock();
                _.config.connection_customizer.onRelease(entry.conn.conn);
                entry.conn.extensions.deinit();
                return false;
            }
            _.conns.append(_.allocator, entry) catch {
                _.mutex.unlock();
                _.config.connection_customizer.onRelease(entry.conn.conn);
                entry.conn.extensions.deinit();
                return false;
            };
            _.num_conns += 1;
            _.last_error = null;
            _.cond.signal();
            _.mutex.unlock();
            return true;
        }

        fn dropSingleConn(*_, conn_in: ConnT) {
            let conn = conn_in;
            _.mutex.lock();
            _.num_conns -|= 1;
            _.mutex.unlock();

            const now_ns = WallClock.nowUnixNs();
            const age_ns = if (now_ns > conn.birth_ns) now_ns - conn.birth_ns else 0;
            _.config.event_handler.handleRelease(ReleaseEvent.init(conn.id, Duration.fromNanos(age_ns)));
            _.config.connection_customizer.onRelease(conn.conn);
            conn.extensions.deinit();
        }

        fn isExpired(ic: IdleConnT, now_ns: i64): bool {
            if (it := _.config.idle_timeout) {
                if (now_ns - ic.idle_start_ns >= it.toNanos()) return true;
            }
            if (ml := _.config.max_lifetime) {
                if (now_ns - ic.conn.birth_ns >= ml.toNanos()) return true;
            }
            return false;
        }

        /// Returns information about the current state of the pool.
        pub fn state(*_): State {
            _.mutex.lock();
            const st = State.init(_.num_conns, @intCast(_.conns.items.len));
            _.mutex.unlock();
            return st;
        }

        pub fn maxSize(): u32 { return _.config.max_size; }
        pub fn minIdle(): u32? { return _.config.min_idle; }
        pub fn testOnCheckOut(): bool { return _.config.test_on_check_out; }
        pub fn maxLifetime(): Duration? { return _.config.max_lifetime; }
        pub fn idleTimeout(): Duration? { return _.config.idle_timeout; }
        pub fn connectionTimeout(): Duration { return _.config.connection_timeout; }
        pub fn lastError(*_): ([]const u8)? {
            _.mutex.lock();
            const e = _.last_error;
            _.mutex.unlock();
            return e;
        }
    };
}


pub fn PooledConnection(comptime M: type): type {
    return PooledConnectionWithPool(M, Pool(M));
}
