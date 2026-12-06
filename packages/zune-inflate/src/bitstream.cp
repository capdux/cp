// `BitStreamReader` API
// 1:1 port of `zune-inflate/src/bitstream.rs`.
//
// Provides a 64-bit LSB-first bit buffer for high-speed Deflate Huffman decoding.

import { saturatingSub } from "./utils.cp";

/// LSB-first 64-bit bit-stream reader used by `DeflateDecoder`.
///
/// Maintains between 56 and 63 bits in `buffer` after every `refill()`,
/// tracking any virtual zero bytes appended past EOF in `over_read`.
pub struct BitStreamReader {
    /// Source slice from which compressed bytes are pulled.
    pub src: []const u8;
    /// Current byte read cursor into `src`.
    pub position: usize = 0;
    /// Number of valid unread bits currently held in `buffer` (0..=64).
    pub bits_left: u8 = 0;
    /// 64-bit LSB-first bit reservoir.
    pub buffer: u64 = 0;
    /// Number of synthetic zero bytes pushed past the end of `src`.
    pub over_read: usize = 0;

    /// Creates a new `BitStreamReader` over `in_buffer`.
    pub static fn init(in_buffer: []const u8): BitStreamReader {
        return BitStreamReader {
            src: in_buffer,
            position: 0,
            bits_left: 0,
            buffer: 0,
            over_read: 0,
        };
    }

    /// Refills the bit buffer ensuring `bits_left` is between 56 and 63.
    /// Falls back to `refillSlow` near the end of the input slice.
    pub fn refill(*_) {
        if (_.position + 8 <= _.src.len) {
            const p = _.position;
            const new_buffer: u64 = (_.src[p] as u64)
                | ((_.src[p + 1] as u64) << 8)
                | ((_.src[p + 2] as u64) << 16)
                | ((_.src[p + 3] as u64) << 24)
                | ((_.src[p + 4] as u64) << 32)
                | ((_.src[p + 5] as u64) << 40)
                | ((_.src[p + 6] as u64) << 48)
                | ((_.src[p + 7] as u64) << 56);

            const num: u8 = (63 as u8) ^ _.bits_left;
            _.position += (num >> 3) as usize;
            if (_.bits_left < 64) {
                _.buffer = _.buffer | (new_buffer << (_.bits_left as u6));
            }
            _.bits_left = _.bits_left | 56;
        } else {
            _.refillSlow();
        }
    }

    /// Branchless inner-loop refill used inside the fast decode loop when at
    /// least 8 bytes remain in `src`.
    pub fn refillInnerLoop(*_) {
        if (_.position + 8 <= _.src.len) {
            const p = _.position;
            const new_buffer: u64 = (_.src[p] as u64)
                | ((_.src[p + 1] as u64) << 8)
                | ((_.src[p + 2] as u64) << 16)
                | ((_.src[p + 3] as u64) << 24)
                | ((_.src[p + 4] as u64) << 32)
                | ((_.src[p + 5] as u64) << 40)
                | ((_.src[p + 6] as u64) << 48)
                | ((_.src[p + 7] as u64) << 56);

            const num: u8 = (63 as u8) ^ _.bits_left;
            _.position += (num >> 3) as usize;
            if (_.bits_left < 64) {
                _.buffer = _.buffer | (new_buffer << (_.bits_left as u6));
            }
            _.bits_left = _.bits_left | 56;
        }
    }

    /// Slow byte-at-a-time refill used when fewer than 8 bytes remain in `src`.
    /// Appends virtual zero bytes (counted in `over_read`) so table lookups
    /// never read out-of-bounds.
    fn refillSlow(*_) {
        while (_.position < _.src.len && _.bits_left < 56) {
            const b = _.src[_.position] as u64;
            _.buffer = _.buffer | (b << (_.bits_left as u6));
            _.bits_left += 8;
            _.position += 1;
        }
        while (_.bits_left < 56) {
            _.bits_left += 8;
            _.over_read += 1;
        }
    }

    /// Peeks the lowest `lookahead` bits without consuming them.
    pub fn peekBits(lookahead: usize): usize {
        const mask: u64 = ((1 as u64) << (lookahead as u6)) - 1;
        return (_.buffer & mask) as usize;
    }

    /// Peeks a variable number of lowest bits (`lookahead`).
    pub fn peekVarBits(lookahead: usize): usize {
        if (lookahead == 0) return 0;
        const mask: u64 = ((1 as u64) << (lookahead as u6)) - 1;
        return (_.buffer & mask) as usize;
    }

    /// Extracts and consumes `num_bits` from the bit buffer.
    pub fn getBits(*_, num_bits: u8): u64 {
        if (num_bits == 0) return 0;
        const mask: u64 = ((1 as u64) << (num_bits as u6)) - 1;
        const value: u64 = _.buffer & mask;
        _.buffer = _.buffer >> (num_bits as u6);
        _.bits_left -= num_bits;
        return value;
    }

    /// Returns the number of bits currently held in the bit buffer.
    pub fn getBitsLeft(): u8 {
        return _.bits_left;
    }

    /// Returns the effective byte position consumed from `src` (subtracting
    /// whole unconsumed bytes still sitting in `buffer`).
    pub fn getPosition(): usize {
        return saturatingSub(_.position, (_.bits_left >> 3) as usize);
    }

    /// Resets the bit reservoir and bit counter to zero.
    pub fn reset(*_) {
        _.buffer = 0;
        _.bits_left = 0;
    }

    /// Returns true if the bit buffer currently holds at least `bits` bits.
    pub fn has(bits: u8): bool {
        return _.bits_left >= bits;
    }

    /// Discards `bits` from the low end of the bit buffer.
    pub fn dropBits(*_, bits: u8) {
        _.bits_left -= bits;
        _.buffer = _.buffer >> (bits as u6);
    }

    /// Returns the remaining un-pulled bytes in `src` (not counting bits in `buffer`).
    pub fn remainingBytes(): usize {
        return saturatingSub(_.src.len, _.position);
    }
}
