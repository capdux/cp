// Type definitions for CP

export fn mod_mul(a: u64, b: u64, m: u64): u64;
export fn mod_sqr(a: u64, m: u64): u64;
export fn mod_exp(x_in: u64, d_in: u64, n: u64): u64;
export fn miller_rabin(n: u64): bool;
export class PerfectPower {
    base: u64,
    exp: u8,
}

export fn as_perfect_power(x: u64): PerfectPower;
export fn as_prime_power(x: u64): PerfectPower?;
