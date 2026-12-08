// Source: crates.io/bb8@0.9.1 (https://github.com/djc/bb8, MIT) | Upstream LOC: 1366 -> CP LOC: 1368 (100.1%)
//
// Full-featured generic connection pool ported 1:1 from `crates.io/bb8`.
// Supports FIFO/LIFO queue strategies, min_idle/max_size bounds, test_on_check_out,
// idle_timeout/max_lifetime reaping, connection customizers, error sinks, and atomic statistics.

const std = @import("std");

export {
    Duration,
    monotonicNs,
    PoolError,
    QueueStrategy,
    ConnectionState,
    RunError,
    AddError,
    Statistics,
    State,
    Config,
    StatsGetKind,
    StatsKind,
    AtomicStatistics,
    ErrorSink,
    CustomizeConnection,
} from "./types.cp";

export {
    Conn,
    IdleConn,
    Approval,
    ApprovalIter,
    ReapResult,
    PoolInternals,
    SharedPool,
} from "./internals.cp";

export {
    GetResult,
    ConnectResult,
    PoolInner,
} from "./inner.cp";

/// RAII-style smart wrapper around a connection checked out from a `Pool(M)`.
/// Call `release()` (or `defer conn.release();`) to return the connection to the pool.
pub fn PooledConnection(comptime M: type): type {
    const C = M.Connection;
    const InnerT = PoolInner(M);
    const ConnT = Conn(C);

    return struct {
        const Self = @This();

        pool: *InnerT,
        conn: ConnT?,
        state: ConnectionState,

        pub static fn init(pool: *InnerT, conn: ConnT): Self {
            return Self{
                pool: pool,
                conn: conn,
                state: ConnectionState.Present,
            };
        }

        /// Returns a read-only pointer to the underlying connection.
        pub fn get(): *const C {
            return &_.conn.?.conn;
        }

        /// Returns a mutable pointer to the underlying connection.
        pub fn getMut(*_): *C {
            return &_.conn.?.conn;
        }

        /// Marks this connection as invalid so it is discarded rather than recycled on release.
        pub fn markInvalid(*_) {
            _.state = ConnectionState.Invalid;
        }

        /// Extracts ownership of the underlying `Conn(C)` without returning it to the pool.
        pub fn take(*_): ConnT? {
            _.state = ConnectionState.Extracted;
            const taken = _.conn;
            _.conn = null;
            return taken;
        }

        /// Returns the connection to its owning pool (idempotent).
        pub fn release(*_) {
            if (_.state == ConnectionState.Extracted) return;
            if (c := _.conn) {
                _.conn = null;
                _.pool.putBack(c, _.state);
            }
        }
    };
}

/// Result returned by `Pool(M).get()`.
pub fn PoolGetResult(comptime M: type): type {
    const PooledT = PooledConnection(M);
    const RunErrT = RunError(M.Error);
    return union(enum) {
        ok: PooledT,
        err: RunErrT,

        pub fn isOk(): bool {
            match (_) {
                .ok => return true,
                .err => return false,
            }
        }

        pub fn isErr(): bool {
            return !_.isOk();
        }
    };
}

/// Result returned by `Builder(M).build(allocator, manager)`.
pub fn PoolBuildResult(comptime M: type): type {
    const PoolT = Pool(M);
    return union(enum) {
        ok: PoolT,
        err: M.Error,
    };
}

/// Fluent builder for configuring and constructing a `Pool(M)`.
pub fn Builder(comptime M: type): type {
    const C = M.Connection;
    const E = M.Error;
    const SinkT = ErrorSink(E);
    const CustT = CustomizeConnection(C, E);
    const PoolT = Pool(M);
    const BuildResT = PoolBuildResult(M);
    const InnerT = PoolInner(M);

    return struct {
        const Self = @This();

        cfg: Config = Config.defaults(),
        err_sink: SinkT = SinkT.nop(),
        customizer: CustT = CustT.none(),

        pub static fn new(): Self {
            return Self{};
        }

        fn copySelf(): Self {
            return Self{ cfg: _.cfg, err_sink: _.err_sink, customizer: _.customizer };
        }

        pub fn maxSize(size: u32): Self {
            let next = _.copySelf();
            next.cfg.max_size = size;
            return next;
        }

        pub fn minIdle(idle: u32?): Self {
            let next = _.copySelf();
            next.cfg.min_idle = idle;
            return next;
        }

        pub fn testOnCheckOut(enabled: bool): Self {
            let next = _.copySelf();
            next.cfg.test_on_check_out = enabled;
            return next;
        }

        pub fn maxLifetime(lifetime: Duration?): Self {
            let next = _.copySelf();
            next.cfg.max_lifetime = lifetime;
            return next;
        }

        pub fn idleTimeout(timeout: Duration?): Self {
            let next = _.copySelf();
            next.cfg.idle_timeout = timeout;
            return next;
        }

        pub fn connectionTimeout(timeout: Duration): Self {
            let next = _.copySelf();
            next.cfg.connection_timeout = timeout;
            return next;
        }

        pub fn retryConnection(retry: bool): Self {
            let next = _.copySelf();
            next.cfg.retry_connection = retry;
            return next;
        }

        pub fn errorSink(sink: SinkT): Self {
            let next = _.copySelf();
            next.err_sink = sink;
            return next;
        }

        pub fn reaperRate(rate: Duration): Self {
            let next = _.copySelf();
            next.cfg.reaper_rate = rate;
            return next;
        }

        pub fn queueStrategy(strategy: QueueStrategy): Self {
            let next = _.copySelf();
            next.cfg.queue_strategy = strategy;
            return next;
        }

        pub fn connectionCustomizer(customizer: CustT): Self {
            let next = _.copySelf();
            next.customizer = customizer;
            return next;
        }

        /// Builds the pool and eagerly establishes `min_idle` connections.
        pub fn build(allocator: std.mem.Allocator, manager: M): !BuildResT {
            try _.cfg.validate();
            let inner = try InnerT.create(allocator, _.cfg, manager, _.err_sink, _.customizer);
            if (err := inner.startConnections()) {
                inner.deinit();
                return BuildResT{ .err = err };
            }
            return BuildResT{ .ok = PoolT{ inner: inner } };
        }

        /// Builds the pool without eagerly blocking on initial connection creation.
        pub fn buildUnchecked(allocator: std.mem.Allocator, manager: M): !PoolT {
            try _.cfg.validate();
            const inner = try InnerT.create(allocator, _.cfg, manager, _.err_sink, _.customizer);
            return PoolT{ inner: inner };
        }
    };
}

/// Generic thread-safe connection pool parameterized by connection manager `M`.
///
/// `M` must declare:
/// - `pub const Connection: type;`
/// - `pub const Error: type;`
/// - `pub fn connect(*_): ConnectResult(Connection, Error)`
/// - `pub fn isValid(*_, conn: *Connection): ?Error`
/// - `pub fn hasBroken(*_, conn: *Connection): bool`
pub fn Pool(comptime M: type): type {
    const C = M.Connection;
    const E = M.Error;
    const InnerT = PoolInner(M);
    const PooledT = PooledConnection(M);
    const GetResT = PoolGetResult(M);
    const ConnResT = ConnectResult(C, E);
    const AddErrT = AddError(C);

    return struct {
        const Self = @This();

        inner: InnerT,

        pub static fn builder(): Builder(M) {
            return Builder(M).new();
        }

        pub fn deinit(*_) {
            _.inner.deinit();
        }

        /// Retrieves a connection from the pool.
        pub fn get(*_): GetResT {
            const res = _.inner.checkout();
            match (res) {
                .ok(conn) => return GetResT{ .ok = PooledT.init(&_.inner, conn) },
                .err(e) => return GetResT{ .err = e },
            }
        }

        /// Creates a dedicated connection bypassing the pool.
        pub fn dedicatedConnection(*_): ConnResT {
            return _.inner.connect();
        }

        /// Adds an externally created connection to the pool.
        pub fn add(*_, conn: C): AddErrT? {
            return _.inner.tryPut(conn);
        }

        /// Runs a reap pass at the current monotonic clock.
        pub fn reap(*_) {
            _.inner.reap();
        }

        /// Runs a reap pass at an explicit monotonic timestamp `now_ns`.
        pub fn reapAt(*_, now_ns: i64) {
            _.inner.reapAt(now_ns);
        }

        /// Returns a snapshot of the pool's current state and statistics.
        pub fn state(): State {
            return _.inner.state();
        }

        /// Returns a copy of the pool's configuration.
        pub fn config(): Config {
            return _.inner.config();
        }
    };
}
