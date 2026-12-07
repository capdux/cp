// RFC 6979 Deterministic HMAC-SHA256 DRBG (`HmacDrbgSha256`).
// Generates deterministic cryptographic nonces for Bitcoin ECDSA (secp256k1) signatures
// without relying on runtime OS entropy, built directly on `HmacSha256Engine`.

const std = @import("std");
import { HmacSha256, HmacSha256Engine } from "./hmac.cp";
import { Sha256Hash } from "./sha256.cp";
import { secureZero } from "./cmp.cp";

/// RFC 6979 / NIST SP 800-90A HMAC_DRBG instantiated with HMAC-SHA256.
pub struct HmacDrbgSha256 {
    k: [32]u8,
    v: [32]u8,
    reseed_counter: u64,

    /// Instantiates `HmacDrbgSha256` from `entropy` (e.g. private key) and `nonce` (e.g. message hash),
    /// plus optional `extra` personalization data (RFC 6979 Section 3.6).
    pub static fn init(entropy: []const u8, nonce: []const u8, extra: []const u8): HmacDrbgSha256 {
        let k: [32]u8 = undefined;
        let v: [32]u8 = undefined;
        @memset(&k, 0x00);
        @memset(&v, 0x01);

        let drbg = HmacDrbgSha256{
            .k = k,
            .v = v,
            .reseed_counter = 1,
        };
        drbg.updateThree(entropy, nonce, extra);
        return drbg;
    }

    /// Instantiates an RFC 6979 deterministic ECDSA nonce generator for `(privkey32, msg_hash32)`.
    pub static fn rfc6979(privkey32: *const [32]u8, msg_hash32: *const [32]u8): HmacDrbgSha256 {
        const empty: [0]u8 = [];
        return HmacDrbgSha256.init(privkey32, msg_hash32, &empty);
    }

    fn updateThree(*_, a: []const u8, b: []const u8, c: []const u8) {
        const has_data = (a.len + b.len + c.len) > 0;

        // K = HMAC(K, V || 0x00 || provided_data)
        let eng1 = HmacSha256Engine.init(&_.k);
        eng1.input(&_.v);
        eng1.inputByte(0x00);
        if (a.len > 0) eng1.input(a);
        if (b.len > 0) eng1.input(b);
        if (c.len > 0) eng1.input(c);
        _.k = eng1.finalize().bytes;

        // V = HMAC(K, V)
        _.v = HmacSha256.compute(&_.k, &_.v).bytes;

        if (!has_data) return;

        // K = HMAC(K, V || 0x01 || provided_data)
        let eng2 = HmacSha256Engine.init(&_.k);
        eng2.input(&_.v);
        eng2.inputByte(0x01);
        if (a.len > 0) eng2.input(a);
        if (b.len > 0) eng2.input(b);
        if (c.len > 0) eng2.input(c);
        _.k = eng2.finalize().bytes;

        // V = HMAC(K, V)
        _.v = HmacSha256.compute(&_.k, &_.v).bytes;
    }

    /// Reseeds the DRBG with fresh `entropy` and `additional_input`.
    pub fn reseed(*_, entropy: []const u8, additional_input: []const u8) {
        const empty: [0]u8 = [];
        _.updateThree(entropy, additional_input, &empty);
        _.reseed_counter = 1;
    }

    /// Generates `out.len` deterministic pseudorandom bytes into `out`.
    pub fn generate(*_, out: []u8) {
        let pos: usize = 0;
        while (pos < out.len) {
            _.v = HmacSha256.compute(&_.k, &_.v).bytes;
            const rem = out.len - pos;
            const take = if (rem < 32) rem else 32;
            @memcpy(out[pos .. pos + take], _.v[0..take]);
            pos += take;
        }
        const empty: [0]u8 = [];
        _.updateThree(&empty, &empty, &empty);
        _.reseed_counter += 1;
    }

    /// Generates a 32-byte deterministic scalar candidate (e.g. secp256k1 `k` nonce).
    pub fn generate32(*_): [32]u8 {
        let out: [32]u8 = undefined;
        _.generate(&out);
        return out;
    }

    /// Returns the current reseed counter.
    pub fn reseedCount(): u64 {
        return _.reseed_counter;
    }

    /// Securely wipes internal `K` and `V` state from memory.
    pub fn zeroize(*_) {
        secureZero(&_.k);
        secureZero(&_.v);
    }
}

/// Convenience helper: derives a deterministic 32-byte RFC 6979 candidate nonce for
/// `(privkey32, SHA256(message))`.
pub fn rfc6979NonceForMessage(privkey32: *const [32]u8, message: []const u8): [32]u8 {
    const h = Sha256Hash.hash(message);
    let drbg = HmacDrbgSha256.rfc6979(privkey32, &h.bytes);
    const k = drbg.generate32();
    drbg.zeroize();
    return k;
}
