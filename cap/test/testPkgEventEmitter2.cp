// Tests for eventemitter2 (npm/eventemitter2@6.4.9)
const std = @import("std");
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import {
    EventEmitter2,
    EmitterOptions,
    EventPayload,
    AsyncOutcome,
    EmitterError,
    WaitForOptions,
    EventMapping,
    matchPattern,
    onceEvent,
} from "eventemitter2";

struct LogState {
    count: usize = 0,
    sum: i64 = 0,
    order: [16]i64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    last_event: []const u8 = "",
}

fn onRecordFirst(ctx: (*anyopaque)?, event: []const u8, payload: EventPayload) {
    let st: *LogState = unsafe { @ptrCast(@alignCast(ctx.?)) };
    if (st.count < st.order.len) st.order[st.count] = 1;
    st.count += 1;
    st.sum += payload.asInt() orelse 0;
    st.last_event = event;
}

fn onRecordSecond(ctx: (*anyopaque)?, event: []const u8, payload: EventPayload) {
    let st: *LogState = unsafe { @ptrCast(@alignCast(ctx.?)) };
    if (st.count < st.order.len) st.order[st.count] = 2;
    st.count += 1;
    st.sum += (payload.asInt() orelse 0) * 10;
    st.last_event = event;
}

fn onAnyCounter(ctx: (*anyopaque)?, event: []const u8, _: EventPayload) {
    let st: *LogState = unsafe { @ptrCast(@alignCast(ctx.?)) };
    st.count += 1;
    st.last_event = event;
}

fn onAsyncDouble(_: (*anyopaque)?, _: []const u8, payload: EventPayload): AsyncOutcome {
    const v = payload.asInt() orelse 0;
    return AsyncOutcome { .ok = EventPayload.fromInt(v * 2) };
}

fn onAsyncFail(_: (*anyopaque)?, _: []const u8, _: EventPayload): AsyncOutcome {
    return AsyncOutcome { .err = "async failure" };
}

fn filterGtTen(_: (*anyopaque)?, _: []const u8, payload: EventPayload): bool {
    const v = payload.asInt() orelse 0;
    return v > 10;
}

test("eventemitter2: on, prependListener, once, many, off, onAny, offAny", () => {
    const alloc = std.testing.allocator;
    let ee = try EventEmitter2.init(alloc, EmitterOptions {});
    defer ee.deinit();

    let st = LogState {};
    * = try ee.on("ping", onRecordSecond, unsafe { @ptrCast(&st) });
    * = try ee.prependListener("ping", onRecordFirst, unsafe { @ptrCast(&st) });

    expect(try ee.listenerCount("ping")).toBe(2);
    expect(try ee.emit("ping", EventPayload.fromInt(3))).toBe(true);
    // prependListener ran first (1), then second (2): sum = 3 + 30 = 33
    expect(st.count).toBe(2);
    expect(st.order[0]).toBe(1);
    expect(st.order[1]).toBe(2);
    expect(st.sum).toBe(33);

    // off removes specific listener
    expect(try ee.off("ping", onRecordSecond)).toBe(true);
    expect(try ee.listenerCount("ping")).toBe(1);

    // once fires only once
    let once_st = LogState {};
    * = try ee.once("boot", onRecordFirst, unsafe { @ptrCast(&once_st) });
    expect(try ee.emit("boot", EventPayload.fromInt(5))).toBe(true);
    expect(try ee.emit("boot", EventPayload.fromInt(5))).toBe(false);
    expect(once_st.count).toBe(1);

    // many fires exactly TTL times
    let many_st = LogState {};
    * = try ee.many("tick", 2, onRecordFirst, unsafe { @ptrCast(&many_st) });
    expect(try ee.emit("tick", EventPayload.fromInt(1))).toBe(true);
    expect(try ee.emit("tick", EventPayload.fromInt(2))).toBe(true);
    expect(try ee.emit("tick", EventPayload.fromInt(3))).toBe(false);
    expect(many_st.count).toBe(2);
    expect(many_st.sum).toBe(3);

    // onAny & offAny
    let any_st = LogState {};
    * = try ee.onAny(onAnyCounter, unsafe { @ptrCast(&any_st) });
    expect(ee.listenersAny().len).toBe(1);
    * = try ee.emit("other", EventPayload.empty());
    expect(any_st.count).toBe(1);
    expect(strEq(any_st.last_event, "other")).toBe(true);
    expect(ee.offAny(onAnyCounter)).toBe(true);
    expect(ee.listenersAny().len).toBe(0);
});

test("eventemitter2: wildcard namespaces (* and **) with custom delimiter", () => {
    const alloc = std.testing.allocator;
    let ee = try EventEmitter2.init(alloc, EmitterOptions {
        wildcard: true,
        delimiter: "::",
    });
    defer ee.deinit();

    let star_st = LogState {};
    let dbl_st = LogState {};
    * = try ee.on("ns::*::ready", onRecordFirst, unsafe { @ptrCast(&star_st) });
    * = try ee.on("ns::**", onRecordFirst, unsafe { @ptrCast(&dbl_st) });

    expect(try ee.emit("ns::db::ready", EventPayload.fromInt(7))).toBe(true);
    expect(star_st.count).toBe(1);
    expect(dbl_st.count).toBe(1);

    expect(try ee.emit("ns::a::b::c", EventPayload.fromInt(1))).toBe(true);
    expect(star_st.count).toBe(1);
    expect(dbl_st.count).toBe(2);

    expect(try matchPattern(alloc, "a::**::z", "a::b::c::z", "::")).toBe(true);
    expect(try matchPattern(alloc, "a::*::z", "a::b::c::z", "::")).toBe(false);

    // listeners & eventNames
    let list = try ee.listeners(alloc, "ns::db::ready");
    defer list.deinit(alloc);
    expect(list.items.len).toBe(2);

    let names = try ee.eventNames(alloc);
    defer {
        for (n of names.items) alloc.free(n);
        names.deinit(alloc);
    }
    expect(names.items.len).toBe(2);
});

test("eventemitter2: emitAsync, waitFor, listenTo/stopListeningTo, error handling", () => {
    const alloc = std.testing.allocator;
    let host = try EventEmitter2.init(alloc, EmitterOptions { wildcard: true });
    defer host.deinit();
    let target = try EventEmitter2.init(alloc, EmitterOptions { wildcard: true });
    defer target.deinit();

    // Unhandled error returns EmitterError.UnhandledError
    const err_res = host.emit("error", EventPayload.fromStr("boom"));
    expect(err_res == EmitterError.UnhandledError).toBe(true);

    // emitAsync collects outcomes
    * = try host.onAsync("calc", onAsyncDouble, null);
    * = try host.onAsync("calc", onAsyncFail, null);
    let async_res = try host.emitAsync("calc", EventPayload.fromInt(21));
    defer async_res.deinit();
    expect(async_res.len()).toBe(2);
    expect(async_res.okCount()).toBe(1);
    expect(async_res.hasErrors()).toBe(true);

    // waitFor with filter and timeout
    const wid = try onceEvent(&host, "metric.*", WaitForOptions {
        timeout_ms: 100,
        filter: filterGtTen,
    }, 1000);
    * = try host.emit("metric.cpu", EventPayload.fromInt(5));
    expect(host.getWaitFor(wid).?.state == .pending).toBe(true);
    * = try host.emit("metric.cpu", EventPayload.fromInt(42));
    expect(host.getWaitFor(wid).?.state == .resolved).toBe(true);
    expect(host.getWaitFor(wid).?.result_payload.asInt().?).toBe(42);

    // listenTo / stopListeningTo forwarding
    let fwd_st = LogState {};
    * = try host.on("remote.saved", onRecordFirst, unsafe { @ptrCast(&fwd_st) });
    const mappings: [1]EventMapping = [EventMapping { source_event: "saved", target_event: "saved" }];
    try host.listenTo(&target, &mappings, "remote");
    * = try target.emit("saved", EventPayload.fromInt(99));
    expect(fwd_st.count).toBe(1);
    expect(fwd_st.sum).toBe(99);

    expect(try host.stopListeningTo(&target, "saved")).toBe(true);
    * = try target.emit("saved", EventPayload.fromInt(1));
    expect(fwd_st.count).toBe(1);
});
