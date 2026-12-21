// Ethereum ECDSA `Signature` (r, s, y_parity), EIP-155 v, EIP-2098 compact 64B, EIP-2 low-s normalization
// Ported from alloy-primitives/src/signature/{sig,utils,error}.rs
const std = @import("std");
import { AlloyErr, SignatureError, Ordering } from "./errors.cp";
import { hexDecode, hexEncodePrefixed, hexEncode } from "./hex_codec.cp";
import { B256 } from "./fixed_bytes.cp";
import { U256 } from "./uint256.cp";

// secp256k1 curve order N:
// 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141
pub const SECP256K1N_ORDER: U256 = U256{
    limbs: [
        0xbfd25e8cd0364141,
        0xbaaedce6af48a03b,
        0xfffffffffffffffe,
        0xffffffffffffffff,
    ],
};

// Half of secp256k1 curve order (N / 2) for EIP-2 canonical low-s check:
// 0x7FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF5D576E7357A4501DDFE92F46681B20A0
pub const SECP256K1N_HALF: U256 = U256{
    limbs: [
        0xdfe92f46681b20a0,
        0x5d576e7357a4501d,
        0xffffffffffffffff,
        0x7fffffffffffffff,
    ],
};

// Normalize legacy / EIP-155 / EIP-2718 v value into boolean y_parity (0 -> false, 1 -> true)
//   v == 0 || v == 1 => y_parity = (v == 1)
//   v == 27 || v == 28 => y_parity = (v == 28)
//   v >= 35 => EIP-155: v = chain_id * 2 + 35 + y_parity => y_parity = ((v - 35) % 2) == 1
pub fn normalizeV(v: u64): bool? {
    if (v == 0 || v == 1) {
        return v == 1;
    }
    if (v == 27 || v == 28) {
        return v == 28;
    }
    if (v >= 35) {
        return ((v - 35) & 1) == 1;
    }
    return null;
}

// Convert boolean y_parity + chain_id into EIP-155 v: chain_id * 2 + 35 + parity
pub fn toEip155V(y_parity: bool, chain_id: u64): !u64 {
    const doubled = std.math.mul(u64, chain_id, 2) catch return AlloyErr.Overflow;
    const base = std.math.add(u64, doubled, 35) catch return AlloyErr.Overflow;
    const p: u64 = if (y_parity) 1 else 0;
    return std.math.add(u64, base, p) catch return AlloyErr.Overflow;
}

// Extract EIP-155 chain_id from v if v >= 35
pub fn extractChainIdFromV(v: u64): u64? {
    if (v < 35) {
        return null;
    }
    return (v - 35) / 2;
}

pub struct Signature {
    pub r: U256;
    pub s: U256;
    pub y_parity: bool;

    pub static fn init(r: U256, s: U256, y_parity: bool): Signature {
        return Signature{ r: r, s: s, y_parity: y_parity };
    }

    pub static fn fromRsAndV(r: U256, s: U256, raw_v: u64): !Signature {
        const parity = normalizeV(raw_v) orelse return AlloyErr.InvalidSignatureParity;
        return Signature{ r: r, s: s, y_parity: parity };
    }

    pub static fn fromBytesAndParity(bytes64: [64]u8, parity: bool): Signature {
        let r_bytes: [32]u8 = [0; 32];
        let s_bytes: [32]u8 = [0; 32];
        @memcpy(&r_bytes, bytes64[0..32]);
        @memcpy(&s_bytes, bytes64[32..64]);
        return Signature{
            r: U256.fromBeBytes(r_bytes),
            s: U256.fromBeBytes(s_bytes),
            y_parity: parity,
        };
    }

    // Parse 65-byte raw signature: [r (32B) || s (32B) || v (1B)]
    pub static fn fromRawArray(raw: [65]u8): !Signature {
        const parity = normalizeV(raw[64] as u64) orelse return AlloyErr.InvalidSignatureParity;
        let r_bytes: [32]u8 = [0; 32];
        let s_bytes: [32]u8 = [0; 32];
        @memcpy(&r_bytes, raw[0..32]);
        @memcpy(&s_bytes, raw[32..64]);
        return Signature{
            r: U256.fromBeBytes(r_bytes),
            s: U256.fromBeBytes(s_bytes),
            y_parity: parity,
        };
    }

    // Parse 65-byte raw signature or 64-byte EIP-2098 compact signature
    pub static fn fromRaw(slice: []const u8): !Signature {
        if (slice.len == 65) {
            let arr: [65]u8 = [0; 65];
            @memcpy(&arr, slice);
            return Signature.fromRawArray(arr);
        }
        if (slice.len == 64) {
            let arr: [64]u8 = [0; 64];
            @memcpy(&arr, slice);
            return Signature.fromErc2098(arr);
        }
        return AlloyErr.InvalidSignatureLength;
    }

    // Decode EIP-2098 compact 64-byte signature: [r (32B) || vs (32B)]
    // where MSB of vs encodes y_parity and lower 255 bits encode s
    pub static fn fromErc2098(compact: [64]u8): Signature {
        let r_bytes: [32]u8 = [0; 32];
        let s_bytes: [32]u8 = [0; 32];
        @memcpy(&r_bytes, compact[0..32]);
        @memcpy(&s_bytes, compact[32..64]);
        const parity = (s_bytes[0] & 0x80) != 0;
        s_bytes[0] &= 0x7f;
        return Signature{
            r: U256.fromBeBytes(r_bytes),
            s: U256.fromBeBytes(s_bytes),
            y_parity: parity,
        };
    }

    // Encode to EIP-2098 compact 64-byte representation
    pub fn asErc2098(): [64]u8 {
        let out: [64]u8 = [0; 64];
        const r_be = _.r.toBeBytes();
        let s_be = _.s.toBeBytes();
        if (_.y_parity) {
            s_be[0] |= 0x80;
        } else {
            s_be[0] &= 0x7f;
        }
        @memcpy(out[0..32], &r_be);
        @memcpy(out[32..64], &s_be);
        return out;
    }

    // Encode to standard 65-byte representation: [r (32B) || s (32B) || legacy_v (27 or 28)]
    pub fn asBytes(): [65]u8 {
        let out: [65]u8 = [0; 65];
        const r_be = _.r.toBeBytes();
        const s_be = _.s.toBeBytes();
        @memcpy(out[0..32], &r_be);
        @memcpy(out[32..64], &s_be);
        out[64] = if (_.y_parity) 28 else 27;
        return out;
    }

    // Encode to 65-byte representation with raw 0/1 y_parity byte
    pub fn asBytesRawParity(): [65]u8 {
        let out = _.asBytes();
        out[64] = if (_.y_parity) 1 else 0;
        return out;
    }

    pub static fn fromHex(alloc: std.mem.Allocator, hex_str: string): !Signature {
        const raw = hexDecode(alloc, hex_str)?;
        defer { unsafe { alloc.free(raw); } }
        return Signature.fromRaw(raw);
    }

    pub fn toHex(alloc: std.mem.Allocator): ![]u8 {
        const raw = _.asBytes();
        return hexEncodePrefixed(alloc, &raw);
    }

    pub fn toHexNoPrefix(alloc: std.mem.Allocator): ![]u8 {
        const raw = _.asBytes();
        return hexEncode(alloc, &raw);
    }

    pub fn v(): bool {
        return _.y_parity;
    }

    pub fn legacyV(): u64 {
        return if (_.y_parity) 28 else 27;
    }

    pub fn eip155V(chain_id: u64): !u64 {
        return toEip155V(_.y_parity, chain_id);
    }

    pub fn parityByte(): u8 {
        return if (_.y_parity) 1 else 0;
    }

    pub fn isLowS(): bool {
        return !_.s.isZero() && _.s.le(SECP256K1N_HALF);
    }

    pub fn isValidRange(): bool {
        return !_.r.isZero() && _.r.lt(SECP256K1N_ORDER) &&
               !_.s.isZero() && _.s.lt(SECP256K1N_ORDER);
    }

    // EIP-2: normalize high-s signature into canonical low-s form by replacing s with N - s and flipping parity
    pub fn normalizeS(): Signature? {
        if (_.s.gt(SECP256K1N_HALF) && _.s.lt(SECP256K1N_ORDER)) {
            return Signature{
                r: _.r,
                s: SECP256K1N_ORDER.wrappingSub(_.s),
                y_parity: !_.y_parity,
            };
        }
        return null;
    }

    pub fn intoNormalized(): Signature {
        if (norm := _.normalizeS()) {
            return norm;
        }
        return _;
    }

    pub fn withParity(parity: bool): Signature {
        return Signature{ r: _.r, s: _.s, y_parity: parity };
    }

    pub fn eql(other: Signature): bool {
        return _.r.eql(other.r) && _.s.eql(other.s) && _.y_parity == other.y_parity;
    }

    pub fn rBytes(): B256 {
        return _.r.toB256();
    }

    pub fn sBytes(): B256 {
        return _.s.toB256();
    }
}
