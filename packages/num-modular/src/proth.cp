// Proth prime modular reducers `K * 2^N + 1` (`FixedProth32`, `FixedProth64`, `FixedProth`).
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/proth.rs`).

import { udouble } from "./double.cp";
import { invmU32, invmU64, invmU128, powmU32, powmU64 } from "./prim.cp";
import { neginvU32, neginvU64, neginvU128 } from "./monty.cp";
import {
    vanillaAddU32, vanillaDblU32, vanillaSubU32, vanillaNegU32,
    vanillaAddU64, vanillaDblU64, vanillaSubU64, vanillaNegU64,
    vanillaAddU128, vanillaDblU128, vanillaSubU128, vanillaNegU128,
} from "./reduced.cp";

/// Modular reducer for Proth primes `K * 2^N + 1` with 32-bit operands (`N < 32`, `K` odd).
pub struct FixedProth32 {
    n: u8;
    k: u8;
    m: u32;
    n0: u32;
    r2: u32;

    pub static fn new(n: u8, k: u8): FixedProth32 {
        const p2n: u32 = @as(u32, 1) << @as(u5, @intCast(n));
        const m: u32 = (@as(u32, k) *% p2n) +% 1;
        return FixedProth32 {
            n: n,
            k: k,
            m: m,
            n0: neginvU32(m),
            r2: powmU32(2, 64, m),
        };
    }

    /// Montgomery REDC with Proth-optimized `m*p = (m*K)<<N + m`.
    pub fn reduce(t: u64): u32 {
        const mv = @as(u32, @truncate(t)) *% _.n0;
        const mp = ((@as(u64, mv) * @as(u64, _.k)) << @as(u6, @intCast(_.n))) +% @as(u64, mv);
        const r = @as(u32, @truncate((t +% mp) >> 32));
        return if (r >= _.m) (r - _.m) else r;
    }

    pub fn transform(target: u32): u32 {
        if (target == 0) { return 0; }
        return _.reduce(@as(u64, target) * @as(u64, _.r2));
    }
    pub fn residue(target: u32): u32 {
        if (target == 0) { return 0; }
        return _.reduce(@as(u64, target));
    }
    pub fn check(target: u32): bool { return target < _.m; }
    pub fn modulus(): u32 { return _.m; }
    pub fn isZero(target: u32): bool { return target == 0; }
    pub fn add(lhs: u32, rhs: u32): u32 { return vanillaAddU32(_.m, lhs, rhs); }
    pub fn sub(lhs: u32, rhs: u32): u32 { return vanillaSubU32(_.m, lhs, rhs); }
    pub fn dbl(target: u32): u32 { return vanillaDblU32(_.m, target); }
    pub fn neg(target: u32): u32 { return vanillaNegU32(_.m, target); }
    pub fn mul(lhs: u32, rhs: u32): u32 { return _.reduce(@as(u64, lhs) * @as(u64, rhs)); }
    pub fn sqr(target: u32): u32 { return _.reduce(@as(u64, target) * @as(u64, target)); }
    pub fn inv(target: u32): u32? {
        const inv_plain = invmU32(_.residue(target), _.m) ?? return null;
        if (inv_plain == 0) { return 0; }
        return _.reduce(@as(u64, inv_plain) * @as(u64, _.r2));
    }
    pub fn pow(base: u32, exp_in: u32): u32 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

/// Modular reducer for Proth primes `K * 2^N + 1` with 64-bit operands (`N < 64`, `K` odd).
pub struct FixedProth64 {
    n: u8;
    k: u8;
    m: u64;
    n0: u64;
    r2: u64;

    pub static fn new(n: u8, k: u8): FixedProth64 {
        const p2n: u64 = @as(u64, 1) << @as(u6, @intCast(n));
        const m: u64 = (@as(u64, k) *% p2n) +% 1;
        return FixedProth64 {
            n: n,
            k: k,
            m: m,
            n0: neginvU64(m),
            r2: powmU64(2, 128, m),
        };
    }

    pub fn reduce(t: u128): u64 {
        const mv = @as(u64, @truncate(t)) *% _.n0;
        const mp = ((@as(u128, mv) * @as(u128, _.k)) << @as(u7, @intCast(_.n))) +% @as(u128, mv);
        const r = @as(u64, @truncate((t +% mp) >> 64));
        return if (r >= _.m) (r - _.m) else r;
    }

    pub fn transform(target: u64): u64 {
        if (target == 0) { return 0; }
        return _.reduce(@as(u128, target) * @as(u128, _.r2));
    }
    pub fn residue(target: u64): u64 {
        if (target == 0) { return 0; }
        return _.reduce(@as(u128, target));
    }
    pub fn check(target: u64): bool { return target < _.m; }
    pub fn modulus(): u64 { return _.m; }
    pub fn isZero(target: u64): bool { return target == 0; }
    pub fn add(lhs: u64, rhs: u64): u64 { return vanillaAddU64(_.m, lhs, rhs); }
    pub fn sub(lhs: u64, rhs: u64): u64 { return vanillaSubU64(_.m, lhs, rhs); }
    pub fn dbl(target: u64): u64 { return vanillaDblU64(_.m, target); }
    pub fn neg(target: u64): u64 { return vanillaNegU64(_.m, target); }
    pub fn mul(lhs: u64, rhs: u64): u64 { return _.reduce(@as(u128, lhs) * @as(u128, rhs)); }
    pub fn sqr(target: u64): u64 { return _.reduce(@as(u128, target) * @as(u128, target)); }
    pub fn inv(target: u64): u64? {
        const inv_plain = invmU64(_.residue(target), _.m) ?? return null;
        if (inv_plain == 0) { return 0; }
        return _.reduce(@as(u128, inv_plain) * @as(u128, _.r2));
    }
    pub fn pow(base: u64, exp_in: u64): u64 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

/// Modular reducer for Proth primes `K * 2^N + 1` with 128-bit operands (`N < 128`, `K` odd).
pub struct FixedProth {
    n: u8;
    k: u8;
    m: u128;
    n0: u128;
    r2: u128;

    pub static fn new(n: u8, k: u8): FixedProth {
        const p2n: u128 = @as(u128, 1) << @as(u7, @intCast(n));
        const m: u128 = (@as(u128, k) *% p2n) +% 1;
        const r = udouble.fromHalves(0, 1).divRem2by1(m).r;
        const r2 = udouble.wideningSquare(r).divRem2by1(m).r;
        return FixedProth {
            n: n,
            k: k,
            m: m,
            n0: neginvU128(m),
            r2: r2,
        };
    }

    /// Montgomery REDC with `R = 2^128` and Proth-optimized `m*p`.
    pub fn reduce(t: udouble): u128 {
        const mv = t.lo *% _.n0;
        const mk = udouble.wideningMul(mv, @as(u128, _.k));
        const mp = mk.shlU32(@as(u32, _.n)).add(udouble.from(mv));
        const r = t.add(mp).hi;
        return if (r >= _.m) (r - _.m) else r;
    }

    pub fn transform(target: u128): u128 {
        if (target == 0) { return 0; }
        return _.reduce(udouble.wideningMul(target, _.r2));
    }
    pub fn residue(target: u128): u128 {
        if (target == 0) { return 0; }
        return _.reduce(udouble.from(target));
    }
    pub fn check(target: u128): bool { return target < _.m; }
    pub fn modulus(): u128 { return _.m; }
    pub fn isZero(target: u128): bool { return target == 0; }
    pub fn add(lhs: u128, rhs: u128): u128 { return vanillaAddU128(_.m, lhs, rhs); }
    pub fn sub(lhs: u128, rhs: u128): u128 { return vanillaSubU128(_.m, lhs, rhs); }
    pub fn dbl(target: u128): u128 { return vanillaDblU128(_.m, target); }
    pub fn neg(target: u128): u128 { return vanillaNegU128(_.m, target); }
    pub fn mul(lhs: u128, rhs: u128): u128 { return _.reduce(udouble.wideningMul(lhs, rhs)); }
    pub fn sqr(target: u128): u128 { return _.reduce(udouble.wideningSquare(target)); }
    pub fn inv(target: u128): u128? {
        const inv_plain = invmU128(_.residue(target), _.m) ?? return null;
        if (inv_plain == 0) { return 0; }
        return _.reduce(udouble.wideningMul(inv_plain, _.r2));
    }
    pub fn pow(base: u128, exp_in: u128): u128 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}
