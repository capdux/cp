// Source: crates.io/nkeys@0.6.0 (https://github.com/wasmcloud/nkeys, Apache-2.0) | Upstream LOC: 1035 -> CP LOC: 876 (84.6%)
//
// NATS NKey Ed25519 signing and X25519 Curve keypair library.
// Ported from Rust `nkeys` v0.6.0 (`src/lib.rs`, `src/error.rs`, `src/crc.rs`, `src/xkeys.rs`).
// Reuses `cap:crypto` (Ed25519KeyPair, X25519KeyPair, crc16Xmodem, fillRandom, aeadSecureZero)
// and `data-encoding` (strict RFC 4648 Base32 without padding).

const std = @import("std");
import { Ed25519KeyPair, fillRandom, aeadSecureZero } from "cap:crypto";

export {
    NKeyError,
    ErrorKind,
    ErrorInfo,
    errorDescription,
} from "./error.cp";

export {
    crc16,
    validChecksum,
    crc16LeBytes,
    appendCrcInPlace,
    extractCrc,
    verifyAndStripCrc,
} from "./crc.cp";

export {
    ENCODED_SEED_LENGTH,
    ENCODED_PUBKEY_LENGTH,
    SIGNATURE_LENGTH,
    PREFIX_BYTE_SEED,
    PREFIX_BYTE_PRIVATE,
    PREFIX_BYTE_SERVER,
    PREFIX_BYTE_CLUSTER,
    PREFIX_BYTE_OPERATOR,
    PREFIX_BYTE_MODULE,
    PREFIX_BYTE_ACCOUNT,
    PREFIX_BYTE_USER,
    PREFIX_BYTE_SERVICE,
    PREFIX_BYTE_CURVE,
    PREFIX_BYTE_UNKNOWN,
    PUBLIC_KEY_PREFIXES,
    KeyPairType,
    DecodedKey,
    validPublicKeyPrefix,
    decodeRawBuf,
    encodePrefixBuf,
    encodePublicKeyBuf,
    encodeSeedBuf,
    encode,
    encodeSeed,
    fromPublicKey,
    decodeSeed,
} from "./codec.cp";

export {
    XKEY_VERSION_V1,
    XKEY_NONCE_LENGTH,
    XKEY_TAG_LENGTH,
    XKey,
} from "./xkeys.cp";

import { NKeyError } from "./error.cp";
import {
    ENCODED_SEED_LENGTH,
    ENCODED_PUBKEY_LENGTH,
    SIGNATURE_LENGTH,
    PREFIX_BYTE_CURVE,
    KeyPairType,
    validPublicKeyPrefix,
    encodePublicKeyBuf,
    encodeSeedBuf,
    fromPublicKey as decodePublicKey,
    decodeSeed,
} from "./codec.cp";

/// Reject known small-order Ed25519 points (all-zero, identity, and 8-torsion subgroup)
/// matching `ed25519_dalek::VerifyingKey::is_weak`.
fn isWeakEd25519PublicKey(pk_bytes: [32]u8): bool {
    const pk = std.crypto.sign.Ed25519.PublicKey.fromBytes(pk_bytes) catch return true;
    const point = std.crypto.ecc.Edwards25519.fromBytes(pk.bytes) catch return true;
    point.rejectLowOrder() catch return true;
    return false;
}

/// Main interface for NATS NKey Ed25519 signing/verifying key pairs.
pub struct KeyPair {
    kp_type: KeyPairType;
    sk: ([32]u8)?;
    ed_kp: Ed25519KeyPair?;
    pk: [32]u8;

    /// Create a new Ed25519 key pair of the given type (rejects `KeyPairType.Curve`; use `XKey`).
    pub static fn init(kp_type: KeyPairType): NKeyError!KeyPair {
        let raw_seed: [32]u8 = undefined;
        fillRandom(&raw_seed);
        return KeyPair.newFromRaw(kp_type, raw_seed);
    }

    /// Create a new Ed25519 key pair from 32 pre-existing random seed bytes.
    pub static fn newFromRaw(kp_type: KeyPairType, random_bytes: [32]u8): NKeyError!KeyPair {
        if (kp_type == .Curve) return NKeyError.IncorrectKeyType;
        return KeyPair.ed25519FromRaw(kp_type, random_bytes);
    }

    static fn ed25519FromRaw(kp_type: KeyPairType, random_bytes: [32]u8): KeyPair {
        const kp = Ed25519KeyPair.fromSeed(random_bytes[0..32]).?;
        return KeyPair {
            kp_type: kp_type,
            sk: random_bytes,
            ed_kp: kp,
            pk: kp.public_key,
        };
    }

    /// Create a new User key pair (`U` prefix).
    pub static fn newUser(): KeyPair {
        let raw_seed: [32]u8 = undefined;
        fillRandom(&raw_seed);
        return KeyPair.ed25519FromRaw(.User, raw_seed);
    }

    /// Create a new Account key pair (`A` prefix).
    pub static fn newAccount(): KeyPair {
        let raw_seed: [32]u8 = undefined;
        fillRandom(&raw_seed);
        return KeyPair.ed25519FromRaw(.Account, raw_seed);
    }

    /// Create a new Operator key pair (`O` prefix).
    pub static fn newOperator(): KeyPair {
        let raw_seed: [32]u8 = undefined;
        fillRandom(&raw_seed);
        return KeyPair.ed25519FromRaw(.Operator, raw_seed);
    }

    /// Create a new Cluster key pair (`C` prefix).
    pub static fn newCluster(): KeyPair {
        let raw_seed: [32]u8 = undefined;
        fillRandom(&raw_seed);
        return KeyPair.ed25519FromRaw(.Cluster, raw_seed);
    }

    /// Create a new Server key pair (`N` prefix).
    pub static fn newServer(): KeyPair {
        let raw_seed: [32]u8 = undefined;
        fillRandom(&raw_seed);
        return KeyPair.ed25519FromRaw(.Server, raw_seed);
    }

    /// Create a new Module key pair (`M` prefix).
    pub static fn newModule(): KeyPair {
        let raw_seed: [32]u8 = undefined;
        fillRandom(&raw_seed);
        return KeyPair.ed25519FromRaw(.Module, raw_seed);
    }

    /// Create a new Service key pair (`V` prefix).
    pub static fn newService(): KeyPair {
        let raw_seed: [32]u8 = undefined;
        fillRandom(&raw_seed);
        return KeyPair.ed25519FromRaw(.Service, raw_seed);
    }

    /// Create a public-only key pair from an encoded NKey public key string.
    /// Rejects Curve (`X`) public keys with `NKeyError.IncorrectKeyType` and weak/small-order keys with `NKeyError.VerifyError`.
    pub static fn fromPublicKey(source: []const u8): NKeyError!KeyPair {
        const decoded = try decodePublicKey(source);
        if (decoded.prefix == PREFIX_BYTE_CURVE) {
            return NKeyError.IncorrectKeyType;
        }
        if (isWeakEd25519PublicKey(decoded.key)) {
            return NKeyError.VerifyError;
        }
        return KeyPair {
            kp_type: KeyPairType.fromPrefixByte(decoded.prefix),
            sk: null,
            ed_kp: null,
            pk: decoded.key,
        };
    }

    /// Create a full signing/verifying key pair from an encoded `S...` seed string.
    /// Rejects Curve (`SX`) seeds with `NKeyError.IncorrectKeyType`.
    pub static fn fromSeed(source: []const u8): NKeyError!KeyPair {
        const decoded = try decodeSeed(source);
        if (!validPublicKeyPrefix(decoded.prefix)) {
            return NKeyError.InvalidPrefix;
        }
        if (decoded.prefix == PREFIX_BYTE_CURVE) {
            return NKeyError.IncorrectKeyType;
        }
        return KeyPair.ed25519FromRaw(KeyPairType.fromPrefixByte(decoded.prefix), decoded.key);
    }

    /// Return the encoded 56-byte public key in a fixed stack array.
    pub fn publicKeyBuf(): [ENCODED_PUBKEY_LENGTH]u8 {
        return encodePublicKeyBuf(_.kp_type, _.pk);
    }

    /// Return the encoded public key as an allocated slice (caller owns memory).
    pub fn publicKey(alloc: std.mem.Allocator): NKeyError![]u8 {
        const buf = _.publicKeyBuf();
        return unsafe { alloc.dupe(u8, buf[0..]) } catch return NKeyError.OutOfMemory;
    }

    /// Return the encoded 58-byte seed in a fixed stack array (fails with `IncorrectKeyType` on public-only keys).
    pub fn seedBuf(): NKeyError![ENCODED_SEED_LENGTH]u8 {
        const raw_sk = _.sk orelse return NKeyError.IncorrectKeyType;
        return encodeSeedBuf(_.kp_type, raw_sk);
    }

    /// Return the encoded seed as an allocated slice (caller owns memory).
    pub fn seed(alloc: std.mem.Allocator): NKeyError![]u8 {
        const buf = try _.seedBuf();
        return unsafe { alloc.dupe(u8, buf[0..]) } catch return NKeyError.OutOfMemory;
    }

    /// Sign `input` with this key pair's Ed25519 signing key, returning a 64-byte signature.
    pub fn sign(input: []const u8): NKeyError![SIGNATURE_LENGTH]u8 {
        const kp = _.ed_kp orelse return NKeyError.SignatureError;
        return kp.sign(input);
    }

    /// Sign `input` and return the 64-byte signature as an allocated slice.
    pub fn signAlloc(alloc: std.mem.Allocator, input: []const u8): NKeyError![]u8 {
        const sig = try _.sign(input);
        return unsafe { alloc.dupe(u8, sig[0..]) } catch return NKeyError.OutOfMemory;
    }

    /// Strictly verify an Ed25519 signature over `input` (rejects malleable signatures and small-order keys).
    pub fn verify(input: []const u8, sig: []const u8): NKeyError!void {
        if (sig.len != SIGNATURE_LENGTH) return NKeyError.InvalidSignatureLength;
        if (!Ed25519KeyPair.verifyStrict(sig, input, _.pk[0..])) {
            return NKeyError.VerifyError;
        }
    }

    /// Return the `KeyPairType` of this key pair.
    pub fn keyPairType(): KeyPairType {
        return _.kp_type;
    }

    /// Return `true` if this key pair has a private seed (can sign).
    pub fn hasSeed(): bool {
        return _.sk != null;
    }

    /// Return the raw 32-byte Ed25519 public key.
    pub fn rawPublicKey(): [32]u8 {
        return _.pk;
    }

    /// Securely wipe private seed and signing key bytes from memory.
    pub fn zeroize(*_) {
        if (raw_sk := _.sk) {
            let tmp = raw_sk;
            aeadSecureZero(tmp[0..]);
            _.sk = null;
        }
        if (kp := _.ed_kp) {
            let tmp_sk = kp.secret_key;
            aeadSecureZero(tmp_sk[0..]);
            _.ed_kp = null;
        }
    }
}
