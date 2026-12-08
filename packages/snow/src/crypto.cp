// Cryptographic primitives & default resolver for Snow (X25519, ChaChaPoly, AESGCM, SHA256, SHA512, BLAKE2s, BLAKE2b, HKDF, RNG).
// Ported from `snow/src/types.rs`, `snow/src/resolvers/mod.rs`, and `snow/src/resolvers/default.rs`.

const std = @import("std");
import { CIPHERKEYLEN, TAGLEN, MAXHASHLEN, MAXBLOCKLEN, MAXDHLEN, MAX_NONCE } from "./constants.cp";
import { SnowError, InitStage, SizeResult } from "./error.cp";
import { DHChoice, CipherChoice, HashChoice } from "./params.cp";

/// Static or ephemeral Diffie-Hellman keypair.
pub struct Keypair {
    pub priv_bytes: [MAXDHLEN]u8 = [0; MAXDHLEN],
    pub pub_bytes: [MAXDHLEN]u8 = [0; MAXDHLEN],
    pub len: usize = 32,

    pub fn privateSlice(): []const u8 { return _.priv_bytes[0.._.len]; }
    pub fn publicSlice(): []const u8 { return _.pub_bytes[0.._.len]; }
}

/// Result of generating a `Keypair`.
pub struct KeypairResult {
    pub ok: bool = false,
    pub value: Keypair = Keypair {},
    pub err: SnowError = SnowError.ok(),
}

/// Pluggable RNG supporting both OS CSPRNG (`std.crypto.random`) and deterministic seeded PRNG (for test vectors).
pub struct NoiseRng {
    pub deterministic: bool = false,
    pub state: u64 = 0x9e3779b97f4a7c15,

    pub static fn system(): NoiseRng { return NoiseRng { deterministic: false, state: 0 }; }
    pub static fn seeded(seed: u64): NoiseRng { return NoiseRng { deterministic: true, state: if (seed == 0) 1 else seed }; }

    pub fn fillBytes(*_, out: []u8) {
        if (!_.deterministic) {
            * = std.os.linux.getrandom(out.ptr, out.len, 0);
            return;
        }
        // SplitMix64 deterministic byte stream for reproducible tests.
        let i: usize = 0;
        while (i < out.len) {
            _.state +%= 0x9e3779b97f4a7c15;
            let z = _.state;
            z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
            z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
            z = z ^ (z >> 31);
            let k: usize = 0;
            while (k < 8 && i < out.len) {
                const shift: u6 = @intCast(k * 8);
                out[i] = @truncate(z >> shift);
                i += 1;
                k += 1;
            }
        }
    }
}

/// Diffie-Hellman primitive implementation (Curve25519 via `std.crypto.dh.X25519`).
pub struct DhState {
    pub choice: DHChoice = DHChoice.Curve25519,
    pub privkey_buf: [MAXDHLEN]u8 = [0; MAXDHLEN],
    pub pubkey_buf: [MAXDHLEN]u8 = [0; MAXDHLEN],

    pub static fn init(choice: DHChoice): DhStateResult {
        if (choice == DHChoice.Curve25519) {
            return DhStateResult { ok: true, value: DhState { choice: choice } };
        }
        return DhStateResult { err: SnowError.fromInit(InitStage.GetDhImpl) };
    }

    pub fn name(): []const u8 { return _.choice.toStr(); }
    pub fn pubLen(): usize { return if (_.choice == DHChoice.Curve25519) 32 else 56; }
    pub fn privLen(): usize { return if (_.choice == DHChoice.Curve25519) 32 else 56; }
    pub fn privkey(): []const u8 { return _.privkey_buf[0.._.privLen()]; }
    pub fn pubkey(): []const u8 { return _.pubkey_buf[0.._.pubLen()]; }

    pub fn set(*_, priv_key: []const u8): SnowError {
        if (priv_key.len != _.privLen()) return SnowError.fromInit(InitStage.ValidateKeyLengths);
        @memcpy(_.privkey_buf[0..32], priv_key[0..32]);
        const pub_bytes = std.crypto.dh.X25519.recoverPublicKey(_.privkey_buf[0..32].*);
        @memcpy(_.pubkey_buf[0..32], &pub_bytes);
        return SnowError.ok();
    }

    pub fn generate(*_, rng: *NoiseRng): SnowError {
        let seed: [32]u8 = [0; 32];
        rng.fillBytes(&seed);
        return _.set(&seed);
    }

    pub fn dh(remote_pub: []const u8, out: []u8): SnowError {
        if (remote_pub.len != 32 || out.len < 32) return SnowError.dh();
        const shared = std.crypto.dh.X25519.scalarmult(_.privkey_buf[0..32].*, remote_pub[0..32].*) catch {
            return SnowError.dh();
        };
        @memcpy(out[0..32], &shared);
        return SnowError.ok();
    }
}

pub struct DhStateResult {
    pub ok: bool = false,
    pub value: DhState = DhState {},
    pub err: SnowError = SnowError.ok(),
}

/// Symmetric AEAD cipher implementation (`ChaChaPoly` and `AESGCM` per Noise spec §4.1).
pub struct CipherImpl {
    pub choice: CipherChoice = CipherChoice.ChaChaPoly,
    pub key: [CIPHERKEYLEN]u8 = [0; CIPHERKEYLEN],

    pub static fn init(choice: CipherChoice): CipherImpl {
        return CipherImpl { choice: choice };
    }

    pub fn name(): []const u8 { return _.choice.toStr(); }

    pub fn set(*_, key: []const u8) {
        @memcpy(_.key[0..CIPHERKEYLEN], key[0..CIPHERKEYLEN]);
    }

    pub fn encrypt(nonce: u64, authtext: []const u8, plaintext: []const u8, out: []u8): SizeResult {
        const needed = plaintext.len + TAGLEN;
        if (out.len < needed) return SizeResult.fail(SnowError.input());
        let tag: [TAGLEN]u8 = undefined;
        let nonce_bytes: [12]u8 = [0; 12];
        if (_.choice == CipherChoice.ChaChaPoly) {
            std.mem.writeInt(u64, nonce_bytes[4..12], nonce, .little);
            std.crypto.aead.chacha_poly.ChaCha20Poly1305.encrypt(
                out[0..plaintext.len],
                &tag,
                plaintext,
                authtext,
                nonce_bytes,
                _.key,
            );
        } else {
            std.mem.writeInt(u64, nonce_bytes[4..12], nonce, .big);
            std.crypto.aead.aes_gcm.Aes256Gcm.encrypt(
                out[0..plaintext.len],
                &tag,
                plaintext,
                authtext,
                nonce_bytes,
                _.key,
            );
        }
        @memcpy(out[plaintext.len..needed], &tag);
        return SizeResult.ok(needed);
    }

    pub fn decrypt(nonce: u64, authtext: []const u8, ciphertext: []const u8, out: []u8): SizeResult {
        if (ciphertext.len < TAGLEN) return SizeResult.fail(SnowError.decrypt());
        const pt_len = ciphertext.len - TAGLEN;
        if (out.len < pt_len) return SizeResult.fail(SnowError.input());
        const ct = ciphertext[0..pt_len];
        const tag = ciphertext[pt_len..ciphertext.len][0..TAGLEN].*;
        let nonce_bytes: [12]u8 = [0; 12];
        if (_.choice == CipherChoice.ChaChaPoly) {
            std.mem.writeInt(u64, nonce_bytes[4..12], nonce, .little);
            std.crypto.aead.chacha_poly.ChaCha20Poly1305.decrypt(
                out[0..pt_len],
                ct,
                tag,
                authtext,
                nonce_bytes,
                _.key,
            ) catch return SizeResult.fail(SnowError.decrypt());
        } else {
            std.mem.writeInt(u64, nonce_bytes[4..12], nonce, .big);
            std.crypto.aead.aes_gcm.Aes256Gcm.decrypt(
                out[0..pt_len],
                ct,
                tag,
                authtext,
                nonce_bytes,
                _.key,
            ) catch return SizeResult.fail(SnowError.decrypt());
        }
        return SizeResult.ok(pt_len);
    }

    /// Noise spec §4.2 `REKEY(k)`: returns first 32 bytes of `ENCRYPT(k, maxnonce, zerolen, zeros)`.
    pub fn rekey(*_) {
        const zeros: [CIPHERKEYLEN]u8 = [0; CIPHERKEYLEN];
        let out: [CIPHERKEYLEN + TAGLEN]u8 = [0; CIPHERKEYLEN + TAGLEN];
        const res = _.encrypt(MAX_NONCE, "", &zeros, &out);
        if (res.isOk()) {
            @memcpy(_.key[0..CIPHERKEYLEN], out[0..CIPHERKEYLEN]);
        }
    }
}

/// Hash function implementation (`SHA256`, `SHA512`, `BLAKE2s`, `BLAKE2b`) + Noise HMAC & HKDF.
pub struct HashImpl {
    pub choice: HashChoice = HashChoice.SHA256,
    pub sha256: std.crypto.hash.sha2.Sha256 = std.crypto.hash.sha2.Sha256.init(.{}),
    pub sha512: std.crypto.hash.sha2.Sha512 = std.crypto.hash.sha2.Sha512.init(.{}),
    pub blake2s: std.crypto.hash.blake2.Blake2s256 = std.crypto.hash.blake2.Blake2s256.init(.{}),
    pub blake2b: std.crypto.hash.blake2.Blake2b512 = std.crypto.hash.blake2.Blake2b512.init(.{}),

    pub static fn init(choice: HashChoice): HashImpl {
        let h = HashImpl { choice: choice };
        h.reset();
        return h;
    }

    pub fn name(): []const u8 { return _.choice.toStr(); }

    pub fn blockLen(): usize {
        return switch (_.choice) {
            .SHA256, .Blake2s => 64,
            .SHA512, .Blake2b => 128,
        };
    }

    pub fn hashLen(): usize {
        return switch (_.choice) {
            .SHA256, .Blake2s => 32,
            .SHA512, .Blake2b => 64,
        };
    }

    pub fn reset(*_) {
        switch (_.choice) {
            .SHA256 => { _.sha256 = std.crypto.hash.sha2.Sha256.init(.{}); },
            .SHA512 => { _.sha512 = std.crypto.hash.sha2.Sha512.init(.{}); },
            .Blake2s => { _.blake2s = std.crypto.hash.blake2.Blake2s256.init(.{}); },
            .Blake2b => { _.blake2b = std.crypto.hash.blake2.Blake2b512.init(.{}); },
        }
    }

    pub fn input(*_, data: []const u8) {
        switch (_.choice) {
            .SHA256 => _.sha256.update(data),
            .SHA512 => _.sha512.update(data),
            .Blake2s => _.blake2s.update(data),
            .Blake2b => _.blake2b.update(data),
        }
    }

    pub fn result(*_, out: []u8) {
        switch (_.choice) {
            .SHA256 => {
                let d: [32]u8 = undefined;
                _.sha256.final(&d);
                @memcpy(out[0..32], &d);
            },
            .SHA512 => {
                let d: [64]u8 = undefined;
                _.sha512.final(&d);
                @memcpy(out[0..64], &d);
            },
            .Blake2s => {
                let d: [32]u8 = undefined;
                _.blake2s.final(&d);
                @memcpy(out[0..32], &d);
            },
            .Blake2b => {
                let d: [64]u8 = undefined;
                _.blake2b.final(&d);
                @memcpy(out[0..64], &d);
            },
        }
    }

    /// HMAC-HASH(key, data) per RFC 2104 / Noise spec §4.3.
    pub fn hmac(*_, key: []const u8, data: []const u8, out: []u8) {
        const block_len = _.blockLen();
        const hash_len = _.hashLen();
        let ipad: [MAXBLOCKLEN]u8 = [0x36; MAXBLOCKLEN];
        let opad: [MAXBLOCKLEN]u8 = [0x5c; MAXBLOCKLEN];
        let key_block: [MAXBLOCKLEN]u8 = [0; MAXBLOCKLEN];

        if (key.len > block_len) {
            _.reset();
            _.input(key);
            _.result(key_block[0..hash_len]);
        } else {
            @memcpy(key_block[0..key.len], key);
        }

        let i: usize = 0;
        while (i < block_len) {
            ipad[i] ^= key_block[i];
            opad[i] ^= key_block[i];
            i += 1;
        }

        let inner_hash: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        _.reset();
        _.input(ipad[0..block_len]);
        _.input(data);
        _.result(inner_hash[0..hash_len]);

        _.reset();
        _.input(opad[0..block_len]);
        _.input(inner_hash[0..hash_len]);
        _.result(out[0..hash_len]);
    }

    /// HKDF(chaining_key, input_key_material, num_outputs) per Noise spec §4.3.
    pub fn hkdf(
        *_,
        chaining_key: []const u8,
        input_key_material: []const u8,
        outputs: usize,
        out1: []u8,
        out2: []u8,
        out3: []u8,
    ) {
        const hash_len = _.hashLen();
        let temp_key: [MAXHASHLEN]u8 = [0; MAXHASHLEN];
        _.hmac(chaining_key, input_key_material, temp_key[0..hash_len]);

        const one: [1]u8 = [1];
        _.hmac(temp_key[0..hash_len], &one, out1[0..hash_len]);
        if (outputs == 1) return;

        let in2: [MAXHASHLEN + 1]u8 = [0; MAXHASHLEN + 1];
        @memcpy(in2[0..hash_len], out1[0..hash_len]);
        in2[hash_len] = 2;
        _.hmac(temp_key[0..hash_len], in2[0..(hash_len + 1)], out2[0..hash_len]);
        if (outputs == 2) return;

        let in3: [MAXHASHLEN + 1]u8 = [0; MAXHASHLEN + 1];
        @memcpy(in3[0..hash_len], out2[0..hash_len]);
        in3[hash_len] = 3;
        _.hmac(temp_key[0..hash_len], in3[0..(hash_len + 1)], out3[0..hash_len]);
    }
}

/// Default crypto resolver mirroring `snow::resolvers::DefaultResolver`.
pub struct DefaultResolver {
    pub rng_seed: u64? = null,

    pub static fn default(): DefaultResolver { return DefaultResolver { rng_seed: null }; }
    pub static fn deterministic(seed: u64): DefaultResolver { return DefaultResolver { rng_seed: seed }; }

    pub fn resolveRng(): NoiseRng {
        if (s := _.rng_seed) return NoiseRng.seeded(s);
        return NoiseRng.system();
    }
    pub fn resolveDh(choice: DHChoice): DhStateResult { return DhState.init(choice); }
    pub fn resolveHash(choice: HashChoice): HashImpl { return HashImpl.init(choice); }
    pub fn resolveCipher(choice: CipherChoice): CipherImpl { return CipherImpl.init(choice); }
}
