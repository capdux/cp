// RFC 1951 Huffman tables, length/distance code mappings, extra bits, and canonical code generation.
// Ported 1:1 from crates.io/deflate@1.0.0 src/huffman_table.rs.

import { reverseBitsFast } from "./bitstream.cp";

const std = @import("std");

pub const NUM_LENGTH_CODES: usize = 29;
pub const NUM_DISTANCE_CODES: usize = 30;
pub const NUM_LITERALS_AND_LENGTHS: usize = 286;
pub const MAX_CODE_LENGTH: usize = 15;
pub const MIN_MATCH: u16 = 3;
pub const MAX_MATCH: u16 = 258;
pub const MIN_DISTANCE: u16 = 1;
pub const MAX_DISTANCE: u16 = 32768;
pub const END_OF_BLOCK_POSITION: usize = 256;
pub const LENGTH_BITS_START: u16 = 257;

/// Extra bits for length codes 257..=285 (indexed by `code - 257`).
pub const LENGTH_EXTRA_BITS: [29]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4,
    5, 5, 5, 5, 0,
];

/// Base match length for length codes 257..=285.
pub const LENGTH_BASE: [29]u16 = [
    3, 4, 5, 6, 7, 8, 9, 10,
    11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115,
    131, 163, 195, 227, 258,
];

/// Extra bits for distance codes 0..=29.
pub const DISTANCE_EXTRA_BITS: [30]u8 = [
    0, 0, 0, 0, 1, 1, 2, 2,
    3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10,
    11, 11, 12, 12, 13, 13,
];

/// Base distance for distance codes 0..=29.
pub const DISTANCE_BASE: [30]u16 = [
    1, 2, 3, 4, 5, 7, 9, 13,
    17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073,
    4097, 6145, 8193, 12289, 16385, 24577,
];

/// RFC 1951 fixed Huffman literal/length bit lengths (288 entries).
pub fn fixedLitLenLengths(): [288]u8 {
    let lens: [288]u8 = undefined;
    let i: usize = 0;
    while (i <= 143) { lens[i] = 8; i += 1; }
    while (i <= 255) { lens[i] = 9; i += 1; }
    while (i <= 279) { lens[i] = 7; i += 1; }
    while (i <= 287) { lens[i] = 8; i += 1; }
    return lens;
}

/// RFC 1951 fixed Huffman distance bit lengths (all 30 codes are 5 bits).
pub const FIXED_CODE_LENGTHS_DISTANCE: [30]u8 = [
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
];

/// Number of extra bits for a length code index `0..=28` (representing symbol `257 + code`).
pub fn numExtraBitsForLengthCode(code: u8): u8 {
    if (@as(usize, code) >= NUM_LENGTH_CODES) return 0;
    return LENGTH_EXTRA_BITS[@as(usize, code)];
}

/// Number of extra bits for a distance code `0..=29`.
pub fn numExtraBitsForDistanceCode(code: u8): u8 {
    if (@as(usize, code) >= NUM_DISTANCE_CODES) return 0;
    return DISTANCE_EXTRA_BITS[@as(usize, code)];
}

/// Map a match length `3..=258` to its RFC 1951 literal/length symbol `257..=285`.
pub fn getLengthCode(length: u16): usize {
    if (length >= 258) return 285;
    if (length <= 10) return @as(usize, length) + 254;
    let i: usize = 8;
    while (i < 28) {
        if (length < LENGTH_BASE[i + 1]) return 257 + i;
        i += 1;
    }
    return 285;
}

/// Map a match distance `1..=32768` to its RFC 1951 distance symbol `0..=29`.
pub fn getDistanceCode(distance: u16): u8 {
    if (distance <= 4) return @intCast(distance - 1);
    let i: usize = 4;
    while (i < 29) {
        if (distance < DISTANCE_BASE[i + 1]) return @intCast(i);
        i += 1;
    }
    return 29;
}

/// A single LSB-first Huffman code and its bit length.
pub struct HuffmanCode {
    pub code: u16,
    pub length: u8,

    pub static fn init(code: u16, length: u8): HuffmanCode {
        return HuffmanCode { code: code, length: length };
    }
}

/// Complete bit encoding of a match length/distance pair (Huffman code + extra bits).
pub struct LengthAndDistanceBits {
    pub length_code: HuffmanCode,
    pub length_extra: HuffmanCode,
    pub distance_code: HuffmanCode,
    pub distance_extra: HuffmanCode,
}

/// RFC 1951 Section 3.2.2 canonical Huffman code generation in-place (with LSB-first bit reversal).
pub fn createCodesInPlace(code_table: []u16, length_table: []const u8) {
    let bl_count: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    for (len of length_table) {
        if (len > 0 and @as(usize, len) <= MAX_CODE_LENGTH) {
            bl_count[@as(usize, len)] += 1;
        }
    }

    let next_code: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let code: u16 = 0;
    let bits: usize = 1;
    while (bits <= MAX_CODE_LENGTH) {
        code = (code + bl_count[bits - 1]) << 1;
        next_code[bits] = code;
        bits += 1;
    }

    let i: usize = 0;
    while (i < length_table.len and i < code_table.len) {
        const len = length_table[i];
        if (len != 0) {
            const c_val = next_code[@as(usize, len)];
            next_code[@as(usize, len)] += 1;
            code_table[i] = reverseBitsFast(c_val, len);
        } else {
            code_table[i] = 0;
        }
        i += 1;
    }
}

/// Active Huffman encoding table for a DEFLATE block (`deflate::huffman_table::HuffmanTable`).
pub struct HuffmanTable {
    pub lit_len_codes: [288]u16,
    pub lit_len_lengths: [288]u8,
    pub dist_codes: [30]u16,
    pub dist_lengths: [30]u8,

    pub static fn empty(): HuffmanTable {
        return HuffmanTable {
            lit_len_codes: unsafe { std.mem.zeroes([288]u16) },
            lit_len_lengths: unsafe { std.mem.zeroes([288]u8) },
            dist_codes: unsafe { std.mem.zeroes([30]u16) },
            dist_lengths: unsafe { std.mem.zeroes([30]u8) },
        };
    }

    pub static fn fixed(): HuffmanTable {
        let t = HuffmanTable.empty();
        t.lit_len_lengths = fixedLitLenLengths();
        t.dist_lengths = FIXED_CODE_LENGTHS_DISTANCE;
        createCodesInPlace(t.lit_len_codes[0..], t.lit_len_lengths[0..]);
        createCodesInPlace(t.dist_codes[0..], t.dist_lengths[0..]);
        return t;
    }

    pub static fn fromLengths(lit_lengths: []const u8, dist_lengths: []const u8): HuffmanTable {
        let t = HuffmanTable.empty();
        t.updateFromLengths(lit_lengths, dist_lengths);
        return t;
    }

    pub fn updateFromLengths(*_, lit_lengths: []const u8, dist_lengths: []const u8) {
        let i: usize = 0;
        while (i < 288) {
            _.lit_len_lengths[i] = if (i < lit_lengths.len) lit_lengths[i] else 0;
            i += 1;
        }
        let j: usize = 0;
        while (j < 30) {
            _.dist_lengths[j] = if (j < dist_lengths.len) dist_lengths[j] else 0;
            j += 1;
        }
        createCodesInPlace(_.lit_len_codes[0..], _.lit_len_lengths[0..]);
        createCodesInPlace(_.dist_codes[0..], _.dist_lengths[0..]);
    }

    pub fn setFixed(*_) {
        _.lit_len_lengths = fixedLitLenLengths();
        _.dist_lengths = FIXED_CODE_LENGTHS_DISTANCE;
        createCodesInPlace(_.lit_len_codes[0..], _.lit_len_lengths[0..]);
        createCodesInPlace(_.dist_codes[0..], _.dist_lengths[0..]);
    }

    pub fn getLiteral(literal: u8): HuffmanCode {
        const idx: usize = @as(usize, literal);
        return HuffmanCode.init(_.lit_len_codes[idx], _.lit_len_lengths[idx]);
    }

    pub fn getEndOfBlock(): HuffmanCode {
        return HuffmanCode.init(_.lit_len_codes[END_OF_BLOCK_POSITION], _.lit_len_lengths[END_OF_BLOCK_POSITION]);
    }

    pub fn getLengthDistance(length: u16, distance: u16): LengthAndDistanceBits {
        const lsym = getLengthCode(length);
        const lidx = lsym - 257;
        const lextra_bits = LENGTH_EXTRA_BITS[lidx];
        const lextra_val = length - LENGTH_BASE[lidx];

        const dsym = getDistanceCode(distance);
        const didx: usize = @as(usize, dsym);
        const dextra_bits = DISTANCE_EXTRA_BITS[didx];
        const dextra_val = distance - DISTANCE_BASE[didx];

        return LengthAndDistanceBits {
            length_code: HuffmanCode.init(_.lit_len_codes[lsym], _.lit_len_lengths[lsym]),
            length_extra: HuffmanCode.init(lextra_val, lextra_bits),
            distance_code: HuffmanCode.init(_.dist_codes[didx], _.dist_lengths[didx]),
            distance_extra: HuffmanCode.init(dextra_val, dextra_bits),
        };
    }
}
