// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Builder type for constructing and mutating UUIDs mirroring Rust uuid/src/builder.rs.

import { UuidError, ErrorKindTag, strEq } from "./error.cp";
import { Bytes, Uuid, Variant, Version } from "./uuid.cp";
import {
    encodeGregorianTimestamp,
    encodeSortedGregorianTimestamp,
    encodeUnixTimestampMillis,
} from "./timestamp.cp";

const FEATURE_TEST: bool = true;

/// A builder for creating a UUID.
///
/// This type is useful if you need to mutate individual fields of a [`Uuid`]
/// while constructing it, or construct UUIDs of any version directly from
/// caller-supplied bytes/timestamps without implicit RNG or clock dependencies.
///
/// Mirrors Rust `uuid::Builder`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Builder {
    /// Underlying UUID being constructed.
    pub inner: Uuid,

    /// Creates a `Builder` using the supplied 16-byte array.
    pub static fn fromBytes(b: Bytes): Builder {
        return Builder { inner: Uuid.fromBytes(b) };
    }

    /// Creates a `Builder` using the supplied bytes in little-endian field order.
    pub static fn fromBytesLe(b: Bytes): Builder {
        return Builder { inner: Uuid.fromBytesLe(b) };
    }

    /// Creates a `Builder` for a version 1 UUID using the supplied Gregorian timestamp,
    /// 14-bit counter, and 6-byte node ID.
    pub static fn fromGregorianTimestamp(ticks: u64, counter: u16, node_id: [6]u8): Builder {
        return Builder { inner: encodeGregorianTimestamp(ticks, counter, node_id) };
    }

    /// Deprecated alias for [`Builder.fromGregorianTimestamp`].
    pub static fn fromRfc4122Timestamp(ticks: u64, counter: u16, node_id: [6]u8): Builder {
        return Builder.fromGregorianTimestamp(ticks, counter, node_id);
    }

    /// Creates a `Builder` for a version 3 UUID using the supplied MD5 hashed bytes.
    pub static fn fromMd5Bytes(md5_bytes: Bytes): Builder {
        return Builder { inner: Uuid.fromBytes(md5_bytes) }
            .withVariant(Variant.RFC4122)
            .withVersion(Version.Md5);
    }

    /// Creates a `Builder` for a version 4 UUID using the supplied random bytes.
    ///
    /// Sets the appropriate RFC 9562 variant (`10xx`) and version (`4`) bits.
    pub static fn fromRandomBytes(random_bytes: Bytes): Builder {
        return Builder { inner: Uuid.fromBytes(random_bytes) }
            .withVariant(Variant.RFC4122)
            .withVersion(Version.Random);
    }

    /// Creates a `Builder` for a version 5 UUID using the supplied SHA-1 hashed bytes.
    pub static fn fromSha1Bytes(sha1_bytes: Bytes): Builder {
        return Builder { inner: Uuid.fromBytes(sha1_bytes) }
            .withVariant(Variant.RFC4122)
            .withVersion(Version.Sha1);
    }

    /// Creates a `Builder` for a version 6 sortable UUID using the supplied Gregorian
    /// timestamp, 14-bit counter, and 6-byte node ID.
    pub static fn fromSortedGregorianTimestamp(ticks: u64, counter: u16, node_id: [6]u8): Builder {
        return Builder { inner: encodeSortedGregorianTimestamp(ticks, counter, node_id) };
    }

    /// Deprecated alias for [`Builder.fromSortedGregorianTimestamp`].
    pub static fn fromSortedRfc4122Timestamp(ticks: u64, counter: u16, node_id: [6]u8): Builder {
        return Builder.fromSortedGregorianTimestamp(ticks, counter, node_id);
    }

    /// Creates a `Builder` for a version 7 UUID using the supplied 48-bit Unix millisecond
    /// timestamp and 10 counter/random bytes.
    pub static fn fromUnixTimestampMillis(millis: u64, counter_random_bytes: [10]u8): Builder {
        return Builder { inner: encodeUnixTimestampMillis(millis, counter_random_bytes) };
    }

    /// Creates a `Builder` for a version 8 UUID using the supplied user-defined bytes.
    pub static fn fromCustomBytes(custom_bytes: Bytes): Builder {
        return Builder.fromBytes(custom_bytes)
            .withVariant(Variant.RFC4122)
            .withVersion(Version.Custom);
    }

    /// Creates a `Builder` from a byte slice, failing if `b.len != 16`.
    pub static fn fromSlice(b: []const u8): BuilderResult {
        const res = Uuid.fromSlice(b);
        if (res.isOk()) {
            return BuilderResult.okVal(Builder { inner: res.value });
        }
        return BuilderResult.fail(res.err);
    }

    /// Creates a `Builder` from a byte slice in little-endian field order, failing if `b.len != 16`.
    pub static fn fromSliceLe(b: []const u8): BuilderResult {
        const res = Uuid.fromSliceLe(b);
        if (res.isOk()) {
            return BuilderResult.okVal(Builder { inner: res.value });
        }
        return BuilderResult.fail(res.err);
    }

    /// Creates a `Builder` from four field values in big-endian order.
    pub static fn fromFields(d1: u32, d2: u16, d3: u16, d4: [8]u8): Builder {
        return Builder { inner: Uuid.fromFields(d1, d2, d3, d4) };
    }

    /// Creates a `Builder` from four field values in little-endian order.
    pub static fn fromFieldsLe(d1: u32, d2: u16, d3: u16, d4: [8]u8): Builder {
        return Builder { inner: Uuid.fromFieldsLe(d1, d2, d3, d4) };
    }

    /// Creates a `Builder` from a 128-bit big-endian value.
    pub static fn fromU128(v: u128): Builder {
        return Builder { inner: Uuid.fromU128(v) };
    }

    /// Creates a `Builder` from a 128-bit little-endian value.
    pub static fn fromU128Le(v: u128): Builder {
        return Builder { inner: Uuid.fromU128Le(v) };
    }

    /// Creates a `Builder` initialized with [`Uuid.nil()`].
    pub static fn nil(): Builder {
        return Builder { inner: Uuid.nil() };
    }

    /// Specifies the variant of the UUID, returning a new `Builder` by value.
    pub fn withVariant(v: Variant): Builder {
        let out = _;
        const byte: u8 = out.inner.bytes[8];
        out.inner.bytes[8] = switch (v) {
            .NCS => byte & 0x7F,
            .RFC4122 => (byte & 0x3F) | 0x80,
            .Microsoft => (byte & 0x1F) | 0xC0,
            .Future => byte | 0xE0,
        };
        return out;
    }

    /// Mutates the variant of the UUID in place.
    pub fn setVariant(*_, v: Variant) {
        const updated = _.withVariant(v);
        _.inner = updated.inner;
    }

    /// Specifies the version number of the UUID, returning a new `Builder` by value.
    pub fn withVersion(v: Version): Builder {
        let out = _;
        const ver_nibble: u8 = switch (v) {
            .Nil => 0,
            .Mac => 1,
            .Dce => 2,
            .Md5 => 3,
            .Random => 4,
            .Sha1 => 5,
            .SortMac => 6,
            .SortRand => 7,
            .Custom => 8,
            .Max => 0x0F,
        };
        out.inner.bytes[6] = (out.inner.bytes[6] & 0x0F) | (ver_nibble << 4);
        return out;
    }

    /// Mutates the version number of the UUID in place.
    pub fn setVersion(*_, v: Version) {
        const updated = _.withVersion(v);
        _.inner = updated.inner;
    }

    /// Returns a copy of the underlying [`Uuid`].
    pub fn asUuid(): Uuid {
        return _.inner;
    }

    /// Consumes the builder and returns the constructed [`Uuid`].
    pub fn intoUuid(): Uuid {
        return _.inner;
    }
}

/// Result wrapper for fallible `Builder` constructors (`fromSlice`, `fromSliceLe`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BuilderResult {
    /// True if construction succeeded.
    pub is_ok: bool,
    /// Resulting `Builder` when `is_ok == true`.
    pub value: Builder,
    /// Error when `is_ok == false`.
    pub err: UuidError,

    /// Constructs a successful `BuilderResult`.
    pub static fn okVal(b: Builder): BuilderResult {
        return BuilderResult { is_ok: true, value: b, err: UuidError.nilErr() };
    }

    /// Constructs a failed `BuilderResult`.
    pub static fn fail(e: UuidError): BuilderResult {
        return BuilderResult { is_ok: false, value: Builder.nil(), err: e };
    }

    /// Returns true if `Ok`.
    pub fn isOk(): bool { return _.is_ok; }

    /// Returns true if `Err`.
    pub fn isErr(): bool { return !_.is_ok; }
}

/// Self-test suite verifying all [`Builder`] constructors and mutators.
@cfg(FEATURE_TEST)
pub fn runBuilderSelfTests(): bool {
    const raw: [16]u8 = [
        70, 235, 208, 238, 14, 109, 67, 201,
        185, 13, 204, 195, 90, 145, 63, 62,
    ];

    // fromRandomBytes sets v4 + RFC4122
    const u_rand = Builder.fromRandomBytes(raw).intoUuid();
    if (ver := u_rand.getVersion()) {
        if (ver != Version.Random) { return false; }
    } else {
        return false;
    }
    if (u_rand.getVariant() != Variant.RFC4122) { return false; }

    // fromMd5Bytes sets v3 + RFC4122
    const u_md5 = Builder.fromMd5Bytes(raw).intoUuid();
    if (u_md5.getVersionNum() != 3 || u_md5.getVariant() != Variant.RFC4122) { return false; }

    // fromSha1Bytes sets v5 + RFC4122
    const u_sha1 = Builder.fromSha1Bytes(raw).intoUuid();
    if (u_sha1.getVersionNum() != 5 || u_sha1.getVariant() != Variant.RFC4122) { return false; }

    // fromCustomBytes sets v8 + RFC4122
    const u_custom = Builder.fromCustomBytes(raw).intoUuid();
    if (u_custom.getVersionNum() != 8 || u_custom.getVariant() != Variant.RFC4122) { return false; }

    // setVariant / setVersion in-place mutation
    let b = Builder.nil();
    b.setVariant(Variant.Microsoft);
    b.setVersion(Version.Dce);
    const u_mut = b.asUuid();
    if (u_mut.getVariant() != Variant.Microsoft || u_mut.getVersionNum() != 2) { return false; }

    // fromSlice / fromSliceLe
    const br_ok = Builder.fromSlice(raw[0..16]);
    if (!br_ok.isOk() || !br_ok.value.intoUuid().equals(Uuid.fromBytes(raw))) { return false; }
    const br_err = Builder.fromSlice(raw[0..8]);
    if (!br_err.isErr() || br_err.err.kind.tag != ErrorKindTag.ParseByteLength) { return false; }

    // fromFields / fromFieldsLe / fromU128 / fromU128Le
    const d4: [8]u8 = [0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8];
    const u_f = Builder.fromFields(0xa1a2a3a4, 0xb1b2, 0xc1c2, d4).intoUuid();
    const u_fle = Builder.fromFieldsLe(0xa4a3a2a1, 0xb2b1, 0xc2c1, d4).intoUuid();
    if (!u_f.equals(u_fle)) { return false; }

    const u_128 = Builder.fromU128(u_f.asU128()).intoUuid();
    if (!u_128.equals(u_f)) { return false; }

    const u_128_le = Builder.fromU128Le(u_f.toU128Le()).intoUuid();
    if (!u_128_le.equals(u_f)) { return false; }

    // fromBytesLe and fromSliceLe roundtrips
    const raw_le = u_f.toBytesLe();
    if (!Builder.fromBytesLe(raw_le).intoUuid().equals(u_f)) { return false; }
    const br_le = Builder.fromSliceLe(raw_le[0..16]);
    if (!br_le.isOk() || !br_le.value.intoUuid().equals(u_f)) { return false; }
    if (!Builder.fromSliceLe(raw_le[0..4]).isErr()) { return false; }

    // fromGregorianTimestamp / fromRfc4122Timestamp / fromSortedGregorianTimestamp / fromSortedRfc4122Timestamp
    const node: [6]u8 = [1, 2, 3, 4, 5, 6];
    const g1 = Builder.fromGregorianTimestamp(1000, 7, node).intoUuid();
    const g1_dep = Builder.fromRfc4122Timestamp(1000, 7, node).intoUuid();
    if (!g1.equals(g1_dep) || g1.getVersionNum() != 1 || g1.getVariant() != Variant.RFC4122) {
        return false;
    }

    const g6 = Builder.fromSortedGregorianTimestamp(1000, 7, node).intoUuid();
    const g6_dep = Builder.fromSortedRfc4122Timestamp(1000, 7, node).intoUuid();
    if (!g6.equals(g6_dep) || g6.getVersionNum() != 6 || g6.getVariant() != Variant.RFC4122) {
        return false;
    }

    // fromUnixTimestampMillis
    const tail10: [10]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10];
    const u7_b = Builder.fromUnixTimestampMillis(1_700_000_000_000, tail10).intoUuid();
    if (u7_b.getVersionNum() != 7 || u7_b.getVariant() != Variant.RFC4122) { return false; }

    // Exhaustive variant & version builder matrix
    const variants: [4]Variant = [Variant.NCS, Variant.RFC4122, Variant.Microsoft, Variant.Future];
    let vi: usize = 0;
    while (vi < 4) {
        const v_cur = variants[vi];
        const built = Builder.nil().withVariant(v_cur).intoUuid();
        if (built.getVariant() != v_cur) { return false; }
        vi += 1;
    }

    const versions: [8]Version = [
        Version.Mac, Version.Dce, Version.Md5, Version.Random,
        Version.Sha1, Version.SortMac, Version.SortRand, Version.Custom,
    ];
    let vni: usize = 0;
    while (vni < 8) {
        const ver_cur = versions[vni];
        const built = Builder.nil().withVersion(ver_cur).withVariant(Variant.RFC4122).intoUuid();
        if (ver_got := built.getVersion()) {
            if (ver_got != ver_cur) { return false; }
        } else {
            return false;
        }
        vni += 1;
    }

    return true;
}
