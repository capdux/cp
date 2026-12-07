// Perfect power and prime power detection for 64-bit unsigned integers.
// Ported 1:1 from Rust `primal-check` 0.3.4 (`src/perfect_power.rs`).

const std = @import("std");
import { miller_rabin } from "./is_prime.cp";

pub struct PerfectPower {
    pub base: u64,
    pub exp: u8,
}

fn gcd_u32(a_in: u32, b_in: u32): u32 {
    let a: u32 = a_in;
    let b: u32 = b_in;
    while (b != 0) {
        const t: u32 = a % b;
        a = b;
        b = t;
    }
    return a;
}

fn lcm_u32(a: u32, b: u32): u32 {
    if (a == 0 || b == 0) return 0;
    return (a / gcd_u32(a, b)) * b;
}

fn wrapping_pow(base_in: u64, exp_in: u32): u64 {
    let base: u64 = base_in;
    let exp: u32 = exp_in;
    let acc: u64 = 1;
    while (exp > 0) {
        if (exp % 2 == 1) {
            acc = acc *% base;
        }
        base = base *% base;
        exp /= 2;
    }
    return acc;
}

/// Returns `PerfectPower { base: y, exp: k }` such that `x = y^k` with `k` maximised
/// (other than for `x = 0, 1`, in which case `y = x`, `k = 1`).
pub fn as_perfect_power(x: u64): PerfectPower {
    if (x == 0 || x == 1) {
        return PerfectPower { base: x, exp: 1 };
    }

    const floor_log_2: u32 = 64 - @as(u32, @clz(x)) - 1;
    const x_f: f64 = @floatFromInt(x);
    let last = PerfectPower { base: x, exp: 1 };

    let expn: u32 = 2;
    let step: u32 = 1;
    while (expn <= floor_log_2) {
        const inv_exp: f64 = 1.0 / @as(f64, @floatFromInt(expn));
        const root_f: f64 = @round(std.math.pow(f64, x_f, inv_exp));
        const factor: u64 = @intFromFloat(root_f);
        // The only case this will wrap is if x is close to 2^64 and round()
        // pushes this calculation over the edge; the overflow will be well away
        // from x, so we still correctly do not take this branch.
        if (wrapping_pow(factor, expn) == x) {
            last = PerfectPower { base: factor, exp: @intCast(expn) };
            // If x is a 2nd and 5th power, it is a 10th power too, so we can step faster.
            step = lcm_u32(step, expn);
        }

        expn += step;
    }
    return last;
}

/// Return `PerfectPower { base: p, exp: k }` if `x = p^k` for some prime `p`
/// and `k >= 1` (including when `x` is itself a prime).
///
/// Returns `null` if `x` is not a prime power.
pub fn as_prime_power(x: u64): PerfectPower? {
    const pp = as_perfect_power(x);
    if (miller_rabin(pp.base)) {
        return pp;
    } else {
        return null;
    }
}
