// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_parser::decoder` (`StringBuilder`, `BufferStringBuilder`, basic/ml-basic/literal/ml-literal/key/ws decoders).

const std = @import("std");
import { SourceSpan, Raw, Encoding } from "./source.cp";
import { ParseError, Expected, VecErrorSink } from "./error.cp";
import { isBareKeyByte } from "./writer.cp";

/// Compile-time feature gate for `toml_parser` string & key decoding.
const FEATURE_TOML_DECODER_STRING: bool = true;

/// Compile-time feature gate for TOML 1.1 escape sequences (`\e` and `\xHH`).
const FEATURE_TOML_1_1_ESCAPES: bool = true;

/// Trait abstracting string output assembly during TOML string/key decoding (`toml_parser::decoder::StringBuilder`).
pub trait StringBuilder {
    /// Clears any previously accumulated content.
    fn clear(*_);

    /// Appends a UTF-8 slice to the builder.
    fn pushStr(*_, s: []const u8): bool;

    /// Appends a single Unicode scalar value (`u21`) encoded as UTF-8.
    fn pushChar(*_, cp: u21): bool;

    /// Returns the currently built UTF-8 slice.
    fn asStr(): []const u8;
}

/// Concrete `StringBuilder` backed by `std.ArrayListUnmanaged(u8)`.
pub struct BufferStringBuilder {
    /// Allocator owning `buf`.
    pub allocator: std.mem.Allocator,
    /// Decoded UTF-8 output buffer.
    pub buf: std.ArrayListUnmanaged(u8) = .{},

    /// Creates a new empty `BufferStringBuilder`.
    pub static fn init(allocator: std.mem.Allocator): BufferStringBuilder {
        return BufferStringBuilder{
            allocator: allocator,
            buf: .{},
        };
    }

    /// Releases the internal buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Returns the owned decoded slice and resets the builder.
    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.buf.toOwnedSlice(_.allocator);
    }

    /// Appends a single byte.
    pub fn pushByte(*_, b: u8): bool {
        _.buf.append(_.allocator, b) catch return false;
        return true;
    }

    /// Returns the current byte length.
    pub fn len(): usize {
        return _.buf.items.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }
}

impl StringBuilder for BufferStringBuilder {
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    pub fn pushStr(*_, s: []const u8): bool {
        _.buf.appendSlice(_.allocator, s) catch return false;
        return true;
    }

    pub fn pushChar(*_, cp: u21): bool {
        let enc: [4]u8 = undefined;
        let n = std.unicode.utf8Encode(cp, &enc) catch return false;
        _.buf.appendSlice(_.allocator, enc[0..n]) catch return false;
        return true;
    }

    pub fn asStr(): []const u8 {
        return _.buf.items;
    }
}

/// Returns `true` if `b` is a forbidden control byte in TOML comments (`0x00..=0x08`, `0x0A..=0x1F`, `0x7F`).
pub fn isInvalidCommentByte(b: u8): bool {
    return (b <= 0x08) or (b >= 0x0A and b <= 0x1F) or b == 0x7F;
}

/// Returns `true` if `b` is a forbidden control byte in single-line basic/literal strings.
pub fn isInvalidSingleLineStringByte(b: u8): bool {
    return (b <= 0x08) or (b >= 0x0A and b <= 0x1F) or b == 0x7F;
}

/// Returns `true` if `b` is a forbidden control byte in multi-line strings (allows `\t`, `\n`, `\r`).
pub fn isInvalidMultilineStringByte(b: u8): bool {
    return (b <= 0x08) or b == 0x0B or b == 0x0C or (b >= 0x0E and b <= 0x1F) or b == 0x7F;
}

/// Parses `count` ASCII hexadecimal digits starting at `pos` in `input`.
fn parseHexEscape(input: []const u8, pos: usize, count: usize): u32? {
    if (pos + count > input.len) {
        return null;
    }
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < count) {
        let b = input[pos + i];
        let d: u32 = 0;
        if (b >= '0' and b <= '9') {
            d = (b - '0') as u32;
        } else if (b >= 'a' and b <= 'f') {
            d = ((b - 'a') + 10) as u32;
        } else if (b >= 'A' and b <= 'F') {
            d = ((b - 'A') + 10) as u32;
        } else {
            return null;
        }
        acc = (acc << 4) | d;
        i += 1;
    }
    return acc;
}

/// Validates that `codepoint` is a legal Unicode scalar value (not a UTF-16 surrogate and `<= 0x10FFFF`).
pub fn isValidUnicodeScalar(codepoint: u32): bool {
    if (codepoint > 0x10FFFF) {
        return false;
    }
    if (codepoint >= 0xD800 and codepoint <= 0xDFFF) {
        return false;
    }
    return true;
}

/// Validates horizontal whitespace token content (`' '` and `'\t'` only).
pub fn decodeWhitespace(raw: []const u8, base_offset: usize, errors: *VecErrorSink) {
    let i: usize = 0;
    while (i < raw.len) {
        let b = raw[i];
        if (b != ' ' and b != '\t') {
            errors.push(ParseError.new("invalid whitespace character")
                .withContext(SourceSpan.new(base_offset, base_offset + raw.len))
                .withUnexpected(SourceSpan.new(base_offset + i, base_offset + i + 1)));
        }
        i += 1;
    }
}

/// Validates a `# ...` comment token (rejects forbidden control characters).
pub fn decodeComment(raw: []const u8, base_offset: usize, errors: *VecErrorSink) {
    let i: usize = 0;
    while (i < raw.len) {
        let b = raw[i];
        if (isInvalidCommentByte(b)) {
            errors.push(ParseError.new("invalid control character in comment")
                .withContext(SourceSpan.new(base_offset, base_offset + raw.len))
                .withUnexpected(SourceSpan.new(base_offset + i, base_offset + i + 1)));
        }
        i += 1;
    }
}

/// Validates a newline token (`\n` or `\r\n`; rejects bare `\r`).
pub fn decodeNewline(raw: []const u8, base_offset: usize, errors: *VecErrorSink) {
    if (raw.len == 1 and raw[0] == '\n') {
        return;
    }
    if (raw.len == 2 and raw[0] == '\r' and raw[1] == '\n') {
        return;
    }
    errors.push(ParseError.new("carriage return must be followed by newline")
        .withContext(SourceSpan.new(base_offset, base_offset + raw.len))
        .withUnexpected(SourceSpan.new(base_offset, base_offset + raw.len))
        .withExpected(Expected.literal("\\n")));
}

/// Decodes an unquoted TOML bare key, reporting invalid characters into `errors`.
pub fn decodeUnquotedKey(
    raw: []const u8,
    base_offset: usize,
    out: *BufferStringBuilder,
    errors: *VecErrorSink,
) {
    out.clear();
    if (raw.len == 0) {
        errors.push(ParseError.new("empty unquoted key")
            .withUnexpected(SourceSpan.new(base_offset, base_offset))
            .withExpected(Expected.description("key")));
        return;
    }
    let i: usize = 0;
    while (i < raw.len) {
        let b = raw[i];
        if (!isBareKeyByte(b)) {
            errors.push(ParseError.new("invalid unquoted key character")
                .withContext(SourceSpan.new(base_offset, base_offset + raw.len))
                .withUnexpected(SourceSpan.new(base_offset + i, base_offset + i + 1))
                .withExpected(Expected.description("letters, numbers, dashes and underscores")));
        }
        * = out.pushByte(b);
        i += 1;
    }
}

/// Decodes a single-line TOML literal string (`'...'`), stripping delimiters and validating characters.
pub fn decodeLiteralString(
    raw: []const u8,
    base_offset: usize,
    out: *BufferStringBuilder,
    errors: *VecErrorSink,
) {
    out.clear();
    let ctx = SourceSpan.new(base_offset, base_offset + raw.len);
    if (raw.len < 2 or raw[0] != '\'' or raw[raw.len - 1] != '\'') {
        errors.push(ParseError.new("unterminated literal string")
            .withContext(ctx)
            .withUnexpected(SourceSpan.new(base_offset + raw.len, base_offset + raw.len))
            .withExpected(Expected.literal("'")));
        let start: usize = if (raw.len > 0 and raw[0] == '\'') { 1 } else { 0 };
        * = out.pushStr(raw[start..raw.len]);
        return;
    }
    let inner = raw[1..raw.len - 1];
    let i: usize = 0;
    while (i < inner.len) {
        let b = inner[i];
        if (isInvalidSingleLineStringByte(b)) {
            errors.push(ParseError.new("invalid control character in literal string")
                .withContext(ctx)
                .withUnexpected(SourceSpan.new(base_offset + 1 + i, base_offset + 2 + i)));
        }
        * = out.pushByte(b);
        i += 1;
    }
}

/// Decodes a multi-line TOML literal string (`'''...'''`), trimming an immediate leading newline.
pub fn decodeMlLiteralString(
    raw: []const u8,
    base_offset: usize,
    out: *BufferStringBuilder,
    errors: *VecErrorSink,
) {
    out.clear();
    let ctx = SourceSpan.new(base_offset, base_offset + raw.len);
    let has_open = raw.len >= 3 and std.mem.eql(u8, raw[0..3], "'''");
    let has_close = raw.len >= 6 and std.mem.eql(u8, raw[raw.len - 3..raw.len], "'''");
    if (!has_open or !has_close) {
        errors.push(ParseError.new("unterminated multi-line literal string")
            .withContext(ctx)
            .withUnexpected(SourceSpan.new(base_offset + raw.len, base_offset + raw.len))
            .withExpected(Expected.literal("'''")));
        let start: usize = if (has_open) { 3 } else { 0 };
        * = out.pushStr(raw[start..raw.len]);
        return;
    }
    let inner = raw[3..raw.len - 3];
    let pos: usize = 0;
    // Strip immediate newline after opening delimiter
    if (inner.len >= 2 and inner[0] == '\r' and inner[1] == '\n') {
        pos = 2;
    } else if (inner.len >= 1 and inner[0] == '\n') {
        pos = 1;
    }
    while (pos < inner.len) {
        let b = inner[pos];
        if (b == '\r') {
            if (pos + 1 < inner.len and inner[pos + 1] == '\n') {
                * = out.pushByte('\r');
                * = out.pushByte('\n');
                pos += 2;
                continue;
            }
            errors.push(ParseError.new("bare carriage return in multi-line literal string")
                .withContext(ctx)
                .withUnexpected(SourceSpan.new(base_offset + 3 + pos, base_offset + 4 + pos)));
        } else if (isInvalidMultilineStringByte(b)) {
            errors.push(ParseError.new("invalid control character in multi-line literal string")
                .withContext(ctx)
                .withUnexpected(SourceSpan.new(base_offset + 3 + pos, base_offset + 4 + pos)));
        }
        * = out.pushByte(b);
        pos += 1;
    }
}

/// Decodes a single-line TOML basic string (`"..."`) with full TOML 1.0 & 1.1 escape handling.
pub fn decodeBasicString(
    raw: []const u8,
    base_offset: usize,
    out: *BufferStringBuilder,
    errors: *VecErrorSink,
) {
    out.clear();
    let ctx = SourceSpan.new(base_offset, base_offset + raw.len);
    if (raw.len < 2 or raw[0] != '"' or raw[raw.len - 1] != '"') {
        errors.push(ParseError.new("unterminated basic string")
            .withContext(ctx)
            .withUnexpected(SourceSpan.new(base_offset + raw.len, base_offset + raw.len))
            .withExpected(Expected.literal("\"")));
        let start: usize = if (raw.len > 0 and raw[0] == '"') { 1 } else { 0 };
        * = out.pushStr(raw[start..raw.len]);
        return;
    }
    let inner = raw[1..raw.len - 1];
    decodeBasicStringBody(inner, base_offset + 1, ctx, false, out, errors);
}

/// Decodes a multi-line TOML basic string (`"""..."""`) with line-ending backslash trimming and full escapes.
pub fn decodeMlBasicString(
    raw: []const u8,
    base_offset: usize,
    out: *BufferStringBuilder,
    errors: *VecErrorSink,
) {
    out.clear();
    let ctx = SourceSpan.new(base_offset, base_offset + raw.len);
    let has_open = raw.len >= 3 and std.mem.eql(u8, raw[0..3], "\"\"\"");
    let has_close = raw.len >= 6 and std.mem.eql(u8, raw[raw.len - 3..raw.len], "\"\"\"");
    if (!has_open or !has_close) {
        errors.push(ParseError.new("unterminated multi-line basic string")
            .withContext(ctx)
            .withUnexpected(SourceSpan.new(base_offset + raw.len, base_offset + raw.len))
            .withExpected(Expected.literal("\"\"\"")));
        let start: usize = if (has_open) { 3 } else { 0 };
        * = out.pushStr(raw[start..raw.len]);
        return;
    }
    let inner = raw[3..raw.len - 3];
    let start_pos: usize = 0;
    if (inner.len >= 2 and inner[0] == '\r' and inner[1] == '\n') {
        start_pos = 2;
    } else if (inner.len >= 1 and inner[0] == '\n') {
        start_pos = 1;
    }
    decodeBasicStringBody(inner[start_pos..inner.len], base_offset + 3 + start_pos, ctx, true, out, errors);
}

/// Shared body decoder for single-line and multi-line TOML basic strings.
fn decodeBasicStringBody(
    inner: []const u8,
    body_offset: usize,
    ctx: SourceSpan,
    multiline: bool,
    out: *BufferStringBuilder,
    errors: *VecErrorSink,
) {
    let i: usize = 0;
    while (i < inner.len) {
        let b = inner[i];
        if (b == '\\') {
            let esc_start = i;
            i += 1;
            if (i >= inner.len) {
                errors.push(ParseError.new("incomplete escape sequence at end of string")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(body_offset + esc_start, body_offset + i)));
                break;
            }
            let esc = inner[i];
            if (esc == 'b') {
                * = out.pushByte(0x08);
                i += 1;
            } else if (esc == 't') {
                * = out.pushByte('\t');
                i += 1;
            } else if (esc == 'n') {
                * = out.pushByte('\n');
                i += 1;
            } else if (esc == 'f') {
                * = out.pushByte(0x0C);
                i += 1;
            } else if (esc == 'r') {
                * = out.pushByte('\r');
                i += 1;
            } else if (esc == '"') {
                * = out.pushByte('"');
                i += 1;
            } else if (esc == '\\') {
                * = out.pushByte('\\');
                i += 1;
            } else if (FEATURE_TOML_1_1_ESCAPES and esc == 'e') {
                * = out.pushByte(0x1B);
                i += 1;
            } else if (FEATURE_TOML_1_1_ESCAPES and esc == 'x') {
                i += 1;
                if (cp := parseHexEscape(inner, i, 2)) {
                    * = out.pushChar(cp as u21);
                    i += 2;
                } else {
                    errors.push(ParseError.new("invalid \\xHH hex escape sequence")
                        .withContext(ctx)
                        .withUnexpected(SourceSpan.new(body_offset + esc_start, body_offset + i))
                        .withExpected(Expected.description("2 hexadecimal digits")));
                }
            } else if (esc == 'u') {
                i += 1;
                if (cp := parseHexEscape(inner, i, 4)) {
                    if (isValidUnicodeScalar(cp)) {
                        * = out.pushChar(cp as u21);
                    } else {
                        errors.push(ParseError.new("invalid Unicode scalar value in \\uXXXX escape")
                            .withContext(ctx)
                            .withUnexpected(SourceSpan.new(body_offset + esc_start, body_offset + i + 4)));
                    }
                    i += 4;
                } else {
                    errors.push(ParseError.new("invalid \\uXXXX unicode escape sequence")
                        .withContext(ctx)
                        .withUnexpected(SourceSpan.new(body_offset + esc_start, body_offset + i))
                        .withExpected(Expected.description("4 hexadecimal digits")));
                }
            } else if (esc == 'U') {
                i += 1;
                if (cp := parseHexEscape(inner, i, 8)) {
                    if (isValidUnicodeScalar(cp)) {
                        * = out.pushChar(cp as u21);
                    } else {
                        errors.push(ParseError.new("invalid Unicode scalar value in \\UXXXXXXXX escape")
                            .withContext(ctx)
                            .withUnexpected(SourceSpan.new(body_offset + esc_start, body_offset + i + 8)));
                    }
                    i += 8;
                } else {
                    errors.push(ParseError.new("invalid \\UXXXXXXXX unicode escape sequence")
                        .withContext(ctx)
                        .withUnexpected(SourceSpan.new(body_offset + esc_start, body_offset + i))
                        .withExpected(Expected.description("8 hexadecimal digits")));
                }
            } else if (multiline and (esc == ' ' or esc == '\t' or esc == '\n' or esc == '\r')) {
                // Line-ending backslash: skip horizontal ws, require newline, then skip all ws & newlines
                let saw_newline = false;
                while (i < inner.len) {
                    let w = inner[i];
                    if (w == ' ' or w == '\t') {
                        i += 1;
                    } else if (w == '\n') {
                        saw_newline = true;
                        i += 1;
                    } else if (w == '\r' and i + 1 < inner.len and inner[i + 1] == '\n') {
                        saw_newline = true;
                        i += 2;
                    } else {
                        break;
                    }
                }
                if (!saw_newline) {
                    errors.push(ParseError.new("line-ending backslash must be followed by a newline")
                        .withContext(ctx)
                        .withUnexpected(SourceSpan.new(body_offset + esc_start, body_offset + i)));
                }
            } else {
                errors.push(ParseError.new("invalid escape character in basic string")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(body_offset + esc_start, body_offset + i + 1)));
                i += 1;
            }
        } else if (multiline) {
            if (b == '\r') {
                if (i + 1 < inner.len and inner[i + 1] == '\n') {
                    * = out.pushByte('\r');
                    * = out.pushByte('\n');
                    i += 2;
                    continue;
                }
                errors.push(ParseError.new("bare carriage return in multi-line basic string")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(body_offset + i, body_offset + i + 1)));
            } else if (isInvalidMultilineStringByte(b)) {
                errors.push(ParseError.new("invalid control character in multi-line basic string")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(body_offset + i, body_offset + i + 1)));
            }
            * = out.pushByte(b);
            i += 1;
        } else {
            if (isInvalidSingleLineStringByte(b)) {
                errors.push(ParseError.new("invalid control character in basic string")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(body_offset + i, body_offset + i + 1)));
            }
            * = out.pushByte(b);
            i += 1;
        }
    }
}

/// Decodes a TOML key (unquoted, basic string, or literal string) using `raw.encoding`.
pub fn decodeKey(
    raw: Raw,
    base_offset: usize,
    out: *BufferStringBuilder,
    errors: *VecErrorSink,
) {
    if (enc := raw.encoding) {
        if (enc == .LiteralString) {
            decodeLiteralString(raw.raw, base_offset, out, errors);
        } else if (enc == .BasicString) {
            decodeBasicString(raw.raw, base_offset, out, errors);
        } else {
            errors.push(ParseError.new("multi-line strings are not allowed as keys")
                .withContext(SourceSpan.new(base_offset, base_offset + raw.raw.len))
                .withUnexpected(SourceSpan.new(base_offset, base_offset + raw.raw.len)));
            if (enc == .MlLiteralString) {
                decodeMlLiteralString(raw.raw, base_offset, out, errors);
            } else {
                decodeMlBasicString(raw.raw, base_offset, out, errors);
            }
        }
        return;
    }
    decodeUnquotedKey(raw.raw, base_offset, out, errors);
}
