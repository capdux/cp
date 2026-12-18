// Owned git object ID (`ObjectId`) supporting SHA-1 and SHA-256.
// 1:1 port of `gix-hash/src/object_id.rs`.

const std = @import("std");
import { CpVec } from "cap:col";
import {
    Kind,
    Ordering,
    HashErrorKind,
    SIZE_OF_SHA1_DIGEST,
    SIZE_OF_SHA1_HEX_DIGEST,
    SIZE_OF_SHA256_DIGEST,
    SIZE_OF_SHA256_HEX_DIGEST,
    EMPTY_BLOB_SHA1,
    EMPTY_TREE_SHA1,
    EMPTY_BLOB_SHA256,
    EMPTY_TREE_SHA256,
    NULL_SHA1_BYTES,
    NULL_SHA256_BYTES,
    compareBytes,
    hashDigestBytes,
    hexEncode,
    hexDecode,
    appendBytes,
} from "./kind.cp";
import { Oid, HexDisplay } from "./oid.cp";

/// Result of decoding an `ObjectId` from hex or bytes.
pub struct DecodeObjectIdResult {
    pub ok: bool = false;
    pub value: ObjectId = ObjectId {};
    pub err_kind: HashErrorKind = HashErrorKind.None;
}

/// An owned hash digest identifying Git objects (`Sha1` or `Sha256`).
/// Mirrors `gix_hash::ObjectId`.
pub struct ObjectId {
    pub kind_val: Kind = Kind.Sha1;
    pub buf: [32]u8 = [0; 32];

    /// Creates an `ObjectId` from a 20-byte SHA-1 array.
    pub static fn newSha1(digest: [20]u8): ObjectId {
        let out = ObjectId { kind_val: Kind.Sha1, buf: [0; 32] };
        let i: usize = 0;
        while (i < SIZE_OF_SHA1_DIGEST) {
            out.buf[i] = digest[i];
            i += 1;
        }
        return out;
    }

    /// Creates an `ObjectId` from a 32-byte SHA-256 array.
    pub static fn newSha256(digest: [32]u8): ObjectId {
        return ObjectId { kind_val: Kind.Sha256, buf: digest };
    }

    /// Creates a SHA-1 `ObjectId` from a 20-byte slice.
    pub static fn from20Bytes(b: []const u8): ObjectId {
        let out = ObjectId { kind_val: Kind.Sha1, buf: [0; 32] };
        const n = if (b.len < SIZE_OF_SHA1_DIGEST) b.len else SIZE_OF_SHA1_DIGEST;
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = b[i];
            i += 1;
        }
        return out;
    }

    /// Creates a SHA-256 `ObjectId` from a 32-byte slice.
    pub static fn from32Bytes(b: []const u8): ObjectId {
        let out = ObjectId { kind_val: Kind.Sha256, buf: [0; 32] };
        const n = if (b.len < SIZE_OF_SHA256_DIGEST) b.len else SIZE_OF_SHA256_DIGEST;
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = b[i];
            i += 1;
        }
        return out;
    }

    /// Attempts to create an `ObjectId` from raw digest bytes (20 or 32 bytes).
    /// Mirrors `TryFrom<&[u8]> for ObjectId`.
    pub static fn tryFromBytes(bytes: []const u8): ObjectId? {
        if (bytes.len == SIZE_OF_SHA1_DIGEST) {
            return ObjectId.from20Bytes(bytes);
        }
        if (bytes.len == SIZE_OF_SHA256_DIGEST) {
            return ObjectId.from32Bytes(bytes);
        }
        return null;
    }

    /// Converts a borrowed `Oid` into an owned `ObjectId`.
    pub static fn fromOid(v: Oid): ObjectId {
        return switch (v.kind()) {
            Kind.Sha1 => ObjectId.from20Bytes(v.asBytes()),
            Kind.Sha256 => ObjectId.from32Bytes(v.asBytes()),
        };
    }

    /// Creates an `ObjectId` from a 40-byte (SHA-1) or 64-byte (SHA-256)
    /// hexadecimal slice. Mirrors `ObjectId::from_hex`.
    pub static fn fromHex(buffer: []const u8): DecodeObjectIdResult {
        if (buffer.len == SIZE_OF_SHA1_HEX_DIGEST) {
            let out = ObjectId { kind_val: Kind.Sha1, buf: [0; 32] };
            if (!hexDecode(buffer, out.buf[0..SIZE_OF_SHA1_DIGEST])) {
                return DecodeObjectIdResult { ok: false, value: ObjectId {}, err_kind: HashErrorKind.InvalidHexChar };
            }
            return DecodeObjectIdResult { ok: true, value: out, err_kind: HashErrorKind.None };
        }
        if (buffer.len == SIZE_OF_SHA256_HEX_DIGEST) {
            let out = ObjectId { kind_val: Kind.Sha256, buf: [0; 32] };
            if (!hexDecode(buffer, out.buf[0..SIZE_OF_SHA256_DIGEST])) {
                return DecodeObjectIdResult { ok: false, value: ObjectId {}, err_kind: HashErrorKind.InvalidHexChar };
            }
            return DecodeObjectIdResult { ok: true, value: out, err_kind: HashErrorKind.None };
        }
        return DecodeObjectIdResult { ok: false, value: ObjectId {}, err_kind: HashErrorKind.InvalidLength };
    }

    /// Parses an `ObjectId` from a hexadecimal string slice (`FromStr`).
    pub static fn fromStr(s: []const u8): DecodeObjectIdResult {
        return ObjectId.fromHex(s);
    }

    /// Returns the hash of an empty blob for `hash_kind`.
    pub static fn emptyBlob(hash_kind: Kind): ObjectId {
        return switch (hash_kind) {
            Kind.Sha1 => ObjectId.newSha1(EMPTY_BLOB_SHA1),
            Kind.Sha256 => ObjectId.newSha256(EMPTY_BLOB_SHA256),
        };
    }

    /// Returns the hash of an empty tree for `hash_kind`.
    pub static fn emptyTree(hash_kind: Kind): ObjectId {
        return switch (hash_kind) {
            Kind.Sha1 => ObjectId.newSha1(EMPTY_TREE_SHA1),
            Kind.Sha256 => ObjectId.newSha256(EMPTY_TREE_SHA256),
        };
    }

    /// Returns an all-zero SHA-1 `ObjectId`.
    pub static fn nullSha1(): ObjectId {
        return ObjectId { kind_val: Kind.Sha1, buf: [0; 32] };
    }

    /// Returns an all-zero SHA-256 `ObjectId`.
    pub static fn nullSha256(): ObjectId {
        return ObjectId { kind_val: Kind.Sha256, buf: [0; 32] };
    }

    /// Returns an all-zero `ObjectId` of the specified `hash_kind`.
    pub static fn nullId(hash_kind: Kind): ObjectId {
        return switch (hash_kind) {
            Kind.Sha1 => ObjectId.nullSha1(),
            Kind.Sha256 => ObjectId.nullSha256(),
        };
    }

    /// Returns the `Kind` of hash stored in this `ObjectId`.
    pub fn kind(): Kind {
        return _.kind_val;
    }

    /// Returns the raw digest byte slice (20 bytes for SHA-1, 32 bytes for SHA-256).
    pub fn asSlice(): []const u8 {
        return _.buf[0.._.kind_val.lenInBytes()];
    }

    /// Alias for `asSlice()` matching `oid::as_bytes()`.
    pub fn asBytes(): []const u8 {
        return _.buf[0.._.kind_val.lenInBytes()];
    }

    /// Returns the raw mutable byte slice representing this hash.
    pub fn asMutSlice(*_): []u8 {
        return _.buf[0.._.kind_val.lenInBytes()];
    }

    /// Borrows this `ObjectId` as an `Oid`.
    pub fn asOid(): Oid {
        return Oid.fromBytesUnchecked(_.asSlice());
    }

    /// Returns the first byte of the hash.
    pub fn firstByte(): u8 {
        return _.buf[0];
    }

    /// Returns `true` if this hash consists of all zero bytes.
    pub fn isNull(): bool {
        return switch (_.kind_val) {
            Kind.Sha1 => std.mem.eql(u8, _.asSlice(), &NULL_SHA1_BYTES),
            Kind.Sha256 => std.mem.eql(u8, _.asSlice(), &NULL_SHA256_BYTES),
        };
    }

    /// Returns `true` if this hash equals the empty blob hash of its kind.
    pub fn isEmptyBlob(): bool {
        return switch (_.kind_val) {
            Kind.Sha1 => std.mem.eql(u8, _.asSlice(), &EMPTY_BLOB_SHA1),
            Kind.Sha256 => std.mem.eql(u8, _.asSlice(), &EMPTY_BLOB_SHA256),
        };
    }

    /// Returns `true` if this hash equals the empty tree hash of its kind.
    pub fn isEmptyTree(): bool {
        return switch (_.kind_val) {
            Kind.Sha1 => std.mem.eql(u8, _.asSlice(), &EMPTY_TREE_SHA1),
            Kind.Sha256 => std.mem.eql(u8, _.asSlice(), &EMPTY_TREE_SHA256),
        };
    }

    /// Writes this `ObjectId` in lowercase hex into `dst` and returns the written slice.
    pub fn hexToBuf(dst: []u8): []u8 {
        return hexEncode(_.asSlice(), dst);
    }

    /// Appends this `ObjectId` in lowercase hex to `out`.
    pub fn writeHexTo(out: *CpVec<u8>) {
        let hex = Kind.hexBuf();
        const written = _.hexToBuf(&hex);
        appendBytes(out, written);
    }

    pub fn toHexInto(out: *[64]u8): []const u8 {
        return _.hexToBuf(out);
    }

    /// Returns a newly allocated `CpVec<u8>` containing the full lowercase hex string.
    pub fn toHexVec(): CpVec<u8> {
        let out: CpVec<u8> = CpVec<u8>.new();
        _.writeHexTo(&out);
        return out;
    }

    /// Returns `true` if this `ObjectId` equals the full hex string `other`.
    pub fn eqStr(other: []const u8): bool {
        let hex = Kind.hexBuf();
        const written = _.hexToBuf(&hex);
        return std.mem.eql(u8, written, other);
    }

    /// Verifies that `self` matches `expected`.
    pub fn verify(expected: ObjectId): HashErrorKind {
        if (_.eql(expected)) return HashErrorKind.None;
        return HashErrorKind.HashMismatch;
    }

    /// Equality against another `ObjectId`.
    pub fn eql(other: ObjectId): bool {
        if (_.kind_val != other.kind_val) return false;
        return std.mem.eql(u8, _.asSlice(), other.asSlice());
    }

    /// Equality against a borrowed `Oid`.
    pub fn eqlOid(other: Oid): bool {
        return std.mem.eql(u8, _.asSlice(), other.asBytes());
    }

    /// Lexicographical comparison against another `ObjectId`.
    pub fn cmp(other: ObjectId): Ordering {
        if (_.kind_val != other.kind_val) {
            return if (_.kind_val.toU8() < other.kind_val.toU8()) Ordering.Less else Ordering.Greater;
        }
        return compareBytes(_.asSlice(), other.asSlice());
    }

    /// Computes a 64-bit hash over the digest bytes.
    pub fn hash(): u64 {
        return hashDigestBytes(_.asSlice());
    }

    /// Writes Debug representation (`Sha1(...)` or `Sha256(...)`) to `out`.
    pub fn formatDebug(out: *CpVec<u8>) {
        switch (_.kind_val) {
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
