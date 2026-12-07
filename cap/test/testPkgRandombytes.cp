// Tests for randombytes (npm/randombytes@2.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MAX_BYTES,
    MAX_UINT32,
    randomBytes,
    randomBytesInto,
    freeBytes,
} from "randombytes";

test("randombytes: generates requested byte lengths", () => {
    const alloc = std.testing.allocator;
    const zero = try randomBytes(alloc, 0);
    defer freeBytes(alloc, zero);
    expect(zero.len).toBe(0);

    const b16 = try randomBytes(alloc, 16);
    defer freeBytes(alloc, b16);
    expect(b16.len).toBe(16);

    const b32 = try randomBytes(alloc, 32);
    defer freeBytes(alloc, b32);
    expect(b32.len).toBe(32);
    expect(std.mem.eql(u8, b16, b32[0..16])).toBe(false);
});

test("randombytes: chunked generation above MAX_BYTES (65536)", () => {
    const alloc = std.testing.allocator;
    const big_len: usize = MAX_BYTES + 1024;
    const big = try randomBytes(alloc, big_len);
    defer freeBytes(alloc, big);
    expect(big.len).toBe(big_len);

    let non_zero: usize = 0;
    for (b of big[MAX_BYTES..big_len]) {
        if (b != 0) non_zero += 1;
    }
    expect(non_zero > 0).toBe(true);
});

test("randombytes: rejects size exceeding MAX_UINT32", () => {
    const alloc = std.testing.allocator;
    const res = randomBytes(alloc, MAX_UINT32 + 1);
    let is_err = false;
    if (ok := res) {
        freeBytes(alloc, ok);
    } else {
        is_err = true;
    }
    expect(is_err).toBe(true);
});

test("randombytes: randomBytesInto fills stack buffer", () => {
    let buf: [32]u8 = std.mem.zeroes([32]u8);
    try randomBytesInto(&buf);
    let any_nonzero = false;
    for (b of buf) {
        if (b != 0) any_nonzero = true;
    }
    expect(any_nonzero).toBe(true);
});
