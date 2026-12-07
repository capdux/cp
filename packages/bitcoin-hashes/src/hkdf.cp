// RFC 5869 HMAC-based Extract-and-Expand Key Derivation Function (`bitcoin_hashes::hkdf`).
// Supports `HkdfSha256` (max 255 * 32 = 8160 bytes) and `HkdfSha512` (max 255 * 64 = 16320 bytes).
// Used in Bitcoin BIP-324 v2 P2P encrypted transport and Lightning Network key derivation.

const std = @import("std");
import { SHA256_LEN } from "./sha256.cp";
import { SHA512_LEN } from "./sha512.cp";
import { HmacSha256, HmacSha256Engine, HmacSha512, HmacSha512Engine } from "./hmac.cp";
import { secureZero } from "./cmp.cp";

pub const HkdfError = error{
    MaxLengthExceeded,
};

/// RFC 5869 HKDF instantiated over HMAC-SHA256 (`bitcoin_hashes::hkdf::Hkdf<sha256::Hash>`).
pub struct HkdfSha256 {
    prk: [SHA256_LEN]u8,

    pub const PRK_LEN: usize = SHA256_LEN;
    pub const MAX_OKM_LEN: usize = 255 * SHA256_LEN;

    /// HKDF-Extract(salt, ikm) -> `HkdfSha256` holding the pseudorandom key (PRK).
    pub static fn init(salt: []const u8, ikm: []const u8): HkdfSha256 {
        let zero_salt: [SHA256_LEN]u8 = undefined;
        @memset(&zero_salt, 0);
        const eff_salt = if (salt.len == 0) zero_salt[0..SHA256_LEN] else salt;
        const prk = HmacSha256.compute(eff_salt, ikm);
        return HkdfSha256{ .prk = prk.bytes };
    }

    /// Constructs an `HkdfSha256` directly from a pre-extracted 32-byte PRK.
    pub static fn fromPrk(prk: [SHA256_LEN]u8): HkdfSha256 {
        return HkdfSha256{ .prk = prk };
    }

    /// Returns the extracted 32-byte PRK.
    pub fn prkBytes(): [SHA256_LEN]u8 {
        return _.prk;
    }

    /// HKDF-Expand(PRK, info, okm.len) -> fills `okm` with derived key material.
    pub fn expand(info: []const u8, okm: []u8): HkdfError!void {
        if (okm.len > MAX_OKM_LEN) return HkdfError.MaxLengthExceeded;
        if (okm.len == 0) return;

        let prev: [SHA256_LEN]u8 = undefined;
        let has_prev = false;
        let pos: usize = 0;
        let counter: u8 = 1;

        while (pos < okm.len) {
            let eng = HmacSha256Engine.init(&_.prk);
            if (has_prev) {
                eng.input(&prev);
            }
            eng.input(info);
            eng.inputByte(counter);
            const block = eng.finalize();
            prev = block.bytes;
            has_prev = true;

            const rem = okm.len - pos;
            const take = if (rem < SHA256_LEN) rem else SHA256_LEN;
            @memcpy(okm[pos .. pos + take], prev[0..take]);
            pos += take;
            counter +%= 1;
        }
        secureZero(&prev);
    }

    /// Convenience one-shot HKDF-Extract + HKDF-Expand into `okm`.
    pub static fn derive(salt: []const u8, ikm: []const u8, info: []const u8, okm: []u8): HkdfError!void {
        let kdf = HkdfSha256.init(salt, ikm);
        try kdf.expand(info, okm);
        secureZero(&kdf.prk);
    }
}

/// RFC 5869 HKDF instantiated over HMAC-SHA512 (`bitcoin_hashes::hkdf::Hkdf<sha512::Hash>`).
pub struct HkdfSha512 {
    prk: [SHA512_LEN]u8,

    pub const PRK_LEN: usize = SHA512_LEN;
    pub const MAX_OKM_LEN: usize = 255 * SHA512_LEN;

    /// HKDF-Extract(salt, ikm) -> `HkdfSha512` holding the 64-byte PRK.
    pub static fn init(salt: []const u8, ikm: []const u8): HkdfSha512 {
        let zero_salt: [SHA512_LEN]u8 = undefined;
        @memset(&zero_salt, 0);
        const eff_salt = if (salt.len == 0) zero_salt[0..SHA512_LEN] else salt;
        const prk = HmacSha512.compute(eff_salt, ikm);
        return HkdfSha512{ .prk = prk.bytes };
    }

    /// Constructs an `HkdfSha512` directly from a pre-extracted 64-byte PRK.
    pub static fn fromPrk(prk: [SHA512_LEN]u8): HkdfSha512 {
        return HkdfSha512{ .prk = prk };
    }

    pub fn prkBytes(): [SHA512_LEN]u8 {
        return _.prk;
    }

    /// HKDF-Expand(PRK, info, okm.len) -> fills `okm` with derived key material.
    pub fn expand(info: []const u8, okm: []u8): HkdfError!void {
        if (okm.len > MAX_OKM_LEN) return HkdfError.MaxLengthExceeded;
        if (okm.len == 0) return;

        let prev: [SHA512_LEN]u8 = undefined;
        let has_prev = false;
        let pos: usize = 0;
        let counter: u8 = 1;

        while (pos < okm.len) {
            let eng = HmacSha512Engine.init(&_.prk);
            if (has_prev) {
                eng.input(&prev);
            }
            eng.input(info);
            eng.inputByte(counter);
            const block = eng.finalize();
            prev = block.bytes;
            has_prev = true;

            const rem = okm.len - pos;
            const take = if (rem < SHA512_LEN) rem else SHA512_LEN;
            @memcpy(okm[pos .. pos + take], prev[0..take]);
            pos += take;
            counter +%= 1;
        }
        secureZero(&prev);
    }

    /// Convenience one-shot HKDF-Extract + HKDF-Expand into `okm`.
    pub static fn derive(salt: []const u8, ikm: []const u8, info: []const u8, okm: []u8): HkdfError!void {
        let kdf = HkdfSha512.init(salt, ikm);
        try kdf.expand(info, okm);
        secureZero(&kdf.prk);
    }
}
