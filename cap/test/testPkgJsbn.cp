// Tests for jsbn (npm/jsbn@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { BigInteger, nbv } from "jsbn";

test("jsbn: arbitrary-precision add/sub/mul/div/mod/hex/radix", () => {
    const alloc = std.testing.allocator;
    let a = try BigInteger.fromString(alloc, "123456789012345678901234567890", 10);
    defer a.deinit();
    let b = try BigInteger.fromString(alloc, "987654321098765432109876543210", 10);
    defer b.deinit();

    let sum = try a.add(alloc, &b);
    defer sum.deinit();
    const sumStr = try sum.toString(alloc, 10);
    defer alloc.free(sumStr);
    expect(sumStr).toBe("1111111110111111111011111111100");

    let diff = try b.subtract(alloc, &a);
    defer diff.deinit();
    const diffStr = try diff.toString(alloc, 10);
    defer alloc.free(diffStr);
    expect(diffStr).toBe("864197532086419753208641975320");

    let x = try BigInteger.fromString(alloc, "deadbeefcafebabe", 16);
    defer x.deinit();
    const hexOut = try x.toHex(alloc);
    defer alloc.free(hexOut);
    expect(hexOut).toBe("deadbeefcafebabe");

    let prod = try a.multiply(alloc, &b);
    defer prod.deinit();
    let dr = try prod.divideAndRemainder(alloc, &a);
    defer dr.deinit();
    expect(dr.quot.equals(&b)).toBe(true);
    expect(dr.rem.isZero()).toBe(true);
});

test("jsbn: modPow, modInverse, gcd, isProbablePrime, and RSA roundtrip", () => {
    const alloc = std.testing.allocator;
    // Small RSA: p = 61, q = 53, n = 3233, phi = 3120, e = 17, d = 2753
    let p = try nbv(alloc, 61);
    defer p.deinit();
    let q = try nbv(alloc, 53);
    defer q.deinit();
    expect(try p.isProbablePrime(alloc, 10)).toBe(true);
    expect(try q.isProbablePrime(alloc, 10)).toBe(true);

    let n = try p.multiply(alloc, &q);
    defer n.deinit();
    expect(try n.isProbablePrime(alloc, 10)).toBe(false);

    let phi = try nbv(alloc, 3120);
    defer phi.deinit();
    let e = try nbv(alloc, 17);
    defer e.deinit();

    let g = try e.gcd(alloc, &phi);
    defer g.deinit();
    expect(g.intValue()).toBe(1);

    let d = try e.modInverse(alloc, &phi);
    defer d.deinit();
    expect(d.intValue()).toBe(2753);

    let msg = try nbv(alloc, 65);
    defer msg.deinit();
    let cipher = try msg.modPow(alloc, &e, &n);
    defer cipher.deinit();
    expect(cipher.intValue()).toBe(2790);

    let plain = try cipher.modPow(alloc, &d, &n);
    defer plain.deinit();
    expect(plain.intValue()).toBe(65);
});
