// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Core Uuid, NonNilUuid, Version, Variant, and Bytes types mirroring Rust uuid/src/{lib.rs, non_nil.rs}.

import { UuidError, ErrorKind, ErrorKindTag } from "./error.cp";

const FEATURE_STD: bool = true;
const FEATURE_BYTEMUCK: bool = true;
const FEATURE_BORSH: bool = true;
const FEATURE_TEST: bool = true;

/// A 128-bit (16 byte) buffer containing the UUID.
///
/// # ABI
///
/// The `Bytes` type is always guaranteed to have the same ABI as [`Uuid`].
pub type Bytes = [16]u8;

/// Length of the URN UUID encoding buffer (`urn:uuid:` + 36 hyphenated bytes).
pub const ENCODE_BUFFER_LEN: usize = 45;

/// The version of the UUID, denoting the generating algorithm.
///
/// # References
///
/// * [Version Field in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-4.2)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Version: u8 {
    /// The "nil" (all zeros) UUID.
    Nil = 0,
    /// Version 1: Timestamp and node ID.
    Mac = 1,
    /// Version 2: DCE Security.
    Dce = 2,
    /// Version 3: MD5 hash.
    Md5 = 3,
    /// Version 4: Random.
    Random = 4,
    /// Version 5: SHA-1 hash.
    Sha1 = 5,
    /// Version 6: Sortable Timestamp and node ID.
    SortMac = 6,
    /// Version 7: Timestamp and random.
    SortRand = 7,
    /// Version 8: Custom.
    Custom = 8,
    /// The "max" (all ones) UUID.
    Max = 0x0F,
}

/// The reserved variants of UUIDs.
///
/// Unlike the version field, which is a strict set of values, the variant
/// behaves more like a mask. Multiple bit patterns in a UUID's variant field may correspond
/// to the same variant value.
///
/// # References
///
/// * [Variant Field in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-4.1)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Variant: u8 {
    /// Reserved by the NCS for backward compatibility.
    ///
    /// The Nil UUID will return this variant.
    NCS = 0,
    /// The variant specified in RFC 9562.
    ///
    /// The majority of UUIDs use this variant.
    RFC4122 = 1,
    /// Reserved by Microsoft for backward compatibility.
    Microsoft = 2,
    /// Reserved for future expansion.
    ///
    /// The Max UUID will return this variant.
    Future = 3,
}

/// Returns the canonical `Display` name of a [`Variant`], matching Rust `impl fmt::Display for Variant`.
pub fn variantDisplayStr(v: Variant): string {
    return switch (v) {
        .NCS => "NCS",
        .RFC4122 => "RFC4122",
        .Microsoft => "Microsoft",
        .Future => "Future",
    };
}

/// The four structured field components of a UUID `(d1, d2, d3, d4)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UuidFields {
    /// First group of 8 hex digits (`time_low` in v1).
    pub d1: u32,
    /// Second group of 4 hex digits (`time_mid` in v1).
    pub d2: u16,
    /// Third group of 4 hex digits (`time_hi_and_version` in v1).
    pub d3: u16,
    /// Remaining 8 bytes (`clock_seq` and `node` in v1).
    pub d4: [8]u8,

    /// Returns true if two `UuidFields` values are identical.
    pub fn equals(other: UuidFields): bool {
        if (_.d1 != other.d1 || _.d2 != other.d2 || _.d3 != other.d3) {
            return false;
        }
        let i: usize = 0;
        while (i < 8) {
            if (_.d4[i] != other.d4[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// A pair of 64-bit unsigned integers `(high_bits, low_bits)` representing a 128-bit UUID.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct U64Pair {
    /// The 64 most significant bits.
    pub high: u64,
    /// The 64 least significant bits.
    pub low: u64,

    /// Returns true if two `U64Pair` values are equal.
    pub fn equals(other: U64Pair): bool {
        return _.high == other.high && _.low == other.low;
    }
}

/// UUID namespace for Domain Name System (DNS) — `6ba7b810-9dad-11d1-80b4-00c04fd430c8`.
pub const NAMESPACE_DNS: Uuid = Uuid {
    bytes: [
        0x6b, 0xa7, 0xb8, 0x10, 0x9d, 0xad, 0x11, 0xd1,
        0x80, 0xb4, 0x00, 0xc0, 0x4f, 0xd4, 0x30, 0xc8,
    ],
};

/// UUID namespace for ISO Object Identifiers (OIDs) — `6ba7b812-9dad-11d1-80b4-00c04fd430c8`.
pub const NAMESPACE_OID: Uuid = Uuid {
    bytes: [
        0x6b, 0xa7, 0xb8, 0x12, 0x9d, 0xad, 0x11, 0xd1,
        0x80, 0xb4, 0x00, 0xc0, 0x4f, 0xd4, 0x30, 0xc8,
    ],
};

/// UUID namespace for Uniform Resource Locators (URLs) — `6ba7b811-9dad-11d1-80b4-00c04fd430c8`.
pub const NAMESPACE_URL: Uuid = Uuid {
    bytes: [
        0x6b, 0xa7, 0xb8, 0x11, 0x9d, 0xad, 0x11, 0xd1,
        0x80, 0xb4, 0x00, 0xc0, 0x4f, 0xd4, 0x30, 0xc8,
    ],
};

/// UUID namespace for X.500 Distinguished Names (DNs) — `6ba7b814-9dad-11d1-80b4-00c04fd430c8`.
pub const NAMESPACE_X500: Uuid = Uuid {
    bytes: [
        0x6b, 0xa7, 0xb8, 0x14, 0x9d, 0xad, 0x11, 0xd1,
        0x80, 0xb4, 0x00, 0xc0, 0x4f, 0xd4, 0x30, 0xc8,
    ],
};

/// A Universally Unique Identifier (UUID).
///
/// # Formatting
///
/// A UUID can be formatted in one of a few ways:
///
/// * `simple`: `a1a2a3a4b1b2c1c2d1d2d3d4d5d6d7d8`
/// * `hyphenated`: `a1a2a3a4-b1b2-c1c2-d1d2-d3d4d5d6d7d8`
/// * `urn`: `urn:uuid:a1a2a3a4-b1b2-c1c2-d1d2-d3d4d5d6d7d8`
/// * `braced`: `{a1a2a3a4-b1b2-c1c2-d1d2-d3d4d5d6d7d8}`
///
/// # Endianness
///
/// The specification for UUIDs encodes the integer fields that make up the
/// value in big-endian order. Methods with a `Le` suffix flip individual fields
/// (matching Microsoft's mixed-endian GUID layout) or the entire 128-bit integer
/// (`fromU128Le` / `toU128Le`).
///
/// # ABI
///
/// The `Uuid` type is always guaranteed to have the same ABI as [`Bytes`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Uuid {
    /// Raw 16-byte big-endian representation of the UUID.
    pub bytes: Bytes,

    /// The 'nil UUID' (all zeros: `00000000-0000-0000-0000-000000000000`).
    ///
    /// # References
    ///
    /// * [Nil UUID in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.9)
    pub static fn nil(): Uuid {
        const b: [16]u8 = [0; 16];
        return Uuid { bytes: b };
    }

    /// The 'max UUID' (all ones: `ffffffff-ffff-ffff-ffff-ffffffffffff`).
    ///
    /// # References
    ///
    /// * [Max UUID in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.10)
    pub static fn max(): Uuid {
        const b: [16]u8 = [0xFF; 16];
        return Uuid { bytes: b };
    }

    /// Returns the default UUID value, which is [`Uuid.nil()`].
    pub static fn defaultValue(): Uuid {
        return Uuid.nil();
    }

    /// Returns the DNS namespace UUID constant.
    pub static fn namespaceDns(): Uuid {
        return NAMESPACE_DNS;
    }

    /// Returns the OID namespace UUID constant.
    pub static fn namespaceOid(): Uuid {
        return NAMESPACE_OID;
    }

    /// Returns the URL namespace UUID constant.
    pub static fn namespaceUrl(): Uuid {
        return NAMESPACE_URL;
    }

    /// Returns the X.500 namespace UUID constant.
    pub static fn namespaceX500(): Uuid {
        return NAMESPACE_X500;
    }

    /// Creates a UUID using the supplied 16-byte array in big-endian order.
    pub static fn fromBytes(bytes: Bytes): Uuid {
        return Uuid { bytes: bytes };
    }

    /// Creates a UUID using the supplied bytes in little-endian field order.
    ///
    /// Note that ordering is applied to each *field*, rather than to the bytes as a whole.
    /// This ordering is compatible with Microsoft's mixed-endian GUID format.
    pub static fn fromBytesLe(b: Bytes): Uuid {
        const arr: [16]u8 = [
            b[3], b[2], b[1], b[0],
            b[5], b[4],
            b[7], b[6],
            b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15],
        ];
        return Uuid { bytes: arr };
    }

    /// Creates a UUID from four field values in big-endian order.
    pub static fn fromFields(d1: u32, d2: u16, d3: u16, d4: [8]u8): Uuid {
        const arr: [16]u8 = [
            ((d1 >> 24) & 0xFF) as u8,
            ((d1 >> 16) & 0xFF) as u8,
            ((d1 >> 8) & 0xFF) as u8,
            (d1 & 0xFF) as u8,
            ((d2 >> 8) & 0xFF) as u8,
            (d2 & 0xFF) as u8,
            ((d3 >> 8) & 0xFF) as u8,
            (d3 & 0xFF) as u8,
            d4[0], d4[1], d4[2], d4[3], d4[4], d4[5], d4[6], d4[7],
        ];
        return Uuid { bytes: arr };
    }

    /// Creates a UUID from four field values in little-endian order.
    ///
    /// The bytes in `d1`, `d2`, and `d3` are flipped to convert into big-endian order.
    pub static fn fromFieldsLe(d1: u32, d2: u16, d3: u16, d4: [8]u8): Uuid {
        const arr: [16]u8 = [
            (d1 & 0xFF) as u8,
            ((d1 >> 8) & 0xFF) as u8,
            ((d1 >> 16) & 0xFF) as u8,
            ((d1 >> 24) & 0xFF) as u8,
            (d2 & 0xFF) as u8,
            ((d2 >> 8) & 0xFF) as u8,
            (d3 & 0xFF) as u8,
            ((d3 >> 8) & 0xFF) as u8,
            d4[0], d4[1], d4[2], d4[3], d4[4], d4[5], d4[6], d4[7],
        ];
        return Uuid { bytes: arr };
    }

    /// Creates a UUID from a 128-bit unsigned integer value in big-endian byte order.
    pub static fn fromU128(v: u128): Uuid {
        const arr: [16]u8 = [
            ((v >> 120) & 0xFF) as u8,
            ((v >> 112) & 0xFF) as u8,
            ((v >> 104) & 0xFF) as u8,
            ((v >> 96) & 0xFF) as u8,
            ((v >> 88) & 0xFF) as u8,
            ((v >> 80) & 0xFF) as u8,
            ((v >> 72) & 0xFF) as u8,
            ((v >> 64) & 0xFF) as u8,
            ((v >> 56) & 0xFF) as u8,
            ((v >> 48) & 0xFF) as u8,
            ((v >> 40) & 0xFF) as u8,
            ((v >> 32) & 0xFF) as u8,
            ((v >> 24) & 0xFF) as u8,
            ((v >> 16) & 0xFF) as u8,
            ((v >> 8) & 0xFF) as u8,
            (v & 0xFF) as u8,
        ];
        return Uuid { bytes: arr };
    }

    /// Creates a UUID from a 128-bit unsigned integer value in little-endian byte order.
    ///
    /// The entire 128-bit value is byte-reversed into big-endian order.
    pub static fn fromU128Le(v: u128): Uuid {
        const arr: [16]u8 = [
            (v & 0xFF) as u8,
            ((v >> 8) & 0xFF) as u8,
            ((v >> 16) & 0xFF) as u8,
            ((v >> 24) & 0xFF) as u8,
            ((v >> 32) & 0xFF) as u8,
            ((v >> 40) & 0xFF) as u8,
            ((v >> 48) & 0xFF) as u8,
            ((v >> 56) & 0xFF) as u8,
            ((v >> 64) & 0xFF) as u8,
            ((v >> 72) & 0xFF) as u8,
            ((v >> 80) & 0xFF) as u8,
            ((v >> 88) & 0xFF) as u8,
            ((v >> 96) & 0xFF) as u8,
            ((v >> 104) & 0xFF) as u8,
            ((v >> 112) & 0xFF) as u8,
            ((v >> 120) & 0xFF) as u8,
        ];
        return Uuid { bytes: arr };
    }

    /// Creates a UUID from two 64-bit values `(high_bits, low_bits)`.
    pub static fn fromU64Pair(high_bits: u64, low_bits: u64): Uuid {
        const combined: u128 = ((high_bits as u128) << 64) | (low_bits as u128);
        return Uuid.fromU128(combined);
    }

    /// Creates a UUID using the supplied byte slice, returning an error if `b.len != 16`.
    pub static fn fromSlice(b: []const u8): UuidResult {
        if (b.len != 16) {
            return UuidResult.fail(UuidError.parseByteLength(b.len));
        }
        let arr: Bytes = undefined;
        let i: usize = 0;
        while (i < 16) {
            arr[i] = b[i];
            i += 1;
        }
        return UuidResult.okVal(Uuid.fromBytes(arr));
    }

    /// Creates a UUID using the supplied byte slice in little-endian field order.
    ///
    /// Returns an error if `b.len != 16`.
    pub static fn fromSliceLe(b: []const u8): UuidResult {
        if (b.len != 16) {
            return UuidResult.fail(UuidError.parseByteLength(b.len));
        }
        let arr: Bytes = undefined;
        let i: usize = 0;
        while (i < 16) {
            arr[i] = b[i];
            i += 1;
        }
        return UuidResult.okVal(Uuid.fromBytesLe(arr));
    }

    /// Returns a 45-byte stack buffer guaranteed to be large enough for any format adapter.
    pub static fn encodeBuffer(): [45]u8 {
        return [
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        ];
    }

    /// Returns the variant of the UUID structure.
    ///
    /// This method simply reads the value of the variant byte (`bytes[8]`).
    ///
    /// # References
    ///
    /// * [Variant Field in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-4.1)
    pub fn getVariant(): Variant {
        const b: u8 = _.bytes[8];
        if ((b & 0x80) == 0x00) {
            return Variant.NCS;
        }
        if ((b & 0xC0) == 0x80) {
            return Variant.RFC4122;
        }
        if ((b & 0xE0) == 0xC0) {
            return Variant.Microsoft;
        }
        return Variant.Future;
    }

    /// Returns the version number of the UUID (`0..=15`).
    ///
    /// This method is the future-proof alternative to [`Uuid.getVersion`].
    ///
    /// # References
    ///
    /// * [Version Field in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-4.2)
    pub fn getVersionNum(): usize {
        return ((_.bytes[6] >> 4) & 0x0F) as usize;
    }

    /// Returns the version of the UUID, or `null` if unrecognized.
    ///
    /// # References
    ///
    /// * [Version Field in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-4.2)
    pub fn getVersion(): Version? {
        const num: usize = _.getVersionNum();
        if (num == 0) {
            if (_.isNil()) {
                return Version.Nil;
            }
            return null;
        }
        if (num == 1) { return Version.Mac; }
        if (num == 2) { return Version.Dce; }
        if (num == 3) { return Version.Md5; }
        if (num == 4) { return Version.Random; }
        if (num == 5) { return Version.Sha1; }
        if (num == 6) { return Version.SortMac; }
        if (num == 7) { return Version.SortRand; }
        if (num == 8) { return Version.Custom; }
        if (num == 0x0F) {
            if (_.isMax()) {
                return Version.Max;
            }
            return null;
        }
        return null;
    }

    /// Returns the four field values of the UUID in big-endian order.
    pub fn asFields(): UuidFields {
        const d1: u32 = ((_.bytes[0] as u32) << 24)
            | ((_.bytes[1] as u32) << 16)
            | ((_.bytes[2] as u32) << 8)
            | (_.bytes[3] as u32);
        const d2: u16 = ((_.bytes[4] as u16) << 8) | (_.bytes[5] as u16);
        const d3: u16 = ((_.bytes[6] as u16) << 8) | (_.bytes[7] as u16);
        const d4: [8]u8 = [
            _.bytes[8], _.bytes[9], _.bytes[10], _.bytes[11],
            _.bytes[12], _.bytes[13], _.bytes[14], _.bytes[15],
        ];
        return UuidFields { d1: d1, d2: d2, d3: d3, d4: d4 };
    }

    /// Returns the four field values of the UUID in little-endian order.
    pub fn toFieldsLe(): UuidFields {
        const d1: u32 = (_.bytes[0] as u32)
            | ((_.bytes[1] as u32) << 8)
            | ((_.bytes[2] as u32) << 16)
            | ((_.bytes[3] as u32) << 24);
        const d2: u16 = (_.bytes[4] as u16) | ((_.bytes[5] as u16) << 8);
        const d3: u16 = (_.bytes[6] as u16) | ((_.bytes[7] as u16) << 8);
        const d4: [8]u8 = [
            _.bytes[8], _.bytes[9], _.bytes[10], _.bytes[11],
            _.bytes[12], _.bytes[13], _.bytes[14], _.bytes[15],
        ];
        return UuidFields { d1: d1, d2: d2, d3: d3, d4: d4 };
    }

    /// Returns a 128-bit big-endian unsigned integer containing the UUID value.
    pub fn asU128(): u128 {
        return ((_.bytes[0] as u128) << 120)
            | ((_.bytes[1] as u128) << 112)
            | ((_.bytes[2] as u128) << 104)
            | ((_.bytes[3] as u128) << 96)
            | ((_.bytes[4] as u128) << 88)
            | ((_.bytes[5] as u128) << 80)
            | ((_.bytes[6] as u128) << 72)
            | ((_.bytes[7] as u128) << 64)
            | ((_.bytes[8] as u128) << 56)
            | ((_.bytes[9] as u128) << 48)
            | ((_.bytes[10] as u128) << 40)
            | ((_.bytes[11] as u128) << 32)
            | ((_.bytes[12] as u128) << 24)
            | ((_.bytes[13] as u128) << 16)
            | ((_.bytes[14] as u128) << 8)
            | (_.bytes[15] as u128);
    }

    /// Returns a 128-bit little-endian unsigned integer containing the UUID value.
    pub fn toU128Le(): u128 {
        return (_.bytes[0] as u128)
            | ((_.bytes[1] as u128) << 8)
            | ((_.bytes[2] as u128) << 16)
            | ((_.bytes[3] as u128) << 24)
            | ((_.bytes[4] as u128) << 32)
            | ((_.bytes[5] as u128) << 40)
            | ((_.bytes[6] as u128) << 48)
            | ((_.bytes[7] as u128) << 56)
            | ((_.bytes[8] as u128) << 64)
            | ((_.bytes[9] as u128) << 72)
            | ((_.bytes[10] as u128) << 80)
            | ((_.bytes[11] as u128) << 88)
            | ((_.bytes[12] as u128) << 96)
            | ((_.bytes[13] as u128) << 104)
            | ((_.bytes[14] as u128) << 112)
            | ((_.bytes[15] as u128) << 120);
    }

    /// Returns two 64-bit values `(high, low)` containing the UUID value.
    pub fn asU64Pair(): U64Pair {
        const value: u128 = _.asU128();
        return U64Pair {
            high: (value >> 64) as u64,
            low: (value & 0xFFFF_FFFF_FFFF_FFFF) as u64,
        };
    }

    /// Returns the underlying 16-byte array of the UUID.
    pub fn asBytes(): Bytes {
        return _.bytes;
    }

    /// Consumes self and returns the underlying 16-byte array of the UUID.
    pub fn intoBytes(): Bytes {
        return _.bytes;
    }

    /// Returns the bytes of the UUID in little-endian field order.
    ///
    /// Compatible with Microsoft's mixed-endian GUID format.
    pub fn toBytesLe(): Bytes {
        return [
            _.bytes[3], _.bytes[2], _.bytes[1], _.bytes[0],
            _.bytes[5], _.bytes[4],
            _.bytes[7], _.bytes[6],
            _.bytes[8], _.bytes[9], _.bytes[10], _.bytes[11],
            _.bytes[12], _.bytes[13], _.bytes[14], _.bytes[15],
        ];
    }

    /// Tests if the UUID is nil (all zeros).
    pub fn isNil(): bool {
        return _.asU128() == 0;
    }

    /// Tests if the UUID is max (all ones).
    pub fn isMax(): bool {
        const u128_max: u128 = ((0xFFFF_FFFF_FFFF_FFFF as u128) << 64) | (0xFFFF_FFFF_FFFF_FFFF as u128);
        return _.asU128() == u128_max;
    }

    /// If the UUID is version 1 or version 6, returns the 6-byte node ID.
    /// For other versions, returns `null`.
    pub fn getNodeId(): ([6]u8)? {
        if (v := _.getVersion()) {
            if (v == Version.Mac || v == Version.SortMac) {
                return [
                    _.bytes[10], _.bytes[11], _.bytes[12],
                    _.bytes[13], _.bytes[14], _.bytes[15],
                ];
            }
        }
        return null;
    }

    /// Lexicographical comparison of two UUIDs (`-1` if `<`, `0` if `==`, `1` if `>`).
    pub fn compare(other: Uuid): i32 {
        let i: usize = 0;
        while (i < 16) {
            if (_.bytes[i] < other.bytes[i]) {
                return -1;
            }
            if (_.bytes[i] > other.bytes[i]) {
                return 1;
            }
            i += 1;
        }
        return 0;
    }

    /// Returns true if two UUIDs have identical bytes.
    pub fn equals(other: Uuid): bool {
        return _.compare(other) == 0;
    }

    /// Computes a 64-bit FNV-1a hash over the 16 bytes of the UUID.
    pub fn hash64(): u64 {
        let h: u64 = 0xcbf29ce484222325;
        let i: usize = 0;
        while (i < 16) {
            h = h ^ (_.bytes[i] as u64);
            h = h *% 0x00000100000001b3;
            i += 1;
        }
        return h;
    }
}

/// Result wrapper representing `Result<Uuid, Error>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UuidResult {
    /// True if the operation succeeded.
    pub is_ok: bool,
    /// Resulting UUID when `is_ok == true`.
    pub value: Uuid,
    /// Structured error when `is_ok == false`.
    pub err: UuidError,

    /// Constructs a successful `UuidResult`.
    pub static fn okVal(u: Uuid): UuidResult {
        return UuidResult {
            is_ok: true,
            value: u,
            err: UuidError.nilErr(),
        };
    }

    /// Constructs a failed `UuidResult`.
    pub static fn fail(e: UuidError): UuidResult {
        return UuidResult {
            is_ok: false,
            value: Uuid.nil(),
            err: e,
        };
    }

    /// Returns true if the result is `Ok`.
    pub fn isOk(): bool {
        return _.is_ok;
    }

    /// Returns true if the result is `Err`.
    pub fn isErr(): bool {
        return !_.is_ok;
    }

    /// Returns the contained UUID or `fallback` on error.
    pub fn unwrapOr(fallback: Uuid): Uuid {
        if (_.is_ok) {
            return _.value;
        }
        return fallback;
    }
}

/// A UUID that is guaranteed not to be the nil UUID (`00000000-0000-0000-0000-000000000000`).
///
/// Mirrors Rust `uuid::NonNilUuid`.
///
/// Note that `Uuid`s created by `new_v1`, `now_v1`, `new_v3`, `new_v4`, `new_v5`,
/// `new_v6`, `now_v6`, `new_v7`, `now_v7`, and `new_v8` are guaranteed to be non-nil.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonNilUuid {
    /// Underlying guaranteed non-zero 128-bit value.
    pub value: u128,

    /// Creates a non-nil UUID if the value is non-nil; returns `null` if nil.
    pub static fn new(uuid: Uuid): NonNilUuid? {
        const v: u128 = uuid.asU128();
        if (v == 0) {
            return null;
        }
        return NonNilUuid { value: v };
    }

    /// Creates a non-nil UUID without checking whether the value is non-nil.
    ///
    /// # Safety
    ///
    /// The caller must guarantee `uuid` is not nil.
    pub static fn newUnchecked(uuid: Uuid): NonNilUuid {
        return NonNilUuid { value: uuid.asU128() };
    }

    /// Attempts to convert a [`Uuid`] into a [`NonNilUuid`], returning `ErrorKind::Nil` if nil.
    pub static fn tryFrom(uuid: Uuid): NonNilResult {
        const v: u128 = uuid.asU128();
        if (v == 0) {
            return NonNilResult.fail(UuidError.nilErr());
        }
        return NonNilResult.okVal(NonNilUuid { value: v });
    }

    /// Gets the underlying [`Uuid`] value.
    pub fn get(): Uuid {
        return Uuid.fromU128(_.value);
    }

    /// Converts this [`NonNilUuid`] back into a [`Uuid`].
    pub fn intoUuid(): Uuid {
        return Uuid.fromU128(_.value);
    }

    /// Returns the underlying non-zero `u128` value.
    pub fn asU128(): u128 {
        return _.value;
    }

    /// Returns true if two `NonNilUuid` values are equal.
    pub fn equals(other: NonNilUuid): bool {
        return _.value == other.value;
    }

    /// Returns true if this `NonNilUuid` equals a [`Uuid`].
    pub fn equalsUuid(other: Uuid): bool {
        return _.value == other.asU128();
    }

    /// Compares two `NonNilUuid` values (`-1`, `0`, `1`).
    pub fn compare(other: NonNilUuid): i32 {
        if (_.value < other.value) { return -1; }
        if (_.value > other.value) { return 1; }
        return 0;
    }

    /// Compares this `NonNilUuid` against a [`Uuid`] (`-1`, `0`, `1`).
    pub fn compareUuid(other: Uuid): i32 {
        const ov: u128 = other.asU128();
        if (_.value < ov) { return -1; }
        if (_.value > ov) { return 1; }
        return 0;
    }
}

/// Result wrapper representing `Result<NonNilUuid, Error>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NonNilResult {
    /// True if the conversion succeeded.
    pub is_ok: bool,
    /// Resulting `NonNilUuid` when `is_ok == true`.
    pub value: NonNilUuid,
    /// Error (`ErrorKind::Nil`) when `is_ok == false`.
    pub err: UuidError,

    /// Constructs a successful `NonNilResult`.
    pub static fn okVal(v: NonNilUuid): NonNilResult {
        return NonNilResult {
            is_ok: true,
            value: v,
            err: UuidError.nilErr(),
        };
    }

    /// Constructs a failed `NonNilResult`.
    pub static fn fail(e: UuidError): NonNilResult {
        return NonNilResult {
            is_ok: false,
            value: NonNilUuid { value: 1 },
            err: e,
        };
    }

    /// Returns true if `Ok`.
    pub fn isOk(): bool {
        return _.is_ok;
    }

    /// Returns true if `Err`.
    pub fn isErr(): bool {
        return !_.is_ok;
    }
}

/// Canonical test fixture: Nil UUID (`00000000-0000-0000-0000-000000000000`).
@cfg(FEATURE_TEST)
pub fn someUuidNil(): Uuid {
    return Uuid.nil();
}

/// Canonical test fixture: Version 1 UUID (`67e55044-10b1-11e7-9247-bb680e5fe0c8`).
@cfg(FEATURE_TEST)
pub fn someUuidV1(): Uuid {
    return Uuid.fromBytes([
        0x67, 0xe5, 0x50, 0x44, 0x10, 0xb1, 0x11, 0xe7,
        0x92, 0x47, 0xbb, 0x68, 0x0e, 0x5f, 0xe0, 0xc8,
    ]);
}

/// Canonical test fixture: Version 3 UUID (`04738bdf-b25a-3829-a801-b21a1d25095b`).
@cfg(FEATURE_TEST)
pub fn someUuidV3(): Uuid {
    return Uuid.fromBytes([
        0x04, 0x73, 0x8b, 0xdf, 0xb2, 0x5a, 0x38, 0x29,
        0xa8, 0x01, 0xb2, 0x1a, 0x1d, 0x25, 0x09, 0x5b,
    ]);
}

/// Canonical test fixture: Version 4 UUID (`67e55044-10b1-426f-9247-bb680e5fe0c8`).
@cfg(FEATURE_TEST)
pub fn someUuidV4(): Uuid {
    return Uuid.fromBytes([
        0x67, 0xe5, 0x50, 0x44, 0x10, 0xb1, 0x42, 0x6f,
        0x92, 0x47, 0xbb, 0x68, 0x0e, 0x5f, 0xe0, 0xc8,
    ]);
}

/// Canonical test fixture: Alternate Version 4 UUID (`f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4`).
@cfg(FEATURE_TEST)
pub fn someUuidV4Alt(): Uuid {
    return Uuid.fromBytes([
        0xf9, 0x16, 0x8c, 0x5e, 0xce, 0xb2, 0x4f, 0xaa,
        0xb6, 0xbf, 0x32, 0x9b, 0xf3, 0x9f, 0xa1, 0xe4,
    ]);
}

/// Canonical test fixture: Version 5 UUID (`aad03681-8b63-5304-89e0-8ca8f49461b5`).
@cfg(FEATURE_TEST)
pub fn someUuidV5(): Uuid {
    return Uuid.fromBytes([
        0xaa, 0xd0, 0x36, 0x81, 0x8b, 0x63, 0x53, 0x04,
        0x89, 0xe0, 0x8c, 0xa8, 0xf4, 0x94, 0x61, 0xb5,
    ]);
}

/// Canonical test fixture: Version 6 UUID (`1e74ba22-0616-6934-8000-010203040506`).
@cfg(FEATURE_TEST)
pub fn someUuidV6(): Uuid {
    return Uuid.fromBytes([
        0x1e, 0x74, 0xba, 0x22, 0x06, 0x16, 0x69, 0x34,
        0x80, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
    ]);
}

/// Canonical test fixture: Version 7 UUID (`017f22e2-79b0-7cc3-98c4-dc0c0c07398f`).
@cfg(FEATURE_TEST)
pub fn someUuidV7(): Uuid {
    return Uuid.fromBytes([
        0x01, 0x7f, 0x22, 0xe2, 0x79, 0xb0, 0x7c, 0xc3,
        0x98, 0xc4, 0xdc, 0x0c, 0x0c, 0x07, 0x39, 0x8f,
    ]);
}

/// Canonical test fixture: Version 8 UUID (`0f0e0d0c-0b0a-8908-8706-050403020100`).
@cfg(FEATURE_TEST)
pub fn someUuidV8(): Uuid {
    return Uuid.fromBytes([
        0x0f, 0x0e, 0x0d, 0x0c, 0x0b, 0x0a, 0x89, 0x08,
        0x87, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00,
    ]);
}

/// Canonical test fixture: Max UUID (`ffffffff-ffff-ffff-ffff-ffffffffffff`).
@cfg(FEATURE_TEST)
pub fn someUuidMax(): Uuid {
    return Uuid.max();
}

/// Returns all 10 canonical UUID test fixtures (`nil`, `v1`, `v3`, `v4`, `v4_alt`, `v5`, `v6`, `v7`, `v8`, `max`),
/// mirroring Rust `lib.rs::tests::some_uuid_iter`.
@cfg(FEATURE_TEST)
pub fn someUuidFixtures(): [10]Uuid {
    return [
        someUuidNil(),
        someUuidV1(),
        someUuidV3(),
        someUuidV4(),
        someUuidV4Alt(),
        someUuidV5(),
        someUuidV6(),
        someUuidV7(),
        someUuidV8(),
        someUuidMax(),
    ];
}

/// Returns the 8 versioned (non-nil, non-max) UUID test fixtures,
/// mirroring Rust `lib.rs::tests::some_uuid_v_iter`.
@cfg(FEATURE_TEST)
pub fn someUuidVersionedFixtures(): [8]Uuid {
    return [
        someUuidV1(),
        someUuidV3(),
        someUuidV4(),
        someUuidV4Alt(),
        someUuidV5(),
        someUuidV6(),
        someUuidV7(),
        someUuidV8(),
    ];
}

/// Exhaustive `NonNilUuid` ordering, equality, and conversion matrix test
/// mirroring Rust `uuid/src/non_nil.rs` `mod tests`.
@cfg(FEATURE_TEST)
pub fn runNonNilMatrixTests(): bool {
    const fixtures = someUuidVersionedFixtures();
    let i: usize = 0;
    while (i < 8) {
        const u = fixtures[i];
        const nn_opt = NonNilUuid.new(u);
        if (nn := nn_opt) {
            if (!nn.get().equals(u)) { return false; }
            if (!nn.intoUuid().equals(u)) { return false; }
            if (!nn.equalsUuid(u)) { return false; }
            if (nn.compareUuid(u) != 0) { return false; }
            if (nn.asU128() != u.asU128()) { return false; }
        } else {
            return false;
        }
        const nn_res = NonNilUuid.tryFrom(u);
        if (!nn_res.isOk() || !nn_res.value.get().equals(u)) { return false; }
        i += 1;
    }

    // Nil must be rejected by both NonNilUuid.new and NonNilUuid.tryFrom
    if (NonNilUuid.new(Uuid.nil()) != null) { return false; }
    const nil_res = NonNilUuid.tryFrom(Uuid.nil());
    if (!nil_res.isErr() || nil_res.err.kind.tag != ErrorKindTag.Nil) { return false; }

    // Pairwise antisymmetry & transitivity across sorted fixtures
    const a_u = Uuid.fromU128(((0x0000000000000000 as u128) << 64) | (0x0000000000000001 as u128));
    const b_u = Uuid.fromU128(((0x0000000000000001 as u128) << 64) | (0x0000000000000000 as u128));
    const c_u = Uuid.max();
    const a_nn = NonNilUuid.newUnchecked(a_u);
    const b_nn = NonNilUuid.newUnchecked(b_u);
    const c_nn = NonNilUuid.newUnchecked(c_u);

    if (a_nn.compare(b_nn) >= 0 || b_nn.compare(a_nn) <= 0) { return false; }
    if (b_nn.compare(c_nn) >= 0 || c_nn.compare(b_nn) <= 0) { return false; }
    if (a_nn.compare(c_nn) >= 0 || c_nn.compare(a_nn) <= 0) { return false; }
    if (a_nn.compare(a_nn) != 0 || !a_nn.equals(a_nn)) { return false; }
    if (a_nn.compareUuid(b_u) >= 0 || b_nn.compareUuid(a_u) <= 0) { return false; }

    return true;
}

/// Self-test suite mirroring Rust `uuid/src/lib.rs` and `uuid/src/non_nil.rs` tests.
@cfg(FEATURE_TEST)
pub fn runUuidCoreSelfTests(): bool {
    if (!runNonNilMatrixTests()) { return false; }
    // 1. Nil and Max invariants
    const nil = Uuid.nil();
    const max = Uuid.max();
    if (!nil.isNil() || nil.isMax()) { return false; }
    if (!max.isMax() || max.isNil()) { return false; }
    if (nil.getVariant() != Variant.NCS) { return false; }
    if (max.getVariant() != Variant.Future) { return false; }
    if (nil.getVersionNum() != 0 || max.getVersionNum() != 15) { return false; }

    // 2. Endianness roundtrips: fields, fields_le, u128, u128_le, u64_pair, bytes_le
    const sample_bytes: Bytes = [
        0xa1, 0xa2, 0xa3, 0xa4,
        0xb1, 0xb2,
        0xc1, 0xc2,
        0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8,
    ];
    const u = Uuid.fromBytes(sample_bytes);
    const f = u.asFields();
    if (f.d1 != 0xa1a2a3a4 || f.d2 != 0xb1b2 || f.d3 != 0xc1c2) { return false; }
    if (!Uuid.fromFields(f.d1, f.d2, f.d3, f.d4).equals(u)) { return false; }

    const fle = u.toFieldsLe();
    if (fle.d1 != 0xa4a3a2a1 || fle.d2 != 0xb2b1 || fle.d3 != 0xc2c1) { return false; }
    if (!Uuid.fromFieldsLe(fle.d1, fle.d2, fle.d3, fle.d4).equals(u)) { return false; }

    const u128_val: u128 = ((0xa1a2a3a4b1b2c1c2 as u128) << 64) | (0xd1d2d3d4d5d6d7d8 as u128);
    if (u.asU128() != u128_val) { return false; }
    if (!Uuid.fromU128(u128_val).equals(u)) { return false; }

    const u128_le: u128 = ((0xd8d7d6d5d4d3d2d1 as u128) << 64) | (0xc2c1b2b1a4a3a2a1 as u128);
    if (u.toU128Le() != u128_le) { return false; }
    if (!Uuid.fromU128Le(u128_le).equals(u)) { return false; }

    const pair = u.asU64Pair();
    if (pair.high != 0xa1a2a3a4b1b2c1c2 || pair.low != 0xd1d2d3d4d5d6d7d8) { return false; }
    if (!Uuid.fromU64Pair(pair.high, pair.low).equals(u)) { return false; }

    const ble = u.toBytesLe();
    if (!Uuid.fromBytesLe(ble).equals(u)) { return false; }

    // 3. fromSlice / fromSliceLe validation
    const res_ok = Uuid.fromSlice(sample_bytes[0..16]);
    if (!res_ok.isOk() || !res_ok.value.equals(u)) { return false; }
    const res_bad = Uuid.fromSlice(sample_bytes[0..15]);
    if (!res_bad.isErr() || res_bad.err.kind.tag != ErrorKindTag.ParseByteLength) { return false; }

    // 4. NonNilUuid tests
    if (NonNilUuid.new(nil) != null) { return false; }
    if (!NonNilUuid.tryFrom(nil).isErr()) { return false; }

    const uuid1 = Uuid.fromU128(((0x0123456789abcdef as u128) << 64) | (0x0123456789abcdef as u128));
    const uuid2 = Uuid.fromU128(((0x0123456789abcdef as u128) << 64) | (0x0123456789abcdf0 as u128));
    const nn1_res = NonNilUuid.tryFrom(uuid1);
    const nn2_res = NonNilUuid.tryFrom(uuid2);
    if (!nn1_res.isOk() || !nn2_res.isOk()) { return false; }
    const nn1 = nn1_res.value;
    const nn2 = nn2_res.value;
    if (!nn1.get().equals(uuid1)) { return false; }
    if (nn1.compare(nn2) >= 0 || nn2.compare(nn1) <= 0) { return false; }
    if (nn1.compareUuid(uuid2) >= 0 || nn2.compareUuid(uuid1) <= 0) { return false; }
    if (!nn1.equalsUuid(uuid1)) { return false; }

    // 5. Node ID extraction
    const v6 = someUuidV6();
    if (node := v6.getNodeId()) {
        if (node[0] != 1 || node[5] != 6) { return false; }
    } else {
        return false;
    }
    if (someUuidV4().getNodeId() != null) { return false; }

    // 6. All predefined namespace constants (RFC 9562 Section 6.6)
    if (NAMESPACE_DNS.getVersionNum() != 1 || NAMESPACE_DNS.getVariant() != Variant.RFC4122) { return false; }
    if (NAMESPACE_URL.getVersionNum() != 1 || NAMESPACE_URL.getVariant() != Variant.RFC4122) { return false; }
    if (NAMESPACE_OID.getVersionNum() != 1 || NAMESPACE_OID.getVariant() != Variant.RFC4122) { return false; }
    if (NAMESPACE_X500.getVersionNum() != 1 || NAMESPACE_X500.getVariant() != Variant.RFC4122) { return false; }
    if (NAMESPACE_DNS.equals(NAMESPACE_URL) || NAMESPACE_OID.equals(NAMESPACE_X500)) { return false; }

    // 7. All version enum detections
    if (ver := someUuidNil().getVersion()) { if (ver != Version.Nil) { return false; } } else { return false; }
    if (ver := someUuidV1().getVersion()) { if (ver != Version.Mac) { return false; } } else { return false; }
    if (ver := someUuidV3().getVersion()) { if (ver != Version.Md5) { return false; } } else { return false; }
    if (ver := someUuidV4().getVersion()) { if (ver != Version.Random) { return false; } } else { return false; }
    if (ver := someUuidV5().getVersion()) { if (ver != Version.Sha1) { return false; } } else { return false; }
    if (ver := someUuidV6().getVersion()) { if (ver != Version.SortMac) { return false; } } else { return false; }
    if (ver := someUuidV7().getVersion()) { if (ver != Version.SortRand) { return false; } } else { return false; }
    if (ver := someUuidV8().getVersion()) { if (ver != Version.Custom) { return false; } } else { return false; }
    if (ver := someUuidMax().getVersion()) { if (ver != Version.Max) { return false; } } else { return false; }

    // Unrecognized version nibble (e.g., 9..14) returns null
    const unk_ver = Uuid.fromBytes([0, 0, 0, 0, 0, 0, 0x90, 0, 0x80, 0, 0, 0, 0, 0, 0, 0]);
    if (unk_ver.getVersion() != null || unk_ver.getVersionNum() != 9) { return false; }

    // 8. Variant mask matrix (NCS, RFC4122, Microsoft, Future)
    const v_ncs = Uuid.fromBytes([0, 0, 0, 0, 0, 0, 0, 0, 0x00, 0, 0, 0, 0, 0, 0, 0]);
    const v_rfc = Uuid.fromBytes([0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0, 0, 0, 0, 0, 0, 0]);
    const v_ms = Uuid.fromBytes([0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0]);
    const v_fut = Uuid.fromBytes([0, 0, 0, 0, 0, 0, 0, 0, 0xE0, 0, 0, 0, 0, 0, 0, 0]);
    if (v_ncs.getVariant() != Variant.NCS) { return false; }
    if (v_rfc.getVariant() != Variant.RFC4122) { return false; }
    if (v_ms.getVariant() != Variant.Microsoft) { return false; }
    if (v_fut.getVariant() != Variant.Future) { return false; }

    // 9. Hashing, default, and ordering consistency
    if (!Uuid.defaultValue().isNil()) { return false; }
    if (u.hash64() != Uuid.fromBytes(sample_bytes).hash64()) { return false; }
    if (nil.compare(max) >= 0 || max.compare(nil) <= 0 || nil.compare(nil) != 0) { return false; }

    // 10. encodeBuffer length invariant
    const enc_buf = Uuid.encodeBuffer();
    if (enc_buf.len != ENCODE_BUFFER_LEN) { return false; }

    // 11. fromSliceLe roundtrip and error case
    const res_le = Uuid.fromSliceLe(ble[0..16]);
    if (!res_le.isOk() || !res_le.value.equals(u)) { return false; }
    const res_le_bad = Uuid.fromSliceLe(ble[0..4]);
    if (!res_le_bad.isErr() || res_le_bad.err.kind.tag != ErrorKindTag.ParseByteLength) { return false; }

    return true;
}
