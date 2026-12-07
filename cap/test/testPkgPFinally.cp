// Tests for p-finally (npm/p-finally@3.0.0)
import { test, expect } from "cap:test";
import { pFinally, pFinallyCtx } from "p-finally";

let g_finally_count: u32 = 0;

fn incFinally() {
    g_finally_count += 1;
}

fn incPtr(p: *u32) {
    p.* += 1;
}

fn okVal(v: i32): i32! {
    return v;
}

fn errVal(): i32! {
    return error.Boom;
}

test("p-finally: runs cleanup on success path and returns value", () => {
    g_finally_count = 0;
    const v = try pFinally(i32, okVal(42), incFinally);
    expect(v).toBe(42);
    expect(g_finally_count).toBe(1);

    // null callback is allowed (default no-op)
    const v2 = try pFinally(i32, okVal(7), null);
    expect(v2).toBe(7);
});

test("p-finally: runs cleanup on error path and rethrows error", () => {
    g_finally_count = 0;
    let caught = false;
    * = pFinally(i32, errVal(), incFinally) catch {
        caught = true;
    };
    expect(caught).toBe(true);
    expect(g_finally_count).toBe(1);
});

test("p-finally: context-passing pFinallyCtx works for ok and err", () => {
    let local_count: u32 = 0;
    const v = try pFinallyCtx(i32, *u32, okVal(99), &local_count, incPtr);
    expect(v).toBe(99);
    expect(local_count).toBe(1);

    let failed = false;
    * = pFinallyCtx(i32, *u32, errVal(), &local_count, incPtr) catch {
        failed = true;
    };
    expect(failed).toBe(true);
    expect(local_count).toBe(2);
});
