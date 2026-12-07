// Word / double-word splitting, merging, widening multiplication and narrowing remainder helpers.
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/word.rs`).

import { udouble } from "./double.cp";

/// Pair of `(lo, hi)` words returned by `split*` helpers.
pub struct PairU8 { lo: u8; hi: u8; }
pub struct PairU16 { lo: u16; hi: u16; }
pub struct PairU32 { lo: u32; hi: u32; }
pub struct PairU64 { lo: u64; hi: u64; }
pub struct PairU128 { lo: u128; hi: u128; }

// ---- u8 (DoubleWord = u16) ----

pub fn onesU8(n: u32): u8 {
    if (n == 0) { return 0; }
    if (n >= 8) { return 0xFF; }
    return @as(u8, 0xFF) >> @as(u3, @intCast(8 - n));
}

pub fn extendU8(w: u8): u16 { return @as(u16, w); }
pub fn lowU8(dw: u16): u8 { return @as(u8, @truncate(dw)); }
pub fn highU8(dw: u16): u8 { return @as(u8, @truncate(dw >> 8)); }
pub fn splitU8(dw: u16): PairU8 { return PairU8 { lo: lowU8(dw), hi: highU8(dw) }; }
pub fn mergeU8(lo: u8, hi: u8): u16 { return extendU8(lo) | (extendU8(hi) << 8); }
pub fn wmulU8(a: u8, b: u8): u16 { return extendU8(a) * extendU8(b); }
pub fn wsqrU8(a: u8): u16 { return extendU8(a) * extendU8(a); }
pub fn nremU8(n: u16, d: u8): u8 { return @as(u8, @truncate(n % extendU8(d))); }

// ---- u16 (DoubleWord = u32) ----

pub fn onesU16(n: u32): u16 {
    if (n == 0) { return 0; }
    if (n >= 16) { return 0xFFFF; }
    return @as(u16, 0xFFFF) >> @as(u4, @intCast(16 - n));
}

pub fn extendU16(w: u16): u32 { return @as(u32, w); }
pub fn lowU16(dw: u32): u16 { return @as(u16, @truncate(dw)); }
pub fn highU16(dw: u32): u16 { return @as(u16, @truncate(dw >> 16)); }
pub fn splitU16(dw: u32): PairU16 { return PairU16 { lo: lowU16(dw), hi: highU16(dw) }; }
pub fn mergeU16(lo: u16, hi: u16): u32 { return extendU16(lo) | (extendU16(hi) << 16); }
pub fn wmulU16(a: u16, b: u16): u32 { return extendU16(a) * extendU16(b); }
pub fn wsqrU16(a: u16): u32 { return extendU16(a) * extendU16(a); }
pub fn nremU16(n: u32, d: u16): u16 { return @as(u16, @truncate(n % extendU16(d))); }

// ---- u32 (DoubleWord = u64) ----

pub fn onesU32(n: u32): u32 {
    if (n == 0) { return 0; }
    if (n >= 32) { return 0xFFFF_FFFF; }
    return @as(u32, 0xFFFF_FFFF) >> @as(u5, @intCast(32 - n));
}

pub fn extendU32(w: u32): u64 { return @as(u64, w); }
pub fn lowU32(dw: u64): u32 { return @as(u32, @truncate(dw)); }
pub fn highU32(dw: u64): u32 { return @as(u32, @truncate(dw >> 32)); }
pub fn splitU32(dw: u64): PairU32 { return PairU32 { lo: lowU32(dw), hi: highU32(dw) }; }
pub fn mergeU32(lo: u32, hi: u32): u64 { return extendU32(lo) | (extendU32(hi) << 32); }
pub fn wmulU32(a: u32, b: u32): u64 { return extendU32(a) * extendU32(b); }
pub fn wsqrU32(a: u32): u64 { return extendU32(a) * extendU32(a); }
pub fn nremU32(n: u64, d: u32): u32 { return @as(u32, @truncate(n % extendU32(d))); }

// ---- u64 (DoubleWord = u128) ----

pub fn onesU64(n: u32): u64 {
    if (n == 0) { return 0; }
    if (n >= 64) { return 0xFFFF_FFFF_FFFF_FFFF; }
    return @as(u64, 0xFFFF_FFFF_FFFF_FFFF) >> @as(u6, @intCast(64 - n));
}

pub fn extendU64(w: u64): u128 { return @as(u128, w); }
pub fn lowU64(dw: u128): u64 { return @as(u64, @truncate(dw)); }
pub fn highU64(dw: u128): u64 { return @as(u64, @truncate(dw >> 64)); }
pub fn splitU64(dw: u128): PairU64 { return PairU64 { lo: lowU64(dw), hi: highU64(dw) }; }
pub fn mergeU64(lo: u64, hi: u64): u128 { return extendU64(lo) | (extendU64(hi) << 64); }
pub fn wmulU64(a: u64, b: u64): u128 { return extendU64(a) * extendU64(b); }
pub fn wsqrU64(a: u64): u128 { return extendU64(a) * extendU64(a); }
pub fn nremU64(n: u128, d: u64): u64 { return @as(u64, @truncate(n % extendU64(d))); }

// ---- u128 (DoubleWord = udouble) ----

pub fn onesU128(n: u32): u128 {
    if (n == 0) { return 0; }
    const max128: u128 = ~@as(u128, 0);
    if (n >= 128) { return max128; }
    return max128 >> @as(u7, @intCast(128 - n));
}

pub fn extendU128(w: u128): udouble { return udouble.from(w); }
pub fn lowU128(dw: udouble): u128 { return dw.lo; }
pub fn highU128(dw: udouble): u128 { return dw.hi; }
pub fn splitU128(dw: udouble): PairU128 { return PairU128 { lo: dw.lo, hi: dw.hi }; }
pub fn mergeU128(lo: u128, hi: u128): udouble { return udouble.fromHalves(lo, hi); }
pub fn wmulU128(a: u128, b: u128): udouble { return udouble.wideningMul(a, b); }
pub fn wsqrU128(a: u128): udouble { return udouble.wideningSquare(a); }
pub fn nremU128(n: udouble, d: u128): u128 { return n.remWord(d); }
