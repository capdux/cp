// Tests for array-init (crates.io/array-init@2.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    arrayInit,
    arrayInitWithCtx,
    fromIter,
    fromIterReversed,
    tryArrayInit,
    tryArrayInitWithCtx,
    mapArrayInit,
    SliceIter,
} from "array-init";

fn squareU32(i: usize) -> u32 {
    return @as(u32, @intCast(i * i));
}

fn identityUsize(i: usize) -> usize {
    return i;
}

fn toU64(elem: *const usize) -> u64 {
    return @as(u64, @intCast(elem.*));
}

const InvError = error { DivideByZero };

fn invFromThree(i: usize) -> InvError!f64 {
    if (i >= 3) {
        return InvError.DivideByZero;
    }
    return 1.0 / @as(f64, @floatFromInt(3 - i));
}

struct FibState {
    last: u64,
    second_last: u64,
}

fn nextFib(state: *FibState, i: usize) -> u64 {
    * = i;
    const val = state.last + state.second_last;
    state.second_last = state.last;
    state.last = val;
    return val;
}

struct DropCounter {
    dropped: usize,
}

struct TrackedElem {
    counter: *DropCounter,
    id: usize,

    pub fn deinit(*_) {
        _.counter.dropped += 1;
    }
}

const TrackErr = error { Boom };

fn makeTracked(counter: *DropCounter, i: usize) -> TrackErr!TrackedElem {
    if (i < 3) {
        return TrackedElem { counter: counter, id: i };
    }
    return TrackErr.Boom;
}

test("array-init: arrayInit and mapArrayInit", () => {
    const squares = arrayInit(u32, 6, squareU32);
    expect(squares[0] == 0).toBe(true);
    expect(squares[3] == 9).toBe(true);
    expect(squares[5] == 25).toBe(true);

    const seq = arrayInit(usize, 5, identityUsize);
    const mapped = mapArrayInit(u64, usize, 5, &seq, toU64);
    expect(mapped[0] == 0).toBe(true);
    expect(mapped[4] == 4).toBe(true);
});

test("array-init: stateful initializer (Fibonacci)", () => {
    let fib_state = FibState { last: 1, second_last: 0 };
    const fib = arrayInitWithCtx(u64, 6, &fib_state, nextFib);
    expect(fib[0] == 1).toBe(true);
    expect(fib[1] == 2).toBe(true);
    expect(fib[2] == 3).toBe(true);
    expect(fib[3] == 5).toBe(true);
    expect(fib[4] == 8).toBe(true);
    expect(fib[5] == 13).toBe(true);
});

test("array-init: fromIter and fromIterReversed", () => {
    const src: [5]u32 = [1, 2, 3, 4, 5];
    let it1 = SliceIter(u32).init(&src);
    const fwd = fromIter(u32, 4, &it1).?;
    expect(fwd[0] == 1 and fwd[3] == 4).toBe(true);
    // Extra element not consumed
    expect(it1.next().? == 5).toBe(true);

    let it2 = SliceIter(u32).init(&src);
    const rev = fromIterReversed(u32, 4, &it2).?;
    expect(rev[0] == 4 and rev[1] == 3 and rev[2] == 2 and rev[3] == 1).toBe(true);

    const short_src: [2]u32 = [1, 2];
    let it3 = SliceIter(u32).init(&short_src);
    expect(fromIter(u32, 4, &it3) == null).toBe(true);
});

test("array-init: tryArrayInit success, failure, and partial cleanup", () => {
    const ok_arr = try tryArrayInit(f64, 3, invFromThree);
    expect(ok_arr[2] == 1.0).toBe(true);

    let got_div_zero = false;
    * = tryArrayInit(f64, 4, invFromThree) catch |e| {
        if (e == InvError.DivideByZero) {
            got_div_zero = true;
        }
    };
    expect(got_div_zero).toBe(true);

    let counter = DropCounter { dropped: 0 };
    let got_boom = false;
    * = tryArrayInitWithCtx(TrackedElem, 5, &counter, makeTracked) catch |e| {
        if (e == TrackErr.Boom) {
            got_boom = true;
        }
    };
    expect(got_boom).toBe(true);
    // All 3 previously initialized elements must have been cleaned up
    expect(counter.dropped == 3).toBe(true);
});
