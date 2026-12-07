// Git ANSI-C style quoting and unquoting (`gix_quote::ansi_c`).
// 1:1 port of `gix-quote/src/ansi_c.rs`.

import { Vec } from "cap:collections";

/// Cow-like byte buffer result returned by `ansi_c.quote` and `ansi_c.undo`.
///
/// When `is_owned == false`, `borrowed` holds a zero-copy view of the input slice.
/// When `is_owned == true`, `owned` holds the freshly allocated byte vector.
pub struct QuoteCow {
    pub is_owned: bool;
    pub borrowed: []const u8;
    pub owned: Vec<u8>;

    /// Create a borrowed `QuoteCow` without allocating.
    pub static fn fromBorrowed(slice: []const u8): QuoteCow {
        return QuoteCow {
            is_owned: false,
            borrowed: slice,
            owned: Vec.new(),
        };
    }

    /// Create an owned `QuoteCow` from an allocated `Vec<u8>`.
    pub static fn fromOwned(buf: Vec<u8>): QuoteCow {
        return QuoteCow {
            is_owned: true,
            borrowed: "",
            owned: buf,
        };
    }

    /// Return the underlying byte slice regardless of ownership.
    pub fn asSlice(): []const u8 {
        if (_.is_owned) {
            return _.owned.asSlice();
        }
        return _.borrowed;
    }

    /// Return true if this value is borrowed (zero-copy).
    pub fn isBorrowed(): bool {
        return !_.is_owned;
    }

    /// Return true if this value is owned (allocated).
    pub fn isOwned(): bool {
        return _.is_owned;
    }

    /// Release owned memory if any.
    pub fn deinit(*_) {
        _.owned.deinit();
    }
}

/// Error kind returned by `ansi_c.undo`.
pub enum UndoErrorKind {
    None,
    /// Input started with `"` but had length < 2.
    InputTooShort,
    /// Unexpected end of input after backslash or inside octal escape.
    UnexpectedEndOfInput,
    /// Invalid 3-digit octal escape value (overflows u8 or non-octal digit).
    InvalidOctalEscape,
    /// Unknown escape character following `\`.
    InvalidEscapedValue,
    /// Missing closing `"` in quoted string.
    MissingClosingQuote,
}

/// Validation error returned when `ansi_c.undo` fails, including the offending input slice
/// as metadata (mirroring `gix_error::validation(...).with_input(...)`).
pub struct UndoError {
    pub kind: UndoErrorKind;
    pub message: string;
    pub input: []const u8;
    pub invalid_byte: u8;

    pub static fn none(): UndoError {
        return UndoError {
            kind: UndoErrorKind.None,
            message: "",
            input: "",
            invalid_byte: 0,
        };
    }

    pub static fn create(kind: UndoErrorKind, message: string, input: []const u8, invalid_byte: u8): UndoError {
        return UndoError {
            kind: kind,
            message: message,
            input: input,
            invalid_byte: invalid_byte,
        };
    }
}

/// Result of `ansi_c.undo(input)`: on success holds `(value, consumed)`; on error holds `err`.
pub struct UndoResult {
    pub ok: bool;
    pub value: QuoteCow;
    pub consumed: usize;
    pub err: UndoError;

    pub static fn fromOk(value: QuoteCow, consumed: usize): UndoResult {
        return UndoResult {
            ok: true,
            value: value,
            consumed: consumed,
            err: UndoError.none(),
        };
    }

    pub static fn fromErr(err: UndoError): UndoResult {
        return UndoResult {
            ok: false,
            value: QuoteCow.fromBorrowed(""),
            consumed: 0,
            err: err,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }

    pub fn deinit(*_) {
        _.value.deinit();
    }
}

/// Push a byte slice onto `out`.
fn appendBytes(out: *Vec<u8>, bytes: []const u8) {
    let i: usize = 0;
    while (i < bytes.len) {
        out.push(bytes[i]);
        i += 1;
    }
}

/// Find the first index in `haystack` containing `"` or `\`.
fn findQuoteOrBackslash(haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) {
        const b = haystack[i];
        if (b == '"' || b == '\\') {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Parse a 3-digit octal byte `buf[0..3]` into `u8`, returning `null` if any digit is not
/// in `'0'..'7'` or if the resulting value exceeds `255`.
fn parseOctalByte(d0: u8, d1: u8, d2: u8): u8? {
    if (d0 < '0' || d0 > '7' || d1 < '0' || d1 > '7' || d2 < '0' || d2 > '7') {
        return null;
    }
    const v0: u16 = @as(u16, d0 - '0');
    const v1: u16 = @as(u16, d1 - '0');
    const v2: u16 = @as(u16, d2 - '0');
    const total: u16 = (v0 * 64) + (v1 * 8) + v2;
    if (total > 255) {
        return null;
    }
    return @as(u8, @intCast(total));
}

/// Quote `input` using Git's C-style quotation rules.
///
/// Printable ASCII is returned unchanged (borrowed) if no quotation is necessary.
/// Otherwise the result is surrounded by double quotes, common control bytes use their named
/// escape (`\a`, `\b`, `\t`, `\n`, `\v`, `\f`, `\r`, `\"`, `\\`), and all remaining
/// non-printable or non-ASCII bytes use three-digit octal escapes.
pub fn quote(input: []const u8): QuoteCow {
    let allSafe = true;
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (!(b >= ' ' && b <= '~' && b != '"' && b != '\\')) {
            allSafe = false;
            break;
        }
        i += 1;
    }
    if (allSafe) {
        return QuoteCow.fromBorrowed(input);
    }

    let out: Vec<u8> = Vec.new();
    out.push('"');
    let j: usize = 0;
    while (j < input.len) {
        const b = input[j];
        if (b == 7) {
            appendBytes(&out, "\\a");
        } else if (b == 8) {
            appendBytes(&out, "\\b");
        } else if (b == '\t') {
            appendBytes(&out, "\\t");
        } else if (b == '\n') {
            appendBytes(&out, "\\n");
        } else if (b == 11) {
            appendBytes(&out, "\\v");
        } else if (b == 12) {
            appendBytes(&out, "\\f");
        } else if (b == '\r') {
            appendBytes(&out, "\\r");
        } else if (b == '"') {
            appendBytes(&out, "\\\"");
        } else if (b == '\\') {
            appendBytes(&out, "\\\\");
        } else if (b >= ' ' && b <= '~') {
            out.push(b);
        } else {
            out.push('\\');
            out.push('0' + ((b >> 6) & 0x03));
            out.push('0' + ((b >> 3) & 0x07));
            out.push('0' + (b & 0x07));
        }
        j += 1;
    }
    out.push('"');
    return QuoteCow.fromOwned(out);
}

/// Unquote the given ansi-c quoted `input` string, returning it and all of the consumed bytes.
///
/// The `input` is returned unaltered if it doesn't start with a `"` character to indicate
/// quotation, otherwise a new unquoted string will always be allocated.
/// The amount of consumed bytes allows passing strings that start with a quote and skipping
/// all quoted text for additional processing.
///
/// A quote that is never closed is an error.
/// Errors include the original or remaining `input` bytes as metadata.
pub fn undo(input: []const u8): UndoResult {
    if (input.len == 0 || input[0] != '"') {
        return UndoResult.fromOk(QuoteCow.fromBorrowed(input), input.len);
    }
    if (input.len < 2) {
        return UndoResult.fromErr(UndoError.create(
            UndoErrorKind.InputTooShort,
            "Input must be surrounded by double quotes",
            input,
            0,
        ));
    }

    const original = input;
    let remaining = input[1..];
    let consumed: usize = 1;
    let out: Vec<u8> = Vec.new();

    while (true) {
        const posOpt = findQuoteOrBackslash(remaining);
        if (position := posOpt) {
            appendBytes(&out, remaining[0..position]);
            consumed += position + 1;
            const ch = remaining[position];
            if (ch == '"') {
                break;
            } else if (ch == '\\') {
                if (position + 1 >= remaining.len) {
                    out.deinit();
                    return UndoResult.fromErr(UndoError.create(
                        UndoErrorKind.UnexpectedEndOfInput,
                        "Unexpected end of input",
                        remaining,
                        0,
                    ));
                }
                remaining = remaining[(position + 1)..];
                if (remaining.len == 0) {
                    out.deinit();
                    return UndoResult.fromErr(UndoError.create(
                        UndoErrorKind.UnexpectedEndOfInput,
                        "Unexpected end of input",
                        remaining,
                        0,
                    ));
                }
                const next = remaining[0];
                remaining = remaining[1..];
                consumed += 1;

                if (next == 'n') {
                    out.push('\n');
                } else if (next == 'r') {
                    out.push('\r');
                } else if (next == 't') {
                    out.push('\t');
                } else if (next == 'a') {
                    out.push(7);
                } else if (next == 'b') {
                    out.push(8);
                } else if (next == 'v') {
                    out.push(0x0b);
                } else if (next == 'f') {
                    out.push(0x0c);
                } else if (next == '"') {
                    out.push('"');
                } else if (next == '\\') {
                    out.push('\\');
                } else if (next == '0' || next == '1' || next == '2' || next == '3') {
                    if (remaining.len < 2) {
                        out.deinit();
                        return UndoResult.fromErr(UndoError.create(
                            UndoErrorKind.UnexpectedEndOfInput,
                            "Unexpected end of input when fetching two more octal bytes",
                            remaining,
                            0,
                        ));
                    }
                    const octOpt = parseOctalByte(next, remaining[0], remaining[1]);
                    if (byteVal := octOpt) {
                        out.push(byteVal);
                        remaining = remaining[2..];
                        consumed += 2;
                    } else {
                        out.deinit();
                        return UndoResult.fromErr(UndoError.create(
                            UndoErrorKind.InvalidOctalEscape,
                            "Invalid octal escape value",
                            original,
                            next,
                        ));
                    }
                } else {
                    out.deinit();
                    return UndoResult.fromErr(UndoError.create(
                        UndoErrorKind.InvalidEscapedValue,
                        "Invalid escaped value",
                        original,
                        next,
                    ));
                }
            }
        } else {
            out.deinit();
            return UndoResult.fromErr(UndoError.create(
                UndoErrorKind.MissingClosingQuote,
                "Missing closing quote in quoted string",
                original,
                0,
            ));
        }
    }

    return UndoResult.fromOk(QuoteCow.fromOwned(out), consumed);
}
