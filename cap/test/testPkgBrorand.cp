// Tests for brorand (npm/brorand@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { rand, Rand, CustomRandSource } from "brorand";

struct CounterState {
    next: u8,
}

fn counterGetByte(ctx: *anyopaque): u8 {
    let st: *CounterState = unsafe { @ptrCast(@alignCast(ctx)) };
    const val = st.next;
    st.next = st.next +% 1;
    return val;
}

fn fillPattern(ctx: *anyopaque, out: []u8) {
    let st: *CounterState = unsafe { @ptrCast(@alignCast(ctx)) };
    for (i of 0..out.len) {
        out[i] = st.next +% @as(u8, @intCast(i));
    }
}

test("brorand: default OS CSPRNG rand(len) and generateInto", () => {
    const bytes = rand(32);
    expect(bytes.len).toBe(32);

    let buf1: [32]u8 = @splat(0);
    let buf2: [32]u8 = @splat(0);
    const r = Rand.init();
    r.generateInto(&buf1);
    r.generateInto(&buf2);
    expect(std.mem.eql(u8, &buf1, &buf2)).toBe(false);

    const alloc = std.testing.allocator;
    const allocated = try r.generateAlloc(alloc, 16);
    defer alloc.free(allocated);
    expect(allocated.len).toBe(16);
});

test("brorand: custom getByte and getBytes sources", () => {
    let st1 = CounterState { next: 10 };
    const r1 = Rand.initCustom(CustomRandSource {
        ctx: unsafe { @ptrCast(&st1) },
        get_byte: counterGetByte,
    });
    let out1: [4]u8 = undefined;
    r1.generateInto(&out1);
    expect(out1[0]).toBe(10);
    expect(out1[1]).toBe(11);
    expect(out1[2]).toBe(12);
    expect(out1[3]).toBe(13);

    let st2 = CounterState { next: 0xA0 };
    const r2 = Rand.initCustom(CustomRandSource {
        ctx: unsafe { @ptrCast(&st2) },
        get_bytes: fillPattern,
    });
    let out2: [3]u8 = undefined;
    r2.generateInto(&out2);
    expect(out2[0]).toBe(0xA0);
    expect(out2[1]).toBe(0xA1);
    expect(out2[2]).toBe(0xA2);
});
