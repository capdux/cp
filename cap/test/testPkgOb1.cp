// Tests for ob1 (npm/ob1@0.88.1)
import { test, expect } from "cap:test";
import {
    Number0,
    Number1,
    add,
    add10,
    sub,
    sub11,
    get0,
    get1,
    add1,
    sub1,
    neg,
    add0,
    inc,
    inc1,
} from "ob1";

test("ob1: add0, add1, get0, get1, sub1 conversions", () => {
    const z = add0(5);
    expect(get0(z)).toBe(5);
    const o = add1(5);
    expect(get1(o)).toBe(6);
    const back = sub1(o);
    expect(get0(back)).toBe(5);
});

test("ob1: add, sub, neg, inc arithmetic", () => {
    const a = add0(10);
    const b = add0(4);
    expect(get0(add(a, b))).toBe(14);
    expect(get0(sub(a, b))).toBe(6);
    expect(get0(neg(a))).toBe(-10);
    expect(get0(inc(a))).toBe(11);

    const o1 = add1(9); // 10
    const o2 = add1(3); // 4
    expect(get1(add10(o1, b))).toBe(14);
    expect(get0(sub11(o1, o2))).toBe(6);
    expect(get1(inc1(o1))).toBe(11);
});
