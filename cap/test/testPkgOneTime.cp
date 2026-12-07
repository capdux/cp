// cap/test/testPkgOneTime.cp — Tests for one-time package
import { test, expect } from "cap:test";
import {
    OneTime,
    OneTimeVoid,
    OneTimeCtx,
    OneTimeAsync,
    one,
    oneVoid,
    oneCtx,
    oneAsync,
    extractFnName,
} from "one-time";

const std = @import("std");

fn doubleValue(x: i32): i32 {
    return x * 2;
}

fn constantFortyTwo(): i32 {
    return 42;
}

struct Counter {
    calls: usize,
}

fn incrementCounter(ctx: *Counter, delta: i32): i32 {
    ctx.calls += 1;
    return delta + @as(i32, @intCast(ctx.calls));
}

fn fallibleDouble(x: i32): anyerror!i32 {
    if (x < 0) {
        return error.NegativeInput;
    }
    return x * 2;
}

test("one-time: executes callback exactly once and caches return value", () => {
    let wrapped = one(i32, i32, &doubleValue, "doubleValue");
    expect(wrapped.isCalled()).toBe(false);
    expect(std.mem.eql(u8, wrapped.displayName(), "doubleValue")).toBe(true);

    const first = wrapped.call(10);
    expect(first == 20).toBe(true);
    expect(wrapped.isCalled()).toBe(true);

    // Subsequent calls return the cached value regardless of new argument
    const second = wrapped.call(999);
    expect(second == 20).toBe(true);

    let zero_arg = oneVoid(i32, &constantFortyTwo, "");
    expect(std.mem.eql(u8, zero_arg.displayName(), "anonymous")).toBe(true);
    expect(zero_arg.call() == 42).toBe(true);
    expect(zero_arg.call() == 42).toBe(true);
    expect(std.mem.eql(u8, extractFnName("  myFn  "), "myFn")).toBe(true);
});

test("one-time: stateful context callback runs once and releases context", () => {
    let counter = Counter{ calls: 0 };
    let wrapped = oneCtx(Counter, i32, i32, &counter, &incrementCounter, "incrementCounter");

    const r1 = wrapped.call(10);
    const r2 = wrapped.call(50);
    const r3 = wrapped.call(100);

    expect(counter.calls == 1).toBe(true);
    expect(r1 == 11).toBe(true);
    expect(r2 == 11).toBe(true);
    expect(r3 == 11).toBe(true);
});

test("one-time: async/fallible wrapper executes once and caches resolved value", () => {
    let wrapped = oneAsync(i32, i32, &fallibleDouble, "fallibleDouble");
    expect(wrapped.isCalled()).toBe(false);
    expect(std.mem.eql(u8, wrapped.displayName(), "fallibleDouble")).toBe(true);

    const first = try wrapped.call(21);
    expect(first == 42).toBe(true);
    expect(wrapped.isCalled()).toBe(true);

    const second = try wrapped.call(100);
    expect(second == 42).toBe(true);
});
