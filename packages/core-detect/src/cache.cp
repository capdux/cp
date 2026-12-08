// Atomic bitset cache for runtime CPU feature detection (mirrors core_detect::cache).
const std = @import("std");

pub const BITS_PER_WORD: usize = 31;
pub const UNINIT_WORD: usize = @as(usize, 1) << 31;

/// Initializer bitset representing up to 62 CPU feature flags across two 31-bit words.
pub struct Initializer {
    pub lo: u32,
    pub hi: u32,

    pub static fn init(): Initializer {
        return Initializer{ .lo = 0, .hi = 0 };
    }

    pub fn set(*_, bit: u32) {
        if (bit < 31) {
            const sh: u5 = @intCast(bit);
            _.lo |= @as(u32, 1) << sh;
        } else if (bit < 62) {
            const sh: u5 = @intCast(bit - 31);
            _.hi |= @as(u32, 1) << sh;
        }
    }

    pub fn unset(*_, bit: u32) {
        if (bit < 31) {
            const sh: u5 = @intCast(bit);
            _.lo &= ~(@as(u32, 1) << sh);
        } else if (bit < 62) {
            const sh: u5 = @intCast(bit - 31);
            _.hi &= ~(@as(u32, 1) << sh);
        }
    }

    pub fn testBit(bit: u32): bool {
        if (bit < 31) {
            const sh: u5 = @intCast(bit);
            return (_.lo & (@as(u32, 1) << sh)) != 0;
        }
        if (bit < 62) {
            const sh: u5 = @intCast(bit - 31);
            return (_.hi & (@as(u32, 1) << sh)) != 0;
        }
        return false;
    }

    pub fn countSet(): usize {
        return @popCount(_.lo) + @popCount(_.hi);
    }

    pub fn merge(*_, other: Initializer) {
        _.lo |= other.lo;
        _.hi |= other.hi;
    }
}

/// Lock-free two-word atomic feature cache with lazy one-time initialization.
pub struct FeatureCache {
    pub word0: std.atomic.Value(usize),
    pub word1: std.atomic.Value(usize),

    pub static fn init(): FeatureCache {
        return FeatureCache{
            .word0 = std.atomic.Value(usize).init(UNINIT_WORD),
            .word1 = std.atomic.Value(usize).init(UNINIT_WORD),
        };
    }

    pub fn isInitialized(): bool {
        return _.word0.load(.acquire) != UNINIT_WORD;
    }

    pub fn reset(*_) {
        _.word0.store(UNINIT_WORD, .release);
        _.word1.store(UNINIT_WORD, .release);
    }

    pub fn store(*_, init_bits: Initializer) {
        _.word1.store(@as(usize, init_bits.hi), .release);
        _.word0.store(@as(usize, init_bits.lo), .release);
    }

    pub fn testFeature(*_, bit: u32, detect_fn: *const fn () Initializer): bool {
        let w0 = _.word0.load(.acquire);
        if (w0 == UNINIT_WORD) {
            const detected = detect_fn();
            _.store(detected);
            return detected.testBit(bit);
        }
        if (bit < 31) {
            const sh: u5 = @intCast(bit);
            return (w0 & (@as(usize, 1) << sh)) != 0;
        }
        if (bit < 62) {
            const w1 = _.word1.load(.acquire);
            const sh: u5 = @intCast(bit - 31);
            return (w1 & (@as(usize, 1) << sh)) != 0;
        }
        return false;
    }

    pub fn snapshot(*_, detect_fn: *const fn () Initializer): Initializer {
        let w0 = _.word0.load(.acquire);
        if (w0 == UNINIT_WORD) {
            const detected = detect_fn();
            _.store(detected);
            return detected;
        }
        const w1 = _.word1.load(.acquire);
        return Initializer{
            .lo = @intCast(w0 & 0x7FFF_FFFF),
            .hi = @intCast(w1 & 0x7FFF_FFFF),
        };
    }
}
