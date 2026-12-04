// Source: crates.io/fixedbitset (https://github.com/petgraph/fixedbitset)
// packages/fixedbitset/src/iter.cp
// Lazy single- and double-ended bitset iterators (`Ones`, `Zeroes`, `Difference`, `Intersection`,
// `Union`, `SymmetricDifference`, `IntoOnes`) and iterator traits.
// 1:1 parity with Rust `fixedbitset` v0.5.9 (`src/lib.rs`).

import { BITS, ALL_ONES_U64 } from "./range.cp";
import { Block, BIT_MASK_LUT, ctz64, clz64 } from "./block.cp";

/// Trait for forward iterators yielding bit indices (`usize`).
pub trait BitIterator {
    /// Advances the iterator and returns the next bit index, or `null` when exhausted.
    pub fn nextBit(*_) -> usize?;
    /// Returns a conservative upper bound on the number of remaining bits.
    pub fn sizeHintUpper() -> usize;
}

/// Trait for double-ended iterators yielding bit indices from both front and back.
pub trait DoubleEndedBitIterator {
    /// Advances from the back and returns the highest remaining bit index, or `null` when exhausted.
    pub fn nextBitBack(*_) -> usize?;
}

/// Helper testing whether `bit` is set in `(words, length)`.
fn sliceContainsBit(words: []const u64, length: usize, bit: usize) -> bool {
    if (bit >= length) {
        return false;
    }
    const wi = bit >> 6;
    if (wi >= words.len) {
        return false;
    }
    return (words[wi] & BIT_MASK_LUT[bit & 63]) != (0 as u64);
}

/// Clears the least significant set bit in `*n` and returns its bit index (`0..=63`, or `64` if `0`).
///
/// Mirrors Rust `Ones::last_positive_bit_and_unset` and `IntoOnes::last_positive_bit_and_unset`.
pub fn lastPositiveBitAndUnset(n: *u64) -> usize {
    const val = n.*;
    if (val == (0 as u64)) {
        return BITS;
    }
    const last_bit = val & ((0 as u64) -% val);
    const position = ctz64(last_bit);
    n.* = val & (val -% (1 as u64));
    return position;
}

/// Clears the most significant set bit in `*n` and returns its leading-zero offset (`0..=63`).
///
/// Mirrors Rust `Ones::first_positive_bit_and_unset` and `IntoOnes::first_positive_bit_and_unset`.
pub fn firstPositiveBitAndUnset(n: *u64) -> usize {
    const val = n.*;
    const bit_idx = clz64(val);
    const shift: u6 = (BITS - bit_idx - 1) as u6;
    const mask = ~((1 as u64) << shift);
    n.* = val & mask;
    return bit_idx;
}

/// Double-ended fused iterator producing the indices of all set (`1`) bits in a bitset.
///
/// Mirrors Rust `fixedbitset::Ones<'a>` (`Iterator`, `DoubleEndedIterator`, `FusedIterator`).
@[Copy, Clone, Debug]
pub struct Ones {
    /// Active front word being drained from LSB to MSB.
    pub bitset_front: u64,
    /// Active back word being drained from MSB to LSB.
    pub bitset_back: u64,
    /// Bit offset of `bitset_front`.
    pub block_idx_front: usize,
    /// Bit offset of `bitset_back`.
    pub block_idx_back: usize,
    /// Remaining middle slice of unread 64-bit words.
    pub remaining: []const u64,
    /// Front cursor into `remaining`.
    pub rem_front: usize,
    /// Exclusive back cursor into `remaining`.
    pub rem_back: usize,

    /// Constructs a `Ones` iterator over a slice of 64-bit words.
    pub static fn fromSlice(words: []const u64) -> Ones {
        if (words.len == 0) {
            return Ones {
                bitset_front: 0,
                bitset_back: 0,
                block_idx_front: 0,
                block_idx_back: 0,
                remaining: words,
                rem_front: 0,
                rem_back: 0,
            };
        }
        if (words.len == 1) {
            return Ones {
                bitset_front: words[0],
                bitset_back: 0,
                block_idx_front: 0,
                block_idx_back: 0,
                remaining: words,
                rem_front: 1,
                rem_back: 1,
            };
        }
        return Ones {
            bitset_front: words[0],
            bitset_back: words[words.len - 1],
            block_idx_front: 0,
            block_idx_back: (words.len - 1) * BITS,
            remaining: words,
            rem_front: 1,
            rem_back: words.len - 1,
        };
    }

    /// Advances from the front and returns the next lowest set bit index, or `null`.
    pub fn next(*_) -> usize? {
        while (_.bitset_front == (0 as u64)) {
            if (_.rem_front < _.rem_back) {
                _.bitset_front = _.remaining[_.rem_front];
                _.rem_front += 1;
                _.block_idx_front += BITS;
            } else {
                if (_.bitset_back != (0 as u64)) {
                    _.block_idx_front = _.block_idx_back;
                    _.bitset_front = 0;
                    return _.block_idx_back + lastPositiveBitAndUnset(&_.bitset_back);
                }
                return null;
            }
        }
        return _.block_idx_front + lastPositiveBitAndUnset(&_.bitset_front);
    }

    /// Advances from the back and returns the next highest set bit index, or `null`.
    pub fn nextBack(*_) -> usize? {
        while (_.bitset_back == (0 as u64)) {
            if (_.rem_front < _.rem_back) {
                _.rem_back -= 1;
                _.bitset_back = _.remaining[_.rem_back];
                _.block_idx_back -= BITS;
            } else {
                if (_.bitset_front != (0 as u64)) {
                    _.bitset_back = 0;
                    _.block_idx_back = _.block_idx_front;
                    return _.block_idx_front + BITS - firstPositiveBitAndUnset(&_.bitset_front) - 1;
                }
                return null;
            }
        }
        return _.block_idx_back + BITS - firstPositiveBitAndUnset(&_.bitset_back) - 1;
    }

    /// Consumes the remaining iterator and returns the total count of yielded set bits.
    pub fn count(*_) -> usize {
        let total: usize = 0;
        while (_.next() != null) {
            total += 1;
        }
        return total;
    }

    /// Collects remaining set bit indices into `out` and returns the number written.
    pub fn collectInto(*_, out: []usize) -> usize {
        let n: usize = 0;
        while (n < out.len) {
            if (b := _.next()) {
                out[n] = b;
                n += 1;
            } else {
                break;
            }
        }
        return n;
    }
}

impl BitIterator for Ones {
    pub fn nextBit(*_) -> usize? {
        return _.next();
    }
    pub fn sizeHintUpper() -> usize {
        if (_.block_idx_back >= _.block_idx_front) {
            return (_.block_idx_back - _.block_idx_front) + (2 * BITS);
        }
        return 2 * BITS;
    }
}

impl DoubleEndedBitIterator for Ones {
    pub fn nextBitBack(*_) -> usize? {
        return _.nextBack();
    }
}

/// Fused iterator producing the indices of all unset (`0`) bits in a bitset.
///
/// Mirrors Rust `fixedbitset::Zeroes<'a>` (`Iterator`, `FusedIterator`).
@[Copy, Clone, Debug]
pub struct Zeroes {
    /// Inverted current 64-bit word (`1` marks unset bits).
    pub bitset: u64,
    /// Bit offset of the current word.
    pub block_idx: usize,
    /// Total bit length of the underlying bitset.
    pub len: usize,
    /// Backing 64-bit word slice.
    pub remaining: []const u64,
    /// Next unread word index into `remaining`.
    pub rem_idx: usize,

    /// Constructs a `Zeroes` iterator over `(words, len)`.
    pub static fn fromSlice(words: []const u64, len: usize) -> Zeroes {
        if (words.len == 0) {
            return Zeroes {
                bitset: ALL_ONES_U64,
                block_idx: 0,
                len: len,
                remaining: words,
                rem_idx: 0,
            };
        }
        return Zeroes {
            bitset: ~words[0],
            block_idx: 0,
            len: len,
            remaining: words,
            rem_idx: 1,
        };
    }

    /// Advances and returns the next unset (`0`) bit index `< len`, or `null`.
    pub fn next(*_) -> usize? {
        while (_.bitset == (0 as u64)) {
            if (_.rem_idx >= _.remaining.len) {
                return null;
            }
            _.bitset = ~_.remaining[_.rem_idx];
            _.rem_idx += 1;
            _.block_idx += BITS;
        }
        const t = _.bitset & ((0 as u64) -% _.bitset);
        const r = ctz64(_.bitset);
        _.bitset = _.bitset ^ t;
        const bit = _.block_idx + r;
        if (bit < _.len) {
            return bit;
        }
        return null;
    }

    /// Consumes the iterator and returns the count of remaining unset bits.
    pub fn count(*_) -> usize {
        let total: usize = 0;
        while (_.next() != null) {
            total += 1;
        }
        return total;
    }

    /// Collects remaining unset bit indices into `out` and returns the number written.
    pub fn collectInto(*_, out: []usize) -> usize {
        let n: usize = 0;
        while (n < out.len) {
            if (b := _.next()) {
                out[n] = b;
                n += 1;
            } else {
                break;
            }
        }
        return n;
    }
}

impl BitIterator for Zeroes {
    pub fn nextBit(*_) -> usize? {
        return _.next();
    }
    pub fn sizeHintUpper() -> usize {
        return _.len;
    }
}

/// Lazy double-ended iterator producing elements in the difference `a \ b`.
///
/// Mirrors Rust `fixedbitset::Difference<'a>`.
@[Copy, Clone, Debug]
pub struct Difference {
    /// Underlying `Ones` iterator over the left-hand bitset.
    pub iter: Ones,
    /// Backing words of the right-hand bitset to exclude.
    pub other_words: []const u64,
    /// Bit length of the right-hand bitset.
    pub other_len: usize,

    /// Constructs a `Difference` iterator yielding bits in `a` that are not in `b`.
    pub static fn fromSlices(a_words: []const u64, b_words: []const u64, b_len: usize) -> Difference {
        return Difference {
            iter: Ones.fromSlice(a_words),
            other_words: b_words,
            other_len: b_len,
        };
    }

    /// Advances from the front and returns the next bit in `a \ b`, or `null`.
    pub fn next(*_) -> usize? {
        while (true) {
            if (nxt := _.iter.next()) {
                if (!sliceContainsBit(_.other_words, _.other_len, nxt)) {
                    return nxt;
                }
            } else {
                return null;
            }
        }
        return null;
    }

    /// Advances from the back and returns the highest remaining bit in `a \ b`, or `null`.
    pub fn nextBack(*_) -> usize? {
        while (true) {
            if (nxt := _.iter.nextBack()) {
                if (!sliceContainsBit(_.other_words, _.other_len, nxt)) {
                    return nxt;
                }
            } else {
                return null;
            }
        }
        return null;
    }
}

impl BitIterator for Difference {
    pub fn nextBit(*_) -> usize? {
        return _.next();
    }
    pub fn sizeHintUpper() -> usize {
        return _.iter.sizeHintUpper();
    }
}

impl DoubleEndedBitIterator for Difference {
    pub fn nextBitBack(*_) -> usize? {
        return _.nextBack();
    }
}

/// Lazy double-ended iterator producing elements in the intersection `a ∩ b`.
///
/// Mirrors Rust `fixedbitset::Intersection<'a>`.
@[Copy, Clone, Debug]
pub struct Intersection {
    /// Underlying `Ones` iterator over the left-hand bitset.
    pub iter: Ones,
    /// Backing words of the right-hand bitset.
    pub other_words: []const u64,
    /// Bit length of the right-hand bitset.
    pub other_len: usize,

    /// Constructs an `Intersection` iterator yielding bits present in both `a` and `b`.
    pub static fn fromSlices(a_words: []const u64, b_words: []const u64, b_len: usize) -> Intersection {
        return Intersection {
            iter: Ones.fromSlice(a_words),
            other_words: b_words,
            other_len: b_len,
        };
    }

    /// Advances from the front and returns the next bit in `a ∩ b`, or `null`.
    pub fn next(*_) -> usize? {
        while (true) {
            if (nxt := _.iter.next()) {
                if (sliceContainsBit(_.other_words, _.other_len, nxt)) {
                    return nxt;
                }
            } else {
                return null;
            }
        }
        return null;
    }

    /// Advances from the back and returns the highest remaining bit in `a ∩ b`, or `null`.
    pub fn nextBack(*_) -> usize? {
        while (true) {
            if (nxt := _.iter.nextBack()) {
                if (sliceContainsBit(_.other_words, _.other_len, nxt)) {
                    return nxt;
                }
            } else {
                return null;
            }
        }
        return null;
    }
}

impl BitIterator for Intersection {
    pub fn nextBit(*_) -> usize? {
        return _.next();
    }
    pub fn sizeHintUpper() -> usize {
        return _.iter.sizeHintUpper();
    }
}

impl DoubleEndedBitIterator for Intersection {
    pub fn nextBitBack(*_) -> usize? {
        return _.nextBack();
    }
}

/// Lazy double-ended iterator producing elements in the union `a ∪ b` (`Ones(a).chain(Difference(b, a))`).
///
/// Mirrors Rust `fixedbitset::Union<'a>`.
@[Copy, Clone, Debug]
pub struct Union {
    /// First leg: all set bits in `a`.
    pub first: Ones,
    /// Second leg: set bits in `b \ a`.
    pub second: Difference,
    /// Whether `first` has been exhausted in forward iteration.
    pub first_done: bool,
    /// Whether `second` has been exhausted in reverse iteration.
    pub second_back_done: bool,

    /// Constructs a `Union` iterator over `a` and `b`.
    pub static fn fromSlices(a_words: []const u64, a_len: usize, b_words: []const u64) -> Union {
        return Union {
            first: Ones.fromSlice(a_words),
            second: Difference.fromSlices(b_words, a_words, a_len),
            first_done: false,
            second_back_done: false,
        };
    }

    /// Advances from the front and returns the next bit in `a ∪ b`, or `null`.
    pub fn next(*_) -> usize? {
        if (!_.first_done) {
            if (b := _.first.next()) {
                return b;
            }
            _.first_done = true;
        }
        return _.second.next();
    }

    /// Advances from the back and returns the next reverse bit in `a ∪ b`, or `null`.
    pub fn nextBack(*_) -> usize? {
        if (!_.second_back_done) {
            if (b := _.second.nextBack()) {
                return b;
            }
            _.second_back_done = true;
        }
        return _.first.nextBack();
    }
}

impl BitIterator for Union {
    pub fn nextBit(*_) -> usize? {
        return _.next();
    }
    pub fn sizeHintUpper() -> usize {
        return _.first.sizeHintUpper() + _.second.sizeHintUpper();
    }
}

impl DoubleEndedBitIterator for Union {
    pub fn nextBitBack(*_) -> usize? {
        return _.nextBack();
    }
}

/// Lazy double-ended iterator producing elements in the symmetric difference `a Δ b`.
///
/// Chains `Difference(a, b)` followed by `Difference(b, a)` (mirrors Rust `fixedbitset::SymmetricDifference<'a>`).
@[Copy, Clone, Debug]
pub struct SymmetricDifference {
    /// First leg: `a \ b`.
    pub first: Difference,
    /// Second leg: `b \ a`.
    pub second: Difference,
    /// Whether `first` has been exhausted in forward iteration.
    pub first_done: bool,
    /// Whether `second` has been exhausted in reverse iteration.
    pub second_back_done: bool,

    /// Constructs a `SymmetricDifference` iterator over `a` and `b`.
    pub static fn fromSlices(a_words: []const u64, a_len: usize, b_words: []const u64, b_len: usize) -> SymmetricDifference {
        return SymmetricDifference {
            first: Difference.fromSlices(a_words, b_words, b_len),
            second: Difference.fromSlices(b_words, a_words, a_len),
            first_done: false,
            second_back_done: false,
        };
    }

    /// Advances from the front and returns the next bit in `a Δ b`, or `null`.
    pub fn next(*_) -> usize? {
        if (!_.first_done) {
            if (b := _.first.next()) {
                return b;
            }
            _.first_done = true;
        }
        return _.second.next();
    }

    /// Advances from the back and returns the next reverse bit in `a Δ b`, or `null`.
    pub fn nextBack(*_) -> usize? {
        if (!_.second_back_done) {
            if (b := _.second.nextBack()) {
                return b;
            }
            _.second_back_done = true;
        }
        return _.first.nextBack();
    }
}

impl BitIterator for SymmetricDifference {
    pub fn nextBit(*_) -> usize? {
        return _.next();
    }
    pub fn sizeHintUpper() -> usize {
        return _.first.sizeHintUpper() + _.second.sizeHintUpper();
    }
}

impl DoubleEndedBitIterator for SymmetricDifference {
    pub fn nextBitBack(*_) -> usize? {
        return _.nextBack();
    }
}

/// Owning double-ended fused iterator over the set (`1`) bits of a consumed [`FixedBitSet`].
///
/// Mirrors Rust `fixedbitset::IntoOnes` (`Iterator`, `DoubleEndedIterator`, `FusedIterator`).
pub struct IntoOnes {
    /// Active front word being drained from LSB to MSB.
    pub bitset_front: Block,
    /// Active back word being drained from MSB to LSB.
    pub bitset_back: Block,
    /// Bit offset of `bitset_front`.
    pub block_idx_front: usize,
    /// Bit offset of `bitset_back`.
    pub block_idx_back: usize,
    /// Owned backing buffer of 64-bit words.
    pub buf: std.ArrayList(u64),
    /// Front cursor into `buf.items`.
    pub rem_front: usize,
    /// Exclusive back cursor into `buf.items`.
    pub rem_back: usize,

    /// Constructs an owning `IntoOnes` from a cloned/transferred word list.
    pub static fn fromOwnedWords(words: std.ArrayList(u64)) -> IntoOnes {
        const len = words.items.len;
        if (len == 0) {
            return IntoOnes {
                bitset_front: 0,
                bitset_back: 0,
                block_idx_front: 0,
                block_idx_back: 0,
                buf: words,
                rem_front: 0,
                rem_back: 0,
            };
        }
        if (len == 1) {
            return IntoOnes {
                bitset_front: words.items[0],
                bitset_back: 0,
                block_idx_front: 0,
                block_idx_back: 0,
                buf: words,
                rem_front: 1,
                rem_back: 1,
            };
        }
        return IntoOnes {
            bitset_front: words.items[0],
            bitset_back: words.items[len - 1],
            block_idx_front: 0,
            block_idx_back: (len - 1) * BITS,
            buf: words,
            rem_front: 1,
            rem_back: len - 1,
        };
    }

    /// Releases the owned backing buffer.
    pub fn deinit(*_) {
        _.buf.deinit(std.heap.page_allocator);
    }

    /// Advances from the front and returns the next lowest set bit index, or `null`.
    pub fn next(*_) -> usize? {
        while (_.bitset_front == (0 as u64)) {
            if (_.rem_front < _.rem_back) {
                _.bitset_front = _.buf.items[_.rem_front];
                _.rem_front += 1;
                _.block_idx_front += BITS;
            } else {
                if (_.bitset_back != (0 as u64)) {
                    _.block_idx_front = _.block_idx_back;
                    _.bitset_front = 0;
                    return _.block_idx_back + lastPositiveBitAndUnset(&_.bitset_back);
                }
                return null;
            }
        }
        return _.block_idx_front + lastPositiveBitAndUnset(&_.bitset_front);
    }

    /// Advances from the back and returns the next highest set bit index, or `null`.
    pub fn nextBack(*_) -> usize? {
        while (_.bitset_back == (0 as u64)) {
            if (_.rem_front < _.rem_back) {
                _.rem_back -= 1;
                _.bitset_back = _.buf.items[_.rem_back];
                _.block_idx_back -= BITS;
            } else {
                if (_.bitset_front != (0 as u64)) {
                    _.bitset_back = 0;
                    _.block_idx_back = _.block_idx_front;
                    return _.block_idx_front + BITS - firstPositiveBitAndUnset(&_.bitset_front) - 1;
                }
                return null;
            }
        }
        return _.block_idx_back + BITS - firstPositiveBitAndUnset(&_.bitset_back) - 1;
    }
}

impl BitIterator for IntoOnes {
    pub fn nextBit(*_) -> usize? {
        return _.next();
    }
    pub fn sizeHintUpper() -> usize {
        if (_.block_idx_back >= _.block_idx_front) {
            return (_.block_idx_back - _.block_idx_front) + (2 * BITS);
        }
        return 2 * BITS;
    }
}

impl DoubleEndedBitIterator for IntoOnes {
    pub fn nextBitBack(*_) -> usize? {
        return _.nextBack();
    }
}
