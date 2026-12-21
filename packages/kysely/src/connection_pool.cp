// Connection Providers, ControlledConnection, RuntimeDriver, ConnectionPool, AbortController,
// Deferred state, and QueryMetrics for kysely.
// Mirrors upstream kysely/dist/driver/{connection-provider,default-connection-provider,
// single-connection-provider,runtime-driver}.js and dist/util/{abort,deferred,
// provide-controlled-connection,performance-now}.js.

import { strEq } from "cap:ascii";
import {
    SqlValue,
    SqlRow,
    QueryResult,
} from "./operation_nodes_core.cp";
import { CompiledQuery } from "./query_compiler.cp";
import { Dialect } from "./dialects.cp";
import {
    MemoryConnection,
    MemoryDriver,
    TransactionSettings,
} from "./kysely.cp";
const std = @import("std");

// ============================================================================
// AbortSignal & AbortController (dist/util/abort.js)
// ============================================================================

pub err AbortError {
    Aborted,
    Timeout,
}

pub struct AbortSignal {
    aborted: bool = false,
    reason: string = "",

    static fn create(): AbortSignal {
        return AbortSignal{ aborted: false, reason: "" };
    }

    fn isAborted(): bool {
        return _.aborted;
    }

    fn throwIfAborted()! {
        if (_.aborted) return err.Aborted;
    }
}

pub struct AbortController {
    signal: AbortSignal = AbortSignal.create(),

    static fn create(): AbortController {
        return AbortController{ signal: AbortSignal.create() };
    }

    fn abort(*_, reason: string) {
        _.signal.aborted = true;
        _.signal.reason = reason;
    }

    fn isAborted(): bool {
        return _.signal.aborted;
    }

    fn getSignal(): AbortSignal {
        return _.signal;
    }
}

// ============================================================================
// Deferred State Container (dist/util/deferred.js)
// ============================================================================

pub enum DeferredState {
    Pending,
    Resolved,
    Rejected,
}

pub struct DeferredResult {
    state: DeferredState = .Pending,
    value: QueryResult? = null,
    error_message: string? = null,

    static fn create(): DeferredResult {
        return DeferredResult{};
    }

    fn resolve(*_, res: QueryResult) {
        if (_.state != .Pending) return;
        _.state = .Resolved;
        _.value = res;
    }

    fn reject(*_, msg: string) {
        if (_.state != .Pending) return;
        _.state = .Rejected;
        _.error_message = msg;
    }

    fn isPending(): bool {
        return _.state == .Pending;
    }

    fn isResolved(): bool {
        return _.state == .Resolved;
    }

    fn isRejected(): bool {
        return _.state == .Rejected;
    }
}

// ============================================================================
// ConnectionPool & PoolStats
// ============================================================================

pub err PoolError {
    PoolExhausted,
    PoolDestroyed,
    InvalidConnectionId,
    ConnectionNotCheckedOut,
}

pub struct PoolConfig {
    min_connections: usize = 1,
    max_connections: usize = 10,
    idle_timeout_ms: u64 = 30000,
    acquire_timeout_ms: u64 = 10000,
    validate_on_acquire: bool = true,
}

pub struct PoolSlot {
    id: usize,
    in_use: bool = false,
    in_transaction: bool = false,
    query_count: u64 = 0,
    conn: MemoryConnection,
}

pub struct PoolStats {
    total_connections: usize = 0,
    active_connections: usize = 0,
    idle_connections: usize = 0,
    total_acquires: u64 = 0,
    total_releases: u64 = 0,
    total_queries: u64 = 0,
}

pub struct ConnectionPool {
    allocator: std.mem.Allocator,
    config: PoolConfig,
    slots: std.ArrayListUnmanaged(PoolSlot) = .empty,
    total_acquires: u64 = 0,
    total_releases: u64 = 0,
    destroyed: bool = false,

    static fn init(allocator: std.mem.Allocator, config: PoolConfig): ConnectionPool! {
        let pool = ConnectionPool{
            allocator: allocator,
            config: config,
        };
        let i: usize = 0;
        while (i < config.min_connections && i < config.max_connections) : (i += 1) {
            try pool.slots.append(allocator, PoolSlot{
                id: i,
                in_use: false,
                in_transaction: false,
                query_count: 0,
                conn: MemoryConnection.init(allocator),
            });
        }
        return pool;
    }

    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            _.slots.items[i].conn.deinit();
        }
        _.slots.deinit(_.allocator);
        _.destroyed = true;
    }

    fn acquire(*_): usize! {
        if (_.destroyed) return err.PoolDestroyed;
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            if (!_.slots.items[i].in_use) {
                _.slots.items[i].in_use = true;
                _.total_acquires += 1;
                return _.slots.items[i].id;
            }
        }
        if (_.slots.items.len < _.config.max_connections) {
            const new_id = _.slots.items.len;
            try _.slots.append(_.allocator, PoolSlot{
                id: new_id,
                in_use: true,
                in_transaction: false,
                query_count: 0,
                conn: MemoryConnection.init(_.allocator),
            });
            _.total_acquires += 1;
            return new_id;
        }
        return err.PoolExhausted;
    }

    fn release(*_, conn_id: usize)! {
        if (conn_id >= _.slots.items.len) return err.InvalidConnectionId;
        if (!_.slots.items[conn_id].in_use) return err.ConnectionNotCheckedOut;
        _.slots.items[conn_id].in_use = false;
        _.slots.items[conn_id].in_transaction = false;
        _.total_releases += 1;
    }

    fn executeOn(*_, conn_id: usize, compiled: CompiledQuery): QueryResult! {
        if (_.destroyed) return err.PoolDestroyed;
        if (conn_id >= _.slots.items.len) return err.InvalidConnectionId;
        if (!_.slots.items[conn_id].in_use) return err.ConnectionNotCheckedOut;
        const res = try _.slots.items[conn_id].conn.executeQuery(compiled);
        _.slots.items[conn_id].query_count += 1;
        return res;
    }

    fn stats(): PoolStats {
        let active: usize = 0;
        let total_q: u64 = 0;
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            if (_.slots.items[i].in_use) active += 1;
            total_q += _.slots.items[i].query_count;
        }
        return PoolStats{
            total_connections: _.slots.items.len,
            active_connections: active,
            idle_connections: _.slots.items.len - active,
            total_acquires: _.total_acquires,
            total_releases: _.total_releases,
            total_queries: total_q,
        };
    }

    fn destroy(*_) {
        _.destroyed = true;
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            _.slots.items[i].conn.destroyed = true;
            _.slots.items[i].in_use = false;
        }
    }
}

// ============================================================================
// Connection Providers & ControlledConnection
// ============================================================================

pub struct DefaultConnectionProvider {
    pool: *ConnectionPool,

    static fn create(pool: *ConnectionPool): DefaultConnectionProvider {
        return DefaultConnectionProvider{ pool: pool };
    }

    fn provideConnection(*_, compiled: CompiledQuery): QueryResult! {
        const cid = try _.pool.acquire();
        defer _.pool.release(cid) catch {};
        return try _.pool.executeOn(cid, compiled);
    }
}

pub struct SingleConnectionProvider {
    conn: *MemoryConnection,

    static fn create(conn: *MemoryConnection): SingleConnectionProvider {
        return SingleConnectionProvider{ conn: conn };
    }

    fn provideConnection(*_, compiled: CompiledQuery): QueryResult! {
        return try _.conn.executeQuery(compiled);
    }
}

pub struct ControlledConnection {
    pool: *ConnectionPool,
    conn_id: usize,
    released: bool = false,

    static fn acquire(pool: *ConnectionPool): ControlledConnection! {
        const cid = try pool.acquire();
        return ControlledConnection{
            pool: pool,
            conn_id: cid,
            released: false,
        };
    }

    fn executeQuery(*_, compiled: CompiledQuery): QueryResult! {
        if (_.released) return err.ConnectionNotCheckedOut;
        return try _.pool.executeOn(_.conn_id, compiled);
    }

    fn release(*_)! {
        if (_.released) return;
        try _.pool.release(_.conn_id);
        _.released = true;
    }
}

// ============================================================================
// RuntimeDriver (dist/driver/runtime-driver.js)
// ============================================================================

pub struct RuntimeDriver {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    pool: ConnectionPool,
    initialized: bool = false,

    static fn init(allocator: std.mem.Allocator, dialect: Dialect, pool_cfg: PoolConfig): RuntimeDriver! {
        return RuntimeDriver{
            allocator: allocator,
            dialect: dialect,
            pool: try ConnectionPool.init(allocator, pool_cfg),
            initialized: false,
        };
    }

    fn deinit(*_) {
        _.pool.deinit();
    }

    fn ensureInitialized(*_)! {
        if (!_.initialized) {
            _.initialized = true;
        }
    }

    fn acquireControlled(*_): ControlledConnection! {
        try _.ensureInitialized();
        return try ControlledConnection.acquire(&_.pool);
    }

    fn execute(*_, compiled: CompiledQuery): QueryResult! {
        try _.ensureInitialized();
        let prov = DefaultConnectionProvider.create(&_.pool);
        return try prov.provideConnection(compiled);
    }

    fn destroy(*_) {
        _.pool.destroy();
    }
}

// ============================================================================
// QueryMetrics — Execution Telemetry & Slow Query Diagnostics
// ============================================================================

pub struct SlowQueryRecord {
    sql: string,
    duration_ms: f64,
    param_count: usize,
}

pub struct QueryMetrics {
    allocator: std.mem.Allocator,
    total_queries: u64 = 0,
    failed_queries: u64 = 0,
    total_duration_ms: f64 = 0.0,
    max_duration_ms: f64 = 0.0,
    slow_threshold_ms: f64 = 100.0,
    slow_queries: std.ArrayListUnmanaged(SlowQueryRecord) = .empty,

    static fn init(allocator: std.mem.Allocator, slow_threshold_ms: f64): QueryMetrics {
        return QueryMetrics{
            allocator: allocator,
            slow_threshold_ms: slow_threshold_ms,
        };
    }

    fn deinit(*_) {
        _.slow_queries.deinit(_.allocator);
    }

    fn recordSuccess(*_, compiled: CompiledQuery, duration_ms: f64)! {
        _.total_queries += 1;
        _.total_duration_ms += duration_ms;
        if (duration_ms > _.max_duration_ms) {
            _.max_duration_ms = duration_ms;
        }
        if (duration_ms >= _.slow_threshold_ms) {
            try _.slow_queries.append(_.allocator, SlowQueryRecord{
                sql: try unsafe { _.allocator.dupe(u8, compiled.sql) },
                duration_ms: duration_ms,
                param_count: compiled.parameters.len,
            });
        }
    }

    fn recordFailure(*_, duration_ms: f64) {
        _.total_queries += 1;
        _.failed_queries += 1;
        _.total_duration_ms += duration_ms;
    }

    fn averageDurationMs(): f64 {
        if (_.total_queries == 0) return 0.0;
        const n: f64 = @floatFromInt(_.total_queries);
        return _.total_duration_ms / n;
    }

    fn errorRate(): f64 {
        if (_.total_queries == 0) return 0.0;
        const f: f64 = @floatFromInt(_.failed_queries);
        const t: f64 = @floatFromInt(_.total_queries);
        return f / t;
    }

    fn slowQueryCount(): usize {
        return _.slow_queries.items.len;
    }

    fn reset(*_) {
        _.total_queries = 0;
        _.failed_queries = 0;
        _.total_duration_ms = 0.0;
        _.max_duration_ms = 0.0;
        _.slow_queries.clearRetainingCapacity();
    }
}
