// Core miette diagnostic protocol: Severity, SourceOffset, SourceSpan,
// LabeledSpan, SpanContents, MietteSpanContents, MietteError, and Diagnostic views.
// Ported from crates.io/miette@7.6.0 (src/protocol.rs, src/error.rs).

const std = @import("std");
import { decodeCodepoint, isCharBoundary } from "cap:utf8";

/// Raw byte offset from the beginning of a `SourceCode`.
pub type ByteOffset = usize;

/// Crate version constant matching upstream `miette@7.6.0`.
pub const MIETTE_VERSION: []const u8 = "7.6.0";

/// Diagnostic severity level. Intended to be used by report handlers to change
/// the way different diagnostics are displayed. Defaults to `Severity.Error`.
pub enum Severity {
    /// Just some help. Here's how you could be doing it better.
    Advice,
    /// Warning. Please take note.
    Warning,
    /// Critical failure. The program cannot continue. Default severity.
    Error,

    /// Default severity (`Severity.Error`).
    pub static fn defaultSeverity(): Severity {
        return Severity.Error;
    }

    /// Lowercase string representation used in JSON and narrated reports.
    pub fn asLowerStr(): []const u8 {
        switch (_) {
            .Advice => return "advice",
            .Warning => return "warning",
            .Error => return "error",
        }
    }

    /// Title-case string representation used in debug and sibling related output.
    pub fn asTitleStr(): []const u8 {
        switch (_) {
            .Advice => return "Advice",
            .Warning => return "Warning",
            .Error => return "Error",
        }
    }

    /// Numeric ordering rank (Advice = 0 < Warning = 1 < Error = 2).
    pub fn rank(): u8 {
        switch (_) {
            .Advice => return 0,
            .Warning => return 1,
            .Error => return 2,
        }
    }

    /// Compare two severity values: -1 if less, 0 if equal, 1 if greater.
    pub fn cmp(other: Severity): i8 {
        const a = _.rank();
        const b = other.rank();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Returns true if this severity is equal to `other`.
    pub fn equals(other: Severity): bool {
        return _.rank() == other.rank();
    }

    /// Returns true if this severity is `Severity.Error`.
    pub fn isError(): bool {
        return _ == Severity.Error;
    }

    /// Returns true if this severity is `Severity.Warning`.
    pub fn isWarning(): bool {
        return _ == Severity.Warning;
    }

    /// Returns true if this severity is `Severity.Advice`.
    pub fn isAdvice(): bool {
        return _ == Severity.Advice;
    }

    /// Parse a severity name (case-insensitive for common forms: "error", "Error",
    /// "warning", "Warning", "advice", "Advice"). Returns null if unrecognized.
    pub static fn parse(text: []const u8): Severity? {
        if (std.mem.eql(u8, text, "Error") || std.mem.eql(u8, text, "error") || std.mem.eql(u8, text, "ERROR")) {
            return Severity.Error;
        }
        if (std.mem.eql(u8, text, "Warning") || std.mem.eql(u8, text, "warning") || std.mem.eql(u8, text, "WARNING") || std.mem.eql(u8, text, "warn")) {
            return Severity.Warning;
        }
        if (std.mem.eql(u8, text, "Advice") || std.mem.eql(u8, text, "advice") || std.mem.eql(u8, text, "ADVICE") || std.mem.eql(u8, text, "info")) {
            return Severity.Advice;
        }
        return null;
    }
}

/// 1-based line and column location in a source document.
pub struct LineCol {
    /// 1-based line number.
    pub line: usize,
    /// 1-based column number (in Unicode scalar values).
    pub column: usize,

    pub static fn new(line: usize, column: usize): LineCol {
        return LineCol { line: line, column: column };
    }

    pub fn equals(other: LineCol): bool {
        return _.line == other.line && _.column == other.column;
    }
}

/// Newtype representing a `ByteOffset` from the beginning of a `SourceCode`.
pub struct SourceOffset {
    pub value: ByteOffset,

    /// Create a new `SourceOffset` from a byte offset.
    pub static fn new(byte_offset: ByteOffset): SourceOffset {
        return SourceOffset { value: byte_offset };
    }

    /// Alias for `SourceOffset.new` matching Rust `From<ByteOffset>`.
    pub static fn from(byte_offset: ByteOffset): SourceOffset {
        return SourceOffset { value: byte_offset };
    }

    /// Actual byte offset.
    pub fn offset(): ByteOffset {
        return _.value;
    }

    /// Convert a 1-based `(loc_line, loc_col)` location in `source` into a `SourceOffset`.
    ///
    /// This function is infallible: giving an out-of-range line/column pair returns
    /// the byte offset at the end of `source`.
    pub static fn fromLocation(source: []const u8, loc_line: usize, loc_col: usize): SourceOffset {
        let line: usize = 0;
        let col: usize = 0;
        let off: usize = 0;
        while (off < source.len) {
            if (line + 1 >= loc_line && col + 1 >= loc_col) {
                break;
            }
            const decoded = decodeCodepoint(source, off);
            const ch_len: usize = if (decoded.len > 0) decoded.len else 1;
            if (decoded.codepoint == '\n') {
                col = 0;
                line += 1;
            } else {
                col += 1;
            }
            off += ch_len;
        }
        return SourceOffset { value: off };
    }

    /// Convert this byte offset into a 1-based `LineCol` within `source`.
    pub fn toLocation(source: []const u8): LineCol {
        const target = if (_.value > source.len) source.len else _.value;
        let line: usize = 1;
        let col: usize = 1;
        let off: usize = 0;
        while (off < target) {
            const decoded = decodeCodepoint(source, off);
            const ch_len: usize = if (decoded.len > 0) decoded.len else 1;
            if (decoded.codepoint == '\n') {
                line += 1;
                col = 1;
            } else {
                col += 1;
            }
            off += ch_len;
        }
        return LineCol { line: line, column: col };
    }

    /// Saturating addition of `delta` bytes.
    pub fn saturatingAdd(delta: usize): SourceOffset {
        return SourceOffset { value: _.value +| delta };
    }

    /// Saturating subtraction of `delta` bytes.
    pub fn saturatingSub(delta: usize): SourceOffset {
        return SourceOffset { value: if (_.value >= delta) _.value - delta else 0 };
    }

    /// Compare two `SourceOffset` values.
    pub fn cmp(other: SourceOffset): i8 {
        if (_.value < other.value) return -1;
        if (_.value > other.value) return 1;
        return 0;
    }

    /// Equality comparison.
    pub fn equals(other: SourceOffset): bool {
        return _.value == other.value;
    }
}

/// Span within a `SourceCode` represented as a starting `SourceOffset` and byte length.
pub struct SourceSpan {
    /// The start of the span.
    pub start: SourceOffset,
    /// The total length of the span in bytes.
    pub length: usize,

    /// Create a new `SourceSpan` from a `SourceOffset` and byte length.
    pub static fn new(start: SourceOffset, length: usize): SourceSpan {
        return SourceSpan { start: start, length: length };
    }

    /// Create a new `SourceSpan` from raw `(offset, length)`.
    pub static fn fromTuple(byte_offset: ByteOffset, length: usize): SourceSpan {
        return SourceSpan {
            start: SourceOffset.new(byte_offset),
            length: length,
        };
    }

    /// Create a zero-length point `SourceSpan` at `byte_offset`.
    pub static fn fromOffset(byte_offset: ByteOffset): SourceSpan {
        return SourceSpan {
            start: SourceOffset.new(byte_offset),
            length: 0,
        };
    }

    /// Create a zero-length point `SourceSpan` from a `SourceOffset`.
    pub static fn fromSourceOffset(off: SourceOffset): SourceSpan {
        return SourceSpan {
            start: off,
            length: 0,
        };
    }

    /// Create a `SourceSpan` from a half-open byte range `[range_start, range_end)`.
    pub static fn fromRange(range_start: ByteOffset, range_end: ByteOffset): SourceSpan {
        const span_len: usize = if (range_end >= range_start) range_end - range_start else 0;
        return SourceSpan {
            start: SourceOffset.new(range_start),
            length: span_len,
        };
    }

    /// Create a `SourceSpan` from an inclusive byte range `[range_start, range_end]`.
    pub static fn fromRangeInclusive(range_start: ByteOffset, range_end: ByteOffset): SourceSpan {
        const span_len: usize = if (range_end >= range_start) (range_end - range_start) +| 1 else 0;
        return SourceSpan {
            start: SourceOffset.new(range_start),
            length: span_len,
        };
    }

    /// The absolute offset, in bytes, from the beginning of a `SourceCode`.
    pub fn offset(): usize {
        return _.start.offset();
    }

    /// Total length of the `SourceSpan`, in bytes.
    pub fn len(): usize {
        return _.length;
    }

    /// Exclusive end byte offset (`offset + len`, saturating).
    pub fn end(): usize {
        return _.start.value +| _.length;
    }

    /// Whether this `SourceSpan` has a length of zero.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Returns true if `byte_offset` lies inside `[offset, end)`.
    /// For empty spans, returns true when `byte_offset == offset`.
    pub fn contains(byte_offset: usize): bool {
        const s = _.offset();
        if (_.length == 0) {
            return byte_offset == s;
        }
        return byte_offset >= s && byte_offset < _.end();
    }

    /// Returns true if `other` is completely contained within this span.
    pub fn containsSpan(other: SourceSpan): bool {
        return _.offset() <= other.offset() && other.end() <= _.end();
    }

    /// Returns true if this span and `other` overlap or touch.
    pub fn overlaps(other: SourceSpan): bool {
        const a_start = _.offset();
        const a_end = _.end();
        const b_start = other.offset();
        const b_end = other.end();
        if (_.length == 0 && other.length == 0) {
            return a_start == b_start;
        }
        return a_start <= b_end && b_start <= a_end;
    }

    /// Return the minimal covering `SourceSpan` containing both `self` and `other`.
    pub fn merge(other: SourceSpan): SourceSpan {
        const min_start = if (_.offset() < other.offset()) _.offset() else other.offset();
        const max_end = if (_.end() > other.end()) _.end() else other.end();
        return SourceSpan.fromRange(min_start, max_end);
    }

    /// Return the intersection of `self` and `other`, or `null` if disjoint.
    pub fn intersect(other: SourceSpan): SourceSpan? {
        const max_start = if (_.offset() > other.offset()) _.offset() else other.offset();
        const min_end = if (_.end() < other.end()) _.end() else other.end();
        if (max_start > min_end) return null;
        return SourceSpan.fromRange(max_start, min_end);
    }

    /// Clamp this span to `[0, max_len]`.
    pub fn clampToLen(max_len: usize): SourceSpan {
        const s = if (_.offset() > max_len) max_len else _.offset();
        const e = if (_.end() > max_len) max_len else _.end();
        return SourceSpan.fromRange(s, e);
    }

    /// Shift this span forward by `delta` bytes.
    pub fn shiftRight(delta: usize): SourceSpan {
        return SourceSpan.fromTuple(_.offset() +| delta, _.length);
    }

    /// Compare two spans lexicographically by `(offset, length)`.
    pub fn cmp(other: SourceSpan): i8 {
        if (_.offset() < other.offset()) return -1;
        if (_.offset() > other.offset()) return 1;
        if (_.length < other.length) return -1;
        if (_.length > other.length) return 1;
        return 0;
    }

    /// Equality comparison.
    pub fn equals(other: SourceSpan): bool {
        return _.start.value == other.start.value && _.length == other.length;
    }

    /// Slice `source` corresponding to this span, clamped safely to UTF-8 boundaries.
    pub fn sliceSafe(source: []const u8): []const u8 {
        if (source.len == 0) return source[0..0];
        let s = if (_.offset() > source.len) source.len else _.offset();
        let e = if (_.end() > source.len) source.len else _.end();
        while (s > 0 && !isCharBoundary(source, s)) {
            s -= 1;
        }
        while (e < source.len && !isCharBoundary(source, e)) {
            e += 1;
        }
        if (e < s) e = s;
        return source[s..e];
    }
}

/// A labeled `SourceSpan`, optionally marked as the primary diagnostic span.
pub struct LabeledSpan {
    pub label_text: ([]const u8)?,
    pub span: SourceSpan,
    pub is_primary: bool,

    /// Make a new labeled span from optional label text, byte offset, and length.
    pub static fn new(label_text: ([]const u8)?, byte_offset: ByteOffset, length: usize): LabeledSpan {
        return LabeledSpan {
            label_text: label_text,
            span: SourceSpan.fromTuple(byte_offset, length),
            is_primary: false,
        };
    }

    /// Make a new labeled span using an existing `SourceSpan`.
    pub static fn newWithSpan(label_text: ([]const u8)?, span: SourceSpan): LabeledSpan {
        return LabeledSpan {
            label_text: label_text,
            span: span,
            is_primary: false,
        };
    }

    /// Make a new primary labeled span using an existing `SourceSpan`.
    pub static fn newPrimaryWithSpan(label_text: ([]const u8)?, span: SourceSpan): LabeledSpan {
        return LabeledSpan {
            label_text: label_text,
            span: span,
            is_primary: true,
        };
    }

    /// Make a new primary labeled span from raw offset and length.
    pub static fn newPrimary(label_text: ([]const u8)?, byte_offset: ByteOffset, length: usize): LabeledSpan {
        return LabeledSpan {
            label_text: label_text,
            span: SourceSpan.fromTuple(byte_offset, length),
            is_primary: true,
        };
    }

    /// Make a new label at the specified `SourceSpan`.
    pub static fn at(span: SourceSpan, label_text: []const u8): LabeledSpan {
        return LabeledSpan.newWithSpan(label_text, span);
    }

    /// Make a new label at a half-open byte range `[range_start, range_end)`.
    pub static fn atRange(range_start: ByteOffset, range_end: ByteOffset, label_text: []const u8): LabeledSpan {
        return LabeledSpan.newWithSpan(label_text, SourceSpan.fromRange(range_start, range_end));
    }

    /// Make a new label pointing at a specific zero-length byte offset.
    pub static fn atOffset(byte_offset: ByteOffset, label_text: []const u8): LabeledSpan {
        return LabeledSpan.new(label_text, byte_offset, 0);
    }

    /// Make a new label without text that underlines a specific `SourceSpan`.
    pub static fn underline(span: SourceSpan): LabeledSpan {
        return LabeledSpan.newWithSpan(null, span);
    }

    /// Make a new primary label without text that underlines a specific `SourceSpan`.
    pub static fn underlinePrimary(span: SourceSpan): LabeledSpan {
        return LabeledSpan.newPrimaryWithSpan(null, span);
    }

    /// Change the text of the label in place.
    pub fn setLabel(*_, new_label: ([]const u8)?) {
        _.label_text = new_label;
    }

    /// Return a copy of this `LabeledSpan` with `is_primary` set.
    pub fn withPrimary(primary_flag: bool): LabeledSpan {
        let copy = _.*;
        copy.is_primary = primary_flag;
        return copy;
    }

    /// Gets the optional label string for this `LabeledSpan`.
    pub fn label(): ([]const u8)? {
        return _.label_text;
    }

    /// Returns the inner `SourceSpan`.
    pub fn inner(): SourceSpan {
        return _.span;
    }

    /// Returns the 0-based starting byte offset.
    pub fn offset(): usize {
        return _.span.offset();
    }

    /// Returns the number of bytes this `LabeledSpan` spans.
    pub fn len(): usize {
        return _.span.len();
    }

    /// Returns the exclusive ending byte offset.
    pub fn end(): usize {
        return _.span.end();
    }

    /// True if this `LabeledSpan` is empty (length == 0).
    pub fn isEmpty(): bool {
        return _.span.isEmpty();
    }

    /// True if this `LabeledSpan` is marked as a primary span.
    pub fn primary(): bool {
        return _.is_primary;
    }

    /// Equality comparison.
    pub fn equals(other: LabeledSpan): bool {
        if (!_.span.equals(other.span)) return false;
        if (_.is_primary != other.is_primary) return false;
        if (a := _.label_text) {
            if (b := other.label_text) {
                return std.mem.eql(u8, a, b);
            }
            return false;
        }
        return other.label_text == null;
    }
}

/// Contents of a `SourceCode` covered by a `SourceSpan`.
/// Includes line and column information to optimize highlight calculations.
pub struct MietteSpanContents {
    /// Raw bytes inside the associated span.
    pub raw_data: []const u8,
    /// Span actually covered by this `MietteSpanContents`.
    pub covered_span: SourceSpan,
    /// The 0-indexed line where `raw_data` begins.
    pub start_line: usize,
    /// The 0-indexed column where `raw_data` begins, relative to `start_line`.
    pub start_column: usize,
    /// Total number of lines covered by this snippet.
    pub total_lines: usize,
    /// Optional filename / source name.
    pub source_name: ([]const u8)?,
    /// Optional language identifier for syntax highlighting (e.g. "Rust", "CP", "JSON").
    pub lang: ([]const u8)?,

    /// Make a new `MietteSpanContents` object.
    pub static fn new(
        raw_data: []const u8,
        covered_span: SourceSpan,
        start_line: usize,
        start_column: usize,
        total_lines: usize,
    ): MietteSpanContents {
        return MietteSpanContents {
            raw_data: raw_data,
            covered_span: covered_span,
            start_line: start_line,
            start_column: start_column,
            total_lines: total_lines,
            source_name: null,
            lang: null,
        };
    }

    /// Make a new `MietteSpanContents` object with a filename/source name.
    pub static fn newNamed(
        source_name: []const u8,
        raw_data: []const u8,
        covered_span: SourceSpan,
        start_line: usize,
        start_column: usize,
        total_lines: usize,
    ): MietteSpanContents {
        return MietteSpanContents {
            raw_data: raw_data,
            covered_span: covered_span,
            start_line: start_line,
            start_column: start_column,
            total_lines: total_lines,
            source_name: source_name,
            lang: null,
        };
    }

    /// Return a copy with the syntax highlighting language set.
    pub fn withLanguage(language_name: []const u8): MietteSpanContents {
        let res = _.*;
        res.lang = language_name;
        return res;
    }

    /// Return a copy with the source name set.
    pub fn withName(name_str: []const u8): MietteSpanContents {
        let res = _.*;
        res.source_name = name_str;
        return res;
    }

    /// Reference to the data inside the associated span, in bytes.
    pub fn data(): []const u8 {
        return _.raw_data;
    }

    /// `SourceSpan` representing the span covered by this `SpanContents`.
    pub fn span(): SourceSpan {
        return _.covered_span;
    }

    /// Optional filename/name for the container of this `SpanContents`.
    pub fn name(): ([]const u8)? {
        return _.source_name;
    }

    /// The 0-indexed line in the associated `SourceCode` where the data begins.
    pub fn line(): usize {
        return _.start_line;
    }

    /// The 0-indexed column in the associated `SourceCode` where the data begins.
    pub fn column(): usize {
        return _.start_column;
    }

    /// Total number of lines covered by this `SpanContents`.
    pub fn lineCount(): usize {
        return _.total_lines;
    }

    /// Optional language name for syntax highlighting.
    pub fn language(): ([]const u8)? {
        return _.lang;
    }

    /// Returns true if the underlying byte slice is empty.
    pub fn isEmpty(): bool {
        return _.raw_data.len == 0;
    }

    /// Returns the number of bytes in `raw_data`.
    pub fn byteLen(): usize {
        return _.raw_data.len;
    }
}

/// Alias for `MietteSpanContents` when used as a concrete `SpanContents` value.
pub type SpanContents = MietteSpanContents;

/// Error set returned by fallible `SourceCode` operations.
pub err SourceCodeError {
    OutOfBounds,
    IoError,
    InvalidUtf8,
    OutOfMemory,
}

/// Discriminant for `MietteError`.
pub enum MietteErrorKind {
    /// Wrapper around an I/O failure while reading a `SourceCode`.
    IoError,
    /// Returned when a `SourceSpan` extends beyond the bounds of a `SourceCode`.
    OutOfBounds,
    /// Returned when source bytes are not valid UTF-8.
    InvalidUtf8,
}

/// Rich protocol error type for miette, carrying diagnostic metadata
/// (`code`, `help`, `url`, `message`).
pub struct MietteError {
    pub kind: MietteErrorKind,
    pub detail: ([]const u8)?,

    /// Construct an `OutOfBounds` error.
    pub static fn outOfBounds(): MietteError {
        return MietteError {
            kind: MietteErrorKind.OutOfBounds,
            detail: null,
        };
    }

    /// Construct an `IoError` with a descriptive message.
    pub static fn ioError(msg: []const u8): MietteError {
        return MietteError {
            kind: MietteErrorKind.IoError,
            detail: msg,
        };
    }

    /// Construct an `InvalidUtf8` error.
    pub static fn invalidUtf8(msg: ([]const u8)?): MietteError {
        return MietteError {
            kind: MietteErrorKind.InvalidUtf8,
            detail: msg,
        };
    }

    /// Human-readable display message for this error.
    pub fn message(): []const u8 {
        switch (_.kind) {
            .IoError => {
                if (d := _.detail) return d;
                return "I/O error while reading source code";
            },
            .OutOfBounds => return "The given offset is outside the bounds of its Source",
            .InvalidUtf8 => {
                if (d := _.detail) return d;
                return "Invalid UTF-8 encountered in source code";
            },
        }
    }

    /// Diagnostic error code (e.g. `"miette::span_out_of_bounds"`).
    pub fn code(): []const u8 {
        switch (_.kind) {
            .IoError => return "miette::io_error",
            .OutOfBounds => return "miette::span_out_of_bounds",
            .InvalidUtf8 => return "miette::invalid_utf8",
        }
    }

    /// Optional diagnostic help text.
    pub fn help(): ([]const u8)? {
        switch (_.kind) {
            .IoError => return null,
            .OutOfBounds => return "Double-check your spans. Do you have an off-by-one error?",
            .InvalidUtf8 => return "Ensure the source input is valid UTF-8 encoded text.",
        }
    }

    /// Documentation URL for this error variant.
    pub fn url(): []const u8 {
        switch (_.kind) {
            .IoError => return "https://docs.rs/miette/7.6.0/miette/enum.MietteError.html#variant.IoError",
            .OutOfBounds => return "https://docs.rs/miette/7.6.0/miette/enum.MietteError.html#variant.OutOfBounds",
            .InvalidUtf8 => return "https://docs.rs/miette/7.6.0/miette/enum.MietteError.html",
        }
    }

    /// Default severity for protocol errors (`Severity.Error`).
    pub fn severity(): Severity {
        return Severity.Error;
    }

    /// Convert to `SourceCodeError`.
    pub fn toSourceCodeError(): SourceCodeError {
        switch (_.kind) {
            .IoError => return SourceCodeError.IoError,
            .OutOfBounds => return SourceCodeError.OutOfBounds,
            .InvalidUtf8 => return SourceCodeError.InvalidUtf8,
        }
    }
}

/// Core protocol trait for readable source code snippets.
pub trait SourceCodeTrait {
    fn readSpan(span: SourceSpan, context_lines_before: usize, context_lines_after: usize): MietteSpanContents!;
}

/// Core protocol trait for diagnostic objects.
pub trait Diagnostic {
    fn message(): []const u8;
    fn code(): ([]const u8)?;
    fn severity(): Severity?;
    fn help(): ([]const u8)?;
    fn url(): ([]const u8)?;
}

/// Terminal display column width of a Unicode codepoint (`0`, `1`, or `2`).
/// Handles zero-width control/combining marks and East Asian Wide / CJK / Emoji.
pub fn charDisplayWidth(cp: u32): u8 {
    if (cp == 0 || cp < 0x20 || (cp >= 0x7F && cp < 0xA0)) return 0;
    if ((cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x1AB0 && cp <= 0x1AFF) ||
        (cp >= 0x1DC0 && cp <= 0x1DFF) || (cp >= 0x20D0 && cp <= 0x20FF) ||
        (cp >= 0xFE20 && cp <= 0xFE2F) || (cp >= 0xFE00 && cp <= 0xFE0F) ||
        cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0x2060 || cp == 0xFEFF)
    {
        return 0;
    }
    if (cp >= 0x1100 && (cp <= 0x115F || cp == 0x2329 || cp == 0x232A ||
        (cp >= 0x2E80 && cp <= 0xA4CF && cp != 0x303F) ||
        (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xF900 && cp <= 0xFAFF) ||
        (cp >= 0xFE10 && cp <= 0xFE19) || (cp >= 0xFE30 && cp <= 0xFE6F) ||
        (cp >= 0xFF00 && cp <= 0xFF60) || (cp >= 0xFFE0 && cp <= 0xFFE6) ||
        (cp >= 0x1F300 && cp <= 0x1FAFF) || (cp >= 0x20000 && cp <= 0x3FFFD)))
    {
        return 2;
    }
    return 1;
}
