// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — specification/inference_formats/express/Express.g4 & specification/proposals/express/a2ui_express.md
// Pure Safe CP Strict-RAII A2UI Express DSL Lexer, Recursive Descent Parser, and Schema-Driven Compiler.

const std = @import("std");
import { OwnedStr, OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

pub const EXPRESS_DEFAULT_SURFACE_ID: string = "default_surface";
pub const EXPRESS_DEFAULT_CATALOG_ID: string = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
const EXPRESS_MAX_VAR_DEPTH: usize = 32;
const EXPRESS_MAX_AUTO_ARRAY_INDEX: usize = 10000;

pub err ExpressCompileError {
    OutOfMemory,
    ParseError,
    ValidationError,
    UnknownComponent,
    UnknownFunction,
    UnknownSystemFunction,
    InvalidArgument,
    DuplicateProperty,
    MissingRequiredProperty,
    IdCollision,
    CycleDetected,
    UnsupportedInVersion,
}

pub enum ExpressTargetVersion: u8 {
    V1_0 = 0,
    V0_9 = 1,

    fn asString(): string {
        return switch (_) {
            .V1_0 => "1.0",
            .V0_9 => "0.9",
        };
    }

    fn pathKey(): string {
        return switch (_) {
            .V1_0 => "@path",
            .V0_9 => "path",
        };
    }

    fn callKey(): string {
        return switch (_) {
            .V1_0 => "@call",
            .V0_9 => "call",
        };
    }

    fn isV09(): bool {
        return _ == .V0_9;
    }
}

pub struct ExpressCompileOptions {
    pub default_surface_id: string = EXPRESS_DEFAULT_SURFACE_ID;
    pub catalog_id: string = EXPRESS_DEFAULT_CATALOG_ID;
    pub version: ExpressTargetVersion = .V1_0;
    pub pretty: bool = false;
}

pub struct ExpressCompileResult {
    pub json_array: OwnedStr;
    pub jsonl: OwnedStr;
    pub message_count: usize = 0;

    pub fn messagesJson(): string {
        return _.json_array.asSlice();
    }

    pub fn messagesJsonl(): string {
        return _.jsonl.asSlice();
    }

    pub fn deinit(*_) {
        _.json_array.deinit();
        _.jsonl.deinit();
    }

    ~init() {
        _.json_array.deinit();
        _.jsonl.deinit();
    }
}

// ============================================================================
// 1. Internal Span, UTF-8 / UAX 31 Helpers & JSON Escaping
// ============================================================================

struct ExpSpan {
    start: usize = 0;
    len: usize = 0;
}

fn spanEmpty(): ExpSpan {
    return ExpSpan{ start: 0, len: 0 };
}

fn poolSlice(pool: OwnedStr, sp: ExpSpan): string {
    const s = pool.asSlice();
    if (sp.len == 0 || sp.start > s.len || sp.start + sp.len > s.len) return "";
    return s[sp.start .. sp.start + sp.len];
}

fn poolPush(pool: *OwnedStr, text: string): ExpSpan ! ExpressCompileError {
    const start = pool.length();
    pool.appendSlice(text) catch return ExpressCompileError.OutOfMemory;
    return ExpSpan{ start: start, len: text.len };
}

fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isPathChar(c: u8): bool {
    return isAsciiAlpha(c) || isAsciiDigit(c) || c == '_' || c == '/';
}

fn utf8SeqLen(lead: u8): usize {
    if (lead < 0x80) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    if ((lead & 0xF8) == 0xF0) return 4;
    return 0;
}

fn decodeUtf8At(src: string, pos: usize): u32? {
    if (pos >= src.len) return null;
    const b0 = src[pos];
    if (b0 < 0x80) return b0 as u32;
    const n = utf8SeqLen(b0);
    if (n == 0 || pos + n > src.len) return null;
    if (n == 2) {
        const b1 = src[pos + 1];
        if ((b1 & 0xC0) != 0x80) return null;
        const cp = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
        if (cp < 0x80) return null;
        return cp;
    }
    if (n == 3) {
        const b1 = src[pos + 1];
        const b2 = src[pos + 2];
        if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) return null;
        const cp = (((b0 & 0x0F) as u32) << 12) | (((b1 & 0x3F) as u32) << 6) | ((b2 & 0x3F) as u32);
        if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) return null;
        return cp;
    }
    const b1 = src[pos + 1];
    const b2 = src[pos + 2];
    const b3 = src[pos + 3];
    if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) return null;
    const cp = (((b0 & 0x07) as u32) << 18) | (((b1 & 0x3F) as u32) << 12) | (((b2 & 0x3F) as u32) << 6) | ((b3 & 0x3F) as u32);
    if (cp < 0x10000 || cp > 0x10FFFF) return null;
    return cp;
}

fn isUax31StartCp(cp: u32): bool {
    if (cp < 0x80) {
        const c = cp as u8;
        return isAsciiAlpha(c) || c == '_';
    }
    // Exclude common Unicode whitespace and punctuation symbols outside XID_Start
    if (cp == 0x00A0 || cp == 0x00D7 || cp == 0x00F7) return false;
    if (cp >= 0x2000 && cp <= 0x206F) return false;
    if (cp >= 0x3000 && cp <= 0x3003) return false;
    return true;
}

fn isUax31ContinueCp(cp: u32): bool {
    if (cp < 0x80) {
        const c = cp as u8;
        return isAsciiAlpha(c) || isAsciiDigit(c) || c == '_';
    }
    return isUax31StartCp(cp);
}

fn isValidUax31Ident(s: string): bool {
    if (s.len == 0) return false;
    let pos: usize = 0;
    const first_opt = decodeUtf8At(s, pos);
    const first = first_opt orelse return false;
    if (!isUax31StartCp(first)) return false;
    pos += utf8SeqLen(s[pos]);
    while (pos < s.len) {
        const cp_opt = decodeUtf8At(s, pos);
        const cp = cp_opt orelse return false;
        if (!isUax31ContinueCp(cp)) return false;
        pos += utf8SeqLen(s[pos]);
    }
    return true;
}

fn hexVal(c: u8): u32? {
    if (c >= '0' && c <= '9') return (c - '0') as u32;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u32;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u32;
    return null;
}

fn appendUtf8Cp(out: *OwnedStr, cp: u32): void ! ExpressCompileError {
    if (cp <= 0x7F) {
        out.appendByte(cp as u8) catch return ExpressCompileError.OutOfMemory;
    } else if (cp <= 0x7FF) {
        out.appendByte((0xC0 | (cp >> 6)) as u8) catch return ExpressCompileError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return ExpressCompileError.OutOfMemory;
    } else if (cp <= 0xFFFF) {
        out.appendByte((0xE0 | (cp >> 12)) as u8) catch return ExpressCompileError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return ExpressCompileError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return ExpressCompileError.OutOfMemory;
    } else if (cp <= 0x10FFFF) {
        out.appendByte((0xF0 | (cp >> 18)) as u8) catch return ExpressCompileError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 12) & 0x3F)) as u8) catch return ExpressCompileError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return ExpressCompileError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return ExpressCompileError.OutOfMemory;
    } else {
        return ExpressCompileError.ParseError;
    }
}

fn appendJsonStr(out: *OwnedStr, raw: string): void ! ExpressCompileError {
    out.appendByte('"') catch return ExpressCompileError.OutOfMemory;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return ExpressCompileError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return ExpressCompileError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return ExpressCompileError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return ExpressCompileError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return ExpressCompileError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice("\\b") catch return ExpressCompileError.OutOfMemory;
        } else if (c == 0x0c) {
            out.appendSlice("\\f") catch return ExpressCompileError.OutOfMemory;
        } else if (c < 0x20) {
            const hex = "0123456789abcdef";
            let esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(c >> 4) & 0x0F], hex[c & 0x0F] ];
            out.appendSlice(esc[0..6]) catch return ExpressCompileError.OutOfMemory;
        } else {
            out.appendByte(c) catch return ExpressCompileError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return ExpressCompileError.OutOfMemory;
}

fn parseCanonicalIndex(seg: string): usize? {
    if (seg.len == 0) return null;
    if (seg.len > 1 && seg[0] == '0') return null;
    let val: usize = 0;
    let i: usize = 0;
    while (i < seg.len) : (i += 1) {
        const c = seg[i];
        if (!isAsciiDigit(c)) return null;
        val = val * 10 + ((c - '0') as usize);
        if (val > EXPRESS_MAX_AUTO_ARRAY_INDEX) return null;
    }
    return val;
}

// ============================================================================
// 2. Express.g4 Lexer
// ============================================================================

enum ExpTokKind: u8 {
    Eof = 0,
    Ident = 1,
    SystemIdent = 2,
    Path = 3,
    Check = 4,
    StringLit = 5,
    NumberLit = 6,
    BoolTrue = 7,
    BoolFalse = 8,
    NullLit = 9,
    Underscore = 10,
    LParen = 11,
    RParen = 12,
    LBracket = 13,
    RBracket = 14,
    LBrace = 15,
    RBrace = 16,
    Comma = 17,
    Colon = 18,
    Equals = 19,
}

struct ExpToken {
    kind: ExpTokKind = .Eof;
    span: ExpSpan = ExpSpan{ start: 0, len: 0 };
}

struct ExpTokenStream {
    tokens: ManagedVec<ExpToken>;
    pool: OwnedStr;

    static fn init(alloc: std.mem.Allocator): ExpTokenStream {
        return ExpTokenStream{
            tokens: ManagedVec<ExpToken>.init(alloc),
            pool: OwnedStr.init(alloc),
        };
    }

    fn deinit(*_) {
        _.tokens.deinit();
        _.pool.deinit();
    }

    ~init() {
        _.tokens.deinit();
        _.pool.deinit();
    }
}

fn lexFormatNumber(raw: string, out: *OwnedStr): ExpSpan ! ExpressCompileError {
    const val = std.fmt.parseFloat(f64, raw) catch return ExpressCompileError.ParseError;
    if (!std.math.isFinite(val)) return ExpressCompileError.ParseError;
    const start = out.length();
    if (val == 0.0) {
        out.appendByte('0') catch return ExpressCompileError.OutOfMemory;
        return ExpSpan{ start: start, len: 1 };
    }
    const max_exact: f64 = 9007199254740991.0;
    if (val >= -max_exact && val <= max_exact && @trunc(val) == val) {
        const iv = val as i64;
        let buf: [64]u8 = undefined;
        const formatted = std.fmt.bufPrint(buf[0..], "{d}", .{iv}) catch return ExpressCompileError.ParseError;
        out.appendSlice(formatted) catch return ExpressCompileError.OutOfMemory;
        return ExpSpan{ start: start, len: formatted.len };
    }
    const abs_v = if (val < 0.0) -val else val;
    let buf: [64]u8 = undefined;
    if (abs_v < 1e-6 || abs_v >= 1e21) {
        const formatted = std.fmt.bufPrint(buf[0..], "{e}", .{val}) catch return ExpressCompileError.ParseError;
        out.appendSlice(formatted) catch return ExpressCompileError.OutOfMemory;
        return ExpSpan{ start: start, len: formatted.len };
    }
    const formatted = std.fmt.bufPrint(buf[0..], "{d}", .{val}) catch return ExpressCompileError.ParseError;
    out.appendSlice(formatted) catch return ExpressCompileError.OutOfMemory;
    return ExpSpan{ start: start, len: formatted.len };
}

fn lexUnescapeInto(src: string, start_pos: usize, end_pos: usize, out: *OwnedStr, strip_edge_newlines: bool): ExpSpan ! ExpressCompileError {
    let s_start = start_pos;
    let s_end = end_pos;
    if (strip_edge_newlines && s_start < s_end) {
        if (src[s_start] == '\r' && s_start + 1 < s_end && src[s_start + 1] == '\n') {
            s_start += 2;
        } else if (src[s_start] == '\n') {
            s_start += 1;
        }
        if (s_end > s_start && src[s_end - 1] == '\n') {
            s_end -= 1;
            if (s_end > s_start && src[s_end - 1] == '\r') {
                s_end -= 1;
            }
        }
    }
    const pool_start = out.length();
    let i = s_start;
    while (i < s_end) {
        const c = src[i];
        if (c == '\\') {
            i += 1;
            if (i >= s_end) return ExpressCompileError.ParseError;
            const esc = src[i];
            i += 1;
            if (esc == 'n') {
                out.appendByte('\n') catch return ExpressCompileError.OutOfMemory;
            } else if (esc == 't') {
                out.appendByte('\t') catch return ExpressCompileError.OutOfMemory;
            } else if (esc == 'r') {
                out.appendByte('\r') catch return ExpressCompileError.OutOfMemory;
            } else if (esc == '"') {
                out.appendByte('"') catch return ExpressCompileError.OutOfMemory;
            } else if (esc == '\\') {
                out.appendByte('\\') catch return ExpressCompileError.OutOfMemory;
            } else if (esc == '/') {
                out.appendByte('/') catch return ExpressCompileError.OutOfMemory;
            } else if (esc == 'b') {
                out.appendByte(0x08) catch return ExpressCompileError.OutOfMemory;
            } else if (esc == 'f') {
                out.appendByte(0x0c) catch return ExpressCompileError.OutOfMemory;
            } else if (esc == 'u') {
                if (i + 4 > s_end) return ExpressCompileError.ParseError;
                const d0 = hexVal(src[i]) orelse return ExpressCompileError.ParseError;
                const d1 = hexVal(src[i + 1]) orelse return ExpressCompileError.ParseError;
                const d2 = hexVal(src[i + 2]) orelse return ExpressCompileError.ParseError;
                const d3 = hexVal(src[i + 3]) orelse return ExpressCompileError.ParseError;
                i += 4;
                let cp: u32 = (d0 << 12) | (d1 << 8) | (d2 << 4) | d3;
                if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= s_end && src[i] == '\\' && src[i + 1] == 'u') {
                    const l0 = hexVal(src[i + 2]) orelse return ExpressCompileError.ParseError;
                    const l1 = hexVal(src[i + 3]) orelse return ExpressCompileError.ParseError;
                    const l2 = hexVal(src[i + 4]) orelse return ExpressCompileError.ParseError;
                    const l3 = hexVal(src[i + 5]) orelse return ExpressCompileError.ParseError;
                    const low: u32 = (l0 << 12) | (l1 << 8) | (l2 << 4) | l3;
                    if (low >= 0xDC00 && low <= 0xDFFF) {
                        i += 6;
                        cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                    }
                }
                appendUtf8Cp(out, cp)?;
            } else {
                out.appendByte('\\') catch return ExpressCompileError.OutOfMemory;
                out.appendByte(esc) catch return ExpressCompileError.OutOfMemory;
            }
        } else {
            out.appendByte(c) catch return ExpressCompileError.OutOfMemory;
            i += 1;
        }
    }
    return ExpSpan{ start: pool_start, len: out.length() - pool_start };
}

fn lexExpress(alloc: std.mem.Allocator, src: string): ExpTokenStream ! ExpressCompileError {
    let stream = ExpTokenStream.init(alloc);
    errdefer stream.deinit();

    let pos: usize = 0;
    while (pos < src.len) {
        const c = src[pos];
        // Whitespace and semicolons
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ';') {
            pos += 1;
            continue;
        }
        // Single-line comments: #, //, --
        if (c == '#') {
            while (pos < src.len && src[pos] != '\n') : (pos += 1) {}
            continue;
        }
        if (c == '/' && pos + 1 < src.len && src[pos + 1] == '/') {
            pos += 2;
            while (pos < src.len && src[pos] != '\n') : (pos += 1) {}
            continue;
        }
        if (c == '-' && pos + 1 < src.len && src[pos + 1] == '-') {
            pos += 2;
            while (pos < src.len && src[pos] != '\n') : (pos += 1) {}
            continue;
        }
        // Block comment: /* ... */
        if (c == '/' && pos + 1 < src.len && src[pos + 1] == '*') {
            pos += 2;
            let closed = false;
            while (pos + 1 < src.len) {
                if (src[pos] == '*' && src[pos + 1] == '/') {
                    pos += 2;
                    closed = true;
                    break;
                }
                pos += 1;
            }
            if (!closed) return ExpressCompileError.ParseError;
            continue;
        }

        // Single-char punctuation
        if (c == '(') {
            stream.tokens.push(ExpToken{ kind: .LParen }) catch return ExpressCompileError.OutOfMemory;
            pos += 1;
            continue;
        }
        if (c == ')') {
            stream.tokens.push(ExpToken{ kind: .RParen }) catch return ExpressCompileError.OutOfMemory;
            pos += 1;
            continue;
        }
        if (c == '[') {
            stream.tokens.push(ExpToken{ kind: .LBracket }) catch return ExpressCompileError.OutOfMemory;
            pos += 1;
            continue;
        }
        if (c == ']') {
            stream.tokens.push(ExpToken{ kind: .RBracket }) catch return ExpressCompileError.OutOfMemory;
            pos += 1;
            continue;
        }
        if (c == '{') {
            stream.tokens.push(ExpToken{ kind: .LBrace }) catch return ExpressCompileError.OutOfMemory;
            pos += 1;
            continue;
        }
        if (c == '}') {
            stream.tokens.push(ExpToken{ kind: .RBrace }) catch return ExpressCompileError.OutOfMemory;
            pos += 1;
            continue;
        }
        if (c == ',') {
            stream.tokens.push(ExpToken{ kind: .Comma }) catch return ExpressCompileError.OutOfMemory;
            pos += 1;
            continue;
        }
        if (c == ':') {
            stream.tokens.push(ExpToken{ kind: .Colon }) catch return ExpressCompileError.OutOfMemory;
            pos += 1;
            continue;
        }
        if (c == '=') {
            stream.tokens.push(ExpToken{ kind: .Equals }) catch return ExpressCompileError.OutOfMemory;
            pos += 1;
            continue;
        }

        // Raw strings: r"""...""", R"""...""", r"...", R"..."
        if ((c == 'r' || c == 'R') && pos + 1 < src.len && src[pos + 1] == '"') {
            if (pos + 3 < src.len && src[pos + 2] == '"' && src[pos + 3] == '"') {
                pos += 4;
                const content_start = pos;
                let found = false;
                while (pos + 2 < src.len) {
                    if (src[pos] == '"' && src[pos + 1] == '"' && src[pos + 2] == '"') {
                        const sp = poolPush(*stream.pool, src[content_start..pos])?;
                        stream.tokens.push(ExpToken{ kind: .StringLit, span: sp }) catch return ExpressCompileError.OutOfMemory;
                        pos += 3;
                        found = true;
                        break;
                    }
                    pos += 1;
                }
                if (!found) return ExpressCompileError.ParseError;
                continue;
            }
            pos += 2;
            const content_start = pos;
            let found = false;
            while (pos < src.len) {
                const ch = src[pos];
                if (ch == '\r' || ch == '\n') return ExpressCompileError.ParseError;
                if (ch == '"') {
                    const sp = poolPush(*stream.pool, src[content_start..pos])?;
                    stream.tokens.push(ExpToken{ kind: .StringLit, span: sp }) catch return ExpressCompileError.OutOfMemory;
                    pos += 1;
                    found = true;
                    break;
                }
                pos += 1;
            }
            if (!found) return ExpressCompileError.ParseError;
            continue;
        }

        // Triple-quoted & standard strings: """...""" or "..."
        if (c == '"') {
            if (pos + 2 < src.len && src[pos + 1] == '"' && src[pos + 2] == '"') {
                pos += 3;
                const content_start = pos;
                let found = false;
                while (pos + 2 < src.len) {
                    if (src[pos] == '\\') {
                        pos += 2;
                        continue;
                    }
                    if (src[pos] == '"' && src[pos + 1] == '"' && src[pos + 2] == '"') {
                        const sp = lexUnescapeInto(src, content_start, pos, *stream.pool, false)?;
                        stream.tokens.push(ExpToken{ kind: .StringLit, span: sp }) catch return ExpressCompileError.OutOfMemory;
                        pos += 3;
                        found = true;
                        break;
                    }
                    pos += 1;
                }
                if (!found) return ExpressCompileError.ParseError;
                continue;
            }
            pos += 1;
            const content_start = pos;
            let found = false;
            while (pos < src.len) {
                if (src[pos] == '\\') {
                    pos += 2;
                    continue;
                }
                if (src[pos] == '"') {
                    const sp = lexUnescapeInto(src, content_start, pos, *stream.pool, true)?;
                    stream.tokens.push(ExpToken{ kind: .StringLit, span: sp }) catch return ExpressCompileError.OutOfMemory;
                    pos += 1;
                    found = true;
                    break;
                }
                pos += 1;
            }
            if (!found) return ExpressCompileError.ParseError;
            continue;
        }

        // Data binding path: '$' [a-zA-Z0-9_/]*
        if (c == '$') {
            pos += 1;
            const path_start = pos;
            while (pos < src.len && isPathChar(src[pos])) : (pos += 1) {}
            const sp = poolPush(*stream.pool, src[path_start..pos])?;
            stream.tokens.push(ExpToken{ kind: .Path, span: sp }) catch return ExpressCompileError.OutOfMemory;
            continue;
        }

        // Validation check: '?' IDENTIFIER
        if (c == '?') {
            pos += 1;
            const chk_start = pos;
            const first_opt = decodeUtf8At(src, pos);
            const first = first_opt orelse return ExpressCompileError.ParseError;
            if (!isUax31StartCp(first)) return ExpressCompileError.ParseError;
            pos += utf8SeqLen(src[pos]);
            while (pos < src.len) {
                const cp_opt = decodeUtf8At(src, pos);
                if (cp := cp_opt) {
                    if (!isUax31ContinueCp(cp)) break;
                    pos += utf8SeqLen(src[pos]);
                } else {
                    break;
                }
            }
            const sp = poolPush(*stream.pool, src[chk_start..pos])?;
            stream.tokens.push(ExpToken{ kind: .Check, span: sp }) catch return ExpressCompileError.OutOfMemory;
            continue;
        }

        // System function identifier: '@' IDENTIFIER
        if (c == '@') {
            const sys_start = pos;
            pos += 1;
            const first_opt = decodeUtf8At(src, pos);
            const first = first_opt orelse return ExpressCompileError.ParseError;
            if (!isUax31StartCp(first)) return ExpressCompileError.ParseError;
            pos += utf8SeqLen(src[pos]);
            while (pos < src.len) {
                const cp_opt = decodeUtf8At(src, pos);
                if (cp := cp_opt) {
                    if (!isUax31ContinueCp(cp)) break;
                    pos += utf8SeqLen(src[pos]);
                } else {
                    break;
                }
            }
            const sp = poolPush(*stream.pool, src[sys_start..pos])?;
            stream.tokens.push(ExpToken{ kind: .SystemIdent, span: sp }) catch return ExpressCompileError.OutOfMemory;
            continue;
        }

        // Number: [+-]? ([0-9]+ ('.' [0-9]*)? | '.' [0-9]+) ([eE] [+-]? [0-9]+)?
        const is_num_start = isAsciiDigit(c)
            || (c == '.' && pos + 1 < src.len && isAsciiDigit(src[pos + 1]))
            || ((c == '+' || c == '-') && pos + 1 < src.len
                && (isAsciiDigit(src[pos + 1]) || (src[pos + 1] == '.' && pos + 2 < src.len && isAsciiDigit(src[pos + 2]))));
        if (is_num_start) {
            const num_start = pos;
            if (src[pos] == '+' || src[pos] == '-') pos += 1;
            if (pos < src.len && src[pos] == '.') {
                pos += 1;
                while (pos < src.len && isAsciiDigit(src[pos])) : (pos += 1) {}
            } else {
                while (pos < src.len && isAsciiDigit(src[pos])) : (pos += 1) {}
                if (pos < src.len && src[pos] == '.') {
                    pos += 1;
                    while (pos < src.len && isAsciiDigit(src[pos])) : (pos += 1) {}
                }
            }
            if (pos < src.len && (src[pos] == 'e' || src[pos] == 'E')) {
                let exp_pos = pos + 1;
                if (exp_pos < src.len && (src[exp_pos] == '+' || src[exp_pos] == '-')) {
                    exp_pos += 1;
                }
                if (exp_pos < src.len && isAsciiDigit(src[exp_pos])) {
                    pos = exp_pos;
                    while (pos < src.len && isAsciiDigit(src[pos])) : (pos += 1) {}
                }
            }
            const sp = lexFormatNumber(src[num_start..pos], *stream.pool)?;
            stream.tokens.push(ExpToken{ kind: .NumberLit, span: sp }) catch return ExpressCompileError.OutOfMemory;
            continue;
        }

        // UAX 31 Identifier / Keyword / Underscore
        const id_cp_opt = decodeUtf8At(src, pos);
        if (id_cp := id_cp_opt) {
            if (isUax31StartCp(id_cp)) {
                const id_start = pos;
                pos += utf8SeqLen(src[pos]);
                while (pos < src.len) {
                    const cp_opt = decodeUtf8At(src, pos);
                    if (cp := cp_opt) {
                        if (!isUax31ContinueCp(cp)) break;
                        pos += utf8SeqLen(src[pos]);
                    } else {
                        break;
                    }
                }
                const word = src[id_start..pos];
                if (std.mem.eql(u8, word, "true")) {
                    stream.tokens.push(ExpToken{ kind: .BoolTrue }) catch return ExpressCompileError.OutOfMemory;
                } else if (std.mem.eql(u8, word, "false")) {
                    stream.tokens.push(ExpToken{ kind: .BoolFalse }) catch return ExpressCompileError.OutOfMemory;
                } else if (std.mem.eql(u8, word, "null")) {
                    stream.tokens.push(ExpToken{ kind: .NullLit }) catch return ExpressCompileError.OutOfMemory;
                } else if (std.mem.eql(u8, word, "_")) {
                    stream.tokens.push(ExpToken{ kind: .Underscore }) catch return ExpressCompileError.OutOfMemory;
                } else {
                    const sp = poolPush(*stream.pool, word)?;
                    stream.tokens.push(ExpToken{ kind: .Ident, span: sp }) catch return ExpressCompileError.OutOfMemory;
                }
                continue;
            }
        }

        return ExpressCompileError.ParseError;
    }

    stream.tokens.push(ExpToken{ kind: .Eof }) catch return ExpressCompileError.OutOfMemory;
    return stream;
}

// ============================================================================
// 3. Express AST & Recursive Descent Parser
// ============================================================================

enum ExpNodeKind: u8 {
    NullVal = 0,
    BoolVal = 1,
    NumberVal = 2,
    StringVal = 3,
    PathVal = 4,
    SkipVal = 5,
    VarRef = 6,
    ArrayVal = 7,
    MapVal = 8,
    CheckVal = 9,
    CallVal = 10,
}

struct ExpNode {
    kind: ExpNodeKind = .NullVal;
    span: ExpSpan = ExpSpan{ start: 0, len: 0 };
    bool_val: bool = false;
    is_system: bool = false;
    child_start: usize = 0;
    child_len: usize = 0;
}

struct ExpMapEntry {
    key: ExpSpan;
    val_node: u32;
}

struct ExpCallArg {
    is_named: bool = false;
    name: ExpSpan = ExpSpan{ start: 0, len: 0 };
    val_node: u32 = 0;
}

struct ExpStmt {
    is_assign: bool = false;
    is_path_target: bool = false;
    target: ExpSpan = ExpSpan{ start: 0, len: 0 };
    expr_node: u32 = 0;
}

struct ExpAst {
    alloc: std.mem.Allocator;
    nodes: ManagedVec<ExpNode>;
    elem_ids: ManagedVec<u32>;
    map_entries: ManagedVec<ExpMapEntry>;
    call_args: ManagedVec<ExpCallArg>;
    stmts: ManagedVec<ExpStmt>;

    static fn init(alloc: std.mem.Allocator): ExpAst {
        return ExpAst{
            alloc: alloc,
            nodes: ManagedVec<ExpNode>.init(alloc),
            elem_ids: ManagedVec<u32>.init(alloc),
            map_entries: ManagedVec<ExpMapEntry>.init(alloc),
            call_args: ManagedVec<ExpCallArg>.init(alloc),
            stmts: ManagedVec<ExpStmt>.init(alloc),
        };
    }

    fn pushNode(*_, node: ExpNode): u32 ! ExpressCompileError {
        const idx = _.nodes.length() as u32;
        _.nodes.push(node) catch return ExpressCompileError.OutOfMemory;
        return idx;
    }

    fn deinit(*_) {
        _.nodes.deinit();
        _.elem_ids.deinit();
        _.map_entries.deinit();
        _.call_args.deinit();
        _.stmts.deinit();
    }

    ~init() {
        _.nodes.deinit();
        _.elem_ids.deinit();
        _.map_entries.deinit();
        _.call_args.deinit();
        _.stmts.deinit();
    }
}

struct ExpParser {
    tokens: []const ExpToken;
    pos: usize = 0;
    ast: ExpAst;

    static fn init(alloc: std.mem.Allocator, tokens: []const ExpToken): ExpParser {
        return ExpParser{
            tokens: tokens,
            pos: 0,
            ast: ExpAst.init(alloc),
        };
    }

    fn peek(offset: usize): ExpToken {
        const idx = _.pos + offset;
        if (idx >= _.tokens.len) return ExpToken{ kind: .Eof };
        return _.tokens[idx];
    }

    fn advance(*_): ExpToken {
        const tok = _.peek(0);
        if (_.pos < _.tokens.len) _.pos += 1;
        return tok;
    }

    fn expect(*_, kind: ExpTokKind): ExpToken ! ExpressCompileError {
        const tok = _.peek(0);
        if (tok.kind != kind) return ExpressCompileError.ParseError;
        return _.advance();
    }

    fn parseProgram(*_): void ! ExpressCompileError {
        if (_.peek(0).kind == .Eof) return ExpressCompileError.ParseError;
        while (_.peek(0).kind != .Eof) {
            const stmt = _.parseStatement()?;
            _.ast.stmts.push(stmt) catch return ExpressCompileError.OutOfMemory;
        }
    }

    fn parseStatement(*_): ExpStmt ! ExpressCompileError {
        const t0 = _.peek(0);
        const t1 = _.peek(1);
        if ((t0.kind == .Ident || t0.kind == .Path) && t1.kind == .Equals) {
            * = _.advance();
            * = _.advance();
            const expr_id = _.parseExpression()?;
            return ExpStmt{
                is_assign: true,
                is_path_target: t0.kind == .Path,
                target: t0.span,
                expr_node: expr_id,
            };
        }
        const expr_id = _.parseExpression()?;
        return ExpStmt{
            is_assign: false,
            is_path_target: false,
            target: spanEmpty(),
            expr_node: expr_id,
        };
    }

    fn parseExpression(*_): u32 ! ExpressCompileError {
        const t0 = _.peek(0);
        if (t0.kind == .LBracket) return _.parseArray();
        if (t0.kind == .LBrace) return _.parseMap();
        if (t0.kind == .Path) {
            * = _.advance();
            return _.ast.pushNode(ExpNode{ kind: .PathVal, span: t0.span });
        }
        if (t0.kind == .Check) return _.parseCheck();
        if (t0.kind == .SystemIdent) {
            if (_.peek(1).kind != .LParen) return ExpressCompileError.ParseError;
            return _.parseCall(true);
        }
        if (t0.kind == .Ident) {
            if (_.peek(1).kind == .LParen) {
                return _.parseCall(false);
            }
            * = _.advance();
            return _.ast.pushNode(ExpNode{ kind: .VarRef, span: t0.span });
        }
        if (t0.kind == .Underscore) {
            * = _.advance();
            return _.ast.pushNode(ExpNode{ kind: .SkipVal });
        }
        if (t0.kind == .StringLit) {
            * = _.advance();
            return _.ast.pushNode(ExpNode{ kind: .StringVal, span: t0.span });
        }
        if (t0.kind == .NumberLit) {
            * = _.advance();
            return _.ast.pushNode(ExpNode{ kind: .NumberVal, span: t0.span });
        }
        if (t0.kind == .BoolTrue) {
            * = _.advance();
            return _.ast.pushNode(ExpNode{ kind: .BoolVal, bool_val: true });
        }
        if (t0.kind == .BoolFalse) {
            * = _.advance();
            return _.ast.pushNode(ExpNode{ kind: .BoolVal, bool_val: false });
        }
        if (t0.kind == .NullLit) {
            * = _.advance();
            return _.ast.pushNode(ExpNode{ kind: .NullVal });
        }
        return ExpressCompileError.ParseError;
    }

    fn parseArray(*_): u32 ! ExpressCompileError {
        * = _.expect(.LBracket)?;
        let local = ManagedVec<u32>.init(_.ast.alloc);
        defer local.deinit();

        if (_.peek(0).kind != .RBracket) {
            if (_.peek(0).kind == .Comma) return ExpressCompileError.ParseError;
            while (true) {
                const elem = _.parseExpression()?;
                local.push(elem) catch return ExpressCompileError.OutOfMemory;
                if (_.peek(0).kind == .Comma) {
                    * = _.advance();
                    if (_.peek(0).kind == .RBracket) break;
                } else {
                    break;
                }
            }
        }
        * = _.expect(.RBracket)?;
        const start = _.ast.elem_ids.length();
        const items = local.asSlice();
        _.ast.elem_ids.appendSlice(items) catch return ExpressCompileError.OutOfMemory;
        return _.ast.pushNode(ExpNode{
            kind: .ArrayVal,
            child_start: start,
            child_len: items.len,
        });
    }

    fn parseMap(*_): u32 ! ExpressCompileError {
        * = _.expect(.LBrace)?;
        let local = ManagedVec<ExpMapEntry>.init(_.ast.alloc);
        defer local.deinit();

        if (_.peek(0).kind != .RBrace) {
            if (_.peek(0).kind == .Comma) return ExpressCompileError.ParseError;
            while (true) {
                const key_tok = _.peek(0);
                let key_span = spanEmpty();
                if (key_tok.kind == .Ident || key_tok.kind == .StringLit) {
                    * = _.advance();
                    key_span = key_tok.span;
                } else {
                    return ExpressCompileError.ParseError;
                }
                * = _.expect(.Colon)?;
                const val_id = _.parseExpression()?;
                local.push(ExpMapEntry{ key: key_span, val_node: val_id }) catch return ExpressCompileError.OutOfMemory;
                if (_.peek(0).kind == .Comma) {
                    * = _.advance();
                    if (_.peek(0).kind == .RBrace) break;
                } else {
                    break;
                }
            }
        }
        * = _.expect(.RBrace)?;
        const start = _.ast.map_entries.length();
        const items = local.asSlice();
        _.ast.map_entries.appendSlice(items) catch return ExpressCompileError.OutOfMemory;
        return _.ast.pushNode(ExpNode{
            kind: .MapVal,
            child_start: start,
            child_len: items.len,
        });
    }

    fn parseCheck(*_): u32 ! ExpressCompileError {
        const tok = _.advance();
        let local = ManagedVec<u32>.init(_.ast.alloc);
        defer local.deinit();

        if (_.peek(0).kind == .LParen) {
            * = _.advance();
            if (_.peek(0).kind != .RParen) {
                if (_.peek(0).kind == .Comma) return ExpressCompileError.ParseError;
                while (true) {
                    const arg_id = _.parseExpression()?;
                    local.push(arg_id) catch return ExpressCompileError.OutOfMemory;
                    if (_.peek(0).kind == .Comma) {
                        * = _.advance();
                        if (_.peek(0).kind == .RParen) break;
                    } else {
                        break;
                    }
                }
            }
            * = _.expect(.RParen)?;
        }
        const start = _.ast.elem_ids.length();
        const items = local.asSlice();
        _.ast.elem_ids.appendSlice(items) catch return ExpressCompileError.OutOfMemory;
        return _.ast.pushNode(ExpNode{
            kind: .CheckVal,
            span: tok.span,
            child_start: start,
            child_len: items.len,
        });
    }

    fn parseCall(*_, is_system: bool): u32 ! ExpressCompileError {
        const name_tok = _.advance();
        * = _.expect(.LParen)?;
        let local = ManagedVec<ExpCallArg>.init(_.ast.alloc);
        defer local.deinit();

        if (_.peek(0).kind != .RParen) {
            if (_.peek(0).kind == .Comma) return ExpressCompileError.ParseError;
            while (true) {
                if (_.peek(0).kind == .Ident && _.peek(1).kind == .Equals) {
                    const k_tok = _.advance();
                    * = _.advance();
                    const v_id = _.parseExpression()?;
                    local.push(ExpCallArg{
                        is_named: true,
                        name: k_tok.span,
                        val_node: v_id,
                    }) catch return ExpressCompileError.OutOfMemory;
                } else {
                    const v_id = _.parseExpression()?;
                    local.push(ExpCallArg{
                        is_named: false,
                        name: spanEmpty(),
                        val_node: v_id,
                    }) catch return ExpressCompileError.OutOfMemory;
                }
                if (_.peek(0).kind == .Comma) {
                    * = _.advance();
                    if (_.peek(0).kind == .RParen) break;
                } else {
                    break;
                }
            }
        }
        * = _.expect(.RParen)?;
        const start = _.ast.call_args.length();
        const items = local.asSlice();
        _.ast.call_args.appendSlice(items) catch return ExpressCompileError.OutOfMemory;
        return _.ast.pushNode(ExpNode{
            kind: .CallVal,
            span: name_tok.span,
            is_system: is_system,
            child_start: start,
            child_len: items.len,
        });
    }

    fn deinit(*_) {
        _.ast.deinit();
    }

    ~init() {
        _.ast.deinit();
    }
}

// ============================================================================
// 4. Flat RAII JSON Value Arena (for DataModel Folding & Serialization)
// ============================================================================

enum JValKind: u8 {
    JNull = 0,
    JBool = 1,
    JNum = 2,
    JStr = 3,
    JArr = 4,
    JObj = 5,
}

struct JNode {
    kind: JValKind = .JNull;
    bool_val: bool = false;
    span: ExpSpan = ExpSpan{ start: 0, len: 0 };
    head: u32 = 0;
    tail: u32 = 0;
    count: usize = 0;
}

struct JEntry {
    key: ExpSpan = ExpSpan{ start: 0, len: 0 };
    val: u32 = 0;
    next: u32 = 0;
}

struct JsonArena {
    nodes: ManagedVec<JNode>;
    entries: ManagedVec<JEntry>;
    pool: OwnedStr;

    static fn init(alloc: std.mem.Allocator): JsonArena ! ExpressCompileError {
        let a = JsonArena{
            nodes: ManagedVec<JNode>.init(alloc),
            entries: ManagedVec<JEntry>.init(alloc),
            pool: OwnedStr.init(alloc),
        };
        errdefer a.deinit();
        // Sentinel entry at index 0 so 0 means NONE
        a.entries.push(JEntry{}) catch return ExpressCompileError.OutOfMemory;
        return a;
    }

    fn addNull(*_): u32 ! ExpressCompileError {
        const idx = _.nodes.length() as u32;
        _.nodes.push(JNode{ kind: .JNull }) catch return ExpressCompileError.OutOfMemory;
        return idx;
    }

    fn addBool(*_, v: bool): u32 ! ExpressCompileError {
        const idx = _.nodes.length() as u32;
        _.nodes.push(JNode{ kind: .JBool, bool_val: v }) catch return ExpressCompileError.OutOfMemory;
        return idx;
    }

    fn addNum(*_, raw: string): u32 ! ExpressCompileError {
        const sp = poolPush(*_.pool, raw)?;
        const idx = _.nodes.length() as u32;
        _.nodes.push(JNode{ kind: .JNum, span: sp }) catch return ExpressCompileError.OutOfMemory;
        return idx;
    }

    fn addStr(*_, text: string): u32 ! ExpressCompileError {
        const sp = poolPush(*_.pool, text)?;
        const idx = _.nodes.length() as u32;
        _.nodes.push(JNode{ kind: .JStr, span: sp }) catch return ExpressCompileError.OutOfMemory;
        return idx;
    }

    fn addArr(*_): u32 ! ExpressCompileError {
        const idx = _.nodes.length() as u32;
        _.nodes.push(JNode{ kind: .JArr }) catch return ExpressCompileError.OutOfMemory;
        return idx;
    }

    fn addObj(*_): u32 ! ExpressCompileError {
        const idx = _.nodes.length() as u32;
        _.nodes.push(JNode{ kind: .JObj }) catch return ExpressCompileError.OutOfMemory;
        return idx;
    }

    fn arrPush(*_, arr_id: u32, val_id: u32): void ! ExpressCompileError {
        const e_idx = _.entries.length() as u32;
        _.entries.push(JEntry{ key: spanEmpty(), val: val_id, next: 0 }) catch return ExpressCompileError.OutOfMemory;
        let node_ptr = _.nodes.atMut(arr_id as usize) orelse return ExpressCompileError.ValidationError;
        if (node_ptr.tail == 0) {
            node_ptr.head = e_idx;
            node_ptr.tail = e_idx;
        } else {
            let tail_ptr = _.entries.atMut(node_ptr.tail as usize) orelse return ExpressCompileError.ValidationError;
            tail_ptr.next = e_idx;
            node_ptr.tail = e_idx;
        }
        node_ptr.count += 1;
    }

    fn arrGet(arr_id: u32, idx: usize): u32? {
        const node = _.nodes.get(arr_id as usize) orelse return null;
        if (node.kind != .JArr || idx >= node.count) return null;
        let cur = node.head;
        let i: usize = 0;
        while (cur != 0) {
            const ent = _.entries.get(cur as usize) orelse return null;
            if (i == idx) return ent.val;
            cur = ent.next;
            i += 1;
        }
        return null;
    }

    fn arrSet(*_, arr_id: u32, idx: usize, val_id: u32): void ! ExpressCompileError {
        const node_opt = _.nodes.get(arr_id as usize);
        const node = node_opt orelse return ExpressCompileError.ValidationError;
        if (node.kind != .JArr) return ExpressCompileError.ValidationError;
        while (_.nodes.items[arr_id as usize].count <= idx) {
            const null_id = _.addNull()?;
            _.arrPush(arr_id, null_id)?;
        }
        let cur = _.nodes.items[arr_id as usize].head;
        let i: usize = 0;
        while (cur != 0) {
            if (i == idx) {
                let ent_ptr = _.entries.atMut(cur as usize) orelse return ExpressCompileError.ValidationError;
                ent_ptr.val = val_id;
                return;
            }
            cur = _.entries.items[cur as usize].next;
            i += 1;
        }
    }

    fn objGet(obj_id: u32, key: string): u32? {
        const node = _.nodes.get(obj_id as usize) orelse return null;
        if (node.kind != .JObj) return null;
        let cur = node.head;
        while (cur != 0) {
            const ent = _.entries.get(cur as usize) orelse return null;
            if (std.mem.eql(u8, poolSlice(_.pool, ent.key), key)) {
                return ent.val;
            }
            cur = ent.next;
        }
        return null;
    }

    fn objSet(*_, obj_id: u32, key: string, val_id: u32): void ! ExpressCompileError {
        const node_opt = _.nodes.get(obj_id as usize);
        const node = node_opt orelse return ExpressCompileError.ValidationError;
        if (node.kind != .JObj) return ExpressCompileError.ValidationError;
        let cur = node.head;
        while (cur != 0) {
            const ent = _.entries.items[cur as usize];
            if (std.mem.eql(u8, poolSlice(_.pool, ent.key), key)) {
                let ent_ptr = _.entries.atMut(cur as usize) orelse return ExpressCompileError.ValidationError;
                ent_ptr.val = val_id;
                return;
            }
            cur = ent.next;
        }
        const k_sp = poolPush(*_.pool, key)?;
        const e_idx = _.entries.length() as u32;
        _.entries.push(JEntry{ key: k_sp, val: val_id, next: 0 }) catch return ExpressCompileError.OutOfMemory;
        let node_ptr = _.nodes.atMut(obj_id as usize) orelse return ExpressCompileError.ValidationError;
        if (node_ptr.tail == 0) {
            node_ptr.head = e_idx;
            node_ptr.tail = e_idx;
        } else {
            let tail_ptr = _.entries.atMut(node_ptr.tail as usize) orelse return ExpressCompileError.ValidationError;
            tail_ptr.next = e_idx;
            node_ptr.tail = e_idx;
        }
        node_ptr.count += 1;
    }

    fn setDataPath(*_, root_obj: u32, path: string, val_id: u32): void ! ExpressCompileError {
        // Strip leading/trailing slashes
        let p = path;
        while (p.len > 0 && p[0] == '/') p = p[1..];
        while (p.len > 0 && p[p.len - 1] == '/') p = p[0 .. p.len - 1];
        if (p.len == 0) {
            // Root replacement: must be an object
            const v_node = _.nodes.get(val_id as usize) orelse return ExpressCompileError.ValidationError;
            if (v_node.kind != .JObj) return ExpressCompileError.ValidationError;
            // Copy entries from val_id into root_obj (replacing root_obj contents)
            let root_ptr = _.nodes.atMut(root_obj as usize) orelse return ExpressCompileError.ValidationError;
            root_ptr.head = v_node.head;
            root_ptr.tail = v_node.tail;
            root_ptr.count = v_node.count;
            return;
        }

        // Split path into segments
        let seg_starts = ManagedVec<usize>.init(_.nodes.alloc);
        defer seg_starts.deinit();
        let seg_lens = ManagedVec<usize>.init(_.nodes.alloc);
        defer seg_lens.deinit();

        let i: usize = 0;
        while (i <= p.len) {
            let j = i;
            while (j < p.len && p[j] != '/') : (j += 1) {}
            if (j > i) {
                seg_starts.push(i) catch return ExpressCompileError.OutOfMemory;
                seg_lens.push(j - i) catch return ExpressCompileError.OutOfMemory;
            }
            i = j + 1;
        }

        const n_segs = seg_starts.length();
        if (n_segs == 0) return;

        let cur_id = root_obj;
        let s_idx: usize = 0;
        while (s_idx < n_segs) : (s_idx += 1) {
            const st = seg_starts.items[s_idx];
            const ln = seg_lens.items[s_idx];
            const seg = p[st .. st + ln];
            const is_last = (s_idx + 1 == n_segs);

            const cur_kind = _.nodes.items[cur_id as usize].kind;
            if (cur_kind == .JArr) {
                const arr_idx = parseCanonicalIndex(seg) orelse return ExpressCompileError.ValidationError;
                if (is_last) {
                    _.arrSet(cur_id, arr_idx, val_id)?;
                    return;
                }
                const next_st = seg_starts.items[s_idx + 1];
                const next_ln = seg_lens.items[s_idx + 1];
                const next_seg = p[next_st .. next_st + next_ln];
                const next_is_idx = (parseCanonicalIndex(next_seg) != null);

                const existing_opt = _.arrGet(cur_id, arr_idx);
                if (ex := existing_opt) {
                    const ex_kind = _.nodes.items[ex as usize].kind;
                    if (ex_kind == .JObj || ex_kind == .JArr) {
                        cur_id = ex;
                    } else {
                        const child_id = if (next_is_idx) _.addArr()? else _.addObj()?;
                        _.arrSet(cur_id, arr_idx, child_id)?;
                        cur_id = child_id;
                    }
                } else {
                    const child_id = if (next_is_idx) _.addArr()? else _.addObj()?;
                    _.arrSet(cur_id, arr_idx, child_id)?;
                    cur_id = child_id;
                }
            } else if (cur_kind == .JObj) {
                if (is_last) {
                    _.objSet(cur_id, seg, val_id)?;
                    return;
                }
                const next_st = seg_starts.items[s_idx + 1];
                const next_ln = seg_lens.items[s_idx + 1];
                const next_seg = p[next_st .. next_st + next_ln];
                const next_is_idx = (parseCanonicalIndex(next_seg) != null);

                const existing_opt = _.objGet(cur_id, seg);
                if (ex := existing_opt) {
                    const ex_kind = _.nodes.items[ex as usize].kind;
                    if (ex_kind == .JObj || ex_kind == .JArr) {
                        cur_id = ex;
                    } else {
                        const child_id = if (next_is_idx) _.addArr()? else _.addObj()?;
                        _.objSet(cur_id, seg, child_id)?;
                        cur_id = child_id;
                    }
                } else {
                    const child_id = if (next_is_idx) _.addArr()? else _.addObj()?;
                    _.objSet(cur_id, seg, child_id)?;
                    cur_id = child_id;
                }
            } else {
                return ExpressCompileError.ValidationError;
            }
        }
    }

    fn writeJson(node_id: u32, out: *OwnedStr): void ! ExpressCompileError {
        const node = _.nodes.get(node_id as usize) orelse return ExpressCompileError.ValidationError;
        if (node.kind == .JNull) {
            out.appendSlice("null") catch return ExpressCompileError.OutOfMemory;
        } else if (node.kind == .JBool) {
            out.appendSlice(if (node.bool_val) "true" else "false") catch return ExpressCompileError.OutOfMemory;
        } else if (node.kind == .JNum) {
            out.appendSlice(poolSlice(_.pool, node.span)) catch return ExpressCompileError.OutOfMemory;
        } else if (node.kind == .JStr) {
            appendJsonStr(out, poolSlice(_.pool, node.span))?;
        } else if (node.kind == .JArr) {
            out.appendByte('[') catch return ExpressCompileError.OutOfMemory;
            let cur = node.head;
            let first = true;
            while (cur != 0) {
                const ent = _.entries.items[cur as usize];
                if (!first) out.appendByte(',') catch return ExpressCompileError.OutOfMemory;
                first = false;
                _.writeJson(ent.val, out)?;
                cur = ent.next;
            }
            out.appendByte(']') catch return ExpressCompileError.OutOfMemory;
        } else if (node.kind == .JObj) {
            out.appendByte('{') catch return ExpressCompileError.OutOfMemory;
            let cur = node.head;
            let first = true;
            while (cur != 0) {
                const ent = _.entries.items[cur as usize];
                if (!first) out.appendByte(',') catch return ExpressCompileError.OutOfMemory;
                first = false;
                appendJsonStr(out, poolSlice(_.pool, ent.key))?;
                out.appendByte(':') catch return ExpressCompileError.OutOfMemory;
                _.writeJson(ent.val, out)?;
                cur = ent.next;
            }
            out.appendByte('}') catch return ExpressCompileError.OutOfMemory;
        }
    }

    fn deinit(*_) {
        _.nodes.deinit();
        _.entries.deinit();
        _.pool.deinit();
    }

    ~init() {
        _.nodes.deinit();
        _.entries.deinit();
        _.pool.deinit();
    }
}

// ============================================================================
// 5. Schema Registry & ExpressCompiler
// ============================================================================

struct CompSig {
    name: ExpSpan;
    props_start: usize;
    props_len: usize;
    required_count: usize;
    value_prop: ExpSpan;
    checks_prop: ExpSpan;
}

struct FuncSig {
    name: ExpSpan;
    params_start: usize;
    params_len: usize;
}

struct ScopeVar {
    name: ExpSpan;
    expr_node: u32;
    is_component: bool = false;
    resolved_id: ExpSpan = ExpSpan{ start: 0, len: 0 };
}

struct ScopeDataAssign {
    path: ExpSpan;
    expr_node: u32;
}

fn isChildSlotName(prop: string): bool {
    return std.mem.eql(u8, prop, "child")
        || std.mem.eql(u8, prop, "children")
        || std.mem.eql(u8, prop, "entryPointChild")
        || std.mem.eql(u8, prop, "contentChild");
}

fn isActionSlotName(prop: string): bool {
    return std.mem.eql(u8, prop, "action");
}

pub struct ExpressCompiler {
    alloc: std.mem.Allocator;
    sig_pool: OwnedStr;
    comp_sigs: ManagedVec<CompSig>;
    comp_props: ManagedVec<ExpSpan>;
    func_sigs: ManagedVec<FuncSig>;
    func_params: ManagedVec<ExpSpan>;

    pub static fn init(alloc: std.mem.Allocator): ExpressCompiler ! ExpressCompileError {
        let c = ExpressCompiler{
            alloc: alloc,
            sig_pool: OwnedStr.init(alloc),
            comp_sigs: ManagedVec<CompSig>.init(alloc),
            comp_props: ManagedVec<ExpSpan>.init(alloc),
            func_sigs: ManagedVec<FuncSig>.init(alloc),
            func_params: ManagedVec<ExpSpan>.init(alloc),
        };
        errdefer c.deinit();
        c.registerBasicV1Catalog()?;
        return c;
    }

    fn registerBasicV1Catalog(*_): void ! ExpressCompileError {
        // 18 standard basic/v1 components
        const p_text: [2]string = [ "text", "variant" ];
        _.registerComponentSignature("Text", p_text[0..], 1)?;

        const p_button: [3]string = [ "child", "action", "variant" ];
        _.registerComponentSignature("Button", p_button[0..], 2)?;

        const p_card: [1]string = [ "child" ];
        _.registerComponentSignature("Card", p_card[0..], 1)?;

        const p_col: [3]string = [ "children", "justify", "align" ];
        _.registerComponentSignature("Column", p_col[0..], 1)?;

        const p_row: [3]string = [ "children", "justify", "align" ];
        _.registerComponentSignature("Row", p_row[0..], 1)?;

        const p_list: [3]string = [ "children", "direction", "align" ];
        _.registerComponentSignature("List", p_list[0..], 1)?;

        const p_icon: [1]string = [ "name" ];
        _.registerComponentSignature("Icon", p_icon[0..], 1)?;

        const p_image: [3]string = [ "url", "fit", "variant" ];
        _.registerComponentSignature("Image", p_image[0..], 1)?;

        const p_video: [1]string = [ "url" ];
        _.registerComponentSignature("Video", p_video[0..], 1)?;

        const p_audio: [2]string = [ "url", "description" ];
        _.registerComponentSignature("AudioPlayer", p_audio[0..], 1)?;

        const p_tabs: [1]string = [ "tabItems" ];
        _.registerComponentSignature("Tabs", p_tabs[0..], 1)?;

        const p_modal: [2]string = [ "entryPointChild", "contentChild" ];
        _.registerComponentSignature("Modal", p_modal[0..], 2)?;

        const p_div: [1]string = [ "axis" ];
        _.registerComponentSignature("Divider", p_div[0..], 0)?;

        const p_tf: [5]string = [ "label", "text", "textFieldType", "validationRegexp", "checks" ];
        _.registerComponentSignatureEx("TextField", p_tf[0..], 1, "text", "checks")?;

        const p_cb: [2]string = [ "label", "value" ];
        _.registerComponentSignatureEx("CheckBox", p_cb[0..], 2, "value", "")?;

        const p_cp: [4]string = [ "label", "options", "value", "variant" ];
        _.registerComponentSignatureEx("ChoicePicker", p_cp[0..], 0, "value", "")?;

        const p_slider: [4]string = [ "value", "min", "max", "label" ];
        _.registerComponentSignatureEx("Slider", p_slider[0..], 1, "value", "")?;

        const p_dt: [4]string = [ "value", "enableDate", "enableTime", "label" ];
        _.registerComponentSignatureEx("DateTimeInput", p_dt[0..], 1, "value", "")?;

        // Standard basic/v1 catalog functions
        const f_val: [1]string = [ "value" ];
        _.registerFunctionSignature("formatString", f_val[0..])?;
        _.registerFunctionSignature("required", f_val[0..])?;
        _.registerFunctionSignature("email", f_val[0..])?;
        _.registerFunctionSignature("not", f_val[0..])?;

        const f_url: [1]string = [ "url" ];
        _.registerFunctionSignature("openUrl", f_url[0..])?;

        const f_regex: [2]string = [ "value", "pattern" ];
        _.registerFunctionSignature("regex", f_regex[0..])?;

        const f_minmax: [3]string = [ "value", "min", "max" ];
        _.registerFunctionSignature("length", f_minmax[0..])?;
        _.registerFunctionSignature("numeric", f_minmax[0..])?;

        const f_vals: [1]string = [ "values" ];
        _.registerFunctionSignature("and", f_vals[0..])?;
        _.registerFunctionSignature("or", f_vals[0..])?;

        const f_num: [3]string = [ "value", "decimals", "grouping" ];
        _.registerFunctionSignature("formatNumber", f_num[0..])?;

        const f_cur: [4]string = [ "value", "currency", "decimals", "grouping" ];
        _.registerFunctionSignature("formatCurrency", f_cur[0..])?;

        const f_date: [2]string = [ "value", "format" ];
        _.registerFunctionSignature("formatDate", f_date[0..])?;

        const f_plur: [7]string = [ "value", "zero", "one", "two", "few", "many", "other" ];
        _.registerFunctionSignature("pluralize", f_plur[0..])?;
    }

    pub fn registerComponentSignature(*_, name: string, props: []const string, required_count: usize): void ! ExpressCompileError {
        return _.registerComponentSignatureEx(name, props, required_count, "", "");
    }

    pub fn registerComponentSignatureEx(*_, name: string, props: []const string, required_count: usize, value_prop: string, checks_prop: string): void ! ExpressCompileError {
        const name_sp = poolPush(*_.sig_pool, name)?;
        const val_sp = poolPush(*_.sig_pool, value_prop)?;
        const chk_sp = poolPush(*_.sig_pool, checks_prop)?;
        const start = _.comp_props.length();
        let i: usize = 0;
        while (i < props.len) : (i += 1) {
            const p_sp = poolPush(*_.sig_pool, props[i])?;
            _.comp_props.push(p_sp) catch return ExpressCompileError.OutOfMemory;
        }
        const sig = CompSig{
            name: name_sp,
            props_start: start,
            props_len: props.len,
            required_count: required_count,
            value_prop: val_sp,
            checks_prop: chk_sp,
        };
        // Update existing signature if already registered
        let k: usize = 0;
        while (k < _.comp_sigs.length()) : (k += 1) {
            if (std.mem.eql(u8, poolSlice(_.sig_pool, _.comp_sigs.items[k].name), name)) {
                let ptr = _.comp_sigs.atMut(k) orelse return ExpressCompileError.ValidationError;
                ptr.* = sig;
                return;
            }
        }
        _.comp_sigs.push(sig) catch return ExpressCompileError.OutOfMemory;
    }

    pub fn registerFunctionSignature(*_, name: string, params: []const string): void ! ExpressCompileError {
        const name_sp = poolPush(*_.sig_pool, name)?;
        const start = _.func_params.length();
        let i: usize = 0;
        while (i < params.len) : (i += 1) {
            const p_sp = poolPush(*_.sig_pool, params[i])?;
            _.func_params.push(p_sp) catch return ExpressCompileError.OutOfMemory;
        }
        const sig = FuncSig{
            name: name_sp,
            params_start: start,
            params_len: params.len,
        };
        let k: usize = 0;
        while (k < _.func_sigs.length()) : (k += 1) {
            if (std.mem.eql(u8, poolSlice(_.sig_pool, _.func_sigs.items[k].name), name)) {
                let ptr = _.func_sigs.atMut(k) orelse return ExpressCompileError.ValidationError;
                ptr.* = sig;
                return;
            }
        }
        _.func_sigs.push(sig) catch return ExpressCompileError.OutOfMemory;
    }

    fn findCompSig(name: string): CompSig? {
        let i: usize = 0;
        while (i < _.comp_sigs.length()) : (i += 1) {
            const sig = _.comp_sigs.items[i];
            if (std.mem.eql(u8, poolSlice(_.sig_pool, sig.name), name)) return sig;
        }
        return null;
    }

    fn findFuncSig(name: string): FuncSig? {
        let i: usize = 0;
        while (i < _.func_sigs.length()) : (i += 1) {
            const sig = _.func_sigs.items[i];
            if (std.mem.eql(u8, poolSlice(_.sig_pool, sig.name), name)) return sig;
        }
        return null;
    }

    pub fn compile(*_, source: string, opts: ExpressCompileOptions): ExpressCompileResult ! ExpressCompileError {
        let tokens = lexExpress(_.alloc, source)?;
        defer tokens.deinit();

        let parser = ExpParser.init(_.alloc, tokens.tokens.asSlice());
        defer parser.deinit();
        parser.parseProgram()?;

        let ja = JsonArena.init(_.alloc)?;
        defer ja.deinit();

        let messages = ManagedVec<u32>.init(_.alloc);
        defer messages.deinit();

        let ctx = CompileCtx.init(_.alloc, opts);
        defer ctx.deinit();

        const stmts = parser.ast.stmts.asSlice();
        let s_idx: usize = 0;
        while (s_idx < stmts.len) : (s_idx += 1) {
            const st = stmts[s_idx];
            if (st.is_assign) {
                if (st.is_path_target) {
                    ctx.data_assigns.push(ScopeDataAssign{
                        path: st.target,
                        expr_node: st.expr_node,
                    }) catch return ExpressCompileError.OutOfMemory;
                } else {
                    ctx.setVar(tokens.pool, st.target, st.expr_node)?;
                }
            } else {
                const node = parser.ast.nodes.items[st.expr_node as usize];
                if (node.kind != .CallVal) return ExpressCompileError.ValidationError;
                const call_name = poolSlice(tokens.pool, node.span);
                if (node.is_system) {
                    return ExpressCompileError.ValidationError;
                }
                if (std.mem.eql(u8, call_name, "surface")) {
                    _.flushScope(*ctx, tokens.pool, parser.ast, *ja, *messages)?;
                    _.applySurfaceStmt(*ctx, tokens.pool, parser.ast, node, opts)?;
                } else if (std.mem.eql(u8, call_name, "deleteSurface")) {
                    _.flushScope(*ctx, tokens.pool, parser.ast, *ja, *messages)?;
                    const del_msg = _.compileDeleteSurface(tokens.pool, parser.ast, node, *ja, opts)?;
                    messages.push(del_msg) catch return ExpressCompileError.OutOfMemory;
                } else {
                    _.flushScope(*ctx, tokens.pool, parser.ast, *ja, *messages)?;
                    const rpc_msg = _.compileStandaloneCall(*ctx, tokens.pool, parser.ast, node, *ja, opts)?;
                    messages.push(rpc_msg) catch return ExpressCompileError.OutOfMemory;
                }
            }
        }
        _.flushScope(*ctx, tokens.pool, parser.ast, *ja, *messages)?;

        let json_arr = OwnedStr.init(_.alloc);
        errdefer json_arr.deinit();
        let jsonl = OwnedStr.init(_.alloc);
        errdefer jsonl.deinit();

        json_arr.appendByte('[') catch return ExpressCompileError.OutOfMemory;
        let m_idx: usize = 0;
        while (m_idx < messages.length()) : (m_idx += 1) {
            if (m_idx > 0) {
                json_arr.appendByte(',') catch return ExpressCompileError.OutOfMemory;
                jsonl.appendByte('\n') catch return ExpressCompileError.OutOfMemory;
            }
            const start_pos = jsonl.length();
            ja.writeJson(messages.items[m_idx], *jsonl)?;
            json_arr.appendSlice(jsonl.asSlice()[start_pos..]) catch return ExpressCompileError.OutOfMemory;
        }
        json_arr.appendByte(']') catch return ExpressCompileError.OutOfMemory;

        return ExpressCompileResult{
            json_array: move json_arr,
            jsonl: move jsonl,
            message_count: messages.length(),
        };
    }

    pub fn compileToJsonl(*_, source: string, opts: ExpressCompileOptions): OwnedStr ! ExpressCompileError {
        let res = _.compile(source, opts)?;
        defer res.deinit();
        let out = OwnedStr.init(_.alloc);
        errdefer out.deinit();
        out.appendSlice(res.messagesJsonl()) catch return ExpressCompileError.OutOfMemory;
        return out;
    }

    fn applySurfaceStmt(ctx: *CompileCtx, tok_pool: OwnedStr, ast: ExpAst, node: ExpNode, opts: ExpressCompileOptions): void ! ExpressCompileError {
        ctx.resetScope(opts);
        const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
        let pos_idx: usize = 0;
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            const a = args[i];
            const v_node = ast.nodes.items[a.val_node as usize];
            if (a.is_named) {
                const k = poolSlice(tok_pool, a.name);
                if (std.mem.eql(u8, k, "surfaceId") || std.mem.eql(u8, k, "id")) {
                    if (v_node.kind != .StringVal) return ExpressCompileError.ValidationError;
                    ctx.surface_id.clearRetainingCapacity();
                    ctx.surface_id.appendSlice(poolSlice(tok_pool, v_node.span)) catch return ExpressCompileError.OutOfMemory;
                } else if (std.mem.eql(u8, k, "catalogId")) {
                    if (v_node.kind != .StringVal) return ExpressCompileError.ValidationError;
                    ctx.catalog_id.clearRetainingCapacity();
                    ctx.catalog_id.appendSlice(poolSlice(tok_pool, v_node.span)) catch return ExpressCompileError.OutOfMemory;
                } else if (std.mem.eql(u8, k, "sendDataModel")) {
                    if (v_node.kind != .BoolVal) return ExpressCompileError.ValidationError;
                    ctx.send_data_model = v_node.bool_val;
                } else if (std.mem.eql(u8, k, "update")) {
                    if (v_node.kind != .BoolVal) return ExpressCompileError.ValidationError;
                    ctx.is_update = v_node.bool_val;
                } else {
                    return ExpressCompileError.ValidationError;
                }
            } else {
                if (pos_idx == 0) {
                    if (v_node.kind != .StringVal) return ExpressCompileError.ValidationError;
                    ctx.surface_id.clearRetainingCapacity();
                    ctx.surface_id.appendSlice(poolSlice(tok_pool, v_node.span)) catch return ExpressCompileError.OutOfMemory;
                } else if (pos_idx == 1) {
                    if (v_node.kind != .StringVal) return ExpressCompileError.ValidationError;
                    ctx.catalog_id.clearRetainingCapacity();
                    ctx.catalog_id.appendSlice(poolSlice(tok_pool, v_node.span)) catch return ExpressCompileError.OutOfMemory;
                } else {
                    return ExpressCompileError.ValidationError;
                }
                pos_idx += 1;
            }
        }
    }

    fn compileDeleteSurface(tok_pool: OwnedStr, ast: ExpAst, node: ExpNode, ja: *JsonArena, opts: ExpressCompileOptions): u32 ! ExpressCompileError {
        const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
        if (args.len != 1) return ExpressCompileError.ValidationError;
        const a = args[0];
        if (a.is_named) {
            const k = poolSlice(tok_pool, a.name);
            if (!std.mem.eql(u8, k, "surfaceId")) return ExpressCompileError.ValidationError;
        }
        const v_node = ast.nodes.items[a.val_node as usize];
        if (v_node.kind != .StringVal) return ExpressCompileError.ValidationError;
        const sid = poolSlice(tok_pool, v_node.span);

        const env = ja.addObj()?;
        ja.objSet(env, "version", ja.addStr(opts.version.asString())?)?;
        const body = ja.addObj()?;
        ja.objSet(body, "surfaceId", ja.addStr(sid)?)?;
        ja.objSet(env, "deleteSurface", body)?;
        return env;
    }

    fn compileStandaloneCall(ctx: *CompileCtx, tok_pool: OwnedStr, ast: ExpAst, node: ExpNode, ja: *JsonArena, opts: ExpressCompileOptions): u32 ! ExpressCompileError {
        if (opts.version.isV09()) return ExpressCompileError.ValidationError;
        const call_name = poolSlice(tok_pool, node.span);
        const fsig = _.findFuncSig(call_name) orelse return ExpressCompileError.ValidationError;

        let explicit_call_id: string = "";
        let explicit_cat_id: string = "";
        const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
        const call_args_obj = ja.addObj()?;

        let pos_idx: usize = 0;
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            const a = args[i];
            if (a.is_named) {
                const k = poolSlice(tok_pool, a.name);
                if (std.mem.eql(u8, k, "functionCallId")) {
                    const vn = ast.nodes.items[a.val_node as usize];
                    if (vn.kind != .StringVal) return ExpressCompileError.ValidationError;
                    explicit_call_id = poolSlice(tok_pool, vn.span);
                    continue;
                }
                if (std.mem.eql(u8, k, "catalogId")) {
                    const vn = ast.nodes.items[a.val_node as usize];
                    if (vn.kind != .StringVal) return ExpressCompileError.ValidationError;
                    explicit_cat_id = poolSlice(tok_pool, vn.span);
                    continue;
                }
                if (!_.funcHasParam(fsig, k)) return ExpressCompileError.ValidationError;
                if (ja.objGet(call_args_obj, k) != null) return ExpressCompileError.ValidationError;
                const jv = _.compileValueExpr(ctx, tok_pool, ast, a.val_node, ja, false, false, "", "", 0)?;
                ja.objSet(call_args_obj, k, jv)?;
            } else {
                const vn = ast.nodes.items[a.val_node as usize];
                if (vn.kind == .SkipVal) {
                    pos_idx += 1;
                    continue;
                }
                if (pos_idx >= fsig.params_len) return ExpressCompileError.ValidationError;
                const pname = poolSlice(_.sig_pool, _.func_params.items[fsig.params_start + pos_idx]);
                if (ja.objGet(call_args_obj, pname) != null) return ExpressCompileError.ValidationError;
                const jv = _.compileValueExpr(ctx, tok_pool, ast, a.val_node, ja, false, false, "", "", 0)?;
                ja.objSet(call_args_obj, pname, jv)?;
                pos_idx += 1;
            }
        }

        let call_id_buf: [32]u8 = undefined;
        let final_call_id = explicit_call_id;
        if (final_call_id.len == 0) {
            const num = ctx.call_counter;
            ctx.call_counter += 1;
            final_call_id = std.fmt.bufPrint(call_id_buf[0..], "call_{d}", .{num}) catch return ExpressCompileError.OutOfMemory;
        }
        const final_cat_id = if (explicit_cat_id.len > 0) explicit_cat_id else ctx.catalog_id.asSlice();

        const call_fn = ja.addObj()?;
        ja.objSet(call_fn, "catalogId", ja.addStr(final_cat_id)?)?;
        ja.objSet(call_fn, opts.version.callKey(), ja.addStr(call_name)?)?;
        if (ja.nodes.items[call_args_obj as usize].count > 0) {
            ja.objSet(call_fn, "args", call_args_obj)?;
        }

        const body = ja.addObj()?;
        ja.objSet(body, "functionCallId", ja.addStr(final_call_id)?)?;
        ja.objSet(body, "callFunction", call_fn)?;

        const env = ja.addObj()?;
        ja.objSet(env, "version", ja.addStr(opts.version.asString())?)?;
        ja.objSet(env, "callRendererFunction", body)?;
        return env;
    }

    fn flushScope(ctx: *CompileCtx, tok_pool: OwnedStr, ast: ExpAst, ja: *JsonArena, messages: *ManagedVec<u32>): void ! ExpressCompileError {
        if (ctx.vars.length() == 0 && ctx.data_assigns.length() == 0) return;

        // Pass 1: classify variables, validate system functions, collect explicit component IDs
        let has_root = false;
        let vi: usize = 0;
        while (vi < ctx.vars.length()) : (vi += 1) {
            const v = ctx.vars.items[vi];
            const vname = poolSlice(tok_pool, v.name);
            const expr = ast.nodes.items[v.expr_node as usize];
            if (expr.kind == .CallVal) {
                const cname = poolSlice(tok_pool, expr.span);
                if (expr.is_system) {
                    _.validateSystemCall(tok_pool, ast, expr, ctx.opts.version)?;
                    continue;
                }
                if (std.mem.eql(u8, cname, "Event") || std.mem.eql(u8, cname, "_template") || _.findFuncSig(cname) != null) {
                    continue;
                }
                if (_.findCompSig(cname) != null) {
                    const id_override = _.extractIdOverride(tok_pool, ast, expr, ctx.opts.version)?;
                    const final_id_str = if (id_override.len > 0) id_override else vname;
                    if (ctx.hasUsedId(final_id_str)) return ExpressCompileError.ValidationError;
                    const id_sp = ctx.addUsedId(final_id_str)?;
                    let vptr = ctx.vars.atMut(vi) orelse return ExpressCompileError.ValidationError;
                    vptr.is_component = true;
                    vptr.resolved_id = id_sp;
                    if (std.mem.eql(u8, vname, "root")) has_root = true;
                    continue;
                }
                return ExpressCompileError.ValidationError;
            }
        }

        // Pass 2: compile all component variables (with inline hoisting after each parent)
        const comps_arr = ja.addArr()?;
        vi = 0;
        while (vi < ctx.vars.length()) : (vi += 1) {
            const v = ctx.vars.items[vi];
            if (!v.is_component) continue;
            const comp_id = poolSlice(ctx.id_pool, v.resolved_id);
            let hoisted = ManagedVec<u32>.init(_.alloc);
            defer hoisted.deinit();
            const comp_obj = _.compileComponentCall(ctx, tok_pool, ast, v.expr_node, comp_id, ja, *hoisted)?;
            ja.arrPush(comps_arr, comp_obj)?;
            let hi: usize = 0;
            while (hi < hoisted.length()) : (hi += 1) {
                ja.arrPush(comps_arr, hoisted.items[hi])?;
            }
        }

        const comp_count = ja.nodes.items[comps_arr as usize].count;
        const is_create = has_root && !ctx.is_update;
        const ver_str = ctx.opts.version.asString();
        const sid = ctx.surface_id.asSlice();
        const cid = ctx.catalog_id.asSlice();

        if (is_create) {
            const dm_root = ja.addObj()?;
            let di: usize = 0;
            while (di < ctx.data_assigns.length()) : (di += 1) {
                const da = ctx.data_assigns.items[di];
                const dpath = poolSlice(tok_pool, da.path);
                const dval = _.compileValueExpr(ctx, tok_pool, ast, da.expr_node, ja, false, false, "", "", 0)?;
                ja.setDataPath(dm_root, dpath, dval)?;
            }

            if (ctx.opts.version.isV09()) {
                const cs_env = ja.addObj()?;
                ja.objSet(cs_env, "version", ja.addStr(ver_str)?)?;
                const cs = ja.addObj()?;
                ja.objSet(cs, "surfaceId", ja.addStr(sid)?)?;
                ja.objSet(cs, "catalogId", ja.addStr(cid)?)?;
                if (ctx.send_data_model) ja.objSet(cs, "sendDataModel", ja.addBool(true)?)?;
                ja.objSet(cs_env, "createSurface", cs)?;
                messages.push(cs_env) catch return ExpressCompileError.OutOfMemory;

                if (comp_count > 0) {
                    const uc_env = ja.addObj()?;
                    ja.objSet(uc_env, "version", ja.addStr(ver_str)?)?;
                    const uc = ja.addObj()?;
                    ja.objSet(uc, "surfaceId", ja.addStr(sid)?)?;
                    ja.objSet(uc, "components", comps_arr)?;
                    ja.objSet(uc_env, "updateComponents", uc)?;
                    messages.push(uc_env) catch return ExpressCompileError.OutOfMemory;
                }
                if (ctx.data_assigns.length() > 0) {
                    const ud_env = ja.addObj()?;
                    ja.objSet(ud_env, "version", ja.addStr(ver_str)?)?;
                    const ud = ja.addObj()?;
                    ja.objSet(ud, "surfaceId", ja.addStr(sid)?)?;
                    ja.objSet(ud, "path", ja.addStr("/")?)?;
                    ja.objSet(ud, "value", dm_root)?;
                    ja.objSet(ud_env, "updateDataModel", ud)?;
                    messages.push(ud_env) catch return ExpressCompileError.OutOfMemory;
                }
            } else {
                const cs_env = ja.addObj()?;
                ja.objSet(cs_env, "version", ja.addStr(ver_str)?)?;
                const cs = ja.addObj()?;
                ja.objSet(cs, "surfaceId", ja.addStr(sid)?)?;
                ja.objSet(cs, "catalogId", ja.addStr(cid)?)?;
                if (ctx.send_data_model) ja.objSet(cs, "sendDataModel", ja.addBool(true)?)?;
                ja.objSet(cs, "components", comps_arr)?;
                if (ctx.data_assigns.length() > 0) {
                    ja.objSet(cs, "dataModel", dm_root)?;
                }
                ja.objSet(cs_env, "createSurface", cs)?;
                messages.push(cs_env) catch return ExpressCompileError.OutOfMemory;
            }
        } else {
            if (comp_count > 0) {
                const uc_env = ja.addObj()?;
                ja.objSet(uc_env, "version", ja.addStr(ver_str)?)?;
                const uc = ja.addObj()?;
                ja.objSet(uc, "surfaceId", ja.addStr(sid)?)?;
                ja.objSet(uc, "components", comps_arr)?;
                ja.objSet(uc_env, "updateComponents", uc)?;
                messages.push(uc_env) catch return ExpressCompileError.OutOfMemory;
            }
            let di: usize = 0;
            while (di < ctx.data_assigns.length()) : (di += 1) {
                const da = ctx.data_assigns.items[di];
                const raw_path = poolSlice(tok_pool, da.path);
                const dval = _.compileValueExpr(ctx, tok_pool, ast, da.expr_node, ja, false, false, "", "", 0)?;
                let norm_path = OwnedStr.init(_.alloc);
                defer norm_path.deinit();
                if (raw_path.len == 0 || std.mem.eql(u8, raw_path, "/")) {
                    if (ja.nodes.items[dval as usize].kind != .JObj) return ExpressCompileError.ValidationError;
                    norm_path.appendSlice("/") catch return ExpressCompileError.OutOfMemory;
                } else {
                    if (raw_path[0] != '/') norm_path.appendByte('/') catch return ExpressCompileError.OutOfMemory;
                    norm_path.appendSlice(raw_path) catch return ExpressCompileError.OutOfMemory;
                }
                const ud_env = ja.addObj()?;
                ja.objSet(ud_env, "version", ja.addStr(ver_str)?)?;
                const ud = ja.addObj()?;
                ja.objSet(ud, "surfaceId", ja.addStr(sid)?)?;
                ja.objSet(ud, "path", ja.addStr(norm_path.asSlice())?)?;
                ja.objSet(ud, "value", dval)?;
                ja.objSet(ud_env, "updateDataModel", ud)?;
                messages.push(ud_env) catch return ExpressCompileError.OutOfMemory;
            }
        }

        ctx.clearScopeEntries();
    }

    fn extractIdOverride(tok_pool: OwnedStr, ast: ExpAst, node: ExpNode, version: ExpressTargetVersion): string ! ExpressCompileError {
        const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            const a = args[i];
            if (a.is_named && std.mem.eql(u8, poolSlice(tok_pool, a.name), "id")) {
                const vn = ast.nodes.items[a.val_node as usize];
                if (vn.kind != .StringVal) return ExpressCompileError.ValidationError;
                const s = poolSlice(tok_pool, vn.span);
                if (s.len == 0) return ExpressCompileError.ValidationError;
                if (!version.isV09() && !isValidUax31Ident(s)) return ExpressCompileError.ValidationError;
                return s;
            }
        }
        return "";
    }

    fn validateSystemCall(tok_pool: OwnedStr, ast: ExpAst, node: ExpNode, version: ExpressTargetVersion): void ! ExpressCompileError {
        if (version.isV09()) return ExpressCompileError.ValidationError;
        const name = poolSlice(tok_pool, node.span);
        if (!std.mem.eql(u8, name, "@index")) return ExpressCompileError.ValidationError;
        const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            const a = args[i];
            if (a.is_named) {
                const k = poolSlice(tok_pool, a.name);
                if (std.mem.eql(u8, k, "catalogId")) return ExpressCompileError.ValidationError;
                if (!std.mem.eql(u8, k, "offset")) return ExpressCompileError.ValidationError;
            }
        }
    }

    fn compHasProp(sig: CompSig, prop: string): bool {
        let i: usize = 0;
        while (i < sig.props_len) : (i += 1) {
            if (std.mem.eql(u8, poolSlice(_.sig_pool, _.comp_props.items[sig.props_start + i]), prop)) return true;
        }
        return false;
    }

    fn funcHasParam(sig: FuncSig, param: string): bool {
        let i: usize = 0;
        while (i < sig.params_len) : (i += 1) {
            if (std.mem.eql(u8, poolSlice(_.sig_pool, _.func_params.items[sig.params_start + i]), param)) return true;
        }
        return false;
    }

    fn compileComponentCall(
        ctx: *CompileCtx,
        tok_pool: OwnedStr,
        ast: ExpAst,
        call_node_id: u32,
        comp_id: string,
        ja: *JsonArena,
        hoisted: *ManagedVec<u32>
    ): u32 ! ExpressCompileError {
        const node = ast.nodes.items[call_node_id as usize];
        if (node.kind != .CallVal || node.is_system) return ExpressCompileError.ValidationError;
        const comp_name = poolSlice(tok_pool, node.span);
        const sig = _.findCompSig(comp_name) orelse return ExpressCompileError.ValidationError;

        const obj = ja.addObj()?;
        ja.objSet(obj, "id", ja.addStr(comp_id)?)?;
        ja.objSet(obj, "component", ja.addStr(comp_name)?)?;

        const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
        let checks_node_opt: u32? = null;
        let checks_prop_used: string = "";

        let pos_idx: usize = 0;
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            const a = args[i];
            let prop_name: string = "";
            if (a.is_named) {
                prop_name = poolSlice(tok_pool, a.name);
                if (std.mem.eql(u8, prop_name, "id")) continue;
                if (std.mem.eql(u8, prop_name, "catalogId")) {
                    if (ctx.opts.version.isV09()) return ExpressCompileError.ValidationError;
                    const vn = ast.nodes.items[a.val_node as usize];
                    if (vn.kind != .StringVal) return ExpressCompileError.ValidationError;
                    ja.objSet(obj, "@catalogId", ja.addStr(poolSlice(tok_pool, vn.span))?)?;
                    continue;
                }
                if (!_.compHasProp(sig, prop_name)) return ExpressCompileError.ValidationError;
            } else {
                const vn = ast.nodes.items[a.val_node as usize];
                if (vn.kind == .SkipVal) {
                    pos_idx += 1;
                    continue;
                }
                if (pos_idx >= sig.props_len) return ExpressCompileError.ValidationError;
                prop_name = poolSlice(_.sig_pool, _.comp_props.items[sig.props_start + pos_idx]);
                pos_idx += 1;
            }

            if (ja.objGet(obj, prop_name) != null) return ExpressCompileError.ValidationError;

            // Defer checks list compilation until value property is compiled
            const sig_chk = poolSlice(_.sig_pool, sig.checks_prop);
            const is_checks_prop = (sig_chk.len > 0 && std.mem.eql(u8, prop_name, sig_chk))
                || std.mem.eql(u8, prop_name, "checks")
                || std.mem.eql(u8, prop_name, "@checks");
            if (is_checks_prop) {
                if (sig_chk.len == 0 && !_.compHasProp(sig, prop_name)) return ExpressCompileError.ValidationError;
                checks_node_opt = a.val_node;
                checks_prop_used = prop_name;
                continue;
            }

            // Detect check list passed to a non-checks slot -> ValidationError
            const arg_node = ast.nodes.items[a.val_node as usize];
            if (arg_node.kind == .ArrayVal && arg_node.child_len > 0) {
                const first_elem = ast.nodes.items[ast.elem_ids.items[arg_node.child_start] as usize];
                if (first_elem.kind == .CheckVal) return ExpressCompileError.ValidationError;
            }

            const jv = _.compilePropValue(ctx, tok_pool, ast, a.val_node, ja, hoisted, comp_id, prop_name)?;
            ja.objSet(obj, prop_name, jv)?;
        }

        // Compile checks if provided
        if (chk_node := checks_node_opt) {
            const val_prop = poolSlice(_.sig_pool, sig.value_prop);
            let bound_val: u32? = null;
            if (val_prop.len > 0) {
                bound_val = ja.objGet(obj, val_prop);
            }
            const compiled_checks = _.compileChecksList(ctx, tok_pool, ast, chk_node, bound_val, ja)?;
            ja.objSet(obj, checks_prop_used, compiled_checks)?;
        }

        // Verify required properties
        let r: usize = 0;
        while (r < sig.required_count && r < sig.props_len) : (r += 1) {
            const req_prop = poolSlice(_.sig_pool, _.comp_props.items[sig.props_start + r]);
            if (ja.objGet(obj, req_prop) == null) return ExpressCompileError.ValidationError;
        }

        return obj;
    }

    fn compilePropValue(
        ctx: *CompileCtx,
        tok_pool: OwnedStr,
        ast: ExpAst,
        node_id: u32,
        ja: *JsonArena,
        hoisted: *ManagedVec<u32>,
        parent_id: string,
        prop_name: string
    ): u32 ! ExpressCompileError {
        const node = ast.nodes.items[node_id as usize];
        // Inline component in direct slot
        if (node.kind == .CallVal && !node.is_system) {
            const cname = poolSlice(tok_pool, node.span);
            if (std.mem.eql(u8, cname, "_template")) {
                return _.compileTemplateCall(ctx, tok_pool, ast, node, ja, hoisted, parent_id, prop_name);
            }
            if (_.findCompSig(cname) != null) {
                return _.hoistInlineComponent(ctx, tok_pool, ast, node_id, ja, hoisted, parent_id, prop_name, 0);
            }
        }
        // Array of children (may contain inline components or component variable refs)
        if (node.kind == .ArrayVal) {
            const arr = ja.addArr()?;
            const elems = ast.elem_ids.asSlice()[node.child_start .. node.child_start + node.child_len];
            let idx: usize = 0;
            while (idx < elems.len) : (idx += 1) {
                const eid = elems[idx];
                const enode = ast.nodes.items[eid as usize];
                if (enode.kind == .CallVal && !enode.is_system && _.findCompSig(poolSlice(tok_pool, enode.span)) != null) {
                    const id_j = _.hoistInlineComponent(ctx, tok_pool, ast, eid, ja, hoisted, parent_id, prop_name, idx + 1)?;
                    ja.arrPush(arr, id_j)?;
                } else {
                    const elem_j = _.compileValueExpr(ctx, tok_pool, ast, eid, ja, false, isChildSlotName(prop_name), parent_id, prop_name, 0)?;
                    ja.arrPush(arr, elem_j)?;
                }
            }
            return arr;
        }
        return _.compileValueExpr(ctx, tok_pool, ast, node_id, ja, isActionSlotName(prop_name), isChildSlotName(prop_name), parent_id, prop_name, 0);
    }

    fn hoistInlineComponent(
        ctx: *CompileCtx,
        tok_pool: OwnedStr,
        ast: ExpAst,
        call_node_id: u32,
        ja: *JsonArena,
        hoisted: *ManagedVec<u32>,
        parent_id: string,
        prop_name: string,
        one_based_index: usize
    ): u32 ! ExpressCompileError {
        const call_node = ast.nodes.items[call_node_id as usize];
        const id_override = _.extractIdOverride(tok_pool, ast, call_node, ctx.opts.version)?;

        let synth = OwnedStr.init(_.alloc);
        defer synth.deinit();
        if (id_override.len > 0) {
            synth.appendSlice(id_override) catch return ExpressCompileError.OutOfMemory;
        } else {
            synth.appendSlice(parent_id) catch return ExpressCompileError.OutOfMemory;
            synth.appendByte('_') catch return ExpressCompileError.OutOfMemory;
            synth.appendSlice(prop_name) catch return ExpressCompileError.OutOfMemory;
            if (one_based_index > 0) {
                let idx_buf: [24]u8 = undefined;
                const s_idx = std.fmt.bufPrint(idx_buf[0..], "_{d}", .{one_based_index}) catch return ExpressCompileError.OutOfMemory;
                synth.appendSlice(s_idx) catch return ExpressCompileError.OutOfMemory;
            }
        }
        const synth_id = synth.asSlice();
        if (ctx.hasUsedId(synth_id)) return ExpressCompileError.ValidationError;
        * = ctx.addUsedId(synth_id)?;

        let nested = ManagedVec<u32>.init(_.alloc);
        defer nested.deinit();
        const comp_obj = _.compileComponentCall(ctx, tok_pool, ast, call_node_id, synth_id, ja, *nested)?;
        hoisted.push(comp_obj) catch return ExpressCompileError.OutOfMemory;
        let ni: usize = 0;
        while (ni < nested.length()) : (ni += 1) {
            hoisted.push(nested.items[ni]) catch return ExpressCompileError.OutOfMemory;
        }
        return ja.addStr(synth_id);
    }

    fn compileTemplateCall(
        ctx: *CompileCtx,
        tok_pool: OwnedStr,
        ast: ExpAst,
        node: ExpNode,
        ja: *JsonArena,
        hoisted: *ManagedVec<u32>,
        parent_id: string,
        prop_name: string
    ): u32 ! ExpressCompileError {
        const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
        if (args.len != 2) return ExpressCompileError.ParseError;

        const p_node = ast.nodes.items[args[0].val_node as usize];
        let path_str: string = "";
        if (p_node.kind == .PathVal || p_node.kind == .StringVal) {
            path_str = poolSlice(tok_pool, p_node.span);
        } else {
            return ExpressCompileError.ValidationError;
        }

        const c_arg_id = args[1].val_node;
        const c_node = ast.nodes.items[c_arg_id as usize];
        let comp_id_j: u32 = 0;
        if (c_node.kind == .CallVal && !c_node.is_system && _.findCompSig(poolSlice(tok_pool, c_node.span)) != null) {
            comp_id_j = _.hoistInlineComponent(ctx, tok_pool, ast, c_arg_id, ja, hoisted, parent_id, prop_name, 0)?;
        } else if (c_node.kind == .VarRef) {
            const vname = poolSlice(tok_pool, c_node.span);
            if (v := ctx.findVar(tok_pool, vname)) {
                if (v.is_component) {
                    comp_id_j = ja.addStr(poolSlice(ctx.id_pool, v.resolved_id))?;
                } else {
                    return ExpressCompileError.ValidationError;
                }
            } else {
                comp_id_j = ja.addStr(vname)?;
            }
        } else if (c_node.kind == .StringVal) {
            comp_id_j = ja.addStr(poolSlice(tok_pool, c_node.span))?;
        } else {
            return ExpressCompileError.ValidationError;
        }

        const tpl = ja.addObj()?;
        ja.objSet(tpl, "componentId", comp_id_j)?;
        ja.objSet(tpl, "path", ja.addStr(path_str)?)?;
        return tpl;
    }

    fn compileChecksList(
        ctx: *CompileCtx,
        tok_pool: OwnedStr,
        ast: ExpAst,
        node_id: u32,
        bound_val: u32?,
        ja: *JsonArena
    ): u32 ! ExpressCompileError {
        const node = ast.nodes.items[node_id as usize];
        if (node.kind == .VarRef) {
            const vname = poolSlice(tok_pool, node.span);
            const v = ctx.findVar(tok_pool, vname) orelse return ExpressCompileError.ValidationError;
            if (v.is_component) return ExpressCompileError.ValidationError;
            return _.compileChecksList(ctx, tok_pool, ast, v.expr_node, bound_val, ja);
        }
        if (node.kind != .ArrayVal) return ExpressCompileError.ValidationError;

        const out_arr = ja.addArr()?;
        const elems = ast.elem_ids.asSlice()[node.child_start .. node.child_start + node.child_len];
        let i: usize = 0;
        while (i < elems.len) : (i += 1) {
            const rule = _.compileSingleCheck(ctx, tok_pool, ast, elems[i], bound_val, ja, 0)?;
            ja.arrPush(out_arr, rule)?;
        }
        return out_arr;
    }

    fn compileSingleCheck(
        ctx: *CompileCtx,
        tok_pool: OwnedStr,
        ast: ExpAst,
        node_id: u32,
        bound_val: u32?,
        ja: *JsonArena,
        depth: usize
    ): u32 ! ExpressCompileError {
        if (depth >= EXPRESS_MAX_VAR_DEPTH) return ExpressCompileError.ValidationError;
        const node = ast.nodes.items[node_id as usize];
        if (node.kind == .VarRef) {
            const vname = poolSlice(tok_pool, node.span);
            const v = ctx.findVar(tok_pool, vname) orelse return ExpressCompileError.ValidationError;
            if (v.is_component) return ExpressCompileError.ValidationError;
            return _.compileSingleCheck(ctx, tok_pool, ast, v.expr_node, bound_val, ja, depth + 1);
        }
        if (node.kind != .CheckVal) return ExpressCompileError.ValidationError;

        const chk_name = poolSlice(tok_pool, node.span);
        const fsig = _.findFuncSig(chk_name) orelse return ExpressCompileError.ValidationError;

        const raw_args = ast.elem_ids.asSlice()[node.child_start .. node.child_start + node.child_len];
        let eff_len = raw_args.len;
        let opt_catalog_id: string = "";

        // Check trailing {catalogId: "..."} options map
        if (eff_len > 0) {
            const last_n = ast.nodes.items[raw_args[eff_len - 1] as usize];
            if (last_n.kind == .MapVal) {
                const entries = ast.map_entries.asSlice()[last_n.child_start .. last_n.child_start + last_n.child_len];
                let has_cat = false;
                let ei: usize = 0;
                while (ei < entries.len) : (ei += 1) {
                    const k = poolSlice(tok_pool, entries[ei].key);
                    if (std.mem.eql(u8, k, "catalogId")) {
                        has_cat = true;
                        const vn = ast.nodes.items[entries[ei].val_node as usize];
                        if (vn.kind != .StringVal) return ExpressCompileError.ValidationError;
                        opt_catalog_id = poolSlice(tok_pool, vn.span);
                    } else if (has_cat) {
                        return ExpressCompileError.ValidationError;
                    }
                }
                if (has_cat) {
                    if (entries.len != 1) return ExpressCompileError.ValidationError;
                    if (ctx.opts.version.isV09()) return ExpressCompileError.ValidationError;
                    eff_len -= 1;
                }
            }
        }

        // Number of extra params after `value` (first param of check function)
        const extra_params = if (fsig.params_len > 0) fsig.params_len - 1 else 0;
        let msg_str: string = "";
        let has_msg = false;
        if (eff_len > extra_params) {
            const last_n = ast.nodes.items[raw_args[eff_len - 1] as usize];
            if (last_n.kind == .StringVal) {
                msg_str = poolSlice(tok_pool, last_n.span);
                has_msg = true;
                eff_len -= 1;
            }
        }

        const args_obj = ja.addObj()?;
        if (fsig.params_len > 0) {
            const p0 = poolSlice(_.sig_pool, _.func_params.items[fsig.params_start]);
            if (bv := bound_val) {
                ja.objSet(args_obj, p0, bv)?;
            }
        }
        let ai: usize = 0;
        while (ai < eff_len) : (ai += 1) {
            const p_idx = ai + 1;
            if (p_idx >= fsig.params_len) return ExpressCompileError.ValidationError;
            const pname = poolSlice(_.sig_pool, _.func_params.items[fsig.params_start + p_idx]);
            const jv = _.compileValueExpr(ctx, tok_pool, ast, raw_args[ai], ja, false, false, "", "", 0)?;
            ja.objSet(args_obj, pname, jv)?;
        }

        const cond = ja.addObj()?;
        ja.objSet(cond, ctx.opts.version.callKey(), ja.addStr(chk_name)?)?;
        if (opt_catalog_id.len > 0) {
            ja.objSet(cond, "catalogId", ja.addStr(opt_catalog_id)?)?;
        }
        if (ja.nodes.items[args_obj as usize].count > 0) {
            ja.objSet(cond, "args", args_obj)?;
        }

        const rule = ja.addObj()?;
        ja.objSet(rule, "condition", cond)?;
        if (has_msg) {
            ja.objSet(rule, "message", ja.addStr(msg_str)?)?;
        } else {
            let def_msg = OwnedStr.init(_.alloc);
            defer def_msg.deinit();
            def_msg.appendSlice("Validation failed: ") catch return ExpressCompileError.OutOfMemory;
            def_msg.appendSlice(chk_name) catch return ExpressCompileError.OutOfMemory;
            ja.objSet(rule, "message", ja.addStr(def_msg.asSlice())?)?;
        }
        return rule;
    }

    fn compileEventCall(ctx: *CompileCtx, tok_pool: OwnedStr, ast: ExpAst, node: ExpNode, ja: *JsonArena, depth: usize): u32 ! ExpressCompileError {
        const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
        let name_val: u32? = null;
        let ctx_val: u32? = null;
        let user_msg_val: u32? = null;

        let pos_idx: usize = 0;
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            const a = args[i];
            if (a.is_named) {
                const k = poolSlice(tok_pool, a.name);
                if (std.mem.eql(u8, k, "name")) {
                    if (name_val != null) return ExpressCompileError.ValidationError;
                    const vn = ast.nodes.items[a.val_node as usize];
                    if (vn.kind != .StringVal) return ExpressCompileError.ValidationError;
                    name_val = ja.addStr(poolSlice(tok_pool, vn.span))?;
                } else if (std.mem.eql(u8, k, "context")) {
                    if (ctx_val != null) return ExpressCompileError.ValidationError;
                    ctx_val = _.compileValueExpr(ctx, tok_pool, ast, a.val_node, ja, false, false, "", "", depth + 1)?;
                } else if (std.mem.eql(u8, k, "userMessage")) {
                    if (ctx.opts.version.isV09()) return ExpressCompileError.ValidationError;
                    if (user_msg_val != null) return ExpressCompileError.ValidationError;
                    user_msg_val = _.compileDynamicString(ctx, tok_pool, ast, a.val_node, ja, depth + 1)?;
                } else {
                    return ExpressCompileError.ValidationError;
                }
            } else {
                const vn = ast.nodes.items[a.val_node as usize];
                if (vn.kind == .SkipVal) {
                    pos_idx += 1;
                    continue;
                }
                if (pos_idx == 0) {
                    if (name_val != null) return ExpressCompileError.ValidationError;
                    if (vn.kind != .StringVal) return ExpressCompileError.ValidationError;
                    name_val = ja.addStr(poolSlice(tok_pool, vn.span))?;
                } else if (pos_idx == 1) {
                    if (ctx_val != null) return ExpressCompileError.ValidationError;
                    ctx_val = _.compileValueExpr(ctx, tok_pool, ast, a.val_node, ja, false, false, "", "", depth + 1)?;
                } else {
                    return ExpressCompileError.ValidationError;
                }
                pos_idx += 1;
            }
        }

        const n_id = name_val orelse return ExpressCompileError.ValidationError;
        const ev = ja.addObj()?;
        ja.objSet(ev, "name", n_id)?;
        if (um := user_msg_val) {
            ja.objSet(ev, "userMessage", um)?;
        }
        if (cv := ctx_val) {
            ja.objSet(ev, "context", cv)?;
        }
        const wrapper = ja.addObj()?;
        ja.objSet(wrapper, "event", ev)?;
        return wrapper;
    }

    fn compileDynamicString(ctx: *CompileCtx, tok_pool: OwnedStr, ast: ExpAst, node_id: u32, ja: *JsonArena, depth: usize): u32 ! ExpressCompileError {
        if (depth >= EXPRESS_MAX_VAR_DEPTH) return ExpressCompileError.ValidationError;
        const node = ast.nodes.items[node_id as usize];
        if (node.kind == .VarRef) {
            const vname = poolSlice(tok_pool, node.span);
            const v = ctx.findVar(tok_pool, vname) orelse return ExpressCompileError.ValidationError;
            if (v.is_component) return ExpressCompileError.ValidationError;
            return _.compileDynamicString(ctx, tok_pool, ast, v.expr_node, ja, depth + 1);
        }
        if (node.kind == .StringVal || node.kind == .PathVal || node.kind == .CallVal) {
            return _.compileValueExpr(ctx, tok_pool, ast, node_id, ja, false, false, "", "", depth + 1);
        }
        return ExpressCompileError.ValidationError;
    }

    fn compileFuncCallExpr(
        ctx: *CompileCtx,
        tok_pool: OwnedStr,
        ast: ExpAst,
        node: ExpNode,
        ja: *JsonArena,
        in_action_slot: bool,
        depth: usize
    ): u32 ! ExpressCompileError {
        const call_name = poolSlice(tok_pool, node.span);
        if (node.is_system) {
            _.validateSystemCall(tok_pool, ast, node, ctx.opts.version)?;
            const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
            const args_obj = ja.addObj()?;
            let pos_idx: usize = 0;
            let i: usize = 0;
            while (i < args.len) : (i += 1) {
                const a = args[i];
                if (a.is_named) {
                    const k = poolSlice(tok_pool, a.name);
                    if (ja.objGet(args_obj, k) != null) return ExpressCompileError.ValidationError;
                    const jv = _.compileValueExpr(ctx, tok_pool, ast, a.val_node, ja, false, false, "", "", depth + 1)?;
                    ja.objSet(args_obj, k, jv)?;
                } else {
                    const vn = ast.nodes.items[a.val_node as usize];
                    if (vn.kind == .SkipVal) {
                        pos_idx += 1;
                        continue;
                    }
                    if (pos_idx > 0) return ExpressCompileError.ValidationError;
                    if (ja.objGet(args_obj, "offset") != null) return ExpressCompileError.ValidationError;
                    const jv = _.compileValueExpr(ctx, tok_pool, ast, a.val_node, ja, false, false, "", "", depth + 1)?;
                    ja.objSet(args_obj, "offset", jv)?;
                    pos_idx += 1;
                }
            }
            const call_obj = ja.addObj()?;
            ja.objSet(call_obj, ctx.opts.version.callKey(), ja.addStr(call_name)?)?;
            if (ja.nodes.items[args_obj as usize].count > 0) {
                ja.objSet(call_obj, "args", args_obj)?;
            }
            return call_obj;
        }

        if (std.mem.eql(u8, call_name, "Event")) {
            return _.compileEventCall(ctx, tok_pool, ast, node, ja, depth);
        }

        const fsig = _.findFuncSig(call_name) orelse return ExpressCompileError.ValidationError;
        const args = ast.call_args.asSlice()[node.child_start .. node.child_start + node.child_len];
        const args_obj = ja.addObj()?;
        let explicit_cat: string = "";

        let pos_idx: usize = 0;
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            const a = args[i];
            if (a.is_named) {
                const k = poolSlice(tok_pool, a.name);
                if (std.mem.eql(u8, k, "catalogId")) {
                    if (ctx.opts.version.isV09()) return ExpressCompileError.ValidationError;
                    const vn = ast.nodes.items[a.val_node as usize];
                    if (vn.kind != .StringVal) return ExpressCompileError.ValidationError;
                    explicit_cat = poolSlice(tok_pool, vn.span);
                    continue;
                }
                if (!_.funcHasParam(fsig, k)) return ExpressCompileError.ValidationError;
                if (ja.objGet(args_obj, k) != null) return ExpressCompileError.ValidationError;
                const jv = _.compileValueExpr(ctx, tok_pool, ast, a.val_node, ja, false, false, "", "", depth + 1)?;
                ja.objSet(args_obj, k, jv)?;
            } else {
                const vn = ast.nodes.items[a.val_node as usize];
                if (vn.kind == .SkipVal) {
                    pos_idx += 1;
                    continue;
                }
                if (pos_idx >= fsig.params_len) return ExpressCompileError.ValidationError;
                const pname = poolSlice(_.sig_pool, _.func_params.items[fsig.params_start + pos_idx]);
                if (ja.objGet(args_obj, pname) != null) return ExpressCompileError.ValidationError;
                const jv = _.compileValueExpr(ctx, tok_pool, ast, a.val_node, ja, false, false, "", "", depth + 1)?;
                ja.objSet(args_obj, pname, jv)?;
                pos_idx += 1;
            }
        }

        const call_obj = ja.addObj()?;
        ja.objSet(call_obj, ctx.opts.version.callKey(), ja.addStr(call_name)?)?;
        if (explicit_cat.len > 0) {
            ja.objSet(call_obj, "catalogId", ja.addStr(explicit_cat)?)?;
        }
        if (ja.nodes.items[args_obj as usize].count > 0) {
            ja.objSet(call_obj, "args", args_obj)?;
        }

        if (in_action_slot) {
            const wrap = ja.addObj()?;
            ja.objSet(wrap, "functionCall", call_obj)?;
            return wrap;
        }
        return call_obj;
    }

    fn compileValueExpr(
        ctx: *CompileCtx,
        tok_pool: OwnedStr,
        ast: ExpAst,
        node_id: u32,
        ja: *JsonArena,
        in_action_slot: bool,
        in_child_slot: bool,
        parent_id: string,
        prop_name: string,
        depth: usize
    ): u32 ! ExpressCompileError {
        if (depth >= EXPRESS_MAX_VAR_DEPTH) return ExpressCompileError.ValidationError;
        const node = ast.nodes.items[node_id as usize];
        if (node.kind == .NullVal) return ja.addNull();
        if (node.kind == .BoolVal) return ja.addBool(node.bool_val);
        if (node.kind == .NumberVal) return ja.addNum(poolSlice(tok_pool, node.span));
        if (node.kind == .StringVal) return ja.addStr(poolSlice(tok_pool, node.span));
        if (node.kind == .SkipVal) return ExpressCompileError.ValidationError;
        if (node.kind == .PathVal) {
            const p_obj = ja.addObj()?;
            ja.objSet(p_obj, ctx.opts.version.pathKey(), ja.addStr(poolSlice(tok_pool, node.span))?)?;
            return p_obj;
        }
        if (node.kind == .VarRef) {
            const vname = poolSlice(tok_pool, node.span);
            if (v := ctx.findVar(tok_pool, vname)) {
                if (v.is_component) {
                    return ja.addStr(poolSlice(ctx.id_pool, v.resolved_id));
                }
                return _.compileValueExpr(ctx, tok_pool, ast, v.expr_node, ja, in_action_slot, in_child_slot, parent_id, prop_name, depth + 1);
            }
            if (in_child_slot) {
                return ja.addStr(vname);
            }
            return ExpressCompileError.ValidationError;
        }
        if (node.kind == .ArrayVal) {
            const arr = ja.addArr()?;
            const elems = ast.elem_ids.asSlice()[node.child_start .. node.child_start + node.child_len];
            let i: usize = 0;
            while (i < elems.len) : (i += 1) {
                const jv = _.compileValueExpr(ctx, tok_pool, ast, elems[i], ja, false, in_child_slot, parent_id, prop_name, depth + 1)?;
                ja.arrPush(arr, jv)?;
            }
            return arr;
        }
        if (node.kind == .MapVal) {
            const obj = ja.addObj()?;
            const entries = ast.map_entries.asSlice()[node.child_start .. node.child_start + node.child_len];
            let i: usize = 0;
            while (i < entries.len) : (i += 1) {
                const k = poolSlice(tok_pool, entries[i].key);
                const child_action = isActionSlotName(k);
                const child_slot = isChildSlotName(k);
                const jv = _.compileValueExpr(ctx, tok_pool, ast, entries[i].val_node, ja, child_action, child_slot, parent_id, k, depth + 1)?;
                ja.objSet(obj, k, jv)?;
            }
            return obj;
        }
        if (node.kind == .CallVal) {
            return _.compileFuncCallExpr(ctx, tok_pool, ast, node, ja, in_action_slot, depth);
        }
        return ExpressCompileError.ValidationError;
    }

    pub fn deinit(*_) {
        _.sig_pool.deinit();
        _.comp_sigs.deinit();
        _.comp_props.deinit();
        _.func_sigs.deinit();
        _.func_params.deinit();
    }

    ~init() {
        _.sig_pool.deinit();
        _.comp_sigs.deinit();
        _.comp_props.deinit();
        _.func_sigs.deinit();
        _.func_params.deinit();
    }
}

struct CompileCtx {
    alloc: std.mem.Allocator;
    opts: ExpressCompileOptions;
    surface_id: OwnedStr;
    catalog_id: OwnedStr;
    send_data_model: bool = false;
    is_update: bool = false;
    call_counter: usize = 1;
    vars: ManagedVec<ScopeVar>;
    data_assigns: ManagedVec<ScopeDataAssign>;
    id_pool: OwnedStr;
    used_ids: ManagedVec<ExpSpan>;

    static fn init(alloc: std.mem.Allocator, opts: ExpressCompileOptions): CompileCtx {
        let sid = OwnedStr.init(alloc);
        sid.appendSlice(opts.default_surface_id) catch {};
        let cid = OwnedStr.init(alloc);
        cid.appendSlice(opts.catalog_id) catch {};
        return CompileCtx{
            alloc: alloc,
            opts: opts,
            surface_id: move sid,
            catalog_id: move cid,
            send_data_model: false,
            is_update: false,
            call_counter: 1,
            vars: ManagedVec<ScopeVar>.init(alloc),
            data_assigns: ManagedVec<ScopeDataAssign>.init(alloc),
            id_pool: OwnedStr.init(alloc),
            used_ids: ManagedVec<ExpSpan>.init(alloc),
        };
    }

    fn resetScope(*_, opts: ExpressCompileOptions) {
        _.surface_id.clearRetainingCapacity();
        _.surface_id.appendSlice(opts.default_surface_id) catch {};
        _.catalog_id.clearRetainingCapacity();
        _.catalog_id.appendSlice(opts.catalog_id) catch {};
        _.send_data_model = false;
        _.is_update = false;
        _.clearScopeEntries();
    }

    fn clearScopeEntries(*_) {
        _.vars.clearRetainingCapacity();
        _.data_assigns.clearRetainingCapacity();
        _.id_pool.clearRetainingCapacity();
        _.used_ids.clearRetainingCapacity();
    }

    fn setVar(*_, tok_pool: OwnedStr, name_span: ExpSpan, expr_node: u32): void ! ExpressCompileError {
        const name = poolSlice(tok_pool, name_span);
        let i: usize = 0;
        while (i < _.vars.length()) : (i += 1) {
            if (std.mem.eql(u8, poolSlice(tok_pool, _.vars.items[i].name), name)) {
                let ptr = _.vars.atMut(i) orelse return ExpressCompileError.ValidationError;
                ptr.expr_node = expr_node;
                return;
            }
        }
        _.vars.push(ScopeVar{ name: name_span, expr_node: expr_node }) catch return ExpressCompileError.OutOfMemory;
    }

    fn findVar(tok_pool: OwnedStr, name: string): ScopeVar? {
        let i: usize = 0;
        while (i < _.vars.length()) : (i += 1) {
            const v = _.vars.items[i];
            if (std.mem.eql(u8, poolSlice(tok_pool, v.name), name)) return v;
        }
        return null;
    }

    fn hasUsedId(id_str: string): bool {
        let i: usize = 0;
        while (i < _.used_ids.length()) : (i += 1) {
            if (std.mem.eql(u8, poolSlice(_.id_pool, _.used_ids.items[i]), id_str)) return true;
        }
        return false;
    }

    fn addUsedId(*_, id_str: string): ExpSpan ! ExpressCompileError {
        const sp = poolPush(*_.id_pool, id_str)?;
        _.used_ids.push(sp) catch return ExpressCompileError.OutOfMemory;
        return sp;
    }

    fn deinit(*_) {
        _.surface_id.deinit();
        _.catalog_id.deinit();
        _.vars.deinit();
        _.data_assigns.deinit();
        _.id_pool.deinit();
        _.used_ids.deinit();
    }

    ~init() {
        _.surface_id.deinit();
        _.catalog_id.deinit();
        _.vars.deinit();
        _.data_assigns.deinit();
        _.id_pool.deinit();
        _.used_ids.deinit();
    }
}

// ============================================================================
// 6. Top-Level Convenience API
// ============================================================================

pub fn compileExpress(alloc: std.mem.Allocator, source: string, opts: ExpressCompileOptions): ExpressCompileResult ! ExpressCompileError {
    let compiler = ExpressCompiler.init(alloc)?;
    defer compiler.deinit();
    return compiler.compile(source, opts);
}

pub fn compileExpressToJsonl(alloc: std.mem.Allocator, source: string, opts: ExpressCompileOptions): OwnedStr ! ExpressCompileError {
    let compiler = ExpressCompiler.init(alloc)?;
    defer compiler.deinit();
    return compiler.compileToJsonl(source, opts);
}
