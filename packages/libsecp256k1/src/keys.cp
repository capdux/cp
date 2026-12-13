// PublicKey and SecretKey types for secp256k1.
// 1:1 port of crates.io/libsecp256k1/src/lib.rs (key types).

import {
    SecpError,
    Field,
    Scalar,
    Affine,
    Jacobian,
    ECMultContext,
    ECMultGenContext,
    TAG_PUBKEY_EVEN,
    TAG_PUBKEY_ODD,
    TAG_PUBKEY_FULL,
    TAG_PUBKEY_HYBRID_EVEN,
    TAG_PUBKEY_HYBRID_ODD,
    SECRET_KEY_SIZE,
    RAW_PUBLIC_KEY_SIZE,
    FULL_PUBLIC_KEY_SIZE,
    COMPRESSED_PUBLIC_KEY_SIZE,
} from "libsecp256k1-core";

/// Format for public key parsing.
pub enum PublicKeyFormat {
    /// Compressed public key, 33 bytes.
    Compressed,
    /// Full length public key, 65 bytes.
    Full,
    /// Raw public key, 64 bytes (unprefixed X || Y).
    Raw,
}

/// Secret key (256-bit non-zero scalar) on the secp256k1 curve.
pub struct SecretKey {
    pub scalar: Scalar,

    pub static fn default(): SecretKey {
        let sk = SecretKey { scalar: Scalar.fromInt(1) };
        return sk;
    }

    /// Parse a 32-byte big-endian secret key. Rejects zero or >= N.
    pub static fn parse(p: [SECRET_KEY_SIZE]u8): SecpError!SecretKey {
        let s = Scalar.default();
        let overflow: bool = s.setB32(p);
        if (overflow || s.isZero()) {
            return SecpError.InvalidSecretKey;
        }
        return SecretKey { scalar: s };
    }

    /// Parse a byte slice as a 32-byte secret key.
    pub static fn parseSlice(p: []const u8): SecpError!SecretKey {
        if (p.len != SECRET_KEY_SIZE) {
            return SecpError.InvalidInputLength;
        }
        let a: [SECRET_KEY_SIZE]u8 = [0; SECRET_KEY_SIZE];
        let i: usize = 0;
        while (i < SECRET_KEY_SIZE) : (i += 1) {
            a[i] = p[i];
        }
        return SecretKey.parse(a);
    }

    /// Generate a cryptographically random secret key using OS CSPRNG.
    pub static fn random(): SecretKey {
        while (true) {
            let buf: [32]u8 = [0; 32];
            std.crypto.random.bytes(&buf);
            let s = Scalar.default();
            let overflow: bool = s.setB32(buf);
            if (!overflow && !s.isZero()) {
                return SecretKey { scalar: s };
            }
        }
    }

    /// Try constructing a SecretKey from a Scalar (rejects zero).
    pub static fn tryFromScalar(s: Scalar): SecpError!SecretKey {
        if (s.isZero()) {
            return SecpError.InvalidSecretKey;
        }
        return SecretKey { scalar: s };
    }

    /// Convert to underlying Scalar.
    pub fn toScalar(): Scalar {
        return _.scalar;
    }

    /// Serialize secret key to 32 big-endian bytes.
    pub fn serialize(): [SECRET_KEY_SIZE]u8 {
        return _.scalar.b32();
    }

    /// Add `tweak` modulo N in-place. Returns error if result is zero.
    pub fn tweakAddAssign(*_, tweak: SecretKey): SecpError!void {
        _.scalar.addAssign(tweak.scalar);
        if (_.scalar.isZero()) {
            return SecpError.TweakOutOfRange;
        }
    }

    /// Multiply by `tweak` modulo N in-place. Returns error if result is zero.
    pub fn tweakMulAssign(*_, tweak: SecretKey): SecpError!void {
        _.scalar.mulAssign(tweak.scalar);
        if (_.scalar.isZero()) {
            return SecpError.TweakOutOfRange;
        }
    }

    /// Compute the modular multiplicative inverse of this secret key.
    pub fn inv(): SecretKey {
        return SecretKey { scalar: _.scalar.inv() };
    }

    /// Zeroize the secret key material in-place.
    pub fn clear(*_) {
        _.scalar.clear();
    }

    /// Return true if this secret key is zero (e.g. after `clear()`).
    pub fn isZero(): bool {
        return _.scalar.isZero();
    }

    pub fn eq(other: SecretKey): bool {
        return _.scalar.eq(other.scalar);
    }
}

/// Public key (non-infinity affine curve point) on secp256k1.
pub struct PublicKey {
    pub point: Affine,

    /// Derive a PublicKey from a SecretKey using an explicit ECMultGenContext.
    pub static fn fromSecretKeyWithContext(
        seckey: SecretKey,
        context: ECMultGenContext,
    ): PublicKey {
        let pj = Jacobian.default();
        context.ecmultGen(&pj, seckey.scalar);
        let p = Affine.default();
        p.setGej(pj);
        return PublicKey { point: p };
    }

    /// Try constructing a PublicKey from an Affine point (rejects infinity/invalid points).
    pub static fn tryFromAffine(value: Affine): SecpError!PublicKey {
        if (value.isInfinity() || !value.isValidVar()) {
            return SecpError.InvalidAffine;
        }
        return PublicKey { point: value };
    }

    /// Parse a 65-byte uncompressed or hybrid public key.
    pub static fn parse(p: [FULL_PUBLIC_KEY_SIZE]u8): SecpError!PublicKey {
        let tag: u8 = p[0];
        if (tag != TAG_PUBKEY_FULL && tag != TAG_PUBKEY_HYBRID_EVEN && tag != TAG_PUBKEY_HYBRID_ODD) {
            return SecpError.InvalidPublicKey;
        }
        let xb: [32]u8 = [0; 32];
        let yb: [32]u8 = [0; 32];
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            xb[i] = p[i + 1];
            yb[i] = p[i + 33];
        }
        let x = Field.default();
        let y = Field.default();
        if (!x.setB32(xb) || !y.setB32(yb)) {
            return SecpError.InvalidPublicKey;
        }
        let elem = Affine.default();
        elem.setXy(x, y);
        if ((tag == TAG_PUBKEY_HYBRID_EVEN || tag == TAG_PUBKEY_HYBRID_ODD) &&
            (y.isOdd() != (tag == TAG_PUBKEY_HYBRID_ODD)))
        {
            return SecpError.InvalidPublicKey;
        }
        if (elem.isInfinity() || !elem.isValidVar()) {
            return SecpError.InvalidPublicKey;
        }
        return PublicKey { point: elem };
    }

    /// Parse a 33-byte compressed public key.
    pub static fn parseCompressed(p: [COMPRESSED_PUBLIC_KEY_SIZE]u8): SecpError!PublicKey {
        let tag: u8 = p[0];
        if (tag != TAG_PUBKEY_EVEN && tag != TAG_PUBKEY_ODD) {
            return SecpError.InvalidPublicKey;
        }
        let xb: [32]u8 = [0; 32];
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            xb[i] = p[i + 1];
        }
        let x = Field.default();
        if (!x.setB32(xb)) {
            return SecpError.InvalidPublicKey;
        }
        let elem = Affine.default();
        if (!elem.setXoVar(x, tag == TAG_PUBKEY_ODD)) {
            return SecpError.InvalidPublicKey;
        }
        if (elem.isInfinity() || !elem.isValidVar()) {
            return SecpError.InvalidPublicKey;
        }
        return PublicKey { point: elem };
    }

    /// Parse a 64-byte raw public key (unprefixed X || Y).
    pub static fn parseRaw(p: [RAW_PUBLIC_KEY_SIZE]u8): SecpError!PublicKey {
        let full: [FULL_PUBLIC_KEY_SIZE]u8 = [0; FULL_PUBLIC_KEY_SIZE];
        full[0] = TAG_PUBKEY_FULL;
        let i: usize = 0;
        while (i < RAW_PUBLIC_KEY_SIZE) : (i += 1) {
            full[i + 1] = p[i];
        }
        return PublicKey.parse(full);
    }

    /// Parse a public key slice with optional expected format.
    pub static fn parseSlice(p: []const u8, format: PublicKeyFormat?): SecpError!PublicKey {
        let fmt: PublicKeyFormat = PublicKeyFormat.Full;
        if (f := format) {
            fmt = f;
        } else {
            if (p.len == COMPRESSED_PUBLIC_KEY_SIZE) {
                fmt = PublicKeyFormat.Compressed;
            } else if (p.len == FULL_PUBLIC_KEY_SIZE) {
                fmt = PublicKeyFormat.Full;
            } else if (p.len == RAW_PUBLIC_KEY_SIZE) {
                fmt = PublicKeyFormat.Raw;
            } else {
                return SecpError.InvalidInputLength;
            }
        }
        match (fmt) {
            .Compressed => {
                if (p.len != COMPRESSED_PUBLIC_KEY_SIZE) { return SecpError.InvalidInputLength; }
                let buf: [COMPRESSED_PUBLIC_KEY_SIZE]u8 = [0; COMPRESSED_PUBLIC_KEY_SIZE];
                let i: usize = 0;
                while (i < COMPRESSED_PUBLIC_KEY_SIZE) : (i += 1) { buf[i] = p[i]; }
                return PublicKey.parseCompressed(buf);
            },
            .Full => {
                if (p.len != FULL_PUBLIC_KEY_SIZE) { return SecpError.InvalidInputLength; }
                let buf: [FULL_PUBLIC_KEY_SIZE]u8 = [0; FULL_PUBLIC_KEY_SIZE];
                let i: usize = 0;
                while (i < FULL_PUBLIC_KEY_SIZE) : (i += 1) { buf[i] = p[i]; }
                return PublicKey.parse(buf);
            },
            .Raw => {
                if (p.len != RAW_PUBLIC_KEY_SIZE) { return SecpError.InvalidInputLength; }
                let buf: [RAW_PUBLIC_KEY_SIZE]u8 = [0; RAW_PUBLIC_KEY_SIZE];
                let i: usize = 0;
                while (i < RAW_PUBLIC_KEY_SIZE) : (i += 1) { buf[i] = p[i]; }
                return PublicKey.parseRaw(buf);
            },
        }
    }

    /// Serialize to 65-byte uncompressed SEC1 format (`0x04 || X || Y`).
    pub fn serialize(): [FULL_PUBLIC_KEY_SIZE]u8 {
        let x = Field { n: _.point.x.n, magnitude: _.point.x.magnitude, normalized: _.point.x.normalized };
        let y = Field { n: _.point.y.n, magnitude: _.point.y.magnitude, normalized: _.point.y.normalized };
        x.normalizeVar();
        y.normalizeVar();
        let xb = x.b32();
        let yb = y.b32();
        let ret: [FULL_PUBLIC_KEY_SIZE]u8 = [0; FULL_PUBLIC_KEY_SIZE];
        ret[0] = TAG_PUBKEY_FULL;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            ret[i + 1] = xb[i];
            ret[i + 33] = yb[i];
        }
        return ret;
    }

    /// Serialize to 33-byte compressed SEC1 format (`0x02/0x03 || X`).
    pub fn serializeCompressed(): [COMPRESSED_PUBLIC_KEY_SIZE]u8 {
        let x = Field { n: _.point.x.n, magnitude: _.point.x.magnitude, normalized: _.point.x.normalized };
        let y = Field { n: _.point.y.n, magnitude: _.point.y.magnitude, normalized: _.point.y.normalized };
        x.normalizeVar();
        y.normalizeVar();
        let xb = x.b32();
        let ret: [COMPRESSED_PUBLIC_KEY_SIZE]u8 = [0; COMPRESSED_PUBLIC_KEY_SIZE];
        ret[0] = if (y.isOdd()) { TAG_PUBKEY_ODD } else { TAG_PUBKEY_EVEN };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            ret[i + 1] = xb[i];
        }
        return ret;
    }

    /// Add `tweak * G` to this public key in-place.
    pub fn tweakAddAssignWithContext(
        *_,
        tweak: SecretKey,
        context: ECMultContext,
    ): SecpError!void {
        let pt = Jacobian.fromGe(_.point);
        let one = Scalar.fromInt(1);
        let r = Jacobian.default();
        context.ecmult(&r, pt, one, tweak.scalar);
        if (r.isInfinity()) {
            return SecpError.TweakOutOfRange;
        }
        let aff = Affine.default();
        aff.setGejVar(r);
        _.point = aff;
    }

    /// Multiply this public key by `tweak` in-place.
    pub fn tweakMulAssignWithContext(
        *_,
        tweak: SecretKey,
        context: ECMultContext,
    ): SecpError!void {
        let pt = Jacobian.fromGe(_.point);
        let zero = Scalar.fromInt(0);
        let r = Jacobian.default();
        context.ecmult(&r, pt, tweak.scalar, zero);
        if (r.isInfinity()) {
            return SecpError.TweakOutOfRange;
        }
        let aff = Affine.default();
        aff.setGejVar(r);
        _.point = aff;
    }

    /// Combine a non-empty slice of public keys by elliptic curve point addition.
    pub static fn combine(keys: []const PublicKey): SecpError!PublicKey {
        if (keys.len == 0) {
            return SecpError.InvalidPublicKey;
        }
        let qj = Jacobian.infinityPoint();
        let i: usize = 0;
        while (i < keys.len) : (i += 1) {
            qj = qj.addGeVar(keys[i].point, null);
        }
        if (qj.isInfinity()) {
            return SecpError.InvalidPublicKey;
        }
        let q = Affine.default();
        q.setGejVar(qj);
        return PublicKey { point: q };
    }

    pub fn toAffine(): Affine {
        return _.point;
    }

    pub fn eq(other: PublicKey): bool {
        return _.point.eq(other.point);
    }
}
