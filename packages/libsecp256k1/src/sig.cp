// Signature, Message, RecoveryId, SharedSecret, and ECDSA sign/verify/recover API.
// 1:1 port of crates.io/libsecp256k1/src/lib.rs.

import {
    SecpError,
    Scalar,
    ECMultContext,
    ECMultGenContext,
    SignatureArray,
    Decoder,
    encodeDerSignature,
    verifyRaw,
    recoverRaw,
    signRaw,
    ecdhRawSha256,
    MESSAGE_SIZE,
    SIGNATURE_SIZE,
} from "libsecp256k1-core";
import { HmacDrbgSha256 } from "./drbg.cp";
import { PublicKey, SecretKey } from "./keys.cp";

/// Hashed 32-byte message input to ECDSA signing and verification.
pub struct SecpMessage {
    pub scalar: Scalar,

    /// Parse a 32-byte message hash (reduces modulo N).
    pub static fn parse(p: [MESSAGE_SIZE]u8): SecpMessage {
        let m = Scalar.default();
        * = m.setB32(p);
        return SecpMessage { scalar: m };
    }

    /// Parse a byte slice as a 32-byte message hash.
    pub static fn parseSlice(p: []const u8): SecpError!SecpMessage {
        if (p.len != MESSAGE_SIZE) {
            return SecpError.InvalidInputLength;
        }
        let a: [MESSAGE_SIZE]u8 = [0; MESSAGE_SIZE];
        let i: usize = 0;
        while (i < MESSAGE_SIZE) : (i += 1) {
            a[i] = p[i];
        }
        return SecpMessage.parse(a);
    }

    /// Serialize the message scalar back to 32 big-endian bytes.
    pub fn serialize(): [MESSAGE_SIZE]u8 {
        return _.scalar.b32();
    }

    pub fn eq(other: SecpMessage): bool {
        return _.scalar.eq(other.scalar);
    }
}

/// Recovery identifier (0..3) used for public key recovery from signatures.
pub struct RecoveryId {
    pub id: u8,

    /// Parse a raw recovery id (must be < 4).
    pub static fn parse(p: u8): SecpError!RecoveryId {
        if (p < 4) {
            return RecoveryId { id: p };
        }
        return SecpError.InvalidRecoveryId;
    }

    /// Parse an RPC-encoded recovery id (27..30 -> 0..3).
    pub static fn parseRpc(p: u8): SecpError!RecoveryId {
        if (p >= 27 && p < 31) {
            return RecoveryId.parse(p - 27);
        }
        return SecpError.InvalidRecoveryId;
    }

    pub fn serialize(): u8 {
        return _.id;
    }

    pub fn toU8(): u8 {
        return _.id;
    }

    pub fn toI32(): i32 {
        return @as(i32, _.id);
    }

    pub fn eq(other: RecoveryId): bool {
        return _.id == other.id;
    }
}

/// An ECDSA signature `(r, s)`.
pub struct Signature {
    pub r: Scalar,
    pub s: Scalar,

    /// Parse a 64-byte compact signature, allowing overflowing scalars.
    pub static fn parseOverflowing(p: [SIGNATURE_SIZE]u8): Signature {
        let rb: [32]u8 = [0; 32];
        let sb: [32]u8 = [0; 32];
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            rb[i] = p[i];
            sb[i] = p[i + 32];
        }
        let r = Scalar.default();
        let s = Scalar.default();
        * = r.setB32(rb);
        * = s.setB32(sb);
        return Signature { r: r, s: s };
    }

    /// Parse a 64-byte compact signature strictly (rejects overflow).
    pub static fn parseStandard(p: [SIGNATURE_SIZE]u8): SecpError!Signature {
        let rb: [32]u8 = [0; 32];
        let sb: [32]u8 = [0; 32];
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            rb[i] = p[i];
            sb[i] = p[i + 32];
        }
        let r = Scalar.default();
        let s = Scalar.default();
        let overflow_r: bool = r.setB32(rb);
        let overflow_s: bool = s.setB32(sb);
        if (overflow_r || overflow_s) {
            return SecpError.InvalidSignature;
        }
        return Signature { r: r, s: s };
    }

    /// Parse a 64-byte slice, allowing overflow.
    pub static fn parseOverflowingSlice(p: []const u8): SecpError!Signature {
        if (p.len != SIGNATURE_SIZE) {
            return SecpError.InvalidInputLength;
        }
        let a: [SIGNATURE_SIZE]u8 = [0; SIGNATURE_SIZE];
        let i: usize = 0;
        while (i < SIGNATURE_SIZE) : (i += 1) {
            a[i] = p[i];
        }
        return Signature.parseOverflowing(a);
    }

    /// Parse a 64-byte slice strictly.
    pub static fn parseStandardSlice(p: []const u8): SecpError!Signature {
        if (p.len != SIGNATURE_SIZE) {
            return SecpError.InvalidInputLength;
        }
        let a: [SIGNATURE_SIZE]u8 = [0; SIGNATURE_SIZE];
        let i: usize = 0;
        while (i < SIGNATURE_SIZE) : (i += 1) {
            a[i] = p[i];
        }
        return Signature.parseStandard(a);
    }

    /// Parse a strict ASN.1 DER encoded ECDSA signature.
    pub static fn parseDer(p: []const u8): SecpError!Signature {
        let decoder = Decoder.new(p);
        try decoder.readConstructedSequence();
        let len: usize = try decoder.readLen();
        if (len != decoder.remainingLen()) {
            return SecpError.InvalidSignature;
        }
        let r = try decoder.readInteger();
        let s = try decoder.readInteger();
        if (decoder.remainingLen() != 0) {
            return SecpError.InvalidSignature;
        }
        return Signature { r: r, s: s };
    }

    /// Parse a lax ASN.1 DER encoded ECDSA signature.
    pub static fn parseDerLax(p: []const u8): SecpError!Signature {
        let decoder = Decoder.new(p);
        try decoder.readConstructedSequence();
        * = try decoder.readSeqLenLax();
        let r = try decoder.readIntegerLax();
        let s = try decoder.readIntegerLax();
        return Signature { r: r, s: s };
    }

    /// Normalize `s` to lower-S canonical form (BIP-62 / EIP-2).
    pub fn normalizeS(*_) {
        if (_.s.isHigh()) {
            _.s = _.s.neg();
        }
    }

    /// Serialize signature to 64-byte compact format (`r || s`).
    pub fn serialize(): [SIGNATURE_SIZE]u8 {
        let rb = _.r.b32();
        let sb = _.s.b32();
        let ret: [SIGNATURE_SIZE]u8 = [0; SIGNATURE_SIZE];
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            ret[i] = rb[i];
            ret[i + 32] = sb[i];
        }
        return ret;
    }

    /// Serialize signature to canonical ASN.1 DER format.
    pub fn serializeDer(): SignatureArray {
        return encodeDerSignature(_.r, _.s);
    }

    pub fn eq(other: Signature): bool {
        return _.r.eq(other.r) && _.s.eq(other.s);
    }
}

/// 32-byte SHA-256 ECDH shared secret.
pub struct SharedSecret {
    pub bytes: [32]u8,

    /// Derive a shared secret from a peer's PublicKey and local SecretKey.
    pub static fn newWithContext(
        pubkey: PublicKey,
        seckey: SecretKey,
        context: ECMultContext,
    ): SecpError!SharedSecret {
        let res = ecdhRawSha256(context, pubkey.point, seckey.scalar);
        if (raw := res) {
            return SharedSecret { bytes: raw };
        }
        return SecpError.InvalidSecretKey;
    }

    pub fn asSlice(): []const u8 {
        return _.bytes[0..32];
    }

    pub fn eq(other: SharedSecret): bool {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (_.bytes[i] != other.bytes[i]) { return false; }
        }
        return true;
    }
}

/// Return value from deterministic ECDSA signing.
pub struct SignOutput {
    pub signature: Signature,
    pub recovery_id: RecoveryId,
}

/// Verify an ECDSA signature against a message and public key.
/// Rejects high-S signatures for malleability protection.
pub fn verifyWithContext(
    message: SecpMessage,
    signature: Signature,
    pubkey: PublicKey,
    context: ECMultContext,
): bool {
    if (signature.s.isHigh()) {
        return false;
    }
    return verifyRaw(context, signature.r, signature.s, pubkey.point, message.scalar);
}

/// Recover the signer's PublicKey from a message, signature, and RecoveryId.
pub fn recoverWithContext(
    message: SecpMessage,
    signature: Signature,
    recovery_id: RecoveryId,
    context: ECMultContext,
): SecpError!PublicKey {
    let pt = try recoverRaw(context, signature.r, signature.s, recovery_id.id, message.scalar);
    return PublicKey { point: pt };
}

/// Deterministically sign `message` using `seckey` with RFC 6979 HMAC-SHA256 DRBG.
pub fn signWithContext(
    message: SecpMessage,
    seckey: SecretKey,
    context: ECMultGenContext,
): SignOutput {
    let sec_bytes = seckey.serialize();
    let msg_bytes = message.serialize();
    let drbg = HmacDrbgSha256.new(&sec_bytes, &msg_bytes);
    defer drbg.clear();

    while (true) {
        let nonce_bytes = drbg.nextBlock();
        let nonce = Scalar.default();
        let overflow: bool = nonce.setB32(nonce_bytes);
        if (overflow || nonce.isZero()) {
            continue;
        }
        let res = signRaw(context, seckey.scalar, message.scalar, nonce) catch {
            continue;
        };
        return SignOutput {
            signature: Signature { r: res.r, s: res.s },
            recovery_id: RecoveryId { id: res.rec_id },
        };
    }
}
