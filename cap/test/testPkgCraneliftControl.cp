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
    expect(cp.getDecision()).toBe(false);
    expect(cp.getArbitrary(u32)).toBe(@as(u32, 0));
    expect(cp.getArbitrary(bool)).toBe(false);

    let arr: [4]u32 = [1, 2, 3, 4];
    cp.shuffle(u32, &arr);
    expect(arr[0]).toBe(@as(u32, 1));
    expect(arr[3]).toBe(@as(u32, 4));

    const out = try cp.shuffled(u32, alloc, &arr);
    defer alloc.free(out);
    expect(out.len).toBe(@as(usize, 4));
    expect(out[2]).toBe(@as(u32, 3));
});

test("cranelift-control: ChaosControlPlane decisions, fuel limit, and exhaustion", () => {
    const alloc = std.testing.allocator;
    const seed: [4]u8 = [0, 1, 2, 3];
    let cp = try ControlPlane.fromBytes(alloc, &seed);
    defer cp.deinit();

    // Pops from end: 3 (odd -> true), 2 (even -> false), 1 (odd -> true), 0 (even -> false)
    expect(cp.getDecision()).toBe(true);
    expect(cp.getDecision()).toBe(false);

    // Fuel limit of 1: only 1 more decision allowed
    cp.setFuel(1);
    expect(cp.getDecision()).toBe(true);
    expect(cp.getDecision()).toBe(false); // fuel exhausted

    // Fuel 0 deactivates fuel limit
    cp.setFuel(0);
    expect(cp.getDecision()).toBe(false); // consumes remaining byte 0
    expect(cp.getDecision()).toBe(false); // data exhausted
});

test("cranelift-control: ChaosControlPlane getArbitrary and shuffle", () => {
    const alloc = std.testing.allocator;
    const seed: [8]u8 = [0x34, 0x12, 3, 2, 1, 0, 1, 0];
    let cp = try ChaosControlPlane.fromBytes(alloc, &seed);
    defer cp.deinit();

    const v = cp.getArbitrary(u16);
    expect(v).toBe(@as(u16, 0x1234));

    let items: [4]u32 = [10, 20, 30, 40];
    cp.shuffle(u32, &items);
    // Verify it is a valid permutation (sum preserved)
    const sum = items[0] + items[1] + items[2] + items[3];
    expect(sum).toBe(@as(u32, 100));

    let u = Unstructured.new(&seed);
    expect(u.len()).toBe(@as(usize, 8));
    const idx = u.chooseIndex(5) ?? 99;
    expect(idx < 5).toBe(true);
});
