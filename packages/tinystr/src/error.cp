// Source: crates.io/tinystr (https://github.com/unicode-org/icu4x)
// packages/tinystr/src/error.cp
// Error types and diagnostic formatting for TinyAsciiStr parsing (ICU4X tinystr v0.8.3 parity).

/// Status code indicating a successful `TinyAsciiStr` parse or validation.
pub const TINYSTR_OK: i64 = 0;

/// Status code indicating the input exceeded the maximum capacity of the target `TinyAsciiStr`.
pub const TINYSTR_ERR_TOO_LONG: i64 = -1;

/// Status code indicating the input contained a non-ASCII byte (`>= 0x80`).
pub const TINYSTR_ERR_NON_ASCII: i64 = -2;

/// Status code indicating the input contained an embedded or disallowed NUL byte (`0x00`).
pub const TINYSTR_ERR_CONTAINS_NUL: i64 = -3;

/// Trait for formatting `tinystr` errors and values into caller-provided byte buffers.
pub trait TinyStrDisplay {
    /// Writes a human-readable representation into `out` and returns the number of bytes written.
    pub fn displayInto(out: []u8): usize;
}

/// Helper to copy a string literal into an output byte buffer, returning bytes written.
fn copyStrInto(src: string, out: []u8): usize {
    let n = src.len;
    if (out.len < n) {
        n = out.len;
    }
    let i: usize = 0;
    while (i < n) {
        out[i] = src[i];
        i += 1;
    }
    return n;
}

/// Helper to format a `usize` in base-10 into an output byte buffer, returning bytes written.
fn writeUsizeInto(val_in: usize, out: []u8): usize {
    if (out.len == 0) {
        return 0;
    }
    if (val_in == 0) {
        out[0] = '0' as u8;
        return 1;
    }
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = val_in;
    while (v > 0 && n < 24) {
        tmp[n] = (('0' as usize) + (v % 10)) as u8;
        v = v / 10;
        n += 1;
    }
    let written: usize = 0;
    let idx: usize = n;
    while (idx > 0 && written < out.len) {
        idx -= 1;
        out[written] = tmp[idx];
        written += 1;
    }
    return written;
}

/// Discriminant tag for [`ParseError`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseErrorKind {
    /// Input length exceeded the fixed capacity `N`.
    TooLong,
    /// Input contained a disallowed NUL (`0x00`) byte.
    ContainsNull,
    /// Input contained a non-ASCII byte (`>= 0x80`).
    NonAscii,
}

/// Error returned when constructing a [`TinyAsciiStr`] from invalid bytes or a string.
///
/// Mirrors Rust `tinystr::ParseError` (`#[non_exhaustive]`):
/// - `TooLong { max, len }`: found string of larger length `len` when constructing string of length `max`
/// - `ContainsNull`: tinystr types do not support strings with null bytes
/// - `NonAscii`: attempted to construct TinyAsciiStr from a non-ASCII string
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParseError {
    /// The error category.
    pub kind: ParseErrorKind,
    /// Maximum capacity when `kind == ParseErrorKind.TooLong`, else `0`.
    pub max: usize,
    /// Observed input length when `kind == ParseErrorKind.TooLong`, else `0`.
    pub len: usize,

    /// Constructs a `TooLong` error with the expected `max` capacity and observed `len`.
    pub static fn tooLong(max: usize, len: usize): ParseError {
        return ParseError {
            kind: ParseErrorKind.TooLong,
            max: max,
            len: len,
        };
    }

    /// Constructs a `ContainsNull` error.
    pub static fn containsNull(): ParseError {
        return ParseError {
            kind: ParseErrorKind.ContainsNull,
            max: 0,
            len: 0,
        };
    }

    /// Constructs a `NonAscii` error.
    pub static fn nonAscii(): ParseError {
        return ParseError {
            kind: ParseErrorKind.NonAscii,
            max: 0,
            len: 0,
        };
    }

    /// Converts a legacy integer status code (`TINYSTR_ERR_*`) into a `ParseError`.
    pub static fn fromCode(code: i64, max: usize, len: usize): ParseError {
        if (code == TINYSTR_ERR_TOO_LONG) {
            return ParseError.tooLong(max, len);
        }
        if (code == TINYSTR_ERR_CONTAINS_NUL) {
            return ParseError.containsNull();
        }
        return ParseError.nonAscii();
    }

    /// Converts this `ParseError` to its legacy integer status code (`TINYSTR_ERR_*`).
    pub fn toCode(): i64 {
        return match (_.kind) {
            ParseErrorKind.TooLong => TINYSTR_ERR_TOO_LONG,
            ParseErrorKind.ContainsNull => TINYSTR_ERR_CONTAINS_NUL,
            ParseErrorKind.NonAscii => TINYSTR_ERR_NON_ASCII,
        };
    }

    /// Returns `true` if this error is `TooLong`.
    pub fn isTooLong(): bool {
        return _.kind == ParseErrorKind.TooLong;
    }

    /// Returns `true` if this error is `ContainsNull`.
    pub fn isContainsNull(): bool {
        return _.kind == ParseErrorKind.ContainsNull;
    }

    /// Returns `true` if this error is `NonAscii`.
    pub fn isNonAscii(): bool {
        return _.kind == ParseErrorKind.NonAscii;
    }

    /// Returns a static summary message describing the error kind.
    pub fn staticMessage(): string {
        return match (_.kind) {
            ParseErrorKind.TooLong => "found string of larger length when constructing TinyAsciiStr",
            ParseErrorKind.ContainsNull => "tinystr types do not support strings with null bytes",
            ParseErrorKind.NonAscii => "attempted to construct TinyAsciiStr from a non-ASCII string",
        };
    }
}

impl TinyStrDisplay for ParseError {
    /// Formats the `ParseError` in full displaydoc format into `out`.
    pub fn displayInto(out: []u8): usize {
        if (_.kind == ParseErrorKind.ContainsNull) {
            return copyStrInto("tinystr types do not support strings with null bytes", out);
        }
        if (_.kind == ParseErrorKind.NonAscii) {
            return copyStrInto("attempted to construct TinyAsciiStr from a non-ASCII string", out);
        }
        let pos: usize = 0;
        pos += copyStrInto("found string of larger length ", out[pos..]);
        if (pos < out.len) {
            pos += writeUsizeInto(_.len, out[pos..]);
        }
        if (pos < out.len) {
            pos += copyStrInto(" when constructing string of length ", out[pos..]);
        }
        if (pos < out.len) {
            pos += writeUsizeInto(_.max, out[pos..]);
        }
        return pos;
    }
}

/// Error returned by zero-copy `ULE` byte-slice validation (`@cfg(feature = "zerovec")`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UleError {
    /// Byte slice length was not a multiple of the element size `N`.
    InvalidLength,
    /// One or more `N`-byte chunks failed `TinyAsciiStr` validation.
    ParseFailed,
}
