// deflate64/src/huffman_tree.cp — Packed 9-bit lookup table + interleaved binary tree Huffman decoder.
// Ported 1:1 from crates.io/deflate64@0.1.12 `src/huffman_tree.rs`.

import {
    InternalStatus,
    U16Status,
} from "./types.cp";
import { InputBuffer } from "./input_buffer.cp";

/// Number of low bits holding the symbol index (`0..=288`) in a packed table entry.
pub const SYMBOL_BITS: u8 = 9;
/// Bitmask extracting the 9-bit symbol from a packed `i16` entry (`0x1FF`).
pub const SYMBOL_MASK: i16 = 511;

/// Maximum number of code lengths in a Huffman tree (literal/length alphabet size).
pub const MAX_CODE_LENGTHS: usize = 288;
/// Direct lookup table bit width (512 entries).
pub const TABLE_BITS: u8 = 9;
/// Direct lookup table entry count (`1 << 9 = 512`).
pub const TABLE_SIZE: usize = 512;
/// Mask for indexing into the 9-bit lookup table (`511`).
pub const TABLE_BITS_MASK: usize = 511;
/// Interleaved overflow binary tree node capacity (`MAX_CODE_LENGTHS * 4 = 1152`).
pub const MAX_TREE_NODES: usize = 1152;

/// Maximum literal/length tree elements (288).
pub const MAX_LITERAL_TREE_ELEMENTS: usize = 288;
/// Maximum distance tree elements (32).
pub const MAX_DIST_TREE_ELEMENTS: usize = 32;
/// End-of-block symbol code (256).
pub const END_OF_BLOCK_CODE: usize = 256;
/// Number of code-length alphabet elements (19).
pub const NUMBER_OF_CODE_LENGTH_TREE_ELEMENTS: usize = 19;

/// Unpacked `(symbol, code_length)` pair from a positive Huffman table entry.
pub struct UnpackedEntry {
    pub symbol: u16,
    pub code_length: i32,
}

/// Packs `(symbol, code_len)` into a positive `i16`:
/// bits 0..8 = symbol (`0..288`), bits 9..13 = code length (`1..16`).
pub fn packEntry(symbol: i16, code_len: u8): i16 {
    return symbol | (@as(i16, @intCast(code_len)) << 9);
}

/// Unpacks a positive Huffman table entry into `(symbol, code_length)`.
pub fn unpackEntry(entry: i16): UnpackedEntry {
    return UnpackedEntry {
        symbol: @as(u16, @intCast(entry & SYMBOL_MASK)),
        code_length: @as(i32, @intCast(entry >> 9)),
    };
}

/// Reverses the low `length` (`1..=16`) bits of `code`.
pub fn bitReverse(code: u32, length: usize): u32 {
    const rev = @bitReverse(code);
    const shift: u5 = @as(u5, @intCast(32 - length));
    return rev >> shift;
}

/// Generates the RFC 1951 static literal/length Huffman code lengths (288 entries).
pub fn getStaticLiteralTreeLength(): [288]u8 {
    let lens = std.mem.zeroes([288]u8);
    let i: usize = 0;
    while (i < 144) {
        lens[i] = 8;
        i += 1;
    }
    while (i < 256) {
        lens[i] = 9;
        i += 1;
    }
    while (i < 280) {
        lens[i] = 7;
        i += 1;
    }
    while (i < 288) {
        lens[i] = 8;
        i += 1;
    }
    return lens;
}

/// Generates the RFC 1951 static distance Huffman code lengths (32 entries of 5 bits each).
pub fn getStaticDistanceTreeLength(): [32]u8 {
    let lens: [32]u8 = std.mem.zeroes([32]u8);
    let i: usize = 0;
    while (i < 32) {
        lens[i] = 5;
        i += 1;
    }
    return lens;
}

/// Huffman decoding tree using a 512-entry 9-bit direct lookup table and an interleaved
/// binary tree for codes longer than 9 bits.
///
/// Positive entries hold `packEntry(symbol, code_len)`.
/// Negative entries hold `-left_index`, where `nodes[left_index]` is the left child
/// and `nodes[left_index + 1]` is the right child.
pub struct HuffmanTree {
    /// Active number of symbols in `code_length_array` (`19`, `32`, or `288`).
    pub code_lengths_length: u16,
    /// 9-bit direct lookup table.
    pub table: [512]i16,
    /// Interleaved binary tree nodes for codes of length 10..16.
    pub nodes: [1152]i16,
    /// Stored code lengths for checkpoint serialization and table construction.
    pub code_length_array: [288]u8,

    /// Constructs an empty/uninitialized `HuffmanTree`.
    pub static fn invalid(): HuffmanTree {
        return HuffmanTree {
            code_lengths_length: 0,
            table: std.mem.zeroes([512]i16),
            nodes: std.mem.zeroes([1152]i16),
            code_length_array: std.mem.zeroes([288]u8),
        };
    }

    /// Constructs the RFC 1951 static literal/length Huffman tree.
    pub static fn staticLiteralLengthTree(): HuffmanTree {
        let tree = HuffmanTree.invalid();
        const lens = getStaticLiteralTreeLength();
        const st = tree.newInPlace(&lens);
        if (st != InternalStatus.Ok) {
            @panic("failed to build static literal/length HuffmanTree");
        }
        return tree;
    }

    /// Constructs the RFC 1951 static distance Huffman tree.
    pub static fn staticDistanceTree(): HuffmanTree {
        let tree = HuffmanTree.invalid();
        const lens = getStaticDistanceTreeLength();
        const st = tree.newInPlace(&lens);
        if (st != InternalStatus.Ok) {
            @panic("failed to build static distance HuffmanTree");
        }
        return tree;
    }

    /// Builds a new `HuffmanTree` from `lens`, returning `null` on invalid Huffman data.
    pub static fn new(lens: []const u8): HuffmanTree? {
        let tree = HuffmanTree.invalid();
        if (tree.newInPlace(lens) != InternalStatus.Ok) {
            return null;
        }
        return tree;
    }

    /// Rebuilds this `HuffmanTree` in-place from `lens` without allocating.
    pub fn newInPlace(*_, lens: []const u8): InternalStatus {
        _.table = std.mem.zeroes([512]i16);
        _.nodes = std.mem.zeroes([1152]i16);
        _.code_lengths_length = @as(u16, @intCast(lens.len));
        let i: usize = 0;
        while (i < lens.len) {
            _.code_length_array[i] = lens[i];
            i += 1;
        }
        while (i < MAX_CODE_LENGTHS) {
            _.code_length_array[i] = 0;
            i += 1;
        }
        return _.createTable();
    }

    /// Computes canonical bit-reversed Huffman codes for all symbols with non-zero length.
    pub fn calculateHuffmanCode(): [288]u32 {
        const count_len: usize = @as(usize, @intCast(_.code_lengths_length));
        let bit_length_count: [17]u32 = std.mem.zeroes([17]u32);
        let i: usize = 0;
        while (i < count_len) {
            const cl: usize = @as(usize, @intCast(_.code_length_array[i]));
            if (cl < 17) {
                bit_length_count[cl] += 1;
            }
            i += 1;
        }
        bit_length_count[0] = 0;

        let next_code: [17]u32 = std.mem.zeroes([17]u32);
        let temp_code: u32 = 0;
        let bits: usize = 1;
        while (bits <= 16) {
            temp_code = (temp_code + bit_length_count[bits - 1]) << 1;
            next_code[bits] = temp_code;
            bits += 1;
        }

        let code: [288]u32 = std.mem.zeroes([288]u32);
        let sym: usize = 0;
        while (sym < count_len) {
            const cl: usize = @as(usize, @intCast(_.code_length_array[sym]));
            if (cl > 0 && cl <= 16) {
                code[sym] = bitReverse(next_code[cl], cl);
                next_code[cl] += 1;
            }
            sym += 1;
        }
        return code;
    }

    /// Populates `table` and `nodes` from `code_length_array`.
    pub fn createTable(*_): InternalStatus {
        const code_array = _.calculateHuffmanCode();
        const code_lengths_len: usize = @as(usize, @intCast(_.code_lengths_length));
        let avail: i16 = 1; // skip 0 because -0 is 0 and cannot be distinguished by sign

        let ch: usize = 0;
        while (ch < code_lengths_len) {
            const len = _.code_length_array[ch];
            if (len > 0) {
                if (len > 16) {
                    return InternalStatus.DataError;
                }
                let start: usize = @as(usize, @intCast(code_array[ch]));
                if (len <= TABLE_BITS) {
                    const increment: usize = @as(usize, 1) << @as(u6, @intCast(len));
                    if (start >= increment) {
                        return InternalStatus.DataError;
                    }
                    const locs: usize = @as(usize, 1) << @as(u6, @intCast(TABLE_BITS - len));
                    let k: usize = 0;
                    while (k < locs) {
                        _.table[start] = packEntry(@as(i16, @intCast(ch)), len);
                        start += increment;
                        k += 1;
                    }
                } else {
                    let overflow_bits: u8 = len - TABLE_BITS;
                    let code_bit_mask: usize = @as(usize, 1) << @as(u6, @intCast(TABLE_BITS));
                    let index: usize = start & TABLE_BITS_MASK;
                    let in_table: bool = true;

                    while (true) {
                        const cur_val: i16 = if (in_table) _.table[index] else _.nodes[index];
                        let next_val: i16 = cur_val;
                        if (next_val == 0) {
                            next_val = -(avail * 2);
                            if (in_table) {
                                _.table[index] = next_val;
                            } else {
                                _.nodes[index] = next_val;
                            }
                            avail += 1;
                        }
                        if (next_val > 0) {
                            return InternalStatus.DataError;
                        }

                        const left_index: usize = @as(usize, @intCast(-next_val));
                        const bit_set: usize = if ((start & code_bit_mask) != 0) 1 else 0;
                        index = left_index + bit_set;
                        if (index >= MAX_TREE_NODES) {
                            return InternalStatus.DataError;
                        }
                        in_table = false;
                        code_bit_mask <<= 1;
                        overflow_bits -= 1;
                        if (overflow_bits == 0) {
                            break;
                        }
                    }

                    _.nodes[index] = packEntry(@as(i16, @intCast(ch)), len);
                }
            }
            ch += 1;
        }
        return InternalStatus.Ok;
    }

    /// Decodes the next Huffman symbol from `input`, safely handling partial input.
    pub fn getNextSymbol(input: *InputBuffer): U16Status {
        const bit_buffer = input.tryLoad16Bits();
        if (input.availableBits() == 0) {
            return U16Status {
                status: InternalStatus.DataNeeded,
                value: 0,
            };
        }

        let entry: i16 = _.table[@as(usize, @intCast(bit_buffer)) & TABLE_BITS_MASK];
        let bits: u32 = bit_buffer >> 9;
        while (entry < 0) {
            const child_index: usize = @as(usize, @intCast(-entry)) + @as(usize, @intCast(bits & 1));
            entry = _.nodes[child_index];
            bits >>= 1;
        }

        const unpacked = unpackEntry(entry);
        if (unpacked.code_length <= 0 || unpacked.code_length > 16) {
            return U16Status {
                status: InternalStatus.DataError,
                value: 0,
            };
        }

        if (unpacked.code_length > input.availableBits()) {
            return U16Status {
                status: InternalStatus.DataNeeded,
                value: 0,
            };
        }

        input.skipBits(unpacked.code_length);
        return U16Status {
            status: InternalStatus.Ok,
            value: unpacked.symbol,
        };
    }

    /// Fast-path Huffman symbol decoder assuming >= 16 bits are available in `input`.
    pub fn getNextSymbolAssumeInput(input: *InputBuffer): U16Status {
        const bit_buffer = input.load16BitsAssumeInput();
        let entry: i16 = _.table[@as(usize, @intCast(bit_buffer)) & TABLE_BITS_MASK];
        let bits: u32 = bit_buffer >> 9;
        while (entry < 0) {
            const child_index: usize = @as(usize, @intCast(-entry)) + @as(usize, @intCast(bits & 1));
            entry = _.nodes[child_index];
            bits >>= 1;
        }
        const unpacked = unpackEntry(entry);
        if (unpacked.code_length == 0) {
            return U16Status {
                status: InternalStatus.DataError,
                value: 0,
            };
        }
        input.skipBits(unpacked.code_length);
        return U16Status {
            status: InternalStatus.Ok,
            value: unpacked.symbol,
        };
    }

    /// Returns the slice of active code lengths stored in this tree.
    pub fn codeLengths(*_): []const u8 {
        const n: usize = @as(usize, @intCast(_.code_lengths_length));
        return _.code_length_array[0..n];
    }
}
