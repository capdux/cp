// Error types, spans, and line/column diagnostics for `basic-toml`.
// Ported 1:1 from `basic-toml/src/error.rs`, `tokens.rs::Error`, `de.rs::ErrorKind`, and `ser.rs::Error`.

/// A byte span designating `[start, end)` within the TOML input.
pub struct Span {
    /// Start byte offset (inclusive).
    pub start: usize;
    /// End byte offset (exclusive).
    pub end: usize;

    pub static fn init(start: usize, end: usize): Span {
        return Span { start: start, end: end };
    }

    pub static fn empty(): Span {
        return Span { start: 0, end: 0 };
    }

    pub fn len(): usize {
        if (_.end >= _.start) {
            return _.end - _.start;
        }
        return 0;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn eq(other: Span): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// 0-based `(line, col)` location within the TOML input.
pub struct LineCol {
    /// 0-based line number.
    pub line: usize;
    /// 0-based column number (byte/char offset on the line).
    pub col: usize;
    /// True if line/col information is available.
    pub valid: bool;

    pub static fn init(line: usize, col: usize): LineCol {
        return LineCol { line: line, col: col, valid: true };
    }

    pub static fn none(): LineCol {
        return LineCol { line: 0, col: 0, valid: false };
    }

    pub fn isSome(): bool {
        return _.valid;
    }
}

/// Computes the 0-based `(line, col)` for byte offset `pos` in `input`.
pub fn computeLineCol(input: []const u8, pos: usize): LineCol {
    let line: usize = 0;
    let col: usize = 0;
    let i: usize = 0;
    let limit = pos;
    if (limit > input.len) {
        limit = input.len;
    }
    while (i < limit) {
        if (input[i] == '\n') {
            line += 1;
            col = 0;
        } else if (input[i] == '\r') {
            if (i + 1 < limit && input[i + 1] == '\n') {
                i += 1;
            }
            line += 1;
            col = 0;
        } else {
            col += 1;
        }
        i += 1;
    }
    return LineCol.init(line, col);
}

/// Low-level tokenizer error kinds (mirrors `basic_toml::tokens::Error`).
pub enum TokenErrorKind {
    None,
    InvalidCharInString,
    InvalidEscape,
    InvalidHexEscape,
    InvalidEscapeValue,
    NewlineInString,
    Unexpected,
    UnterminatedString,
    NewlineInTableKey,
    MultilineStringKey,
    Wanted,
}

/// Error emitted by `Tokenizer`.
pub struct TokenError {
    pub kind: TokenErrorKind;
    pub at: usize;
    pub bad_char: u32;
    pub expected: string;
    pub found: string;

    pub static fn none(): TokenError {
        return TokenError {
            kind: TokenErrorKind.None,
            at: 0,
            bad_char: 0,
            expected: "",
            found: "",
        };
    }

    pub static fn invalidCharInString(at: usize, ch: u32): TokenError {
        return TokenError {
            kind: TokenErrorKind.InvalidCharInString,
            at: at,
            bad_char: ch,
            expected: "",
            found: "",
        };
    }

    pub static fn invalidEscape(at: usize, ch: u32): TokenError {
        return TokenError {
            kind: TokenErrorKind.InvalidEscape,
            at: at,
            bad_char: ch,
            expected: "",
            found: "",
        };
    }

    pub static fn invalidHexEscape(at: usize, ch: u32): TokenError {
        return TokenError {
            kind: TokenErrorKind.InvalidHexEscape,
            at: at,
            bad_char: ch,
            expected: "",
            found: "",
        };
    }

    pub static fn invalidEscapeValue(at: usize, val: u32): TokenError {
        return TokenError {
            kind: TokenErrorKind.InvalidEscapeValue,
            at: at,
            bad_char: val,
            expected: "",
            found: "",
        };
    }

    pub static fn newlineInString(at: usize): TokenError {
        return TokenError {
            kind: TokenErrorKind.NewlineInString,
            at: at,
            bad_char: '\n' as u32,
            expected: "",
            found: "",
        };
    }

    pub static fn unexpected(at: usize, ch: u32): TokenError {
        return TokenError {
            kind: TokenErrorKind.Unexpected,
            at: at,
            bad_char: ch,
            expected: "",
            found: "",
        };
    }

    pub static fn unterminatedString(at: usize): TokenError {
        return TokenError {
            kind: TokenErrorKind.UnterminatedString,
            at: at,
            bad_char: 0,
            expected: "",
            found: "",
        };
    }

    pub static fn newlineInTableKey(at: usize): TokenError {
        return TokenError {
            kind: TokenErrorKind.NewlineInTableKey,
            at: at,
            bad_char: '\n' as u32,
            expected: "",
            found: "",
        };
    }

    pub static fn multilineStringKey(at: usize): TokenError {
        return TokenError {
            kind: TokenErrorKind.MultilineStringKey,
            at: at,
            bad_char: 0,
            expected: "",
            found: "",
        };
    }

    pub static fn wanted(at: usize, expected: string, found: string): TokenError {
        return TokenError {
            kind: TokenErrorKind.Wanted,
            at: at,
            bad_char: 0,
            expected: expected,
            found: found,
        };
    }

    pub fn isErr(): bool {
        return _.kind != TokenErrorKind.None;
    }
}

/// Deserialization error kinds (mirrors `basic_toml::de::ErrorKind`).
pub enum DeErrorKind {
    None,
    UnexpectedEof,
    InvalidCharInString,
    InvalidEscape,
    InvalidHexEscape,
    InvalidEscapeValue,
    NewlineInString,
    Unexpected,
    UnterminatedString,
    NewlineInTableKey,
    NumberInvalid,
    Wanted,
    DuplicateTable,
    DuplicateKey,
    RedefineAsArray,
    MultilineStringKey,
    Custom,
    ExpectedTuple,
    ExpectedTupleIndex,
    ExpectedEmptyTable,
    DottedKeyInvalidType,
    UnexpectedKeys,
    UnquotedString,
    CapacityExceeded,
}

/// Serialization error kinds (mirrors `basic_toml::ser::Error`).
pub enum SerErrorKind {
    None,
    UnsupportedType,
    KeyNotString,
    ValueAfterTable,
    UnsupportedNone,
    BufferOverflow,
    Custom,
}

/// Top-level error category (mirrors `basic_toml::error::ErrorInner`).
pub enum TomlErrorKind {
    None,
    De,
    Ser,
}

/// Unified error type returned by `fromStr`, `fromSlice`, and `toString`
/// (mirrors `basic_toml::Error`).
pub struct TomlError {
    pub outer: TomlErrorKind;
    pub de_kind: DeErrorKind;
    pub ser_kind: SerErrorKind;
    pub line_col: LineCol;
    pub bad_char: u32;
    pub msg_buf: [128]u8;
    pub msg_len: usize;

    pub static fn none(): TomlError {
        return TomlError {
            outer: TomlErrorKind.None,
            de_kind: DeErrorKind.None,
            ser_kind: SerErrorKind.None,
            line_col: LineCol.none(),
            bad_char: 0,
            msg_buf: [0; 128],
            msg_len: 0,
        };
    }

    pub static fn fromDe(kind: DeErrorKind, lc: LineCol, detail: []const u8): TomlError {
        let e = TomlError {
            outer: TomlErrorKind.De,
            de_kind: kind,
            ser_kind: SerErrorKind.None,
            line_col: lc,
            bad_char: 0,
            msg_buf: [0; 128],
            msg_len: 0,
        };
        let n = detail.len;
        if (n > 128) {
            n = 128;
        }
        let i: usize = 0;
        while (i < n) {
            e.msg_buf[i] = detail[i];
            i += 1;
        }
        e.msg_len = n;
        return e;
    }

    pub static fn fromSer(kind: SerErrorKind, detail: []const u8): TomlError {
        let e = TomlError {
            outer: TomlErrorKind.Ser,
            de_kind: DeErrorKind.None,
            ser_kind: kind,
            line_col: LineCol.none(),
            bad_char: 0,
            msg_buf: [0; 128],
            msg_len: 0,
        };
        let n = detail.len;
        if (n > 128) {
            n = 128;
        }
        let i: usize = 0;
        while (i < n) {
            e.msg_buf[i] = detail[i];
            i += 1;
        }
        e.msg_len = n;
        return e;
    }

    pub static fn fromTokenError(input: []const u8, te: TokenError): TomlError {
        let lc = computeLineCol(input, te.at);
        let dk = DeErrorKind.Unexpected;
        let desc: []const u8 = "unexpected token";
        if (te.kind == TokenErrorKind.InvalidCharInString) {
            dk = DeErrorKind.InvalidCharInString;
            desc = "invalid character in string";
        } else if (te.kind == TokenErrorKind.InvalidEscape) {
            dk = DeErrorKind.InvalidEscape;
            desc = "invalid escape character in string";
        } else if (te.kind == TokenErrorKind.InvalidHexEscape) {
            dk = DeErrorKind.InvalidHexEscape;
            desc = "invalid hex escape character in string";
        } else if (te.kind == TokenErrorKind.InvalidEscapeValue) {
            dk = DeErrorKind.InvalidEscapeValue;
            desc = "invalid unicode scalar value in escape";
        } else if (te.kind == TokenErrorKind.NewlineInString) {
            dk = DeErrorKind.NewlineInString;
            desc = "newline in string found";
        } else if (te.kind == TokenErrorKind.Unexpected) {
            dk = DeErrorKind.Unexpected;
            desc = "unexpected character found";
        } else if (te.kind == TokenErrorKind.UnterminatedString) {
            dk = DeErrorKind.UnterminatedString;
            desc = "unterminated string";
        } else if (te.kind == TokenErrorKind.NewlineInTableKey) {
            dk = DeErrorKind.NewlineInTableKey;
            desc = "newline in table key";
        } else if (te.kind == TokenErrorKind.MultilineStringKey) {
            dk = DeErrorKind.MultilineStringKey;
            desc = "multiline strings are not allowed for key";
        } else if (te.kind == TokenErrorKind.Wanted) {
            dk = DeErrorKind.Wanted;
            desc = "unexpected token";
        }
        let e = TomlError.fromDe(dk, lc, desc);
        e.bad_char = te.bad_char;
        return e;
    }

    /// Returns true if this represents an error.
    pub fn isErr(): bool {
        return _.outer != TomlErrorKind.None;
    }

    /// Produces a 0-based `(line, col)` pair of the position of the error if available.
    pub fn lineCol(): LineCol {
        if (_.outer == TomlErrorKind.De) {
            return _.line_col;
        }
        return LineCol.none();
    }

    /// Returns a human-readable message describing the error.
    pub fn message(): []const u8 {
        if (_.msg_len > 0) {
            return _.msg_buf[0.._.msg_len];
        }
        if (_.outer == TomlErrorKind.Ser) {
            if (_.ser_kind == SerErrorKind.UnsupportedType) {
                return "unsupported type";
            } else if (_.ser_kind == SerErrorKind.KeyNotString) {
                return "map key was not a string";
            } else if (_.ser_kind == SerErrorKind.ValueAfterTable) {
                return "values must be emitted before tables";
            } else if (_.ser_kind == SerErrorKind.UnsupportedNone) {
                return "unsupported None value";
            } else if (_.ser_kind == SerErrorKind.BufferOverflow) {
                return "output buffer overflow";
            }
            return "serialization error";
        }
        if (_.de_kind == DeErrorKind.UnexpectedEof) {
            return "unexpected eof encountered";
        } else if (_.de_kind == DeErrorKind.NumberInvalid) {
            return "invalid number";
        } else if (_.de_kind == DeErrorKind.DuplicateTable) {
            return "redefinition of table";
        } else if (_.de_kind == DeErrorKind.DuplicateKey) {
            return "duplicate key";
        } else if (_.de_kind == DeErrorKind.RedefineAsArray) {
            return "redefinition of table as array";
        } else if (_.de_kind == DeErrorKind.DottedKeyInvalidType) {
            return "dotted key attempted to extend non-table";
        } else if (_.de_kind == DeErrorKind.CapacityExceeded) {
            return "document arena capacity exceeded";
        }
        return "TOML error";
    }
}
