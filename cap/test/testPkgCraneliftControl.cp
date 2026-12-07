// Tests for cranelift-control (crates.io/cranelift-control@0.138.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ControlPlane,
    ChaosControlPlane,
    ZeroSizedControlPlane,
    Unstructured,
} from "cranelift-control";

test("cranelift-control: ZeroSizedControlPlane always returns defaults", () => {
    const alloc = std.testing.allocator;
    let cp = ZeroSizedControlPlane.default();
    defer cp.deinit();

    cp.setFuel(5);
    try expect.eq(cp.getDecision(), false);
    try expect.eq(cp.getArbitrary(u32), @as(u32, 0));
    try expect.eq(cp.getArbitrary(bool), false);

    let arr: [4]u32 = [1, 2, 3, 4];
    cp.shuffle(u32, &arr);
    try expect.eq(arr[0], @as(u32, 1));
    try expect.eq(arr[3], @as(u32, 4));

    const out = try cp.shuffled(u32, alloc, &arr);
    defer alloc.free(out);
    try expect.eq(out.len, @as(usize, 4));
    try expect.eq(out[2], @as(u32, 3));
});

test("cranelift-control: ChaosControlPlane decisions, fuel limit, and exhaustion", () => {
    const alloc = std.testing.allocator;
    const seed: [4]u8 = [0, 1, 2, 3];
    let cp = try ControlPlane.fromBytes(alloc, &seed);
    defer cp.deinit();

    // Pops from end: 3 (odd -> true), 2 (even -> false), 1 (odd -> true), 0 (even -> false)
    try expect.eq(cp.getDecision(), true);
    try expect.eq(cp.getDecision(), false);

    // Fuel limit of 1: only 1 more decision allowed
    cp.setFuel(1);
    try expect.eq(cp.getDecision(), true);
    try expect.eq(cp.getDecision(), false); // fuel exhausted

    // Fuel 0 deactivates fuel limit
    cp.setFuel(0);
    try expect.eq(cp.getDecision(), false); // consumes remaining byte 0
    try expect.eq(cp.getDecision(), false); // data exhausted
});

test("cranelift-control: ChaosControlPlane getArbitrary and shuffle", () => {
    const alloc = std.testing.allocator;
    const seed: [8]u8 = [0x34, 0x12, 3, 2, 1, 0, 1, 0];
    let cp = try ChaosControlPlane.fromBytes(alloc, &seed);
    defer cp.deinit();

    const v = cp.getArbitrary(u16);
    try expect.eq(v, @as(u16, 0x1234));

    let items: [4]u32 = [10, 20, 30, 40];
    cp.shuffle(u32, &items);
    // Verify it is a valid permutation (sum preserved)
    const sum = items[0] + items[1] + items[2] + items[3];
    try expect.eq(sum, @as(u32, 100));

    let u = Unstructured.new(&seed);
    try expect.eq(u.len(), @as(usize, 8));
    const idx = u.chooseIndex(5) ?? 99;
    try expect.eq(idx < 5, true);
});
