// General-purpose Bitmap supporting any size in 1..=1024 and its double-ended Iter.
// 1:1 port of `bitmaps/src/bitmap.rs`.

const std = @import("std");
import { BitOpsU128 } from "./bitops_small.cp";
import { BitOpsWords } from "./bitops_big.cp";
import { BitsImpl, BitmapOrdering } from "./types.cp";

/// A compact fixed-capacity bitmap supporting any logical bit size `1..=1024`.
/// Mirrors `bitmaps::Bitmap<SIZE>`.
pub struct Bitmap {
    pub size: usize = 64;
    pub words: [8]u128 = [0, 0, 0, 0, 0, 0, 0, 0];

    /// Construct a bitmap with every bit set to `false` (`Bitmap::new()`).
    pub static fn new(size: usize): Bitmap {
        const clamped = if (size < 1) @as(usize, 1) else if (size > 1024) @as(usize, 1024) else size;
        return Bitmap {
            size: clamped,
            words: [0, 0, 0, 0, 0, 0, 0, 0],
        };
    }

    /// Construct a bitmap where every bit with index less than `bits` is `true`,
    /// and every other bit is `false` (`Bitmap::mask(bits)`).
    pub static fn mask(size: usize, bits: usize): Bitmap {
        let bm = Bitmap.new(size);
        const clamped_bits = if (bits > bm.size) bm.size else bits;
        const meta = BitsImpl.forSize(bm.size);
        BitOpsWords.fillMask(bm.words[0..meta.word_count], clamped_bits);
        return bm;
    }

    /// Construct a bitmap from a single `u128` backing value.
    pub static fn fromU128(size: usize, val: u128): Bitmap {
        let bm = Bitmap.new(size);
        bm.words[0] = val;
        return bm;
    }

    /// Construct a bitmap from a slice of `u128` words.
    pub static fn fromWords(size: usize, src: []const u128): Bitmap {
        let bm = Bitmap.new(size);
        let i: usize = 0;
        while (i < src.len && i < 8) {
            bm.words[i] = src[i];
            i += 1;
        }
        return bm;
    }

    /// Attempt to construct a bitmap from little-endian bytes (`TryFrom<&[u8]>`).
    /// Returns `null` if `bytes.len != BitsImpl.forSize(size).store_bytes`.
    pub static fn tryFromBytes(size: usize, bytes: []const u8): Bitmap? {
        const meta = BitsImpl.forSize(size);
        if (bytes.len != meta.store_bytes) return null;
        let bm = Bitmap.new(size);
        let i: usize = 0;
        while (i < bytes.len) {
            const word_idx = i / 16;
            const byte_in_word = i % 16;
            bm.words[word_idx] |= std.math.shl(u128, @as(u128, bytes[i]), byte_in_word * 8);
            i += 1;
        }
        return bm;
    }

    /// Return the `BitsImpl` metadata for this bitmap's size.
    pub fn bitsMeta(): BitsImpl {
        return BitsImpl.forSize(_.size);
    }

    /// Write the backing store bytes in little-endian order into `out`.
    /// Returns the number of bytes written (`store_bytes`).
    pub fn writeBytes(out: []u8): usize {
        const meta = BitsImpl.forSize(_.size);
        const count = if (out.len < meta.store_bytes) out.len else meta.store_bytes;
        let i: usize = 0;
        while (i < count) {
            const word_idx = i / 16;
            const byte_in_word = i % 16;
            out[i] = @as(u8, @truncate(std.math.shr(u128, _.words[word_idx], byte_in_word * 8)));
            i += 1;
        }
        return count;
    }

    /// Count the number of `true` bits in the bitmap (`Bitmap::len`).
    pub fn len(): usize {
        const meta = BitsImpl.forSize(_.size);
        return BitOpsWords.len(_.words[0..meta.word_count]);
    }

    /// Test if the bitmap contains only `false` bits (`Bitmap::is_empty`).
    pub fn isEmpty(): bool {
        return _.firstIndex() == null;
    }

    /// Test if the bitmap contains only `true` bits (`Bitmap::is_full`).
    pub fn isFull(): bool {
        return _.firstFalseIndex() == null;
    }

    /// Get the value of the bit at a given index (`Bitmap::get`).
    pub fn get(index: usize): bool {
        if (index >= _.size) return false;
        const meta = BitsImpl.forSize(_.size);
        return BitOpsWords.get(_.words[0..meta.word_count], index);
    }

    /// Set the value of the bit at a given index (`Bitmap::set`).
    /// Returns the previous value of the bit.
    pub fn set(*_, index: usize, value: bool): bool {
        if (index >= _.size) return false;
        const meta = BitsImpl.forSize(_.size);
        return BitOpsWords.set(_.words[0..meta.word_count], index, value);
    }

    /// Find the index of the first `true` bit in the bitmap (`Bitmap::first_index`).
    pub fn firstIndex(): usize? {
        const meta = BitsImpl.forSize(_.size);
        const res = BitOpsWords.firstIndex(_.words[0..meta.word_count]);
        if (res != null && res.? >= _.size) return null;
        return res;
    }

    /// Find the index of the last `true` bit in the bitmap (`Bitmap::last_index`).
    pub fn lastIndex(): usize? {
        const meta = BitsImpl.forSize(_.size);
        const res = BitOpsWords.lastIndex(_.words[0..meta.word_count]);
        if (res != null && res.? >= _.size) {
            return BitOpsWords.prevIndex(_.words[0..meta.word_count], _.size);
        }
        return res;
    }

    /// Find the index of the first `true` bit in the bitmap after `index` (`Bitmap::next_index`).
    pub fn nextIndex(index: usize): usize? {
        if (index + 1 >= _.size) return null;
        const meta = BitsImpl.forSize(_.size);
        const res = BitOpsWords.nextIndex(_.words[0..meta.word_count], index);
        if (res != null && res.? >= _.size) return null;
        return res;
    }

    /// Find the index of the last `true` bit in the bitmap before `index` (`Bitmap::prev_index`).
    pub fn prevIndex(index: usize): usize? {
        if (index == 0) return null;
        const clamped = if (index > _.size) _.size else index;
        const meta = BitsImpl.forSize(_.size);
        if (clamped == meta.word_count * 128) {
            return BitOpsWords.lastIndex(_.words[0..meta.word_count]);
        }
        return BitOpsWords.prevIndex(_.words[0..meta.word_count], clamped);
    }

    /// Find the index of the first `false` bit in the bitmap (`Bitmap::first_false_index`).
    pub fn firstFalseIndex(): usize? {
        const meta = BitsImpl.forSize(_.size);
        const raw = BitOpsWords.firstFalseIndex(_.words[0..meta.word_count]);
        if (raw == null || raw.? >= _.size) return null;
        return raw;
    }

    /// Find the index of the last `false` bit in the bitmap (`Bitmap::last_false_index`).
    pub fn lastFalseIndex(): usize? {
        const meta = BitsImpl.forSize(_.size);
        if (meta.word_count * 128 == _.size) {
            return BitOpsWords.lastFalseIndex(_.words[0..meta.word_count]);
        }
        return BitOpsWords.prevFalseIndex(_.words[0..meta.word_count], _.size);
    }

    /// Find the index of the first `false` bit in the bitmap after `index` (`Bitmap::next_false_index`).
    pub fn nextFalseIndex(index: usize): usize? {
        if (index + 1 >= _.size) return null;
        const meta = BitsImpl.forSize(_.size);
        const raw = BitOpsWords.nextFalseIndex(_.words[0..meta.word_count], index);
        if (raw == null || raw.? >= _.size) return null;
        return raw;
    }

    /// Find the index of the last `false` bit in the bitmap before `index` (`Bitmap::prev_false_index`).
    pub fn prevFalseIndex(index: usize): usize? {
        if (index == 0) return null;
        const clamped = if (index > _.size) _.size else index;
        const meta = BitsImpl.forSize(_.size);
        return BitOpsWords.prevFalseIndex(_.words[0..meta.word_count], clamped);
    }

    /// Invert all the active bits in the bitmap (`Bitmap::invert`).
    pub fn invert(*_) {
        const meta = BitsImpl.forSize(_.size);
        BitOpsWords.invert(_.words[0..meta.word_count]);
        // Mask out unused trailing bits above _.size
        const active_mask = Bitmap.mask(_.size, _.size);
        BitOpsWords.bitAnd(_.words[0..meta.word_count], active_mask.words[0..meta.word_count]);
    }

    /// Bitwise AND returning a new `Bitmap` (`BitAnd`).
    pub fn bitAnd(rhs: Bitmap): Bitmap {
        let out = Bitmap { size: _.size, words: _.words };
        const meta = BitsImpl.forSize(out.size);
        BitOpsWords.bitAnd(out.words[0..meta.word_count], rhs.words[0..meta.word_count]);
        return out;
    }

    /// Bitwise OR returning a new `Bitmap` (`BitOr`).
    pub fn bitOr(rhs: Bitmap): Bitmap {
        let out = Bitmap { size: _.size, words: _.words };
        const meta = BitsImpl.forSize(out.size);
        BitOpsWords.bitOr(out.words[0..meta.word_count], rhs.words[0..meta.word_count]);
        return out;
    }

    /// Bitwise XOR returning a new `Bitmap` (`BitXor`).
    pub fn bitXor(rhs: Bitmap): Bitmap {
        let out = Bitmap { size: _.size, words: _.words };
        const meta = BitsImpl.forSize(out.size);
        BitOpsWords.bitXor(out.words[0..meta.word_count], rhs.words[0..meta.word_count]);
        return out;
    }

    /// Bitwise NOT returning a new `Bitmap` (`Not`).
    pub fn bitNot(): Bitmap {
        let out = Bitmap { size: _.size, words: _.words };
        out.invert();
        return out;
    }

    /// In-place bitwise AND (`BitAndAssign`).
    pub fn bitAndAssign(*_, rhs: Bitmap) {
        const meta = BitsImpl.forSize(_.size);
        BitOpsWords.bitAnd(_.words[0..meta.word_count], rhs.words[0..meta.word_count]);
    }

    /// In-place bitwise OR (`BitOrAssign`).
    pub fn bitOrAssign(*_, rhs: Bitmap) {
        const meta = BitsImpl.forSize(_.size);
        BitOpsWords.bitOr(_.words[0..meta.word_count], rhs.words[0..meta.word_count]);
    }

    /// In-place bitwise XOR (`BitXorAssign`).
    pub fn bitXorAssign(*_, rhs: Bitmap) {
        const meta = BitsImpl.forSize(_.size);
        BitOpsWords.bitXor(_.words[0..meta.word_count], rhs.words[0..meta.word_count]);
    }

    /// Value equality (`PartialEq` / `Eq`).
    pub fn eql(other: Bitmap): bool {
        if (_.size != other.size) return false;
        const meta = BitsImpl.forSize(_.size);
        let i: usize = 0;
        while (i < meta.word_count) {
            if (_.words[i] != other.words[i]) return false;
            i += 1;
        }
        return true;
    }

    /// Lexicographic ordering on backing words (`Ord` / `PartialOrd`).
    pub fn cmp(other: Bitmap): BitmapOrdering {
        const meta = BitsImpl.forSize(_.size);
        let i: usize = 0;
        while (i < meta.word_count) {
            if (_.words[i] < other.words[i]) return BitmapOrdering.Less;
            if (_.words[i] > other.words[i]) return BitmapOrdering.Greater;
            i += 1;
        }
        return BitmapOrdering.Equal;
    }

    /// Format as hex string (`Debug` with `std` feature).
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 {
        const meta = BitsImpl.forSize(_.size);
        return BitOpsWords.toHex(allocator, _.words[0..meta.word_count]);
    }

    /// Create a double-ended iterator over all `true` bit indices (`IntoIterator`).
    pub fn iter(): BitmapIter {
        return BitmapIter {
            head: null,
            tail: _.size + 1,
            data: Bitmap { size: _.size, words: _.words },
        };
    }
}

/// An iterator over the indices in a `Bitmap` which are `true`.
/// Supports both forward (`next`) and backward (`nextBack`) iteration.
/// Mirrors `bitmaps::Iter`.
pub struct BitmapIter {
    pub head: usize? = null;
    pub tail: usize? = null;
    pub data: Bitmap = Bitmap {};

    /// Advance from the front and return the next `true` bit index (`Iterator::next`).
    pub fn next(*_): usize? {
        let result: usize? = null;
        if (_.head == null) {
            result = _.data.firstIndex();
        } else {
            const idx = _.head.?;
            if (idx >= _.data.size) {
                result = null;
            } else {
                result = _.data.nextIndex(idx);
            }
        }

        if (result != null) {
            const idx = result.?;
            if (_.tail != null) {
                if (_.tail.? <= idx) {
                    _.head = _.data.size + 1;
                    _.tail = null;
                    return null;
                }
            } else {
                _.head = _.data.size + 1;
                return null;
            }
            _.head = idx;
        } else {
            _.head = _.data.size + 1;
        }
        return result;
    }

    /// Advance from the back and return the previous `true` bit index (`DoubleEndedIterator::next_back`).
    pub fn nextBack(*_): usize? {
        let result: usize? = null;
        if (_.tail == null) {
            result = null;
        } else {
            const idx = _.tail.?;
            if (idx >= _.data.size) {
                result = _.data.lastIndex();
            } else {
                result = _.data.prevIndex(idx);
            }
        }

        if (result != null) {
            const idx = result.?;
            if (_.head != null) {
                if (_.head.? >= idx) {
                    _.head = _.data.size + 1;
                    _.tail = null;
                    return null;
                }
            }
            _.tail = idx;
        } else {
            _.tail = null;
        }
        return result;
    }
}
