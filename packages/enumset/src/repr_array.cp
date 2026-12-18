// Multi-word `[N]u64` array bitset representations (`ArrayRepr4` = 256 bits, `ArrayRepr8` = 512 bits)
// mirroring `enumset/src/repr/array.rs`.

const std = @import("std");

/// Double-ended iterator over set bit indices of a 256-bit (`[4]u64`) array representation.
pub struct ArrayIter4 {
    words: [4]u64,
    front_idx: usize,
    back_idx: usize,

    pub static fn init(words: [4]u64): ArrayIter4 {
        return ArrayIter4 { words: words, front_idx: 0, back_idx: 4 };
    }

    pub fn len(): usize {
        let total: usize = 0;
        let i = _.front_idx;
        while (i < _.back_idx) {
            total += @as(usize, @intCast(@popCount(_.words[i])));
            i += 1;
        }
        return total;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn next(*_): usize? {
        while (_.front_idx < _.back_idx) {
            const w = _.words[_.front_idx];
            if (w != 0) {
                const tz: usize = @intCast(@ctz(w));
                _.words[_.front_idx] = w & (w - 1);
                return _.front_idx * 64 + tz;
            }
            _.front_idx += 1;
        }
        return null;
    }

    pub fn nextBack(*_): usize? {
        while (_.back_idx > _.front_idx) {
            const idx = _.back_idx - 1;
            const w = _.words[idx];
            if (w != 0) {
                const lz: usize = @intCast(@clz(w));
                const bit: usize = 63 - lz;
                const shift: u6 = @intCast(bit);
                _.words[idx] = w & ~(@as(u64, 1) << shift);
                return idx * 64 + bit;
            }
            _.back_idx -= 1;
        }
        return null;
    }
}

/// Fixed 256-bit (`[4]u64`) bitset representation mirroring `enumset::repr::ArrayRepr<4>`.
pub struct ArrayRepr4 {
    pub const WORD_COUNT: usize = 4;
    pub const BIT_WIDTH: usize = 256;

    pub words: [4]u64 = [0, 0, 0, 0],

    pub static fn empty(): ArrayRepr4 {
        return ArrayRepr4 { words: [0, 0, 0, 0] };
    }

    pub static fn allBits(): ArrayRepr4 {
        const all = ~@as(u64, 0);
        return ArrayRepr4 { words: [all, all, all, all] };
    }

    pub static fn fromWords(words: [4]u64): ArrayRepr4 {
        return ArrayRepr4 { words: words };
    }

    pub static fn maskOfCount(count: usize): ArrayRepr4 {
        let res = ArrayRepr4.empty();
        let rem = if (count > BIT_WIDTH) BIT_WIDTH else count;
        let i: usize = 0;
        while (i < 4 and rem > 0) {
            if (rem >= 64) {
                res.words[i] = ~@as(u64, 0);
                rem -= 64;
            } else {
                const shift: u6 = @intCast(rem);
                res.words[i] = (@as(u64, 1) << shift) - 1;
                rem = 0;
            }
            i += 1;
        }
        return res;
    }

    pub static fn singleBit(bit: usize): ArrayRepr4 {
        let res = ArrayRepr4.empty();
        res.addBit(bit);
        return res;
    }

    pub fn isEmpty(): bool {
        return _.words[0] == 0 and _.words[1] == 0 and _.words[2] == 0 and _.words[3] == 0;
    }

    pub fn countOnes(): usize {
        return @as(usize, @intCast(@popCount(_.words[0]))) +
            @as(usize, @intCast(@popCount(_.words[1]))) +
            @as(usize, @intCast(@popCount(_.words[2]))) +
            @as(usize, @intCast(@popCount(_.words[3])));
    }

    pub fn trailingZeros(): usize {
        for (i of 0..4) {
            if (_.words[i] != 0) {
                return @as(usize, @intCast(i)) * 64 + @as(usize, @intCast(@ctz(_.words[i])));
            }
        }
        return BIT_WIDTH;
    }

    pub fn leadingZeros(): usize {
        let i: usize = 4;
        while (i > 0) {
            i -= 1;
            if (_.words[i] != 0) {
                return (3 - i) * 64 + @as(usize, @intCast(@clz(_.words[i])));
            }
        }
        return BIT_WIDTH;
    }

    pub fn hasBit(bit: usize): bool {
        if (bit >= BIT_WIDTH) return false;
        const shift: u6 = @intCast(bit % 64);
        return (_.words[bit / 64] & (@as(u64, 1) << shift)) != 0;
    }

    pub fn addBit(*_, bit: usize) {
        if (bit >= BIT_WIDTH) return;
        const shift: u6 = @intCast(bit % 64);
        _.words[bit / 64] |= (@as(u64, 1) << shift);
    }

    pub fn removeBit(*_, bit: usize) {
        if (bit >= BIT_WIDTH) return;
        const shift: u6 = @intCast(bit % 64);
        _.words[bit / 64] &= ~(@as(u64, 1) << shift);
    }

    pub fn toggleBit(*_, bit: usize) {
        if (bit >= BIT_WIDTH) return;
        const shift: u6 = @intCast(bit % 64);
        _.words[bit / 64] ^= (@as(u64, 1) << shift);
    }

    pub fn bitAnd(other: ArrayRepr4): ArrayRepr4 {
        return ArrayRepr4 {
            words: [
                _.words[0] & other.words[0],
                _.words[1] & other.words[1],
                _.words[2] & other.words[2],
                _.words[3] & other.words[3],
            ],
        };
    }

    pub fn bitOr(other: ArrayRepr4): ArrayRepr4 {
        return ArrayRepr4 {
            words: [
                _.words[0] | other.words[0],
                _.words[1] | other.words[1],
                _.words[2] | other.words[2],
                _.words[3] | other.words[3],
            ],
        };
    }

    pub fn bitXor(other: ArrayRepr4): ArrayRepr4 {
        return ArrayRepr4 {
            words: [
                _.words[0] ^ other.words[0],
                _.words[1] ^ other.words[1],
                _.words[2] ^ other.words[2],
                _.words[3] ^ other.words[3],
            ],
        };
    }

    pub fn bitNot(): ArrayRepr4 {
        return ArrayRepr4 {
            words: [~_.words[0], ~_.words[1], ~_.words[2], ~_.words[3]],
        };
    }

    pub fn bitAndNot(other: ArrayRepr4): ArrayRepr4 {
        return ArrayRepr4 {
            words: [
                _.words[0] & ~other.words[0],
                _.words[1] & ~other.words[1],
                _.words[2] & ~other.words[2],
                _.words[3] & ~other.words[3],
            ],
        };
    }

    pub fn eql(other: ArrayRepr4): bool {
        return _.words[0] == other.words[0] and
            _.words[1] == other.words[1] and
            _.words[2] == other.words[2] and
            _.words[3] == other.words[3];
    }

    pub fn order(other: ArrayRepr4): std.math.Order {
        let i: usize = 4;
        while (i > 0) {
            i -= 1;
            if (_.words[i] < other.words[i]) return .lt;
            if (_.words[i] > other.words[i]) return .gt;
        }
        return .eq;
    }

    pub fn firstBit(): usize? {
        const tz = _.trailingZeros();
        if (tz >= BIT_WIDTH) return null;
        return tz;
    }

    pub fn lastBit(): usize? {
        const lz = _.leadingZeros();
        if (lz >= BIT_WIDTH) return null;
        return BIT_WIDTH - 1 - lz;
    }

    pub fn iter(): ArrayIter4 {
        return ArrayIter4.init(_.words);
    }

    pub fn toU64(): u64? {
        if (_.words[1] != 0 or _.words[2] != 0 or _.words[3] != 0) return null;
        return _.words[0];
    }

    pub fn toU64Truncated(): u64 {
        return _.words[0];
    }

    pub fn toU128(): u128? {
        if (_.words[2] != 0 or _.words[3] != 0) return null;
        return @as(u128, _.words[0]) | (@as(u128, _.words[1]) << 64);
    }

    pub fn toU128Truncated(): u128 {
        return @as(u128, _.words[0]) | (@as(u128, _.words[1]) << 64);
    }

    pub static fn fromU64Truncated(v: u64): ArrayRepr4 {
        return ArrayRepr4 { words: [v, 0, 0, 0] };
    }

    pub static fn fromU128Truncated(v: u128): ArrayRepr4 {
        return ArrayRepr4 { words: [@truncate(v), @truncate(v >> 64), 0, 0] };
    }

    pub fn toBytesLe(out: []u8): usize {
        if (out.len < 32) return 0;
        for (i of 0..4) {
            std.mem.writeInt(u64, out[i * 8 ..][0..8], _.words[i], .little);
        }
        return 32;
    }

    pub static fn fromBytesLe(bytes: []const u8): ArrayRepr4 {
        let res = ArrayRepr4.empty();
        for (i of 0..4) {
            const off = i * 8;
            if (off + 8 <= bytes.len) {
                res.words[i] = std.mem.readInt(u64, bytes[off..][0..8], .little);
            } else if (off < bytes.len) {
                let tmp: [8]u8 = std.mem.zeroes([8]u8);
                @memcpy(tmp[0 .. bytes.len - off], bytes[off..]);
                res.words[i] = std.mem.readInt(u64, &tmp, .little);
            }
        }
        return res;
    }

    pub fn hash64(): u64 {
        let h: u64 = 0x517CC1B727220A95;
        for (i of 0..4) {
            let x = _.words[i];
            x ^= x >> 30;
            x *%= 0xBF58476D1CE4E5B9;
            h = (h *% 0x9E3779B97F4A7C15) ^ x;
        }
        return h;
    }
}

/// Double-ended iterator over set bit indices of a 512-bit (`[8]u64`) array representation.
pub struct ArrayIter8 {
    words: [8]u64,
    front_idx: usize,
    back_idx: usize,

    pub static fn init(words: [8]u64): ArrayIter8 {
        return ArrayIter8 { words: words, front_idx: 0, back_idx: 8 };
    }

    pub fn len(): usize {
        let total: usize = 0;
        let i = _.front_idx;
        while (i < _.back_idx) {
            total += @as(usize, @intCast(@popCount(_.words[i])));
            i += 1;
        }
        return total;
    }

    pub fn next(*_): usize? {
        while (_.front_idx < _.back_idx) {
            const w = _.words[_.front_idx];
            if (w != 0) {
                const tz: usize = @intCast(@ctz(w));
                _.words[_.front_idx] = w & (w - 1);
                return _.front_idx * 64 + tz;
            }
            _.front_idx += 1;
        }
        return null;
    }

    pub fn nextBack(*_): usize? {
        while (_.back_idx > _.front_idx) {
            const idx = _.back_idx - 1;
            const w = _.words[idx];
            if (w != 0) {
                const lz: usize = @intCast(@clz(w));
                const bit: usize = 63 - lz;
                const shift: u6 = @intCast(bit);
                _.words[idx] = w & ~(@as(u64, 1) << shift);
                return idx * 64 + bit;
            }
            _.back_idx -= 1;
        }
        return null;
    }
}

/// Fixed 512-bit (`[8]u64`) bitset representation mirroring `enumset::repr::ArrayRepr<8>`.
pub struct ArrayRepr8 {
    pub const WORD_COUNT: usize = 8;
    pub const BIT_WIDTH: usize = 512;

    pub words: [8]u64 = [0, 0, 0, 0, 0, 0, 0, 0],

    pub static fn empty(): ArrayRepr8 {
        return ArrayRepr8 { words: [0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub static fn allBits(): ArrayRepr8 {
        const all = ~@as(u64, 0);
        return ArrayRepr8 { words: [all, all, all, all, all, all, all, all] };
    }

    pub static fn maskOfCount(count: usize): ArrayRepr8 {
        let res = ArrayRepr8.empty();
        let rem = if (count > BIT_WIDTH) BIT_WIDTH else count;
        let i: usize = 0;
        while (i < 8 and rem > 0) {
            if (rem >= 64) {
                res.words[i] = ~@as(u64, 0);
                rem -= 64;
            } else {
                const shift: u6 = @intCast(rem);
                res.words[i] = (@as(u64, 1) << shift) - 1;
                rem = 0;
            }
            i += 1;
        }
        return res;
    }

    pub fn isEmpty(): bool {
        for (i of 0..8) {
            if (_.words[i] != 0) return false;
        }
        return true;
    }

    pub fn countOnes(): usize {
        let total: usize = 0;
        for (i of 0..8) {
            total += @as(usize, @intCast(@popCount(_.words[i])));
        }
        return total;
    }

    pub fn hasBit(bit: usize): bool {
        if (bit >= BIT_WIDTH) return false;
        const shift: u6 = @intCast(bit % 64);
        return (_.words[bit / 64] & (@as(u64, 1) << shift)) != 0;
    }

    pub fn addBit(*_, bit: usize) {
        if (bit >= BIT_WIDTH) return;
        const shift: u6 = @intCast(bit % 64);
        _.words[bit / 64] |= (@as(u64, 1) << shift);
    }

    pub fn removeBit(*_, bit: usize) {
        if (bit >= BIT_WIDTH) return;
        const shift: u6 = @intCast(bit % 64);
        _.words[bit / 64] &= ~(@as(u64, 1) << shift);
    }

    pub fn bitAnd(other: ArrayRepr8): ArrayRepr8 {
        let res = ArrayRepr8.empty();
        for (i of 0..8) { res.words[i] = _.words[i] & other.words[i]; }
        return res;
    }

    pub fn bitOr(other: ArrayRepr8): ArrayRepr8 {
        let res = ArrayRepr8.empty();
        for (i of 0..8) { res.words[i] = _.words[i] | other.words[i]; }
        return res;
    }

    pub fn bitXor(other: ArrayRepr8): ArrayRepr8 {
        let res = ArrayRepr8.empty();
        for (i of 0..8) { res.words[i] = _.words[i] ^ other.words[i]; }
        return res;
    }

    pub fn bitAndNot(other: ArrayRepr8): ArrayRepr8 {
        let res = ArrayRepr8.empty();
        for (i of 0..8) { res.words[i] = _.words[i] & ~other.words[i]; }
        return res;
    }

    pub fn bitNot(): ArrayRepr8 {
        let res = ArrayRepr8.empty();
        for (i of 0..8) { res.words[i] = ~_.words[i]; }
        return res;
    }

    pub fn eql(other: ArrayRepr8): bool {
        for (i of 0..8) {
            if (_.words[i] != other.words[i]) return false;
        }
        return true;
    }

    pub fn iter(): ArrayIter8 {
        return ArrayIter8.init(_.words);
    }
}
