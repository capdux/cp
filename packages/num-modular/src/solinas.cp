// Trinomial Solinas modular reducers `2^P1 - 2^P2 + K` (`FixedTrinomialSolinas32`/`64`/`128`).
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/solinas.rs`).

import { udouble } from "./double.cp";
import { invmU32, invmU64, invmU128 } from "./prim.cp";
import {
    vanillaAddU32, vanillaDblU32, vanillaSubU32, vanillaNegU32,
    vanillaAddU64, vanillaDblU64, vanillaSubU64, vanillaNegU64,
    vanillaAddU128, vanillaDblU128, vanillaSubU128, vanillaNegU128,
} from "./reduced.cp";

/// Modular reducer for trinomial Solinas primes `2^P1 - 2^P2 + K` with 32-bit operands.
pub struct FixedTrinomialSolinas32 {
    p1: u8;
    p2: u8;
    k: i32;
    bitmask: u32;
    m: u32;

    pub static fn new(p1: u8, p2: u8, k: i32): FixedTrinomialSolinas32 {
        const bitmask: u32 = if (p1 >= 32) 0xFFFF_FFFF else ((@as(u32, 1) << @as(u5, @intCast(p1))) -% 1);
        const a: u32 = if (p1 >= 32) 0 else (@as(u32, 1) << @as(u5, @intCast(p1)));
        const b: u32 = @as(u32, 1) << @as(u5, @intCast(p2));
        const m: u32 = if (k >= 0) ((a -% b) +% @as(u32, @intCast(k))) else ((a -% b) -% @as(u32, @intCast(-k)));
        return FixedTrinomialSolinas32 { p1: p1, p2: p2, k: k, bitmask: bitmask, m: m };
    }

    pub fn reduceSingle(v_in: u32): u32 {
        let v: u64 = @as(u64, v_in);
        const sh1 = @as(u6, @intCast(_.p1));
        const sh2 = @as(u6, @intCast(_.p2));
        while ((v >> sh1) > 0) {
            const lo = @as(u32, @truncate(v)) & _.bitmask;
            const hi = v >> sh1;
            let sum: u64 = (hi << sh2) + @as(u64, lo);
            if (_.k > 0) {
                sum -= hi * @as(u64, @intCast(_.k));
            } else if (_.k < 0) {
                sum += hi * @as(u64, @intCast(-_.k));
            }
            v = sum;
        }
        const out = @as(u32, @truncate(v));
        return if (out >= _.m) (out - _.m) else out;
    }

    pub fn reduceDouble(v: u64): u32 {
        const sh1 = @as(u6, @intCast(_.p1));
        const sh2 = @as(u6, @intCast(_.p2));
        let lo = @as(u32, @truncate(v)) & _.bitmask;
        let hi = v >> sh1;
        while (hi > 0) {
            let sum: u64 = (hi << sh2) + @as(u64, lo);
            if (_.k > 0) {
                sum -= hi * @as(u64, @intCast(_.k));
            } else if (_.k < 0) {
                sum += hi * @as(u64, @intCast(-_.k));
            }
            lo = @as(u32, @truncate(sum)) & _.bitmask;
            hi = sum >> sh1;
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
        if (_.p1 < 16) { return _.reduceSingle(lhs * rhs); }
        return _.reduceDouble(@as(u64, lhs) * @as(u64, rhs));
    }
    pub fn sqr(target: u32): u32 {
        if (_.p1 < 16) { return _.reduceSingle(target * target); }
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

/// Modular reducer for trinomial Solinas primes `2^P1 - 2^P2 + K` with 64-bit operands.
pub struct FixedTrinomialSolinas64 {
    p1: u8;
    p2: u8;
    k: i64;
    bitmask: u64;
    m: u64;

    pub static fn new(p1: u8, p2: u8, k: i64): FixedTrinomialSolinas64 {
        const bitmask: u64 = if (p1 >= 64) 0xFFFF_FFFF_FFFF_FFFF else ((@as(u64, 1) << @as(u6, @intCast(p1))) -% 1);
        const a: u64 = if (p1 >= 64) 0 else (@as(u64, 1) << @as(u6, @intCast(p1)));
        const b: u64 = @as(u64, 1) << @as(u6, @intCast(p2));
        const m: u64 = if (k >= 0) ((a -% b) +% @as(u64, @intCast(k))) else ((a -% b) -% @as(u64, @intCast(-k)));
        return FixedTrinomialSolinas64 { p1: p1, p2: p2, k: k, bitmask: bitmask, m: m };
    }

    pub fn reduceSingle(v_in: u64): u64 {
        let v: u128 = @as(u128, v_in);
        const sh1 = @as(u7, @intCast(_.p1));
        const sh2 = @as(u7, @intCast(_.p2));
        while ((v >> sh1) > 0) {
            const lo = @as(u64, @truncate(v)) & _.bitmask;
            const hi = v >> sh1;
            let sum: u128 = (hi << sh2) + @as(u128, lo);
            if (_.k > 0) {
                sum -= hi * @as(u128, @intCast(_.k));
            } else if (_.k < 0) {
                sum += hi * @as(u128, @intCast(-_.k));
            }
            v = sum;
        }
        const out = @as(u64, @truncate(v));
        return if (out >= _.m) (out - _.m) else out;
    }

    pub fn reduceDouble(v: u128): u64 {
        const sh1 = @as(u7, @intCast(_.p1));
        const sh2 = @as(u7, @intCast(_.p2));
        let lo = @as(u64, @truncate(v)) & _.bitmask;
        let hi = v >> sh1;
        while (hi > 0) {
            let sum: u128 = (hi << sh2) + @as(u128, lo);
            if (_.k > 0) {
                sum -= hi * @as(u128, @intCast(_.k));
            } else if (_.k < 0) {
                sum += hi * @as(u128, @intCast(-_.k));
            }
            lo = @as(u64, @truncate(sum)) & _.bitmask;
            hi = sum >> sh1;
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
        if (_.p1 < 32) { return _.reduceSingle(lhs * rhs); }
        return _.reduceDouble(@as(u128, lhs) * @as(u128, rhs));
    }
    pub fn sqr(target: u64): u64 {
        if (_.p1 < 32) { return _.reduceSingle(target * target); }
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

/// Modular reducer for trinomial Solinas primes `2^P1 - 2^P2 + K` with 128-bit operands (`P1 <= 127`).
pub struct FixedTrinomialSolinas {
    p1: u8;
    p2: u8;
    k: i128;
    bitmask: u128;
    m: u128;

    pub static fn new(p1: u8, p2: u8, k: i128): FixedTrinomialSolinas {
        const bitmask: u128 = (@as(u128, 1) << @as(u7, @intCast(p1))) -% 1;
        const a: u128 = @as(u128, 1) << @as(u7, @intCast(p1));
        const b: u128 = @as(u128, 1) << @as(u7, @intCast(p2));
        const m: u128 = if (k >= 0) ((a -% b) +% @as(u128, @intCast(k))) else ((a -% b) -% @as(u128, @intCast(-k)));
        return FixedTrinomialSolinas { p1: p1, p2: p2, k: k, bitmask: bitmask, m: m };
    }

    pub fn reduceSingle(v_in: u128): u128 {
        let v = udouble.from(v_in);
        const sh1 = @as(u32, _.p1);
        const sh2 = @as(u32, _.p2);
        while (v.hi > 0 || (v.lo >> @as(u7, @intCast(_.p1))) > 0) {
            const lo = v.lo & _.bitmask;
            const hi = v.shrU32(sh1);
            let sum = hi.shlU32(sh2).addWord(lo);
            if (_.k > 0) {
                sum = sum.sub(hi.mulWord(@as(u128, @intCast(_.k))));
            } else if (_.k < 0) {
                sum = sum.add(hi.mulWord(@as(u128, @intCast(-_.k))));
            }
            v = sum;
        }
        return if (v.lo >= _.m) (v.lo - _.m) else v.lo;
    }

    pub fn reduceDouble(v: udouble): u128 {
        const sh1 = @as(u32, _.p1);
        const sh2 = @as(u32, _.p2);
        let lo = v.lo & _.bitmask;
        let hi = v.shrU32(sh1);
        while (hi.hi > 0 || hi.lo > 0) {
            let sum = hi.shlU32(sh2).addWord(lo);
            if (_.k > 0) {
                sum = sum.sub(hi.mulWord(@as(u128, @intCast(_.k))));
            } else if (_.k < 0) {
                sum = sum.add(hi.mulWord(@as(u128, @intCast(-_.k))));
            }
            lo = sum.lo & _.bitmask;
            hi = sum.shrU32(sh1);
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
        if (_.p1 < 64) { return _.reduceSingle(lhs * rhs); }
        return _.reduceDouble(udouble.wideningMul(lhs, rhs));
    }
    pub fn sqr(target: u128): u128 {
        if (_.p1 < 64) { return _.reduceSingle(target * target); }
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
