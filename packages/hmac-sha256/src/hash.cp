// Streaming and one-shot SHA-256 hasher (crates.io/hmac-sha256/src/lib.rs :: Hash).
// Delegates one-shot hashing and constant-time verification to CP's `cap:crypto`.

const std = @import("std");
import { sha256Raw, constantTimeEql } from "cap:crypto";

/// SHA-256 internal block size in bytes (512 bits).
pub const SHA256_BLOCK_SIZE: usize = 64;

/// SHA-256 output digest size in bytes (256 bits).
pub const SHA256_DIGEST_SIZE: usize = 32;

/// Hex-encoded SHA-256 digest length in bytes.
pub const SHA256_HEX_SIZE: usize = 64;

const HEX_LOWER_DIGITS: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

/// Streaming and one-shot SHA-256 hasher matching `hmac_sha256::Hash`.
pub struct Hash {
    inner: std.crypto.hash.sha2.Sha256,
    total_len: usize,

    /// Creates a new SHA-256 hasher initialized with the FIPS 180-4 IV.
    pub static fn new(): Hash {
        return Hash {
            inner: std.crypto.hash.sha2.Sha256.init(.{}),
            total_len: 0,
        };
    }

    /// Alias for `Hash.new()` matching Rust's `Default::default()`.
    pub static fn default(): Hash {
        return Hash.new();
    }

    /// Returns the SHA-256 block size in bytes (64).
    pub static fn blockSize(): usize {
        return SHA256_BLOCK_SIZE;
    }

    /// Returns the SHA-256 digest size in bytes (32).
    pub static fn outputSize(): usize {
        return SHA256_DIGEST_SIZE;
    }

    /// Absorbs `input` bytes into the hasher state.
    /// Can be called any number of times before `finalize`.
    pub fn update(*_, input: []const u8) {
        _.inner.update(input);
        _.total_len += input.len;
    }

    /// Absorbs a single byte into the hasher state.
    pub fn updateByte(*_, b: u8) {
        const single: [1]u8 = [b];
        _.inner.update(&single);
        _.total_len += 1;
    }

    /// Absorbs a slice of byte slices sequentially into the hasher state.
    pub fn updateSlices(*_, chunks: []const []const u8) {
        for (i of 0..chunks.len) {
            _.inner.update(chunks[i]);
            _.total_len += chunks[i].len;
        }
    }

    /// Returns total number of input bytes absorbed so far.
    pub fn bytesProcessed(): usize {
        return _.total_len;
    }

    /// Returns an independent copy of the current streaming hasher state.
    pub fn clone(): Hash {
        return Hash {
            inner: _.inner,
            total_len: _.total_len,
        };
    }

    /// Resets the hasher back to its initial state for reuse.
    pub fn reset(*_) {
        _.inner = std.crypto.hash.sha2.Sha256.init(.{});
        _.total_len = 0;
    }

    /// Computes the 32-byte SHA-256 digest of all absorbed content.
    pub fn finalize(*_): [32]u8 {
        let out: [32]u8 = undefined;
        _.inner.final(&out);
        return out;
    }

    /// Computes the SHA-256 digest directly into `out`.
    pub fn finalizeInto(*_, out: *[32]u8) {
        _.inner.final(out);
    }

    /// Computes the 32-byte digest and resets the hasher to its initial state.
    pub fn finalizeReset(*_): [32]u8 {
        let out: [32]u8 = undefined;
        _.inner.final(&out);
        _.reset();
        return out;
    }

    /// Computes the digest into `out` and resets the hasher to its initial state.
    pub fn finalizeIntoReset(*_, out: *[32]u8) {
        _.inner.final(out);
        _.reset();
    }

    /// Finalizes the hash and compares it in constant time against `expected`.
    pub fn finalizeVerify(*_, expected: *const [32]u8): bool {
        const out = _.finalize();
        return constantTimeEql(&out, expected);
    }

    /// Finalizes the hash and compares it in constant time against a byte slice.
    /// Returns `false` if `expected.len != 32`.
    pub fn verifyWithRef(*_, expected: []const u8): bool {
        if (expected.len != SHA256_DIGEST_SIZE) {
            return false;
        }
        const out = _.finalize();
        return constantTimeEql(&out, expected);
    }

    /// Computes the SHA-256 digest of `input` in a single operation (backed by `cap:crypto`).
    pub static fn hash(input: []const u8): [32]u8 {
        let out: [32]u8 = undefined;
        sha256Raw(&out, input);
        return out;
    }

    /// Computes the SHA-256 digest of `input` and verifies it in constant time against `expected`.
    pub static fn verify(input: []const u8, expected: *const [32]u8): bool {
        const digest = Hash.hash(input);
        return constantTimeEql(&digest, expected);
    }

    /// Computes the SHA-256 digest of `input` and verifies it in constant time against a slice.
    pub static fn verifySlice(input: []const u8, expected: []const u8): bool {
        if (expected.len != SHA256_DIGEST_SIZE) {
            return false;
        }
        const digest = Hash.hash(input);
        return constantTimeEql(&digest, expected);
    }

    /// Computes the lowercase 64-byte hexadecimal SHA-256 digest of `input` into `out_hex`.
    pub static fn hashHex(input: []const u8, out_hex: *[64]u8) {
        const digest = Hash.hash(input);
        for (i of 0..32) {
            const b = digest[i];
            out_hex[i * 2] = HEX_LOWER_DIGITS[usize(b >> 4)];
            out_hex[i * 2 + 1] = HEX_LOWER_DIGITS[usize(b & 0x0F)];
        }
    }

    /// Computes the lowercase hexadecimal SHA-256 digest of `input` as an allocated slice.
    pub static fn hashHexAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
        let buf = try unsafe { alloc.alloc(u8, SHA256_HEX_SIZE) };
        let hex_arr: [64]u8 = undefined;
        Hash.hashHex(input, &hex_arr);
        @memcpy(buf, &hex_arr);
        return buf;
    }
}
