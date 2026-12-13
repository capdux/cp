// packages/compiler-builtins/src/wide_int_div.cp — U256 Wide Integer Arithmetic, Widening Mul & Specialized Div/Rem

const std = @import("std");

pub struct U256 {
    pub lo: u128;
    pub hi: u128;

    pub static fn zero(): U256 { return U256 { lo: 0, hi: 0 }; }
    pub static fn fromU128(v: u128): U256 { return U256 { lo: v, hi: 0 }; }
    pub static fn fromParts(hi: u128, lo: u128): U256 { return U256 { lo: lo, hi: hi }; }

    pub fn isZero(): bool { return _.lo == 0 && _.hi == 0; }

    pub fn add(other: U256): U256 {
        let sum_lo = @addWithOverflow(_.lo, other.lo);
        let carry: u128 = @as(u128, sum_lo[1]);
        return U256 { lo: sum_lo[0], hi: _.hi +% other.hi +% carry };
    }

    pub fn sub(other: U256): U256 {
        let diff_lo = @subWithOverflow(_.lo, other.lo);
        let borrow: u128 = @as(u128, diff_lo[1]);
        return U256 { lo: diff_lo[0], hi: _.hi -% other.hi -% borrow };
    }

    pub fn cmp(other: U256): i32 {
        if (_.hi < other.hi) { return -1; }
        if (_.hi > other.hi) { return 1; }
        if (_.lo < other.lo) { return -1; }
        if (_.lo > other.lo) { return 1; }
        return 0;
    }

    pub fn shl1(): U256 {
        return U256 { lo: _.lo << 1, hi: (_.hi << 1) | (_.lo >> 127) };
    }

    pub fn shr1(): U256 {
        return U256 { lo: (_.lo >> 1) | (_.hi << 127), hi: _.hi >> 1 };
    }

    pub fn leadingZeros(): u32 {
        if (_.hi != 0) { return @as(u32, @clz(_.hi)); }
        return 128 + @as(u32, @clz(_.lo));
    }

    pub fn trailingZeros(): u32 {
        if (_.lo != 0) { return @as(u32, @ctz(_.lo)); }
        return 128 + @as(u32, @ctz(_.hi));
    }
}

pub fn wideningMulU64(a: u64, b: u64): u128 {
    return @as(u128, a) * @as(u128, b);
}

pub fn wideningMulU128(a: u128, b: u128): U256 {
    let a_lo: u128 = a & 0xFFFFFFFFFFFFFFFF;
    let a_hi: u128 = a >> 64;
    let b_lo: u128 = b & 0xFFFFFFFFFFFFFFFF;
    let b_hi: u128 = b >> 64;

    let p0 = a_lo * b_lo;
    let p1 = a_lo * b_hi;
    let p2 = a_hi * b_lo;
    let p3 = a_hi * b_hi;

    let mid = (p0 >> 64) + (p1 & 0xFFFFFFFFFFFFFFFF) + (p2 & 0xFFFFFFFFFFFFFFFF);
    let lo = (p0 & 0xFFFFFFFFFFFFFFFF) | (mid << 64);
    let hi = p3 + (p1 >> 64) + (p2 >> 64) + (mid >> 64);
    return U256 { lo: lo, hi: hi };
}

pub fn leadingZerosU16(x: u16): u32 { return @as(u32, @clz(x)); }
pub fn trailingZerosU16(x: u16): u32 { return @as(u32, @ctz(x)); }
pub fn bitReverseU32(x: u32): u32 { return @bitReverse(x); }
pub fn bitReverseU64(x: u64): u64 { return @bitReverse(x); }
pub fn rotateLeftU32(x: u32, r: u5): u32 { return std.math.rotl(u32, x, r); }
pub fn rotateRightU32(x: u32, r: u5): u32 { return std.math.rotr(u32, x, r); }
pub fn rotateLeftU64(x: u64, r: u6): u64 { return std.math.rotl(u64, x, r); }
pub fn rotateRightU64(x: u64, r: u6): u64 { return std.math.rotr(u64, x, r); }
