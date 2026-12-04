// Source: crates.io/regex (https://github.com/rust-lang/regex)
// Error types and formatting traits for the `regex` crate (1:1 port of `src/error.rs`).

const FEATURE_STD: bool = true;

/// Discriminant tag for [`Error`] variants.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ErrorKind {
    /// A regular expression syntax error.
    Syntax,
    /// The compiled program exceeded the configured size limit.
    CompiledTooBig,
}

/// An error that occurred during parsing or compiling a regular expression.
///
/// Mirrors Rust `regex::Error` (`#[non_exhaustive]`).
@[Clone, PartialEq, Eq, Debug]
pub struct RegexError {
    /// Variant discriminant (`Syntax` or `CompiledTooBig`).
    pub kind: ErrorKind,
    /// Human-readable syntax error description (when `kind == ErrorKind.Syntax`).
    pub syntax_msg: string,
    /// The size limit in bytes that was exceeded (when `kind == ErrorKind.CompiledTooBig`).
    pub compiled_limit: usize,

    /// Constructs a [`ErrorKind.Syntax`] error with the given message.
    pub static fn syntax(msg: string): RegexError {
        return RegexError {
            kind: ErrorKind.Syntax,
            syntax_msg: msg,
            compiled_limit: 0,
        };
    }

    /// Constructs a [`ErrorKind.CompiledTooBig`] error with the given byte limit.
    ///
    /// The argument is the size limit imposed by [`RegexBuilder.sizeLimit`].
    /// Even when not configured explicitly, it defaults to a reasonable limit.
    ///
    /// Exceeding this limit does *not* mean the regex is too big to *work*,
    /// but rather that the regex is big enough that it may wind up being
    /// surprisingly slow when used in a search.
    pub static fn compiledTooBig(limit: usize): RegexError {
        return RegexError {
            kind: ErrorKind.CompiledTooBig,
            syntax_msg: "",
            compiled_limit: limit,
        };
    }

    /// Converts an internal meta/compiler build error into a public [`RegexError`].
    ///
    /// Mirrors `Error::from_meta_build_error` in Rust `regex/src/error.rs`.
    pub static fn fromMetaBuildError(size_limit: usize?, syntax_msg: string?): RegexError {
        if (lim := size_limit) {
            return RegexError.compiledTooBig(lim);
        }
        if (msg := syntax_msg) {
            return RegexError.syntax(msg);
        }
        return RegexError.syntax("regular expression build error");
    }

    /// Returns `true` if this error is a syntax error.
    pub fn isSyntax(): bool {
        return _.kind == ErrorKind.Syntax;
    }

    /// Returns `true` if this error is a `CompiledTooBig` error.
    pub fn isCompiledTooBig(): bool {
        return _.kind == ErrorKind.CompiledTooBig;
    }

    /// Returns the size limit in bytes if this is a `CompiledTooBig` error,
    /// or `null` otherwise.
    pub fn sizeLimit(): usize? {
        if (_.kind == ErrorKind.CompiledTooBig) {
            return _.compiled_limit;
        }
        return null;
    }

    /// Returns the underlying syntax message if this is a `Syntax` error,
    /// or `"compiled program too big"` for `CompiledTooBig`.
    pub fn message(): string {
        if (_.kind == ErrorKind.Syntax) {
            return _.syntax_msg;
        }
        return "compiled program too big";
    }

    /// Returns a short description of this error (`std::error::Error::description`).
    @cfg(FEATURE_STD)
    pub fn description(): string {
        return _.message();
    }

    /// Formats this error into `buf` using `core::fmt::Display` formatting.
    /// Returns the number of bytes written.
    pub fn fmtDisplay(buf: []u8): usize {
        if (_.kind == ErrorKind.Syntax) {
            return writeBytesToBuf(buf, 0, _.syntax_msg);
        }
        let pos: usize = 0;
        pos = writeBytesToBuf(buf, pos, "Compiled regex exceeds size limit of ");
        pos = writeUsizeToBuf(buf, pos, _.compiled_limit);
        pos = writeBytesToBuf(buf, pos, " bytes.");
        return pos;
    }

    /// Formats this error into `buf` using `core::fmt::Debug` formatting.
    ///
    /// For `Syntax` errors, mirrors Rust `regex::Error`'s pretty multi-line
    /// tilde-delimited diagnostic banner (`~~~...~~~`).
    pub fn fmtDebug(buf: []u8): usize {
        let pos: usize = 0;
        if (_.kind == ErrorKind.Syntax) {
            pos = writeBytesToBuf(buf, pos, "Syntax(\n");
            let i: usize = 0;
            while (i < 79) {
                pos = writeByteToBuf(buf, pos, '~');
                i = i + 1;
            }
            pos = writeByteToBuf(buf, pos, '\n');
            pos = writeBytesToBuf(buf, pos, _.syntax_msg);
            pos = writeByteToBuf(buf, pos, '\n');
            let j: usize = 0;
            while (j < 79) {
                pos = writeByteToBuf(buf, pos, '~');
                j = j + 1;
            }
            pos = writeBytesToBuf(buf, pos, "\n)");
            return pos;
        }
        pos = writeBytesToBuf(buf, pos, "CompiledTooBig(");
        pos = writeUsizeToBuf(buf, pos, _.compiled_limit);
        pos = writeByteToBuf(buf, pos, ')');
        return pos;
    }

    /// Checks structural equality between two [`RegexError`] values.
    pub fn equals(other: RegexError): bool {
        if (_.kind != other.kind) {
            return false;
        }
        if (_.kind == ErrorKind.CompiledTooBig) {
            return _.compiled_limit == other.compiled_limit;
        }
        return strEquals(_.syntax_msg, other.syntax_msg);
    }
}

/// Standard error contract mirroring `std::error::Error`.
@cfg(FEATURE_STD)
pub trait StdError {
    /// Returns a short description of the error.
    fn description(): string;
}

/// Human-readable formatting contract mirroring `core::fmt::Display`.
pub trait DisplayFmt {
    /// Writes the formatted representation into `buf`, returning bytes written.
    fn fmtDisplay(buf: []u8): usize;
}

/// Developer-facing formatting contract mirroring `core::fmt::Debug`.
pub trait DebugFmt {
    /// Writes the debug representation into `buf`, returning bytes written.
    fn fmtDebug(buf: []u8): usize;
}

/// Official Rust `regex::Error` alias.
pub type Error = RegexError;

@cfg(FEATURE_STD)
impl StdError for RegexError {
    fn description(): string {
        return _.message();
    }
}

impl DisplayFmt for RegexError {
    fn fmtDisplay(buf: []u8): usize {
        return _.fmtDisplay(buf);
    }
}

impl DebugFmt for RegexError {
    fn fmtDebug(buf: []u8): usize {
        return _.fmtDebug(buf);
    }
}

/// Result union type returned by fallible regex compilation APIs.
///
/// CP equivalent of `Result<T, regex::Error>`.
@[Clone, Debug]
pub struct RegexResult<T> {
    /// `true` when compilation succeeded and `value` is valid.
    pub ok: bool,
    /// Compiled value when `ok == true`.
    pub value: T,
    /// Compilation error when `ok == false`.
    pub err: RegexError,

    /// Returns `true` if the result is `Ok`.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if the result is `Err`.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Returns the error if this result is `Err`, or `null` if `Ok`.
    pub fn getErr(): RegexError? {
        if (!_.ok) {
            return _.err;
        }
        return null;
    }

    /// Returns the value if `Ok`, or `null` if `Err`.
    pub fn unwrapOrNull(): T? {
        if (_.ok) {
            return _.value;
        }
        return null;
    }
}

/// Internal byte-slice copy helper writing into `buf[pos..]`.
pub fn writeBytesToBuf(buf: []u8, pos: usize, src: []const u8): usize {
    let cur: usize = pos;
    let i: usize = 0;
    while (i < src.len && cur < buf.len) {
        buf[cur] = src[i];
        cur = cur + 1;
        i = i + 1;
    }
    return cur;
}

/// Internal single-byte append helper writing into `buf[pos..]`.
pub fn writeByteToBuf(buf: []u8, pos: usize, b: u8): usize {
    if (pos < buf.len) {
        buf[pos] = b;
        return pos + 1;
    }
    return pos;
}

/// Internal decimal `usize` formatter writing into `buf[pos..]`.
pub fn writeUsizeToBuf(buf: []u8, pos: usize, val: usize): usize {
    let tmp: [32]u8 = [0; 32];
    let n: usize = 0;
    let v: usize = val;
    if (v == 0) {
        return writeByteToBuf(buf, pos, '0');
    }
    while (v > 0 && n < 32) {
        tmp[n] = ('0' as u8) + ((v % 10) as u8);
        v = v / 10;
        n = n + 1;
    }
    let cur: usize = pos;
    while (n > 0) {
        n = n - 1;
        cur = writeByteToBuf(buf, cur, tmp[n]);
    }
    return cur;
}

/// Internal byte-wise string equality helper.
pub fn strEquals(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i = i + 1;
    }
    return true;
}
