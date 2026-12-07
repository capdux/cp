// cap/test/testPkgPrimalCheck.cp — Comprehensive tests for primal-check package
import { test, expect } from "cap:test";
import {
    miller_rabin,
    mod_mul,
    as_perfect_power,
    as_prime_power,
    PerfectPower,
} from "primal-check";

test("primal-check: mod_mul edge cases", () => {
    expect(mod_mul(@as(u64, 1) << 63, @as(u64, 1) << 32, 3)).toBe(2);
    expect(mod_mul(@as(u64, 1) << 31, @as(u64, 1) << 31, (@as(u64, 1) << 32) - 7)).toBe(3221225479);
    expect(mod_mul(@as(u64, 1) << 32, @as(u64, 1) << 32, (@as(u64, 1) << 32) - 7)).toBe(49);
    expect(mod_mul(@as(u64, 1) << 32, @as(u64, 1) << 32, (@as(u64, 1) << 32) + 7)).toBe(49);
    expect(mod_mul(@as(u64, 1) << 63, @as(u64, 1) << 32, (@as(u64, 1) << 32) + 7)).toBe(2_147_483_480);
    expect(mod_mul(@as(u64, 1) << 63, @as(u64, 1) << 32, (@as(u64, 1) << 63) + 7)).toBe(9_223_372_006_790_004_743);
    expect(mod_mul(@as(u64, 1) << 32, @as(u64, 1) << 32, ~@as(u64, 0))).toBe(1);
});

test("primal-check: miller_rabin small and large", () => {
    expect(miller_rabin(0)).toBe(false);
    expect(miller_rabin(1)).toBe(false);
    expect(miller_rabin(2)).toBe(true);
    expect(miller_rabin(3)).toBe(true);
    expect(miller_rabin(4)).toBe(false);
    expect(miller_rabin(5)).toBe(true);
    expect(miller_rabin(22_801_763_487)).toBe(false);
    expect(miller_rabin(22_801_763_489)).toBe(true);
    expect(miller_rabin(22_801_763_491)).toBe(false);
    expect(miller_rabin(4_294_967_311)).toBe(true);
    expect(miller_rabin(4_294_967_291)).toBe(true);
    expect(miller_rabin(4_294_967_291 * 4_294_967_291)).toBe(false);
    expect(miller_rabin(~@as(u64, 0))).toBe(false);
});

test("primal-check: OEIS A014233 strong pseudoprimes", () => {
    const a014233: [8]u64 = [
        2047,
        1373653,
        25326001,
        3215031751,
        2152302898747,
        3474749660383,
        341550071728321,
        3825123056546413051,
    ];
    for (i of 0..a014233.len) {
        expect(miller_rabin(a014233[i])).toBe(false);
    }
});

test("primal-check: as_perfect_power and as_prime_power", () => {
    const p0 = as_perfect_power(0);
    expect(p0.base).toBe(0);
    expect(p0.exp).toBe(1);
    expect(as_prime_power(0) == null).toBe(true);

    const p1 = as_perfect_power(1);
    expect(p1.base).toBe(1);
    expect(p1.exp).toBe(1);
    expect(as_prime_power(1) == null).toBe(true);

    const p2 = as_perfect_power(2);
    expect(p2.base).toBe(2);
    expect(p2.exp).toBe(1);
    if (pp := as_prime_power(2)) {
        expect(pp.base).toBe(2);
        expect(pp.exp).toBe(1);
    } else {
        expect(false).toBe(true);
    }

    const p1024 = as_perfect_power(1024);
    expect(p1024.base).toBe(2);
    expect(p1024.exp).toBe(10);
    if (pp := as_prime_power(1024)) {
        expect(pp.base).toBe(2);
        expect(pp.exp).toBe(10);
    } else {
        expect(false).toBe(true);
    }

    const p1000 = as_perfect_power(1000);
    expect(p1000.base).toBe(10);
    expect(p1000.exp).toBe(3);
    expect(as_prime_power(1000) == null).toBe(true);

    const p15 = as_perfect_power(15);
    expect(p15.base).toBe(15);
    expect(p15.exp).toBe(1);
    expect(as_prime_power(15) == null).toBe(true);

    const p36 = as_perfect_power(36);
    expect(p36.base).toBe(6);
    expect(p36.exp).toBe(2);
    expect(as_prime_power(36) == null).toBe(true);
});
