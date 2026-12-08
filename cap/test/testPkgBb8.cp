// Comprehensive tests for packages/bb8 (crates.io/bb8@0.9.1)
const std = @import("std");
import {
    Duration,
    monotonicNs,
    Pool,
    Builder,
    Config,
    State,
    Statistics,
    QueueStrategy,
    RunError,
    AddError,
    ErrorSink,
    CustomizeConnection,
    Conn,
    ConnectResult,
} from "../../packages/bb8/src/index.cp";

struct FakeConn {
    id: u32,
    broken: bool = false,
    valid: bool = true,
    customized: bool = false,
}

enum FakeErr {
    ConnectFailed,
    InvalidConn,
    CustomizeFailed,
}

struct FakeManager {
    pub const Connection = FakeConn;
    pub const Error = FakeErr;

    next_id: std.atomic.Value(u32) = std.atomic.Value(u32).init(1),
    fail_connect: bool = false,

    pub fn connect(*_): ConnectResult(FakeConn, FakeErr) {
        const Res = ConnectResult(FakeConn, FakeErr);
        if (_.fail_connect) {
            return Res{ .err = FakeErr.ConnectFailed };
        }
        const id: u32 = _.next_id.fetchAdd(1, .monotonic);
        return Res{ .ok = FakeConn{ id: id, broken: false, valid: true, customized: false } };
    }

    pub fn isValid(*_, conn: *FakeConn): FakeErr? {
        if (!conn.valid) return FakeErr.InvalidConn;
        return null;
    }

    pub fn hasBroken(*_, conn: *FakeConn): bool {
        return conn.broken;
    }
}

let g_sink_count: u32 = 0;
fn onPoolErr(e: FakeErr) {
    * = e;
    g_sink_count += 1;
}

fn customizeConn(conn: *FakeConn): FakeErr? {
    conn.customized = true;
    return null;
}

fn expectEqU32(actual: u32, expected: u32): !void {
    if (actual != expected) {
        std.debug.print("FAIL u32: expected {d}, got {d}\n", .{ expected, actual });
        return error.TestExpectedEqual;
    }
}

fn expectEqU64(actual: u64, expected: u64): !void {
    if (actual != expected) {
        std.debug.print("FAIL u64: expected {d}, got {d}\n", .{ expected, actual });
        return error.TestExpectedEqual;
    }
}

fn testFifoLifoAndMinIdle(alloc: std.mem.Allocator): !void {
    const PoolT = Pool(FakeManager);
    const CustT = CustomizeConnection(FakeConn, FakeErr);
    const SinkT = ErrorSink(FakeErr);

    let b = PoolT.builder()
        .maxSize(2)
        .minIdle(2)
        .queueStrategy(QueueStrategy.Fifo)
        .connectionCustomizer(CustT.fromFn(customizeConn))
        .errorSink(SinkT.fromFn(onPoolErr));

    const build_res = try b.build(alloc, FakeManager{});
    let pool = match (build_res) {
        .ok(p) => p,
        .err => return error.TestUnexpectedResult,
    };
    defer pool.deinit();

    const st0 = pool.state();
    try expectEqU32(st0.connections, 2);
    try expectEqU32(st0.idle_connections, 2);
    try expectEqU64(st0.statistics.connections_created, 2);

    // Checkout 2 connections (FIFO order: id 1 then id 2)
    let c1 = match (pool.get()) {
        .ok(c) => c,
        .err => return error.TestUnexpectedResult,
    };
    let c2 = match (pool.get()) {
        .ok(c) => c,
        .err => return error.TestUnexpectedResult,
    };
    try expectEqU32(c1.get().id, 1);
    try expectEqU32(c2.get().id, 2);
    if (!c1.get().customized || !c2.get().customized) return error.TestUnexpectedResult;

    // Return c2 then c1 -> FIFO queue has [2, 1]
    c2.release();
    c1.release();

    let next_c = match (pool.get()) {
        .ok(c) => c,
        .err => return error.TestUnexpectedResult,
    };
    try expectEqU32(next_c.get().id, 2);
    next_c.release();

    // Test LIFO strategy
    let b_lifo = PoolT.builder()
        .maxSize(3)
        .minIdle(2)
        .queueStrategy(QueueStrategy.Lifo);
    let lifo_pool = match (try b_lifo.build(alloc, FakeManager{})) {
        .ok(p) => p,
        .err => return error.TestUnexpectedResult,
    };
    defer lifo_pool.deinit();

    let l1 = match (lifo_pool.get()) { .ok(c) => c, .err => return error.TestUnexpectedResult };
    let l2 = match (lifo_pool.get()) { .ok(c) => c, .err => return error.TestUnexpectedResult };
    const id1 = l1.get().id;
    const id2 = l2.get().id;
    l1.release();
    l2.release();
    // LIFO returns most recently released (id2)
    let l3 = match (lifo_pool.get()) { .ok(c) => c, .err => return error.TestUnexpectedResult };
    try expectEqU32(l3.get().id, id2);
    * = id1;
    l3.release();
}

fn testBrokenInvalidAddAndReap(alloc: std.mem.Allocator): !void {
    const PoolT = Pool(FakeManager);
    g_sink_count = 0;

    let b = PoolT.builder()
        .maxSize(2)
        .minIdle(1)
        .idleTimeout(Duration.fromMillis(50))
        .maxLifetime(Duration.fromMillis(100))
        .connectionTimeout(Duration.fromMillis(30))
        .errorSink(ErrorSink(FakeErr).fromFn(onPoolErr));

    let pool = match (try b.build(alloc, FakeManager{})) {
        .ok(p) => p,
        .err => return error.TestUnexpectedResult,
    };
    defer pool.deinit();

    // Mark connection broken on return -> closed_broken incremented & replenished
    let c1 = match (pool.get()) { .ok(c) => c, .err => return error.TestUnexpectedResult };
    c1.getMut().broken = true;
    c1.release();

    const st_broken = pool.state();
    try expectEqU64(st_broken.statistics.connections_closed_broken, 1);
    try expectEqU32(st_broken.connections, 1);

    // Add external connection: broken rejected, valid accepted, excess rejected
    const broken_add = pool.add(FakeConn{ id: 99, broken: true });
    if (broken_add == null || !broken_add.?.isBroken()) return error.TestUnexpectedResult;

    const ok_add = pool.add(FakeConn{ id: 100, broken: false });
    if (ok_add != null) return error.TestUnexpectedResult;
    try expectEqU32(pool.state().connections, 2);

    const cap_add = pool.add(FakeConn{ id: 101, broken: false });
    if (cap_add == null || !cap_add.?.isNoCapacity()) return error.TestUnexpectedResult;

    // Dedicated connection bypasses pool
    const ded = pool.dedicatedConnection();
    match (ded) {
        .ok(dc) => { if (dc.id == 0) return error.TestUnexpectedResult; },
        .err => return error.TestUnexpectedResult,
    }

    // Reap at future timestamp (+200ms): both idle connections expire & min_idle=1 replenished
    const future_ns: i64 = monotonicNs() + Duration.fromMillis(200).toNanos();
    pool.reapAt(future_ns);
    const st_reaped = pool.state();
    if (st_reaped.statistics.connections_closed_idle_timeout == 0) return error.TestUnexpectedResult;
    try expectEqU32(st_reaped.connections, 1);
}

fn testTimeoutWhenExhausted(alloc: std.mem.Allocator): !void {
    const PoolT = Pool(FakeManager);
    let b = PoolT.builder()
        .maxSize(1)
        .minIdle(1)
        .connectionTimeout(Duration.fromMillis(15));

    let pool = match (try b.build(alloc, FakeManager{})) {
        .ok(p) => p,
        .err => return error.TestUnexpectedResult,
    };
    defer pool.deinit();

    let held = match (pool.get()) { .ok(c) => c, .err => return error.TestUnexpectedResult };
    defer held.release();

    // Second get must time out
    const timed = pool.get();
    match (timed) {
        .ok => return error.TestUnexpectedResult,
        .err(e) => {
            if (!e.isTimedOut()) return error.TestUnexpectedResult;
        },
    }
    try expectEqU64(pool.state().statistics.get_timed_out, 1);
}

fn testConnExpiryAndConfigValidation(): !void {
    const ConnT = Conn(u32);
    const t0: i64 = 1000000;
    const c = ConnT.newAt(7, t0);
    if (c.isExpired(t0, Duration.fromNanos(1))) return error.TestUnexpectedResult;
    if (!c.isExpired(t0 + 10, Duration.fromNanos(5))) return error.TestUnexpectedResult;

    let bad_cfg = Config.defaults();
    bad_cfg.max_size = 0;
    let failed: bool = false;
    bad_cfg.validate() catch { failed = true; };
    if (!failed) return error.TestUnexpectedResult;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testFifoLifoAndMinIdle(alloc);
    try testBrokenInvalidAddAndReap(alloc);
    try testTimeoutWhenExhausted(alloc);
    try testConnExpiryAndConfigValidation();
    std.debug.print("testPkgBb8: ALL TESTS PASSED\n", .{});
}
