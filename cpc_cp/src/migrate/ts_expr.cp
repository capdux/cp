// cpc_cp/src/migrate/ts_expr.cp
// TypeScript -> CP expression & operator lowering:
// `as`/`satisfies`/non-null `!` stripping, `typeof -> @typeName`, ternary `cond ? a : b -> if/else`,
// arrow functions, inline function exprs, template `${...}` recursion, `new Foo -> Foo.init`,
// `Promise.all/race -> joinAll/race`, `.catch(...) -> catch`, regex sanitization, `#priv`, `Symbol(...)`.
// 100% Safe CP (Strict-RAII, zero `var`, zero `zig{}`, zero manual allocators).

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import {
    TsStrList,
    QuoteState,
    isAlpha,
    isDigit,
    isIdentByte,
    isPlainIdentByte,
    isAsciiWs,
    trimStart,
    trimEnd,
    trimBoth,
    trimStartStr,
    trimEndChar,
    isAllPlainIdent,
    replaceAllStr,
    convertSingleQuotedStrings,
    splitInlineComment,
    replaceIdentWord,
    replaceOutsideStrings,
    splitTopLevel,
    findMatchingDelim,
    isComplexTsType,
    mapTsType,
    cleanMappedType,
} from "./ts_util.cp";

struct TernarySplit {
    pub prefix: []const u8,
    pub cond: []const u8,
}

/// Strip TS ` as <Type>` and ` satisfies <Type>` assertions outside strings and comments.
pub fn stripTsAsAndSatisfies(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, s, " as ") == null && std.mem.indexOf(u8, s, " satisfies ") == null) {
        return OwnedBytes.fromSlice(alloc, s);
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        let klen: usize = 0;
        if (std.mem.startsWith(u8, s[i..], " as ")) klen = 4;
        else if (std.mem.startsWith(u8, s[i..], " satisfies ")) klen = 11;

        if (klen > 0) {
            let j = i + klen;
            while (j < s.len && s[j] == ' ') : (j += 1) {}
            let d_a: i32 = 0;
            let d_b: i32 = 0;
            let d_c: i32 = 0;
            let d_p: i32 = 0;
            const start_j = j;
            while (j < s.len) {
                const c = s[j];
                if (d_a == 0 && d_b == 0 && d_c == 0 && d_p == 0) {
                    if (c == ';' || c == ',' || c == ')' || c == ']' || c == '}' || c == '?' || c == ':' || c == '='
                        || c == '+' || c == '-' || c == '*' || c == '%' || c == '!' || c == '>')
                    {
                        break;
                    }
                    if (c == '/' && j + 1 < s.len && s[j + 1] == '/') break;
                    if (c == ' ') {
                        const rest_t = trimStart(s[j..]);
                        const ws_skip = s[j..].len - rest_t.len;
                        if (rest_t.len > 0 && (rest_t[0] == '|' || rest_t[0] == '&')) {
                            j += ws_skip + 1;
                            while (j < s.len && s[j] == ' ') : (j += 1) {}
                            continue;
                        }
                        if (std.mem.startsWith(u8, rest_t, "as ")) {
                            j += ws_skip + 3;
                            while (j < s.len && s[j] == ' ') : (j += 1) {}
                            continue;
                        }
                        if (std.mem.startsWith(u8, rest_t, "satisfies ")) {
                            j += ws_skip + 10;
                            while (j < s.len && s[j] == ' ') : (j += 1) {}
                            continue;
                        }
                        break;
                    }
                }
                if (c == '<') d_a += 1;
                else if (c == '>') { if (d_a > 0) d_a -= 1; else break; }
                else if (c == '[') d_b += 1;
                else if (c == ']') { if (d_b > 0) d_b -= 1; else break; }
                else if (c == '{') d_c += 1;
                else if (c == '}') { if (d_c > 0) d_c -= 1; else break; }
                else if (c == '(') d_p += 1;
                else if (c == ')') { if (d_p > 0) d_p -= 1; else break; }
                j += 1;
            }
            if (j > start_j) { i = j; continue; }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Strip TS `as <Type>`, `satisfies <Type>`, and non-null assertions `ident!`.
pub fn stripTsExprNoise(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    const step1 = stripTsAsAndSatisfies(alloc, s)?;
    const src = step1.asSlice();
    let res = OwnedBytes.init(alloc);
    res.reserve(src.len)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < src.len) {
        if (next_i := qs.stepCopy(src, i, &res)?) { i = next_i; continue; }
        if (src[i] == '!') {
            const next_is_eq = i + 1 < src.len && src[i + 1] == '=';
            const prev_is_postfix = i > 0 && (isIdentByte(src[i - 1]) || src[i - 1] == ')' || src[i - 1] == ']');
            if (prev_is_postfix && !next_is_eq) { i += 1; continue; }
        }
        res.appendByte(src[i])?;
        i += 1;
    }
    return res;
}

/// Convert `typeof expr` -> `@typeName(expr)` outside strings and comments.
pub fn convertTypeofExprs(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, s, "typeof") == null) return OwnedBytes.fromSlice(alloc, s);
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 16)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (i + 6 < s.len
            && std.mem.eql(u8, s[i .. i + 6], "typeof")
            && (i == 0 || !isIdentByte(s[i - 1]))
            && (s[i + 6] == ' ' || s[i + 6] == '('))
        {
            let j = i + 6;
            while (j < s.len && s[j] == ' ') : (j += 1) {}
            if (j < s.len && s[j] == '(') {
                if (rp := findMatchingDelim(s, j, '(', ')')) {
                    out.appendSlice("@typeName")?;
                    out.appendSlice(s[j .. rp + 1])?;
                    i = rp + 1;
                    continue;
                }
            } else {
                const expr_start = j;
                while (j < s.len) {
                    const c = s[j];
                    if (isIdentByte(c) || c == '.') {
                        j += 1;
                    } else if (c == '[') {
                        if (rb := findMatchingDelim(s, j, '[', ']')) j = rb + 1;
                        else break;
                    } else if (c == '?' && j + 1 < s.len && s[j + 1] == '.') {
                        j += 2;
                    } else {
                        break;
                    }
                }
                if (j > expr_start) {
                    out.appendSlice("@typeName(")?;
                    out.appendSlice(s[expr_start..j])?;
                    out.appendByte(')')?;
                    i = j;
                    continue;
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Rename standalone `match` identifier (not after `.`) to `match_val`.
pub fn renameCpKeywordIdents(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, s, "match") == null) return OwnedBytes.fromSlice(alloc, s);
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 8)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (i + 5 <= s.len && std.mem.eql(u8, s[i .. i + 5], "match")) {
            const prev_ok = i == 0 || (!isIdentByte(s[i - 1]) && s[i - 1] != '.');
            const next_ok = i + 5 == s.len || !isIdentByte(s[i + 5]);
            if (prev_ok && next_ok) {
                out.appendSlice("match_val")?;
                i += 5;
                continue;
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Strip TS type annotations & default values inside inline arrow functions:
/// `(a: T, b?: U = 0): Ret =>` -> `(a, b) =>`
pub fn convertInlineArrows(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, s, "=>") == null) return OwnedBytes.fromSlice(alloc, s);
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (s[i] == '(') {
            if (rp := findMatchingDelim(s, i, '(', ')')) {
                const after_raw = s[rp + 1 ..];
                const after = trimStart(after_raw);
                const ws_len = after_raw.len - after.len;
                let has_arrow = false;
                let arr_idx: usize = 0;
                if (std.mem.startsWith(u8, after, "=>")) {
                    has_arrow = true;
                    arr_idx = rp + 1 + ws_len;
                } else if (after.len > 0 && after[0] == ':') {
                    if (pos := std.mem.indexOf(u8, after, "=>")) {
                        has_arrow = true;
                        arr_idx = rp + 1 + ws_len + pos;
                    }
                }
                if (has_arrow) {
                    const parts = splitTopLevel(alloc, s[i + 1 .. rp], ',')?;
                    let clean_params = TsStrList.init(alloc);
                    let destr_obj = TsStrList.init(alloc);
                    let destr_arr_names = TsStrList.init(alloc);
                    let destr_arr_exprs = TsStrList.init(alloc);
                    let p_idx: usize = 0;
                    let pi: usize = 0;
                    while (pi < parts.count()) : (pi += 1) {
                        let pt = trimBoth(parts.get(pi));
                        if (pt.len == 0) continue;
                        pt = trimBoth(trimStartStr(pt, "..."));
                        if (pt.len > 0 && pt[0] == '{') {
                            if (cb_end := findMatchingDelim(pt, 0, '{', '}')) {
                                const obj_parts = splitTopLevel(alloc, pt[1..cb_end], ',')?;
                                let oi: usize = 0;
                                while (oi < obj_parts.count()) : (oi += 1) {
                                    const item = trimBoth(obj_parts.get(oi));
                                    if (item.len == 0 || std.mem.startsWith(u8, item, "...")) continue;
                                    const no_def = trimBoth(item[0 .. (std.mem.indexOfScalar(u8, item, '=') ?? item.len)]);
                                    let bname = no_def;
                                    if (col := std.mem.indexOfScalar(u8, no_def, ':')) bname = trimBoth(no_def[col + 1 ..]);
                                    if (bname.len > 0 && !std.mem.eql(u8, bname, "_") && isAllPlainIdent(bname)) {
                                        destr_obj.push(bname)?;
                                    }
                                }
                            }
                            let pname = OwnedBytes.init(alloc);
                            if (p_idx == 0) pname.appendSlice("_p")?;
                            else pname.appendFmt("_p{d}", .{p_idx})?;
                            p_idx += 1;
                            clean_params.push(pname.asSlice())?;
                            continue;
                        }
                        if (pt.len > 0 && pt[0] == '[') {
                            let pname = OwnedBytes.init(alloc);
                            if (p_idx == 0) pname.appendSlice("_p")?;
                            else pname.appendFmt("_p{d}", .{p_idx})?;
                            p_idx += 1;
                            if (bb_end := findMatchingDelim(pt, 0, '[', ']')) {
                                const arr_parts = splitTopLevel(alloc, pt[1..bb_end], ',')?;
                                let ei: usize = 0;
                                while (ei < arr_parts.count()) : (ei += 1) {
                                    const item = trimBoth(arr_parts.get(ei));
                                    if (item.len == 0 || std.mem.startsWith(u8, item, "...")) continue;
                                    const bname = trimBoth(item[0 .. (std.mem.indexOfScalar(u8, item, '=') ?? item.len)]);
                                    if (bname.len > 0 && !std.mem.eql(u8, bname, "_") && isAllPlainIdent(bname)) {
                                        let ex = OwnedBytes.init(alloc);
                                        ex.appendFmt("{s}[{d}]", .{ pname.asSlice(), ei })?;
                                        destr_arr_names.push(bname)?;
                                        destr_arr_exprs.push(ex.asSlice())?;
                                    }
                                }
                            }
                            clean_params.push(pname.asSlice())?;
                            continue;
                        }
                        const eq_parts = splitTopLevel(alloc, pt, '=')?;
                        const head = if (eq_parts.count() > 0) eq_parts.get(0) else "";
                        const col_pos = std.mem.indexOfScalar(u8, head, ':') ?? head.len;
                        const name = trimBoth(trimEndChar(trimBoth(head[0..col_pos]), '?'));
                        if (name.len > 0) {
                            if (std.mem.eql(u8, name, "_")) clean_params.push("_unused")?;
                            else clean_params.push(name)?;
                        }
                    }
                    const joined = clean_params.join(alloc, ", ")?;
                    out.appendFmt("({s}) =>", .{joined.asSlice()})?;

                    const after_arr = s[arr_idx + 2 ..];
                    const after_trim = trimStart(after_arr);
                    const after_ws = after_arr.len - after_trim.len;
                    if ((!destr_obj.isEmpty() || !destr_arr_names.isEmpty()) && after_trim.len > 0 && after_trim[0] == '{') {
                        out.appendSlice(after_arr[0 .. after_ws + 1])?;
                        let oi: usize = 0;
                        while (oi < destr_obj.count()) : (oi += 1) {
                            out.appendFmt(" let {s} = {{}};", .{destr_obj.get(oi)})?;
                        }
                        let ai: usize = 0;
                        while (ai < destr_arr_names.count()) : (ai += 1) {
                            out.appendFmt(" const {s} = {s};", .{ destr_arr_names.get(ai), destr_arr_exprs.get(ai) })?;
                        }
                        i = arr_idx + 2 + after_ws + 1;
                    } else {
                        i = arr_idx + 2;
                    }
                    continue;
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Strip TS generic type arguments on call expressions: `foo<Bar, Baz>(x)` -> `foo(x)`.
pub fn stripCallTypeArgs(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOfScalar(u8, s, '<') == null || std.mem.indexOf(u8, s, ">(") == null) {
        return OwnedBytes.fromSlice(alloc, s);
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (s[i] == '<' && i > 0 && isIdentByte(s[i - 1])) {
            if (gt := findMatchingDelim(s, i, '<', '>')) {
                if (gt + 1 < s.len && s[gt + 1] == '(') {
                    const inner = s[i + 1 .. gt];
                    if (std.mem.indexOfScalar(u8, inner, ';') == null
                        && std.mem.indexOf(u8, inner, "==") == null
                        && std.mem.indexOf(u8, inner, "!=") == null
                        && std.mem.indexOf(u8, inner, "&&") == null
                        && std.mem.indexOf(u8, inner, "||") == null)
                    {
                        i = gt + 1;
                        continue;
                    }
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

fn splitTernaryPrefix(before_q: []const u8): TernarySplit {
    const trimmed = trimStart(before_q);
    const lead = before_q.len - trimmed.len;
    if (std.mem.startsWith(u8, trimmed, "return ")) {
        return TernarySplit{ prefix: before_q[0 .. lead + 7], cond: trimmed[7..] };
    }
    let depth: i32 = 0;
    let in_str = false;
    let has_assign = false;
    let last_assign: usize = 0;
    let idx: usize = 0;
    while (idx < before_q.len) {
        const b = before_q[idx];
        if (in_str) {
            if (b == '\\') { idx += 2; continue; }
            if (b == '"') in_str = false;
            idx += 1;
            continue;
        }
        if (b == '"') in_str = true;
        else if (b == '(' || b == '[' || b == '{') depth += 1;
        else if (b == ')' || b == ']' || b == '}') depth -= 1;
        else if (b == '=' && depth == 0) {
            const prev: u8 = if (idx > 0) before_q[idx - 1] else 0;
            const next: u8 = if (idx + 1 < before_q.len) before_q[idx + 1] else 0;
            if (prev != '=' && prev != '!' && prev != '<' && prev != '>' && next != '=' && next != '>') {
                has_assign = true;
                last_assign = idx;
            }
        }
        idx += 1;
    }
    if (has_assign) {
        const split_at = last_assign + 1;
        const after = trimStart(before_q[split_at..]);
        const ws = before_q[split_at..].len - after.len;
        return TernarySplit{ prefix: before_q[0 .. split_at + ws], cond: after };
    }
    if (colon := std.mem.indexOfScalar(u8, before_q, ':')) {
        const lhs = trimBoth(before_q[0..colon]);
        if (isAllPlainIdent(lhs)) {
            const split_at = colon + 1;
            const after = trimStart(before_q[split_at..]);
            const ws = before_q[split_at..].len - after.len;
            return TernarySplit{ prefix: before_q[0 .. split_at + ws], cond: after };
        }
    }
    return TernarySplit{ prefix: before_q[0..lead], cond: trimmed };
}

fn convertTernaryInner(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    let qs = QuoteState{};
    let dp: i32 = 0;
    let db: i32 = 0;
    let dc: i32 = 0;
    let q_pos: usize? = null;
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepSkip(s, i)) { i = next_i; continue; }
        const b = s[i];
        if (b == '(') dp += 1;
        else if (b == ')') dp -= 1;
        else if (b == '[') db += 1;
        else if (b == ']') db -= 1;
        else if (b == '{') dc += 1;
        else if (b == '}') dc -= 1;
        else if (b == '?' && dp == 0 && db == 0 && dc == 0) {
            const has_next = i + 1 < s.len;
            const next: u8 = if (has_next) s[i + 1] else 0;
            const prev: u8 = if (i > 0) s[i - 1] else 0;
            if (has_next && next != '.' && next != '?' && next != ':' && next != ','
                && next != ')' && next != ';' && next != '}' && prev != '?')
            {
                q_pos = i;
                break;
            }
        }
        i += 1;
    }

    if (q_pos == null) return OwnedBytes.fromSlice(alloc, s);
    const q = q_pos.?;

    let c_pos: usize? = null;
    let nested_q: i32 = 0;
    let qs2 = QuoteState{};
    dp = 0;
    db = 0;
    dc = 0;
    i = q + 1;
    while (i < s.len) {
        if (next_i := qs2.stepSkip(s, i)) { i = next_i; continue; }
        const b = s[i];
        if (b == '(') dp += 1;
        else if (b == ')') dp -= 1;
        else if (b == '[') db += 1;
        else if (b == ']') db -= 1;
        else if (b == '{') dc += 1;
        else if (b == '}') dc -= 1;
        else if (b == '?' && dp == 0 && db == 0 && dc == 0) {
            const next: u8 = if (i + 1 < s.len) s[i + 1] else 0;
            if (next != '.' && next != '?' && next != ':') nested_q += 1;
        } else if (b == ':' && dp == 0 && db == 0 && dc == 0) {
            if (nested_q == 0) { c_pos = i; break; }
            nested_q -= 1;
        }
        i += 1;
    }

    if (c_pos == null) return OwnedBytes.fromSlice(alloc, s);
    const c = c_pos.?;
    const then_part = trimBoth(s[q + 1 .. c]);
    const raw_else = trimBoth(s[c + 1 ..]);
    let else_part = raw_else;
    let trail: []const u8 = "";
    if (std.mem.endsWith(u8, raw_else, ";")) {
        else_part = trimBoth(raw_else[0 .. raw_else.len - 1]);
        trail = ";";
    } else if (std.mem.endsWith(u8, raw_else, ",")) {
        else_part = trimBoth(raw_else[0 .. raw_else.len - 1]);
        trail = ",";
    }

    const sp = splitTernaryPrefix(s[0..q]);
    const conv_then = convertTernaryInner(alloc, then_part)?;
    const conv_else = convertTernaryInner(alloc, else_part)?;
    let out = OwnedBytes.init(alloc);
    out.appendFmt("{s}if ({s}) {s} else {s}{s}", .{ sp.prefix, trimBoth(sp.cond), conv_then.asSlice(), conv_else.asSlice(), trail })?;
    return out;
}

fn convertParenTernaries(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOfScalar(u8, s, '(') == null || std.mem.indexOfScalar(u8, s, '?') == null) {
        return OwnedBytes.fromSlice(alloc, s);
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 16)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (s[i] == '(') {
            if (rp := findMatchingDelim(s, i, '(', ')')) {
                const inner = s[i + 1 .. rp];
                if (std.mem.indexOfScalar(u8, inner, '?') != null && std.mem.indexOfScalar(u8, inner, ':') != null) {
                    const p_inner = convertParenTernaries(alloc, inner)?;
                    const conv_inner = convertTernaryInner(alloc, p_inner.asSlice())?;
                    out.appendFmt("({s})", .{conv_inner.asSlice()})?;
                    i = rp + 1;
                    continue;
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Convert single-line TS ternary `cond ? a : b` into CP `if (cond) a else b`.
pub fn convertTernaryExpr(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    const sp = splitInlineComment(s);
    if (std.mem.indexOfScalar(u8, sp.code, '?') == null || std.mem.indexOfScalar(u8, sp.code, ':') == null) {
        return OwnedBytes.fromSlice(alloc, s);
    }
    const step1 = convertParenTernaries(alloc, trimEnd(sp.code))?;
    const converted = convertTernaryInner(alloc, step1.asSlice())?;
    if (sp.comment.len == 0) return converted;
    let out = OwnedBytes.init(alloc);
    out.appendFmt("{s} {s}", .{ converted.asSlice(), sp.comment })?;
    return out;
}

/// Rewrite TS expressions inside `${...}` interpolations of backtick template strings.
pub fn convertTemplateInterpolations(
    alloc: std.mem.Allocator,
    s: []const u8,
    todo_count: *usize,
): RaiiColError!OwnedBytes {
    if (std.mem.indexOfScalar(u8, s, '`') == null || std.mem.indexOf(u8, s, "${") == null) {
        return OwnedBytes.fromSlice(alloc, s);
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 16)?;
    let i: usize = 0;
    let in_double = false;
    let in_backtick = false;

    while (i < s.len) {
        const b = s[i];
        if (!in_double && !in_backtick && b == '/' && i + 1 < s.len && s[i + 1] == '/') {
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
        if (in_backtick) {
            if (b == '\\' && i + 1 < s.len) {
                out.appendByte(b)?;
                out.appendByte(s[i + 1])?;
                i += 2;
                continue;
            }
            if (b == '$' && i + 1 < s.len && s[i + 1] == '{') {
                if (rb := findMatchingDelim(s, i + 1, '{', '}')) {
                    const conv = convertTsExpr(alloc, s[i + 2 .. rb], todo_count)?;
                    out.appendFmt("${{{s}}}", .{conv.asSlice()})?;
                    i = rb + 1;
                    continue;
                }
            }
            if (b == '`') in_backtick = false;
            out.appendByte(b)?;
            i += 1;
            continue;
        }
        if (b == '"') { in_double = true; out.appendByte('"')?; i += 1; continue; }
        if (b == '`') { in_backtick = true; out.appendByte('`')?; i += 1; continue; }
        out.appendByte(b)?;
        i += 1;
    }
    return out;
}

/// Convert `new Foo(...)` -> `Foo.init(...)`.
pub fn convertNewExpressions(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, s, "new ") == null) return OwnedBytes.fromSlice(alloc, s);
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 8)?;
    let qs = QuoteState{ track_single: false };
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (i + 4 <= s.len && std.mem.eql(u8, s[i .. i + 4], "new ") && (i == 0 || !isIdentByte(s[i - 1]))) {
            let j = i + 4;
            while (j < s.len && s[j] == ' ') : (j += 1) {}
            const name_start = j;
            while (j < s.len && (isIdentByte(s[j]) || s[j] == '.')) : (j += 1) {}
            const type_name = s[name_start..j];
            if (type_name.len > 0 && !std.mem.eql(u8, type_name, "Function")) {
                let k = j;
                if (k < s.len && s[k] == '<') {
                    if (gt := findMatchingDelim(s, k, '<', '>')) k = gt + 1;
                }
                if (k < s.len && s[k] == '(') {
                    out.appendFmt("{s}.init(", .{type_name})?;
                    i = k + 1;
                    continue;
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Replace JS regex literals like `/\+/g` with a string placeholder.
pub fn sanitizeRegexLiterals(alloc: std.mem.Allocator, s: []const u8, todo_count: *usize): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let qs = QuoteState{ track_single: false };
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (s[i] == '/' && i + 1 < s.len && s[i + 1] != '/' && s[i + 1] != '*') {
            const prev_slice = trimEnd(s[0..i]);
            let looks_like = prev_slice.len == 0;
            if (!looks_like) {
                const p = prev_slice[prev_slice.len - 1];
                looks_like = p == '(' || p == ',' || p == '=' || p == ':' || p == '?'
                    || p == '!' || p == '&' || p == '|' || p == '[' || p == '{' || p == ';';
            }
            if (looks_like) {
                let j = i + 1;
                let in_class = false;
                let found_end: usize? = null;
                while (j < s.len) {
                    const c = s[j];
                    if (c == '\\') { j += 2; continue; }
                    if (c == '[') in_class = true;
                    else if (c == ']') in_class = false;
                    else if (c == '/' && !in_class) { found_end = j; break; }
                    j += 1;
                }
                if (end_slash := found_end) {
                    let k = end_slash + 1;
                    while (k < s.len && isAlpha(s[k])) : (k += 1) {}
                    const e1 = replaceAllStr(alloc, s[i + 1 .. end_slash], "\\", "\\\\")?;
                    const e2 = replaceAllStr(alloc, e1.asSlice(), "\"", "\\\"")?;
                    todo_count.* += 1;
                    out.appendFmt("\"{s}\"", .{e2.asSlice()})?;
                    i = k;
                    continue;
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Convert TS local variable type annotation `const x: string[] = ...` -> `const x: []string = ...`.
pub fn convertLocalVarTypeAnnotation(
    alloc: std.mem.Allocator,
    s: []const u8,
    todo_count: *usize,
): RaiiColError!OwnedBytes {
    const trimmed = trimStart(s);
    const lead = s[0 .. s.len - trimmed.len];
    let kw: []const u8 = "";
    let rest: []const u8 = "";
    if (std.mem.startsWith(u8, trimmed, "const ")) { kw = "const "; rest = trimmed[6..]; }
    else if (std.mem.startsWith(u8, trimmed, "let ")) { kw = "let "; rest = trimmed[4..]; }
    else if (std.mem.startsWith(u8, trimmed, "pub const ")) { kw = "pub const "; rest = trimmed[10..]; }
    else if (std.mem.startsWith(u8, trimmed, "pub let ")) { kw = "pub let "; rest = trimmed[8..]; }
    else return OwnedBytes.fromSlice(alloc, s);

    const rest_t = trimStart(rest);
    if (rest_t.len == 0 || rest_t[0] == '{' || rest_t[0] == '[') return OwnedBytes.fromSlice(alloc, s);

    let name_end: usize = 0;
    while (name_end < rest_t.len && isPlainIdentByte(rest_t[name_end])) : (name_end += 1) {}
    if (name_end == 0) return OwnedBytes.fromSlice(alloc, s);

    const after_name = trimStart(rest_t[name_end..]);
    if (after_name.len == 0 || after_name[0] != ':') return OwnedBytes.fromSlice(alloc, s);
    const after_colon = trimStart(after_name[1..]);

    let depth: i32 = 0;
    let eq_idx: usize? = null;
    let idx: usize = 0;
    while (idx < after_colon.len) : (idx += 1) {
        const c = after_colon[idx];
        if (c == '<' || c == '(' || c == '[' || c == '{') depth += 1;
        else if (c == '>' && idx > 0 && after_colon[idx - 1] == '=') {}
        else if (c == '>' || c == ')' || c == ']' || c == '}') { if (depth > 0) depth -= 1; }
        else if (c == '=' && depth == 0) {
            const nxt: u8 = if (idx + 1 < after_colon.len) after_colon[idx + 1] else 0;
            if (nxt != '>' && nxt != '=') { eq_idx = idx; break; }
        }
    }
    const vname = rest_t[0..name_end];
    if (eq := eq_idx) {
        const raw_ty = trimBoth(after_colon[0..eq]);
        const rhs = trimBoth(after_colon[eq + 1 ..]);
        if (isComplexTsType(raw_ty)
            || std.mem.indexOfScalar(u8, raw_ty, '|') != null
            || std.mem.eql(u8, raw_ty, "any")
            || std.mem.eql(u8, raw_ty, "unknown")
            || std.mem.eql(u8, raw_ty, "object")
            || std.mem.eql(u8, raw_ty, "Object")
            || std.mem.eql(u8, raw_ty, "Function"))
        {
            let out = OwnedBytes.init(alloc);
            out.appendFmt("{s}{s}{s} = {s}", .{ lead, kw, vname, rhs })?;
            return out;
        }
        const mapped = mapTsType(alloc, raw_ty, todo_count)?;
        const clean = cleanMappedType(mapped.asSlice());
        let out = OwnedBytes.init(alloc);
        if (clean.len == 0 || std.mem.eql(u8, clean, "void")) {
            out.appendFmt("{s}{s}{s} = {s}", .{ lead, kw, vname, rhs })?;
        } else {
            out.appendFmt("{s}{s}{s}: {s} = {s}", .{ lead, kw, vname, clean, rhs })?;
        }
        return out;
    }
    return OwnedBytes.fromSlice(alloc, s);
}

/// Strip TS prefix angle-bracket casts like `<Function[]>[]`.
pub fn stripPrefixAngleCasts(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOfScalar(u8, s, '<') == null) return OwnedBytes.fromSlice(alloc, s);
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (s[i] == '<') {
            const prev_t = trimEnd(s[0..i]);
            if (prev_t.len > 0) {
                const p = prev_t[prev_t.len - 1];
                if (p == '=' || p == '(' || p == ',' || p == ':') {
                    if (gt := findMatchingDelim(s, i, '<', '>')) {
                        const after = trimStart(s[gt + 1 ..]);
                        if (after.len > 0 && (after[0] == '{' || after[0] == '[' || after[0] == '(' || after[0] == '"')) {
                            i = gt + 1;
                            continue;
                        }
                    }
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Strip JS unary `+expr` numeric coercion.
pub fn stripUnaryPlus(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOfScalar(u8, s, '+') == null) return OwnedBytes.fromSlice(alloc, s);
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (s[i] == '+'
            && !(i + 1 < s.len && (s[i + 1] == '+' || s[i + 1] == '='))
            && (i == 0 || s[i - 1] != '+'))
        {
            const prev_t = trimEnd(s[0..i]);
            let is_unary = prev_t.len == 0;
            if (!is_unary) {
                const p = prev_t[prev_t.len - 1];
                is_unary = p == '=' || p == '(' || p == ',' || p == ':' || p == '[' || p == '?';
            }
            if (is_unary) { i += 1; continue; }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Quote bare numeric object literal keys (`101: null,` -> `"101": null,`).
pub fn quoteNumericObjectKey(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    const trimmed = trimStart(s);
    const lead = s[0 .. s.len - trimmed.len];
    if (colon := std.mem.indexOfScalar(u8, trimmed, ':')) {
        const key = trimBoth(trimmed[0..colon]);
        if (key.len > 0) {
            let all_digits = true;
            let k: usize = 0;
            while (k < key.len) : (k += 1) {
                if (!isDigit(key[k])) { all_digits = false; break; }
            }
            if (all_digits) {
                let out = OwnedBytes.init(alloc);
                out.appendFmt("{s}\"{s}\"{s}", .{ lead, key, trimmed[colon..] })?;
                return out;
            }
        }
    }
    return OwnedBytes.fromSlice(alloc, s);
}

/// Convert inline JS/TS function expressions `function [name](a: T): R {` -> `(a) => {`.
pub fn convertInlineFunctionExprs(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, s, "function ") == null && std.mem.indexOf(u8, s, "function(") == null) {
        return OwnedBytes.fromSlice(alloc, s);
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let qs = QuoteState{ track_single: false };
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (i + 8 < s.len
            && std.mem.eql(u8, s[i .. i + 8], "function")
            && (i == 0 || !isIdentByte(s[i - 1]))
            && (s[i + 8] == ' ' || s[i + 8] == '(' || s[i + 8] == '*'))
        {
            let j = i + 8;
            while (j < s.len && (s[j] == ' ' || s[j] == '*')) : (j += 1) {}
            while (j < s.len && isIdentByte(s[j])) : (j += 1) {}
            while (j < s.len && s[j] == ' ') : (j += 1) {}
            if (j < s.len && s[j] == '<') {
                if (gt := findMatchingDelim(s, j, '<', '>')) j = gt + 1;
            }
            while (j < s.len && s[j] == ' ') : (j += 1) {}
            if (j < s.len && s[j] == '(') {
                if (rp := findMatchingDelim(s, j, '(', ')')) {
                    const after = s[rp + 1 ..];
                    if (lb_rel := std.mem.indexOfScalar(u8, after, '{')) {
                        const parts = splitTopLevel(alloc, s[j + 1 .. rp], ',')?;
                        let clean_params = TsStrList.init(alloc);
                        let p_idx: usize = 0;
                        let pi: usize = 0;
                        while (pi < parts.count()) : (pi += 1) {
                            let pt = trimBoth(parts.get(pi));
                            if (pt.len == 0) continue;
                            pt = trimBoth(trimStartStr(pt, "..."));
                            if (pt.len > 0 && (pt[0] == '{' || pt[0] == '[')) {
                                let pname = OwnedBytes.init(alloc);
                                if (p_idx == 0) pname.appendSlice("_p")?;
                                else pname.appendFmt("_p{d}", .{p_idx})?;
                                p_idx += 1;
                                clean_params.push(pname.asSlice())?;
                                continue;
                            }
                            const eq_parts = splitTopLevel(alloc, pt, '=')?;
                            const head = if (eq_parts.count() > 0) eq_parts.get(0) else "";
                            const col_pos = std.mem.indexOfScalar(u8, head, ':') ?? head.len;
                            const name = trimBoth(trimEndChar(trimBoth(head[0..col_pos]), '?'));
                            if (name.len > 0) clean_params.push(name)?;
                        }
                        const joined = clean_params.join(alloc, ", ")?;
                        out.appendFmt("({s}) => ", .{joined.asSlice()})?;
                        i = rp + 1 + lb_rel;
                        continue;
                    }
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Map `Promise.all`/`Promise.race`/`Promise.resolve`/`.catch(...)`/`Number(...)`.
pub fn convertPromiseCombinators(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, s, "Promise.") == null
        && std.mem.indexOf(u8, s, ".catch(") == null
        && std.mem.indexOf(u8, s, "Number(") == null)
    {
        return OwnedBytes.fromSlice(alloc, s);
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (std.mem.startsWith(u8, s[i..], ".catch(")) {
            const open_pos = i + 6;
            if (close_pos := findMatchingDelim(s, open_pos, '(', ')')) {
                const inner = trimBoth(s[open_pos + 1 .. close_pos]);
                let matched = false;
                let has_param = false;
                let raw_param: []const u8 = "";
                let body: []const u8 = "";
                if (std.mem.startsWith(u8, inner, "() =>")) {
                    matched = true;
                    body = trimBoth(inner[5..]);
                } else if (std.mem.startsWith(u8, inner, "()=>")) {
                    matched = true;
                    body = trimBoth(inner[4..]);
                } else if (inner.len > 0 && inner[0] == '(') {
                    if (cp := findMatchingDelim(inner, 0, '(', ')')) {
                        const rest = trimStart(inner[cp + 1 ..]);
                        if (std.mem.startsWith(u8, rest, "=>")) {
                            matched = true;
                            has_param = true;
                            raw_param = trimBoth(inner[1..cp]);
                            body = trimBoth(rest[2..]);
                        }
                    }
                } else if (arr := std.mem.indexOf(u8, inner, "=>")) {
                    matched = true;
                    has_param = true;
                    raw_param = trimBoth(inner[0..arr]);
                    body = trimBoth(inner[arr + 2 ..]);
                }
                if (matched) {
                    let clean_p: []const u8 = "";
                    if (has_param) {
                        const p0 = trimBoth(raw_param[0 .. (std.mem.indexOfScalar(u8, raw_param, ':') ?? raw_param.len)]);
                        if (p0.len > 0 && !std.mem.eql(u8, p0, "_") && isAllPlainIdent(p0)) clean_p = p0;
                    }
                    if (std.mem.eql(u8, body, "{}") || std.mem.startsWith(u8, body, "void ") || std.mem.eql(u8, body, "undefined")) {
                        out.appendSlice(" catch {}")?;
                    } else if (clean_p.len > 0) {
                        if (std.mem.eql(u8, clean_p, "err") || std.mem.eql(u8, clean_p, "error")) {
                            const safe_p: []const u8 = if (std.mem.eql(u8, clean_p, "err")) "_err" else "_error";
                            const ren = replaceIdentWord(alloc, body, clean_p, safe_p)?;
                            out.appendFmt(" catch |{s}| {s}", .{ safe_p, ren.asSlice() })?;
                        } else {
                            out.appendFmt(" catch |{s}| {s}", .{ clean_p, body })?;
                        }
                    } else {
                        out.appendFmt(" catch {s}", .{body})?;
                    }
                    i = close_pos + 1;
                    continue;
                }
            }
        }

        const prev_is_ident = i > 0 && isIdentByte(s[i - 1]);
        if (!prev_is_ident) {
            if (std.mem.startsWith(u8, s[i..], "Promise.all(")) { out.appendSlice("joinAll(")?; i += 12; continue; }
            if (std.mem.startsWith(u8, s[i..], "Promise.race(")) { out.appendSlice("race(")?; i += 13; continue; }
            if (std.mem.startsWith(u8, s[i..], "Number(")) {
                if (close_pos := findMatchingDelim(s, i + 6, '(', ')')) {
                    const inner = trimBoth(s[i + 7 .. close_pos]);
                    out.appendFmt("(std.fmt.parseFloat(f64, {s}) catch 0.0)", .{inner})?;
                    i = close_pos + 1;
                    continue;
                }
            }
            if (std.mem.startsWith(u8, s[i..], "Promise.resolve(")) {
                if (close_pos := findMatchingDelim(s, i + 15, '(', ')')) {
                    const inner = trimBoth(s[i + 16 .. close_pos]);
                    if (inner.len == 0) {
                        out.appendSlice("null")?;
                    } else {
                        const sub = convertPromiseCombinators(alloc, inner)?;
                        out.appendSlice(sub.asSlice())?;
                    }
                    i = close_pos + 1;
                    continue;
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Rewrite Playwright `$`-prefixed member methods (`page.$eval`, `page.$$eval`, `page.$`, `page.$$`).
pub fn rewritePlaywrightDollarMethods(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, s, ".$") == null) return OwnedBytes.fromSlice(alloc, s);
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 32)?;
    let qs = QuoteState{};
    let in_block_c = false;
    let i: usize = 0;

    while (i < s.len) {
        const b = s[i];
        if (in_block_c) {
            if (b == '*' && i + 1 < s.len && s[i + 1] == '/') {
                out.appendSlice("*/")?;
                in_block_c = false;
                i += 2;
            } else {
                out.appendByte(b)?;
                i += 1;
            }
            continue;
        }
        if (!qs.inString() && b == '/' && i + 1 < s.len && s[i + 1] == '*') {
            out.appendSlice("/*")?;
            in_block_c = true;
            i += 2;
            continue;
        }
        if (!qs.inString() && b == '/' && i + 1 < s.len && s[i + 1] == '/') {
            const start = i;
            while (i < s.len && s[i] != '\n') : (i += 1) {}
            out.appendSlice(s[start..i])?;
            continue;
        }
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }

        if (b == '.' && i + 1 < s.len && s[i + 1] == '$') {
            const rest = s[i..];
            if (std.mem.startsWith(u8, rest, ".$$eval(")) { out.appendSlice(".evalOnSelectorAll(")?; i += 8; continue; }
            if (std.mem.startsWith(u8, rest, ".$eval(")) { out.appendSlice(".evalOnSelector(")?; i += 7; continue; }
            if (std.mem.startsWith(u8, rest, ".$$(")) { out.appendSlice(".querySelectorAll(")?; i += 4; continue; }
            if (std.mem.startsWith(u8, rest, ".$(")) { out.appendSlice(".querySelector(")?; i += 3; continue; }
        }
        out.appendByte(b)?;
        i += 1;
    }
    return out;
}

/// Convert browser-evaluated JS callbacks inside `.evaluate(...)`, `.$eval(...)`, etc. into JS strings.
pub fn stringifyBrowserEvalCallbacks(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    const methods: [6][]const u8 = .{ ".evaluate(", ".evaluateHandle(", ".waitForFunction(", ".addInitScript(", ".$eval(", ".$$eval(" };
    let has_any = false;
    let mi: usize = 0;
    while (mi < methods.len) : (mi += 1) {
        if (std.mem.indexOf(u8, s, methods[mi]) != null) { has_any = true; break; }
    }
    if (!has_any) return OwnedBytes.fromSlice(alloc, s);

    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 16)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        const b = s[i];
        if (!qs.inString() && b == '/' && i + 1 < s.len && s[i + 1] == '/') {
            const start = i;
            while (i < s.len && s[i] != '\n') : (i += 1) {}
            out.appendSlice(s[start..i])?;
            continue;
        }
        if (!qs.inString() && b == '/' && i + 1 < s.len && s[i + 1] == '*') {
            const start = i;
            i += 2;
            while (i + 1 < s.len && !(s[i] == '*' && s[i + 1] == '/')) : (i += 1) {}
            if (i + 1 < s.len) i += 2;
            out.appendSlice(s[start..i])?;
            continue;
        }
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }

        let matched_idx: usize? = null;
        let k: usize = 0;
        while (k < methods.len) : (k += 1) {
            if (std.mem.startsWith(u8, s[i..], methods[k])) { matched_idx = k; break; }
        }
        if (mk := matched_idx) {
            const m = methods[mk];
            const target_arg_idx: usize = if (mk >= 4) 1 else 0;
            const open_paren = i + m.len - 1;
            if (close_paren := findMatchingDelim(s, open_paren, '(', ')')) {
                const args = splitTopLevel(alloc, s[open_paren + 1 .. close_paren], ',')?;
                if (target_arg_idx < args.count()) {
                    const target = trimBoth(args.get(target_arg_idx));
                    const is_js_fn = std.mem.indexOf(u8, target, "=>") != null
                        || std.mem.startsWith(u8, target, "function(")
                        || std.mem.startsWith(u8, target, "function ")
                        || std.mem.startsWith(u8, target, "async function");
                    if (is_js_fn && target.len > 0 && target[0] != '"' && target[0] != '\'' && target[0] != '`') {
                        const e1 = replaceAllStr(alloc, target, "\\", "\\\\")?;
                        const e2 = replaceAllStr(alloc, e1.asSlice(), "\"", "\\\"")?;
                        const e3 = replaceAllStr(alloc, e2.asSlice(), "\n", "\\n")?;
                        const e4 = replaceAllStr(alloc, e3.asSlice(), "\r", "")?;
                        out.appendSlice(s[i .. open_paren + 1])?;
                        let ai: usize = 0;
                        while (ai < args.count()) : (ai += 1) {
                            if (ai > 0) out.appendSlice(", ")?;
                            if (ai == target_arg_idx) out.appendFmt("\"{s}\"", .{e4.asSlice()})?;
                            else out.appendSlice(trimBoth(args.get(ai)))?;
                        }
                        out.appendByte(')')?;
                        i = close_paren + 1;
                        continue;
                    }
                }
            }
        }
        out.appendByte(b)?;
        i += 1;
    }
    return out;
}

/// Normalize TS `#privateField` / `#privateMethod` references to `_priv_<name>`.
pub fn normalizeTsPrivateFields(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOfScalar(u8, s, '#') == null) return OwnedBytes.fromSlice(alloc, s);
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 16)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (s[i] == '#') {
            const prev_ok = i == 0 || !isIdentByte(s[i - 1]);
            const next_ok = i + 1 < s.len && (isAlpha(s[i + 1]) || s[i + 1] == '_');
            if (prev_ok && next_ok) {
                out.appendSlice("_priv_")?;
                i += 1;
                continue;
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

/// Convert JS/TS `Symbol(...)` and `Symbol.<prop>` expressions to unique string constants.
pub fn convertSymbolExprs(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, s, "Symbol") == null) return OwnedBytes.fromSlice(alloc, s);
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 16)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < s.len) {
        if (next_i := qs.stepCopy(s, i, &out)?) { i = next_i; continue; }
        if (i + 6 <= s.len && std.mem.eql(u8, s[i .. i + 6], "Symbol")) {
            const prev_ok = i == 0 || (!isIdentByte(s[i - 1]) && s[i - 1] != '.');
            const after_pos = i + 6;
            const next_ok = after_pos == s.len || !isIdentByte(s[after_pos]);
            if (prev_ok && next_ok) {
                let k = after_pos;
                while (k < s.len && isAsciiWs(s[k])) : (k += 1) {}
                if (k < s.len && s[k] == '(') {
                    if (rparen := findMatchingDelim(s, k, '(', ')')) {
                        const inner = trimBoth(s[k + 1 .. rparen]);
                        if (inner.len >= 2 && ((inner[0] == '"' && inner[inner.len - 1] == '"') || (inner[0] == '\'' && inner[inner.len - 1] == '\''))) {
                            const safe = replaceAllStr(alloc, inner[1 .. inner.len - 1], "\"", "\\\"")?;
                            out.appendFmt("\"__symbol_{s}\"", .{safe.asSlice()})?;
                        } else {
                            out.appendSlice("\"__symbol\"")?;
                        }
                        i = rparen + 1;
                        continue;
                    }
                } else if (after_pos < s.len && s[after_pos] == '.') {
                    const prop_start = after_pos + 1;
                    let prop_end = prop_start;
                    while (prop_end < s.len && isIdentByte(s[prop_end])) : (prop_end += 1) {}
                    if (prop_end > prop_start) {
                        const prop = s[prop_start..prop_end];
                        if (std.mem.eql(u8, prop, "for") && prop_end < s.len && s[prop_end] == '(') {
                            if (rparen := findMatchingDelim(s, prop_end, '(', ')')) {
                                const inner = trimBoth(s[prop_end + 1 .. rparen]);
                                if (inner.len >= 2 && ((inner[0] == '"' && inner[inner.len - 1] == '"') || (inner[0] == '\'' && inner[inner.len - 1] == '\''))) {
                                    const safe = replaceAllStr(alloc, inner[1 .. inner.len - 1], "\"", "\\\"")?;
                                    out.appendFmt("\"__symbol_{s}\"", .{safe.asSlice()})?;
                                } else {
                                    out.appendSlice("\"__symbol\"")?;
                                }
                                i = rparen + 1;
                                continue;
                            }
                        }
                        out.appendFmt("\"__symbol_{s}\"", .{prop})?;
                        i = prop_end;
                        continue;
                    }
                }
            }
        }
        out.appendByte(s[i])?;
        i += 1;
    }
    return out;
}

pub fn hasUnclosedSymbolCall(s: []const u8): bool {
    if (pos := std.mem.lastIndexOf(u8, s, "Symbol(")) {
        if (pos == 0 || !isIdentByte(s[pos - 1])) {
            return findMatchingDelim(s, pos + 6, '(', ')') == null;
        }
    }
    return false;
}

pub fn containsStandaloneEvalCall(s: []const u8): bool {
    let start: usize = 0;
    while (start < s.len) {
        if (pos := std.mem.indexOfPos(u8, s, start, "eval(")) {
            if (pos == 0 || (!isIdentByte(s[pos - 1]) && s[pos - 1] != '.')) return true;
            start = pos + 5;
        } else {
            break;
        }
    }
    return false;
}

pub fn isDynamicMetaprogramming(trimmed: []const u8): bool {
    return std.mem.indexOf(u8, trimmed, "new Function(") != null
        || containsStandaloneEvalCall(trimmed)
        || std.mem.indexOf(u8, trimmed, "Object.defineProperty(") != null
        || std.mem.indexOf(u8, trimmed, "Object.defineProperties(") != null
        || std.mem.indexOf(u8, trimmed, "Reflect.") != null;
}

/// Apply core TS -> CP expression & statement rewrites on a single line.
pub fn convertTsExpr(alloc: std.mem.Allocator, raw: []const u8, todo_count: *usize): RaiiColError!OwnedBytes {
    const pre0 = stringifyBrowserEvalCallbacks(alloc, raw)?;
    const pre = rewritePlaywrightDollarMethods(alloc, pre0.asSlice())?;
    const s0 = sanitizeRegexLiterals(alloc, pre.asSlice(), todo_count)?;
    const s1 = convertSingleQuotedStrings(alloc, s0.asSlice())?;
    const s2 = convertTemplateInterpolations(alloc, s1.asSlice(), todo_count)?;
    const s3 = convertInlineFunctionExprs(alloc, s2.asSlice())?;
    const s4 = stripTsExprNoise(alloc, s3.asSlice())?;
    const s5 = stripPrefixAngleCasts(alloc, s4.asSlice())?;
    const s6 = stripCallTypeArgs(alloc, s5.asSlice())?;
    const s7 = stripUnaryPlus(alloc, s6.asSlice())?;
    const s8 = quoteNumericObjectKey(alloc, s7.asSlice())?;
    const s9 = replaceIdentWord(alloc, s8.asSlice(), "var", "let")?;
    const s10 = replaceOutsideStrings(alloc, s9.asSlice(), "===", "==")?;
    const s11 = replaceOutsideStrings(alloc, s10.asSlice(), "!==", "!=")?;
    const s12 = replaceIdentWord(alloc, s11.asSlice(), "undefined", "null")?;
    const s13 = replaceOutsideStrings(alloc, s12.asSlice(), "this.", "_.")?;
    const s14 = normalizeTsPrivateFields(alloc, s13.asSlice())?;
    const s15 = convertSymbolExprs(alloc, s14.asSlice())?;
    const s16 = replaceOutsideStrings(alloc, s15.asSlice(), "console.log(", "@print(")?;
    const s17 = replaceOutsideStrings(alloc, s16.asSlice(), "console.error(", "@print(")?;
    const s18 = replaceOutsideStrings(alloc, s17.asSlice(), "console.warn(", "@print(")?;
    const s19 = replaceOutsideStrings(alloc, s18.asSlice(), "console.info(", "@print(")?;
    const s20 = convertPromiseCombinators(alloc, s19.asSlice())?;
    const s21 = convertNewExpressions(alloc, s20.asSlice())?;
    const s22 = replaceOutsideStrings(alloc, s21.asSlice(), ">>>", ">>")?;
    let cur = convertTypeofExprs(alloc, s22.asSlice())?;

    if (std.mem.indexOf(u8, cur.asSlice(), " instanceof ") != null) {
        todo_count.* += 1;
        const nxt = replaceOutsideStrings(alloc, cur.asSlice(), " instanceof ", " == ")?;
        cur.clear();
        cur.appendSlice(nxt.asSlice())?;
    }
    const trimmed_s = trimStart(cur.asSlice());
    if (!std.mem.startsWith(u8, trimmed_s, "for ")
        && !std.mem.startsWith(u8, trimmed_s, "for(")
        && std.mem.indexOf(u8, cur.asSlice(), " in ") != null)
    {
        todo_count.* += 1;
        const nxt = replaceOutsideStrings(alloc, cur.asSlice(), " in ", " == ")?;
        cur.clear();
        cur.appendSlice(nxt.asSlice())?;
    }

    const s23 = renameCpKeywordIdents(alloc, cur.asSlice())?;
    const s24 = convertInlineArrows(alloc, s23.asSlice())?;
    const s25 = convertLocalVarTypeAnnotation(alloc, s24.asSlice(), todo_count)?;
    return convertTernaryExpr(alloc, s25.asSlice());
}
