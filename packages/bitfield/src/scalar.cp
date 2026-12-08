// Scalar integer `BitRange`, `BitRangeMut`, `Bit`, `BitMut`, and typed bitfield wrappers.
// Ported 1:1 from crates.io/bitfield@0.21.0 src/lib.rs.

const std = @import("std");

/// Verify that `msb >= lsb` (mirrors `check_msb_lsb_order!`).
pub fn checkMsbLsbOrder(msb: usize, lsb: usize): bool {
    return msb >= lsb;
}

/// Compute a 64-bit mask with bits `[lsb..=msb]` set to 1.
pub fn bitMaskU64(msb: usize, lsb: usize): u64 {
    if (msb < lsb || msb >= 64) return 0;
    const width: usize = msb - lsb + 1;
    const base_mask: u64 = if (width >= 64) 0xFFFF_FFFF_FFFF_FFFF else ((@as(u64, 1) << width) - 1);
    return base_mask << lsb;
}

/// Compute a 128-bit mask with bits `[lsb..=msb]` set to 1.
pub fn bitMaskU128(msb: usize, lsb: usize): u128 {
    if (msb < lsb || msb >= 128) return 0;
    const width: usize = msb - lsb + 1;
    const base_mask: u128 = if (width >= 128) ~@as(u128, 0) else ((@as(u128, 1) << width) - 1);
    return base_mask << lsb;
}

/// Sign-extend a `width`-bit unsigned value stored in the low bits of `raw` to `i64`.
pub fn signExtendI64(raw: u64, width: usize): i64 {
    if (width == 0) return 0;
    if (width >= 64) return @bitCast(raw);
    const shift: u6 = @intCast(64 - width);
    const shifted: i64 = @bitCast(raw << shift);
    return shifted >> shift;
}

/// Sign-extend a `width`-bit unsigned value stored in the low bits of `raw` to `i128`.
pub fn signExtendI128(raw: u128, width: usize): i128 {
    if (width == 0) return 0;
    if (width >= 128) return @bitCast(raw);
    const shift: u7 = @intCast(128 - width);
    const shifted: i128 = @bitCast(raw << shift);
    return shifted >> shift;
}

/// Extract unsigned bit range `[lsb..=msb]` from a `u64`.
pub fn bitRangeU64(word: u64, msb: usize, lsb: usize): u64 {
    if (msb < lsb || msb >= 64) return 0;
    const width: usize = msb - lsb + 1;
    const shifted: u64 = word >> lsb;
    if (width >= 64) return shifted;
    const mask: u64 = (@as(u64, 1) << width) - 1;
    return shifted & mask;
}

/// Extract sign-extended bit range `[lsb..=msb]` from a `u64` as `i64`.
pub fn bitRangeI64(word: u64, msb: usize, lsb: usize): i64 {
    if (msb < lsb || msb >= 64) return 0;
    const raw = bitRangeU64(word, msb, lsb);
    return signExtendI64(raw, msb - lsb + 1);
}

/// Return `word` with bit range `[lsb..=msb]` replaced by the low bits of `val`.
pub fn setBitRangeU64(word: u64, msb: usize, lsb: usize, val: u64): u64 {
    if (msb < lsb || msb >= 64) return word;
    const mask = bitMaskU64(msb, lsb);
    return (word & ~mask) | ((val << lsb) & mask);
}

/// Extract unsigned bit range `[lsb..=msb]` from a `u128`.
pub fn bitRangeU128(word: u128, msb: usize, lsb: usize): u128 {
    if (msb < lsb || msb >= 128) return 0;
    const width: usize = msb - lsb + 1;
    const shifted: u128 = word >> lsb;
    if (width >= 128) return shifted;
    const mask: u128 = (@as(u128, 1) << width) - 1;
    return shifted & mask;
}

/// Extract sign-extended bit range `[lsb..=msb]` from a `u128` as `i128`.
pub fn bitRangeI128(word: u128, msb: usize, lsb: usize): i128 {
    if (msb < lsb || msb >= 128) return 0;
    const raw = bitRangeU128(word, msb, lsb);
    return signExtendI128(raw, msb - lsb + 1);
}

/// Return `word` with bit range `[lsb..=msb]` replaced by the low bits of `val`.
pub fn setBitRangeU128(word: u128, msb: usize, lsb: usize, val: u128): u128 {
    if (msb < lsb || msb >= 128) return word;
    const mask = bitMaskU128(msb, lsb);
    return (word & ~mask) | ((val << lsb) & mask);
}

/// 8-bit scalar bitfield wrapper (`struct Name(u8)`).
pub struct BitFieldU8 {
    pub raw: u8,

    pub static fn init(val: u8): BitFieldU8 { return BitFieldU8 { raw: val }; }
    pub static fn zero(): BitFieldU8 { return BitFieldU8 { raw: 0 }; }
    pub static fn fieldMask(msb: usize, lsb: usize): u8 { return @intCast(bitMaskU64(msb, lsb) & 0xFF); }

    pub fn bit(idx: usize): bool {
        if (idx >= 8) return false;
        return ((_.raw >> idx) & 1) != 0;
    }

    pub fn setBit(*_, idx: usize, val: bool) {
        if (idx >= 8) return;
        const m: u8 = @as(u8, 1) << idx;
        if (val) { _.raw |= m; } else { _.raw &= ~m; }
    }

    pub fn bitRange(msb: usize, lsb: usize): u8 {
        if (msb >= 8) return 0;
        return @intCast(bitRangeU64(@as(u64, _.raw), msb, lsb));
    }

    pub fn bitRangeSigned(msb: usize, lsb: usize): i8 {
        if (msb >= 8) return 0;
        return @intCast(bitRangeI64(@as(u64, _.raw), msb, lsb));
    }

    pub fn setBitRange(*_, msb: usize, lsb: usize, val: u8) {
        if (msb >= 8) return;
        _.raw = @intCast(setBitRangeU64(@as(u64, _.raw), msb, lsb, @as(u64, val)) & 0xFF);
    }

    pub fn bitAnd(rhs: BitFieldU8): BitFieldU8 { return BitFieldU8 { raw: _.raw & rhs.raw }; }
    pub fn bitOr(rhs: BitFieldU8): BitFieldU8 { return BitFieldU8 { raw: _.raw | rhs.raw }; }
    pub fn bitXor(rhs: BitFieldU8): BitFieldU8 { return BitFieldU8 { raw: _.raw ^ rhs.raw }; }
    pub fn bitAndAssign(*_, rhs: BitFieldU8) { _.raw &= rhs.raw; }
    pub fn bitOrAssign(*_, rhs: BitFieldU8) { _.raw |= rhs.raw; }
    pub fn bitXorAssign(*_, rhs: BitFieldU8) { _.raw ^= rhs.raw; }
}

/// 16-bit scalar bitfield wrapper (`struct Name(u16)`).
pub struct BitFieldU16 {
    pub raw: u16,

    pub static fn init(val: u16): BitFieldU16 { return BitFieldU16 { raw: val }; }
    pub static fn zero(): BitFieldU16 { return BitFieldU16 { raw: 0 }; }
    pub static fn fieldMask(msb: usize, lsb: usize): u16 { return @intCast(bitMaskU64(msb, lsb) & 0xFFFF); }

    pub fn bit(idx: usize): bool {
        if (idx >= 16) return false;
        return ((_.raw >> idx) & 1) != 0;
    }

    pub fn setBit(*_, idx: usize, val: bool) {
        if (idx >= 16) return;
        const m: u16 = @as(u16, 1) << idx;
        if (val) { _.raw |= m; } else { _.raw &= ~m; }
    }

    pub fn bitRange(msb: usize, lsb: usize): u16 {
        if (msb >= 16) return 0;
        return @intCast(bitRangeU64(@as(u64, _.raw), msb, lsb));
    }

    pub fn bitRangeSigned(msb: usize, lsb: usize): i16 {
        if (msb >= 16) return 0;
        return @intCast(bitRangeI64(@as(u64, _.raw), msb, lsb));
    }

    pub fn setBitRange(*_, msb: usize, lsb: usize, val: u16) {
        if (msb >= 16) return;
        _.raw = @intCast(setBitRangeU64(@as(u64, _.raw), msb, lsb, @as(u64, val)) & 0xFFFF);
    }

    pub fn bitAnd(rhs: BitFieldU16): BitFieldU16 { return BitFieldU16 { raw: _.raw & rhs.raw }; }
    pub fn bitOr(rhs: BitFieldU16): BitFieldU16 { return BitFieldU16 { raw: _.raw | rhs.raw }; }
    pub fn bitXor(rhs: BitFieldU16): BitFieldU16 { return BitFieldU16 { raw: _.raw ^ rhs.raw }; }
    pub fn bitAndAssign(*_, rhs: BitFieldU16) { _.raw &= rhs.raw; }
    pub fn bitOrAssign(*_, rhs: BitFieldU16) { _.raw |= rhs.raw; }
    pub fn bitXorAssign(*_, rhs: BitFieldU16) { _.raw ^= rhs.raw; }
}

/// 32-bit scalar bitfield wrapper (`struct Name(u32)`).
pub struct BitFieldU32 {
    pub raw: u32,

    pub static fn init(val: u32): BitFieldU32 { return BitFieldU32 { raw: val }; }
    pub static fn zero(): BitFieldU32 { return BitFieldU32 { raw: 0 }; }
    pub static fn fieldMask(msb: usize, lsb: usize): u32 { return @intCast(bitMaskU64(msb, lsb) & 0xFFFF_FFFF); }

    pub fn bit(idx: usize): bool {
        if (idx >= 32) return false;
        return ((_.raw >> idx) & 1) != 0;
    }

    pub fn setBit(*_, idx: usize, val: bool) {
        if (idx >= 32) return;
        const m: u32 = @as(u32, 1) << idx;
        if (val) { _.raw |= m; } else { _.raw &= ~m; }
    }

    pub fn bitRange(msb: usize, lsb: usize): u32 {
        if (msb >= 32) return 0;
        return @intCast(bitRangeU64(@as(u64, _.raw), msb, lsb));
    }

    pub fn bitRangeSigned(msb: usize, lsb: usize): i32 {
        if (msb >= 32) return 0;
        return @intCast(bitRangeI64(@as(u64, _.raw), msb, lsb));
    }

    pub fn setBitRange(*_, msb: usize, lsb: usize, val: u32) {
        if (msb >= 32) return;
        _.raw = @intCast(setBitRangeU64(@as(u64, _.raw), msb, lsb, @as(u64, val)) & 0xFFFF_FFFF);
    }

    pub fn bitAnd(rhs: BitFieldU32): BitFieldU32 { return BitFieldU32 { raw: _.raw & rhs.raw }; }
    pub fn bitOr(rhs: BitFieldU32): BitFieldU32 { return BitFieldU32 { raw: _.raw | rhs.raw }; }
    pub fn bitXor(rhs: BitFieldU32): BitFieldU32 { return BitFieldU32 { raw: _.raw ^ rhs.raw }; }
    pub fn bitAndAssign(*_, rhs: BitFieldU32) { _.raw &= rhs.raw; }
    pub fn bitOrAssign(*_, rhs: BitFieldU32) { _.raw |= rhs.raw; }
    pub fn bitXorAssign(*_, rhs: BitFieldU32) { _.raw ^= rhs.raw; }
}

/// 64-bit scalar bitfield wrapper (`struct Name(u64)`).
pub struct BitFieldU64 {
    pub raw: u64,

    pub static fn init(val: u64): BitFieldU64 { return BitFieldU64 { raw: val }; }
    pub static fn zero(): BitFieldU64 { return BitFieldU64 { raw: 0 }; }
    pub static fn fieldMask(msb: usize, lsb: usize): u64 { return bitMaskU64(msb, lsb); }

    pub fn bit(idx: usize): bool {
        if (idx >= 64) return false;
        return ((_.raw >> idx) & 1) != 0;
    }

    pub fn setBit(*_, idx: usize, val: bool) {
        if (idx >= 64) return;
        const m: u64 = @as(u64, 1) << idx;
        if (val) { _.raw |= m; } else { _.raw &= ~m; }
    }

    pub fn bitRange(msb: usize, lsb: usize): u64 { return bitRangeU64(_.raw, msb, lsb); }
    pub fn bitRangeSigned(msb: usize, lsb: usize): i64 { return bitRangeI64(_.raw, msb, lsb); }
    pub fn setBitRange(*_, msb: usize, lsb: usize, val: u64) { _.raw = setBitRangeU64(_.raw, msb, lsb, val); }
    pub fn bitAnd(rhs: BitFieldU64): BitFieldU64 { return BitFieldU64 { raw: _.raw & rhs.raw }; }
    pub fn bitOr(rhs: BitFieldU64): BitFieldU64 { return BitFieldU64 { raw: _.raw | rhs.raw }; }
    pub fn bitXor(rhs: BitFieldU64): BitFieldU64 { return BitFieldU64 { raw: _.raw ^ rhs.raw }; }
    pub fn bitAndAssign(*_, rhs: BitFieldU64) { _.raw &= rhs.raw; }
    pub fn bitOrAssign(*_, rhs: BitFieldU64) { _.raw |= rhs.raw; }
    pub fn bitXorAssign(*_, rhs: BitFieldU64) { _.raw ^= rhs.raw; }
}

/// 128-bit scalar bitfield wrapper (`struct Name(u128)`).
pub struct BitFieldU128 {
    pub raw: u128,

    pub static fn init(val: u128): BitFieldU128 { return BitFieldU128 { raw: val }; }
    pub static fn zero(): BitFieldU128 { return BitFieldU128 { raw: 0 }; }
    pub static fn fieldMask(msb: usize, lsb: usize): u128 { return bitMaskU128(msb, lsb); }

    pub fn bit(idx: usize): bool {
        if (idx >= 128) return false;
        return ((_.raw >> idx) & 1) != 0;
    }

    pub fn setBit(*_, idx: usize, val: bool) {
        if (idx >= 128) return;
        const m: u128 = @as(u128, 1) << idx;
        if (val) { _.raw |= m; } else { _.raw &= ~m; }
    }

    pub fn bitRange(msb: usize, lsb: usize): u128 { return bitRangeU128(_.raw, msb, lsb); }
    pub fn bitRangeSigned(msb: usize, lsb: usize): i128 { return bitRangeI128(_.raw, msb, lsb); }
    pub fn setBitRange(*_, msb: usize, lsb: usize, val: u128) { _.raw = setBitRangeU128(_.raw, msb, lsb, val); }
    pub fn bitAnd(rhs: BitFieldU128): BitFieldU128 { return BitFieldU128 { raw: _.raw & rhs.raw }; }
    pub fn bitOr(rhs: BitFieldU128): BitFieldU128 { return BitFieldU128 { raw: _.raw | rhs.raw }; }
    pub fn bitXor(rhs: BitFieldU128): BitFieldU128 { return BitFieldU128 { raw: _.raw ^ rhs.raw }; }
    pub fn bitAndAssign(*_, rhs: BitFieldU128) { _.raw &= rhs.raw; }
    pub fn bitOrAssign(*_, rhs: BitFieldU128) { _.raw |= rhs.raw; }
    pub fn bitXorAssign(*_, rhs: BitFieldU128) { _.raw ^= rhs.raw; }
}
