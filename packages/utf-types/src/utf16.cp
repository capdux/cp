// Types for UTF-16 code units and code unit sequences (crates.io/utf_types@1.0.0)
// Copyright Mozilla Foundation — Apache-2.0 OR MIT
const std = @import("std");

/// Error returned when a UTF-16 code unit does not fit the requested type.
pub const Utf16CodeUnitError = error{
    InvalidCodeUnit,
};

/// Human-readable description matching `Display for Utf16CodeUnitError`.
pub fn utf16ErrorMessage(): []const u8 {
    return "code unit does not fit the requested position in UTF-16";
}

/// Typed pair of `(HighSurrogate, LowSurrogate)` returned by `SurrogatePair.toTypedCodeUnits`.
pub struct TypedSurrogatePair {
    pub high: HighSurrogate,
    pub low: LowSurrogate,
}

/// A single-code-unit UTF-16 sequence representing a (non-surrogate)
/// character in the Basic Multilingual Plane (`0x0000..=0xD7FF` or `0xE000..=0xFFFF`).
pub struct Bmp {
    /// Safety invariant: not in surrogate range `0xD800..=0xDFFF`.
    code_unit: u16,

    /// Whether `code_unit` is in range for `Bmp` (not a surrogate).
    pub static fn is(code_unit: u16): bool {
        return !Surrogate.is(code_unit);
    }

    /// Unchecked constructor. Caller must ensure `code_unit` is not in `0xD800..=0xDFFF`.
    pub static fn newUnchecked(code_unit: u16): Bmp {
        std.debug.assert(Bmp.is(code_unit));
        return Bmp { code_unit: code_unit };
    }

    /// Fallible constructor: returns `Bmp` if not a surrogate, otherwise `Utf16CodeUnitError`.
    pub static fn tryNew(code_unit: u16) -> Utf16CodeUnitError!Bmp {
        if (Bmp.is(code_unit)) {
            return Bmp.newUnchecked(code_unit);
        }
        return Utf16CodeUnitError.InvalidCodeUnit;
    }

    /// Convert to plain `u16` code unit.
    pub fn toU16(): u16 {
        return _.code_unit;
    }

    /// Convert to Unicode scalar value (`u21`).
    pub fn toChar(): u21 {
        return @intCast(_.code_unit);
    }

    /// Convert to `u32` scalar value.
    pub fn toU32(): u32 {
        return @as(u32, _.code_unit);
    }

    /// View as a 1-element `[1]u16` array.
    pub fn toArray(): [1]u16 {
        return [_.code_unit];
    }

    /// View as `&[1]u16` slice pointing to `_.code_unit`.
    pub fn asSlice(): []const u16 {
        return @as(*const [1]u16, &_.code_unit);
    }

    /// Structural equality comparison.
    pub fn eql(other: Bmp): bool {
        return _.code_unit == other.code_unit;
    }

    /// Ordering comparison.
    pub fn order(other: Bmp): std.math.Order {
        return std.math.order(_.code_unit, other.code_unit);
    }
}

/// A single surrogate code unit (`0xD800..=0xDFFF`), which can be either
/// a high surrogate or a low surrogate.
pub struct Surrogate {
    /// Safety invariant: in range `0xD800..=0xDFFF`.
    code_unit: u16,

    /// Minimum possible surrogate value (`0xD800`).
    pub const MIN_U16: u16 = 0xD800;
    /// Maximum possible surrogate value (`0xDFFF`).
    pub const MAX_U16: u16 = 0xDFFF;

    /// Minimum `Surrogate` constant.
    pub static fn min(): Surrogate {
        return Surrogate { code_unit: Surrogate.MIN_U16 };
    }

    /// Maximum `Surrogate` constant.
    pub static fn max(): Surrogate {
        return Surrogate { code_unit: Surrogate.MAX_U16 };
    }

    /// Whether `code_unit` is a surrogate (`0xD800..=0xDFFF`).
    pub static fn is(code_unit: u16): bool {
        return code_unit >= Surrogate.MIN_U16 and code_unit <= Surrogate.MAX_U16;
    }

    /// Unchecked constructor. Caller must ensure `code_unit` is in `0xD800..=0xDFFF`.
    pub static fn newUnchecked(code_unit: u16): Surrogate {
        std.debug.assert(Surrogate.is(code_unit));
        return Surrogate { code_unit: code_unit };
    }

    /// Fallible constructor: returns `Surrogate` if in `0xD800..=0xDFFF`, else error.
    pub static fn tryNew(code_unit: u16) -> Utf16CodeUnitError!Surrogate {
        if (Surrogate.is(code_unit)) {
            return Surrogate.newUnchecked(code_unit);
        }
        return Utf16CodeUnitError.InvalidCodeUnit;
    }

    /// Convert to plain `u16` code unit.
    pub fn toU16(): u16 {
        return _.code_unit;
    }

    /// Structural equality comparison.
    pub fn eql(other: Surrogate): bool {
        return _.code_unit == other.code_unit;
    }

    /// Ordering comparison.
    pub fn order(other: Surrogate): std.math.Order {
        return std.math.order(_.code_unit, other.code_unit);
    }
}

/// A high (leading) surrogate code unit (`0xD800..=0xDBFF`).
pub struct HighSurrogate {
    /// Safety invariant: in range `0xD800..=0xDBFF`.
    code_unit: u16,

    /// Minimum possible high surrogate value (`0xD800`).
    pub const MIN_U16: u16 = 0xD800;
    /// Maximum possible high surrogate value (`0xDBFF`).
    pub const MAX_U16: u16 = 0xDBFF;

    /// Minimum `HighSurrogate` constant.
    pub static fn min(): HighSurrogate {
        return HighSurrogate { code_unit: HighSurrogate.MIN_U16 };
    }

    /// Maximum `HighSurrogate` constant.
    pub static fn max(): HighSurrogate {
        return HighSurrogate { code_unit: HighSurrogate.MAX_U16 };
    }

    /// Whether `code_unit` is a high surrogate (`0xD800..=0xDBFF`).
    pub static fn is(code_unit: u16): bool {
        return code_unit >= HighSurrogate.MIN_U16 and code_unit <= HighSurrogate.MAX_U16;
    }

    /// Unchecked constructor. Caller must ensure `code_unit` is in `0xD800..=0xDBFF`.
    pub static fn newUnchecked(code_unit: u16): HighSurrogate {
        std.debug.assert(HighSurrogate.is(code_unit));
        return HighSurrogate { code_unit: code_unit };
    }

    /// Fallible constructor: returns `HighSurrogate` if in `0xD800..=0xDBFF`, else error.
    pub static fn tryNew(code_unit: u16) -> Utf16CodeUnitError!HighSurrogate {
        if (HighSurrogate.is(code_unit)) {
            return HighSurrogate.newUnchecked(code_unit);
        }
        return Utf16CodeUnitError.InvalidCodeUnit;
    }

    /// Fallible constructor given an existing `Surrogate`.
    pub static fn tryNewWithSurrogate(surrogate: Surrogate) -> Utf16CodeUnitError!HighSurrogate {
        const cu = surrogate.toU16();
        if (cu <= HighSurrogate.MAX_U16) {
            return HighSurrogate.newUnchecked(cu);
        }
        return Utf16CodeUnitError.InvalidCodeUnit;
    }

    /// Widen to `Surrogate`.
    pub fn toSurrogate(): Surrogate {
        return Surrogate.newUnchecked(_.code_unit);
    }

    /// Convert to plain `u16` code unit.
    pub fn toU16(): u16 {
        return _.code_unit;
    }

    /// Structural equality comparison.
    pub fn eql(other: HighSurrogate): bool {
        return _.code_unit == other.code_unit;
    }

    /// Ordering comparison.
    pub fn order(other: HighSurrogate): std.math.Order {
        return std.math.order(_.code_unit, other.code_unit);
    }
}

/// A low (trailing) surrogate code unit (`0xDC00..=0xDFFF`).
pub struct LowSurrogate {
    /// Safety invariant: in range `0xDC00..=0xDFFF`.
    code_unit: u16,

    /// Minimum possible low surrogate value (`0xDC00`).
    pub const MIN_U16: u16 = 0xDC00;
    /// Maximum possible low surrogate value (`0xDFFF`).
    pub const MAX_U16: u16 = 0xDFFF;

    /// Minimum `LowSurrogate` constant.
    pub static fn min(): LowSurrogate {
        return LowSurrogate { code_unit: LowSurrogate.MIN_U16 };
    }

    /// Maximum `LowSurrogate` constant.
    pub static fn max(): LowSurrogate {
        return LowSurrogate { code_unit: LowSurrogate.MAX_U16 };
    }

    /// Whether `code_unit` is a low surrogate (`0xDC00..=0xDFFF`).
    pub static fn is(code_unit: u16): bool {
        return code_unit >= LowSurrogate.MIN_U16 and code_unit <= LowSurrogate.MAX_U16;
    }

    /// Unchecked constructor. Caller must ensure `code_unit` is in `0xDC00..=0xDFFF`.
    pub static fn newUnchecked(code_unit: u16): LowSurrogate {
        std.debug.assert(LowSurrogate.is(code_unit));
        return LowSurrogate { code_unit: code_unit };
    }

    /// Fallible constructor: returns `LowSurrogate` if in `0xDC00..=0xDFFF`, else error.
    pub static fn tryNew(code_unit: u16) -> Utf16CodeUnitError!LowSurrogate {
        if (LowSurrogate.is(code_unit)) {
            return LowSurrogate.newUnchecked(code_unit);
        }
        return Utf16CodeUnitError.InvalidCodeUnit;
    }

    /// Fallible constructor given an existing `Surrogate`.
    pub static fn tryNewWithSurrogate(surrogate: Surrogate) -> Utf16CodeUnitError!LowSurrogate {
        const cu = surrogate.toU16();
        if (cu >= LowSurrogate.MIN_U16) {
            return LowSurrogate.newUnchecked(cu);
        }
        return Utf16CodeUnitError.InvalidCodeUnit;
    }

    /// Widen to `Surrogate`.
    pub fn toSurrogate(): Surrogate {
        return Surrogate.newUnchecked(_.code_unit);
    }

    /// Convert to plain `u16` code unit.
    pub fn toU16(): u16 {
        return _.code_unit;
    }

    /// Structural equality comparison.
    pub fn eql(other: LowSurrogate): bool {
        return _.code_unit == other.code_unit;
    }

    /// Ordering comparison.
    pub fn order(other: LowSurrogate): std.math.Order {
        return std.math.order(_.code_unit, other.code_unit);
    }
}

/// A two-code-unit UTF-16 sequence: a high surrogate followed by a low surrogate,
/// representing a Unicode scalar value outside the Basic Multilingual Plane (`U+10000..=U+10FFFF`).
pub struct SurrogatePair {
    high: HighSurrogate,
    low: LowSurrogate,

    /// Constructor from a `HighSurrogate` and a `LowSurrogate`.
    pub static fn new(high: HighSurrogate, low: LowSurrogate): SurrogatePair {
        return SurrogatePair { high: high, low: low };
    }

    /// Fallible constructor from two raw `u16` code units.
    pub static fn tryNew(high_cu: u16, low_cu: u16) -> Utf16CodeUnitError!SurrogatePair {
        const h = try HighSurrogate.tryNew(high_cu);
        const l = try LowSurrogate.tryNew(low_cu);
        return SurrogatePair.new(h, l);
    }

    /// Return the typed `(HighSurrogate, LowSurrogate)` pair.
    pub fn toTypedCodeUnits(): TypedSurrogatePair {
        return TypedSurrogatePair { high: _.high, low: _.low };
    }

    /// Convert to Unicode scalar value (`u21`).
    pub fn toChar(): u21 {
        const scalar = (@as(u32, _.high.toU16()) << 10) + @as(u32, _.low.toU16()) -
            (((@as(u32, 0xD800) << 10) - @as(u32, 0x10000)) + @as(u32, 0xDC00));
        return @intCast(scalar);
    }

    /// Convert to `u32` scalar value.
    pub fn toU32(): u32 {
        return @as(u32, _.toChar());
    }

    /// Return the well-formed 2-element `[2]u16` surrogate pair array.
    pub fn toCodeUnits(): [2]u16 {
        return [_.high.toU16(), _.low.toU16()];
    }

    /// Structural equality comparison.
    pub fn eql(other: SurrogatePair): bool {
        return _.high.eql(other.high) and _.low.eql(other.low);
    }

    /// Lexicographic ordering comparison.
    pub fn order(other: SurrogatePair): std.math.Order {
        const ho = _.high.order(other.high);
        if (ho != .eq) return ho;
        return _.low.order(other.low);
    }
}

/// Categorizes any `u16` code unit as either a non-surrogate `Bmp` or a `Surrogate`.
pub enum BmpOrSurrogate {
    /// Non-surrogate code unit on the Basic Multilingual Plane.
    Bmp: Bmp,
    /// Surrogate code unit (`0xD800..=0xDFFF`).
    Surrogate: Surrogate,

    /// Classify `code_unit` into `BmpOrSurrogate`.
    pub static fn new(code_unit: u16): BmpOrSurrogate {
        if (Bmp.is(code_unit)) {
            return BmpOrSurrogate { Bmp: Bmp.newUnchecked(code_unit) };
        }
        return BmpOrSurrogate { Surrogate: Surrogate.newUnchecked(code_unit) };
    }

    /// Return `true` if this is a `Bmp` code unit.
    pub fn isBmp(): bool {
        return match (_.*) {
            BmpOrSurrogate.Bmp(_) => true,
            BmpOrSurrogate.Surrogate(_) => false,
        };
    }

    /// Return `true` if this is a `Surrogate` code unit.
    pub fn isSurrogate(): bool {
        return !_.isBmp();
    }
}

/// Unified sum type over both well-formed UTF-16 code unit sequences (`Bmp` or `SurrogatePair`).
pub enum Utf16CodeUnitSequence {
    Bmp: Bmp,
    SurrogatePair: SurrogatePair,

    /// Number of UTF-16 code units (`1` or `2`).
    pub fn codeUnitLen(): usize {
        return match (_.*) {
            Utf16CodeUnitSequence.Bmp(_) => 1,
            Utf16CodeUnitSequence.SurrogatePair(_) => 2,
        };
    }

    /// Decode to Unicode scalar value (`u21`).
    pub fn toChar(): u21 {
        return match (_.*) {
            Utf16CodeUnitSequence.Bmp(b) => b.toChar(),
            Utf16CodeUnitSequence.SurrogatePair(p) => p.toChar(),
        };
    }

    /// Write code units into `out` (length >= 2) and return the written slice.
    pub fn writeUnits(out: *[2]u16): []const u16 {
        return match (_.*) {
            Utf16CodeUnitSequence.Bmp(b) => {
                out[0] = b.toU16();
                return out[0..1];
            },
            Utf16CodeUnitSequence.SurrogatePair(p) => {
                const u = p.toCodeUnits();
                out[0] = u[0];
                out[1] = u[1];
                return out[0..2];
            },
        };
    }

    /// Decode the leading UTF-16 code unit sequence from `units`.
    pub static fn decodePrefix(units: []const u16) -> Utf16CodeUnitError!Utf16CodeUnitSequence {
        if (units.len == 0) return Utf16CodeUnitError.InvalidCodeUnit;
        const first = units[0];
        if (Bmp.is(first)) {
            return Utf16CodeUnitSequence { Bmp: Bmp.newUnchecked(first) };
        }
        if (units.len < 2) return Utf16CodeUnitError.InvalidCodeUnit;
        const pair = try SurrogatePair.tryNew(first, units[1]);
        return Utf16CodeUnitSequence { SurrogatePair: pair };
    }

    /// Encode a Unicode scalar value (`u21`) into a typed `Utf16CodeUnitSequence`.
    pub static fn fromScalar(scalar: u21) -> Utf16CodeUnitError!Utf16CodeUnitSequence {
        const cp: u32 = @as(u32, scalar);
        if (cp <= 0xFFFF) {
            const cu: u16 = @intCast(cp);
            if (!Bmp.is(cu)) return Utf16CodeUnitError.InvalidCodeUnit;
            return Utf16CodeUnitSequence { Bmp: Bmp.newUnchecked(cu) };
        }
        if (cp <= 0x10FFFF) {
            const adj = cp - 0x10000;
            const high_cu: u16 = @intCast(0xD800 + (adj >> 10));
            const low_cu: u16 = @intCast(0xDC00 + (adj & 0x3FF));
            return Utf16CodeUnitSequence {
                SurrogatePair: SurrogatePair.new(
                    HighSurrogate.newUnchecked(high_cu),
                    LowSurrogate.newUnchecked(low_cu),
                ),
            };
        }
        return Utf16CodeUnitError.InvalidCodeUnit;
    }
}

/// Zero-allocation streaming decoder over a `&[u16]` slice yielding `Utf16CodeUnitSequence`.
pub struct Utf16Decoder {
    units: []const u16,
    pos: usize,

    pub static fn init(units: []const u16): Utf16Decoder {
        return Utf16Decoder { units: units, pos: 0 };
    }

    pub fn remaining(): []const u16 {
        return _.units[_.pos.._.units.len];
    }

    pub fn next(*_) -> Utf16CodeUnitError!(Utf16CodeUnitSequence?) {
        if (_.pos >= _.units.len) return null;
        const seq = try Utf16CodeUnitSequence.decodePrefix(_.units[_.pos.._.units.len]);
        _.pos += seq.codeUnitLen();
        return seq;
    }
}
