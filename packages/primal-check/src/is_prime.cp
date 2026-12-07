// Deterministic Miller-Rabin primality test for 64-bit unsigned integers.
// Ported 1:1 from Rust `primal-check` 0.3.4 (`src/is_prime.rs`).

const std = @import("std");

fn mod_mul_wide(a: u64, b: u64, m: u64): u64 {
    const prod: u128 = @as(u128, a) * @as(u128, b);
    const rem: u128 = prod % @as(u128, m);
    return @intCast(rem);
}

pub fn mod_mul(a: u64, b: u64, m: u64): u64 {
    const res = @mulWithOverflow(a, b);
    if (res[1] == 0) {
        const r: u64 = res[0];
        if (r >= m) {
            return r % m;
        } else {
            return r;
        }
    } else {
        return mod_mul_wide(a, b, m);
    }
}

pub fn mod_sqr(a: u64, m: u64): u64 {
    if (a < (@as(u64, 1) << 32)) {
        const r: u64 = a * a;
        if (r >= m) {
            return r % m;
        } else {
            return r;
        }
    } else {
        return mod_mul_wide(a, a, m);
    }
}

pub fn mod_exp(x_in: u64, d_in: u64, n: u64): u64 {
    let x: u64 = x_in;
    let d: u64 = d_in;
    let ret: u64 = 1;
    while (d != 0) {
        if (d % 2 == 1) {
            ret = mod_mul(ret, x, n);
        }
        d /= 2;
        x = mod_sqr(x, n);
    }
    return ret;
}

const WitnessEntry = struct {
    hi: u64,
    bases: []const u64,
};

const W0: [1]u64 = [2];
const W1: [2]u64 = [2, 3];
const W2: [2]u64 = [31, 73];
const W3: [3]u64 = [2, 3, 5];
const W4: [3]u64 = [2, 7, 61];
const W5: [4]u64 = [2, 13, 23, 1662803];
const W6: [5]u64 = [2, 3, 5, 7, 11];
const W7: [6]u64 = [2, 3, 5, 7, 11, 13];
const W8: [7]u64 = [2, 3, 5, 7, 11, 13, 17];
const W9: [9]u64 = [2, 3, 5, 7, 11, 13, 17, 19, 23];
const W10: [12]u64 = [2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37];

// Witness table of Pomerance, Selfridge & Wagstaff, Jaeschke, Feitsma and Galway
// covering the entire range of `u64` deterministically.
const WITNESSES: [11]WitnessEntry = [
    WitnessEntry { hi: 2_046, bases: &W0 },
    WitnessEntry { hi: 1_373_652, bases: &W1 },
    WitnessEntry { hi: 9_080_190, bases: &W2 },
    WitnessEntry { hi: 25_326_000, bases: &W3 },
    WitnessEntry { hi: 4_759_123_140, bases: &W4 },
    WitnessEntry { hi: 1_112_004_669_632, bases: &W5 },
    WitnessEntry { hi: 2_152_302_898_746, bases: &W6 },
    WitnessEntry { hi: 3_474_749_660_382, bases: &W7 },
    WitnessEntry { hi: 341_550_071_728_320, bases: &W8 },
    WitnessEntry { hi: 3_825_123_056_546_413_050, bases: &W9 },
    WitnessEntry { hi: std.math.maxInt(u64), bases: &W10 },
];

/// Test if `n` is prime, using the deterministic version of the
/// Miller-Rabin test.
pub fn miller_rabin(n: u64): bool {
    if (n % 2 == 0) return n == 2;
    if (n == 1) return false;

    let d: u64 = n - 1;
    let s: u32 = 0;
    while (d % 2 == 0) {
        d /= 2;
        s += 1;
    }

    let witnesses: []const u64 = &W10;
    for (i of 0..WITNESSES.len) {
        if (WITNESSES[i].hi >= n) {
            witnesses = WITNESSES[i].bases;
            break;
        }
    }

    for (i of 0..witnesses.len) {
        const a: u64 = witnesses[i];
        let power: u64 = mod_exp(a, d, n);
        if (power == 1 || power == n - 1) {
            continue;
        }

        let passed: bool = false;
        for (_r of 0..s) {
            power = mod_sqr(power, n);
            if (power == 1) return false;
            if (power == n - 1) {
                passed = true;
                break;
            }
        }
        if (!passed) return false;
    }

    return true;
}
