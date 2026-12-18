// Tests for nb (crates.io/nb@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Infallible,
    NbErrorKind,
    NbError,
    BlockingResult,
    NbResult,
    blockWith,
    blockWithLimit,
} from "nb";

struct CounterCtx {
    remaining: usize;
    fail_on_zero: bool;
}

fn pollCounter(ctx: *CounterCtx): NbResult<u32, i32> {
    if (ctx.remaining > 0) {
        ctx.remaining -= 1;
        return NbResult<u32, i32>.wouldBlock();
    }
    if (ctx.fail_on_zero) {
        return NbResult<u32, i32>.other(-7);
    }
    return NbResult<u32, i32>.ok(99);
}

fn doubleErr(e: i32): i32 {
    return e * 2;
}

test("nb: NbError WouldBlock, Other, map, and eql", () => {
    const wb = NbError<i32>.wouldBlock();
    const other = NbError<i32>.from(21);

    expect(wb.isWouldBlock()).toBe(true);
    expect(wb.isOther()).toBe(false);
    expect(wb.intoOther() == null).toBe(true);

    expect(other.isOther()).toBe(true);
    expect(other.intoOther().? == 21).toBe(true);

    const mapped = other.map(i32, doubleErr);
    expect(mapped.intoOther().? == 42).toBe(true);

    const wb_mapped = wb.map(i32, doubleErr);
    expect(wb_mapped.isWouldBlock()).toBe(true);
    expect(wb.eql(wb_mapped)).toBe(true);
});

test("nb: blockWith and blockWithLimit", () => {
    let ctx1 = CounterCtx { remaining: 3, fail_on_zero: false };
    const r1 = blockWith(u32, i32, *ctx1, pollCounter);
    expect(r1.isOk()).toBe(true);
    expect(r1.okValue().? == 99).toBe(true);
    expect(ctx1.remaining == 0).toBe(true);

    let ctx2 = CounterCtx { remaining: 2, fail_on_zero: true };
    const r2 = blockWith(u32, i32, *ctx2, pollCounter);
    expect(r2.isErr()).toBe(true);
    expect(r2.errValue().? == -7).toBe(true);

    let ctx3 = CounterCtx { remaining: 10, fail_on_zero: false };
    const r3 = blockWithLimit(u32, i32, *ctx3, 3, pollCounter);
    expect(r3.isWouldBlock()).toBe(true);
});
