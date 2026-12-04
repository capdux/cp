// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Formatting adapters (Hyphenated, Simple, Urn, Braced) mirroring Rust uuid/src/fmt.rs.

import { UuidError, strEq } from "./error.cp";
import { Bytes, Uuid, UuidResult, someUuidNil, someUuidV1, someUuidV3, someUuidV4, someUuidV5, someUuidV6, someUuidV7, someUuidV8, someUuidMax } from "./uuid.cp";
import { parseHyphenated, parseSimple, parseUrn, parseBraced, parseStr } from "./parser.cp";

const FEATURE_STD: bool = true;
const FEATURE_TEST: bool = true;

/// Length of a simple [`Uuid`] string (`32` bytes).
pub const SIMPLE_LENGTH: usize = 32;

/// Length of a hyphenated [`Uuid`] string (`36` bytes).
pub const HYPHENATED_LENGTH: usize = 36;

/// Length of a braced [`Uuid`] string (`38` bytes).
pub const BRACED_LENGTH: usize = 38;

/// Length of a URN [`Uuid`] string (`45` bytes).
pub const URN_LENGTH: usize = 45;

/// Trait implemented by all UUID string format adapters (`Hyphenated`, `Simple`, `Urn`, `Braced`).
pub trait UuidFormatter {
    /// Returns the exact ASCII byte length of this format.
    fn encodedLength(): usize;

    /// Encodes the wrapped UUID in lowercase ASCII into `buffer` and returns the encoded slice.
    fn encodeLower(buffer: []u8): []u8;

    /// Encodes the wrapped UUID in uppercase ASCII into `buffer` and returns the encoded slice.
    fn encodeUpper(buffer: []u8): []u8;

    /// Returns the underlying [`Uuid`].
    fn intoUuid(): Uuid;
}

/// Maps a hex nibble (`0..=15`) to its ASCII byte.
/// `alpha_offset` is `0x27` for lowercase (`a`-`f`) and `0x07` for uppercase (`A`-`F`).
pub fn nibbleToHex(nibble: u8, alpha_offset: u8): u8 {
    const add: u8 = if (nibble > 9) alpha_offset else 0;
    return nibble + 48 + add;
}

/// Formats 16 UUID bytes into a 32-byte simple hexadecimal array.
pub fn formatSimple(src: Bytes, upper: bool): [32]u8 {
    const alpha_offset: u8 = if (upper) 0x07 else 0x27;
    let dst: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 16) {
        const x: u8 = src[i];
        dst[i * 2] = nibbleToHex(x >> 4, alpha_offset);
        dst[i * 2 + 1] = nibbleToHex(x & 0x0F, alpha_offset);
        i += 1;
    }
    return dst;
}

/// Formats 16 UUID bytes into a 36-byte hyphenated hexadecimal array (`8-4-4-4-12`).
pub fn formatHyphenated(src: Bytes, upper: bool): [36]u8 {
    const simple: [32]u8 = formatSimple(src, upper);
    let dst: [36]u8 = undefined;

    let i: usize = 0;
    while (i < 8) {
        dst[i] = simple[i];
        i += 1;
    }
    dst[8] = 45;
    while (i < 12) {
        dst[i + 1] = simple[i];
        i += 1;
    }
    dst[13] = 45;
    while (i < 16) {
        dst[i + 2] = simple[i];
        i += 1;
    }
    dst[18] = 45;
    while (i < 20) {
        dst[i + 3] = simple[i];
        i += 1;
    }
    dst[23] = 45;
    while (i < 32) {
        dst[i + 4] = simple[i];
        i += 1;
    }
    return dst;
}

/// Formats 16 UUID bytes into a 38-byte braced hexadecimal array (`{8-4-4-4-12}`).
pub fn formatBraced(src: Bytes, upper: bool): [38]u8 {
    const hyph: [36]u8 = formatHyphenated(src, upper);
    let dst: [38]u8 = undefined;
    dst[0] = 123;
    let i: usize = 0;
    while (i < 36) {
        dst[i + 1] = hyph[i];
        i += 1;
    }
    dst[37] = 125;
    return dst;
}

/// Formats 16 UUID bytes into a 45-byte URN hexadecimal array (`urn:uuid:8-4-4-4-12`).
pub fn formatUrn(src: Bytes, upper: bool): [45]u8 {
    const prefix: [9]u8 = [117, 114, 110, 58, 117, 117, 105, 100, 58]; // "urn:uuid:"
    const hyph: [36]u8 = formatHyphenated(src, upper);
    let dst: [45]u8 = undefined;
    let p: usize = 0;
    while (p < 9) {
        dst[p] = prefix[p];
        p += 1;
    }
    let i: usize = 0;
    while (i < 36) {
        dst[9 + i] = hyph[i];
        i += 1;
    }
    return dst;
}

/// Writes `src` bytes into `buffer[0..len]` and returns the written subslice.
fn writeEncoded(buffer: []u8, src: []const u8): []u8 {
    const n: usize = if (buffer.len < src.len) buffer.len else src.len;
    let i: usize = 0;
    while (i < n) {
        buffer[i] = src[i];
        i += 1;
    }
    return buffer[0..n];
}

/// Encodes `src` as a 32-byte simple string into `buffer`.
pub fn encodeSimple(src: Bytes, buffer: []u8, upper: bool): []u8 {
    const arr: [32]u8 = formatSimple(src, upper);
    return writeEncoded(buffer, arr[0..32]);
}

/// Encodes `src` as a 36-byte hyphenated string into `buffer`.
pub fn encodeHyphenated(src: Bytes, buffer: []u8, upper: bool): []u8 {
    const arr: [36]u8 = formatHyphenated(src, upper);
    return writeEncoded(buffer, arr[0..36]);
}

/// Encodes `src` as a 38-byte braced string into `buffer`.
pub fn encodeBraced(src: Bytes, buffer: []u8, upper: bool): []u8 {
    const arr: [38]u8 = formatBraced(src, upper);
    return writeEncoded(buffer, arr[0..38]);
}

/// Encodes `src` as a 45-byte URN string into `buffer`.
pub fn encodeUrn(src: Bytes, buffer: []u8, upper: bool): []u8 {
    const arr: [45]u8 = formatUrn(src, upper);
    return writeEncoded(buffer, arr[0..45]);
}

/// Format a [`Uuid`] as a hyphenated string, like `67e55044-10b1-426f-9247-bb680e5fe0c8`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Hyphenated {
    /// Underlying UUID value.
    pub inner: Uuid,

    /// The length of a hyphenated [`Uuid`] string (`36`).
    pub static fn length(): usize {
        return HYPHENATED_LENGTH;
    }

    /// Creates a [`Hyphenated`] adapter from a [`Uuid`].
    pub static fn fromUuid(uuid: Uuid): Hyphenated {
        return Hyphenated { inner: uuid };
    }

    /// Parses a strictly hyphenated UUID string (`8-4-4-4-12`).
    pub static fn fromStr(s: string): HyphenatedResult {
        const res = parseHyphenated(s);
        if (res.isOk()) {
            return HyphenatedResult.okVal(Hyphenated { inner: Uuid.fromBytes(res.bytes) });
        }
        return HyphenatedResult.fail(res.invalid.intoErr());
    }

    /// Returns the default `Hyphenated` value wrapping [`Uuid.nil()`].
    pub static fn defaultValue(): Hyphenated {
        return Hyphenated { inner: Uuid.nil() };
    }

    /// Writes the [`Uuid`] as a lower-case hyphenated string to `buffer`.
    pub fn encodeLower(buffer: []u8): []u8 {
        return encodeHyphenated(_.inner.asBytes(), buffer, false);
    }

    /// Writes the [`Uuid`] as a lower-case hyphenated string to an uninitialized `buffer`.
    pub fn encodeLowerUninit(buffer: []u8): []u8 {
        return encodeHyphenated(_.inner.asBytes(), buffer, false);
    }

    /// Writes the [`Uuid`] as an upper-case hyphenated string to `buffer`.
    pub fn encodeUpper(buffer: []u8): []u8 {
        return encodeHyphenated(_.inner.asBytes(), buffer, true);
    }

    /// Writes the [`Uuid`] as an upper-case hyphenated string to an uninitialized `buffer`.
    pub fn encodeUpperUninit(buffer: []u8): []u8 {
        return encodeHyphenated(_.inner.asBytes(), buffer, true);
    }

    /// Formats the [`Uuid`] into a 36-byte lowercase ASCII array.
    pub fn toLowerArray(): [36]u8 {
        return formatHyphenated(_.inner.asBytes(), false);
    }

    /// Formats the [`Uuid`] into a 36-byte uppercase ASCII array.
    pub fn toUpperArray(): [36]u8 {
        return formatHyphenated(_.inner.asBytes(), true);
    }

    /// Returns a copy of the underlying [`Uuid`].
    pub fn asUuid(): Uuid {
        return _.inner;
    }

    /// Consumes the [`Hyphenated`], returning the underlying [`Uuid`].
    pub fn intoUuid(): Uuid {
        return _.inner;
    }

    /// Returns the encoded length (`36`).
    pub fn encodedLength(): usize {
        return HYPHENATED_LENGTH;
    }
}

impl UuidFormatter for Hyphenated {
    fn encodedLength(): usize {
        return HYPHENATED_LENGTH;
    }

    fn encodeLower(buffer: []u8): []u8 {
        return encodeHyphenated(_.inner.asBytes(), buffer, false);
    }

    fn encodeUpper(buffer: []u8): []u8 {
        return encodeHyphenated(_.inner.asBytes(), buffer, true);
    }

    fn intoUuid(): Uuid {
        return _.inner;
    }
}

/// Result wrapper for `Hyphenated.fromStr`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HyphenatedResult {
    /// True if parsing succeeded.
    pub is_ok: bool,
    /// Parsed `Hyphenated` adapter on success.
    pub value: Hyphenated,
    /// Detailed error on failure.
    pub err: UuidError,

    /// Constructs a successful `HyphenatedResult`.
    pub static fn okVal(v: Hyphenated): HyphenatedResult {
        return HyphenatedResult { is_ok: true, value: v, err: UuidError.nilErr() };
    }

    /// Constructs a failed `HyphenatedResult`.
    pub static fn fail(e: UuidError): HyphenatedResult {
        return HyphenatedResult { is_ok: false, value: Hyphenated.defaultValue(), err: e };
    }

    /// Returns true if `Ok`.
    pub fn isOk(): bool { return _.is_ok; }

    /// Returns true if `Err`.
    pub fn isErr(): bool { return !_.is_ok; }
}

/// Format a [`Uuid`] as a simple string, like `67e5504410b1426f9247bb680e5fe0c8`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Simple {
    /// Underlying UUID value.
    pub inner: Uuid,

    /// The length of a simple [`Uuid`] string (`32`).
    pub static fn length(): usize {
        return SIMPLE_LENGTH;
    }

    /// Creates a [`Simple`] adapter from a [`Uuid`].
    pub static fn fromUuid(uuid: Uuid): Simple {
        return Simple { inner: uuid };
    }

    /// Parses a strictly 32-character simple UUID string.
    pub static fn fromStr(s: string): SimpleResult {
        const res = parseSimple(s, false);
        if (res.isOk()) {
            return SimpleResult.okVal(Simple { inner: Uuid.fromBytes(res.bytes) });
        }
        return SimpleResult.fail(res.invalid.intoErr());
    }

    /// Returns the default `Simple` value wrapping [`Uuid.nil()`].
    pub static fn defaultValue(): Simple {
        return Simple { inner: Uuid.nil() };
    }

    /// Writes the [`Uuid`] as a lower-case simple string to `buffer`.
    pub fn encodeLower(buffer: []u8): []u8 {
        return encodeSimple(_.inner.asBytes(), buffer, false);
    }

    /// Writes the [`Uuid`] as a lower-case simple string to an uninitialized `buffer`.
    pub fn encodeLowerUninit(buffer: []u8): []u8 {
        return encodeSimple(_.inner.asBytes(), buffer, false);
    }

    /// Writes the [`Uuid`] as an upper-case simple string to `buffer`.
    pub fn encodeUpper(buffer: []u8): []u8 {
        return encodeSimple(_.inner.asBytes(), buffer, true);
    }

    /// Writes the [`Uuid`] as an upper-case simple string to an uninitialized `buffer`.
    pub fn encodeUpperUninit(buffer: []u8): []u8 {
        return encodeSimple(_.inner.asBytes(), buffer, true);
    }

    /// Formats the [`Uuid`] into a 32-byte lowercase ASCII array.
    pub fn toLowerArray(): [32]u8 {
        return formatSimple(_.inner.asBytes(), false);
    }

    /// Formats the [`Uuid`] into a 32-byte uppercase ASCII array.
    pub fn toUpperArray(): [32]u8 {
        return formatSimple(_.inner.asBytes(), true);
    }

    /// Returns a copy of the underlying [`Uuid`].
    pub fn asUuid(): Uuid {
        return _.inner;
    }

    /// Consumes the [`Simple`], returning the underlying [`Uuid`].
    pub fn intoUuid(): Uuid {
        return _.inner;
    }

    /// Returns the encoded length (`32`).
    pub fn encodedLength(): usize {
        return SIMPLE_LENGTH;
    }
}

impl UuidFormatter for Simple {
    fn encodedLength(): usize {
        return SIMPLE_LENGTH;
    }

    fn encodeLower(buffer: []u8): []u8 {
        return encodeSimple(_.inner.asBytes(), buffer, false);
    }

    fn encodeUpper(buffer: []u8): []u8 {
        return encodeSimple(_.inner.asBytes(), buffer, true);
    }

    fn intoUuid(): Uuid {
        return _.inner;
    }
}

/// Result wrapper for `Simple.fromStr`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SimpleResult {
    /// True if parsing succeeded.
    pub is_ok: bool,
    /// Parsed `Simple` adapter on success.
    pub value: Simple,
    /// Detailed error on failure.
    pub err: UuidError,

    /// Constructs a successful `SimpleResult`.
    pub static fn okVal(v: Simple): SimpleResult {
        return SimpleResult { is_ok: true, value: v, err: UuidError.nilErr() };
    }

    /// Constructs a failed `SimpleResult`.
    pub static fn fail(e: UuidError): SimpleResult {
        return SimpleResult { is_ok: false, value: Simple.defaultValue(), err: e };
    }

    /// Returns true if `Ok`.
    pub fn isOk(): bool { return _.is_ok; }

    /// Returns true if `Err`.
    pub fn isErr(): bool { return !_.is_ok; }
}

/// Format a [`Uuid`] as a URN string, like `urn:uuid:67e55044-10b1-426f-9247-bb680e5fe0c8`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Urn {
    /// Underlying UUID value.
    pub inner: Uuid,

    /// The length of a URN [`Uuid`] string (`45`).
    pub static fn length(): usize {
        return URN_LENGTH;
    }

    /// Creates a [`Urn`] adapter from a [`Uuid`].
    pub static fn fromUuid(uuid: Uuid): Urn {
        return Urn { inner: uuid };
    }

    /// Parses a strictly URN-formatted UUID string (`urn:uuid:...`).
    pub static fn fromStr(s: string): UrnResult {
        const res = parseUrn(s);
        if (res.isOk()) {
            return UrnResult.okVal(Urn { inner: Uuid.fromBytes(res.bytes) });
        }
        return UrnResult.fail(res.invalid.intoErr());
    }

    /// Returns the default `Urn` value wrapping [`Uuid.nil()`].
    pub static fn defaultValue(): Urn {
        return Urn { inner: Uuid.nil() };
    }

    /// Writes the [`Uuid`] as a lower-case URN string to `buffer`.
    pub fn encodeLower(buffer: []u8): []u8 {
        return encodeUrn(_.inner.asBytes(), buffer, false);
    }

    /// Writes the [`Uuid`] as a lower-case URN string to an uninitialized `buffer`.
    pub fn encodeLowerUninit(buffer: []u8): []u8 {
        return encodeUrn(_.inner.asBytes(), buffer, false);
    }

    /// Writes the [`Uuid`] as an upper-case URN string to `buffer`.
    pub fn encodeUpper(buffer: []u8): []u8 {
        return encodeUrn(_.inner.asBytes(), buffer, true);
    }

    /// Writes the [`Uuid`] as an upper-case URN string to an uninitialized `buffer`.
    pub fn encodeUpperUninit(buffer: []u8): []u8 {
        return encodeUrn(_.inner.asBytes(), buffer, true);
    }

    /// Formats the [`Uuid`] into a 45-byte lowercase ASCII array.
    pub fn toLowerArray(): [45]u8 {
        return formatUrn(_.inner.asBytes(), false);
    }

    /// Formats the [`Uuid`] into a 45-byte uppercase ASCII array.
    pub fn toUpperArray(): [45]u8 {
        return formatUrn(_.inner.asBytes(), true);
    }

    /// Returns a copy of the underlying [`Uuid`].
    pub fn asUuid(): Uuid {
        return _.inner;
    }

    /// Consumes the [`Urn`], returning the underlying [`Uuid`].
    pub fn intoUuid(): Uuid {
        return _.inner;
    }

    /// Returns the encoded length (`45`).
    pub fn encodedLength(): usize {
        return URN_LENGTH;
    }
}

impl UuidFormatter for Urn {
    fn encodedLength(): usize {
        return URN_LENGTH;
    }

    fn encodeLower(buffer: []u8): []u8 {
        return encodeUrn(_.inner.asBytes(), buffer, false);
    }

    fn encodeUpper(buffer: []u8): []u8 {
        return encodeUrn(_.inner.asBytes(), buffer, true);
    }

    fn intoUuid(): Uuid {
        return _.inner;
    }
}

/// Result wrapper for `Urn.fromStr`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UrnResult {
    /// True if parsing succeeded.
    pub is_ok: bool,
    /// Parsed `Urn` adapter on success.
    pub value: Urn,
    /// Detailed error on failure.
    pub err: UuidError,

    /// Constructs a successful `UrnResult`.
    pub static fn okVal(v: Urn): UrnResult {
        return UrnResult { is_ok: true, value: v, err: UuidError.nilErr() };
    }

    /// Constructs a failed `UrnResult`.
    pub static fn fail(e: UuidError): UrnResult {
        return UrnResult { is_ok: false, value: Urn.defaultValue(), err: e };
    }

    /// Returns true if `Ok`.
    pub fn isOk(): bool { return _.is_ok; }

    /// Returns true if `Err`.
    pub fn isErr(): bool { return !_.is_ok; }
}

/// Format a [`Uuid`] as a braced hyphenated string, like `{67e55044-10b1-426f-9247-bb680e5fe0c8}`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Braced {
    /// Underlying UUID value.
    pub inner: Uuid,

    /// The length of a braced [`Uuid`] string (`38`).
    pub static fn length(): usize {
        return BRACED_LENGTH;
    }

    /// Creates a [`Braced`] adapter from a [`Uuid`].
    pub static fn fromUuid(uuid: Uuid): Braced {
        return Braced { inner: uuid };
    }

    /// Parses a strictly braced UUID string (`{8-4-4-4-12}`).
    pub static fn fromStr(s: string): BracedResult {
        const res = parseBraced(s);
        if (res.isOk()) {
            return BracedResult.okVal(Braced { inner: Uuid.fromBytes(res.bytes) });
        }
        return BracedResult.fail(res.invalid.intoErr());
    }

    /// Returns the default `Braced` value wrapping [`Uuid.nil()`].
    pub static fn defaultValue(): Braced {
        return Braced { inner: Uuid.nil() };
    }

    /// Writes the [`Uuid`] as a lower-case braced string to `buffer`.
    pub fn encodeLower(buffer: []u8): []u8 {
        return encodeBraced(_.inner.asBytes(), buffer, false);
    }

    /// Writes the [`Uuid`] as a lower-case braced string to an uninitialized `buffer`.
    pub fn encodeLowerUninit(buffer: []u8): []u8 {
        return encodeBraced(_.inner.asBytes(), buffer, false);
    }

    /// Writes the [`Uuid`] as an upper-case braced string to `buffer`.
    pub fn encodeUpper(buffer: []u8): []u8 {
        return encodeBraced(_.inner.asBytes(), buffer, true);
    }

    /// Writes the [`Uuid`] as an upper-case braced string to an uninitialized `buffer`.
    pub fn encodeUpperUninit(buffer: []u8): []u8 {
        return encodeBraced(_.inner.asBytes(), buffer, true);
    }

    /// Formats the [`Uuid`] into a 38-byte lowercase ASCII array.
    pub fn toLowerArray(): [38]u8 {
        return formatBraced(_.inner.asBytes(), false);
    }

    /// Formats the [`Uuid`] into a 38-byte uppercase ASCII array.
    pub fn toUpperArray(): [38]u8 {
        return formatBraced(_.inner.asBytes(), true);
    }

    /// Returns a copy of the underlying [`Uuid`].
    pub fn asUuid(): Uuid {
        return _.inner;
    }

    /// Consumes the [`Braced`], returning the underlying [`Uuid`].
    pub fn intoUuid(): Uuid {
        return _.inner;
    }

    /// Returns the encoded length (`38`).
    pub fn encodedLength(): usize {
        return BRACED_LENGTH;
    }
}

impl UuidFormatter for Braced {
    fn encodedLength(): usize {
        return BRACED_LENGTH;
    }

    fn encodeLower(buffer: []u8): []u8 {
        return encodeBraced(_.inner.asBytes(), buffer, false);
    }

    fn encodeUpper(buffer: []u8): []u8 {
        return encodeBraced(_.inner.asBytes(), buffer, true);
    }

    fn intoUuid(): Uuid {
        return _.inner;
    }
}

/// Result wrapper for `Braced.fromStr`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BracedResult {
    /// True if parsing succeeded.
    pub is_ok: bool,
    /// Parsed `Braced` adapter on success.
    pub value: Braced,
    /// Detailed error on failure.
    pub err: UuidError,

    /// Constructs a successful `BracedResult`.
    pub static fn okVal(v: Braced): BracedResult {
        return BracedResult { is_ok: true, value: v, err: UuidError.nilErr() };
    }

    /// Constructs a failed `BracedResult`.
    pub static fn fail(e: UuidError): BracedResult {
        return BracedResult { is_ok: false, value: Braced.defaultValue(), err: e };
    }

    /// Returns true if `Ok`.
    pub fn isOk(): bool { return _.is_ok; }

    /// Returns true if `Err`.
    pub fn isErr(): bool { return !_.is_ok; }
}

/// Convenience helper: wraps `u` in a [`Hyphenated`] formatter.
pub fn uuidHyphenated(u: Uuid): Hyphenated {
    return Hyphenated.fromUuid(u);
}

/// Convenience helper: wraps `u` in a [`Simple`] formatter.
pub fn uuidSimple(u: Uuid): Simple {
    return Simple.fromUuid(u);
}

/// Convenience helper: wraps `u` in a [`Urn`] formatter.
pub fn uuidUrn(u: Uuid): Urn {
    return Urn.fromUuid(u);
}

/// Convenience helper: wraps `u` in a [`Braced`] formatter.
pub fn uuidBraced(u: Uuid): Braced {
    return Braced.fromUuid(u);
}

/// Transparent 38-byte layout helper mirroring Rust `fmt::BracedBytes`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BracedBytes {
    /// Opening `{` byte (`0x7B`).
    pub open_curly: u8,
    /// Inner 36-byte hyphenated UUID ASCII characters.
    pub hyphenated: [36]u8,
    /// Closing `}` byte (`0x7D`).
    pub close_curly: u8,

    /// Constructs a `BracedBytes` from 16 UUID bytes and case flag.
    pub static fn fromBytes(src: Bytes, upper: bool): BracedBytes {
        return BracedBytes {
            open_curly: 123,
            hyphenated: formatHyphenated(src, upper),
            close_curly: 125,
        };
    }

    /// Flattens into a contiguous 38-byte ASCII array.
    pub fn toArray(): [38]u8 {
        let out: [38]u8 = undefined;
        out[0] = _.open_curly;
        let i: usize = 0;
        while (i < 36) {
            out[i + 1] = _.hyphenated[i];
            i += 1;
        }
        out[37] = _.close_curly;
        return out;
    }
}

/// Formats a [`Uuid`] using default `Display` / `LowerHex` (36-byte lowercase hyphenated) into `out`.
pub fn formatDisplay(u: Uuid, out: []u8): []u8 {
    return Hyphenated.fromUuid(u).encodeLower(out);
}

/// Formats a [`Uuid`] using `Debug` (36-byte lowercase hyphenated) into `out`.
pub fn formatDebug(u: Uuid, out: []u8): []u8 {
    return Hyphenated.fromUuid(u).encodeLower(out);
}

/// Formats a [`Uuid`] using `LowerHex` (36-byte lowercase hyphenated) into `out`.
pub fn formatLowerHex(u: Uuid, out: []u8): []u8 {
    return Hyphenated.fromUuid(u).encodeLower(out);
}

/// Formats a [`Uuid`] using `UpperHex` (36-byte uppercase hyphenated) into `out`.
pub fn formatUpperHex(u: Uuid, out: []u8): []u8 {
    return Hyphenated.fromUuid(u).encodeUpper(out);
}

/// Extended formatting tests covering `toLowerArray`, `toUpperArray`, `Display`, `UpperHex`,
/// `defaultValue`, `length`, and short-buffer clamping across all 4 formatters.
@cfg(FEATURE_TEST)
pub fn runFmtExtendedTests(): bool {
    const nil = Uuid.nil();
    const max = Uuid.max();
    let buf: [64]u8 = undefined;

    // Default adapters wrap nil UUID
    if (!Hyphenated.defaultValue().intoUuid().isNil()) { return false; }
    if (!Simple.defaultValue().intoUuid().isNil()) { return false; }
    if (!Urn.defaultValue().intoUuid().isNil()) { return false; }
    if (!Braced.defaultValue().intoUuid().isNil()) { return false; }

    // Length constants
    if (Hyphenated.length() != 36 || Simple.length() != 32) { return false; }
    if (Braced.length() != 38 || Urn.length() != 45) { return false; }

    // Fixed-size array formatters on nil and max
    const h_nil_arr = Hyphenated.fromUuid(nil).toLowerArray();
    if (!strEq(h_nil_arr[0..36], "00000000-0000-0000-0000-000000000000")) { return false; }
    const h_max_up = Hyphenated.fromUuid(max).toUpperArray();
    if (!strEq(h_max_up[0..36], "FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF")) { return false; }

    const s_max_lo = Simple.fromUuid(max).toLowerArray();
    if (!strEq(s_max_lo[0..32], "ffffffffffffffffffffffffffffffff")) { return false; }
    const s_max_up = Simple.fromUuid(max).toUpperArray();
    if (!strEq(s_max_up[0..32], "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF")) { return false; }

    const b_nil_arr = Braced.fromUuid(nil).toLowerArray();
    if (!strEq(b_nil_arr[0..38], "{00000000-0000-0000-0000-000000000000}")) { return false; }
    const b_max_up = Braced.fromUuid(max).toUpperArray();
    if (!strEq(b_max_up[0..38], "{FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF}")) { return false; }

    const u_nil_arr = Urn.fromUuid(nil).toLowerArray();
    if (!strEq(u_nil_arr[0..45], "urn:uuid:00000000-0000-0000-0000-000000000000")) { return false; }
    const u_max_up = Urn.fromUuid(max).toUpperArray();
    if (!strEq(u_max_up[0..45], "urn:uuid:FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF")) { return false; }

    // Display / Debug / LowerHex / UpperHex helpers
    if (!strEq(formatDisplay(nil, buf[0..64]), "00000000-0000-0000-0000-000000000000")) { return false; }
    if (!strEq(formatDebug(max, buf[0..64]), "ffffffff-ffff-ffff-ffff-ffffffffffff")) { return false; }
    if (!strEq(formatLowerHex(max, buf[0..64]), "ffffffff-ffff-ffff-ffff-ffffffffffff")) { return false; }
    if (!strEq(formatUpperHex(max, buf[0..64]), "FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF")) { return false; }

    // Short buffer clamping does not panic or overflow
    let tiny: [8]u8 = undefined;
    const clipped_h = Hyphenated.fromUuid(max).encodeLower(tiny[0..8]);
    if (clipped_h.len != 8 || !strEq(clipped_h, "ffffffff")) { return false; }

    return true;
}

/// Self-test suite mirroring Rust `uuid/src/fmt.rs` `mod tests`.
@cfg(FEATURE_TEST)
pub fn runFmtSelfTests(): bool {
    if (!runFmtExtendedTests()) { return false; }
    const parsed = parseStr("936DA01f9abd4d9d80c702af85c822a8");
    if (!parsed.isOk()) { return false; }
    const u = parsed.value;

    let buf: [64]u8 = undefined;
    let k: usize = 0;
    while (k < 64) {
        buf[k] = 120; // 'x'
        k += 1;
    }

    // Hyphenated lower & upper + trailing bytes untouched
    const h_lo = Hyphenated.fromUuid(u).encodeLower(buf[0..64]);
    if (!strEq(h_lo, "936da01f-9abd-4d9d-80c7-02af85c822a8")) { return false; }
    if (buf[36] != 120 || buf[63] != 120) { return false; }

    const h_up = Hyphenated.fromUuid(u).encodeUpper(buf[0..64]);
    if (!strEq(h_up, "936DA01F-9ABD-4D9D-80C7-02AF85C822A8")) { return false; }

    // Uninit variants preserve tail bytes
    let ubuf: [64]u8 = undefined;
    let uk: usize = 0;
    while (uk < 64) {
        ubuf[uk] = 120;
        uk += 1;
    }
    const hu_lo = Hyphenated.fromUuid(u).encodeLowerUninit(ubuf[0..64]);
    if (hu_lo.len != HYPHENATED_LENGTH || ubuf[36] != 120) { return false; }
    const su_lo = Simple.fromUuid(u).encodeLowerUninit(ubuf[0..64]);
    if (su_lo.len != SIMPLE_LENGTH || ubuf[32] != 45) { return false; }
    const uu_lo = Urn.fromUuid(u).encodeLowerUninit(ubuf[0..64]);
    if (uu_lo.len != URN_LENGTH || ubuf[45] != 120) { return false; }
    const bu_lo = Braced.fromUuid(u).encodeLowerUninit(ubuf[0..64]);
    if (bu_lo.len != BRACED_LENGTH) { return false; }

    // BracedBytes layout check
    const bb = BracedBytes.fromBytes(u.asBytes(), false).toArray();
    if (!strEq(bb[0..38], "{936da01f-9abd-4d9d-80c7-02af85c822a8}")) { return false; }

    // Simple lower & upper
    const s_lo = Simple.fromUuid(u).encodeLower(buf[0..64]);
    if (!strEq(s_lo, "936da01f9abd4d9d80c702af85c822a8")) { return false; }
    const s_up = Simple.fromUuid(u).encodeUpper(buf[0..64]);
    if (!strEq(s_up, "936DA01F9ABD4D9D80C702AF85C822A8")) { return false; }

    // Urn lower & upper
    const u_lo = Urn.fromUuid(u).encodeLower(buf[0..64]);
    if (!strEq(u_lo, "urn:uuid:936da01f-9abd-4d9d-80c7-02af85c822a8")) { return false; }
    const u_up = Urn.fromUuid(u).encodeUpper(buf[0..64]);
    if (!strEq(u_up, "urn:uuid:936DA01F-9ABD-4D9D-80C7-02AF85C822A8")) { return false; }

    // Braced lower & upper
    const b_lo = Braced.fromUuid(u).encodeLower(buf[0..64]);
    if (!strEq(b_lo, "{936da01f-9abd-4d9d-80c7-02af85c822a8}")) { return false; }
    const b_up = Braced.fromUuid(u).encodeUpper(buf[0..64]);
    if (!strEq(b_up, "{936DA01F-9ABD-4D9D-80C7-02AF85C822A8}")) { return false; }

    // asUuid / intoUuid roundtrip for all 4 adapters
    if (!uuidHyphenated(u).intoUuid().equals(u)) { return false; }
    if (!uuidSimple(u).intoUuid().equals(u)) { return false; }
    if (!uuidUrn(u).intoUuid().equals(u)) { return false; }
    if (!uuidBraced(u).intoUuid().equals(u)) { return false; }

    // Format-specific fromStr error checks
    if (!Hyphenated.fromStr("").isErr()) { return false; }
    if (!Hyphenated.fromStr("550e8400e29b41d4a716446655440000").isErr()) { return false; }
    if (!Simple.fromStr("550e8400-e29b-41d4-a716-446655440000").isErr()) { return false; }
    if (!Urn.fromStr("550e8400-e29b-41d4-a716-446655440000").isErr()) { return false; }
    if (!Braced.fromStr("550e8400-e29b-41d4-a716-446655440000").isErr()) { return false; }
    if (!Braced.fromStr("{{550e8400-e29b-41d4-a716-446655440000}}").isErr()) { return false; }

    // Roundtrip all fixture UUIDs across all 4 formats
    const fixtures: [9]Uuid = [
        someUuidNil(), someUuidV1(), someUuidV3(), someUuidV4(),
        someUuidV5(), someUuidV6(), someUuidV7(), someUuidV8(), someUuidMax(),
    ];
    let idx: usize = 0;
    while (idx < 9) {
        const cur = fixtures[idx];
        const eh = Hyphenated.fromUuid(cur).encodeLower(buf[0..64]);
        const ph = parseStr(eh);
        if (!ph.isOk() || !ph.value.equals(cur)) { return false; }

        const es = Simple.fromUuid(cur).encodeLower(buf[0..64]);
        const ps = parseStr(es);
        if (!ps.isOk() || !ps.value.equals(cur)) { return false; }

        const eu = Urn.fromUuid(cur).encodeLower(buf[0..64]);
        const pu = parseStr(eu);
        if (!pu.isOk() || !pu.value.equals(cur)) { return false; }

        const eb = Braced.fromUuid(cur).encodeLower(buf[0..64]);
        const pb = parseStr(eb);
        if (!pb.isOk() || !pb.value.equals(cur)) { return false; }

        idx += 1;
    }

    return true;
}
