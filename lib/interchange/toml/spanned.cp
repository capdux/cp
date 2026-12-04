// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `serde_spanned` (`TomlSpan`, `Spanned`, `SpannedString`, `SpannedI64`, `SpannedF64`, `SpannedBool`).

const std = @import("std");

/// Compile-time feature gate for `serde_spanned` byte-range tracking.
const FEATURE_SERDE_SPANNED: bool = true;

/// Internal serde sentinel struct name used by `serde_spanned`.
@cfg(FEATURE_SERDE_SPANNED)
pub const SPANNED_SERDE_NAME: []const u8 = "$__serde_spanned_private_Spanned";

/// Internal serde sentinel start field name.
@cfg(FEATURE_SERDE_SPANNED)
pub const SPANNED_START_FIELD: []const u8 = "$__serde_spanned_private_start";

/// Internal serde sentinel end field name.
@cfg(FEATURE_SERDE_SPANNED)
pub const SPANNED_END_FIELD: []const u8 = "$__serde_spanned_private_end";

/// Internal serde sentinel value field name.
@cfg(FEATURE_SERDE_SPANNED)
pub const SPANNED_VALUE_FIELD: []const u8 = "$__serde_spanned_private_value";

/// Returns `true` if `name` matches the internal `serde_spanned` sentinel struct name.
@cfg(FEATURE_SERDE_SPANNED)
pub fn isSpannedSerdeName(name: []const u8): bool {
    return std.mem.eql(u8, name, SPANNED_SERDE_NAME);
}

/// Trait for any value that carries a half-open byte span `[start, end)` in a TOML source document.
pub trait SpannedLike {
    /// Returns the byte span of this value in the original source.
    fn span(): TomlSpan;

    /// Returns `true` if the span is empty (`start == end`).
    fn isEmptySpan(): bool;
}

/// Half-open byte range `[start, end)` locating a token, key, value, or error in a TOML source buffer.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TomlSpan {
    /// Inclusive start byte offset.
    pub start: usize = 0,
    /// Exclusive end byte offset.
    pub end: usize = 0,

    /// Constructs a `TomlSpan` from `start` and `end`.
    pub static fn new(start: usize, end: usize): TomlSpan {
        return TomlSpan{ start: start, end: end };
    }

    /// Constructs an empty span at byte offset `pos`.
    pub static fn empty(pos: usize): TomlSpan {
        return TomlSpan{ start: pos, end: pos };
    }

    /// Constructs a single-byte span at `pos`.
    pub static fn at(pos: usize): TomlSpan {
        return TomlSpan{ start: pos, end: pos + 1 };
    }

    /// Returns the byte length of this span (`0` if `end <= start`).
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    /// Returns `true` if this span has zero length.
    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    /// Returns `true` if `offset` lies within `[start, end)`.
    pub fn contains(offset: usize): bool {
        return offset >= _.start and offset < _.end;
    }

    /// Returns `true` if `self` completely encloses `other`.
    pub fn encloses(other: TomlSpan): bool {
        return _.start <= other.start and other.end <= _.end;
    }

    /// Returns `true` if `self` and `other` share at least one byte.
    pub fn overlaps(other: TomlSpan): bool {
        return _.start < other.end and other.start < _.end;
    }

    /// Returns the smallest span covering both `self` and `other`.
    pub fn merge(other: TomlSpan): TomlSpan {
        let s = if (_.start < other.start) { _.start } else { other.start };
        let e = if (_.end > other.end) { _.end } else { other.end };
        return TomlSpan{ start: s, end: e };
    }

    /// Returns the intersection of `self` and `other`, or `null` if disjoint.
    pub fn intersect(other: TomlSpan): TomlSpan? {
        let s = if (_.start > other.start) { _.start } else { other.start };
        let e = if (_.end < other.end) { _.end } else { other.end };
        if (s > e) {
            return null;
        }
        return TomlSpan{ start: s, end: e };
    }

    /// Returns a new span shifted forward by `delta` bytes.
    pub fn shiftForward(delta: usize): TomlSpan {
        return TomlSpan{
            start: _.start + delta,
            end: _.end + delta,
        };
    }

    /// Returns a new span shifted backward by `delta` bytes (saturating at 0).
    pub fn shiftBackward(delta: usize): TomlSpan {
        let s = if (_.start > delta) { _.start - delta } else { 0 };
        let e = if (_.end > delta) { _.end - delta } else { 0 };
        return TomlSpan{ start: s, end: e };
    }

    /// Extracts the slice covered by this span from `input`, clamping to `input.len`.
    pub fn slice(input: []const u8): []const u8 {
        let s = if (_.start > input.len) { input.len } else { _.start };
        let e = if (_.end > input.len) { input.len } else { _.end };
        if (e < s) {
            return input[s..s];
        }
        return input[s..e];
    }

    /// Returns `true` if `self` and `other` have identical `start` and `end`.
    pub fn eql(other: TomlSpan): bool {
        return _.start == other.start and _.end == other.end;
    }
}

impl SpannedLike for TomlSpan {
    pub fn span(): TomlSpan {
        return _;
    }

    pub fn isEmptySpan(): bool {
        return _.isEmpty();
    }
}

/// 1-based line and column coordinates computed from a byte offset in a TOML source file.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SpanLineCol {
    /// 1-based line number.
    pub line: usize = 1,
    /// 1-based column number (in UTF-8 scalar values / bytes).
    pub column: usize = 1,
    /// 0-based byte offset of the start of this line.
    pub line_start: usize = 0,
    /// 0-based byte offset of the end of this line (before `\r` or `\n`).
    pub line_end: usize = 0,

    /// Computes line and column information for `byte_offset` in `input`.
    pub static fn fromOffset(input: []const u8, byte_offset: usize): SpanLineCol {
        let clamped = if (byte_offset > input.len) { input.len } else { byte_offset };
        let line: usize = 1;
        let line_start: usize = 0;
        let i: usize = 0;
        while (i < clamped) {
            if (input[i] == '\n') {
                line += 1;
                line_start = i + 1;
            }
            i += 1;
        }
        let line_end = line_start;
        while (line_end < input.len and input[line_end] != '\n' and input[line_end] != '\r') {
            line_end += 1;
        }
        let col = (clamped - line_start) + 1;
        return SpanLineCol{
            line: line,
            column: col,
            line_start: line_start,
            line_end: line_end,
        };
    }
}

/// A spanned UTF-8 string slice (`Spanned<String>` / `Spanned<&str>`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SpannedStr {
    /// Byte span in the original TOML source.
    pub range: TomlSpan = TomlSpan{},
    /// Borrowed or owned string payload.
    pub value: []const u8 = "",

    /// Creates a new `SpannedStr`.
    pub static fn new(range: TomlSpan, value: []const u8): SpannedStr {
        return SpannedStr{ range: range, value: value };
    }

    /// Returns the byte span.
    pub fn getSpan(): TomlSpan {
        return _.range;
    }

    /// Returns the inner string value.
    pub fn intoInner(): []const u8 {
        return _.value;
    }

    /// Returns `true` if the inner strings are equal (ignoring spans, matching `serde_spanned` semantics).
    pub fn valueEql(other: SpannedStr): bool {
        return std.mem.eql(u8, _.value, other.value);
    }

    /// Returns `true` if both spans and values are equal.
    pub fn exactEql(other: SpannedStr): bool {
        return _.range.eql(other.range) and std.mem.eql(u8, _.value, other.value);
    }
}

impl SpannedLike for SpannedStr {
    pub fn span(): TomlSpan {
        return _.range;
    }

    pub fn isEmptySpan(): bool {
        return _.range.isEmpty();
    }
}

/// A spanned 64-bit signed integer (`Spanned<i64>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SpannedInt {
    /// Byte span in the original TOML source.
    pub range: TomlSpan = TomlSpan{},
    /// Integer payload.
    pub value: i64 = 0,

    /// Creates a new `SpannedInt`.
    pub static fn new(range: TomlSpan, value: i64): SpannedInt {
        return SpannedInt{ range: range, value: value };
    }

    /// Returns the inner integer value.
    pub fn intoInner(): i64 {
        return _.value;
    }
}

impl SpannedLike for SpannedInt {
    pub fn span(): TomlSpan {
        return _.range;
    }

    pub fn isEmptySpan(): bool {
        return _.range.isEmpty();
    }
}

/// A spanned 64-bit floating-point value (`Spanned<f64>`).
@[Copy, Clone, Debug]
pub struct SpannedFloat {
    /// Byte span in the original TOML source.
    pub range: TomlSpan = TomlSpan{},
    /// Floating-point payload.
    pub value: f64 = 0.0,

    /// Creates a new `SpannedFloat`.
    pub static fn new(range: TomlSpan, value: f64): SpannedFloat {
        return SpannedFloat{ range: range, value: value };
    }

    /// Returns the inner floating-point value.
    pub fn intoInner(): f64 {
        return _.value;
    }
}

impl SpannedLike for SpannedFloat {
    pub fn span(): TomlSpan {
        return _.range;
    }

    pub fn isEmptySpan(): bool {
        return _.range.isEmpty();
    }
}

/// A spanned boolean value (`Spanned<bool>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SpannedBool {
    /// Byte span in the original TOML source.
    pub range: TomlSpan = TomlSpan{},
    /// Boolean payload.
    pub value: bool = false,

    /// Creates a new `SpannedBool`.
    pub static fn new(range: TomlSpan, value: bool): SpannedBool {
        return SpannedBool{ range: range, value: value };
    }

    /// Returns the inner boolean value.
    pub fn intoInner(): bool {
        return _.value;
    }
}

impl SpannedLike for SpannedBool {
    pub fn span(): TomlSpan {
        return _.range;
    }

    pub fn isEmptySpan(): bool {
        return _.range.isEmpty();
    }
}

/// Deserializer state machine for `serde_spanned` sentinel fields (`start`, `end`, `value`).
@cfg(FEATURE_SERDE_SPANNED)
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum SpannedFieldKind: u8 {
    Start = 0,
    End = 1,
    Value = 2,
    Unknown = 3,
}

/// Classifies a serde map key into a `SpannedFieldKind`.
@cfg(FEATURE_SERDE_SPANNED)
pub fn classifySpannedField(field_name: []const u8): SpannedFieldKind {
    if (std.mem.eql(u8, field_name, SPANNED_START_FIELD)) {
        return SpannedFieldKind.Start;
    }
    if (std.mem.eql(u8, field_name, SPANNED_END_FIELD)) {
        return SpannedFieldKind.End;
    }
    if (std.mem.eql(u8, field_name, SPANNED_VALUE_FIELD)) {
        return SpannedFieldKind.Value;
    }
    return SpannedFieldKind.Unknown;
}

/// Builder that assembles a `TomlSpan` from serde sentinel fields (`start` and `end`).
@cfg(FEATURE_SERDE_SPANNED)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SpannedBuilder {
    pub start: usize? = null,
    pub end: usize? = null,

    /// Creates an empty `SpannedBuilder`.
    pub static fn new(): SpannedBuilder {
        return SpannedBuilder{ start: null, end: null };
    }

    /// Records the `start` offset.
    pub fn setStart(*_, pos: usize) {
        _.start = pos;
    }

    /// Records the `end` offset.
    pub fn setEnd(*_, pos: usize) {
        _.end = pos;
    }

    /// Finalizes the `TomlSpan`, returning `null` if either `start` or `end` was not provided.
    pub fn finish(): TomlSpan? {
        if (s := _.start) {
            if (e := _.end) {
                return TomlSpan.new(s, e);
            }
        }
        return null;
    }
}
