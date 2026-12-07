// Pseudo-Mersenne modular reducers `2^P - K` (`FixedMersenne32`, `FixedMersenne64`, `FixedMersenne`).
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/mersenne.rs`).

import { udouble } from "./double.cp";
import { invmU32, invmU64, invmU128 } from "./prim.cp";
import {
    vanillaAddU32, vanillaDblU32, vanillaSubU32, vanillaNegU32,
    vanillaAddU64, vanillaDblU64, vanillaSubU64, vanillaNegU64,
    vanillaAddU128, vanillaDblU128, vanillaSubU128, vanillaNegU128,
} from "./reduced.cp";

/// Modular reducer for (pseudo-)Mersenne moduli `2^P - K` with 32-bit operands (`P <= 32`).
pub struct FixedMersenne32 {
    p: u8;
    k: u32;
    bitmask: u32;
    m: u32;

    pub static fn new(p: u8, k: u32): FixedMersenne32 {
        const bitmask: u32 = if (p >= 32) 0xFFFF_FFFF else ((@as(u32, 1) << @as(u5, @intCast(p))) -% 1);
        const p1: u32 = if (p >= 32) 0 else (@as(u32, 1) << @as(u5, @intCast(p)));
        const m = p1 -% k;
        return FixedMersenne32 { p: p, k: k, bitmask: bitmask, m: m };
    }

    /// Reduces a single-width `u32` modulo `2^P - K`.
    pub fn reduceSingle(v: u32): u32 {
        let lo = v & _.bitmask;
        let hi: u32 = if (_.p >= 32) 0 else (v >> @as(u5, @intCast(_.p)));
        while (hi > 0) {
            const sum = if (_.k == 1) (hi + lo) else (hi * _.k + lo);
            lo = sum & _.bitmask;
            hi = if (_.p >= 32) 0 else (sum >> @as(u5, @intCast(_.p)));
        }
        return if (lo >= _.m) (lo - _.m) else lo;
    }

    /// Reduces a double-width `u64` modulo `2^P - K`.
    pub fn reduceDouble(v: u64): u32 {
        let lo = @as(u32, @truncate(v)) & _.bitmask;
        let hi = v >> @as(u6, @intCast(_.p));
        while (hi > 0) {
            const sum = if (_.k == 1) (hi + @as(u64, lo)) else (hi * @as(u64, _.k) + @as(u64, lo));
            lo = @as(u32, @truncate(sum)) & _.bitmask;
            hi = sum >> @as(u6, @intCast(_.p));
        }
        return if (lo >= _.m) (lo - _.m) else lo;
    }

    pub fn transform(target: u32): u32 { return _.reduceSingle(target); }
    pub fn residue(target: u32): u32 { return target; }
    pub fn check(target: u32): bool { return target < _.m; }
    pub fn modulus(): u32 { return _.m; }
    pub fn isZero(target: u32): bool { return target == 0; }
    pub fn add(lhs: u32, rhs: u32): u32 { return vanillaAddU32(_.m, lhs, rhs); }
    pub fn sub(lhs: u32, rhs: u32): u32 { return vanillaSubU32(_.m, lhs, rhs); }
    pub fn dbl(target: u32): u32 { return vanillaDblU32(_.m, target); }
    pub fn neg(target: u32): u32 { return vanillaNegU32(_.m, target); }
    pub fn mul(lhs: u32, rhs: u32): u32 {
        if (_.p < 16) { return _.reduceSingle(lhs * rhs); }
        return _.reduceDouble(@as(u64, lhs) * @as(u64, rhs));
    }
    pub fn sqr(target: u32): u32 {
        if (_.p < 16) { return _.reduceSingle(target * target); }
        return _.reduceDouble(@as(u64, target) * @as(u64, target));
    }
    pub fn inv(target: u32): u32? { return invmU32(target, _.m); }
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

/// Modular reducer for (pseudo-)Mersenne moduli `2^P - K` with 64-bit operands (`P <= 64`).
pub struct FixedMersenne64 {
    p: u8;
    k: u64;
    bitmask: u64;
    m: u64;

    pub static fn new(p: u8, k: u64): FixedMersenne64 {
        const bitmask: u64 = if (p >= 64) 0xFFFF_FFFF_FFFF_FFFF else ((@as(u64, 1) << @as(u6, @intCast(p))) -% 1);
        const p1: u64 = if (p >= 64) 0 else (@as(u64, 1) << @as(u6, @intCast(p)));
        const m = p1 -% k;
        return FixedMersenne64 { p: p, k: k, bitmask: bitmask, m: m };
    }

    pub fn reduceSingle(v: u64): u64 {
        let lo = v & _.bitmask;
        let hi: u64 = if (_.p >= 64) 0 else (v >> @as(u6, @intCast(_.p)));
        while (hi > 0) {
            const sum = if (_.k == 1) (hi + lo) else (hi * _.k + lo);
            lo = sum & _.bitmask;
            hi = if (_.p >= 64) 0 else (sum >> @as(u6, @intCast(_.p)));
        }
        return if (lo >= _.m) (lo - _.m) else lo;
    }

    pub fn reduceDouble(v: u128): u64 {
        let lo = @as(u64, @truncate(v)) & _.bitmask;
        let hi = v >> @as(u7, @intCast(_.p));
        while (hi > 0) {
            const sum = if (_.k == 1) (hi + @as(u128, lo)) else (hi * @as(u128, _.k) + @as(u128, lo));
            lo = @as(u64, @truncate(sum)) & _.bitmask;
            hi = sum >> @as(u7, @intCast(_.p));
        }
        return if (lo >= _.m) (lo - _.m) else lo;
    }

    pub fn transform(target: u64): u64 { return _.reduceSingle(target); }
    pub fn residue(target: u64): u64 { return target; }
    pub fn check(target: u64): bool { return target < _.m; }
    pub fn modulus(): u64 { return _.m; }
    pub fn isZero(target: u64): bool { return target == 0; }
    pub fn add(lhs: u64, rhs: u64): u64 { return vanillaAddU64(_.m, lhs, rhs); }
    pub fn sub(lhs: u64, rhs: u64): u64 { return vanillaSubU64(_.m, lhs, rhs); }
    pub fn dbl(target: u64): u64 { return vanillaDblU64(_.m, target); }
    pub fn neg(target: u64): u64 { return vanillaNegU64(_.m, target); }
    pub fn mul(lhs: u64, rhs: u64): u64 {
        if (_.p < 32) { return _.reduceSingle(lhs * rhs); }
        return _.reduceDouble(@as(u128, lhs) * @as(u128, rhs));
    }
    pub fn sqr(target: u64): u64 {
        if (_.p < 32) { return _.reduceSingle(target * target); }
        return _.reduceDouble(@as(u128, target) * @as(u128, target));
    }
    pub fn inv(target: u64): u64? { return invmU64(target, _.m); }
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

/// Modular reducer for (pseudo-)Mersenne moduli `2^P - K` with 128-bit operands (`P <= 128`).
pub struct FixedMersenne {
    p: u8;
    k: u128;
    bitmask: u128;
    m: u128;

    pub static fn new(p: u8, k: u128): FixedMersenne {
        const bitmask: u128 = if (p >= 128) ~@as(u128, 0) else ((@as(u128, 1) << @as(u7, @intCast(p))) -% 1);
        const p1: u128 = if (p >= 128) 0 else (@as(u128, 1) << @as(u7, @intCast(p)));
        const m = p1 -% k;
        return FixedMersenne { p: p, k: k, bitmask: bitmask, m: m };
    }

    pub fn reduceSingle(v: u128): u128 {
        let lo = v & _.bitmask;
        let hi: u128 = if (_.p >= 128) 0 else (v >> @as(u7, @intCast(_.p)));
        while (hi > 0) {
            const sum = if (_.k == 1) (hi + lo) else (hi * _.k + lo);
            lo = sum & _.bitmask;
            hi = if (_.p >= 128) 0 else (sum >> @as(u7, @intCast(_.p)));
        }
        return if (lo >= _.m) (lo - _.m) else lo;
    }

    pub fn reduceDouble(v: udouble): u128 {
        let lo = v.lo & _.bitmask;
        let hi = v.shrU32(@as(u32, _.p));
        while (hi.hi > 0) {
            const sum = if (_.k == 1) hi.addWord(lo) else hi.mulWord(_.k).addWord(lo);
            lo = sum.lo & _.bitmask;
            hi = sum.shrU32(@as(u32, _.p));
        }
        let hi1 = hi.lo;
        while (hi1 > 0) {
            const sum = if (_.k == 1) (hi1 + lo) else (hi1 * _.k + lo);
            lo = sum & _.bitmask;
            hi1 = if (_.p >= 128) 0 else (sum >> @as(u7, @intCast(_.p)));
        }
        return if (lo >= _.m) (lo - _.m) else lo;
    }

    pub fn transform(target: u128): u128 { return _.reduceSingle(target); }
    pub fn residue(target: u128): u128 { return target; }
    pub fn check(target: u128): bool { return target < _.m; }
    pub fn modulus(): u128 { return _.m; }
    pub fn isZero(target: u128): bool { return target == 0; }
    pub fn add(lhs: u128, rhs: u128): u128 { return vanillaAddU128(_.m, lhs, rhs); }
    pub fn sub(lhs: u128, rhs: u128): u128 { return vanillaSubU128(_.m, lhs, rhs); }
    pub fn dbl(target: u128): u128 { return vanillaDblU128(_.m, target); }
    pub fn neg(target: u128): u128 { return vanillaNegU128(_.m, target); }
    pub fn mul(lhs: u128, rhs: u128): u128 {
        if (_.p < 64) { return _.reduceSingle(lhs * rhs); }
        return _.reduceDouble(udouble.wideningMul(lhs, rhs));
    }
    pub fn sqr(target: u128): u128 {
        if (_.p < 64) { return _.reduceSingle(target * target); }
        return _.reduceDouble(udouble.wideningSquare(target));
    }
    pub fn inv(target: u128): u128? { return invmU128(target, _.m); }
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
