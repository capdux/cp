// lzma-rust2/src/range_coder.cp
// LZMA binary arithmetic RangeDecoder & RangeEncoder with precomputed bit-price tables
// matching crates.io/lzma-rust2@0.26.0 (src/range_dec.rs & src/enc/range_enc.rs).

const std = @import("std");
import { LzmaErrorSet } from "./error.cp";
import { BIT_MODEL_TOTAL_BITS, BIT_MODEL_TOTAL, MOVE_BITS } from "./state.cp";

pub const SHIFT_BITS: u32 = 8;
pub const TOP_MASK: u32 = 0xFF000000;
pub const BIT_PRICE_SHIFT_BITS: u32 = 4;
pub const MOVE_REDUCING_BITS: u32 = 4;

fn buildPriceTable(): [128]u32 {
    @setEvalBranchQuota(200000);
    let tbl: [128]u32 = [0; 128];
    let i: usize = 0;
    while (i < 128) {
        let w: u32 = (@as(u32, @intCast(i)) << MOVE_REDUCING_BITS) + (1 << (MOVE_REDUCING_BITS - 1));
        let bit_count: u32 = 0;
        let j: usize = 0;
        while (j < BIT_PRICE_SHIFT_BITS) {
            w = w * w;
            bit_count <<= 1;
            while ((w & 0xFFFF0000) != 0) {
                w >>= 1;
                bit_count += 1;
            }
            j += 1;
        }
        tbl[i] = ((BIT_MODEL_TOTAL_BITS << BIT_PRICE_SHIFT_BITS) - 15) - bit_count;
        i += 1;
    }
    return tbl;
}

pub const PRICES: [128]u32 = buildPriceTable();

/// Returns the estimated bit cost of encoding `bit` (0 or 1) at probability `prob`.
pub fn getBitPrice(prob: u16, bit: u32): u32 {
    const p: u32 = prob as u32;
    const mask: u32 = if (bit == 0) 0 else (BIT_MODEL_TOTAL as u32) - 1;
    const idx: usize = ((p ^ mask) >> MOVE_REDUCING_BITS) as usize;
    return PRICES[idx];
}

/// Returns the estimated bit cost of encoding `symbol` in a forward bit tree.
pub fn getBitTreePrice(probs: []const u16, symbol: u32): u32 {
    let price: u32 = 0;
    let sym = symbol | (probs.len as u32);
    while (sym > 1) {
        const bit = sym & 1;
        sym >>= 1;
        price += getBitPrice(probs[sym as usize], bit);
    }
    return price;
}

/// Returns the estimated bit cost of encoding `symbol` in a reverse bit tree.
pub fn getReverseBitTreePrice(probs: []const u16, symbol: u32): u32 {
    let price: u32 = 0;
    let index: u32 = 1;
    let sym = symbol | (probs.len as u32);
    while (sym > 1) {
        const bit = sym & 1;
        sym >>= 1;
        price += getBitPrice(probs[index as usize], bit);
        index = (index << 1) | bit;
    }
    return price;
}

/// Returns the estimated bit cost of encoding `count` direct equiprobable bits.
pub fn getDirectBitsPrice(count: u32): u32 {
    return count << BIT_PRICE_SHIFT_BITS;
}

/// Slice-backed LZMA arithmetic range decoder (`RangeDecoderBuffer`).
pub struct RangeDecoder {
    pub buf: []const u8,
    pub pos: usize,
    pub end: usize,
    pub range: u32,
    pub code: u32,

    /// Initializes a range decoder from `input` (reads 5-byte header: leading 0x00 + 4-byte BE code).
    pub static fn init(input: []const u8): !RangeDecoder {
        if (input.len < 5) return LzmaErrorSet.UnexpectedEof;
        if (input[0] != 0x00) return LzmaErrorSet.CorruptInput;
        const code: u32 =
            ((input[1] as u32) << 24) |
            ((input[2] as u32) << 16) |
            ((input[3] as u32) << 8) |
            (input[4] as u32);
        return RangeDecoder {
            buf: input,
            pos: 5,
            end: input.len,
            range: 0xFFFFFFFF,
            code: code,
        };
    }

    /// Initializes a range decoder for MicroLZMA (negated leading byte check optional).
    pub static fn initRaw(input: []const u8, first_byte: u8): !RangeDecoder {
        if (input.len < 4) return LzmaErrorSet.UnexpectedEof;
        if (first_byte != 0x00) return LzmaErrorSet.CorruptInput;
        const code: u32 =
            ((input[0] as u32) << 24) |
            ((input[1] as u32) << 16) |
            ((input[2] as u32) << 8) |
            (input[3] as u32);
        return RangeDecoder {
            buf: input,
            pos: 4,
            end: input.len,
            range: 0xFFFFFFFF,
            code: code,
        };
    }

    pub fn isFinishedOk(): bool {
        return _.code == 0;
    }

    pub fn isInBufferOk(): bool {
        return _.pos <= _.end;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.end) return 0;
        return _.end - _.pos;
    }

    /// Normalizes the range decoder by shifting in the next input byte when `range < 0x01000000`.
    pub fn normalize(*_): !void {
        if ((_.range & TOP_MASK) == 0) {
            if (_.pos >= _.end) return LzmaErrorSet.UnexpectedEof;
            _.code = (_.code << SHIFT_BITS) | (_.buf[_.pos] as u32);
            _.pos += 1;
            _.range <<= SHIFT_BITS;
        }
    }

    /// Decodes a single adaptive bit using probability `prob` and updates `prob`.
    pub fn decodeBit(*_, prob: *u16): !u32 {
        try _.normalize();
        const p: u32 = prob.* as u32;
        const bound: u32 = (_.range >> BIT_MODEL_TOTAL_BITS) * p;
        if (_.code < bound) {
            _.range = bound;
            prob.* = @intCast(p + (((BIT_MODEL_TOTAL as u32) - p) >> MOVE_BITS));
            return 0;
        } else {
            _.range -= bound;
            _.code -= bound;
            prob.* = @intCast(p - (p >> MOVE_BITS));
            return 1;
        }
    }

    /// Decodes a symbol from a forward binary probability tree of size `probs.len` (power of 2).
    pub fn decodeBitTree(*_, probs: []u16): !u32 {
        let symbol: u32 = 1;
        while (symbol < (probs.len as u32)) {
            const bit = try _.decodeBit(&probs[symbol as usize]);
            symbol = (symbol << 1) | bit;
        }
        return symbol - (probs.len as u32);
    }

    /// Decodes a symbol from a reverse binary probability tree (LSB-first).
    pub fn decodeReverseBitTree(*_, probs: []u16): !u32 {
        let symbol: u32 = 1;
        let i: u5 = 0;
        let result: u32 = 0;
        while (symbol < (probs.len as u32)) {
            const bit = try _.decodeBit(&probs[symbol as usize]);
            symbol = (symbol << 1) | bit;
            result |= bit << i;
            i += 1;
        }
        return result;
    }

    /// Decodes `count` equiprobable direct bits (MSB-first).
    pub fn decodeDirectBits(*_, count: u32): !u32 {
        let result: u32 = 0;
        let rem = count;
        while (rem > 0) {
            try _.normalize();
            _.range >>= 1;
            const t: u32 = (_.code -% _.range) >> 31;
            _.code -%= _.range & (t -% 1);
            result = (result << 1) | (1 - t);
            rem -= 1;
        }
        return result;
    }
}

/// Growable-buffer LZMA arithmetic range encoder (`RangeEncoderBuffer`).
pub struct RangeEncoder {
    pub allocator: std.mem.Allocator,
    pub out: std.ArrayList(u8),
    pub low: u64,
    pub range: u32,
    pub cache_size: u64,
    pub cache: u8,

    pub static fn init(allocator: std.mem.Allocator): RangeEncoder {
        return RangeEncoder {
            allocator: allocator,
            out: .empty,
            low: 0,
            range: 0xFFFFFFFF,
            cache_size: 1,
            cache: 0,
        };
    }

    pub fn deinit(*_) {
        _.out.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.out.clearRetainingCapacity();
        _.low = 0;
        _.range = 0xFFFFFFFF;
        _.cache_size = 1;
        _.cache = 0;
    }

    pub fn pendingSize(): usize {
        return _.out.items.len + (@as(usize, @intCast(_.cache_size))) + 4;
    }

    pub fn shiftLow(*_): !void {
        const low_hi: u32 = @truncate(_.low >> 32);
        if (low_hi != 0 or _.low < 0xFF000000) {
            let temp: u8 = _.cache;
            while (true) {
                try _.out.append(_.allocator, temp +% @as(u8, @truncate(low_hi)));
                temp = 0xFF;
                _.cache_size -= 1;
                if (_.cache_size == 0) break;
            }
            _.cache = @truncate(_.low >> 24);
        }
        _.cache_size += 1;
        _.low = (_.low & 0x00FFFFFF) << 8;
    }

    /// Encodes a single adaptive bit (0 or 1) using `prob` and updates `prob`.
    pub fn encodeBit(*_, prob: *u16, bit: u32): !void {
        const p: u32 = prob.* as u32;
        const bound: u32 = (_.range >> BIT_MODEL_TOTAL_BITS) * p;
        if (bit == 0) {
            _.range = bound;
            prob.* = @intCast(p + (((BIT_MODEL_TOTAL as u32) - p) >> MOVE_BITS));
        } else {
            _.low += bound as u64;
            _.range -= bound;
            prob.* = @intCast(p - (p >> MOVE_BITS));
        }
        if ((_.range & TOP_MASK) == 0) {
            _.range <<= SHIFT_BITS;
            try _.shiftLow();
        }
    }

    /// Encodes `symbol` into a forward binary probability tree.
    pub fn encodeBitTree(*_, probs: []u16, symbol: u32): !void {
        let index: u32 = 1;
        let mask: u32 = (probs.len as u32) >> 1;
        while (mask != 0) {
            const bit: u32 = if ((symbol & mask) != 0) 1 else 0;
            try _.encodeBit(&probs[index as usize], bit);
            index = (index << 1) | bit;
            mask >>= 1;
        }
    }

    /// Encodes `symbol` into a reverse binary probability tree (LSB-first).
    pub fn encodeReverseBitTree(*_, probs: []u16, symbol: u32): !void {
        let index: u32 = 1;
        let sym = symbol | (probs.len as u32);
        while (sym > 1) {
            const bit = sym & 1;
            sym >>= 1;
            try _.encodeBit(&probs[index as usize], bit);
            index = (index << 1) | bit;
        }
    }

    /// Encodes `count` equiprobable direct bits (MSB-first).
    pub fn encodeDirectBits(*_, value: u32, count: u32): !void {
        let rem = count;
        while (rem > 0) {
            rem -= 1;
            _.range >>= 1;
            const shift: u5 = @intCast(rem);
            if (((value >> shift) & 1) != 0) {
                _.low += _.range as u64;
            }
            if ((_.range & TOP_MASK) == 0) {
                _.range <<= SHIFT_BITS;
                try _.shiftLow();
            }
        }
    }

    /// Flushes the final 5 bytes of the range encoder state.
    pub fn finish(*_): !void {
        let i: usize = 0;
        while (i < 5) {
            try _.shiftLow();
            i += 1;
        }
    }

    pub fn bytes(): []const u8 {
        return _.out.items;
    }
}

export {
    SHIFT_BITS,
    TOP_MASK,
    BIT_PRICE_SHIFT_BITS,
    MOVE_REDUCING_BITS,
    PRICES,
    getBitPrice,
    getBitTreePrice,
    getReverseBitTreePrice,
    getDirectBitsPrice,
    RangeDecoder,
    RangeEncoder,
};
