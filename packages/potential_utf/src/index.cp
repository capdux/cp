// Source: crates.io/potential_utf (https://github.com/unicode-org/icu4x/tree/main/utils/potential_utf)
// @cap/potential-utf — Zero-allocation potentially-ill-formed UTF-8/UTF-16/CodePoint wrappers
// 1:1 parity with ICU4X crates.io:potential_utf 0.1.5 (`lib.rs`, `ustr.rs`, `uchar.rs`, `writeable.rs`).
// Accelerated with 16-lane @Vector(16, u8) SIMD ASCII fast-path, comptime 256-entry lead-byte LUT, and @memcpy.

/// A library providing unvalidated string and character types: `PotentialUtf8`, `PotentialUtf16`,
/// and `PotentialCodePoint`.
///
/// Use these types instead of validated strings/scalars when you want to deal with data that is
/// expected to be valid UTF-8, UTF-16, or Unicode scalar values, while retaining full control over
/// when or if you validate that assumption (for example, during zero-copy deserialization or
/// zero-allocation map lookups).
///
/// # Features
///
/// - `alloc`: Mirrors upstream `alloc` boxed conversion helpers.
/// - `writeable`: Enables `Writeable` (`TryWriteable`) part-annotated lossy formatting with
///   `LengthHint` and `PART_ERROR`.
/// - `zerovec`: Enables `AsULE3` / `RawBytesULE3` 24-bit little-endian unaligned conversions.
/// - `serde`: Mirrors upstream `serde` validation & serialization feature gate.

/// Feature gate mirroring upstream `alloc` Cargo feature.
@cfg(feature = "alloc")
pub const PUTF_ALLOC_ENABLED: bool = true;

/// Feature gate mirroring upstream `writeable` Cargo feature.
@cfg(feature = "writeable")
pub const PUTF_WRITEABLE_ENABLED: bool = true;

/// Feature gate mirroring upstream `zerovec` Cargo feature.
@cfg(feature = "zerovec")
pub const PUTF_ZEROVEC_ENABLED: bool = true;

/// Feature gate mirroring upstream `serde` Cargo feature.
@cfg(feature = "serde")
pub const PUTF_SERDE_ENABLED: bool = true;

/// Unicode Replacement Character (U+FFFD), emitted in place of ill-formed UTF-8/UTF-16 sequences
/// or invalid Unicode scalar values during lossy decoding.
pub const REPLACEMENT_CHARACTER: u32 = 0xFFFD;

/// 16-byte SIMD vector type used for ASCII fast-path scanning.
type PutfVec16 = @Vector(16, u8);

/// Builds the comptime 256-entry UTF-8 lead-byte classification table.
///
/// Class encoding:
/// - `0`: invalid lead byte (`0x80..=0xC1`, `0xF5..=0xFF`)
/// - `1`: 1-byte ASCII (`0x00..=0x7F`)
/// - `2`: 2-byte sequence (`0xC2..=0xDF`)
/// - `3`: 3-byte overlong-guarded (`0xE0`, requires `b1 in 0xA0..=0xBF`)
/// - `4`: 3-byte standard (`0xE1..=0xEC`, `0xEE..=0xEF`)
/// - `5`: 3-byte surrogate-guarded (`0xED`, requires `b1 in 0x80..=0x9F`)
/// - `6`: 4-byte overlong-guarded (`0xF0`, requires `b1 in 0x90..=0xBF`)
/// - `7`: 4-byte standard (`0xF1..=0xF3`)
/// - `8`: 4-byte upper-bound-guarded (`0xF4`, requires `b1 in 0x80..=0x8F`)
fn putfBuildLeadLut(): [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [0; 256];
    let c: usize = 0;
    while (c < 0x80) {
        lut[c] = 1;
        c += 1;
    }
    c = 0xC2;
    while (c <= 0xDF) {
        lut[c] = 2;
        c += 1;
    }
    lut[0xE0] = 3;
    c = 0xE1;
    while (c <= 0xEC) {
        lut[c] = 4;
        c += 1;
    }
    lut[0xED] = 5;
    lut[0xEE] = 4;
    lut[0xEF] = 4;
    lut[0xF0] = 6;
    lut[0xF1] = 7;
    lut[0xF2] = 7;
    lut[0xF3] = 7;
    lut[0xF4] = 8;
    return lut;
}

/// Comptime-evaluated 256-entry UTF-8 lead-byte classification table.
const PUTF_LEAD_LUT: [256]u8 = putfBuildLeadLut();

/// Advances `start` past 16-byte aligned runs of pure ASCII bytes (`< 0x80`) using SIMD.
fn putfSkipAscii(bytes: []const u8, start: usize): usize {
    let i: usize = start;
    const v_80: PutfVec16 = @splat(0x80 as u8);
    while (i + 16 <= bytes.len) {
        const v: PutfVec16 = bytes[i .. i + 16][0..16].*;
        if (@reduce(.Or, v >= v_80)) {
            break;
        }
        i += 16;
    }
    return i;
}

/// Returns true iff `b` is a UTF-8 continuation byte (`10xxxxxx`, i.e., `0x80..=0xBF`).
fn putfIsCont(b: u8): bool {
    return (b & (0xC0 as u8)) == (0x80 as u8);
}

/// Validates a single UTF-8 sequence starting at `bytes[pos]`.
/// Returns the sequence length (`1..=4`) if well-formed, or `0` if ill-formed.
fn putfValidSeqLen(bytes: []const u8, pos: usize): usize {
    if (pos >= bytes.len) {
        return 0;
    }
    const cls = PUTF_LEAD_LUT[bytes[pos] as usize];
    if (cls == 1) {
        return 1;
    }
    if (cls == 2) {
        if (pos + 1 < bytes.len && putfIsCont(bytes[pos + 1])) {
            return 2;
        }
        return 0;
    }
    if (cls == 3) {
        if (pos + 2 < bytes.len) {
            const b1 = bytes[pos + 1];
            const b2 = bytes[pos + 2];
            if (b1 >= (0xA0 as u8) && b1 <= (0xBF as u8) && putfIsCont(b2)) {
                return 3;
            }
        }
        return 0;
    }
    if (cls == 4) {
        if (pos + 2 < bytes.len && putfIsCont(bytes[pos + 1]) && putfIsCont(bytes[pos + 2])) {
            return 3;
        }
        return 0;
    }
    if (cls == 5) {
        if (pos + 2 < bytes.len) {
            const b1 = bytes[pos + 1];
            const b2 = bytes[pos + 2];
            if (b1 >= (0x80 as u8) && b1 <= (0x9F as u8) && putfIsCont(b2)) {
                return 3;
            }
        }
        return 0;
    }
    if (cls == 6) {
        if (pos + 3 < bytes.len) {
            const b1 = bytes[pos + 1];
            const b2 = bytes[pos + 2];
            const b3 = bytes[pos + 3];
            if (b1 >= (0x90 as u8) && b1 <= (0xBF as u8) && putfIsCont(b2) && putfIsCont(b3)) {
                return 4;
            }
        }
        return 0;
    }
    if (cls == 7) {
        if (pos + 3 < bytes.len && putfIsCont(bytes[pos + 1]) && putfIsCont(bytes[pos + 2]) && putfIsCont(bytes[pos + 3])) {
            return 4;
        }
        return 0;
    }
    if (cls == 8) {
        if (pos + 3 < bytes.len) {
            const b1 = bytes[pos + 1];
            const b2 = bytes[pos + 2];
            const b3 = bytes[pos + 3];
            if (b1 >= (0x80 as u8) && b1 <= (0x8F as u8) && putfIsCont(b2) && putfIsCont(b3)) {
                return 4;
            }
        }
        return 0;
    }
    return 0;
}

/// Computes the maximal subpart length (`1..=3`) of an ill-formed UTF-8 subsequence per
/// Unicode Standard Chapter 3 ("Constraints on Conversion Processes").
fn putfMaximalSubpart(bytes: []const u8, pos: usize): usize {
    const b0 = bytes[pos];
    if (b0 >= (0xC2 as u8) && b0 <= (0xDF as u8)) {
        return 1;
    }
    if (b0 == (0xE0 as u8)) {
        if (pos + 1 < bytes.len) {
            const b1 = bytes[pos + 1];
            if (b1 >= (0xA0 as u8) && b1 <= (0xBF as u8)) {
                return 2;
            }
        }
        return 1;
    }
    if ((b0 >= (0xE1 as u8) && b0 <= (0xEC as u8)) || (b0 >= (0xEE as u8) && b0 <= (0xEF as u8))) {
        if (pos + 1 < bytes.len && putfIsCont(bytes[pos + 1])) {
            return 2;
        }
        return 1;
    }
    if (b0 == (0xED as u8)) {
        if (pos + 1 < bytes.len) {
            const b1 = bytes[pos + 1];
            if (b1 >= (0x80 as u8) && b1 <= (0x9F as u8)) {
                return 2;
            }
        }
        return 1;
    }
    if (b0 == (0xF0 as u8)) {
        if (pos + 1 < bytes.len) {
            const b1 = bytes[pos + 1];
            if (b1 >= (0x90 as u8) && b1 <= (0xBF as u8)) {
                if (pos + 2 < bytes.len && putfIsCont(bytes[pos + 2])) {
                    return 3;
                }
                return 2;
            }
        }
        return 1;
    }
    if (b0 >= (0xF1 as u8) && b0 <= (0xF3 as u8)) {
        if (pos + 1 < bytes.len && putfIsCont(bytes[pos + 1])) {
            if (pos + 2 < bytes.len && putfIsCont(bytes[pos + 2])) {
                return 3;
            }
            return 2;
        }
        return 1;
    }
    if (b0 == (0xF4 as u8)) {
        if (pos + 1 < bytes.len) {
            const b1 = bytes[pos + 1];
            if (b1 >= (0x80 as u8) && b1 <= (0x8F as u8)) {
                if (pos + 2 < bytes.len && putfIsCont(bytes[pos + 2])) {
                    return 3;
                }
                return 2;
            }
        }
        return 1;
    }
    return 1;
}

/// Encodes a valid Unicode scalar value into `out[w..]`.
/// Returns the number of UTF-8 bytes written (`1..=4`), or `0` if `out` has insufficient space.
fn putfEncodeScalar(scalar: u32, out: []u8, w: usize): usize {
    if (scalar <= (0x7F as u32)) {
        if (w + 1 > out.len) {
            return 0;
        }
        out[w] = u8(scalar);
        return 1;
    }
    if (scalar <= (0x7FF as u32)) {
        if (w + 2 > out.len) {
            return 0;
        }
        out[w] = u8((0xC0 as u32) | (scalar >> 6));
        out[w + 1] = u8((0x80 as u32) | (scalar & (0x3F as u32)));
        return 2;
    }
    if (scalar <= (0xFFFF as u32)) {
        if (w + 3 > out.len) {
            return 0;
        }
        out[w] = u8((0xE0 as u32) | (scalar >> 12));
        out[w + 1] = u8((0x80 as u32) | ((scalar >> 6) & (0x3F as u32)));
        out[w + 2] = u8((0x80 as u32) | (scalar & (0x3F as u32)));
        return 3;
    }
    if (w + 4 > out.len) {
        return 0;
    }
    out[w] = u8((0xF0 as u32) | (scalar >> 18));
    out[w + 1] = u8((0x80 as u32) | ((scalar >> 12) & (0x3F as u32)));
    out[w + 2] = u8((0x80 as u32) | ((scalar >> 6) & (0x3F as u32)));
    out[w + 3] = u8((0x80 as u32) | (scalar & (0x3F as u32)));
    return 4;
}

/// Writes the 3-byte UTF-8 encoding of U+FFFD (`EF BF BD`) into `out[w..]`.
fn putfWriteReplacement(out: []u8, w: usize): usize {
    if (w + 3 > out.len) {
        return 0;
    }
    out[w] = 0xEF as u8;
    out[w + 1] = 0xBF as u8;
    out[w + 2] = 0xBD as u8;
    return 3;
}

/// Writes a lowercase hexadecimal representation of a `u16` into `out[w..]`.
fn putfWriteHexU16(val: u16, out: []u8, w: usize): usize {
    const HEX: string = "0123456789abcdef";
    let digits: [4]u8 = [0; 4];
    let n: usize = 0;
    let v: u16 = val;
    if (v == 0) {
        digits[0] = '0';
        n = 1;
    } else {
        while (v > 0 && n < 4) {
            digits[n] = HEX[(v & (0xF as u16)) as usize];
            v = v >> 4;
            n += 1;
        }
    }
    if (w + n > out.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < n) {
        out[w + i] = digits[n - 1 - i];
        i += 1;
    }
    return n;
}

/// Writes a decimal `u8` (0..255) into `out[w..]`.
fn putfWriteDecU8(val: u8, out: []u8, w: usize): usize {
    let digits: [3]u8 = [0; 3];
    let n: usize = 0;
    let v: u8 = val;
    if (v == 0) {
        digits[0] = '0';
        n = 1;
    } else {
        while (v > 0 && n < 3) {
            digits[n] = ('0' as u8) + (v % (10 as u8));
            v = v / (10 as u8);
            n += 1;
        }
    }
    if (w + n > out.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < n) {
        out[w + i] = digits[n - 1 - i];
        i += 1;
    }
    return n;
}

/// Total ordering result mirroring Rust `core::cmp::Ordering`.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub enum Ordering {
    /// Left operand is less than right operand.
    Less,
    /// Operands are equal.
    Equal,
    /// Left operand is greater than right operand.
    Greater,
}

/// Errors which can occur when attempting to interpret a sequence of `u8` as a UTF-8 string.
///
/// Mirrors Rust `core::str::Utf8Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Utf8Error {
    /// Index in the input slice up to which valid UTF-8 was verified.
    pub valid_up_to: usize;
    /// Length of the invalid byte sequence (1..=3) if `has_error_len` is true.
    pub error_len: usize;
    /// False if the input ended unexpectedly (truncated multi-byte sequence at EOF).
    pub has_error_len: bool;

    /// Returns the index in the given string up to which valid UTF-8 was verified.
    pub fn validUpTo(): usize {
        return _.valid_up_to;
    }

    /// Returns the length of the invalid byte sequence, or `null` if unexpected EOF occurred.
    pub fn errorLen(): usize? {
        if (!_.has_error_len) {
            return null;
        }
        return _.error_len;
    }
}

/// An error that can be returned when decoding UTF-16 code units containing an unpaired surrogate.
///
/// Mirrors Rust `core::char::DecodeUtf16Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecodeUtf16Error {
    /// The unpaired surrogate code unit (`0xD800..=0xDFFF`).
    pub code: u16;

    /// Returns the unpaired surrogate which caused this error.
    pub fn unpairedSurrogate(): u16 {
        return _.code;
    }
}

/// The error type returned when a conversion from a `u32` or `PotentialCodePoint` to a valid
/// Unicode scalar value fails.
///
/// Mirrors Rust `core::char::CharTryFromError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CharTryFromError {
    /// The invalid raw code point value.
    pub raw: u32;
}

/// Fixed 3-byte unaligned little-endian representation mirroring `zerovec::ule::RawBytesULE<3>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RawBytesULE3 {
    /// Raw little-endian bytes (`[u0, u1, u2]`).
    pub bytes: [3]u8;

    /// Constructs a `RawBytesULE3` from a 3-byte array.
    pub static fn fromBytes(b: [3]u8): RawBytesULE3 {
        return RawBytesULE3{ bytes: b };
    }
}

/// A hint for the UTF-8 byte length of a `Writeable` output, mirroring `writeable::LengthHint`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LengthHint {
    /// Guaranteed lower bound in bytes.
    pub lower: usize;
    /// Upper bound in bytes when `has_upper == true`.
    pub upper: usize;
    /// True if an upper bound is known.
    pub has_upper: bool;

    /// Constructs a `LengthHint` with both a lower and upper bound.
    pub static fn between(lower: usize, upper: usize): LengthHint {
        return LengthHint{
            lower: lower,
            upper: upper,
            has_upper: true,
        };
    }

    /// Constructs a `LengthHint` representing an exact byte length.
    pub static fn exact(n: usize): LengthHint {
        return LengthHint{
            lower: n,
            upper: n,
            has_upper: true,
        };
    }

    /// Constructs a `LengthHint` with only a lower bound.
    pub static fn atLeast(n: usize): LengthHint {
        return LengthHint{
            lower: n,
            upper: 0,
            has_upper: false,
        };
    }

    /// Returns the lower bound in bytes.
    pub fn lowerBound(): usize {
        return _.lower;
    }

    /// Returns the upper bound in bytes, or `null` if unbounded.
    pub fn upperBound(): usize? {
        if (!_.has_upper) {
            return null;
        }
        return _.upper;
    }
}

/// Semantic annotation for a formatted span, mirroring `writeable::Part`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Part {
    /// Category of the part (e.g., `"writeable"`).
    pub category: string;
    /// Value of the part (e.g., `"error"`).
    pub value: string;
}

/// Standard error part marker emitted around replacement characters during `TryWriteable`
/// formatting, mirroring `writeable::Part::ERROR`.
pub const PART_ERROR: Part = Part{
    category: "writeable",
    value: "error",
};

/// Zero-allocation slice-backed sink implementing `PartsWrite` semantics for `Writeable`.
@[Copy, Clone, Debug]
pub struct WriteableSink {
    /// Destination UTF-8 buffer.
    pub buf: []u8;
    /// Current write cursor in `buf`.
    pub pos: usize;
    /// Number of `PART_ERROR` replacement spans written.
    pub error_parts: usize;
    /// True if any write overflowed `buf`.
    pub overflow: bool;

    /// Creates a new `WriteableSink` writing into `out`.
    pub static fn init(out: []u8): WriteableSink {
        return WriteableSink{
            buf: out,
            pos: 0,
            error_parts: 0,
            overflow: false,
        };
    }

    /// Appends a valid UTF-8 slice into the sink. Returns false on buffer overflow.
    pub fn writeBytes(*_, s: []const u8): bool {
        if (_.pos + s.len > _.buf.len) {
            _.overflow = true;
            return false;
        }
        if (s.len > 0) {
            @memcpy(_.buf[_.pos .. _.pos + s.len], s[0..s.len]);
            _.pos += s.len;
        }
        return true;
    }

    /// Encodes and appends a Unicode scalar value into the sink. Returns false on overflow.
    pub fn writeChar(*_, scalar: u32): bool {
        const n = putfEncodeScalar(scalar, _.buf, _.pos);
        if (n == 0) {
            _.overflow = true;
            return false;
        }
        _.pos += n;
        return true;
    }

    /// Writes `REPLACEMENT_CHARACTER` annotated with `PART_ERROR`.
    pub fn writeErrorReplacement(*_): bool {
        const n = putfWriteReplacement(_.buf, _.pos);
        if (n == 0) {
            _.overflow = true;
            return false;
        }
        _.pos += n;
        _.error_parts += 1;
        return true;
    }

    /// Returns the written UTF-8 slice.
    pub fn written(): []const u8 {
        return _.buf[0.._.pos];
    }
}

/// Outcome of `Writeable.tryWriteToParts`, mirroring `Result<Result<(), Self::Error>, fmt::Error>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryWriteResult {
    /// False if the destination `WriteableSink` overflowed (`fmt::Error`).
    pub fmt_ok: bool;
    /// True if the input contained no ill-formed sequences (`Ok(())`).
    pub valid: bool;
    /// Total UTF-8 bytes written into the sink.
    pub bytes_written: usize;
    /// Byte/unit offset of the first ill-formed sequence when `valid == false`.
    pub first_error_offset: usize;
    /// Total number of ill-formed replacement spans emitted.
    pub error_count: usize;
}

/// Trait for types that can write potentially-ill-formed UTF data to a `WriteableSink` with
/// `PART_ERROR` annotations and a `LengthHint`.
///
/// Mirrors `writeable::TryWriteable` from `potential_utf/src/writeable.rs`.
pub trait Writeable {
    /// Writes the contents into `sink`, replacing ill-formed sequences with `U+FFFD` tagged
    /// with `PART_ERROR`.
    pub fn tryWriteToParts(sink: *WriteableSink): TryWriteResult;

    /// Returns a conservative `[lower, upper]` UTF-8 byte length hint.
    pub fn writeableLengthHint(): LengthHint;
}

/// Human-readable lossy display formatting trait mirroring `core::fmt::Display`.
pub trait Display {
    /// Formats `self` as lossy UTF-8 into `out`, returning the number of bytes written.
    pub fn fmtDisplay(out: []u8): usize;
}

/// Diagnostic debug formatting trait mirroring `core::fmt::Debug`.
pub trait DebugFmt {
    /// Formats a debug representation of `self` into `out`, returning the number of bytes written.
    pub fn fmtDebug(out: []u8): usize;
}

/// Generic infallible conversion trait mirroring `core::convert::From<T>`.
pub trait From<T> {
    /// Converts a value of type `T` into `Self`.
    pub static fn from(val: T): Self;
}

/// Unaligned 24-bit little-endian conversion trait mirroring `zerovec::ule::AsULE` for
/// `PotentialCodePoint`.
pub trait AsULE3 {
    /// Converts `self` into its 3-byte little-endian ULE representation.
    pub fn toUnaligned(): RawBytesULE3;

    /// Constructs `Self` from its 3-byte little-endian ULE representation.
    pub static fn fromUnaligned(ule: RawBytesULE3): Self;
}

/// A byte slice that is expected to be a UTF-8 string but does not enforce that invariant.
///
/// Use this type instead of `string` if you don't need to enforce UTF-8 during deserialization.
/// To obtain a validated string slice, use `tryAsStr()`.
///
/// Mirrors ICU4X `potential_utf::PotentialUtf8`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PotentialUtf8 {
    /// Underlying potentially-ill-formed UTF-8 byte slice.
    pub bytes: []const u8;

    /// Creates a `PotentialUtf8` from a byte slice.
    pub static fn fromBytes(b: []const u8): PotentialUtf8 {
        return PotentialUtf8{ bytes: b };
    }

    /// Creates a `PotentialUtf8` from a UTF-8 string slice.
    pub static fn fromStr(s: string): PotentialUtf8 {
        return PotentialUtf8{ bytes: s };
    }

    /// Gets the raw bytes from a `PotentialUtf8`.
    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    /// Returns the length in bytes.
    pub fn len(): usize {
        return _.bytes.len;
    }

    /// Returns true if the byte slice is empty.
    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    /// Validates whether the entire byte slice is well-formed UTF-8 using a 16-byte SIMD ASCII
    /// fast-path and comptime lead-byte LUT.
    pub fn isValidUtf8(): bool {
        let pos: usize = 0;
        while (pos < _.bytes.len) {
            pos = putfSkipAscii(_.bytes, pos);
            if (pos >= _.bytes.len) {
                break;
            }
            const seqLen = putfValidSeqLen(_.bytes, pos);
            if (seqLen == 0) {
                return false;
            }
            pos += seqLen;
        }
        return true;
    }

    /// Validates the byte slice and returns the first `Utf8Error` encountered, or `null` if valid.
    pub fn validateUtf8(): Utf8Error? {
        let pos: usize = 0;
        while (pos < _.bytes.len) {
            pos = putfSkipAscii(_.bytes, pos);
            if (pos >= _.bytes.len) {
                break;
            }
            const seqLen = putfValidSeqLen(_.bytes, pos);
            if (seqLen == 0) {
                const sub = putfMaximalSubpart(_.bytes, pos);
                const truncated = (pos + sub == _.bytes.len) && (PUTF_LEAD_LUT[_.bytes[pos] as usize] >= 2);
                return Utf8Error{
                    valid_up_to: pos,
                    error_len: sub,
                    has_error_len: !truncated,
                };
            }
            pos += seqLen;
        }
        return null;
    }

    /// Attempts to convert a `PotentialUtf8` to a validated `string`, returning `null` if ill-formed.
    ///
    /// Mirrors Rust `PotentialUtf8::try_as_str`.
    pub fn tryAsStr(): string? {
        if (!_.isValidUtf8()) {
            return null;
        }
        return _.bytes;
    }

    /// Returns the longest valid UTF-8 prefix slice starting at index 0.
    pub fn toValidPrefix(): []const u8 {
        let pos: usize = 0;
        while (pos < _.bytes.len) {
            pos = putfSkipAscii(_.bytes, pos);
            if (pos >= _.bytes.len) {
                break;
            }
            const seqLen = putfValidSeqLen(_.bytes, pos);
            if (seqLen == 0) {
                break;
            }
            pos += seqLen;
        }
        return _.bytes[0..pos];
    }

    /// Decodes potentially-ill-formed UTF-8 into `out`, replacing each maximal ill-formed
    /// subsequence with U+FFFD (`EF BF BD`). Returns the number of bytes written to `out`.
    pub fn decodeLossy(out: []u8): usize {
        let pos: usize = 0;
        let w: usize = 0;
        const v_80: PutfVec16 = @splat(0x80 as u8);
        while (pos < _.bytes.len) {
            while (pos + 16 <= _.bytes.len && w + 16 <= out.len) {
                const v: PutfVec16 = _.bytes[pos .. pos + 16][0..16].*;
                if (@reduce(.Or, v >= v_80)) {
                    break;
                }
                @memcpy(out[w .. w + 16], _.bytes[pos .. pos + 16]);
                pos += 16;
                w += 16;
            }
            if (pos >= _.bytes.len) {
                break;
            }
            const seqLen = putfValidSeqLen(_.bytes, pos);
            if (seqLen > 0) {
                if (w + seqLen > out.len) {
                    break;
                }
                @memcpy(out[w .. w + seqLen], _.bytes[pos .. pos + seqLen]);
                w += seqLen;
                pos += seqLen;
            } else {
                const wrote = putfWriteReplacement(out, w);
                if (wrote == 0) {
                    break;
                }
                w += wrote;
                pos += putfMaximalSubpart(_.bytes, pos);
            }
        }
        return w;
    }

    /// Compares this `PotentialUtf8` against a `string` for byte-exact equality.
    ///
    /// Mirrors Rust `PartialEq<str> for PotentialUtf8`.
    pub fn eqStr(other: string): bool {
        if (_.bytes.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.bytes.len) {
            if (_.bytes[i] != other[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Lexicographically compares two `PotentialUtf8` byte slices.
    ///
    /// Mirrors Rust `Ord for PotentialUtf8`.
    pub fn cmpBytes(other: PotentialUtf8): Ordering {
        const min_len = if (_.bytes.len < other.bytes.len) { _.bytes.len } else { other.bytes.len };
        let i: usize = 0;
        while (i < min_len) {
            if (_.bytes[i] < other.bytes[i]) {
                return Ordering.Less;
            }
            if (_.bytes[i] > other.bytes[i]) {
                return Ordering.Greater;
            }
            i += 1;
        }
        if (_.bytes.len < other.bytes.len) {
            return Ordering.Less;
        }
        if (_.bytes.len > other.bytes.len) {
            return Ordering.Greater;
        }
        return Ordering.Equal;
    }

    /// Lexicographically compares this `PotentialUtf8` against a `string`.
    ///
    /// Mirrors Rust `PartialOrd<str> for PotentialUtf8`.
    pub fn cmpStr(other: string): Ordering {
        return _.cmpBytes(PotentialUtf8.fromStr(other));
    }
}

impl From<string> for PotentialUtf8 {
    pub static fn from(other: string): PotentialUtf8 {
        return PotentialUtf8.fromStr(other);
    }
}

impl From<[]const u8> for PotentialUtf8 {
    pub static fn from(other: []const u8): PotentialUtf8 {
        return PotentialUtf8.fromBytes(other);
    }
}

impl Writeable for PotentialUtf8 {
    pub fn tryWriteToParts(sink: *WriteableSink): TryWriteResult {
        let pos: usize = 0;
        let valid: bool = true;
        let first_err: usize = 0;
        let err_count: usize = 0;
        const start_pos = sink.pos;

        while (pos < _.bytes.len) {
            const run_start = pos;
            while (pos < _.bytes.len) {
                pos = putfSkipAscii(_.bytes, pos);
                if (pos >= _.bytes.len) {
                    break;
                }
                const seqLen = putfValidSeqLen(_.bytes, pos);
                if (seqLen == 0) {
                    break;
                }
                pos += seqLen;
            }
            if (pos > run_start) {
                if (!sink.writeBytes(_.bytes[run_start..pos])) {
                    return TryWriteResult{
                        fmt_ok: false,
                        valid: valid,
                        bytes_written: sink.pos - start_pos,
                        first_error_offset: first_err,
                        error_count: err_count,
                    };
                }
            }
            if (pos < _.bytes.len) {
                if (valid) {
                    valid = false;
                    first_err = pos;
                }
                err_count += 1;
                if (!sink.writeErrorReplacement()) {
                    return TryWriteResult{
                        fmt_ok: false,
                        valid: false,
                        bytes_written: sink.pos - start_pos,
                        first_error_offset: first_err,
                        error_count: err_count,
                    };
                }
                pos += putfMaximalSubpart(_.bytes, pos);
            }
        }

        return TryWriteResult{
            fmt_ok: true,
            valid: valid,
            bytes_written: sink.pos - start_pos,
            first_error_offset: first_err,
            error_count: err_count,
        };
    }

    pub fn writeableLengthHint(): LengthHint {
        // Lower bound is all valid UTF-8, upper bound is every byte becoming a 3-byte U+FFFD.
        return LengthHint.between(_.bytes.len, _.bytes.len * 3);
    }
}

impl Display for PotentialUtf8 {
    pub fn fmtDisplay(out: []u8): usize {
        return _.decodeLossy(out);
    }
}

impl DebugFmt for PotentialUtf8 {
    pub fn fmtDebug(out: []u8): usize {
        let w: usize = 0;
        if (_.isValidUtf8()) {
            if (w + _.bytes.len + 2 > out.len) {
                return 0;
            }
            out[w] = '"';
            w += 1;
            if (_.bytes.len > 0) {
                @memcpy(out[w .. w + _.bytes.len], _.bytes[0.._.bytes.len]);
                w += _.bytes.len;
            }
            out[w] = '"';
            return w + 1;
        }
        // Invalid UTF-8: format as byte array `[b0, b1, ...]` matching Rust Debug for [u8].
        if (w >= out.len) {
            return 0;
        }
        out[w] = '[';
        w += 1;
        let i: usize = 0;
        while (i < _.bytes.len) {
            if (i > 0) {
                if (w + 2 > out.len) {
                    break;
                }
                out[w] = ',';
                out[w + 1] = ' ';
                w += 2;
            }
            const dn = putfWriteDecU8(_.bytes[i], out, w);
            if (dn == 0) {
                break;
            }
            w += dn;
            i += 1;
        }
        if (w < out.len) {
            out[w] = ']';
            w += 1;
        }
        return w;
    }
}

/// Single decoded element from `PotentialUtf16Chars.nextChecked()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecodeUtf16Item {
    /// Decoded Unicode scalar value (or `REPLACEMENT_CHARACTER` if `is_err == true`).
    pub scalar: u32;
    /// True if an unpaired surrogate was encountered.
    pub is_err: bool;
    /// The raw unpaired surrogate unit when `is_err == true`.
    pub unpaired: u16;
}

/// Iterator over Unicode scalar values decoded from a `PotentialUtf16`, replacing unpaired
/// surrogates with `REPLACEMENT_CHARACTER`.
///
/// Mirrors the iterator returned by Rust `PotentialUtf16::chars(&self)`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PotentialUtf16Chars {
    /// Underlying UTF-16 code unit slice.
    pub units: []const u16;
    /// Current code-unit index.
    pub pos: usize;

    /// Returns the next decoded `DecodeUtf16Item` (distinguishing valid scalars from unpaired
    /// surrogates), or `null` at end of slice.
    pub fn nextChecked(*_): DecodeUtf16Item? {
        if (_.pos >= _.units.len) {
            return null;
        }
        const u = _.units[_.pos];
        if (u >= (0xD800 as u16) && u <= (0xDBFF as u16)) {
            if (_.pos + 1 < _.units.len) {
                const lo = _.units[_.pos + 1];
                if (lo >= (0xDC00 as u16) && lo <= (0xDFFF as u16)) {
                    const hiPart: u32 = ((u as u32) - (0xD800 as u32)) << 10;
                    const loPart: u32 = (lo as u32) - (0xDC00 as u32);
                    const scalar: u32 = (0x10000 as u32) + hiPart + loPart;
                    _.pos += 2;
                    return DecodeUtf16Item{
                        scalar: scalar,
                        is_err: false,
                        unpaired: 0,
                    };
                }
            }
            _.pos += 1;
            return DecodeUtf16Item{
                scalar: REPLACEMENT_CHARACTER,
                is_err: true,
                unpaired: u,
            };
        }
        if (u >= (0xDC00 as u16) && u <= (0xDFFF as u16)) {
            _.pos += 1;
            return DecodeUtf16Item{
                scalar: REPLACEMENT_CHARACTER,
                is_err: true,
                unpaired: u,
            };
        }
        _.pos += 1;
        return DecodeUtf16Item{
            scalar: u as u32,
            is_err: false,
            unpaired: 0,
        };
    }

    /// Returns the next Unicode scalar value (or `REPLACEMENT_CHARACTER` on unpaired surrogate),
    /// or `null` at end of slice.
    pub fn next(*_): u32? {
        const item = _.nextChecked() orelse return null;
        return item.scalar;
    }

    /// Returns the number of unread UTF-16 code units remaining.
    pub fn remaining(): usize {
        if (_.pos >= _.units.len) {
            return 0;
        }
        return _.units.len - _.pos;
    }
}

/// A `u16` slice that is expected to be a UTF-16 string but does not enforce that invariant.
///
/// Mirrors ICU4X `potential_utf::PotentialUtf16`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PotentialUtf16 {
    /// Underlying potentially-ill-formed UTF-16 code unit slice.
    pub units: []const u16;

    /// Creates a `PotentialUtf16` from a `u16` slice.
    pub static fn fromSlice(u: []const u16): PotentialUtf16 {
        return PotentialUtf16{ units: u };
    }

    /// Returns the underlying `u16` code unit slice.
    pub fn asSlice(): []const u16 {
        return _.units;
    }

    /// Returns the number of UTF-16 code units.
    pub fn len(): usize {
        return _.units.len;
    }

    /// Returns true if the UTF-16 slice is empty.
    pub fn isEmpty(): bool {
        return _.units.len == 0;
    }

    /// Returns an iterator over the decoded Unicode scalar values of this string.
    /// Unpaired surrogates yield `REPLACEMENT_CHARACTER`.
    ///
    /// Mirrors Rust `PotentialUtf16::chars`.
    pub fn chars(): PotentialUtf16Chars {
        return PotentialUtf16Chars{
            units: _.units,
            pos: 0,
        };
    }

    /// Returns true iff every surrogate in the slice is properly paired.
    pub fn isValidUtf16(): bool {
        let i: usize = 0;
        while (i < _.units.len) {
            const u = _.units[i];
            if (u >= (0xD800 as u16) && u <= (0xDBFF as u16)) {
                if (i + 1 >= _.units.len) {
                    return false;
                }
                const lo = _.units[i + 1];
                if (lo < (0xDC00 as u16) || lo > (0xDFFF as u16)) {
                    return false;
                }
                i += 2;
            } else if (u >= (0xDC00 as u16) && u <= (0xDFFF as u16)) {
                return false;
            } else {
                i += 1;
            }
        }
        return true;
    }

    /// Converts potentially-ill-formed UTF-16 into UTF-8 in `out`, replacing unpaired
    /// surrogates with U+FFFD (`EF BF BD`). Returns the number of UTF-8 bytes written.
    pub fn toUtf8Lossy(out: []u8): usize {
        let i: usize = 0;
        let w: usize = 0;
        while (i < _.units.len) {
            const u = _.units[i];
            if (u >= (0xD800 as u16) && u <= (0xDBFF as u16)) {
                if (i + 1 < _.units.len) {
                    const lo = _.units[i + 1];
                    if (lo >= (0xDC00 as u16) && lo <= (0xDFFF as u16)) {
                        const hiPart: u32 = ((u as u32) - (0xD800 as u32)) << 10;
                        const loPart: u32 = (lo as u32) - (0xDC00 as u32);
                        const scalar: u32 = (0x10000 as u32) + hiPart + loPart;
                        const wrote = putfEncodeScalar(scalar, out, w);
                        if (wrote == 0) {
                            break;
                        }
                        w += wrote;
                        i += 2;
                        continue;
                    }
                }
                const wrote = putfWriteReplacement(out, w);
                if (wrote == 0) {
                    break;
                }
                w += wrote;
                i += 1;
            } else if (u >= (0xDC00 as u16) && u <= (0xDFFF as u16)) {
                const wrote = putfWriteReplacement(out, w);
                if (wrote == 0) {
                    break;
                }
                w += wrote;
                i += 1;
            } else {
                const wrote = putfEncodeScalar(u as u32, out, w);
                if (wrote == 0) {
                    break;
                }
                w += wrote;
                i += 1;
            }
        }
        return w;
    }

    /// Lexicographically compares two `PotentialUtf16` slices by `u16` code unit.
    ///
    /// Mirrors Rust `Ord for PotentialUtf16`.
    pub fn cmpUnits(other: PotentialUtf16): Ordering {
        const min_len = if (_.units.len < other.units.len) { _.units.len } else { other.units.len };
        let i: usize = 0;
        while (i < min_len) {
            if (_.units[i] < other.units[i]) {
                return Ordering.Less;
            }
            if (_.units[i] > other.units[i]) {
                return Ordering.Greater;
            }
            i += 1;
        }
        if (_.units.len < other.units.len) {
            return Ordering.Less;
        }
        if (_.units.len > other.units.len) {
            return Ordering.Greater;
        }
        return Ordering.Equal;
    }
}

impl From<[]const u16> for PotentialUtf16 {
    pub static fn from(other: []const u16): PotentialUtf16 {
        return PotentialUtf16.fromSlice(other);
    }
}

impl Writeable for PotentialUtf16 {
    pub fn tryWriteToParts(sink: *WriteableSink): TryWriteResult {
        let it = _.chars();
        let valid: bool = true;
        let first_err: usize = 0;
        let err_count: usize = 0;
        const start_pos = sink.pos;

        while (true) {
            const cur_offset = it.pos;
            const item = it.nextChecked() orelse break;
            if (!item.is_err) {
                if (!sink.writeChar(item.scalar)) {
                    return TryWriteResult{
                        fmt_ok: false,
                        valid: valid,
                        bytes_written: sink.pos - start_pos,
                        first_error_offset: first_err,
                        error_count: err_count,
                    };
                }
            } else {
                if (valid) {
                    valid = false;
                    first_err = cur_offset;
                }
                err_count += 1;
                if (!sink.writeErrorReplacement()) {
                    return TryWriteResult{
                        fmt_ok: false,
                        valid: false,
                        bytes_written: sink.pos - start_pos,
                        first_error_offset: first_err,
                        error_count: err_count,
                    };
                }
            }
        }

        return TryWriteResult{
            fmt_ok: true,
            valid: valid,
            bytes_written: sink.pos - start_pos,
            first_error_offset: first_err,
            error_count: err_count,
        };
    }

    pub fn writeableLengthHint(): LengthHint {
        // Lower bound is all ASCII, upper bound is all 3-byte code points (including U+FFFD).
        return LengthHint.between(_.units.len, _.units.len * 3);
    }
}

impl Display for PotentialUtf16 {
    pub fn fmtDisplay(out: []u8): usize {
        return _.toUtf8Lossy(out);
    }
}

impl DebugFmt for PotentialUtf16 {
    pub fn fmtDebug(out: []u8): usize {
        // Mirrors Rust `fmt::Debug for PotentialUtf16`: valid scalars as UTF-8,
        // unpaired surrogates as `\0x{:x}`.
        let it = _.chars();
        let w: usize = 0;
        while (true) {
            const item = it.nextChecked() orelse break;
            if (!item.is_err) {
                const n = putfEncodeScalar(item.scalar, out, w);
                if (n == 0) {
                    break;
                }
                w += n;
            } else {
                if (w + 3 > out.len) {
                    break;
                }
                out[w] = '\\';
                out[w + 1] = '0';
                out[w + 2] = 'x';
                w += 3;
                const hn = putfWriteHexU16(item.unpaired, out, w);
                if (hn == 0) {
                    break;
                }
                w += hn;
            }
        }
        return w;
    }
}

/// Wrapper around a 32-bit/24-bit integer that is expected to be a Unicode scalar value,
/// but is not validated as such.
///
/// Use this type instead of a validated scalar when you want to deal with data that is expected
/// to be valid Unicode scalar values, while retaining control over when or if you validate.
///
/// Mirrors ICU4X `potential_utf::PotentialCodePoint`.
@[Copy, Clone, PartialEq, Eq, Hash]
pub struct PotentialCodePoint {
    /// Raw code point value.
    pub raw: u32;

    /// Creates a `PotentialCodePoint` from a `u32` value.
    pub static fn fromU32(v: u32): PotentialCodePoint {
        return PotentialCodePoint{ raw: v };
    }

    /// Creates a `PotentialCodePoint` from a Unicode scalar value (`char`).
    ///
    /// Mirrors Rust `PotentialCodePoint::from_char`.
    pub static fn fromChar(c: u32): PotentialCodePoint {
        return PotentialCodePoint{ raw: c };
    }

    /// Creates a `PotentialCodePoint` from a `u32` value, ignoring the most significant 8 bits.
    ///
    /// Mirrors Rust `PotentialCodePoint::from_u24`.
    pub static fn fromU24(c: u32): PotentialCodePoint {
        return PotentialCodePoint{ raw: c & (0x00FFFFFF as u32) };
    }

    /// Creates a `PotentialCodePoint` from 3 little-endian bytes (`[u0, u1, u2]`).
    pub static fn fromLeBytes(b: [3]u8): PotentialCodePoint {
        const v: u32 = (b[0] as u32) | ((b[1] as u32) << 8) | ((b[2] as u32) << 16);
        return PotentialCodePoint{ raw: v };
    }

    /// Attempts to construct a 24-bit `PotentialCodePoint` from a `u32`, returning `null` if
    /// the top 8 bits are non-zero (`v > 0xFFFFFF`).
    ///
    /// Mirrors Rust `TryFrom<u32> for PotentialCodePoint`.
    pub static fn tryFromU32(v: u32): PotentialCodePoint? {
        if ((v >> 24) != 0) {
            return null;
        }
        return PotentialCodePoint{ raw: v };
    }

    /// Returns the raw `u32` code point value.
    pub fn toU32(): u32 {
        return _.raw;
    }

    /// Returns the 24-bit little-endian byte representation `[u0, u1, u2]`.
    pub fn toLeBytes(): [3]u8 {
        const b0 = u8(_.raw & (0xFF as u32));
        const b1 = u8((_.raw >> 8) & (0xFF as u32));
        const b2 = u8((_.raw >> 16) & (0xFF as u32));
        return @as([3]u8, [b0, b1, b2]);
    }

    /// Returns true iff `raw <= 0x10FFFF` and not in surrogate range `0xD800..=0xDFFF`.
    pub fn isValidScalar(): bool {
        if (_.raw > (0x10FFFF as u32)) {
            return false;
        }
        if (_.raw >= (0xD800 as u32) && _.raw <= (0xDFFF as u32)) {
            return false;
        }
        return true;
    }

    /// Attempts to convert this `PotentialCodePoint` into a valid Unicode scalar value,
    /// returning `null` if invalid.
    ///
    /// Mirrors Rust `PotentialCodePoint::try_to_char`.
    pub fn tryToChar(): u32? {
        if (!_.isValidScalar()) {
            return null;
        }
        return _.raw;
    }

    /// Converts this `PotentialCodePoint` to a valid Unicode scalar value, returning
    /// `REPLACEMENT_CHARACTER` (`U+FFFD`) if invalid.
    ///
    /// Mirrors Rust `PotentialCodePoint::to_char_lossy`.
    pub fn toCharLossy(): u32 {
        return _.toCharOrReplacement();
    }

    /// Converts this `PotentialCodePoint` to a Unicode scalar value without validation.
    ///
    /// Safety: caller must ensure `_.isValidScalar()` holds.
    /// Mirrors Rust `PotentialCodePoint::to_char_unchecked`.
    pub fn toCharUnchecked(): u32 {
        return _.raw;
    }

    /// Returns the scalar value if valid, otherwise U+FFFD (`0xFFFD`).
    pub fn toCharOrReplacement(): u32 {
        if (_.isValidScalar()) {
            return _.raw;
        }
        return REPLACEMENT_CHARACTER;
    }

    /// Encodes `toCharOrReplacement()` as UTF-8 into `out`. Returns bytes written.
    pub fn encodeUtf8Lossy(out: []u8): usize {
        return putfEncodeScalar(_.toCharOrReplacement(), out, 0);
    }

    /// Compares two `PotentialCodePoint` values numerically by their `u32` code point value.
    ///
    /// Mirrors Rust `Ord for PotentialCodePoint`.
    pub fn cmpCodePoint(other: PotentialCodePoint): Ordering {
        if (_.raw < other.raw) {
            return Ordering.Less;
        }
        if (_.raw > other.raw) {
            return Ordering.Greater;
        }
        return Ordering.Equal;
    }

    /// Compares this `PotentialCodePoint` against a Unicode scalar value for equality.
    ///
    /// Mirrors Rust `PartialEq<char> for PotentialCodePoint`.
    pub fn eqChar(c: u32): bool {
        return _.raw == c;
    }
}

impl From<u32> for PotentialCodePoint {
    pub static fn from(val: u32): PotentialCodePoint {
        return PotentialCodePoint.fromU32(val);
    }
}

impl AsULE3 for PotentialCodePoint {
    pub fn toUnaligned(): RawBytesULE3 {
        return RawBytesULE3{ bytes: _.toLeBytes() };
    }

    pub static fn fromUnaligned(ule: RawBytesULE3): PotentialCodePoint {
        return PotentialCodePoint.fromLeBytes(ule.bytes);
    }
}

impl Display for PotentialCodePoint {
    pub fn fmtDisplay(out: []u8): usize {
        return _.encodeUtf8Lossy(out);
    }
}

impl DebugFmt for PotentialCodePoint {
    pub fn fmtDebug(out: []u8): usize {
        // Mirrors Rust `fmt::Debug for PotentialCodePoint`: debug as `'c'` if valid scalar,
        // else as `[b0, b1, b2]`.
        if (_.isValidScalar()) {
            if (out.len < 3) {
                return 0;
            }
            out[0] = '\'';
            const n = putfEncodeScalar(_.raw, out, 1);
            if (n == 0 || 1 + n >= out.len) {
                return 0;
            }
            out[1 + n] = '\'';
            return n + 2;
        }
        const le = _.toLeBytes();
        let w: usize = 0;
        if (w >= out.len) {
            return 0;
        }
        out[w] = '[';
        w += 1;
        let i: usize = 0;
        while (i < 3) {
            if (i > 0) {
                if (w + 2 > out.len) {
                    break;
                }
                out[w] = ',';
                out[w + 1] = ' ';
                w += 2;
            }
            const dn = putfWriteDecU8(le[i], out, w);
            if (dn == 0) {
                break;
            }
            w += dn;
            i += 1;
        }
        if (w < out.len) {
            out[w] = ']';
            w += 1;
        }
        return w;
    }
}
