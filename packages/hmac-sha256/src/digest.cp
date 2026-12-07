// Digest trait adapter (WrappedHash) and constant-time / hex helpers
// (crates.io/hmac-sha256/src/lib.rs :: WrappedHash & digest_trait09/010/011).

const std = @import("std");
import { constantTimeEql } from "cap:crypto";
import { Hash, SHA256_BLOCK_SIZE, SHA256_DIGEST_SIZE, SHA256_HEX_SIZE } from "./hash.cp";

const DIGEST_HEX_LOWER: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

/// Constant-time comparison of two byte slices (delegates to `cap:crypto.constantTimeEql`).
/// Returns `false` if slices differ in length or content.
pub fn verify(x: []const u8, y: []const u8): bool {
    return constantTimeEql(x, y);
}

/// Encodes a 32-byte digest into a 64-byte lowercase hexadecimal array.
pub fn encodeHex(digest: *const [32]u8): [64]u8 {
    let out: [64]u8 = undefined;
    for (i of 0..32) {
        const b = digest[i];
        out[i * 2] = DIGEST_HEX_LOWER[usize(b >> 4)];
        out[i * 2 + 1] = DIGEST_HEX_LOWER[usize(b & 0x0F)];
    }
    return out;
}

/// Decodes a single ASCII hex nibble (`0-9`, `a-f`, `A-F`), or `null` if invalid.
fn hexNibble(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return (ch - 'a') + 10;
    }
    if (ch >= 'A' && ch <= 'F') {
        return (ch - 'A') + 10;
    }
    return null;
}

/// Decodes a 64-character hexadecimal string into a 32-byte digest, or `null` if invalid.
pub fn decodeHex(hex: []const u8): ([32]u8)? {
    if (hex.len != SHA256_HEX_SIZE) {
        return null;
    }
    let out: [32]u8 = undefined;
    for (i of 0..32) {
        const hi = hexNibble(hex[i * 2]);
        const lo = hexNibble(hex[i * 2 + 1]);
        if (hi == null || lo == null) {
            return null;
        }
        out[i] = (hi.? << 4) | lo.?;
    }
    return out;
}

/// Verifies a 32-byte digest in constant time against a 64-character hex string.
pub fn verifyHex(digest: *const [32]u8, expected_hex: []const u8): bool {
    const parsed = decodeHex(expected_hex);
    if (parsed == null) {
        return false;
    }
    const expected = parsed.?;
    return constantTimeEql(digest, &expected);
}

/// Rust `digest::Digest` / `CoreWrapper<Hash>` compatible adapter (`WrappedHash`).
/// Provides `new`, `newWithPrefix`, `update`, `chainUpdate`, `finalize`, `finalizeInto`,
/// `finalizeReset`, `finalizeIntoReset`, `reset`, `digest`, `outputSize`, and `blockSize`.
pub struct WrappedHash {
    core: Hash,

    /// Creates a new `WrappedHash` instance.
    pub static fn new(): WrappedHash {
        return WrappedHash { core: Hash.new() };
    }

    /// Alias for `WrappedHash.new()`.
    pub static fn default(): WrappedHash {
        return WrappedHash.new();
    }

    /// Creates a new `WrappedHash` pre-seeded with `prefix` bytes (`Digest::new_with_prefix`).
    pub static fn newWithPrefix(prefix: []const u8): WrappedHash {
        let h = WrappedHash.new();
        h.update(prefix);
        return h;
    }

    /// Returns the SHA-256 algorithm name (`"Sha256"`).
    pub static fn algorithmName(): []const u8 {
        return "Sha256";
    }

    /// Returns the fixed output size in bytes (32).
    pub static fn outputSize(): usize {
        return SHA256_DIGEST_SIZE;
    }

    /// Returns the internal block size in bytes (64).
    pub static fn blockSize(): usize {
        return SHA256_BLOCK_SIZE;
    }

    /// One-shot digest computation matching `Digest::digest`.
    pub static fn digest(data: []const u8): [32]u8 {
        return Hash.hash(data);
    }

    /// Absorbs `data` into the wrapped hasher (`Update::update`).
    pub fn update(*_, data: []const u8) {
        _.core.update(data);
    }

    /// Absorbs `data` and returns `*WrappedHash` for fluent chaining (`Digest::chain_update`).
    pub fn chainUpdate(*_, data: []const u8): *WrappedHash {
        _.core.update(data);
        return _;
    }

    /// Resets the wrapped hasher to its initial state (`Reset::reset`).
    pub fn reset(*_) {
        _.core.reset();
    }

    /// Finalizes and returns the 32-byte digest (`FixedOutput::finalize_fixed`).
    pub fn finalize(*_): [32]u8 {
        return _.core.finalize();
    }

    /// Finalizes directly into `out` (`FixedOutput::finalize_into`).
    pub fn finalizeInto(*_, out: *[32]u8) {
        _.core.finalizeInto(out);
    }

    /// Finalizes and resets the hasher (`FixedOutputReset::finalize_fixed_reset`).
    pub fn finalizeReset(*_): [32]u8 {
        return _.core.finalizeReset();
    }

    /// Finalizes into `out` and resets the hasher (`FixedOutputReset::finalize_into_reset`).
    pub fn finalizeIntoReset(*_, out: *[32]u8) {
        _.core.finalizeIntoReset(out);
    }

    /// Finalizes and verifies against `expected` in constant time.
    pub fn finalizeVerify(*_, expected: *const [32]u8): bool {
        return _.core.finalizeVerify(expected);
    }

    /// Returns an independent copy of this `WrappedHash`.
    pub fn clone(): WrappedHash {
        return WrappedHash { core: _.core.clone() };
    }
}
