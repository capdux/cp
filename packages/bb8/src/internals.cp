// Internal pool queue, connection timestamps, approval accounting, and reaping logic.
// Ported from bb8/src/internals.rs.

const std = @import("std");
import {
    Duration,
    monotonicNs,
    Config,
    QueueStrategy,
    State,
    Statistics,
    AtomicStatistics,
    ErrorSink,
    CustomizeConnection,
} from "./types.cp";

/// Wrapper around a user connection recording its creation timestamp (monotonic ns).
pub fn Conn(comptime C: type): type {
    return struct {
        const Self = @This();
        conn: C,
        birth_ns: i64,

        pub static fn new(conn: C): Self {
            return Self{
                conn: conn,
                birth_ns: monotonicNs(),
            };
        }

        pub static fn newAt(conn: C, birth_ns: i64): Self {
            return Self{
                conn: conn,
                birth_ns: birth_ns,
            };
        }

        /// Returns true if `now_ns - birth_ns >= max_lifetime`.
        pub fn isExpired(now_ns: i64, max_lifetime: Duration): bool {
            return (now_ns - _.birth_ns) >= max_lifetime.toNanos();
        }

        /// Returns the age of this connection in nanoseconds.
        pub fn ageNs(now_ns: i64): i64 {
            if (now_ns >= _.birth_ns) return now_ns - _.birth_ns;
            return 0;
        }
    };
}

/// Wrapper around an idle `Conn(C)` recording when it entered the idle queue.
pub fn IdleConn(comptime C: type): type {
    const ConnT = Conn(C);
    return struct {
        const Self = @This();
        conn: ConnT,
        idle_start_ns: i64,

        pub static fn fromConn(conn: ConnT): Self {
            return Self{
                conn: conn,
                idle_start_ns: monotonicNs(),
            };
        }

        pub static fn fromConnAt(conn: ConnT, idle_start_ns: i64): Self {
            return Self{
                conn: conn,
                idle_start_ns: idle_start_ns,
            };
        }

        pub fn isIdleExpired(now_ns: i64, idle_timeout: Duration): bool {
            return (now_ns - _.idle_start_ns) >= idle_timeout.toNanos();
        }
    };
}

/// Token granting permission to establish one new connection.
pub struct Approval {
    _marker: u8 = 1,
}

/// Iterator yielding a bounded number of `Approval` tokens.
pub struct ApprovalIter {
    num: usize = 0,

    pub static fn init(num: usize): ApprovalIter {
        return ApprovalIter{ num: num };
    }

    pub fn next(*_): Approval? {
        if (_.num == 0) return null;
        _.num -= 1;
        return Approval{};
    }

    pub fn len(): usize {
        return _.num;
    }

    pub fn isEmpty(): bool {
        return _.num == 0;
    }
}

/// Result of reaping idle/expired connections from `PoolInternals`.
pub struct ReapResult {
    pub approvals: ApprovalIter,
    pub closed_idle_timeout: u64,
    pub closed_max_lifetime: u64,
}

/// Lock-protected pool queue and connection count accounting.
pub fn PoolInternals(comptime C: type): type {
    const ConnT = Conn(C);
    const IdleT = IdleConn(C);
    return struct {
        const Self = @This();

        allocator: std.mem.Allocator,
        conns: std.ArrayListUnmanaged(IdleT) = .empty,
        num_conns: u32 = 0,
        pending_conns: u32 = 0,
        in_flight: u32 = 0,

        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self{
                allocator: allocator,
                conns: .empty,
                num_conns: 0,
                pending_conns: 0,
                in_flight: 0,
            };
        }

        pub fn deinit(*_) {
            _.conns.deinit(_.allocator);
            _.num_conns = 0;
            _.pending_conns = 0;
            _.in_flight = 0;
        }

        /// Places a connection into the idle queue according to `strategy`.
        pub fn put(*_, conn: ConnT, approval: Approval?, strategy: QueueStrategy): !void {
            if (approval != null) {
                if (_.pending_conns > 0) _.pending_conns -= 1;
                _.num_conns += 1;
            }
            const idle = IdleT.fromConn(conn);
            match (strategy) {
                .Fifo => {
                    _.conns.append(_.allocator, idle) catch return error.OutOfMemory;
                },
                .Lifo => {
                    _.conns.insert(_.allocator, 0, idle) catch return error.OutOfMemory;
                },
            }
        }

        /// Pops the next idle connection from the front of the queue.
        pub fn popFront(*_): ConnT? {
            if (_.conns.items.len == 0) return null;
            const idle = _.conns.orderedRemove(0);
            return idle.conn;
        }

        /// Records that an approved connection creation failed.
        pub fn connectFailed(*_, _approval: Approval) {
            * = _approval;
            if (_.pending_conns > 0) _.pending_conns -= 1;
        }

        /// Records that `num` connections were dropped and returns replenishment approvals.
        pub fn dropped(*_, num: u32, config: Config): ApprovalIter {
            if (_.num_conns >= num) {
                _.num_conns -= num;
            } else {
                _.num_conns = 0;
            }
            return _.wanted(config);
        }

        /// Computes how many new connections are wanted to reach `min_idle`.
        pub fn wanted(*_, config: Config): ApprovalIter {
            const available: u32 = u32(_.conns.items.len) + _.pending_conns;
            const min_idle: u32 = config.min_idle orelse 0;
            const want: u32 = if (min_idle > available) min_idle - available else 0;
            return _.approvals(config, want);
        }

        /// Grants up to `num` approvals without exceeding `config.max_size`.
        pub fn approvals(*_, config: Config, num: u32): ApprovalIter {
            const current: u32 = _.num_conns + _.pending_conns;
            const room: u32 = if (config.max_size > current) config.max_size - current else 0;
            const granted: u32 = if (num < room) num else room;
            _.pending_conns += granted;
            return ApprovalIter.init(usize(granted));
        }

        /// Reaps idle connections that exceeded `idle_timeout` or `max_lifetime` at `now_ns`.
        pub fn reapAt(*_, config: Config, now_ns: i64): ReapResult {
            let closed_max_lifetime: u64 = 0;
            let closed_idle_timeout: u64 = 0;
            const before: usize = _.conns.items.len;

            let write_idx: usize = 0;
            let read_idx: usize = 0;
            while (read_idx < _.conns.items.len) {
                const entry = _.conns.items[read_idx];
                let keep: bool = true;
                if (idle_to := config.idle_timeout) {
                    if (entry.isIdleExpired(now_ns, idle_to)) {
                        closed_idle_timeout += 1;
                        keep = false;
                    }
                }
                if (max_lt := config.max_lifetime) {
                    if (entry.conn.isExpired(now_ns, max_lt)) {
                        closed_max_lifetime += 1;
                        keep = false;
                    }
                }
                if (keep) {
                    if (write_idx != read_idx) {
                        _.conns.items[write_idx] = entry;
                    }
                    write_idx += 1;
                }
                read_idx += 1;
            }
            _.conns.items.len = write_idx;

            const removed: u32 = u32(before - write_idx);
            const app = _.dropped(removed, config);
            return ReapResult{
                approvals: app,
                closed_idle_timeout: closed_idle_timeout,
                closed_max_lifetime: closed_max_lifetime,
            };
        }

        /// Reaps idle connections using the current monotonic clock.
        pub fn reap(*_, config: Config): ReapResult {
            return _.reapAt(config, monotonicNs());
        }

        /// Returns a `State` snapshot combining current counts and historical statistics.
        pub fn state(statistics: Statistics): State {
            return State{
                connections: _.num_conns,
                idle_connections: u32(_.conns.items.len),
                statistics: statistics,
            };
        }
    };
}

/// Lightweight atomic spin/yield mutex for thread-safe pool state access.
pub struct PoolMutex {
    state: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),

    pub fn lock(*_) {
        while (_.state.cmpxchgWeak(0, 1, .acquire, .monotonic) != null) {
            std.Thread.yield() catch {};
        }
    }

    pub fn unlock(*_) {
        _.state.store(0, .release);
    }
}

/// Lightweight epoch-based condition notification for waiting pool checkouts.
pub struct PoolCond {
    epoch: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),

    pub fn signal(*_) {
        * = _.epoch.fetchAdd(1, .release);
    }

    pub fn timedWait(*_, mutex: *PoolMutex, timeout_ns: u64): !void {
        const start_epoch: u32 = _.epoch.load(.acquire);
        const deadline_ns: i64 = monotonicNs() + i64(timeout_ns);
        mutex.unlock();
        while (_.epoch.load(.acquire) == start_epoch) {
            const now_ns: i64 = monotonicNs();
            if (now_ns >= deadline_ns) {
                mutex.lock();
                return error.Timeout;
            }
            const rem_ns: i64 = deadline_ns - now_ns;
            const sleep_ns: i64 = if (rem_ns > 1000000) 1000000 else rem_ns;
            let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = sleep_ns };
            * = std.os.linux.nanosleep(&ts, null);
        }
        mutex.lock();
    }
}

/// Shared synchronization core for a `Pool(M)`.
pub fn SharedPool(comptime M: type): type {
    const C = M.Connection;
    const E = M.Error;
    const InternalsT = PoolInternals(C);
    const ConnT = Conn(C);
    const SinkT = ErrorSink(E);
    const CustT = CustomizeConnection(C, E);

    return struct {
        const Self = @This();

        config: Config,
        manager: M,
        error_sink: SinkT,
        customizer: CustT,
        mutex: PoolMutex,
        cond: PoolCond,
        internals: InternalsT,
        statistics: AtomicStatistics,

        pub static fn init(
            allocator: std.mem.Allocator,
            config: Config,
            manager: M,
            error_sink: SinkT,
            customizer: CustT,
        ): Self {
            return Self{
                config: config,
                manager: manager,
                error_sink: error_sink,
                customizer: customizer,
                mutex: PoolMutex{},
                cond: PoolCond{},
                internals: InternalsT.init(allocator),
                statistics: AtomicStatistics.init(),
            };
        }

        pub fn deinit(*_) {
            _.mutex.lock();
            _.internals.deinit();
            _.mutex.unlock();
        }

        /// Attempts to insert an externally created connection if capacity remains.
        pub fn tryPut(*_, conn: C): bool {
            _.mutex.lock();
            let app_iter = _.internals.approvals(_.config, 1);
            const maybe_app = app_iter.next();
            if (maybe_app == null) {
                _.mutex.unlock();
                return false;
            }
            const wrapped = ConnT.new(conn);
            _.internals.put(wrapped, maybe_app, _.config.queue_strategy) catch {
                _.internals.connectFailed(maybe_app.?);
                _.mutex.unlock();
                return false;
            };
            _.cond.signal();
            _.mutex.unlock();
            return true;
        }

        /// Runs a reap cycle at `now_ns`, recording reaped statistics and returning approvals.
        pub fn reapAt(*_, now_ns: i64): ApprovalIter {
            _.mutex.lock();
            const res = _.internals.reapAt(_.config, now_ns);
            _.mutex.unlock();
            _.statistics.recordConnectionsReaped(res.closed_idle_timeout, res.closed_max_lifetime);
            return res.approvals;
        }

        /// Runs a reap cycle at the current monotonic clock.
        pub fn reap(*_): ApprovalIter {
            return _.reapAt(monotonicNs());
        }

        /// Forwards an asynchronous/background error to the configured `ErrorSink`.
        pub fn forwardError(err: E) {
            _.error_sink.sink(err);
        }
    };
}
