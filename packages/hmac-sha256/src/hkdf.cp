// RFC 5869 HKDF-SHA256 key derivation (crates.io/hmac-sha256/src/lib.rs :: HKDF).
// Reuses CP's `cap:crypto` HKDF primitives (`hkdfExtract`, `hkdfExpand`) and `HMAC`.

const std = @import("std");
import { hkdfExtract, hkdfExpand } from "cap:crypto";
import { SHA256_DIGEST_SIZE } from "./hash.cp";
import { HMAC } from "./hmac.cp";

/// Maximum output length for HKDF-SHA256 expand: 255 * 32 = 8160 bytes (RFC 5869 section 2.3).
pub const HKDF_MAX_OUTPUT_LEN: usize = 255 * SHA256_DIGEST_SIZE;

/// Error returned by checked HKDF operations when output length exceeds RFC 5869 limits.
pub enum HkdfError {
    OutputTooLong,

    pub fn description(): []const u8 {
        return switch (_) {
            .OutputTooLong => "HKDF output length exceeds maximum of 255 * 32 (8160) bytes",
        };
    }
}

/// HMAC-based Extract-and-Expand Key Derivation Function (HKDF-SHA256, RFC 5869).
///
/// The HKDF process consists of two stages:
///   1. `HKDF.extract(salt, ikm)` -> 32-byte pseudorandom key (PRK).
///   2. `HKDF.expand(out, prk, info)` -> output keying material (OKM) of desired length.
pub struct HKDF {
    /// Performs HKDF-Extract (RFC 5869 section 2.2): `PRK = HMAC-Hash(salt, IKM)`.
    /// Backed directly by `cap:crypto.hkdfExtract`.
    pub static fn extract(salt: []const u8, ikm: []const u8): [32]u8 {
        return hkdfExtract(salt, ikm);
    }

    /// Performs HKDF-Expand (RFC 5869 section 2.3) with checked bounds.
    ///
    /// When `prk.len == 32`, delegates directly to `cap:crypto.hkdfExpand`.
    /// When `prk.len != 32`, executes the RFC 5869 counter loop using `HMAC`
    /// to preserve full compatibility with upstream `HKDF::expand` accepting any slice.
    pub static fn expandChecked(out: []u8, prk: []const u8, info: []const u8): HkdfError? {
        if (out.len > HKDF_MAX_OUTPUT_LEN) {
            return HkdfError.OutputTooLong;
        }
        if (out.len == 0) {
            return null;
        }
        if (prk.len == SHA256_DIGEST_SIZE) {
            const ok = hkdfExpand(out, info, prk);
            if (!ok) {
                return HkdfError.OutputTooLong;
            }
            return null;
        }

        // General PRK length fallback matching upstream `HKDF::expand`.
        let counter: u8 = 1;
        let offset: usize = 0;
        let prev_block: [32]u8 = undefined;

        while (offset < out.len) {
            let mac_ctx = HMAC.new(prk);
            if (offset != 0) {
                mac_ctx.update(&prev_block);
            }
            mac_ctx.update(info);
            mac_ctx.updateByte(counter);
            const block = mac_ctx.finalize();
            prev_block = block;

            const remaining = out.len - offset;
            const to_copy = if (remaining < SHA256_DIGEST_SIZE) remaining else SHA256_DIGEST_SIZE;
            @memcpy(out[offset .. offset + to_copy], block[0..to_copy]);

            offset += SHA256_DIGEST_SIZE;
            if (offset < out.len) {
                counter += 1;
            }
        }
        return null;
    }

    /// Performs HKDF-Expand (RFC 5869 section 2.3), asserting `out.len <= 8160`.
    pub static fn expand(out: []u8, prk: []const u8, info: []const u8) {
        const err = HKDF.expandChecked(out, prk, info);
        if (err != null) {
            @panic("HKDF::expand output length exceeds 255 * 32 bytes");
        }
    }

    /// Performs one-shot HKDF-Extract followed by HKDF-Expand into `out`.
    pub static fn derive(out: []u8, salt: []const u8, ikm: []const u8, info: []const u8): HkdfError? {
        const prk = HKDF.extract(salt, ikm);
        return HKDF.expandChecked(out, &prk, info);
    }

    /// Derives a fixed 32-byte key via one-shot HKDF-Extract + HKDF-Expand.
    pub static fn deriveKey32(salt: []const u8, ikm: []const u8, info: []const u8): [32]u8 {
        const prk = HKDF.extract(salt, ikm);
        let out: [32]u8 = undefined;
        HKDF.expand(&out, &prk, info);
        return out;
    }

    /// Allocates and derives `length` bytes of output keying material.
    /// Returns `null` if `length > HKDF_MAX_OUTPUT_LEN`.
    pub static fn deriveAlloc(
        alloc: std.mem.Allocator,
        salt: []const u8,
        ikm: []const u8,
        info: []const u8,
        length: usize,
    ): !([]u8)? {
        if (length > HKDF_MAX_OUTPUT_LEN) {
            return null;
        }
        let out = try alloc.alloc(u8, length);
        const err = HKDF.derive(out, salt, ikm, info);
        if (err != null) {
            alloc.free(out);
            return null;
        }
        return out;
    }
}
