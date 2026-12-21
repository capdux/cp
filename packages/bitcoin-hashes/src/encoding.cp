// Bitcoin Base58Check (`SHA256d` 4-byte checksum) and BIP-173/BIP-350 Bech32/Bech32m
// checksum primitives built directly on `Sha256dHash` and `Hash160`.

const std = @import("std");
import { Sha256dHash } from "./sha256d.cp";
import { Hash160 } from "./ripemd160.cp";
import { fixedTimeEq } from "./cmp.cp";

pub const EncodingError = error{
    InvalidCharacter,
    InvalidChecksum,
    InvalidLength,
    BufferTooSmall,
    OutOfMemory,
};

pub const BASE58_ALPHABET: []const u8 = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
pub const BECH32_CHARSET: []const u8 = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";
pub const BECH32_CONST: u32 = 1;
pub const BECH32M_CONST: u32 = 0x2bc830a3;

fn base58CharValue(c: u8): u8? {
    for (i of 0..58) {
        if (BASE58_ALPHABET[i] == c) return @intCast(i);
    }
    return null;
}

/// Encodes arbitrary bytes into Bitcoin Base58 (preserving leading zero bytes as `'1'`).
pub fn base58Encode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let zeros: usize = 0;
    while (zeros < input.len && input[zeros] == 0) {
        zeros += 1;
    }

    const size = ((input.len - zeros) * 138 / 100) + 1;
    let b58 = try unsafe { alloc.alloc(u8, size) };
    defer { unsafe { alloc.free(b58); } }
    @memset(b58, 0);

    let length: usize = 0;
    for (i of zeros..input.len) {
        let carry: u32 = input[i];
        let j: usize = 0;
        let idx: usize = size;
        while (idx > 0 && (carry != 0 || j < length)) {
            idx -= 1;
            carry += 256 * @as(u32, b58[idx]);
            b58[idx] = @intCast(carry % 58);
            carry /= 58;
            j += 1;
        }
        length = j;
    }

    let start: usize = size - length;
    while (start < size && b58[start] == 0) {
        start += 1;
    }

    const out_len = zeros + (size - start);
    let out = try unsafe { alloc.alloc(u8, out_len) };
    for (i of 0..zeros) {
        out[i] = '1';
    }
    for (i of 0..(size - start)) {
        out[zeros + i] = BASE58_ALPHABET[b58[start + i]];
    }
    return out;
}

/// Decodes a Bitcoin Base58 string into raw bytes.
pub fn base58Decode(alloc: std.mem.Allocator, encoded: []const u8): ![]u8 {
    let zeros: usize = 0;
    while (zeros < encoded.len && encoded[zeros] == '1') {
        zeros += 1;
    }

    const size = ((encoded.len - zeros) * 733 / 1000) + 1;
    let b256 = try unsafe { alloc.alloc(u8, size) };
    defer { unsafe { alloc.free(b256); } }
    @memset(b256, 0);

    let length: usize = 0;
    for (i of zeros..encoded.len) {
        let carry: u32 = base58CharValue(encoded[i]) ?? return EncodingError.InvalidCharacter;
        let j: usize = 0;
        let idx: usize = size;
        while (idx > 0 && (carry != 0 || j < length)) {
            idx -= 1;
            carry += 58 * @as(u32, b256[idx]);
            b256[idx] = @intCast(carry & 0xff);
            carry >>= 8;
            j += 1;
        }
        length = j;
    }

    let start: usize = size - length;
    while (start < size && b256[start] == 0) {
        start += 1;
    }

    const out_len = zeros + (size - start);
    let out = try unsafe { alloc.alloc(u8, out_len) };
    for (i of 0..zeros) {
        out[i] = 0;
    }
    for (i of 0..(size - start)) {
        out[zeros + i] = b256[start + i];
    }
    return out;
}

/// Encodes `payload` using Bitcoin Base58Check: `Base58(payload || SHA256d(payload)[0..4])`.
pub fn base58CheckEncode(alloc: std.mem.Allocator, payload: []const u8): ![]u8 {
    const checksum = Sha256dHash.hash(payload);
    let buf = try unsafe { alloc.alloc(u8, payload.len + 4) };
    defer { unsafe { alloc.free(buf); } }
    @memcpy(buf[0..payload.len], payload);
    @memcpy(buf[payload.len .. payload.len + 4], checksum.bytes[0..4]);
    return base58Encode(alloc, buf);
}

/// Decodes and verifies a Bitcoin Base58Check string, returning the payload without the 4-byte checksum.
pub fn base58CheckDecode(alloc: std.mem.Allocator, encoded: []const u8): ![]u8 {
    const raw = try base58Decode(alloc, encoded);
    defer { unsafe { alloc.free(raw); } }
    if (raw.len < 4) return EncodingError.InvalidLength;

    const payload_len = raw.len - 4;
    const payload = raw[0..payload_len];
    const given_ck = raw[payload_len..raw.len];
    const expected = Sha256dHash.hash(payload);
    if (!fixedTimeEq(given_ck, expected.bytes[0..4])) {
        return EncodingError.InvalidChecksum;
    }
    return unsafe { alloc.dupe(u8, payload) };
}

/// Encodes a Bitcoin P2PKH address (`version_byte || HASH160(pubkey)` -> Base58Check).
/// Use `version = 0x00` for mainnet (`1...`), `0x6f` for testnet (`m...`/`n...`).
pub fn encodeP2pkhAddress(alloc: std.mem.Allocator, version: u8, pubkey: []const u8): ![]u8 {
    const h160 = Hash160.hash(pubkey);
    let payload: [21]u8 = undefined;
    payload[0] = version;
    @memcpy(payload[1..21], &h160.bytes);
    return base58CheckEncode(alloc, &payload);
}

// ============================================================================
// BIP-173 / BIP-350 Bech32 & Bech32m Checksum Polymod
// ============================================================================

const BECH32_GEN: [5]u32 = [0x3b6a57b2, 0x26508e6d, 0x1ea119fa, 0x3d4233dd, 0x2a1462b3];

/// Computes the BCH polymod over 5-bit values (BIP-173 / BIP-350).
pub fn bech32Polymod(values: []const u8): u32 {
    let chk: u32 = 1;
    for (i of 0..values.len) {
        const top: u32 = chk >> 25;
        chk = ((chk & 0x1ffffff) << 5) ^ @as(u32, values[i]);
        for (j of 0..5) {
            const shift: u5 = @intCast(j);
            if (((top >> shift) & 1) != 0) {
                chk ^= BECH32_GEN[j];
            }
        }
    }
    return chk;
}

/// Expands a Bech32 human-readable part (HRP, e.g. `"bc"`, `"tb"`) into 5-bit values for polymod.
pub fn bech32HrpExpand(alloc: std.mem.Allocator, hrp: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, hrp.len * 2 + 1) };
    for (i of 0..hrp.len) {
        out[i] = hrp[i] >> 5;
    }
    out[hrp.len] = 0;
    for (i of 0..hrp.len) {
        out[hrp.len + 1 + i] = hrp[i] & 31;
    }
    return out;
}

/// Computes the 6-value Bech32 or Bech32m checksum for `(hrp, data_5bit)`.
/// Pass `spec_const = BECH32_CONST` (SegWit v0) or `BECH32M_CONST` (Taproot SegWit v1+).
pub fn bech32CreateChecksum(
    alloc: std.mem.Allocator,
    hrp: []const u8,
    data_5bit: []const u8,
    spec_const: u32,
): ![6]u8 {
    const exp = try bech32HrpExpand(alloc, hrp);
    defer { unsafe { alloc.free(exp); } }

    let combined = try unsafe { alloc.alloc(u8, exp.len + data_5bit.len + 6) };
    defer { unsafe { alloc.free(combined); } }
    @memcpy(combined[0..exp.len], exp);
    @memcpy(combined[exp.len .. exp.len + data_5bit.len], data_5bit);
    @memset(combined[exp.len + data_5bit.len ..], 0);

    const polymod = bech32Polymod(combined) ^ spec_const;
    let out: [6]u8 = undefined;
    for (i of 0..6) {
        const shift: u5 = @intCast(5 * (5 - i));
        out[i] = @intCast((polymod >> shift) & 31);
    }
    return out;
}

/// Verifies a Bech32 or Bech32m checksum over `(hrp, data_with_checksum)`.
pub fn bech32VerifyChecksum(
    alloc: std.mem.Allocator,
    hrp: []const u8,
    data_with_checksum: []const u8,
    spec_const: u32,
): !bool {
    const exp = try bech32HrpExpand(alloc, hrp);
    defer { unsafe { alloc.free(exp); } }

    let combined = try unsafe { alloc.alloc(u8, exp.len + data_with_checksum.len) };
    defer { unsafe { alloc.free(combined); } }
    @memcpy(combined[0..exp.len], exp);
    @memcpy(combined[exp.len..], data_with_checksum);
    return bech32Polymod(combined) == spec_const;
}
