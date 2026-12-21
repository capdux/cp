// Mnemonist 0.40.8 — BitSet & BitVector
// Migrated from bit-set.js and bit-vector.js.
// Compact u32-word-backed bit arrays with hardware popcount, rank, select, flip,
// bitwise algebra, and dynamic growth.

const std = @import("std");

// ============================================================================
// 1. BitSet (bit-set.js) — Fixed-Length Bit Set
// ============================================================================

/// Fixed-length bit array backed by packed `u32` words.
/// Provides O(1) get/set/reset/flip/testBit and word-accelerated popcount,
/// rank, select, bitwise set algebra, and next-set-bit iteration.
pub struct BitSet {
    words: []u32,
    length: usize,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate a zero-initialized BitSet of `length` bits.
    pub static fn init(allocator: std.mem.Allocator, length: usize): BitSet! {
        const num_words = (length + 31) / 32;
        let words = try unsafe { allocator.alloc(u32, num_words) };
        @memset(words, 0);
        return BitSet{
            words: words,
            length: length,
            allocator: allocator,
        };
    }

    /// Clone an existing BitSet.
    pub fn clone(allocator: std.mem.Allocator): BitSet! {
        let words = try unsafe { allocator.alloc(u32, _.words.len) };
        if (_.words.len > 0) {
            @memcpy(words, _.words);
        }
        return BitSet{
            words: words,
            length: _.length,
            allocator: allocator,
        };
    }

    /// Free the backing word array.
    pub fn deinit(*_) {
        if (_.words.len > 0) {
            unsafe { _.allocator.free(_.words); }
        }
        _.words = [];
        _.length = 0;
    }

    /// Total bit length of this BitSet.
    pub fn bitLength(): usize {
        return _.length;
    }

    /// Mask off any unused trailing bits in the final word.
    fn maskTail(*_) {
        if (_.words.len == 0) return;
        const rem = _.length & 31;
        if (rem != 0) {
            const shift: u5 = rem as u5;
            const mask: u32 = (@as(u32, 1) << shift) - 1;
            _.words[_.words.len - 1] &= mask;
        }
    }

    /// Read bit at `index` as `u1` (`0` or `1`). Returns `0` if out of bounds.
    pub fn get(index: usize): u1 {
        if (index >= _.length) return 0;
        const w = _.words[index >> 5];
        const bit: u5 = (index & 31) as u5;
        return if ((w & (@as(u32, 1) << bit)) != 0) 1 else 0;
    }

    /// Test bit at `index` as `bool`.
    pub fn testBit(index: usize): bool {
        return _.get(index) == 1;
    }

    /// Set bit at `index` to `1` (or `value` if provided).
    pub fn set(*_, index: usize, value: u1 = 1) {
        if (index >= _.length) return;
        const w_idx = index >> 5;
        const bit: u5 = (index & 31) as u5;
        const mask: u32 = @as(u32, 1) << bit;
        if (value == 1) {
            _.words[w_idx] |= mask;
        } else {
            _.words[w_idx] &= ~mask;
        }
    }

    /// Clear bit at `index` to `0`.
    pub fn reset(*_, index: usize) {
        if (index >= _.length) return;
        const w_idx = index >> 5;
        const bit: u5 = (index & 31) as u5;
        _.words[w_idx] &= ~(@as(u32, 1) << bit);
    }

    /// Flip (toggle) bit at `index`.
    pub fn flip(*_, index: usize) {
        if (index >= _.length) return;
        const w_idx = index >> 5;
        const bit: u5 = (index & 31) as u5;
        _.words[w_idx] ^= (@as(u32, 1) << bit);
    }

    /// Set all bits to `0`.
    pub fn clear(*_) {
        @memset(_.words, 0);
    }

    /// Set all bits in `[0, length)` to `1`.
    pub fn fill(*_) {
        @memset(_.words, 0xFFFF_FFFF);
        _.maskTail();
    }

    /// Invert all bits in `[0, length)`.
    pub fn invert(*_) {
        let i: usize = 0;
        while (i < _.words.len) : (i += 1) {
            _.words[i] = ~_.words[i];
        }
        _.maskTail();
    }

    /// Count total number of set 1-bits (popcount / Hamming weight).
    pub fn count(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.words.len) : (i += 1) {
            total += usize(@popCount(_.words[i]));
        }
        return total;
    }

    /// Alias for `count()`.
    pub fn popcount(): usize {
        return _.count();
    }

    /// Returns true if zero bits are set.
    pub fn isEmpty(): bool {
        let i: usize = 0;
        while (i < _.words.len) : (i += 1) {
            if (_.words[i] != 0) return false;
        }
        return true;
    }

    /// Rank(index): number of 1-bits strictly before `index` (in `[0, index)`).
    pub fn rank(index: usize): usize {
        if (index == 0) return 0;
        const clamped = if (index > _.length) _.length else index;
        const full_words = clamped >> 5;
        const rem_bits = clamped & 31;

        let total: usize = 0;
        let i: usize = 0;
        while (i < full_words) : (i += 1) {
            total += usize(@popCount(_.words[i]));
        }
        if (rem_bits > 0 && full_words < _.words.len) {
            const shift: u5 = rem_bits as u5;
            const mask: u32 = (@as(u32, 1) << shift) - 1;
            total += usize(@popCount(_.words[full_words] & mask));
        }
        return total;
    }

    /// Select(k): 0-based bit index of the `k`-th set bit (1-based `k`), or null if fewer than `k` bits set.
    pub fn select(k: usize): usize? {
        if (k == 0) return null;
        let remaining = k;
        let w_idx: usize = 0;
        while (w_idx < _.words.len) : (w_idx += 1) {
            let w = _.words[w_idx];
            if (w == 0) continue;
            const pc: usize = usize(@popCount(w));
            if (remaining > pc) {
                remaining -= pc;
                continue;
            }
            while (w != 0) {
                const tz: usize = usize(@ctz(w));
                if (remaining == 1) {
                    const pos = (w_idx << 5) + tz;
                    return if (pos < _.length) pos else null;
                }
                remaining -= 1;
                w &= w - 1;
            }
        }
        return null;
    }

    /// Return the index of the first (lowest) set bit, or null if empty.
    pub fn firstSet(): usize? {
        let w_idx: usize = 0;
        while (w_idx < _.words.len) : (w_idx += 1) {
            const w = _.words[w_idx];
            if (w != 0) {
                const pos = (w_idx << 5) + usize(@ctz(w));
                return if (pos < _.length) pos else null;
            }
        }
        return null;
    }

    /// Return the index of the last (highest) set bit, or null if empty.
    pub fn lastSet(): usize? {
        if (_.words.len == 0) return null;
        let w_idx = _.words.len;
        while (w_idx > 0) {
            w_idx -= 1;
            const w = _.words[w_idx];
            if (w != 0) {
                const highest: usize = 31 - usize(@clz(w));
                const pos = (w_idx << 5) + highest;
                return if (pos < _.length) pos else null;
            }
        }
        return null;
    }

    /// Return the index of the first set bit at or after `from_index`, or null.
    pub fn nextSet(from_index: usize): usize? {
        if (from_index >= _.length) return null;
        let w_idx = from_index >> 5;
        const bit_off: u5 = (from_index & 31) as u5;
        const first_mask: u32 = ~((@as(u32, 1) << bit_off) - 1);
        const first_w = _.words[w_idx] & first_mask;
        if (first_w != 0) {
            const pos = (w_idx << 5) + usize(@ctz(first_w));
            return if (pos < _.length) pos else null;
        }
        w_idx += 1;
        while (w_idx < _.words.len) : (w_idx += 1) {
            const w = _.words[w_idx];
            if (w != 0) {
                const pos = (w_idx << 5) + usize(@ctz(w));
                return if (pos < _.length) pos else null;
            }
        }
        return null;
    }

    /// In-place bitwise AND with `other`.
    pub fn andWith(*_, other: BitSet) {
        const min_w = if (_.words.len < other.words.len) _.words.len else other.words.len;
        let i: usize = 0;
        while (i < min_w) : (i += 1) {
            _.words[i] &= other.words[i];
        }
        while (i < _.words.len) : (i += 1) {
            _.words[i] = 0;
        }
    }

    /// In-place bitwise OR with `other`.
    pub fn orWith(*_, other: BitSet) {
        const min_w = if (_.words.len < other.words.len) _.words.len else other.words.len;
        let i: usize = 0;
        while (i < min_w) : (i += 1) {
            _.words[i] |= other.words[i];
        }
        _.maskTail();
    }

    /// In-place bitwise XOR with `other`.
    pub fn xorWith(*_, other: BitSet) {
        const min_w = if (_.words.len < other.words.len) _.words.len else other.words.len;
        let i: usize = 0;
        while (i < min_w) : (i += 1) {
            _.words[i] ^= other.words[i];
        }
        _.maskTail();
    }

    /// In-place bitwise AND-NOT (`self &= ~other`).
    pub fn andNotWith(*_, other: BitSet) {
        const min_w = if (_.words.len < other.words.len) _.words.len else other.words.len;
        let i: usize = 0;
        while (i < min_w) : (i += 1) {
            _.words[i] &= ~other.words[i];
        }
    }

    /// Returns true if all set bits in `self` are also set in `other`.
    pub fn isSubsetOf(other: BitSet): bool {
        let i: usize = 0;
        while (i < _.words.len) : (i += 1) {
            const ow: u32 = if (i < other.words.len) other.words[i] else 0;
            if ((_.words[i] & ~ow) != 0) return false;
        }
        return true;
    }

    /// Returns true if `self` and `other` have identical length and identical bits.
    pub fn equals(other: BitSet): bool {
        if (_.length != other.length) return false;
        let i: usize = 0;
        while (i < _.words.len) : (i += 1) {
            if (_.words[i] != other.words[i]) return false;
        }
        return true;
    }

    /// Render the bitset as a `'0'`/`'1'` ASCII string (index 0 first).
    pub fn toString(allocator: std.mem.Allocator): ([]u8)! {
        let out = try unsafe { allocator.alloc(u8, _.length) };
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            out[i] = if (_.get(i) == 1) '1' else '0';
        }
        return out;
    }
}

// ============================================================================
// 2. BitVector (bit-vector.js) — Dynamic Growable Bit Vector
// ============================================================================

/// Dynamic growable bit vector backed by `u32` words.
/// Supports O(1) amortized `push`, `pop`, `get`, `set`, `reset`, `flip`,
/// `resize`, `rank`, `select`, and `popcount`.
pub struct BitVector {
    words: []u32 = [],
    length: usize = 0,
    capacity_bits: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty BitVector with initial bit capacity (rounded up to multiple of 32).
    pub static fn init(allocator: std.mem.Allocator, initial_bits: usize = 64): BitVector! {
        const cap_words = if (initial_bits == 0) 2 else (initial_bits + 31) / 32;
        let words = try unsafe { allocator.alloc(u32, cap_words) };
        @memset(words, 0);
        return BitVector{
            words: words,
            length: 0,
            capacity_bits: cap_words * 32,
            allocator: allocator,
        };
    }

    /// Free the backing word array.
    pub fn deinit(*_) {
        if (_.words.len > 0) {
            unsafe { _.allocator.free(_.words); }
        }
        _.words = [];
        _.length = 0;
        _.capacity_bits = 0;
    }

    /// Current logical number of bits stored.
    pub fn bitLength(): usize {
        return _.length;
    }

    /// Alias for `bitLength()`.
    pub fn size(): usize {
        return _.length;
    }

    /// Current allocated bit capacity.
    pub fn capacity(): usize {
        return _.capacity_bits;
    }

    /// Returns true if logical length is 0.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Ensure backing storage holds at least `min_bits` bits.
    pub fn ensureCapacity(*_, min_bits: usize)! {
        if (min_bits <= _.capacity_bits) return;
        let new_words = if (_.words.len == 0) 2 else _.words.len * 2;
        const needed_words = (min_bits + 31) / 32;
        while (new_words < needed_words) {
            new_words *= 2;
        }
        let buf = try unsafe { _.allocator.alloc(u32, new_words) };
        @memset(buf, 0);
        if (_.words.len > 0) {
            @memcpy(buf[0.._.words.len], _.words);
            unsafe { _.allocator.free(_.words); }
        }
        _.words = buf;
        _.capacity_bits = new_words * 32;
    }

    /// Append a single bit (`0` or `1`) to the end of the vector.
    pub fn push(*_, bit_val: u1): usize! {
        if (_.length >= _.capacity_bits) {
            try _.ensureCapacity(_.length + 1);
        }
        const idx = _.length;
        _.length += 1;
        _.set(idx, bit_val);
        return _.length;
    }

    /// Pop and return the last bit, or null if empty.
    pub fn pop(*_): u1? {
        if (_.length == 0) return null;
        _.length -= 1;
        const v = _.getRaw(_.length);
        // Clear popped bit so trailing bits remain clean 0s
        const w_idx = _.length >> 5;
        const bit_off: u5 = (_.length & 31) as u5;
        _.words[w_idx] &= ~(@as(u32, 1) << bit_off);
        return v;
    }

    fn getRaw(index: usize): u1 {
        const w = _.words[index >> 5];
        const bit: u5 = (index & 31) as u5;
        return if ((w & (@as(u32, 1) << bit)) != 0) 1 else 0;
    }

    /// Read bit at `index` (`0` if out of bounds).
    pub fn get(index: usize): u1 {
        if (index >= _.length) return 0;
        return _.getRaw(index);
    }

    /// Test bit at `index` as `bool`.
    pub fn testBit(index: usize): bool {
        return _.get(index) == 1;
    }

    /// Set bit at `index` to `bit_val` (default 1).
    pub fn set(*_, index: usize, bit_val: u1 = 1) {
        if (index >= _.length) return;
        const w_idx = index >> 5;
        const bit_off: u5 = (index & 31) as u5;
        const mask: u32 = @as(u32, 1) << bit_off;
        if (bit_val == 1) {
            _.words[w_idx] |= mask;
        } else {
            _.words[w_idx] &= ~mask;
        }
    }

    /// Reset bit at `index` to `0`.
    pub fn reset(*_, index: usize) {
        _.set(index, 0);
    }

    /// Flip bit at `index`.
    pub fn flip(*_, index: usize) {
        if (index >= _.length) return;
        const w_idx = index >> 5;
        const bit_off: u5 = (index & 31) as u5;
        _.words[w_idx] ^= (@as(u32, 1) << bit_off);
    }

    /// Resize the bit vector to `new_len` bits (filling new bits with `fill_val`).
    pub fn resize(*_, new_len: usize, fill_val: u1 = 0)! {
        if (new_len > _.capacity_bits) {
            try _.ensureCapacity(new_len);
        }
        if (new_len > _.length) {
            const old_len = _.length;
            _.length = new_len;
            if (fill_val == 1) {
                let i = old_len;
                while (i < new_len) : (i += 1) {
                    _.set(i, 1);
                }
            }
        } else if (new_len < _.length) {
            // Zero out truncated bits so popcount/rank stay exact
            let i = new_len;
            while (i < _.length) : (i += 1) {
                _.set(i, 0);
            }
            _.length = new_len;
        }
    }

    /// Count set 1-bits across `[0, length)`.
    pub fn count(): usize {
        const active_words = (_.length + 31) / 32;
        let total: usize = 0;
        let i: usize = 0;
        while (i < active_words) : (i += 1) {
            total += usize(@popCount(_.words[i]));
        }
        return total;
    }

    /// Alias for `count()`.
    pub fn popcount(): usize {
        return _.count();
    }

    /// Rank(index): number of 1-bits in `[0, index)`.
    pub fn rank(index: usize): usize {
        if (index == 0) return 0;
        const clamped = if (index > _.length) _.length else index;
        const full_words = clamped >> 5;
        const rem_bits = clamped & 31;
        let total: usize = 0;
        let i: usize = 0;
        while (i < full_words) : (i += 1) {
            total += usize(@popCount(_.words[i]));
        }
        if (rem_bits > 0 && full_words < _.words.len) {
            const shift: u5 = rem_bits as u5;
            const mask: u32 = (@as(u32, 1) << shift) - 1;
            total += usize(@popCount(_.words[full_words] & mask));
        }
        return total;
    }

    /// Select(k): 0-based index of the `k`-th set bit (1-based `k`), or null.
    pub fn select(k: usize): usize? {
        if (k == 0) return null;
        const active_words = (_.length + 31) / 32;
        let remaining = k;
        let w_idx: usize = 0;
        while (w_idx < active_words) : (w_idx += 1) {
            let w = _.words[w_idx];
            if (w == 0) continue;
            const pc: usize = usize(@popCount(w));
            if (remaining > pc) {
                remaining -= pc;
                continue;
            }
            while (w != 0) {
                const tz: usize = usize(@ctz(w));
                if (remaining == 1) {
                    const pos = (w_idx << 5) + tz;
                    return if (pos < _.length) pos else null;
                }
                remaining -= 1;
                w &= w - 1;
            }
        }
        return null;
    }

    /// Clear all bits and reset logical length to 0.
    pub fn clear(*_) {
        @memset(_.words, 0);
        _.length = 0;
    }

    /// Convert this BitVector into a fixed-length BitSet of exact length `_.length`.
    pub fn toBitSet(allocator: std.mem.Allocator): BitSet! {
        let bs = try BitSet.init(allocator, _.length);
        const active_words = (_.length + 31) / 32;
        if (active_words > 0) {
            @memcpy(bs.words[0..active_words], _.words[0..active_words]);
        }
        bs.maskTail();
        return bs;
    }

    /// Render the bit vector as a `'0'`/`'1'` ASCII string.
    pub fn toString(allocator: std.mem.Allocator): ([]u8)! {
        let out = try unsafe { allocator.alloc(u8, _.length) };
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            out[i] = if (_.get(i) == 1) '1' else '0';
        }
        return out;
    }
}
