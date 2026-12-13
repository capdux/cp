// Additional secp256k1 curve utilities: GLV endomorphism constants, hex codecs,
// point serialization/deserialization helpers, and batch ECDSA verification.

import { SecpError } from "./error.cp";
import { Field } from "./field.cp";
import { Affine, Jacobian } from "./group.cp";
import { Scalar } from "./scalar.cp";
import { ECMultContext } from "./ecmult.cp";
import { verifyRaw } from "./ecdsa.cp";

pub const TAG_PUBKEY_EVEN: u8 = 0x02;
pub const TAG_PUBKEY_ODD: u8 = 0x03;
pub const TAG_PUBKEY_FULL: u8 = 0x04;
pub const TAG_PUBKEY_HYBRID_EVEN: u8 = 0x06;
pub const TAG_PUBKEY_HYBRID_ODD: u8 = 0x07;

pub const MESSAGE_SIZE: usize = 32;
pub const SECRET_KEY_SIZE: usize = 32;
pub const RAW_PUBLIC_KEY_SIZE: usize = 64;
pub const FULL_PUBLIC_KEY_SIZE: usize = 65;
pub const COMPRESSED_PUBLIC_KEY_SIZE: usize = 33;
pub const SIGNATURE_SIZE: usize = 64;
pub const DER_MAX_SIGNATURE_SIZE: usize = 72;

/// secp256k1 GLV endomorphism field cube root of unity: beta^3 = 1 (mod p).
pub fn glvBeta(): Field {
    return Field.new(
        0x7AE96A2B, 0x657C0710, 0x6E64479E, 0xAC3434E9,
        0x9CF04975, 0x12F58995, 0xC1396C28, 0x719501EE,
    );
}

/// secp256k1 GLV endomorphism scalar eigenvalue: lambda^3 = 1 (mod n), lambda * P = (beta * x, y).
pub fn glvLambda(): Scalar {
    return Scalar {
        d: [
            0xDF02967C, 0x1B23BD72, 0x122E22EA, 0x20816678,
            0xA5261C02, 0x8812645A, 0x122E22EA, 0x5363AD4C,
        ],
    };
}

/// Apply the secp256k1 GLV endomorphism phi(x, y) = (beta * x, y) = lambda * (x, y).
pub fn applyEndomorphism(p: Affine): Affine {
    if (p.isInfinity()) {
        return p;
    }
    let beta = glvBeta();
    let nx = p.x.mul(beta);
    nx.normalize();
    return Affine {
        x: nx,
        y: p.y,
        infinity: false,
    };
}

/// Apply the GLV endomorphism in Jacobian coordinates.
pub fn applyEndomorphismJacobian(p: Jacobian): Jacobian {
    if (p.isInfinity()) {
        return p;
    }
    let beta = glvBeta();
    return Jacobian {
        x: p.x.mul(beta),
        y: p.y,
        z: p.z,
        infinity: false,
    };
}

/// Serialize a valid non-infinity Affine point to 33-byte SEC1 compressed format.
pub fn serializeCompressed(p: Affine): SecpError![33]u8 {
    if (p.isInfinity()) {
        return SecpError.InvalidAffine;
    }
    let x = Field { n: p.x.n, magnitude: p.x.magnitude, normalized: p.x.normalized };
    let y = Field { n: p.y.n, magnitude: p.y.magnitude, normalized: p.y.normalized };
    x.normalize();
    y.normalize();
    let xb = x.b32();
    let out: [33]u8 = [0; 33];
    out[0] = if (y.isOdd()) { TAG_PUBKEY_ODD } else { TAG_PUBKEY_EVEN };
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        out[i + 1] = xb[i];
    }
    return out;
}

/// Serialize a valid non-infinity Affine point to 65-byte SEC1 uncompressed format.
pub fn serializeUncompressed(p: Affine): SecpError![65]u8 {
    if (p.isInfinity()) {
        return SecpError.InvalidAffine;
    }
    let x = Field { n: p.x.n, magnitude: p.x.magnitude, normalized: p.x.normalized };
    let y = Field { n: p.y.n, magnitude: p.y.magnitude, normalized: p.y.normalized };
    x.normalize();
    y.normalize();
    let xb = x.b32();
    let yb = y.b32();
    let out: [65]u8 = [0; 65];
    out[0] = TAG_PUBKEY_FULL;
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        out[i + 1] = xb[i];
        out[i + 33] = yb[i];
    }
    return out;
}

/// Parse a 33-byte compressed or 65-byte uncompressed/hybrid SEC1 public key into Affine.
pub fn parseSec1Point(bytes: []const u8): SecpError!Affine {
    if (bytes.len == COMPRESSED_PUBLIC_KEY_SIZE) {
        let tag: u8 = bytes[0];
        if (tag != TAG_PUBKEY_EVEN && tag != TAG_PUBKEY_ODD) {
            return SecpError.InvalidPublicKey;
        }
        let xb: [32]u8 = [0; 32];
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            xb[i] = bytes[i + 1];
        }
        let fx = Field.default();
        if (!fx.setB32(xb)) {
            return SecpError.InvalidPublicKey;
        }
        let pt = Affine.default();
        if (!pt.setXoVar(fx, tag == TAG_PUBKEY_ODD)) {
            return SecpError.InvalidPublicKey;
        }
        return pt;
    }
    if (bytes.len == FULL_PUBLIC_KEY_SIZE) {
        let tag: u8 = bytes[0];
        if (tag != TAG_PUBKEY_FULL && tag != TAG_PUBKEY_HYBRID_EVEN && tag != TAG_PUBKEY_HYBRID_ODD) {
            return SecpError.InvalidPublicKey;
        }
        let xb: [32]u8 = [0; 32];
        let yb: [32]u8 = [0; 32];
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            xb[i] = bytes[i + 1];
            yb[i] = bytes[i + 33];
        }
        let fx = Field.default();
        let fy = Field.default();
        if (!fx.setB32(xb) || !fy.setB32(yb)) {
            return SecpError.InvalidPublicKey;
        }
        if ((tag == TAG_PUBKEY_HYBRID_EVEN && fy.isOdd()) || (tag == TAG_PUBKEY_HYBRID_ODD && !fy.isOdd())) {
            return SecpError.InvalidPublicKey;
        }
        let pt = Affine.new(fx, fy);
        if (!pt.isValidVar()) {
            return SecpError.InvalidPublicKey;
        }
        return pt;
    }
    return SecpError.InvalidInputLength;
}

/// Convert a single hex character nibble to 0..15.
fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return null;
}

/// Decode a 64-char hex string into 32 bytes.
pub fn hexToB32(hex: []const u8): SecpError![32]u8 {
    if (hex.len != 64) {
        return SecpError.InvalidInputLength;
    }
    let out: [32]u8 = [0; 32];
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        let hi_opt = hexNibble(hex[i * 2]);
        let lo_opt = hexNibble(hex[i * 2 + 1]);
        if (hi := hi_opt) {
            if (lo := lo_opt) {
                out[i] = (hi << 4) | lo;
            } else {
                return SecpError.InvalidInputLength;
            }
        } else {
            return SecpError.InvalidInputLength;
        }
    }
    return out;
}

/// Encode 32 bytes to a 64-byte lowercase hexadecimal buffer.
pub fn b32ToHex(bytes: [32]u8): [64]u8 {
    const digits = "0123456789abcdef";
    let out: [64]u8 = [0; 64];
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        out[i * 2] = digits[bytes[i] >> 4];
        out[i * 2 + 1] = digits[bytes[i] & 0x0f];
    }
    return out;
}

/// Parse a Scalar from a 64-char hex string (returns error on overflow or invalid length).
pub fn scalarFromHex(hex: []const u8): SecpError!Scalar {
    let bytes = try hexToB32(hex);
    let s = Scalar.default();
    if (s.setB32(bytes)) {
        return SecpError.InvalidSecretKey;
    }
    return s;
}

/// Parse a Field element from a 64-char hex string.
pub fn fieldFromHex(hex: []const u8): SecpError!Field {
    let bytes = try hexToB32(hex);
    let f = Field.default();
    if (!f.setB32(bytes)) {
        return SecpError.InvalidInputLength;
    }
    return f;
}

/// Batch verification entry for raw ECDSA signatures.
pub struct RawVerifyItem {
    pub sigr: Scalar,
    pub sigs: Scalar,
    pub pubkey: Affine,
    pub message: Scalar,
}

/// Verify a batch of raw ECDSA signatures; returns true only if all items verify.
pub fn verifyBatchRaw(ctx: ECMultContext, items: []const RawVerifyItem): bool {
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (!verifyRaw(ctx, items[i].sigr, items[i].sigs, items[i].pubkey, items[i].message)) {
            return false;
        }
    }
    return true;
}

/// Subtract two scalars modulo N: `a - b (mod N)`.
pub fn scalarSub(a: Scalar, b: Scalar): Scalar {
    return a.add(b.neg());
}

/// Subtract two normalized field elements modulo P: `a - b (mod P)`.
pub fn fieldSub(a: Field, b: Field): Field {
    let nb = b.neg(b.magnitude);
    let r = a.add(nb);
    r.normalize();
    return r;
}
