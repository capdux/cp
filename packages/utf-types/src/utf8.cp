// UTF-8 multi-byte sequence types and prepared prefix validators (crates.io/utf_types@1.0.0)
// Copyright Mozilla Foundation — Apache-2.0 OR MIT
const std = @import("std");
import {
    Utf8ByteError,
    utf8DataLookup,
    Ascii,
    NonAscii,
    UnconstrainedContinuation,
    LeadForMultiByte,
    LeadForTwoByte,
    LeadForThreeByte,
    LeadForFourByte,
} from "./utf8_bytes";

/// Typed byte tuple returned by `TwoByteSequence.toTypedBytes`.
pub struct TypedTwoBytes {
    pub first: LeadForTwoByte,
    pub second: UnconstrainedContinuation,
}

/// Typed byte tuple returned by `ThreeByteSequence.toTypedBytes`.
pub struct TypedThreeBytes {
    pub first: LeadForThreeByte,
    pub second: UnconstrainedContinuation,
    pub third: UnconstrainedContinuation,
}

/// Typed byte tuple returned by `FourByteSequence.toTypedBytes`.
pub struct TypedFourBytes {
    pub first: LeadForFourByte,
    pub second: UnconstrainedContinuation,
    pub third: UnconstrainedContinuation,
    pub fourth: UnconstrainedContinuation,
}

/// Wrapper for the first two bytes of a potential UTF-8 sequence and a
/// precomputed Mozilla lookup check byte.
///
/// Safety invariant: `check == 0` iff `first` and `second` form a prefix
/// of a well-formed multi-byte UTF-8 sequence (including a complete two-byte
/// sequence). The lowest 2 bits of `check` are always 0.
pub struct PreparedTwoBytes {
    pub first: u8,
    pub second: u8,
    pub check: u8,

    /// Construct a `PreparedTwoBytes` from the first two bytes of a potential sequence.
    pub static fn new(first: u8, second: u8): PreparedTwoBytes {
        return PreparedTwoBytes {
            first: first,
            second: second,
            check: utf8DataLookup(first, second),
        };
    }

    /// Return `true` iff `first` and `second` form a prefix of a
    /// well-formed multi-byte UTF-8 sequence.
    pub fn sequencePrefix(): bool {
        return _.check == 0;
    }

    /// Structural equality comparison.
    pub fn eql(other: PreparedTwoBytes): bool {
        return _.first == other.first and _.second == other.second and _.check == other.check;
    }
}

/// Wrapper for the first three bytes of a potential UTF-8 sequence and a
/// precomputed Mozilla lookup check byte.
///
/// Safety invariant: if `first` is not a two-byte lead, `check == 0b10` iff
/// `first`, `second`, and `third` form a well-formed three-byte UTF-8 sequence
/// or a three-byte prefix of a well-formed four-byte UTF-8 sequence.
pub struct PreparedThreeBytes {
    pub first: u8,
    pub second: u8,
    pub third: u8,
    pub check: u8,

    /// Construct from three raw bytes.
    pub static fn new(first: u8, second: u8, third: u8): PreparedThreeBytes {
        return PreparedThreeBytes.newWithPrepared(PreparedTwoBytes.new(first, second), third);
    }

    /// Construct from an already-prepared `PreparedTwoBytes` and `third`.
    pub static fn newWithPrepared(prepared: PreparedTwoBytes, third: u8): PreparedThreeBytes {
        return PreparedThreeBytes {
            first: prepared.first,
            second: prepared.second,
            third: third,
            check: prepared.check | (third >> 6),
        };
    }

    /// Return `true` iff these three bytes represent a three-byte prefix
    /// of a well-formed four-byte UTF-8 sequence.
    pub fn prefixOfFourByte(): bool {
        const combined: u16 = (@as(u16, _.check) << 8) | @as(u16, _.first & 0b1111_1000);
        return combined == 0b10_1111_0000;
    }

    /// Structural equality comparison.
    pub fn eql(other: PreparedThreeBytes): bool {
        return _.first == other.first and
            _.second == other.second and
            _.third == other.third and
            _.check == other.check;
    }
}

/// A well-formed two-byte UTF-8 sequence (`U+0080..=U+07FF`).
pub struct TwoByteSequence {
    first: LeadForTwoByte,
    second: UnconstrainedContinuation,

    /// The number of bytes in this UTF-8 sequence.
    pub const LEN: usize = 2;

    /// Whether `prepared` forms a well-formed two-byte UTF-8 sequence.
    pub static fn isWithPrepared(prepared: PreparedTwoBytes): bool {
        return ((prepared.first & 0b1110_0000) | (prepared.check >> 2)) == 0b1100_0000;
    }

    /// Whether `first` and `second` form a well-formed two-byte UTF-8 sequence.
    pub static fn is(first: u8, second: u8): bool {
        return LeadForTwoByte.is(first) and UnconstrainedContinuation.is(second);
    }

    /// Typed constructor from already-validated byte types.
    pub static fn new(first: LeadForTwoByte, second: UnconstrainedContinuation): TwoByteSequence {
        return TwoByteSequence { first: first, second: second };
    }

    /// Unchecked constructor. Caller must ensure `TwoByteSequence.is(first, second)`.
    pub static fn newUnchecked(first: u8, second: u8): TwoByteSequence {
        std.debug.assert(TwoByteSequence.is(first, second));
        return TwoByteSequence {
            first: LeadForTwoByte.newUnchecked(first),
            second: UnconstrainedContinuation.newUnchecked(second),
        };
    }

    /// Fallible constructor from raw bytes.
    pub static fn tryNew(first: u8, second: u8) -> Utf8ByteError!TwoByteSequence {
        if (TwoByteSequence.is(first, second)) {
            return TwoByteSequence.newUnchecked(first, second);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Fallible constructor from `PreparedTwoBytes`.
    pub static fn tryNewWithPrepared(prepared: PreparedTwoBytes) -> Utf8ByteError!TwoByteSequence {
        if (TwoByteSequence.isWithPrepared(prepared)) {
            return TwoByteSequence.newUnchecked(prepared.first, prepared.second);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Return the typed byte components.
    pub fn toTypedBytes(): TypedTwoBytes {
        return TypedTwoBytes { first: _.first, second: _.second };
    }

    /// Decode to Unicode scalar value (`u21`).
    pub fn toChar(): u21 {
        const scalar = (_.first.lowFiveU32() << 6) | _.second.lowSixU32();
        return @intCast(scalar);
    }

    /// Decode to `u32` scalar value.
    pub fn toU32(): u32 {
        return @as(u32, _.toChar());
    }

    /// Return the 2-byte UTF-8 representation as `[2]u8`.
    pub fn toBytes(): [2]u8 {
        return [_.first.toU8(), _.second.toU8()];
    }

    /// Structural equality comparison.
    pub fn eql(other: TwoByteSequence): bool {
        return _.first == other.first and _.second == other.second;
    }

    /// Lexicographic ordering comparison.
    pub fn order(other: TwoByteSequence): std.math.Order {
        const o1 = std.math.order(_.first.toU8(), other.first.toU8());
        if (o1 != .eq) return o1;
        return std.math.order(_.second.toU8(), other.second.toU8());
    }
}

/// A well-formed three-byte UTF-8 sequence (`U+0800..=U+D7FF`, `U+E000..=U+FFFF`).
pub struct ThreeByteSequence {
    first: LeadForThreeByte,
    /// Safety invariant: `second` is contextually valid for `first` (rejects overlong and surrogates).
    second: UnconstrainedContinuation,
    third: UnconstrainedContinuation,

    /// The number of bytes in this UTF-8 sequence.
    pub const LEN: usize = 3;

    /// Whether `prepared` forms a well-formed three-byte UTF-8 sequence.
    pub static fn isWithPrepared(prepared: PreparedThreeBytes): bool {
        const combined: u16 = (@as(u16, prepared.first & 0b1111_0000) << 4) | @as(u16, prepared.check);
        return combined == 0b1110_0000_0010;
    }

    /// Whether `first`, `second`, and `third` form a well-formed three-byte UTF-8 sequence.
    pub static fn is(first: u8, second: u8, third: u8): bool {
        return ThreeByteSequence.isWithPrepared(PreparedThreeBytes.new(first, second, third));
    }

    /// Unchecked constructor. Caller must ensure `ThreeByteSequence.is(first, second, third)`.
    pub static fn newUnchecked(first: u8, second: u8, third: u8): ThreeByteSequence {
        std.debug.assert(ThreeByteSequence.is(first, second, third));
        return ThreeByteSequence {
            first: LeadForThreeByte.newUnchecked(first),
            second: UnconstrainedContinuation.newUnchecked(second),
            third: UnconstrainedContinuation.newUnchecked(third),
        };
    }

    /// Fallible constructor from raw bytes.
    pub static fn tryNew(first: u8, second: u8, third: u8) -> Utf8ByteError!ThreeByteSequence {
        if (ThreeByteSequence.is(first, second, third)) {
            return ThreeByteSequence.newUnchecked(first, second, third);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Fallible constructor from `PreparedThreeBytes`.
    pub static fn tryNewWithPrepared(prepared: PreparedThreeBytes) -> Utf8ByteError!ThreeByteSequence {
        if (ThreeByteSequence.isWithPrepared(prepared)) {
            return ThreeByteSequence.newUnchecked(prepared.first, prepared.second, prepared.third);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Return the typed byte components.
    pub fn toTypedBytes(): TypedThreeBytes {
        return TypedThreeBytes {
            first: _.first,
            second: _.second,
            third: _.third,
        };
    }

    /// Decode to Unicode scalar value (`u21`).
    pub fn toChar(): u21 {
        const scalar = (_.first.lowFourU32() << 12) |
            (_.second.lowSixU32() << 6) |
            _.third.lowSixU32();
        return @intCast(scalar);
    }

    /// Decode to `u32` scalar value.
    pub fn toU32(): u32 {
        return @as(u32, _.toChar());
    }

    /// Return the 3-byte UTF-8 representation as `[3]u8`.
    pub fn toBytes(): [3]u8 {
        return [_.first.toU8(), _.second.toU8(), _.third.toU8()];
    }

    /// Structural equality comparison.
    pub fn eql(other: ThreeByteSequence): bool {
        return _.first == other.first and _.second == other.second and _.third == other.third;
    }

    /// Lexicographic ordering comparison.
    pub fn order(other: ThreeByteSequence): std.math.Order {
        const o1 = std.math.order(_.first.toU8(), other.first.toU8());
        if (o1 != .eq) return o1;
        const o2 = std.math.order(_.second.toU8(), other.second.toU8());
        if (o2 != .eq) return o2;
        return std.math.order(_.third.toU8(), other.third.toU8());
    }
}

/// A well-formed four-byte UTF-8 sequence (`U+10000..=U+10FFFF`).
pub struct FourByteSequence {
    first: LeadForFourByte,
    /// Safety invariant: `second` is contextually valid for `first` (rejects overlong and > U+10FFFF).
    second: UnconstrainedContinuation,
    third: UnconstrainedContinuation,
    fourth: UnconstrainedContinuation,

    /// The number of bytes in this UTF-8 sequence.
    pub const LEN: usize = 4;

    /// Whether `prepared` and `fourth` form a well-formed four-byte UTF-8 sequence.
    pub static fn isWithPrepared(prepared: PreparedThreeBytes, fourth: u8): bool {
        const combined: u16 = (@as(u16, prepared.check) << 8) |
            @as(u16, (prepared.first & 0b1111_1000) | (fourth >> 6));
        return combined == 0b10_1111_0010;
    }

    /// Whether `first..fourth` form a well-formed four-byte UTF-8 sequence.
    pub static fn is(first: u8, second: u8, third: u8, fourth: u8): bool {
        return FourByteSequence.isWithPrepared(PreparedThreeBytes.new(first, second, third), fourth);
    }

    /// Unchecked constructor. Caller must ensure `FourByteSequence.is(first, second, third, fourth)`.
    pub static fn newUnchecked(first: u8, second: u8, third: u8, fourth: u8): FourByteSequence {
        std.debug.assert(FourByteSequence.is(first, second, third, fourth));
        return FourByteSequence {
            first: LeadForFourByte.newUnchecked(first),
            second: UnconstrainedContinuation.newUnchecked(second),
            third: UnconstrainedContinuation.newUnchecked(third),
            fourth: UnconstrainedContinuation.newUnchecked(fourth),
        };
    }

    /// Fallible constructor from raw bytes.
    pub static fn tryNew(first: u8, second: u8, third: u8, fourth: u8) -> Utf8ByteError!FourByteSequence {
        if (FourByteSequence.is(first, second, third, fourth)) {
            return FourByteSequence.newUnchecked(first, second, third, fourth);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Fallible constructor from `PreparedThreeBytes` and `fourth`.
    pub static fn tryNewWithPrepared(prepared: PreparedThreeBytes, fourth: u8) -> Utf8ByteError!FourByteSequence {
        if (FourByteSequence.isWithPrepared(prepared, fourth)) {
            return FourByteSequence.newUnchecked(prepared.first, prepared.second, prepared.third, fourth);
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Return the typed byte components.
    pub fn toTypedBytes(): TypedFourBytes {
        return TypedFourBytes {
            first: _.first,
            second: _.second,
            third: _.third,
            fourth: _.fourth,
        };
    }

    /// Decode to Unicode scalar value (`u21`).
    pub fn toChar(): u21 {
        const scalar = (_.first.lowThreeU32() << 18) |
            (_.second.lowSixU32() << 12) |
            (_.third.lowSixU32() << 6) |
            _.fourth.lowSixU32();
        return @intCast(scalar);
    }

    /// Decode to `u32` scalar value.
    pub fn toU32(): u32 {
        return @as(u32, _.toChar());
    }

    /// Return the 4-byte UTF-8 representation as `[4]u8`.
    pub fn toBytes(): [4]u8 {
        return [_.first.toU8(), _.second.toU8(), _.third.toU8(), _.fourth.toU8()];
    }

    /// Structural equality comparison.
    pub fn eql(other: FourByteSequence): bool {
        return _.first == other.first and
            _.second == other.second and
            _.third == other.third and
            _.fourth == other.fourth;
    }

    /// Lexicographic ordering comparison.
    pub fn order(other: FourByteSequence): std.math.Order {
        const o1 = std.math.order(_.first.toU8(), other.first.toU8());
        if (o1 != .eq) return o1;
        const o2 = std.math.order(_.second.toU8(), other.second.toU8());
        if (o2 != .eq) return o2;
        const o3 = std.math.order(_.third.toU8(), other.third.toU8());
        if (o3 != .eq) return o3;
        return std.math.order(_.fourth.toU8(), other.fourth.toU8());
    }
}

/// Unified sum type over all four well-formed UTF-8 byte sequence lengths (1..=4).
pub enum Utf8ByteSequence {
    One: Ascii,
    Two: TwoByteSequence,
    Three: ThreeByteSequence,
    Four: FourByteSequence,

    /// Return the encoded byte length (`1..=4`).
    pub fn byteLen(): usize {
        return match (_.*) {
            Utf8ByteSequence.One(_) => 1,
            Utf8ByteSequence.Two(_) => 2,
            Utf8ByteSequence.Three(_) => 3,
            Utf8ByteSequence.Four(_) => 4,
        };
    }

    /// Decode the sequence to its Unicode scalar value (`u21`).
    pub fn toChar(): u21 {
        return match (_.*) {
            Utf8ByteSequence.One(s) => s.toChar(),
            Utf8ByteSequence.Two(s) => s.toChar(),
            Utf8ByteSequence.Three(s) => s.toChar(),
            Utf8ByteSequence.Four(s) => s.toChar(),
        };
    }

    /// Write the encoded bytes into `out` (must have length >= 4) and return the written slice.
    pub fn writeBytes(out: *[4]u8): []const u8 {
        return match (_.*) {
            Utf8ByteSequence.One(s) => {
                out[0] = s.toU8();
                return out[0..1];
            },
            Utf8ByteSequence.Two(s) => {
                const b = s.toBytes();
                out[0] = b[0];
                out[1] = b[1];
                return out[0..2];
            },
            Utf8ByteSequence.Three(s) => {
                const b = s.toBytes();
                out[0] = b[0];
                out[1] = b[1];
                out[2] = b[2];
                return out[0..3];
            },
            Utf8ByteSequence.Four(s) => {
                const b = s.toBytes();
                out[0] = b[0];
                out[1] = b[1];
                out[2] = b[2];
                out[3] = b[3];
                return out[0..4];
            },
        };
    }

    /// Decode the leading UTF-8 sequence from `bytes`.
    pub static fn decodePrefix(bytes: []const u8) -> Utf8ByteError!Utf8ByteSequence {
        if (bytes.len == 0) return Utf8ByteError.InvalidByte;
        const b0 = bytes[0];
        if (Ascii.is(b0)) {
            return Utf8ByteSequence { One: Ascii.newUnchecked(b0) };
        }
        if (bytes.len < 2) return Utf8ByteError.InvalidByte;
        const p2 = PreparedTwoBytes.new(b0, bytes[1]);
        if (!p2.sequencePrefix()) return Utf8ByteError.InvalidByte;
        if (TwoByteSequence.isWithPrepared(p2)) {
            return Utf8ByteSequence { Two: TwoByteSequence.newUnchecked(b0, bytes[1]) };
        }
        if (bytes.len < 3) return Utf8ByteError.InvalidByte;
        const p3 = PreparedThreeBytes.newWithPrepared(p2, bytes[2]);
        if (ThreeByteSequence.isWithPrepared(p3)) {
            return Utf8ByteSequence { Three: ThreeByteSequence.newUnchecked(b0, bytes[1], bytes[2]) };
        }
        if (bytes.len < 4) return Utf8ByteError.InvalidByte;
        if (FourByteSequence.isWithPrepared(p3, bytes[3])) {
            return Utf8ByteSequence { Four: FourByteSequence.newUnchecked(b0, bytes[1], bytes[2], bytes[3]) };
        }
        return Utf8ByteError.InvalidByte;
    }

    /// Encode a Unicode scalar value (`u21`) into a typed `Utf8ByteSequence`.
    pub static fn fromScalar(scalar: u21) -> Utf8ByteError!Utf8ByteSequence {
        const cp: u32 = @as(u32, scalar);
        if (cp <= 0x7F) {
            return Utf8ByteSequence { One: Ascii.newUnchecked(@intCast(cp)) };
        }
        if (cp <= 0x7FF) {
            const b0: u8 = @intCast(0xC0 | (cp >> 6));
            const b1: u8 = @intCast(0x80 | (cp & 0x3F));
            return Utf8ByteSequence { Two: TwoByteSequence.newUnchecked(b0, b1) };
        }
        if (cp >= 0xD800 and cp <= 0xDFFF) {
            return Utf8ByteError.InvalidByte;
        }
        if (cp <= 0xFFFF) {
            const b0: u8 = @intCast(0xE0 | (cp >> 12));
            const b1: u8 = @intCast(0x80 | ((cp >> 6) & 0x3F));
            const b2: u8 = @intCast(0x80 | (cp & 0x3F));
            return Utf8ByteSequence { Three: ThreeByteSequence.newUnchecked(b0, b1, b2) };
        }
        if (cp <= 0x10FFFF) {
            const b0: u8 = @intCast(0xF0 | (cp >> 18));
            const b1: u8 = @intCast(0x80 | ((cp >> 12) & 0x3F));
            const b2: u8 = @intCast(0x80 | ((cp >> 6) & 0x3F));
            const b3: u8 = @intCast(0x80 | (cp & 0x3F));
            return Utf8ByteSequence { Four: FourByteSequence.newUnchecked(b0, b1, b2, b3) };
        }
        return Utf8ByteError.InvalidByte;
    }
}

/// Zero-allocation streaming decoder over a `&[u8]` slice yielding `Utf8ByteSequence`.
pub struct Utf8Decoder {
    bytes: []const u8,
    pos: usize,

    pub static fn init(bytes: []const u8): Utf8Decoder {
        return Utf8Decoder { bytes: bytes, pos: 0 };
    }

    pub fn remaining(): []const u8 {
        return _.bytes[_.pos.._.bytes.len];
    }

    pub fn next(*_) -> Utf8ByteError!(Utf8ByteSequence?) {
        if (_.pos >= _.bytes.len) return null;
        const seq = try Utf8ByteSequence.decodePrefix(_.bytes[_.pos.._.bytes.len]);
        _.pos += seq.byteLen();
        return seq;
    }
}

/// Validate an entire UTF-8 byte slice using the Mozilla `PreparedTwoBytes` /
/// `PreparedThreeBytes` fast-path state machine.
pub fn validateUtf8(bytes: []const u8): bool {
    let decoder = Utf8Decoder.init(bytes);
    while (true) {
        const seq = decoder.next() catch return false;
        if (seq == null) return true;
    }
}
