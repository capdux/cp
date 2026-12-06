// Scanner types, tokens, markers, errors, and arena string storage.
// Ported 1:1 from `yaml-rust2@0.13.2/src/scanner.rs` (lines 1-425, 2550-2602).

import { encodeUtf8 } from "./char_traits.cp";

/// Maximum byte capacity for the arena string pool used by Scanner / Parser / YamlDoc.
pub const MAX_STRING_POOL: usize = 65536;

/// Maximum tokens buffered in the scanner lookahead queue.
pub const MAX_TOKEN_QUEUE: usize = 512;

/// Maximum nesting depth for indentation and simple key stacks.
pub const MAX_INDENT_DEPTH: usize = 128;

/// The encoding of the input. Currently, only UTF-8 is supported (`yaml_rust2::scanner::TEncoding`).
pub enum TEncoding: u8 {
    /// UTF-8 encoding.
    Utf8 = 0,
}

/// The style as which the scalar was written in the YAML document (`yaml_rust2::scanner::TScalarStyle`).
pub enum TScalarStyle: u8 {
    /// A YAML plain scalar.
    Plain = 0,
    /// A YAML single quoted scalar.
    SingleQuoted = 1,
    /// A YAML double quoted scalar.
    DoubleQuoted = 2,
    /// A YAML literal block (`|` block).
    Literal = 3,
    /// A YAML folded block (`>` block).
    Folded = 4,
}

/// How trailing newlines in a block scalar should be handled (`yaml_rust2::scanner::Chomping`).
pub enum Chomping: u8 {
    /// Strip all trailing line breaks (`-`).
    Strip = 0,
    /// Keep a single trailing line break (default).
    Clip = 1,
    /// Keep all trailing line breaks (`+`).
    Keep = 2,
}

/// Policy for skipping leading tabs during indentation scanning (`SkipTabs`).
pub enum SkipTabs: u8 {
    /// Do not skip tabs.
    No = 0,
    /// Skip tabs without error.
    Yes = 1,
    /// Skip tabs, reporting whether a tab was encountered.
    Result = 2,
}

/// A location in a YAML document (`yaml_rust2::scanner::Marker`).
pub struct Marker {
    /// The index (in bytes) in the input string.
    pub index: usize,
    /// The line (1-indexed).
    pub line: usize,
    /// The column (0-indexed internally, 1-indexed in display).
    pub col: usize,

    /// Creates a new `Marker`.
    pub static fn new(index: usize, line: usize, col: usize): Marker {
        return Marker { index: index, line: line, col: col };
    }

    /// Creates the default start-of-stream marker `(0, 1, 0)`.
    pub static fn start(): Marker {
        return Marker { index: 0, line: 1, col: 0 };
    }

    /// Return the index (in bytes) of the marker in the source.
    pub fn getIndex(): usize {
        return _.index;
    }

    /// Return the line of the marker in the source (1-indexed).
    pub fn getLine(): usize {
        return _.line;
    }

    /// Return the column of the marker in the source.
    pub fn getCol(): usize {
        return _.col;
    }
}

/// An error that occurred while scanning or parsing YAML (`yaml_rust2::scanner::ScanError`).
pub struct ScanError {
    /// Whether this error is populated.
    pub active: bool,
    /// The position at which the error happened in the source.
    pub mark: Marker,
    /// Human-readable details about the error.
    pub info: string,

    /// Creates an empty (no-error) `ScanError`.
    pub static fn none(): ScanError {
        return ScanError {
            active: false,
            mark: Marker.start(),
            info: "",
        };
    }

    /// Create a new error from a location and an error string (`ScanError::new`).
    pub static fn new(loc: Marker, info: string): ScanError {
        return ScanError {
            active: true,
            mark: loc,
            info: info,
        };
    }

    /// Return the marker pointing to the error in the source (`ScanError::marker`).
    pub fn marker(): Marker {
        return _.mark;
    }

    /// Return the information string describing the error that happened (`ScanError::info`).
    pub fn getInfo(): string {
        return _.info;
    }

    /// Returns `true` if this represents an active error.
    pub fn isActive(): bool {
        return _.active;
    }
}

/// Discriminant for `Token` (`yaml_rust2::scanner::TokenType`).
pub enum TokenTypeKind: u8 {
    /// No token / sentinel.
    None = 0,
    /// The start of the stream (`TokenType::StreamStart`).
    StreamStart = 1,
    /// The end of the stream, EOF (`TokenType::StreamEnd`).
    StreamEnd = 2,
    /// A YAML version directive (`%YAML major.minor`).
    VersionDirective = 3,
    /// A YAML tag directive (`%TAG handle prefix`).
    TagDirective = 4,
    /// The start of a YAML document (`---`).
    DocumentStart = 5,
    /// The end of a YAML document (`...`).
    DocumentEnd = 6,
    /// The start of a block sequence.
    BlockSequenceStart = 7,
    /// The start of a block mapping.
    BlockMappingStart = 8,
    /// End of a block sequence or block mapping.
    BlockEnd = 9,
    /// Start of a flow sequence (`[`).
    FlowSequenceStart = 10,
    /// End of a flow sequence (`]`).
    FlowSequenceEnd = 11,
    /// Start of a flow mapping (`{`).
    FlowMappingStart = 12,
    /// End of a flow mapping (`}`).
    FlowMappingEnd = 13,
    /// An entry in a block sequence (`-`).
    BlockEntry = 14,
    /// An entry in a flow collection (`,`).
    FlowEntry = 15,
    /// A key in a mapping (`?` or implicit simple key).
    Key = 16,
    /// A value in a mapping (`:`).
    Value = 17,
    /// A reference to an anchor (`*name`).
    Alias = 18,
    /// A YAML anchor (`&name`).
    Anchor = 19,
    /// A YAML tag (`!handle suffix`).
    Tag = 20,
    /// A regular YAML scalar (`Scalar(TScalarStyle, String)`).
    Scalar = 21,
}

/// A span referencing a UTF-8 string inside a `StringArena`.
pub struct StringSpan {
    pub start: usize,
    pub len: usize,

    pub static fn empty(): StringSpan {
        return StringSpan { start: 0, len: 0 };
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }
}

/// A scanner token (`yaml_rust2::scanner::Token`).
pub struct Token {
    pub mark: Marker,
    pub kind: TokenTypeKind,
    pub encoding: TEncoding,
    pub style: TScalarStyle,
    /// Primary text payload (scalar value, anchor name, alias name, tag handle, or directive handle).
    pub text: StringSpan,
    /// Secondary text payload (tag suffix or tag directive prefix).
    pub text2: StringSpan,
    /// Major version number for `VersionDirective`.
    pub major: u32,
    /// Minor version number for `VersionDirective`.
    pub minor: u32,

    /// Creates a simple marker-only token (e.g. `DocumentStart`, `BlockEnd`, `Key`, `Value`).
    pub static fn simple(mark: Marker, kind: TokenTypeKind): Token {
        return Token {
            mark: mark,
            kind: kind,
            encoding: TEncoding.Utf8,
            style: TScalarStyle.Plain,
            text: StringSpan.empty(),
            text2: StringSpan.empty(),
            major: 0,
            minor: 0,
        };
    }

    /// Creates a `StreamStart` token.
    pub static fn streamStart(mark: Marker, enc: TEncoding): Token {
        let t = Token.simple(mark, TokenTypeKind.StreamStart);
        t.encoding = enc;
        return t;
    }

    /// Creates a `VersionDirective` token.
    pub static fn versionDirective(mark: Marker, major: u32, minor: u32): Token {
        let t = Token.simple(mark, TokenTypeKind.VersionDirective);
        t.major = major;
        t.minor = minor;
        return t;
    }

    /// Creates a `TagDirective` token.
    pub static fn tagDirective(mark: Marker, handle: StringSpan, prefix: StringSpan): Token {
        let t = Token.simple(mark, TokenTypeKind.TagDirective);
        t.text = handle;
        t.text2 = prefix;
        return t;
    }

    /// Creates an `Anchor` or `Alias` token.
    pub static fn withText(mark: Marker, kind: TokenTypeKind, text: StringSpan): Token {
        let t = Token.simple(mark, kind);
        t.text = text;
        return t;
    }

    /// Creates a `Tag` token (`handle`, `suffix`).
    pub static fn tagToken(mark: Marker, handle: StringSpan, suffix: StringSpan): Token {
        let t = Token.simple(mark, TokenTypeKind.Tag);
        t.text = handle;
        t.text2 = suffix;
        return t;
    }

    /// Creates a `Scalar` token.
    pub static fn scalar(mark: Marker, style: TScalarStyle, text: StringSpan): Token {
        let t = Token.simple(mark, TokenTypeKind.Scalar);
        t.style = style;
        t.text = text;
        return t;
    }
}

/// A scalar or node that may correspond to a simple key (`SimpleKey` in `scanner.rs`).
pub struct SimpleKey {
    pub possible: bool,
    pub required: bool,
    pub token_number: usize,
    pub mark: Marker,

    pub static fn new(mark: Marker): SimpleKey {
        return SimpleKey {
            possible: false,
            required: false,
            token_number: 0,
            mark: mark,
        };
    }
}

/// An indentation stack entry (`Indent` in `scanner.rs`).
pub struct Indent {
    /// Column indentation level (`-1` for root).
    pub indent: i64,
    /// Whether this indent expects a block end when unwound.
    pub needs_block_end: bool,

    pub static fn new(indent: i64, needs_block_end: bool): Indent {
        return Indent {
            indent: indent,
            needs_block_end: needs_block_end,
        };
    }
}

/// Zero-GC arena byte buffer for storing scanned strings, tags, anchors, and emitted YAML.
pub struct StringArena {
    pub buf: [MAX_STRING_POOL]u8,
    pub len: usize,
    pub overflow: bool,

    pub static fn new(): StringArena {
        return StringArena {
            buf: [0; MAX_STRING_POOL],
            len: 0,
            overflow: false,
        };
    }

    /// Starts a new string span at the current end of the arena.
    pub fn beginSpan(): usize {
        return _.len;
    }

    /// Finishes a string span started at `start`.
    pub fn endSpan(start: usize): StringSpan {
        if (_.len >= start) {
            return StringSpan { start: start, len: _.len - start };
        }
        return StringSpan.empty();
    }

    /// Appends a single byte to the arena.
    pub fn pushByte(*_, b: u8) {
        if (_.len < MAX_STRING_POOL) {
            _.buf[_.len] = b;
            _.len += 1;
        } else {
            _.overflow = true;
        }
    }

    /// Appends a UTF-8 encoded Unicode scalar value to the arena.
    pub fn pushChar(*_, cp: u32) {
        const enc = encodeUtf8(cp);
        let i: usize = 0;
        while (i < enc.len) {
            _.pushByte(enc.bytes[i]);
            i += 1;
        }
    }

    /// Appends a byte slice to the arena and returns its `StringSpan`.
    pub fn pushSlice(*_, s: []const u8): StringSpan {
        const start = _.len;
        let i: usize = 0;
        while (i < s.len) {
            _.pushByte(s[i]);
            i += 1;
        }
        return StringSpan { start: start, len: _.len - start };
    }

    /// Appends a byte slice without returning a span.
    pub fn appendSlice(*_, s: []const u8) {
        let i: usize = 0;
        while (i < s.len) {
            _.pushByte(s[i]);
            i += 1;
        }
    }

    /// Returns a read-only slice view of a `StringSpan`.
    pub fn getSpan(span: StringSpan): []const u8 {
        if (span.start + span.len > _.len) {
            return _.buf[0..0];
        }
        return _.buf[span.start..(span.start + span.len)];
    }

    /// Truncates the arena back to `new_len` (used to trim trailing whitespace in scalars).
    pub fn truncate(*_, new_len: usize) {
        if (new_len <= _.len) {
            _.len = new_len;
        }
    }
}
