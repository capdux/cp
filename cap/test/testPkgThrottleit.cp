// Tests for throttleit (npm/throttleit@3.0.0)
import { test, expect } from "cap:test";
import { Throttled, ThrottleError } from "throttleit";

fn doubleVal(x: i32): i32 {
    return x * 2;
}

test("throttleit: leading call, deferred trailing call, and tick", () => {
    let t = try Throttled<i32, i32>.init(&doubleVal, 100);

    // First call executes immediately
    const r1 = t.callAt(5, 1000);
    expect(r1.invoked).toBe(true);
    expect(r1.last_result.? == 10).toBe(true);

    // Call 30ms later is throttled and schedules trailing call in 70ms
    const r2 = t.callAt(7, 1030);
    expect(r2.invoked).toBe(false);
    expect(r2.scheduled_delay_ms == 70).toBe(true);
    expect(r2.last_result.? == 10).toBe(true);
    expect(t.isPending()).toBe(true);

    // Tick before due time does not fire
    expect(t.tick(1090)).toBe(false);
    // Tick at due time fires trailing call with latest arg (7 -> 14)
    expect(t.tick(1100)).toBe(true);
    expect(t.isPending()).toBe(false);
    expect(t.last_result.? == 14).toBe(true);

    // Negative wait rejected
    const bad = Throttled<i32, i32>.init(&doubleVal, -1);
    expect(bad == ThrottleError.InvalidWait).toBe(true);
});
