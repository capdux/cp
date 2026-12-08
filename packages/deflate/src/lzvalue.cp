// Compact LZ77 token representation (LZValue) and frequency-tracking block buffer (DynamicWriter).
// Ported 1:1 from crates.io/deflate@1.0.0 src/lzvalue.rs and src/output_writer.rs.

import {
    NUM_LITERALS_AND_LENGTHS,
    NUM_DISTANCE_CODES,
    MIN_MATCH,
    MAX_MATCH,
    getLengthCode,
    getDistanceCode,
} from "./huffman_table.cp";

const std = @import("std");

/// Compact 8-bit stored match length (`actual_length = stored + 3`, covering `3..=258`).
pub struct StoredLength {
    pub raw: u8,

    pub static fn fromActualLength(length: u16): StoredLength {
        const clamped = @min(@max(length, MIN_MATCH), MAX_MATCH);
        return StoredLength { raw: @intCast(clamped - MIN_MATCH) };
    }

    pub static fn fromRaw(raw: u8): StoredLength {
        return StoredLength { raw: raw };
    }

    pub fn actualLength(): u16 {
        return @as(u16, _.raw) + MIN_MATCH;
    }

    pub fn rawValue(): u8 {
        return _.raw;
    }
}

/// Discriminant for an `LZValue`.
pub enum LZType {
    Literal,
    StoredLengthDistance,
}

/// Compact 3-byte-equivalent LZ77 output token (`deflate::lzvalue::LZValue`).
/// When `distance == 0`, `lit_or_len` is a literal byte `0..=255`.
/// When `distance > 0`, `lit_or_len` is `StoredLength.raw` (`actual_len - 3`) and `distance` is `1..=32768`.
pub struct LZValue {
    pub lit_or_len: u8,
    pub distance: u16,

    pub static fn literal(value: u8): LZValue {
        return LZValue { lit_or_len: value, distance: 0 };
    }

    pub static fn lengthDistance(length: u16, distance: u16): LZValue {
        return LZValue {
            lit_or_len: StoredLength.fromActualLength(length).raw,
            distance: distance,
        };
    }

    pub fn kind(): LZType {
        if (_.distance == 0) return LZType.Literal;
        return LZType.StoredLengthDistance;
    }

    pub fn isLiteral(): bool {
        return _.distance == 0;
    }

    pub fn literalByte(): u8 {
        return _.lit_or_len;
    }

    pub fn actualLength(): u16 {
        return @as(u16, _.lit_or_len) + MIN_MATCH;
    }

    pub fn matchDistance(): u16 {
        return _.distance;
    }

    pub fn eql(other: LZValue): bool {
        return _.lit_or_len == other.lit_or_len and _.distance == other.distance;
    }
}

pub fn lit(l: u8): LZValue {
    return LZValue.literal(l);
}

pub fn ld(l: u16, d: u16): LZValue {
    return LZValue.lengthDistance(l, d);
}

/// Frequency counter type for Huffman tree construction.
pub type FrequencyType = u16;

/// Maximum number of LZ77 tokens buffered per DEFLATE block (`31 * 1024`).
pub const MAX_BUFFER_LENGTH: usize = 1024 * 31;

/// Status returned after pushing a literal or length/distance pair into `DynamicWriter`.
pub enum BufferStatus {
    NotFull,
    Full,
}

/// Accumulates LZ77 tokens for a single DEFLATE block while maintaining literal/length and distance histograms.
/// Ported from `deflate::output_writer::DynamicWriter`.
pub struct DynamicWriter {
    pub allocator: std.mem.Allocator,
    pub buffer: std.ArrayListUnmanaged(LZValue),
    pub literal_frequencies: [NUM_LITERALS_AND_LENGTHS]u16,
    pub distance_frequencies: [NUM_DISTANCE_CODES]u16,

    pub static fn init(allocator: std.mem.Allocator): DynamicWriter {
        let w = DynamicWriter {
            allocator: allocator,
            buffer: std.ArrayListUnmanaged(LZValue).empty,
            literal_frequencies: unsafe { std.mem.zeroes([NUM_LITERALS_AND_LENGTHS]u16) },
            distance_frequencies: unsafe { std.mem.zeroes([NUM_DISTANCE_CODES]u16) },
        };
        return w;
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.buffer.clearRetainingCapacity();
        _.clearFrequencies();
    }

    pub fn clearData(*_) {
        _.buffer.clearRetainingCapacity();
    }

    pub fn clearFrequencies(*_) {
        let i: usize = 0;
        while (i < NUM_LITERALS_AND_LENGTHS) {
            _.literal_frequencies[i] = 0;
            i += 1;
        }
        let j: usize = 0;
        while (j < NUM_DISTANCE_CODES) {
            _.distance_frequencies[j] = 0;
            j += 1;
        }
    }

    pub fn len(): usize {
        return _.buffer.items.len;
    }

    pub fn isEmpty(): bool {
        return _.buffer.items.len == 0;
    }

    pub fn getBuffer(): []const LZValue {
        return _.buffer.items;
    }

    fn checkBufferStatus(): BufferStatus {
        if (_.buffer.items.len >= MAX_BUFFER_LENGTH) return BufferStatus.Full;
        return BufferStatus.NotFull;
    }

    pub fn writeLiteral(*_, value: u8): !BufferStatus {
        try _.buffer.append(_.allocator, LZValue.literal(value));
        _.literal_frequencies[@as(usize, value)] +|= 1;
        return _.checkBufferStatus();
    }

    pub fn writeLengthDistance(*_, length: u16, distance: u16): !BufferStatus {
        try _.buffer.append(_.allocator, LZValue.lengthDistance(length, distance));
        const lcode = getLengthCode(length);
        const dcode = getDistanceCode(distance);
        _.literal_frequencies[lcode] +|= 1;
        _.distance_frequencies[@as(usize, dcode)] +|= 1;
        return _.checkBufferStatus();
    }

    pub fn writeLengthRle(*_, length: u16): !BufferStatus {
        return try _.writeLengthDistance(length, 1);
    }
}
