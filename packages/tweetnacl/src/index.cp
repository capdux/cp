// Source: npm/tweetnacl@1.0.3 (https://github.com/dchest/tweetnacl-js, Unlicense) | Upstream LOC: 1178 -> CP LOC: 1171 (99.4%)
const std = @import("std");

export {
    SIGMA,
    vn,
    crypto_verify_16,
    crypto_verify_32,
    crypto_core_salsa20,
    crypto_core_hsalsa20,
    crypto_stream_salsa20_xor,
    crypto_stream_salsa20,
    crypto_stream,
    crypto_stream_xor,
    crypto_onetimeauth,
    crypto_onetimeauth_verify,
    crypto_secretbox,
    crypto_secretbox_open,
} from "./salsa_poly.cp";

export {
    Gf,
    Point,
    PrngFn,
    GF0,
    GF1,
    D,
    L_ORDER,
    setPRNG,
    resetPRNG,
    set25519,
    car25519,
    sel25519,
    pack25519,
    unpack25519,
    neq25519,
    par25519,
    A,
    Z,
    M,
    S,
    inv25519,
    pow2523,
    crypto_scalarmult,
    crypto_scalarmult_base,
    crypto_box_keypair,
    crypto_box_beforenm,
    crypto_box_afternm,
    crypto_box_open_afternm,
    crypto_box,
    crypto_box_open,
    crypto_hash,
    addPoint,
    scalarmultPoint,
    scalarbase,
    crypto_sign_keypair,
    modL,
    crypto_sign,
    crypto_sign_open,
} from "./curve25519.cp";

import {
    vn,
    crypto_secretbox,
    crypto_secretbox_open,
} from "./salsa_poly.cp";

import {
    fillPrng,
    crypto_scalarmult,
    crypto_scalarmult_base,
    crypto_box_keypair,
    crypto_box_beforenm,
    crypto_hash,
    crypto_sign_keypair,
    crypto_sign,
    crypto_sign_open,
} from "./curve25519.cp";

// TweetNaCl length constants
export const SECRETBOX_KEY_LENGTH: usize = 32;
export const SECRETBOX_NONCE_LENGTH: usize = 24;
export const SECRETBOX_ZERO_BYTES: usize = 32;
export const SECRETBOX_OVERHEAD_LENGTH: usize = 16;

export const SCALARMULT_SCALAR_LENGTH: usize = 32;
export const SCALARMULT_GROUP_ELEMENT_LENGTH: usize = 32;

export const BOX_PUBLIC_KEY_LENGTH: usize = 32;
export const BOX_SECRET_KEY_LENGTH: usize = 32;
export const BOX_SHARED_KEY_LENGTH: usize = 32;
export const BOX_NONCE_LENGTH: usize = 24;
export const BOX_OVERHEAD_LENGTH: usize = 16;

export const SIGN_PUBLIC_KEY_LENGTH: usize = 32;
export const SIGN_SECRET_KEY_LENGTH: usize = 64;
export const SIGN_SEED_LENGTH: usize = 32;
export const SIGN_SIGNATURE_LENGTH: usize = 64;

export const HASH_LENGTH: usize = 64;

export const NaclError = error {
    BadKeySize,
    BadNonceSize,
    BadPublicKeySize,
    BadSecretKeySize,
    BadScalarSize,
    BadGroupElementSize,
    BadSeedSize,
    BadSignatureSize,
};

export struct BoxKeyPair {
    public_key: [32]u8,
    secret_key: [32]u8,
}

export struct SignKeyPair {
    public_key: [32]u8,
    secret_key: [64]u8,
}

fn checkKeyAndNonce(key: []const u8, nonce: []const u8): !void {
    if (key.len != SECRETBOX_KEY_LENGTH) return NaclError.BadKeySize;
    if (nonce.len != SECRETBOX_NONCE_LENGTH) return NaclError.BadNonceSize;
}

fn checkBoxKeys(public_key: []const u8, secret_key: []const u8): !void {
    if (public_key.len != BOX_PUBLIC_KEY_LENGTH) return NaclError.BadPublicKeySize;
    if (secret_key.len != BOX_SECRET_KEY_LENGTH) return NaclError.BadSecretKeySize;
}

/// Zeroes sensitive memory in-place.
export fn cleanup(buf: []u8) {
    @memset(buf, 0);
}

/// Returns `n` cryptographically secure random bytes.
export fn randomBytes(allocator: std.mem.Allocator, n: usize): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, n) };
    fillPrng(out);
    return out;
}

/// Fills `buf` with cryptographically secure random bytes.
export fn randomBytesInto(buf: []u8) {
    fillPrng(buf);
}

/// Encrypts and authenticates `msg` using XSalsa20-Poly1305 (`nacl.secretbox`).
export fn secretbox(allocator: std.mem.Allocator, msg: []const u8, nonce: []const u8, key: []const u8): ![]u8 {
    try checkKeyAndNonce(key, nonce);
    const padded_len = SECRETBOX_ZERO_BYTES + msg.len;
    let m = try unsafe { allocator.alloc(u8, padded_len) };
    defer {
        cleanup(m);
        unsafe { allocator.free(m); }
    }
    @memset(m[0..SECRETBOX_ZERO_BYTES], 0);
    @memcpy(m[SECRETBOX_ZERO_BYTES..], msg);

    let c = try unsafe { allocator.alloc(u8, padded_len) };
    defer { unsafe { allocator.free(c); } }
    @memset(c, 0);

    * = crypto_secretbox(c, m, padded_len, nonce, key);
    return try unsafe { allocator.dupe(u8, c[SECRETBOX_OVERHEAD_LENGTH..]) };
}

/// Authenticates and decrypts `box_data` using XSalsa20-Poly1305 (`nacl.secretbox.open`).
/// Returns `null` if authentication fails or the box is truncated.
export fn secretboxOpen(allocator: std.mem.Allocator, box_data: []const u8, nonce: []const u8, key: []const u8): !([]u8)? {
    try checkKeyAndNonce(key, nonce);
    const padded_len = SECRETBOX_OVERHEAD_LENGTH + box_data.len;
    if (padded_len < 32) return null;

    let c = try unsafe { allocator.alloc(u8, padded_len) };
    defer { unsafe { allocator.free(c); } }
    @memset(c[0..SECRETBOX_OVERHEAD_LENGTH], 0);
    @memcpy(c[SECRETBOX_OVERHEAD_LENGTH..], box_data);

    let m = try unsafe { allocator.alloc(u8, padded_len) };
    defer {
        cleanup(m);
        unsafe { allocator.free(m); }
    }
    @memset(m, 0);

    if (crypto_secretbox_open(m, c, padded_len, nonce, key) != 0) {
        return null;
    }
    return try unsafe { allocator.dupe(u8, m[SECRETBOX_ZERO_BYTES..]) };
}

/// Curve25519 scalar multiplication `n * p` (`nacl.scalarMult`).
export fn scalarMult(n: []const u8, p: []const u8): ![32]u8 {
    if (n.len != SCALARMULT_SCALAR_LENGTH) return NaclError.BadScalarSize;
    if (p.len != SCALARMULT_GROUP_ELEMENT_LENGTH) return NaclError.BadGroupElementSize;
    let q: [32]u8 = [0; 32];
    * = crypto_scalarmult(&q, n, p);
    return q;
}

/// Curve25519 scalar multiplication with base point 9 (`nacl.scalarMult.base`).
export fn scalarMultBase(n: []const u8): ![32]u8 {
    if (n.len != SCALARMULT_SCALAR_LENGTH) return NaclError.BadScalarSize;
    let q: [32]u8 = [0; 32];
    * = crypto_scalarmult_base(&q, n);
    return q;
}

/// Computes Curve25519-HSalsa20 shared key (`nacl.box.before`).
export fn boxBefore(public_key: []const u8, secret_key: []const u8): ![32]u8 {
    try checkBoxKeys(public_key, secret_key);
    let k: [32]u8 = [0; 32];
    * = crypto_box_beforenm(&k, public_key, secret_key);
    return k;
}

/// Encrypts `msg` using a precomputed shared key (`nacl.box.after`).
export fn boxAfter(allocator: std.mem.Allocator, msg: []const u8, nonce: []const u8, shared_key: []const u8): ![]u8 {
    return try secretbox(allocator, msg, nonce, shared_key);
}

/// Public-key authenticated encryption (`nacl.box`).
export fn box(allocator: std.mem.Allocator, msg: []const u8, nonce: []const u8, public_key: []const u8, secret_key: []const u8): ![]u8 {
    let k = try boxBefore(public_key, secret_key);
    defer cleanup(&k);
    return try secretbox(allocator, msg, nonce, &k);
}

/// Decrypts `box_data` using a precomputed shared key (`nacl.box.open.after`).
export fn boxOpenAfter(allocator: std.mem.Allocator, box_data: []const u8, nonce: []const u8, shared_key: []const u8): !([]u8)? {
    return try secretboxOpen(allocator, box_data, nonce, shared_key);
}

/// Public-key authenticated decryption (`nacl.box.open`).
export fn boxOpen(allocator: std.mem.Allocator, box_data: []const u8, nonce: []const u8, public_key: []const u8, secret_key: []const u8): !([]u8)? {
    let k = try boxBefore(public_key, secret_key);
    defer cleanup(&k);
    return try secretboxOpen(allocator, box_data, nonce, &k);
}

/// Generates a random Curve25519 box keypair (`nacl.box.keyPair`).
export fn boxKeyPair(): BoxKeyPair {
    let kp = BoxKeyPair {
        public_key: [0; 32],
        secret_key: [0; 32],
    };
    * = crypto_box_keypair(&kp.public_key, &kp.secret_key);
    return kp;
}

/// Derives a Curve25519 box keypair from an existing 32-byte secret key (`nacl.box.keyPair.fromSecretKey`).
export fn boxKeyPairFromSecretKey(secret_key: []const u8): !BoxKeyPair {
    if (secret_key.len != BOX_SECRET_KEY_LENGTH) return NaclError.BadSecretKeySize;
    let kp = BoxKeyPair {
        public_key: [0; 32],
        secret_key: [0; 32],
    };
    @memcpy(&kp.secret_key, secret_key);
    * = crypto_scalarmult_base(&kp.public_key, &kp.secret_key);
    return kp;
}

/// Signs `msg` with Ed25519 and returns `[signature || msg]` (`nacl.sign`).
export fn sign(allocator: std.mem.Allocator, msg: []const u8, secret_key: []const u8): ![]u8 {
    if (secret_key.len != SIGN_SECRET_KEY_LENGTH) return NaclError.BadSecretKeySize;
    let signed_msg = try unsafe { allocator.alloc(u8, SIGN_SIGNATURE_LENGTH + msg.len) };
    * = crypto_sign(signed_msg, msg, secret_key);
    return signed_msg;
}

/// Verifies `signed_msg` and returns the original message, or `null` if invalid (`nacl.sign.open`).
export fn signOpen(allocator: std.mem.Allocator, signed_msg: []const u8, public_key: []const u8): !([]u8)? {
    if (public_key.len != SIGN_PUBLIC_KEY_LENGTH) return NaclError.BadPublicKeySize;
    let tmp = try unsafe { allocator.alloc(u8, signed_msg.len) };
    defer { unsafe { allocator.free(tmp); } }
    const mlen = crypto_sign_open(tmp, signed_msg, public_key);
    if (mlen < 0) return null;
    const out_len: usize = @intCast(mlen);
    return try unsafe { allocator.dupe(u8, tmp[0..out_len]) };
}

/// Computes a 64-byte detached Ed25519 signature (`nacl.sign.detached`).
export fn signDetached(allocator: std.mem.Allocator, msg: []const u8, secret_key: []const u8): ![64]u8 {
    const signed_msg = try sign(allocator, msg, secret_key);
    defer { unsafe { allocator.free(signed_msg); } }
    let sig: [64]u8 = [0; 64];
    @memcpy(&sig, signed_msg[0..64]);
    return sig;
}

/// Verifies a 64-byte detached Ed25519 signature (`nacl.sign.detached.verify`).
export fn signDetachedVerify(allocator: std.mem.Allocator, msg: []const u8, sig: []const u8, public_key: []const u8): !bool {
    if (sig.len != SIGN_SIGNATURE_LENGTH) return NaclError.BadSignatureSize;
    if (public_key.len != SIGN_PUBLIC_KEY_LENGTH) return NaclError.BadPublicKeySize;
    const total = SIGN_SIGNATURE_LENGTH + msg.len;
    let sm = try unsafe { allocator.alloc(u8, total) };
    defer { unsafe { allocator.free(sm); } }
    let m = try unsafe { allocator.alloc(u8, total) };
    defer { unsafe { allocator.free(m); } }
    @memcpy(sm[0..64], sig);
    @memcpy(sm[64..], msg);
    return crypto_sign_open(m, sm, public_key) >= 0;
}

/// Generates a random Ed25519 signing keypair (`nacl.sign.keyPair`).
export fn signKeyPair(): SignKeyPair {
    let kp = SignKeyPair {
        public_key: [0; 32],
        secret_key: [0; 64],
    };
    * = crypto_sign_keypair(&kp.public_key, &kp.secret_key, false);
    return kp;
}

/// Constructs an Ed25519 signing keypair from an existing 64-byte secret key (`nacl.sign.keyPair.fromSecretKey`).
export fn signKeyPairFromSecretKey(secret_key: []const u8): !SignKeyPair {
    if (secret_key.len != SIGN_SECRET_KEY_LENGTH) return NaclError.BadSecretKeySize;
    let kp = SignKeyPair {
        public_key: [0; 32],
        secret_key: [0; 64],
    };
    @memcpy(&kp.secret_key, secret_key);
    @memcpy(&kp.public_key, secret_key[32..64]);
    return kp;
}

/// Deterministically derives an Ed25519 signing keypair from a 32-byte seed (`nacl.sign.keyPair.fromSeed`).
export fn signKeyPairFromSeed(seed: []const u8): !SignKeyPair {
    if (seed.len != SIGN_SEED_LENGTH) return NaclError.BadSeedSize;
    let kp = SignKeyPair {
        public_key: [0; 32],
        secret_key: [0; 64],
    };
    @memcpy(kp.secret_key[0..32], seed);
    * = crypto_sign_keypair(&kp.public_key, &kp.secret_key, true);
    return kp;
}

/// Computes the 64-byte SHA-512 hash of `msg` (`nacl.hash`).
export fn hash(msg: []const u8): [64]u8 {
    let out: [64]u8 = [0; 64];
    * = crypto_hash(&out, msg);
    return out;
}

/// Constant-time equality comparison (`nacl.verify`).
/// Zero-length slices are considered NOT equal per TweetNaCl specification.
export fn verify(x: []const u8, y: []const u8): bool {
    if (x.len == 0 || y.len == 0) return false;
    if (x.len != y.len) return false;
    return vn(x, 0, y, 0, x.len) == 0;
}
