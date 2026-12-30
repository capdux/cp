// cpc_cp/src/migrate/rs.cp
// Rust -> CP High-Success-Rate Structural Transpiler (`cap from -rs`).
// 1:1 lossless port of `cpc/src/migrate/rs.rs` using 100% Safe CP + `cap:col`.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    StrList,
    isIdentByte,
    isAsciiWs,
    trimStart,
    trimEnd,
    trimBoth,
    leadingIndent,
    trimEndChar,
    trimStartStr,
    isAllIdentChars,
    replaceAllStr,
    sanitizeCpIdent,
    preprocessRustSource,
    stripRustLifetimes,
    scanDelimiters,
    stripInlineComment,
    splitTopLevelCommas,
    findMatchingDelim,
    findTopLevelColon,
    cleanGenericParams,
    stripInlineAttrs,
    mapRustType,
    defaultValueForCpType,
    ptyOrFallback,
    normalizeRustVis,
    convertRustUse,
    convertRustParams,
    rsSnippetParsesOk,
} from "./rs_util.cp";

pub struct RsTranspileResult {
    pub cp_code: OwnedBytes,
    pub todo_count: usize = 0,
    pub opt_notes: StrList,

    ~init() {
        _.cp_code.~init();
        _.opt_notes.~init();
    }
}

struct HeaderResult {
    pub header: OwnedBytes,
    pub term: u8 = ';',
    pub next_idx: usize = 0,

    ~init() {
        _.header.~init();
    }
}

struct BlockRange {
    pub start: usize = 0,
    pub end: usize = 0,
    pub next_idx: usize = 0,
}

struct WhereSplit {
    pub head: []const u8,
    pub where_clause: []const u8,
    pub has_where: bool = false,
}

fn splitLines(alloc: std.mem.Allocator, src: []const u8): RaiiColError!(ManagedVec<[]const u8>) {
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

/// Convert a Rust expression/statement line into CP syntax.
pub fn convertRustExprLine(alloc: std.mem.Allocator, line: []const u8): RaiiColError!OwnedBytes {
    const s0 = stripRustLifetimes(alloc, line)?;
    const s1 = replaceAllStr(alloc, s0.asSlice(), "self.", "_.")?;
    const s2 = replaceAllStr(alloc, s1.asSlice(), "let mut ", "let ")?;
    const s3 = replaceAllStr(alloc, s2.asSlice(), "println!(", "@print(")?;
    const s4 = replaceAllStr(alloc, s3.asSlice(), "eprintln!(", "@print(")?;
    const s5 = replaceAllStr(alloc, s4.asSlice(), "panic!(", "@panic(")?;
    const s6 = replaceAllStr(alloc, s5.asSlice(), "unreachable!()", "unreachable")?;
    const s7 = replaceAllStr(alloc, s6.asSlice(), "unimplemented!()", "@panic(\"unimplemented\")")?;
    const s8 = replaceAllStr(alloc, s7.asSlice(), "todo!()", "@panic(\"todo\")")?;
    const s9 = replaceAllStr(alloc, s8.asSlice(), "::<", "<")?;
    if (std.mem.indexOf(u8, s9.asSlice(), "://") == null) {
        return replaceAllStr(alloc, s9.asSlice(), "::", ".");
    }
    return s9;
}

fn wrapRustControlCondition(
    alloc: std.mem.Allocator,
    trimmed: []const u8,
    kw: []const u8,
): RaiiColError!(OwnedBytes?) {
    if (std.mem.eql(u8, kw, "loop") && (std.mem.eql(u8, trimmed, "loop {") || std.mem.startsWith(u8, trimmed, "loop {"))) {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("while (true) {")?;
        out.appendSlice(trimmed[6..])?;
        return out;
    }
    if (trimmed.len <= kw.len || !std.mem.startsWith(u8, trimmed, kw) || trimmed[kw.len] != ' ') {
        return null;
    }
    const after = trimBoth(trimmed[kw.len + 1 ..]);
    if (after.len > 0 && after[0] == '(') return null;

    // `if let Some(x) = expr {` -> `if (x := expr) {`
    if (std.mem.eql(u8, kw, "if") && std.mem.startsWith(u8, after, "let Some(")) {
        const let_rest = after[9..];
        if (close_idx := std.mem.indexOfScalar(u8, let_rest, ')')) {
            const vname = sanitizeCpIdent(alloc, let_rest[0..close_idx])?;
            const rem = trimBoth(let_rest[close_idx + 1 ..]);
            if (rem.len > 0 && rem[0] == '=') {
                const eq_rest = rem[1..];
                if (brace_idx := std.mem.lastIndexOfScalar(u8, eq_rest, '{')) {
                    const expr = convertRustExprLine(alloc, trimBoth(eq_rest[0..brace_idx]))?;
                    let out = OwnedBytes.init(alloc);
                    out.appendFmt("if ({s} := {s}) {{", .{ vname.asSlice(), expr.asSlice() })?;
                    return out;
                }
            }
        }
    }

    // `for x in iter {` -> `for (x of iter) {`
    if (std.mem.eql(u8, kw, "for")) {
        if (brace_idx := std.mem.lastIndexOfScalar(u8, after, '{')) {
            const cond = trimBoth(after[0..brace_idx]);
            if (in_idx := std.mem.indexOf(u8, cond, " in ")) {
                const vname = sanitizeCpIdent(alloc, cond[0..in_idx])?;
                const iter = convertRustExprLine(alloc, trimBoth(cond[in_idx + 4 ..]))?;
                let out = OwnedBytes.init(alloc);
                out.appendFmt("for ({s} of {s}) {{", .{ vname.asSlice(), iter.asSlice() })?;
                return out;
            }
        }
    }

    // `match expr {` -> `switch (expr) {`
    if (std.mem.eql(u8, kw, "match")) {
        if (brace_idx := std.mem.lastIndexOfScalar(u8, after, '{')) {
            const cond = convertRustExprLine(alloc, trimBoth(after[0..brace_idx]))?;
            let out = OwnedBytes.init(alloc);
            out.appendFmt("switch ({s}) {{", .{cond.asSlice()})?;
            return out;
        }
    }

    if (brace_idx := std.mem.lastIndexOfScalar(u8, after, '{')) {
        const cond = convertRustExprLine(alloc, trimBoth(after[0..brace_idx]))?;
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s} ({s}) {{", .{ kw, cond.asSlice() })?;
        return out;
    }
    return null;
}

fn isRustMacroInvocationStart(trimmed: []const u8): bool {
    const code = trimBoth(stripInlineComment(trimmed));
    if (code.len == 0 || std.mem.startsWith(u8, code, "//")) return false;
    if (bang := std.mem.indexOfScalar(u8, code, '!')) {
        const prefix = trimBoth(code[0..bang]);
        const after = trimStart(code[bang + 1 ..]);
        if (prefix.len == 0) return false;
        // Validate Rust path `ident(::ident)*`
        let pos: usize = 0;
        while (pos <= prefix.len) {
            const next_opt = std.mem.indexOfPos(u8, prefix, pos, "::");
            const end = next_opt ?? prefix.len;
            const seg = prefix[pos..end];
            if (!isAllIdentChars(seg)) return false;
            if (next_opt == null) break;
            pos = end + 2;
        }
        if (std.mem.eql(u8, prefix, "if")
            || std.mem.eql(u8, prefix, "while")
            || std.mem.eql(u8, prefix, "for")
            || std.mem.eql(u8, prefix, "match")
            || std.mem.eql(u8, prefix, "return")
            || std.mem.eql(u8, prefix, "let")
            || std.mem.eql(u8, prefix, "const")
            || std.mem.eql(u8, prefix, "pub")
            || std.mem.eql(u8, prefix, "fn")
            || std.mem.eql(u8, prefix, "struct")
            || std.mem.eql(u8, prefix, "enum")
            || std.mem.eql(u8, prefix, "trait")
            || std.mem.eql(u8, prefix, "impl")
            || std.mem.eql(u8, prefix, "type")
            || std.mem.eql(u8, prefix, "use")
            || std.mem.eql(u8, prefix, "mod"))
        {
            return false;
        }
        if (after.len > 0 && (after[0] == '(' || after[0] == '{' || after[0] == '[')) {
            return true;
        }
    }
    return false;
}

fn isRustFnStart(norm: []const u8): bool {
    let s = trimBoth(norm);
    s = trimStart(trimStartStr(s, "pub "));
    s = trimStart(trimStartStr(s, "default "));
    s = trimStart(trimStartStr(s, "const "));
    s = trimStart(trimStartStr(s, "async "));
    s = trimStart(trimStartStr(s, "unsafe "));
    s = trimStart(trimStartStr(s, "extern \"C\" "));
    s = trimStart(trimStartStr(s, "extern "));
    return std.mem.startsWith(u8, s, "fn ");
}

fn collectBalancedBlock(lines: []const []const u8, start_idx: usize): BlockRange {
    let b_depth: i32 = 0;
    let p_depth: i32 = 0;
    let k_depth: i32 = 0;
    let saw_any = false;
    let i = start_idx;

    while (i < lines.len) {
        const line = lines[i];
        const dc = scanDelimiters(line);
        if (dc.saw_delim) {
            saw_any = true;
        }
        b_depth += dc.braces;
        p_depth += dc.parens;
        k_depth += dc.brackets;
        i += 1;
        if (saw_any && b_depth <= 0 && p_depth <= 0 && k_depth <= 0) {
            break;
        }
        if (!saw_any) {
            const code = trimEnd(stripInlineComment(line));
            if (code.len > 0 && code[code.len - 1] == ';') break;
        }
    }
    return BlockRange{ start: start_idx, end: i, next_idx: i };
}

fn collectHeaderUntilBraceOrSemi(
    alloc: std.mem.Allocator,
    lines: []const []const u8,
    start_idx: usize,
): RaiiColError!HeaderResult {
    let header = OwnedBytes.init(alloc);
    let p_depth: i32 = 0;
    let k_depth: i32 = 0;
    let i = start_idx;

    while (i < lines.len) {
        const trimmed = trimBoth(stripInlineComment(lines[i]));
        if (trimmed.len > 0 && !std.mem.startsWith(u8, trimmed, "//")) {
            if (!header.isEmpty()) header.appendByte(' ')?;
            header.appendSlice(trimmed)?;
            const dc = scanDelimiters(trimmed);
            p_depth += dc.parens;
            k_depth += dc.brackets;
            if (p_depth <= 0 && k_depth <= 0) {
                if (trimmed[trimmed.len - 1] == '{') {
                    return HeaderResult{ header: header, term: '{', next_idx: i + 1 };
                }
                if (trimmed[trimmed.len - 1] == ';') {
                    return HeaderResult{ header: header, term: ';', next_idx: i + 1 };
                }
            }
        }
        i += 1;
    }
    return HeaderResult{ header: header, term: ';', next_idx: i };
}

fn collectBraceBody(lines: []const []const u8, start_idx: usize): BlockRange {
    let depth: i32 = 1;
    let i = start_idx;
    while (i < lines.len) {
        const dc = scanDelimiters(lines[i]);
        depth += dc.braces;
        i += 1;
        if (depth <= 0) {
            return BlockRange{ start: start_idx, end: i - 1, next_idx: i };
        }
    }
    return BlockRange{ start: start_idx, end: i, next_idx: i };
}

fn splitWhereClause(header: []const u8): WhereSplit {
    let p_depth: i32 = 0;
    let a_depth: i32 = 0;
    let i: usize = 0;
    while (i < header.len) : (i += 1) {
        const b = header[i];
        if (b == '(') {
            p_depth += 1;
        } else if (b == ')') {
            if (p_depth > 0) p_depth -= 1;
        } else if (b == '<') {
            a_depth += 1;
        } else if (b == '>') {
            if (a_depth > 0) a_depth -= 1;
        }
        if (p_depth == 0 && a_depth == 0 && std.mem.startsWith(u8, header[i..], "where")) {
            const prev_ok = i == 0 || !isIdentByte(header[i - 1]);
            const next_idx = i + 5;
            const next_ok = next_idx >= header.len || !isIdentByte(header[next_idx]);
            if (prev_ok && next_ok) {
                return WhereSplit{
                    head: trimBoth(header[0..i]),
                    where_clause: trimBoth(header[i..]),
                    has_where: true,
                };
            }
        }
    }
    return WhereSplit{
        head: trimBoth(header),
        where_clause: "",
        has_where: false,
    };
}

fn convertStructFields(
    alloc: std.mem.Allocator,
    body_lines: []const []const u8,
    indent: []const u8,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < body_lines.len) {
        const trimmed = trimBoth(body_lines[i]);
        if (trimmed.len == 0) {
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, trimmed, "//")) {
            out.appendFmt("{s}    {s}\n", .{ indent, trimmed })?;
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, trimmed, "#[")) {
            const blk = collectBalancedBlock(body_lines, i);
            i = blk.next_idx;
            continue;
        }
        let field_buf = OwnedBytes.init(alloc);
        let p_d: i32 = 0;
        let k_d: i32 = 0;
        let b_d: i32 = 0;
        while (i < body_lines.len) {
            const ln = trimBoth(stripInlineComment(body_lines[i]));
            if (ln.len > 0 && !std.mem.startsWith(u8, ln, "//")) {
                if (!field_buf.isEmpty()) field_buf.appendByte(' ')?;
                field_buf.appendSlice(ln)?;
                const dc = scanDelimiters(ln);
                b_d += dc.braces;
                p_d += dc.parens;
                k_d += dc.brackets;
                i += 1;
                if (b_d <= 0 && p_d <= 0 && k_d <= 0 && ln[ln.len - 1] == ',') {
                    break;
                }
            } else {
                i += 1;
            }
        }
        const field_norm = normalizeRustVis(alloc, field_buf.asSlice())?;
        const field_clean = trimBoth(trimEndChar(trimStartStr(field_norm.asSlice(), "pub "), ','));
        if (colon := findTopLevelColon(field_clean)) {
            const fname = sanitizeCpIdent(alloc, field_clean[0..colon])?;
            const fty_raw = mapRustType(alloc, field_clean[colon + 1 ..])?;
            const fty = ptyOrFallback(alloc, fty_raw.asSlice())?;
            const def = defaultValueForCpType(fty.asSlice());
            if (def.len > 0) {
                out.appendFmt("{s}    {s}: {s} = {s};\n", .{ indent, fname.asSlice(), fty.asSlice(), def })?;
            } else {
                out.appendFmt("{s}    {s}: {s};\n", .{ indent, fname.asSlice(), fty.asSlice() })?;
            }
        }
    }
    return out;
}

fn convertEnumVariants(
    alloc: std.mem.Allocator,
    body_lines: []const []const u8,
    indent: []const u8,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < body_lines.len) {
        const trimmed = trimBoth(body_lines[i]);
        if (trimmed.len == 0) {
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, trimmed, "//")) {
            out.appendFmt("{s}    {s}\n", .{ indent, trimmed })?;
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, trimmed, "#[")) {
            const blk = collectBalancedBlock(body_lines, i);
            i = blk.next_idx;
            continue;
        }
        let var_buf = OwnedBytes.init(alloc);
        let b_d: i32 = 0;
        let p_d: i32 = 0;
        let k_d: i32 = 0;
        while (i < body_lines.len) {
            const ln = trimBoth(stripInlineComment(body_lines[i]));
            if (std.mem.startsWith(u8, ln, "#[")) {
                const blk = collectBalancedBlock(body_lines, i);
                i = blk.next_idx;
                continue;
            }
            if (ln.len > 0 && !std.mem.startsWith(u8, ln, "//")) {
                if (!var_buf.isEmpty()) var_buf.appendByte(' ')?;
                var_buf.appendSlice(ln)?;
                const dc = scanDelimiters(ln);
                b_d += dc.braces;
                p_d += dc.parens;
                k_d += dc.brackets;
                i += 1;
                if (b_d <= 0 && p_d <= 0 && k_d <= 0 && (ln[ln.len - 1] == ',' || ln[ln.len - 1] == '}')) {
                    break;
                }
            } else {
                i += 1;
            }
        }
        const stripped = stripInlineAttrs(alloc, trimBoth(trimEndChar(trimBoth(var_buf.asSlice()), ',')))?;
        const v = trimBoth(stripped.asSlice());
        if (v.len == 0) continue;

        // Struct variant: `Name { a: T1, b: T2 }`
        if (lb := std.mem.indexOfScalar(u8, v, '{')) {
            if (rb := std.mem.lastIndexOfScalar(u8, v, '}')) {
                if (rb > lb) {
                    const vname = sanitizeCpIdent(alloc, v[0..lb])?;
                    const parts = splitTopLevelCommas(alloc, v[lb + 1 .. rb])?;
                    let fields = StrList.init(alloc);
                    let pi: usize = 0;
                    while (pi < parts.count()) : (pi += 1) {
                        const f = trimBoth(parts.get(pi));
                        if (colon := findTopLevelColon(f)) {
                            const fnm = sanitizeCpIdent(alloc, f[0..colon])?;
                            const fty_r = mapRustType(alloc, f[colon + 1 ..])?;
                            const fty = ptyOrFallback(alloc, fty_r.asSlice())?;
                            let entry = OwnedBytes.init(alloc);
                            entry.appendFmt("{s}: {s}", .{ fnm.asSlice(), fty.asSlice() })?;
                            fields.push(entry.asSlice())?;
                        }
                    }
                    if (fields.isEmpty()) {
                        out.appendFmt("{s}    {s},\n", .{ indent, vname.asSlice() })?;
                    } else {
                        const joined = fields.join(alloc, ", ")?;
                        out.appendFmt("{s}    {s}: {{ {s} }},\n", .{ indent, vname.asSlice(), joined.asSlice() })?;
                    }
                    continue;
                }
            }
        }
        // Tuple variant: `Name(T1, T2)`
        if (lp := std.mem.indexOfScalar(u8, v, '(')) {
            if (rp := std.mem.lastIndexOfScalar(u8, v, ')')) {
                if (rp > lp) {
                    const vname = sanitizeCpIdent(alloc, v[0..lp])?;
                    const parts = splitTopLevelCommas(alloc, v[lp + 1 .. rp])?;
                    let tys = StrList.init(alloc);
                    let pi: usize = 0;
                    while (pi < parts.count()) : (pi += 1) {
                        const mt = mapRustType(alloc, parts.get(pi))?;
                        const pt = ptyOrFallback(alloc, mt.asSlice())?;
                        tys.push(pt.asSlice())?;
                    }
                    if (tys.isEmpty()) {
                        out.appendFmt("{s}    {s},\n", .{ indent, vname.asSlice() })?;
                    } else if (tys.count() == 1) {
                        out.appendFmt("{s}    {s}: {s},\n", .{ indent, vname.asSlice(), tys.get(0) })?;
                    } else {
                        const joined = tys.join(alloc, ", ")?;
                        out.appendFmt("{s}    {s}: [{s}],\n", .{ indent, vname.asSlice(), joined.asSlice() })?;
                    }
                    continue;
                }
            }
        }
        // Discriminant variant: `Name = 1`
        if (eq := std.mem.indexOfScalar(u8, v, '=')) {
            const vname = sanitizeCpIdent(alloc, v[0..eq])?;
            const val = convertRustExprLine(alloc, trimBoth(v[eq + 1 ..]))?;
            out.appendFmt("{s}    {s} = {s},\n", .{ indent, vname.asSlice(), val.asSlice() })?;
            continue;
        }
        // Unit variant
        const vname = sanitizeCpIdent(alloc, v)?;
        out.appendFmt("{s}    {s},\n", .{ indent, vname.asSlice() })?;
    }
    return out;
}

fn convertRustFunction(
    alloc: std.mem.Allocator,
    header_raw: []const u8,
    term_char: u8,
    has_body: bool,
    body_lines: []const []const u8,
    indent: []const u8,
    in_trait: bool,
    in_impl: bool,
    hoisted_prefix: []const u8,
    todo_count: *usize,
): RaiiColError!OwnedBytes {
    const ws = splitWhereClause(header_raw);
    const head_clean = trimBoth(trimEndChar(trimEndChar(ws.head, '{'), ';'));
    const norm_owned = normalizeRustVis(alloc, head_clean)?;
    const norm = norm_owned.asSlice();

    const is_pub = !in_trait && !in_impl && std.mem.startsWith(u8, norm, "pub ");
    const is_async = !in_trait && std.mem.indexOf(u8, norm, "async fn ") != null;
    const is_unsafe = std.mem.indexOf(u8, norm, "unsafe fn ") != null;

    const fn_idx_opt = std.mem.indexOf(u8, norm, "fn ");
    if (fn_idx_opt == null) {
        todo_count.* += 1;
        let err_out = OwnedBytes.init(alloc);
        err_out.appendFmt("{s}// TODO(cap-migrate): unparsed fn `{s}`\n", .{ indent, trimBoth(header_raw) })?;
        return err_out;
    }
    const fn_idx = fn_idx_opt.?;
    const after_fn = norm[fn_idx + 3 ..];
    const lp_opt = std.mem.indexOfScalar(u8, after_fn, '(');
    if (lp_opt == null) {
        todo_count.* += 1;
        let err_out = OwnedBytes.init(alloc);
        err_out.appendFmt("{s}// TODO(cap-migrate): unparsed fn `{s}`\n", .{ indent, trimBoth(header_raw) })?;
        return err_out;
    }
    const lp = lp_opt.?;
    const rp_opt = findMatchingDelim(after_fn, lp, '(', ')');
    if (rp_opt == null) {
        todo_count.* += 1;
        let err_out = OwnedBytes.init(alloc);
        err_out.appendFmt("{s}// TODO(cap-migrate): unparsed fn `{s}`\n", .{ indent, trimBoth(header_raw) })?;
        return err_out;
    }
    const rp = rp_opt.?;

    const name_and_gen = trimBoth(after_fn[0..lp]);
    let raw_name = name_and_gen;
    let gen_str = OwnedBytes.init(alloc);
    if (lt := std.mem.indexOfScalar(u8, name_and_gen, '<')) {
        raw_name = trimBoth(name_and_gen[0..lt]);
        const cleaned_g = cleanGenericParams(alloc, name_and_gen[lt..])?;
        gen_str.appendSlice(cleaned_g.asSlice())?;
    }
    const base_name = sanitizeCpIdent(alloc, raw_name)?;
    let fn_name = OwnedBytes.init(alloc);
    if (hoisted_prefix.len > 0) {
        fn_name.appendFmt("{s}_{s}", .{ hoisted_prefix, base_name.asSlice() })?;
    } else {
        fn_name.appendSlice(base_name.asSlice())?;
    }

    const params_raw = after_fn[lp + 1 .. rp];
    const allow_shorthand = in_trait || in_impl;
    const pr = convertRustParams(alloc, params_raw, in_trait || in_impl, allow_shorthand)?;

    const ret_part = trimBoth(after_fn[rp + 1 ..]);
    let ret_str = OwnedBytes.init(alloc);
    if (std.mem.startsWith(u8, ret_part, "->")) {
        const mapped = mapRustType(alloc, trimBoth(ret_part[2..]))?;
        const ms = mapped.asSlice();
        if (ms.len > 0 && !std.mem.eql(u8, ms, "void")) {
            if (std.mem.eql(u8, ms, "!")) {
                ret_str.appendSlice(": !")?;
            } else {
                ret_str.appendFmt(": {s}", .{ms})?;
            }
        }
    }

    let sig = OwnedBytes.init(alloc);
    if (is_pub) sig.appendSlice("pub ")?;
    if (in_impl && pr.is_static) sig.appendSlice("static ")?;
    if (is_async) sig.appendSlice("async ")?;
    if (is_unsafe) sig.appendSlice("unsafe ")?;
    sig.appendFmt("fn {s}{s}({s}){s}", .{ fn_name.asSlice(), gen_str.asSlice(), pr.params.asSlice(), ret_str.asSlice() })?;

    let prefix_comments = OwnedBytes.init(alloc);
    if (ws.has_where) {
        const wc_clean = trimBoth(trimEndChar(ws.where_clause, '{'));
        prefix_comments.appendFmt("{s}// [rs-where] {s}\n", .{ indent, wc_clean })?;
    }

    if (term_char == ';' || !has_body) {
        if (!in_trait) {
            let cand = OwnedBytes.init(alloc);
            cand.appendFmt("{s}{s} {{}}", .{ prefix_comments.asSlice(), sig.asSlice() })?;
            if (!rsSnippetParsesOk(alloc, cand.asSlice())?) {
                todo_count.* += 1;
                let fb = OwnedBytes.init(alloc);
                fb.appendFmt("{s}{s}// TODO(cap-migrate): fn signature `{s}`\n", .{ prefix_comments.asSlice(), indent, sig.asSlice() })?;
                return fb;
            }
        }
        let out = OwnedBytes.init(alloc);
        if (in_trait) {
            out.appendFmt("{s}{s}{s};\n", .{ prefix_comments.asSlice(), indent, sig.asSlice() })?;
        } else {
            out.appendFmt("{s}{s}{s} {{}}\n", .{ prefix_comments.asSlice(), indent, sig.asSlice() })?;
        }
        return out;
    }

    let converted_body = OwnedBytes.init(alloc);
    let bi: usize = 0;
    while (bi < body_lines.len) : (bi += 1) {
        const bline = body_lines[bi];
        const btrimmed = trimBoth(bline);
        const bindent = leadingIndent(bline);
        if (btrimmed.len == 0) {
            converted_body.appendByte('\n')?;
            continue;
        }
        if (std.mem.startsWith(u8, btrimmed, "//")) {
            converted_body.appendSlice(bline)?;
            converted_body.appendByte('\n')?;
            continue;
        }
        if (std.mem.startsWith(u8, btrimmed, "#[")) {
            converted_body.appendFmt("{s}// [rs-attr] {s}\n", .{ bindent, btrimmed })?;
            continue;
        }
        const norm_b = normalizeRustVis(alloc, btrimmed)?;
        const nb = norm_b.asSlice();
        let handled = false;
        const kws: [5][]const u8 = .{ "if", "while", "for", "match", "loop" };
        let ki: usize = 0;
        while (ki < kws.len) : (ki += 1) {
            if (wrapped := wrapRustControlCondition(alloc, nb, kws[ki])?) {
                converted_body.appendFmt("{s}{s}\n", .{ bindent, wrapped.asSlice() })?;
                handled = true;
                break;
            }
        }
        if (handled) continue;
        const conv = convertRustExprLine(alloc, nb)?;
        converted_body.appendFmt("{s}{s}\n", .{ bindent, conv.asSlice() })?;
    }

    let full_fn = OwnedBytes.init(alloc);
    full_fn.appendFmt("{s}{s}{s} {{\n{s}{s}}}\n", .{ prefix_comments.asSlice(), indent, sig.asSlice(), converted_body.asSlice(), indent })?;

    let check_wrapper = OwnedBytes.init(alloc);
    if (in_trait) {
        check_wrapper.appendFmt("trait __Tmp {{\n{s}\n}}", .{full_fn.asSlice()})?;
    } else if (in_impl) {
        check_wrapper.appendFmt("impl __Trait for __Target {{\n{s}\n}}", .{full_fn.asSlice()})?;
    } else {
        check_wrapper.appendSlice(full_fn.asSlice())?;
    }

    if (rsSnippetParsesOk(alloc, check_wrapper.asSlice())?) {
        return full_fn;
    }

    // Fallback: keep clean CP signature + commented Rust body stub
    todo_count.* += 1;
    let fallback = OwnedBytes.init(alloc);
    fallback.appendSlice(prefix_comments.asSlice())?;
    fallback.appendFmt("{s}{s} {{\n", .{ indent, sig.asSlice() })?;
    fallback.appendFmt("{s}    // TODO(cap-migrate): review and migrate Rust function body\n", .{indent})?;
    let fb_i: usize = 0;
    while (fb_i < body_lines.len) : (fb_i += 1) {
        const bt = trimBoth(body_lines[fb_i]);
        if (bt.len > 0) {
            fallback.appendFmt("{s}    // [rs] {s}\n", .{ indent, bt })?;
        }
    }
    fallback.appendFmt("{s}    @panic(\"TODO(cap-migrate): {s}\");\n", .{ indent, fn_name.asSlice() })?;
    fallback.appendFmt("{s}}}\n", .{indent})?;

    let fb_wrapper = OwnedBytes.init(alloc);
    if (in_trait) {
        fb_wrapper.appendFmt("trait __Tmp {{\n{s}\n}}", .{fallback.asSlice()})?;
    } else if (in_impl) {
        fb_wrapper.appendFmt("impl __Trait for __Target {{\n{s}\n}}", .{fallback.asSlice()})?;
    } else {
        fb_wrapper.appendSlice(fallback.asSlice())?;
    }
    if (rsSnippetParsesOk(alloc, fb_wrapper.asSlice())?) {
        return fallback;
    }
    let degraded = OwnedBytes.init(alloc);
    degraded.appendFmt("{s}{s}// TODO(cap-migrate): complex Rust fn `{s}`\n", .{ prefix_comments.asSlice(), indent, sig.asSlice() })?;
    return degraded;
}

fn convertMemberBlock(
    alloc: std.mem.Allocator,
    body_lines: []const []const u8,
    indent: []const u8,
    in_trait: bool,
    in_impl: bool,
    hoisted_prefix: []const u8,
    todo_count: *usize,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < body_lines.len) {
        const trimmed = trimBoth(body_lines[i]);
        if (trimmed.len == 0) {
            out.appendByte('\n')?;
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, trimmed, "//")) {
            out.appendFmt("{s}{s}\n", .{ indent, trimmed })?;
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, trimmed, "#[") || std.mem.startsWith(u8, trimmed, "#![")) {
            const blk = collectBalancedBlock(body_lines, i);
            i = blk.next_idx;
            continue;
        }
        const norm_owned = normalizeRustVis(alloc, trimmed)?;
        const norm = norm_owned.asSlice();
        if (std.mem.startsWith(u8, norm, "type ")
            || std.mem.startsWith(u8, norm, "pub type ")
            || std.mem.startsWith(u8, norm, "const ")
            || std.mem.startsWith(u8, norm, "pub const "))
        {
            const hr = collectHeaderUntilBraceOrSemi(alloc, body_lines, i)?;
            out.appendFmt("{s}// [rs-assoc] {s}\n", .{ indent, hr.header.asSlice() })?;
            i = hr.next_idx;
            continue;
        }
        if (isRustMacroInvocationStart(trimmed)) {
            const blk = collectBalancedBlock(body_lines, i);
            todo_count.* += 1;
            const first = if (blk.start < body_lines.len) trimBoth(body_lines[blk.start]) else "";
            out.appendFmt("{s}// TODO(cap-migrate): Rust macro `{s}`\n", .{ indent, first })?;
            i = blk.next_idx;
            continue;
        }
        if (isRustFnStart(norm)) {
            const hr = collectHeaderUntilBraceOrSemi(alloc, body_lines, i)?;
            if (hr.term == '{') {
                const br = collectBraceBody(body_lines, hr.next_idx);
                const fn_cp = convertRustFunction(
                    alloc,
                    hr.header.asSlice(),
                    '{',
                    true,
                    body_lines[br.start..br.end],
                    indent,
                    in_trait,
                    in_impl,
                    hoisted_prefix,
                    todo_count,
                )?;
                out.appendSlice(fn_cp.asSlice())?;
                i = br.next_idx;
            } else {
                const empty_slice: []const []const u8 = &.{};
                const fn_cp = convertRustFunction(
                    alloc,
                    hr.header.asSlice(),
                    ';',
                    false,
                    empty_slice,
                    indent,
                    in_trait,
                    in_impl,
                    hoisted_prefix,
                    todo_count,
                )?;
                out.appendSlice(fn_cp.asSlice())?;
                i = hr.next_idx;
            }
            continue;
        }
        out.appendFmt("{s}// [rs-member] {s}\n", .{ indent, trimmed })?;
        i += 1;
    }
    return out;
}

fn extractSimpleIdent(alloc: std.mem.Allocator, raw: []const u8): RaiiColError!(OwnedBytes?) {
    const stripped = stripRustLifetimes(alloc, raw)?;
    const s = stripped.asSlice();
    const lt_pos = std.mem.indexOfScalar(u8, s, '<') ?? s.len;
    const base = trimBoth(s[0..lt_pos]);
    if (base.len == 0
        || base[0] == '('
        || base[0] == '['
        || base[0] == '&'
        || base[0] == '*'
        || std.mem.startsWith(u8, base, "dyn "))
    {
        return null;
    }
    let last = base;
    if (dc := std.mem.lastIndexOf(u8, base, "::")) {
        last = trimBoth(base[dc + 2 ..]);
    }
    if (isAllIdentChars(last)) {
        const id = sanitizeCpIdent(alloc, last)?;
        return id;
    }
    return null;
}

/// Full Rust -> CP transpiler returning CP code, TODO count, and optimization notes.
pub fn transpileRustToCp(
    alloc: std.mem.Allocator,
    source: []const u8,
    rel_path: []const u8,
): RaiiColError!RsTranspileResult {
    const preprocessed = preprocessRustSource(alloc, source)?;
    const lines_vec = splitLines(alloc, preprocessed.asSlice())?;
    const lines = lines_vec.asSlice();

    let out = OwnedBytes.init(alloc);
    out.reserve(source.len + 512)?;
    let todo_count: usize = 0;
    let opt_notes = StrList.init(alloc);
    let saw_lifetime = false;
    let saw_async_box = false;
    let saw_macro_rules = false;

    out.appendFmt("// Migrated from Rust ({s}) via `cap from -rs`\n", .{rel_path})?;
    out.appendSlice("// CP enhancements: lifetime erasure, unified `_`/`*_` receivers, zero-cost stack layout.\n\n")?;

    let in_cfg_test = false;
    let i: usize = 0;

    while (i < lines.len) {
        const raw_line = lines[i];
        const indent = leadingIndent(raw_line);
        const trimmed = trimBoth(raw_line);

        if (std.mem.indexOfScalar(u8, trimmed, '\'') != null
            && (std.mem.indexOf(u8, trimmed, "<'") != null
                || std.mem.indexOf(u8, trimmed, "&'") != null
                || std.mem.indexOf(u8, trimmed, "'static") != null))
        {
            saw_lifetime = true;
        }
        if (std.mem.indexOf(u8, trimmed, "Pin<Box<") != null || std.mem.indexOf(u8, trimmed, "BoxFuture") != null) {
            saw_async_box = true;
        }

        if (trimmed.len == 0) {
            out.appendByte('\n')?;
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, trimmed, "//")) {
            out.appendSlice(raw_line)?;
            out.appendByte('\n')?;
            i += 1;
            continue;
        }

        // 1. Multi-line attributes `#[...]` / `#![...]`
        if (std.mem.startsWith(u8, trimmed, "#[") || std.mem.startsWith(u8, trimmed, "#![")) {
            const blk = collectBalancedBlock(lines, i);
            let k = blk.start;
            while (k < blk.end) : (k += 1) {
                if (std.mem.indexOf(u8, lines[k], "cfg(test)") != null) {
                    in_cfg_test = true;
                    break;
                }
            }
            i = blk.next_idx;
            continue;
        }

        // 2. Skip `#[cfg(test)]` items safely
        if (in_cfg_test) {
            in_cfg_test = false;
            const blk = collectBalancedBlock(lines, i);
            let k = blk.start;
            while (k < blk.end) : (k += 1) {
                out.appendFmt("{s}// [rs-test] {s}\n", .{ indent, trimBoth(lines[k]) })?;
            }
            i = blk.next_idx;
            continue;
        }

        // 3. `macro_rules!` definitions
        if (std.mem.startsWith(u8, trimmed, "macro_rules!")) {
            saw_macro_rules = true;
            todo_count += 1;
            const blk = collectBalancedBlock(lines, i);
            const first = if (blk.start < blk.end) trimBoth(lines[blk.start]) else trimmed;
            out.appendFmt("{s}// TODO(cap-migrate): replace Rust macro `{s}` with CP comptime generic\n", .{ indent, first })?;
            let k = blk.start + 1;
            while (k < blk.end) : (k += 1) {
                out.appendFmt("{s}// [rs-macro] {s}\n", .{ indent, trimBoth(lines[k]) })?;
            }
            i = blk.next_idx;
            continue;
        }

        // 4. Multi-line `use ...;`
        const norm_owned = normalizeRustVis(alloc, trimmed)?;
        const norm = norm_owned.asSlice();
        if (std.mem.startsWith(u8, norm, "use ") || std.mem.startsWith(u8, norm, "pub use ")) {
            let use_buf = OwnedBytes.init(alloc);
            let j = i;
            while (j < lines.len) {
                const ln = trimBoth(stripInlineComment(lines[j]));
                if (ln.len > 0 && !std.mem.startsWith(u8, ln, "//")) {
                    if (!use_buf.isEmpty()) use_buf.appendByte(' ')?;
                    use_buf.appendSlice(ln)?;
                    j += 1;
                    if (ln[ln.len - 1] == ';') break;
                } else {
                    j += 1;
                }
            }
            if (conv := convertRustUse(alloc, use_buf.asSlice())?) {
                if (rsSnippetParsesOk(alloc, conv.asSlice())?) {
                    out.appendFmt("{s}{s}\n", .{ indent, conv.asSlice() })?;
                } else {
                    out.appendFmt("{s}// [cap-migrate] {s}\n", .{ indent, conv.asSlice() })?;
                }
            }
            i = j;
            continue;
        }

        // 5. `extern crate foo;`
        if (std.mem.startsWith(u8, norm, "extern crate ") || std.mem.startsWith(u8, norm, "pub extern crate ")) {
            out.appendFmt("{s}// [cap-migrate] {s}\n", .{ indent, trimmed })?;
            i += 1;
            continue;
        }

        // 6. `mod foo;` and inline `mod foo { ... }`
        if (std.mem.startsWith(u8, norm, "mod ") || std.mem.startsWith(u8, norm, "pub mod ")) {
            const hr = collectHeaderUntilBraceOrSemi(alloc, lines, i)?;
            if (hr.term == ';') {
                const mname = trimBoth(trimEndChar(trimStartStr(trimStartStr(hr.header.asSlice(), "pub "), "mod "), ';'));
                out.appendFmt("{s}// [cap-migrate] submodule `{s}` -> import from \"./{s}.cp\"\n", .{ indent, mname, mname })?;
                i = hr.next_idx;
            } else {
                const br = collectBraceBody(lines, hr.next_idx);
                out.appendFmt("{s}// [cap-migrate] inline {s}\n", .{ indent, hr.header.asSlice() })?;
                let sub_src = OwnedBytes.init(alloc);
                let k = br.start;
                while (k < br.end) : (k += 1) {
                    sub_src.appendSlice(lines[k])?;
                    sub_src.appendByte('\n')?;
                }
                const sub_res = transpileRustToCp(alloc, sub_src.asSlice(), rel_path)?;
                const sub_lines = splitLines(alloc, sub_res.cp_code.asSlice())?;
                let sl: usize = 3;
                while (sl < sub_lines.length()) : (sl += 1) {
                    out.appendSlice(sub_lines.items[sl])?;
                    out.appendByte('\n')?;
                }
                todo_count += sub_res.todo_count;
                out.appendFmt("{s}// [cap-migrate] end inline mod\n", .{indent})?;
                i = br.next_idx;
            }
            continue;
        }

        // 7. Top-level macro invocations
        if (isRustMacroInvocationStart(trimmed)) {
            todo_count += 1;
            const blk = collectBalancedBlock(lines, i);
            const first = if (blk.start < blk.end) trimBoth(lines[blk.start]) else trimmed;
            out.appendFmt("{s}// TODO(cap-migrate): Rust macro invocation `{s}`\n", .{ indent, first })?;
            let k = blk.start + 1;
            while (k < blk.end) : (k += 1) {
                out.appendFmt("{s}// [rs-macro] {s}\n", .{ indent, trimBoth(lines[k]) })?;
            }
            i = blk.next_idx;
            continue;
        }

        // 8. `struct`
        if (std.mem.startsWith(u8, norm, "pub struct ") || std.mem.startsWith(u8, norm, "struct ")) {
            const hr = collectHeaderUntilBraceOrSemi(alloc, lines, i)?;
            const ws = splitWhereClause(hr.header.asSlice());
            const hnorm_owned = normalizeRustVis(alloc, ws.head)?;
            const hnorm = hnorm_owned.asSlice();
            const is_pub = std.mem.startsWith(u8, hnorm, "pub ");
            const pub_kw: []const u8 = if (is_pub) "pub " else "";
            const after_kw = trimBoth(trimEndChar(trimEndChar(trimStartStr(trimStartStr(hnorm, "pub "), "struct "), '{'), ';'));

            let name_end: usize = 0;
            while (name_end < after_kw.len && after_kw[name_end] != '<' && after_kw[name_end] != '(' && !isAsciiWs(after_kw[name_end])) : (name_end += 1) {}
            const sname = sanitizeCpIdent(alloc, after_kw[0..name_end])?;
            const rest = trimBoth(after_kw[name_end..]);
            let gen_str = OwnedBytes.init(alloc);
            let after_gen = rest;
            if (rest.len > 0 && rest[0] == '<') {
                if (gt := findMatchingDelim(rest, 0, '<', '>')) {
                    const cg = cleanGenericParams(alloc, rest[0 .. gt + 1])?;
                    gen_str.appendSlice(cg.asSlice())?;
                    after_gen = trimBoth(rest[gt + 1 ..]);
                }
            }

            let snippet = OwnedBytes.init(alloc);
            if (ws.has_where) {
                snippet.appendFmt("{s}// [rs-where] {s}\n", .{ indent, trimBoth(trimEndChar(ws.where_clause, '{')) })?;
            }
            if (hr.term == ';') {
                if (after_gen.len > 0 && after_gen[0] == '(') {
                    if (rp := findMatchingDelim(after_gen, 0, '(', ')')) {
                        const inner = stripInlineAttrs(alloc, after_gen[1..rp])?;
                        const elems = splitTopLevelCommas(alloc, inner.asSlice())?;
                        snippet.appendFmt("{s}{s}struct {s}{s} {{\n", .{ indent, pub_kw, sname.asSlice(), gen_str.asSlice() })?;
                        let ei: usize = 0;
                        while (ei < elems.count()) : (ei += 1) {
                            const en = normalizeRustVis(alloc, elems.get(ei))?;
                            const ety_r = mapRustType(alloc, trimStartStr(en.asSlice(), "pub "))?;
                            const ety = ptyOrFallback(alloc, ety_r.asSlice())?;
                            const def = defaultValueForCpType(ety.asSlice());
                            if (def.len > 0) {
                                snippet.appendFmt("{s}    _{d}: {s} = {s};\n", .{ indent, ei, ety.asSlice(), def })?;
                            } else {
                                snippet.appendFmt("{s}    _{d}: {s};\n", .{ indent, ei, ety.asSlice() })?;
                            }
                        }
                        snippet.appendFmt("{s}}}\n", .{indent})?;
                    } else {
                        snippet.appendFmt("{s}{s}struct {s}{s} {{}}\n", .{ indent, pub_kw, sname.asSlice(), gen_str.asSlice() })?;
                    }
                } else {
                    snippet.appendFmt("{s}{s}struct {s}{s} {{}}\n", .{ indent, pub_kw, sname.asSlice(), gen_str.asSlice() })?;
                }
                i = hr.next_idx;
            } else {
                const br = collectBraceBody(lines, hr.next_idx);
                const fields_cp = convertStructFields(alloc, lines[br.start..br.end], indent)?;
                snippet.appendFmt("{s}{s}struct {s}{s} {{\n{s}{s}}}\n", .{ indent, pub_kw, sname.asSlice(), gen_str.asSlice(), fields_cp.asSlice(), indent })?;
                i = br.next_idx;
            }

            if (rsSnippetParsesOk(alloc, snippet.asSlice())?) {
                out.appendSlice(snippet.asSlice())?;
            } else {
                todo_count += 1;
                out.appendFmt("{s}// TODO(cap-migrate): review struct `{s}`\n{s}{s}struct {s} {{}}\n", .{ indent, sname.asSlice(), indent, pub_kw, sname.asSlice() })?;
            }
            continue;
        }

        // 9. `enum`
        if (std.mem.startsWith(u8, norm, "pub enum ") || std.mem.startsWith(u8, norm, "enum ")) {
            const hr = collectHeaderUntilBraceOrSemi(alloc, lines, i)?;
            const ws = splitWhereClause(hr.header.asSlice());
            const hnorm_owned = normalizeRustVis(alloc, ws.head)?;
            const hnorm = hnorm_owned.asSlice();
            const is_pub = std.mem.startsWith(u8, hnorm, "pub ");
            const pub_kw: []const u8 = if (is_pub) "pub " else "";
            const after_kw = trimBoth(trimEndChar(trimStartStr(trimStartStr(hnorm, "pub "), "enum "), '{'));
            let ne: usize = 0;
            while (ne < after_kw.len && after_kw[ne] != '<' && !isAsciiWs(after_kw[ne])) : (ne += 1) {}
            const ename = sanitizeCpIdent(alloc, if (ne > 0) after_kw[0..ne] else "Enum")?;

            let snippet = OwnedBytes.init(alloc);
            if (ws.has_where) {
                snippet.appendFmt("{s}// [rs-where] {s}\n", .{ indent, trimBoth(trimEndChar(ws.where_clause, '{')) })?;
            }
            if (hr.term == '{') {
                const br = collectBraceBody(lines, hr.next_idx);
                const vars_cp = convertEnumVariants(alloc, lines[br.start..br.end], indent)?;
                snippet.appendFmt("{s}{s}enum {s} {{\n{s}{s}}}\n", .{ indent, pub_kw, ename.asSlice(), vars_cp.asSlice(), indent })?;
                i = br.next_idx;
            } else {
                snippet.appendFmt("{s}{s}enum {s} {{}}\n", .{ indent, pub_kw, ename.asSlice() })?;
                i = hr.next_idx;
            }

            if (rsSnippetParsesOk(alloc, snippet.asSlice())?) {
                out.appendSlice(snippet.asSlice())?;
            } else {
                todo_count += 1;
                out.appendFmt("{s}// TODO(cap-migrate): review enum `{s}`\n{s}{s}enum {s} {{}}\n", .{ indent, ename.asSlice(), indent, pub_kw, ename.asSlice() })?;
            }
            continue;
        }

        // 10. `trait`
        if (std.mem.startsWith(u8, norm, "pub trait ")
            || std.mem.startsWith(u8, norm, "trait ")
            || std.mem.startsWith(u8, norm, "pub unsafe trait ")
            || std.mem.startsWith(u8, norm, "unsafe trait "))
        {
            const hr = collectHeaderUntilBraceOrSemi(alloc, lines, i)?;
            const ws = splitWhereClause(hr.header.asSlice());
            const hnorm_owned = normalizeRustVis(alloc, ws.head)?;
            const hnorm = hnorm_owned.asSlice();
            const is_pub = std.mem.startsWith(u8, hnorm, "pub ");
            const pub_kw: []const u8 = if (is_pub) "pub " else "";
            const after_kw = trimBoth(trimStartStr(trimStartStr(trimStartStr(hnorm, "pub "), "unsafe "), "trait "));
            let ne: usize = 0;
            while (ne < after_kw.len && after_kw[ne] != '<' && after_kw[ne] != ':' && after_kw[ne] != '{' && !isAsciiWs(after_kw[ne])) : (ne += 1) {}
            const tname = sanitizeCpIdent(alloc, if (ne > 0) after_kw[0..ne] else "Trait")?;

            let snippet = OwnedBytes.init(alloc);
            if (std.mem.indexOfScalar(u8, after_kw, '<') != null || std.mem.indexOfScalar(u8, after_kw, ':') != null || ws.has_where) {
                snippet.appendFmt("{s}// [rs-trait] {s}\n", .{ indent, trimBoth(trimEndChar(hr.header.asSlice(), '{')) })?;
            }
            if (hr.term == '{') {
                const br = collectBraceBody(lines, hr.next_idx);
                let inner_indent = OwnedBytes.init(alloc);
                inner_indent.appendFmt("{s}    ", .{indent})?;
                const members = convertMemberBlock(alloc, lines[br.start..br.end], inner_indent.asSlice(), true, false, "", &todo_count)?;
                snippet.appendFmt("{s}{s}trait {s} {{\n{s}{s}}}\n", .{ indent, pub_kw, tname.asSlice(), members.asSlice(), indent })?;
                i = br.next_idx;
            } else {
                snippet.appendFmt("{s}{s}trait {s} {{}}\n", .{ indent, pub_kw, tname.asSlice() })?;
                i = hr.next_idx;
            }

            if (rsSnippetParsesOk(alloc, snippet.asSlice())?) {
                out.appendSlice(snippet.asSlice())?;
            } else {
                todo_count += 1;
                out.appendFmt("{s}// TODO(cap-migrate): review trait `{s}`\n{s}{s}trait {s} {{}}\n", .{ indent, tname.asSlice(), indent, pub_kw, tname.asSlice() })?;
            }
            continue;
        }

        // 11. `impl`
        if (std.mem.startsWith(u8, norm, "impl ")
            || std.mem.startsWith(u8, norm, "impl<")
            || std.mem.startsWith(u8, norm, "unsafe impl ")
            || std.mem.startsWith(u8, norm, "unsafe impl<"))
        {
            const hr = collectHeaderUntilBraceOrSemi(alloc, lines, i)?;
            const ws = splitWhereClause(hr.header.asSlice());
            const hclean = trimBoth(trimEndChar(ws.head, '{'));
            const after_impl = trimBoth(trimStartStr(trimStartStr(hclean, "unsafe "), "impl"));
            let after_gen = after_impl;
            if (after_impl.len > 0 && after_impl[0] == '<') {
                if (gt := findMatchingDelim(after_impl, 0, '<', '>')) {
                    after_gen = trimBoth(after_impl[gt + 1 ..]);
                }
            }

            let body_start = hr.next_idx;
            let body_end = hr.next_idx;
            if (hr.term == '{') {
                const br = collectBraceBody(lines, hr.next_idx);
                body_start = br.start;
                body_end = br.end;
                i = br.next_idx;
            } else {
                i = hr.next_idx;
            }
            const ibody = lines[body_start..body_end];

            // Detect top-level ` for `
            let found_for = false;
            let for_idx: usize = 0;
            let a_d: i32 = 0;
            let p_d: i32 = 0;
            let fi: usize = 0;
            while (fi < after_gen.len) : (fi += 1) {
                const b = after_gen[fi];
                if (b == '<') {
                    a_d += 1;
                } else if (b == '>') {
                    if (a_d > 0) a_d -= 1;
                } else if (b == '(') {
                    p_d += 1;
                } else if (b == ')') {
                    if (p_d > 0) p_d -= 1;
                }
                if (a_d == 0 && p_d == 0 && std.mem.startsWith(u8, after_gen[fi..], " for ")) {
                    found_for = true;
                    for_idx = fi;
                    break;
                }
            }

            if (found_for) {
                const trait_raw = trimBoth(after_gen[0..for_idx]);
                const target_raw = trimBoth(after_gen[for_idx + 5 ..]);
                const trait_id_opt = extractSimpleIdent(alloc, trait_raw)?;
                const target_id_opt = extractSimpleIdent(alloc, target_raw)?;
                if (trait_id_opt != null && target_id_opt != null) {
                    const trait_id = trait_id_opt.?;
                    const target_id = target_id_opt.?;
                    let inner_indent = OwnedBytes.init(alloc);
                    inner_indent.appendFmt("{s}    ", .{indent})?;
                    const members = convertMemberBlock(alloc, ibody, inner_indent.asSlice(), false, true, "", &todo_count)?;
                    let snippet = OwnedBytes.init(alloc);
                    snippet.appendFmt(
                        "{s}// [rs-impl] {s}\n{s}impl {s} for {s} {{\n{s}{s}}}\n",
                        .{ indent, trimBoth(trimEndChar(hr.header.asSlice(), '{')), indent, trait_id.asSlice(), target_id.asSlice(), members.asSlice(), indent },
                    )?;
                    if (rsSnippetParsesOk(alloc, snippet.asSlice())?) {
                        out.appendSlice(snippet.asSlice())?;
                    } else {
                        todo_count += 1;
                        out.appendFmt(
                            "{s}// TODO(cap-migrate): review impl {s} for {s}\n{s}impl {s} for {s} {{}}\n",
                            .{ indent, trait_id.asSlice(), target_id.asSlice(), indent, trait_id.asSlice(), target_id.asSlice() },
                        )?;
                    }
                } else {
                    todo_count += 1;
                    out.appendFmt("{s}// TODO(cap-migrate): complex trait impl `{s}`\n", .{ indent, trimBoth(trimEndChar(hr.header.asSlice(), '{')) })?;
                    let bi: usize = 0;
                    while (bi < ibody.len) : (bi += 1) {
                        const bt = trimBoth(ibody[bi]);
                        if (bt.len > 0) out.appendFmt("{s}// [rs-impl] {s}\n", .{ indent, bt })?;
                    }
                }
            } else {
                // Inherent impl -> hoist methods cleanly as `Target_method(...)`
                const tid_opt = extractSimpleIdent(alloc, after_gen)?;
                let target_id = OwnedBytes.init(alloc);
                if (tid := tid_opt) {
                    target_id.appendSlice(tid.asSlice())?;
                } else {
                    target_id.appendSlice("Impl")?;
                }
                out.appendFmt("{s}// [cap-migrate] inherent `{s}` (methods hoisted for CP struct)\n", .{ indent, trimBoth(trimEndChar(hr.header.asSlice(), '{')) })?;
                const members = convertMemberBlock(alloc, ibody, indent, false, false, target_id.asSlice(), &todo_count)?;
                out.appendSlice(members.asSlice())?;
            }
            continue;
        }

        // 12. Top-level function declaration
        if (isRustFnStart(norm)) {
            const hr = collectHeaderUntilBraceOrSemi(alloc, lines, i)?;
            if (hr.term == '{') {
                const br = collectBraceBody(lines, hr.next_idx);
                const fn_cp = convertRustFunction(alloc, hr.header.asSlice(), '{', true, lines[br.start..br.end], indent, false, false, "", &todo_count)?;
                out.appendSlice(fn_cp.asSlice())?;
                i = br.next_idx;
            } else {
                const empty_slice: []const []const u8 = &.{};
                const fn_cp = convertRustFunction(alloc, hr.header.asSlice(), ';', false, empty_slice, indent, false, false, "", &todo_count)?;
                out.appendSlice(fn_cp.asSlice())?;
                i = hr.next_idx;
            }
            continue;
        }

        // 13. `type Alias = ...;`
        if (std.mem.startsWith(u8, norm, "pub type ") || std.mem.startsWith(u8, norm, "type ")) {
            const hr = collectHeaderUntilBraceOrSemi(alloc, lines, i)?;
            const hnorm_owned = normalizeRustVis(alloc, hr.header.asSlice())?;
            const hnorm = hnorm_owned.asSlice();
            if (eq_idx := std.mem.indexOfScalar(u8, hnorm, '=')) {
                const lhs_raw_owned = stripRustLifetimes(alloc, hnorm[0..eq_idx])?;
                const lhs_raw = trimBoth(lhs_raw_owned.asSlice());
                const is_pub = std.mem.startsWith(u8, lhs_raw, "pub ");
                const pub_kw: []const u8 = if (is_pub) "pub " else "";
                const after_type = trimBoth(trimStartStr(trimStartStr(lhs_raw, "pub "), "type "));
                let tname_raw = after_type;
                let gen_str = OwnedBytes.init(alloc);
                if (lt := std.mem.indexOfScalar(u8, after_type, '<')) {
                    tname_raw = trimBoth(after_type[0..lt]);
                    const cg = cleanGenericParams(alloc, after_type[lt..])?;
                    gen_str.appendSlice(cg.asSlice())?;
                }
                const tname = sanitizeCpIdent(alloc, tname_raw)?;
                const rhs_m = mapRustType(alloc, trimEndChar(trimBoth(hnorm[eq_idx + 1 ..]), ';'))?;
                const rhs = ptyOrFallback(alloc, rhs_m.asSlice())?;
                let candidate = OwnedBytes.init(alloc);
                candidate.appendFmt("{s}{s}type {s}{s} = {s};\n", .{ indent, pub_kw, tname.asSlice(), gen_str.asSlice(), rhs.asSlice() })?;
                if (rsSnippetParsesOk(alloc, candidate.asSlice())?) {
                    out.appendSlice(candidate.asSlice())?;
                } else {
                    out.appendFmt("{s}// [rs-type] {s}\n", .{ indent, hr.header.asSlice() })?;
                }
            } else {
                out.appendFmt("{s}// [rs-type] {s}\n", .{ indent, hr.header.asSlice() })?;
            }
            i = hr.next_idx;
            continue;
        }

        // 14. `const` / `static` top-level items
        if (std.mem.startsWith(u8, norm, "pub const ")
            || std.mem.startsWith(u8, norm, "const ")
            || std.mem.startsWith(u8, norm, "pub static ")
            || std.mem.startsWith(u8, norm, "static "))
        {
            const hr = collectHeaderUntilBraceOrSemi(alloc, lines, i)?;
            const hnorm_owned = normalizeRustVis(alloc, hr.header.asSlice())?;
            const hnorm = hnorm_owned.asSlice();
            const is_pub = std.mem.startsWith(u8, hnorm, "pub ");
            const pub_kw: []const u8 = if (is_pub) "pub " else "";
            const after_kw = trimBoth(trimStartStr(trimStartStr(trimStartStr(trimStartStr(hnorm, "pub "), "const "), "static "), "mut "));
            if (colon := findTopLevelColon(after_kw)) {
                const cname = sanitizeCpIdent(alloc, after_kw[0..colon])?;
                const rest = trimBoth(after_kw[colon + 1 ..]);
                if (eq := std.mem.indexOfScalar(u8, rest, '=')) {
                    const cty_r = mapRustType(alloc, rest[0..eq])?;
                    const cty = ptyOrFallback(alloc, cty_r.asSlice())?;
                    const cval = convertRustExprLine(alloc, trimEndChar(trimBoth(rest[eq + 1 ..]), ';'))?;
                    let candidate = OwnedBytes.init(alloc);
                    candidate.appendFmt("{s}{s}const {s}: {s} = {s};\n", .{ indent, pub_kw, cname.asSlice(), cty.asSlice(), cval.asSlice() })?;
                    if (rsSnippetParsesOk(alloc, candidate.asSlice())?) {
                        out.appendSlice(candidate.asSlice())?;
                    } else {
                        out.appendFmt("{s}// [rs-const] {s}\n", .{ indent, hr.header.asSlice() })?;
                    }
                    i = hr.next_idx;
                    continue;
                }
            }
            out.appendFmt("{s}// [rs-const] {s}\n", .{ indent, hr.header.asSlice() })?;
            i = hr.next_idx;
            continue;
        }

        // 15. Any remaining unrecognized top-level Rust construct -> comment safely
        const blk = collectBalancedBlock(lines, i);
        let k = blk.start;
        while (k < blk.end) : (k += 1) {
            const bt = trimBoth(lines[k]);
            if (bt.len > 0) {
                out.appendFmt("{s}// [rs-item] {s}\n", .{ indent, bt })?;
            }
        }
        i = blk.next_idx;
    }

    if (saw_lifetime) {
        opt_notes.push("Erase Rust `'a` lifetimes to CP lexical scoped borrows")?;
    }
    if (saw_async_box) {
        opt_notes.push("Mark `Pin<Box<dyn Future>>` for CP zero-heap state machine lowering")?;
    }
    if (saw_macro_rules) {
        opt_notes.push("Mark `macro_rules!` for CP comptime generic replacement")?;
    }
    opt_notes.push("Unify Rust `&self`/`&mut self` to CP `_`/`*_` receivers")?;

    return RsTranspileResult{
        cp_code: out,
        todo_count: todo_count,
        opt_notes: opt_notes,
    };
}

/// Top-level convenience entry point: migrate a Rust source string into CP source bytes.
pub fn migrateRustSource(alloc: std.mem.Allocator, src: []const u8): RaiiColError!OwnedBytes {
    const res = transpileRustToCp(alloc, src, "input.rs")?;
    return OwnedBytes.fromSlice(alloc, res.cp_code.asSlice());
}
