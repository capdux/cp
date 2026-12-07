// RFC 8452 Section 3: POLYVAL universal hash over GF(2^128).
// Field polynomial: x^128 + x^127 + x^126 + x^121 + 1.

const std = @import("std");

pub const POLYVAL_BLOCK_SIZE: usize = 16;

// x^-1 mod (x^128 + x^127 + x^126 + x^121 + 1) = x^127 + x^126 + x^125 + x^120
const POLYVAL_INV_X: u128 = @as(u128, 0xE100_0000_0000_0000) << 64;

/// Compute dot(a, b) = a * b * x^-128 mod (x^128 + x^127 + x^126 + x^121 + 1)
/// in constant time using little-endian 128-bit polynomial representation.
fn polyvalDot(a: u128, b: u128): u128 {
    let acc: u128 = 0;
    let cur_a: u128 = a;
    for (_i of 0..128) {
        const bit_mask: u128 = @as(u128, 0) -% (cur_a & 1);
        acc ^= (b & bit_mask);
        cur_a >>= 1;

        const lsb_mask: u128 = @as(u128, 0) -% (acc & 1);
        acc = (acc >> 1) ^ (POLYVAL_INV_X & lsb_mask);
    }
    return acc;
}

/// POLYVAL universal hash state (RFC 8452 § 3).
pub struct Polyval {
    h: u128,
    s: u128,

    pub static fn new(key: [16]u8): Polyval {
        const h_val: u128 = std.mem.readInt(u128, &key, .little);
        return Polyval {
            h: h_val,
            s: 0,
        };
    }

    /// Absorb a single 16-byte block into the POLYVAL state.
    pub fn updateBlock(*_, block: [16]u8) {
        const x: u128 = std.mem.readInt(u128, &block, .little);
        _.s = polyvalDot(_.s ^ x, _.h);
    }

    /// Absorb an arbitrary byte slice, zero-padding the final partial block
    /// to a 16-byte boundary as required by RFC 8452 § 4.
    pub fn updatePadded(*_, data: []const u8) {
        let offset: usize = 0;
        while (offset + 16 <= data.len) {
            let blk: [16]u8 = [0; 16];
            @memcpy(blk[0..16], data[offset..(offset + 16)]);
            _.updateBlock(blk);
            offset += 16;
        }
        if (offset < data.len) {
            let padded: [16]u8 = [0; 16];
            const rem: usize = data.len - offset;
            @memcpy(padded[0..rem], data[offset..data.len]);
            _.updateBlock(padded);
        }
    }

    /// Finalize POLYVAL digest and reset internal accumulator to zero.
    pub fn finalizeReset(*_): [16]u8 {
        let out: [16]u8 = [0; 16];
        std.mem.writeInt(u128, &out, _.s, .little);
        _.s = 0;
        return out;
    }

    /// Reset accumulator state without changing the hash key.
    pub fn reset(*_) {
        _.s = 0;
    }
}

/// Constant-time 16-byte equality check for authentication tag verification.
pub fn ctEq16(a: [16]u8, b: [16]u8): bool {
    let diff: u8 = 0;
    for (i of 0..16) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/// Best-effort zeroization of sensitive key material.
pub fn zeroizeSlice(buf: []u8) {
    for (i of 0..buf.len) {
        buf[i] = 0;
    }
}
