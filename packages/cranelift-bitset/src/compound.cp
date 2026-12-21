// Dynamically-sized compound bitsets backed by heap-allocated scalar words.
// Ported 1:1 from Rust `cranelift-bitset` 0.138.1 (`src/compound.rs`).

const std = @import("std");
import {
    ScalarBitSetUsize,
    ScalarIterUsize,
    ScalarBitSetU32,
    ScalarIterU32,
} from "./scalar.cp";

struct WordAndBit {
    word: usize,
    bit: u8,
}

/// Iterator over the elements in a `CompoundBitSet`, yielded in sorted order.
pub struct CompoundIter {
    elems: []const ScalarBitSetUsize,
    word: usize,
    sub: ScalarIterUsize?,

    pub fn next(*_): usize? {
        while (true) {
            if (_.sub != null) {
                let s = _.sub.?;
                if (bit := s.next()) {
                    _.sub = s;
                    return CompoundBitSet.elem(_.word, bit);
                } else {
                    _.sub = null;
                    _.word += 1;
                }
            }
            if (_.word >= _.elems.len) {
                return null;
            }
            _.sub = _.elems[_.word].iter();
        }
    }
}

/// Iterator over the active scalar words of a `CompoundBitSet`.
pub struct CompoundScalarIter {
    elems: []const ScalarBitSetUsize,
    idx: usize,
    nwords: usize,

    pub fn next(*_): ScalarBitSetUsize? {
        if (_.idx >= _.nwords) return null;
        const w = _.elems[_.idx];
        _.idx += 1;
        return w;
    }
}

/// A large bit set backed by dynamically-sized `usize` scalar storage.
pub struct CompoundBitSet {
    allocator: std.mem.Allocator,
    elems: []ScalarBitSetUsize,
    max_val: u32?,

    pub const BITS_PER_SCALAR: usize = @sizeOf(usize) * 8;

    /// Construct a new, empty bit set with zero heap allocations.
    pub static fn new(allocator: std.mem.Allocator): CompoundBitSet {
        return CompoundBitSet {
            allocator: allocator,
            elems: @as([]ScalarBitSetUsize, &.{}),
            max_val: null,
        };
    }

    /// Construct a new, empty bit set with space reserved for `0..cap`.
    pub static fn tryWithCapacity(allocator: std.mem.Allocator, cap: usize): !CompoundBitSet {
        let bs = CompoundBitSet.new(allocator);
        errdefer bs.deinit();
        try bs.tryEnsureCapacity(cap);
        return bs;
    }

    /// Release backing storage.
    pub fn deinit(*_) {
        if (_.elems.len > 0) {
            unsafe { _.allocator.free(_.elems); }
            _.elems = @as([]ScalarBitSetUsize, &.{});
        }
        _.max_val = null;
    }

    /// Clone this bitset using the same allocator.
    pub fn clone(): !CompoundBitSet {
        let out = CompoundBitSet.new(_.allocator);
        if (_.elems.len > 0) {
            const buf = try unsafe { _.allocator.alloc(ScalarBitSetUsize, _.elems.len) };
            @memcpy(buf, _.elems);
            out.elems = buf;
        }
        out.max_val = _.max_val;
        return out;
    }

    /// Get the number of elements in this bitset.
    pub fn len(): usize {
        let total: usize = 0;
        for (i of 0.._.elems.len) {
            total += @as(usize, _.elems[i].len());
        }
        return total;
    }

    /// Get `n + 1` where `n` is the largest value storable without growing.
    pub fn capacity(): usize {
        return _.elems.len * CompoundBitSet.BITS_PER_SCALAR;
    }

    /// Return whether this bitset contains no elements.
    pub fn isEmpty(): bool {
        return _.max_val == null;
    }

    static fn wordAndBit(i: usize): WordAndBit {
        const word: usize = i / CompoundBitSet.BITS_PER_SCALAR;
        const bit: u8 = @intCast(i % CompoundBitSet.BITS_PER_SCALAR);
        return WordAndBit { word: word, bit: bit };
    }

    pub static fn elem(word: usize, bit: u8): usize {
        return word * CompoundBitSet.BITS_PER_SCALAR + @as(usize, bit);
    }

    /// Return whether `i` is contained in this bitset.
    pub fn contains(i: usize): bool {
        const wb = CompoundBitSet.wordAndBit(i);
        if (wb.word < _.elems.len) {
            return _.elems[wb.word].contains(wb.bit);
        }
        return false;
    }

    /// Ensure capacity for elements `0..n`, growing the backing storage if needed.
    pub fn tryEnsureCapacity(*_, n: usize): !void {
        if (n == 0) return;
        const wb = CompoundBitSet.wordAndBit(n - 1);
        if (wb.word < _.elems.len) return;

        const delta: usize = wb.word - _.elems.len;
        let to_grow: usize = delta + 1;
        if (_.elems.len > to_grow) to_grow = _.elems.len;
        if (to_grow < 4) to_grow = 4;

        const new_len: usize = _.elems.len + to_grow;
        let new_elems = try unsafe { _.allocator.alloc(ScalarBitSetUsize, new_len) };
        if (_.elems.len > 0) {
            @memcpy(new_elems[0.._.elems.len], _.elems);
        }
        for (i of _.elems.len..new_len) {
            new_elems[i] = ScalarBitSetUsize.new();
        }
        if (_.elems.len > 0) {
            unsafe { _.allocator.free(_.elems); }
        }
        _.elems = new_elems;
    }

    /// Insert `i` into this bitset. Returns `true` if `i` was newly inserted.
    pub fn insert(*_, i: usize): !bool {
        try _.tryEnsureCapacity(i + 1);
        const wb = CompoundBitSet.wordAndBit(i);
        const is_new: bool = _.elems[wb.word].insert(wb.bit);

        const i32_val: u32 = @intCast(i);
        if (m := _.max_val) {
            if (i32_val > m) _.max_val = i32_val;
        } else {
            _.max_val = i32_val;
        }
        return is_new;
    }

    fn updateMax(*_, word_of_old_max: usize) {
        let idx: usize = word_of_old_max + 1;
        while (idx > 0) {
            idx -= 1;
            if (bit := _.elems[idx].max()) {
                _.max_val = @intCast(CompoundBitSet.elem(idx, bit));
                return;
            }
        }
        _.max_val = null;
    }

    /// Remove `i` from this bitset. Returns `true` if `i` was present.
    pub fn remove(*_, i: usize): bool {
        const wb = CompoundBitSet.wordAndBit(i);
        if (wb.word < _.elems.len) {
            const was_present: bool = _.elems[wb.word].remove(wb.bit);
            if (was_present) {
                if (m := _.max()) {
                    if (m == i) {
                        _.updateMax(wb.word);
                    }
                }
            }
            return was_present;
        }
        return false;
    }

    /// Get the largest value in this set, or `null` if empty.
    pub fn max(): usize? {
        if (m := _.max_val) {
            return @as(usize, m);
        }
        return null;
    }

    /// Remove and return the largest value in this set, or `null` if empty.
    pub fn pop(*_): usize? {
        if (m := _.max()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    /// Remove all elements from this bitset without releasing capacity.
    pub fn clear(*_) {
        if (m := _.max()) {
            const wb = CompoundBitSet.wordAndBit(m);
            for (i of 0..(wb.word + 1)) {
                _.elems[i] = ScalarBitSetUsize.new();
            }
            _.max_val = null;
        }
    }

    /// Compare two compound bitsets for element-wise equality.
    pub fn eql(other: CompoundBitSet): bool {
        if (_.max_val != other.max_val) return false;
        if (m := _.max()) {
            const nwords: usize = (m / CompoundBitSet.BITS_PER_SCALAR) + 1;
            for (i of 0..nwords) {
                if (!_.elems[i].eql(other.elems[i])) return false;
            }
        }
        return true;
    }

    /// Iterate over all elements in sorted ascending order.
    pub fn iter(): CompoundIter {
        return CompoundIter {
            elems: _.elems,
            word: 0,
            sub: null,
        };
    }

    /// Iterate over the active scalar words up to and including `max`.
    pub fn iterScalars(): CompoundScalarIter {
        let nwords: usize = 0;
        if (m := _.max()) {
            nwords = (m / CompoundBitSet.BITS_PER_SCALAR) + 1;
        }
        return CompoundScalarIter {
            elems: _.elems,
            idx: 0,
            nwords: nwords,
        };
    }
}

/// Iterator over the elements in a `CompoundBitSetU32`, yielded in sorted order.
pub struct CompoundIterU32 {
    elems: []const ScalarBitSetU32,
    word: usize,
    sub: ScalarIterU32?,

    pub fn next(*_): usize? {
        while (true) {
            if (_.sub != null) {
                let s = _.sub.?;
                if (bit := s.next()) {
                    _.sub = s;
                    return CompoundBitSetU32.elem(_.word, bit);
                } else {
                    _.sub = null;
                    _.word += 1;
                }
            }
            if (_.word >= _.elems.len) {
                return null;
            }
            _.sub = _.elems[_.word].iter();
        }
    }
}

/// Iterator over the active `u32` scalar words of a `CompoundBitSetU32`.
pub struct CompoundScalarIterU32 {
    elems: []const ScalarBitSetU32,
    idx: usize,
    nwords: usize,

    pub fn next(*_): ScalarBitSetU32? {
        if (_.idx >= _.nwords) return null;
        const w = _.elems[_.idx];
        _.idx += 1;
        return w;
    }
}

/// A large bit set backed by dynamically-sized `u32` scalar words.
pub struct CompoundBitSetU32 {
    allocator: std.mem.Allocator,
    elems: []ScalarBitSetU32,
    max_val: u32?,

    pub const BITS_PER_SCALAR: usize = 32;

    pub static fn new(allocator: std.mem.Allocator): CompoundBitSetU32 {
        return CompoundBitSetU32 {
            allocator: allocator,
            elems: @as([]ScalarBitSetU32, &.{}),
            max_val: null,
        };
    }

    pub static fn tryWithCapacity(allocator: std.mem.Allocator, cap: usize): !CompoundBitSetU32 {
        let bs = CompoundBitSetU32.new(allocator);
        errdefer bs.deinit();
        try bs.tryEnsureCapacity(cap);
        return bs;
    }

    pub fn deinit(*_) {
        if (_.elems.len > 0) {
            unsafe { _.allocator.free(_.elems); }
            _.elems = @as([]ScalarBitSetU32, &.{});
        }
        _.max_val = null;
    }

    pub fn len(): usize {
        let total: usize = 0;
        for (i of 0.._.elems.len) {
            total += @as(usize, _.elems[i].len());
        }
        return total;
    }

    pub fn capacity(): usize {
        return _.elems.len * CompoundBitSetU32.BITS_PER_SCALAR;
    }

    pub fn isEmpty(): bool {
        return _.max_val == null;
    }

    static fn wordAndBit(i: usize): WordAndBit {
        return WordAndBit {
            word: i / 32,
            bit: @intCast(i % 32),
        };
    }

    pub static fn elem(word: usize, bit: u8): usize {
        return word * 32 + @as(usize, bit);
    }

    pub fn contains(i: usize): bool {
        const wb = CompoundBitSetU32.wordAndBit(i);
        if (wb.word < _.elems.len) {
            return _.elems[wb.word].contains(wb.bit);
        }
        return false;
    }

    pub fn tryEnsureCapacity(*_, n: usize): !void {
        if (n == 0) return;
        const wb = CompoundBitSetU32.wordAndBit(n - 1);
        if (wb.word < _.elems.len) return;

        const delta: usize = wb.word - _.elems.len;
        let to_grow: usize = delta + 1;
        if (_.elems.len > to_grow) to_grow = _.elems.len;
        if (to_grow < 4) to_grow = 4;

        const new_len: usize = _.elems.len + to_grow;
        let new_elems = try unsafe { _.allocator.alloc(ScalarBitSetU32, new_len) };
        if (_.elems.len > 0) {
            @memcpy(new_elems[0.._.elems.len], _.elems);
        }
        for (i of _.elems.len..new_len) {
            new_elems[i] = ScalarBitSetU32.new();
        }
        if (_.elems.len > 0) {
            unsafe { _.allocator.free(_.elems); }
        }
        _.elems = new_elems;
    }

    pub fn insert(*_, i: usize): !bool {
        try _.tryEnsureCapacity(i + 1);
        const wb = CompoundBitSetU32.wordAndBit(i);
        const is_new: bool = _.elems[wb.word].insert(wb.bit);
        const i32_val: u32 = @intCast(i);
        if (m := _.max_val) {
            if (i32_val > m) _.max_val = i32_val;
        } else {
            _.max_val = i32_val;
        }
        return is_new;
    }

    fn updateMax(*_, word_of_old_max: usize) {
        let idx: usize = word_of_old_max + 1;
        while (idx > 0) {
            idx -= 1;
            if (bit := _.elems[idx].max()) {
                _.max_val = @intCast(CompoundBitSetU32.elem(idx, bit));
                return;
            }
        }
        _.max_val = null;
    }

    pub fn remove(*_, i: usize): bool {
        const wb = CompoundBitSetU32.wordAndBit(i);
        if (wb.word < _.elems.len) {
            const was_present: bool = _.elems[wb.word].remove(wb.bit);
            if (was_present) {
                if (m := _.max()) {
                    if (m == i) {
                        _.updateMax(wb.word);
                    }
                }
            }
            return was_present;
        }
        return false;
    }

    pub fn max(): usize? {
        if (m := _.max_val) {
            return @as(usize, m);
        }
        return null;
    }

    pub fn pop(*_): usize? {
        if (m := _.max()) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    pub fn clear(*_) {
        if (m := _.max()) {
            const wb = CompoundBitSetU32.wordAndBit(m);
            for (i of 0..(wb.word + 1)) {
                _.elems[i] = ScalarBitSetU32.new();
            }
            _.max_val = null;
        }
    }

    pub fn iter(): CompoundIterU32 {
        return CompoundIterU32 {
            elems: _.elems,
            word: 0,
            sub: null,
        };
    }

    pub fn iterScalars(): CompoundScalarIterU32 {
        let nwords: usize = 0;
        if (m := _.max()) {
            nwords = (m / 32) + 1;
        }
        return CompoundScalarIterU32 {
            elems: _.elems,
            idx: 0,
            nwords: nwords,
        };
    }
}
