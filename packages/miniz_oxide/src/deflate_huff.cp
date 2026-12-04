// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// Deflate Huffman encoding tables, bit buffer, RLE code-length packer, and `HuffmanOxide`.
///
/// 1:1 port of the Huffman & bitstream core from Rust `miniz_oxide` v0.8.9 (`src/deflate/core.rs`).

import { HUFFMAN_LENGTH_ORDER } from "./shared.cp";

/// Internal error returned when an output or packing buffer overflows.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub err DeflateError {
    BufferOverflow,
}

/// Maximum Huffman code bit length supported by DEFLATE (RFC 1951).
pub const MAX_SUPPORTED_HUFF_CODESIZE: usize = 15;

/// Maximum number of Huffman symbols in the literal/length table.
pub const MAX_HUFF_SYMBOLS: usize = 288;

/// Size of hash chain mask for fast compression mode (level 1).
pub const LEVEL1_HASH_SIZE_MASK: u32 = 4095;

/// The number of Huffman tables used by the compressor (litlen, dist, code-lengths).
pub const MAX_HUFF_TABLES: usize = 3;

/// Literal/length symbol count.
pub const MAX_HUFF_SYMBOLS_0: usize = 288;

/// Distance symbol count.
pub const MAX_HUFF_SYMBOLS_1: usize = 32;

/// Huffman code-length symbol count.
pub const MAX_HUFF_SYMBOLS_2: usize = 19;

/// Offset added to `LEN_SYM` entries to form the actual literal/length symbol index.
pub const LEN_SYM_OFFSET: usize = 256;

/// Table index for literal/length codes in `HuffmanOxide`.
pub const LITLEN_TABLE: usize = 0;

/// Table index for distance codes in `HuffmanOxide`.
pub const DIST_TABLE: usize = 1;

/// Table index for run-length encoded Huffman code lengths in `HuffmanOxide`.
pub const HUFF_CODES_TABLE: usize = 2;

/// Length code for length values minus 256.
pub const LEN_SYM: [256]u8 = [
    1, 2, 3, 4, 5, 6, 7, 8, 9, 9, 10, 10, 11, 11, 12, 12,
    13, 13, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15, 16, 16, 16, 16,
    17, 17, 17, 17, 17, 17, 17, 17, 18, 18, 18, 18, 18, 18, 18, 18,
    19, 19, 19, 19, 19, 19, 19, 19, 20, 20, 20, 20, 20, 20, 20, 20,
    21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21,
    22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
    25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25,
    25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25,
    26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26,
    26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26,
    27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27,
    27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 29,
];

/// Number of extra bits for length values.
pub const LEN_EXTRA: [256]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 0,
];

/// Distance codes for distances smaller than 512.
pub const SMALL_DIST_SYM: [512]u8 = [
     0,  1,  2,  3,  4,  4,  5,  5,  6,  6,  6,  6,  7,  7,  7,  7,
     8,  8,  8,  8,  8,  8,  8,  8,  9,  9,  9,  9,  9,  9,  9,  9,
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
    13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
    14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14,
    14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14,
    14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14,
    14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17,
];

/// Number of extra bits for distances smaller than 512.
pub const SMALL_DIST_EXTRA: [512]u8 = [
    0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
];

/// Base values to calculate distances above 512.
pub const LARGE_DIST_SYM: [128]u8 = [
     0,  0, 18, 19, 20, 20, 21, 21, 22, 22, 22, 22, 23, 23, 23, 23,
    24, 24, 24, 24, 24, 24, 24, 24, 25, 25, 25, 25, 25, 25, 25, 25,
    26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 26,
    27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
    29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29, 29,
];

/// Number of extra bits for distances above 512.
pub const LARGE_DIST_EXTRA: [128]u8 = [
     0,  0,  8,  8,  9,  9,  9,  9, 10, 10, 10, 10, 10, 10, 10, 10,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
    13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
    13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
    13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13,
];

/// Bitmasks for extracting `0..=16` low-order bits.
pub const BITMASKS: [17]u32 = [
    0x0000, 0x0001, 0x0003, 0x0007, 0x000F, 0x001F, 0x003F, 0x007F, 0x00FF,
    0x01FF, 0x03FF, 0x07FF, 0x0FFF, 0x1FFF, 0x3FFF, 0x7FFF, 0xFFFF,
];

/// Reverse all 16 bits of a `u16` value.
pub fn reverse_bits_u16(n: u16): u16 {
    let x: u16 = ((n & 0xAAAA) >> 1) | ((n & 0x5555) << 1);
    x = ((x & 0xCCCC) >> 2) | ((x & 0x3333) << 2);
    x = ((x & 0xF0F0) >> 4) | ((x & 0x0F0F) << 4);
    return (x >> 8) | (x << 8);
}

/// Frequency/symbol pair used during radix sort and minimum-redundancy tree building.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SymFreq {
    pub key: u16 = 0;
    pub sym_index: u16 = 0;
}

/// Saved snapshot of `OutputBufferOxide` cursor and bit buffer state.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SavedOutputBufferOxide {
    pub pos: usize = 0;
    pub bit_buffer: u32 = 0;
    pub bits_in: u32 = 0;
    pub local: bool = true;
}

/// Output byte/bit writer wrapping either the caller's output slice or `ParamsOxide.local_buf`.
pub struct OutputBufferOxide {
    pub inner: []u8;
    pub inner_pos: usize = 0;
    pub local: bool = true;
    pub bit_buffer: u32 = 0;
    pub bits_in: u32 = 0;

    /// Write `len` bits from `bits` to the bit buffer and flush whole bytes to `inner`.
    pub fn put_bits(*_, bits: u32, len: u32) {
        _.bit_buffer |= bits << (_.bits_in as u5);
        _.bits_in += len;

        while (_.bits_in >= 8) {
            _.inner[_.inner_pos] = (_.bit_buffer & 0xFF) as u8;
            _.inner_pos += 1;
            _.bit_buffer >>= 8;
            _.bits_in -= 8;
        }
    }

    /// Write the provided bits to the bit buffer without flushing anything.
    pub fn put_bits_no_flush(*_, bits: u32, len: u32) {
        _.bit_buffer |= bits << (_.bits_in as u5);
        _.bits_in += len;
    }

    /// Capture the current buffer position and bit state.
    pub fn save(): SavedOutputBufferOxide {
        return SavedOutputBufferOxide{
            pos: _.inner_pos,
            bit_buffer: _.bit_buffer,
            bits_in: _.bits_in,
            local: _.local,
        };
    }

    /// Restore a previously saved buffer position and bit state.
    pub fn load(*_, saved: SavedOutputBufferOxide) {
        _.inner_pos = saved.pos;
        _.bit_buffer = saved.bit_buffer;
        _.bits_in = saved.bits_in;
        _.local = saved.local;
    }

    /// Pad the bit buffer to a whole byte with zeroes and write that byte to the output buffer.
    pub fn pad_to_bytes(*_) {
        if (_.bits_in != 0) {
            const len = 8 - _.bits_in;
            _.put_bits(0, len);
        }
    }

    /// Copy raw bytes directly to the byte-aligned output buffer.
    pub fn write_bytes(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.inner[_.inner_pos + i] = bytes[i];
            i += 1;
        }
        _.inner_pos += bytes.len;
    }
}

/// 64-bit accumulator bit buffer for fast LZ77 code emission.
@[Copy, Clone, Debug]
pub struct BitBuffer {
    pub bit_buffer: u64 = 0;
    pub bits_in: u32 = 0;

    /// Append `len` bits to the 64-bit bit buffer without flushing.
    pub fn put_fast(*_, bits: u64, len: u32) {
        _.bit_buffer |= bits << (_.bits_in as u6);
        _.bits_in += len;
    }

    /// Flush whole bytes from the 64-bit bit buffer into `output`.
    pub fn flush(*_, output: *OutputBufferOxide): void!DeflateError {
        const pos = output.inner_pos;
        if (pos + 8 > output.inner.len) {
            return DeflateError.BufferOverflow;
        }
        const v = _.bit_buffer;
        output.inner[pos + 0] = (v & 0xFF) as u8;
        output.inner[pos + 1] = ((v >> 8) & 0xFF) as u8;
        output.inner[pos + 2] = ((v >> 16) & 0xFF) as u8;
        output.inner[pos + 3] = ((v >> 24) & 0xFF) as u8;
        output.inner[pos + 4] = ((v >> 32) & 0xFF) as u8;
        output.inner[pos + 5] = ((v >> 40) & 0xFF) as u8;
        output.inner[pos + 6] = ((v >> 48) & 0xFF) as u8;
        output.inner[pos + 7] = ((v >> 56) & 0xFF) as u8;

        const adv = (_.bits_in >> 3) as usize;
        if (output.inner_pos + adv > output.inner.len) {
            return DeflateError.BufferOverflow;
        }
        output.inner_pos += adv;
        const shift_amt = (_.bits_in & (~(7 as u32))) as u6;
        _.bit_buffer >>= shift_amt;
        _.bits_in &= 7;
    }
}

/// Write `src` bytes into `dst` at `dst_pos`, advancing `dst_pos`.
pub fn write_packed(src: []const u8, dst: []u8, dst_pos: *usize): void!DeflateError {
    const pos = dst_pos.*;
    if (pos + src.len > dst.len) {
        return DeflateError.BufferOverflow;
    }
    let i: usize = 0;
    while (i < src.len) {
        dst[pos + i] = src[i];
        i += 1;
    }
    dst_pos.* = pos + src.len;
}

/// Status of RLE encoding of Huffman code lengths.
@[Copy, Clone, Debug]
pub struct Rle {
    pub z_count: u32 = 0;
    pub repeat_count: u16 = 0;
    pub prev_code_size: u8 = 0xFF;

    /// Flush any pending non-zero repeated code-length run into `packed_code_sizes`.
    pub fn flush_prev_code_size(
        *_,
        packed_code_sizes: []u8,
        packed_pos: *usize,
        h: *HuffmanOxide,
    ): void!DeflateError {
        if (_.repeat_count != 0) {
            if (_.repeat_count < 3) {
                const idx = _.prev_code_size as usize;
                h.count[HUFF_CODES_TABLE][idx] =
                    ((h.count[HUFF_CODES_TABLE][idx] as u32 + _.repeat_count as u32) & 0xFFFF) as u16;
                const code = _.prev_code_size;
                let tmp: [3]u8 = [code, code, code];
                write_packed(tmp[0..(_.repeat_count as usize)], packed_code_sizes, packed_pos)?;
            } else {
                h.count[HUFF_CODES_TABLE][16] =
                    ((h.count[HUFF_CODES_TABLE][16] as u32 + 1) & 0xFFFF) as u16;
                let tmp: [2]u8 = [16, (_.repeat_count - 3) as u8];
                write_packed(tmp[0..2], packed_code_sizes, packed_pos)?;
            }
            _.repeat_count = 0;
        }
    }

    /// Flush any pending zero code-length run into `packed_code_sizes`.
    pub fn flush_zero_code_size(
        *_,
        packed_code_sizes: []u8,
        packed_pos: *usize,
        h: *HuffmanOxide,
    ): void!DeflateError {
        if (_.z_count != 0) {
            if (_.z_count < 3) {
                h.count[HUFF_CODES_TABLE][0] =
                    ((h.count[HUFF_CODES_TABLE][0] as u32 + _.z_count) & 0xFFFF) as u16;
                let tmp: [3]u8 = [0, 0, 0];
                write_packed(tmp[0..(_.z_count as usize)], packed_code_sizes, packed_pos)?;
            } else if (_.z_count <= 10) {
                h.count[HUFF_CODES_TABLE][17] =
                    ((h.count[HUFF_CODES_TABLE][17] as u32 + 1) & 0xFFFF) as u16;
                let tmp: [2]u8 = [17, (_.z_count - 3) as u8];
                write_packed(tmp[0..2], packed_code_sizes, packed_pos)?;
            } else {
                h.count[HUFF_CODES_TABLE][18] =
                    ((h.count[HUFF_CODES_TABLE][18] as u32 + 1) & 0xFFFF) as u16;
                let tmp: [2]u8 = [18, (_.z_count - 11) as u8];
                write_packed(tmp[0..2], packed_code_sizes, packed_pos)?;
            }
            _.z_count = 0;
        }
    }
}

/// A struct containing data about Huffman codes and symbol frequencies.
///
/// Mirrors `crate::deflate::core::HuffmanOxide`.
pub struct HuffmanOxide {
    /// Number of occurrences of each symbol.
    pub count: [MAX_HUFF_TABLES][MAX_HUFF_SYMBOLS]u16 = [[0; MAX_HUFF_SYMBOLS]; MAX_HUFF_TABLES];
    /// The bits of the Huffman code assigned to each symbol.
    pub codes: [MAX_HUFF_TABLES][MAX_HUFF_SYMBOLS]u16 = [[0; MAX_HUFF_SYMBOLS]; MAX_HUFF_TABLES];
    /// The bit length of the Huffman code assigned to each symbol.
    pub code_sizes: [MAX_HUFF_TABLES][MAX_HUFF_SYMBOLS]u8 = [[0; MAX_HUFF_SYMBOLS]; MAX_HUFF_TABLES];

    /// Create a zero-initialized `HuffmanOxide`.
    pub static fn default(): HuffmanOxide {
        return HuffmanOxide{
            count: [[0; MAX_HUFF_SYMBOLS]; MAX_HUFF_TABLES],
            codes: [[0; MAX_HUFF_SYMBOLS]; MAX_HUFF_TABLES],
            code_sizes: [[0; MAX_HUFF_SYMBOLS]; MAX_HUFF_TABLES],
        };
    }

    /// Zero out all counts, codes, and code sizes.
    pub fn reset(*_) {
        let t: usize = 0;
        while (t < MAX_HUFF_TABLES) {
            let i: usize = 0;
            while (i < MAX_HUFF_SYMBOLS) {
                _.count[t][i] = 0;
                _.codes[t][i] = 0;
                _.code_sizes[t][i] = 0;
                i += 1;
            }
            t += 1;
        }
    }

    /// Two-pass LSB radix sort of `SymFreq` entries by `key`.
    /// Returns `true` if the sorted output resides in `symbols0`, `false` if in `symbols1`.
    pub static fn radix_sort_symbols(symbols0: []SymFreq, symbols1: []SymFreq): bool {
        let hist: [2][256]usize = [[0; 256]; 2];

        let i: usize = 0;
        while (i < symbols0.len) {
            hist[0][(symbols0[i].key & 0xFF) as usize] += 1;
            hist[1][((symbols0[i].key >> 8) & 0xFF) as usize] += 1;
            i += 1;
        }

        let n_passes: usize = 2;
        if (symbols0.len == hist[1][0]) {
            n_passes = 1;
        }

        let in_zero = true;
        let pass: usize = 0;
        while (pass < n_passes) {
            let offsets: [256]usize = [0; 256];
            let offset: usize = 0;
            let b: usize = 0;
            while (b < 256) {
                offsets[b] = offset;
                offset += hist[pass][b];
                b += 1;
            }

            const shift_amt = (pass * 8) as u4;
            let s: usize = 0;
            if (in_zero) {
                while (s < symbols0.len) {
                    const sym = symbols0[s];
                    const j = ((sym.key >> shift_amt) & 0xFF) as usize;
                    symbols1[offsets[j]] = sym;
                    offsets[j] += 1;
                    s += 1;
                }
            } else {
                while (s < symbols1.len) {
                    const sym = symbols1[s];
                    const j = ((sym.key >> shift_amt) & 0xFF) as usize;
                    symbols0[offsets[j]] = sym;
                    offsets[j] += 1;
                    s += 1;
                }
            }
            in_zero = !in_zero;
            pass += 1;
        }

        return in_zero;
    }

    /// In-place Moffat/Katajainen minimum-redundancy Huffman code length calculation.
    pub static fn calculate_minimum_redundancy(symbols: []SymFreq) {
        const n = symbols.len;
        if (n == 0) {
            return;
        }
        if (n == 1) {
            symbols[0].key = 1;
            return;
        }

        symbols[0].key = ((symbols[0].key as u32 + symbols[1].key as u32) & 0xFFFF) as u16;
        let root: usize = 0;
        let leaf: usize = 2;
        let next: usize = 1;
        while (next < n - 1) {
            if (leaf >= n || symbols[root].key < symbols[leaf].key) {
                symbols[next].key = symbols[root].key;
                symbols[root].key = next as u16;
                root += 1;
            } else {
                symbols[next].key = symbols[leaf].key;
                leaf += 1;
            }

            if (leaf >= n || (root < next && symbols[root].key < symbols[leaf].key)) {
                symbols[next].key = ((symbols[next].key as u32 + symbols[root].key as u32) & 0xFFFF) as u16;
                symbols[root].key = next as u16;
                root += 1;
            } else {
                symbols[next].key = ((symbols[next].key as u32 + symbols[leaf].key as u32) & 0xFFFF) as u16;
                leaf += 1;
            }
            next += 1;
        }

        symbols[n - 2].key = 0;
        if (n >= 3) {
            let rev_next: usize = n - 2;
            while (rev_next > 0) {
                rev_next -= 1;
                symbols[rev_next].key = symbols[symbols[rev_next].key as usize].key + 1;
            }
        }

        let avbl: i32 = 1;
        let used: i32 = 0;
        let dpth: u16 = 0;
        let r: i32 = (n - 2) as i32;
        let nx: i32 = (n - 1) as i32;
        while (avbl > 0) {
            while (r >= 0 && symbols[r as usize].key == dpth) {
                used += 1;
                r -= 1;
            }
            while (avbl > used) {
                symbols[nx as usize].key = dpth;
                nx -= 1;
                avbl -= 1;
            }
            avbl = 2 * used;
            dpth += 1;
            used = 0;
        }
    }

    /// Enforce the Kraft inequality when code lengths exceed `max_code_size`.
    pub static fn enforce_max_code_size(
        num_codes: []i32,
        code_list_len: usize,
        max_code_size: usize,
    ) {
        if (code_list_len <= 1) {
            return;
        }

        let overflow_sum: i32 = 0;
        let k: usize = max_code_size + 1;
        while (k < num_codes.len) {
            overflow_sum += num_codes[k];
            k += 1;
        }
        num_codes[max_code_size] += overflow_sum;

        let total: u32 = 0;
        let idx: usize = max_code_size;
        let shift: u5 = 0;
        while (idx >= 1) {
            total += (num_codes[idx] as u32) << shift;
            shift += 1;
            idx -= 1;
        }

        const limit: u32 = (1 as u32) << (max_code_size as u5);
        let step: u32 = limit;
        while (step < total) {
            num_codes[max_code_size] -= 1;
            let i: usize = max_code_size - 1;
            while (i >= 1) {
                if (num_codes[i] != 0) {
                    num_codes[i] -= 1;
                    num_codes[i + 1] += 2;
                    break;
                }
                i -= 1;
            }
            step += 1;
        }
    }

    /// Build canonical Huffman codes and code sizes for `table_num`.
    pub fn optimize_table(
        *_,
        table_num: usize,
        table_len: usize,
        code_size_limit: usize,
        static_table: bool,
    ) {
        let num_codes: [33]i32 = [0; 33];
        let next_code: [MAX_SUPPORTED_HUFF_CODESIZE + 1]u32 = [0; MAX_SUPPORTED_HUFF_CODESIZE + 1];

        if (static_table) {
            let i: usize = 0;
            while (i < table_len) {
                const cs = _.code_sizes[table_num][i] as usize;
                num_codes[cs] += 1;
                i += 1;
            }
        } else {
            let symbols0: [MAX_HUFF_SYMBOLS]SymFreq = [SymFreq{ key: 0, sym_index: 0 }; MAX_HUFF_SYMBOLS];
            let symbols1: [MAX_HUFF_SYMBOLS]SymFreq = [SymFreq{ key: 0, sym_index: 0 }; MAX_HUFF_SYMBOLS];

            let num_used_symbols: usize = 0;
            let i: usize = 0;
            while (i < table_len) {
                if (_.count[table_num][i] != 0) {
                    symbols0[num_used_symbols] = SymFreq{
                        key: _.count[table_num][i],
                        sym_index: i as u16,
                    };
                    num_used_symbols += 1;
                }
                i += 1;
            }

            const sorted_in_zero = HuffmanOxide.radix_sort_symbols(
                symbols0[0..num_used_symbols],
                symbols1[0..num_used_symbols],
            );
            const symbols = if (sorted_in_zero) {
                symbols0[0..num_used_symbols]
            } else {
                symbols1[0..num_used_symbols]
            };

            HuffmanOxide.calculate_minimum_redundancy(symbols);

            i = 0;
            while (i < num_used_symbols) {
                num_codes[symbols[i].key as usize] += 1;
                i += 1;
            }

            HuffmanOxide.enforce_max_code_size(num_codes[0..33], num_used_symbols, code_size_limit);

            i = 0;
            while (i < MAX_HUFF_SYMBOLS) {
                _.code_sizes[table_num][i] = 0;
                _.codes[table_num][i] = 0;
                i += 1;
            }

            let last: usize = num_used_symbols;
            let bit_len: usize = 1;
            while (bit_len <= code_size_limit) {
                const num_item = num_codes[bit_len] as usize;
                const first = last - num_item;
                let s: usize = first;
                while (s < last) {
                    _.code_sizes[table_num][symbols[s].sym_index as usize] = bit_len as u8;
                    s += 1;
                }
                last = first;
                bit_len += 1;
            }
        }

        let j: i32 = 0;
        next_code[1] = 0;
        let bit_len: usize = 2;
        while (bit_len <= code_size_limit) {
            j = (j + num_codes[bit_len - 1]) << 1;
            next_code[bit_len] = j as u32;
            bit_len += 1;
        }

        let sym: usize = 0;
        while (sym < table_len) {
            const code_size = _.code_sizes[table_num][sym];
            if (code_size != 0) {
                const code = next_code[code_size as usize];
                next_code[code_size as usize] += 1;
                const rev_code = reverse_bits_u16(code as u16) >> ((16 - code_size) as u4);
                _.codes[table_num][sym] = rev_code;
            }
            sym += 1;
        }
    }

    /// Initialize fixed/static DEFLATE Huffman tables and emit the 2-bit static block header.
    pub fn start_static_block(*_, output: *OutputBufferOxide) {
        let i: usize = 0;
        while (i < 144) {
            _.code_sizes[LITLEN_TABLE][i] = 8;
            i += 1;
        }
        while (i < 256) {
            _.code_sizes[LITLEN_TABLE][i] = 9;
            i += 1;
        }
        while (i < 280) {
            _.code_sizes[LITLEN_TABLE][i] = 7;
            i += 1;
        }
        while (i < 288) {
            _.code_sizes[LITLEN_TABLE][i] = 8;
            i += 1;
        }

        i = 0;
        while (i < 32) {
            _.code_sizes[DIST_TABLE][i] = 5;
            i += 1;
        }

        _.optimize_table(LITLEN_TABLE, 288, 15, true);
        _.optimize_table(DIST_TABLE, 32, 15, true);

        output.put_bits(0b01, 2);
    }

    /// Build optimal dynamic DEFLATE Huffman tables and emit the dynamic block header.
    pub fn start_dynamic_block(*_, output: *OutputBufferOxide): void!DeflateError {
        // There will always be one, and only one end-of-block code.
        _.count[0][256] = 1;

        _.optimize_table(0, MAX_HUFF_SYMBOLS_0, 15, false);
        _.optimize_table(1, MAX_HUFF_SYMBOLS_1, 15, false);

        let num_lit_codes: usize = 286;
        while (num_lit_codes > 257 && _.code_sizes[0][num_lit_codes - 1] == 0) {
            num_lit_codes -= 1;
        }

        let num_dist_codes: usize = 30;
        while (num_dist_codes > 1 && _.code_sizes[1][num_dist_codes - 1] == 0) {
            num_dist_codes -= 1;
        }

        let code_sizes_to_pack: [MAX_HUFF_SYMBOLS_0 + MAX_HUFF_SYMBOLS_1]u8 =
            [0; MAX_HUFF_SYMBOLS_0 + MAX_HUFF_SYMBOLS_1];
        let packed_code_sizes: [MAX_HUFF_SYMBOLS_0 + MAX_HUFF_SYMBOLS_1]u8 =
            [0; MAX_HUFF_SYMBOLS_0 + MAX_HUFF_SYMBOLS_1];

        const total_code_sizes_to_pack = num_lit_codes + num_dist_codes;

        let i: usize = 0;
        while (i < num_lit_codes) {
            code_sizes_to_pack[i] = _.code_sizes[0][i];
            i += 1;
        }
        i = 0;
        while (i < num_dist_codes) {
            code_sizes_to_pack[num_lit_codes + i] = _.code_sizes[1][i];
            i += 1;
        }

        let rle = Rle{
            z_count: 0,
            repeat_count: 0,
            prev_code_size: 0xFF,
        };

        i = 0;
        while (i < MAX_HUFF_SYMBOLS_2) {
            _.count[HUFF_CODES_TABLE][i] = 0;
            i += 1;
        }

        let packed_pos: usize = 0;
        i = 0;
        while (i < total_code_sizes_to_pack) {
            const code_size = code_sizes_to_pack[i];
            if (code_size == 0) {
                rle.flush_prev_code_size(packed_code_sizes[0..], &packed_pos, _)?;
                rle.z_count += 1;
                if (rle.z_count == 138) {
                    rle.flush_zero_code_size(packed_code_sizes[0..], &packed_pos, _)?;
                }
            } else {
                rle.flush_zero_code_size(packed_code_sizes[0..], &packed_pos, _)?;
                if (code_size != rle.prev_code_size) {
                    rle.flush_prev_code_size(packed_code_sizes[0..], &packed_pos, _)?;
                    _.count[HUFF_CODES_TABLE][code_size as usize] =
                        ((_.count[HUFF_CODES_TABLE][code_size as usize] as u32 + 1) & 0xFFFF) as u16;
                    let single: [1]u8 = [code_size];
                    write_packed(single[0..1], packed_code_sizes[0..], &packed_pos)?;
                } else {
                    rle.repeat_count += 1;
                    if (rle.repeat_count == 6) {
                        rle.flush_prev_code_size(packed_code_sizes[0..], &packed_pos, _)?;
                    }
                }
            }
            rle.prev_code_size = code_size;
            i += 1;
        }

        if (rle.repeat_count != 0) {
            rle.flush_prev_code_size(packed_code_sizes[0..], &packed_pos, _)?;
        } else {
            rle.flush_zero_code_size(packed_code_sizes[0..], &packed_pos, _)?;
        }

        _.optimize_table(2, MAX_HUFF_SYMBOLS_2, 7, false);

        output.put_bits_no_flush(2, 2);
        output.put_bits_no_flush((num_lit_codes - 257) as u32, 5);
        output.put_bits_no_flush((num_dist_codes - 1) as u32, 5);

        let num_bit_lengths: usize = 19;
        while (num_bit_lengths > 4
            && _.code_sizes[HUFF_CODES_TABLE][HUFFMAN_LENGTH_ORDER[num_bit_lengths - 1] as usize] == 0)
        {
            num_bit_lengths -= 1;
        }

        output.put_bits((num_bit_lengths - 4) as u32, 4);
        i = 0;
        while (i < num_bit_lengths) {
            const swizzle = HUFFMAN_LENGTH_ORDER[i] as usize;
            output.put_bits(_.code_sizes[HUFF_CODES_TABLE][swizzle] as u32, 3);
            i += 1;
        }

        let extra_bits: [3]u32 = [2, 3, 7];
        let packed_code_size_index: usize = 0;
        while (packed_code_size_index < packed_pos) {
            const code = packed_code_sizes[packed_code_size_index] as usize;
            packed_code_size_index += 1;
            output.put_bits(
                _.codes[HUFF_CODES_TABLE][code] as u32,
                _.code_sizes[HUFF_CODES_TABLE][code] as u32,
            );
            if (code >= 16) {
                output.put_bits(
                    packed_code_sizes[packed_code_size_index] as u32,
                    extra_bits[code - 16],
                );
                packed_code_size_index += 1;
            }
        }
    }
}
