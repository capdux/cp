// Ethereum 2048-bit Logs Bloom Filter (256 bytes, 3 bits per item)
// Ported from alloy-primitives/src/bits/bloom.rs
const std = @import("std");
import {
    AlloyErr, Ordering, cmpBytes, eqlBytes, isZeroBytes,
    rlpEncodeBytes, rlpDecodeBytes,
} from "./errors.cp";
import { hexEncodePrefixed, hexDecodeToSlice } from "./hex_codec.cp";
import { keccak256Raw, fnv1a64 } from "./keccak.cp";
import { B256, B2048 } from "./fixed_bytes.cp";

pub const BLOOM_SIZE_BYTES: usize = 256;
pub const BLOOM_SIZE_BITS: usize = 2048;
pub const BLOOM_BITS_PER_ITEM: usize = 3;

pub enum BloomInputKind {
    Raw,
    Hash,
}

pub struct BloomInput {
    pub kind: BloomInputKind;
    pub raw_bytes: []const u8 = &.{},
    pub hash_bytes: [32]u8 = [0; 32];

    pub static fn raw(data: []const u8): BloomInput {
        return BloomInput{
            kind: .Raw,
            raw_bytes: data,
        };
    }

    pub static fn hash(h: B256): BloomInput {
        return BloomInput{
            kind: .Hash,
            hash_bytes: h.bytes,
        };
    }

    pub static fn hashBytes(h: [32]u8): BloomInput {
        return BloomInput{
            kind: .Hash,
            hash_bytes: h,
        };
    }

    pub fn digest(): [32]u8 {
        return switch (_.kind) {
            .Raw => keccak256Raw(_.raw_bytes),
            .Hash => _.hash_bytes,
        };
    }
}

pub struct BloomBitPos {
    pub byte_idx: usize;
    pub bit_mask: u8;
}

// Compute the 3 (byte_idx, bit_mask) pairs according to Ethereum Yellow Paper Section 4.3.1:
// For i in {0, 2, 4}: m_i = (hash[i] << 8 | hash[i+1]) & 0x7ff (11-bit index 0..2047)
// Byte index from MSB: 255 - (m_i >> 3), bit mask: 1 << (m_i & 7)
pub fn bloomBitPositions(hash_bytes: [32]u8): [3]BloomBitPos {
    let out: [3]BloomBitPos = [
        BloomBitPos{ byte_idx: 0, bit_mask: 0 },
        BloomBitPos{ byte_idx: 0, bit_mask: 0 },
        BloomBitPos{ byte_idx: 0, bit_mask: 0 },
    ];
    let i: usize = 0;
    while (i < 3) {
        const hi = hash_bytes[i * 2] as u16;
        const lo = hash_bytes[i * 2 + 1] as u16;
        const m = ((hi << 8) | lo) & 0x07ff;
        const byte_idx = (BLOOM_SIZE_BYTES - 1) - ((m >> 3) as usize);
        const bit_shift: u3 = (m & 7) as u3;
        out[i] = BloomBitPos{
            byte_idx: byte_idx,
            bit_mask: (1 as u8) << bit_shift,
        };
        i += 1;
    }
    return out;
}

pub struct Bloom {
    pub bytes: [BLOOM_SIZE_BYTES]u8 = [0; BLOOM_SIZE_BYTES];

    pub const ZERO: Bloom = Bloom{ bytes: [0; BLOOM_SIZE_BYTES] };

    pub static fn zero(): Bloom {
        return Bloom{ bytes: [0; BLOOM_SIZE_BYTES] };
    }

    pub static fn repeatByte(b: u8): Bloom {
        return Bloom{ bytes: [b; BLOOM_SIZE_BYTES] };
    }

    pub static fn fromArray(arr: [BLOOM_SIZE_BYTES]u8): Bloom {
        return Bloom{ bytes: arr };
    }

    pub static fn fromSlice(slice: []const u8): !Bloom {
        if (slice.len != BLOOM_SIZE_BYTES) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        let b = Bloom{};
        @memcpy(&b.bytes, slice);
        return b;
    }

    pub static fn fromHex(hex_str: string): !Bloom {
        let b = Bloom{};
        * = hexDecodeToSlice(hex_str, &b.bytes)?;
        return b;
    }

    pub static fn fromInput(input: BloomInput): Bloom {
        let b = Bloom.zero();
        b.accrue(input);
        return b;
    }

    pub fn accrue(*_, input: BloomInput) {
        const digest = input.digest();
        const positions = bloomBitPositions(digest);
        _.bytes[positions[0].byte_idx] |= positions[0].bit_mask;
        _.bytes[positions[1].byte_idx] |= positions[1].bit_mask;
        _.bytes[positions[2].byte_idx] |= positions[2].bit_mask;
    }

    pub fn accrueRaw(*_, data: []const u8) {
        _.accrue(BloomInput.raw(data));
    }

    pub fn accrueHash(*_, h: B256) {
        _.accrue(BloomInput.hash(h));
    }

    pub fn accrueBloom(*_, other: Bloom) {
        let i: usize = 0;
        while (i < BLOOM_SIZE_BYTES) {
            _.bytes[i] |= other.bytes[i];
            i += 1;
        }
    }

    pub fn containsInput(input: BloomInput): bool {
        const digest = input.digest();
        const positions = bloomBitPositions(digest);
        const ok0 = (_.bytes[positions[0].byte_idx] & positions[0].bit_mask) != 0;
        const ok1 = (_.bytes[positions[1].byte_idx] & positions[1].bit_mask) != 0;
        const ok2 = (_.bytes[positions[2].byte_idx] & positions[2].bit_mask) != 0;
        return ok0 && ok1 && ok2;
    }

    pub fn containsRaw(data: []const u8): bool {
        return _.containsInput(BloomInput.raw(data));
    }

    pub fn containsHash(h: B256): bool {
        return _.containsInput(BloomInput.hash(h));
    }

    pub fn containsBloom(other: Bloom): bool {
        let i: usize = 0;
        while (i < BLOOM_SIZE_BYTES) {
            if ((_.bytes[i] & other.bytes[i]) != other.bytes[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    pub fn isEmpty(): bool {
        const res = isZeroBytes(&_.bytes);
        return res;
    }

    pub fn bitCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < BLOOM_SIZE_BYTES) {
            total += @popCount(_.bytes[i]) as usize;
            i += 1;
        }
        return total;
    }

    pub fn clear(*_) {
        @memset(&_.bytes, 0);
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn eql(other: Bloom): bool {
        const res = eqlBytes(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Bloom): Ordering {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }

    pub fn hash64(): u64 {
        const res = fnv1a64(&_.bytes);
        return res;
    }

    pub fn bitOr(other: Bloom): Bloom {
        let out = Bloom{};
        let i: usize = 0;
        while (i < BLOOM_SIZE_BYTES) {
            out.bytes[i] = _.bytes[i] | other.bytes[i];
            i += 1;
        }
        return out;
    }

    pub fn bitAnd(other: Bloom): Bloom {
        let out = Bloom{};
        let i: usize = 0;
        while (i < BLOOM_SIZE_BYTES) {
            out.bytes[i] = _.bytes[i] & other.bytes[i];
            i += 1;
        }
        return out;
    }

    pub fn bitXor(other: Bloom): Bloom {
        let out = Bloom{};
        let i: usize = 0;
        while (i < BLOOM_SIZE_BYTES) {
            out.bytes[i] = _.bytes[i] ^ other.bytes[i];
            i += 1;
        }
        return out;
    }

    pub fn toB2048(): B2048 {
        return B2048.fromArray(_.bytes);
    }

    pub fn toHex(alloc: std.mem.Allocator): ![]u8 {
        const res = hexEncodePrefixed(alloc, &_.bytes)?;
        return res;
    }

    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        rlpEncodeBytes(&_.bytes, &out, alloc)?;
        return out.toOwnedSlice(alloc);
    }

    pub static fn rlpDecode(input: []const u8): !Bloom {
        const decoded = rlpDecodeBytes(input)?;
        return Bloom.fromSlice(decoded.payload);
    }
}
