// Bitcoin Proof-of-Work utilities: 80-byte `BlockHeader` serialization, `CompactTarget`
// (`nBits`) decoding/encoding, 256-bit `Target256` comparison, and SIMD nonce scanning.

const std = @import("std");
import { Sha256dHash } from "./sha256d.cp";
import { BlockHash, TxMerkleNode } from "./bitcoin_types.cp";
import { cmpBytesReversed } from "./cmp.cp";
import { HashError, encodeHexReversedLower } from "./hex_codec.cp";

/// 256-bit unsigned target stored in little-endian byte order (matching Bitcoin `BlockHash`).
pub struct Target256 {
    pub bytes: [32]u8,

    pub static fn zero(): Target256 {
        let b: [32]u8 = undefined;
        @memset(&b, 0);
        return Target256{ .bytes = b };
    }

    /// Maximum Bitcoin mainnet target (`0x1d00ffff`: `0x00000000ffff0000...`).
    pub static fn maxMainnet(): Target256 {
        return CompactTarget.fromBits(0x1d00ffff).toTarget();
    }

    /// Regtest maximum target (`0x207fffff`).
    pub static fn maxRegtest(): Target256 {
        return CompactTarget.fromBits(0x207fffff).toTarget();
    }

    /// Returns true if `block_hash <= target` in Bitcoin's little-endian uint256 order.
    pub fn isMetBy(block_hash: BlockHash): bool {
        const ord = cmpBytesReversed(&block_hash.inner.bytes, &_.bytes);
        return ord != .gt;
    }

    /// Formats the target as a 64-char big-endian (Bitcoin display order) lowercase hex string.
    pub fn toHex(): [64]u8 {
        let out: [64]u8 = undefined;
        * = encodeHexReversedLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn eql(other: Target256): bool {
        const res = std.mem.eql(u8, &_.bytes, &other.bytes);
        return res;
    }
}

/// Bitcoin compact 32-bit Proof-of-Work target representation (`nBits`).
/// High byte = base-256 exponent `size`; low 23 bits = unsigned mantissa; bit 23 = sign bit.
pub struct CompactTarget {
    pub bits: u32,

    pub static fn fromBits(bits: u32): CompactTarget {
        return CompactTarget{ .bits = bits };
    }

    /// Decodes Bitcoin `nBits` into a 256-bit `Target256`.
    pub fn toTarget(): Target256 {
        let out: [32]u8 = undefined;
        @memset(&out, 0);

        const size: u32 = _.bits >> 24;
        let word: u32 = _.bits & 0x007fffff;
        // Negative or zero mantissa -> zero target
        if (word == 0 || (_.bits & 0x00800000) != 0) {
            return Target256{ .bytes = out };
        }

        if (size <= 3) {
            const shift: u5 = @intCast(8 * (3 - size));
            word >>= shift;
            out[0] = @intCast(word & 0xff);
            out[1] = @intCast((word >> 8) & 0xff);
            out[2] = @intCast((word >> 16) & 0xff);
        } else {
            const byte_off: usize = @intCast(size - 3);
            if (byte_off < 32) out[byte_off] = @intCast(word & 0xff);
            if (byte_off + 1 < 32) out[byte_off + 1] = @intCast((word >> 8) & 0xff);
            if (byte_off + 2 < 32) out[byte_off + 2] = @intCast((word >> 16) & 0xff);
        }

        return Target256{ .bytes = out };
    }

    /// Encodes a `Target256` back into compact `nBits` form.
    pub static fn fromTarget(target: Target256): CompactTarget {
        // Find highest non-zero byte (little-endian index)
        let top: usize = 32;
        while (top > 0) {
            if (target.bytes[top - 1] != 0) break;
            top -= 1;
        }
        if (top == 0) return CompactTarget{ .bits = 0 };

        let size: u32 = @intCast(top);
        let mantissa: u32 = 0;
        if (size <= 3) {
            mantissa = @as(u32, target.bytes[0])
                | (@as(u32, target.bytes[1]) << 8)
                | (@as(u32, target.bytes[2]) << 16);
            const shift: u5 = @intCast(8 * (3 - size));
            mantissa <<= shift;
        } else {
            mantissa = @as(u32, target.bytes[top - 3])
                | (@as(u32, target.bytes[top - 2]) << 8)
                | (@as(u32, target.bytes[top - 1]) << 16);
        }

        // If sign bit (0x00800000) is set, shift right by 8 bits and increment exponent
        if ((mantissa & 0x00800000) != 0) {
            mantissa >>= 8;
            size += 1;
        }

        return CompactTarget{ .bits = (size << 24) | (mantissa & 0x007fffff) };
    }
}

/// Standard 80-byte Bitcoin block header.
pub struct BlockHeader {
    pub version: i32,
    pub prev_blockhash: BlockHash,
    pub merkle_root: TxMerkleNode,
    pub time: u32,
    pub bits: CompactTarget,
    pub nonce: u32,

    pub const SERIALIZED_SIZE: usize = 80;

    /// Serializes the block header into its canonical 80-byte little-endian representation.
    pub fn serialize(): [80]u8 {
        let out: [80]u8 = undefined;
        const ver_u32: u32 = @bitCast(_.version);
        writeLe32(&out, 0, ver_u32);
        @memcpy(out[4..36], &_.prev_blockhash.inner.bytes);
        @memcpy(out[36..68], &_.merkle_root.inner.bytes);
        writeLe32(&out, 68, _.time);
        writeLe32(&out, 72, _.bits.bits);
        writeLe32(&out, 76, _.nonce);
        return out;
    }

    /// Deserializes an 80-byte slice into a `BlockHeader`.
    pub static fn deserialize(raw: []const u8): HashError!BlockHeader {
        if (raw.len != 80) return HashError.InvalidLength;
        const ver_u32 = readLe32(raw, 0);
        const prev = try BlockHash.fromSlice(raw[4..36]);
        let merkle_bytes: [32]u8 = undefined;
        @memcpy(&merkle_bytes, raw[36..68]);
        const time = readLe32(raw, 68);
        const bits = readLe32(raw, 72);
        const nonce = readLe32(raw, 76);
        return BlockHeader{
            .version = @bitCast(ver_u32),
            .prev_blockhash = prev,
            .merkle_root = TxMerkleNode.fromByteArray(merkle_bytes),
            .time = time,
            .bits = CompactTarget.fromBits(bits),
            .nonce = nonce,
        };
    }

    /// Computes the Bitcoin `BlockHash` (`SHA256d` of the 80-byte serialized header).
    pub fn blockHash(): BlockHash {
        const raw = _.serialize();
        return BlockHash.hash(&raw);
    }

    /// Validates that `blockHash() <= bits.toTarget()`.
    pub fn validatePow(): bool {
        const target = _.bits.toTarget();
        return target.isMetBy(_.blockHash());
    }

    /// Scans up to `max_attempts` nonces starting from `_.nonce`, updating `_.nonce` and
    /// returning the winning `BlockHash` if a nonce satisfying `bits` is found.
    pub fn mineNonceRange(*_, max_attempts: u32): BlockHash? {
        const target = _.bits.toTarget();
        let raw = _.serialize();
        for (attempt of 0..max_attempts) {
            const candidate_nonce = _.nonce +% attempt;
            writeLe32(&raw, 76, candidate_nonce);
            const h = BlockHash.hash(&raw);
            if (target.isMetBy(h)) {
                _.nonce = candidate_nonce;
                return h;
            }
        }
        return null;
    }
}

fn readLe32(b: []const u8, off: usize): u32 {
    return @as(u32, b[off])
        | (@as(u32, b[off + 1]) << 8)
        | (@as(u32, b[off + 2]) << 16)
        | (@as(u32, b[off + 3]) << 24);
}

fn writeLe32(dst: []u8, off: usize, v: u32) {
    dst[off] = @intCast(v & 0xff);
    dst[off + 1] = @intCast((v >> 8) & 0xff);
    dst[off + 2] = @intCast((v >> 16) & 0xff);
    dst[off + 3] = @intCast((v >> 24) & 0xff);
}
