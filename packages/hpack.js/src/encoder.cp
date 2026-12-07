// RFC 7541 HPACK Bit, Integer, and String Encoder (ported from hpack.js/lib/hpack/encoder.js)
const std = @import("std");
import { HpackError } from "./utils.cp";
import { HUFFMAN_ENCODE, encodedHuffmanLen } from "./huffman.cp";

pub struct Encoder {
    pub allocator: std.mem.Allocator,
    pub buffer: std.ArrayList(u8) = .empty,
    pub word: u32 = 0,
    pub bit_offset: usize = 0,

    pub static fn init(allocator: std.mem.Allocator): Encoder {
        return Encoder{
            allocator: allocator,
            buffer: .empty,
            word: 0,
            bit_offset: 0,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    /// Returns a slice of all bytes encoded so far.
    pub fn slice(): []const u8 {
        return _.buffer.items;
    }

    /// Transfers ownership of encoded bytes to caller.
    pub fn render(*_): HpackError![]u8 {
        return _.buffer.toOwnedSlice(_.allocator) catch return HpackError.OutOfMemory;
    }

    /// Encode a single bit (0 or 1).
    pub fn encodeBit(*_, bit: u8): HpackError!void {
        _.word = (_.word << 1) | ((bit & 1) as u32);
        _.bit_offset += 1;
        if (_.bit_offset == 8) {
            _.buffer.append(_.allocator, (_.word & 0xff) as u8) catch return HpackError.OutOfMemory;
            _.word = 0;
            _.bit_offset = 0;
        }
    }

    /// Encode `len` low-order bits from `bits` (MSB first).
    pub fn encodeBits(*_, bits: u32, len: usize): HpackError!void {
        let left = bits;
        let left_len = len;

        while (left_len > 0) {
            const avail = if (left_len < (8 - _.bit_offset)) left_len else (8 - _.bit_offset);
            const rshift: u5 = (left_len - avail) as u5;
            const to_write = left >> rshift;

            if (avail == 8) {
                _.buffer.append(_.allocator, (to_write & 0xff) as u8) catch return HpackError.OutOfMemory;
            } else {
                const lshift: u5 = avail as u5;
                _.word = (_.word << lshift) | to_write;
                _.bit_offset += avail;
                if (_.bit_offset == 8) {
                    _.buffer.append(_.allocator, (_.word & 0xff) as u8) catch return HpackError.OutOfMemory;
                    _.word = 0;
                    _.bit_offset = 0;
                }
            }

            left_len -= avail;
            if (left_len == 0) {
                left = 0;
            } else if (left_len < 32) {
                const mshift: u5 = left_len as u5;
                left &= (@as(u32, 1) << mshift) - 1;
            }
        }
    }

    /// Advance bit offset by `num` zero bits (mirrors hpack.js skipBits).
    pub fn skipBits(*_, num: usize): HpackError!void {
        let rem = num;
        while (rem > 0) {
            try _.encodeBit(0);
            rem -= 1;
        }
    }

    /// Encode an RFC 7541 §5.1 N-bit prefix integer (where N = 8 - bit_offset).
    pub fn encodeInt(*_, num: usize): HpackError!void {
        const prefix = 8 - _.bit_offset;
        _.bit_offset = 0;

        const pshift: u5 = prefix as u5;
        const max: usize = (@as(usize, 1) << pshift) - 1;
        const prefix_bits: u32 = if (prefix == 8) 0 else (_.word << pshift);
        _.word = 0;

        if (num < max) {
            const octet: u8 = ((prefix_bits | (num as u32)) & 0xff) as u8;
            _.buffer.append(_.allocator, octet) catch return HpackError.OutOfMemory;
            return;
        }

        const first_octet: u8 = ((prefix_bits | (max as u32)) & 0xff) as u8;
        _.buffer.append(_.allocator, first_octet) catch return HpackError.OutOfMemory;

        let left = num - max;
        while (true) {
            let octet: u8 = (left & 0x7f) as u8;
            left >>= 7;
            if (left != 0) octet |= 0x80;
            _.buffer.append(_.allocator, octet) catch return HpackError.OutOfMemory;
            if (left == 0) break;
        }
    }

    /// Encode an RFC 7541 §5.2 string literal (raw or Huffman-compressed).
    pub fn encodeStr(*_, value: []const u8, is_huffman: bool): HpackError!void {
        try _.encodeBit(if (is_huffman) 1 else 0);

        if (!is_huffman) {
            try _.encodeInt(value.len);
            _.buffer.appendSlice(_.allocator, value) catch return HpackError.OutOfMemory;
            return;
        }

        let total_bits: usize = 0;
        for (i of 0..value.len) {
            total_bits += HUFFMAN_ENCODE[value[i]].bit_len as usize;
        }
        const pad = if (total_bits % 8 == 0) 0 else (8 - (total_bits % 8));
        const byte_len = (total_bits + pad) / 8;

        try _.encodeInt(byte_len);
        for (i of 0..value.len) {
            const code = HUFFMAN_ENCODE[value[i]];
            try _.encodeBits(code.code, code.bit_len as usize);
        }
        if (pad > 0) {
            const pad_shift: u3 = (8 - pad) as u3;
            const pad_bits: u32 = (@as(u32, 0xff) >> pad_shift);
            try _.encodeBits(pad_bits, pad);
        }
    }
}
