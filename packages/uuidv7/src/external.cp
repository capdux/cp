// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// External ecosystem integrations (serde, borsh, bytemuck, arbitrary, slog)
// mirroring Rust uuid/src/external/{serde_support.rs, borsh_support.rs, arbitrary_support.rs, slog_support.rs}.

import { UuidError, ErrorKindTag, strEq } from "./error.cp";
import { Bytes, Uuid, NonNilUuid, UuidResult, NonNilResult, Variant, Version, someUuidV4, someUuidV4Alt } from "./uuid.cp";
import { parseStr, parseHyphenated, parseSimple, parseUrn, parseBraced } from "./parser.cp";
import { Hyphenated, Simple, Urn, Braced } from "./fmt.cp";
import { Builder } from "./builder.cp";

const FEATURE_SERDE: bool = true;
const FEATURE_BORSH: bool = true;
const FEATURE_BYTEMUCK: bool = true;
const FEATURE_ARBITRARY: bool = true;
const FEATURE_SLOG: bool = true;
const FEATURE_TEST: bool = true;

/// Trait abstracting format-specific UUID deserialization mirroring Rust `serde_support::UuidDeserialize`.
pub trait UuidDeserialize {
    /// Human-readable expectation string for deserialization error diagnostics.
    static fn expecting(): string;

    /// Deserializes a value from a formatted string slice.
    static fn deserializeStr(formatted: string): UuidResult;

    /// Deserializes a value from a raw byte slice.
    static fn deserializeSlice(bytes: []const u8): UuidResult;
}

impl UuidDeserialize for Uuid {
    static fn expecting(): string {
        return "a formatted UUID string";
    }

    static fn deserializeStr(formatted: string): UuidResult {
        return parseStr(formatted);
    }

    static fn deserializeSlice(bytes: []const u8): UuidResult {
        return Uuid.fromSlice(bytes);
    }
}

impl UuidDeserialize for Hyphenated {
    static fn expecting(): string {
        return "a UUID string in the hyphenated format";
    }

    static fn deserializeStr(formatted: string): UuidResult {
        const res = parseHyphenated(formatted);
        if (res.isOk()) {
            return UuidResult.okVal(Uuid.fromBytes(res.bytes));
        }
        return UuidResult.fail(res.invalid.intoErr());
    }

    static fn deserializeSlice(bytes: []const u8): UuidResult {
        const _b = bytes;
        return UuidResult.fail(UuidError.parseOther("expected a hyphenated UUID string"));
    }
}

impl UuidDeserialize for Simple {
    static fn expecting(): string {
        return "a UUID string in the simple format";
    }

    static fn deserializeStr(formatted: string): UuidResult {
        const res = parseSimple(formatted, false);
        if (res.isOk()) {
            return UuidResult.okVal(Uuid.fromBytes(res.bytes));
        }
        return UuidResult.fail(res.invalid.intoErr());
    }

    static fn deserializeSlice(bytes: []const u8): UuidResult {
        const _b = bytes;
        return UuidResult.fail(UuidError.parseOther("expected a simple UUID string"));
    }
}

impl UuidDeserialize for Urn {
    static fn expecting(): string {
        return "a UUID string in the URN format";
    }

    static fn deserializeStr(formatted: string): UuidResult {
        const res = parseUrn(formatted);
        if (res.isOk()) {
            return UuidResult.okVal(Uuid.fromBytes(res.bytes));
        }
        return UuidResult.fail(res.invalid.intoErr());
    }

    static fn deserializeSlice(bytes: []const u8): UuidResult {
        const _b = bytes;
        return UuidResult.fail(UuidError.parseOther("expected a URN UUID string"));
    }
}

impl UuidDeserialize for Braced {
    static fn expecting(): string {
        return "a UUID string in the braced format";
    }

    static fn deserializeStr(formatted: string): UuidResult {
        const res = parseBraced(formatted);
        if (res.isOk()) {
            return UuidResult.okVal(Uuid.fromBytes(res.bytes));
        }
        return UuidResult.fail(res.invalid.intoErr());
    }

    static fn deserializeSlice(bytes: []const u8): UuidResult {
        const _b = bytes;
        return UuidResult.fail(UuidError.parseOther("expected a braced UUID string"));
    }
}

/// Optional UUID deserialization outcome for `serde::*::option` adapters.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OptionalUuidResult {
    /// True if deserialization succeeded.
    pub is_ok: bool,
    /// True if a `Some(Uuid)` value is present (false for `None`).
    pub has_value: bool,
    /// Deserialized UUID when `is_ok && has_value`.
    pub value: Uuid,
    /// Error when `!is_ok`.
    pub err: UuidError,

    /// Constructs `Ok(Some(u))`.
    pub static fn okSome(u: Uuid): OptionalUuidResult {
        return OptionalUuidResult { is_ok: true, has_value: true, value: u, err: UuidError.nilErr() };
    }

    /// Constructs `Ok(None)`.
    pub static fn okNone(): OptionalUuidResult {
        return OptionalUuidResult { is_ok: true, has_value: false, value: Uuid.nil(), err: UuidError.nilErr() };
    }

    /// Constructs `Err(e)`.
    pub static fn fail(e: UuidError): OptionalUuidResult {
        return OptionalUuidResult { is_ok: false, has_value: false, value: Uuid.nil(), err: e };
    }

    /// Returns true if `Ok`.
    pub fn isOk(): bool { return _.is_ok; }

    /// Returns true if `Err`.
    pub fn isErr(): bool { return !_.is_ok; }
}

/// Serializes a [`Uuid`] for `serde`: lowercase hyphenated string when `human_readable == true`,
/// or raw 16 bytes when `human_readable == false`. Returns bytes written into `out`.
@cfg(FEATURE_SERDE)
pub fn serdeSerializeUuid(u: Uuid, human_readable: bool, out: []u8): usize {
    if (human_readable) {
        return Hyphenated.fromUuid(u).encodeLower(out).len;
    }
    return serdeCompactSerialize(u, out);
}

/// Deserializes a [`Uuid`] for `serde` from either a string (when `human_readable`) or 16 raw bytes.
@cfg(FEATURE_SERDE)
pub fn serdeDeserializeUuid(input: []const u8, human_readable: bool): UuidResult {
    if (human_readable) {
        return parseStr(input);
    }
    return Uuid.fromSlice(input);
}

/// Serializes a [`NonNilUuid`] for `serde`.
@cfg(FEATURE_SERDE)
pub fn serdeSerializeNonNil(u: NonNilUuid, human_readable: bool, out: []u8): usize {
    return serdeSerializeUuid(u.get(), human_readable, out);
}

/// Deserializes a [`NonNilUuid`] for `serde`, rejecting the nil UUID.
@cfg(FEATURE_SERDE)
pub fn serdeDeserializeNonNil(input: []const u8, human_readable: bool): NonNilResult {
    const res = serdeDeserializeUuid(input, human_readable);
    if (!res.isOk()) {
        return NonNilResult.fail(res.err);
    }
    return NonNilUuid.tryFrom(res.value);
}

/// `uuid::serde::compact::serialize` — writes a [`Uuid`] as 16 raw bytes into `out`.
@cfg(FEATURE_SERDE)
pub fn serdeCompactSerialize(u: Uuid, out: []u8): usize {
    if (out.len < 16) {
        return 0;
    }
    const b = u.asBytes();
    let i: usize = 0;
    while (i < 16) {
        out[i] = b[i];
        i += 1;
    }
    return 16;
}

/// `uuid::serde::compact::deserialize` — reads 16 raw bytes into a [`Uuid`].
@cfg(FEATURE_SERDE)
pub fn serdeCompactDeserialize(input: []const u8): UuidResult {
    return Uuid.fromSlice(input);
}

/// `uuid::serde::compact::option::serialize` — serializes an optional [`Uuid`] as 16 bytes (or 0 for `null`).
@cfg(FEATURE_SERDE)
pub fn serdeCompactOptionSerialize(u_opt: Uuid?, out: []u8): usize {
    if (u := u_opt) {
        return serdeCompactSerialize(u, out);
    }
    return 0;
}

/// `uuid::serde::compact::option::deserialize` — deserializes an optional 16-byte slice into `OptionalUuidResult`.
@cfg(FEATURE_SERDE)
pub fn serdeCompactOptionDeserialize(input_opt: ([]const u8)?): OptionalUuidResult {
    if (input := input_opt) {
        const res = serdeCompactDeserialize(input);
        if (res.isOk()) {
            return OptionalUuidResult.okSome(res.value);
        }
        return OptionalUuidResult.fail(res.err);
    }
    return OptionalUuidResult.okNone();
}

/// `uuid::serde::bytes::serialize` — serializes a [`Uuid`] as a 16-byte buffer.
@cfg(FEATURE_SERDE)
pub fn serdeBytesSerialize(u: Uuid, out: []u8): usize {
    return serdeCompactSerialize(u, out);
}

/// `uuid::serde::bytes::deserialize` — deserializes a 16-byte slice as a [`Uuid`].
@cfg(FEATURE_SERDE)
pub fn serdeBytesDeserialize(input: []const u8): UuidResult {
    return Uuid.fromSlice(input);
}

/// `uuid::serde::bytes::option::serialize` — serializes an optional [`Uuid`] as a byte buffer.
@cfg(FEATURE_SERDE)
pub fn serdeBytesOptionSerialize(u_opt: Uuid?, out: []u8): usize {
    return serdeCompactOptionSerialize(u_opt, out);
}

/// `uuid::serde::bytes::option::deserialize` — deserializes an optional byte slice as a [`Uuid`].
@cfg(FEATURE_SERDE)
pub fn serdeBytesOptionDeserialize(input_opt: ([]const u8)?): OptionalUuidResult {
    return serdeCompactOptionDeserialize(input_opt);
}

/// `uuid::serde::hyphenated::serialize` — serializes a [`Uuid`] as a 36-byte lowercase hyphenated string.
@cfg(FEATURE_SERDE)
pub fn serdeHyphenatedSerialize(u: Uuid, out: []u8): usize {
    return Hyphenated.fromUuid(u).encodeLower(out).len;
}

/// `uuid::serde::hyphenated::deserialize` — deserializes a strictly hyphenated UUID string.
@cfg(FEATURE_SERDE)
pub fn serdeHyphenatedDeserialize(input: string): UuidResult {
    return Hyphenated.deserializeStr(input);
}

/// `uuid::serde::hyphenated::option::serialize`.
@cfg(FEATURE_SERDE)
pub fn serdeHyphenatedOptionSerialize(u_opt: Uuid?, out: []u8): usize {
    if (u := u_opt) {
        return serdeHyphenatedSerialize(u, out);
    }
    return 0;
}

/// `uuid::serde::hyphenated::option::deserialize`.
@cfg(FEATURE_SERDE)
pub fn serdeHyphenatedOptionDeserialize(input_opt: string?): OptionalUuidResult {
    if (input := input_opt) {
        const res = serdeHyphenatedDeserialize(input);
        if (res.isOk()) {
            return OptionalUuidResult.okSome(res.value);
        }
        return OptionalUuidResult.fail(res.err);
    }
    return OptionalUuidResult.okNone();
}

/// `uuid::serde::simple::serialize` — serializes a [`Uuid`] as a 32-byte lowercase simple hex string.
@cfg(FEATURE_SERDE)
pub fn serdeSimpleSerialize(u: Uuid, out: []u8): usize {
    return Simple.fromUuid(u).encodeLower(out).len;
}

/// `uuid::serde::simple::deserialize` — deserializes a strictly 32-char simple UUID string.
@cfg(FEATURE_SERDE)
pub fn serdeSimpleDeserialize(input: string): UuidResult {
    return Simple.deserializeStr(input);
}

/// `uuid::serde::simple::option::serialize`.
@cfg(FEATURE_SERDE)
pub fn serdeSimpleOptionSerialize(u_opt: Uuid?, out: []u8): usize {
    if (u := u_opt) {
        return serdeSimpleSerialize(u, out);
    }
    return 0;
}

/// `uuid::serde::simple::option::deserialize`.
@cfg(FEATURE_SERDE)
pub fn serdeSimpleOptionDeserialize(input_opt: string?): OptionalUuidResult {
    if (input := input_opt) {
        const res = serdeSimpleDeserialize(input);
        if (res.isOk()) {
            return OptionalUuidResult.okSome(res.value);
        }
        return OptionalUuidResult.fail(res.err);
    }
    return OptionalUuidResult.okNone();
}

/// `uuid::serde::braced::serialize` — serializes a [`Uuid`] as a 38-byte `{...}` string.
@cfg(FEATURE_SERDE)
pub fn serdeBracedSerialize(u: Uuid, out: []u8): usize {
    return Braced.fromUuid(u).encodeLower(out).len;
}

/// `uuid::serde::braced::deserialize` — deserializes a strictly braced `{...}` UUID string.
@cfg(FEATURE_SERDE)
pub fn serdeBracedDeserialize(input: string): UuidResult {
    return Braced.deserializeStr(input);
}

/// `uuid::serde::braced::option::serialize`.
@cfg(FEATURE_SERDE)
pub fn serdeBracedOptionSerialize(u_opt: Uuid?, out: []u8): usize {
    if (u := u_opt) {
        return serdeBracedSerialize(u, out);
    }
    return 0;
}

/// `uuid::serde::braced::option::deserialize`.
@cfg(FEATURE_SERDE)
pub fn serdeBracedOptionDeserialize(input_opt: string?): OptionalUuidResult {
    if (input := input_opt) {
        const res = serdeBracedDeserialize(input);
        if (res.isOk()) {
            return OptionalUuidResult.okSome(res.value);
        }
        return OptionalUuidResult.fail(res.err);
    }
    return OptionalUuidResult.okNone();
}

/// `uuid::serde::urn::serialize` — serializes a [`Uuid`] as a 45-byte `urn:uuid:...` string.
@cfg(FEATURE_SERDE)
pub fn serdeUrnSerialize(u: Uuid, out: []u8): usize {
    return Urn.fromUuid(u).encodeLower(out).len;
}

/// `uuid::serde::urn::deserialize` — deserializes a strictly URN-formatted UUID string.
@cfg(FEATURE_SERDE)
pub fn serdeUrnDeserialize(input: string): UuidResult {
    return Urn.deserializeStr(input);
}

/// `uuid::serde::urn::option::serialize`.
@cfg(FEATURE_SERDE)
pub fn serdeUrnOptionSerialize(u_opt: Uuid?, out: []u8): usize {
    if (u := u_opt) {
        return serdeUrnSerialize(u, out);
    }
    return 0;
}

/// `uuid::serde::urn::option::deserialize`.
@cfg(FEATURE_SERDE)
pub fn serdeUrnOptionDeserialize(input_opt: string?): OptionalUuidResult {
    if (input := input_opt) {
        const res = serdeUrnDeserialize(input);
        if (res.isOk()) {
            return OptionalUuidResult.okSome(res.value);
        }
        return OptionalUuidResult.fail(res.err);
    }
    return OptionalUuidResult.okNone();
}

/// Borsh binary serialization for [`Uuid`] (writes 16 big-endian bytes).
/// Mirrors Rust `uuid/src/external/borsh_support.rs`.
@cfg(FEATURE_BORSH)
pub fn borshSerialize(u: Uuid, out: []u8): usize {
    return serdeCompactSerialize(u, out);
}

/// Borsh binary deserialization for [`Uuid`] (reads 16 bytes).
@cfg(FEATURE_BORSH)
pub fn borshDeserialize(input: []const u8): UuidResult {
    return Uuid.fromSlice(input);
}

/// `bytemuck::Zeroable::zeroed` equivalent returning [`Uuid.nil()`].
@cfg(FEATURE_BYTEMUCK)
pub fn bytemuckZeroed(): Uuid {
    return Uuid.nil();
}

/// `bytemuck::bytes_of` / `TransparentWrapper::peel` equivalent returning `[16]u8`.
@cfg(FEATURE_BYTEMUCK)
pub fn bytemuckPeel(u: Uuid): Bytes {
    return u.intoBytes();
}

/// `bytemuck::TransparentWrapper::wrap` equivalent wrapping `[16]u8` into [`Uuid`].
@cfg(FEATURE_BYTEMUCK)
pub fn bytemuckWrap(bytes: Bytes): Uuid {
    return Uuid.fromBytes(bytes);
}

/// Unstructured fuzzing input stream mirroring Rust `arbitrary::Unstructured`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnstructuredInput {
    /// Backing fuzzing byte buffer.
    pub data: []const u8,
    /// Current read cursor.
    pub pos: usize,

    /// Initializes a new `UnstructuredInput` cursor at offset `0`.
    pub static fn new(data: []const u8): UnstructuredInput {
        return UnstructuredInput { data: data, pos: 0 };
    }

    /// Returns the number of unread bytes remaining.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }

    /// Consumes 16 bytes for UUID generation, or returns `null` if fewer than 16 bytes remain.
    pub fn take16(*_): Bytes? {
        if (_.remaining() < 16) {
            return null;
        }
        let out: [16]u8 = undefined;
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += 16;
        return out;
    }
}

/// Generates an arbitrary Version 4 [`Uuid`] from `input`, mirroring Rust `arbitrary_support.rs`.
@cfg(FEATURE_ARBITRARY)
pub fn arbitraryUuid(input: *UnstructuredInput): UuidResult {
    if (b := input.take16()) {
        return UuidResult.okVal(Builder.fromRandomBytes(b).intoUuid());
    }
    return UuidResult.fail(UuidError.parseByteLength(input.remaining()));
}

/// Generates an arbitrary [`NonNilUuid`] from `input`, mirroring Rust `arbitrary_support.rs`.
@cfg(FEATURE_ARBITRARY)
pub fn arbitraryNonNilUuid(input: *UnstructuredInput): NonNilResult {
    const res = arbitraryUuid(input);
    if (!res.isOk()) {
        return NonNilResult.fail(res.err);
    }
    return NonNilUuid.tryFrom(res.value);
}

/// Exact byte-count size hint `(16, 16)` for `Arbitrary` implementations.
@cfg(FEATURE_ARBITRARY)
pub fn arbitrarySizeHint(): usize {
    return 16;
}

/// Formats a `key=uuid` structured log field into `out`, mirroring `slog_support.rs`.
@cfg(FEATURE_SLOG)
pub fn slogFormatKv(key: string, u: Uuid, out: []u8): usize {
    let p: usize = 0;
    let i: usize = 0;
    while (i < key.len && p < out.len) {
        out[p] = key[i];
        p += 1;
        i += 1;
    }
    if (p < out.len) {
        out[p] = 61; // '='
        p += 1;
    }
    if (p < out.len) {
        const written = Hyphenated.fromUuid(u).encodeLower(out[p..out.len]);
        p += written.len;
    }
    return p;
}

/// Visitor for human-readable UUID deserialization mirroring Rust `UuidReadableVisitor`.
///
/// Supports string slices, raw 16-byte slices, and 16-element byte sequences.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UuidReadableVisitor {
    /// Expected format tag for strict deserialization (`0`=any, `1`=simple, `2`=hyphenated, `3`=braced, `4`=urn).
    pub format_tag: u8,

    /// Creates a visitor accepting any UUID format.
    pub static fn any(): UuidReadableVisitor {
        return UuidReadableVisitor { format_tag: 0 };
    }

    /// Creates a visitor accepting only simple 32-char UUIDs.
    pub static fn simple(): UuidReadableVisitor {
        return UuidReadableVisitor { format_tag: 1 };
    }

    /// Creates a visitor accepting only hyphenated 36-char UUIDs.
    pub static fn hyphenated(): UuidReadableVisitor {
        return UuidReadableVisitor { format_tag: 2 };
    }

    /// Creates a visitor accepting only braced 38-char UUIDs.
    pub static fn braced(): UuidReadableVisitor {
        return UuidReadableVisitor { format_tag: 3 };
    }

    /// Creates a visitor accepting only URN 45-char UUIDs.
    pub static fn urn(): UuidReadableVisitor {
        return UuidReadableVisitor { format_tag: 4 };
    }

    /// Returns the human-readable expectation string for diagnostics.
    pub fn expecting(): string {
        if (_.format_tag == 1) { return Simple.expecting(); }
        if (_.format_tag == 2) { return Hyphenated.expecting(); }
        if (_.format_tag == 3) { return Braced.expecting(); }
        if (_.format_tag == 4) { return Urn.expecting(); }
        return Uuid.expecting();
    }

    /// Visits a UTF-8 string value and parses it according to `format_tag`.
    pub fn visitStr(value: string): UuidResult {
        if (_.format_tag == 1) { return Simple.deserializeStr(value); }
        if (_.format_tag == 2) { return Hyphenated.deserializeStr(value); }
        if (_.format_tag == 3) { return Braced.deserializeStr(value); }
        if (_.format_tag == 4) { return Urn.deserializeStr(value); }
        return Uuid.deserializeStr(value);
    }

    /// Visits a raw byte slice; only accepted when `format_tag == 0` (`Uuid`).
    pub fn visitBytes(value: []const u8): UuidResult {
        if (_.format_tag == 0) {
            return Uuid.deserializeSlice(value);
        }
        return UuidResult.fail(UuidError.parseOther(_.expecting()));
    }

    /// Visits a sequence of byte elements (e.g. JSON array `[u8; 16]`).
    pub fn visitSeq(seq: []const u8): UuidResult {
        if (_.format_tag != 0) {
            return UuidResult.fail(UuidError.parseOther(_.expecting()));
        }
        return UuidBytesVisitor.new().visitSeq(seq);
    }
}

/// Visitor for binary / sequence UUID deserialization mirroring Rust `UuidBytesVisitor`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UuidBytesVisitor {
    /// Dummy tag for non-zero-sized layout.
    pub _tag: u8,

    /// Constructs a new `UuidBytesVisitor`.
    pub static fn new(): UuidBytesVisitor {
        return UuidBytesVisitor { _tag: 0 };
    }

    /// Returns `"a 16 byte array"`.
    pub fn expecting(): string {
        return "a 16 byte array";
    }

    /// Visits a raw byte slice, verifying exact 16-byte length.
    pub fn visitBytes(value: []const u8): UuidResult {
        return Uuid.fromSlice(value);
    }

    /// Visits a sequence of bytes, collecting up to 16 elements and rejecting short/long sequences.
    pub fn visitSeq(seq: []const u8): UuidResult {
        let bytes: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let count: usize = 0;
        let i: usize = 0;
        while (i < seq.len) {
            if (count < 16) {
                bytes[count] = seq[i];
            }
            count += 1;
            i += 1;
        }
        if (count != 16) {
            return UuidResult.fail(UuidError.parseByteLength(count));
        }
        return UuidResult.okVal(Uuid.fromBytes(bytes));
    }
}

/// Serde adapter struct mirroring `uuid::serde::compact` and `compact::option`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeCompact {
    /// Wrapped UUID value.
    pub value: Uuid,

    /// Wraps a `Uuid` for compact 16-byte serialization.
    pub static fn wrap(u: Uuid): SerdeCompact {
        return SerdeCompact { value: u };
    }

    /// Serializes into `out` as 16 raw bytes.
    pub fn serialize(out: []u8): usize {
        return serdeCompactSerialize(_.value, out);
    }

    /// Deserializes 16 raw bytes into a `UuidResult`.
    pub static fn deserialize(input: []const u8): UuidResult {
        return serdeCompactDeserialize(input);
    }

    /// Serializes an optional `Uuid` into `out`.
    pub static fn optionSerialize(u_opt: Uuid?, out: []u8): usize {
        return serdeCompactOptionSerialize(u_opt, out);
    }

    /// Deserializes an optional 16-byte slice.
    pub static fn optionDeserialize(input_opt: ([]const u8)?): OptionalUuidResult {
        return serdeCompactOptionDeserialize(input_opt);
    }
}

/// Serde adapter struct mirroring `uuid::serde::bytes` and `bytes::option`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeBytes {
    /// Wrapped UUID value.
    pub value: Uuid,

    /// Wraps a `Uuid` for byte-slice serialization.
    pub static fn wrap(u: Uuid): SerdeBytes {
        return SerdeBytes { value: u };
    }

    /// Serializes into `out` as 16 bytes.
    pub fn serialize(out: []u8): usize {
        return serdeBytesSerialize(_.value, out);
    }

    /// Deserializes a byte slice into a `UuidResult`.
    pub static fn deserialize(input: []const u8): UuidResult {
        return serdeBytesDeserialize(input);
    }

    /// Serializes an optional `Uuid` into `out`.
    pub static fn optionSerialize(u_opt: Uuid?, out: []u8): usize {
        return serdeBytesOptionSerialize(u_opt, out);
    }

    /// Deserializes an optional byte slice.
    pub static fn optionDeserialize(input_opt: ([]const u8)?): OptionalUuidResult {
        return serdeBytesOptionDeserialize(input_opt);
    }
}

/// Serde adapter struct mirroring `uuid::serde::hyphenated` and `hyphenated::option`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeHyphenated {
    /// Wrapped UUID value.
    pub value: Uuid,

    /// Wraps a `Uuid` for hyphenated string serialization.
    pub static fn wrap(u: Uuid): SerdeHyphenated {
        return SerdeHyphenated { value: u };
    }

    /// Serializes into `out` as a 36-byte lowercase hyphenated string.
    pub fn serialize(out: []u8): usize {
        return serdeHyphenatedSerialize(_.value, out);
    }

    /// Deserializes a strictly hyphenated UUID string.
    pub static fn deserialize(input: string): UuidResult {
        return serdeHyphenatedDeserialize(input);
    }

    /// Serializes an optional `Uuid` as a hyphenated string.
    pub static fn optionSerialize(u_opt: Uuid?, out: []u8): usize {
        return serdeHyphenatedOptionSerialize(u_opt, out);
    }

    /// Deserializes an optional hyphenated UUID string.
    pub static fn optionDeserialize(input_opt: string?): OptionalUuidResult {
        return serdeHyphenatedOptionDeserialize(input_opt);
    }
}

/// Serde adapter struct mirroring `uuid::serde::simple` and `simple::option`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeSimple {
    /// Wrapped UUID value.
    pub value: Uuid,

    /// Wraps a `Uuid` for simple 32-char string serialization.
    pub static fn wrap(u: Uuid): SerdeSimple {
        return SerdeSimple { value: u };
    }

    /// Serializes into `out` as a 32-byte lowercase simple hex string.
    pub fn serialize(out: []u8): usize {
        return serdeSimpleSerialize(_.value, out);
    }

    /// Deserializes a strictly simple 32-char UUID string.
    pub static fn deserialize(input: string): UuidResult {
        return serdeSimpleDeserialize(input);
    }

    /// Serializes an optional `Uuid` as a simple string.
    pub static fn optionSerialize(u_opt: Uuid?, out: []u8): usize {
        return serdeSimpleOptionSerialize(u_opt, out);
    }

    /// Deserializes an optional simple UUID string.
    pub static fn optionDeserialize(input_opt: string?): OptionalUuidResult {
        return serdeSimpleOptionDeserialize(input_opt);
    }
}

/// Serde adapter struct mirroring `uuid::serde::braced` and `braced::option`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeBraced {
    /// Wrapped UUID value.
    pub value: Uuid,

    /// Wraps a `Uuid` for braced `{...}` string serialization.
    pub static fn wrap(u: Uuid): SerdeBraced {
        return SerdeBraced { value: u };
    }

    /// Serializes into `out` as a 38-byte lowercase braced string.
    pub fn serialize(out: []u8): usize {
        return serdeBracedSerialize(_.value, out);
    }

    /// Deserializes a strictly braced UUID string.
    pub static fn deserialize(input: string): UuidResult {
        return serdeBracedDeserialize(input);
    }

    /// Serializes an optional `Uuid` as a braced string.
    pub static fn optionSerialize(u_opt: Uuid?, out: []u8): usize {
        return serdeBracedOptionSerialize(u_opt, out);
    }

    /// Deserializes an optional braced UUID string.
    pub static fn optionDeserialize(input_opt: string?): OptionalUuidResult {
        return serdeBracedOptionDeserialize(input_opt);
    }
}

/// Serde adapter struct mirroring `uuid::serde::urn` and `urn::option`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeUrn {
    /// Wrapped UUID value.
    pub value: Uuid,

    /// Wraps a `Uuid` for URN `urn:uuid:...` string serialization.
    pub static fn wrap(u: Uuid): SerdeUrn {
        return SerdeUrn { value: u };
    }

    /// Serializes into `out` as a 45-byte lowercase URN string.
    pub fn serialize(out: []u8): usize {
        return serdeUrnSerialize(_.value, out);
    }

    /// Deserializes a strictly URN-formatted UUID string.
    pub static fn deserialize(input: string): UuidResult {
        return serdeUrnDeserialize(input);
    }

    /// Serializes an optional `Uuid` as a URN string.
    pub static fn optionSerialize(u_opt: Uuid?, out: []u8): usize {
        return serdeUrnOptionSerialize(u_opt, out);
    }

    /// Deserializes an optional URN UUID string.
    pub static fn optionDeserialize(input_opt: string?): OptionalUuidResult {
        return serdeUrnOptionDeserialize(input_opt);
    }
}

/// Token kind emitted by the deterministic serde verification harness,
/// mirroring `serde_test::Token` in Rust `uuid/src/external/serde_support.rs`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SerdeTokenKind: u8 {
    /// UTF-8 string token.
    Str = 0,
    /// Raw byte-slice token.
    Bytes = 1,
    /// Fixed 16-byte tuple/array token.
    Tuple16 = 2,
    /// `None` optional token.
    NoneVal = 3,
    /// `Some(Str)` optional token.
    SomeStr = 4,
    /// `Some(Bytes)` optional token.
    SomeBytes = 5,
    /// `Some(Tuple16)` optional token.
    SomeTuple16 = 6,
}

/// Self-contained serialized token record for verifying serde roundtrips without external deps.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeToken {
    /// Discriminant of the serialized token.
    pub kind: SerdeTokenKind,
    /// Inline byte payload (up to 64 bytes, sufficient for 45-byte URN strings).
    pub payload: [64]u8,
    /// Active length of `payload`.
    pub payload_len: usize,

    /// Constructs a `None` token.
    pub static fn noneToken(): SerdeToken {
        let p: [64]u8 = undefined;
        let i: usize = 0;
        while (i < 64) { p[i] = 0; i += 1; }
        return SerdeToken { kind: SerdeTokenKind.NoneVal, payload: p, payload_len: 0 };
    }

    /// Constructs a token with `kind` and copied `data` bytes.
    pub static fn fromSlice(kind: SerdeTokenKind, data: []const u8): SerdeToken {
        let p: [64]u8 = undefined;
        let i: usize = 0;
        while (i < 64) { p[i] = 0; i += 1; }
        const n: usize = if (data.len < 64) data.len else 64;
        let j: usize = 0;
        while (j < n) {
            p[j] = data[j];
            j += 1;
        }
        return SerdeToken { kind: kind, payload: p, payload_len: n };
    }

    /// Returns true if two `SerdeToken` values have identical kind and payload bytes.
    pub fn equals(other: SerdeToken): bool {
        if (_.kind != other.kind || _.payload_len != other.payload_len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.payload_len) {
            if (_.payload[i] != other.payload[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Serializes `u` into a [`SerdeToken`] using the default `Uuid` serde representation.
@cfg(FEATURE_SERDE)
pub fn serdeEncodeToken(u: Uuid, human_readable: bool): SerdeToken {
    let buf: [64]u8 = undefined;
    const n = serdeSerializeUuid(u, human_readable, buf[0..64]);
    const k = if (human_readable) SerdeTokenKind.Str else SerdeTokenKind.Bytes;
    return SerdeToken.fromSlice(k, buf[0..n]);
}

/// Deserializes a [`SerdeToken`] into a [`UuidResult`] using default `Uuid` serde rules.
@cfg(FEATURE_SERDE)
pub fn serdeDecodeToken(tok: SerdeToken, human_readable: bool): UuidResult {
    if (tok.kind == SerdeTokenKind.Str) {
        return serdeDeserializeUuid(tok.payload[0..tok.payload_len], true);
    }
    if (tok.kind == SerdeTokenKind.Bytes || tok.kind == SerdeTokenKind.Tuple16) {
        return serdeDeserializeUuid(tok.payload[0..tok.payload_len], false);
    }
    const _hr = human_readable;
    return UuidResult.fail(UuidError.parseOther("unexpected serde token kind"));
}

/// Serializes an optional `Uuid` into a [`SerdeToken`] using compact/bytes representation.
@cfg(FEATURE_SERDE)
pub fn serdeEncodeOptionBytesToken(u_opt: Uuid?, as_tuple: bool): SerdeToken {
    if (u := u_opt) {
        let buf: [16]u8 = undefined;
        const _n = serdeCompactSerialize(u, buf[0..16]);
        const k = if (as_tuple) SerdeTokenKind.SomeTuple16 else SerdeTokenKind.SomeBytes;
        return SerdeToken.fromSlice(k, buf[0..16]);
    }
    return SerdeToken.noneToken();
}

/// Serializes an optional `Uuid` into a [`SerdeToken`] using a string format (`1`=simple, `2`=hyphenated, `3`=braced, `4`=urn).
@cfg(FEATURE_SERDE)
pub fn serdeEncodeOptionStrToken(u_opt: Uuid?, fmt_tag: u8): SerdeToken {
    if (u := u_opt) {
        let buf: [64]u8 = undefined;
        let n: usize = 0;
        if (fmt_tag == 1) {
            n = serdeSimpleSerialize(u, buf[0..64]);
        } else if (fmt_tag == 2) {
            n = serdeHyphenatedSerialize(u, buf[0..64]);
        } else if (fmt_tag == 3) {
            n = serdeBracedSerialize(u, buf[0..64]);
        } else {
            n = serdeUrnSerialize(u, buf[0..64]);
        }
        return SerdeToken.fromSlice(SerdeTokenKind.SomeStr, buf[0..n]);
    }
    return SerdeToken.noneToken();
}

/// Deserializes an optional [`SerdeToken`] for string format `fmt_tag` (`1`..`4`).
@cfg(FEATURE_SERDE)
pub fn serdeDecodeOptionStrToken(tok: SerdeToken, fmt_tag: u8): OptionalUuidResult {
    if (tok.kind == SerdeTokenKind.NoneVal) {
        return OptionalUuidResult.okNone();
    }
    if (tok.kind != SerdeTokenKind.SomeStr) {
        return OptionalUuidResult.fail(UuidError.parseOther("expected optional string token"));
    }
    const slice = tok.payload[0..tok.payload_len];
    if (fmt_tag == 1) { return serdeSimpleOptionDeserialize(slice); }
    if (fmt_tag == 2) { return serdeHyphenatedOptionDeserialize(slice); }
    if (fmt_tag == 3) { return serdeBracedOptionDeserialize(slice); }
    return serdeUrnOptionDeserialize(slice);
}

/// Extended serde token-stream test suite mirroring `serde_support.rs` `mod serde_tests`.
@cfg(FEATURE_TEST)
pub fn runSerdeTokenTests(): bool {
    const u = someUuidV4Alt();
    const u_nil = Uuid.nil();

    // Default Uuid readable vs binary tokens
    const tok_hr = serdeEncodeToken(u, true);
    const exp_hr = SerdeToken.fromSlice(SerdeTokenKind.Str, "f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4");
    if (!tok_hr.equals(exp_hr)) { return false; }
    const dec_hr = serdeDecodeToken(tok_hr, true);
    if (!dec_hr.isOk() || !dec_hr.value.equals(u)) { return false; }

    const tok_bin = serdeEncodeToken(u, false);
    if (tok_bin.kind != SerdeTokenKind.Bytes || tok_bin.payload_len != 16) { return false; }
    const dec_bin = serdeDecodeToken(tok_bin, false);
    if (!dec_bin.isOk() || !dec_bin.value.equals(u)) { return false; }

    // Reject malformed tokens
    const bad_len_tok = SerdeToken.fromSlice(SerdeTokenKind.Bytes, "short");
    if (!serdeDecodeToken(bad_len_tok, false).isErr()) { return false; }
    const bad_str_tok = SerdeToken.fromSlice(SerdeTokenKind.Str, "not-a-valid-uuid");
    if (!serdeDecodeToken(bad_str_tok, true).isErr()) { return false; }
    if (!serdeDecodeToken(SerdeToken.noneToken(), true).isErr()) { return false; }

    // Optional bytes / tuple16 roundtrip
    const none_b = serdeEncodeOptionBytesToken(null, false);
    if (none_b.kind != SerdeTokenKind.NoneVal) { return false; }
    const some_b = serdeEncodeOptionBytesToken(u, false);
    if (some_b.kind != SerdeTokenKind.SomeBytes || some_b.payload_len != 16) { return false; }
    const some_t = serdeEncodeOptionBytesToken(u_nil, true);
    if (some_t.kind != SerdeTokenKind.SomeTuple16 || some_t.payload_len != 16) { return false; }

    // Optional string adapters roundtrip across all 4 formats (1=simple, 2=hyphenated, 3=braced, 4=urn)
    let fmt_id: u8 = 1;
    while (fmt_id <= 4) {
        const t_none = serdeEncodeOptionStrToken(null, fmt_id);
        const r_none = serdeDecodeOptionStrToken(t_none, fmt_id);
        if (!r_none.isOk() || r_none.has_value) { return false; }

        const t_some = serdeEncodeOptionStrToken(u, fmt_id);
        const r_some = serdeDecodeOptionStrToken(t_some, fmt_id);
        if (!r_some.isOk() || !r_some.has_value || !r_some.value.equals(u)) { return false; }

        // Cross-format mismatch must fail
        const other_fmt: u8 = if (fmt_id == 4) 1 else fmt_id + 1;
        const r_mismatch = serdeDecodeOptionStrToken(t_some, other_fmt);
        if (!r_mismatch.isErr()) { return false; }

        fmt_id += 1;
    }

    return true;
}

/// Negative and edge-case tests for serde, borsh, arbitrary, and slog adapters.
@cfg(FEATURE_TEST)
pub fn runExternalEdgeTests(): bool {
    const u = someUuidV4();
    let small: [8]u8 = undefined;
    let buf: [64]u8 = undefined;

    // 1. Short output buffer returns 0 for compact/bytes/borsh
    if (serdeCompactSerialize(u, small[0..8]) != 0) { return false; }
    if (serdeBytesSerialize(u, small[0..8]) != 0) { return false; }
    if (borshSerialize(u, small[0..8]) != 0) { return false; }

    // 2. NonNilUuid binary serde roundtrip and nil rejection
    const nn = NonNilUuid.newUnchecked(u);
    const n_nn_bin = serdeSerializeNonNil(nn, false, buf[0..64]);
    if (n_nn_bin != 16) { return false; }
    const de_nn_bin = serdeDeserializeNonNil(buf[0..16], false);
    if (!de_nn_bin.isOk() || !de_nn_bin.value.equals(nn)) { return false; }

    const zeros: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const de_nil_bin = serdeDeserializeNonNil(zeros[0..16], false);
    if (!de_nil_bin.isErr() || de_nil_bin.err.kind.tag != ErrorKindTag.Nil) { return false; }

    // 3. Invalid byte sequence lengths in UuidBytesVisitor (0, 15, 17)
    const bv = UuidBytesVisitor.new();
    const empty_bytes: [1]u8 = [0];
    if (!bv.visitSeq(empty_bytes[0..0]).isErr()) { return false; }
    if (!bv.visitSeq(zeros[0..15]).isErr()) { return false; }
    let too_long: [17]u8 = undefined;
    let i: usize = 0;
    while (i < 17) { too_long[i] = i as u8; i += 1; }
    if (!bv.visitSeq(too_long[0..17]).isErr()) { return false; }

    // 4. Visitor expecting strings
    if (!strEq(UuidReadableVisitor.any().expecting(), "a formatted UUID string")) { return false; }
    if (!strEq(UuidReadableVisitor.simple().expecting(), "a UUID string in the simple format")) { return false; }
    if (!strEq(UuidReadableVisitor.hyphenated().expecting(), "a UUID string in the hyphenated format")) { return false; }
    if (!strEq(UuidReadableVisitor.braced().expecting(), "a UUID string in the braced format")) { return false; }
    if (!strEq(UuidReadableVisitor.urn().expecting(), "a UUID string in the URN format")) { return false; }
    if (!strEq(bv.expecting(), "a 16 byte array")) { return false; }

    // 5. Borsh rejects non-16-byte slices
    if (!borshDeserialize(zeros[0..15]).isErr()) { return false; }
    if (!borshDeserialize(too_long[0..17]).isErr()) { return false; }

    // 6. Option serialize for simple/hyphenated/braced/urn on null returns 0
    if (SerdeSimple.optionSerialize(null, buf[0..64]) != 0) { return false; }
    if (SerdeHyphenated.optionSerialize(null, buf[0..64]) != 0) { return false; }
    if (SerdeBraced.optionSerialize(null, buf[0..64]) != 0) { return false; }
    if (SerdeUrn.optionSerialize(null, buf[0..64]) != 0) { return false; }
    if (SerdeBytes.optionSerialize(null, buf[0..64]) != 0) { return false; }

    return true;
}

/// Self-test suite mirroring Rust `serde_support.rs`, `borsh_support.rs`,
/// `arbitrary_support.rs`, and `slog_support.rs` tests.
@cfg(FEATURE_TEST)
pub fn runExternalSelfTests(): bool {
    if (!runExternalEdgeTests()) { return false; }
    if (!runSerdeTokenTests()) { return false; }
    const u = someUuidV4Alt(); // f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4
    const u_alt = someUuidV4();
    let buf: [64]u8 = undefined;

    // 1. Serde default human-readable & binary
    const n_hr = serdeSerializeUuid(u, true, buf[0..64]);
    if (!strEq(buf[0..n_hr], "f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4")) { return false; }
    const de_hr = serdeDeserializeUuid(buf[0..n_hr], true);
    if (!de_hr.isOk() || !de_hr.value.equals(u)) { return false; }

    const n_bin = serdeSerializeUuid(u, false, buf[0..64]);
    if (n_bin != 16) { return false; }
    const de_bin = serdeDeserializeUuid(buf[0..16], false);
    if (!de_bin.isOk() || !de_bin.value.equals(u)) { return false; }

    // 2. Serde adapters: simple, hyphenated, braced, urn, compact, bytes
    const n_s = SerdeSimple.wrap(u).serialize(buf[0..64]);
    if (!strEq(buf[0..n_s], "f9168c5eceb24faab6bf329bf39fa1e4")) { return false; }
    if (!SerdeSimple.deserialize(buf[0..n_s]).value.equals(u)) { return false; }
    if (!SerdeSimple.deserialize("f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4").isErr()) { return false; }

    const n_h = SerdeHyphenated.wrap(u).serialize(buf[0..64]);
    if (!strEq(buf[0..n_h], "f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4")) { return false; }
    if (!SerdeHyphenated.deserialize(buf[0..n_h]).value.equals(u)) { return false; }
    if (!SerdeHyphenated.deserialize("f9168c5eceb24faab6bf329bf39fa1e4").isErr()) { return false; }

    const n_b = SerdeBraced.wrap(u).serialize(buf[0..64]);
    if (!strEq(buf[0..n_b], "{f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4}")) { return false; }
    if (!SerdeBraced.deserialize(buf[0..n_b]).value.equals(u)) { return false; }
    if (!SerdeBraced.deserialize("f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4").isErr()) { return false; }

    const n_u = SerdeUrn.wrap(u).serialize(buf[0..64]);
    if (!strEq(buf[0..n_u], "urn:uuid:f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4")) { return false; }
    if (!SerdeUrn.deserialize(buf[0..n_u]).value.equals(u)) { return false; }
    if (!SerdeUrn.deserialize("f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4").isErr()) { return false; }

    const n_c = SerdeCompact.wrap(u).serialize(buf[0..64]);
    if (n_c != 16) { return false; }
    if (!SerdeCompact.deserialize(buf[0..16]).value.equals(u)) { return false; }
    if (!SerdeCompact.deserialize(buf[0..15]).isErr()) { return false; }

    const n_by = SerdeBytes.wrap(u_alt).serialize(buf[0..64]);
    if (n_by != 16) { return false; }
    if (!SerdeBytes.deserialize(buf[0..16]).value.equals(u_alt)) { return false; }

    // Option roundtrips (None & Some) across all 6 adapters
    if (SerdeCompact.optionSerialize(null, buf[0..64]) != 0) { return false; }
    if (SerdeCompact.optionSerialize(u, buf[0..64]) != 16) { return false; }
    const oc_none = SerdeCompact.optionDeserialize(null);
    if (!oc_none.isOk() || oc_none.has_value) { return false; }
    const oc_some = SerdeCompact.optionDeserialize(buf[0..16]);
    if (!oc_some.isOk() || !oc_some.has_value || !oc_some.value.equals(u)) { return false; }

    const ob_none = SerdeBytes.optionDeserialize(null);
    if (!ob_none.isOk() || ob_none.has_value) { return false; }

    const oh_none = SerdeHyphenated.optionDeserialize(null);
    if (!oh_none.isOk() || oh_none.has_value) { return false; }
    const oh_some = SerdeHyphenated.optionDeserialize("f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4");
    if (!oh_some.isOk() || !oh_some.has_value || !oh_some.value.equals(u)) { return false; }

    const os_none = SerdeSimple.optionDeserialize(null);
    if (!os_none.isOk() || os_none.has_value) { return false; }
    const os_some = SerdeSimple.optionDeserialize("f9168c5eceb24faab6bf329bf39fa1e4");
    if (!os_some.isOk() || !os_some.has_value || !os_some.value.equals(u)) { return false; }

    const obr_none = SerdeBraced.optionDeserialize(null);
    if (!obr_none.isOk() || obr_none.has_value) { return false; }
    const obr_some = SerdeBraced.optionDeserialize("{f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4}");
    if (!obr_some.isOk() || !obr_some.has_value || !obr_some.value.equals(u)) { return false; }

    const ou_none = SerdeUrn.optionDeserialize(null);
    if (!ou_none.isOk() || ou_none.has_value) { return false; }
    const ou_some = SerdeUrn.optionDeserialize("urn:uuid:f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4");
    if (!ou_some.isOk() || !ou_some.has_value || !ou_some.value.equals(u)) { return false; }

    // Visitor tests (UuidReadableVisitor & UuidBytesVisitor)
    const v_any = UuidReadableVisitor.any();
    if (!v_any.visitStr("f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4").value.equals(u)) { return false; }
    if (!v_any.visitBytes(buf[0..16]).value.equals(u)) { return false; }
    if (!v_any.visitSeq(buf[0..16]).value.equals(u)) { return false; }
    if (!v_any.visitSeq(buf[0..10]).isErr()) { return false; }
    if (!UuidReadableVisitor.simple().visitBytes(buf[0..16]).isErr()) { return false; }
    if (!UuidReadableVisitor.hyphenated().visitSeq(buf[0..16]).isErr()) { return false; }

    // NonNilUuid serde rejects nil
    if (!serdeDeserializeNonNil("00000000-0000-0000-0000-000000000000", true).isErr()) { return false; }
    if (!serdeDeserializeNonNil("f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4", true).isOk()) { return false; }

    // 3. Borsh roundtrip
    const nb = borshSerialize(u, buf[0..64]);
    if (nb != 16) { return false; }
    const db = borshDeserialize(buf[0..16]);
    if (!db.isOk() || !db.value.equals(u)) { return false; }

    // 4. Bytemuck wrap/peel/zeroed
    if (!bytemuckZeroed().isNil()) { return false; }
    if (!bytemuckWrap(bytemuckPeel(u)).equals(u)) { return false; }

    // 5. Arbitrary fuzzing support
    const zeros: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let inp = UnstructuredInput.new(zeros[0..16]);
    const arb = arbitraryUuid(&inp);
    if (!arb.isOk() || arb.value.getVersionNum() != 4 || arb.value.getVariant() != Variant.RFC4122) {
        return false;
    }
    if (!arbitraryUuid(&inp).isErr()) { return false; }

    let inp2 = UnstructuredInput.new(zeros[0..16]);
    const arb_nn = arbitraryNonNilUuid(&inp2);
    if (!arb_nn.isOk() || arb_nn.value.get().isNil()) { return false; }
    if (arbitrarySizeHint() != 16) { return false; }

    // 6. Slog structured KV formatting
    const n_kv = slogFormatKv("id", u, buf[0..64]);
    if (!strEq(buf[0..n_kv], "id=f9168c5e-ceb2-4faa-b6bf-329bf39fa1e4")) { return false; }

    return true;
}
