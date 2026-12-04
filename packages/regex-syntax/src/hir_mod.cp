// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Defines a high-level intermediate representation (HIR) for regular expressions.
///
/// The HIR simplifies concrete AST syntax (resolved flags, canonicalized
/// character classes, explicit UTF-8/byte modes, precomputed regex properties)
/// for consumption by regex engines and literal extractors.
/// 1:1 port of upstream `regex_syntax::hir`.

const FEATURE_UNICODE_CASE: bool = true;

import { Span, Position } from "./ast_mod.cp";
import { GenericInterval, IntervalSet } from "./hir_interval.cp";
import { SimpleCaseFolder } from "./unicode.cp";

/// Sentinel index for an absent HIR node.
pub const HIR_NONE: u32 = 0xFFFFFFFF;

/// An error that can occur while translating an AST to an HIR.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HirError {
    /// The kind of error.
    pub kind: HirErrorKind,
    /// The original regex pattern string.
    pub pattern: string,
    /// The span of the AST node that caused the error.
    pub span: Span,

    /// Creates a new `HirError`.
    pub static fn new(kind: HirErrorKind, pattern: string, span: Span): HirError {
        return HirError { kind: kind, pattern: pattern, span: span };
    }

    /// Returns the error kind.
    pub fn getKind(): HirErrorKind { return _.kind; }
    /// Returns the original pattern.
    pub fn getPattern(): string { return _.pattern; }
    /// Returns the error span.
    pub fn getSpan(): Span { return _.span; }

    /// Returns a human-readable diagnostic message for this error.
    pub fn message(): string {
        return hirErrorKindMessage(_.kind);
    }
}

/// The type of an error that occurred while building an HIR.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HirErrorKind {
    /// Invalid UTF-8 was requested while UTF-8 mode is enabled.
    InvalidUtf8,
    /// Line terminators must be ASCII when Unicode/UTF-8 constraints apply.
    InvalidLineTerminator,
    /// Unicode-aware case insensitivity was requested without `FEATURE_UNICODE_CASE`.
    UnicodeNotAllowed,
    /// Unicode-aware case folding is unavailable.
    UnicodeCaseUnavailable,
    /// A Unicode property name was not found.
    UnicodePropertyNotFound,
    /// A Unicode property value was not found.
    UnicodePropertyValueNotFound,
    /// A Unicode Perl class (`\d`, `\s`, `\w`) was requested without data.
    UnicodePerlClassNotFound,
    /// A character class became empty after set operations or negation.
    EmptyClass,
}

/// Returns the human-readable diagnostic message for an `HirErrorKind`.
pub fn hirErrorKindMessage(kind: HirErrorKind): string {
    if (kind == HirErrorKind.InvalidUtf8) { return "pattern can match invalid UTF-8"; }
    if (kind == HirErrorKind.InvalidLineTerminator) { return "line terminator must be ASCII"; }
    if (kind == HirErrorKind.UnicodeNotAllowed) { return "Unicode not allowed here"; }
    if (kind == HirErrorKind.UnicodeCaseUnavailable) { return "Unicode-aware case folding is not available"; }
    if (kind == HirErrorKind.UnicodePropertyNotFound) { return "Unicode property not found"; }
    if (kind == HirErrorKind.UnicodePropertyValueNotFound) { return "Unicode property value not found"; }
    if (kind == HirErrorKind.UnicodePerlClassNotFound) { return "Unicode Perl class not found"; }
    return "empty character classes are not allowed";
}

/// A single inclusive range of Unicode scalar values (`ClassUnicodeRange`).
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct ClassUnicodeRange {
    /// Inclusive lower bound scalar value.
    pub start: u32,
    /// Inclusive upper bound scalar value.
    pub end: u32,

    /// Creates a new `ClassUnicodeRange`, ordering `start <= end`.
    pub static fn new(a: u32, b: u32): ClassUnicodeRange {
        if (a <= b) { return ClassUnicodeRange { start: a, end: b }; }
        return ClassUnicodeRange { start: b, end: a };
    }

    /// Returns the number of scalar values in this range (excluding surrogates).
    pub fn len(): usize {
        let diff = (_.end - _.start) as usize;
        if (_.start <= 0xD7FF && _.end >= 0xE000) {
            return diff + 1 - 0x800;
        }
        return diff + 1;
    }
}

/// A set of characters represented by Unicode scalar values.
pub struct ClassUnicode {
    /// Underlying canonical interval set over `0x0000..=0x10FFFF`.
    pub set: IntervalSet,

    /// Creates an empty `ClassUnicode`.
    pub static fn empty(): ClassUnicode {
        return ClassUnicode { set: IntervalSet.new(0x10FFFF, true) };
    }

    /// Creates a `ClassUnicode` from a single inclusive range.
    pub static fn fromRange(start: u32, end: u32): ClassUnicode {
        let c = ClassUnicode.empty();
        c.push(ClassUnicodeRange.new(start, end));
        return c;
    }

    /// Pushes a `ClassUnicodeRange` into this class.
    pub fn push(*_, range: ClassUnicodeRange) {
        _.set.push(GenericInterval.new(range.start, range.end));
    }

    /// Returns `true` if this class matches no characters.
    pub fn isEmpty(): bool { return _.set.isEmpty(); }
    /// Returns the minimum scalar value in this class, or `null` if empty.
    pub fn minimum(): u32? { return _.set.minimum(); }
    /// Returns the maximum scalar value in this class, or `null` if empty.
    pub fn maximum(): u32? { return _.set.maximum(); }
    /// Returns `true` if every character in this class is ASCII (`<= 0x7F`).
    pub fn isAscii(): bool {
        let mx = _.maximum();
        if (mx == null) { return true; }
        return mx.? <= 0x7F;
    }

    /// Negates this Unicode character class in place.
    pub fn negate(*_) { _.set.negate(); }
    /// Unions `other` into `self` in place.
    pub fn unionWith(*_, other: ClassUnicode) { _.set.unionWith(other.set); }
    /// Intersects `self` with `other` in place.
    pub fn intersect(*_, other: ClassUnicode) { _.set.intersect(other.set); }
    /// Subtracts `other` from `self` in place.
    pub fn difference(*_, other: ClassUnicode) { _.set.difference(other.set); }
    /// Computes symmetric difference with `other` in place.
    pub fn symmetricDifference(*_, other: ClassUnicode) { _.set.symmetricDifference(other.set); }

    /// Applies Unicode simple case-folding to every range in this class.
    @cfg(FEATURE_UNICODE_CASE)
    pub fn caseFoldSimple(*_) {
        let folder = SimpleCaseFolder.new();
        let added = ClassUnicode.empty();
        let i: usize = 0;
        while (i < _.set.len) {
            let r = _.set.ranges[i];
            if (folder.overlaps(r.start, r.end)) {
                let cp = r.start;
                while (cp <= r.end) {
                    let m = folder.mapping(cp);
                    if (m != null) {
                        let cf = m.?;
                        added.push(ClassUnicodeRange.new(cf.c0, cf.c0));
                        if (cf.len >= 2) { added.push(ClassUnicodeRange.new(cf.c1, cf.c1)); }
                        if (cf.len >= 3) { added.push(ClassUnicodeRange.new(cf.c2, cf.c2)); }
                    }
                    if (cp == 0xD7FF) { cp = 0xE000; }
                    else if (cp == 0x10FFFF) { break; }
                    else { cp = cp + 1; }
                }
            }
            i = i + 1;
        }
        _.unionWith(added);
    }

    /// Converts this class to a `ClassBytes` if all ranges are strictly ASCII.
    pub fn toByteClass(): ClassBytes? {
        if (!_.isAscii()) { return null; }
        let cb = ClassBytes.empty();
        let i: usize = 0;
        while (i < _.set.len) {
            let r = _.set.ranges[i];
            cb.push(ClassBytesRange.new(r.start as u8, r.end as u8));
            i = i + 1;
        }
        return cb;
    }
}

/// A single inclusive range of arbitrary bytes (`ClassBytesRange`).
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct ClassBytesRange {
    /// Inclusive lower bound byte.
    pub start: u8,
    /// Inclusive upper bound byte.
    pub end: u8,

    /// Creates a new `ClassBytesRange`, ordering `start <= end`.
    pub static fn new(a: u8, b: u8): ClassBytesRange {
        if (a <= b) { return ClassBytesRange { start: a, end: b }; }
        return ClassBytesRange { start: b, end: a };
    }

    /// Returns the number of bytes in this range.
    pub fn len(): usize {
        return ((_.end - _.start) as usize) + 1;
    }
}

/// A set of arbitrary bytes (`0x00..=0xFF`).
pub struct ClassBytes {
    /// Underlying canonical interval set over `0x00..=0xFF`.
    pub set: IntervalSet,

    /// Creates an empty `ClassBytes`.
    pub static fn empty(): ClassBytes {
        return ClassBytes { set: IntervalSet.new(0xFF, false) };
    }

    /// Creates a `ClassBytes` from a single inclusive byte range.
    pub static fn fromRange(start: u8, end: u8): ClassBytes {
        let c = ClassBytes.empty();
        c.push(ClassBytesRange.new(start, end));
        return c;
    }

    /// Pushes a `ClassBytesRange` into this class.
    pub fn push(*_, range: ClassBytesRange) {
        _.set.push(GenericInterval.new(range.start as u32, range.end as u32));
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.set.isEmpty(); }
    /// Returns the minimum byte in this class, or `null`.
    pub fn minimum(): u8? {
        let m = _.set.minimum();
        if (m == null) { return null; }
        return m.? as u8;
    }
    /// Returns the maximum byte in this class, or `null`.
    pub fn maximum(): u8? {
        let m = _.set.maximum();
        if (m == null) { return null; }
        return m.? as u8;
    }
    /// Returns `true` if every byte is ASCII (`<= 0x7F`).
    pub fn isAscii(): bool {
        let m = _.maximum();
        if (m == null) { return true; }
        return m.? <= 0x7F;
    }

    /// Negates this byte class in place.
    pub fn negate(*_) { _.set.negate(); }
    /// Unions `other` into `self` in place.
    pub fn unionWith(*_, other: ClassBytes) { _.set.unionWith(other.set); }
    /// Intersects `self` with `other` in place.
    pub fn intersect(*_, other: ClassBytes) { _.set.intersect(other.set); }
    /// Subtracts `other` from `self` in place.
    pub fn difference(*_, other: ClassBytes) { _.set.difference(other.set); }
    /// Computes symmetric difference with `other` in place.
    pub fn symmetricDifference(*_, other: ClassBytes) { _.set.symmetricDifference(other.set); }

    /// Applies ASCII-only case-folding (`A-Z <-> a-z`) in place.
    pub fn caseFoldSimple(*_) {
        let added = ClassBytes.empty();
        let i: usize = 0;
        while (i < _.set.len) {
            let r = _.set.ranges[i];
            let lo = r.start;
            let hi = r.end;
            if (lo <= 0x5A && hi >= 0x41) {
                let a = if (lo < 0x41) 0x41 else lo;
                let b = if (hi > 0x5A) 0x5A else hi;
                added.push(ClassBytesRange.new((a + 32) as u8, (b + 32) as u8));
            }
            if (lo <= 0x7A && hi >= 0x61) {
                let a = if (lo < 0x61) 0x61 else lo;
                let b = if (hi > 0x7A) 0x7A else hi;
                added.push(ClassBytesRange.new((a - 32) as u8, (b - 32) as u8));
            }
            i = i + 1;
        }
        _.unionWith(added);
    }
}

/// Discriminant for `HirClass`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HirClassKind {
    /// Unicode scalar value class.
    Unicode,
    /// Arbitrary byte class.
    Bytes,
}

/// A character class in an HIR (either Unicode scalar values or raw bytes).
pub struct HirClass {
    /// Variant tag.
    pub kind: HirClassKind,
    /// Unicode class payload when `kind == HirClassKind.Unicode`.
    pub unicode: ClassUnicode,
    /// Byte class payload when `kind == HirClassKind.Bytes`.
    pub bytes: ClassBytes,

    /// Returns `true` if this class is empty.
    pub fn isEmpty(): bool {
        if (_.kind == HirClassKind.Unicode) { return _.unicode.isEmpty(); }
        return _.bytes.isEmpty();
    }

    /// Negates this class in place.
    pub fn negate(*_) {
        if (_.kind == HirClassKind.Unicode) { _.unicode.negate(); }
        else { _.bytes.negate(); }
    }

    /// Applies simple case folding to this class in place.
    pub fn caseFoldSimple(*_) {
        if (_.kind == HirClassKind.Unicode) { _.unicode.caseFoldSimple(); }
        else { _.bytes.caseFoldSimple(); }
    }
}

/// A look-around (zero-width) assertion in an HIR.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Look {
    /// `\A` — start of haystack.
    Start,
    /// `\z` — end of haystack.
    End,
    /// `(?m)^` — start of line (`\n`).
    StartLF,
    /// `(?m)$` — end of line (`\n`).
    EndLF,
    /// `(?mR)^` — start of CRLF line.
    StartCRLF,
    /// `(?mR)$` — end of CRLF line.
    EndCRLF,
    /// `(?-u)\b` — ASCII word boundary.
    WordAscii,
    /// `(?-u)\B` — negated ASCII word boundary.
    WordAsciiNegate,
    /// `(?u)\b` — Unicode word boundary.
    WordUnicode,
    /// `(?u)\B` — negated Unicode word boundary.
    WordUnicodeNegate,
    /// `(?-u)\b{start}` — ASCII start word boundary.
    WordStartAscii,
    /// `(?-u)\b{end}` — ASCII end word boundary.
    WordEndAscii,
    /// `(?u)\b{start}` — Unicode start word boundary.
    WordStartUnicode,
    /// `(?u)\b{end}` — Unicode end word boundary.
    WordEndUnicode,
    /// `(?-u)\b{start-half}` — ASCII half start word boundary.
    WordStartHalfAscii,
    /// `(?-u)\b{end-half}` — ASCII half end word boundary.
    WordEndHalfAscii,
    /// `(?u)\b{start-half}` — Unicode half start word boundary.
    WordStartHalfUnicode,
    /// `(?u)\b{end-half}` — Unicode half end word boundary.
    WordEndHalfUnicode,
}

/// Returns the single-bit mask (`u32`) corresponding to a `Look` assertion.
pub fn lookAsRepr(look: Look): u32 {
    if (look == Look.Start) { return 1 << 0; }
    if (look == Look.End) { return 1 << 1; }
    if (look == Look.StartLF) { return 1 << 2; }
    if (look == Look.EndLF) { return 1 << 3; }
    if (look == Look.StartCRLF) { return 1 << 4; }
    if (look == Look.EndCRLF) { return 1 << 5; }
    if (look == Look.WordAscii) { return 1 << 6; }
    if (look == Look.WordAsciiNegate) { return 1 << 7; }
    if (look == Look.WordUnicode) { return 1 << 8; }
    if (look == Look.WordUnicodeNegate) { return 1 << 9; }
    if (look == Look.WordStartAscii) { return 1 << 10; }
    if (look == Look.WordEndAscii) { return 1 << 11; }
    if (look == Look.WordStartUnicode) { return 1 << 12; }
    if (look == Look.WordEndUnicode) { return 1 << 13; }
    if (look == Look.WordStartHalfAscii) { return 1 << 14; }
    if (look == Look.WordEndHalfAscii) { return 1 << 15; }
    if (look == Look.WordStartHalfUnicode) { return 1 << 16; }
    return 1 << 17;
}

/// A compact bitset of `Look` assertions.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LookSet {
    /// Bitmask of active `Look` assertions.
    pub bits: u32,

    /// Creates an empty `LookSet`.
    pub static fn empty(): LookSet { return LookSet { bits: 0 }; }
    /// Creates a `LookSet` containing a single `Look`.
    pub static fn singleton(look: Look): LookSet { return LookSet { bits: lookAsRepr(look) }; }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.bits == 0; }
    /// Returns `true` if `look` is in this set.
    pub fn contains(look: Look): bool { return (_.bits & lookAsRepr(look)) != 0; }
    /// Inserts `look` into this set, returning the updated `LookSet`.
    pub fn insert(look: Look): LookSet { return LookSet { bits: _.bits | lookAsRepr(look) }; }
    /// Unions `other` with `self`.
    pub fn unionWith(other: LookSet): LookSet { return LookSet { bits: _.bits | other.bits }; }
    /// Intersects `other` with `self`.
    pub fn intersect(other: LookSet): LookSet { return LookSet { bits: _.bits & other.bits }; }
    /// Returns `true` if any anchor assertion is present.
    pub fn containsAnchor(): bool { return (_.bits & 0x3F) != 0; }
    /// Returns `true` if any word-boundary assertion is present.
    pub fn containsWord(): bool { return (_.bits & 0x3FFC0) != 0; }
    /// Returns `true` if any Unicode word-boundary assertion is present.
    pub fn containsWordUnicode(): bool {
        let mask: u32 = (1 << 8) | (1 << 9) | (1 << 12) | (1 << 13) | (1 << 16) | (1 << 17);
        return (_.bits & mask) != 0;
    }

    /// Returns a `LookSet` containing every possible `Look` assertion.
    pub static fn full(): LookSet { return LookSet { bits: 0x3FFFF }; }
    /// Returns a `LookSet` with `look` removed.
    pub fn remove(look: Look): LookSet { return LookSet { bits: _.bits & (0xFFFFFFFF ^ lookAsRepr(look)) }; }
    /// Returns `self \ other`.
    pub fn subtract(other: LookSet): LookSet { return LookSet { bits: _.bits & (0xFFFFFFFF ^ other.bits) }; }
    /// Returns `true` if this set contains `other` as a subset.
    pub fn containsSet(other: LookSet): bool { return (_.bits & other.bits) == other.bits; }
    /// Returns `true` if `self` and `other` share at least one `Look`.
    pub fn intersects(other: LookSet): bool { return (_.bits & other.bits) != 0; }
    /// Returns the number of `Look` assertions in this set.
    pub fn len(): usize {
        let b = _.bits;
        let count: usize = 0;
        let i: u5 = 0;
        while (i < 18) {
            if (((b >> i) & 1) != 0) { count = count + 1; }
            i = i + 1;
        }
        return count;
    }
    /// Returns `true` if any haystack anchor (`\A`, `\z`) is present.
    pub fn containsAnchorHaystack(): bool { return (_.bits & 0x03) != 0; }
    /// Returns `true` if any line anchor (`^`, `$`) is present.
    pub fn containsAnchorLine(): bool { return (_.bits & 0x3C) != 0; }
    /// Returns `true` if any LF line anchor is present.
    pub fn containsAnchorLF(): bool { return (_.bits & 0x0C) != 0; }
    /// Returns `true` if any CRLF line anchor is present.
    pub fn containsAnchorCRLF(): bool { return (_.bits & 0x30) != 0; }
    /// Returns `true` if any ASCII word-boundary assertion is present.
    pub fn containsWordAscii(): bool {
        let mask: u32 = (1 << 6) | (1 << 7) | (1 << 10) | (1 << 11) | (1 << 14) | (1 << 15);
        return (_.bits & mask) != 0;
    }
    /// Returns an iterator over all `Look` assertions in this set.
    pub fn iter(): LookSetIter {
        return LookSetIter { set: LookSet { bits: _.bits }, next_bit: 0 };
    }
}

/// Returns the reversed counterpart of a `Look` assertion (for reverse automaton construction).
pub fn lookReversed(look: Look): Look {
    if (look == Look.Start) { return Look.End; }
    if (look == Look.End) { return Look.Start; }
    if (look == Look.StartLF) { return Look.EndLF; }
    if (look == Look.EndLF) { return Look.StartLF; }
    if (look == Look.StartCRLF) { return Look.EndCRLF; }
    if (look == Look.EndCRLF) { return Look.StartCRLF; }
    if (look == Look.WordStartAscii) { return Look.WordEndAscii; }
    if (look == Look.WordEndAscii) { return Look.WordStartAscii; }
    if (look == Look.WordStartUnicode) { return Look.WordEndUnicode; }
    if (look == Look.WordEndUnicode) { return Look.WordStartUnicode; }
    if (look == Look.WordStartHalfAscii) { return Look.WordEndHalfAscii; }
    if (look == Look.WordEndHalfAscii) { return Look.WordStartHalfAscii; }
    if (look == Look.WordStartHalfUnicode) { return Look.WordEndHalfUnicode; }
    if (look == Look.WordEndHalfUnicode) { return Look.WordStartHalfUnicode; }
    return look;
}

/// Converts a bit index `0..=17` back into a `Look` assertion.
pub fn lookFromBit(bit: u8): Look? {
    if (bit == 0) { return Look.Start; }
    if (bit == 1) { return Look.End; }
    if (bit == 2) { return Look.StartLF; }
    if (bit == 3) { return Look.EndLF; }
    if (bit == 4) { return Look.StartCRLF; }
    if (bit == 5) { return Look.EndCRLF; }
    if (bit == 6) { return Look.WordAscii; }
    if (bit == 7) { return Look.WordAsciiNegate; }
    if (bit == 8) { return Look.WordUnicode; }
    if (bit == 9) { return Look.WordUnicodeNegate; }
    if (bit == 10) { return Look.WordStartAscii; }
    if (bit == 11) { return Look.WordEndAscii; }
    if (bit == 12) { return Look.WordStartUnicode; }
    if (bit == 13) { return Look.WordEndUnicode; }
    if (bit == 14) { return Look.WordStartHalfAscii; }
    if (bit == 15) { return Look.WordEndHalfAscii; }
    if (bit == 16) { return Look.WordStartHalfUnicode; }
    if (bit == 17) { return Look.WordEndHalfUnicode; }
    return null;
}

/// An iterator over all `Look` assertions present in a `LookSet`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LookSetIter {
    /// Underlying `LookSet`.
    pub set: LookSet,
    /// Next bit index to inspect (`0..=18`).
    pub next_bit: u8,

    /// Returns the next `Look` in the set, or `null` when exhausted.
    pub fn next(*_): Look? {
        while (_.next_bit < 18) {
            let bit = _.next_bit;
            _.next_bit = _.next_bit + 1;
            let shift: u5 = bit as u5;
            if (((_.set.bits >> shift) & 1) != 0) {
                return lookFromBit(bit);
            }
        }
        return null;
    }
}

/// The type of the `.` metacharacter in HIR construction.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Dot {
    /// Matches any valid UTF-8 scalar value.
    AnyChar,
    /// Matches any arbitrary byte (`0x00..=0xFF`).
    AnyByte,
    /// Matches any valid UTF-8 scalar value except `\n`.
    AnyCharExceptLF,
    /// Matches any valid UTF-8 scalar value except `\r` and `\n`.
    AnyCharExceptCRLF,
    /// Matches any byte except `\n`.
    AnyByteExceptLF,
    /// Matches any byte except `\r` and `\n`.
    AnyByteExceptCRLF,
}

/// A capturing group in an HIR.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HirCapture {
    /// The 1-indexed capture group number.
    pub index: u32,
    /// Optional capture group name.
    pub name: string?,
    /// Child `HirNode` index in `HirArena`.
    pub sub_id: u32,
}

/// A repetition in an HIR.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HirRepetition {
    /// Minimum number of repetitions.
    pub min: u32,
    /// Optional maximum number of repetitions (`null` means unbounded).
    pub max: u32?,
    /// Whether this repetition is greedy (`true`) or non-greedy (`false`).
    pub greedy: bool,
    /// Child `HirNode` index in `HirArena`.
    pub sub_id: u32,
}

/// Precomputed static properties of an HIR expression.
///
/// Mirrors `regex_syntax::hir::Properties`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HirProperties {
    /// Minimum match length in bytes (`null` if pattern can never match).
    pub minimum_len: usize?,
    /// Maximum match length in bytes (`null` if unbounded or never matches).
    pub maximum_len: usize?,
    /// Union of all look-around assertions appearing anywhere in the HIR.
    pub look_set: LookSet,
    /// Look-around assertions that MUST be satisfied at the start of every match.
    pub look_set_prefix: LookSet,
    /// Look-around assertions that MUST be satisfied at the end of every match.
    pub look_set_suffix: LookSet,
    /// Number of explicit capturing groups.
    pub explicit_captures_len: usize,
    /// Whether this HIR is guaranteed to match only valid UTF-8.
    pub utf8: bool,
    /// Whether this HIR is a single exact literal byte sequence.
    pub literal: bool,
    /// Whether this HIR is an alternation of exact literal byte sequences.
    pub alternation_literal: bool,

    /// Properties for `HirKind.Empty`.
    pub static fn empty(): HirProperties {
        return HirProperties {
            minimum_len: 0,
            maximum_len: 0,
            look_set: LookSet.empty(),
            look_set_prefix: LookSet.empty(),
            look_set_suffix: LookSet.empty(),
            explicit_captures_len: 0,
            utf8: true,
            literal: true,
            alternation_literal: true,
        };
    }

    /// Returns `true` if every match is guaranteed to be valid UTF-8.
    pub fn isUtf8(): bool { return _.utf8; }
    /// Returns `true` if this HIR is a pure literal.
    pub fn isLiteral(): bool { return _.literal; }
    /// Returns `true` if this HIR is an alternation of pure literals.
    pub fn isAlternationLiteral(): bool { return _.alternation_literal; }
    /// Returns `true` if this HIR is anchored at the start of the haystack (`\A`).
    pub fn isAnchoredStart(): bool { return _.look_set_prefix.contains(Look.Start); }
    /// Returns `true` if this HIR is anchored at the end of the haystack (`\z`).
    pub fn isAnchoredEnd(): bool { return _.look_set_suffix.contains(Look.End); }
}

/// Discriminant for `HirNode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HirKind {
    /// Empty sub-expression matching the empty string.
    Empty,
    /// Exact literal byte slice (stored in `HirArena.lit_bytes`).
    Literal,
    /// Character class (`HirArena.classes[class_id]`).
    Class,
    /// Zero-width look-around assertion.
    Look,
    /// Repetition (`sub{min, max}`).
    Repetition,
    /// Capturing group.
    Capture,
    /// Concatenation of child HIR nodes.
    Concat,
    /// Alternation of child HIR nodes.
    Alternation,
}

/// A single node in the high-level intermediate representation (stored in `HirArena`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HirNode {
    /// Variant tag.
    pub kind: HirKind,
    /// Precomputed static properties.
    pub props: HirProperties,
    /// Start offset in `HirArena.lit_bytes` (for `Literal`).
    pub lit_start: u32,
    /// Byte length in `HirArena.lit_bytes` (for `Literal`).
    pub lit_len: u32,
    /// Index into `HirArena.classes` (for `Class`).
    pub class_id: u32,
    /// Look assertion (for `Look`).
    pub look: Look,
    /// Repetition payload (for `Repetition`).
    pub repetition: HirRepetition,
    /// Capture payload (for `Capture`).
    pub capture: HirCapture,
    /// Start offset in `HirArena.child_ids` (for `Concat` and `Alternation`).
    pub child_start: u32,
    /// Number of children in `HirArena.child_ids` (for `Concat` and `Alternation`).
    pub child_len: u32,
}

/// Creates a default `HirKind.Empty` node.
pub fn defaultHirNode(): HirNode {
    return HirNode {
        kind: HirKind.Empty,
        props: HirProperties.empty(),
        lit_start: 0,
        lit_len: 0,
        class_id: HIR_NONE,
        look: Look.Start,
        repetition: HirRepetition { min: 0, max: null, greedy: true, sub_id: HIR_NONE },
        capture: HirCapture { index: 0, name: null, sub_id: HIR_NONE },
        child_start: 0,
        child_len: 0,
    };
}

/// Arena owning an entire HIR expression tree, literal byte pool, and character classes.
pub struct HirArena {
    /// All HIR nodes.
    pub nodes: [512]HirNode,
    /// Number of allocated HIR nodes.
    pub node_len: u32,
    /// Child id pool for `Concat` and `Alternation`.
    pub child_ids: [1024]u32,
    /// Number of child id entries.
    pub child_id_len: u32,
    /// Literal byte storage pool.
    pub lit_bytes: [2048]u8,
    /// Number of bytes used in `lit_bytes`.
    pub lit_byte_len: u32,
    /// Character class pool.
    pub classes: [128]HirClass,
    /// Number of allocated `HirClass` entries.
    pub class_len: u32,
    /// Root `HirNode` id.
    pub root: u32,

    /// Creates a new empty `HirArena`.
    pub static fn new(): HirArena {
        let def_node = defaultHirNode();
        let def_cls = HirClass {
            kind: HirClassKind.Unicode,
            unicode: ClassUnicode.empty(),
            bytes: ClassBytes.empty(),
        };
        return HirArena {
            nodes: [def_node; 512],
            node_len: 0,
            child_ids: [0; 1024],
            child_id_len: 0,
            lit_bytes: [0; 2048],
            lit_byte_len: 0,
            classes: [def_cls; 128],
            class_len: 0,
            root: HIR_NONE,
        };
    }

    /// Allocates a new `HirNode` and returns its id.
    pub fn allocNode(*_, node: HirNode): u32 {
        let idx = _.node_len;
        if (idx < 512) {
            _.nodes[idx as usize] = node;
            _.node_len = idx + 1;
            return idx;
        }
        return HIR_NONE;
    }

    /// Allocates a `HirClass` and returns its id.
    pub fn allocClass(*_, cls: HirClass): u32 {
        let idx = _.class_len;
        if (idx < 128) {
            _.classes[idx as usize] = cls;
            _.class_len = idx + 1;
            return idx;
        }
        return HIR_NONE;
    }

    /// Allocates an `HirKind.Empty` node.
    pub fn makeEmpty(*_): u32 {
        return _.allocNode(defaultHirNode());
    }

    /// Allocates an `HirKind.Literal` node from a byte slice.
    pub fn makeLiteral(*_, bytes: []const u8): u32 {
        let start = _.lit_byte_len;
        let i: usize = 0;
        while (i < bytes.len && _.lit_byte_len < 2048) {
            _.lit_bytes[_.lit_byte_len as usize] = bytes[i];
            _.lit_byte_len = _.lit_byte_len + 1;
            i = i + 1;
        }
        let n = defaultHirNode();
        n.kind = HirKind.Literal;
        n.lit_start = start;
        n.lit_len = (_.lit_byte_len - start);
        n.props.minimum_len = bytes.len;
        n.props.maximum_len = bytes.len;
        n.props.literal = true;
        n.props.alternation_literal = true;
        return _.allocNode(n);
    }

    /// Allocates an `HirKind.Look` node.
    pub fn makeLook(*_, look: Look): u32 {
        let n = defaultHirNode();
        n.kind = HirKind.Look;
        n.look = look;
        n.props.look_set = LookSet.singleton(look);
        n.props.look_set_prefix = LookSet.singleton(look);
        n.props.look_set_suffix = LookSet.singleton(look);
        n.props.literal = false;
        n.props.alternation_literal = false;
        return _.allocNode(n);
    }

    /// Allocates an `HirKind.Class` node.
    pub fn makeClass(*_, cls: HirClass): u32 {
        let cid = _.allocClass(cls);
        let n = defaultHirNode();
        n.kind = HirKind.Class;
        n.class_id = cid;
        n.props.literal = false;
        n.props.alternation_literal = false;
        if (cls.isEmpty()) {
            n.props.minimum_len = null;
            n.props.maximum_len = null;
        } else if (cls.kind == HirClassKind.Bytes) {
            n.props.minimum_len = 1;
            n.props.maximum_len = 1;
            n.props.utf8 = cls.bytes.isAscii();
        } else {
            n.props.minimum_len = 1;
            n.props.maximum_len = 4;
            n.props.utf8 = true;
        }
        return _.allocNode(n);
    }

    /// Allocates an `HirKind.Concat` node from child ids.
    pub fn makeConcat(*_, ids: []const u32): u32 {
        if (ids.len == 0) { return _.makeEmpty(); }
        if (ids.len == 1) { return ids[0]; }
        let start = _.child_id_len;
        let min_sum: usize = 0;
        let has_min = true;
        let max_sum: usize = 0;
        let has_max = true;
        let ls = LookSet.empty();
        let all_utf8 = true;
        let all_lit = true;
        let caps: usize = 0;

        let i: usize = 0;
        while (i < ids.len && _.child_id_len < 1024) {
            let cid = ids[i];
            _.child_ids[_.child_id_len as usize] = cid;
            _.child_id_len = _.child_id_len + 1;
            let p = _.nodes[cid as usize].props;
            if (p.minimum_len == null) { has_min = false; } else if (has_min) { min_sum = min_sum + p.minimum_len.?; }
            if (p.maximum_len == null) { has_max = false; } else if (has_max) { max_sum = max_sum + p.maximum_len.?; }
            ls = ls.unionWith(p.look_set);
            if (!p.utf8) { all_utf8 = false; }
            if (!p.literal) { all_lit = false; }
            caps = caps + p.explicit_captures_len;
            i = i + 1;
        }
        let n = defaultHirNode();
        n.kind = HirKind.Concat;
        n.child_start = start;
        n.child_len = ids.len as u32;
        n.props.minimum_len = if (has_min) min_sum else null;
        n.props.maximum_len = if (has_max) max_sum else null;
        n.props.look_set = ls;
        n.props.look_set_prefix = _.nodes[ids[0] as usize].props.look_set_prefix;
        n.props.look_set_suffix = _.nodes[ids[ids.len - 1] as usize].props.look_set_suffix;
        n.props.explicit_captures_len = caps;
        n.props.utf8 = all_utf8;
        n.props.literal = all_lit;
        n.props.alternation_literal = all_lit;
        return _.allocNode(n);
    }

    /// Allocates an `HirKind.Alternation` node from branch ids.
    pub fn makeAlternation(*_, ids: []const u32): u32 {
        if (ids.len == 0) { return _.makeEmpty(); }
        if (ids.len == 1) { return ids[0]; }
        let start = _.child_id_len;
        let min_len: usize? = null;
        let max_len: usize? = 0;
        let max_unbounded = false;
        let ls = LookSet.empty();
        let all_utf8 = true;
        let all_alt_lit = true;
        let caps: usize = 0;

        let i: usize = 0;
        while (i < ids.len && _.child_id_len < 1024) {
            let cid = ids[i];
            _.child_ids[_.child_id_len as usize] = cid;
            _.child_id_len = _.child_id_len + 1;
            let p = _.nodes[cid as usize].props;
            if (p.minimum_len != null) {
                if (min_len == null || p.minimum_len.? < min_len.?) {
                    min_len = p.minimum_len.?;
                }
            }
            if (p.maximum_len == null) {
                max_unbounded = true;
            } else if (!max_unbounded && p.maximum_len.? > max_len.?) {
                max_len = p.maximum_len.?;
            }
            ls = ls.unionWith(p.look_set);
            if (!p.utf8) { all_utf8 = false; }
            if (!p.alternation_literal) { all_alt_lit = false; }
            caps = caps + p.explicit_captures_len;
            i = i + 1;
        }
        let n = defaultHirNode();
        n.kind = HirKind.Alternation;
        n.child_start = start;
        n.child_len = ids.len as u32;
        n.props.minimum_len = min_len;
        n.props.maximum_len = if (max_unbounded) null else max_len;
        n.props.look_set = ls;
        n.props.explicit_captures_len = caps;
        n.props.utf8 = all_utf8;
        n.props.literal = false;
        n.props.alternation_literal = all_alt_lit;
        return _.allocNode(n);
    }

    /// Returns the literal byte slice for a `Literal` node.
    pub fn literalBytes(node_id: u32): []const u8 {
        let n = _.nodes[node_id as usize];
        let s = n.lit_start as usize;
        let e = s + (n.lit_len as usize);
        return _.lit_bytes[s..e];
    }

    /// Allocates an `HirKind.Class` that never matches any input (`Hir::fail`).
    pub fn makeFail(*_): u32 {
        return _.makeClass(HirClass {
            kind: HirClassKind.Bytes,
            unicode: ClassUnicode.empty(),
            bytes: ClassBytes.empty(),
        });
    }

    /// Allocates an `HirKind.Class` corresponding to a `Dot` specification (`Hir::dot`).
    pub fn makeDot(*_, dot: Dot): u32 {
        if (dot == Dot.AnyChar) {
            let cu = ClassUnicode.fromRange(0, 0x10FFFF);
            return _.makeClass(HirClass { kind: HirClassKind.Unicode, unicode: cu, bytes: ClassBytes.empty() });
        }
        if (dot == Dot.AnyByte) {
            let cb = ClassBytes.fromRange(0, 0xFF);
            return _.makeClass(HirClass { kind: HirClassKind.Bytes, unicode: ClassUnicode.empty(), bytes: cb });
        }
        if (dot == Dot.AnyCharExceptLF) {
            let cu = ClassUnicode.fromRange(0, 0x09);
            cu.push(ClassUnicodeRange.new(0x0B, 0x10FFFF));
            return _.makeClass(HirClass { kind: HirClassKind.Unicode, unicode: cu, bytes: ClassBytes.empty() });
        }
        if (dot == Dot.AnyCharExceptCRLF) {
            let cu = ClassUnicode.fromRange(0, 0x09);
            cu.push(ClassUnicodeRange.new(0x0B, 0x0C));
            cu.push(ClassUnicodeRange.new(0x0E, 0x10FFFF));
            return _.makeClass(HirClass { kind: HirClassKind.Unicode, unicode: cu, bytes: ClassBytes.empty() });
        }
        if (dot == Dot.AnyByteExceptLF) {
            let cb = ClassBytes.fromRange(0, 0x09);
            cb.push(ClassBytesRange.new(0x0B, 0xFF));
            return _.makeClass(HirClass { kind: HirClassKind.Bytes, unicode: ClassUnicode.empty(), bytes: cb });
        }
        let cb = ClassBytes.fromRange(0, 0x09);
        cb.push(ClassBytesRange.new(0x0B, 0x0C));
        cb.push(ClassBytesRange.new(0x0E, 0xFF));
        return _.makeClass(HirClass { kind: HirClassKind.Bytes, unicode: ClassUnicode.empty(), bytes: cb });
    }

    /// Allocates an `HirKind.Capture` wrapping `sub_id`.
    pub fn makeCapture(*_, index: u32, name: string?, sub_id: u32): u32 {
        let h = defaultHirNode();
        h.kind = HirKind.Capture;
        h.capture = HirCapture { index: index, name: name, sub_id: sub_id };
        h.props = _.nodes[sub_id as usize].props;
        h.props.explicit_captures_len = h.props.explicit_captures_len + 1;
        return _.allocNode(h);
    }

    /// Allocates an `HirKind.Repetition` wrapping `sub_id`.
    pub fn makeRepetition(*_, min: u32, max: u32?, greedy: bool, sub_id: u32): u32 {
        if (min == 0 && max != null && max.? == 0) {
            return _.makeEmpty();
        }
        if (min == 1 && max != null && max.? == 1) {
            return sub_id;
        }
        let h = defaultHirNode();
        h.kind = HirKind.Repetition;
        h.repetition = HirRepetition { min: min, max: max, greedy: greedy, sub_id: sub_id };
        let sp = _.nodes[sub_id as usize].props;
        h.props = sp;
        h.props.literal = false;
        h.props.alternation_literal = false;
        if (sp.minimum_len != null) {
            h.props.minimum_len = sp.minimum_len.? * (min as usize);
        }
        if (max == null) {
            h.props.maximum_len = null;
        } else if (sp.maximum_len != null) {
            h.props.maximum_len = sp.maximum_len.? * (max.? as usize);
        }
        return _.allocNode(h);
    }

    /// Returns the root `HirProperties`, or empty properties if no root is set.
    pub fn rootProperties(): HirProperties {
        if (_.root == HIR_NONE) {
            return HirProperties.empty();
        }
        return _.nodes[_.root as usize].props;
    }

    /// Returns `true` if the root HIR can match the empty string.
    pub fn matchesEmpty(): bool {
        let p = _.rootProperties();
        if (p.minimum_len == null) { return false; }
        return p.minimum_len.? == 0;
    }
}

/// If `cls` consists of a single Unicode scalar value, returns it; otherwise `null`.
pub fn classUnicodeLiteral(cls: ClassUnicode): u32? {
    if (cls.set.len == 1) {
        let r = cls.set.ranges[0];
        if (r.start == r.end) {
            return r.start;
        }
    }
    return null;
}

/// If `cls` consists of a single byte, returns it; otherwise `null`.
pub fn classBytesLiteral(cls: ClassBytes): u8? {
    if (cls.set.len == 1) {
        let r = cls.set.ranges[0];
        if (r.start == r.end) {
            return r.start as u8;
        }
    }
    return null;
}

/// Returns `true` if `cls` matches only a single ASCII byte or Unicode scalar.
pub fn hirClassIsSingleton(cls: HirClass): bool {
    if (cls.kind == HirClassKind.Unicode) {
        return classUnicodeLiteral(cls.unicode) != null;
    }
    return classBytesLiteral(cls.bytes) != null;
}
