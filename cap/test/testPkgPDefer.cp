// Tests for p-defer (npm/p-defer@4.0.1)
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import { Deferred } from "p-defer";

test("p-defer: resolve and idempotent settlement", () => {
    let d = Deferred(i32).init();
    expect(d.isSettled()).toBe(false);
    expect(d.value() == null).toBe(true);
    expect(d.err == null).toBe(true);

    d.resolve(42);
    expect(d.isSettled()).toBe(true);
    expect(d.value().?).toBe(42);
    expect(d.err == null).toBe(true);

    // Subsequent resolve/reject calls are ignored once settled
    d.resolve(99);
    d.reject("late error");
    expect(d.value().?).toBe(42);
    expect(d.err == null).toBe(true);
});

test("p-defer: reject and idempotent settlement", () => {
    let d = Deferred([]const u8).init();
    d.reject("boom");
    expect(d.isSettled()).toBe(true);
    expect(d.value() == null).toBe(true);
    expect(strEq(d.err.?, "boom")).toBe(true);

    d.resolve("ignored");
    expect(d.value() == null).toBe(true);
    expect(strEq(d.err.?, "boom")).toBe(true);
});
