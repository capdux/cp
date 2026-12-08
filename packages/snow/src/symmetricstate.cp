// SymmetricState implementation for the Noise Protocol Framework (spec §5.2).
// Ported 1:1 from `snow/src/symmetricstate.rs`.

const std = @import("std");
import { CIPHERKEYLEN, MAXHASHLEN } from "./constants.cp";
import { CipherState } from "./cipherstate.cp";
import { HashImpl } from "./crypto.cp";
import { SnowError, SizeResult } from "./error.cp";
import { copySlices, zeroize } from "./utils.cp";

/// Plain-old-data snapshot of the symmetric handshake transcript (`h`, `ck`, `has_key`, `cipher_key`).
pub struct SymmetricStateData {
    pub h: [MAXHASHLEN]u8 = [0; MAXHASHLEN],
    pub ck: [MAXHASHLEN]u8 = [0; MAXHASHLEN],
    pub has_key: bool = false,
    pub cipher_key: [CIPHERKEYLEN]u8 = [0; CIPHERKEYLEN],

    pub static fn default(): SymmetricStateData {
        return SymmetricStateData {
            h: [0; MAXHASHLEN],
            ck: [0; MAXHASHLEN],
            has_key: false,
            cipher_key: [0; CIPHERKEYLEN],
        };
    }

    pub fn clear(*_) {
        zeroize(&_.h);
        zeroize(&_.ck);
        zeroize(&_.cipher_key);
        _.has_key = false;
    }
}

/// Checkpoint of `SymmetricState` allowing atomic rollback on failed handshake read/write.
pub struct SymmetricStateCheckpoint {
    pub inner: SymmetricStateData = SymmetricStateData.default(),
    pub cipher_n: u64 = 0,
}

/// Noise Protocol Framework `SymmetricState` object (spec §5.2).
///
/// Manages the handshake hash `h`, chaining key `ck`, and handshake `CipherState`.
pub struct SymmetricState {
    pub cipherstate: CipherState = CipherState {},
    pub hasher: HashImpl = HashImpl {},
    pub inner: SymmetricStateData = SymmetricStateData.default(),

    /// Create a fresh `SymmetricState` wrapping `cipherstate` and `hasher`.
    pub static fn new(cipherstate: CipherState, hasher: HashImpl): SymmetricState {
        return SymmetricState {
            cipherstate: cipherstate,
            hasher: hasher,
            inner: SymmetricStateData.default(),
        };
    }

    /// Initialize `h` and `ck` from the protocol name string (Noise spec §5.2 `InitializeSymmetric`).
    ///
    /// If `handshake_name.len <= HASHLEN`, `h` is zero-padded `handshake_name`.
    /// Otherwise `h = HASH(handshake_name)`. `ck` is set equal to `h`.
    pub fn initialize(*_, handshake_name: []const u8) {
        @memset(&_.inner.h, 0);
        @memset(&_.inner.ck, 0);
        const hash_len = _.hasher.hashLen();
        if (handshake_name.len <= hash_len) {
            copySlices(handshake_name, &_.inner.h);
        } else {
            _.hasher.reset();
            _.hasher.input(handshake_name);
            _.hasher.result(_.inner.h[0..hash_len]);
        }
        copySlices(_.inner.h[0..hash_len], _.inner.ck[0..hash_len]);
        _.inner.has_key = false;
        _.cipherstate.has_key = false;
        _.cipherstate.n = 0;
    }

    /// Mix key material into the chaining key and derive a new handshake cipher key
    /// (Noise spec §5.2 `MixKey`).
    pub fn mixKey(*_, data: []const u8) {
        const hash_len = _.hasher.hashLen();
        let out0: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        let out1: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        let unused: [MAXHASHLEN]u8 = [0; MAXHASHLEN];

        _.hasher.hkdf(
            _.inner.ck[0..hash_len],
            data,
            2,
            out0[0..hash_len],
            out1[0..hash_len],
            unused[0..hash_len],
        );

        let cipher_key: [CIPHERKEYLEN]u8 = [0; CIPHERKEYLEN];
        @memcpy(&cipher_key, out1[0..CIPHERKEYLEN]);

        _.inner.ck = out0;
        _.cipherstate.set(&cipher_key, 0);
        _.inner.cipher_key = cipher_key;
        _.inner.has_key = true;

        zeroize(&out0);
        zeroize(&out1);
        zeroize(&cipher_key);
    }

    /// Mix arbitrary data into the handshake hash `h = HASH(h || data)` (Noise spec §5.2 `MixHash`).
    pub fn mixHash(*_, data: []const u8) {
        const hash_len = _.hasher.hashLen();
        _.hasher.reset();
        _.hasher.input(_.inner.h[0..hash_len]);
        _.hasher.input(data);
        _.hasher.result(_.inner.h[0..hash_len]);
    }

    /// Mix a pre-shared key into both the chaining key, handshake hash, and cipher key
    /// (Noise spec §9.2 `MixKeyAndHash`).
    pub fn mixKeyAndHash(*_, data: []const u8) {
        const hash_len = _.hasher.hashLen();
        let out0: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        let out1: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        let out2: [MAXHASHLEN]u8 = [0; MAXHASHLEN];

        _.hasher.hkdf(
            _.inner.ck[0..hash_len],
            data,
            3,
            out0[0..hash_len],
            out1[0..hash_len],
            out2[0..hash_len],
        );

        _.inner.ck = out0;
        _.mixHash(out1[0..hash_len]);

        let cipher_key: [CIPHERKEYLEN]u8 = [0; CIPHERKEYLEN];
        @memcpy(&cipher_key, out2[0..CIPHERKEYLEN]);
        _.cipherstate.set(&cipher_key, 0);
        _.inner.cipher_key = cipher_key;
        _.inner.has_key = true;

        zeroize(&out0);
        zeroize(&out1);
        zeroize(&out2);
        zeroize(&cipher_key);
    }

    /// Return `true` if a symmetric encryption key has been mixed into the handshake state.
    pub fn hasKey(): bool {
        return _.inner.has_key;
    }

    /// Encrypt `plaintext` (or copy verbatim if no key has been mixed yet) and mix the resulting
    /// bytes into `h` (Noise spec §5.2 `EncryptAndHash`).
    pub fn encryptAndMixHash(*_, plaintext: []const u8, out: []u8): SizeResult {
        const hash_len = _.hasher.hashLen();
        let output_len: usize = 0;
        if (_.inner.has_key) {
            const res = _.cipherstate.encryptAd(_.inner.h[0..hash_len], plaintext, out);
            if (res.isErr()) return res;
            output_len = res.value;
        } else {
            if (out.len < plaintext.len) {
                return SizeResult.fail(SnowError.input());
            }
            copySlices(plaintext, out);
            output_len = plaintext.len;
        }
        _.mixHash(out[0..output_len]);
        return SizeResult.ok(output_len);
    }

    /// Decrypt `data` (or copy verbatim if no key has been mixed yet) and mix the input `data`
    /// into `h` (Noise spec §5.2 `DecryptAndHash`).
    pub fn decryptAndMixHash(*_, data: []const u8, out: []u8): SizeResult {
        const hash_len = _.hasher.hashLen();
        let payload_len: usize = 0;
        if (_.inner.has_key) {
            const res = _.cipherstate.decryptAd(_.inner.h[0..hash_len], data, out);
            if (res.isErr()) return res;
            payload_len = res.value;
        } else {
            if (out.len < data.len) {
                return SizeResult.fail(SnowError.decrypt());
            }
            copySlices(data, out);
            payload_len = data.len;
        }
        _.mixHash(data);
        return SizeResult.ok(payload_len);
    }

    /// Derive the two transport `CipherState` keys from `ck` (Noise spec §5.2 `Split`).
    pub fn split(*_, child1: *CipherState, child2: *CipherState) {
        let out0: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        let out1: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        _.splitRaw(&out0, &out1);

        let key1: [CIPHERKEYLEN]u8 = [0; CIPHERKEYLEN];
        let key2: [CIPHERKEYLEN]u8 = [0; CIPHERKEYLEN];
        @memcpy(&key1, out0[0..CIPHERKEYLEN]);
        @memcpy(&key2, out1[0..CIPHERKEYLEN]);

        child1.set(&key1, 0);
        child2.set(&key2, 0);

        zeroize(&out0);
        zeroize(&out1);
        zeroize(&key1);
        zeroize(&key2);
    }

    /// Perform the raw HKDF split of `ck` with empty input key material into `out1` and `out2`.
    pub fn splitRaw(*_, out1: []u8, out2: []u8) {
        const hash_len = _.hasher.hashLen();
        let unused: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        _.hasher.hkdf(
            _.inner.ck[0..hash_len],
            "",
            2,
            out1[0..hash_len],
            out2[0..hash_len],
            unused[0..hash_len],
        );
    }

    /// Return the current handshake hash slice (`h[0..HASHLEN]`).
    pub fn handshakeHash(): []const u8 {
        const hash_len = _.hasher.hashLen();
        return _.inner.h[0..hash_len];
    }

    /// Return the current chaining key slice (`ck[0..HASHLEN]`).
    pub fn chainingKey(): []const u8 {
        const hash_len = _.hasher.hashLen();
        return _.inner.ck[0..hash_len];
    }

    /// Return the configured hash digest length in bytes.
    pub fn hashLen(): usize {
        return _.hasher.hashLen();
    }

    /// Capture a checkpoint of this `SymmetricState` for atomic rollback.
    pub fn checkpoint(): SymmetricStateCheckpoint {
        return SymmetricStateCheckpoint {
            inner: _.inner,
            cipher_n: _.cipherstate.nonce(),
        };
    }

    /// Restore a previously captured `SymmetricStateCheckpoint`.
    pub fn restore(*_, cp: SymmetricStateCheckpoint) {
        _.inner = cp.inner;
        if (cp.inner.has_key) {
            _.cipherstate.set(&cp.inner.cipher_key, cp.cipher_n);
        } else {
            _.cipherstate.has_key = false;
            _.cipherstate.n = cp.cipher_n;
        }
    }

    /// Zeroize sensitive chaining key and cipher key material.
    pub fn clear(*_) {
        _.inner.clear();
        _.cipherstate.clear();
    }
}
