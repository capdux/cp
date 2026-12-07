// Tests for nice-try (npm/nice-try@5.0.0)
import { test, expect } from "cap:test";
import { niceTry, niceTryWith, niceTryOr, niceTryOrWith, niceTryVoid } from "nice-try";

fn succeedValue(): anyerror!i32 {
    return 42;
}

fn failValue(): anyerror!i32 {
    return error.Boom;
}

fn dividePositive(x: i32): anyerror!i32 {
    if (x <= 0) {
        return error.InvalidInput;
    }
    return @divTrunc(100, x);
}

fn okVoid(): anyerror!void {}

fn badVoid(): anyerror!void {
    return error.Failed;
}

test("nice-try: returns value on success and null on error", () => {
    expect(niceTry(i32, &succeedValue)).toBe(42);
    expect(niceTry(i32, &failValue) == null).toBe(true);
});

test("nice-try: niceTryWith passes argument and catches error", () => {
    expect(niceTryWith(i32, i32, 4, &dividePositive)).toBe(25);
    expect(niceTryWith(i32, i32, 0, &dividePositive) == null).toBe(true);
    expect(niceTryWith(i32, i32, -5, &dividePositive) == null).toBe(true);
});

test("nice-try: niceTryOr and niceTryOrWith return fallback on error", () => {
    expect(niceTryOr(i32, &succeedValue, -1)).toBe(42);
    expect(niceTryOr(i32, &failValue, -1)).toBe(-1);
    expect(niceTryOrWith(i32, i32, 5, &dividePositive, 0)).toBe(20);
    expect(niceTryOrWith(i32, i32, 0, &dividePositive, 99)).toBe(99);
});

test("nice-try: niceTryVoid returns boolean status", () => {
    expect(niceTryVoid(&okVoid)).toBe(true);
    expect(niceTryVoid(&badVoid)).toBe(false);
});
