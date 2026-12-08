// Core utilities for MiniJinja: AutoEscape, UndefinedBehavior, HTML/JSON escaping,
// URL encoding, string unescaping, numeric parsing, and UTF-8/ASCII helpers.
// Ported from `minijinja@3.1.0/src/utils.rs`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { isSpace, isAlpha, isDigit, isAlnum, isHexDigit, toLowerByte, toUpperByte } from "cap:ascii";
import { decodeCodepoint, encodeCodepoint, isValidUtf8 } from "cap:utf8";
import { escapeHtml as capEscapeHtml, needsHtmlEscape } from "cap:html";
import { MjError, ErrorKind, Result } from "./error.cp";

/// Controls how output values are automatically escaped when rendered.
/// Mirrors `minijinja::AutoEscape`.
pub enum AutoEscapeKind {
    /// Do not escape output.
    None,
    /// Escape HTML special characters (`&`, `<`, `>`, `"`, `'`, `/`).
    Html,
    /// Serialize values as JSON.
    Json,
    /// Custom user-defined auto-escape mode identified by name.
    Custom,
}

/// Tagged auto-escape mode with optional custom name.
pub struct AutoEscape {
    kind: AutoEscapeKind = AutoEscapeKind.None,
    custom_name: []const u8 = "",

    pub static fn none(): AutoEscape {
        return AutoEscape{ kind: AutoEscapeKind.None };
    }

    pub static fn html(): AutoEscape {
        return AutoEscape{ kind: AutoEscapeKind.Html };
    }

    pub static fn json(): AutoEscape {
        return AutoEscape{ kind: AutoEscapeKind.Json };
    }

    pub static fn custom(mode_name: []const u8): AutoEscape {
        return AutoEscape{ kind: AutoEscapeKind.Custom, custom_name: mode_name };
    }

    /// Parses a string mode name (`"html"`, `"json"`, `"none"`, or custom).
    pub static fn fromName(mode_name: []const u8): AutoEscape {
        if (bytesEq(mode_name, "html") || bytesEq(mode_name, "htm") || bytesEq(mode_name, "xml")) {
            return AutoEscape.html();
        }
        if (bytesEq(mode_name, "json")) {
            return AutoEscape.json();
        }
        if (bytesEq(mode_name, "none") || bytesEq(mode_name, "")) {
            return AutoEscape.none();
        }
        return AutoEscape.custom(mode_name);
    }

    /// Returns the default auto-escape mode for a template filename based on its extension.
    /// Matches MiniJinja's `default_auto_escape_callback`.
    pub static fn forFilename(filename: []const u8): AutoEscape {
        // Strip trailing `.j2` or `.jinja` / `.jinja2` if present
        let base = filename;
        if (endsWith(base, ".j2")) {
            base = base[0 .. base.len - 3];
        } else if (endsWith(base, ".jinja2")) {
            base = base[0 .. base.len - 7];
        } else if (endsWith(base, ".jinja")) {
            base = base[0 .. base.len - 6];
        }

        if (endsWithIgnoreCase(base, ".html") ||
            endsWithIgnoreCase(base, ".htm") ||
            endsWithIgnoreCase(base, ".xml"))
        {
            return AutoEscape.html();
        }
        if (endsWithIgnoreCase(base, ".json")) {
            return AutoEscape.json();
        }
        return AutoEscape.none();
    }

    pub fn isNone(): bool {
        return _.kind == AutoEscapeKind.None;
    }

    pub fn isHtml(): bool {
        return _.kind == AutoEscapeKind.Html;
    }

    pub fn isJson(): bool {
        return _.kind == AutoEscapeKind.Json;
    }

    pub fn eql(other: AutoEscape): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == AutoEscapeKind.Custom) {
            return bytesEq(_.custom_name, other.custom_name);
        }
        return true;
    }
}

/// Controls how undefined variables behave when accessed, iterated, or rendered.
/// Mirrors `minijinja::UndefinedBehavior`.
pub enum UndefinedBehavior {
    /// Default Jinja2-compatible lenient behavior:
    /// - renders as empty string
    /// - falsy in boolean contexts
    /// - iterates as empty sequence
    /// - attribute/item lookup on undefined fails with `UndefinedError`
    Lenient,
    /// Like `Lenient`, except attribute/item lookups on undefined return another undefined value.
    Chainable,
    /// Any use of an undefined value (rendering, truthiness, iteration, attribute access)
    /// raises `UndefinedError`, except `is defined` / `is undefined` / `default` filter.
    Strict,
    /// Like `Strict`, except truthiness checks (`if x`) evaluate to `false` instead of erroring.
    SemiStrict,

    /// Returns `true` if truthiness check on undefined is allowed (evaluates to `false`).
    pub fn allowsTruthiness(): bool {
        switch (_) {
            .Lenient, .Chainable, .SemiStrict => return true,
            .Strict => return false,
        }
    }

    /// Returns `true` if printing/rendering undefined produces empty string instead of error.
    pub fn allowsEmit(): bool {
        switch (_) {
            .Lenient, .Chainable => return true,
            .Strict, .SemiStrict => return false,
        }
    }

    /// Returns `true` if iterating over undefined yields an empty sequence instead of error.
    pub fn allowsIteration(): bool {
        switch (_) {
            .Lenient, .Chainable => return true,
            .Strict, .SemiStrict => return false,
        }
    }

    /// Returns `true` if attribute/item access on undefined chains to another undefined.
    pub fn allowsChaining(): bool {
        return _ == UndefinedBehavior.Chainable;
    }
}

/// Checks if `haystack` ends with `suffix`.
pub fn endsWith(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    return bytesEq(haystack[haystack.len - suffix.len ..], suffix);
}

/// Checks if `haystack` starts with `prefix`.
pub fn startsWith(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return bytesEq(haystack[0..prefix.len], prefix);
}

/// Case-insensitive ASCII `endsWith`.
pub fn endsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    const tail = haystack[haystack.len - suffix.len ..];
    let i: usize = 0;
    while (i < suffix.len) : (i += 1) {
        if (toLowerByte(tail[i]) != toLowerByte(suffix[i])) return false;
    }
    return true;
}

/// Case-insensitive ASCII `startsWith`.
pub fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        if (toLowerByte(haystack[i]) != toLowerByte(prefix[i])) return false;
    }
    return true;
}

/// Case-insensitive ASCII equality.
pub fn eqIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerByte(a[i]) != toLowerByte(b[i])) return false;
    }
    return true;
}

/// Case-insensitive ASCII lexicographical comparison (`-1`, `0`, `1`).
pub fn cmpIgnoreCase(a: []const u8, b: []const u8): i8 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        const ca = toLowerByte(a[i]);
        const cb = toLowerByte(b[i]);
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

/// Byte-wise lexicographical comparison (`-1`, `0`, `1`).
pub fn cmpBytes(a: []const u8, b: []const u8): i8 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

/// Finds the first index of `needle` inside `haystack`, or `null`.
pub fn indexOfSlice(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (haystack[i] == needle[0] && bytesEq(haystack[i .. i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

/// Finds the last index of `needle` inside `haystack`, or `null`.
pub fn lastIndexOfSlice(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return haystack.len;
    if (needle.len > haystack.len) return null;
    let i: usize = haystack.len - needle.len;
    while (true) {
        if (haystack[i] == needle[0] && bytesEq(haystack[i .. i + needle.len], needle)) {
            return i;
        }
        if (i == 0) break;
        i -= 1;
    }
    return null;
}

/// Escapes HTML characters matching MiniJinja's exact escaping table:
/// `&` -> `&amp;`, `<` -> `&lt;`, `>` -> `&gt;`, `"` -> `&quot;`, `'` -> `&#x27;`, `/` -> `&#x2f;`.
/// Reuses `cap:html` fast check when appropriate.
pub fn writeHtmlEscaped(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8)! {
    let last: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const rep: ([]const u8)? = switch (s[i]) {
            '&' => "&amp;",
            '<' => "&lt;",
            '>' => "&gt;",
            '"' => "&quot;",
            '\'' => "&#x27;",
            '/' => "&#x2f;",
            else => null,
        };
        if (r := rep) {
            if (i > last) {
                out.appendSlice(alloc, s[last..i])?;
            }
            out.appendSlice(alloc, r)?;
            last = i + 1;
        }
    }
    if (last < s.len) {
        out.appendSlice(alloc, s[last..])?;
    }
}

/// Allocates and returns an HTML-escaped copy of `s` using MiniJinja's escaping rules.
pub fn escapeHtmlAlloc(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    writeHtmlEscaped(alloc, *buf, s)?;
    return buf.toOwnedSlice(alloc);
}

/// Checks if `s` contains any character requiring MiniJinja HTML escaping.
pub fn needsMjHtmlEscape(s: []const u8): bool {
    if (needsHtmlEscape(s)) return true;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '/') return true;
    }
    return false;
}

/// Writes a JSON-escaped string (with surrounding double quotes) into `out`.
/// Also escapes `<`, `>`, `&`, `'` safely when `html_safe` is true (matching MiniJinja `tojson`).
pub fn writeJsonString(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    s: []const u8,
    html_safe: bool,
)! {
    const hex_chars = "0123456789abcdef";
    out.append(alloc, '"')?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        switch (b) {
            '"' => out.appendSlice(alloc, "\\\"")?,
            '\\' => out.appendSlice(alloc, "\\\\")?,
            '\n' => out.appendSlice(alloc, "\\n")?,
            '\r' => out.appendSlice(alloc, "\\r")?,
            '\t' => out.appendSlice(alloc, "\\t")?,
            0x08 => out.appendSlice(alloc, "\\b")?,
            0x0C => out.appendSlice(alloc, "\\f")?,
            '<' => {
                if (html_safe) {
                    out.appendSlice(alloc, "\\u003c")?;
                } else {
                    out.append(alloc, '<')?;
                }
            },
            '>' => {
                if (html_safe) {
                    out.appendSlice(alloc, "\\u003e")?;
                } else {
                    out.append(alloc, '>')?;
                }
            },
            '&' => {
                if (html_safe) {
                    out.appendSlice(alloc, "\\u0026")?;
                } else {
                    out.append(alloc, '&')?;
                }
            },
            '\'' => {
                if (html_safe) {
                    out.appendSlice(alloc, "\\u0027")?;
                } else {
                    out.append(alloc, '\'')?;
                }
            },
            else => {
                if (b < 0x20) {
                    let esc: [6]u8 = ['\\', 'u', '0', '0', hex_chars[(b >> 4) & 0x0F], hex_chars[b & 0x0F]];
                    out.appendSlice(alloc, esc[0..6])?;
                } else {
                    out.append(alloc, b)?;
                }
            },
        }
    }
    out.append(alloc, '"')?;
}

/// Writes URL percent-encoded bytes into `out` (RFC 3986 unreserved characters + `/` preserved).
pub fn writeUrlEncoded(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8)! {
    const hex_chars = "0123456789ABCDEF";
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        const unreserved = isAlnum(b) || b == '-' || b == '_' || b == '.' || b == '~' || b == '/';
        if (unreserved) {
            out.append(alloc, b)?;
        } else {
            let enc: [3]u8 = ['%', hex_chars[(b >> 4) & 0x0F], hex_chars[b & 0x0F]];
            out.appendSlice(alloc, enc[0..3])?;
        }
    }
}

/// Allocates and returns a URL-encoded copy of `s`.
pub fn urlEncodeAlloc(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    writeUrlEncoded(alloc, *buf, s)?;
    return buf.toOwnedSlice(alloc);
}

/// Unescapes a Jinja2 string literal body (without surrounding quotes).
/// Supports `\n`, `\r`, `\t`, `\\`, `\'`, `\"`, `\0`, `\b`, `\f`, `\v`, `\xNN`, `\uNNNN`, `\UNNNNNNNN`.
pub fn unescapeString(alloc: std.mem.Allocator, raw: []const u8): Result([]u8) {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] != '\\') {
            out.append(alloc, raw[i]) catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            i += 1;
            continue;
        }
        i += 1;
        if (i >= raw.len) {
            out.deinit(alloc);
            return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "trailing backslash in string literal") };
        }
        const esc = raw[i];
        i += 1;
        switch (esc) {
            'n' => out.append(alloc, '\n') catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            'r' => out.append(alloc, '\r') catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            't' => out.append(alloc, '\t') catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            '\\' => out.append(alloc, '\\') catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            '\'' => out.append(alloc, '\'') catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            '"' => out.append(alloc, '"') catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            '0' => out.append(alloc, 0) catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            'b' => out.append(alloc, 0x08) catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            'f' => out.append(alloc, 0x0C) catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            'v' => out.append(alloc, 0x0B) catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            },
            'x' => {
                if (i + 2 > raw.len) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "short \\x escape") };
                }
                const cp_opt = parseHexDigits(raw[i .. i + 2]);
                if (cp_opt == null) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "invalid \\x hex escape") };
                }
                const cp = cp_opt.?;
                i += 2;
                let enc_buf: [4]u8 = [0, 0, 0, 0];
                const enc_len = encodeCodepoint(cp, enc_buf[0..4]);
                if (enc_len == 0) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "invalid unicode codepoint") };
                }
                out.appendSlice(alloc, enc_buf[0..enc_len]) catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            },
            'u' => {
                if (i + 4 > raw.len) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "short \\u escape") };
                }
                const cp_opt = parseHexDigits(raw[i .. i + 4]);
                if (cp_opt == null) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "invalid \\u hex escape") };
                }
                const cp = cp_opt.?;
                i += 4;
                let enc_buf: [4]u8 = [0, 0, 0, 0];
                const enc_len = encodeCodepoint(cp, enc_buf[0..4]);
                if (enc_len == 0) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "invalid unicode codepoint") };
                }
                out.appendSlice(alloc, enc_buf[0..enc_len]) catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            },
            'U' => {
                if (i + 8 > raw.len) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "short \\U escape") };
                }
                const cp_opt = parseHexDigits(raw[i .. i + 8]);
                if (cp_opt == null) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "invalid \\U hex escape") };
                }
                const cp = cp_opt.?;
                i += 8;
                let enc_buf: [4]u8 = [0, 0, 0, 0];
                const enc_len = encodeCodepoint(cp, enc_buf[0..4]);
                if (enc_len == 0) {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.BadEscape, "invalid unicode codepoint") };
                }
                out.appendSlice(alloc, enc_buf[0..enc_len]) catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            },
            else => {
                // Jinja2/Python preserves unknown escape sequences verbatim
                out.append(alloc, '\\') catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                out.append(alloc, esc) catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            },
        }
    }
    const slice = out.toOwnedSlice(alloc) catch {
        out.deinit(alloc);
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result([]u8){ .Ok = slice };
}

/// Parses a fixed slice of ASCII hexadecimal digits into a `u21` Unicode scalar value.
pub fn parseHexDigits(s: []const u8): u21? {
    if (s.len == 0) return null;
    let val: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        let digit: u32 = 0;
        if (b >= '0' && b <= '9') {
            digit = u32(b - '0');
        } else if (b >= 'a' && b <= 'f') {
            digit = u32(b - 'a') + 10;
        } else if (b >= 'A' && b <= 'F') {
            digit = u32(b - 'A') + 10;
        } else {
            return null;
        }
        val = (val << 4) | digit;
    }
    if (val > 0x10FFFF || (val >= 0xD800 && val <= 0xDFFF)) return null;
    return val as u21;
}

/// Parses an integer literal with optional `_` separators and `0x`/`0o`/`0b` prefix.
pub fn parseIntLiteral(raw: []const u8): i64? {
    if (raw.len == 0) return null;
    let s = raw;
    let neg = false;
    if (s[0] == '-') {
        neg = true;
        s = s[1..];
    } else if (s[0] == '+') {
        s = s[1..];
    }
    if (s.len == 0) return null;

    let radix: u64 = 10;
    if (s.len >= 2 && s[0] == '0') {
        if (s[1] == 'x' || s[1] == 'X') {
            radix = 16;
            s = s[2..];
        } else if (s[1] == 'o' || s[1] == 'O') {
            radix = 8;
            s = s[2..];
        } else if (s[1] == 'b' || s[1] == 'B') {
            radix = 2;
            s = s[2..];
        }
    }
    if (s.len == 0) return null;

    let acc: u64 = 0;
    let digits: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '_') continue;
        let d: u64 = 0;
        if (b >= '0' && b <= '9') {
            d = u64(b - '0');
        } else if (b >= 'a' && b <= 'f') {
            d = u64(b - 'a') + 10;
        } else if (b >= 'A' && b <= 'F') {
            d = u64(b - 'A') + 10;
        } else {
            return null;
        }
        if (d >= radix) return null;
        if (acc > (9223372036854775807 - d) / radix) {
            if (!(neg && acc * radix + d == 9223372036854775808)) {
                return null;
            }
        }
        acc = acc * radix + d;
        digits += 1;
    }
    if (digits == 0) return null;
    if (neg) {
        if (acc == 9223372036854775808) return -9223372036854775807 - 1;
        return -(acc as i64);
    }
    return acc as i64;
}

/// Parses a floating-point literal (stripping `_` separators).
pub fn parseFloatLiteral(raw: []const u8): f64? {
    if (raw.len == 0) return null;
    let buf: [128]u8 = undefined;
    let n: usize = 0;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        if (raw[i] == '_') continue;
        if (n >= buf.len) return null;
        buf[n] = raw[i];
        n += 1;
    }
    if (n == 0) return null;
    return std.fmt.parseFloat(f64, buf[0..n]) catch null;
}

/// Checks if a byte can start a Jinja2 identifier (`[A-Za-z_]` or non-ASCII UTF-8 lead byte).
pub fn isIdentStart(b: u8): bool {
    return isAlpha(b) || b == '_' || b >= 0x80;
}

/// Checks if a byte can continue a Jinja2 identifier (`[A-Za-z0-9_]` or non-ASCII UTF-8 byte).
pub fn isIdentContinue(b: u8): bool {
    return isAlnum(b) || b == '_' || b >= 0x80;
}

/// Counts Unicode scalar values (codepoints) in a UTF-8 string.
pub fn countUtf8Chars(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const decoded = decodeCodepoint(s, i);
        const step = if (decoded.len > 0) usize(decoded.len) else 1;
        i += step;
        count += 1;
    }
    return count;
}

/// Slices a UTF-8 string by character (codepoint) indices `[start..end]` with optional `step`.
pub fn sliceUtf8Chars(
    alloc: std.mem.Allocator,
    s: []const u8,
    start_opt: i64?,
    stop_opt: i64?,
    step_opt: i64?,
): ([]u8)! {
    // Collect byte offsets of each UTF-8 character
    let offsets: std.ArrayListUnmanaged(usize) = .empty;
    defer offsets.deinit(alloc);

    let i: usize = 0;
    while (i < s.len) {
        offsets.append(alloc, i)?;
        const decoded = decodeCodepoint(s, i);
        const step = if (decoded.len > 0) usize(decoded.len) else 1;
        i += step;
    }
    const char_len: i64 = offsets.items.len as i64;
    const step: i64 = step_opt ?? 1;
    if (step == 0) return alloc.dupe(u8, "");

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    if (step > 0) {
        let st: i64 = start_opt ?? 0;
        let en: i64 = stop_opt ?? char_len;
        if (st < 0) st += char_len;
        if (en < 0) en += char_len;
        if (st < 0) st = 0;
        if (en > char_len) en = char_len;
        let idx = st;
        while (idx < en) : (idx += step) {
            const ci = usize(idx);
            const b_start = offsets.items[ci];
            const b_end = if (ci + 1 < offsets.items.len) offsets.items[ci + 1] else s.len;
            out.appendSlice(alloc, s[b_start..b_end])?;
        }
    } else {
        let st: i64 = start_opt ?? (char_len - 1);
        let en: i64 = stop_opt ?? -1;
        if (start_opt != null && st < 0) st += char_len;
        if (stop_opt != null && en < 0) en += char_len;
        if (st >= char_len) st = char_len - 1;
        if (en < -1) en = -1;
        let idx = st;
        while (idx > en && idx >= 0) : (idx += step) {
            const ci = usize(idx);
            const b_start = offsets.items[ci];
            const b_end = if (ci + 1 < offsets.items.len) offsets.items[ci + 1] else s.len;
            out.appendSlice(alloc, s[b_start..b_end])?;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Validates that `s` is valid UTF-8 using `cap:utf8`.
pub fn checkValidUtf8(s: []const u8): bool {
    return isValidUtf8(s);
}

/// Wraps `cap:html`'s `escapeHtml` for callers wanting standard 5-entity HTML escaping.
pub fn escapeHtmlStd(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let tmp: [4096]u8 = undefined;
    if (s.len < 512) {
        const n = capEscapeHtml(s, tmp[0..]) catch 0;
        if (n > 0) {
            out.appendSlice(alloc, tmp[0..n])?;
            return out.toOwnedSlice(alloc);
        }
    }
    writeHtmlEscaped(alloc, *out, s)?;
    return out.toOwnedSlice(alloc);
}
