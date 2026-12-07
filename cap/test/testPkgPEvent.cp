// Tests for p-event (npm/p-event@8.0.2)
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import {
    PEventError,
    EventPayload,
    AbortSignal,
    EventEmitter,
    PEventOptions,
    PEventMultiple,
    PEvent,
    PEventIterator,
} from "p-event";

fn onlyFooFilter(p: EventPayload): bool {
    const f = p.first();
    if (f == null) return false;
    return strEq(f.?, "foo");
}

test("p-event: single event resolution and listener cleanup", () => {
    let emitter = EventEmitter{};
    let pe = PEvent.init(&emitter, PEventOptions{});
    const evs: [1]([]const u8) = ["data"];
    pe.attach(evs[0..]);
    expect(emitter.listenerCount("data")).toBe(1);
    expect(emitter.listenerCount("error")).toBe(1);

    emitter.emit("data", "hello");
    expect(pe.inner.resolved).toBe(true);
    expect(pe.value().?.first().?).toBe("hello");
    expect(emitter.totalListeners()).toBe(0);
});

test("p-event: pEventMultiple with count, filter, and multiArgs", () => {
    let emitter = EventEmitter{};
    let pm = PEventMultiple.init(&emitter, PEventOptions{
        count: 2,
        multi_args: true,
        filter: onlyFooFilter,
    });
    const evs: [1]([]const u8) = ["item"];
    pm.attach(evs[0..]);

    const skip_args: [2]([]const u8) = ["bar", "1"];
    const hit1: [2]([]const u8) = ["foo", "a"];
    const hit2: [2]([]const u8) = ["foo", "b"];
    emitter.emitMulti("item", skip_args[0..]);
    emitter.emitMulti("item", hit1[0..]);
    expect(pm.resolved).toBe(false);
    emitter.emitMulti("item", hit2[0..]);

    expect(pm.resolved).toBe(true);
    const items = pm.itemsSlice();
    expect(items.len).toBe(2);
    expect(items[0].at(1).?).toBe("a");
    expect(items[1].at(1).?).toBe("b");
    expect(emitter.totalListeners()).toBe(0);
});

test("p-event: rejection events, abort signal, and timeout", () => {
    let emitter = EventEmitter{};
    let pm = PEventMultiple.init(&emitter, PEventOptions{ count: 1 });
    const evs: [1]([]const u8) = ["ready"];
    pm.attach(evs[0..]);

    emitter.emit("error", "disk-full");
    expect(pm.rejected).toBe(true);
    expect(pm.err_kind == PEventError.Rejected).toBe(true);
    expect(pm.rejection_payload.?.first().?).toBe("disk-full");

    let sig = AbortSignal{};
    sig.abort("cancelled");
    let pm2 = PEventMultiple.init(&emitter, PEventOptions{ count: 1, signal: &sig });
    pm2.attach(evs[0..]);
    expect(pm2.rejected).toBe(true);
    expect(pm2.err_kind == PEventError.Aborted).toBe(true);

    let pm3 = PEventMultiple.init(&emitter, PEventOptions{ count: 1, timeout_ms: 100 });
    pm3.attach(evs[0..]);
    const terr = pm3.checkTimeout(150);
    expect(terr != null).toBe(true);
    expect(pm3.err_kind == PEventError.TimedOut).toBe(true);
    expect(emitter.totalListeners()).toBe(0);
});

test("p-event: pEventIterator with limit and resolutionEvents", () => {
    let emitter = EventEmitter{};
    const res_evs: [1]([]const u8) = ["end"];
    let iter = PEventIterator.init(&emitter, PEventOptions{
        limit: 5,
        resolution_events: res_evs[0..],
    });
    const evs: [1]([]const u8) = ["chunk"];
    iter.attach(evs[0..]);

    emitter.emit("chunk", "one");
    emitter.emit("chunk", "two");
    emitter.emit("end", "final-code");

    const s1 = iter.next();
    expect(s1.done).toBe(false);
    expect(s1.value.?.first().?).toBe("one");

    const s2 = iter.next();
    expect(s2.done).toBe(false);
    expect(s2.value.?.first().?).toBe("two");

    const s3 = iter.next();
    expect(s3.done).toBe(true);
    expect(s3.value.?.first().?).toBe("final-code");

    const s4 = iter.next();
    expect(s4.done).toBe(true);
    expect(s4.value == null).toBe(true);
    expect(emitter.totalListeners()).toBe(0);
});
