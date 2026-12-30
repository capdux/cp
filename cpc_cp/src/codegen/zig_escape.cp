// cpc_cp/src/codegen/zig_escape.cp
// 1:1 lossless port of `cpc/src/codegen/zig_escape.rs` plus Zig identifier/string
// escaping and keyword/primitive classification helpers from `cpc/src/codegen/mod.rs`.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";

// ============================================================================
// ASCII & String Helper Primitives
// ============================================================================

fn isAsciiAlpha(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn isAsciiAlnum(b: u8): bool {
    return isAsciiAlpha(b) || isAsciiDigit(b);
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C;
}

fn bytesStartsWith(haystack: []const u8, prefix: []const u8): bool {
    return std.mem.startsWith(u8, haystack, prefix);
}

fn bytesEndsWith(haystack: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, haystack, suffix);
}

fn trimRightAsciiSpaces(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[0..end];
}

// ============================================================================
// Zig Reserved Keyword Set & Identifier Classification
// ============================================================================

/// All 52 Zig 0.17 reserved keywords matching `Codegen::escape_zig_ident`.
pub const ZIG_KEYWORDS: [52]([]const u8) = [
    "addrspace",
    "align",
    "allowzero",
    "and",
    "anyframe",
    "asm",
    "async",
    "await",
    "break",
    "callconv",
    "catch",
    "comptime",
    "const",
    "continue",
    "defer",
    "else",
    "enum",
    "errdefer",
    "error",
    "export",
    "extern",
    "false",
    "fn",
    "for",
    "if",
    "inline",
    "linksection",
    "noalias",
    "noinline",
    "nosuspend",
    "null",
    "opaque",
    "or",
    "orelse",
    "packed",
    "pub",
    "resume",
    "return",
    "struct",
    "suspend",
    "switch",
    "test",
    "threadlocal",
    "true",
    "try",
    "union",
    "unreachable",
    "usingnamespace",
    "var",
    "volatile",
    "while",
    "type",
];

/// Returns `true` if `ident` is one of the 51 Zig grammar keywords that require
/// `@"..."` escaping as identifiers (matching `Codegen::escape_zig_ident`).
pub fn isZigKeyword(ident: []const u8): bool {
    // Note: ZIG_KEYWORDS[0..51] are the exact 51 Zig reserved keywords from
    // `cpc/src/codegen/mod.rs::escape_zig_ident` (`type` is a primitive type ident,
    // handled by `isZigPrimitiveIdent`, not escaped in `escape_zig_ident`).
    let i: usize = 0;
    while (i < 51) : (i += 1) {
        if (std.mem.eql(u8, ident, ZIG_KEYWORDS[i])) {
            return true;
        }
    }
    return false;
}

/// Appends the Zig-escaped form of `ident` into `out` (`@"..."` when needed).
pub fn appendEscapedZigIdent(out: *OwnedBytes, ident: []const u8): RaiiColError!void {
    if (ident.len >= 3 && bytesStartsWith(ident, "@\"") && ident[ident.len - 1] == '"') {
        out.appendSlice(ident)?;
        return;
    }
    let needs_escape = isZigKeyword(ident) || ident.len == 0;
    if (!needs_escape && isAsciiDigit(ident[0])) {
        needs_escape = true;
    }
    if (!needs_escape) {
        let i: usize = 0;
        while (i < ident.len) : (i += 1) {
            const c = ident[i];
            if (!isAsciiAlnum(c) && c != '_') {
                needs_escape = true;
                break;
            }
        }
    }
    if (!needs_escape) {
        out.appendSlice(ident)?;
        return;
    }
    out.appendSlice("@\"")?;
    let i: usize = 0;
    while (i < ident.len) : (i += 1) {
        const c = ident[i];
        if (c == '\\') {
            out.appendSlice("\\\\")?;
        } else if (c == '"') {
            out.appendSlice("\\\"")?;
        } else {
            out.appendByte(c)?;
        }
    }
    out.appendByte('"')?;
}

/// Returns a newly allocated `OwnedBytes` containing the Zig-escaped identifier.
pub fn escapeZigIdent(alloc: std.mem.Allocator, ident: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    appendEscapedZigIdent(&out, ident)?;
    return out;
}

/// Appends a sanitized identifier (ASCII alphanumeric + `_`, no leading digit) to `out`.
pub fn appendSanitizedIdent(out: *OwnedBytes, ident: []const u8): RaiiColError!void {
    if (ident.len == 0) {
        out.appendByte('_')?;
        return;
    }
    if (isAsciiDigit(ident[0])) {
        out.appendByte('_')?;
    }
    let i: usize = 0;
    while (i < ident.len) : (i += 1) {
        const c = ident[i];
        if (isAsciiAlnum(c) || c == '_') {
            out.appendByte(c)?;
        } else {
            out.appendByte('_')?;
        }
    }
}

/// Returns a newly allocated sanitized identifier string.
pub fn sanitizeIdent(alloc: std.mem.Allocator, ident: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    appendSanitizedIdent(&out, ident)?;
    return out;
}

const HEX_DIGITS: []const u8 = "0123456789abcdef";

/// Appends Zig string-literal escaped bytes (without surrounding quotes) into `out`.
pub fn appendEscapedZigString(out: *OwnedBytes, s: []const u8): RaiiColError!void {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '\\') {
            out.appendSlice("\\\\")?;
        } else if (b == '"') {
            out.appendSlice("\\\"")?;
        } else if (b == '\n') {
            out.appendSlice("\\n")?;
        } else if (b == '\r') {
            out.appendSlice("\\r")?;
        } else if (b == '\t') {
            out.appendSlice("\\t")?;
        } else if (b < 0x20 || b == 0x7F) {
            out.appendSlice("\\x")?;
            out.appendByte(HEX_DIGITS[((b >> 4) & 0x0F) as usize])?;
            out.appendByte(HEX_DIGITS[(b & 0x0F) as usize])?;
        } else {
            out.appendByte(b)?;
        }
    }
}

/// Returns a newly allocated Zig-escaped string literal body (without quotes).
pub fn escapeZigString(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    appendEscapedZigString(&out, s)?;
    return out;
}

/// Returns `true` if `name` is an ALL_CAPS constant identifier (`len >= 2`, at least one uppercase).
pub fn isAllCapsConstIdent(name: []const u8): bool {
    if (name.len < 2) return false;
    let has_upper = false;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        const c = name[i];
        if (c >= 'A' && c <= 'Z') {
            has_upper = true;
        } else if (!isAsciiDigit(c) && c != '_') {
            return false;
        }
    }
    return has_upper;
}

/// Returns `true` if `name` is a Zig arbitrary-bit-width integer type (`u1`..`u128`, `i1`..`i128`).
pub fn isZigArbitraryIntTypeName(name: []const u8): bool {
    if (name.len < 2 || (name[0] != 'u' && name[0] != 'i')) {
        return false;
    }
    const digits = name[1..];
    if (digits.len == 0 || digits[0] == '0' || digits.len > 3) {
        return false;
    }
    let val: u32 = 0;
    let i: usize = 0;
    while (i < digits.len) : (i += 1) {
        if (!isAsciiDigit(digits[i])) return false;
        val = val * 10 + ((digits[i] - '0') as u32);
    }
    return val >= 1 && val <= 128;
}

/// Returns `true` if `name` is a Zig built-in primitive type identifier that cannot be
/// shadowed as a bare local variable name in Zig 0.17.
pub fn isZigPrimitiveIdent(name: []const u8): bool {
    if (name.len >= 2 && (name[0] == 'u' || name[0] == 'i')) {
        const rest = name[1..];
        if (rest.len >= 1 && rest.len <= 5) {
            let all_digits = true;
            let val: u32 = 0;
            let i: usize = 0;
            while (i < rest.len) : (i += 1) {
                if (!isAsciiDigit(rest[i])) {
                    all_digits = false;
                    break;
                }
                val = val * 10 + ((rest[i] - '0') as u32);
            }
            if (all_digits && (std.mem.eql(u8, rest, "0") || rest[0] != '0') && val <= 65535) {
                return true;
            }
        }
    }
    const prims: [25]([]const u8) = [
        "f16", "f32", "f64", "f80", "f128",
        "isize", "usize",
        "c_char", "c_short", "c_ushort", "c_int", "c_uint",
        "c_long", "c_ulong", "c_longlong", "c_ulonglong", "c_longdouble",
        "bool", "void", "anyopaque", "anyerror", "anytype",
        "noreturn", "comptime_int", "comptime_float",
    ];
    let i: usize = 0;
    while (i < prims.len) : (i += 1) {
        if (std.mem.eql(u8, name, prims[i])) {
            return true;
        }
    }
    return false;
}

// ============================================================================
// Zig Escape Lowering (`cpc/src/codegen/zig_escape.rs` 1:1 port)
// ============================================================================

/// Strips redundant `comptime` keywords from an inline Zig/CP expression string while
/// preserving string literals. 1:1 port of `zig_escape.rs::strip_redundant_comptime`.
pub fn stripRedundantComptime(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    let res = OwnedBytes.init(alloc);
    res.reserve(s.len)?;
    const n = s.len;
    let i: usize = 0;
    let in_str = false;
    let str_char: u8 = ' ';

    while (i < n) {
        const c = s[i];
        if (in_str) {
            res.appendByte(c)?;
            if (c == '\\' && i + 1 < n) {
                i += 1;
                res.appendByte(s[i])?;
            } else if (c == str_char) {
                in_str = false;
            }
            i += 1;
            continue;
        }

        if (c == '"' || c == '\'') {
            in_str = true;
            str_char = c;
            res.appendByte(c)?;
            i += 1;
            continue;
        }

        if (i + 8 <= n && std.mem.eql(u8, s[i .. i + 8], "comptime")) {
            const prev_ok = i == 0
                || (!isAsciiAlnum(s[i - 1])
                    && s[i - 1] != '_'
                    && s[i - 1] != '@'
                    && s[i - 1] != '.');
            const next_ok = i + 8 == n || (!isAsciiAlnum(s[i + 8]) && s[i + 8] != '_');
            if (prev_ok && next_ok) {
                i += 8;
                if (i < n && (s[i] == ' ' || s[i] == '\t')) {
                    i += 1;
                }
                continue;
            }
        }

        res.appendByte(c)?;
        i += 1;
    }
    return res;
}

/// Lowers CP-style inline struct/union bodies (`let`/`let mut` -> `var`, `): Ret` -> `) Ret`,
/// `*!` / `[*]!?` -> `*anyopaque` / `?[*]anyopaque`, `?fn(` / `fn(` -> `?*const fn(` / `*const fn(`)
/// while respecting comments and string literals.
/// 1:1 port of `zig_escape.rs::lower_struct_body`.
pub fn lowerStructBody(alloc: std.mem.Allocator, code: []const u8): RaiiColError!OwnedBytes {
    let res = OwnedBytes.init(alloc);
    res.reserve(code.len)?;
    const n = code.len;
    let i: usize = 0;
    let in_str = false;
    let str_char: u8 = ' ';
    let in_line_comment = false;
    let in_block_comment = false;

    while (i < n) {
        const c = code[i];

        // 1. Comments
        if (in_line_comment) {
            res.appendByte(c)?;
            if (c == '\n') {
                in_line_comment = false;
            }
            i += 1;
            continue;
        }
        if (in_block_comment) {
            res.appendByte(c)?;
            if (c == '*' && i + 1 < n && code[i + 1] == '/') {
                res.appendByte('/')?;
                i += 2;
                in_block_comment = false;
                continue;
            }
            i += 1;
            continue;
        }

        // 2. Strings
        if (in_str) {
            res.appendByte(c)?;
            if (c == '\\' && i + 1 < n) {
                i += 1;
                res.appendByte(code[i])?;
            } else if (c == str_char) {
                in_str = false;
            }
            i += 1;
            continue;
        }

        if (c == '"' || c == '\'') {
            in_str = true;
            str_char = c;
            res.appendByte(c)?;
            i += 1;
            continue;
        }

        if (c == '/' && i + 1 < n) {
            if (code[i + 1] == '/') {
                in_line_comment = true;
                res.appendSlice("//")?;
                i += 2;
                continue;
            } else if (code[i + 1] == '*') {
                in_block_comment = true;
                res.appendSlice("/*")?;
                i += 2;
                continue;
            }
        }

        // 3. Keyword `let` / `let mut`
        if (i + 3 <= n && std.mem.eql(u8, code[i .. i + 3], "let")) {
            const prev_ok = i == 0
                || (!isAsciiAlnum(code[i - 1])
                    && code[i - 1] != '_'
                    && code[i - 1] != '@'
                    && code[i - 1] != '.');
            const next_ok = i + 3 == n || isAsciiSpace(code[i + 3]);
            if (prev_ok && next_ok) {
                i += 3;
                let j = i;
                while (j < n && (code[j] == ' ' || code[j] == '\t')) {
                    j += 1;
                }
                if (j + 3 <= n
                    && std.mem.eql(u8, code[j .. j + 3], "mut")
                    && (j + 3 == n || isAsciiSpace(code[j + 3])))
                {
                    i = j + 3;
                }
                res.appendSlice("var")?;
                continue;
            }
        }

        // 4. Return type colon in function signature: `):` followed by return type
        if (c == ')') {
            res.appendByte(')')?;
            i += 1;
            let j = i;
            while (j < n && (code[j] == ' ' || code[j] == '\t')) {
                j += 1;
            }
            if (j < n && code[j] == ':') {
                let k = j + 1;
                while (k < n && (code[k] == ' ' || code[k] == '\t')) {
                    k += 1;
                }
                if (k < n && code[k] != '(' && code[k] != '{' && code[k] != ';') {
                    if (k == j + 1) {
                        res.appendByte(' ')?;
                    }
                    i = j + 1;
                    continue;
                }
            }
            continue;
        }

        // 5. [*]!? and [*]!
        if (i + 5 <= n && std.mem.eql(u8, code[i .. i + 5], "[*]!?")) {
            res.appendSlice("?[*]anyopaque")?;
            i += 5;
            continue;
        }
        if (i + 4 <= n && std.mem.eql(u8, code[i .. i + 4], "[*]!")) {
            res.appendSlice("[*]anyopaque")?;
            i += 4;
            continue;
        }

        // 6. *!? and *!
        if (i + 3 <= n && std.mem.eql(u8, code[i .. i + 3], "*!?")) {
            res.appendSlice("?*anyopaque")?;
            i += 3;
            continue;
        }
        if (i + 2 <= n && std.mem.eql(u8, code[i .. i + 2], "*!")) {
            res.appendSlice("*anyopaque")?;
            i += 2;
            continue;
        }

        // 7. ?fn(...) and fn(...) function pointer types
        if (i + 3 <= n && std.mem.eql(u8, code[i .. i + 3], "?fn")) {
            let k = i + 3;
            while (k < n && (code[k] == ' ' || code[k] == '\t')) {
                k += 1;
            }
            if (k < n && code[k] == '(') {
                res.appendSlice("?*const fn")?;
                i = k;
                continue;
            }
        }
        if (i + 2 <= n && std.mem.eql(u8, code[i .. i + 2], "fn")) {
            const prev_ok = i == 0
                || (!isAsciiAlnum(code[i - 1])
                    && code[i - 1] != '_'
                    && code[i - 1] != '@'
                    && code[i - 1] != '.');
            if (prev_ok) {
                let k = i + 2;
                while (k < n && (code[k] == ' ' || code[k] == '\t')) {
                    k += 1;
                }
                if (k < n && code[k] == '(') {
                    const trimmed = trimRightAsciiSpaces(res.asSlice());
                    const already_ptr = bytesEndsWith(trimmed, "*const") || bytesEndsWith(trimmed, "*");
                    if (already_ptr) {
                        res.appendSlice("fn")?;
                    } else {
                        res.appendSlice("*const fn")?;
                    }
                    i = k;
                    continue;
                }
            }
        }

        res.appendByte(c)?;
        i += 1;
    }
    return res;
}
