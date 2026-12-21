// Streaming and one-shot HMAC-SHA256 (crates.io/hmac-sha256/src/lib.rs :: HMAC).
// Delegates one-shot MAC and constant-time verification to CP's `cap:crypto`.

const std = @import("std");
import { hmacSha256Raw, constantTimeEql } from "cap:crypto";
import { SHA256_BLOCK_SIZE, SHA256_DIGEST_SIZE, SHA256_HEX_SIZE } from "./hash.cp";

const HMAC_HEX_LOWER: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

/// HMAC-SHA256 implementation providing both streaming and one-shot APIs (RFC 2104 / RFC 4231).
pub struct HMAC {
    inner: std.crypto.auth.hmac.sha2.HmacSha256,
    initial: std.crypto.auth.hmac.sha2.HmacSha256,
    total_len: usize,

    /// Creates a new streaming HMAC-SHA256 instance initialized with secret key `k`.
    /// Keys longer than 64 bytes are automatically hashed with SHA-256 per RFC 2104.
    pub static fn new(k: []const u8): HMAC {
        const ctx = std.crypto.auth.hmac.sha2.HmacSha256.init(k);
        return HMAC {
            inner: ctx,
            initial: ctx,
            total_len: 0,
        };
    }

    /// Returns the HMAC-SHA256 block size in bytes (64).
    pub static fn blockSize(): usize {
        return SHA256_BLOCK_SIZE;
    }

    /// Returns the HMAC-SHA256 output tag size in bytes (32).
    pub static fn outputSize(): usize {
        return SHA256_DIGEST_SIZE;
    }

    /// Computes the HMAC-SHA256 of `input` using secret key `k` in a single operation.
    /// Backed directly by `cap:crypto.hmacSha256Raw`.
    pub static fn mac(input: []const u8, k: []const u8): [32]u8 {
        let out: [32]u8 = undefined;
        hmacSha256Raw(&out, k, input);
        return out;
    }

    /// Computes the HMAC-SHA256 of `input` with key `k` and verifies it in constant time
    /// against `expected`.
    pub static fn verify(input: []const u8, k: []const u8, expected: *const [32]u8): bool {
        const tag = HMAC.mac(input, k);
        return constantTimeEql(&tag, expected);
    }

    /// Computes the HMAC-SHA256 of `input` with key `k` and verifies it in constant time
    /// against an arbitrary byte slice (returns `false` if `expected.len != 32`).
    pub static fn verifySlice(input: []const u8, k: []const u8, expected: []const u8): bool {
        if (expected.len != SHA256_DIGEST_SIZE) {
            return false;
        }
        const tag = HMAC.mac(input, k);
        return constantTimeEql(&tag, expected);
    }

    /// Computes the lowercase 64-byte hexadecimal HMAC-SHA256 tag into `out_hex`.
    pub static fn macHex(input: []const u8, k: []const u8, out_hex: *[64]u8) {
        const tag = HMAC.mac(input, k);
        for (i of 0..32) {
            const b = tag[i];
            out_hex[i * 2] = HMAC_HEX_LOWER[usize(b >> 4)];
            out_hex[i * 2 + 1] = HMAC_HEX_LOWER[usize(b & 0x0F)];
        }
    }

    /// Computes the lowercase hexadecimal HMAC-SHA256 tag as an allocated slice.
    pub static fn macHexAlloc(alloc: std.mem.Allocator, input: []const u8, k: []const u8): ![]u8 {
        let buf = try unsafe { alloc.alloc(u8, SHA256_HEX_SIZE) };
        let hex_arr: [64]u8 = undefined;
        HMAC.macHex(input, k, &hex_arr);
        @memcpy(buf, &hex_arr);
        return buf;
    }

    /// Absorbs `input` bytes into the HMAC state.
    pub fn update(*_, input: []const u8) {
        _.inner.update(input);
        _.total_len += input.len;
    }

    /// Absorbs a single byte into the HMAC state.
    pub fn updateByte(*_, b: u8) {
        const single: [1]u8 = [b];
        _.inner.update(&single);
        _.total_len += 1;
    }

    /// Absorbs a slice of chunks sequentially into the HMAC state.
    pub fn updateSlices(*_, chunks: []const []const u8) {
        for (i of 0..chunks.len) {
            _.inner.update(chunks[i]);
            _.total_len += chunks[i].len;
        }
    }

    /// Returns total number of message bytes absorbed so far.
    pub fn bytesProcessed(): usize {
        return _.total_len;
    }

    /// Returns an independent copy of the current HMAC state.
    pub fn clone(): HMAC {
        return HMAC {
            inner: _.inner,
            initial: _.initial,
            total_len: _.total_len,
        };
    }

    /// Resets the HMAC instance to its initial keyed state (reusing the precomputed key pad).
    pub fn reset(*_) {
        _.inner = _.initial;
        _.total_len = 0;
    }

    /// Computes the 32-byte HMAC-SHA256 authentication code of all absorbed content.
    pub fn finalize(*_): [32]u8 {
        let out: [32]u8 = undefined;
        _.inner.final(&out);
        return out;
    }

    /// Computes the 32-byte HMAC-SHA256 directly into `out`.
    pub fn finalizeInto(*_, out: *[32]u8) {
        _.inner.final(out);
    }

    /// Computes the 32-byte HMAC-SHA256 and resets the instance back to its initial keyed state.
    pub fn finalizeReset(*_): [32]u8 {
        let out: [32]u8 = undefined;
        _.inner.final(&out);
        _.reset();
        return out;
    }

    /// Finalizes the HMAC and compares it in constant time against `expected`.
    pub fn finalizeVerify(*_, expected: *const [32]u8): bool {
        const out = _.finalize();
        return constantTimeEql(&out, expected);
    }

    /// Finalizes the HMAC and compares it in constant time against a byte slice.
    pub fn verifyWithRef(*_, expected: []const u8): bool {
        if (expected.len != SHA256_DIGEST_SIZE) {
            return false;
        }
        const out = _.finalize();
        return constantTimeEql(&out, expected);
    }
}
