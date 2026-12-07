// Tests for thunky (npm/thunky@1.1.0)
import { test, expect } from "cap:test";
import { Thunk, ThunkState } from "thunky";

struct CounterCtx {
    calls: usize = 0,
    fail_until: usize = 0,
    base: i32 = 10,
}

fn computeValue(ctx: *CounterCtx): anyerror!i32 {
    ctx.calls += 1;
    if (ctx.calls <= ctx.fail_until) {
        return error.TransientFailure;
    }
    return ctx.base + @as(i32, @intCast(ctx.calls));
}

test("thunky: evaluates lazily once and caches result", () => {
    let ctx = CounterCtx { base: 100 };
    let t = Thunk(CounterCtx, i32).init(&computeValue, &ctx);

    expect(t.isFinished()).toBe(false);
    expect(t.state == ThunkState.idle).toBe(true);
    expect(t.peek() == null).toBe(true);
    expect(ctx.calls).toBe(0);

    const v1 = try t.call();
    const v2 = try t.call();
    const v3 = try t.call();
    expect(v1).toBe(101);
    expect(v2).toBe(101);
    expect(v3).toBe(101);
    expect(ctx.calls).toBe(1);
    expect(t.evaluations).toBe(1);
    expect(t.isFinished()).toBe(true);
    expect(t.peek()).toBe(101);
});

test("thunky: retries on error until success then caches", () => {
    let ctx = CounterCtx { fail_until: 2, base: 50 };
    let t = Thunk(CounterCtx, i32).init(&computeValue, &ctx);

    const r1: i32? = t.call() catch null;
    expect(r1 == null).toBe(true);
    expect(t.isFinished()).toBe(false);
    expect(t.state == ThunkState.idle).toBe(true);

    const r2: i32? = t.call() catch null;
    expect(r2 == null).toBe(true);
    expect(t.evaluations).toBe(2);

    const r3 = try t.call();
    expect(r3).toBe(53);
    expect(t.isFinished()).toBe(true);

    const r4 = try t.call();
    expect(r4).toBe(53);
    expect(ctx.calls).toBe(3);
});

test("thunky: retry_on_error=false caches error and reset clears cache", () => {
    let ctx = CounterCtx { fail_until: 1, base: 20 };
    let t = Thunk(CounterCtx, i32).initWithRetry(&computeValue, &ctx, false);

    const e1: i32? = t.call() catch null;
    expect(e1 == null).toBe(true);
    expect(t.isFinished()).toBe(true);

    const e2: i32? = t.call() catch null;
    expect(e2 == null).toBe(true);
    expect(ctx.calls).toBe(1);

    t.reset();
    expect(t.isFinished()).toBe(false);
    const v = try t.call();
    expect(v).toBe(22);
    expect(ctx.calls).toBe(2);
});
