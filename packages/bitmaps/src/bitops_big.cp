// Generalised BitOps implementations for multi-word [u128; N] backing stores (N = 2..=8).
// 1:1 port of `bitmaps/src/types.rs` (`bitops_for_big!(2..=8)`).

const std = @import("std");
import { BitOpsU128 } from "./bitops_small.cp";

/// Core multi-word slice operations shared across `[u128; 2..=8]` backing stores.
pub struct BitOpsWords {
    pub static fn get(words: []const u128, index: usize): bool {
        const word_index = index / 128;
        if (word_index >= words.len) return false;
        const bit_idx = index & 127;
        return (words[word_index] & std.math.shl(u128, 1, bit_idx)) != 0;
    }

    pub static fn set(words: []u128, index: usize, value: bool): bool {
        const word_index = index / 128;
        if (word_index >= words.len) return false;
        const bit_idx = index & 127;
        const mask = std.math.shl(u128, 1, bit_idx);
        const prev = words[word_index] & mask;
        if (value) {
            words[word_index] |= mask;
        } else {
            words[word_index] &= ~mask;
        }
        return prev != 0;
    }

    pub static fn fillMask(words: []u128, shift: usize) {
        const word_index = shift / 128;
        const bit_idx = shift & 127;
        let i: usize = 0;
        while (i < words.len) {
            if (i < word_index) {
                words[i] = BitOpsU128.MAX;
            } else if (i == word_index) {
                words[i] = std.math.shl(u128, 1, bit_idx) - 1;
            } else {
                words[i] = 0;
            }
            i += 1;
        }
    }

    pub static fn len(words: []const u128): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < words.len) {
            total += @as(usize, @popCount(words[i]));
            i += 1;
        }
        return total;
    }

    pub static fn firstIndex(words: []const u128): usize? {
        let i: usize = 0;
        while (i < words.len) {
            if (words[i] != 0) {
                return @as(usize, @ctz(words[i])) + (128 * i);
            }
            i += 1;
        }
        return null;
    }

    pub static fn lastIndex(words: []const u128): usize? {
        let i: usize = words.len;
        while (i > 0) {
            i -= 1;
            if (words[i] != 0) {
                const sub = BitOpsU128.lastIndex(words[i]);
                if (sub != null) {
                    return (128 * i) + sub.?;
                }
            }
        }
        return null;
    }

    pub static fn nextIndex(words: []const u128, index: usize): usize? {
        const segment = index / 128;
        if (segment >= words.len) return null;

        const intermediate = BitOpsU128.nextIndex(words[segment], index % 128);
        if (intermediate != null) {
            return segment * 128 + intermediate.?;
        }
        let j: usize = segment + 1;
        while (j < words.len) {
            if (words[j] != 0) {
                const sub = BitOpsU128.firstIndex(words[j]);
                if (sub != null) {
                    return 128 * j + sub.?;
                }
            }
            j += 1;
        }
        return null;
    }

    pub static fn prevIndex(words: []const u128, index: usize): usize? {
        const segment = index / 128;
        if (segment >= words.len) return null;

        const intermediate = BitOpsU128.prevIndex(words[segment], index % 128);
        if (intermediate != null) {
            return segment * 128 + intermediate.?;
        }
        let j: usize = segment;
        while (j > 0) {
            j -= 1;
            if (words[j] != 0) {
                const sub = BitOpsU128.lastIndex(words[j]);
                if (sub != null) {
                    return sub.? + (128 * j);
                }
            }
        }
        return null;
    }

    pub static fn firstFalseIndex(words: []const u128): usize? {
        let i: usize = 0;
        while (i < words.len) {
            if (words[i] != BitOpsU128.MAX) {
                return @as(usize, @ctz(~words[i])) + (128 * i);
            }
            i += 1;
        }
        return null;
    }

    pub static fn lastFalseIndex(words: []const u128): usize? {
        let i: usize = words.len;
        while (i > 0) {
            i -= 1;
            if (words[i] != BitOpsU128.MAX) {
                const sub = BitOpsU128.lastFalseIndex(words[i]);
                if (sub != null) {
                    return sub.? + (128 * i);
                }
            }
        }
        return null;
    }

    pub static fn nextFalseIndex(words: []const u128, index: usize): usize? {
        const segment = index / 128;
        if (segment >= words.len) return null;

        const intermediate = BitOpsU128.nextFalseIndex(words[segment], index % 128);
        if (intermediate != null) {
            return segment * 128 + intermediate.?;
        }
        let j: usize = segment + 1;
        while (j < words.len) {
            if (words[j] != BitOpsU128.MAX) {
                const sub = BitOpsU128.firstFalseIndex(words[j]);
                if (sub != null) {
                    return 128 * j + sub.?;
                }
            }
            j += 1;
        }
        return null;
    }

    pub static fn prevFalseIndex(words: []const u128, index: usize): usize? {
        const segment = index / 128;
        if (segment >= words.len) {
            return BitOpsWords.lastFalseIndex(words);
        }

        const intermediate = BitOpsU128.prevFalseIndex(words[segment], index % 128);
        if (intermediate != null) {
            return segment * 128 + intermediate.?;
        }
        let j: usize = segment;
        while (j > 0) {
            j -= 1;
            if (words[j] != BitOpsU128.MAX) {
                const sub = BitOpsU128.lastFalseIndex(words[j]);
                if (sub != null) {
                    return sub.? + (128 * j);
                }
            }
        }
        return null;
    }

    pub static fn bitAnd(words: []u128, other_words: []const u128) {
        let i: usize = 0;
        while (i < words.len && i < other_words.len) {
            words[i] &= other_words[i];
            i += 1;
        }
    }

    pub static fn bitOr(words: []u128, other_words: []const u128) {
        let i: usize = 0;
        while (i < words.len && i < other_words.len) {
            words[i] |= other_words[i];
            i += 1;
        }
    }

    pub static fn bitXor(words: []u128, other_words: []const u128) {
        let i: usize = 0;
        while (i < words.len && i < other_words.len) {
            words[i] ^= other_words[i];
            i += 1;
        }
    }

    pub static fn invert(words: []u128) {
        let i: usize = 0;
        while (i < words.len) {
            words[i] = ~words[i];
            i += 1;
        }
    }

    pub static fn toHex(allocator: std.mem.Allocator, words: []const u128): ![]u8 {
        let out = try std.fmt.allocPrint(allocator, "", .{});
        let i: usize = 0;
        while (i < words.len) {
            const next_out = try std.fmt.allocPrint(allocator, "{s}{x}", .{ out, words[i] });
            unsafe { allocator.free(out); }
            out = next_out;
            i += 1;
        }
        return out;
    }
}

/// Concrete `[2]u128` BitOps (`bitops_for_big!(2)`).
pub struct BitOpsBig2 {
    pub const WORDS: usize = 2;
    pub const BITS: usize = 256;

    pub static fn makeMask(shift: usize): [2]u128 {
        let out: [2]u128 = [0, 0];
        BitOpsWords.fillMask(out[0..2], shift);
        return out;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }
}

/// Concrete `[3]u128` BitOps (`bitops_for_big!(3)`).
pub struct BitOpsBig3 {
    pub const WORDS: usize = 3;
    pub const BITS: usize = 384;

    pub static fn makeMask(shift: usize): [3]u128 {
        let out: [3]u128 = [0, 0, 0];
        BitOpsWords.fillMask(out[0..3], shift);
        return out;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }
}

/// Concrete `[4]u128` BitOps (`bitops_for_big!(4)`).
pub struct BitOpsBig4 {
    pub const WORDS: usize = 4;
    pub const BITS: usize = 512;

    pub static fn makeMask(shift: usize): [4]u128 {
        let out: [4]u128 = [0, 0, 0, 0];
        BitOpsWords.fillMask(out[0..4], shift);
        return out;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }
}

/// Concrete `[5]u128` BitOps (`bitops_for_big!(5)`).
pub struct BitOpsBig5 {
    pub const WORDS: usize = 5;
    pub const BITS: usize = 640;

    pub static fn makeMask(shift: usize): [5]u128 {
        let out: [5]u128 = [0, 0, 0, 0, 0];
        BitOpsWords.fillMask(out[0..5], shift);
        return out;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }
}

/// Concrete `[6]u128` BitOps (`bitops_for_big!(6)`).
pub struct BitOpsBig6 {
    pub const WORDS: usize = 6;
    pub const BITS: usize = 768;

    pub static fn makeMask(shift: usize): [6]u128 {
        let out: [6]u128 = [0, 0, 0, 0, 0, 0];
        BitOpsWords.fillMask(out[0..6], shift);
        return out;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }
}

/// Concrete `[7]u128` BitOps (`bitops_for_big!(7)`).
pub struct BitOpsBig7 {
    pub const WORDS: usize = 7;
    pub const BITS: usize = 896;

    pub static fn makeMask(shift: usize): [7]u128 {
        let out: [7]u128 = [0, 0, 0, 0, 0, 0, 0];
        BitOpsWords.fillMask(out[0..7], shift);
        return out;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }
}

/// Concrete `[8]u128` BitOps (`bitops_for_big!(8)`).
pub struct BitOpsBig8 {
    pub const WORDS: usize = 8;
    pub const BITS: usize = 1024;

    pub static fn makeMask(shift: usize): [8]u128 {
        let out: [8]u128 = [0, 0, 0, 0, 0, 0, 0, 0];
        BitOpsWords.fillMask(out[0..8], shift);
        return out;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }
}
