// cap/test/testPkgStrengthReduce.cp — Tests for strength-reduce package
import { test, expect } from "cap:test";
import {
    StrengthReducedU8,
    StrengthReducedU16,
    StrengthReducedU32,
    StrengthReducedU64,
    StrengthReducedUsize,
    StrengthReducedU128,
    divide128,
} from "strength-reduce";

test("strength-reduce: U8, U16, U32 division and modulo", () => {
    const divisors_u8: [8]u8 = [1, 2, 3, 7, 14, 16, 254, 255];
    for (d of divisors_u8) {
        const rd = StrengthReducedU8.new(d);
        expect(rd.get()).toBe(d);
        let n: u8 = 0;
        while (n < 40) {
            expect(rd.div(n)).toBe(n / d);
            expect(rd.rem(n)).toBe(n % d);
            const dr = StrengthReducedU8.divRem(n, rd);
            expect(dr.quotient).toBe(n / d);
            expect(dr.remainder).toBe(n % d);
            n += 1;
        }
    }

    const divisors_u16: [6]u16 = [1, 3, 16, 100, 65534, 65535];
    for (d of divisors_u16) {
        const rd = StrengthReducedU16.new(d);
        expect(rd.get()).toBe(d);
        const dr = StrengthReducedU16.divRem(12345, rd);
        expect(dr.quotient).toBe(12345 / d);
        expect(dr.remainder).toBe(12345 % d);
    }

    const divisors_u32: [6]u32 = [1, 3, 14, 64, 1000003, 0xFFFFFFFF];
    for (d of divisors_u32) {
        const rd = StrengthReducedU32.new(d);
        expect(rd.get()).toBe(d);
        const dr = StrengthReducedU32.divRem(987654321, rd);
        expect(dr.quotient).toBe(987654321 / d);
        expect(dr.remainder).toBe(987654321 % d);
    }
});

test("strength-reduce: U64, Usize, U128 and divide128", () => {
    const rd64 = StrengthReducedU64.new(14);
    expect(rd64.get()).toBe(14);
    expect(rd64.div(500)).toBe(35);
    expect(rd64.rem(500)).toBe(10);
    const dr64 = StrengthReducedU64.divRem(1234567890123, rd64);
    expect(dr64.quotient).toBe(1234567890123 / 14);
    expect(dr64.remainder).toBe(1234567890123 % 14);

    const rdu = StrengthReducedUsize.new(17);
    expect(rdu.get()).toBe(17);
    expect(rdu.div(1000)).toBe(58);
    expect(rdu.rem(1000)).toBe(14);

    const d128: u128 = 1000000007;
    const rd128 = StrengthReducedU128.new(d128);
    expect(rd128.get()).toBe(d128);
    const num128: u128 = 123456789012345678901234567;
    const dr128 = StrengthReducedU128.divRem(num128, rd128);
    expect(dr128.quotient).toBe(num128 / d128);
    expect(dr128.remainder).toBe(num128 % d128);

    expect(divide128(num128, d128)).toBe(num128 / d128);
});
