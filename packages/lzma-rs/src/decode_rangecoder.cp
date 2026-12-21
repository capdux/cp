//! LZMA range decoder, adaptive probability bit trees, and length decoder.

const std = @import("std");
import { Error } from "./error.cp";
import { ByteCursor } from "./util.cp";

/// Adaptive binary arithmetic range decoder for LZMA streams.
pub struct RangeDecoder {
    pub stream: *ByteCursor,
    pub range: u32,
    pub code: u32,

    /// Initializes a `RangeDecoder` by consuming the leading 5 bytes (1 ignored byte + 4-byte BE code).
    pub static fn new(stream: *ByteCursor) -> anyerror!RangeDecoder {
        let range_dec = RangeDecoder {
            stream: stream,
            range: 0xFFFF_FFFF,
            code: 0,
        };
        * = try range_dec.stream.readU8();
        range_dec.code = try range_dec.stream.readU32Be();
        return range_dec;
    }

    /// Constructs a `RangeDecoder` from saved `(range, code)` state (used by streaming mode).
    pub static fn fromParts(stream: *ByteCursor, range: u32, code: u32) -> RangeDecoder {
        return RangeDecoder {
            stream: stream,
            range: range,
            code: code,
        };
    }

    /// Updates saved `(range, code)` state.
    pub fn set(*_, range: u32, code: u32) {
        _.range = range;
        _.code = code;
    }

    /// Reads raw bytes from the underlying stream into `dst`.
    pub fn readInto(*_, dst: []u8) -> usize {
        return _.stream.read(dst);
    }

    /// Returns `true` if `code == 0` and the underlying input cursor is at EOF.
    pub fn isFinishedOk() -> bool {
        return _.code == 0 and _.stream.isEof();
    }

    /// Returns `true` if the underlying input cursor has no more unread bytes.
    pub fn isEof() -> bool {
        return _.stream.isEof();
    }

    fn normalize(*_) -> anyerror!void {
        if (_.range < 0x0100_0000) {
            _.range <<= 8;
            const next_byte = try _.stream.readU8();
            _.code = (_.code << 8) ^ @as(u32, next_byte);
        }
    }

    fn getBit(*_) -> anyerror!bool {
        _.range >>= 1;
        const bit = _.code >= _.range;
        if (bit) {
            _.code -= _.range;
        }
        try _.normalize();
        return bit;
    }

    /// Reads `count` equiprobable direct bits (MSB-first).
    pub fn get(*_, count: usize) -> anyerror!u32 {
        let result: u32 = 0;
        let i: usize = 0;
        while (i < count) {
            const bit = try _.getBit();
            const bit_u32: u32 = if (bit) 1 else 0;
            result = (result << 1) ^ bit_u32;
            i += 1;
        }
        return result;
    }

    /// Decodes a single context-modeled bit using adaptive probability `prob`.
    /// When `update` is `false`, performs a dry-run peek without mutating `prob`.
    pub fn decodeBit(*_, prob: *u16, update: bool) -> anyerror!bool {
        const bound: u32 = (_.range >> 11) * @as(u32, prob.*);
        if (_.code < bound) {
            if (update) {
                prob.* += (0x800 - prob.*) >> 5;
            }
            _.range = bound;
            try _.normalize();
            return false;
        } else {
            if (update) {
                prob.* -= prob.* >> 5;
            }
            _.code -= bound;
            _.range -= bound;
            try _.normalize();
            return true;
        }
    }

    /// Decodes a MSB-first bit tree of depth `num_bits`.
    pub fn parseBitTree(*_, num_bits: usize, probs: []u16, update: bool) -> anyerror!u32 {
        let tmp: u32 = 1;
        let i: usize = 0;
        while (i < num_bits) {
            const bit = try _.decodeBit(&probs[@as(usize, tmp)], update);
            const bit_u32: u32 = if (bit) 1 else 0;
            tmp = (tmp << 1) ^ bit_u32;
            i += 1;
        }
        const shift: u5 = @intCast(num_bits);
        return tmp - (@as(u32, 1) << shift);
    }

    /// Decodes a LSB-first (reverse) bit tree of depth `num_bits` starting at `offset`.
    pub fn parseReverseBitTree(
        *_,
        num_bits: usize,
        probs: []u16,
        offset: usize,
        update: bool,
    ) -> anyerror!u32 {
        let result: u32 = 0;
        let tmp: usize = 1;
        let i: usize = 0;
        while (i < num_bits) {
            const bit = try _.decodeBit(&probs[offset + tmp], update);
            const bit_usize: usize = if (bit) 1 else 0;
            const bit_u32: u32 = if (bit) 1 else 0;
            tmp = (tmp << 1) ^ bit_usize;
            const shift: u5 = @intCast(i);
            result ^= bit_u32 << shift;
            i += 1;
        }
        return result;
    }
}

/// Fixed-depth binary probability tree backed by a heap-allocated `[]u16` of size `1 << num_bits`.
pub struct BitTree {
    allocator: std.mem.Allocator,
    num_bits: usize,
    probs: []u16,

    pub static fn new(allocator: std.mem.Allocator, num_bits: usize) -> anyerror!BitTree {
        const shift: u6 = @intCast(num_bits);
        const size: usize = @as(usize, 1) << shift;
        const probs = unsafe { allocator.alloc(u16, size) } catch return error.OutOfMemory;
        @memset(probs, 0x400);
        return BitTree {
            allocator: allocator,
            num_bits: num_bits,
            probs: probs,
        };
    }

    pub fn parse(*_, rangecoder: *RangeDecoder, update: bool) -> anyerror!u32 {
        return rangecoder.parseBitTree(_.num_bits, _.probs, update);
    }

    pub fn parseReverse(*_, rangecoder: *RangeDecoder, update: bool) -> anyerror!u32 {
        return rangecoder.parseReverseBitTree(_.num_bits, _.probs, 0, update);
    }

    pub fn reset(*_) {
        @memset(_.probs, 0x400);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.probs); }
        _.probs = &.{};
    }
}

/// LZMA match-length decoder combining 16 low/mid 3-bit trees and one 8-bit high tree.
pub struct LenDecoder {
    choice: u16,
    choice2: u16,
    low_coder: [16]BitTree,
    mid_coder: [16]BitTree,
    high_coder: BitTree,

    pub static fn new(allocator: std.mem.Allocator) -> anyerror!LenDecoder {
        let low: [16]BitTree = undefined;
        let low_init: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < low_init) {
                low[k].deinit();
                k += 1;
            }
        }
        while (low_init < 16) {
            low[low_init] = try BitTree.new(allocator, 3);
            low_init += 1;
        }

        let mid: [16]BitTree = undefined;
        let mid_init: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < mid_init) {
                mid[k].deinit();
                k += 1;
            }
        }
        while (mid_init < 16) {
            mid[mid_init] = try BitTree.new(allocator, 3);
            mid_init += 1;
        }

        const high = try BitTree.new(allocator, 8);
        return LenDecoder {
            choice: 0x400,
            choice2: 0x400,
            low_coder: low,
            mid_coder: mid,
            high_coder: high,
        };
    }

    pub fn decode(*_, rangecoder: *RangeDecoder, pos_state: usize, update: bool) -> anyerror!usize {
        if (!(try rangecoder.decodeBit(&_.choice, update))) {
            const v = try _.low_coder[pos_state].parse(rangecoder, update);
            return @as(usize, v);
        } else if (!(try rangecoder.decodeBit(&_.choice2, update))) {
            const v = try _.mid_coder[pos_state].parse(rangecoder, update);
            return @as(usize, v) + 8;
        } else {
            const v = try _.high_coder.parse(rangecoder, update);
            return @as(usize, v) + 16;
        }
    }

    pub fn reset(*_) {
        _.choice = 0x400;
        _.choice2 = 0x400;
        for (i of 0..16) {
            _.low_coder[i].reset();
            _.mid_coder[i].reset();
        }
        _.high_coder.reset();
    }

    pub fn deinit(*_) {
        for (i of 0..16) {
            _.low_coder[i].deinit();
            _.mid_coder[i].deinit();
        }
        _.high_coder.deinit();
    }
}
