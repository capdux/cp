// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_parser::source` (`Source`, `Raw`, `SourceSpan`, `SourceIndex`, `Encoding`, `LineIndex`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlSpan, SpanLineCol } from "./spanned.cp";

/// Compile-time feature gate for `toml_parser` source abstractions.
const FEATURE_TOML_PARSER_SOURCE: bool = true;

/// UTF-8 Byte Order Mark (`\u{FEFF}`).
pub const UTF8_BOM: [3]u8 = [0xEF, 0xBB, 0xBF];

/// Sealed marker trait mirroring `toml_parser::source::sealed::Sealed`.
pub trait SourceIndexSealed {
    /// Returns a tag identifying the index implementation.
    fn sealedIndexTag(): u8;
}

/// Trait for index types that can slice a `Source` (`toml_parser::source::SourceIndex`).
pub trait SourceIndex {
    /// Extracts a `Raw` slice from `source` at this index, or `null` if out of bounds.
    fn getRaw(source: Source): Raw?;

    /// Returns the byte start offset of this index.
    fn indexStart(): usize;

    /// Returns the byte end offset of this index.
    fn indexEnd(): usize;
}

/// String/key encoding classification mirroring `toml_parser::decoder::Encoding`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Encoding: u8 {
    /// Single-line literal string (`'...'`).
    LiteralString = 0,
    /// Multi-line literal string (`'''...'''`).
    MlLiteralString = 1,
    /// Single-line basic string (`"..."`).
    BasicString = 2,
    /// Multi-line basic string (`"""..."""`).
    MlBasicString = 3,

    /// Returns a human-readable description of this encoding.
    pub fn description(): []const u8 {
        switch (_) {
            .LiteralString => return "literal string",
            .MlLiteralString => return "multi-line literal string",
            .BasicString => return "basic string",
            .MlBasicString => return "multi-line basic string",
        }
    }

    /// Returns `true` if this encoding is a multi-line string (`'''` or `"""`).
    pub fn isMultiline(): bool {
        return _ == .MlLiteralString or _ == .MlBasicString;
    }

    /// Returns `true` if this encoding is a literal string (`'` or `'''`).
    pub fn isLiteral(): bool {
        return _ == .LiteralString or _ == .MlLiteralString;
    }

    /// Returns `true` if this encoding is a basic string (`"` or `"""`).
    pub fn isBasic(): bool {
        return _ == .BasicString or _ == .MlBasicString;
    }
}

/// Byte span within a `Source` mirroring `toml_parser::Span`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SourceSpan {
    /// Inclusive start byte offset.
    pub start: usize = 0,
    /// Exclusive end byte offset.
    pub end: usize = 0,

    /// Constructs a new `SourceSpan`.
    pub static fn new(start: usize, end: usize): SourceSpan {
        return SourceSpan{ start: start, end: end };
    }

    /// Constructs a `SourceSpan` from a `TomlSpan`.
    pub static fn fromTomlSpan(s: TomlSpan): SourceSpan {
        return SourceSpan{ start: s.start, end: s.end };
    }

    /// Converts this `SourceSpan` to a `TomlSpan`.
    pub fn toTomlSpan(): TomlSpan {
        return TomlSpan.new(_.start, _.end);
    }

    /// Constructs an empty span before `other.start`.
    pub fn before(): SourceSpan {
        return SourceSpan.new(_.start, _.start);
    }

    /// Constructs an empty span after `other.end`.
    pub fn after(): SourceSpan {
        return SourceSpan.new(_.end, _.end);
    }

    /// Returns the length in bytes.
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    /// Returns the smallest span encompassing both `self` and `other`.
    pub fn append(other: SourceSpan): SourceSpan {
        let s = if (_.start < other.start) { _.start } else { other.start };
        let e = if (_.end > other.end) { _.end } else { other.end };
        return SourceSpan.new(s, e);
    }

    /// Returns `true` if `self` and `other` have equal `start` and `end`.
    pub fn eql(other: SourceSpan): bool {
        return _.start == other.start and _.end == other.end;
    }
}

impl SourceIndexSealed for SourceSpan {
    pub fn sealedIndexTag(): u8 {
        return 1;
    }
}

impl SourceIndex for SourceSpan {
    pub fn getRaw(source: Source): Raw? {
        return source.getSpan(_);
    }

    pub fn indexStart(): usize {
        return _.start;
    }

    pub fn indexEnd(): usize {
        return _.end;
    }
}

/// Raw slice of a `Source` paired with its optional `Encoding` (`toml_parser::Raw`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Raw {
    /// Raw UTF-8 bytes from the source document.
    pub raw: []const u8 = "",
    /// Encoding if this raw slice represents a quoted string token.
    pub encoding: Encoding? = null,

    /// Constructs a `Raw` slice from `raw` and optional `encoding`.
    pub static fn new(raw: []const u8, encoding: Encoding?): Raw {
        return Raw{ raw: raw, encoding: encoding };
    }

    /// Constructs an unquoted `Raw` slice.
    pub static fn unquoted(raw: []const u8): Raw {
        return Raw{ raw: raw, encoding: null };
    }

    /// Returns the underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.raw;
    }

    /// Returns the underlying UTF-8 string slice.
    pub fn asStr(): []const u8 {
        return _.raw;
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return _.raw.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    /// Returns the optional string encoding.
    pub fn getEncoding(): Encoding? {
        return _.encoding;
    }
}

/// Immutable view over a TOML source document (`toml_parser::Source`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Source {
    /// Full UTF-8 source text.
    pub input: []const u8 = "",

    /// Creates a new `Source` wrapping `input`.
    pub static fn new(input: []const u8): Source {
        return Source{ input: input };
    }

    /// Returns the underlying UTF-8 input slice.
    pub fn inputStr(): []const u8 {
        return _.input;
    }

    /// Returns the total byte length.
    pub fn len(): usize {
        return _.input.len;
    }

    /// Returns `true` if the source is empty.
    pub fn isEmpty(): bool {
        return _.input.len == 0;
    }

    /// Returns `true` if the source begins with a UTF-8 BOM (`0xEF 0xBB 0xBF`).
    pub fn hasBom(): bool {
        return _.input.len >= 3 and _.input[0] == 0xEF and _.input[1] == 0xBB and _.input[2] == 0xBF;
    }

    /// Returns a `Source` with any leading UTF-8 BOM stripped.
    pub fn stripBom(): Source {
        if (_.hasBom()) {
            return Source.new(_.input[3.._.input.len]);
        }
        return _;
    }

    /// Extracts a `Raw` slice for `span`, returning `null` if out of bounds.
    pub fn getSpan(span: SourceSpan): Raw? {
        if (span.start > span.end or span.end > _.input.len) {
            return null;
        }
        return Raw.unquoted(_.input[span.start..span.end]);
    }

    /// Extracts a `Raw` slice with an explicit `Encoding`, returning `null` if out of bounds.
    pub fn getEncoded(span: SourceSpan, encoding: Encoding?): Raw? {
        if (span.start > span.end or span.end > _.input.len) {
            return null;
        }
        return Raw.new(_.input[span.start..span.end], encoding);
    }

    /// Returns the byte at `offset`, or `null` if out of bounds.
    pub fn byteAt(offset: usize): u8? {
        if (offset >= _.input.len) {
            return null;
        }
        return _.input[offset];
    }

    /// Computes 1-based `(line, column)` coordinates for `byte_offset`.
    pub fn lineCol(byte_offset: usize): SpanLineCol {
        return SpanLineCol.fromOffset(_.input, byte_offset);
    }

    /// Extracts the full text of the line containing `byte_offset` (excluding line terminators).
    pub fn lineText(byte_offset: usize): []const u8 {
        let lc = _.lineCol(byte_offset);
        return _.input[lc.line_start..lc.line_end];
    }

    /// Validates that the entire source buffer is valid UTF-8.
    pub fn isValidUtf8(): bool {
        return std.unicode.utf8ValidateSlice(_.input);
    }
}

/// Precomputed line-start byte offset index for O(log N) line/column lookups on large TOML files.
pub struct LineIndex {
    /// Allocator owning `line_starts`.
    pub allocator: std.mem.Allocator,
    /// Sorted byte offsets of the beginning of each line (`line_starts[0] == 0`).
    pub line_starts: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    /// Builds a `LineIndex` by scanning `input` for `\n` newlines.
    pub static fn build(allocator: std.mem.Allocator, input: []const u8): !LineIndex {
        let starts = ManagedVec<usize>.init(allocator);
        errdefer starts.deinit();
        starts.push(0 as usize) catch return error.OutOfMemory;
        let i: usize = 0;
        while (i < input.len) {
            if (input[i] == '\n') {
                starts.push(i + 1) catch return error.OutOfMemory;
            }
            i += 1;
        }
        return LineIndex{
            allocator: allocator,
            line_starts: starts,
        };
    }

    /// Frees the internal line-start table.
    pub fn deinit(*_) {
        _.line_starts.deinit();
    }

    /// Returns the total number of lines indexed.
    pub fn lineCount(): usize {
        return _.line_starts.items.len;
    }

    /// Resolves a 0-based byte offset to 1-based `(line, column)` via binary search.
    pub fn resolve(input: []const u8, byte_offset: usize): SpanLineCol {
        let clamped = if (byte_offset > input.len) { input.len } else { byte_offset };
        let starts = _.line_starts.items;
        if (starts.len == 0) {
            return SpanLineCol.fromOffset(input, clamped);
        }
        let lo: usize = 0;
        let hi: usize = starts.len;
        while (lo + 1 < hi) {
            let mid = lo + ((hi - lo) / 2);
            if (starts[mid] <= clamped) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        let line_start = starts[lo];
        let line_end = if (lo + 1 < starts.len) { starts[lo + 1] } else { input.len };
        if (line_end > line_start and input[line_end - 1] == '\n') {
            line_end -= 1;
        }
        if (line_end > line_start and input[line_end - 1] == '\r') {
            line_end -= 1;
        }
        return SpanLineCol{
            line: lo + 1,
            column: (clamped - line_start) + 1,
            line_start: line_start,
            line_end: line_end,
        };
    }
}
