// Core types, errors, configuration, statistics, and sinks for bb8 connection pool.

const std = @import("std");

/// Fixed-precision nanosecond duration helper.
pub struct Duration {
    pub ns: i64 = 0,

    pub static fn fromNanos(ns: i64): Duration { return Duration{ ns: ns }; }
    pub static fn fromMicros(us: i64): Duration { return Duration{ ns: us * 1000 }; }
    pub static fn fromMillis(ms: i64): Duration { return Duration{ ns: ms * 1000000 }; }
    pub static fn fromSeconds(sec: i64): Duration { return Duration{ ns: sec * 1000000000 }; }
    pub fn toNanos(): i64 { return _.ns; }
    pub fn toMicros(): i64 { return @divTrunc(_.ns, 1000); }
    pub fn toMillis(): i64 { return @divTrunc(_.ns, 1000000); }
}

/// Returns the current monotonic clock timestamp in nanoseconds.
pub fn monotonicNs(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
    return i64(ts.sec) * 1000000000 + i64(ts.nsec);
}

/// Core errors returned by bb8 pool operations.
pub err PoolError {
    TimedOut,
    OutOfMemory,
    InvalidConfig,
    ConnectionBroken,
    NoCapacity,
    PoolClosed,
    InvalidConnection,
    ConnectFailed,
}

/// Queue strategy used when checking out and returning connections.
pub enum QueueStrategy {
    /// First-in, first-out: evenly spreads load across all pooled connections.
    Fifo,
    /// Last-in, first-out: reuses the most recently returned connection so idle
    /// connections at the tail can be evicted to shrink the pool.
    Lifo,

    pub static fn default(): QueueStrategy {
        return QueueStrategy.Fifo;
    }

    pub fn isFifo(): bool {
        return _ == QueueStrategy.Fifo;
    }

    pub fn isLifo(): bool {
        return _ == QueueStrategy.Lifo;
    }
}

/// Internal lifecycle state of a checked-out `PooledConnection`.
pub enum ConnectionState {
    Present,
    Extracted,
    Invalid,
}

/// Error returned by `Pool.get()` / `Pool.getOwned()`.
pub fn RunError(comptime E: type): type {
    return union(enum) {
        user: E,
        timed_out: void,

        pub static fn timedOut(): @This() {
            return .timed_out;
        }

        pub fn isTimedOut(): bool {
            match (_) {
                .timed_out => return true,
                .user => return false,
            }
        }

        pub fn isUser(): bool {
            match (_) {
                .user => return true,
                .timed_out => return false,
            }
        }

        pub fn userError(): E? {
            match (_) {
                .user(e) => return e,
                .timed_out => return null,
            }
        }

        pub fn message(): []const u8 {
            match (_) {
                .timed_out => return "Timed out in bb8",
                .user => return "User connection error in bb8",
            }
        }
    };
}

/// Error returned by `Pool.add(conn)`.
pub fn AddError(comptime C: type): type {
    return union(enum) {
        broken: C,
        no_capacity: C,

        pub fn isBroken(): bool {
            match (_) {
                .broken => return true,
                .no_capacity => return false,
            }
        }

        pub fn isNoCapacity(): bool {
            match (_) {
                .no_capacity => return true,
                .broken => return false,
            }
        }

        pub fn intoInner(): C {
            match (_) {
                .broken(c) => return c,
                .no_capacity(c) => return c,
            }
        }

        pub fn message(): []const u8 {
            match (_) {
                .broken => return "The connection was broken before it could be added",
                .no_capacity => return "Unable to add the connection to the pool due to insufficient capacity",
            }
        }
    };
}

/// Statistics about historical usage of a `Pool`.
pub struct Statistics {
    pub get_started: u64 = 0,
    pub get_direct: u64 = 0,
    pub get_waited: u64 = 0,
    pub get_timed_out: u64 = 0,
    pub get_wait_time: Duration = Duration.fromNanos(0),
    pub connections_created: u64 = 0,
    pub connections_closed_broken: u64 = 0,
    pub connections_closed_invalid: u64 = 0,
    pub connections_closed_max_lifetime: u64 = 0,
    pub connections_closed_idle_timeout: u64 = 0,

    pub static fn zero(): Statistics {
        return Statistics{};
    }

    /// Total gets completed (direct + waited + timed out).
    pub fn completedGets(): u64 {
        return _.get_direct + _.get_waited + _.get_timed_out;
    }

    /// Total pending gets currently waiting for a connection.
    pub fn pendingGets(): u64 {
        const done: u64 = _.completedGets();
        if (_.get_started >= done) return _.get_started - done;
        return 0;
    }

    /// Total connections closed for any reason.
    pub fn totalClosed(): u64 {
        return _.connections_closed_broken
            + _.connections_closed_invalid
            + _.connections_closed_max_lifetime
            + _.connections_closed_idle_timeout;
    }
}

/// Snapshot of the current state of a `Pool`.
pub struct State {
    pub connections: u32 = 0,
    pub idle_connections: u32 = 0,
    pub statistics: Statistics = Statistics{},

    pub fn activeConnections(): u32 {
        if (_.connections >= _.idle_connections) {
            return _.connections - _.idle_connections;
        }
        return 0;
    }
}

/// Read-only snapshot of a `Pool`'s configuration.
pub struct Config {
    pub max_size: u32 = 10,
    pub min_idle: u32? = null,
    pub test_on_check_out: bool = true,
    pub max_lifetime: Duration? = Duration.fromSeconds(30 * 60),
    pub idle_timeout: Duration? = Duration.fromSeconds(10 * 60),
    pub connection_timeout: Duration = Duration.fromSeconds(30),
    pub retry_connection: bool = true,
    pub reaper_rate: Duration = Duration.fromSeconds(30),
    pub queue_strategy: QueueStrategy = QueueStrategy.Fifo,

    pub static fn defaults(): Config {
        return Config{};
    }

    pub fn validate(): !void {
        if (_.max_size == 0) return error.InvalidConfig;
        if (mi := _.min_idle) {
            if (mi > _.max_size) return error.InvalidConfig;
        }
        if (ml := _.max_lifetime) {
            if (ml.toNanos() <= 0) return error.InvalidConfig;
        }
        if (it := _.idle_timeout) {
            if (it.toNanos() <= 0) return error.InvalidConfig;
        }
        if (_.connection_timeout.toNanos() <= 0) return error.InvalidConfig;
    }
}

/// Classification of how a `Pool.get()` call resolved.
pub enum StatsGetKind {
    Direct,
    Waited,
    TimedOut,
}

/// Classification of connection lifecycle events.
pub enum StatsKind {
    Created,
    ClosedBroken,
    ClosedInvalid,
}

/// Lock-free atomic counters backing `Pool.state().statistics`.
pub struct AtomicStatistics {
    pub get_started: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    pub get_direct: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    pub get_waited: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    pub get_timed_out: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    pub get_wait_time_micros: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    pub connections_created: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    pub connections_closed_broken: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    pub connections_closed_invalid: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    pub connections_closed_max_lifetime: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    pub connections_closed_idle_timeout: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),

    pub static fn init(): AtomicStatistics {
        return AtomicStatistics{};
    }

    pub fn recordGetStarted(*_) {
        * = _.get_started.fetchAdd(1, .monotonic);
    }

    pub fn recordGet(*_, kind: StatsGetKind, wait_start_ns: i64?) {
        match (kind) {
            .Direct => { * = _.get_direct.fetchAdd(1, .monotonic); },
            .Waited => { * = _.get_waited.fetchAdd(1, .monotonic); },
            .TimedOut => { * = _.get_timed_out.fetchAdd(1, .monotonic); },
        }
        if (start_ns := wait_start_ns) {
            const now_ns: i64 = monotonicNs();
            if (now_ns > start_ns) {
                const elapsed_us: u64 = u64(@divTrunc(now_ns - start_ns, 1000));
                * = _.get_wait_time_micros.fetchAdd(elapsed_us, .monotonic);
            }
        }
    }

    pub fn record(*_, kind: StatsKind) {
        match (kind) {
            .Created => { * = _.connections_created.fetchAdd(1, .monotonic); },
            .ClosedBroken => { * = _.connections_closed_broken.fetchAdd(1, .monotonic); },
            .ClosedInvalid => { * = _.connections_closed_invalid.fetchAdd(1, .monotonic); },
        }
    }

    pub fn recordConnectionsReaped(*_, closed_idle_timeout: u64, closed_max_lifetime: u64) {
        if (closed_idle_timeout > 0) {
            * = _.connections_closed_idle_timeout.fetchAdd(closed_idle_timeout, .monotonic);
        }
        if (closed_max_lifetime > 0) {
            * = _.connections_closed_max_lifetime.fetchAdd(closed_max_lifetime, .monotonic);
        }
    }

    pub fn snapshot(): Statistics {
        return Statistics{
            get_started: _.get_started.load(.monotonic),
            get_direct: _.get_direct.load(.monotonic),
            get_waited: _.get_waited.load(.monotonic),
            get_timed_out: _.get_timed_out.load(.monotonic),
            get_wait_time: Duration.fromMicros(i64(_.get_wait_time_micros.load(.monotonic))),
            connections_created: _.connections_created.load(.monotonic),
            connections_closed_broken: _.connections_closed_broken.load(.monotonic),
            connections_closed_invalid: _.connections_closed_invalid.load(.monotonic),
            connections_closed_max_lifetime: _.connections_closed_max_lifetime.load(.monotonic),
            connections_closed_idle_timeout: _.connections_closed_idle_timeout.load(.monotonic),
        };
    }
}

/// Callback sink for background/asynchronous pool errors not tied to a caller.
pub fn ErrorSink(comptime E: type): type {
    return struct {
        const Self = @This();
        on_error: (*const fn (E) void)? = null,

        pub static fn nop(): Self {
            return Self{ on_error: null };
        }

        pub static fn fromFn(cb: *const fn (E) void): Self {
            return Self{ on_error: cb };
        }

        pub fn sink(err: E) {
            if (cb := _.on_error) {
                cb(err);
            }
        }
    };
}

/// Optional connection customizer invoked immediately after `connect()`.
pub fn CustomizeConnection(comptime C: type, comptime E: type): type {
    return struct {
        const Self = @This();
        on_acquire_fn: (*const fn (*C) E?)? = null,

        pub static fn none(): Self {
            return Self{ on_acquire_fn: null };
        }

        pub static fn fromFn(cb: *const fn (*C) E?): Self {
            return Self{ on_acquire_fn: cb };
        }

        pub fn onAcquire(conn: *C): E? {
            if (cb := _.on_acquire_fn) {
                return cb(conn);
            }
            return null;
        }
    };
}
