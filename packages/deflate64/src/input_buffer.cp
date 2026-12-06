// deflate64/src/input_buffer.cp — LSB-first bit buffer and streaming input reader.
// Ported 1:1 from crates.io/deflate64@0.1.12 `src/input_buffer.rs`.

import {
    InternalStatus,
    U16Status,
} from "./types.cp";

/// Persistent bit accumulator stored across streaming `inflate()` calls.
pub struct BitsBuffer {
    /// Buffered unread bits stored in the lowest `bits_in_buffer` positions (LSB-first).
    pub bit_buffer: u32,
    /// Number of valid unread bits currently in `bit_buffer` (`0..=32`).
    pub bits_in_buffer: i32,

    /// Initializes an empty `BitsBuffer`.
    pub static fn new(): BitsBuffer {
        return BitsBuffer {
            bit_buffer: 0,
            bits_in_buffer: 0,
        };
    }

    /// Restores a `BitsBuffer` from raw bits and bit count (`0..=32`).
    pub static fn fromBits(bits: u32, num_bits: i32): BitsBuffer {
        let mask: u32 = 0;
        if (num_bits <= 0) {
            mask = 0xFFFFFFFF;
        } else if (num_bits < 32) {
            mask = @as(u32, 0xFFFFFFFF) >> @as(u5, @intCast(num_bits));
        }
        return BitsBuffer {
            bit_buffer: bits & mask,
            bits_in_buffer: num_bits,
        };
    }
}

/// Streaming LSB-first bit reader over a borrowed input byte slice.
pub struct InputBuffer {
    /// Current bit accumulator.
    pub bits: BitsBuffer,
    /// Remaining unconsumed input slice.
    pub buffer: []const u8,
    /// Total number of bytes consumed from the initial slice.
    pub read_bytes: usize,

    /// Creates a new `InputBuffer` seeded with `initial_bits` and input slice `input_slice`.
    pub static fn new(initial_bits: BitsBuffer, input_slice: []const u8): InputBuffer {
        return InputBuffer {
            bits: initial_bits,
            buffer: input_slice,
            read_bytes: 0,
        };
    }

    /// Number of bits currently loaded in the bit accumulator.
    pub fn availableBits(): i32 {
        return _.bits.bits_in_buffer;
    }

    /// Peeks the raw bit accumulator without consuming any bits.
    pub fn peekAvailableBits(): u32 {
        return _.bits.bit_buffer;
    }

    /// Number of full bytes available across both the slice and bit accumulator.
    pub fn availableBytes(): usize {
        const bit_bytes: usize = @as(usize, @intCast(@divTrunc(_.bits.bits_in_buffer, 8)));
        return _.buffer.len + bit_bytes;
    }

    /// Ensures at least `count` (`1..=16`) bits are loaded into the bit accumulator.
    /// Returns `false` if the input slice is exhausted before `count` bits are available.
    pub fn ensureBitsAvailable(*_, count: i32): bool {
        if (_.bits.bits_in_buffer < count) {
            if (_.needsInput()) {
                return false;
            }
            const shift1: u5 = @as(u5, @intCast(_.bits.bits_in_buffer));
            _.bits.bit_buffer |= @as(u32, @intCast(_.buffer[0])) << shift1;
            _.advance(1);
            _.bits.bits_in_buffer += 8;

            if (_.bits.bits_in_buffer < count) {
                if (_.needsInput()) {
                    return false;
                }
                const shift2: u5 = @as(u5, @intCast(_.bits.bits_in_buffer));
                _.bits.bit_buffer |= @as(u32, @intCast(_.buffer[0])) << shift2;
                _.advance(1);
                _.bits.bits_in_buffer += 8;
            }
        }
        return true;
    }

    /// Attempts to load up to 16 bits into the bit accumulator and returns its current value.
    pub fn tryLoad16Bits(*_): u32 {
        if (_.bits.bits_in_buffer < 8) {
            if (_.buffer.len > 1) {
                const s0: u5 = @as(u5, @intCast(_.bits.bits_in_buffer));
                const s1: u5 = @as(u5, @intCast(_.bits.bits_in_buffer + 8));
                _.bits.bit_buffer |= @as(u32, @intCast(_.buffer[0])) << s0;
                _.bits.bit_buffer |= @as(u32, @intCast(_.buffer[1])) << s1;
                _.advance(2);
                _.bits.bits_in_buffer += 16;
            } else if (_.buffer.len > 0) {
                const s0: u5 = @as(u5, @intCast(_.bits.bits_in_buffer));
                _.bits.bit_buffer |= @as(u32, @intCast(_.buffer[0])) << s0;
                _.advance(1);
                _.bits.bits_in_buffer += 8;
            }
        } else if (_.bits.bits_in_buffer < 16 && _.buffer.len > 0) {
            const s0: u5 = @as(u5, @intCast(_.bits.bits_in_buffer));
            _.bits.bit_buffer |= @as(u32, @intCast(_.buffer[0])) << s0;
            _.advance(1);
            _.bits.bits_in_buffer += 8;
        }
        return _.bits.bit_buffer;
    }

    /// Returns a bitmask with the lowest `count` bits set (`1..=16`).
    pub fn getBitMask(count: i32): u32 {
        return (@as(u32, 1) << @as(u5, @intCast(count))) - 1;
    }

    /// Reads and consumes `count` (`1..=16`) bits from the stream.
    pub fn getBits(*_, count: i32): U16Status {
        if (!_.ensureBitsAvailable(count)) {
            return U16Status {
                status: InternalStatus.DataNeeded,
                value: 0,
            };
        }
        const mask = _.getBitMask(count);
        const val: u16 = @as(u16, @truncate(_.bits.bit_buffer & mask));
        _.bits.bit_buffer >>= @as(u5, @intCast(count));
        _.bits.bits_in_buffer -= count;
        return U16Status {
            status: InternalStatus.Ok,
            value: val,
        };
    }

    /// Fast-path 16-bit loader used when the caller guarantees >= 2 bytes of input remain.
    pub fn load16BitsAssumeInput(*_): u32 {
        if (_.bits.bits_in_buffer < 16) {
            if (_.buffer.len >= 2) {
                const lo: u32 = @as(u32, @intCast(_.buffer[0]));
                const hi: u32 = @as(u32, @intCast(_.buffer[1]));
                const word: u32 = lo | (hi << 8);
                _.bits.bit_buffer |= word << @as(u5, @intCast(_.bits.bits_in_buffer));
                _.buffer = _.buffer[2..];
                _.read_bytes += 2;
            }
            _.bits.bits_in_buffer += 16;
        }
        return _.bits.bit_buffer;
    }

    /// Fast-path bit reader assuming at least 16 bits are available in buffer/input.
    pub fn getBitsAssumeInput(*_, count: i32): u32 {
        const result = _.load16BitsAssumeInput() & _.getBitMask(count);
        _.bits.bit_buffer >>= @as(u5, @intCast(count));
        _.bits.bits_in_buffer -= count;
        return result;
    }

    /// Copies byte-aligned bytes from the bit accumulator and input slice into `output`.
    /// Requires `bits_in_buffer % 8 == 0`.
    pub fn copyTo(*_, output: []u8): usize {
        let out_pos: usize = 0;
        while (_.bits.bits_in_buffer > 0 && out_pos < output.len) {
            output[out_pos] = @as(u8, @truncate(_.bits.bit_buffer));
            out_pos += 1;
            _.bits.bit_buffer >>= 8;
            _.bits.bits_in_buffer -= 8;
        }
        if (out_pos >= output.len) {
            return out_pos;
        }
        const rem_out = output.len - out_pos;
        const length = if (rem_out < _.buffer.len) rem_out else _.buffer.len;
        let i: usize = 0;
        while (i < length) {
            output[out_pos + i] = _.buffer[i];
            i += 1;
        }
        _.advance(length);
        return out_pos + length;
    }

    /// Returns `true` if no unread bytes remain in the backing input slice.
    pub fn needsInput(): bool {
        return _.buffer.len == 0;
    }

    /// Skips `n` bits already present in the bit accumulator.
    pub fn skipBits(*_, n: i32) {
        _.bits.bit_buffer >>= @as(u5, @intCast(n));
        _.bits.bits_in_buffer -= n;
    }

    /// Discards `0..7` bits to align the bit accumulator to the next byte boundary.
    pub fn skipToByteBoundary(*_) {
        const rem = @rem(_.bits.bits_in_buffer, 8);
        if (rem > 0) {
            _.bits.bit_buffer >>= @as(u5, @intCast(rem));
            _.bits.bits_in_buffer -= rem;
        }
    }

    /// Advances the input slice by `n` bytes and increments `read_bytes`.
    pub fn advance(*_, n: usize) {
        _.buffer = _.buffer[n..];
        _.read_bytes += n;
    }
}
