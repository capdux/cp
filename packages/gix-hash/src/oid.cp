// Borrowed git object ID (`Oid` / `oid`) and `HexDisplay` formatter.
// 1:1 port of `gix-hash/src/oid.rs` and `gix-hash/src/verify.rs`.

const std = @import("std");
import { CpVec } from "cap:col";
import {
    Kind,
    Ordering,
    HashErrorKind,
    SIZE_OF_SHA1_DIGEST,
    SIZE_OF_SHA256_DIGEST,
    EMPTY_BLOB_SHA1,
    EMPTY_TREE_SHA1,
    EMPTY_BLOB_SHA256,
    EMPTY_TREE_SHA256,
    NULL_SHA1_BYTES,
    NULL_SHA256_BYTES,
    compareBytes,
    hashDigestBytes,
    hexEncode,
    appendBytes,
} from "./kind.cp";

/// A utility able to format an `Oid` with a given number of lowercase hex characters.
/// Mirrors `gix_hash::HexDisplay<'a>`.
pub struct HexDisplay {
    pub inner: Oid;
    pub hex_len: usize = 0;

    /// Formats the hex display into `buf` and returns the written slice.
    pub fn formatToBuf(buf: []u8): []u8 {
        let tmp = Kind.hexBuf();
        const encoded = _.inner.hexToBuf(&tmp);
        const n = if (_.hex_len < encoded.len) _.hex_len else encoded.len;
        let i: usize = 0;
        while (i < n) {
            buf[i] = encoded[i];
            i += 1;
        }
        return buf[0..n];
    }

    /// Appends the formatted hex string to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        let tmp = Kind.hexBuf();
        const encoded = _.inner.hexToBuf(&tmp);
        const n = if (_.hex_len < encoded.len) _.hex_len else encoded.len;
        appendBytes(out, encoded[0..n]);
    }

    /// Returns a newly allocated `CpVec<u8>` containing the hex text.
    pub fn toVec(): CpVec<u8> {
        let out: CpVec<u8> = CpVec<u8>.new();
        _.formatDisplay(&out);
        return out;
    }

    /// Compares this formatted hex display against a string slice `other`.
    pub fn eqStr(other: []const u8): bool {
        let tmp = Kind.hexBuf();
        const encoded = _.inner.hexToBuf(&tmp);
        const n = if (_.hex_len < encoded.len) _.hex_len else encoded.len;
        return std.mem.eql(u8, encoded[0..n], other);
    }

    /// Equality against another `HexDisplay`.
    pub fn eql(other: HexDisplay): bool {
        return _.hex_len == other.hex_len && _.inner.eql(other.inner);
    }
}

/// A borrowed reference to a hash digest identifying a Git object.
/// Mirrors `gix_hash::oid`.
pub struct Oid {
    pub bytes: []const u8;

    /// Try to create a borrowed `Oid` from a slice of bytes representing a hash digest
    /// (must be 20 bytes for SHA-1 or 32 bytes for SHA-256).
    pub static fn tryFromBytes(digest: []const u8): Oid? {
        if (digest.len == SIZE_OF_SHA1_DIGEST || digest.len == SIZE_OF_SHA256_DIGEST) {
            return Oid { bytes: digest };
        }
        return null;
    }

    /// Create an `Oid` from `value` without checking its length.
    pub static fn fromBytesUnchecked(value: []const u8): Oid {
        return Oid { bytes: value };
    }

    /// Returns a borrowed SHA-1 null `Oid` (20 zero bytes).
    pub static fn nullSha1(): Oid {
        return Oid { bytes: &NULL_SHA1_BYTES };
    }

    /// Returns a borrowed SHA-256 null `Oid` (32 zero bytes).
    pub static fn nullSha256(): Oid {
        return Oid { bytes: &NULL_SHA256_BYTES };
    }

    /// Returns a borrowed null `Oid` for the given `kind`.
    pub static fn nullRef(kind_val: Kind): Oid {
        return switch (kind_val) {
            Kind.Sha1 => Oid.nullSha1(),
            Kind.Sha256 => Oid.nullSha256(),
        };
    }

    /// Returns a borrowed SHA-1 empty blob `Oid`.
    pub static fn emptyBlobSha1(): Oid {
        return Oid { bytes: &EMPTY_BLOB_SHA1 };
    }

    /// Returns a borrowed SHA-256 empty blob `Oid`.
    pub static fn emptyBlobSha256(): Oid {
        return Oid { bytes: &EMPTY_BLOB_SHA256 };
    }

    /// Returns a borrowed SHA-1 empty tree `Oid`.
    pub static fn emptyTreeSha1(): Oid {
        return Oid { bytes: &EMPTY_TREE_SHA1 };
    }

    /// Returns a borrowed SHA-256 empty tree `Oid`.
    pub static fn emptyTreeSha256(): Oid {
        return Oid { bytes: &EMPTY_TREE_SHA256 };
    }

    /// Returns the hash `Kind` of this `Oid`.
    pub fn kind(): Kind {
        if (_.bytes.len == SIZE_OF_SHA256_DIGEST) {
            return Kind.Sha256;
        }
        return Kind.Sha1;
    }

    /// Returns the first byte of the hash (commonly used for fan-out partitioning).
    pub fn firstByte(): u8 {
        return _.bytes[0];
    }

    /// Returns the underlying raw digest bytes.
    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    /// Returns a `HexDisplay` displaying at most `hex_len` characters of this `Oid`.
    pub fn toHexWithLen(hex_len: usize): HexDisplay {
        return HexDisplay {
            inner: _,
            hex_len: hex_len,
        };
    }

    /// Returns a `HexDisplay` displaying this `Oid` in full hex.
    pub fn toHex(): HexDisplay {
        return HexDisplay {
            inner: _,
            hex_len: _.bytes.len * 2,
        };
    }

    /// Writes this `Oid` into `buf` in lowercase hex and returns the written slice.
    pub fn hexToBuf(buf: []u8): []u8 {
        return hexEncode(_.bytes, buf);
    }

    /// Appends this `Oid` in lowercase hex to `out`.
    pub fn writeHexTo(out: *CpVec<u8>) {
        let hex = Kind.hexBuf();
        const written = _.hexToBuf(&hex);
        appendBytes(out, written);
    }

    /// Compares this `Oid` in full hex against a string slice `other`.
    pub fn eqStr(other: []const u8): bool {
        return _.toHex().eqStr(other);
    }

    /// Returns `true` if this `Oid` consists of all zero bytes.
    pub fn isNull(): bool {
        return switch (_.kind()) {
            Kind.Sha1 => std.mem.eql(u8, _.bytes, &NULL_SHA1_BYTES),
            Kind.Sha256 => std.mem.eql(u8, _.bytes, &NULL_SHA256_BYTES),
        };
    }

    /// Returns `true` if this `Oid` equals the empty blob hash of its kind.
    pub fn isEmptyBlob(): bool {
        return switch (_.kind()) {
            Kind.Sha1 => std.mem.eql(u8, _.bytes, &EMPTY_BLOB_SHA1),
            Kind.Sha256 => std.mem.eql(u8, _.bytes, &EMPTY_BLOB_SHA256),
        };
    }

    /// Returns `true` if this `Oid` equals the empty tree hash of its kind.
    pub fn isEmptyTree(): bool {
        return switch (_.kind()) {
            Kind.Sha1 => std.mem.eql(u8, _.bytes, &EMPTY_TREE_SHA1),
            Kind.Sha256 => std.mem.eql(u8, _.bytes, &EMPTY_TREE_SHA256),
        };
    }

    /// Verifies that `self` matches `expected`.
    /// Mirrors `gix_hash::oid::verify` (returns `HashErrorKind.None` on match,
    /// `HashErrorKind.HashMismatch` on mismatch).
    pub fn verify(expected: Oid): HashErrorKind {
        if (_.eql(expected)) {
            return HashErrorKind.None;
        }
        return HashErrorKind.HashMismatch;
    }

    /// Equality against another `Oid`.
    pub fn eql(other: Oid): bool {
        return std.mem.eql(u8, _.bytes, other.bytes);
    }

    /// Lexicographical comparison against another `Oid`.
    pub fn cmp(other: Oid): Ordering {
        return compareBytes(_.bytes, other.bytes);
    }

    /// Computes a 64-bit hash over the raw digest bytes.
    pub fn hash(): u64 {
        return hashDigestBytes(_.bytes);
    }

    /// Writes Debug representation (`Sha1(...)` or `Sha256(...)`) to `out`.
    pub fn formatDebug(out: *CpVec<u8>) {
        switch (_.kind()) {
            Kind.Sha1 => appendBytes(out, "Sha1("),
            Kind.Sha256 => appendBytes(out, "Sha256("),
        }
        _.writeHexTo(out);
        out.push(')');
    }

    /// Writes Display representation (lowercase hex) to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        _.writeHexTo(out);
    }
}

/// Lowercase alias mirroring Rust's `gix_hash::oid`.
pub type oid = Oid;
