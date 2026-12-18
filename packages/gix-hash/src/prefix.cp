// Partial git object ID prefixes (`Prefix`) with hex & reverse-hex parsing and comparison.
// 1:1 port of `gix-hash/src/prefix.rs`.

const std = @import("std");
import { CpVec } from "cap:col";
import {
    Kind,
    Ordering,
    HashErrorKind,
    HEX_ALPHABET,
    compareBytes,
    hashDigestBytes,
    hexEncode,
    hexDecode,
    reverseHexToHex,
    appendBytes,
} from "./kind.cp";
import { Oid } from "./oid.cp";
import { ObjectId } from "./objectId.cp";
import { ChangeId, ReverseHexDisplay } from "./changeId.cp";

/// Minimum allowed prefix length in hex characters (`Prefix::MIN_HEX_LEN = 4`).
pub const PREFIX_MIN_HEX_LEN: usize = 4;

/// Result of constructing or parsing a `Prefix`.
pub struct PrefixResult {
    pub ok: bool = false;
    pub value: Prefix = Prefix {};
    pub err_kind: HashErrorKind = HashErrorKind.None;
}

/// A partial, owned hash possibly identifying an object uniquely, whose
/// non-prefix bytes and trailing nibble (for odd lengths) are zeroed.
///
/// Mirrors `gix_hash::Prefix`.
pub struct Prefix {
    pub bytes: ObjectId = ObjectId {};
    pub hex_len: usize = 0;

    /// Create a new `Prefix` by taking a full `ObjectId` and truncating it to `hex_len`.
    /// Requires `4 <= hex_len <= id.kind().lenInHex()`.
    /// Mirrors `Prefix::new`.
    pub static fn new(id: ObjectId, hex_len: usize): PrefixResult {
        if (hex_len > id.kind().lenInHex()) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.PrefixTooLong };
        }
        if (hex_len < PREFIX_MIN_HEX_LEN) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.PrefixTooShort };
        }
        let pref = ObjectId.nullId(id.kind());
        let dst = pref.asMutSlice();
        const src = id.asSlice();
        const copy_len = (hex_len + 1) / 2;
        let i: usize = 0;
        while (i < copy_len) {
            dst[i] = src[i];
            i += 1;
        }
        if (hex_len % 2 == 1) {
            dst[hex_len / 2] = dst[hex_len / 2] & 0xf0;
        }
        return PrefixResult {
            ok: true,
            value: Prefix { bytes: pref, hex_len: hex_len },
            err_kind: HashErrorKind.None,
        };
    }

    /// Create a `Prefix` from a borrowed `Oid` and `hex_len`.
    pub static fn fromOid(id: Oid, hex_len: usize): PrefixResult {
        return Prefix.new(ObjectId.fromOid(id), hex_len);
    }

    /// Create a full-length `Prefix` from an `ObjectId` (`From<ObjectId> for Prefix`).
    pub static fn fromObjectId(id: ObjectId): Prefix {
        return Prefix {
            bytes: id,
            hex_len: id.kind().lenInHex(),
        };
    }

    /// Create a full-length `Prefix` from a `ChangeId` (`From<ChangeId> for Prefix`).
    pub static fn fromChangeId(cid: ChangeId): Prefix {
        return Prefix.fromObjectId(cid.intoObjectId());
    }

    /// Create a byte-aligned `Prefix` from raw byte range `start..end` of `id`.
    /// Mirrors `oid::to_prefix(range)`.
    pub static fn fromByteRange(id: ObjectId, start: usize, end: usize): Prefix {
        const src = id.asSlice();
        const clamped_end = if (end <= src.len) end else src.len;
        const clamped_start = if (start <= clamped_end) start else clamped_end;
        const selected = src[clamped_start..clamped_end];
        let pref = ObjectId.nullId(id.kind());
        let dst = pref.asMutSlice();
        let i: usize = 0;
        while (i < selected.len) {
            dst[i] = selected[i];
            i += 1;
        }
        return Prefix {
            bytes: pref,
            hex_len: selected.len * 2,
        };
    }

    /// Create a `Prefix` from a hexadecimal string requiring at least 4 characters.
    /// Mirrors `Prefix::from_hex`.
    pub static fn fromHex(value: []const u8): PrefixResult {
        if (value.len < PREFIX_MIN_HEX_LEN) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.PrefixTooShort };
        }
        return Prefix.fromHexNonempty(value);
    }

    /// Create a `Prefix` from any non-empty hexadecimal string up to 64 characters.
    /// Mirrors `Prefix::from_hex_nonempty`.
    pub static fn fromHexNonempty(value: []const u8): PrefixResult {
        const hex_len = value.len;
        if (hex_len > Kind.longest().lenInHex()) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.PrefixTooLong };
        }
        if (hex_len == 0) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.PrefixTooShort };
        }
        const kind_val = Kind.fromHexLen(hex_len).?;
        let obj = ObjectId.nullId(kind_val);
        let dst = obj.asMutSlice();
        const copy_len = (hex_len + 1) / 2;
        let ok = false;
        if (hex_len % 2 == 0) {
            ok = hexDecode(value, dst[0..copy_len]);
        } else {
            let padded = Kind.hexBuf();
            let i: usize = 0;
            while (i < hex_len) {
                padded[i] = value[i];
                i += 1;
            }
            padded[hex_len] = '0';
            ok = hexDecode(padded[0..(hex_len + 1)], dst[0..copy_len]);
        }
        if (!ok) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.InvalidHexChar };
        }
        return PrefixResult {
            ok: true,
            value: Prefix { bytes: obj, hex_len: hex_len },
            err_kind: HashErrorKind.None,
        };
    }

    /// Create a `Prefix` from a reverse-hex string requiring at least 4 characters.
    /// Mirrors `Prefix::from_reverse_hex`.
    pub static fn fromReverseHex(value: []const u8): PrefixResult {
        if (value.len < PREFIX_MIN_HEX_LEN) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.PrefixTooShort };
        }
        return Prefix.fromReverseHexNonempty(value);
    }

    /// Create a `Prefix` from a non-empty reverse-hex string up to 64 characters.
    /// Mirrors `Prefix::from_reverse_hex_nonempty`.
    pub static fn fromReverseHexNonempty(value: []const u8): PrefixResult {
        const hex_len = value.len;
        if (hex_len > Kind.longest().lenInHex()) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.PrefixTooLong };
        }
        if (hex_len == 0) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.PrefixTooShort };
        }
        let hex = Kind.hexBuf();
        if (!reverseHexToHex(value, hex[0..hex_len])) {
            return PrefixResult { ok: false, value: Prefix {}, err_kind: HashErrorKind.InvalidHexChar };
        }
        return Prefix.fromHexNonempty(hex[0..hex_len]);
    }

    /// Writes this prefix into `buf` as lowercase hex and returns the written slice.
    /// Mirrors `Prefix::hex_to_buf`.
    pub fn hexToBuf(buf: []u8): []u8 {
        const complete_bytes = _.hex_len / 2;
        const complete_hex_len = complete_bytes * 2;
        const raw = _.bytes.asSlice();
        if (complete_bytes != 0) {
            * = hexEncode(raw[0..complete_bytes], buf[0..complete_hex_len]);
        }
        if (_.hex_len % 2 == 1) {
            buf[complete_hex_len] = HEX_ALPHABET[@as(usize, @intCast(raw[complete_bytes] >> 4))];
        }
        return buf[0.._.hex_len];
    }

    /// Appends this prefix as lowercase hexadecimal characters to `out`.
    /// Mirrors `Prefix::write_hex_to`.
    pub fn writeHexTo(out: *CpVec<u8>) {
        let buf = Kind.hexBuf();
        const written = _.hexToBuf(&buf);
        appendBytes(out, written);
    }

    /// Returns a newly allocated `CpVec<u8>` containing the prefix hex text.
    pub fn toHexVec(): CpVec<u8> {
        let out: CpVec<u8> = CpVec<u8>.new();
        _.writeHexTo(&out);
        return out;
    }

    /// Returns the prefix's underlying `ObjectId` (with trailing bits zeroed).
    pub fn asObjectId(): ObjectId {
        return _.bytes;
    }

    /// Returns the number of hex characters in this prefix.
    pub fn hexLen(): usize {
        return _.hex_len;
    }

    /// Compares this prefix against a full candidate `ObjectId`, considering only
    /// the prefix bits and ignoring everything beyond `hex_len`.
    /// Mirrors `Prefix::cmp_oid`.
    pub fn cmpObjectId(candidate: ObjectId): Ordering {
        const common_len = _.hex_len / 2;
        const self_raw = _.bytes.asSlice();
        const cand_raw = candidate.asSlice();
        const prefix_ord = compareBytes(self_raw[0..common_len], cand_raw[0..common_len]);
        if (prefix_ord != Ordering.Equal) {
            return prefix_ord;
        }
        if (_.hex_len % 2 == 1) {
            const half_idx = _.hex_len / 2;
            const a = self_raw[half_idx];
            const b = cand_raw[half_idx] & 0xf0;
            if (a < b) return Ordering.Less;
            if (a > b) return Ordering.Greater;
        }
        return Ordering.Equal;
    }

    /// Compares this prefix against a borrowed candidate `Oid`.
    pub fn cmpOid(candidate: Oid): Ordering {
        return _.cmpObjectId(ObjectId.fromOid(candidate));
    }

    /// Returns a `ReverseHexDisplay` displaying this prefix in JJ reverse-hex notation.
    pub fn toReverseHex(): ReverseHexDisplay {
        return ReverseHexDisplay.new(_.bytes, _.hex_len);
    }

    /// Compares this prefix's hex representation against `other`.
    pub fn eqStr(other: []const u8): bool {
        let buf = Kind.hexBuf();
        const written = _.hexToBuf(&buf);
        return std.mem.eql(u8, written, other);
    }

    /// Equality against another `Prefix`.
    pub fn eql(other: Prefix): bool {
        return _.hex_len == other.hex_len && _.bytes.eql(other.bytes);
    }

    /// Computes 64-bit hash.
    pub fn hash(): u64 {
        return hashDigestBytes(_.bytes.asSlice()) ^ (_.hex_len as u64);
    }

    /// Writes Display representation to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        _.writeHexTo(out);
    }
}
