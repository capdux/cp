// Core PoolInner engine: checkout, validation, retry backoff, put-back, and reaping.
// Ported from bb8/src/inner.rs.

const std = @import("std");
import {
    Duration,
    monotonicNs,
    Config,
    ConnectionState,
    State,
    StatsGetKind,
    StatsKind,
    RunError,
    AddError,
    ErrorSink,
    CustomizeConnection,
} from "./types.cp";
import {
    Conn,
    Approval,
    ApprovalIter,
    SharedPool,
} from "./internals.cp";

/// Result of an internal checkout attempt.
pub fn GetResult(comptime C: type, comptime E: type): type {
    const ConnT = Conn(C);
    const RunErrT = RunError(E);
    return union(enum) {
        ok: ConnT,
        err: RunErrT,
    };
}

/// Result of an internal connection establishment attempt.
pub fn ConnectResult(comptime C: type, comptime E: type): type {
    return union(enum) {
        ok: C,
        err: E,
    };
}

/// Core pool engine managing `SharedPool(M)` and connection lifecycle.
pub fn PoolInner(comptime M: type): type {
    const C = M.Connection;
    const E = M.Error;
    const SharedT = SharedPool(M);
    const ConnT = Conn(C);
    const SinkT = ErrorSink(E);
    const CustT = CustomizeConnection(C, E);
    const RunErrT = RunError(E);
    const AddErrT = AddError(C);
    const GetResT = GetResult(C, E);
    const ConnResT = ConnectResult(C, E);

    return struct {
        const Self = @This();

        allocator: std.mem.Allocator,
        shared: *SharedT,

        pub static fn create(
            allocator: std.mem.Allocator,
            cfg: Config,
            manager: M,
            error_sink: SinkT,
            customizer: CustT,
        ): !Self {
            let ptr = unsafe { allocator.create(SharedT) } catch return error.OutOfMemory;
            ptr.* = SharedT.init(allocator, cfg, manager, error_sink, customizer);
            return Self{
                allocator: allocator,
                shared: ptr,
            };
        }

        pub fn deinit(*_) {
            _.shared.deinit();
            unsafe { _.allocator.destroy(_.shared); }
        }

        /// Establishes the initial `min_idle` connections synchronously.
        pub fn startConnections(*_): E? {
            _.shared.mutex.lock();
            let wanted = _.shared.internals.wanted(_.shared.config);
            _.shared.mutex.unlock();

            while (app := wanted.next()) {
                if (err := _.addConnection(app)) {
                    return err;
                }
            }
            return null;
        }

        /// Replenishes approved connections, forwarding errors to the error sink.
        pub fn replenishApprovals(*_, approvals_in: ApprovalIter) {
            let approvals = ApprovalIter.init(approvals_in.len());
            while (app := approvals.next()) {
                if (err := _.addConnection(app)) {
                    _.shared.forwardError(err);
                }
            }
        }

        /// Runs `onAcquire` customizer if configured.
        pub fn onAcquireConnection(*_, conn: *C): E? {
            return _.shared.customizer.onAcquire(conn);
        }

        /// Establishes a single dedicated connection bypassing the pool.
        pub fn connect(*_): ConnResT {
            const res = _.shared.manager.connect();
            match (res) {
                .ok(conn_val) => {
                    let c = conn_val;
                    if (err := _.onAcquireConnection(&c)) {
                        return ConnResT{ .err = err };
                    }
                    return ConnResT{ .ok = c };
                },
                .err(e) => return ConnResT{ .err = e },
            }
        }

        /// Creates one approved connection with exponential backoff retry on failure.
        pub fn addConnection(*_, approval: Approval): E? {
            const start_ns: i64 = monotonicNs();
            const timeout_ns: i64 = _.shared.config.connection_timeout.toNanos();
            let delay_ms: u64 = 0;

            while (true) {
                const res = _.connect();
                match (res) {
                    .ok(conn_val) => {
                        const wrapped = ConnT.new(conn_val);
                        _.shared.mutex.lock();
                        _.shared.internals.put(wrapped, approval, _.shared.config.queue_strategy) catch {
                            _.shared.internals.connectFailed(approval);
                            _.shared.mutex.unlock();
                            return null;
                        };
                        _.shared.cond.signal();
                        _.shared.mutex.unlock();
                        _.shared.statistics.record(StatsKind.Created);
                        return null;
                    },
                    .err(e) => {
                        const elapsed_ns: i64 = monotonicNs() - start_ns;
                        if (!_.shared.config.retry_connection || elapsed_ns > timeout_ns) {
                            _.shared.mutex.lock();
                            _.shared.internals.connectFailed(approval);
                            _.shared.mutex.unlock();
                            return e;
                        }
                        _.shared.forwardError(e);
                        delay_ms = if (delay_ms < 200) 200 else delay_ms * 2;
                        const half_timeout_ms: u64 = u64(@divTrunc(timeout_ns, 2000000));
                        if (half_timeout_ms > 0 && delay_ms > half_timeout_ms) {
                            delay_ms = half_timeout_ms;
                        }
                        let ts: std.os.linux.timespec = .{
                            .sec = i64(delay_ms / 1000),
                            .nsec = i64((delay_ms % 1000) * 1000000),
                        };
                        * = std.os.linux.nanosleep(&ts, null);
                    },
                }
            }
        }

        /// Checks out a connection from the pool, creating/validating or waiting up to `connection_timeout`.
        pub fn checkout(*_): GetResT {
            _.shared.statistics.recordGetStarted();

            const deadline_ns: i64 = monotonicNs() + _.shared.config.connection_timeout.toNanos();
            let kind: StatsGetKind = StatsGetKind.Direct;
            let wait_start_ns: i64? = null;

            _.shared.mutex.lock();
            _.shared.internals.in_flight += 1;
            _.shared.mutex.unlock();

            defer {
                _.shared.mutex.lock();
                if (_.shared.internals.in_flight > 0) _.shared.internals.in_flight -= 1;
                _.shared.mutex.unlock();
            }

            while (true) {
                _.shared.mutex.lock();
                const maybe_conn = _.shared.internals.popFront();
                if (conn_val := maybe_conn) {
                    const wanted = _.shared.internals.wanted(_.shared.config);
                    _.shared.mutex.unlock();

                    _.replenishApprovals(wanted);

                    if (!_.shared.config.test_on_check_out) {
                        _.shared.statistics.recordGet(kind, wait_start_ns);
                        return GetResT{ .ok = conn_val };
                    }

                    let checked = conn_val;
                    if (val_err := _.shared.manager.isValid(&checked.conn)) {
                        _.shared.statistics.record(StatsKind.ClosedInvalid);
                        _.shared.forwardError(val_err);
                        _.putBack(checked, ConnectionState.Invalid);
                        continue;
                    }

                    _.shared.statistics.recordGet(kind, wait_start_ns);
                    return GetResT{ .ok = checked };
                }

                // No idle connection available: check if we can approve creating a new one.
                const can_approve: u32 = if (_.shared.internals.in_flight > _.shared.internals.pending_conns) 1 else 0;
                let approvals = _.shared.internals.approvals(_.shared.config, can_approve);
                if (!approvals.isEmpty()) {
                    _.shared.mutex.unlock();
                    _.replenishApprovals(approvals);
                    continue;
                }

                // Pool is at max capacity; wait on condition variable until timeout.
                const now_ns: i64 = monotonicNs();
                if (now_ns >= deadline_ns) {
                    _.shared.mutex.unlock();
                    kind = StatsGetKind.TimedOut;
                    _.shared.statistics.recordGet(kind, wait_start_ns);
                    return GetResT{ .err = RunErrT.timedOut() };
                }

                if (wait_start_ns == null) {
                    wait_start_ns = now_ns;
                    kind = StatsGetKind.Waited;
                }

                const rem_ns: u64 = u64(deadline_ns - now_ns);
                _.shared.cond.timedWait(&_.shared.mutex, rem_ns) catch {
                    _.shared.mutex.unlock();
                    kind = StatsGetKind.TimedOut;
                    _.shared.statistics.recordGet(kind, wait_start_ns);
                    return GetResT{ .err = RunErrT.timedOut() };
                };
                _.shared.mutex.unlock();
            }
        }

        /// Returns a checked-out connection back to the pool, or drops & replenishes it if broken/expired/invalid.
        pub fn putBack(*_, conn_in: ConnT, state_in: ConnectionState) {
            if (state_in == ConnectionState.Extracted) return;

            let conn = conn_in;
            const is_broken: bool = _.shared.manager.hasBroken(&conn.conn);
            let is_expired: bool = false;
            if (ml := _.shared.config.max_lifetime) {
                is_expired = conn.isExpired(monotonicNs(), ml);
            }

            _.shared.mutex.lock();
            if (state_in == ConnectionState.Present && !is_broken && !is_expired) {
                _.shared.internals.put(conn, null, _.shared.config.queue_strategy) catch {
                    const app = _.shared.internals.dropped(1, _.shared.config);
                    _.shared.cond.signal();
                    _.shared.mutex.unlock();
                    _.replenishApprovals(app);
                    return;
                };
                _.shared.cond.signal();
                _.shared.mutex.unlock();
                return;
            }

            if (is_broken) {
                _.shared.statistics.record(StatsKind.ClosedBroken);
            } else if (is_expired) {
                _.shared.statistics.recordConnectionsReaped(0, 1);
            }

            const approvals = _.shared.internals.dropped(1, _.shared.config);
            _.shared.cond.signal();
            _.shared.mutex.unlock();
            _.replenishApprovals(approvals);
        }

        /// Adds an external connection to the pool if not broken and capacity exists.
        pub fn tryPut(*_, conn_in: C): AddErrT? {
            let conn = conn_in;
            if (_.shared.manager.hasBroken(&conn)) {
                return AddErrT{ .broken = conn };
            }
            if (!_.shared.tryPut(conn)) {
                return AddErrT{ .no_capacity = conn };
            }
            return null;
        }

        /// Runs a reap cycle at `now_ns` and replenishes up to `min_idle`.
        pub fn reapAt(*_, now_ns: i64) {
            const approvals = _.shared.reapAt(now_ns);
            _.replenishApprovals(approvals);
        }

        /// Runs a reap cycle at the current monotonic clock.
        pub fn reap(*_) {
            _.reapAt(monotonicNs());
        }

        /// Returns a snapshot of current pool counts and statistics.
        pub fn state(): State {
            _.shared.mutex.lock();
            const st = _.shared.internals.state(_.shared.statistics.snapshot());
            _.shared.mutex.unlock();
            return st;
        }

        /// Returns a copy of the pool configuration.
        pub fn config(): Config {
            return _.shared.config;
        }
    };
}
