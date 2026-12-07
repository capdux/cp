// Tests for before-after-hook (npm/before-after-hook@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { HookCollection, SingularHook, HookError } from "before-after-hook";

struct ReqOpts {
    value: i32;
    trace: i32 = 0;
}

fn beforeAddTen(opts: *ReqOpts): void! {
    opts.value += 10;
    opts.trace = opts.trace * 10 + 1;
}

fn beforeMulTwo(opts: *ReqOpts): void! {
    opts.value *= 2;
    opts.trace = opts.trace * 10 + 2;
}

fn afterAddOne(res: *i32, opts: *ReqOpts): void! {
    res.* += 1;
    opts.trace = opts.trace * 10 + 4;
}

fn baseMethod(opts: *ReqOpts): i32! {
    opts.trace = opts.trace * 10 + 3;
    return opts.value;
}

fn failingMethod(opts: *ReqOpts): i32! {
    * = opts;
    return HookError.MethodFailed;
}

fn recoverError(e: anyerror, opts: *ReqOpts): i32! {
    * = e;
    opts.trace += 100;
    return 777;
}

fn wrapDouble(next: *const fn (*ReqOpts) anyerror!i32, opts: *ReqOpts): i32! {
    const v = try next(opts);
    return v * 2;
}

test("before-after-hook: Collection before, after, remove ordering", () => {
    const alloc = std.testing.allocator;
    let hooks = HookCollection<ReqOpts, i32>.init(alloc);
    defer hooks.deinit();

    const id1 = try hooks.before("req", beforeAddTen);
    * = try hooks.before("req", beforeMulTwo);
    * = try hooks.after("req", afterAddOne);

    let opts = ReqOpts { value: 5 };
    const res = try hooks.invoke("req", baseMethod, &opts);
    expect(res == 21).toBe(true);
    expect(opts.trace == 2134).toBe(true);

    expect(hooks.remove("req", id1)).toBe(true);
    expect(hooks.remove("req", id1)).toBe(false);

    let opts2 = ReqOpts { value: 5 };
    const res2 = try hooks.invoke("req", baseMethod, &opts2);
    expect(res2 == 11).toBe(true);
});

test("before-after-hook: Singular error recovery and wrap hook", () => {
    const alloc = std.testing.allocator;
    let hook = SingularHook<ReqOpts, i32>.init(alloc);
    defer hook.deinit();

    * = try hook.onError(recoverError);
    let opts = ReqOpts { value: 1 };
    const recovered = try hook.invoke(failingMethod, &opts);
    expect(recovered == 777).toBe(true);
    expect(opts.trace == 100).toBe(true);

    let w = SingularHook<ReqOpts, i32>.init(alloc);
    defer w.deinit();
    * = try w.wrap(wrapDouble);
    let opts2 = ReqOpts { value: 21 };
    const doubled = try w.invoke(baseMethod, &opts2);
    expect(doubled == 42).toBe(true);
});
