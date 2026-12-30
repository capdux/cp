// cpc_cp/src/migrate/rs_util.cp
// Rust -> CP lexer/scanner, lifetime erasure, delimiter matching, type mapper,
// `use` import converter, parameter converter, and self-hosted parser probe.
// 100% Safe CP (Strict-RAII, zero `var`, zero `zig{}`, zero manual allocators).

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { tokenize } from "../lexer.cp";
import { activeLimits } from "../limits.cp";
import { DiagnosticBag } from "../diagnostic.cp";
import { AstPool } from "../ast_pool.cp";
import { Parser } from "../parser/state.cp";
import { parseModuleWithRecovery } from "../parser/decl.cp";

pub struct StrSpan {
    pub start: usize = 0,
    pub len: usize = 0,
}

/// RAII contiguous string list backed by an `OwnedBytes` pool + `ManagedVec<StrSpan>`.
pub struct StrList {
    pub pool: OwnedBytes,
    pub spans: ManagedVec<StrSpan>,

    pub static fn init(alloc: std.mem.Allocator): StrList {
        return StrList{
            pool: OwnedBytes.init(alloc),
            spans: ManagedVec<StrSpan>.init(alloc),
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
        _.spans.push(StrSpan{ start: start, len: s.len })?;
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

pub struct DelimCounts {
    pub braces: i32 = 0,
    pub parens: i32 = 0,
    pub brackets: i32 = 0,
    pub saw_delim: bool = false,
}

pub struct ParamsResult {
    pub params: OwnedBytes,
    pub is_static: bool = false,

    ~init() {
        _.params.~init();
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

pub fn isIdentByte(b: u8): bool {
    return isAlnum(b) || b == '_';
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

pub fn trimEndChar(s: []const u8, ch: u8): []const u8 {
    let end = s.len;
    while (end > 0 && s[end - 1] == ch) : (end -= 1) {}
    return s[0..end];
}

pub fn trimStartStr(s: []const u8, pfx: []const u8): []const u8 {
    if (std.mem.startsWith(u8, s, pfx)) {
        return s[pfx.len..];
    }
    return s;
}

pub fn trimEndStr(s: []const u8, sfx: []const u8): []const u8 {
    if (std.mem.endsWith(u8, s, sfx)) {
        return s[0 .. s.len - sfx.len];
    }
    return s;
}

pub fn isAllIdentChars(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isIdentByte(s[i])) return false;
    }
    return true;
}

fn hexVal(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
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

fn isCpReservedKw(s: []const u8): bool {
    const kws: [66][]const u8 = .{
        "in", "of", "class", "interface", "extends", "implements", "new", "delete",
        "import", "export", "from", "default", "switch", "case", "catch", "finally",
        "throw", "try", "var", "function", "null", "undefined", "this", "super",
        "defer", "errdefer", "actor", "spawn", "receive", "reply", "comptime", "zig",
        "string", "void", "bool", "err", "type", "fn", "let", "const", "mut",
        "struct", "enum", "union", "trait", "impl", "pub", "priv", "static", "async",
        "await", "move", "ref", "unsafe", "extern", "return", "if", "else", "while",
        "for", "break", "continue", "true", "false", "as", "match",
    };
    let i: usize = 0;
    while (i < kws.len) : (i += 1) {
        if (std.mem.eql(u8, s, kws[i])) return true;
    }
    return false;
}

/// Sanitize a Rust identifier into a valid non-keyword CP identifier.
pub fn sanitizeCpIdent(alloc: std.mem.Allocator, name: []const u8): RaiiColError!OwnedBytes {
    const trimmed = trimBoth(name);
    if (trimmed.len == 0) {
        return OwnedBytes.fromSlice(alloc, "_unused");
    }
    const clean0 = trimStartStr(trimmed, "r#");
    const clean = if (std.mem.eql(u8, clean0, "_")) "_unused" else clean0;
    if (isCpReservedKw(clean)) {
        let out = OwnedBytes.init(alloc);
        out.appendSlice(clean)?;
        out.appendByte('_')?;
        return out;
    }
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < clean.len) : (i += 1) {
        const b = clean[i];
        if (i == 0) {
            if (isAlpha(b) || b == '_') {
                out.appendByte(b)?;
            } else {
                out.appendByte('_')?;
            }
        } else if (isIdentByte(b)) {
            out.appendByte(b)?;
        } else {
            out.appendByte('_')?;
        }
    }
    if (out.isEmpty()) {
        out.appendSlice("_unused")?;
    }
    return out;
}

/// Normalize Rust raw strings (`r"..."`, `r#"..."#`, `br#"..."#`), byte strings (`b"..."`),
/// byte char literals (`b'x'`), and nested block comments `/* ... */` into CP-lexer-safe forms.
pub fn preprocessRustSource(alloc: std.mem.Allocator, source: []const u8): RaiiColError!OwnedBytes {
    const len = source.len;
    let out = OwnedBytes.init(alloc);
    out.reserve(len + 64)?;
    let i: usize = 0;

    while (i < len) {
        // 1. Line comment `// ...`
        if (source[i] == '/' && i + 1 < len && source[i + 1] == '/') {
            while (i < len && source[i] != '\n') : (i += 1) {
                out.appendByte(source[i])?;
            }
            continue;
        }

        // 2. Nested block comment `/* ... */`
        if (source[i] == '/' && i + 1 < len && source[i + 1] == '*') {
            let depth: usize = 1;
            i += 2;
            const start = i;
            while (i < len && depth > 0) {
                if (source[i] == '/' && i + 1 < len && source[i + 1] == '*') {
                    depth += 1;
                    i += 2;
                } else if (source[i] == '*' && i + 1 < len && source[i + 1] == '/') {
                    depth -= 1;
                    i += 2;
                } else {
                    i += 1;
                }
            }
            const comment_end = if (depth == 0 && i >= 2) (i - 2) else i;
            const body = source[start..comment_end];
            if (std.mem.indexOfScalar(u8, body, '\n') != null) {
                let ls: usize = 0;
                while (ls <= body.len) {
                    const nl_opt = std.mem.indexOfScalarPos(u8, body, ls, '\n');
                    const le = nl_opt ?? body.len;
                    out.appendSlice("// ")?;
                    out.appendSlice(trimBoth(body[ls..le]))?;
                    out.appendByte('\n')?;
                    if (nl_opt == null) break;
                    ls = le + 1;
                }
            } else {
                out.appendByte(' ')?;
            }
            continue;
        }

        // 3. Raw byte string `br"..."` / `br#"..."#` or raw string `r"..."` / `r#"..."#`
        const prev_is_ident = i > 0 && isIdentByte(source[i - 1]);
        if (!prev_is_ident) {
            let plen: usize = 0;
            if (source[i] == 'b' && i + 1 < len && source[i + 1] == 'r') {
                plen = 2;
            } else if (source[i] == 'r') {
                plen = 1;
            }
            if (plen > 0) {
                let j = i + plen;
                let hashes: usize = 0;
                while (j < len && source[j] == '#') {
                    hashes += 1;
                    j += 1;
                }
                if (j < len && source[j] == '"') {
                    j += 1;
                    const content_start = j;
                    let found_end = false;
                    let content_end: usize = j;
                    let next_i: usize = j;
                    while (j < len) {
                        if (source[j] == '"') {
                            let h: usize = 0;
                            while (h < hashes && j + 1 + h < len && source[j + 1 + h] == '#') : (h += 1) {}
                            if (h == hashes) {
                                found_end = true;
                                content_end = j;
                                next_i = j + 1 + hashes;
                                break;
                            }
                        }
                        j += 1;
                    }
                    if (found_end) {
                        const raw_content = source[content_start..content_end];
                        out.appendByte('"')?;
                        let k: usize = 0;
                        while (k < raw_content.len) : (k += 1) {
                            const c = raw_content[k];
                            if (c == '\\') {
                                out.appendSlice("\\\\")?;
                            } else if (c == '"') {
                                out.appendSlice("\\\"")?;
                            } else if (c == '\n') {
                                out.appendSlice("\\n")?;
                            } else if (c == '\r') {
                                out.appendSlice("\\r")?;
                            } else if (c == '\t') {
                                out.appendSlice("\\t")?;
                            } else {
                                out.appendByte(c)?;
                            }
                        }
                        out.appendByte('"')?;
                        i = next_i;
                        continue;
                    }
                }
            }
        }

        // 4. Byte string `b"..."`
        if (!prev_is_ident && source[i] == 'b' && i + 1 < len && source[i + 1] == '"') {
            i += 1;
        }

        // 5. Byte character literal `b'x'` / `b'\n'` / `b'\x1b'`
        if (!prev_is_ident && source[i] == 'b' && i + 1 < len && source[i + 1] == '\'') {
            let j = i + 2;
            let has_val = false;
            let byte_val: u8 = 0;
            if (j < len && source[j] == '\\') {
                j += 1;
                if (j < len) {
                    const esc = source[j];
                    j += 1;
                    if (esc == 'n') {
                        byte_val = '\n';
                        has_val = true;
                    } else if (esc == 'r') {
                        byte_val = '\r';
                        has_val = true;
                    } else if (esc == 't') {
                        byte_val = '\t';
                        has_val = true;
                    } else if (esc == '\\') {
                        byte_val = '\\';
                        has_val = true;
                    } else if (esc == '\'') {
                        byte_val = '\'';
                        has_val = true;
                    } else if (esc == '"') {
                        byte_val = '"';
                        has_val = true;
                    } else if (esc == '0') {
                        byte_val = 0;
                        has_val = true;
                    } else if (esc == 'x' && j + 2 <= len) {
                        if (hi := hexVal(source[j])) {
                            if (lo := hexVal(source[j + 1])) {
                                byte_val = (hi << 4) | lo;
                                has_val = true;
                            }
                        }
                        j += 2;
                    } else {
                        byte_val = esc;
                        has_val = true;
                    }
                }
            } else if (j < len) {
                byte_val = source[j];
                j += 1;
                has_val = true;
            }
            if (has_val && j < len && source[j] == '\'') {
                out.appendFmt("{d}", .{byte_val})?;
                i = j + 1;
                continue;
            }
        }

        // 6. Normal double-quoted string `"..."`
        if (source[i] == '"') {
            out.appendByte('"')?;
            i += 1;
            while (i < len) {
                const c = source[i];
                if (c == '\\' && i + 1 < len) {
                    if (source[i + 1] == '\n') {
                        i += 2;
                        while (i < len && (source[i] == ' ' || source[i] == '\t')) : (i += 1) {}
                        continue;
                    }
                    out.appendByte('\\')?;
                    out.appendByte(source[i + 1])?;
                    i += 2;
                    continue;
                }
                if (c == '"') {
                    out.appendByte('"')?;
                    i += 1;
                    break;
                }
                if (c == '\n') {
                    out.appendSlice("\\n")?;
                    i += 1;
                    continue;
                }
                if (c == '\r') {
                    i += 1;
                    continue;
                }
                out.appendByte(c)?;
                i += 1;
            }
            continue;
        }

        // 7. Default byte copy (UTF-8 safe)
        out.appendByte(source[i])?;
        i += 1;
    }

    return out;
}

/// Strip Rust lifetimes (`'a`, `'static`, `'_`) and loop labels (`'outer:`) outside string literals,
/// preserving valid char literals (`'a'`, `'\n'`, `'\''`).
pub fn stripRustLifetimes(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    const len = s.len;
    let out = OwnedBytes.init(alloc);
    out.reserve(len)?;
    let i: usize = 0;
    let in_string = false;

    while (i < len) {
        if (in_string) {
            if (s[i] == '\\' && i + 1 < len) {
                out.appendByte('\\')?;
                out.appendByte(s[i + 1])?;
                i += 2;
                continue;
            }
            if (s[i] == '"') {
                in_string = false;
            }
            out.appendByte(s[i])?;
            i += 1;
            continue;
        }

        if (s[i] == '"') {
            in_string = true;
            out.appendByte('"')?;
            i += 1;
            continue;
        }

        if (s[i] == '/' && i + 1 < len && s[i + 1] == '/') {
            out.appendSlice(s[i..])?;
            break;
        }

        if (s[i] == '\'') {
            // Escaped char literal like '\n', '\'', '\\', '\x1b', '\u{1234}'
            if (i + 1 < len && s[i + 1] == '\\') {
                if (close_pos := std.mem.indexOfScalarPos(u8, s, i + 2, '\'')) {
                    if (close_pos - (i + 2) <= 10) {
                        out.appendSlice(s[i .. close_pos + 1])?;
                        i = close_pos + 1;
                        continue;
                    }
                }
            }
            // Single ASCII char literal `'x'`
            if (i + 2 < len && s[i + 2] == '\'') {
                out.appendSlice(s[i .. i + 3])?;
                i += 3;
                continue;
            }

            // Lifetime `'a`, `'static`, `'_` or loop label `'label:`
            let j = i + 1;
            while (j < len && isIdentByte(s[j])) : (j += 1) {}
            if (j > i + 1) {
                let k = j;
                while (k < len && s[k] == ' ') : (k += 1) {}
                if (k < len && (s[k] == ',' || s[k] == '+' || s[k] == ':')) {
                    if (s[k] == ':' && k + 1 < len && s[k + 1] == ':') {
                        i = j;
                    } else {
                        k += 1;
                        while (k < len && s[k] == ' ') : (k += 1) {}
                        i = k;
                    }
                } else {
                    const trimmed_end = trimEndChar(out.asSlice(), ' ');
                    if (trimmed_end.len > 0 && trimmed_end[trimmed_end.len - 1] == '+') {
                        out.truncate(trimmed_end.len - 1);
                    }
                    i = j;
                }
                continue;
            }
        }

        out.appendByte(s[i])?;
        i += 1;
    }

    let c1 = replaceAllStr(alloc, out.asSlice(), "<, ", "<")?;
    let c2 = replaceAllStr(alloc, c1.asSlice(), "<,", "<")?;
    let c3 = replaceAllStr(alloc, c2.asSlice(), ", >", ">")?;
    let c4 = replaceAllStr(alloc, c3.asSlice(), ",>", ">")?;
    let c5 = replaceAllStr(alloc, c4.asSlice(), "<>", "")?;
    let cur = replaceAllStr(alloc, c5.asSlice(), "< >", "")?;
    while (std.mem.indexOf(u8, cur.asSlice(), "  ") != null) {
        let next = replaceAllStr(alloc, cur.asSlice(), "  ", " ")?;
        cur.clear();
        cur.appendSlice(next.asSlice())?;
    }
    return cur;
}

/// Count net delimiter deltas on a code line, ignoring strings and `//` comments.
pub fn scanDelimiters(line: []const u8): DelimCounts {
    let i: usize = 0;
    let in_str = false;
    let res = DelimCounts{};

    while (i < line.len) {
        const b = line[i];
        if (in_str) {
            if (b == '\\' && i + 1 < line.len) {
                i += 2;
                continue;
            }
            if (b == '"') {
                in_str = false;
            }
            i += 1;
            continue;
        }
        if (b == '/' && i + 1 < line.len && line[i + 1] == '/') {
            break;
        }
        if (b == '"') {
            in_str = true;
            i += 1;
            continue;
        }
        if (b == '\'') {
            if (i + 2 < line.len && line[i + 2] == '\'') {
                i += 3;
                continue;
            }
            if (i + 3 < line.len && line[i + 1] == '\\' && line[i + 3] == '\'') {
                i += 4;
                continue;
            }
        }
        if (b == '{') { res.braces += 1; res.saw_delim = true; }
        else if (b == '}') { res.braces -= 1; res.saw_delim = true; }
        else if (b == '(') { res.parens += 1; res.saw_delim = true; }
        else if (b == ')') { res.parens -= 1; res.saw_delim = true; }
        else if (b == '[') { res.brackets += 1; res.saw_delim = true; }
        else if (b == ']') { res.brackets -= 1; res.saw_delim = true; }
        i += 1;
    }
    return res;
}

/// Strip inline `// ...` comment from a line (outside strings).
pub fn stripInlineComment(line: []const u8): []const u8 {
    let i: usize = 0;
    let in_str = false;
    while (i < line.len) {
        if (in_str) {
            if (line[i] == '\\' && i + 1 < line.len) {
                i += 2;
                continue;
            }
            if (line[i] == '"') {
                in_str = false;
            }
            i += 1;
            continue;
        }
        if (line[i] == '"') {
            in_str = true;
            i += 1;
            continue;
        }
        if (line[i] == '/' && i + 1 < line.len && line[i + 1] == '/') {
            return trimEnd(line[0..i]);
        }
        i += 1;
    }
    return trimEnd(line);
}

/// Split string by top-level commas (respecting `<...>`, `(...)`, `[...]`, `{...}`).
pub fn splitTopLevelCommas(alloc: std.mem.Allocator, s: []const u8): RaiiColError!StrList {
    let parts = StrList.init(alloc);
    let cur = OwnedBytes.init(alloc);
    let depth_angle: i32 = 0;
    let depth_paren: i32 = 0;
    let depth_brack: i32 = 0;
    let depth_brace: i32 = 0;
    let in_str = false;
    let prev_bs = false;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (in_str) {
            cur.appendByte(ch)?;
            if (prev_bs) {
                prev_bs = false;
            } else if (ch == '\\') {
                prev_bs = true;
            } else if (ch == '"') {
                in_str = false;
            }
            continue;
        }
        if (ch == '"') {
            in_str = true;
            cur.appendByte(ch)?;
        } else if (ch == ',' && depth_angle == 0 && depth_paren == 0 && depth_brack == 0 && depth_brace == 0) {
            parts.push(trimBoth(cur.asSlice()))?;
            cur.clear();
        } else {
            if (ch == '<') depth_angle += 1;
            else if (ch == '>' && depth_angle > 0) depth_angle -= 1;
            else if (ch == '(') depth_paren += 1;
            else if (ch == ')' && depth_paren > 0) depth_paren -= 1;
            else if (ch == '[') depth_brack += 1;
            else if (ch == ']' && depth_brack > 0) depth_brack -= 1;
            else if (ch == '{') depth_brace += 1;
            else if (ch == '}' && depth_brace > 0) depth_brace -= 1;
            cur.appendByte(ch)?;
        }
    }
    const rem = trimBoth(cur.asSlice());
    if (rem.len > 0) {
        parts.push(rem)?;
    }
    return parts;
}

/// Find the matching closing delimiter for `open` starting at `start_idx`.
pub fn findMatchingDelim(s: []const u8, start_idx: usize, open: u8, close: u8): usize? {
    let depth: i32 = 0;
    let in_str = false;
    let prev_bs = false;
    let i = start_idx;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (in_str) {
            if (prev_bs) {
                prev_bs = false;
            } else if (ch == '\\') {
                prev_bs = true;
            } else if (ch == '"') {
                in_str = false;
            }
            continue;
        }
        if (ch == '"') {
            in_str = true;
            continue;
        }
        if (ch == open) {
            depth += 1;
        } else if (ch == close) {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

pub fn findTopLevelColon(s: []const u8): usize? {
    let depth_paren: i32 = 0;
    let depth_brack: i32 = 0;
    let depth_brace: i32 = 0;
    let depth_angle: i32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == '(') depth_paren += 1;
        else if (b == ')' && depth_paren > 0) depth_paren -= 1;
        else if (b == '[') depth_brack += 1;
        else if (b == ']' && depth_brack > 0) depth_brack -= 1;
        else if (b == '{') depth_brace += 1;
        else if (b == '}' && depth_brace > 0) depth_brace -= 1;
        else if (b == '<') depth_angle += 1;
        else if (b == '>' && depth_angle > 0) depth_angle -= 1;
        else if (b == ':' && depth_paren == 0 && depth_brack == 0 && depth_brace == 0 && depth_angle == 0) {
            if (i + 1 < s.len && s[i + 1] == ':') {
                i += 2;
                continue;
            }
            return i;
        }
        i += 1;
    }
    return null;
}

/// Clean Rust generic parameter list `<'a, T: Send + Sync = (), const N: usize>` -> `<T, N>`.
pub fn cleanGenericParams(alloc: std.mem.Allocator, raw_generics: []const u8): RaiiColError!OwnedBytes {
    const stripped = stripRustLifetimes(alloc, raw_generics)?;
    let inner = trimBoth(stripped.asSlice());
    if (inner.len >= 2 && inner[0] == '<' && inner[inner.len - 1] == '>') {
        inner = inner[1 .. inner.len - 1];
    }
    const parts = splitTopLevelCommas(alloc, inner)?;
    let params = StrList.init(alloc);
    let idx: usize = 0;
    while (idx < parts.count()) : (idx += 1) {
        let p = trimBoth(parts.get(idx));
        if (p.len == 0 || p[0] == '\'') continue;
        p = trimBoth(trimStartStr(p, "const "));
        let name_end: usize = 0;
        while (name_end < p.len && p[name_end] != ':' && p[name_end] != '=' && !isAsciiWs(p[name_end])) : (name_end += 1) {}
        const name = trimBoth(p[0..name_end]);
        if (name.len > 0 && isAllIdentChars(name)) {
            params.push(name)?;
        }
    }
    let out = OwnedBytes.init(alloc);
    if (!params.isEmpty()) {
        const joined = params.join(alloc, ", ")?;
        out.appendByte('<')?;
        out.appendSlice(joined.asSlice())?;
        out.appendByte('>')?;
    }
    return out;
}

/// Strip inline `#[...]` attributes inside parameter lists or field lists.
pub fn stripInlineAttrs(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '#' && i + 1 < s.len && s[i + 1] == '[') {
            if (end := findMatchingDelim(s, i + 1, '[', ']')) {
                i = end + 1;
                continue;
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Convert Rust module path `foo::bar::Baz` into a valid CP type path (`Baz` or `foo.Bar`).
pub fn sanitizeTypePath(alloc: std.mem.Allocator, raw: []const u8): RaiiColError!OwnedBytes {
    let s = trimBoth(raw);
    while (std.mem.startsWith(u8, s, "::")) {
        s = s[2..];
    }
    if (s.len == 0) {
        return OwnedBytes.fromSlice(alloc, "anyopaque");
    }
    let segs = StrList.init(alloc);
    let pos: usize = 0;
    while (pos <= s.len) {
        const next_opt = std.mem.indexOfPos(u8, s, pos, "::");
        const end = next_opt ?? s.len;
        const seg = trimBoth(s[pos..end]);
        if (seg.len > 0 && !std.mem.eql(u8, seg, "crate") && !std.mem.eql(u8, seg, "super") && !std.mem.eql(u8, seg, "self")) {
            segs.push(seg)?;
        }
        if (next_opt == null) break;
        pos = end + 2;
    }
    if (segs.isEmpty()) {
        return OwnedBytes.fromSlice(alloc, "anyopaque");
    }
    let all_plain = true;
    let i: usize = 0;
    while (i < segs.count()) : (i += 1) {
        if (!isAllIdentChars(segs.get(i))) {
            all_plain = false;
            break;
        }
    }
    if (!all_plain) {
        return sanitizeCpIdent(alloc, segs.get(segs.count() - 1));
    }
    if (segs.count() > 1) {
        let has_kw = false;
        let k: usize = 0;
        while (k + 1 < segs.count()) : (k += 1) {
            const san = sanitizeCpIdent(alloc, segs.get(k))?;
            if (!std.mem.eql(u8, san.asSlice(), segs.get(k))) {
                has_kw = true;
                break;
            }
        }
        if (has_kw) {
            return OwnedBytes.fromSlice(alloc, segs.get(segs.count() - 1));
        }
    }
    return segs.join(alloc, ".");
}

fn rsplitLastDoubleColon(s: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOf(u8, s, "::")) {
        return trimBoth(s[idx + 2 ..]);
    }
    return trimBoth(s);
}

/// Strip outer Rust type wrappers / bounds and map to valid CP type syntax.
pub fn mapRustType(alloc: std.mem.Allocator, raw: []const u8): RaiiColError!OwnedBytes {
    const stripped_lt = stripRustLifetimes(alloc, raw)?;
    let t = trimBoth(stripped_lt.asSlice());
    while (t.len > 0 && (t[t.len - 1] == ',' || t[t.len - 1] == ';')) {
        t = trimEnd(t[0 .. t.len - 1]);
    }

    // Strip Rust `for<...>` HRTB prefix
    if (std.mem.startsWith(u8, t, "for<")) {
        const rest = t[3..];
        if (end := findMatchingDelim(rest, 0, '<', '>')) {
            t = trimBoth(rest[end + 1 ..]);
        } else if (gt := std.mem.indexOfScalar(u8, rest, '>')) {
            t = trimBoth(rest[gt + 1 ..]);
        }
    }

    // `impl ...`
    if (std.mem.startsWith(u8, t, "impl ")) {
        const rest = trimStart(t[5..]);
        const primary = trimBoth(rest[0 .. (std.mem.indexOfScalar(u8, rest, '+') ?? rest.len)]);
        const mapped = mapRustType(alloc, primary)?;
        if (mapped.isEmpty() || std.mem.eql(u8, mapped.asSlice(), "void")) {
            return OwnedBytes.fromSlice(alloc, "*anyopaque");
        }
        return mapped;
    }

    // `dyn ...`
    if (std.mem.startsWith(u8, t, "dyn ")) {
        const rest = trimStart(t[4..]);
        const primary = trimBoth(rest[0 .. (std.mem.indexOfScalar(u8, rest, '+') ?? rest.len)]);
        let b_end: usize = 0;
        while (b_end < primary.len && primary[b_end] != '<' && primary[b_end] != '(' && !isAsciiWs(primary[b_end])) : (b_end += 1) {}
        const base = rsplitLastDoubleColon(primary[0..b_end]);
        let out = OwnedBytes.init(alloc);
        out.appendByte('*')?;
        out.appendSlice(if (base.len > 0) base else "anyopaque")?;
        return out;
    }

    if (t.len == 0 || std.mem.eql(u8, t, "()") || std.mem.eql(u8, t, "!")) {
        return OwnedBytes.fromSlice(alloc, "void");
    }
    if (std.mem.eql(u8, t, "&str")
        || std.mem.eql(u8, t, "& str")
        || std.mem.eql(u8, t, "String")
        || std.mem.eql(u8, t, "Cow<str>")
        || std.mem.eql(u8, t, "Box<str>")
        || std.mem.eql(u8, t, "str"))
    {
        return OwnedBytes.fromSlice(alloc, "string");
    }
    if (std.mem.eql(u8, t, "Self")) {
        return OwnedBytes.fromSlice(alloc, "Self");
    }

    if (std.mem.startsWith(u8, t, "&mut ") || std.mem.startsWith(u8, t, "& mut ")) {
        const inner = if (std.mem.startsWith(u8, t, "&mut ")) t[5..] else t[6..];
        const mapped = mapRustType(alloc, inner)?;
        if (std.mem.eql(u8, mapped.asSlice(), "void")) {
            return OwnedBytes.fromSlice(alloc, "*anyopaque");
        }
        let out = OwnedBytes.init(alloc);
        out.appendByte('*')?;
        out.appendSlice(mapped.asSlice())?;
        return out;
    }

    if (t[0] == '&') {
        const inner = trimBoth(t[1..]);
        if (std.mem.eql(u8, inner, "str")) {
            return OwnedBytes.fromSlice(alloc, "string");
        }
        if (inner.len >= 2 && inner[0] == '[' && inner[inner.len - 1] == ']') {
            const elem = mapRustType(alloc, inner[1 .. inner.len - 1])?;
            let out = OwnedBytes.init(alloc);
            out.appendSlice("[]")?;
            out.appendSlice(elem.asSlice())?;
            return out;
        }
        const mapped = mapRustType(alloc, inner)?;
        if (std.mem.eql(u8, mapped.asSlice(), "void")) {
            return OwnedBytes.fromSlice(alloc, "*const anyopaque");
        }
        let out = OwnedBytes.init(alloc);
        out.appendSlice("*const ")?;
        out.appendSlice(mapped.asSlice())?;
        return out;
    }

    if (std.mem.startsWith(u8, t, "*const ")) {
        const mapped = mapRustType(alloc, t[7..])?;
        let out = OwnedBytes.init(alloc);
        out.appendSlice("*const ")?;
        out.appendSlice(mapped.asSlice())?;
        return out;
    }
    if (std.mem.startsWith(u8, t, "*mut ")) {
        const mapped = mapRustType(alloc, t[5..])?;
        let out = OwnedBytes.init(alloc);
        out.appendByte('*')?;
        out.appendSlice(mapped.asSlice())?;
        return out;
    }

    // Tuple type `(A, B)` -> `[A, B]`
    if (t.len >= 2 && t[0] == '(' && t[t.len - 1] == ')') {
        if (close := findMatchingDelim(t, 0, '(', ')')) {
            if (close == t.len - 1) {
                const inner = trimBoth(t[1 .. t.len - 1]);
                if (inner.len == 0) {
                    return OwnedBytes.fromSlice(alloc, "void");
                }
                const parts = splitTopLevelCommas(alloc, inner)?;
                let elems = StrList.init(alloc);
                let idx: usize = 0;
                while (idx < parts.count()) : (idx += 1) {
                    const em = mapRustType(alloc, parts.get(idx))?;
                    if (!em.isEmpty()) elems.push(em.asSlice())?;
                }
                if (elems.count() == 1) {
                    return OwnedBytes.fromSlice(alloc, elems.get(0));
                }
                const joined = elems.join(alloc, ", ")?;
                let out = OwnedBytes.init(alloc);
                out.appendByte('[')?;
                out.appendSlice(joined.asSlice())?;
                out.appendByte(']')?;
                return out;
            }
        }
    }

    // Slice / array type `[T]` or `[T; N]`
    if (t.len >= 2 && t[0] == '[' && t[t.len - 1] == ']') {
        const inner = trimBoth(t[1 .. t.len - 1]);
        if (semi := std.mem.lastIndexOfScalar(u8, inner, ';')) {
            const elem = mapRustType(alloc, inner[0..semi])?;
            const count_str = trimBoth(inner[semi + 1 ..]);
            let out = OwnedBytes.init(alloc);
            out.appendByte('[')?;
            out.appendSlice(count_str)?;
            out.appendByte(']')?;
            out.appendSlice(elem.asSlice())?;
            return out;
        }
        const elem = mapRustType(alloc, inner)?;
        let out = OwnedBytes.init(alloc);
        out.appendSlice("[]")?;
        out.appendSlice(elem.asSlice())?;
        return out;
    }

    // Associated type projection `<T as Trait>::Item` -> `Item`
    if (t[0] == '<') {
        const last_seg = rsplitLastDoubleColon(t);
        if (last_seg.len > 0 && last_seg.len < t.len) {
            return mapRustType(alloc, last_seg);
        }
        return OwnedBytes.fromSlice(alloc, "*anyopaque");
    }

    // Function pointer `fn(A, B) -> C`
    if (std.mem.startsWith(u8, t, "fn(") || std.mem.startsWith(u8, t, "unsafe fn(")) {
        return OwnedBytes.fromSlice(alloc, "*anyopaque");
    }

    // Generic containers: Option<T>, Result<T, E>, Vec<T>, Box<T>, Arc<T>, Rc<T>, Pin<T>
    if (lt := std.mem.indexOfScalar(u8, t, '<')) {
        if (t[t.len - 1] == '>') {
            if (close := findMatchingDelim(t, lt, '<', '>')) {
                if (close == t.len - 1) {
                    const base_raw = trimBoth(t[0..lt]);
                    const base_last = rsplitLastDoubleColon(base_raw);
                    const inner = t[lt + 1 .. t.len - 1];
                    const args = splitTopLevelCommas(alloc, inner)?;
                    if (std.mem.eql(u8, base_last, "Option") && !args.isEmpty()) {
                        const ok = mapRustType(alloc, args.get(0))?;
                        if (std.mem.eql(u8, ok.asSlice(), "void")) {
                            return OwnedBytes.fromSlice(alloc, "bool");
                        }
                        let out = OwnedBytes.init(alloc);
                        out.appendSlice(ok.asSlice())?;
                        out.appendByte('?')?;
                        return out;
                    }
                    if (std.mem.eql(u8, base_last, "Result") && !args.isEmpty()) {
                        const ok = mapRustType(alloc, args.get(0))?;
                        if (std.mem.eql(u8, ok.asSlice(), "void")) {
                            return OwnedBytes.fromSlice(alloc, "!");
                        }
                        let out = OwnedBytes.init(alloc);
                        out.appendSlice(ok.asSlice())?;
                        out.appendByte('!')?;
                        return out;
                    }
                    if (std.mem.eql(u8, base_last, "Vec") && !args.isEmpty()) {
                        const elem = mapRustType(alloc, args.get(0))?;
                        let out = OwnedBytes.init(alloc);
                        out.appendSlice("[]")?;
                        out.appendSlice(elem.asSlice())?;
                        return out;
                    }
                    if ((std.mem.eql(u8, base_last, "Box")
                        || std.mem.eql(u8, base_last, "Arc")
                        || std.mem.eql(u8, base_last, "Rc")
                        || std.mem.eql(u8, base_last, "Pin"))
                        && !args.isEmpty())
                    {
                        const inner_ty = mapRustType(alloc, args.get(0))?;
                        const isl = inner_ty.asSlice();
                        if ((isl.len > 0 && isl[0] == '*') || std.mem.eql(u8, isl, "string")) {
                            return inner_ty;
                        }
                        let out = OwnedBytes.init(alloc);
                        out.appendByte('*')?;
                        out.appendSlice(isl)?;
                        return out;
                    }

                    let mapped_args = StrList.init(alloc);
                    let ai: usize = 0;
                    while (ai < args.count()) : (ai += 1) {
                        const a = trimBoth(args.get(ai));
                        if (a.len == 0) continue;
                        if (eq := std.mem.indexOfScalar(u8, a, '=')) {
                            const rhs = mapRustType(alloc, a[eq + 1 ..])?;
                            if (!rhs.isEmpty()) mapped_args.push(rhs.asSlice())?;
                        } else {
                            const m = mapRustType(alloc, a)?;
                            if (!m.isEmpty()) mapped_args.push(m.asSlice())?;
                        }
                    }
                    const clean_base = sanitizeTypePath(alloc, base_raw)?;
                    if (mapped_args.isEmpty()) {
                        return clean_base;
                    }
                    const joined = mapped_args.join(alloc, ", ")?;
                    let out = OwnedBytes.init(alloc);
                    out.appendSlice(clean_base.asSlice())?;
                    out.appendByte('<')?;
                    out.appendSlice(joined.asSlice())?;
                    out.appendByte('>')?;
                    return out;
                }
            }
        }
    }

    // Drop trailing `+ Send + Sync` bounds
    if (plus := std.mem.indexOfScalar(u8, t, '+')) {
        t = trimBoth(t[0..plus]);
    }
    if (std.mem.indexOfScalar(u8, t, '(') != null) {
        return OwnedBytes.fromSlice(alloc, "*anyopaque");
    }

    return sanitizeTypePath(alloc, t);
}

pub fn defaultValueForCpType(ty: []const u8): []const u8 {
    const t = trimBoth(ty);
    if (t.len > 0 && t[t.len - 1] == '?') return "null";
    if (std.mem.eql(u8, t, "bool")) return "false";
    if (std.mem.eql(u8, t, "string")) return "\"\"";
    if (std.mem.eql(u8, t, "f32") || std.mem.eql(u8, t, "f64")) return "0.0";
    const ints: [10][]const u8 = .{ "i8", "i16", "i32", "i64", "isize", "u8", "u16", "u32", "u64", "usize" };
    let idx: usize = 0;
    while (idx < ints.len) : (idx += 1) {
        if (std.mem.eql(u8, t, ints[idx])) return "0";
    }
    return "";
}

pub fn ptyOrFallback(alloc: std.mem.Allocator, ty: []const u8): RaiiColError!OwnedBytes {
    const t = trimBoth(ty);
    if (t.len == 0 || std.mem.eql(u8, t, "void")) {
        return OwnedBytes.fromSlice(alloc, "*anyopaque");
    }
    return OwnedBytes.fromSlice(alloc, t);
}

/// Normalize `pub(crate)`, `pub(super)`, `pub(in ...)` to `pub`.
pub fn normalizeRustVis(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    const trimmed = trimBoth(s);
    if (std.mem.startsWith(u8, trimmed, "pub(")) {
        if (close := findMatchingDelim(trimmed, 3, '(', ')')) {
            const after = trimStart(trimmed[close + 1 ..]);
            let out = OwnedBytes.init(alloc);
            out.appendSlice("pub ")?;
            out.appendSlice(after)?;
            return out;
        }
    }
    return OwnedBytes.fromSlice(alloc, trimmed);
}

/// Standalone Rust crate -> CP module specifier mapping.
pub fn rewriteRustImportSource(alloc: std.mem.Allocator, pkg_root: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.eql(u8, pkg_root, "serde") || std.mem.eql(u8, pkg_root, "serde_json")) return OwnedBytes.fromSlice(alloc, "cap:json");
    if (std.mem.eql(u8, pkg_root, "tokio") || std.mem.eql(u8, pkg_root, "async_std")) return OwnedBytes.fromSlice(alloc, "cap:actor");
    if (std.mem.eql(u8, pkg_root, "reqwest") || std.mem.eql(u8, pkg_root, "hyper") || std.mem.eql(u8, pkg_root, "http")) return OwnedBytes.fromSlice(alloc, "cap:http");
    if (std.mem.eql(u8, pkg_root, "regex")) return OwnedBytes.fromSlice(alloc, "cap:regex");
    if (std.mem.eql(u8, pkg_root, "sha2") || std.mem.eql(u8, pkg_root, "ring") || std.mem.eql(u8, pkg_root, "rand")) return OwnedBytes.fromSlice(alloc, "cap:crypto");
    if (std.mem.eql(u8, pkg_root, "bytes")) return OwnedBytes.fromSlice(alloc, "cap:col");
    if (std.mem.eql(u8, pkg_root, "log") || std.mem.eql(u8, pkg_root, "tracing")) return OwnedBytes.fromSlice(alloc, "cap:log");
    if (std.mem.eql(u8, pkg_root, "chrono") || std.mem.eql(u8, pkg_root, "time")) return OwnedBytes.fromSlice(alloc, "cap:time");
    return OwnedBytes.fromSlice(alloc, pkg_root);
}

/// Recursively extract imported leaf identifiers from a Rust `use` tree.
pub fn extractUseSymbols(alloc: std.mem.Allocator, tree: []const u8, out: *StrList): RaiiColError!void {
    const t = trimBoth(tree);
    if (t.len == 0 || std.mem.eql(u8, t, "*") || std.mem.eql(u8, t, "self")) return;
    if (brace_start := std.mem.indexOfScalar(u8, t, '{')) {
        if (brace_end := findMatchingDelim(t, brace_start, '{', '}')) {
            const inner = t[brace_start + 1 .. brace_end];
            const items = splitTopLevelCommas(alloc, inner)?;
            let idx: usize = 0;
            while (idx < items.count()) : (idx += 1) {
                extractUseSymbols(alloc, items.get(idx), out)?;
            }
            return;
        }
    }
    let leaf: []const u8 = "";
    if (as_idx := std.mem.indexOf(u8, t, " as ")) {
        leaf = trimBoth(t[as_idx + 4 ..]);
    } else {
        leaf = rsplitLastDoubleColon(t);
    }
    if (leaf.len > 0
        && !std.mem.eql(u8, leaf, "self")
        && !std.mem.eql(u8, leaf, "*")
        && !std.mem.eql(u8, leaf, "_")
        && isAllIdentChars(leaf))
    {
        if (!out.contains(leaf)) {
            out.push(leaf)?;
        }
    }
}

pub fn convertRustUse(alloc: std.mem.Allocator, stmt: []const u8): RaiiColError!(OwnedBytes?) {
    const trimmed = trimBoth(stmt);
    const is_pub = std.mem.startsWith(u8, trimmed, "pub");
    let after_vis = trimmed;
    if (std.mem.startsWith(u8, trimmed, "pub")) {
        const r = trimStart(trimmed[3..]);
        if (r.len > 0 && r[0] == '(') {
            if (end := findMatchingDelim(r, 0, '(', ')')) {
                after_vis = trimStart(r[end + 1 ..]);
            } else {
                after_vis = r;
            }
        } else {
            after_vis = r;
        }
    }
    if (!std.mem.startsWith(u8, after_vis, "use ")) return null;
    let path = trimBoth(trimEndChar(after_vis[4..], ';'));
    while (std.mem.startsWith(u8, path, "::")) {
        path = path[2..];
    }
    if (path.len == 0) return null;

    let pkg_root = path;
    let remainder: []const u8 = "";
    if (idx := std.mem.indexOf(u8, path, "::")) {
        pkg_root = path[0..idx];
        remainder = path[idx + 2 ..];
    }

    if (std.mem.eql(u8, pkg_root, "std") || std.mem.eql(u8, pkg_root, "core") || std.mem.eql(u8, pkg_root, "alloc")) {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("// [cap-migrate] Rust `")?;
        let i: usize = 0;
        let prev_ws = false;
        while (i < path.len) : (i += 1) {
            if (isAsciiWs(path[i])) {
                if (!prev_ws) {
                    out.appendByte(' ')?;
                    prev_ws = true;
                }
            } else {
                out.appendByte(path[i])?;
                prev_ws = false;
            }
        }
        out.appendSlice("` -> CP built-in primitives / stdlib")?;
        return out;
    }

    // Extract first module segment from remainder
    let fm_start: usize = 0;
    while (fm_start < remainder.len && (remainder[fm_start] == ':' || remainder[fm_start] == '{' || isAsciiWs(remainder[fm_start]))) : (fm_start += 1) {}
    let fm_end = fm_start;
    while (fm_end < remainder.len && remainder[fm_end] != ':' && remainder[fm_end] != '{' && !isAsciiWs(remainder[fm_end])) : (fm_end += 1) {}
    const first_mod = if (fm_end > fm_start) remainder[fm_start..fm_end] else "index";

    let import_src = OwnedBytes.init(alloc);
    if (std.mem.eql(u8, pkg_root, "crate") || std.mem.eql(u8, pkg_root, "self")) {
        if (isAllIdentChars(first_mod)) {
            import_src.appendFmt("./{s}.cp", .{first_mod})?;
        } else {
            import_src.appendSlice("./index.cp")?;
        }
    } else if (std.mem.eql(u8, pkg_root, "super")) {
        if (isAllIdentChars(first_mod)) {
            import_src.appendFmt("../{s}.cp", .{first_mod})?;
        } else {
            import_src.appendSlice("../index.cp")?;
        }
    } else {
        const rw = rewriteRustImportSource(alloc, pkg_root)?;
        import_src.appendSlice(rw.asSlice())?;
    }

    let symbols = StrList.init(alloc);
    if (remainder.len > 0) {
        extractUseSymbols(alloc, remainder, &symbols)?;
    }

    let out = OwnedBytes.init(alloc);
    if (symbols.isEmpty()) {
        const kw = if (is_pub) "export" else "import";
        out.appendFmt("// [cap-migrate] {s} * from \"{s}\";", .{ kw, import_src.asSlice() })?;
    } else {
        const joined = symbols.join(alloc, ", ")?;
        if (is_pub) {
            out.appendFmt("import {{ {s} }} from \"{s}\"; // pub re-export", .{ joined.asSlice(), import_src.asSlice() })?;
        } else {
            out.appendFmt("import {{ {s} }} from \"{s}\";", .{ joined.asSlice(), import_src.asSlice() })?;
        }
    }
    return out;
}

pub fn convertRustParams(
    alloc: std.mem.Allocator,
    params_raw: []const u8,
    in_impl_or_trait: bool,
    allow_receiver_shorthand: bool,
): RaiiColError!ParamsResult {
    const cleaned = stripInlineAttrs(alloc, params_raw)?;
    const parts = splitTopLevelCommas(alloc, cleaned.asSlice())?;
    let out_params = StrList.init(alloc);
    let is_static_method = in_impl_or_trait;
    let anon_idx: usize = 0;

    let idx: usize = 0;
    while (idx < parts.count()) : (idx += 1) {
        const stripped = stripRustLifetimes(alloc, parts.get(idx))?;
        const p = trimBoth(stripped.asSlice());
        if (p.len == 0) continue;

        const is_self_receiver = std.mem.eql(u8, p, "&self")
            || std.mem.eql(u8, p, "& self")
            || std.mem.eql(u8, p, "&mut self")
            || std.mem.eql(u8, p, "& mut self")
            || std.mem.eql(u8, p, "self")
            || std.mem.eql(u8, p, "mut self")
            || std.mem.startsWith(u8, p, "self:")
            || std.mem.startsWith(u8, p, "self :")
            || std.mem.startsWith(u8, p, "mut self:");
        if (is_self_receiver) {
            is_static_method = false;
            if (allow_receiver_shorthand) {
                if (std.mem.eql(u8, p, "&self") || std.mem.eql(u8, p, "& self")) {
                    continue;
                }
                if (std.mem.eql(u8, p, "&mut self")
                    || std.mem.eql(u8, p, "& mut self")
                    || std.mem.indexOf(u8, p, "&mut") != null
                    || std.mem.indexOf(u8, p, "& mut") != null)
                {
                    out_params.push("*_")?;
                    continue;
                }
                out_params.push("move _")?;
                continue;
            } else {
                if (std.mem.eql(u8, p, "&self") || std.mem.eql(u8, p, "& self")) {
                    out_params.push("self_: *const Self")?;
                } else if (std.mem.eql(u8, p, "&mut self") || std.mem.eql(u8, p, "& mut self")) {
                    out_params.push("self_: *Self")?;
                } else {
                    out_params.push("self_: Self")?;
                }
                continue;
            }
        }

        if (colon := findTopLevelColon(p)) {
            const lhs = trimBoth(p[0..colon]);
            const rhs = trimBoth(p[colon + 1 ..]);
            const raw_name = trimBoth(trimStartStr(trimStartStr(lhs, "mut "), "ref "));
            let pname = OwnedBytes.init(alloc);
            if (std.mem.indexOfScalar(u8, raw_name, '(') != null
                || std.mem.indexOfScalar(u8, raw_name, '{') != null
                || std.mem.indexOfScalar(u8, raw_name, '[') != null
                || std.mem.indexOfScalar(u8, raw_name, ' ') != null
                || std.mem.eql(u8, raw_name, "_"))
            {
                anon_idx += 1;
                pname.appendFmt("_arg{d}", .{anon_idx})?;
            } else {
                const san = sanitizeCpIdent(alloc, raw_name)?;
                pname.appendSlice(san.asSlice())?;
            }
            const pty_raw = mapRustType(alloc, rhs)?;
            const pty = ptyOrFallback(alloc, pty_raw.asSlice())?;
            let pair = OwnedBytes.init(alloc);
            pair.appendFmt("{s}: {s}", .{ pname.asSlice(), pty.asSlice() })?;
            out_params.push(pair.asSlice())?;
        } else {
            anon_idx += 1;
            let pair = OwnedBytes.init(alloc);
            pair.appendFmt("_arg{d}: *anyopaque", .{anon_idx})?;
            out_params.push(pair.asSlice())?;
        }
    }

    const joined = out_params.join(alloc, ", ")?;
    return ParamsResult{
        params: joined,
        is_static: is_static_method,
    };
}

/// Self-hosted parser probe: verify a standalone CP snippet parses cleanly with `cpc_cp`'s Parser.
pub fn rsSnippetParsesOk(alloc: std.mem.Allocator, cp_snippet: []const u8): RaiiColError!bool {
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
