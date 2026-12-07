// Tests for perfect-debounce (npm/perfect-debounce@2.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Debounced,
    DebounceOptions,
    DebounceError,
    CallAction,
    DEFAULT_WAIT_MS,
} from "perfect-debounce";

test("perfect-debounce: trailing debounce coalescing, tick, and finish", () => {
    let d = try Debounced<i32>.init(DEFAULT_WAIT_MS, DebounceOptions {});
    expect(d.isPending()).toBe(false);

    expect(d.call(100, 1) == CallAction.Scheduled).toBe(true);
    expect(d.isPending()).toBe(true);
    expect(d.call(110, 2) == CallAction.Scheduled).toBe(true);
    expect(d.call(120, 3) == CallAction.Scheduled).toBe(true);

    // Before deadline (120 + 25 = 145)
    const early = d.tick(140);
    expect(early.fired).toBe(false);
    expect(d.isPending()).toBe(true);

    // At deadline
    const fired = d.tick(145);
    expect(fired.fired).toBe(true);
    expect(fired.invoke_arg.? == 3).toBe(true);
    expect(fired.resolved_waiters == 3).toBe(true);
    expect(d.in_flight).toBe(true);
    expect(d.invoke_count == 1).toBe(true);

    // Call while in-flight coalesces and schedules trailing follow-up
    expect(d.call(150, 4) == CallAction.CoalescedInFlight).toBe(true);
    const next_arg = d.finish();
    expect(next_arg.? == 4).toBe(true);
    expect(d.in_flight).toBe(true);
    expect(d.invoke_count == 2).toBe(true);

    expect(d.finish() == null).toBe(true);
    expect(d.in_flight).toBe(false);
});

test("perfect-debounce: leading mode, cancel, flush, and non-finite wait rejection", () => {
    let d = try Debounced<i32>.init(50.0, DebounceOptions { leading: true, trailing: true });
    expect(d.call(0, 10) == CallAction.InvokeLeading).toBe(true);
    expect(d.in_flight).toBe(true);
    expect(d.isPending()).toBe(true);

    // Complete leading call before timer expires
    expect(d.finish() == null).toBe(true);
    const res = d.tick(50);
    expect(res.fired).toBe(true);
    expect(res.used_leading_value).toBe(true);

    // Schedule and cancel
    let d2 = try Debounced<i32>.init(100.0, DebounceOptions {});
    * = d2.call(0, 42);
    expect(d2.isPending()).toBe(true);
    d2.cancel();
    expect(d2.isPending()).toBe(false);
    expect(d2.tick(200).fired).toBe(false);

    // Schedule and flush
    * = d2.call(0, 99);
    const flushed = d2.flush();
    expect(flushed.? == 99).toBe(true);
    expect(d2.isPending()).toBe(false);
    expect(d2.in_flight).toBe(true);

    // Non-finite wait
    let got_invalid = false;
    * = Debounced<i32>.init(std.math.inf(f64), DebounceOptions {}) catch e => {
        got_invalid = (e == DebounceError.InvalidWait);
        return;
    };
    expect(got_invalid).toBe(true);
});
