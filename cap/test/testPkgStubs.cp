// Tests for stubs (npm/stubs@3.0.0)
import { test, expect } from "cap:test";
import { Stub } from "stubs";

fn doubleVal(x: i64): i64 { return x * 2; }
fn addTen(x: i64): i64 { return x + 10; }

test("stubs: replacement, returnValue, callCount, and calls recording", () => {
    let s = Stub.init(&doubleVal, &addTen, false, 0);
    expect(s.invoke(5)).toBe(15);
    expect(s.invoke(7)).toBe(17);
    expect(s.callCount).toBe(2);
    const recorded = s.recordedCalls();
    expect(recorded.len).toBe(2);
    expect(recorded[0]).toBe(5);
    expect(recorded[1]).toBe(7);

    let s2 = Stub.init(&doubleVal, null, false, 0);
    s2.returnValue = 99;
    expect(s2.invoke(3)).toBe(99);
    expect(s2.callCount).toBe(1);
});

test("stubs: callThrough and maxCalls auto-revert", () => {
    let s = Stub.init(&doubleVal, null, true, 2);
    expect(s.invoke(4)).toBe(8);
    expect(s.reverted).toBe(false);
    expect(s.invoke(6)).toBe(12);
    expect(s.reverted).toBe(true);
    // Subsequent calls go straight to original without incrementing stub callCount
    expect(s.invoke(10)).toBe(20);
    expect(s.callCount).toBe(2);

    s.reset();
    expect(s.callCount).toBe(0);
    expect(s.reverted).toBe(false);
});
