// cpu-features::bit_utils — Bitfield extraction & HWCAP flag utilities (ported from google/cpu_features)
const std = @import("std");

/// Extract bits `[msb : lsb]` inclusive from a 32-bit register (`ExtractBitRange`).
pub fn extractBitRangeU32(reg: u32, msb: u5, lsb: u5): u32 {
    if (msb < lsb) return 0;
    let width: u6 = @as(u6, msb) - @as(u6, lsb) + 1;
    let shifted = reg >> lsb;
    if (width >= 32) return shifted;
    let sh: u5 = @intCast(width);
    let mask = (@as(u32, 1) << sh) - 1;
    return shifted & mask;
}

/// Extract bits `[msb : lsb]` inclusive from a 64-bit register.
pub fn extractBitRangeU64(reg: u64, msb: u6, lsb: u6): u64 {
    if (msb < lsb) return 0;
    let width: u7 = @as(u7, msb) - @as(u7, lsb) + 1;
    let shifted = reg >> lsb;
    if (width >= 64) return shifted;
    let sh: u6 = @intCast(width);
    let mask = (@as(u64, 1) << sh) - 1;
    return shifted & mask;
}

/// Test whether a single bit is set in a 32-bit word (`IsBitSet`).
pub fn isBitSetU32(reg: u32, bit: u5): bool {
    return ((reg >> bit) & 1) != 0;
}

/// Test whether a single bit is set in a 64-bit word.
pub fn isBitSetU64(reg: u64, bit: u6): bool {
    return ((reg >> bit) & 1) != 0;
}

/// Set a specific bit in a 32-bit word.
pub fn setBitU32(reg: u32, bit: u5): u32 {
    return reg | (@as(u32, 1) << bit);
}

/// Clear a specific bit in a 32-bit word.
pub fn clearBitU32(reg: u32, bit: u5): u32 {
    return reg & ~(@as(u32, 1) << bit);
}

/// Set a specific bit in a 64-bit word.
pub fn setBitU64(reg: u64, bit: u6): u64 {
    return reg | (@as(u64, 1) << bit);
}

/// Clear a specific bit in a 64-bit word.
pub fn clearBitU64(reg: u64, bit: u6): u64 {
    return reg & ~(@as(u64, 1) << bit);
}

/// Check if all bits in `mask` are set in `value`.
pub fn hasAllBitsU32(value: u32, mask: u32): bool {
    return (value & mask) == mask;
}

/// Check if all bits in `mask` are set in `value` (64-bit).
pub fn hasAllBitsU64(value: u64, mask: u64): bool {
    return (value & mask) == mask;
}

/// Check if any bit in `mask` is set in `value`.
pub fn hasAnyBitU64(value: u64, mask: u64): bool {
    return (value & mask) != 0;
}

/// Count number of set bits in a 64-bit HWCAP mask.
pub fn popcountU64(v: u64): u32 {
    return @popCount(v);
}

/// Count number of set bits in a 32-bit CPUID register.
pub fn popcountU32(v: u32): u32 {
    return @popCount(v);
}

/// Combine two 32-bit halves into a 64-bit register value (e.g. XGETBV edx:eax).
pub fn combineU32Pair(hi: u32, lo: u32): u64 {
    return (@as(u64, hi) << 32) | @as(u64, lo);
}

/// Split a 64-bit register value into `(hi, lo)` 32-bit halves.
pub struct U32Pair {
    pub hi: u32,
    pub lo: u32,
}

pub fn splitU64ToU32Pair(v: u64): U32Pair {
    return U32Pair{
        hi: @truncate(v >> 32),
        lo: @truncate(v),
    };
}

/// Fixed 256-bit feature bitset for generic architecture-agnostic flag operations.
pub struct FeatureBitset256 {
    pub words: [4]u64,

    pub static fn empty(): FeatureBitset256 {
        return FeatureBitset256{ words: std.mem.zeroes([4]u64) };
    }

    pub fn set(*_, idx: u8) {
        let word_idx: usize = @intCast(idx >> 6);
        let bit_idx: u6 = @intCast(idx & 63);
        _.words[word_idx] |= (@as(u64, 1) << bit_idx);
    }

    pub fn clear(*_, idx: u8) {
        let word_idx: usize = @intCast(idx >> 6);
        let bit_idx: u6 = @intCast(idx & 63);
        _.words[word_idx] &= ~(@as(u64, 1) << bit_idx);
    }

    pub fn get(idx: u8): bool {
        let word_idx: usize = @intCast(idx >> 6);
        let bit_idx: u6 = @intCast(idx & 63);
        return ((_.words[word_idx] >> bit_idx) & 1) != 0;
    }

    pub fn count(): u32 {
        return @popCount(_.words[0]) + @popCount(_.words[1]) + @popCount(_.words[2]) + @popCount(_.words[3]);
    }

    pub fn isEmpty(): bool {
        return _.words[0] == 0 and _.words[1] == 0 and _.words[2] == 0 and _.words[3] == 0;
    }

    pub fn unionWith(other: FeatureBitset256): FeatureBitset256 {
        let out = FeatureBitset256.empty();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            out.words[i] = _.words[i] | other.words[i];
        }
        return out;
    }

    pub fn intersectWith(other: FeatureBitset256): FeatureBitset256 {
        let out = FeatureBitset256.empty();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            out.words[i] = _.words[i] & other.words[i];
        }
        return out;
    }

    pub fn isSubsetOf(other: FeatureBitset256): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if ((_.words[i] & other.words[i]) != _.words[i]) return false;
        }
        return true;
    }

    pub fn eql(other: FeatureBitset256): bool {
        return _.words[0] == other.words[0] and
            _.words[1] == other.words[1] and
            _.words[2] == other.words[2] and
            _.words[3] == other.words[3];
    }
}

/// Mask out bits above `max_bit` (inclusive) in a 32-bit word.
pub fn maskLowBitsU32(v: u32, max_bit: u5): u32 {
    if (max_bit == 31) return v;
    let sh: u5 = max_bit + 1;
    return v & ((@as(u32, 1) << sh) - 1);
}

/// Mask out bits above `max_bit` (inclusive) in a 64-bit word.
pub fn maskLowBitsU64(v: u64, max_bit: u6): u64 {
    if (max_bit == 63) return v;
    let sh: u6 = max_bit + 1;
    return v & ((@as(u64, 1) << sh) - 1);
}

/// Byte-swap helper for big-endian / little-endian auxv reading.
pub fn readU32Endian(bytes: []const u8, offset: usize, little_endian: bool): u32? {
    if (offset + 4 > bytes.len) return null;
    let slice = bytes[offset .. offset + 4][0..4];
    return std.mem.readInt(u32, slice, if (little_endian) .little else .big);
}

pub fn readU64Endian(bytes: []const u8, offset: usize, little_endian: bool): u64? {
    if (offset + 8 > bytes.len) return null;
    let slice = bytes[offset .. offset + 8][0..8];
    return std.mem.readInt(u64, slice, if (little_endian) .little else .big);
}
