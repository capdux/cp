// Extended multi-word array representations (`ArrayRepr2` = 128-bit, `ArrayRepr16` = 1024-bit)
// and big-endian / shift utilities mirroring `enumset/src/repr/array.rs`.

const std = @import("std");

/// Double-ended iterator over set bit indices of a 128-bit (`[2]u64`) array representation.
pub struct ArrayIter2 {
    words: [2]u64,
    front_idx: usize,
    back_idx: usize,

    pub static fn init(words: [2]u64): ArrayIter2 {
        return ArrayIter2 { words: words, front_idx: 0, back_idx: 2 };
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

/// Fixed 128-bit (`[2]u64`) bitset representation mirroring `enumset::repr::ArrayRepr<2>`.
pub struct ArrayRepr2 {
    pub const WORD_COUNT: usize = 2;
    pub const BIT_WIDTH: usize = 128;

    pub words: [2]u64 = [0, 0],

    pub static fn empty(): ArrayRepr2 {
        return ArrayRepr2 { words: [0, 0] };
    }

    pub static fn allBits(): ArrayRepr2 {
        const all = ~@as(u64, 0);
        return ArrayRepr2 { words: [all, all] };
    }

    pub static fn fromWords(words: [2]u64): ArrayRepr2 {
        return ArrayRepr2 { words: words };
    }

    pub static fn maskOfCount(count: usize): ArrayRepr2 {
        let res = ArrayRepr2.empty();
        let rem = if (count > BIT_WIDTH) BIT_WIDTH else count;
        let i: usize = 0;
        while (i < 2 and rem > 0) {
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
        return _.words[0] == 0 and _.words[1] == 0;
    }

    pub fn countOnes(): usize {
        return @as(usize, @intCast(@popCount(_.words[0]))) +
            @as(usize, @intCast(@popCount(_.words[1])));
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

    pub fn bitAnd(other: ArrayRepr2): ArrayRepr2 {
        return ArrayRepr2 { words: [_.words[0] & other.words[0], _.words[1] & other.words[1]] };
    }

    pub fn bitOr(other: ArrayRepr2): ArrayRepr2 {
        return ArrayRepr2 { words: [_.words[0] | other.words[0], _.words[1] | other.words[1]] };
    }

    pub fn bitXor(other: ArrayRepr2): ArrayRepr2 {
        return ArrayRepr2 { words: [_.words[0] ^ other.words[0], _.words[1] ^ other.words[1]] };
    }

    pub fn bitAndNot(other: ArrayRepr2): ArrayRepr2 {
        return ArrayRepr2 { words: [_.words[0] & ~other.words[0], _.words[1] & ~other.words[1]] };
    }

    pub fn bitNot(): ArrayRepr2 {
        return ArrayRepr2 { words: [~_.words[0], ~_.words[1]] };
    }

    pub fn eql(other: ArrayRepr2): bool {
        return _.words[0] == other.words[0] and _.words[1] == other.words[1];
    }

    pub fn toU128(): u128 {
        return @as(u128, _.words[0]) | (@as(u128, _.words[1]) << 64);
    }

    pub static fn fromU128(v: u128): ArrayRepr2 {
        return ArrayRepr2 { words: [@truncate(v), @truncate(v >> 64)] };
    }

    pub fn toBytesBe(out: []u8): usize {
        if (out.len < 16) return 0;
        std.mem.writeInt(u64, out[0..8], _.words[1], .big);
        std.mem.writeInt(u64, out[8..16], _.words[0], .big);
        return 16;
    }

    pub static fn fromBytesBe(bytes: []const u8): ArrayRepr2 {
        if (bytes.len < 16) return ArrayRepr2.empty();
        return ArrayRepr2 {
            words: [
                std.mem.readInt(u64, bytes[8..16], .big),
                std.mem.readInt(u64, bytes[0..8], .big),
            ],
        };
    }

    pub fn iter(): ArrayIter2 {
        return ArrayIter2.init(_.words);
    }
}

/// Double-ended iterator over set bit indices of a 1024-bit (`[16]u64`) array representation.
pub struct ArrayIter16 {
    words: [16]u64,
    front_idx: usize,
    back_idx: usize,

    pub static fn init(words: [16]u64): ArrayIter16 {
        return ArrayIter16 { words: words, front_idx: 0, back_idx: 16 };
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

/// Fixed 1024-bit (`[16]u64`) bitset representation mirroring `enumset::repr::ArrayRepr<16>`.
pub struct ArrayRepr16 {
    pub const WORD_COUNT: usize = 16;
    pub const BIT_WIDTH: usize = 1024;

    pub words: [16]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],

    pub static fn empty(): ArrayRepr16 {
        return ArrayRepr16 { words: std.mem.zeroes([16]u64) };
    }

    pub static fn allBits(): ArrayRepr16 {
        let res = ArrayRepr16.empty();
        for (i of 0..16) { res.words[i] = ~@as(u64, 0); }
        return res;
    }

    pub fn isEmpty(): bool {
        for (i of 0..16) {
            if (_.words[i] != 0) return false;
        }
        return true;
    }

    pub fn countOnes(): usize {
        let total: usize = 0;
        for (i of 0..16) {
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

    pub fn bitAnd(other: ArrayRepr16): ArrayRepr16 {
        let res = ArrayRepr16.empty();
        for (i of 0..16) { res.words[i] = _.words[i] & other.words[i]; }
        return res;
    }

    pub fn bitOr(other: ArrayRepr16): ArrayRepr16 {
        let res = ArrayRepr16.empty();
        for (i of 0..16) { res.words[i] = _.words[i] | other.words[i]; }
        return res;
    }

    pub fn bitXor(other: ArrayRepr16): ArrayRepr16 {
        let res = ArrayRepr16.empty();
        for (i of 0..16) { res.words[i] = _.words[i] ^ other.words[i]; }
        return res;
    }

    pub fn bitAndNot(other: ArrayRepr16): ArrayRepr16 {
        let res = ArrayRepr16.empty();
        for (i of 0..16) { res.words[i] = _.words[i] & ~other.words[i]; }
        return res;
    }

    pub fn eql(other: ArrayRepr16): bool {
        for (i of 0..16) {
            if (_.words[i] != other.words[i]) return false;
        }
        return true;
    }

    pub fn iter(): ArrayIter16 {
        return ArrayIter16.init(_.words);
    }
}
