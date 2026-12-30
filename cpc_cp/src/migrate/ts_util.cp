// cpc_cp/src/migrate/ts_util.cp
// TypeScript -> CP scanner, string/comment/delimiter utilities, UTF-8 masking,
// TS->CP type mapper, import path rewriter, and self-hosted parser probe.
// 100% Safe CP (Strict-RAII, zero `var`, zero `zig{}`, zero manual allocators).

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { tokenize } from "../lexer.cp";
import { activeLimits } from "../limits.cp";
import { DiagnosticBag } from "../diagnostic.cp";
import { AstPool } from "../ast_pool.cp";
import { Parser } from "../parser/state.cp";
import { parseModuleWithRecovery } from "../parser/decl.cp";

pub struct TsStrSpan {
    pub start: usize = 0,
    pub len: usize = 0,
}

/// RAII contiguous string list backed by `OwnedBytes` + `ManagedVec<TsStrSpan>`.
pub struct TsStrList {
    pub pool: OwnedBytes,
    pub spans: ManagedVec<TsStrSpan>,

    pub static fn init(alloc: std.mem.Allocator): TsStrList {
        return TsStrList{
            pool: OwnedBytes.init(alloc),
            spans: ManagedVec<TsStrSpan>.init(alloc),
        };
    }

    pub fn count(): usize {
        return _.spans.length();
    }

    pub fn isEmpty(): bool {
        return _.spans.length() == 0;
    }

    pub fn push(*_, s: []const u8): RaiiColError!void {
        const start = _.pool.length();
        _.pool.appendSlice(s)?;
        _.spans.push(TsStrSpan{ start: start, len: s.len })?;
    }

    pub fn get(idx: usize): []const u8 {
        if (idx >= _.spans.length()) return &.{};
        const sp = _.spans.items[idx];
        const raw = _.pool.asSlice();
        if (sp.start + sp.len <= raw.len) {
            return raw[sp.start .. sp.start + sp.len];
        }
        return &.{};
    }

    pub fn contains(needle: []const u8): bool {
        let i: usize = 0;
        while (i < _.spans.length()) : (i += 1) {
            if (std.mem.eql(u8, _.get(i), needle)) return true;
        }
        return false;
    }

    pub fn join(alloc: std.mem.Allocator, sep: []const u8): RaiiColError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.spans.length()) : (i += 1) {
            if (i > 0) out.appendSlice(sep)?;
            out.appendSlice(_.get(i))?;
        }
        return out;
    }

    pub fn clear(*_) {
        _.pool.clear();
        _.spans.clear();
    }

    ~init() {
        _.pool.~init();
        _.spans.~init();
    }
}

pub struct LineSplit {
    pub code: []const u8,
    pub comment: []const u8,
}

pub struct BraceCounts {
    pub opens: i32 = 0,
    pub closes: i32 = 0,
}

pub struct ParenBrackDelta {
    pub parens: i32 = 0,
    pub brackets: i32 = 0,
}

pub struct QuotedSpec {
    pub text: []const u8,
    pub start: usize = 0,
    pub end: usize = 0,
}

pub struct MaskResult {
    pub masked: OwnedBytes,
    pub runs: TsStrList,

    ~init() {
        _.masked.~init();
        _.runs.~init();
    }
}

/// Reusable quote & `//` comment tracker for single-pass TS expression/statement scanners.
pub struct QuoteState {
    pub in_double: bool = false,
    pub in_single: bool = false,
    pub in_backtick: bool = false,
    pub track_single: bool = true,

    pub fn inString(): bool {
        return _.in_double || (_.track_single && _.in_single) || _.in_backtick;
    }

    pub fn stepCopy(*_, s: []const u8, i: usize, out: *OwnedBytes): RaiiColError!(usize?) {
        const b = s[i];
        if (!_.inString() && b == '/' && i + 1 < s.len && s[i + 1] == '/') {
            out.appendSlice(s[i..])?;
            return s.len;
        }
        if (_.in_double) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < s.len) { out.appendByte(s[i + 1])?; return i + 2; }
            if (b == '"') _.in_double = false;
            return i + 1;
        }
        if (_.track_single && _.in_single) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < s.len) { out.appendByte(s[i + 1])?; return i + 2; }
            if (b == '\'') _.in_single = false;
            return i + 1;
        }
        if (_.in_backtick) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < s.len) { out.appendByte(s[i + 1])?; return i + 2; }
            if (b == '`') _.in_backtick = false;
            return i + 1;
        }
        if (b == '"') { _.in_double = true; out.appendByte('"')?; return i + 1; }
        if (_.track_single && b == '\'') { _.in_single = true; out.appendByte('\'')?; return i + 1; }
        if (b == '`') { _.in_backtick = true; out.appendByte('`')?; return i + 1; }
        return null;
    }

    /// Advance past a string char or quote toggle without copying (for scan-only loops).
    pub fn stepSkip(*_, s: []const u8, i: usize): usize? {
        const b = s[i];
        if (_.in_double) {
            if (b == '\\' && i + 1 < s.len) return i + 2;
            if (b == '"') _.in_double = false;
            return i + 1;
        }
        if (_.track_single && _.in_single) {
            if (b == '\\' && i + 1 < s.len) return i + 2;
            if (b == '\'') _.in_single = false;
            return i + 1;
        }
        if (_.in_backtick) {
            if (b == '\\' && i + 1 < s.len) return i + 2;
            if (b == '`') _.in_backtick = false;
            return i + 1;
        }
        if (b == '"') { _.in_double = true; return i + 1; }
        if (_.track_single && b == '\'') { _.in_single = true; return i + 1; }
        if (b == '`') { _.in_backtick = true; return i + 1; }
        return null;
    }
}

pub fn isAlpha(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

pub fn isDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

pub fn isAlnum(b: u8): bool {
    return isAlpha(b) || isDigit(b);
}

pub fn isPlainIdentByte(b: u8): bool {
    return isAlnum(b) || b == '_';
}

pub fn isIdentByte(b: u8): bool {
    return isAlnum(b) || b == '_' || b == '$';
}

pub fn isAsciiWs(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

pub fn trimStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isAsciiWs(s[i])) : (i += 1) {}
    return s[i..];
}

pub fn trimEnd(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && isAsciiWs(s[end - 1])) : (end -= 1) {}
    return s[0..end];
}

pub fn trimBoth(s: []const u8): []const u8 {
    return trimEnd(trimStart(s));
}

pub fn leadingIndent(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t')) : (i += 1) {}
    return s[0..i];
}

pub fn trimStartStr(s: []const u8, pfx: []const u8): []const u8 {
    if (std.mem.startsWith(u8, s, pfx)) return s[pfx.len..];
    return s;
}

pub fn trimEndStr(s: []const u8, sfx: []const u8): []const u8 {
    if (std.mem.endsWith(u8, s, sfx)) return s[0 .. s.len - sfx.len];
    return s;
}

pub fn trimEndChar(s: []const u8, ch: u8): []const u8 {
    let end = s.len;
    while (end > 0 && s[end - 1] == ch) : (end -= 1) {}
    return s[0..end];
}

pub fn isAllPlainIdent(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isPlainIdentByte(s[i])) return false;
    }
    return true;
}

pub fn isValidStartIdent(s: []const u8): bool {
    if (s.len == 0) return false;
    if (!isAlpha(s[0]) && s[0] != '_') return false;
    return isAllPlainIdent(s);
}

pub fn isNumericLiteral(s: []const u8): bool {
    const t = trimBoth(s);
    if (t.len == 0) return false;
    let i: usize = 0;
    if (t[0] == '-' || t[0] == '+') i = 1;
    if (i >= t.len) return false;
    let saw_digit = false;
    let saw_dot = false;
    while (i < t.len) : (i += 1) {
        const b = t[i];
        if (isDigit(b)) {
            saw_digit = true;
        } else if (b == '.' && !saw_dot) {
            saw_dot = true;
        } else {
            return false;
        }
    }
    return saw_digit;
}

pub fn splitLines(alloc: std.mem.Allocator, src: []const u8): RaiiColError!(ManagedVec<[]const u8>) {
    let lines = ManagedVec<[]const u8>.init(alloc);
    if (src.len == 0) return lines;
    let start: usize = 0;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        if (src[i] == '\n') {
            const line_end = if (i > start && src[i - 1] == '\r') (i - 1) else i;
            lines.push(src[start..line_end])?;
            start = i + 1;
        }
    }
    if (start < src.len) {
        const line_end = if (src[src.len - 1] == '\r') (src.len - 1) else src.len;
        lines.push(src[start..line_end])?;
    }
    return lines;
}

pub fn replaceAllStr(
    alloc: std.mem.Allocator,
    src: []const u8,
    needle: []const u8,
    repl: []const u8,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    if (needle.len == 0) {
        out.appendSlice(src)?;
        return out;
    }
    let i: usize = 0;
    while (i < src.len) {
        if (i + needle.len <= src.len && std.mem.eql(u8, src[i .. i + needle.len], needle)) {
            out.appendSlice(repl)?;
            i += needle.len;
        } else {
            out.appendByte(src[i])?;
            i += 1;
        }
    }
    return out;
}

/// Mask contiguous non-ASCII UTF-8 byte runs into ASCII-safe tokens (`__CPUTF8_<N>__`).
pub fn maskNonAsciiUtf8(alloc: std.mem.Allocator, s: []const u8): RaiiColError!MaskResult {
    let is_ascii = true;
    let k: usize = 0;
    while (k < s.len) : (k += 1) {
        if (s[k] >= 0x80) {
            is_ascii = false;
            break;
        }
    }
    if (is_ascii) {
        return MaskResult{
            masked: OwnedBytes.fromSlice(alloc, s)?,
            runs: TsStrList.init(alloc),
        };
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let runs = TsStrList.init(alloc);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] < 0x80) {
            out.appendByte(s[i])?;
            i += 1;
        } else {
            const start = i;
            while (i < s.len && s[i] >= 0x80) : (i += 1) {}
            const idx = runs.count();
            runs.push(s[start..i])?;
            out.appendFmt("__CPUTF8_{d}__", .{idx})?;
        }
    }
    return MaskResult{ masked: out, runs: runs };
}

/// Restore `__CPUTF8_<N>__` placeholders back to original UTF-8 text.
pub fn unmaskNonAsciiUtf8(
    alloc: std.mem.Allocator,
    s: []const u8,
    runs: *const TsStrList,
): RaiiColError!OwnedBytes {
    if (runs.isEmpty() || std.mem.indexOf(u8, s, "__CPUTF8_") == null) {
        return OwnedBytes.fromSlice(alloc, s);
    }
    let cur = OwnedBytes.fromSlice(alloc, s)?;
    let idx: usize = 0;
    while (idx < runs.count()) : (idx += 1) {
        let tok = OwnedBytes.init(alloc);
        tok.appendFmt("__CPUTF8_{d}__", .{idx})?;
        if (std.mem.indexOf(u8, cur.asSlice(), tok.asSlice()) != null) {
            const next = replaceAllStr(alloc, cur.asSlice(), tok.asSlice(), runs.get(idx))?;
            cur.clear();
            cur.appendSlice(next.asSlice())?;
        }
    }
    return cur;
}

/// Convert TS single-quoted string literals `'...'` to CP double-quoted `"..."`.
pub fn convertSingleQuotedStrings(alloc: std.mem.Allocator, line: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.reserve(line.len + 8)?;
    let i: usize = 0;
    let in_double = false;
    let in_backtick = false;

    while (i < line.len) {
        const b = line[i];
        if (!in_double && !in_backtick && b == '/' && i + 1 < line.len && line[i + 1] == '/') {
            out.appendSlice(line[i..])?;
            break;
        }
        if (in_double) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < line.len) {
                i += 1;
                out.appendByte(line[i])?;
            } else if (b == '"') {
                in_double = false;
            }
            i += 1;
            continue;
        }
        if (in_backtick) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < line.len) {
                i += 1;
                out.appendByte(line[i])?;
            } else if (b == '`') {
                in_backtick = false;
            }
            i += 1;
            continue;
        }
        if (b == '"') {
            in_double = true;
            out.appendByte('"')?;
            i += 1;
            continue;
        }
        if (b == '`') {
            in_backtick = true;
            out.appendByte('`')?;
            i += 1;
            continue;
        }
        if (b == '\'') {
            out.appendByte('"')?;
            i += 1;
            while (i < line.len) {
                const c = line[i];
                if (c == '\\' && i + 1 < line.len) {
                    const next = line[i + 1];
                    if (next == '\'') {
                        out.appendByte('\'')?;
                    } else {
                        out.appendByte('\\')?;
                        out.appendByte(next)?;
                    }
                    i += 2;
                    continue;
                }
                if (c == '\'') {
                    out.appendByte('"')?;
                    i += 1;
                    break;
                }
                if (c == '"') {
                    out.appendSlice("\\\"")?;
                } else {
                    out.appendByte(c)?;
                }
                i += 1;
            }
            continue;
        }
        out.appendByte(b)?;
        i += 1;
    }
    return out;
}

/// Split a line into `(code, comment)` without breaking strings.
pub fn splitInlineComment(line: []const u8): LineSplit {
    let i: usize = 0;
    let in_double = false;
    let in_single = false;
    let in_backtick = false;

    while (i < line.len) {
        const b = line[i];
        if (in_double) {
            if (b == '\\') {
                i += 2;
                continue;
            }
            if (b == '"') in_double = false;
        } else if (in_single) {
            if (b == '\\') {
                i += 2;
                continue;
            }
            if (b == '\'') in_single = false;
        } else if (in_backtick) {
            if (b == '\\') {
                i += 2;
                continue;
            }
            if (b == '`') in_backtick = false;
        } else {
            if (b == '"') {
                in_double = true;
            } else if (b == '\'') {
                in_single = true;
            } else if (b == '`') {
                in_backtick = true;
            } else if (b == '/' && i + 1 < line.len && line[i + 1] == '/') {
                return LineSplit{ code: line[0..i], comment: line[i..] };
            }
        }
        i += 1;
    }
    return LineSplit{ code: line, comment: "" };
}

/// Count `{` and `}` outside of strings and `//` comments.
pub fn countBraces(s: []const u8): BraceCounts {
    const sp = splitInlineComment(s);
    const code = sp.code;
    let res = BraceCounts{};
    let i: usize = 0;
    let in_double = false;
    let in_single = false;
    let in_backtick = false;

    while (i < code.len) {
        const b = code[i];
        if (in_double) {
            if (b == '\\') { i += 2; continue; }
            if (b == '"') in_double = false;
        } else if (in_single) {
            if (b == '\\') { i += 2; continue; }
            if (b == '\'') in_single = false;
        } else if (in_backtick) {
            if (b == '\\') { i += 2; continue; }
            if (b == '`') in_backtick = false;
        } else {
            if (b == '"') in_double = true;
            else if (b == '\'') in_single = true;
            else if (b == '`') in_backtick = true;
            else if (b == '{') res.opens += 1;
            else if (b == '}') res.closes += 1;
        }
        i += 1;
    }
    return res;
}

/// Count `(` / `)` and `[` / `]` outside of strings and `//` comments.
pub fn countParensBrackets(s: []const u8): ParenBrackDelta {
    const sp = splitInlineComment(s);
    const code = sp.code;
    let res = ParenBrackDelta{};
    let i: usize = 0;
    let in_double = false;
    let in_single = false;
    let in_backtick = false;

    while (i < code.len) {
        const b = code[i];
        if (in_double) {
            if (b == '\\') { i += 2; continue; }
            if (b == '"') in_double = false;
        } else if (in_single) {
            if (b == '\\') { i += 2; continue; }
            if (b == '\'') in_single = false;
        } else if (in_backtick) {
            if (b == '\\') { i += 2; continue; }
            if (b == '`') in_backtick = false;
        } else {
            if (b == '"') in_double = true;
            else if (b == '\'') in_single = true;
            else if (b == '`') in_backtick = true;
            else if (b == '(') res.parens += 1;
            else if (b == ')') res.parens -= 1;
            else if (b == '[') res.brackets += 1;
            else if (b == ']') res.brackets -= 1;
        }
        i += 1;
    }
    return res;
}

/// Track unescaped backticks across a line.
pub fn countBackticks(s: []const u8, start_in_bt: bool): bool {
    let in_bt = start_in_bt;
    let in_double = false;
    let in_single = false;
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (!in_double && !in_single && !in_bt && b == '/' && i + 1 < s.len && s[i + 1] == '/') {
            break;
        }
        if (in_bt) {
            if (b == '\\') { i += 2; continue; }
            if (b == '`') in_bt = false;
        } else if (in_double) {
            if (b == '\\') { i += 2; continue; }
            if (b == '"') in_double = false;
        } else if (in_single) {
            if (b == '\\') { i += 2; continue; }
            if (b == '\'') in_single = false;
        } else {
            if (b == '"') in_double = true;
            else if (b == '\'') in_single = true;
            else if (b == '`') in_bt = true;
        }
        i += 1;
    }
    return in_bt;
}

/// Find whether a TS `interface`/`class` header contains its body `{` at depth 0.
pub fn hasHeaderBodyLbrace(header: []const u8): bool {
    let angle: i32 = 0;
    let paren: i32 = 0;
    let in_str = false;
    let i: usize = 0;
    while (i < header.len) {
        const b = header[i];
        if (in_str) {
            if (b == '\\') { i += 2; continue; }
            if (b == '"' || b == '\'') in_str = false;
            i += 1;
            continue;
        }
        if (b == '"' || b == '\'') {
            in_str = true;
        } else if (b == '<') {
            angle += 1;
        } else if (b == '>') {
            if (!(i > 0 && header[i - 1] == '=') && angle > 0) angle -= 1;
        } else if (b == '(') {
            paren += 1;
        } else if (b == ')') {
            if (paren > 0) paren -= 1;
        } else if (b == '{' && angle == 0 && paren == 0) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Replace whole-word identifier `needle` with `repl` outside strings and comments.
pub fn replaceIdentWord(
    alloc: std.mem.Allocator,
    s: []const u8,
    needle: []const u8,
    repl: []const u8,
): RaiiColError!OwnedBytes {
    if (needle.len == 0 || std.mem.indexOf(u8, s, needle) == null) {
        return OwnedBytes.fromSlice(alloc, s);
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 16)?;
    let i: usize = 0;
    let in_double = false;
    let in_single = false;
    let in_backtick = false;

    while (i < s.len) {
        const b = s[i];
        if (!in_double && !in_single && !in_backtick && b == '/' && i + 1 < s.len && s[i + 1] == '/') {
            out.appendSlice(s[i..])?;
            break;
        }
        if (in_double) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < s.len) { i += 1; out.appendByte(s[i])?; }
            else if (b == '"') in_double = false;
            i += 1;
            continue;
        }
        if (in_single) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < s.len) { i += 1; out.appendByte(s[i])?; }
            else if (b == '\'') in_single = false;
            i += 1;
            continue;
        }
        if (in_backtick) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < s.len) { i += 1; out.appendByte(s[i])?; }
            else if (b == '`') in_backtick = false;
            i += 1;
            continue;
        }
        if (b == '"') { in_double = true; out.appendByte('"')?; i += 1; continue; }
        if (b == '\'') { in_single = true; out.appendByte('\'')?; i += 1; continue; }
        if (b == '`') { in_backtick = true; out.appendByte('`')?; i += 1; continue; }
        if (i + needle.len <= s.len && std.mem.eql(u8, s[i .. i + needle.len], needle)) {
            const prev_ok = i == 0 || !isIdentByte(s[i - 1]);
            const next_ok = i + needle.len == s.len || !isIdentByte(s[i + needle.len]);
            if (prev_ok && next_ok) {
                out.appendSlice(repl)?;
                i += needle.len;
                continue;
            }
        }
        out.appendByte(b)?;
        i += 1;
    }
    return out;
}

/// Replace exact substring `needle` with `repl` outside strings and comments.
pub fn replaceOutsideStrings(
    alloc: std.mem.Allocator,
    s: []const u8,
    needle: []const u8,
    repl: []const u8,
): RaiiColError!OwnedBytes {
    if (needle.len == 0 || std.mem.indexOf(u8, s, needle) == null) {
        return OwnedBytes.fromSlice(alloc, s);
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 8)?;
    let i: usize = 0;
    let in_double = false;
    let in_single = false;
    let in_backtick = false;

    while (i < s.len) {
        const b = s[i];
        if (!in_double && !in_single && !in_backtick && b == '/' && i + 1 < s.len && s[i + 1] == '/') {
            out.appendSlice(s[i..])?;
            break;
        }
        if (in_double) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < s.len) { i += 1; out.appendByte(s[i])?; }
            else if (b == '"') in_double = false;
            i += 1;
            continue;
        }
        if (in_single) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < s.len) { i += 1; out.appendByte(s[i])?; }
            else if (b == '\'') in_single = false;
            i += 1;
            continue;
        }
        if (in_backtick) {
            out.appendByte(b)?;
            if (b == '\\' && i + 1 < s.len) { i += 1; out.appendByte(s[i])?; }
            else if (b == '`') in_backtick = false;
            i += 1;
            continue;
        }
        if (b == '"') { in_double = true; out.appendByte('"')?; i += 1; continue; }
        if (b == '\'') { in_single = true; out.appendByte('\'')?; i += 1; continue; }
        if (b == '`') { in_backtick = true; out.appendByte('`')?; i += 1; continue; }
        if (i + needle.len <= s.len && std.mem.eql(u8, s[i .. i + needle.len], needle)) {
            out.appendSlice(repl)?;
            i += needle.len;
            continue;
        }
        out.appendByte(b)?;
        i += 1;
    }
    return out;
}

pub fn splitTopLevel(alloc: std.mem.Allocator, s: []const u8, delim: u8): RaiiColError!TsStrList {
    let parts = TsStrList.init(alloc);
    let cur = OwnedBytes.init(alloc);
    let d_a: i32 = 0;
    let d_p: i32 = 0;
    let d_b: i32 = 0;
    let d_c: i32 = 0;
    let in_double = false;
    let in_single = false;
    let in_backtick = false;
    let prev_bs = false;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (in_double) {
            cur.appendByte(ch)?;
            if (ch == '"' && !prev_bs) in_double = false;
            prev_bs = ch == '\\' && !prev_bs;
            continue;
        }
        if (in_single) {
            cur.appendByte(ch)?;
            if (ch == '\'' && !prev_bs) in_single = false;
            prev_bs = ch == '\\' && !prev_bs;
            continue;
        }
        if (in_backtick) {
            cur.appendByte(ch)?;
            if (ch == '`' && !prev_bs) in_backtick = false;
            prev_bs = ch == '\\' && !prev_bs;
            continue;
        }
        prev_bs = false;
        if (ch == delim && d_a == 0 && d_p == 0 && d_b == 0 && d_c == 0) {
            parts.push(trimBoth(cur.asSlice()))?;
            cur.clear();
            continue;
        }
        if (ch == '"') in_double = true;
        else if (ch == '\'') in_single = true;
        else if (ch == '`') in_backtick = true;
        else if (ch == '<') d_a += 1;
        else if (ch == '>' && d_a > 0) d_a -= 1;
        else if (ch == '(') d_p += 1;
        else if (ch == ')' && d_p > 0) d_p -= 1;
        else if (ch == '[') d_b += 1;
        else if (ch == ']' && d_b > 0) d_b -= 1;
        else if (ch == '{') d_c += 1;
        else if (ch == '}' && d_c > 0) d_c -= 1;
        cur.appendByte(ch)?;
    }
    const rem = trimBoth(cur.asSlice());
    if (rem.len > 0) parts.push(rem)?;
    return parts;
}

/// Split an expression string by `delim` at top level of `()`, `[]`, `{}` (ignoring `<` / `>`).
pub fn splitExprTopLevel(alloc: std.mem.Allocator, s: []const u8, delim: u8): RaiiColError!TsStrList {
    let parts = TsStrList.init(alloc);
    let cur = OwnedBytes.init(alloc);
    let d_p: i32 = 0;
    let d_b: i32 = 0;
    let d_c: i32 = 0;
    let in_double = false;
    let in_single = false;
    let in_backtick = false;
    let prev_bs = false;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (in_double) {
            cur.appendByte(ch)?;
            if (ch == '"' && !prev_bs) in_double = false;
            prev_bs = ch == '\\' && !prev_bs;
            continue;
        }
        if (in_single) {
            cur.appendByte(ch)?;
            if (ch == '\'' && !prev_bs) in_single = false;
            prev_bs = ch == '\\' && !prev_bs;
            continue;
        }
        if (in_backtick) {
            cur.appendByte(ch)?;
            if (ch == '`' && !prev_bs) in_backtick = false;
            prev_bs = ch == '\\' && !prev_bs;
            continue;
        }
        prev_bs = false;
        if (ch == delim && d_p == 0 && d_b == 0 && d_c == 0) {
            parts.push(trimBoth(cur.asSlice()))?;
            cur.clear();
            continue;
        }
        if (ch == '"') in_double = true;
        else if (ch == '\'') in_single = true;
        else if (ch == '`') in_backtick = true;
        else if (ch == '(') d_p += 1;
        else if (ch == ')' && d_p > 0) d_p -= 1;
        else if (ch == '[') d_b += 1;
        else if (ch == ']' && d_b > 0) d_b -= 1;
        else if (ch == '{') d_c += 1;
        else if (ch == '}' && d_c > 0) d_c -= 1;
        cur.appendByte(ch)?;
    }
    const rem = trimBoth(cur.asSlice());
    if (rem.len > 0) parts.push(rem)?;
    return parts;
}

/// Find the index of matching closing delimiter starting at `open_idx`.
pub fn findMatchingDelim(s: []const u8, open_idx: usize, open: u8, close: u8): usize? {
    if (open_idx >= s.len || s[open_idx] != open) return null;
    let depth: i32 = 0;
    let i = open_idx;
    let in_double = false;
    let in_single = false;
    let in_backtick = false;

    while (i < s.len) {
        const b = s[i];
        if (in_double) {
            if (b == '\\') { i += 2; continue; }
            if (b == '"') in_double = false;
        } else if (in_single) {
            if (b == '\\') { i += 2; continue; }
            if (b == '\'') in_single = false;
        } else if (in_backtick) {
            if (b == '\\') { i += 2; continue; }
            if (b == '`') in_backtick = false;
        } else {
            if (b == '"') {
                in_double = true;
            } else if (b == '\'') {
                in_single = true;
            } else if (b == '`') {
                in_backtick = true;
            } else if (b == open) {
                depth += 1;
            } else if (b == close) {
                if (open == '<' && close == '>' && i > 0 && s[i - 1] == '=') {
                    i += 1;
                    continue;
                }
                depth -= 1;
                if (depth == 0) return i;
            }
        }
        i += 1;
    }
    return null;
}

pub fn extractQuotedSpecifier(s: []const u8): QuotedSpec? {
    let idx: usize = 0;
    while (idx < s.len) : (idx += 1) {
        const b = s[idx];
        if (b == '"' || b == '\'') {
            let j = idx + 1;
            while (j < s.len && s[j] != b) {
                if (s[j] == '\\') {
                    j += 2;
                    continue;
                }
                j += 1;
            }
            if (j < s.len) {
                return QuotedSpec{ text: s[idx + 1 .. j], start: idx, end: j + 1 };
            }
        }
    }
    return null;
}

// ============================================================================
// TypeScript Type Mapping Engine
// ============================================================================

pub fn isComplexTsType(raw: []const u8): bool {
    const t = trimBoth(raw);
    return std.mem.indexOf(u8, t, " extends ") != null
        || std.mem.indexOf(u8, t, "keyof ") != null
        || std.mem.indexOf(u8, t, "typeof ") != null
        || std.mem.indexOf(u8, t, "infer ") != null
        || std.mem.indexOf(u8, t, " in ") != null
        || std.mem.indexOf(u8, t, "=>") != null
        || std.mem.indexOfScalar(u8, t, '`') != null
        || std.mem.indexOfScalar(u8, t, '&') != null
        || std.mem.indexOfScalar(u8, t, '{') != null
        || std.mem.indexOfScalar(u8, t, '}') != null
        || std.mem.indexOf(u8, t, "-?") != null
        || std.mem.indexOf(u8, t, "is ") != null;
}

/// Simplify TS generic parameter list `<const in out T extends Foo = Bar, U>` -> `<T, U>`.
pub fn simplifyTsGenerics(alloc: std.mem.Allocator, raw: []const u8): RaiiColError!OwnedBytes {
    const t = trimBoth(raw);
    let out = OwnedBytes.init(alloc);
    if (t.len < 2 || t[0] != '<' || t[t.len - 1] != '>') return out;
    const parts = splitTopLevel(alloc, t[1 .. t.len - 1], ',')?;
    let names = TsStrList.init(alloc);
    let idx: usize = 0;
    while (idx < parts.count()) : (idx += 1) {
        let p = trimBoth(parts.get(idx));
        while (true) {
            if (std.mem.startsWith(u8, p, "const ")) p = trimBoth(p[6..]);
            else if (std.mem.startsWith(u8, p, "in ")) p = trimBoth(p[3..]);
            else if (std.mem.startsWith(u8, p, "out ")) p = trimBoth(p[4..]);
            else break;
        }
        let ne: usize = 0;
        while (ne < p.len && isPlainIdentByte(p[ne])) : (ne += 1) {}
        const name = p[0..ne];
        if (name.len > 0 && isAlpha(name[0])) {
            names.push(name)?;
        }
    }
    if (!names.isEmpty()) {
        const joined = names.join(alloc, ", ")?;
        out.appendByte('<')?;
        out.appendSlice(joined.asSlice())?;
        out.appendByte('>')?;
    }
    return out;
}

pub fn cleanMappedType(mapped: []const u8): []const u8 {
    if (pos := std.mem.indexOf(u8, mapped, " /*")) {
        return trimBoth(mapped[0..pos]);
    }
    return trimBoth(mapped);
}

pub fn mapTsType(alloc: std.mem.Allocator, raw: []const u8, todo_count: *usize): RaiiColError!OwnedBytes {
    let t = trimBoth(trimEndChar(trimBoth(raw), ';'));
    if (t.len == 0) return OwnedBytes.fromSlice(alloc, "string");
    while (std.mem.startsWith(u8, t, "readonly ")) {
        t = trimBoth(t[9..]);
    }
    while (t.len >= 2 && t[0] == '(' && t[t.len - 1] == ')') {
        if (close := findMatchingDelim(t, 0, '(', ')')) {
            if (close == t.len - 1) {
                t = trimBoth(t[1 .. t.len - 1]);
                continue;
            }
        }
        break;
    }

    // Union with null / undefined: `T | null | undefined` -> `T?`
    const union_parts = splitTopLevel(alloc, t, '|')?;
    if (union_parts.count() > 1) {
        let nullable = false;
        let non_null = TsStrList.init(alloc);
        let ui: usize = 0;
        while (ui < union_parts.count()) : (ui += 1) {
            const p = trimBoth(union_parts.get(ui));
            if (std.mem.eql(u8, p, "null") || std.mem.eql(u8, p, "undefined") || std.mem.eql(u8, p, "void")) {
                nullable = true;
            } else if (p.len > 0) {
                non_null.push(p)?;
            }
        }
        if (non_null.isEmpty()) return OwnedBytes.fromSlice(alloc, "string?");
        if (non_null.count() == 1) {
            const base = mapTsType(alloc, non_null.get(0), todo_count)?;
            const bs = base.asSlice();
            if (nullable && (bs.len == 0 || bs[bs.len - 1] != '?') && std.mem.indexOf(u8, bs, "/* TODO") == null) {
                let out = OwnedBytes.init(alloc);
                out.appendSlice(bs)?;
                out.appendByte('?')?;
                return out;
            }
            return base;
        }
        let all_str = true;
        let all_bool = true;
        let all_num = true;
        let k: usize = 0;
        while (k < non_null.count()) : (k += 1) {
            const p = non_null.get(k);
            const is_s = p.len >= 2 && ((p[0] == '"' && p[p.len - 1] == '"') || (p[0] == '\'' && p[p.len - 1] == '\''));
            if (!is_s) all_str = false;
            if (!std.mem.eql(u8, p, "true") && !std.mem.eql(u8, p, "false")) all_bool = false;
            if (!isNumericLiteral(p)) all_num = false;
        }
        if (all_str) return OwnedBytes.fromSlice(alloc, if (nullable) "string?" else "string");
        if (all_bool) return OwnedBytes.fromSlice(alloc, if (nullable) "bool?" else "bool");
        if (all_num) return OwnedBytes.fromSlice(alloc, if (nullable) "f64?" else "f64");
        todo_count.* += 1;
        return OwnedBytes.fromSlice(
            alloc,
            if (nullable) "string? /* TODO(cap-migrate): refine union type */" else "string /* TODO(cap-migrate): refine union type */",
        );
    }

    // TS function types `(...) => Ret` -> `auto`
    if (std.mem.indexOf(u8, t, "=>") != null && t.len > 0 && t[0] == '(') {
        return OwnedBytes.fromSlice(alloc, "auto");
    }
    if (isComplexTsType(t)) {
        todo_count.* += 1;
        return OwnedBytes.fromSlice(alloc, "string /* TODO(cap-migrate): refine complex TS type */");
    }

    // Direct primitive mappings
    if (std.mem.eql(u8, t, "number")) return OwnedBytes.fromSlice(alloc, "f64");
    if (std.mem.eql(u8, t, "boolean")) return OwnedBytes.fromSlice(alloc, "bool");
    if (std.mem.eql(u8, t, "string")) return OwnedBytes.fromSlice(alloc, "string");
    if (std.mem.eql(u8, t, "void") || std.mem.eql(u8, t, "never")) return OwnedBytes.fromSlice(alloc, "void");
    if (std.mem.eql(u8, t, "bigint")) return OwnedBytes.fromSlice(alloc, "i64");
    if (std.mem.eql(u8, t, "Uint8Array") || std.mem.eql(u8, t, "Buffer")) return OwnedBytes.fromSlice(alloc, "[]u8");
    if (std.mem.eql(u8, t, "null") || std.mem.eql(u8, t, "undefined")) return OwnedBytes.fromSlice(alloc, "string?");
    if (std.mem.eql(u8, t, "Function")) return OwnedBytes.fromSlice(alloc, "auto");
    if (std.mem.eql(u8, t, "any") || std.mem.eql(u8, t, "unknown") || std.mem.eql(u8, t, "object") || std.mem.eql(u8, t, "Object")) {
        todo_count.* += 1;
        return OwnedBytes.fromSlice(alloc, "string /* TODO(cap-migrate): refine dynamic type */");
    }

    // Literal types
    if (t.len >= 2 && ((t[0] == '"' && t[t.len - 1] == '"') || (t[0] == '\'' && t[t.len - 1] == '\''))) {
        return OwnedBytes.fromSlice(alloc, "string");
    }
    if (std.mem.eql(u8, t, "true") || std.mem.eql(u8, t, "false")) return OwnedBytes.fromSlice(alloc, "bool");
    if (isNumericLiteral(t)) return OwnedBytes.fromSlice(alloc, "f64");

    // Trailing array syntax `T[]`
    if (std.mem.endsWith(u8, t, "[]")) {
        const mapped = mapTsType(alloc, t[0 .. t.len - 2], todo_count)?;
        let out = OwnedBytes.init(alloc);
        out.appendSlice("[]")?;
        out.appendSlice(cleanMappedType(mapped.asSlice()))?;
        return out;
    }

    // Tuple syntax `[A, B]`
    if (t.len >= 2 && t[0] == '[' && t[t.len - 1] == ']') {
        const inner = t[1 .. t.len - 1];
        const parts = splitTopLevel(alloc, inner, ',')?;
        if (parts.isEmpty()) return OwnedBytes.fromSlice(alloc, "[]string");
        let elems = TsStrList.init(alloc);
        let ei: usize = 0;
        while (ei < parts.count()) : (ei += 1) {
            const m = mapTsType(alloc, parts.get(ei), todo_count)?;
            elems.push(cleanMappedType(m.asSlice()))?;
        }
        const joined = elems.join(alloc, ", ")?;
        let out = OwnedBytes.init(alloc);
        out.appendByte('[')?;
        out.appendSlice(joined.asSlice())?;
        out.appendByte(']')?;
        return out;
    }

    // Generic wrappers
    if (lt := std.mem.indexOfScalar(u8, t, '<')) {
        if (t[t.len - 1] == '>') {
            if (close := findMatchingDelim(t, lt, '<', '>')) {
                if (close == t.len - 1) {
                    const base = trimBoth(t[0..lt]);
                    const args = splitTopLevel(alloc, t[lt + 1 .. t.len - 1], ',')?;
                    const arg0: []const u8 = if (args.count() > 0) args.get(0) else "";
                    const arg1: []const u8 = if (args.count() > 1) args.get(1) else "string";

                    if (std.mem.eql(u8, base, "Promise") || std.mem.eql(u8, base, "PromiseLike") || std.mem.eql(u8, base, "Awaited")) {
                        return mapTsType(alloc, if (arg0.len > 0) arg0 else "void", todo_count);
                    }
                    if (std.mem.eql(u8, base, "Array") || std.mem.eql(u8, base, "ReadonlyArray")) {
                        const m = mapTsType(alloc, if (arg0.len > 0) arg0 else "string", todo_count)?;
                        let out = OwnedBytes.init(alloc);
                        out.appendSlice("[]")?;
                        out.appendSlice(cleanMappedType(m.asSlice()))?;
                        return out;
                    }
                    if (std.mem.eql(u8, base, "Record") || std.mem.eql(u8, base, "Map") || std.mem.eql(u8, base, "WeakMap")) {
                        const mk = mapTsType(alloc, if (arg0.len > 0) arg0 else "string", todo_count)?;
                        const mv = mapTsType(alloc, arg1, todo_count)?;
                        let out = OwnedBytes.init(alloc);
                        out.appendFmt("Map<{s}, {s}>", .{ cleanMappedType(mk.asSlice()), cleanMappedType(mv.asSlice()) })?;
                        return out;
                    }
                    if (std.mem.eql(u8, base, "Set") || std.mem.eql(u8, base, "WeakSet")) {
                        const mv = mapTsType(alloc, if (arg0.len > 0) arg0 else "string", todo_count)?;
                        let out = OwnedBytes.init(alloc);
                        out.appendFmt("Set<{s}>", .{cleanMappedType(mv.asSlice())})?;
                        return out;
                    }
                    if (std.mem.eql(u8, base, "Partial")
                        || std.mem.eql(u8, base, "Required")
                        || std.mem.eql(u8, base, "Readonly")
                        || std.mem.eql(u8, base, "Prettify")
                        || std.mem.eql(u8, base, "NonNullable"))
                    {
                        return mapTsType(alloc, if (arg0.len > 0) arg0 else "string", todo_count);
                    }
                    if (std.mem.eql(u8, base, "Omit")
                        || std.mem.eql(u8, base, "Pick")
                        || std.mem.eql(u8, base, "Exclude")
                        || std.mem.eql(u8, base, "Extract")
                        || std.mem.eql(u8, base, "ReturnType")
                        || std.mem.eql(u8, base, "Parameters"))
                    {
                        todo_count.* += 1;
                        return OwnedBytes.fromSlice(alloc, "string /* TODO(cap-migrate): refine TS utility type */");
                    }
                    let mapped_args = TsStrList.init(alloc);
                    let ai: usize = 0;
                    while (ai < args.count()) : (ai += 1) {
                        const m = mapTsType(alloc, args.get(ai), todo_count)?;
                        mapped_args.push(cleanMappedType(m.asSlice()))?;
                    }
                    const joined = mapped_args.join(alloc, ", ")?;
                    let out = OwnedBytes.init(alloc);
                    out.appendFmt("{s}<{s}>", .{ base, joined.asSlice() })?;
                    return out;
                }
            }
        }
    }

    if (std.mem.indexOfScalar(u8, t, '[') != null && std.mem.indexOfScalar(u8, t, ']') != null) {
        todo_count.* += 1;
        return OwnedBytes.fromSlice(alloc, "string /* TODO(cap-migrate): refine indexed access type */");
    }
    return OwnedBytes.fromSlice(alloc, t);
}

pub fn defaultValueForCpType(ty: []const u8): []const u8 {
    const clean = cleanMappedType(ty);
    if (clean.len > 0 && clean[clean.len - 1] == '?') return "null";
    if (std.mem.startsWith(u8, clean, "[]")) return "[]";
    if (std.mem.eql(u8, clean, "bool")) return "false";
    if (std.mem.eql(u8, clean, "string")) return "\"\"";
    if (std.mem.eql(u8, clean, "f32") || std.mem.eql(u8, clean, "f64")) return "0.0";
    const ints: [10][]const u8 = .{ "i8", "i16", "i32", "i64", "isize", "u8", "u16", "u32", "u64", "usize" };
    let idx: usize = 0;
    while (idx < ints.len) : (idx += 1) {
        if (std.mem.eql(u8, clean, ints[idx])) return "0";
    }
    return "";
}

pub fn formatReturnType(
    alloc: std.mem.Allocator,
    raw_ret: []const u8,
    has_ret: bool,
    todo_count: *usize,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    if (!has_ret) return out;
    const r = trimBoth(raw_ret);
    if (r.len == 0) return out;
    const mapped = mapTsType(alloc, r, todo_count)?;
    const clean = cleanMappedType(mapped.asSlice());
    if (clean.len == 0 || std.mem.eql(u8, clean, "void")) return out;
    out.appendFmt(": {s}", .{clean})?;
    return out;
}

/// Standalone TS import specifier rewriter (relative paths -> `.cp`, node/test pkgs -> `cap:*`).
pub fn rewriteTsImportSource(alloc: std.mem.Allocator, raw_pkg: []const u8): RaiiColError!OwnedBytes {
    const p = trimBoth(raw_pkg);
    if (std.mem.startsWith(u8, p, "./") || std.mem.startsWith(u8, p, "../")) {
        const exts: [6][]const u8 = .{ ".ts", ".tsx", ".mts", ".js", ".jsx", ".mjs" };
        let ei: usize = 0;
        while (ei < exts.len) : (ei += 1) {
            if (std.mem.endsWith(u8, p, exts[ei])) {
                let out = OwnedBytes.init(alloc);
                out.appendSlice(p[0 .. p.len - exts[ei].len])?;
                out.appendSlice(".cp")?;
                return out;
            }
        }
        if (std.mem.endsWith(u8, p, ".cp")) return OwnedBytes.fromSlice(alloc, p);
        let out = OwnedBytes.init(alloc);
        out.appendSlice(p)?;
        out.appendSlice(".cp")?;
        return out;
    }
    const stripped = trimStartStr(p, "node:");
    if (std.mem.eql(u8, stripped, "fs") || std.mem.eql(u8, stripped, "fs/promises")) return OwnedBytes.fromSlice(alloc, "cap:fs");
    if (std.mem.eql(u8, stripped, "path")) return OwnedBytes.fromSlice(alloc, "cap:path");
    if (std.mem.eql(u8, stripped, "crypto")) return OwnedBytes.fromSlice(alloc, "cap:crypto");
    if (std.mem.eql(u8, stripped, "http") || std.mem.eql(u8, stripped, "https")) return OwnedBytes.fromSlice(alloc, "cap:http");
    if (std.mem.eql(u8, stripped, "os")) return OwnedBytes.fromSlice(alloc, "cap:os");
    if (std.mem.eql(u8, stripped, "url")) return OwnedBytes.fromSlice(alloc, "cap:url");
    if (std.mem.eql(u8, stripped, "net")) return OwnedBytes.fromSlice(alloc, "cap:net");
    if (std.mem.eql(u8, stripped, "zlib")) return OwnedBytes.fromSlice(alloc, "cap:zlib");
    if (std.mem.eql(u8, p, "bun:test") || std.mem.eql(u8, p, "vitest") || std.mem.eql(u8, p, "@playwright/test") || std.mem.eql(u8, stripped, "test")) {
        return OwnedBytes.fromSlice(alloc, "cap:test");
    }
    return OwnedBytes.fromSlice(alloc, p);
}

/// Self-hosted parser probe: verify a standalone CP snippet parses cleanly with `cpc_cp`'s Parser.
pub fn cpSnippetParsesOk(alloc: std.mem.Allocator, cp_snippet: []const u8): RaiiColError!bool {
    const lex_out = tokenize(alloc, cp_snippet)?;
    if (lex_out.error_count > 0) return false;
    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc,
        cp_snippet,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        &pool,
        &diags,
        activeLimits(),
    );
    * = parseModuleWithRecovery(&parser)?;
    return !diags.hasErrors();
}
