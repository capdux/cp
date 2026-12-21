// X25519 Curve keypair & NaCl Box seal/open (ported from crates.io/nkeys@0.6.0 src/xkeys.rs)
const std = @import("std");
import { X25519KeyPair, fillRandom, aeadSecureZero } from "cap:crypto";
import { NKeyError } from "./error.cp";
import {
    KeyPairType,
    PREFIX_BYTE_CURVE,
    PREFIX_BYTE_PRIVATE,
    ENCODED_SEED_LENGTH,
    ENCODED_PUBKEY_LENGTH,
    decodeRawBuf,
    decodeSeed,
    encodeSeedBuf,
    encodePublicKeyBuf,
    encodePrefixBuf,
} from "./codec.cp";

/// Wire-format version prefix for sealed XKey payloads (`"xkv1"`).
pub const XKEY_VERSION_V1: []const u8 = "xkv1";
/// XSalsa20-Poly1305 (NaCl Box) nonce length in bytes.
pub const XKEY_NONCE_LENGTH: usize = std.crypto.nacl.Box.nonce_length;
/// XSalsa20-Poly1305 (NaCl Box) authentication tag length in bytes.
pub const XKEY_TAG_LENGTH: usize = std.crypto.nacl.Box.tag_length;

/// NATS XKey (Curve25519 / X25519) key pair supporting Base32+CRC16 encoding
/// and NaCl `crypto_box` (`XSalsa20-Poly1305`) `seal` / `open` with `"xkv1"` framing.
pub struct XKey {
    public_bytes: [32]u8;
    secret_bytes: ([32]u8)?;

    /// Generate a new random X25519 curve key pair using the OS CSPRNG.
    pub static fn init(): XKey {
        let raw: [32]u8 = undefined;
        fillRandom(&raw);
        return XKey.newFromRaw(raw);
    }

    /// Construct a new XKey pair from 32 pre-existing random secret key bytes.
    pub static fn newFromRaw(random_bytes: [32]u8): XKey {
        const kp = X25519KeyPair.fromSecret(random_bytes[0..32]).?;
        return XKey {
            public_bytes: kp.public_key,
            secret_bytes: kp.secret_key,
        };
    }

    /// Construct a public-only XKey from an encoded `X...` public key string.
    pub static fn fromPublicKey(source: []const u8): NKeyError!XKey {
        if (source.len != ENCODED_PUBKEY_LENGTH) return NKeyError.InvalidKeyLength;
        let raw_buf: [64]u8 = undefined;
        const raw = try decodeRawBuf(source, &raw_buf);
        if (raw.len != 33) return NKeyError.InvalidKeyLength;
        if (raw[0] != PREFIX_BYTE_CURVE) return NKeyError.InvalidPrefix;
        let pk: [32]u8 = undefined;
        @memcpy(&pk, raw[1..33]);
        return XKey {
            public_bytes: pk,
            secret_bytes: null,
        };
    }

    /// Construct a full XKey pair from an encoded `SX...` seed string.
    pub static fn fromSeed(source: []const u8): NKeyError!XKey {
        const decoded = try decodeSeed(source);
        if (decoded.prefix != PREFIX_BYTE_CURVE) {
            return NKeyError.InvalidPrefix;
        }
        return XKey.newFromRaw(decoded.key);
    }

    /// Return the raw 32-byte X25519 public key.
    pub fn rawPublicKey(): [32]u8 {
        return _.public_bytes;
    }

    /// Return `true` if this XKey holds a private seed (can `seal` / `open` / export `seed`).
    pub fn hasSecret(): bool {
        return _.secret_bytes != null;
    }

    /// Return the encoded 56-byte `X...` public key in a fixed stack array.
    pub fn publicKeyBuf(): [ENCODED_PUBKEY_LENGTH]u8 {
        return encodePublicKeyBuf(.Curve, _.public_bytes);
    }

    /// Return the encoded `X...` public key as an allocated slice (caller owns memory).
    pub fn publicKey(alloc: std.mem.Allocator): NKeyError![]u8 {
        const buf = _.publicKeyBuf();
        return unsafe { alloc.dupe(u8, buf[0..]) } catch return NKeyError.OutOfMemory;
    }

    /// Return the encoded 58-byte `SX...` seed in a fixed stack array.
    pub fn seedBuf(): NKeyError![ENCODED_SEED_LENGTH]u8 {
        const sec = _.secret_bytes orelse return NKeyError.IncorrectKeyType;
        return encodeSeedBuf(.Curve, sec);
    }

    /// Return the encoded `SX...` seed as an allocated slice (caller owns memory).
    pub fn seed(alloc: std.mem.Allocator): NKeyError![]u8 {
        const buf = try _.seedBuf();
        return unsafe { alloc.dupe(u8, buf[0..]) } catch return NKeyError.OutOfMemory;
    }

    /// Return the encoded 56-byte `P...` private key in a fixed stack array.
    pub fn privateKeyBuf(): NKeyError![ENCODED_PUBKEY_LENGTH]u8 {
        const sec = _.secret_bytes orelse return NKeyError.IncorrectKeyType;
        let out: [ENCODED_PUBKEY_LENGTH]u8 = undefined;
        const prefix: [1]u8 = [PREFIX_BYTE_PRIVATE];
        const written = encodePrefixBuf(prefix[0..], sec[0..], &out);
        if (written != ENCODED_PUBKEY_LENGTH) return NKeyError.CodecFailure;
        return out;
    }

    /// Return the encoded `P...` private key as an allocated slice (caller owns memory).
    pub fn privateKey(alloc: std.mem.Allocator): NKeyError![]u8 {
        const buf = try _.privateKeyBuf();
        return unsafe { alloc.dupe(u8, buf[0..]) } catch return NKeyError.OutOfMemory;
    }

    /// Always returns `KeyPairType.Curve`.
    pub fn keyPairType(): KeyPairType {
        return .Curve;
    }

    /// Seal `plaintext` for `recipient` using a fresh CSPRNG 24-byte nonce (`"xkv1" || nonce || box`).
    pub fn seal(alloc: std.mem.Allocator, plaintext: []const u8, recipient: XKey): NKeyError![]u8 {
        let nonce: [XKEY_NONCE_LENGTH]u8 = undefined;
        fillRandom(&nonce);
        return _.sealWithNonce(alloc, plaintext, recipient, nonce);
    }

    /// Seal `plaintext` for `recipient` using an explicit 24-byte nonce (`"xkv1" || nonce || box`).
    pub fn sealWithNonce(
        alloc: std.mem.Allocator,
        plaintext: []const u8,
        recipient: XKey,
        nonce: [XKEY_NONCE_LENGTH]u8,
    ): NKeyError![]u8 {
        const sec = _.secret_bytes orelse return NKeyError.SignatureError;
        const total_len = XKEY_VERSION_V1.len + XKEY_NONCE_LENGTH + XKEY_TAG_LENGTH + plaintext.len;
        let out = unsafe { alloc.alloc(u8, total_len) } catch return NKeyError.OutOfMemory;
        errdefer { unsafe { alloc.free(out); } }

        @memcpy(out[0..XKEY_VERSION_V1.len], XKEY_VERSION_V1);
        const nonce_start = XKEY_VERSION_V1.len;
        const ct_start = nonce_start + XKEY_NONCE_LENGTH;
        @memcpy(out[nonce_start..ct_start], nonce[0..]);

        std.crypto.nacl.Box.seal(
            out[ct_start..],
            plaintext,
            nonce,
            recipient.public_bytes,
            sec,
        ) catch return NKeyError.SignatureError;

        return out;
    }

    /// Open and authenticate an `"xkv1"`-framed NaCl Box ciphertext sent by `sender`.
    pub fn open(alloc: std.mem.Allocator, input: []const u8, sender: XKey): NKeyError![]u8 {
        const sec = _.secret_bytes orelse return NKeyError.SignatureError;
        const header_len = XKEY_VERSION_V1.len + XKEY_NONCE_LENGTH;
        if (input.len <= header_len + XKEY_TAG_LENGTH) {
            return NKeyError.InvalidPayload;
        }
        if (!std.mem.eql(u8, input[0..XKEY_VERSION_V1.len], XKEY_VERSION_V1)) {
            return NKeyError.InvalidPrefix;
        }

        let nonce: [XKEY_NONCE_LENGTH]u8 = undefined;
        @memcpy(&nonce, input[XKEY_VERSION_V1.len..header_len]);
        const ct = input[header_len..];
        const pt_len = ct.len - XKEY_TAG_LENGTH;

        let out = unsafe { alloc.alloc(u8, pt_len) } catch return NKeyError.OutOfMemory;
        errdefer { unsafe { alloc.free(out); } }

        std.crypto.nacl.Box.open(
            out,
            ct,
            nonce,
            sender.public_bytes,
            sec,
        ) catch {
            unsafe { alloc.free(out); }
            return NKeyError.InvalidPayload;
        };

        return out;
    }

    /// Securely wipe the secret key bytes from memory.
    pub fn zeroize(*_) {
        if (sec := _.secret_bytes) {
            let tmp = sec;
            aeadSecureZero(tmp[0..]);
            _.secret_bytes = null;
        }
    }
}
