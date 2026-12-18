// JJ-compatible change identifiers (`ChangeId`) and reverse-hex formatting (`ReverseHexDisplay`).
// 1:1 port of `gix-hash/src/change_id.rs`.

const std = @import("std");
import { CpVec } from "cap:col";
import {
    Kind,
    Ordering,
    HashErrorKind,
    compareBytes,
    hashDigestBytes,
    reverseHexToHex,
    encodeReverseHex,
    appendBytes,
} from "./kind.cp";
import { Oid } from "./oid.cp";
import { ObjectId } from "./objectId.cp";

/// Result of parsing a `ChangeId` from reverse-hex.
pub struct DecodeChangeIdResult {
    pub ok: bool = false;
    pub value: ChangeId = ChangeId {};
    pub err_kind: HashErrorKind = HashErrorKind.None;
}

/// A utility able to format a `ChangeId` or `Prefix` with a given number of
/// Jujutsu reverse-hex characters (`z` through `k`).
/// Mirrors `gix_hash::change_id::ReverseHexDisplay<'a>`.
pub struct ReverseHexDisplay {
    pub inner: ObjectId = ObjectId {};
    pub hex_len: usize = 0;

    /// Constructs a `ReverseHexDisplay` from an `ObjectId` and character count `hex_len`.
    pub static fn new(inner: ObjectId, hex_len: usize): ReverseHexDisplay {
        return ReverseHexDisplay {
            inner: inner,
            hex_len: hex_len,
        };
    }

    /// Formats the reverse-hex characters into `buf` and returns the written slice.
    pub fn formatToBuf(buf: []u8): []u8 {
        let tmp = Kind.hexBuf();
        const encoded = encodeReverseHex(_.inner.asSlice(), &tmp);
        const n = if (_.hex_len < encoded.len) _.hex_len else encoded.len;
        let i: usize = 0;
        while (i < n) {
            buf[i] = encoded[i];
            i += 1;
        }
        return buf[0..n];
    }

    /// Appends the reverse-hex text to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        let tmp = Kind.hexBuf();
        const encoded = encodeReverseHex(_.inner.asSlice(), &tmp);
        const n = if (_.hex_len < encoded.len) _.hex_len else encoded.len;
        appendBytes(out, encoded[0..n]);
    }

    /// Returns a newly allocated `CpVec<u8>` containing the reverse-hex text.
    pub fn toVec(): CpVec<u8> {
        let out: CpVec<u8> = CpVec<u8>.new();
        _.formatDisplay(&out);
        return out;
    }

    /// Returns `true` if this display equals `other`.
    pub fn eqStr(other: []const u8): bool {
        let tmp = Kind.hexBuf();
        const encoded = encodeReverseHex(_.inner.asSlice(), &tmp);
        const n = if (_.hex_len < encoded.len) _.hex_len else encoded.len;
        return std.mem.eql(u8, encoded[0..n], other);
    }

    /// Equality against another `ReverseHexDisplay`.
    pub fn eql(other: ReverseHexDisplay): bool {
        return _.hex_len == other.hex_len && _.inner.eql(other.inner);
    }
}

/// An object hash used as stable identifier for a change.
///
/// Its raw bytes are identical to the wrapped `ObjectId`, but its textual form
/// uses Jujutsu's reverse-hex alphabet `z` through `k` instead of `0` through `f`.
/// Mirrors `gix_hash::ChangeId`.
pub struct ChangeId {
    pub inner: ObjectId = ObjectId {};

    /// Wraps an `ObjectId` as a `ChangeId`.
    pub static fn fromObjectId(id: ObjectId): ChangeId {
        return ChangeId { inner: id };
    }

    /// Creates a `ChangeId` from a borrowed `Oid`.
    pub static fn fromOid(v: Oid): ChangeId {
        return ChangeId { inner: ObjectId.fromOid(v) };
    }

    /// Parse a complete SHA-1 (40 chars) or SHA-256 (64 chars) hash written
    /// with Jujutsu's reverse-hex alphabet (`k..=z` / `K..=Z`).
    /// Mirrors `ChangeId::from_reverse_hex`.
    pub static fn fromReverseHex(buffer: []const u8): DecodeChangeIdResult {
        const len = buffer.len;
        const kind_opt = Kind.fromHexLen(len);
        if (kind_opt == null || kind_opt.?.lenInHex() != len) {
            return DecodeChangeIdResult {
                ok: false,
                value: ChangeId {},
                err_kind: HashErrorKind.InvalidLength,
            };
        }

        let hex = Kind.hexBuf();
        if (!reverseHexToHex(buffer, hex[0..len])) {
            return DecodeChangeIdResult {
                ok: false,
                value: ChangeId {},
                err_kind: HashErrorKind.InvalidHexChar,
            };
        }

        const decoded = ObjectId.fromHex(hex[0..len]);
        if (!decoded.ok) {
            return DecodeChangeIdResult {
                ok: false,
                value: ChangeId {},
                err_kind: decoded.err_kind,
            };
        }
        return DecodeChangeIdResult {
            ok: true,
            value: ChangeId { inner: decoded.value },
            err_kind: HashErrorKind.None,
        };
    }

    /// Parses a `ChangeId` from a reverse-hex string (`FromStr`).
    pub static fn fromStr(s: []const u8): DecodeChangeIdResult {
        return ChangeId.fromReverseHex(s);
    }

    /// Extracts the inner `ObjectId`.
    pub fn intoObjectId(): ObjectId {
        return _.inner;
    }

    /// Returns the hash `Kind`.
    pub fn kind(): Kind {
        return _.inner.kind();
    }

    /// Returns the raw digest byte slice.
    pub fn asBytes(): []const u8 {
        return _.inner.asSlice();
    }

    /// Returns a `ReverseHexDisplay` displaying this ID in full reverse-hex.
    pub fn toReverseHex(): ReverseHexDisplay {
        return ReverseHexDisplay.new(_.inner, _.inner.kind().lenInHex());
    }

    /// Returns a `ReverseHexDisplay` displaying at most `len` reverse-hex characters.
    pub fn toReverseHexWithLen(len: usize): ReverseHexDisplay {
        return ReverseHexDisplay.new(_.inner, len);
    }

    /// Compares this `ChangeId`'s full reverse-hex text against `other`.
    pub fn eqStr(other: []const u8): bool {
        return _.toReverseHex().eqStr(other);
    }

    /// Equality against another `ChangeId`.
    pub fn eql(other: ChangeId): bool {
        return _.inner.eql(other.inner);
    }

    /// Lexicographical comparison.
    pub fn cmp(other: ChangeId): Ordering {
        return _.inner.cmp(other.inner);
    }

    /// Computes 64-bit hash over the digest bytes.
    pub fn hash(): u64 {
        return hashDigestBytes(_.inner.asSlice());
    }

    /// Writes Display representation (full reverse-hex) to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        _.toReverseHex().formatDisplay(out);
    }
}
