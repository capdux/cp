// TOML/Figment string unescaping and escaping utilities.
// Mirrors `figment::value::escape`.

const std = @import("std");
import { hexVal, hexCharLower } from "cap:ascii";

/// Error kind returned by `escape()`.
pub enum EscapeErrorKind {
    InvalidCharInString,
    InvalidEscape,
    InvalidHexEscape,
    InvalidEscapeValue,
    UnterminatedString,
}

/// Detailed error information from string unescaping.
pub struct EscapeError {
    kind: EscapeErrorKind = .UnterminatedString,
    pos: usize = 0,
    ch: u21 = 0,
    code_val: u32 = 0,

    static fn invalidChar(pos: usize, ch: u21): EscapeError {
        return EscapeError{ kind: .InvalidCharInString, pos: pos, ch: ch, code_val: 0 };
    }

    static fn invalidEscape(pos: usize, ch: u21): EscapeError {
        return EscapeError{ kind: .InvalidEscape, pos: pos, ch: ch, code_val: 0 };
    }

    static fn invalidHexEscape(pos: usize, ch: u21): EscapeError {
        return EscapeError{ kind: .InvalidHexEscape, pos: pos, ch: ch, code_val: 0 };
    }

    static fn invalidEscapeValue(pos: usize, val: u32): EscapeError {
        return EscapeError{ kind: .InvalidEscapeValue, pos: pos, ch: 0, code_val: val };
    }

    static fn unterminated(pos: usize): EscapeError {
        return EscapeError{ kind: .UnterminatedString, pos: pos, ch: 0, code_val: 0 };
    }

    fn eq(other: EscapeError): bool {
        return _.kind == other.kind && _.pos == other.pos && _.ch == other.ch && _.code_val == other.code_val;
    }

    /// Formats a human-readable error message matching upstream `Display for escape::Error`.
    fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        return switch (_.kind) {
            .InvalidCharInString => std.fmt.allocPrint(alloc, "invalid char `U+{X:0>4}` at {d}", .{ _.ch, _.pos }),
            .InvalidEscape => std.fmt.allocPrint(alloc, "invalid escape `\\{c}` at {d}", .{ (_.ch & 0x7F) as u8, _.pos }),
            .InvalidHexEscape => std.fmt.allocPrint(alloc, "invalid hex escape `{c}` at {d}", .{ (_.ch & 0x7F) as u8, _.pos }),
            .InvalidEscapeValue => std.fmt.allocPrint(alloc, "invalid escaped value `0x{X}` at {d}", .{ _.code_val, _.pos }),
            .UnterminatedString => alloc.dupe(u8, "unterminated"),
        };
    }
}

/// Result of `escape()`: either a borrowed/owned string or an `EscapeError`.
pub struct EscapeResult {
    ok: bool = false,
    text: []const u8 = "",
    owned: bool = false,
    err: EscapeError = .{},

    fn isOk(): bool {
        return _.ok;
    }

    fn isErr(): bool {
        return !_.ok;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.text.len > 0) {
            alloc.free(_.text);
        }
        _.text = "";
        _.owned = false;
    }
}

/// Decodes a UTF-8 codepoint starting at `input[pos]`, returning `(codepoint, byte_len)`.
/// Returns `null` if invalid UTF-8.
fn decodeUtf8Char(input: []const u8, pos: usize): struct { cp: u21, len: usize }? {
    if (pos >= input.len) return null;
    const b0: u8 = input[pos];
    if (b0 < 0x80) {
        return .{ cp: @as(u21, b0), len: 1 };
    }
    const seq_len: usize = std.unicode.utf8ByteSequenceLength(b0) catch return null;
    if (pos + seq_len > input.len) return null;
    const cp: u21 = std.unicode.utf8Decode(input[pos .. pos + seq_len]) catch return null;
    return .{ cp: cp, len: seq_len };
}

/// Encodes a Unicode scalar value `cp` into `out` as UTF-8.
fn appendUtf8(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cp: u21): ! {
    let buf: [4]u8 = [0; 4];
    const n: usize = std.unicode.utf8Encode(cp, &buf) catch return error.InvalidUtf8;
    out.appendSlice(alloc, buf[0..n])?;
}

/// Validates that a `u32` is a valid Unicode scalar value (not a surrogate and <= 0x10FFFF).
fn isValidUnicodeScalar(v: u32): bool {
    if (v > 0x10FFFF) return false;
    if (v >= 0xD800 && v <= 0xDFFF) return false;
    return true;
}

/// Parses `digits` hexadecimal characters from `input` starting at `pos`.
fn parseHexEscape(input: []const u8, pos: usize, digits: usize, esc_pos: usize): struct { ok: bool, cp: u21, err: EscapeError } {
    let val: u32 = 0;
    let i: usize = 0;
    while (i < digits) : (i += 1) {
        const idx = pos + i;
        if (idx >= input.len) {
            return .{ ok: false, cp: 0, err: EscapeError.unterminated(0) };
        }
        const b = input[idx];
        const hv = hexVal(b) orelse {
            return .{ ok: false, cp: 0, err: EscapeError.invalidHexEscape(idx, @as(u21, b)) };
        };
        val = (val << 4) | u32(hv);
    }
    if (!isValidUnicodeScalar(val)) {
        return .{ ok: false, cp: 0, err: EscapeError.invalidEscapeValue(esc_pos, val) };
    }
    return .{ ok: true, cp: val as u21, err: .{} };
}

/// Unescapes a TOML/Figment double-quoted string body (without surrounding quotes).
///
/// Supported escapes:
/// - `\"`, `\\`, `\b` (U+0008), `\f` (U+000C), `\n`, `\r`, `\t`
/// - `\uXXXX` (4 hex digits), `\UXXXXXXXX` (8 hex digits)
///
/// Rejects unescaped ASCII control characters other than `\t` (U+0009) and DEL (U+007F).
/// Zero-allocates (borrows `input`) when no backslashes are present and all characters are valid.
pub fn escape(alloc: std.mem.Allocator, input: []const u8): EscapeResult! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let allocated: bool = false;

    let pos: usize = 0;
    while (pos < input.len) {
        const decoded = decodeUtf8Char(input, pos) orelse {
            out.deinit(alloc);
            return EscapeResult{
                ok: false,
                err: EscapeError.invalidChar(pos, @as(u21, input[pos])),
            };
        };
        const ch = decoded.cp;
        const ch_len = decoded.len;

        if (ch == '\\') {
            if (!allocated) {
                allocated = true;
                out.appendSlice(alloc, input[0..pos])?;
            }
            const next_pos = pos + 1;
            if (next_pos >= input.len) {
                out.deinit(alloc);
                return EscapeResult{ ok: false, err: EscapeError.unterminated(0) };
            }
            const esc_byte = input[next_pos];
            if (esc_byte == '"') {
                out.append(alloc, '"')?;
                pos = next_pos + 1;
            } else if (esc_byte == '\\') {
                out.append(alloc, '\\')?;
                pos = next_pos + 1;
            } else if (esc_byte == 'b') {
                out.append(alloc, 0x08)?;
                pos = next_pos + 1;
            } else if (esc_byte == 'f') {
                out.append(alloc, 0x0C)?;
                pos = next_pos + 1;
            } else if (esc_byte == 'n') {
                out.append(alloc, '\n')?;
                pos = next_pos + 1;
            } else if (esc_byte == 'r') {
                out.append(alloc, '\r')?;
                pos = next_pos + 1;
            } else if (esc_byte == 't') {
                out.append(alloc, '\t')?;
                pos = next_pos + 1;
            } else if (esc_byte == 'u' || esc_byte == 'U') {
                const digits: usize = if (esc_byte == 'u') 4 else 8;
                const hex_res = parseHexEscape(input, next_pos + 1, digits, next_pos);
                if (!hex_res.ok) {
                    out.deinit(alloc);
                    return EscapeResult{ ok: false, err: hex_res.err };
                }
                appendUtf8(alloc, *out, hex_res.cp)?;
                pos = next_pos + 1 + digits;
            } else {
                out.deinit(alloc);
                return EscapeResult{
                    ok: false,
                    err: EscapeError.invalidEscape(next_pos, @as(u21, esc_byte)),
                };
            }
        } else if (ch == 0x09 || (ch >= 0x20 && ch <= 0x10FFFF && ch != 0x7F)) {
            if (allocated) {
                out.appendSlice(alloc, input[pos .. pos + ch_len])?;
            }
            pos += ch_len;
        } else {
            out.deinit(alloc);
            return EscapeResult{
                ok: false,
                err: EscapeError.invalidChar(pos, ch),
            };
        }
    }

    if (!allocated) {
        return EscapeResult{ ok: true, text: input, owned: false };
    }
    const owned_slice = out.toOwnedSlice(alloc)?;
    return EscapeResult{ ok: true, text: owned_slice, owned: true };
}

/// Escapes a raw string into a double-quoted Figment/TOML string literal.
pub fn quoteString(alloc: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    out.append(alloc, '"')?;
    for (b of input) {
        if (b == '"') {
            out.appendSlice(alloc, "\\\"")?;
        } else if (b == '\\') {
            out.appendSlice(alloc, "\\\\")?;
        } else if (b == 0x08) {
            out.appendSlice(alloc, "\\b")?;
        } else if (b == 0x0C) {
            out.appendSlice(alloc, "\\f")?;
        } else if (b == '\n') {
            out.appendSlice(alloc, "\\n")?;
        } else if (b == '\r') {
            out.appendSlice(alloc, "\\r")?;
        } else if (b == '\t') {
            out.appendSlice(alloc, "\\t")?;
        } else if (b < 0x20 || b == 0x7F) {
            out.appendSlice(alloc, "\\u00")?;
            out.append(alloc, hexCharLower((b >> 4) & 0x0F))?;
            out.append(alloc, hexCharLower(b & 0x0F))?;
        } else {
            out.append(alloc, b)?;
        }
    }
    out.append(alloc, '"')?;
    return out.toOwnedSlice(alloc);
}

/// Returns `true` if `input` contains any characters that require escaping in a quoted string.
pub fn needsEscaping(input: []const u8): bool {
    for (b of input) {
        if (b == '"' || b == '\\' || b < 0x20 || b == 0x7F) {
            return true;
        }
    }
    return false;
}
