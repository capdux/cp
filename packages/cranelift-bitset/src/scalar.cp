// Scalar bitsets built on top of single primitive unsigned integer types.
// Ported 1:1 from Rust `cranelift-bitset` 0.138.1 (`src/scalar.rs`).

const std = @import("std");

/// Iterator over the elements of a `ScalarBitSetU8` (supports forward & reverse).
pub struct ScalarIterU8 {
    bitset: ScalarBitSetU8,

    pub fn next(*_): u8? {
        return _.bitset.popMin();
    }

    pub fn nextBack(*_): u8? {
        return _.bitset.popMax();
    }

    pub fn len(): usize {
        return @as(usize, _.bitset.len());
    }
}

/// A small bitset built on top of a single `u8` (capacity 8 bits: `0..=7`).
pub struct ScalarBitSetU8 {
    pub bits: u8,

    pub static fn new(): ScalarBitSetU8 {
        return ScalarBitSetU8 { bits: 0 };
    }

    pub static fn fromBits(bits: u8): ScalarBitSetU8 {
        return ScalarBitSetU8 { bits: bits };
    }

    /// Construct a bitset with the half-open range `[lo, hi)` inserted.
    pub static fn fromRange(lo: u8, hi: u8): ScalarBitSetU8 {
        std.debug.assert(lo <= hi);
        std.debug.assert(hi <= 8);
        const one: u8 = 1;
        let hi_rng: u8 = 0;
        if (hi >= 1) {
            const s: u3 = @intCast(hi - 1);
            const bit: u8 = one << s;
            hi_rng = bit + (bit - one);
        }
        let lo_rng: u8 = 0;
        if (lo == 8) {
            lo_rng = 0xFF;
        } else {
            const s_lo: u3 = @intCast(lo);
            lo_rng = (one << s_lo) - one;
        }
        return ScalarBitSetU8 { bits: hi_rng - lo_rng };
    }

    pub static fn capacity(): u8 {
        return 8;
    }

    pub fn len(): u8 {
        return @intCast(@popCount(_.bits));
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(i: u8): bool {
        std.debug.assert(i < 8);
        const s: u3 = @intCast(i);
        return (_.bits & (@as(u8, 1) << s)) != 0;
    }

    pub fn insert(*_, i: u8): bool {
        const is_new: bool = !_.contains(i);
        const s: u3 = @intCast(i);
        _.bits = _.bits | (@as(u8, 1) << s);
        return is_new;
    }

    pub fn remove(*_, i: u8): bool {
        const was_present: bool = _.contains(i);
        const s: u3 = @intCast(i);
        _.bits = _.bits & ~(@as(u8, 1) << s);
        return was_present;
    }

    pub fn clear(*_) {
        _.bits = 0;
    }

    pub fn min(): u8? {
        if (_.bits == 0) return null;
        return @intCast(@ctz(_.bits));
    }

    pub fn max(): u8? {
        if (_.bits == 0) return null;
        const lz: u8 = @intCast(@clz(_.bits));
        return 8 - lz - 1;
    }

    pub fn popMin(*_): u8? {
        if (m := _.min()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn popMax(*_): u8? {
        if (m := _.max()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn eql(other: ScalarBitSetU8): bool {
        return _.bits == other.bits;
    }

    pub fn iter(): ScalarIterU8 {
        return ScalarIterU8 { bitset: ScalarBitSetU8 { bits: _.bits } };
    }
}

/// Iterator over the elements of a `ScalarBitSetU16`.
pub struct ScalarIterU16 {
    bitset: ScalarBitSetU16,

    pub fn next(*_): u8? {
        return _.bitset.popMin();
    }

    pub fn nextBack(*_): u8? {
        return _.bitset.popMax();
    }

    pub fn len(): usize {
        return @as(usize, _.bitset.len());
    }
}

/// A small bitset built on top of a single `u16` (capacity 16 bits: `0..=15`).
pub struct ScalarBitSetU16 {
    pub bits: u16,

    pub static fn new(): ScalarBitSetU16 {
        return ScalarBitSetU16 { bits: 0 };
    }

    pub static fn fromBits(bits: u16): ScalarBitSetU16 {
        return ScalarBitSetU16 { bits: bits };
    }

    pub static fn fromRange(lo: u8, hi: u8): ScalarBitSetU16 {
        std.debug.assert(lo <= hi);
        std.debug.assert(hi <= 16);
        const one: u16 = 1;
        let hi_rng: u16 = 0;
        if (hi >= 1) {
            const s: u4 = @intCast(hi - 1);
            const bit: u16 = one << s;
            hi_rng = bit + (bit - one);
        }
        let lo_rng: u16 = 0;
        if (lo == 16) {
            lo_rng = 0xFFFF;
        } else {
            const s_lo: u4 = @intCast(lo);
            lo_rng = (one << s_lo) - one;
        }
        return ScalarBitSetU16 { bits: hi_rng - lo_rng };
    }

    pub static fn capacity(): u8 {
        return 16;
    }

    pub fn len(): u8 {
        return @intCast(@popCount(_.bits));
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(i: u8): bool {
        std.debug.assert(i < 16);
        const s: u4 = @intCast(i);
        return (_.bits & (@as(u16, 1) << s)) != 0;
    }

    pub fn insert(*_, i: u8): bool {
        const is_new: bool = !_.contains(i);
        const s: u4 = @intCast(i);
        _.bits = _.bits | (@as(u16, 1) << s);
        return is_new;
    }

    pub fn remove(*_, i: u8): bool {
        const was_present: bool = _.contains(i);
        const s: u4 = @intCast(i);
        _.bits = _.bits & ~(@as(u16, 1) << s);
        return was_present;
    }

    pub fn clear(*_) {
        _.bits = 0;
    }

    pub fn min(): u8? {
        if (_.bits == 0) return null;
        return @intCast(@ctz(_.bits));
    }

    pub fn max(): u8? {
        if (_.bits == 0) return null;
        const lz: u8 = @intCast(@clz(_.bits));
        return 16 - lz - 1;
    }

    pub fn popMin(*_): u8? {
        if (m := _.min()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn popMax(*_): u8? {
        if (m := _.max()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn eql(other: ScalarBitSetU16): bool {
        return _.bits == other.bits;
    }

    pub fn iter(): ScalarIterU16 {
        return ScalarIterU16 { bitset: ScalarBitSetU16 { bits: _.bits } };
    }
}

/// Iterator over the elements of a `ScalarBitSetU32`.
pub struct ScalarIterU32 {
    bitset: ScalarBitSetU32,

    pub fn next(*_): u8? {
        return _.bitset.popMin();
    }

    pub fn nextBack(*_): u8? {
        return _.bitset.popMax();
    }

    pub fn len(): usize {
        return @as(usize, _.bitset.len());
    }
}

/// A small bitset built on top of a single `u32` (capacity 32 bits: `0..=31`).
pub struct ScalarBitSetU32 {
    pub bits: u32,

    pub static fn new(): ScalarBitSetU32 {
        return ScalarBitSetU32 { bits: 0 };
    }

    pub static fn fromBits(bits: u32): ScalarBitSetU32 {
        return ScalarBitSetU32 { bits: bits };
    }

    pub static fn fromRange(lo: u8, hi: u8): ScalarBitSetU32 {
        std.debug.assert(lo <= hi);
        std.debug.assert(hi <= 32);
        const one: u32 = 1;
        let hi_rng: u32 = 0;
        if (hi >= 1) {
            const s: u5 = @intCast(hi - 1);
            const bit: u32 = one << s;
            hi_rng = bit + (bit - one);
        }
        let lo_rng: u32 = 0;
        if (lo == 32) {
            lo_rng = 0xFFFF_FFFF;
        } else {
            const s_lo: u5 = @intCast(lo);
            lo_rng = (one << s_lo) - one;
        }
        return ScalarBitSetU32 { bits: hi_rng - lo_rng };
    }

    pub static fn capacity(): u8 {
        return 32;
    }

    pub fn len(): u8 {
        return @intCast(@popCount(_.bits));
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(i: u8): bool {
        std.debug.assert(i < 32);
        const s: u5 = @intCast(i);
        return (_.bits & (@as(u32, 1) << s)) != 0;
    }

    pub fn insert(*_, i: u8): bool {
        const is_new: bool = !_.contains(i);
        const s: u5 = @intCast(i);
        _.bits = _.bits | (@as(u32, 1) << s);
        return is_new;
    }

    pub fn remove(*_, i: u8): bool {
        const was_present: bool = _.contains(i);
        const s: u5 = @intCast(i);
        _.bits = _.bits & ~(@as(u32, 1) << s);
        return was_present;
    }

    pub fn clear(*_) {
        _.bits = 0;
    }

    pub fn min(): u8? {
        if (_.bits == 0) return null;
        return @intCast(@ctz(_.bits));
    }

    pub fn max(): u8? {
        if (_.bits == 0) return null;
        const lz: u8 = @intCast(@clz(_.bits));
        return 32 - lz - 1;
    }

    pub fn popMin(*_): u8? {
        if (m := _.min()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn popMax(*_): u8? {
        if (m := _.max()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn eql(other: ScalarBitSetU32): bool {
        return _.bits == other.bits;
    }

    pub fn iter(): ScalarIterU32 {
        return ScalarIterU32 { bitset: ScalarBitSetU32 { bits: _.bits } };
    }
}

/// Iterator over the elements of a `ScalarBitSetU64`.
pub struct ScalarIterU64 {
    bitset: ScalarBitSetU64,

    pub fn next(*_): u8? {
        return _.bitset.popMin();
    }

    pub fn nextBack(*_): u8? {
        return _.bitset.popMax();
    }

    pub fn len(): usize {
        return @as(usize, _.bitset.len());
    }
}

/// A small bitset built on top of a single `u64` (capacity 64 bits: `0..=63`).
pub struct ScalarBitSetU64 {
    pub bits: u64,

    pub static fn new(): ScalarBitSetU64 {
        return ScalarBitSetU64 { bits: 0 };
    }

    pub static fn fromBits(bits: u64): ScalarBitSetU64 {
        return ScalarBitSetU64 { bits: bits };
    }

    pub static fn fromRange(lo: u8, hi: u8): ScalarBitSetU64 {
        std.debug.assert(lo <= hi);
        std.debug.assert(hi <= 64);
        const one: u64 = 1;
        let hi_rng: u64 = 0;
        if (hi >= 1) {
            const s: u6 = @intCast(hi - 1);
            const bit: u64 = one << s;
            hi_rng = bit + (bit - one);
        }
        let lo_rng: u64 = 0;
        if (lo == 64) {
            lo_rng = std.math.maxInt(u64);
        } else {
            const s_lo: u6 = @intCast(lo);
            lo_rng = (one << s_lo) - one;
        }
        return ScalarBitSetU64 { bits: hi_rng - lo_rng };
    }

    pub static fn capacity(): u8 {
        return 64;
    }

    pub fn len(): u8 {
        return @intCast(@popCount(_.bits));
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(i: u8): bool {
        std.debug.assert(i < 64);
        const s: u6 = @intCast(i);
        return (_.bits & (@as(u64, 1) << s)) != 0;
    }

    pub fn insert(*_, i: u8): bool {
        const is_new: bool = !_.contains(i);
        const s: u6 = @intCast(i);
        _.bits = _.bits | (@as(u64, 1) << s);
        return is_new;
    }

    pub fn remove(*_, i: u8): bool {
        const was_present: bool = _.contains(i);
        const s: u6 = @intCast(i);
        _.bits = _.bits & ~(@as(u64, 1) << s);
        return was_present;
    }

    pub fn clear(*_) {
        _.bits = 0;
    }

    pub fn min(): u8? {
        if (_.bits == 0) return null;
        return @intCast(@ctz(_.bits));
    }

    pub fn max(): u8? {
        if (_.bits == 0) return null;
        const lz: u8 = @intCast(@clz(_.bits));
        return 64 - lz - 1;
    }

    pub fn popMin(*_): u8? {
        if (m := _.min()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn popMax(*_): u8? {
        if (m := _.max()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn eql(other: ScalarBitSetU64): bool {
        return _.bits == other.bits;
    }

    pub fn iter(): ScalarIterU64 {
        return ScalarIterU64 { bitset: ScalarBitSetU64 { bits: _.bits } };
    }
}

/// Iterator over the elements of a `ScalarBitSetU128`.
pub struct ScalarIterU128 {
    bitset: ScalarBitSetU128,

    pub fn next(*_): u8? {
        return _.bitset.popMin();
    }

    pub fn nextBack(*_): u8? {
        return _.bitset.popMax();
    }

    pub fn len(): usize {
        return @as(usize, _.bitset.len());
    }
}

/// A small bitset built on top of a single `u128` (capacity 128 bits: `0..=127`).
pub struct ScalarBitSetU128 {
    pub bits: u128,

    pub static fn new(): ScalarBitSetU128 {
        return ScalarBitSetU128 { bits: 0 };
    }

    pub static fn fromBits(bits: u128): ScalarBitSetU128 {
        return ScalarBitSetU128 { bits: bits };
    }

    pub static fn fromRange(lo: u8, hi: u8): ScalarBitSetU128 {
        std.debug.assert(lo <= hi);
        std.debug.assert(hi <= 128);
        const one: u128 = 1;
        let hi_rng: u128 = 0;
        if (hi >= 1) {
            const s: u7 = @intCast(hi - 1);
            const bit: u128 = one << s;
            hi_rng = bit + (bit - one);
        }
        let lo_rng: u128 = 0;
        if (lo == 128) {
            lo_rng = std.math.maxInt(u128);
        } else {
            const s_lo: u7 = @intCast(lo);
            lo_rng = (one << s_lo) - one;
        }
        return ScalarBitSetU128 { bits: hi_rng - lo_rng };
    }

    pub static fn capacity(): u8 {
        return 128;
    }

    pub fn len(): u8 {
        return @intCast(@popCount(_.bits));
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(i: u8): bool {
        std.debug.assert(i < 128);
        const s: u7 = @intCast(i);
        return (_.bits & (@as(u128, 1) << s)) != 0;
    }

    pub fn insert(*_, i: u8): bool {
        const is_new: bool = !_.contains(i);
        const s: u7 = @intCast(i);
        _.bits = _.bits | (@as(u128, 1) << s);
        return is_new;
    }

    pub fn remove(*_, i: u8): bool {
        const was_present: bool = _.contains(i);
        const s: u7 = @intCast(i);
        _.bits = _.bits & ~(@as(u128, 1) << s);
        return was_present;
    }

    pub fn clear(*_) {
        _.bits = 0;
    }

    pub fn min(): u8? {
        if (_.bits == 0) return null;
        return @intCast(@ctz(_.bits));
    }

    pub fn max(): u8? {
        if (_.bits == 0) return null;
        const lz: u8 = @intCast(@clz(_.bits));
        return 128 - lz - 1;
    }

    pub fn popMin(*_): u8? {
        if (m := _.min()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn popMax(*_): u8? {
        if (m := _.max()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn eql(other: ScalarBitSetU128): bool {
        return _.bits == other.bits;
    }

    pub fn iter(): ScalarIterU128 {
        return ScalarIterU128 { bitset: ScalarBitSetU128 { bits: _.bits } };
    }
}

/// Iterator over the elements of a `ScalarBitSetUsize`.
pub struct ScalarIterUsize {
    bitset: ScalarBitSetUsize,

    pub fn next(*_): u8? {
        return _.bitset.popMin();
    }

    pub fn nextBack(*_): u8? {
        return _.bitset.popMax();
    }

    pub fn len(): usize {
        return @as(usize, _.bitset.len());
    }
}

/// A small bitset built on top of a single `usize`.
pub struct ScalarBitSetUsize {
    pub bits: usize,

    pub static fn new(): ScalarBitSetUsize {
        return ScalarBitSetUsize { bits: 0 };
    }

    pub static fn fromBits(bits: usize): ScalarBitSetUsize {
        return ScalarBitSetUsize { bits: bits };
    }

    pub static fn capacity(): u8 {
        return @as(u8, @sizeOf(usize)) * 8;
    }

    pub static fn fromRange(lo: u8, hi: u8): ScalarBitSetUsize {
        const cap: u8 = ScalarBitSetUsize.capacity();
        std.debug.assert(lo <= hi);
        std.debug.assert(hi <= cap);
        const one: usize = 1;
        let hi_rng: usize = 0;
        if (hi >= 1) {
            const bit: usize = one << @intCast(hi - 1);
            hi_rng = bit + (bit - one);
        }
        let lo_rng: usize = 0;
        if (lo == cap) {
            lo_rng = std.math.maxInt(usize);
        } else {
            lo_rng = (one << @intCast(lo)) - one;
        }
        return ScalarBitSetUsize { bits: hi_rng - lo_rng };
    }

    pub fn len(): u8 {
        return @intCast(@popCount(_.bits));
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(i: u8): bool {
        std.debug.assert(i < ScalarBitSetUsize.capacity());
        return (_.bits & (@as(usize, 1) << @intCast(i))) != 0;
    }

    pub fn insert(*_, i: u8): bool {
        const is_new: bool = !_.contains(i);
        _.bits = _.bits | (@as(usize, 1) << @intCast(i));
        return is_new;
    }

    pub fn remove(*_, i: u8): bool {
        const was_present: bool = _.contains(i);
        _.bits = _.bits & ~(@as(usize, 1) << @intCast(i));
        return was_present;
    }

    pub fn clear(*_) {
        _.bits = 0;
    }

    pub fn min(): u8? {
        if (_.bits == 0) return null;
        return @intCast(@ctz(_.bits));
    }

    pub fn max(): u8? {
        if (_.bits == 0) return null;
        const lz: u8 = @intCast(@clz(_.bits));
        return ScalarBitSetUsize.capacity() - lz - 1;
    }

    pub fn popMin(*_): u8? {
        if (m := _.min()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn popMax(*_): u8? {
        if (m := _.max()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn eql(other: ScalarBitSetUsize): bool {
        return _.bits == other.bits;
    }

    pub fn iter(): ScalarIterUsize {
        return ScalarIterUsize { bitset: ScalarBitSetUsize { bits: _.bits } };
    }
}
