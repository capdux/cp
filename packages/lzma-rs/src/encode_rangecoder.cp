//! LZMA binary arithmetic range encoder.

const std = @import("std");
import { Error } from "./error.cp";
import { ByteSink } from "./util.cp";

/// Adaptive binary arithmetic range encoder for LZMA compression.
pub struct RangeEncoder {
    stream: *ByteSink,
    range: u32,
    low: u64,
    cache: u8,
    cachesz: u32,

    pub static fn new(stream: *ByteSink) -> RangeEncoder {
        return RangeEncoder {
            stream: stream,
            range: 0xFFFF_FFFF,
            low: 0,
            cache: 0,
            cachesz: 1,
        };
    }

    fn writeLow(*_) -> anyerror!void {
        if (_.low < 0xFF00_0000 or _.low > 0xFFFF_FFFF) {
            let tmp = _.cache;
            while (true) {
                const carry: u8 = @truncate(_.low >> 32);
                const byte = tmp +% carry;
                try _.stream.writeU8(byte);
                tmp = 0xFF;
                _.cachesz -= 1;
                if (_.cachesz == 0) {
                    break;
                }
            }
            _.cache = @truncate(_.low >> 24);
        }

        _.cachesz += 1;
        _.low = (_.low << 8) & 0xFFFF_FFFF;
    }

    /// Flushes the final 5 bytes of range coder state to the output sink.
    pub fn finish(*_) -> anyerror!void {
        let i: usize = 0;
        while (i < 5) {
            try _.writeLow();
            i += 1;
        }
    }

    fn normalize(*_) -> anyerror!void {
        while (_.range < 0x0100_0000) {
            _.range <<= 8;
            try _.writeLow();
        }
    }

    /// Encodes a single bit using adaptive probability `prob`.
    pub fn encodeBit(*_, prob: *u16, bit: bool) -> anyerror!void {
        const bound: u32 = (_.range >> 11) * @as(u32, prob.*);
        if (bit) {
            prob.* -= prob.* >> 5;
            _.low += @as(u64, bound);
            _.range -= bound;
        } else {
            prob.* += (0x800 - prob.*) >> 5;
            _.range = bound;
        }
        try _.normalize();
    }

    /// Encodes a MSB-first bit tree value of width `num_bits`.
    pub fn encodeBitTree(*_, num_bits: usize, probs: []u16, value: u32) -> anyerror!void {
        let tmp: usize = 1;
        let i: usize = 0;
        while (i < num_bits) {
            const shift: u5 = @intCast(num_bits - i - 1);
            const bit = ((value >> shift) & 1) != 0;
            try _.encodeBit(&probs[tmp], bit);
            const bit_usize: usize = if (bit) 1 else 0;
            tmp = (tmp << 1) ^ bit_usize;
            i += 1;
        }
    }

    /// Encodes a LSB-first (reverse) bit tree value of width `num_bits`.
    pub fn encodeReverseBitTree(
        *_,
        num_bits: usize,
        probs: []u16,
        offset: usize,
        value_in: u32,
    ) -> anyerror!void {
        let value = value_in;
        let tmp: usize = 1;
        let i: usize = 0;
        while (i < num_bits) {
            const bit = (value & 1) != 0;
            value >>= 1;
            try _.encodeBit(&probs[offset + tmp], bit);
            const bit_usize: usize = if (bit) 1 else 0;
            tmp = (tmp << 1) ^ bit_usize;
            i += 1;
        }
    }
}
