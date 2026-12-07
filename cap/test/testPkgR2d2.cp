// cap/test/testPkgR2d2.cp — Tests for r2d2 generic connection pool package
const std = @import("std");
import { test, expect } from "cap:test";
import { Duration } from "cap:time/clock";
import {
    Pool,
    Error,
    State,
    Extensions,
    EventHandler,
    AcquireEvent,
    ReleaseEvent,
    CheckoutEvent,
    CheckinEvent,
    TimeoutEvent,
} from "r2d2";

const FakeConn = struct {
    id: u32,
    broken: bool = false,
    valid: bool = true,
};

const FakeError = error{ ConnectErr, InvalidConn };

const FakeManager = struct {
    pub const Connection = FakeConn;
    pub const Error = FakeError;

    next_id: u32 = 1,

    pub fn connect(*_): FakeError!FakeConn {
        const id = _.next_id;
        _.next_id += 1;
        return FakeConn{ .id = id, .broken = false, .valid = true };
    }

    pub fn isValid(*_, conn: *FakeConn): FakeError!void {
        if (!conn.valid) return FakeError.InvalidConn;
    }

    pub fn hasBroken(*_, conn: *FakeConn): bool {
        return conn.broken;
    }
};

const EventCounters = struct {
    acquires: u32 = 0,
    releases: u32 = 0,
    checkouts: u32 = 0,
    checkins: u32 = 0,
    timeouts: u32 = 0,
};

fn onAcquireCb(ctx: (*anyopaque)?, _ev: AcquireEvent) {
    * = _ev;
    let c: *EventCounters = unsafe { @ptrCast(@alignCast(ctx.?)) };
    c.acquires += 1;
}

fn onReleaseCb(ctx: (*anyopaque)?, _ev: ReleaseEvent) {
    * = _ev;
    let c: *EventCounters = unsafe { @ptrCast(@alignCast(ctx.?)) };
    c.releases += 1;
}

fn onCheckoutCb(ctx: (*anyopaque)?, _ev: CheckoutEvent) {
    * = _ev;
    let c: *EventCounters = unsafe { @ptrCast(@alignCast(ctx.?)) };
    c.checkouts += 1;
}

fn onCheckinCb(ctx: (*anyopaque)?, _ev: CheckinEvent) {
    * = _ev;
    let c: *EventCounters = unsafe { @ptrCast(@alignCast(ctx.?)) };
    c.checkins += 1;
}

fn onTimeoutCb(ctx: (*anyopaque)?, _ev: TimeoutEvent) {
    * = _ev;
    let c: *EventCounters = unsafe { @ptrCast(@alignCast(ctx.?)) };
    c.timeouts += 1;
}

test("r2d2: Pool builder, checkout, checkin, broken eviction, and events", () => {
    const alloc = std.heap.page_allocator;
    let counters = EventCounters{};
    const eh = EventHandler{
        .ctx = unsafe { @ptrCast(&counters) },
        .on_acquire = onAcquireCb,
        .on_release = onReleaseCb,
        .on_checkout = onCheckoutCb,
        .on_checkin = onCheckinCb,
        .on_timeout = onTimeoutCb,
    };

    let b = Pool(FakeManager).builder();
    * = b.maxSize(2);
    * = b.minIdle(1);
    * = b.connectionTimeout(Duration.fromMillis(50));
    * = b.eventHandler(eh);

    let pool = try b.build(alloc, FakeManager{});
    defer pool.deinit();

    expect(pool.maxSize() == 2).toBe(true);
    expect(pool.state().connections == 1).toBe(true);
    expect(pool.state().idle_connections == 1).toBe(true);
    expect(counters.acquires == 1).toBe(true);

    let c1 = try pool.get();
    let c2 = try pool.get();
    expect(pool.state().connections == 2).toBe(true);
    expect(pool.state().idle_connections == 0).toBe(true);
    expect(counters.checkouts == 2).toBe(true);

    // Pool is exhausted; tryGet should return null and getTimeout should time out
    expect(pool.tryGet() == null).toBe(true);
    let got_err = false;
    * = pool.getTimeout(Duration.fromMillis(15)) catch {
        got_err = true;
    };
    expect(got_err).toBe(true);
    expect(counters.timeouts == 1).toBe(true);

    // Attach per-connection extension metadata
    * = try c1.extensionsMut().insert(u32, 4242);
    expect(c1.extensions().get(u32).?.* == 4242).toBe(true);

    // Return c1 healthy and c2 broken
    c1.release();
    expect(pool.state().idle_connections == 1).toBe(true);
    c2.getMut().broken = true;
    c2.release();
    expect(pool.state().connections == 1).toBe(true);
    expect(counters.releases == 1).toBe(true);
    expect(counters.checkins == 2).toBe(true);
});

test("r2d2: Extensions map and Error descriptions", () => {
    const alloc = std.heap.page_allocator;
    let ext = Extensions.init(alloc);
    defer ext.deinit();

    expect(ext.isEmpty()).toBe(true);
    expect((try ext.insert(i64, 100)) == null).toBe(true);
    expect(ext.len() == 1).toBe(true);
    expect(ext.get(i64).?.* == 100).toBe(true);

    const prev = try ext.insert(i64, 200);
    expect(prev.? == 100).toBe(true);
    expect(ext.get(i64).?.* == 200).toBe(true);

    const removed = ext.remove(i64);
    expect(removed.? == 200).toBe(true);
    expect(ext.isEmpty()).toBe(true);

    const e = Error.timedOut("pool busy");
    expect(std.mem.eql(u8, e.description(), "timed out waiting for connection")).toBe(true);
    expect(std.mem.eql(u8, e.detail().?, "pool busy")).toBe(true);
});
